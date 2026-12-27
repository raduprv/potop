// The engine's own Vulkan backend under the GPU layer (gpu_backend.h),
// straight on Vulkan 1.3; the window is SDL's, nothing else of it is.
//
// It keeps the meaning SDL_GPU, which was here before it, gave every call:
//   - a shader's resources by set: a vertex shader's textures and buffers
//     in set 0 and its uniform blocks in set 1, a fragment shader's in 2
//     and 3; a compute shader's read in set 0, written in set 1, blocks in
//     set 2. In a set the samplers come first, then the storage textures,
//     then the storage buffers
//   - what is bound slot by slot stays bound through a pass's pipelines; a
//     set is written from the slots at the draw that follows a change
//   - a block pushed is copied at once into the command buffer's own
//     uniform memory and read from there by an offset
//   - the viewport flipped (+Y up in clip space), depths 0 to 1
//   - a texture rests in one layout by what it is for (read by shaders if
//     it can be, else a target's) and is moved out of it and back around
//     every use
//   - what is released is destroyed when the commands that may use it have
//     run
//   - a transfer buffer for uploads is memory of the CPU's; what a copy
//     takes of it goes at once into the command buffer's own upload memory,
//     so that it may be mapped and written anew straight away (what
//     SDL_GPU's cycling is for) at the cost of the bytes copied and no
//     more
//
// SDL_GPU's handle types (SDL_GPUTexture, SDL_GPUBuffer, ...) are only
// named by SDL's header; their bodies below are this backend's, and none of
// them ever reaches SDL.

#include "gpu_backend.h"
#include "gpu.h"

#include <SDL3/SDL_vulkan.h>
#include <vulkan/vulkan.h>

#define MEMORY_BLOCK_BYTES (64u * 1024u * 1024u)
// (as large a share of a block: its own allocation)
#define MEMORY_DEDICATED_BYTES (8u * 1024u * 1024u)
#define UNIFORM_CHUNK_BYTES (1024u * 1024u)
#define UPLOAD_CHUNK_BYTES (4u * 1024u * 1024u)
// What a shader may read of a pushed block (SDL_GPU's own limit)
#define UNIFORM_RANGE_BYTES 4096u
#define UNIFORM_SLOTS 4
// The texture table: how many textures it holds, and its set in a graphics
// pipeline (after the two stages' own four)
#define TABLE_SLOTS 65536
#define TABLE_SET 4
// (and in a compute pipeline, where the rays are on: after its own three)
#define COMPUTE_TABLE_SET 3
#define SAMPLER_SLOTS 16
#define STORAGE_TEXTURE_SLOTS 8
#define STORAGE_BUFFER_SLOTS 8
#define COLOR_TARGETS_MOST 4
#define VERTEX_BUFFERS_MOST 16
#define DESCRIPTOR_POOL_SETS 512
#define COMMAND_BUFFERS_MOST 64
#define SWAPCHAIN_IMAGES_MOST 8
#define TIMESTAMP_SLOTS 128
#define TIMESTAMP_WORDS (TIMESTAMP_SLOTS / 64)
// (a set is read when its turn comes again: seven frames after it was
// marked, by when its commands have run)
#define TIMESTAMP_FRAMES 8
// The occlusion queries: a few a frame, an answer read three frames after
// it was asked (there by then, or the older answer stands)
#define OCCLUSION_SLOTS 4
#define OCCLUSION_FRAMES 4
#define STATISTICS_SLOTS 12
#define STATISTICS_FRAMES 4
// (the counts asked, in the order the card gives them: by their bits)
#define STATISTICS_COUNTED 4
#define STATISTICS_FLAGS (VK_QUERY_PIPELINE_STATISTIC_INPUT_ASSEMBLY_PRIMITIVES_BIT | VK_QUERY_PIPELINE_STATISTIC_VERTEX_SHADER_INVOCATIONS_BIT \
	| VK_QUERY_PIPELINE_STATISTIC_CLIPPING_PRIMITIVES_BIT | VK_QUERY_PIPELINE_STATISTIC_FRAGMENT_SHADER_INVOCATIONS_BIT)

typedef enum
{
	STAGE_VERTEX = 0,
	STAGE_FRAGMENT,
	STAGE_COMPUTE,
	STAGE_COUNT
} stage_t;

// Memory: blocks cut into ranges, a list of blocks a memory type and a kind
// (textures and buffers apart: the granularity between them)

typedef struct
{
	VkDeviceSize offset;
	VkDeviceSize size;
} memory_range_t;

typedef struct memory_block_t
{
	VkDeviceMemory memory;
	VkDeviceSize size;
	uint32_t memory_type;
	bool for_textures;
	bool dedicated;
	void *mapped;                  // host visible: mapped for as long as it lives
	memory_range_t *free_ranges;   // by offset, none touching another
	int free_count;
	int free_capacity;
	struct memory_block_t *next;
} memory_block_t;

typedef struct
{
	memory_block_t *block;
	VkDeviceSize offset;
	VkDeviceSize size;
} allocation_t;

struct SDL_GPUTexture
{
	VkImage image;
	VkImageView view;              // all of it: sampled, read as storage
	VkImageView *subviews;         // a level of a layer (of the whole volume): targets, written storage; made when asked
	VkFormat format;
	VkImageAspectFlags aspect;
	SDL_GPUTextureType type;
	SDL_GPUTextureUsageFlags usage;
	uint32_t width;
	uint32_t height;
	uint32_t depth;
	uint32_t layers;
	uint32_t levels;
	VkSampleCountFlagBits samples;
	VkImageLayout resting;
	allocation_t allocation;
	bool of_swapchain;
	SDL_GPUTextureFormat described_format;
};

struct SDL_GPUBuffer
{
	VkBuffer buffer;
	VkDeviceSize size;
	allocation_t allocation;
};

struct SDL_GPUSampler
{
	VkSampler sampler;
};

// A transfer buffer: memory the CPU reads and writes. For uploads, plain
// memory (its bytes copied into the command buffer's upload memory when a
// copy is recorded); for downloads, a buffer the GPU copies into
struct SDL_GPUTransferBuffer
{
	uint32_t size;
	uint8_t *upload_bytes;         // uploads: the memory mapped
	VkBuffer buffer;               // downloads
	allocation_t allocation;
};

// The uploads' memory: chunks handed to a command buffer one at a time
// (one of its own size for an upload larger than a chunk)
typedef struct upload_chunk_t
{
	VkBuffer buffer;
	allocation_t allocation;
	uint32_t size;
	uint32_t used;
	struct upload_chunk_t *next;
} upload_chunk_t;

struct SDL_GPUShader
{
	VkShaderModule module;
	SDL_GPUShaderStage stage;
	uint32_t samplers;
	uint32_t storage_textures;
	uint32_t storage_buffers;
	uint32_t uniform_buffers;
};

struct SDL_GPUGraphicsPipeline
{
	VkPipeline pipeline;
	VkPipelineLayout layout;
	VkDescriptorSetLayout resource_layouts[2];   // vertex, fragment
	uint32_t samplers[2];
	uint32_t storage_textures[2];
	uint32_t storage_buffers[2];
	uint32_t uniform_buffers[2];
	bool depth_biased;             // its bias is set as it is bound: its own, or the pass's (backend_set_depth_bias)
	float bias_constant;
	float bias_clamp;
	float bias_slope;
};

struct SDL_GPUComputePipeline
{
	VkPipeline pipeline;
	VkPipelineLayout layout;
	VkDescriptorSetLayout read_layout;
	VkDescriptorSetLayout write_layout;
	uint32_t samplers;
	uint32_t read_textures;
	uint32_t read_buffers;
	uint32_t written_textures;
	uint32_t written_buffers;
	uint32_t uniform_buffers;
};

struct SDL_GPUFence
{
	VkFence fence;
	int references;
};

// The pushed blocks' memory: chunks handed to a command buffer one at a
// time, each with its sets (one for each count of blocks a stage may have)
typedef struct uniform_chunk_t
{
	VkBuffer buffer;
	allocation_t allocation;
	uint8_t *mapped;
	uint32_t used;
	VkDescriptorSet sets[UNIFORM_SLOTS + 1];
	struct uniform_chunk_t *next;
} uniform_chunk_t;

typedef struct
{
	SDL_GPUTexture *texture;
	uint32_t level;
	uint32_t layer;
} written_texture_t;

struct SDL_GPUCommandBuffer
{
	VkCommandPool pool;
	uint32_t pool_family;          // the queue family its pool is of: the frames', or the work aside's (backend_acquire_aside_command_buffer)
	VkCommandBuffer commands;
	uint64_t sequence;             // 0: not in use
	bool submitted;
	SDL_GPUFence *fence;
	VkDescriptorPool *descriptor_pools;
	int descriptor_pool_count;
	int descriptor_pool_used;      // the one sets are taken from now
	uniform_chunk_t *chunks;       // the newest first
	upload_chunk_t *upload_chunks; // the newest first
	// A buffer was written (by a compute pass, a copy) and nothing has
	// waited for that yet: whoever reads one next does first
	bool buffers_written;
	bool side_by_side;             // nothing waits for the buffers now (gpu.h, gpu_side_by_side)
	// The window's picture this frame draws into (asked for once)
	bool presents;
	uint32_t swapchain_image;

	// The pass open
	SDL_GPUGraphicsPipeline *graphics_pipeline;
	bool pass_biased;              // a depth bias of the pass's, in place of its pipelines' own
	float pass_bias_constant;
	float pass_bias_clamp;
	float pass_bias_slope;
	SDL_GPUComputePipeline *compute_pipeline;
	SDL_GPUTextureSamplerBinding samplers[STAGE_COUNT][SAMPLER_SLOTS];
	SDL_GPUTexture *storage_textures[STAGE_COUNT][STORAGE_TEXTURE_SLOTS];
	SDL_GPUBuffer *storage_buffers[STAGE_COUNT][STORAGE_BUFFER_SLOTS];
	bool resources_changed[STAGE_COUNT];
	// (the textures a render pass draws into, a compute pass writes: back to
	// their resting layouts when it ends)
	written_texture_t pass_textures[COLOR_TARGETS_MOST * 2 + 1 + STORAGE_TEXTURE_SLOTS];
	int pass_texture_count;
	SDL_GPUBuffer *written_buffers[STORAGE_BUFFER_SLOTS];
	uint32_t written_buffer_count;
	VkDescriptorSet written_set;
	bool written_set_bound;
	// The blocks pushed: where each is in the newest chunk (they follow
	// into a new one from there)
	uint32_t uniform_size[STAGE_COUNT][UNIFORM_SLOTS];
	uint32_t uniform_offset[STAGE_COUNT][UNIFORM_SLOTS];
	bool uniforms_changed[STAGE_COUNT];
};

typedef struct
{
	void (*destroy)(void *object);
	void *object;
	uint64_t sequence;             // the newest command buffer that may use it
} doomed_t;

typedef struct
{
	stage_t stage;
	bool written;                  // a compute shader's set 1
	uint32_t samplers;
	uint32_t storage_textures;
	uint32_t storage_buffers;
	VkDescriptorSetLayout layout;
} cached_layout_t;

// The device: one, as the layer has one (SDL_GPUDevice is this, named)
struct SDL_GPUDevice
{
	VkInstance instance;
	VkPhysicalDevice physical;
	VkDevice device;
	VkQueue queue;
	uint32_t queue_family;
	// The work aside's queue (gpu.h, gpu_aside_begin): a family that
	// computes and does not draw, where the card has one (aside_separate),
	// its work run beside the frames'; else the frames' queue itself. What
	// both families may touch is made shared between them: every buffer,
	// and the textures made while share_new (backend_share_new_textures)
	VkQueue aside_queue;
	uint32_t aside_family;
	bool aside_separate;
	bool share_new;
	VkPhysicalDeviceProperties properties;
	VkPhysicalDeviceMemoryProperties memory_properties;
	VkDebugUtilsMessengerEXT messenger;
	bool debug;
	memory_block_t *blocks;
	SDL_GPUCommandBuffer command_buffers[COMMAND_BUFFERS_MOST];
	uint64_t sequence_counter;
	doomed_t *doomed;
	int doomed_count;
	int doomed_capacity;
	cached_layout_t *layouts;
	int layout_count;
	int layout_capacity;
	VkDescriptorSetLayout uniform_layouts[UNIFORM_SLOTS + 1];
	VkDescriptorPool uniform_pool;
	uniform_chunk_t *free_chunks;
	uint32_t uniform_alignment;        // a pushed block's place is a multiple of it (a power of two)
	upload_chunk_t *free_upload_chunks;
	SDL_GPUTexture *nothing_texture;   // in the slots nothing was bound to
	SDL_GPUSampler *nothing_sampler;
	SDL_GPUBuffer *nothing_buffer;
	// The texture table: one set of TABLE_SLOTS textures, each written when
	// put in, read by the shaders by its slot
	bool indirect_count;               // draws counted by the card (vkCmdDrawIndexedIndirectCount)
	// The fragment shader run once for a block of pixels
	// (VK_KHR_fragment_shading_rate, a pipeline's rate set as it is drawn
	// with): whether the card has it, its command, and which blocks it
	// takes (a bit for each width and height of 1, 2 and 4: bit
	// log2(width) * 3 + log2(height))
	bool shading_rate;
	PFN_vkCmdSetFragmentShadingRateKHR set_shading_rate;
	uint32_t shading_rates;
	// Rays (VK_KHR_acceleration_structure, VK_KHR_ray_query): whether the
	// card has them and the table takes the scene's structure (rays; asked
	// for at the device's making: rays_wanted); buffers made so that their
	// address can be taken, which the structures are built from
	// (buffer_addresses); the commands; what a scratch buffer's address
	// must be a multiple of
	bool rays_wanted;
	bool rays;
	bool rays_packed;                  // the card builds a bottom structure from VK_FORMAT_R16G16B16A16_SNORM positions (asked of the format once there are rays)
	bool rays_packed_asked;
	bool memory_budget;                // VK_EXT_memory_budget: the driver tells what the process has
	uint64_t ray_bytes;                // of the structures there are (their own buffers, not the scratch memory)
	bool buffer_addresses;
	uint32_t scratch_alignment;
	PFN_vkCreateAccelerationStructureKHR create_structure;
	PFN_vkDestroyAccelerationStructureKHR destroy_structure;
	PFN_vkGetAccelerationStructureBuildSizesKHR structure_sizes;
	PFN_vkCmdBuildAccelerationStructuresKHR build_structures;
	PFN_vkGetAccelerationStructureDeviceAddressKHR structure_address;
	// Pipelines made while the game runs (the driver compiles their shaders
	// then: a wait, and its compiler's threads busy): how many frames have
	// been shown, how many pipelines were made since the first few hundred
	uint64_t frames_shown;
	VkDescriptorSetLayout table_layout;
	VkDescriptorPool table_pool;
	VkDescriptorSet table_set;
	uint8_t table_used[TABLE_SLOTS];
	uint64_t table_free_after[TABLE_SLOTS]; // a slot taken out: the newest command buffer that may read it
	uint32_t table_rover;              // where the next free slot is looked for from
	// The card's clock: a set of timestamp queries a frame, in turns
	VkQueryPool timestamp_pool;        // none: no such clock
	uint32_t timestamp_bits;           // how many bits of a timestamp count
	uint32_t timestamp_frame;          // the set being marked
	uint64_t timestamp_sequence;       // the command buffer it was begun in
	uint64_t timestamp_marked[TIMESTAMP_FRAMES][TIMESTAMP_WORDS]; // a bit a slot written
	// Whether some draws reached the picture: a set of occlusion queries a
	// frame, in turns
	VkQueryPool occlusion_pool;        // none: no such queries
	uint32_t occlusion_frame;          // the set being asked
	uint64_t occlusion_sequence;       // the command buffer it was begun in
	uint32_t occlusion_begun[OCCLUSION_FRAMES];  // a bit a slot: begun in that set
	uint32_t occlusion_ended[OCCLUSION_FRAMES];  // and ended
	bool occlusion_precise;            // the card counts the pixels (or says only whether any)
	// What the card did for some draws, counted: a set of queries a frame, in turns
	VkQueryPool statistics_pool;       // none: the card has no such counts
	bool bias_clamps;                  // the feature (depthBiasClamp)
	bool statistics_supported;         // the feature (pipelineStatisticsQuery)
	uint32_t statistics_frame;         // the set being asked
	uint64_t statistics_sequence;      // the command buffer it was begun in
	uint32_t statistics_begun[STATISTICS_FRAMES];  // a bit a slot: begun in that set
	uint32_t statistics_ended[STATISTICS_FRAMES];  // and ended
	SDL_GPUFence **free_fences;
	int free_fence_count;
	int free_fence_capacity;

	// The window
	SDL_Window *window;
	VkSurfaceKHR surface;
	VkSwapchainKHR swapchain;
	VkFormat swapchain_format;
	VkPresentModeKHR present_mode;
	uint32_t swapchain_width;
	uint32_t swapchain_height;
	SDL_GPUTexture swapchain_textures[SWAPCHAIN_IMAGES_MOST];
	uint32_t swapchain_image_count;
	VkSemaphore image_ready[SWAPCHAIN_IMAGES_MOST];
	VkSemaphore image_drawn[SWAPCHAIN_IMAGES_MOST];
	uint32_t semaphore_turn;
	bool swapchain_stale;
	uint32_t frames_in_flight;
	SDL_GPUFence *frame_fences[4];
	uint32_t frame_turn;
};

static SDL_GPUDevice *vk;

static bool fail(const char *what, VkResult result)
{
	SDL_SetError("Vulkan: %s (%d)", what, (int)result);
	return false;
}

// The card lost (a fault in what it was given, or it hung and the driver
// reset it): nothing sent to it runs any more and no fence comes, so to
// wait on would be for ever, with the mouse held. Told, the mouse let go,
// and out
static void check_lost(const char *where, VkResult result)
{
	if (result != VK_ERROR_DEVICE_LOST)
	{
		return;
	}
	SDL_LogCritical(SDL_LOG_CATEGORY_RENDER, "Vulkan: THE CARD WAS LOST (%s): the driver's own word on it: sudo dmesg | grep -i xid", where);
	if (vk->window != NULL)
	{
		SDL_SetWindowRelativeMouseMode(vk->window, false);
		SDL_SetWindowMouseGrab(vk->window, false);
		SDL_PumpEvents();
	}
	_Exit(1);
}

// Fences waited for, telling every few seconds that they do not come
static VkResult wait_for_fences(uint32_t count, const VkFence *fences, bool all, const char *where)
{
	const uint64_t step_nanoseconds = 5000000000ull;
	int waited_seconds = 0;
	VkResult result;

	while ((result = vkWaitForFences(vk->device, count, fences, all ? VK_TRUE : VK_FALSE, step_nanoseconds)) == VK_TIMEOUT)
	{
		waited_seconds += 5;
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Vulkan: the card has not finished for %d s (%s)", waited_seconds, where);
	}
	check_lost(where, result);
	return result;
}

// Formats

static VkFormat vulkan_format(SDL_GPUTextureFormat format)
{
	switch (format)
	{
		case SDL_GPU_TEXTUREFORMAT_R8_UNORM: return VK_FORMAT_R8_UNORM;
		case SDL_GPU_TEXTUREFORMAT_R8G8_UNORM: return VK_FORMAT_R8G8_UNORM;
		case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM: return VK_FORMAT_R8G8B8A8_UNORM;
		case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB: return VK_FORMAT_R8G8B8A8_SRGB;
		case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM: return VK_FORMAT_B8G8R8A8_UNORM;
		case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB: return VK_FORMAT_B8G8R8A8_SRGB;
		case SDL_GPU_TEXTUREFORMAT_R8_UINT: return VK_FORMAT_R8_UINT;
		case SDL_GPU_TEXTUREFORMAT_R16_UNORM: return VK_FORMAT_R16_UNORM;
		case SDL_GPU_TEXTUREFORMAT_R16_UINT: return VK_FORMAT_R16_UINT;
		case SDL_GPU_TEXTUREFORMAT_R16_FLOAT: return VK_FORMAT_R16_SFLOAT;
		case SDL_GPU_TEXTUREFORMAT_R16G16_UNORM: return VK_FORMAT_R16G16_UNORM;
		case SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT: return VK_FORMAT_R16G16_SFLOAT;
		case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM: return VK_FORMAT_R16G16B16A16_UNORM;
		case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM: return VK_FORMAT_R16G16B16A16_SNORM;
		case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT: return VK_FORMAT_R16G16B16A16_SFLOAT;
		case SDL_GPU_TEXTUREFORMAT_R32_UINT: return VK_FORMAT_R32_UINT;
		case SDL_GPU_TEXTUREFORMAT_R32_FLOAT: return VK_FORMAT_R32_SFLOAT;
		case SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT: return VK_FORMAT_R32G32_SFLOAT;
		case SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT: return VK_FORMAT_R32G32B32A32_SFLOAT;
		case SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM: return VK_FORMAT_A2B10G10R10_UNORM_PACK32;
		case SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT: return VK_FORMAT_B10G11R11_UFLOAT_PACK32;
		case SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM: return VK_FORMAT_BC1_RGBA_UNORM_BLOCK;
		case SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB: return VK_FORMAT_BC1_RGBA_SRGB_BLOCK;
		case SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM: return VK_FORMAT_BC3_UNORM_BLOCK;
		case SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM: return VK_FORMAT_BC4_UNORM_BLOCK;
		case SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM: return VK_FORMAT_BC5_UNORM_BLOCK;
		case SDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT: return VK_FORMAT_BC6H_UFLOAT_BLOCK;
		case SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM: return VK_FORMAT_BC7_UNORM_BLOCK;
		case SDL_GPU_TEXTUREFORMAT_D16_UNORM: return VK_FORMAT_D16_UNORM;
		case SDL_GPU_TEXTUREFORMAT_D24_UNORM: return VK_FORMAT_X8_D24_UNORM_PACK32;
		case SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT: return VK_FORMAT_D24_UNORM_S8_UINT;
		case SDL_GPU_TEXTUREFORMAT_D32_FLOAT: return VK_FORMAT_D32_SFLOAT;
		case SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT: return VK_FORMAT_D32_SFLOAT_S8_UINT;
		default: return VK_FORMAT_UNDEFINED;
	}
}

static SDL_GPUTextureFormat sdl_format(VkFormat format)
{
	switch (format)
	{
		case VK_FORMAT_B8G8R8A8_UNORM: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM;
		case VK_FORMAT_R8G8B8A8_UNORM: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
		case VK_FORMAT_B8G8R8A8_SRGB: return SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB;
		case VK_FORMAT_R8G8B8A8_SRGB: return SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB;
		default: return SDL_GPU_TEXTUREFORMAT_INVALID;
	}
}

static VkImageAspectFlags format_aspect(VkFormat format)
{
	switch (format)
	{
		case VK_FORMAT_D16_UNORM:
		case VK_FORMAT_X8_D24_UNORM_PACK32:
		case VK_FORMAT_D32_SFLOAT:
			return VK_IMAGE_ASPECT_DEPTH_BIT;
		case VK_FORMAT_D24_UNORM_S8_UINT:
		case VK_FORMAT_D32_SFLOAT_S8_UINT:
			return VK_IMAGE_ASPECT_DEPTH_BIT | VK_IMAGE_ASPECT_STENCIL_BIT;
		default:
			return VK_IMAGE_ASPECT_COLOR_BIT;
	}
}

static VkSampleCountFlagBits vulkan_samples(SDL_GPUSampleCount count)
{
	switch (count)
	{
		case SDL_GPU_SAMPLECOUNT_2: return VK_SAMPLE_COUNT_2_BIT;
		case SDL_GPU_SAMPLECOUNT_4: return VK_SAMPLE_COUNT_4_BIT;
		case SDL_GPU_SAMPLECOUNT_8: return VK_SAMPLE_COUNT_8_BIT;
		default: return VK_SAMPLE_COUNT_1_BIT;
	}
}

static VkCompareOp vulkan_compare(SDL_GPUCompareOp compare)
{
	switch (compare)
	{
		case SDL_GPU_COMPAREOP_NEVER: return VK_COMPARE_OP_NEVER;
		case SDL_GPU_COMPAREOP_LESS: return VK_COMPARE_OP_LESS;
		case SDL_GPU_COMPAREOP_EQUAL: return VK_COMPARE_OP_EQUAL;
		case SDL_GPU_COMPAREOP_LESS_OR_EQUAL: return VK_COMPARE_OP_LESS_OR_EQUAL;
		case SDL_GPU_COMPAREOP_GREATER: return VK_COMPARE_OP_GREATER;
		case SDL_GPU_COMPAREOP_NOT_EQUAL: return VK_COMPARE_OP_NOT_EQUAL;
		case SDL_GPU_COMPAREOP_GREATER_OR_EQUAL: return VK_COMPARE_OP_GREATER_OR_EQUAL;
		default: return VK_COMPARE_OP_ALWAYS;
	}
}

static VkBlendFactor vulkan_blend_factor(SDL_GPUBlendFactor factor)
{
	switch (factor)
	{
		case SDL_GPU_BLENDFACTOR_ONE: return VK_BLEND_FACTOR_ONE;
		case SDL_GPU_BLENDFACTOR_SRC_COLOR: return VK_BLEND_FACTOR_SRC_COLOR;
		case SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_SRC_COLOR;
		case SDL_GPU_BLENDFACTOR_DST_COLOR: return VK_BLEND_FACTOR_DST_COLOR;
		case SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_COLOR: return VK_BLEND_FACTOR_ONE_MINUS_DST_COLOR;
		case SDL_GPU_BLENDFACTOR_SRC_ALPHA: return VK_BLEND_FACTOR_SRC_ALPHA;
		case SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
		case SDL_GPU_BLENDFACTOR_DST_ALPHA: return VK_BLEND_FACTOR_DST_ALPHA;
		case SDL_GPU_BLENDFACTOR_ONE_MINUS_DST_ALPHA: return VK_BLEND_FACTOR_ONE_MINUS_DST_ALPHA;
		default: return VK_BLEND_FACTOR_ZERO;
	}
}

// Memory

static bool memory_type_for(uint32_t allowed, VkMemoryPropertyFlags wanted, uint32_t *type_out)
{
	for (uint32_t i = 0; i < vk->memory_properties.memoryTypeCount; i++)
	{
		if ((allowed & (1u << i)) != 0 && (vk->memory_properties.memoryTypes[i].propertyFlags & wanted) == wanted)
		{
			*type_out = i;
			return true;
		}
	}
	return false;
}

static memory_block_t *block_create(VkDeviceSize size, uint32_t memory_type, bool for_textures, bool dedicated)
{
	// (buffers' memory such that a buffer's address can be taken, where
	// the rays are on: their structures are built from addresses)
	VkMemoryAllocateFlagsInfo flags = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_FLAGS_INFO, NULL, VK_MEMORY_ALLOCATE_DEVICE_ADDRESS_BIT, 0 };
	VkMemoryAllocateInfo info = { .sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO, vk->buffer_addresses && !for_textures ? &flags : NULL,
		size, memory_type };
	memory_block_t *block = SDL_calloc(1, sizeof(*block));

	if (block == NULL)
	{
		return NULL;
	}
	if (vkAllocateMemory(vk->device, &info, NULL, &block->memory) != VK_SUCCESS)
	{
		SDL_free(block);
		return NULL;
	}
	if ((vk->memory_properties.memoryTypes[memory_type].propertyFlags & VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT) != 0)
	{
		if (vkMapMemory(vk->device, block->memory, 0, VK_WHOLE_SIZE, 0, &block->mapped) != VK_SUCCESS)
		{
			block->mapped = NULL;
		}
	}
	block->size = size;
	block->memory_type = memory_type;
	block->for_textures = for_textures;
	block->dedicated = dedicated;
	block->free_capacity = 16;
	block->free_ranges = SDL_malloc(sizeof(memory_range_t) * (size_t)block->free_capacity);
	block->free_ranges[0].offset = 0;
	block->free_ranges[0].size = size;
	block->free_count = 1;
	block->next = vk->blocks;
	vk->blocks = block;
	return block;
}

// A block's memory given back to the driver
static void block_release(memory_block_t *block)
{
	memory_block_t **link = &vk->blocks;

	while (*link != block)
	{
		link = &(*link)->next;
	}
	*link = block->next;
	vkFreeMemory(vk->device, block->memory, NULL);
	SDL_free(block->free_ranges);
	SDL_free(block);
}

static bool block_empty(const memory_block_t *block)
{
	return block->free_count == 1 && block->free_ranges[0].size == block->size;
}

// How much of a block is free, and whether a piece fits in it
static VkDeviceSize block_free(const memory_block_t *block, VkDeviceSize size, VkDeviceSize alignment, bool *fits_out)
{
	VkDeviceSize total = 0;

	*fits_out = false;
	for (int i = 0; i < block->free_count; i++)
	{
		const memory_range_t *range = &block->free_ranges[i];
		VkDeviceSize start = (range->offset + alignment - 1) / alignment * alignment;

		*fits_out = *fits_out || start + size <= range->offset + range->size;
		total += range->size;
	}
	return total;
}

static bool block_take(memory_block_t *block, VkDeviceSize size, VkDeviceSize alignment, allocation_t *allocation)
{
	for (int i = 0; i < block->free_count; i++)
	{
		memory_range_t *range = &block->free_ranges[i];
		VkDeviceSize start = (range->offset + alignment - 1) / alignment * alignment;
		VkDeviceSize end = start + size;

		if (end > range->offset + range->size)
		{
			continue;
		}
		// (what is left before it, of the alignment, stays free; what is
		// left after it too)
		if (start > range->offset && end < range->offset + range->size)
		{
			if (block->free_count == block->free_capacity)
			{
				block->free_capacity *= 2;
				block->free_ranges = SDL_realloc(block->free_ranges, sizeof(memory_range_t) * (size_t)block->free_capacity);
				range = &block->free_ranges[i];
			}
			SDL_memmove(range + 1, range, sizeof(memory_range_t) * (size_t)(block->free_count - i));
			block->free_count++;
			range[1].offset = end;
			range[1].size = range[0].offset + range[0].size - end;
			range[0].size = start - range[0].offset;
		}
		else if (start > range->offset)
		{
			range->size = start - range->offset;
		}
		else if (end < range->offset + range->size)
		{
			range->size = range->offset + range->size - end;
			range->offset = end;
		}
		else
		{
			SDL_memmove(range, range + 1, sizeof(memory_range_t) * (size_t)(block->free_count - i - 1));
			block->free_count--;
		}
		allocation->block = block;
		allocation->offset = start;
		allocation->size = size;
		return true;
	}
	return false;
}

// (preferred: properties had where a memory type has them beside the
// wanted ones)
static bool memory_allocate(const VkMemoryRequirements *requirements, VkMemoryPropertyFlags wanted, VkMemoryPropertyFlags preferred, bool for_textures,
	allocation_t *allocation)
{
	uint32_t memory_type;
	memory_block_t *block;

	if (!memory_type_for(requirements->memoryTypeBits, wanted | preferred, &memory_type)
		&& !memory_type_for(requirements->memoryTypeBits, wanted, &memory_type))
	{
		return false;
	}
	if (requirements->size >= MEMORY_DEDICATED_BYTES)
	{
		block = block_create(requirements->size, memory_type, for_textures, true);
		return block != NULL && block_take(block, requirements->size, 1, allocation);
	}
	// Into the fullest block it fits in: the others get the chance to
	// empty, and be given back (memory_free)
	{
		memory_block_t *fullest = NULL;
		VkDeviceSize least_free = 0;

		for (block = vk->blocks; block != NULL; block = block->next)
		{
			bool fits;
			VkDeviceSize free_bytes;

			if (block->dedicated || block->memory_type != memory_type || block->for_textures != for_textures)
			{
				continue;
			}
			free_bytes = block_free(block, requirements->size, requirements->alignment, &fits);
			if (fits && (fullest == NULL || free_bytes < least_free))
			{
				fullest = block;
				least_free = free_bytes;
			}
		}
		if (fullest != NULL)
		{
			return block_take(fullest, requirements->size, requirements->alignment, allocation);
		}
	}
	block = block_create(MEMORY_BLOCK_BYTES, memory_type, for_textures, false);
	return block != NULL && block_take(block, requirements->size, requirements->alignment, allocation);
}

static void memory_free(allocation_t *allocation)
{
	memory_block_t *block = allocation->block;
	int at = 0;

	if (block == NULL)
	{
		return;
	}
	allocation->block = NULL;
	if (block->dedicated)
	{
		block_release(block);
		return;
	}
	while (at < block->free_count && block->free_ranges[at].offset < allocation->offset)
	{
		at++;
	}
	// (joined to the free range before it, after it, both, or put between)
	if (at > 0 && block->free_ranges[at - 1].offset + block->free_ranges[at - 1].size == allocation->offset)
	{
		block->free_ranges[at - 1].size += allocation->size;
		if (at < block->free_count && block->free_ranges[at].offset == allocation->offset + allocation->size)
		{
			block->free_ranges[at - 1].size += block->free_ranges[at].size;
			SDL_memmove(&block->free_ranges[at], &block->free_ranges[at + 1], sizeof(memory_range_t) * (size_t)(block->free_count - at - 1));
			block->free_count--;
		}
	}
	else if (at < block->free_count && block->free_ranges[at].offset == allocation->offset + allocation->size)
	{
		block->free_ranges[at].offset = allocation->offset;
		block->free_ranges[at].size += allocation->size;
	}
	else
	{
		if (block->free_count == block->free_capacity)
		{
			block->free_capacity *= 2;
			block->free_ranges = SDL_realloc(block->free_ranges, sizeof(memory_range_t) * (size_t)block->free_capacity);
		}
		SDL_memmove(&block->free_ranges[at + 1], &block->free_ranges[at], sizeof(memory_range_t) * (size_t)(block->free_count - at));
		block->free_ranges[at].offset = allocation->offset;
		block->free_ranges[at].size = allocation->size;
		block->free_count++;
	}
	// An empty one goes back to the driver, but for one of its kind kept
	// for what comes next (else a texture let go and another made would
	// ask the driver for a block and give it back each time)
	if (block_empty(block))
	{
		for (memory_block_t *other = vk->blocks; other != NULL; other = other->next)
		{
			if (other != block && !other->dedicated && other->memory_type == block->memory_type && other->for_textures == block->for_textures
				&& block_empty(other))
			{
				block_release(block);
				break;
			}
		}
	}
}

static void *allocation_mapped(const allocation_t *allocation)
{
	return allocation->block != NULL && allocation->block->mapped != NULL ? (uint8_t *)allocation->block->mapped + allocation->offset : NULL;
}

// What is released: destroyed once no command buffer that may use it is
// still to run

static uint64_t oldest_sequence_in_use(void)
{
	uint64_t oldest = UINT64_MAX;

	for (int i = 0; i < COMMAND_BUFFERS_MOST; i++)
	{
		if (vk->command_buffers[i].sequence != 0)
		{
			oldest = SDL_min(oldest, vk->command_buffers[i].sequence);
		}
	}
	return oldest;
}

static void doom(void (*destroy)(void *object), void *object)
{
	if (object == NULL)
	{
		return;
	}
	if (vk->doomed_count == vk->doomed_capacity)
	{
		vk->doomed_capacity = SDL_max(vk->doomed_capacity * 2, 256);
		vk->doomed = SDL_realloc(vk->doomed, sizeof(doomed_t) * (size_t)vk->doomed_capacity);
	}
	vk->doomed[vk->doomed_count].destroy = destroy;
	vk->doomed[vk->doomed_count].object = object;
	vk->doomed[vk->doomed_count].sequence = vk->sequence_counter;
	vk->doomed_count++;
}

static void destroy_doomed(bool all)
{
	uint64_t oldest = all ? UINT64_MAX : oldest_sequence_in_use();
	int kept = 0;

	for (int i = 0; i < vk->doomed_count; i++)
	{
		if (vk->doomed[i].sequence < oldest)
		{
			vk->doomed[i].destroy(vk->doomed[i].object);
		}
		else
		{
			vk->doomed[kept++] = vk->doomed[i];
		}
	}
	vk->doomed_count = kept;
}

// The device

static VKAPI_ATTR VkBool32 VKAPI_CALL debug_message(VkDebugUtilsMessageSeverityFlagBitsEXT severity, VkDebugUtilsMessageTypeFlagsEXT types,
	const VkDebugUtilsMessengerCallbackDataEXT *data, void *user)
{
	if ((severity & VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT) != 0)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Vulkan: %s", data->pMessage);
	}
	else
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Vulkan: %s", data->pMessage);
	}
	return VK_FALSE;
}

static bool create_instance(bool debug)
{
	VkApplicationInfo application = { .sType = VK_STRUCTURE_TYPE_APPLICATION_INFO };
	VkInstanceCreateInfo info = { .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
	const char *extensions[16];
	const char *layers[1] = { "VK_LAYER_KHRONOS_validation" };
	uint32_t extension_count = 0;
	uint32_t window_extension_count = 0;
	const char *const *window_extensions = SDL_Vulkan_GetInstanceExtensions(&window_extension_count);
	VkResult result;

	for (uint32_t i = 0; window_extensions != NULL && i < window_extension_count && extension_count < 14; i++)
	{
		extensions[extension_count++] = window_extensions[i];
	}
	if (debug)
	{
		uint32_t layer_count = 0;
		VkLayerProperties *found;
		bool there = false;

		vkEnumerateInstanceLayerProperties(&layer_count, NULL);
		found = SDL_calloc(SDL_max(layer_count, 1u), sizeof(*found));
		vkEnumerateInstanceLayerProperties(&layer_count, found);
		for (uint32_t i = 0; i < layer_count; i++)
		{
			there = there || SDL_strcmp(found[i].layerName, layers[0]) == 0;
		}
		SDL_free(found);
		if (there)
		{
			extensions[extension_count++] = VK_EXT_DEBUG_UTILS_EXTENSION_NAME;
			info.enabledLayerCount = 1;
			info.ppEnabledLayerNames = layers;
			vk->debug = true;
		}
		else
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Vulkan: no validation layer installed; running without");
		}
	}
	application.pApplicationName = "Potop";
	application.apiVersion = VK_API_VERSION_1_3;
	info.pApplicationInfo = &application;
	info.enabledExtensionCount = extension_count;
	info.ppEnabledExtensionNames = extensions;
	result = vkCreateInstance(&info, NULL, &vk->instance);
	if (result != VK_SUCCESS)
	{
		return fail("no instance", result);
	}
	if (vk->debug)
	{
		VkDebugUtilsMessengerCreateInfoEXT messenger = { .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT };
		PFN_vkCreateDebugUtilsMessengerEXT create
			= (PFN_vkCreateDebugUtilsMessengerEXT)vkGetInstanceProcAddr(vk->instance, "vkCreateDebugUtilsMessengerEXT");

		messenger.messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT;
		messenger.messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT;
		messenger.pfnUserCallback = debug_message;
		if (create != NULL)
		{
			create(vk->instance, &messenger, NULL, &vk->messenger);
		}
	}
	return true;
}

// The card: one that does Vulkan 1.3 with the two features the backend is
// written on, a separate card before one in the processor
static bool choose_physical_device(void)
{
	VkPhysicalDevice devices[16];
	uint32_t device_count = 16;
	int best_score = -1;

	if (vkEnumeratePhysicalDevices(vk->instance, &device_count, devices) < 0)
	{
		device_count = 0;
	}
	for (uint32_t i = 0; i < device_count; i++)
	{
		VkPhysicalDeviceProperties properties;
		VkPhysicalDeviceVulkan13Features features_13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES };
		VkPhysicalDeviceFeatures2 features = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &features_13 };
		VkQueueFamilyProperties families[32];
		uint32_t family_count = 32;
		int score;

		vkGetPhysicalDeviceProperties(devices[i], &properties);
		if (properties.apiVersion < VK_API_VERSION_1_3)
		{
			continue;
		}
		vkGetPhysicalDeviceFeatures2(devices[i], &features);
		if (!features_13.dynamicRendering || !features_13.synchronization2)
		{
			continue;
		}
		vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &family_count, families);
		for (uint32_t family = 0; family < family_count; family++)
		{
			VkQueueFlags wanted = VK_QUEUE_GRAPHICS_BIT | VK_QUEUE_COMPUTE_BIT;

			if ((families[family].queueFlags & wanted) != wanted)
			{
				continue;
			}
			score = properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3
				: (properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 2 : 1);
			if (score > best_score)
			{
				best_score = score;
				vk->physical = devices[i];
				vk->queue_family = family;
				vk->properties = properties;
				vk->timestamp_bits = families[family].timestampValidBits;
				// (a family that computes and does not draw: the work
				// aside's, if there is one)
				vk->aside_family = family;
				vk->aside_separate = false;
				for (uint32_t other = 0; other < family_count; other++)
				{
					if ((families[other].queueFlags & VK_QUEUE_COMPUTE_BIT) != 0 && (families[other].queueFlags & VK_QUEUE_GRAPHICS_BIT) == 0
						&& families[other].queueCount > 0)
					{
						vk->aside_family = other;
						vk->aside_separate = true;
						break;
					}
				}
			}
			break;
		}
	}
	if (best_score < 0)
	{
		SDL_SetError("Vulkan: no device does Vulkan 1.3 with dynamic rendering");
		return false;
	}
	vkGetPhysicalDeviceMemoryProperties(vk->physical, &vk->memory_properties);
	vk->uniform_alignment = (uint32_t)SDL_max(vk->properties.limits.minUniformBufferOffsetAlignment, (VkDeviceSize)16);
	return true;
}

static bool create_logical_device(void)
{
	float priority = 1.0f;
	VkDeviceQueueCreateInfo queues[2] =
	{
		{ .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, NULL, 0, vk->queue_family, 1, &priority },
		{ .sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, NULL, 0, vk->aside_family, 1, &priority },
	};
	VkPhysicalDeviceFeatures supported;
	VkPhysicalDeviceVulkan11Features supported_11 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES };
	VkPhysicalDeviceVulkan12Features supported_12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &supported_11 };
	VkPhysicalDeviceVulkan11Features features_11 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_1_FEATURES };
	VkPhysicalDeviceFeatures2 supported_2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &supported_12 };
	VkPhysicalDeviceVulkan12Properties properties_12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_PROPERTIES };
	VkPhysicalDeviceProperties2 properties_2 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &properties_12 };
	VkPhysicalDeviceVulkan12Features features_12 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES, &features_11 };
	VkPhysicalDeviceVulkan13Features features_13 = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, &features_12 };
	VkPhysicalDeviceFeatures2 features = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &features_13 };
	VkDeviceCreateInfo info = { .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, &features };
	const char *extensions[6];
	uint32_t extension_count = 0;
	VkPhysicalDeviceFragmentShadingRateFeaturesKHR rate_features = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR };
	VkPhysicalDeviceAccelerationStructureFeaturesKHR structure_features = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR };
	VkPhysicalDeviceRayQueryFeaturesKHR query_features = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR };
	// (the rays' three extensions: all there)
	int ray_extensions = 0;
	VkExtensionProperties *found;
	uint32_t found_count = 0;
	bool swapchain = false;
	bool rate_extension = false;
	bool table_possible;
	VkResult result;

	vkGetPhysicalDeviceFeatures(vk->physical, &supported);
	// (what SDL_GPU turns on, where the card has it, and the compressed
	// textures)
	features.features.independentBlend = supported.independentBlend;
	features.features.samplerAnisotropy = supported.samplerAnisotropy;
	features.features.occlusionQueryPrecise = supported.occlusionQueryPrecise;
	vk->occlusion_precise = supported.occlusionQueryPrecise == VK_TRUE;
	features.features.pipelineStatisticsQuery = supported.pipelineStatisticsQuery;
	features.features.depthBiasClamp = supported.depthBiasClamp;
	vk->bias_clamps = supported.depthBiasClamp == VK_TRUE;
	vk->statistics_supported = supported.pipelineStatisticsQuery == VK_TRUE;
	features.features.depthClamp = supported.depthClamp;
	features.features.fillModeNonSolid = supported.fillModeNonSolid;
	features.features.multiDrawIndirect = supported.multiDrawIndirect;
	features.features.drawIndirectFirstInstance = supported.drawIndirectFirstInstance;
	features.features.imageCubeArray = supported.imageCubeArray;
	features.features.shaderClipDistance = supported.shaderClipDistance;
	features.features.sampleRateShading = supported.sampleRateShading;
	features.features.textureCompressionBC = supported.textureCompressionBC;
	features.features.shaderStorageImageExtendedFormats = supported.shaderStorageImageExtendedFormats;
	features_13.dynamicRendering = VK_TRUE;
	features_13.synchronization2 = VK_TRUE;
	// The texture table (the objects are drawn by it: a card without what it
	// takes is refused): an array of textures of no fixed size read by a
	// number that changes within a draw, written while bound, its unused
	// slots left empty
	vkGetPhysicalDeviceFeatures2(vk->physical, &supported_2);
	vkGetPhysicalDeviceProperties2(vk->physical, &properties_2);
	table_possible = supported.shaderSampledImageArrayDynamicIndexing
		&& supported_12.runtimeDescriptorArray && supported_12.shaderSampledImageArrayNonUniformIndexing
		&& supported_12.descriptorBindingPartiallyBound && supported_12.descriptorBindingSampledImageUpdateAfterBind
		&& supported_12.descriptorBindingUpdateUnusedWhilePending
		// (and the draws' records beside it, read by the draw's number)
		&& supported_12.descriptorBindingStorageBufferUpdateAfterBind && supported_11.shaderDrawParameters
		&& properties_12.maxDescriptorSetUpdateAfterBindStorageBuffers >= 1
		&& properties_12.maxPerStageDescriptorUpdateAfterBindSamplers >= TABLE_SLOTS
		&& properties_12.maxPerStageDescriptorUpdateAfterBindSampledImages >= TABLE_SLOTS
		&& properties_12.maxDescriptorSetUpdateAfterBindSamplers >= TABLE_SLOTS
		&& properties_12.maxDescriptorSetUpdateAfterBindSampledImages >= TABLE_SLOTS;
	if (!table_possible)
	{
		return fail("the card or its driver has not what the texture table takes (descriptor indexing)", VK_ERROR_FEATURE_NOT_PRESENT);
	}
	// (a call of as many draws as a buffer on the card says)
	vk->indirect_count = supported_12.drawIndirectCount && supported.multiDrawIndirect;
	features_12.drawIndirectCount = vk->indirect_count ? VK_TRUE : VK_FALSE;
	features.features.shaderSampledImageArrayDynamicIndexing = VK_TRUE;
	features_12.descriptorIndexing = VK_TRUE;
	features_12.runtimeDescriptorArray = VK_TRUE;
	features_12.shaderSampledImageArrayNonUniformIndexing = VK_TRUE;
	features_12.descriptorBindingPartiallyBound = VK_TRUE;
	features_12.descriptorBindingSampledImageUpdateAfterBind = VK_TRUE;
	features_12.descriptorBindingUpdateUnusedWhilePending = VK_TRUE;
	features_12.descriptorBindingStorageBufferUpdateAfterBind = VK_TRUE;
	features_11.shaderDrawParameters = VK_TRUE;
	vkEnumerateDeviceExtensionProperties(vk->physical, NULL, &found_count, NULL);
	found = SDL_calloc(SDL_max(found_count, 1u), sizeof(*found));
	vkEnumerateDeviceExtensionProperties(vk->physical, NULL, &found_count, found);
	for (uint32_t i = 0; i < found_count; i++)
	{
		swapchain = swapchain || SDL_strcmp(found[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME) == 0;
		vk->memory_budget = vk->memory_budget || SDL_strcmp(found[i].extensionName, VK_EXT_MEMORY_BUDGET_EXTENSION_NAME) == 0;
		rate_extension = rate_extension || SDL_strcmp(found[i].extensionName, VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME) == 0;
		ray_extensions += SDL_strcmp(found[i].extensionName, VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME) == 0
			|| SDL_strcmp(found[i].extensionName, VK_KHR_RAY_QUERY_EXTENSION_NAME) == 0
			|| SDL_strcmp(found[i].extensionName, VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME) == 0 ? 1 : 0;
	}
	SDL_free(found);
	// The shading rate a pipeline is drawn with, where the card has it
	// (asked of the card apart, then turned on at the end of the chain)
	vk->shading_rate = false;
	if (rate_extension && swapchain && SDL_getenv("POTOP_NO_SHADING_RATE") == NULL)
	{
		VkPhysicalDeviceFragmentShadingRateFeaturesKHR rate_supported = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_FEATURES_KHR };
		VkPhysicalDeviceFeatures2 asked = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &rate_supported };

		vkGetPhysicalDeviceFeatures2(vk->physical, &asked);
		vk->shading_rate = rate_supported.pipelineFragmentShadingRate == VK_TRUE;
	}
	if (vk->shading_rate)
	{
		rate_features.pipelineFragmentShadingRate = VK_TRUE;
		features_11.pNext = &rate_features;
	}
	// The rays, where the card has all it takes and the texture table is
	// there to hold the scene's structure: acceleration structures (their
	// descriptor written while bound, as the table's others), ray query,
	// buffers' addresses
	vk->rays_wanted = false;
	if (ray_extensions == 3 && SDL_getenv("POTOP_NO_RAYS") == NULL)
	{
		VkPhysicalDeviceRayQueryFeaturesKHR query_supported = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_RAY_QUERY_FEATURES_KHR };
		VkPhysicalDeviceAccelerationStructureFeaturesKHR structure_supported =
			{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_FEATURES_KHR, &query_supported };
		VkPhysicalDeviceFeatures2 asked = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, &structure_supported };
		VkPhysicalDeviceAccelerationStructurePropertiesKHR structure_properties =
			{ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_ACCELERATION_STRUCTURE_PROPERTIES_KHR };
		VkPhysicalDeviceProperties2 asked_properties = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2, &structure_properties };

		vkGetPhysicalDeviceFeatures2(vk->physical, &asked);
		vkGetPhysicalDeviceProperties2(vk->physical, &asked_properties);
		vk->rays_wanted = structure_supported.accelerationStructure == VK_TRUE
			&& structure_supported.descriptorBindingAccelerationStructureUpdateAfterBind == VK_TRUE && query_supported.rayQuery == VK_TRUE
			&& supported_12.bufferDeviceAddress == VK_TRUE;
		vk->scratch_alignment = SDL_max(structure_properties.minAccelerationStructureScratchOffsetAlignment, 1u);
	}
	vk->buffer_addresses = vk->rays_wanted;
	if (vk->rays_wanted)
	{
		features_12.bufferDeviceAddress = VK_TRUE;
		structure_features.accelerationStructure = VK_TRUE;
		structure_features.descriptorBindingAccelerationStructureUpdateAfterBind = VK_TRUE;
		query_features.rayQuery = VK_TRUE;
		query_features.pNext = features_11.pNext;
		structure_features.pNext = &query_features;
		features_11.pNext = &structure_features;
	}
	if (swapchain)
	{
		extensions[extension_count++] = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
		if (vk->shading_rate)
		{
			extensions[extension_count++] = VK_KHR_FRAGMENT_SHADING_RATE_EXTENSION_NAME;
		}
	}
	if (vk->rays_wanted)
	{
		extensions[extension_count++] = VK_KHR_ACCELERATION_STRUCTURE_EXTENSION_NAME;
		extensions[extension_count++] = VK_KHR_RAY_QUERY_EXTENSION_NAME;
		extensions[extension_count++] = VK_KHR_DEFERRED_HOST_OPERATIONS_EXTENSION_NAME;
	}
	if (vk->memory_budget)
	{
		extensions[extension_count++] = VK_EXT_MEMORY_BUDGET_EXTENSION_NAME;
	}
	info.queueCreateInfoCount = vk->aside_separate ? 2 : 1;
	info.pQueueCreateInfos = queues;
	info.enabledExtensionCount = extension_count;
	info.ppEnabledExtensionNames = extensions;
	result = vkCreateDevice(vk->physical, &info, NULL, &vk->device);
	if (result != VK_SUCCESS)
	{
		return fail("no device", result);
	}
	if (vk->rays_wanted)
	{
		vk->create_structure = (PFN_vkCreateAccelerationStructureKHR)vkGetDeviceProcAddr(vk->device, "vkCreateAccelerationStructureKHR");
		vk->destroy_structure = (PFN_vkDestroyAccelerationStructureKHR)vkGetDeviceProcAddr(vk->device, "vkDestroyAccelerationStructureKHR");
		vk->structure_sizes = (PFN_vkGetAccelerationStructureBuildSizesKHR)vkGetDeviceProcAddr(vk->device, "vkGetAccelerationStructureBuildSizesKHR");
		vk->build_structures = (PFN_vkCmdBuildAccelerationStructuresKHR)vkGetDeviceProcAddr(vk->device, "vkCmdBuildAccelerationStructuresKHR");
		vk->structure_address = (PFN_vkGetAccelerationStructureDeviceAddressKHR)vkGetDeviceProcAddr(vk->device,
			"vkGetAccelerationStructureDeviceAddressKHR");
		if (vk->create_structure == NULL || vk->destroy_structure == NULL || vk->structure_sizes == NULL || vk->build_structures == NULL
			|| vk->structure_address == NULL)
		{
			vk->rays_wanted = false;
		}
	}
	if (vk->shading_rate)
	{
		PFN_vkGetPhysicalDeviceFragmentShadingRatesKHR rates_of = (PFN_vkGetPhysicalDeviceFragmentShadingRatesKHR)vkGetInstanceProcAddr(vk->instance,
			"vkGetPhysicalDeviceFragmentShadingRatesKHR");
		VkPhysicalDeviceFragmentShadingRateKHR rates[32];
		uint32_t rate_count = 32;

		vk->set_shading_rate = (PFN_vkCmdSetFragmentShadingRateKHR)vkGetDeviceProcAddr(vk->device, "vkCmdSetFragmentShadingRateKHR");
		vk->shading_rates = 1u;
		for (uint32_t i = 0; i < 32; i++)
		{
			rates[i] = (VkPhysicalDeviceFragmentShadingRateKHR){ .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FRAGMENT_SHADING_RATE_KHR };
		}
		if (rates_of != NULL && (rates_of(vk->physical, &rate_count, rates) == VK_SUCCESS || rate_count > 0))
		{
			for (uint32_t i = 0; i < rate_count && i < 32; i++)
			{
				uint32_t width = rates[i].fragmentSize.width;
				uint32_t height = rates[i].fragmentSize.height;

				if ((width == 1 || width == 2 || width == 4) && (height == 1 || height == 2 || height == 4)
					&& (rates[i].sampleCounts & VK_SAMPLE_COUNT_1_BIT) != 0)
				{
					vk->shading_rates |= 1u << ((width == 4 ? 2u : width - 1u) * 3u + (height == 4 ? 2u : height - 1u));
				}
			}
		}
		if (vk->set_shading_rate == NULL)
		{
			vk->shading_rate = false;
		}
		SDL_Log("Vulkan: the shading rate can be set a pass (blocks of 2 x 2 %s, of 4 x 4 %s)",
			(vk->shading_rates & (1u << 4)) != 0 ? "yes" : "no", (vk->shading_rates & (1u << 8)) != 0 ? "yes" : "no");
	}
	vkGetDeviceQueue(vk->device, vk->queue_family, 0, &vk->queue);
	vk->aside_queue = vk->queue;
	if (vk->aside_separate)
	{
		vkGetDeviceQueue(vk->device, vk->aside_family, 0, &vk->aside_queue);
		SDL_Log("Vulkan: a queue of its own for the work aside (family %u; the frames': family %u)", vk->aside_family, vk->queue_family);
	}
	else
	{
		SDL_Log("Vulkan: no queue that computes and does not draw: the work aside goes on the frames' queue");
	}
	return true;
}

static bool create_uniform_layouts(void)
{
	VkDescriptorPoolSize pool_size = { VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 16384 };
	VkDescriptorPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO };

	// A stage's blocks: one layout for each count of them, read by any stage
	for (uint32_t count = 0; count <= UNIFORM_SLOTS; count++)
	{
		VkDescriptorSetLayoutBinding bindings[UNIFORM_SLOTS];
		VkDescriptorSetLayoutCreateInfo info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };

		for (uint32_t i = 0; i < count; i++)
		{
			bindings[i].binding = i;
			bindings[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			bindings[i].descriptorCount = 1;
			bindings[i].stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;
			bindings[i].pImmutableSamplers = NULL;
		}
		info.bindingCount = count;
		info.pBindings = bindings;
		if (vkCreateDescriptorSetLayout(vk->device, &info, NULL, &vk->uniform_layouts[count]) != VK_SUCCESS)
		{
			return false;
		}
	}
	pool.maxSets = 4096;
	pool.poolSizeCount = 1;
	pool.pPoolSizes = &pool_size;
	return vkCreateDescriptorPool(vk->device, &pool, NULL, &vk->uniform_pool) == VK_SUCCESS;
}

// The texture table's layout, pool and set
static bool create_table(void)
{
	// (the textures, and the draws' records: backend_table_records; where
	// the rays are on, the scene's structure, read by the fragment
	// shaders, and by the compute ones as their set COMPUTE_TABLE_SET:
	// backend_table_rays)
	uint32_t binding_count = vk->rays_wanted ? 3u : 2u;
	VkDescriptorSetLayoutBinding bindings[3] =
	{
		{ 0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, TABLE_SLOTS, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
		{ 1, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, NULL },
		{ 2, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1, VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT, NULL },
	};
	VkDescriptorBindingFlags flags[3] =
	{
		VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT,
		VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT,
		VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT,
	};
	VkDescriptorSetLayoutBindingFlagsCreateInfo binding_flags = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO,
		NULL, binding_count, flags };
	VkDescriptorSetLayoutCreateInfo layout = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO, &binding_flags,
		VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT, binding_count, bindings };
	VkDescriptorPoolSize pool_sizes[3] = { { VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, TABLE_SLOTS }, { VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1 },
		{ VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1 } };
	VkDescriptorPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, NULL,
		VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT, 1, binding_count, pool_sizes };
	VkDescriptorSetAllocateInfo allocate = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO };

	if (vkCreateDescriptorSetLayout(vk->device, &layout, NULL, &vk->table_layout) != VK_SUCCESS)
	{
		vk->table_layout = VK_NULL_HANDLE;
		SDL_SetError("Vulkan: no layout for the texture table");
		return false;
	}
	if (vkCreateDescriptorPool(vk->device, &pool, NULL, &vk->table_pool) != VK_SUCCESS)
	{
		vk->table_pool = VK_NULL_HANDLE;
		SDL_SetError("Vulkan: no pool for the texture table");
		return false;
	}
	allocate.descriptorPool = vk->table_pool;
	allocate.descriptorSetCount = 1;
	allocate.pSetLayouts = &vk->table_layout;
	if (vkAllocateDescriptorSets(vk->device, &allocate, &vk->table_set) != VK_SUCCESS)
	{
		SDL_SetError("Vulkan: no room for the texture table");
		return false;
	}
	vk->rays = vk->rays_wanted;
	return true;
}

Uint32 backend_table_slots(SDL_GPUDevice *device)
{
	return TABLE_SLOTS;
}

Uint32 backend_table_take(SDL_GPUDevice *device, Uint32 count)
{
	uint64_t oldest;
	uint32_t run = 0;

	if (count == 0 || count > TABLE_SLOTS)
	{
		return SDL_MAX_UINT32;
	}
	oldest = oldest_sequence_in_use();
	// (from where the last ones were taken on, then from the table's start:
	// a run does not go round its end)
	for (int round = 0; round < 2; round++)
	{
		uint32_t first = round == 0 ? device->table_rover : 0;
		uint32_t last = round == 0 ? TABLE_SLOTS : SDL_min(device->table_rover + count - 1, (uint32_t)TABLE_SLOTS);

		run = 0;
		for (uint32_t slot = first; slot < last; slot++)
		{
			// (one given back stays empty while what was recorded with it
			// runs)
			if (device->table_used[slot] || device->table_free_after[slot] >= oldest)
			{
				run = 0;
				continue;
			}
			if (++run == count)
			{
				uint32_t taken = slot + 1 - count;

				SDL_memset(device->table_used + taken, 1, count);
				device->table_rover = (slot + 1) % TABLE_SLOTS;
				return taken;
			}
		}
	}
	return SDL_MAX_UINT32;
}

bool backend_table_write(SDL_GPUDevice *device, Uint32 slot, SDL_GPUTexture *texture, SDL_GPUSampler *sampler)
{
	VkDescriptorImageInfo image = { sampler->sampler, texture->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL };
	VkWriteDescriptorSet write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };

	// (only what rests readable by a shader: a slot is read with no pass
	// told of it, nothing moves its texture there)
	if (slot >= TABLE_SLOTS || !device->table_used[slot] || texture->resting != VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL)
	{
		return false;
	}
	write.dstSet = device->table_set;
	write.dstBinding = 0;
	write.dstArrayElement = slot;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
	write.pImageInfo = &image;
	vkUpdateDescriptorSets(device->device, 1, &write, 0, NULL);
	return true;
}

void backend_table_give_back(SDL_GPUDevice *device, Uint32 first, Uint32 count)
{
	for (uint32_t slot = first; slot < TABLE_SLOTS && slot - first < count; slot++)
	{
		if (device->table_used[slot])
		{
			device->table_used[slot] = 0;
			device->table_free_after[slot] = device->sequence_counter;
		}
	}
}

void backend_table_records(SDL_GPUDevice *device, SDL_GPUBuffer *buffer)
{
	VkDescriptorBufferInfo info = { buffer != NULL ? buffer->buffer : VK_NULL_HANDLE, 0, VK_WHOLE_SIZE };
	VkWriteDescriptorSet write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET };

	if (buffer == NULL)
	{
		return;
	}
	// (what was sent and has not run yet reads the one before: let it run.
	// Another buffer is a rare thing: more draws than there was room for)
	vkDeviceWaitIdle(device->device);
	write.dstSet = device->table_set;
	write.dstBinding = 1;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
	write.pBufferInfo = &info;
	vkUpdateDescriptorSets(device->device, 1, &write, 0, NULL);
}

void backend_push_draw_word(SDL_GPURenderPass *render_pass, Uint32 word)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	if (command_buffer->graphics_pipeline != NULL)
	{
		vkCmdPushConstants(command_buffer->commands, command_buffer->graphics_pipeline->layout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT,
			0, sizeof(word), &word);
	}
}

SDL_GPUDevice *backend_create_device(bool debug_mode)
{
	if (vk != NULL)
	{
		SDL_SetError("Vulkan: one device at a time");
		return NULL;
	}
	if (!SDL_Vulkan_LoadLibrary(NULL))
	{
		// (no window system that does Vulkan: still tried, for the tests
		// that draw into textures alone)
		SDL_ClearError();
	}
	vk = SDL_calloc(1, sizeof(*vk));
	if (vk == NULL)
	{
		return NULL;
	}
	vk->frames_in_flight = 2;
	vk->present_mode = VK_PRESENT_MODE_FIFO_KHR;
	if (!create_instance(debug_mode) || !choose_physical_device() || !create_logical_device() || !create_uniform_layouts())
	{
		backend_destroy_device(vk);
		return NULL;
	}
	if (vk->timestamp_bits > 0 && vk->properties.limits.timestampPeriod > 0.0f)
	{
		VkQueryPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };

		pool.queryType = VK_QUERY_TYPE_TIMESTAMP;
		pool.queryCount = TIMESTAMP_SLOTS * TIMESTAMP_FRAMES;
		if (vkCreateQueryPool(vk->device, &pool, NULL, &vk->timestamp_pool) != VK_SUCCESS)
		{
			vk->timestamp_pool = VK_NULL_HANDLE;
		}
	}
	{
		VkQueryPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };

		pool.queryType = VK_QUERY_TYPE_OCCLUSION;
		pool.queryCount = OCCLUSION_SLOTS * OCCLUSION_FRAMES;
		if (vkCreateQueryPool(vk->device, &pool, NULL, &vk->occlusion_pool) != VK_SUCCESS)
		{
			vk->occlusion_pool = VK_NULL_HANDLE;
		}
	}
	if (vk->statistics_supported)
	{
		VkQueryPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_QUERY_POOL_CREATE_INFO };

		pool.queryType = VK_QUERY_TYPE_PIPELINE_STATISTICS;
		pool.queryCount = STATISTICS_SLOTS * STATISTICS_FRAMES;
		pool.pipelineStatistics = STATISTICS_FLAGS;
		if (vkCreateQueryPool(vk->device, &pool, NULL, &vk->statistics_pool) != VK_SUCCESS)
		{
			vk->statistics_pool = VK_NULL_HANDLE;
		}
	}
	// What a slot nothing was bound to reads: a texel, a few bytes
	{
		SDL_GPUTextureCreateInfo texture = { SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, 1, 1,
			1, 1, SDL_GPU_SAMPLECOUNT_1, 0 };
		SDL_GPUSamplerCreateInfo sampler;
		SDL_GPUBufferCreateInfo buffer = { SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, 256, 0 };

		SDL_zero(sampler);
		// (read by whichever queue's pass left a slot unbound)
		vk->share_new = true;
		vk->nothing_texture = backend_create_texture(vk, &texture);
		vk->share_new = false;
		vk->nothing_sampler = backend_create_sampler(vk, &sampler);
		vk->nothing_buffer = backend_create_buffer(vk, &buffer);
		if (vk->nothing_texture == NULL || vk->nothing_sampler == NULL || vk->nothing_buffer == NULL)
		{
			backend_destroy_device(vk);
			return NULL;
		}
	}
	if (!create_table())
	{
		backend_destroy_device(vk);
		return NULL;
	}
	SDL_Log("Vulkan: %s%s%s", vk->properties.deviceName, vk->debug ? ", validated" : "", vk->rays ? ", rays" : "");
	return vk;
}

const char *backend_get_device_driver(SDL_GPUDevice *device)
{
	return "vulkan";
}

bool backend_texture_supports_format(SDL_GPUDevice *device, SDL_GPUTextureFormat format, SDL_GPUTextureType type, SDL_GPUTextureUsageFlags usage)
{
	VkFormat vulkan = vulkan_format(format);
	VkImageUsageFlags flags = 0;
	VkImageFormatProperties properties;

	if (vulkan == VK_FORMAT_UNDEFINED)
	{
		return false;
	}
	if ((usage & SDL_GPU_TEXTUREUSAGE_SAMPLER) != 0)
	{
		flags |= VK_IMAGE_USAGE_SAMPLED_BIT;
	}
	if ((usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) != 0)
	{
		flags |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	}
	if ((usage & SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) != 0)
	{
		flags |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
	}
	if ((usage & (SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE)) != 0)
	{
		flags |= VK_IMAGE_USAGE_STORAGE_BIT;
	}
	if ((usage & (SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ)) != 0)
	{
		flags |= VK_IMAGE_USAGE_SAMPLED_BIT;
	}
	return vkGetPhysicalDeviceImageFormatProperties(device->physical, vulkan, type == SDL_GPU_TEXTURETYPE_3D ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D,
		VK_IMAGE_TILING_OPTIMAL, flags, 0, &properties) == VK_SUCCESS;
}

bool backend_texture_supports_sample_count(SDL_GPUDevice *device, SDL_GPUTextureFormat format, SDL_GPUSampleCount sample_count)
{
	VkSampleCountFlags counts = format_aspect(vulkan_format(format)) == VK_IMAGE_ASPECT_COLOR_BIT
		? device->properties.limits.framebufferColorSampleCounts : device->properties.limits.framebufferDepthSampleCounts;

	return (counts & (VkSampleCountFlags)vulkan_samples(sample_count)) != 0;
}

Uint32 backend_calculate_texture_format_size(SDL_GPUTextureFormat format, Uint32 width, Uint32 height, Uint32 depth_or_layer_count)
{
	// (arithmetic on the format alone: SDL's own, no device of its in it)
	return SDL_CalculateGPUTextureFormatSize(format, width, height, depth_or_layer_count);
}

// Samplers

SDL_GPUSampler *backend_create_sampler(SDL_GPUDevice *device, const SDL_GPUSamplerCreateInfo *createinfo)
{
	VkSamplerCreateInfo info = { .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO };
	SDL_GPUSampler *sampler = SDL_calloc(1, sizeof(*sampler));
	VkSamplerAddressMode modes[3] = { VK_SAMPLER_ADDRESS_MODE_REPEAT, VK_SAMPLER_ADDRESS_MODE_MIRRORED_REPEAT, VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE };

	info.magFilter = createinfo->mag_filter == SDL_GPU_FILTER_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	info.minFilter = createinfo->min_filter == SDL_GPU_FILTER_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST;
	info.mipmapMode = createinfo->mipmap_mode == SDL_GPU_SAMPLERMIPMAPMODE_LINEAR ? VK_SAMPLER_MIPMAP_MODE_LINEAR : VK_SAMPLER_MIPMAP_MODE_NEAREST;
	info.addressModeU = modes[createinfo->address_mode_u];
	info.addressModeV = modes[createinfo->address_mode_v];
	info.addressModeW = modes[createinfo->address_mode_w];
	info.mipLodBias = createinfo->mip_lod_bias;
	info.anisotropyEnable = createinfo->enable_anisotropy;
	info.maxAnisotropy = SDL_min(createinfo->max_anisotropy, device->properties.limits.maxSamplerAnisotropy);
	info.compareEnable = createinfo->enable_compare;
	info.compareOp = vulkan_compare(createinfo->compare_op);
	info.minLod = createinfo->min_lod;
	info.maxLod = createinfo->max_lod;
	info.borderColor = VK_BORDER_COLOR_FLOAT_TRANSPARENT_BLACK;
	if (sampler == NULL || vkCreateSampler(device->device, &info, NULL, &sampler->sampler) != VK_SUCCESS)
	{
		SDL_free(sampler);
		SDL_SetError("Vulkan: no sampler");
		return NULL;
	}
	return sampler;
}

static void destroy_sampler(void *object)
{
	SDL_GPUSampler *sampler = object;

	vkDestroySampler(vk->device, sampler->sampler, NULL);
	SDL_free(sampler);
}

void backend_release_sampler(SDL_GPUDevice *device, SDL_GPUSampler *sampler)
{
	doom(destroy_sampler, sampler);
}

// Textures

// Where a texture rests between uses, by what it was made for
static VkImageLayout resting_layout(SDL_GPUTextureUsageFlags usage)
{
	if ((usage & (SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ)) != 0)
	{
		return VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
	}
	if ((usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) != 0)
	{
		return VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
	}
	if ((usage & SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) != 0)
	{
		return VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
	}
	return VK_IMAGE_LAYOUT_GENERAL;
}

// What a layout is used by: when, and how (for the barriers around it)
static void layout_use(VkImageLayout layout, VkPipelineStageFlags2 *stages, VkAccessFlags2 *access)
{
	switch (layout)
	{
		case VK_IMAGE_LAYOUT_UNDEFINED:
			// (the stage a frame waits for the window's picture at: a
			// picture just had is moved out of this layout after that wait)
			*stages = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
			*access = 0;
			break;
		case VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL:
			*stages = VK_PIPELINE_STAGE_2_ALL_GRAPHICS_BIT | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
			*access = VK_ACCESS_2_SHADER_READ_BIT;
			break;
		case VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL:
			*stages = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
			*access = VK_ACCESS_2_COLOR_ATTACHMENT_READ_BIT | VK_ACCESS_2_COLOR_ATTACHMENT_WRITE_BIT;
			break;
		case VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL:
			*stages = VK_PIPELINE_STAGE_2_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_2_LATE_FRAGMENT_TESTS_BIT;
			*access = VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_READ_BIT | VK_ACCESS_2_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
			break;
		case VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL:
			*stages = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
			*access = VK_ACCESS_2_TRANSFER_READ_BIT;
			break;
		case VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL:
			*stages = VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT;
			*access = VK_ACCESS_2_TRANSFER_WRITE_BIT;
			break;
		case VK_IMAGE_LAYOUT_PRESENT_SRC_KHR:
			*stages = VK_PIPELINE_STAGE_2_COLOR_ATTACHMENT_OUTPUT_BIT;
			*access = 0;
			break;
		default:
			*stages = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
			*access = VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT;
			break;
	}
}

static void texture_move(SDL_GPUCommandBuffer *command_buffer, SDL_GPUTexture *texture, uint32_t level, uint32_t level_count, uint32_t layer,
	uint32_t layer_count, VkImageLayout from, VkImageLayout to)
{
	VkImageMemoryBarrier2 barrier = { .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2 };
	VkDependencyInfo dependency = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO };

	// (from a layout to the same: what was done to it before waited for,
	// as a target drawn into by one pass after another)
	layout_use(from, &barrier.srcStageMask, &barrier.srcAccessMask);
	layout_use(to, &barrier.dstStageMask, &barrier.dstAccessMask);
	barrier.oldLayout = from;
	barrier.newLayout = to;
	barrier.srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
	barrier.image = texture->image;
	barrier.subresourceRange.aspectMask = texture->aspect;
	barrier.subresourceRange.baseMipLevel = level;
	barrier.subresourceRange.levelCount = level_count;
	barrier.subresourceRange.baseArrayLayer = texture->type == SDL_GPU_TEXTURETYPE_3D ? 0 : layer;
	barrier.subresourceRange.layerCount = texture->type == SDL_GPU_TEXTURETYPE_3D ? 1 : layer_count;
	dependency.imageMemoryBarrierCount = 1;
	dependency.pImageMemoryBarriers = &barrier;
	vkCmdPipelineBarrier2(command_buffer->commands, &dependency);
}

// The buffers written so far are whole before what follows reads or writes
// one. Asked by everything that may read a buffer; costs a barrier only
// when something wrote one since the last (a compute pass, a copy): the
// draws of a frame's render passes, one after another, wait for nothing.
// Textures need none of this: each is moved between layouts around its
// uses, which waits for what was done to it
static void wait_for_buffers(SDL_GPUCommandBuffer *command_buffer)
{
	VkMemoryBarrier2 barrier = { .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2 };
	VkDependencyInfo dependency = { .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO };

	barrier.srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT;
	barrier.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
	barrier.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
	// (side by side: what was written is still to be waited for, by the
	// first that comes after)
	if (!command_buffer->buffers_written || command_buffer->side_by_side)
	{
		return;
	}
	command_buffer->buffers_written = false;
	dependency.memoryBarrierCount = 1;
	dependency.pMemoryBarriers = &barrier;
	vkCmdPipelineBarrier2(command_buffer->commands, &dependency);
}

static VkImageView make_view(SDL_GPUTexture *texture, uint32_t level, uint32_t level_count, uint32_t layer, uint32_t layer_count, bool whole)
{
	VkImageViewCreateInfo info = { .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO };
	VkImageView view = VK_NULL_HANDLE;

	info.image = texture->image;
	info.viewType = texture->type == SDL_GPU_TEXTURETYPE_3D ? VK_IMAGE_VIEW_TYPE_3D
		: (texture->type == SDL_GPU_TEXTURETYPE_2D_ARRAY && whole ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D);
	info.format = texture->format;
	// (a depth texture is sampled and drawn into by its depth)
	info.subresourceRange.aspectMask = (texture->aspect & VK_IMAGE_ASPECT_DEPTH_BIT) != 0 && whole ? VK_IMAGE_ASPECT_DEPTH_BIT : texture->aspect;
	info.subresourceRange.baseMipLevel = level;
	info.subresourceRange.levelCount = level_count;
	info.subresourceRange.baseArrayLayer = texture->type == SDL_GPU_TEXTURETYPE_3D ? 0 : layer;
	info.subresourceRange.layerCount = texture->type == SDL_GPU_TEXTURETYPE_3D ? 1 : layer_count;
	if (vkCreateImageView(vk->device, &info, NULL, &view) != VK_SUCCESS)
	{
		return VK_NULL_HANDLE;
	}
	return view;
}

// A level of a layer, to draw into or to write from a compute shader
static VkImageView texture_subview(SDL_GPUTexture *texture, uint32_t level, uint32_t layer)
{
	uint32_t layers = texture->type == SDL_GPU_TEXTURETYPE_3D ? 1 : texture->layers;
	uint32_t at = level * layers + (texture->type == SDL_GPU_TEXTURETYPE_3D ? 0 : layer);

	if (level >= texture->levels || (texture->type != SDL_GPU_TEXTURETYPE_3D && layer >= texture->layers))
	{
		return VK_NULL_HANDLE;
	}
	if (texture->subviews == NULL)
	{
		texture->subviews = SDL_calloc((size_t)texture->levels * layers, sizeof(VkImageView));
	}
	if (texture->subviews[at] == VK_NULL_HANDLE)
	{
		texture->subviews[at] = make_view(texture, level, 1, layer, 1, false);
	}
	return texture->subviews[at];
}

static void destroy_texture(void *object)
{
	SDL_GPUTexture *texture = object;
	uint32_t layers = texture->type == SDL_GPU_TEXTURETYPE_3D ? 1 : texture->layers;

	for (uint32_t i = 0; texture->subviews != NULL && i < texture->levels * layers; i++)
	{
		if (texture->subviews[i] != VK_NULL_HANDLE)
		{
			vkDestroyImageView(vk->device, texture->subviews[i], NULL);
		}
	}
	SDL_free(texture->subviews);
	texture->subviews = NULL;
	if (texture->view != VK_NULL_HANDLE)
	{
		vkDestroyImageView(vk->device, texture->view, NULL);
	}
	if (!texture->of_swapchain)
	{
		if (texture->image != VK_NULL_HANDLE)
		{
			vkDestroyImage(vk->device, texture->image, NULL);
		}
		memory_free(&texture->allocation);
		SDL_free(texture);
	}
}

static SDL_GPUCommandBuffer *setup_commands(void);

SDL_GPUTexture *backend_create_texture(SDL_GPUDevice *device, const SDL_GPUTextureCreateInfo *createinfo)
{
	VkImageCreateInfo info = { .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO };
	VkMemoryRequirements requirements;
	SDL_GPUTexture *texture = SDL_calloc(1, sizeof(*texture));
	bool volume = createinfo->type == SDL_GPU_TEXTURETYPE_3D;
	uint32_t shared_families[2] = { device->queue_family, device->aside_family };

	if (texture == NULL)
	{
		return NULL;
	}
	texture->format = vulkan_format(createinfo->format);
	texture->described_format = createinfo->format;
	texture->aspect = format_aspect(texture->format);
	texture->type = createinfo->type;
	texture->usage = createinfo->usage;
	texture->width = createinfo->width;
	texture->height = createinfo->height;
	texture->depth = volume ? createinfo->layer_count_or_depth : 1;
	texture->layers = volume ? 1 : SDL_max(createinfo->layer_count_or_depth, 1u);
	texture->levels = SDL_max(createinfo->num_levels, 1u);
	texture->samples = vulkan_samples(createinfo->sample_count);
	texture->resting = resting_layout(createinfo->usage);
	info.imageType = volume ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
	info.format = texture->format;
	info.extent.width = texture->width;
	info.extent.height = texture->height;
	info.extent.depth = texture->depth;
	info.mipLevels = texture->levels;
	info.arrayLayers = texture->layers;
	info.samples = texture->samples;
	info.tiling = VK_IMAGE_TILING_OPTIMAL;
	info.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT;
	if ((createinfo->usage & (SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_READ)) != 0)
	{
		info.usage |= VK_IMAGE_USAGE_SAMPLED_BIT;
	}
	if ((createinfo->usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) != 0)
	{
		info.usage |= VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
	}
	if ((createinfo->usage & SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) != 0)
	{
		info.usage |= VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
	}
	if ((createinfo->usage & (SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE)) != 0)
	{
		info.usage |= VK_IMAGE_USAGE_STORAGE_BIT;
	}
	if (texture->samples != VK_SAMPLE_COUNT_1_BIT)
	{
		// (a multisampled target is neither copied from nor into)
		info.usage &= ~(VkImageUsageFlags)(VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT);
	}
	// (one the work aside reads or writes too: both families')
	info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	if (device->aside_separate && device->share_new)
	{
		info.sharingMode = VK_SHARING_MODE_CONCURRENT;
		info.queueFamilyIndexCount = 2;
		info.pQueueFamilyIndices = shared_families;
	}
	info.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
	if (texture->format == VK_FORMAT_UNDEFINED || vkCreateImage(device->device, &info, NULL, &texture->image) != VK_SUCCESS)
	{
		SDL_free(texture);
		SDL_SetError("Vulkan: no texture of format %d, %u x %u", (int)createinfo->format, createinfo->width, createinfo->height);
		return NULL;
	}
	vkGetImageMemoryRequirements(device->device, texture->image, &requirements);
	if (!memory_allocate(&requirements, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, 0, true, &texture->allocation)
		|| vkBindImageMemory(device->device, texture->image, texture->allocation.block->memory, texture->allocation.offset) != VK_SUCCESS)
	{
		destroy_texture(texture);
		SDL_SetError("Vulkan: no memory for a texture of %u x %u", createinfo->width, createinfo->height);
		return NULL;
	}
	texture->view = make_view(texture, 0, texture->levels, 0, texture->layers, true);
	if (texture->view == VK_NULL_HANDLE)
	{
		destroy_texture(texture);
		SDL_SetError("Vulkan: no view of a texture");
		return NULL;
	}
	// Into its resting layout at once: every use finds it there
	{
		SDL_GPUCommandBuffer *setup = setup_commands();

		if (setup != NULL)
		{
			texture_move(setup, texture, 0, texture->levels, 0, texture->layers, VK_IMAGE_LAYOUT_UNDEFINED, texture->resting);
		}
	}
	return texture;
}

void backend_release_texture(SDL_GPUDevice *device, SDL_GPUTexture *texture)
{
	doom(destroy_texture, texture);
}

// Buffers

static void destroy_buffer(void *object)
{
	SDL_GPUBuffer *buffer = object;

	if (buffer->buffer != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(vk->device, buffer->buffer, NULL);
	}
	memory_free(&buffer->allocation);
	SDL_free(buffer);
}

// Whose memory a buffer is in: the card's; the CPU's to write (uploads, the
// pushed blocks: memory that is slow to read back); the CPU's to read
// (downloads: cached memory where the card has it, as SDL_GPU asks for its
// transfer buffers, or every byte read is a trip to uncached memory)
typedef enum
{
	BUFFER_ON_CARD = 0,
	BUFFER_WRITTEN_BY_CPU,
	BUFFER_READ_BY_CPU
} buffer_place_t;

static bool make_buffer(VkDeviceSize size, VkBufferUsageFlags usage, buffer_place_t place, VkBuffer *buffer_out, allocation_t *allocation)
{
	VkBufferCreateInfo info = { .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
	VkMemoryRequirements requirements;

	uint32_t shared_families[2] = { vk->queue_family, vk->aside_family };

	info.size = SDL_max(size, (VkDeviceSize)4);
	info.usage = usage;
	// (every buffer is both families', where the work aside has its own:
	// the blocks pushed, what a compute pass reads and writes)
	info.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
	if (vk->aside_separate)
	{
		info.sharingMode = VK_SHARING_MODE_CONCURRENT;
		info.queueFamilyIndexCount = 2;
		info.pQueueFamilyIndices = shared_families;
	}
	if (vkCreateBuffer(vk->device, &info, NULL, buffer_out) != VK_SUCCESS)
	{
		return false;
	}
	vkGetBufferMemoryRequirements(vk->device, *buffer_out, &requirements);
	if (!memory_allocate(&requirements, place != BUFFER_ON_CARD ? VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT
			: VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, place == BUFFER_READ_BY_CPU ? VK_MEMORY_PROPERTY_HOST_CACHED_BIT : 0, false, allocation)
		|| vkBindBufferMemory(vk->device, *buffer_out, allocation->block->memory, allocation->offset) != VK_SUCCESS)
	{
		vkDestroyBuffer(vk->device, *buffer_out, NULL);
		*buffer_out = VK_NULL_HANDLE;
		memory_free(allocation);
		return false;
	}
	return true;
}

SDL_GPUBuffer *backend_create_buffer(SDL_GPUDevice *device, const SDL_GPUBufferCreateInfo *createinfo)
{
	SDL_GPUBuffer *buffer = SDL_calloc(1, sizeof(*buffer));
	VkBufferUsageFlags usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;

	if (buffer == NULL)
	{
		return NULL;
	}
	if ((createinfo->usage & SDL_GPU_BUFFERUSAGE_VERTEX) != 0)
	{
		usage |= VK_BUFFER_USAGE_VERTEX_BUFFER_BIT;
	}
	if ((createinfo->usage & SDL_GPU_BUFFERUSAGE_INDEX) != 0)
	{
		usage |= VK_BUFFER_USAGE_INDEX_BUFFER_BIT;
	}
	if ((createinfo->usage & SDL_GPU_BUFFERUSAGE_INDIRECT) != 0)
	{
		usage |= VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT;
	}
	if ((createinfo->usage & (SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ
			| SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE)) != 0)
	{
		usage |= VK_BUFFER_USAGE_STORAGE_BUFFER_BIT;
	}
	// (vertices and indices the rays' structures can be built from)
	if (vk->buffer_addresses && (createinfo->usage & (SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_INDEX)) != 0)
	{
		usage |= VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
	}
	buffer->size = createinfo->size;
	if (!make_buffer(createinfo->size, usage, BUFFER_ON_CARD, &buffer->buffer, &buffer->allocation))
	{
		SDL_free(buffer);
		SDL_SetError("Vulkan: no buffer of %u bytes", createinfo->size);
		return NULL;
	}
	return buffer;
}

void backend_release_buffer(SDL_GPUDevice *device, SDL_GPUBuffer *buffer)
{
	doom(destroy_buffer, buffer);
}

// Transfer buffers

SDL_GPUTransferBuffer *backend_create_transfer_buffer(SDL_GPUDevice *device, const SDL_GPUTransferBufferCreateInfo *createinfo)
{
	SDL_GPUTransferBuffer *transfer = SDL_calloc(1, sizeof(*transfer));
	bool made;

	if (transfer == NULL)
	{
		return NULL;
	}
	transfer->size = createinfo->size;
	if (createinfo->usage == SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD)
	{
		transfer->upload_bytes = SDL_malloc(SDL_max(createinfo->size, 4u));
		made = transfer->upload_bytes != NULL;
	}
	else
	{
		made = make_buffer(transfer->size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, BUFFER_READ_BY_CPU, &transfer->buffer,
			&transfer->allocation);
	}
	if (!made)
	{
		SDL_free(transfer);
		SDL_SetError("Vulkan: no transfer buffer of %u bytes", createinfo->size);
		return NULL;
	}
	return transfer;
}

static void destroy_transfer(void *object)
{
	SDL_GPUTransferBuffer *transfer = object;

	if (transfer->buffer != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(vk->device, transfer->buffer, NULL);
		memory_free(&transfer->allocation);
	}
	SDL_free(transfer->upload_bytes);
	SDL_free(transfer);
}

void backend_release_transfer_buffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer)
{
	doom(destroy_transfer, transfer_buffer);
}

void *backend_map_transfer_buffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer, bool cycle)
{
	// (an upload's: nothing recorded reads this memory, so it is free to be
	// written again whether cycled or not)
	return transfer_buffer->upload_bytes != NULL ? (void *)transfer_buffer->upload_bytes : allocation_mapped(&transfer_buffer->allocation);
}

void backend_unmap_transfer_buffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer)
{
	// (its memory stays mapped)
}

// Shaders

SDL_GPUShader *backend_create_shader(SDL_GPUDevice *device, const SDL_GPUShaderCreateInfo *createinfo)
{
	VkShaderModuleCreateInfo info = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	SDL_GPUShader *shader = SDL_calloc(1, sizeof(*shader));

	info.codeSize = createinfo->code_size;
	info.pCode = (const uint32_t *)createinfo->code;
	if (shader == NULL || vkCreateShaderModule(device->device, &info, NULL, &shader->module) != VK_SUCCESS)
	{
		SDL_free(shader);
		SDL_SetError("Vulkan: the shader's code was refused");
		return NULL;
	}
	shader->stage = createinfo->stage;
	shader->samplers = createinfo->num_samplers;
	shader->storage_textures = createinfo->num_storage_textures;
	shader->storage_buffers = createinfo->num_storage_buffers;
	shader->uniform_buffers = createinfo->num_uniform_buffers;
	return shader;
}

static void destroy_shader(void *object)
{
	SDL_GPUShader *shader = object;

	vkDestroyShaderModule(vk->device, shader->module, NULL);
	SDL_free(shader);
}

void backend_release_shader(SDL_GPUDevice *device, SDL_GPUShader *shader)
{
	doom(destroy_shader, shader);
}

// Fences

static SDL_GPUFence *fence_take(void)
{
	VkFenceCreateInfo info = { .sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
	SDL_GPUFence *fence;

	if (vk->free_fence_count > 0)
	{
		fence = vk->free_fences[--vk->free_fence_count];
		vkResetFences(vk->device, 1, &fence->fence);
		fence->references = 1;
		return fence;
	}
	fence = SDL_calloc(1, sizeof(*fence));
	if (fence == NULL || vkCreateFence(vk->device, &info, NULL, &fence->fence) != VK_SUCCESS)
	{
		SDL_free(fence);
		return NULL;
	}
	fence->references = 1;
	return fence;
}

static void fence_drop(SDL_GPUFence *fence)
{
	if (fence == NULL || --fence->references > 0)
	{
		return;
	}
	if (vk->free_fence_count == vk->free_fence_capacity)
	{
		vk->free_fence_capacity = SDL_max(vk->free_fence_capacity * 2, 16);
		vk->free_fences = SDL_realloc(vk->free_fences, sizeof(SDL_GPUFence *) * (size_t)vk->free_fence_capacity);
	}
	vk->free_fences[vk->free_fence_count++] = fence;
}

bool backend_query_fence(SDL_GPUDevice *device, SDL_GPUFence *fence)
{
	return vkGetFenceStatus(device->device, fence->fence) == VK_SUCCESS;
}

void backend_release_fence(SDL_GPUDevice *device, SDL_GPUFence *fence)
{
	fence_drop(fence);
}

// Command buffers

// Those that have run: their memory taken back, and what was released
// while they could still use it destroyed
static void collect_finished(void)
{
	for (int i = 0; i < COMMAND_BUFFERS_MOST; i++)
	{
		SDL_GPUCommandBuffer *command_buffer = &vk->command_buffers[i];
		VkResult result;

		if (command_buffer->sequence == 0 || !command_buffer->submitted)
		{
			continue;
		}
		result = vkGetFenceStatus(vk->device, command_buffer->fence->fence);
		check_lost("a command buffer's fence", result);
		if (result != VK_SUCCESS)
		{
			continue;
		}
		vkResetCommandPool(vk->device, command_buffer->pool, 0);
		for (int pool = 0; pool < command_buffer->descriptor_pool_count; pool++)
		{
			vkResetDescriptorPool(vk->device, command_buffer->descriptor_pools[pool], 0);
		}
		command_buffer->descriptor_pool_used = 0;
		while (command_buffer->chunks != NULL)
		{
			uniform_chunk_t *chunk = command_buffer->chunks;

			command_buffer->chunks = chunk->next;
			chunk->used = 0;
			chunk->next = vk->free_chunks;
			vk->free_chunks = chunk;
		}
		while (command_buffer->upload_chunks != NULL)
		{
			upload_chunk_t *chunk = command_buffer->upload_chunks;

			command_buffer->upload_chunks = chunk->next;
			if (chunk->size == UPLOAD_CHUNK_BYTES)
			{
				chunk->used = 0;
				chunk->next = vk->free_upload_chunks;
				vk->free_upload_chunks = chunk;
			}
			else
			{
				// (one made for a large upload: not kept)
				vkDestroyBuffer(vk->device, chunk->buffer, NULL);
				memory_free(&chunk->allocation);
				SDL_free(chunk);
			}
		}
		fence_drop(command_buffer->fence);
		command_buffer->fence = NULL;
		command_buffer->submitted = false;
		command_buffer->sequence = 0;
	}
	destroy_doomed(false);
}

// A command buffer for a queue family's queue: one not in use whose pool
// is of that family, or has none yet; else one of the other family's, its
// pool made again
static SDL_GPUCommandBuffer *acquire_for_family(uint32_t family)
{
	VkCommandBufferBeginInfo begin = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
	SDL_GPUCommandBuffer *command_buffer = NULL;
	SDL_GPUCommandBuffer *other = NULL;

	collect_finished();
	for (int i = 0; i < COMMAND_BUFFERS_MOST && command_buffer == NULL; i++)
	{
		if (vk->command_buffers[i].sequence != 0)
		{
			continue;
		}
		if (vk->command_buffers[i].pool == VK_NULL_HANDLE || vk->command_buffers[i].pool_family == family)
		{
			command_buffer = &vk->command_buffers[i];
		}
		else if (other == NULL)
		{
			other = &vk->command_buffers[i];
		}
	}
	if (command_buffer == NULL && other != NULL)
	{
		vkDestroyCommandPool(vk->device, other->pool, NULL);
		other->pool = VK_NULL_HANDLE;
		command_buffer = other;
	}
	if (command_buffer == NULL)
	{
		// (all of them still to run: the oldest waited for)
		check_lost("its queue waited for", vkQueueWaitIdle(vk->queue));
		if (vk->aside_separate)
		{
			vkQueueWaitIdle(vk->aside_queue);
		}
		collect_finished();
		return acquire_for_family(family);
	}
	if (command_buffer->pool == VK_NULL_HANDLE)
	{
		VkCommandPoolCreateInfo pool = { .sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, NULL, 0, family };
		VkCommandBufferAllocateInfo allocate = { .sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };

		command_buffer->pool_family = family;
		if (vkCreateCommandPool(vk->device, &pool, NULL, &command_buffer->pool) != VK_SUCCESS)
		{
			return NULL;
		}
		allocate.commandPool = command_buffer->pool;
		allocate.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
		allocate.commandBufferCount = 1;
		if (vkAllocateCommandBuffers(vk->device, &allocate, &command_buffer->commands) != VK_SUCCESS)
		{
			return NULL;
		}
	}
	begin.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
	vkBeginCommandBuffer(command_buffer->commands, &begin);
	command_buffer->sequence = ++vk->sequence_counter;
	command_buffer->submitted = false;
	command_buffer->presents = false;
	command_buffer->graphics_pipeline = NULL;
	command_buffer->compute_pipeline = NULL;
	command_buffer->pass_texture_count = 0;
	command_buffer->buffers_written = false;
	command_buffer->side_by_side = false;
	SDL_zeroa(command_buffer->uniform_size);
	SDL_zeroa(command_buffer->uniform_offset);
	return command_buffer;
}

SDL_GPUCommandBuffer *backend_acquire_command_buffer(SDL_GPUDevice *device)
{
	return acquire_for_family(device->queue_family);
}

// The work aside's (gpu.h, gpu_aside_begin): for the queue of its own
// where there is one, submitted as any other (it goes to its queue, after
// what the frames' queue was given before it: submit_aside)
SDL_GPUCommandBuffer *backend_acquire_aside_command_buffer(SDL_GPUDevice *device)
{
	return acquire_for_family(device->aside_family);
}

bool backend_aside_separate(SDL_GPUDevice *device)
{
	return device->aside_separate;
}

void backend_share_new_textures(SDL_GPUDevice *device, bool shared)
{
	device->share_new = shared;
}

// The backend's own commands: what must have run before anything recorded
// by the layer can (a new texture into its resting layout). Sent ahead of
// every command buffer submitted
static SDL_GPUCommandBuffer *setup_buffer;

static SDL_GPUCommandBuffer *setup_commands(void)
{
	if (setup_buffer == NULL)
	{
		setup_buffer = backend_acquire_command_buffer(vk);
	}
	return setup_buffer;
}

static bool submit(SDL_GPUCommandBuffer *command_buffer, VkSemaphore wait, VkSemaphore signal)
{
	VkSubmitInfo info = { .sType = VK_STRUCTURE_TYPE_SUBMIT_INFO };
	// (the work aside's: its queue, and all of it waits for what it waits for)
	bool aside = vk->aside_separate && command_buffer->pool_family == vk->aside_family;
	VkPipelineStageFlags wait_stage = aside ? VK_PIPELINE_STAGE_ALL_COMMANDS_BIT : VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
	VkResult result;

	vkEndCommandBuffer(command_buffer->commands);
	command_buffer->fence = fence_take();
	if (command_buffer->fence == NULL)
	{
		command_buffer->sequence = 0;
		return false;
	}
	info.commandBufferCount = 1;
	info.pCommandBuffers = &command_buffer->commands;
	if (wait != VK_NULL_HANDLE)
	{
		info.waitSemaphoreCount = 1;
		info.pWaitSemaphores = &wait;
		info.pWaitDstStageMask = &wait_stage;
	}
	if (signal != VK_NULL_HANDLE)
	{
		info.signalSemaphoreCount = 1;
		info.pSignalSemaphores = &signal;
	}
	result = vkQueueSubmit(aside ? vk->aside_queue : vk->queue, 1, &info, command_buffer->fence->fence);
	check_lost("work sent to it", result);
	command_buffer->submitted = true;
	if (result != VK_SUCCESS)
	{
		// (nothing will signal its fence: taken back at once)
		fence_drop(command_buffer->fence);
		command_buffer->fence = NULL;
		command_buffer->submitted = false;
		command_buffer->sequence = 0;
		return fail("a command buffer was refused", result);
	}
	return true;
}

static void submit_setup(void)
{
	if (setup_buffer != NULL)
	{
		SDL_GPUCommandBuffer *setup = setup_buffer;

		setup_buffer = NULL;
		submit(setup, VK_NULL_HANDLE, VK_NULL_HANDLE);
	}
}

static bool create_swapchain(void);

static void destroy_semaphore(void *object)
{
	VkSemaphore semaphore = (VkSemaphore)(uintptr_t)object;

	vkDestroySemaphore(vk->device, semaphore, NULL);
}

// The work aside sent to its own queue. Nothing orders the two queues, and
// it reads what the frames' queue was given before it (a new texture's
// first layout in the setup commands, what earlier frames wrote): so a
// command buffer goes to the frames' queue first, the setup one or an
// empty one, and the work waits for it to have run. What the frame being
// recorded writes is not waited for: not for the work aside to read
static bool submit_aside(SDL_GPUCommandBuffer *command_buffer)
{
	VkSemaphoreCreateInfo info = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	SDL_GPUCommandBuffer *gate = setup_buffer != NULL ? setup_buffer : backend_acquire_command_buffer(vk);
	VkSemaphore gate_run = VK_NULL_HANDLE;
	bool sent;

	setup_buffer = NULL;
	if (gate == NULL || vkCreateSemaphore(vk->device, &info, NULL, &gate_run) != VK_SUCCESS)
	{
		// (no gate: after everything the frames' queue has, the slow way)
		if (gate != NULL)
		{
			submit(gate, VK_NULL_HANDLE, VK_NULL_HANDLE);
		}
		vkQueueWaitIdle(vk->queue);
		return submit(command_buffer, VK_NULL_HANDLE, VK_NULL_HANDLE);
	}
	if (!submit(gate, VK_NULL_HANDLE, gate_run))
	{
		vkDestroySemaphore(vk->device, gate_run, NULL);
		command_buffer->sequence = 0;
		return false;
	}
	sent = submit(command_buffer, gate_run, VK_NULL_HANDLE);
	// (the semaphore: gone once both have run)
	doom(destroy_semaphore, (void *)(uintptr_t)gate_run);
	return sent;
}

SDL_GPUFence *backend_submit_command_buffer_and_acquire_fence(SDL_GPUCommandBuffer *command_buffer)
{
	SDL_GPUFence *fence;

	if (vk->aside_separate && command_buffer->pool_family == vk->aside_family)
	{
		if (!submit_aside(command_buffer))
		{
			return NULL;
		}
		fence = command_buffer->fence;
		fence->references++;
		return fence;
	}
	submit_setup();
	if (command_buffer->presents)
	{
		VkPresentInfoKHR present = { .sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
		uint32_t image = command_buffer->swapchain_image;
		uint32_t turn = vk->frame_turn % vk->frames_in_flight;
		VkSemaphore ready = vk->image_ready[(vk->semaphore_turn + SWAPCHAIN_IMAGES_MOST - 1) % SWAPCHAIN_IMAGES_MOST];
		VkResult result;

		if (!submit(command_buffer, ready, vk->image_drawn[image]))
		{
			return NULL;
		}
		present.waitSemaphoreCount = 1;
		present.pWaitSemaphores = &vk->image_drawn[image];
		present.swapchainCount = 1;
		present.pSwapchains = &vk->swapchain;
		present.pImageIndices = &image;
		result = vkQueuePresentKHR(vk->queue, &present);
		check_lost("the picture shown", result);
		vk->frames_shown++;
		if (result == VK_ERROR_OUT_OF_DATE_KHR || result == VK_SUBOPTIMAL_KHR)
		{
			vk->swapchain_stale = true;
		}
		// (no more than the frames allowed in flight: the next frame that
		// wants the window's picture waits for this one's turn's fence)
		fence_drop(vk->frame_fences[turn]);
		vk->frame_fences[turn] = command_buffer->fence;
		command_buffer->fence->references++;
		vk->frame_turn++;
	}
	else if (!submit(command_buffer, VK_NULL_HANDLE, VK_NULL_HANDLE))
	{
		return NULL;
	}
	fence = command_buffer->fence;
	fence->references++;
	return fence;
}

bool backend_submit_command_buffer(SDL_GPUCommandBuffer *command_buffer)
{
	SDL_GPUFence *fence = backend_submit_command_buffer_and_acquire_fence(command_buffer);

	if (fence == NULL)
	{
		return false;
	}
	fence_drop(fence);
	return true;
}

bool backend_wait_for_fences(SDL_GPUDevice *device, bool wait_all, SDL_GPUFence *const *fences, Uint32 num_fences)
{
	VkFence handles[8];
	uint32_t count = SDL_min(num_fences, 8u);

	for (uint32_t i = 0; i < count; i++)
	{
		handles[i] = fences[i]->fence;
	}
	if (count == 0 || wait_for_fences(count, handles, wait_all, "work waited for") != VK_SUCCESS)
	{
		return count == 0;
	}
	collect_finished();
	return true;
}

bool backend_wait_for_idle(SDL_GPUDevice *device)
{
	submit_setup();
	vkQueueWaitIdle(device->queue);
	if (device->aside_separate)
	{
		vkQueueWaitIdle(device->aside_queue);
	}
	collect_finished();
	return true;
}

// The window

static void destroy_swapchain_views(void)
{
	for (uint32_t i = 0; i < vk->swapchain_image_count; i++)
	{
		destroy_texture(&vk->swapchain_textures[i]);
		SDL_zero(vk->swapchain_textures[i]);
	}
	vk->swapchain_image_count = 0;
}

static bool create_swapchain(void)
{
	VkSurfaceCapabilitiesKHR capabilities;
	VkSurfaceFormatKHR formats[64];
	VkPresentModeKHR modes[16];
	uint32_t format_count = 64;
	uint32_t mode_count = 16;
	VkSwapchainCreateInfoKHR info = { .sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
	VkSwapchainKHR old = vk->swapchain;
	VkImage images[SWAPCHAIN_IMAGES_MOST];
	VkSurfaceFormatKHR chosen;
	int pixel_width = 0;
	int pixel_height = 0;
	VkResult result;

	vkDeviceWaitIdle(vk->device);
	collect_finished();
	destroy_swapchain_views();
	vk->swapchain_stale = false;
	if (vkGetPhysicalDeviceSurfaceCapabilitiesKHR(vk->physical, vk->surface, &capabilities) != VK_SUCCESS)
	{
		return false;
	}
	vkGetPhysicalDeviceSurfaceFormatsKHR(vk->physical, vk->surface, &format_count, formats);
	vkGetPhysicalDeviceSurfacePresentModesKHR(vk->physical, vk->surface, &mode_count, modes);
	if (format_count == 0)
	{
		return false;
	}
	chosen = formats[0];
	for (uint32_t i = 0; i < format_count; i++)
	{
		// (as SDL_GPU's plain window: eight bits, not encoded by the card)
		if (formats[i].format == VK_FORMAT_B8G8R8A8_UNORM && formats[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR)
		{
			chosen = formats[i];
		}
	}
	SDL_GetWindowSizeInPixels(vk->window, &pixel_width, &pixel_height);
	info.imageExtent = capabilities.currentExtent;
	if (capabilities.currentExtent.width == UINT32_MAX)
	{
		info.imageExtent.width = SDL_clamp((uint32_t)SDL_max(pixel_width, 0), capabilities.minImageExtent.width, capabilities.maxImageExtent.width);
		info.imageExtent.height = SDL_clamp((uint32_t)SDL_max(pixel_height, 0), capabilities.minImageExtent.height, capabilities.maxImageExtent.height);
	}
	vk->swapchain_width = info.imageExtent.width;
	vk->swapchain_height = info.imageExtent.height;
	vk->swapchain_format = chosen.format;
	if (info.imageExtent.width == 0 || info.imageExtent.height == 0)
	{
		// (minimized: none until it has a size again)
		if (old != VK_NULL_HANDLE)
		{
			vkDestroySwapchainKHR(vk->device, old, NULL);
		}
		vk->swapchain = VK_NULL_HANDLE;
		vk->swapchain_stale = true;
		return true;
	}
	info.surface = vk->surface;
	info.minImageCount = capabilities.minImageCount + 1;
	if (capabilities.maxImageCount != 0)
	{
		info.minImageCount = SDL_min(info.minImageCount, capabilities.maxImageCount);
	}
	info.minImageCount = SDL_min(info.minImageCount, (uint32_t)SWAPCHAIN_IMAGES_MOST);
	info.imageFormat = chosen.format;
	info.imageColorSpace = chosen.colorSpace;
	info.imageArrayLayers = 1;
	info.imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | (capabilities.supportedUsageFlags & (VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT));
	info.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
	info.preTransform = capabilities.currentTransform;
	info.compositeAlpha = (capabilities.supportedCompositeAlpha & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) != 0 ? VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR
		: VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
	info.presentMode = VK_PRESENT_MODE_FIFO_KHR;
	for (uint32_t i = 0; i < mode_count; i++)
	{
		if (modes[i] == vk->present_mode)
		{
			info.presentMode = vk->present_mode;
		}
	}
	info.clipped = VK_TRUE;
	info.oldSwapchain = old;
	result = vkCreateSwapchainKHR(vk->device, &info, NULL, &vk->swapchain);
	if (old != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(vk->device, old, NULL);
	}
	if (result != VK_SUCCESS)
	{
		vk->swapchain = VK_NULL_HANDLE;
		return fail("no swapchain", result);
	}
	vk->swapchain_image_count = SWAPCHAIN_IMAGES_MOST;
	if (vkGetSwapchainImagesKHR(vk->device, vk->swapchain, &vk->swapchain_image_count, images) < 0)
	{
		vk->swapchain_image_count = 0;
		return false;
	}
	for (uint32_t i = 0; i < vk->swapchain_image_count; i++)
	{
		SDL_GPUTexture *texture = &vk->swapchain_textures[i];

		SDL_zerop(texture);
		texture->image = images[i];
		texture->format = chosen.format;
		texture->described_format = sdl_format(chosen.format);
		texture->aspect = VK_IMAGE_ASPECT_COLOR_BIT;
		texture->type = SDL_GPU_TEXTURETYPE_2D;
		texture->usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET;
		texture->width = info.imageExtent.width;
		texture->height = info.imageExtent.height;
		texture->depth = 1;
		texture->layers = 1;
		texture->levels = 1;
		texture->samples = VK_SAMPLE_COUNT_1_BIT;
		texture->resting = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR;
		texture->of_swapchain = true;
		texture->view = make_view(texture, 0, 1, 0, 1, true);
	}
	return true;
}

bool backend_claim_window_for_device(SDL_GPUDevice *device, SDL_Window *window)
{
	VkSemaphoreCreateInfo semaphore = { .sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
	VkBool32 presents = VK_FALSE;

	if (!SDL_Vulkan_CreateSurface(window, device->instance, NULL, &device->surface))
	{
		return false;
	}
	vkGetPhysicalDeviceSurfaceSupportKHR(device->physical, device->queue_family, device->surface, &presents);
	if (!presents)
	{
		SDL_SetError("Vulkan: the card's queue cannot show pictures in this window");
		return false;
	}
	device->window = window;
	for (int i = 0; i < SWAPCHAIN_IMAGES_MOST; i++)
	{
		vkCreateSemaphore(device->device, &semaphore, NULL, &device->image_ready[i]);
		vkCreateSemaphore(device->device, &semaphore, NULL, &device->image_drawn[i]);
	}
	return create_swapchain();
}

void backend_release_window_from_device(SDL_GPUDevice *device, SDL_Window *window)
{
	if (device->window == NULL)
	{
		return;
	}
	backend_wait_for_idle(device);
	destroy_swapchain_views();
	if (device->swapchain != VK_NULL_HANDLE)
	{
		vkDestroySwapchainKHR(device->device, device->swapchain, NULL);
		device->swapchain = VK_NULL_HANDLE;
	}
	for (int i = 0; i < SWAPCHAIN_IMAGES_MOST; i++)
	{
		vkDestroySemaphore(device->device, device->image_ready[i], NULL);
		vkDestroySemaphore(device->device, device->image_drawn[i], NULL);
	}
	for (int i = 0; i < 4; i++)
	{
		fence_drop(device->frame_fences[i]);
		device->frame_fences[i] = NULL;
	}
	SDL_Vulkan_DestroySurface(device->instance, device->surface, NULL);
	device->surface = VK_NULL_HANDLE;
	device->window = NULL;
}

static VkPresentModeKHR vulkan_present_mode(SDL_GPUPresentMode mode)
{
	return mode == SDL_GPU_PRESENTMODE_IMMEDIATE ? VK_PRESENT_MODE_IMMEDIATE_KHR
		: (mode == SDL_GPU_PRESENTMODE_MAILBOX ? VK_PRESENT_MODE_MAILBOX_KHR : VK_PRESENT_MODE_FIFO_KHR);
}

bool backend_window_supports_present_mode(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUPresentMode present_mode)
{
	VkPresentModeKHR modes[16];
	uint32_t mode_count = 16;

	if (device->surface == VK_NULL_HANDLE || vkGetPhysicalDeviceSurfacePresentModesKHR(device->physical, device->surface, &mode_count, modes) < 0)
	{
		return false;
	}
	for (uint32_t i = 0; i < mode_count; i++)
	{
		if (modes[i] == vulkan_present_mode(present_mode))
		{
			return true;
		}
	}
	return false;
}

bool backend_set_swapchain_parameters(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUSwapchainComposition swapchain_composition,
	SDL_GPUPresentMode present_mode)
{
	if (!backend_window_supports_present_mode(device, window, present_mode))
	{
		SDL_SetError("Vulkan: the window cannot be shown that way");
		return false;
	}
	if (device->present_mode != vulkan_present_mode(present_mode))
	{
		device->present_mode = vulkan_present_mode(present_mode);
		device->swapchain_stale = true;
	}
	return true;
}

bool backend_set_allowed_frames_in_flight(SDL_GPUDevice *device, Uint32 allowed_frames_in_flight)
{
	backend_wait_for_idle(device);
	for (int i = 0; i < 4; i++)
	{
		fence_drop(device->frame_fences[i]);
		device->frame_fences[i] = NULL;
	}
	device->frames_in_flight = SDL_clamp(allowed_frames_in_flight, 1u, 3u);
	return true;
}

SDL_GPUTextureFormat backend_get_swapchain_texture_format(SDL_GPUDevice *device, SDL_Window *window)
{
	return sdl_format(device->swapchain_format);
}

bool backend_wait_and_acquire_swapchain_texture(SDL_GPUCommandBuffer *command_buffer, SDL_Window *window, SDL_GPUTexture **swapchain_texture,
	Uint32 *swapchain_texture_width, Uint32 *swapchain_texture_height)
{
	uint32_t turn = vk->frame_turn % vk->frames_in_flight;
	uint32_t image = 0;
	VkResult result;

	*swapchain_texture = NULL;
	if (swapchain_texture_width != NULL)
	{
		*swapchain_texture_width = 0;
	}
	if (swapchain_texture_height != NULL)
	{
		*swapchain_texture_height = 0;
	}
	if (vk->window == NULL || command_buffer->presents)
	{
		SDL_SetError("Vulkan: no window, or its picture asked for twice in a frame");
		return false;
	}
	// The frame that had this turn has run before another is begun
	if (vk->frame_fences[turn] != NULL)
	{
		wait_for_fences(1, &vk->frame_fences[turn]->fence, true, "the frame before");
		fence_drop(vk->frame_fences[turn]);
		vk->frame_fences[turn] = NULL;
	}
	for (int attempt = 0; attempt < 2; attempt++)
	{
		if ((vk->swapchain_stale || vk->swapchain == VK_NULL_HANDLE) && !create_swapchain())
		{
			return false;
		}
		if (vk->swapchain == VK_NULL_HANDLE)
		{
			// (minimized: nothing to draw into, and nothing wrong)
			return true;
		}
		result = vkAcquireNextImageKHR(vk->device, vk->swapchain, UINT64_MAX, vk->image_ready[vk->semaphore_turn], VK_NULL_HANDLE, &image);
		check_lost("the window's picture", result);
		if (result == VK_SUCCESS || result == VK_SUBOPTIMAL_KHR)
		{
			vk->swapchain_stale = result == VK_SUBOPTIMAL_KHR;
			vk->semaphore_turn = (vk->semaphore_turn + 1) % SWAPCHAIN_IMAGES_MOST;
			command_buffer->presents = true;
			command_buffer->swapchain_image = image;
			// (what it held is not wanted: drawn over whole)
			texture_move(command_buffer, &vk->swapchain_textures[image], 0, 1, 0, 1, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
			*swapchain_texture = &vk->swapchain_textures[image];
			if (swapchain_texture_width != NULL)
			{
				*swapchain_texture_width = vk->swapchain_width;
			}
			if (swapchain_texture_height != NULL)
			{
				*swapchain_texture_height = vk->swapchain_height;
			}
			return true;
		}
		vk->swapchain_stale = true;
	}
	return fail("the window's picture could not be had", result);
}

// The pushed blocks' memory and the sets taken at a draw

static uniform_chunk_t *chunk_take(SDL_GPUCommandBuffer *command_buffer)
{
	uniform_chunk_t *chunk = vk->free_chunks;

	if (chunk != NULL)
	{
		vk->free_chunks = chunk->next;
	}
	else
	{
		chunk = SDL_calloc(1, sizeof(*chunk));
		if (chunk == NULL || !make_buffer(UNIFORM_CHUNK_BYTES, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, BUFFER_WRITTEN_BY_CPU, &chunk->buffer, &chunk->allocation))
		{
			SDL_free(chunk);
			return NULL;
		}
		chunk->mapped = allocation_mapped(&chunk->allocation);
	}
	chunk->used = 0;
	chunk->next = command_buffer->chunks;
	command_buffer->chunks = chunk;
	return chunk;
}

// A chunk's set for a stage with count blocks (made once a chunk)
static VkDescriptorSet chunk_set(uniform_chunk_t *chunk, uint32_t count)
{
	if (chunk->sets[count] == VK_NULL_HANDLE)
	{
		VkDescriptorSetAllocateInfo allocate = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, NULL, vk->uniform_pool, 1, &vk->uniform_layouts[count] };
		VkDescriptorBufferInfo buffer = { chunk->buffer, 0, UNIFORM_RANGE_BYTES };
		VkWriteDescriptorSet writes[UNIFORM_SLOTS];

		if (vkAllocateDescriptorSets(vk->device, &allocate, &chunk->sets[count]) != VK_SUCCESS)
		{
			return VK_NULL_HANDLE;
		}
		for (uint32_t i = 0; i < count; i++)
		{
			SDL_zero(writes[i]);
			writes[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
			writes[i].dstSet = chunk->sets[count];
			writes[i].dstBinding = i;
			writes[i].descriptorCount = 1;
			writes[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC;
			writes[i].pBufferInfo = &buffer;
		}
		vkUpdateDescriptorSets(vk->device, count, writes, 0, NULL);
	}
	return chunk->sets[count];
}

// A block's bytes into the newest chunk
static void place_block(SDL_GPUCommandBuffer *command_buffer, stage_t stage, uint32_t slot, const void *data, uint32_t size)
{
	uniform_chunk_t *chunk = command_buffer->chunks;

	// (called for every draw that has numbers of its own: nothing here but
	// the copy)
	SDL_memcpy(chunk->mapped + chunk->used, data, size);
	command_buffer->uniform_size[stage][slot] = size;
	command_buffer->uniform_offset[stage][slot] = chunk->used;
	chunk->used += (size + vk->uniform_alignment - 1) & ~(vk->uniform_alignment - 1);
}

static void push_block(SDL_GPUCommandBuffer *command_buffer, stage_t stage, uint32_t slot, const void *data, uint32_t length)
{
	if (slot >= UNIFORM_SLOTS || length > UNIFORM_RANGE_BYTES)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Vulkan: a pushed block in slot %u of %u bytes (4 slots, 4096 bytes at most)", slot, length);
		return;
	}
	// (room for the block and for the whole range a shader may read past
	// its start)
	if (command_buffer->chunks == NULL || command_buffer->chunks->used + 2 * UNIFORM_RANGE_BYTES > UNIFORM_CHUNK_BYTES)
	{
		uniform_chunk_t *full = command_buffer->chunks;

		if (chunk_take(command_buffer) == NULL)
		{
			return;
		}
		// The blocks pushed before follow into the new chunk, copied from
		// the full one: a stage's set reads all of its blocks from one
		for (int other_stage = 0; other_stage < STAGE_COUNT; other_stage++)
		{
			for (uint32_t other = 0; other < UNIFORM_SLOTS; other++)
			{
				uint32_t size = command_buffer->uniform_size[other_stage][other];

				if (full != NULL && size > 0 && !(other_stage == (int)stage && other == slot))
				{
					place_block(command_buffer, (stage_t)other_stage, other,
						full->mapped + command_buffer->uniform_offset[other_stage][other], size);
				}
			}
			command_buffer->uniforms_changed[other_stage] = true;
		}
	}
	place_block(command_buffer, stage, slot, data, length);
	command_buffer->uniforms_changed[stage] = true;
}

void backend_push_vertex_uniform_data(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length)
{
	push_block(command_buffer, STAGE_VERTEX, slot_index, data, length);
}

void backend_push_fragment_uniform_data(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length)
{
	push_block(command_buffer, STAGE_FRAGMENT, slot_index, data, length);
}

void backend_push_compute_uniform_data(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length)
{
	push_block(command_buffer, STAGE_COMPUTE, slot_index, data, length);
}

static VkDescriptorSet take_set(SDL_GPUCommandBuffer *command_buffer, VkDescriptorSetLayout layout)
{
	for (;;)
	{
		VkDescriptorSet set = VK_NULL_HANDLE;

		if (command_buffer->descriptor_pool_used < command_buffer->descriptor_pool_count)
		{
			VkDescriptorSetAllocateInfo allocate = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, NULL,
				command_buffer->descriptor_pools[command_buffer->descriptor_pool_used], 1, &layout };

			if (vkAllocateDescriptorSets(vk->device, &allocate, &set) == VK_SUCCESS)
			{
				return set;
			}
			// (that pool is full: the next, or a new one)
			command_buffer->descriptor_pool_used++;
			continue;
		}
		{
			VkDescriptorPoolSize sizes[4] =
			{
				{ VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, DESCRIPTOR_POOL_SETS * 8 },
				{ VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, DESCRIPTOR_POOL_SETS },
				{ VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, DESCRIPTOR_POOL_SETS * 2 },
				{ VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, DESCRIPTOR_POOL_SETS * 4 },
			};
			VkDescriptorPoolCreateInfo info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, NULL, 0, DESCRIPTOR_POOL_SETS, 4, sizes };
			VkDescriptorPool *pools = SDL_realloc(command_buffer->descriptor_pools,
				sizeof(VkDescriptorPool) * (size_t)(command_buffer->descriptor_pool_count + 1));

			if (pools == NULL)
			{
				return VK_NULL_HANDLE;
			}
			command_buffer->descriptor_pools = pools;
			if (vkCreateDescriptorPool(vk->device, &info, NULL, &pools[command_buffer->descriptor_pool_count]) != VK_SUCCESS)
			{
				return VK_NULL_HANDLE;
			}
			command_buffer->descriptor_pool_count++;
		}
	}
}

// Pipelines

// A set's layout by what is in it (few of them: every shader with as many
// textures and buffers shares one)
static VkDescriptorSetLayout resource_layout(stage_t stage, bool written, uint32_t samplers, uint32_t storage_textures, uint32_t storage_buffers)
{
	VkDescriptorSetLayoutBinding bindings[SAMPLER_SLOTS + STORAGE_TEXTURE_SLOTS + STORAGE_BUFFER_SLOTS];
	VkDescriptorSetLayoutCreateInfo info = { .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO };
	VkShaderStageFlags stage_flags = stage == STAGE_VERTEX ? VK_SHADER_STAGE_VERTEX_BIT
		: (stage == STAGE_FRAGMENT ? VK_SHADER_STAGE_FRAGMENT_BIT : VK_SHADER_STAGE_COMPUTE_BIT);
	uint32_t count = 0;
	cached_layout_t *cached;

	for (int i = 0; i < vk->layout_count; i++)
	{
		cached = &vk->layouts[i];
		if (cached->stage == stage && cached->written == written && cached->samplers == samplers && cached->storage_textures == storage_textures
			&& cached->storage_buffers == storage_buffers)
		{
			return cached->layout;
		}
	}
	if (samplers > SAMPLER_SLOTS || storage_textures > STORAGE_TEXTURE_SLOTS || storage_buffers > STORAGE_BUFFER_SLOTS)
	{
		return VK_NULL_HANDLE;
	}
	for (uint32_t i = 0; i < samplers + storage_textures + storage_buffers; i++)
	{
		bindings[count].binding = count;
		bindings[count].descriptorType = i < samplers ? VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER
			: (i < samplers + storage_textures ? (written ? VK_DESCRIPTOR_TYPE_STORAGE_IMAGE : VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE)
				: VK_DESCRIPTOR_TYPE_STORAGE_BUFFER);
		bindings[count].descriptorCount = 1;
		bindings[count].stageFlags = stage_flags;
		bindings[count].pImmutableSamplers = NULL;
		count++;
	}
	if (vk->layout_count == vk->layout_capacity)
	{
		vk->layout_capacity = SDL_max(vk->layout_capacity * 2, 32);
		vk->layouts = SDL_realloc(vk->layouts, sizeof(cached_layout_t) * (size_t)vk->layout_capacity);
	}
	cached = &vk->layouts[vk->layout_count];
	info.bindingCount = count;
	info.pBindings = bindings;
	if (vkCreateDescriptorSetLayout(vk->device, &info, NULL, &cached->layout) != VK_SUCCESS)
	{
		return VK_NULL_HANDLE;
	}
	cached->stage = stage;
	cached->written = written;
	cached->samplers = samplers;
	cached->storage_textures = storage_textures;
	cached->storage_buffers = storage_buffers;
	vk->layout_count++;
	return cached->layout;
}

static VkFormat vulkan_vertex_format(SDL_GPUVertexElementFormat format)
{
	switch (format)
	{
		case SDL_GPU_VERTEXELEMENTFORMAT_INT: return VK_FORMAT_R32_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_INT2: return VK_FORMAT_R32G32_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_INT3: return VK_FORMAT_R32G32B32_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_INT4: return VK_FORMAT_R32G32B32A32_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_UINT: return VK_FORMAT_R32_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_UINT2: return VK_FORMAT_R32G32_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_UINT3: return VK_FORMAT_R32G32B32_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_UINT4: return VK_FORMAT_R32G32B32A32_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_FLOAT: return VK_FORMAT_R32_SFLOAT;
		case SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2: return VK_FORMAT_R32G32_SFLOAT;
		case SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3: return VK_FORMAT_R32G32B32_SFLOAT;
		case SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4: return VK_FORMAT_R32G32B32A32_SFLOAT;
		case SDL_GPU_VERTEXELEMENTFORMAT_BYTE2: return VK_FORMAT_R8G8_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_BYTE4: return VK_FORMAT_R8G8B8A8_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_UBYTE2: return VK_FORMAT_R8G8_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4: return VK_FORMAT_R8G8B8A8_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_BYTE2_NORM: return VK_FORMAT_R8G8_SNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM: return VK_FORMAT_R8G8B8A8_SNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_UBYTE2_NORM: return VK_FORMAT_R8G8_UNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM: return VK_FORMAT_R8G8B8A8_UNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_SHORT2: return VK_FORMAT_R16G16_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_SHORT4: return VK_FORMAT_R16G16B16A16_SINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_USHORT2: return VK_FORMAT_R16G16_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_USHORT4: return VK_FORMAT_R16G16B16A16_UINT;
		case SDL_GPU_VERTEXELEMENTFORMAT_SHORT2_NORM: return VK_FORMAT_R16G16_SNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM: return VK_FORMAT_R16G16B16A16_SNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM: return VK_FORMAT_R16G16_UNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_USHORT4_NORM: return VK_FORMAT_R16G16B16A16_UNORM;
		case SDL_GPU_VERTEXELEMENTFORMAT_HALF2: return VK_FORMAT_R16G16_SFLOAT;
		case SDL_GPU_VERTEXELEMENTFORMAT_HALF4: return VK_FORMAT_R16G16B16A16_SFLOAT;
		default: return VK_FORMAT_UNDEFINED;
	}
}

SDL_GPUGraphicsPipeline *backend_create_graphics_pipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *createinfo)
{
	SDL_GPUGraphicsPipeline *pipeline = SDL_calloc(1, sizeof(*pipeline));
	const SDL_GPUShader *shaders[2] = { createinfo->vertex_shader, createinfo->fragment_shader };
	VkDescriptorSetLayout set_layouts[TABLE_SET + 1];
	// (the draw's word: backend_push_draw_word)
	VkPushConstantRange draw_word = { VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(uint32_t) };
	VkPipelineLayoutCreateInfo layout_info = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	VkPipelineShaderStageCreateInfo stages[2];
	VkVertexInputBindingDescription vertex_bindings[VERTEX_BUFFERS_MOST];
	VkVertexInputAttributeDescription vertex_attributes[32];
	VkPipelineVertexInputStateCreateInfo vertex_input = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO };
	VkPipelineInputAssemblyStateCreateInfo assembly = { .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO };
	VkPipelineViewportStateCreateInfo viewport = { .sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO };
	VkPipelineRasterizationStateCreateInfo raster = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO };
	VkPipelineMultisampleStateCreateInfo multisample = { .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO };
	VkPipelineDepthStencilStateCreateInfo depth = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO };
	VkPipelineColorBlendAttachmentState blends[COLOR_TARGETS_MOST];
	VkPipelineColorBlendStateCreateInfo blend = { .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO };
	// (the shading rate too, where the card has it: set at each pass's
	// start and by backend_set_shading_rate)
	VkDynamicState dynamic_states[4] = { VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR };
	VkPipelineDynamicStateCreateInfo dynamic = { .sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, NULL, 0, 2u, dynamic_states };
	VkFormat color_formats[COLOR_TARGETS_MOST];
	VkPipelineRenderingCreateInfo rendering = { .sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO };
	VkGraphicsPipelineCreateInfo info = { .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO, &rendering };
	VkSampleMask sample_mask = 0xFFFFFFFFu;
	uint32_t color_count = SDL_min(createinfo->target_info.num_color_targets, (uint32_t)COLOR_TARGETS_MOST);
	VkPrimitiveTopology topologies[5] = { VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST, VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP, VK_PRIMITIVE_TOPOLOGY_LINE_LIST,
		VK_PRIMITIVE_TOPOLOGY_LINE_STRIP, VK_PRIMITIVE_TOPOLOGY_POINT_LIST };
	VkBlendOp blend_operations[6] = { VK_BLEND_OP_ADD, VK_BLEND_OP_ADD, VK_BLEND_OP_SUBTRACT, VK_BLEND_OP_REVERSE_SUBTRACT, VK_BLEND_OP_MIN, VK_BLEND_OP_MAX };
	VkResult result;

	if (pipeline == NULL || createinfo->vertex_input_state.num_vertex_buffers > VERTEX_BUFFERS_MOST
		|| createinfo->vertex_input_state.num_vertex_attributes > 32)
	{
		SDL_free(pipeline);
		return NULL;
	}
	for (int stage = 0; stage < 2; stage++)
	{
		pipeline->samplers[stage] = shaders[stage]->samplers;
		pipeline->storage_textures[stage] = shaders[stage]->storage_textures;
		pipeline->storage_buffers[stage] = shaders[stage]->storage_buffers;
		pipeline->uniform_buffers[stage] = SDL_min(shaders[stage]->uniform_buffers, (uint32_t)UNIFORM_SLOTS);
		pipeline->resource_layouts[stage] = resource_layout((stage_t)stage, false, shaders[stage]->samplers, shaders[stage]->storage_textures,
			shaders[stage]->storage_buffers);
		set_layouts[stage * 2] = pipeline->resource_layouts[stage];
		set_layouts[stage * 2 + 1] = vk->uniform_layouts[pipeline->uniform_buffers[stage]];
		SDL_zero(stages[stage]);
		stages[stage].sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
		stages[stage].stage = stage == 0 ? VK_SHADER_STAGE_VERTEX_BIT : VK_SHADER_STAGE_FRAGMENT_BIT;
		stages[stage].module = shaders[stage]->module;
		stages[stage].pName = "main";
		if (pipeline->resource_layouts[stage] == VK_NULL_HANDLE)
		{
			SDL_free(pipeline);
			SDL_SetError("Vulkan: a shader with more textures or buffers than a set holds");
			return NULL;
		}
	}
	// (the texture table after the stages' own sets, for the shaders that
	// read it)
	set_layouts[TABLE_SET] = device->table_layout;
	layout_info.setLayoutCount = TABLE_SET + 1;
	layout_info.pSetLayouts = set_layouts;
	layout_info.pushConstantRangeCount = 1;
	layout_info.pPushConstantRanges = &draw_word;
	if (vkCreatePipelineLayout(device->device, &layout_info, NULL, &pipeline->layout) != VK_SUCCESS)
	{
		SDL_free(pipeline);
		return NULL;
	}
	for (uint32_t i = 0; i < createinfo->vertex_input_state.num_vertex_buffers; i++)
	{
		const SDL_GPUVertexBufferDescription *described = &createinfo->vertex_input_state.vertex_buffer_descriptions[i];

		vertex_bindings[i].binding = described->slot;
		vertex_bindings[i].stride = described->pitch;
		vertex_bindings[i].inputRate = described->input_rate == SDL_GPU_VERTEXINPUTRATE_INSTANCE ? VK_VERTEX_INPUT_RATE_INSTANCE : VK_VERTEX_INPUT_RATE_VERTEX;
	}
	for (uint32_t i = 0; i < createinfo->vertex_input_state.num_vertex_attributes; i++)
	{
		const SDL_GPUVertexAttribute *described = &createinfo->vertex_input_state.vertex_attributes[i];

		vertex_attributes[i].location = described->location;
		vertex_attributes[i].binding = described->buffer_slot;
		vertex_attributes[i].format = vulkan_vertex_format(described->format);
		vertex_attributes[i].offset = described->offset;
	}
	vertex_input.vertexBindingDescriptionCount = createinfo->vertex_input_state.num_vertex_buffers;
	vertex_input.pVertexBindingDescriptions = vertex_bindings;
	vertex_input.vertexAttributeDescriptionCount = createinfo->vertex_input_state.num_vertex_attributes;
	vertex_input.pVertexAttributeDescriptions = vertex_attributes;
	assembly.topology = topologies[SDL_min((uint32_t)createinfo->primitive_type, 4u)];
	viewport.viewportCount = 1;
	viewport.scissorCount = 1;
	raster.depthClampEnable = !createinfo->rasterizer_state.enable_depth_clip;
	raster.polygonMode = createinfo->rasterizer_state.fill_mode == SDL_GPU_FILLMODE_LINE ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL;
	raster.cullMode = createinfo->rasterizer_state.cull_mode == SDL_GPU_CULLMODE_BACK ? VK_CULL_MODE_BACK_BIT
		: (createinfo->rasterizer_state.cull_mode == SDL_GPU_CULLMODE_FRONT ? VK_CULL_MODE_FRONT_BIT : VK_CULL_MODE_NONE);
	// (as SDL_GPU has it: its counterclockwise is Vulkan's, under the
	// flipped viewport)
	raster.frontFace = createinfo->rasterizer_state.front_face == SDL_GPU_FRONTFACE_CLOCKWISE ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE;
	raster.depthBiasEnable = createinfo->rasterizer_state.enable_depth_bias;
	raster.depthBiasConstantFactor = createinfo->rasterizer_state.depth_bias_constant_factor;
	raster.depthBiasClamp = createinfo->rasterizer_state.depth_bias_clamp;
	raster.depthBiasSlopeFactor = createinfo->rasterizer_state.depth_bias_slope_factor;
	if (vk->shading_rate)
	{
		dynamic_states[dynamic.dynamicStateCount++] = VK_DYNAMIC_STATE_FRAGMENT_SHADING_RATE_KHR;
	}
	// (the depth bias as it is bound: a shadow map's pass may want its own)
	pipeline->depth_biased = createinfo->rasterizer_state.enable_depth_bias;
	pipeline->bias_constant = createinfo->rasterizer_state.depth_bias_constant_factor;
	pipeline->bias_clamp = createinfo->rasterizer_state.depth_bias_clamp;
	pipeline->bias_slope = createinfo->rasterizer_state.depth_bias_slope_factor;
	if (pipeline->depth_biased)
	{
		dynamic_states[dynamic.dynamicStateCount++] = VK_DYNAMIC_STATE_DEPTH_BIAS;
	}
	raster.lineWidth = 1.0f;
	multisample.rasterizationSamples = vulkan_samples(createinfo->multisample_state.sample_count);
	multisample.pSampleMask = &sample_mask;
	multisample.alphaToCoverageEnable = createinfo->multisample_state.enable_alpha_to_coverage;
	depth.depthTestEnable = createinfo->depth_stencil_state.enable_depth_test;
	depth.depthWriteEnable = createinfo->depth_stencil_state.enable_depth_write;
	depth.depthCompareOp = vulkan_compare(createinfo->depth_stencil_state.compare_op);
	depth.maxDepthBounds = 1.0f;
	for (uint32_t i = 0; i < color_count; i++)
	{
		const SDL_GPUColorTargetBlendState *described = &createinfo->target_info.color_target_descriptions[i].blend_state;

		SDL_zero(blends[i]);
		blends[i].blendEnable = described->enable_blend;
		blends[i].srcColorBlendFactor = vulkan_blend_factor(described->src_color_blendfactor);
		blends[i].dstColorBlendFactor = vulkan_blend_factor(described->dst_color_blendfactor);
		blends[i].colorBlendOp = blend_operations[SDL_min((uint32_t)described->color_blend_op, 5u)];
		blends[i].srcAlphaBlendFactor = vulkan_blend_factor(described->src_alpha_blendfactor);
		blends[i].dstAlphaBlendFactor = vulkan_blend_factor(described->dst_alpha_blendfactor);
		blends[i].alphaBlendOp = blend_operations[SDL_min((uint32_t)described->alpha_blend_op, 5u)];
		blends[i].colorWriteMask = described->enable_color_write_mask ? (VkColorComponentFlags)described->color_write_mask : 0xFu;
		color_formats[i] = vulkan_format(createinfo->target_info.color_target_descriptions[i].format);
	}
	blend.attachmentCount = color_count;
	blend.pAttachments = blends;
	rendering.colorAttachmentCount = color_count;
	rendering.pColorAttachmentFormats = color_formats;
	if (createinfo->target_info.has_depth_stencil_target)
	{
		rendering.depthAttachmentFormat = vulkan_format(createinfo->target_info.depth_stencil_format);
		if ((format_aspect(rendering.depthAttachmentFormat) & VK_IMAGE_ASPECT_STENCIL_BIT) != 0)
		{
			rendering.stencilAttachmentFormat = rendering.depthAttachmentFormat;
		}
	}
	info.stageCount = 2;
	info.pStages = stages;
	info.pVertexInputState = &vertex_input;
	info.pInputAssemblyState = &assembly;
	info.pViewportState = &viewport;
	info.pRasterizationState = &raster;
	info.pMultisampleState = &multisample;
	info.pDepthStencilState = &depth;
	info.pColorBlendState = &blend;
	info.pDynamicState = &dynamic;
	info.layout = pipeline->layout;
	result = vkCreateGraphicsPipelines(device->device, VK_NULL_HANDLE, 1, &info, NULL, &pipeline->pipeline);
	if (result != VK_SUCCESS)
	{
		vkDestroyPipelineLayout(device->device, pipeline->layout, NULL);
		SDL_free(pipeline);
		fail("a pipeline was refused", result);
		return NULL;
	}
	return pipeline;
}

static void destroy_graphics_pipeline(void *object)
{
	SDL_GPUGraphicsPipeline *pipeline = object;

	vkDestroyPipeline(vk->device, pipeline->pipeline, NULL);
	vkDestroyPipelineLayout(vk->device, pipeline->layout, NULL);
	SDL_free(pipeline);
}

void backend_release_graphics_pipeline(SDL_GPUDevice *device, SDL_GPUGraphicsPipeline *graphics_pipeline)
{
	doom(destroy_graphics_pipeline, graphics_pipeline);
}

SDL_GPUComputePipeline *backend_create_compute_pipeline(SDL_GPUDevice *device, const SDL_GPUComputePipelineCreateInfo *createinfo)
{
	SDL_GPUComputePipeline *pipeline = SDL_calloc(1, sizeof(*pipeline));
	VkShaderModuleCreateInfo module_info = { .sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO };
	VkPipelineLayoutCreateInfo layout_info = { .sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO };
	VkComputePipelineCreateInfo info = { .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO };
	VkDescriptorSetLayout set_layouts[COMPUTE_TABLE_SET + 1];
	VkShaderModule module = VK_NULL_HANDLE;
	VkResult result;

	if (pipeline == NULL)
	{
		return NULL;
	}
	pipeline->samplers = createinfo->num_samplers;
	pipeline->read_textures = createinfo->num_readonly_storage_textures;
	pipeline->read_buffers = createinfo->num_readonly_storage_buffers;
	pipeline->written_textures = createinfo->num_readwrite_storage_textures;
	pipeline->written_buffers = createinfo->num_readwrite_storage_buffers;
	pipeline->uniform_buffers = SDL_min(createinfo->num_uniform_buffers, (uint32_t)UNIFORM_SLOTS);
	pipeline->read_layout = resource_layout(STAGE_COMPUTE, false, pipeline->samplers, pipeline->read_textures, pipeline->read_buffers);
	pipeline->write_layout = resource_layout(STAGE_COMPUTE, true, 0, pipeline->written_textures, pipeline->written_buffers);
	set_layouts[0] = pipeline->read_layout;
	set_layouts[1] = pipeline->write_layout;
	set_layouts[2] = vk->uniform_layouts[pipeline->uniform_buffers];
	module_info.codeSize = createinfo->code_size;
	module_info.pCode = (const uint32_t *)createinfo->code;
	// (where the rays are on, the table's set after a compute shader's
	// own three: the scene's structure, for one that sends rays)
	set_layouts[COMPUTE_TABLE_SET] = device->table_layout;
	layout_info.setLayoutCount = device->rays ? COMPUTE_TABLE_SET + 1 : 3;
	layout_info.pSetLayouts = set_layouts;
	if (pipeline->read_layout == VK_NULL_HANDLE || pipeline->write_layout == VK_NULL_HANDLE
		|| vkCreateShaderModule(device->device, &module_info, NULL, &module) != VK_SUCCESS
		|| vkCreatePipelineLayout(device->device, &layout_info, NULL, &pipeline->layout) != VK_SUCCESS)
	{
		if (module != VK_NULL_HANDLE)
		{
			vkDestroyShaderModule(device->device, module, NULL);
		}
		SDL_free(pipeline);
		SDL_SetError("Vulkan: a compute shader's code or layout was refused");
		return NULL;
	}
	info.stage.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
	info.stage.stage = VK_SHADER_STAGE_COMPUTE_BIT;
	info.stage.module = module;
	info.stage.pName = "main";
	info.layout = pipeline->layout;
	result = vkCreateComputePipelines(device->device, VK_NULL_HANDLE, 1, &info, NULL, &pipeline->pipeline);
	vkDestroyShaderModule(device->device, module, NULL);
	if (result != VK_SUCCESS)
	{
		vkDestroyPipelineLayout(device->device, pipeline->layout, NULL);
		SDL_free(pipeline);
		fail("a compute pipeline was refused", result);
		return NULL;
	}
	return pipeline;
}

static void destroy_compute_pipeline(void *object)
{
	SDL_GPUComputePipeline *pipeline = object;

	vkDestroyPipeline(vk->device, pipeline->pipeline, NULL);
	vkDestroyPipelineLayout(vk->device, pipeline->layout, NULL);
	SDL_free(pipeline);
}

void backend_release_compute_pipeline(SDL_GPUDevice *device, SDL_GPUComputePipeline *compute_pipeline)
{
	doom(destroy_compute_pipeline, compute_pipeline);
}

// What a pass reads: the slots written into a set when a draw follows a
// change

static void reset_bindings(SDL_GPUCommandBuffer *command_buffer)
{
	SDL_zeroa(command_buffer->samplers);
	SDL_zeroa(command_buffer->storage_textures);
	SDL_zeroa(command_buffer->storage_buffers);
	for (int stage = 0; stage < STAGE_COUNT; stage++)
	{
		command_buffer->resources_changed[stage] = true;
		command_buffer->uniforms_changed[stage] = true;
	}
	command_buffer->pass_texture_count = 0;
	command_buffer->written_buffer_count = 0;
	command_buffer->written_set_bound = false;
}

static VkDescriptorSet write_read_set(SDL_GPUCommandBuffer *command_buffer, stage_t stage, VkDescriptorSetLayout layout, uint32_t samplers,
	uint32_t storage_textures, uint32_t storage_buffers)
{
	VkDescriptorImageInfo images[SAMPLER_SLOTS + STORAGE_TEXTURE_SLOTS];
	VkDescriptorBufferInfo buffers[STORAGE_BUFFER_SLOTS];
	VkWriteDescriptorSet writes[SAMPLER_SLOTS + STORAGE_TEXTURE_SLOTS + STORAGE_BUFFER_SLOTS];
	VkDescriptorSet set = take_set(command_buffer, layout);
	uint32_t count = 0;

	if (set == VK_NULL_HANDLE)
	{
		return VK_NULL_HANDLE;
	}
	for (uint32_t i = 0; i < samplers + storage_textures + storage_buffers; i++)
	{
		SDL_zero(writes[count]);
		writes[count].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
		writes[count].dstSet = set;
		writes[count].dstBinding = i;
		writes[count].descriptorCount = 1;
		if (i < samplers)
		{
			const SDL_GPUTextureSamplerBinding *bound = &command_buffer->samplers[stage][i];

			images[i].sampler = (bound->sampler != NULL ? bound->sampler : vk->nothing_sampler)->sampler;
			images[i].imageView = (bound->texture != NULL ? bound->texture : vk->nothing_texture)->view;
			images[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			writes[count].descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
			writes[count].pImageInfo = &images[i];
		}
		else if (i < samplers + storage_textures)
		{
			SDL_GPUTexture *bound = command_buffer->storage_textures[stage][i - samplers];

			images[i].sampler = VK_NULL_HANDLE;
			images[i].imageView = (bound != NULL ? bound : vk->nothing_texture)->view;
			images[i].imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
			writes[count].descriptorType = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE;
			writes[count].pImageInfo = &images[i];
		}
		else
		{
			uint32_t slot = i - samplers - storage_textures;
			SDL_GPUBuffer *bound = command_buffer->storage_buffers[stage][slot];

			buffers[slot].buffer = (bound != NULL ? bound : vk->nothing_buffer)->buffer;
			buffers[slot].offset = 0;
			buffers[slot].range = VK_WHOLE_SIZE;
			writes[count].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
			writes[count].pBufferInfo = &buffers[slot];
		}
		count++;
	}
	vkUpdateDescriptorSets(vk->device, count, writes, 0, NULL);
	return set;
}

static void bind_uniforms(SDL_GPUCommandBuffer *command_buffer, stage_t stage, VkPipelineBindPoint point, VkPipelineLayout layout, uint32_t set_index,
	uint32_t count)
{
	VkDescriptorSet set;

	if (count == 0 || (command_buffer->chunks == NULL && chunk_take(command_buffer) == NULL))
	{
		return;
	}
	set = chunk_set(command_buffer->chunks, count);
	if (set != VK_NULL_HANDLE)
	{
		vkCmdBindDescriptorSets(command_buffer->commands, point, layout, set_index, 1, &set, count, command_buffer->uniform_offset[stage]);
	}
}

static void flush_graphics(SDL_GPUCommandBuffer *command_buffer)
{
	SDL_GPUGraphicsPipeline *pipeline = command_buffer->graphics_pipeline;

	for (int stage = 0; stage < 2; stage++)
	{
		if (command_buffer->resources_changed[stage])
		{
			command_buffer->resources_changed[stage] = false;
			if (pipeline->samplers[stage] + pipeline->storage_textures[stage] + pipeline->storage_buffers[stage] > 0)
			{
				VkDescriptorSet set = write_read_set(command_buffer, (stage_t)stage, pipeline->resource_layouts[stage], pipeline->samplers[stage],
					pipeline->storage_textures[stage], pipeline->storage_buffers[stage]);

				if (set != VK_NULL_HANDLE)
				{
					vkCmdBindDescriptorSets(command_buffer->commands, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->layout, (uint32_t)stage * 2, 1, &set, 0, NULL);
				}
			}
		}
		if (command_buffer->uniforms_changed[stage])
		{
			command_buffer->uniforms_changed[stage] = false;
			bind_uniforms(command_buffer, (stage_t)stage, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline->layout, (uint32_t)stage * 2 + 1,
				pipeline->uniform_buffers[stage]);
		}
	}
}

// Render passes

static void pass_texture(SDL_GPUCommandBuffer *command_buffer, SDL_GPUTexture *texture, uint32_t level, uint32_t layer, VkImageLayout layout)
{
	written_texture_t *written = &command_buffer->pass_textures[command_buffer->pass_texture_count++];

	written->texture = texture;
	written->level = level;
	written->layer = layer;
	texture_move(command_buffer, texture, level, 1, layer, 1, texture->resting, layout);
}

static void pass_textures_rest(SDL_GPUCommandBuffer *command_buffer, VkImageLayout layout)
{
	for (int i = 0; i < command_buffer->pass_texture_count; i++)
	{
		written_texture_t *written = &command_buffer->pass_textures[i];
		VkImageLayout from = layout != VK_IMAGE_LAYOUT_UNDEFINED ? layout
			: ((written->texture->aspect & VK_IMAGE_ASPECT_DEPTH_BIT) != 0 ? VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL
				: VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);

		texture_move(command_buffer, written->texture, written->level, 1, written->layer, 1, from, written->texture->resting);
	}
	command_buffer->pass_texture_count = 0;
}

SDL_GPURenderPass *backend_begin_render_pass(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUColorTargetInfo *color_target_infos,
	Uint32 num_color_targets, const SDL_GPUDepthStencilTargetInfo *depth_stencil_target_info)
{
	VkRenderingAttachmentInfo colors[COLOR_TARGETS_MOST];
	VkRenderingAttachmentInfo depth = { .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO };
	VkRenderingInfo info = { .sType = VK_STRUCTURE_TYPE_RENDERING_INFO };
	VkAttachmentLoadOp load_operations[3] = { VK_ATTACHMENT_LOAD_OP_LOAD, VK_ATTACHMENT_LOAD_OP_CLEAR, VK_ATTACHMENT_LOAD_OP_DONT_CARE };
	SDL_GPUViewport viewport = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f };
	SDL_Rect scissor = { 0, 0, 0, 0 };
	uint32_t width = 0;
	uint32_t height = 0;

	if (num_color_targets > COLOR_TARGETS_MOST)
	{
		return NULL;
	}
	reset_bindings(command_buffer);
	command_buffer->pass_biased = false;
	wait_for_buffers(command_buffer);
	for (uint32_t i = 0; i < num_color_targets; i++)
	{
		const SDL_GPUColorTargetInfo *target = &color_target_infos[i];
		SDL_GPUTexture *texture = target->texture;
		bool resolves = target->store_op == SDL_GPU_STOREOP_RESOLVE || target->store_op == SDL_GPU_STOREOP_RESOLVE_AND_STORE;

		pass_texture(command_buffer, texture, target->mip_level, target->layer_or_depth_plane, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
		SDL_zero(colors[i]);
		colors[i].sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO;
		colors[i].imageView = texture_subview(texture, target->mip_level, target->layer_or_depth_plane);
		colors[i].imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		colors[i].loadOp = load_operations[SDL_min((uint32_t)target->load_op, 2u)];
		colors[i].storeOp = target->store_op == SDL_GPU_STOREOP_STORE || target->store_op == SDL_GPU_STOREOP_RESOLVE_AND_STORE
			? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
		colors[i].clearValue.color.float32[0] = target->clear_color.r;
		colors[i].clearValue.color.float32[1] = target->clear_color.g;
		colors[i].clearValue.color.float32[2] = target->clear_color.b;
		colors[i].clearValue.color.float32[3] = target->clear_color.a;
		if (resolves && target->resolve_texture != NULL)
		{
			pass_texture(command_buffer, target->resolve_texture, target->resolve_mip_level, target->resolve_layer,
				VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
			colors[i].resolveMode = VK_RESOLVE_MODE_AVERAGE_BIT;
			colors[i].resolveImageView = texture_subview(target->resolve_texture, target->resolve_mip_level, target->resolve_layer);
			colors[i].resolveImageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
		}
		if (i == 0)
		{
			width = SDL_max(texture->width >> target->mip_level, 1u);
			height = SDL_max(texture->height >> target->mip_level, 1u);
		}
	}
	if (depth_stencil_target_info != NULL)
	{
		SDL_GPUTexture *texture = depth_stencil_target_info->texture;

		pass_texture(command_buffer, texture, 0, 0, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL);
		depth.imageView = texture_subview(texture, 0, 0);
		depth.imageLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
		depth.loadOp = load_operations[SDL_min((uint32_t)depth_stencil_target_info->load_op, 2u)];
		depth.storeOp = depth_stencil_target_info->store_op == SDL_GPU_STOREOP_STORE ? VK_ATTACHMENT_STORE_OP_STORE : VK_ATTACHMENT_STORE_OP_DONT_CARE;
		depth.clearValue.depthStencil.depth = depth_stencil_target_info->clear_depth;
		depth.clearValue.depthStencil.stencil = depth_stencil_target_info->clear_stencil;
		info.pDepthAttachment = &depth;
		if ((texture->aspect & VK_IMAGE_ASPECT_STENCIL_BIT) != 0)
		{
			info.pStencilAttachment = &depth;
		}
		if (num_color_targets == 0)
		{
			width = texture->width;
			height = texture->height;
		}
	}
	info.renderArea.extent.width = width;
	info.renderArea.extent.height = height;
	info.layerCount = 1;
	info.colorAttachmentCount = num_color_targets;
	info.pColorAttachments = colors;
	vkCmdBeginRendering(command_buffer->commands, &info);
	viewport.w = (float)width;
	viewport.h = (float)height;
	scissor.w = (int)width;
	scissor.h = (int)height;
	backend_set_viewport((SDL_GPURenderPass *)command_buffer, &viewport);
	backend_set_scissor((SDL_GPURenderPass *)command_buffer, &scissor);
	// (every pixel shaded, until a pass asks otherwise)
	backend_set_shading_rate((SDL_GPURenderPass *)command_buffer, 1, 1);
	return (SDL_GPURenderPass *)command_buffer;
}

void backend_end_render_pass(SDL_GPURenderPass *render_pass)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	vkCmdEndRendering(command_buffer->commands);
	pass_textures_rest(command_buffer, VK_IMAGE_LAYOUT_UNDEFINED);
	command_buffer->graphics_pipeline = NULL;
}

bool backend_shading_rate_available(SDL_GPUDevice *device)
{
	return device->shading_rate;
}

void backend_set_shading_rate(SDL_GPURenderPass *render_pass, Uint32 width, Uint32 height)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;
	// (the pipeline's rate alone: nothing a primitive or the target says)
	VkFragmentShadingRateCombinerOpKHR combiners[2] = { VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR, VK_FRAGMENT_SHADING_RATE_COMBINER_OP_KEEP_KHR };
	VkExtent2D block = { width >= 4 ? 4u : (width >= 2 ? 2u : 1u), height >= 4 ? 4u : (height >= 2 ? 2u : 1u) };

	if (!vk->shading_rate)
	{
		return;
	}
	// (a block the card does not take: the next smaller that it does)
	while ((vk->shading_rates & (1u << ((block.width == 4 ? 2u : block.width - 1u) * 3u + (block.height == 4 ? 2u : block.height - 1u)))) == 0u
		&& (block.width > 1 || block.height > 1))
	{
		if (block.width >= block.height)
		{
			block.width /= 2;
		}
		else
		{
			block.height /= 2;
		}
	}
	vk->set_shading_rate(command_buffer->commands, &block, combiners);
}

void backend_set_viewport(SDL_GPURenderPass *render_pass, const SDL_GPUViewport *viewport)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;
	// (flipped: +Y up in clip space, as SDL_GPU has it on every backend)
	VkViewport flipped = { viewport->x, viewport->y + viewport->h, viewport->w, -viewport->h, viewport->min_depth, viewport->max_depth };

	vkCmdSetViewport(command_buffer->commands, 0, 1, &flipped);
}

void backend_set_scissor(SDL_GPURenderPass *render_pass, const SDL_Rect *scissor)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;
	VkRect2D rectangle = { { SDL_max(scissor->x, 0), SDL_max(scissor->y, 0) }, { (uint32_t)SDL_max(scissor->w, 0), (uint32_t)SDL_max(scissor->h, 0) } };

	vkCmdSetScissor(command_buffer->commands, 0, 1, &rectangle);
}

// The bias of the pipeline bound: its own, or the pass's
static void apply_depth_bias(SDL_GPUCommandBuffer *command_buffer)
{
	const SDL_GPUGraphicsPipeline *pipeline = command_buffer->graphics_pipeline;
	bool own = !command_buffer->pass_biased;

	if (pipeline == NULL || !pipeline->depth_biased)
	{
		return;
	}
	vkCmdSetDepthBias(command_buffer->commands, own ? pipeline->bias_constant : command_buffer->pass_bias_constant,
		vk->bias_clamps ? (own ? pipeline->bias_clamp : command_buffer->pass_bias_clamp) : 0.0f,
		own ? pipeline->bias_slope : command_buffer->pass_bias_slope);
}

void backend_set_depth_bias(SDL_GPURenderPass *render_pass, float constant, float clamp, float slope)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	command_buffer->pass_biased = true;
	command_buffer->pass_bias_constant = constant;
	command_buffer->pass_bias_clamp = clamp;
	command_buffer->pass_bias_slope = slope;
	apply_depth_bias(command_buffer);
}

void backend_bind_graphics_pipeline(SDL_GPURenderPass *render_pass, SDL_GPUGraphicsPipeline *graphics_pipeline)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	vkCmdBindPipeline(command_buffer->commands, VK_PIPELINE_BIND_POINT_GRAPHICS, graphics_pipeline->pipeline);
	command_buffer->graphics_pipeline = graphics_pipeline;
	apply_depth_bias(command_buffer);
	// (the texture table: the one set, with every layout)
	vkCmdBindDescriptorSets(command_buffer->commands, VK_PIPELINE_BIND_POINT_GRAPHICS, graphics_pipeline->layout, TABLE_SET, 1, &vk->table_set,
		0, NULL);
	// (another layout: its sets written and bound again from the slots)
	for (int stage = 0; stage < 2; stage++)
	{
		command_buffer->resources_changed[stage] = true;
		command_buffer->uniforms_changed[stage] = true;
	}
}

static void bind_samplers(SDL_GPUCommandBuffer *command_buffer, stage_t stage, uint32_t first, const SDL_GPUTextureSamplerBinding *bindings, uint32_t count)
{
	for (uint32_t i = 0; i < count && first + i < SAMPLER_SLOTS; i++)
	{
		command_buffer->samplers[stage][first + i] = bindings[i];
	}
	command_buffer->resources_changed[stage] = true;
}

static void bind_storage_buffers(SDL_GPUCommandBuffer *command_buffer, stage_t stage, uint32_t first, SDL_GPUBuffer *const *buffers, uint32_t count)
{
	for (uint32_t i = 0; i < count && first + i < STORAGE_BUFFER_SLOTS; i++)
	{
		command_buffer->storage_buffers[stage][first + i] = buffers[i];
	}
	command_buffer->resources_changed[stage] = true;
}

void backend_bind_vertex_samplers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings,
	Uint32 num_bindings)
{
	bind_samplers((SDL_GPUCommandBuffer *)render_pass, STAGE_VERTEX, first_slot, texture_sampler_bindings, num_bindings);
}

void backend_bind_fragment_samplers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings,
	Uint32 num_bindings)
{
	bind_samplers((SDL_GPUCommandBuffer *)render_pass, STAGE_FRAGMENT, first_slot, texture_sampler_bindings, num_bindings);
}

void backend_bind_vertex_storage_buffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings)
{
	bind_storage_buffers((SDL_GPUCommandBuffer *)render_pass, STAGE_VERTEX, first_slot, storage_buffers, num_bindings);
}

void backend_bind_fragment_storage_buffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings)
{
	bind_storage_buffers((SDL_GPUCommandBuffer *)render_pass, STAGE_FRAGMENT, first_slot, storage_buffers, num_bindings);
}

void backend_bind_vertex_buffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUBufferBinding *bindings, Uint32 num_bindings)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;
	VkBuffer buffers[VERTEX_BUFFERS_MOST];
	VkDeviceSize offsets[VERTEX_BUFFERS_MOST];
	uint32_t count = SDL_min(num_bindings, (uint32_t)VERTEX_BUFFERS_MOST);

	for (uint32_t i = 0; i < count; i++)
	{
		// (a slot the pipeline does not read may be given none)
		buffers[i] = (bindings[i].buffer != NULL ? bindings[i].buffer : vk->nothing_buffer)->buffer;
		offsets[i] = bindings[i].buffer != NULL ? bindings[i].offset : 0;
	}
	vkCmdBindVertexBuffers(command_buffer->commands, first_slot, count, buffers, offsets);
}

void backend_bind_index_buffer(SDL_GPURenderPass *render_pass, const SDL_GPUBufferBinding *binding, SDL_GPUIndexElementSize index_element_size)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	vkCmdBindIndexBuffer(command_buffer->commands, binding->buffer->buffer, binding->offset,
		index_element_size == SDL_GPU_INDEXELEMENTSIZE_32BIT ? VK_INDEX_TYPE_UINT32 : VK_INDEX_TYPE_UINT16);
}

void backend_draw_primitives(SDL_GPURenderPass *render_pass, Uint32 num_vertices, Uint32 num_instances, Uint32 first_vertex, Uint32 first_instance)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	flush_graphics(command_buffer);
	vkCmdDraw(command_buffer->commands, num_vertices, num_instances, first_vertex, first_instance);
}

void backend_draw_indexed_primitives(SDL_GPURenderPass *render_pass, Uint32 num_indices, Uint32 num_instances, Uint32 first_index, Sint32 vertex_offset,
	Uint32 first_instance)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	flush_graphics(command_buffer);
	vkCmdDrawIndexed(command_buffer->commands, num_indices, num_instances, first_index, vertex_offset, first_instance);
}

void backend_draw_primitives_indirect(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 draw_count)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	flush_graphics(command_buffer);
	vkCmdDrawIndirect(command_buffer->commands, buffer->buffer, offset, draw_count, sizeof(VkDrawIndirectCommand));
}

void backend_draw_indexed_primitives_indirect(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 draw_count)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	flush_graphics(command_buffer);
	vkCmdDrawIndexedIndirect(command_buffer->commands, buffer->buffer, offset, draw_count, sizeof(VkDrawIndexedIndirectCommand));
}

bool backend_draws_counted(SDL_GPUDevice *device)
{
	return device->indirect_count;
}

void backend_draw_indexed_primitives_indirect_count(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, SDL_GPUBuffer *count_buffer,
	Uint32 count_offset, Uint32 most_draws)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)render_pass;

	flush_graphics(command_buffer);
	if (vk->indirect_count)
	{
		vkCmdDrawIndexedIndirectCount(command_buffer->commands, buffer->buffer, offset, count_buffer->buffer, count_offset, most_draws,
			sizeof(VkDrawIndexedIndirectCommand));
	}
	else
	{
		// (a card that cannot: all of them, those past the count drawing
		// nothing, as the caller left them)
		vkCmdDrawIndexedIndirect(command_buffer->commands, buffer->buffer, offset, most_draws, sizeof(VkDrawIndexedIndirectCommand));
	}
}

// Compute passes

void backend_side_by_side(SDL_GPUCommandBuffer *command_buffer, bool side_by_side)
{
	command_buffer->side_by_side = side_by_side;
}

SDL_GPUComputePass *backend_begin_compute_pass(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUStorageTextureReadWriteBinding *storage_texture_bindings,
	Uint32 num_storage_texture_bindings, const SDL_GPUStorageBufferReadWriteBinding *storage_buffer_bindings, Uint32 num_storage_buffer_bindings)
{
	if (num_storage_texture_bindings > STORAGE_TEXTURE_SLOTS || num_storage_buffer_bindings > STORAGE_BUFFER_SLOTS)
	{
		return NULL;
	}
	reset_bindings(command_buffer);
	wait_for_buffers(command_buffer);
	// What it writes: the textures out of their resting layouts for the
	// pass, in the order its shader has them
	for (uint32_t i = 0; i < num_storage_texture_bindings; i++)
	{
		pass_texture(command_buffer, storage_texture_bindings[i].texture, storage_texture_bindings[i].mip_level, storage_texture_bindings[i].layer,
			VK_IMAGE_LAYOUT_GENERAL);
	}
	for (uint32_t i = 0; i < num_storage_buffer_bindings; i++)
	{
		command_buffer->written_buffers[i] = storage_buffer_bindings[i].buffer;
	}
	command_buffer->written_buffer_count = num_storage_buffer_bindings;
	return (SDL_GPUComputePass *)command_buffer;
}

void backend_bind_compute_pipeline(SDL_GPUComputePass *compute_pass, SDL_GPUComputePipeline *compute_pipeline)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)compute_pass;

	vkCmdBindPipeline(command_buffer->commands, VK_PIPELINE_BIND_POINT_COMPUTE, compute_pipeline->pipeline);
	if (vk->rays)
	{
		vkCmdBindDescriptorSets(command_buffer->commands, VK_PIPELINE_BIND_POINT_COMPUTE, compute_pipeline->layout, COMPUTE_TABLE_SET, 1,
			&vk->table_set, 0, NULL);
	}
	command_buffer->compute_pipeline = compute_pipeline;
	command_buffer->resources_changed[STAGE_COMPUTE] = true;
	command_buffer->uniforms_changed[STAGE_COMPUTE] = true;
	command_buffer->written_set_bound = false;
}

void backend_bind_compute_samplers(SDL_GPUComputePass *compute_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings,
	Uint32 num_bindings)
{
	bind_samplers((SDL_GPUCommandBuffer *)compute_pass, STAGE_COMPUTE, first_slot, texture_sampler_bindings, num_bindings);
}

void backend_bind_compute_storage_textures(SDL_GPUComputePass *compute_pass, Uint32 first_slot, SDL_GPUTexture *const *storage_textures,
	Uint32 num_bindings)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)compute_pass;

	for (uint32_t i = 0; i < num_bindings && first_slot + i < STORAGE_TEXTURE_SLOTS; i++)
	{
		command_buffer->storage_textures[STAGE_COMPUTE][first_slot + i] = storage_textures[i];
	}
	command_buffer->resources_changed[STAGE_COMPUTE] = true;
}

void backend_bind_compute_storage_buffers(SDL_GPUComputePass *compute_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings)
{
	bind_storage_buffers((SDL_GPUCommandBuffer *)compute_pass, STAGE_COMPUTE, first_slot, storage_buffers, num_bindings);
}

static void flush_compute(SDL_GPUCommandBuffer *command_buffer)
{
	SDL_GPUComputePipeline *pipeline = command_buffer->compute_pipeline;

	if (command_buffer->resources_changed[STAGE_COMPUTE])
	{
		command_buffer->resources_changed[STAGE_COMPUTE] = false;
		if (pipeline->samplers + pipeline->read_textures + pipeline->read_buffers > 0)
		{
			VkDescriptorSet set = write_read_set(command_buffer, STAGE_COMPUTE, pipeline->read_layout, pipeline->samplers, pipeline->read_textures,
				pipeline->read_buffers);

			if (set != VK_NULL_HANDLE)
			{
				vkCmdBindDescriptorSets(command_buffer->commands, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline->layout, 0, 1, &set, 0, NULL);
			}
		}
	}
	if (!command_buffer->written_set_bound)
	{
		command_buffer->written_set_bound = true;
		if (pipeline->written_textures + pipeline->written_buffers > 0)
		{
			VkDescriptorImageInfo images[STORAGE_TEXTURE_SLOTS];
			VkDescriptorBufferInfo buffers[STORAGE_BUFFER_SLOTS];
			VkWriteDescriptorSet writes[STORAGE_TEXTURE_SLOTS + STORAGE_BUFFER_SLOTS];
			VkDescriptorSet set = take_set(command_buffer, pipeline->write_layout);
			uint32_t count = 0;

			for (uint32_t i = 0; set != VK_NULL_HANDLE && i < pipeline->written_textures + pipeline->written_buffers; i++)
			{
				SDL_zero(writes[count]);
				writes[count].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
				writes[count].dstSet = set;
				writes[count].dstBinding = i;
				writes[count].descriptorCount = 1;
				if (i < pipeline->written_textures)
				{
					const written_texture_t *written = &command_buffer->pass_textures[i];
					bool given = (int)i < command_buffer->pass_texture_count;

					images[i].sampler = VK_NULL_HANDLE;
					images[i].imageView = given ? texture_subview(written->texture, written->level, written->layer) : vk->nothing_texture->view;
					images[i].imageLayout = VK_IMAGE_LAYOUT_GENERAL;
					writes[count].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE;
					writes[count].pImageInfo = &images[i];
				}
				else
				{
					uint32_t slot = i - pipeline->written_textures;
					SDL_GPUBuffer *bound = slot < command_buffer->written_buffer_count ? command_buffer->written_buffers[slot] : NULL;

					buffers[slot].buffer = (bound != NULL ? bound : vk->nothing_buffer)->buffer;
					buffers[slot].offset = 0;
					buffers[slot].range = VK_WHOLE_SIZE;
					writes[count].descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_BUFFER;
					writes[count].pBufferInfo = &buffers[slot];
				}
				count++;
			}
			if (set != VK_NULL_HANDLE)
			{
				vkUpdateDescriptorSets(vk->device, count, writes, 0, NULL);
				vkCmdBindDescriptorSets(command_buffer->commands, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline->layout, 1, 1, &set, 0, NULL);
			}
		}
	}
	if (command_buffer->uniforms_changed[STAGE_COMPUTE])
	{
		command_buffer->uniforms_changed[STAGE_COMPUTE] = false;
		bind_uniforms(command_buffer, STAGE_COMPUTE, VK_PIPELINE_BIND_POINT_COMPUTE, pipeline->layout, 2, pipeline->uniform_buffers);
	}
}

void backend_dispatch_compute(SDL_GPUComputePass *compute_pass, Uint32 groupcount_x, Uint32 groupcount_y, Uint32 groupcount_z)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)compute_pass;

	flush_compute(command_buffer);
	vkCmdDispatch(command_buffer->commands, groupcount_x, groupcount_y, groupcount_z);
}

void backend_dispatch_compute_indirect(SDL_GPUComputePass *compute_pass, SDL_GPUBuffer *buffer, Uint32 offset)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)compute_pass;

	flush_compute(command_buffer);
	vkCmdDispatchIndirect(command_buffer->commands, buffer->buffer, offset);
}

void backend_end_compute_pass(SDL_GPUComputePass *compute_pass)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)compute_pass;

	pass_textures_rest(command_buffer, VK_IMAGE_LAYOUT_GENERAL);
	command_buffer->buffers_written = command_buffer->buffers_written || command_buffer->written_buffer_count > 0;
	command_buffer->compute_pipeline = NULL;
}

// Copies

SDL_GPUCopyPass *backend_begin_copy_pass(SDL_GPUCommandBuffer *command_buffer)
{
	return (SDL_GPUCopyPass *)command_buffer;
}

void backend_end_copy_pass(SDL_GPUCopyPass *copy_pass)
{
}

static void fill_layers(VkImageSubresourceLayers *layers, const SDL_GPUTexture *texture, uint32_t level, uint32_t layer)
{
	// (a depth texture is copied by its depth)
	layers->aspectMask = (texture->aspect & VK_IMAGE_ASPECT_DEPTH_BIT) != 0 ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT;
	layers->mipLevel = level;
	layers->baseArrayLayer = texture->type == SDL_GPU_TEXTURETYPE_3D ? 0 : layer;
	layers->layerCount = 1;
}

// An upload's bytes into the command buffer's upload memory: the buffer
// and the place in it the copy is then recorded from
static bool upload_place(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUTransferBuffer *transfer, uint32_t offset, uint32_t size,
	VkBuffer *buffer_out, VkDeviceSize *offset_out)
{
	upload_chunk_t *chunk = command_buffer->upload_chunks;
	uint32_t at;

	if (transfer->upload_bytes == NULL || offset >= transfer->size)
	{
		return false;
	}
	size = SDL_min(size, transfer->size - offset);
	// (a place that suits any format's texel)
	at = chunk != NULL ? (chunk->used + 15u) & ~15u : 0;
	if (chunk == NULL || at + size > chunk->size)
	{
		uint32_t chunk_size = SDL_max(size, UPLOAD_CHUNK_BYTES);

		chunk = chunk_size == UPLOAD_CHUNK_BYTES ? vk->free_upload_chunks : NULL;
		if (chunk != NULL)
		{
			vk->free_upload_chunks = chunk->next;
		}
		else
		{
			chunk = SDL_calloc(1, sizeof(*chunk));
			if (chunk == NULL || !make_buffer(chunk_size, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, BUFFER_WRITTEN_BY_CPU, &chunk->buffer, &chunk->allocation))
			{
				SDL_free(chunk);
				return false;
			}
			chunk->size = chunk_size;
		}
		chunk->used = 0;
		chunk->next = command_buffer->upload_chunks;
		command_buffer->upload_chunks = chunk;
		at = 0;
	}
	SDL_memcpy((uint8_t *)allocation_mapped(&chunk->allocation) + at, transfer->upload_bytes + offset, size);
	chunk->used = at + size;
	*buffer_out = chunk->buffer;
	*offset_out = at;
	return true;
}

void backend_upload_to_texture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureTransferInfo *source, const SDL_GPUTextureRegion *destination, bool cycle)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)copy_pass;
	SDL_GPUTexture *texture = destination->texture;
	VkBufferImageCopy region;

	VkBuffer buffer;
	uint32_t depth = texture->type == SDL_GPU_TEXTURETYPE_3D ? SDL_max(destination->d, 1u) : 1;

	SDL_zero(region);
	// (its bytes: rows of pixels_per_row texels where the source says so)
	if (!upload_place(command_buffer, source->transfer_buffer, source->offset, SDL_CalculateGPUTextureFormatSize(texture->described_format,
			source->pixels_per_row != 0 ? source->pixels_per_row : destination->w, source->rows_per_layer != 0 ? source->rows_per_layer : destination->h,
			depth), &buffer, &region.bufferOffset))
	{
		return;
	}
	region.bufferRowLength = source->pixels_per_row;
	region.bufferImageHeight = source->rows_per_layer;
	fill_layers(&region.imageSubresource, texture, destination->mip_level, destination->layer);
	region.imageOffset.x = (int32_t)destination->x;
	region.imageOffset.y = (int32_t)destination->y;
	region.imageOffset.z = texture->type == SDL_GPU_TEXTURETYPE_3D ? (int32_t)destination->z : 0;
	region.imageExtent.width = destination->w;
	region.imageExtent.height = destination->h;
	region.imageExtent.depth = depth;
	texture_move(command_buffer, texture, destination->mip_level, 1, destination->layer, 1, texture->resting, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	vkCmdCopyBufferToImage(command_buffer->commands, buffer, texture->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
	texture_move(command_buffer, texture, destination->mip_level, 1, destination->layer, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, texture->resting);
}

void backend_upload_to_buffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUTransferBufferLocation *source, const SDL_GPUBufferRegion *destination, bool cycle)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)copy_pass;
	VkBufferCopy region = { 0, destination->offset, destination->size };
	VkBuffer buffer;

	if (!upload_place(command_buffer, source->transfer_buffer, source->offset, destination->size, &buffer, &region.srcOffset))
	{
		return;
	}
	// (after whatever wrote this buffer before: a compute pass, a copy)
	wait_for_buffers(command_buffer);
	vkCmdCopyBuffer(command_buffer->commands, buffer, destination->buffer->buffer, 1, &region);
	command_buffer->buffers_written = true;
}

void backend_download_from_texture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureRegion *source, const SDL_GPUTextureTransferInfo *destination)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)copy_pass;
	SDL_GPUTexture *texture = source->texture;
	VkBufferImageCopy region;

	SDL_zero(region);
	region.bufferOffset = destination->offset;
	region.bufferRowLength = destination->pixels_per_row;
	region.bufferImageHeight = destination->rows_per_layer;
	fill_layers(&region.imageSubresource, texture, source->mip_level, source->layer);
	region.imageOffset.x = (int32_t)source->x;
	region.imageOffset.y = (int32_t)source->y;
	region.imageOffset.z = texture->type == SDL_GPU_TEXTURETYPE_3D ? (int32_t)source->z : 0;
	region.imageExtent.width = source->w;
	region.imageExtent.height = source->h;
	region.imageExtent.depth = texture->type == SDL_GPU_TEXTURETYPE_3D ? SDL_max(source->d, 1u) : 1;
	texture_move(command_buffer, texture, source->mip_level, 1, source->layer, 1, texture->resting, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	vkCmdCopyImageToBuffer(command_buffer->commands, texture->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, destination->transfer_buffer->buffer, 1,
		&region);
	texture_move(command_buffer, texture, source->mip_level, 1, source->layer, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, texture->resting);
}

void backend_download_from_buffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUBufferRegion *source, const SDL_GPUTransferBufferLocation *destination)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)copy_pass;
	VkBufferCopy region = { source->offset, destination->offset, source->size };

	wait_for_buffers(command_buffer);
	vkCmdCopyBuffer(command_buffer->commands, source->buffer->buffer, destination->transfer_buffer->buffer, 1, &region);
}

void backend_copy_texture_to_texture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureLocation *source, const SDL_GPUTextureLocation *destination, Uint32 w,
	Uint32 h, Uint32 d, bool cycle)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)copy_pass;
	SDL_GPUTexture *from = source->texture;
	SDL_GPUTexture *to = destination->texture;
	VkImageCopy region;

	SDL_zero(region);
	fill_layers(&region.srcSubresource, from, source->mip_level, source->layer);
	fill_layers(&region.dstSubresource, to, destination->mip_level, destination->layer);
	// (both of a depth texture's parts, where it has two)
	region.srcSubresource.aspectMask = from->aspect;
	region.dstSubresource.aspectMask = to->aspect;
	region.srcOffset.x = (int32_t)source->x;
	region.srcOffset.y = (int32_t)source->y;
	region.srcOffset.z = from->type == SDL_GPU_TEXTURETYPE_3D ? (int32_t)source->z : 0;
	region.dstOffset.x = (int32_t)destination->x;
	region.dstOffset.y = (int32_t)destination->y;
	region.dstOffset.z = to->type == SDL_GPU_TEXTURETYPE_3D ? (int32_t)destination->z : 0;
	region.extent.width = w;
	region.extent.height = h;
	region.extent.depth = from->type == SDL_GPU_TEXTURETYPE_3D ? SDL_max(d, 1u) : 1;
	texture_move(command_buffer, from, source->mip_level, 1, source->layer, 1, from->resting, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	texture_move(command_buffer, to, destination->mip_level, 1, destination->layer, 1, to->resting, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	vkCmdCopyImage(command_buffer->commands, from->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
	texture_move(command_buffer, from, source->mip_level, 1, source->layer, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, from->resting);
	texture_move(command_buffer, to, destination->mip_level, 1, destination->layer, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, to->resting);
}

void backend_copy_buffer_to_buffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUBufferLocation *source, const SDL_GPUBufferLocation *destination, Uint32 size,
	bool cycle)
{
	SDL_GPUCommandBuffer *command_buffer = (SDL_GPUCommandBuffer *)copy_pass;
	VkBufferCopy region = { source->offset, destination->offset, size };

	wait_for_buffers(command_buffer);
	vkCmdCopyBuffer(command_buffer->commands, source->buffer->buffer, destination->buffer->buffer, 1, &region);
	command_buffer->buffers_written = true;
}

// Rays: acceleration structures. A bottom one of a model's triangles, a
// top one of instances of those (the scene's: backend_table_rays puts it
// where the fragment shaders' ray queries read it). Each is built by a
// command, so in the order of everything else a command buffer holds
struct gpu_ray_structure
{
	VkAccelerationStructureKHR structure;
	VkBuffer buffer;
	allocation_t allocation;
	VkDeviceAddress address;           // a bottom one's: what an instance of it tells
	VkDeviceSize bytes;
	bool top;
	// (a top one's: how many instances it was made for, their buffer on
	// the card, and the scratch memory each building of it uses again)
	uint32_t most_instances;
	VkBuffer instance_buffer;
	allocation_t instance_allocation;
	VkBuffer scratch_buffer;
	allocation_t scratch_allocation;
	VkDeviceAddress scratch_address;
};

static void destroy_ray_structure(void *object)
{
	gpu_ray_structure_t *structure = object;

	if (structure->structure != VK_NULL_HANDLE)
	{
		vk->destroy_structure(vk->device, structure->structure, NULL);
	}
	if (structure->buffer != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(vk->device, structure->buffer, NULL);
		memory_free(&structure->allocation);
		vk->ray_bytes -= SDL_min(vk->ray_bytes, structure->bytes);
	}
	if (structure->instance_buffer != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(vk->device, structure->instance_buffer, NULL);
		memory_free(&structure->instance_allocation);
	}
	if (structure->scratch_buffer != VK_NULL_HANDLE)
	{
		vkDestroyBuffer(vk->device, structure->scratch_buffer, NULL);
		memory_free(&structure->scratch_allocation);
	}
	SDL_free(structure);
}

static VkDeviceAddress buffer_address(VkBuffer buffer)
{
	VkBufferDeviceAddressInfo info = { .sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, NULL, buffer };

	return vkGetBufferDeviceAddress(vk->device, &info);
}

// Scratch memory for a building: a buffer, and an address in it that is
// the multiple the card asks for
static bool make_scratch(VkDeviceSize size, VkBuffer *buffer, allocation_t *allocation, VkDeviceAddress *address)
{
	VkDeviceSize alignment = vk->scratch_alignment;

	if (!make_buffer(size + alignment, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, BUFFER_ON_CARD, buffer,
		allocation))
	{
		return false;
	}
	*address = (buffer_address(*buffer) + alignment - 1) / alignment * alignment;
	return true;
}

// The structure itself, of a kind and a size, in a buffer of its own
static bool make_structure(gpu_ray_structure_t *structure, VkAccelerationStructureTypeKHR type, VkDeviceSize size)
{
	VkAccelerationStructureCreateInfoKHR info = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR };
	VkAccelerationStructureDeviceAddressInfoKHR address = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR };

	if (!make_buffer(size, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT, BUFFER_ON_CARD,
		&structure->buffer, &structure->allocation))
	{
		return false;
	}
	info.buffer = structure->buffer;
	info.size = size;
	info.type = type;
	vk->ray_bytes += size;
	structure->bytes = size;
	if (vk->create_structure(vk->device, &info, NULL, &structure->structure) != VK_SUCCESS)
	{
		structure->structure = VK_NULL_HANDLE;
		return false;
	}
	address.accelerationStructure = structure->structure;
	structure->address = vk->structure_address(vk->device, &address);
	return true;
}

bool backend_rays_available(SDL_GPUDevice *device)
{
	return device->rays;
}

bool backend_rays_packed_available(SDL_GPUDevice *device)
{
	if (!device->rays)
	{
		return false;
	}
	if (!device->rays_packed_asked)
	{
		VkFormatProperties properties;

		SDL_zero(properties);
		vkGetPhysicalDeviceFormatProperties(device->physical, VK_FORMAT_R16G16B16A16_SNORM, &properties);
		device->rays_packed = (properties.bufferFeatures & VK_FORMAT_FEATURE_ACCELERATION_STRUCTURE_VERTEX_BUFFER_BIT_KHR) != 0;
		device->rays_packed_asked = true;
		SDL_Log("GPU: bottom structures from 16 bit positions: %s", device->rays_packed ? "yes" : "no (the card's format says not)");
	}
	return device->rays_packed;
}

Uint64 backend_ray_bytes(SDL_GPUDevice *device)
{
	return device->ray_bytes;
}

void backend_memory(SDL_GPUDevice *device, backend_memory_t *memory)
{
	VkPhysicalDeviceMemoryBudgetPropertiesEXT budget = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_BUDGET_PROPERTIES_EXT };
	VkPhysicalDeviceMemoryProperties2 properties = { .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_MEMORY_PROPERTIES_2,
		device->memory_budget ? &budget : NULL };

	SDL_zerop(memory);
	vkGetPhysicalDeviceMemoryProperties2(device->physical, &properties);
	memory->driver_told = device->memory_budget;
	for (uint32_t heap = 0; heap < properties.memoryProperties.memoryHeapCount; heap++)
	{
		if ((properties.memoryProperties.memoryHeaps[heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0)
		{
			memory->card_size += properties.memoryProperties.memoryHeaps[heap].size;
			memory->driver_used += budget.heapUsage[heap];
			memory->driver_budget += budget.heapBudget[heap];
		}
	}
	for (const memory_block_t *block = device->blocks; block != NULL; block = block->next)
	{
		uint32_t heap = device->memory_properties.memoryTypes[block->memory_type].heapIndex;

		if ((device->memory_properties.memoryHeaps[heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) == 0)
		{
			memory->host_taken += block->size;
			continue;
		}
		memory->taken += block->size;
		memory->used += block->size;
		memory->blocks++;
		for (int i = 0; i < block->free_count; i++)
		{
			memory->used -= block->free_ranges[i].size;
		}
	}
}

Uint64 backend_buffer_address(SDL_GPUDevice *device, SDL_GPUBuffer *buffer)
{
	return device->rays && buffer != NULL ? (Uint64)buffer_address(buffer->buffer) : 0;
}

gpu_ray_structure_t *backend_ray_bottom_create(SDL_GPUCommandBuffer *command_buffer, SDL_GPUBuffer *vertices, Uint32 vertex_offset,
	Uint32 vertex_stride, Uint32 vertex_count, SDL_GPUBuffer *indices, const gpu_ray_part_t *parts, Uint32 part_count, bool packed_positions)
{
	VkAccelerationStructureGeometryKHR geometries[GPU_RAY_PARTS_MAX];
	VkAccelerationStructureBuildRangeInfoKHR part_ranges[GPU_RAY_PARTS_MAX];
	Uint32 triangle_counts[GPU_RAY_PARTS_MAX];
	VkAccelerationStructureBuildGeometryInfoKHR build = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR };
	VkAccelerationStructureBuildSizesInfoKHR sizes = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
	const VkAccelerationStructureBuildRangeInfoKHR *ranges = part_ranges;
	gpu_ray_structure_t *structure;
	SDL_GPUBuffer *scratch;
	VkDeviceAddress scratch_address;
	VkDeviceAddress vertex_address;
	VkDeviceAddress index_address;
	Uint32 triangle_total = 0;

	if (!vk->rays || command_buffer == NULL || vertices == NULL || indices == NULL || vertex_count == 0 || parts == NULL || part_count == 0
		|| part_count > GPU_RAY_PARTS_MAX || (packed_positions && !backend_rays_packed_available(vk)))
	{
		return NULL;
	}
	vertex_address = buffer_address(vertices->buffer) + vertex_offset;
	index_address = buffer_address(indices->buffer);
	// (a position three floats at the start of each vertex; 32 bit
	// indices, counted from the first vertex. A part solid: a ray query
	// takes a triangle of it as hit without asking; not solid: the shader
	// is asked of each, and says whether it is there, a leaf's card)
	SDL_zeroa(geometries);
	for (Uint32 i = 0; i < part_count; i++)
	{
		VkAccelerationStructureGeometryKHR *geometry = &geometries[i];

		if (parts[i].triangle_count == 0)
		{
			return NULL;
		}
		geometry->sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR;
		geometry->geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR;
		geometry->flags = parts[i].solid ? VK_GEOMETRY_OPAQUE_BIT_KHR : 0;
		geometry->geometry.triangles.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR;
		geometry->geometry.triangles.vertexFormat = packed_positions ? VK_FORMAT_R16G16B16A16_SNORM : VK_FORMAT_R32G32B32_SFLOAT;
		geometry->geometry.triangles.vertexData.deviceAddress = vertex_address;
		geometry->geometry.triangles.vertexStride = vertex_stride;
		geometry->geometry.triangles.maxVertex = vertex_count - 1;
		geometry->geometry.triangles.indexType = VK_INDEX_TYPE_UINT32;
		geometry->geometry.triangles.indexData.deviceAddress = index_address + parts[i].index_offset;
		part_ranges[i] = (VkAccelerationStructureBuildRangeInfoKHR){ parts[i].triangle_count, 0, 0, 0 };
		triangle_counts[i] = parts[i].triangle_count;
		triangle_total += parts[i].triangle_count;
	}
	build.type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR;
	build.flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR;
	build.mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
	build.geometryCount = part_count;
	build.pGeometries = geometries;
	vk->structure_sizes(vk->device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &build, triangle_counts, &sizes);
	structure = SDL_calloc(1, sizeof(*structure));
	scratch = SDL_calloc(1, sizeof(*scratch));
	if (structure == NULL || scratch == NULL || !make_structure(structure, VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR, sizes.accelerationStructureSize)
		|| !make_scratch(sizes.buildScratchSize, &scratch->buffer, &scratch->allocation, &scratch_address))
	{
		SDL_free(scratch);
		if (structure != NULL)
		{
			destroy_ray_structure(structure);
		}
		SDL_SetError("Vulkan: no acceleration structure of %u triangles", triangle_total);
		return NULL;
	}
	build.dstAccelerationStructure = structure->structure;
	build.scratchData.deviceAddress = scratch_address;
	// (after whatever wrote the vertices and the indices; what reads the
	// structure waits for this in its turn)
	wait_for_buffers(command_buffer);
	vk->build_structures(command_buffer->commands, 1, &build, &ranges);
	command_buffer->buffers_written = true;
	// (the scratch memory: gone once the building has run)
	doom(destroy_buffer, scratch);
	return structure;
}

// A top structure's one geometry: its instances, in its buffer
static void top_geometry(const gpu_ray_structure_t *top, VkAccelerationStructureGeometryKHR *geometry,
	VkAccelerationStructureBuildGeometryInfoKHR *build)
{
	geometry->geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR;
	geometry->geometry.instances.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR;
	geometry->geometry.instances.arrayOfPointers = VK_FALSE;
	geometry->geometry.instances.data.deviceAddress = top->instance_buffer != VK_NULL_HANDLE ? buffer_address(top->instance_buffer) : 0;
	build->type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR;
	build->flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_BUILD_BIT_KHR;
	build->mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR;
	build->geometryCount = 1;
	build->pGeometries = geometry;
}

gpu_ray_structure_t *backend_ray_top_create(SDL_GPUDevice *device, Uint32 most_instances)
{
	VkAccelerationStructureGeometryKHR geometry = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR };
	VkAccelerationStructureBuildGeometryInfoKHR build = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR };
	VkAccelerationStructureBuildSizesInfoKHR sizes = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR };
	gpu_ray_structure_t *top;

	if (!device->rays || most_instances == 0)
	{
		return NULL;
	}
	top = SDL_calloc(1, sizeof(*top));
	if (top == NULL)
	{
		return NULL;
	}
	top->top = true;
	top->most_instances = most_instances;
	if (make_buffer((VkDeviceSize)sizeof(VkAccelerationStructureInstanceKHR) * most_instances, VK_BUFFER_USAGE_TRANSFER_DST_BIT
			| VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR, BUFFER_ON_CARD,
			&top->instance_buffer, &top->instance_allocation))
	{
		top_geometry(top, &geometry, &build);
		vk->structure_sizes(vk->device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &build, &most_instances, &sizes);
		if (make_structure(top, VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, sizes.accelerationStructureSize)
			&& make_scratch(sizes.buildScratchSize, &top->scratch_buffer, &top->scratch_allocation, &top->scratch_address))
		{
			return top;
		}
	}
	else
	{
		top->instance_buffer = VK_NULL_HANDLE;
	}
	destroy_ray_structure(top);
	SDL_SetError("Vulkan: no acceleration structure of %u instances", most_instances);
	return NULL;
}

bool backend_ray_top_set(SDL_GPUCommandBuffer *command_buffer, gpu_ray_structure_t *top, const gpu_ray_instance_t *instances, Uint32 count)
{
	VkAccelerationStructureGeometryKHR geometry = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR };
	VkAccelerationStructureBuildGeometryInfoKHR build = { .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR };
	VkAccelerationStructureBuildRangeInfoKHR range = { 0, 0, 0, 0 };
	const VkAccelerationStructureBuildRangeInfoKHR *ranges = &range;
	uint32_t kept = 0;

	if (!vk->rays || command_buffer == NULL || top == NULL || !top->top || count > top->most_instances || (count > 0 && instances == NULL))
	{
		return false;
	}
	if (count > 0)
	{
		// The instances as the card reads them, through the command
		// buffer's upload memory into the structure's buffer: in the order
		// of the buildings before it, which may still read that buffer
		VkAccelerationStructureInstanceKHR *staged = SDL_calloc(count, sizeof(*staged));
		SDL_GPUTransferBuffer staging;
		VkBuffer upload_buffer = VK_NULL_HANDLE;
		VkDeviceSize upload_offset = 0;
		VkBufferCopy region;

		if (staged == NULL)
		{
			return false;
		}
		for (uint32_t i = 0; i < count; i++)
		{
			// (an instance of nothing is left out)
			if (instances[i].bottom == NULL || instances[i].bottom->top)
			{
				continue;
			}
			SDL_memcpy(staged[kept].transform.matrix, instances[i].transform, sizeof(float) * 12);
			staged[kept].instanceCustomIndex = instances[i].number & 0xFFFFFFu;
			staged[kept].mask = instances[i].mask != 0 ? instances[i].mask : 0xFFu;
			staged[kept].flags = instances[i].one_sided ? 0 : VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
			staged[kept].accelerationStructureReference = instances[i].bottom->address;
			kept++;
		}
		SDL_zero(staging);
		staging.size = (uint32_t)sizeof(*staged) * SDL_max(kept, 1u);
		staging.upload_bytes = (uint8_t *)staged;
		if (kept > 0 && !upload_place(command_buffer, &staging, 0, staging.size, &upload_buffer, &upload_offset))
		{
			SDL_free(staged);
			return false;
		}
		SDL_free(staged);
		if (kept > 0)
		{
			region.srcOffset = upload_offset;
			region.dstOffset = 0;
			region.size = (VkDeviceSize)sizeof(VkAccelerationStructureInstanceKHR) * kept;
			wait_for_buffers(command_buffer);
			vkCmdCopyBuffer(command_buffer->commands, upload_buffer, top->instance_buffer, 1, &region);
			command_buffer->buffers_written = true;
		}
	}
	top_geometry(top, &geometry, &build);
	build.dstAccelerationStructure = top->structure;
	build.scratchData.deviceAddress = top->scratch_address;
	range.primitiveCount = kept;
	// (after the instances' copy, the bottom structures' buildings and
	// whatever read this one as it was)
	command_buffer->buffers_written = true;
	wait_for_buffers(command_buffer);
	vk->build_structures(command_buffer->commands, 1, &build, &ranges);
	command_buffer->buffers_written = true;
	return true;
}

void backend_ray_structure_release(SDL_GPUDevice *device, gpu_ray_structure_t *structure)
{
	doom(destroy_ray_structure, structure);
}

void backend_table_rays(SDL_GPUDevice *device, gpu_ray_structure_t *top)
{
	VkWriteDescriptorSetAccelerationStructureKHR structures = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR };
	VkWriteDescriptorSet write = { .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, &structures };

	if (!device->rays || top == NULL || !top->top)
	{
		return;
	}
	// (what was sent and has not run yet reads the one before: let it run.
	// Another structure is a rare thing: the same one is built again)
	vkDeviceWaitIdle(device->device);
	structures.accelerationStructureCount = 1;
	structures.pAccelerationStructures = &top->structure;
	write.dstSet = device->table_set;
	write.dstBinding = 2;
	write.descriptorCount = 1;
	write.descriptorType = VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR;
	vkUpdateDescriptorSets(device->device, 1, &write, 0, NULL);
}

// A part of a level of a layer scaled into another texture's
static void blit(SDL_GPUCommandBuffer *command_buffer, SDL_GPUTexture *from, uint32_t from_level, uint32_t from_layer, const int32_t from_corners[6],
	SDL_GPUTexture *to, uint32_t to_level, uint32_t to_layer, const int32_t to_corners[6], VkFilter filter)
{
	VkImageBlit region;

	SDL_zero(region);
	fill_layers(&region.srcSubresource, from, from_level, from_layer);
	fill_layers(&region.dstSubresource, to, to_level, to_layer);
	SDL_memcpy(region.srcOffsets, from_corners, sizeof(region.srcOffsets));
	SDL_memcpy(region.dstOffsets, to_corners, sizeof(region.dstOffsets));
	texture_move(command_buffer, from, from_level, 1, from_layer, 1, from->resting, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL);
	texture_move(command_buffer, to, to_level, 1, to_layer, 1, to->resting, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
	vkCmdBlitImage(command_buffer->commands, from->image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, to->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region,
		filter);
	texture_move(command_buffer, from, from_level, 1, from_layer, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, from->resting);
	texture_move(command_buffer, to, to_level, 1, to_layer, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, to->resting);
}

void backend_generate_mipmaps_for_texture(SDL_GPUCommandBuffer *command_buffer, SDL_GPUTexture *texture)
{
	for (uint32_t layer = 0; layer < texture->layers; layer++)
	{
		for (uint32_t level = 1; level < texture->levels; level++)
		{
			int32_t from_corners[6] = { 0, 0, 0, (int32_t)SDL_max(texture->width >> (level - 1), 1u), (int32_t)SDL_max(texture->height >> (level - 1), 1u),
				(int32_t)SDL_max(texture->depth >> (level - 1), 1u) };
			int32_t to_corners[6] = { 0, 0, 0, (int32_t)SDL_max(texture->width >> level, 1u), (int32_t)SDL_max(texture->height >> level, 1u),
				(int32_t)SDL_max(texture->depth >> level, 1u) };

			blit(command_buffer, texture, level - 1, layer, from_corners, texture, level, layer, to_corners, VK_FILTER_LINEAR);
		}
	}
}

void backend_blit_texture(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUBlitInfo *info)
{
	int32_t from_corners[6] = { (int32_t)info->source.x, (int32_t)info->source.y, 0, (int32_t)(info->source.x + info->source.w),
		(int32_t)(info->source.y + info->source.h), 1 };
	int32_t to_corners[6] = { (int32_t)info->destination.x, (int32_t)info->destination.y, 0, (int32_t)(info->destination.x + info->destination.w),
		(int32_t)(info->destination.y + info->destination.h), 1 };

	blit(command_buffer, info->source.texture, info->source.mip_level, info->source.layer_or_depth_plane, from_corners, info->destination.texture,
		info->destination.mip_level, info->destination.layer_or_depth_plane, to_corners,
		info->filter == SDL_GPU_FILTER_LINEAR ? VK_FILTER_LINEAR : VK_FILTER_NEAREST);
}

// The card's clock

bool backend_timestamps_begin_frame(SDL_GPUCommandBuffer *command_buffer, Uint64 *nanoseconds, Uint32 slot_count)
{
	uint32_t next = (vk->timestamp_frame + 1) % TIMESTAMP_FRAMES;
	uint32_t count = SDL_min(slot_count, (uint32_t)TIMESTAMP_SLOTS);

	if (vk->timestamp_pool == VK_NULL_HANDLE)
	{
		return false;
	}
	// The set whose turn it is again: read (what of it is there), then
	// begun anew for this frame
	bool any_marked = false;

	for (int word = 0; word < TIMESTAMP_WORDS; word++)
	{
		any_marked = any_marked || vk->timestamp_marked[next][word] != 0;
	}
	if (any_marked)
	{
		// (a query's value, then whether it is there)
		uint64_t results[TIMESTAMP_SLOTS][2];
		uint64_t mask = vk->timestamp_bits >= 64 ? UINT64_MAX : ((uint64_t)1 << vk->timestamp_bits) - 1;

		SDL_zeroa(results);
		vkGetQueryPoolResults(vk->device, vk->timestamp_pool, next * TIMESTAMP_SLOTS, TIMESTAMP_SLOTS, sizeof(results), results, sizeof(results[0]),
			VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
		for (uint32_t i = 0; i < count; i++)
		{
			if ((vk->timestamp_marked[next][i / 64] & ((uint64_t)1 << (i % 64))) != 0 && results[i][1] != 0)
			{
				nanoseconds[i] = (uint64_t)((double)(results[i][0] & mask) * (double)vk->properties.limits.timestampPeriod);
			}
		}
	}
	vkCmdResetQueryPool(command_buffer->commands, vk->timestamp_pool, next * TIMESTAMP_SLOTS, TIMESTAMP_SLOTS);
	SDL_zeroa(vk->timestamp_marked[next]);
	vk->timestamp_frame = next;
	vk->timestamp_sequence = command_buffer->sequence;
	return true;
}

void backend_write_timestamp(SDL_GPUCommandBuffer *command_buffer, Uint32 slot)
{
	uint64_t bit = (uint64_t)1 << (slot % 64u);

	// (in the command buffer the set was begun in, a slot once: a query is
	// written once between two resets)
	if (vk->timestamp_pool == VK_NULL_HANDLE || slot >= TIMESTAMP_SLOTS || command_buffer->sequence != vk->timestamp_sequence
		|| (vk->timestamp_marked[vk->timestamp_frame][slot / 64] & bit) != 0)
	{
		return;
	}
	vk->timestamp_marked[vk->timestamp_frame][slot / 64] |= bit;
	vkCmdWriteTimestamp2(command_buffer->commands, VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, vk->timestamp_pool,
		vk->timestamp_frame * TIMESTAMP_SLOTS + slot);
}

// Whether some draws reached the picture

bool backend_occlusion_begin_frame(SDL_GPUCommandBuffer *command_buffer, bool *known, Uint32 *pixels, Uint32 slot_count)
{
	uint32_t next = (vk->occlusion_frame + 1) % OCCLUSION_FRAMES;
	uint32_t count = SDL_min(slot_count, (uint32_t)OCCLUSION_SLOTS);

	if (vk->occlusion_pool == VK_NULL_HANDLE)
	{
		return false;
	}
	// The set whose turn it is again: read (what of it is there), then
	// begun anew for this frame
	if (vk->occlusion_ended[next] != 0)
	{
		// (a query's count, then whether it is there)
		uint64_t results[OCCLUSION_SLOTS][2];

		SDL_zeroa(results);
		vkGetQueryPoolResults(vk->device, vk->occlusion_pool, next * OCCLUSION_SLOTS, OCCLUSION_SLOTS, sizeof(results), results, sizeof(results[0]),
			VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
		for (uint32_t i = 0; i < count; i++)
		{
			if ((vk->occlusion_ended[next] & (1u << i)) != 0 && results[i][1] != 0)
			{
				known[i] = true;
				// (counted, or whether any alone: then as many as can be)
				pixels[i] = results[i][0] == 0 ? 0u : (vk->occlusion_precise ? (uint32_t)SDL_min(results[i][0], (uint64_t)UINT32_MAX) : UINT32_MAX);
			}
		}
	}
	vkCmdResetQueryPool(command_buffer->commands, vk->occlusion_pool, next * OCCLUSION_SLOTS, OCCLUSION_SLOTS);
	vk->occlusion_begun[next] = 0;
	vk->occlusion_ended[next] = 0;
	vk->occlusion_frame = next;
	vk->occlusion_sequence = command_buffer->sequence;
	return true;
}

void backend_occlusion_begin(SDL_GPUCommandBuffer *command_buffer, Uint32 slot)
{
	uint32_t bit = 1u << (slot & 31u);

	// (in the command buffer the set was begun in, a slot once: a query is
	// asked once between two resets)
	if (vk->occlusion_pool == VK_NULL_HANDLE || slot >= OCCLUSION_SLOTS || command_buffer->sequence != vk->occlusion_sequence
		|| (vk->occlusion_begun[vk->occlusion_frame] & bit) != 0)
	{
		return;
	}
	vk->occlusion_begun[vk->occlusion_frame] |= bit;
	// (the pixels counted where the card can; whether any, which every card answers)
	vkCmdBeginQuery(command_buffer->commands, vk->occlusion_pool, vk->occlusion_frame * OCCLUSION_SLOTS + slot,
		vk->occlusion_precise ? VK_QUERY_CONTROL_PRECISE_BIT : 0);
}

void backend_occlusion_end(SDL_GPUCommandBuffer *command_buffer, Uint32 slot)
{
	uint32_t bit = 1u << (slot & 31u);

	// (what was begun, once)
	if (vk->occlusion_pool == VK_NULL_HANDLE || slot >= OCCLUSION_SLOTS || command_buffer->sequence != vk->occlusion_sequence
		|| (vk->occlusion_begun[vk->occlusion_frame] & bit) == 0 || (vk->occlusion_ended[vk->occlusion_frame] & bit) != 0)
	{
		return;
	}
	vk->occlusion_ended[vk->occlusion_frame] |= bit;
	vkCmdEndQuery(command_buffer->commands, vk->occlusion_pool, vk->occlusion_frame * OCCLUSION_SLOTS + slot);
}

// What the card did for some draws, counted

bool backend_statistics_begin_frame(SDL_GPUCommandBuffer *command_buffer, bool *known, Uint64 *counts, Uint32 slot_count, Uint32 statistic_count)
{
	uint32_t next = (vk->statistics_frame + 1) % STATISTICS_FRAMES;
	uint32_t count = SDL_min(slot_count, (uint32_t)STATISTICS_SLOTS);
	uint32_t statistics = SDL_min(statistic_count, (uint32_t)STATISTICS_COUNTED);

	if (vk->statistics_pool == VK_NULL_HANDLE)
	{
		return false;
	}
	// The set whose turn it is again: read (what of it is there), then
	// begun anew for this frame
	if (vk->statistics_ended[next] != 0)
	{
		// (a query's counts, then whether they are there)
		uint64_t results[STATISTICS_SLOTS][STATISTICS_COUNTED + 1];

		SDL_zeroa(results);
		vkGetQueryPoolResults(vk->device, vk->statistics_pool, next * STATISTICS_SLOTS, STATISTICS_SLOTS, sizeof(results), results,
			sizeof(results[0]), VK_QUERY_RESULT_64_BIT | VK_QUERY_RESULT_WITH_AVAILABILITY_BIT);
		for (uint32_t i = 0; i < count; i++)
		{
			if ((vk->statistics_ended[next] & (1u << i)) != 0 && results[i][STATISTICS_COUNTED] != 0)
			{
				known[i] = true;
				for (uint32_t j = 0; j < statistics; j++)
				{
					counts[i * statistic_count + j] = results[i][j];
				}
			}
		}
	}
	vkCmdResetQueryPool(command_buffer->commands, vk->statistics_pool, next * STATISTICS_SLOTS, STATISTICS_SLOTS);
	vk->statistics_begun[next] = 0;
	vk->statistics_ended[next] = 0;
	vk->statistics_frame = next;
	vk->statistics_sequence = command_buffer->sequence;
	return true;
}

void backend_statistics_begin(SDL_GPUCommandBuffer *command_buffer, Uint32 slot)
{
	uint32_t bit = 1u << (slot & 31u);
	uint32_t frame = vk->statistics_frame;

	// (in the command buffer the set was begun in, a slot once, and one
	// open at a time: the card counts one query of a kind at once)
	if (vk->statistics_pool == VK_NULL_HANDLE || slot >= STATISTICS_SLOTS || command_buffer->sequence != vk->statistics_sequence
		|| (vk->statistics_begun[frame] & bit) != 0 || vk->statistics_begun[frame] != vk->statistics_ended[frame])
	{
		return;
	}
	vk->statistics_begun[frame] |= bit;
	vkCmdBeginQuery(command_buffer->commands, vk->statistics_pool, frame * STATISTICS_SLOTS + slot, 0);
}

void backend_statistics_end(SDL_GPUCommandBuffer *command_buffer, Uint32 slot)
{
	uint32_t bit = 1u << (slot & 31u);
	uint32_t frame = vk->statistics_frame;

	// (what was begun, once)
	if (vk->statistics_pool == VK_NULL_HANDLE || slot >= STATISTICS_SLOTS || command_buffer->sequence != vk->statistics_sequence
		|| (vk->statistics_begun[frame] & bit) == 0 || (vk->statistics_ended[frame] & bit) != 0)
	{
		return;
	}
	vk->statistics_ended[frame] |= bit;
	vkCmdEndQuery(command_buffer->commands, vk->statistics_pool, frame * STATISTICS_SLOTS + slot);
}

// The end

void backend_destroy_device(SDL_GPUDevice *device)
{
	if (device == NULL)
	{
		return;
	}
	if (device->device != VK_NULL_HANDLE)
	{
		submit_setup();
		vkDeviceWaitIdle(device->device);
		collect_finished();
		backend_release_texture(device, device->nothing_texture);
		backend_release_sampler(device, device->nothing_sampler);
		backend_release_buffer(device, device->nothing_buffer);
		destroy_doomed(true);
		for (int i = 0; i < COMMAND_BUFFERS_MOST; i++)
		{
			SDL_GPUCommandBuffer *command_buffer = &device->command_buffers[i];

			for (int pool = 0; pool < command_buffer->descriptor_pool_count; pool++)
			{
				vkDestroyDescriptorPool(device->device, command_buffer->descriptor_pools[pool], NULL);
			}
			SDL_free(command_buffer->descriptor_pools);
			if (command_buffer->pool != VK_NULL_HANDLE)
			{
				vkDestroyCommandPool(device->device, command_buffer->pool, NULL);
			}
		}
		while (device->free_upload_chunks != NULL)
		{
			upload_chunk_t *chunk = device->free_upload_chunks;

			device->free_upload_chunks = chunk->next;
			vkDestroyBuffer(device->device, chunk->buffer, NULL);
			memory_free(&chunk->allocation);
			SDL_free(chunk);
		}
		while (device->free_chunks != NULL)
		{
			uniform_chunk_t *chunk = device->free_chunks;

			device->free_chunks = chunk->next;
			vkDestroyBuffer(device->device, chunk->buffer, NULL);
			memory_free(&chunk->allocation);
			SDL_free(chunk);
		}
		for (int i = 0; i < device->free_fence_count; i++)
		{
			vkDestroyFence(device->device, device->free_fences[i]->fence, NULL);
			SDL_free(device->free_fences[i]);
		}
		for (int i = 0; i < device->layout_count; i++)
		{
			vkDestroyDescriptorSetLayout(device->device, device->layouts[i].layout, NULL);
		}
		for (uint32_t i = 0; i <= UNIFORM_SLOTS; i++)
		{
			if (device->uniform_layouts[i] != VK_NULL_HANDLE)
			{
				vkDestroyDescriptorSetLayout(device->device, device->uniform_layouts[i], NULL);
			}
		}
		if (device->timestamp_pool != VK_NULL_HANDLE)
		{
			vkDestroyQueryPool(device->device, device->timestamp_pool, NULL);
		}
		if (device->occlusion_pool != VK_NULL_HANDLE)
		{
			vkDestroyQueryPool(device->device, device->occlusion_pool, NULL);
		}
		if (device->statistics_pool != VK_NULL_HANDLE)
		{
			vkDestroyQueryPool(device->device, device->statistics_pool, NULL);
		}
		if (device->table_pool != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorPool(device->device, device->table_pool, NULL);
		}
		if (device->table_layout != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorSetLayout(device->device, device->table_layout, NULL);
		}
		if (device->uniform_pool != VK_NULL_HANDLE)
		{
			vkDestroyDescriptorPool(device->device, device->uniform_pool, NULL);
		}
		while (device->blocks != NULL)
		{
			memory_block_t *block = device->blocks;

			device->blocks = block->next;
			vkFreeMemory(device->device, block->memory, NULL);
			SDL_free(block->free_ranges);
			SDL_free(block);
		}
		vkDestroyDevice(device->device, NULL);
	}
	if (device->messenger != VK_NULL_HANDLE)
	{
		PFN_vkDestroyDebugUtilsMessengerEXT destroy
			= (PFN_vkDestroyDebugUtilsMessengerEXT)vkGetInstanceProcAddr(device->instance, "vkDestroyDebugUtilsMessengerEXT");

		if (destroy != NULL)
		{
			destroy(device->instance, device->messenger, NULL);
		}
	}
	if (device->instance != VK_NULL_HANDLE)
	{
		vkDestroyInstance(device->instance, NULL);
	}
	SDL_free(device->free_fences);
	SDL_free(device->layouts);
	SDL_free(device->doomed);
	SDL_free(device);
	vk = NULL;
	setup_buffer = NULL;
}
