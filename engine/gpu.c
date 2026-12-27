// The GPU layer over the engine's Vulkan backend (gpu_backend.h). See gpu.h.

#include "gpu.h"
#include "gpu_backend.h"
#include "profile.h"

#include "file_io.h"

gpu_t gpu;

static void vram_release_left(void);

// The staging area and transfer buffer start this big and grow when a
// frame (or the first upload of a big map) asks for more
#define STAGING_START_BYTES (4u * 1024u * 1024u)
// Uploads are aligned like this in the staging area (texel blocks, floats)
#define STAGING_ALIGNMENT 16u

static SDL_GPUSampler *make_sampler_biased(SDL_GPUFilter filter, SDL_GPUSamplerMipmapMode mipmap_mode, SDL_GPUSamplerAddressMode address_mode,
	float anisotropy, bool compare, float bias)
{
	SDL_GPUSamplerCreateInfo info;

	SDL_zero(info);
	info.mip_lod_bias = bias;
	info.min_filter = filter;
	info.mag_filter = filter;
	info.mipmap_mode = mipmap_mode;
	info.address_mode_u = address_mode;
	info.address_mode_v = address_mode;
	info.address_mode_w = address_mode;
	info.max_lod = 1000.0f;
	if (anisotropy > 1.0f)
	{
		info.enable_anisotropy = true;
		info.max_anisotropy = anisotropy;
	}
	if (compare)
	{
		info.enable_compare = true;
		info.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
	}
	return backend_create_sampler(gpu.device, &info);
}

static SDL_GPUSampler *make_sampler(SDL_GPUFilter filter, SDL_GPUSamplerMipmapMode mipmap_mode, SDL_GPUSamplerAddressMode address_mode,
	float anisotropy, bool compare)
{
	return make_sampler_biased(filter, mipmap_mode, address_mode, anisotropy, compare, 0.0f);
}

// The texture table's slots as the layer knows them (gpu.h, gpu_table_*):
// what each holds, forgotten when either is released (its slot is then
// not to be read)
typedef struct
{
	const SDL_GPUTexture *texture;
	const SDL_GPUSampler *sampler;
} table_held_t;

static table_held_t *table_held;
static uint32_t table_held_end;        // one past the last slot ever taken
static uint64_t table_changes;         // how many times a slot's texture or sampler was released

static void table_forget(const SDL_GPUTexture *texture, const SDL_GPUSampler *sampler)
{
	for (uint32_t slot = 0; slot < table_held_end; slot++)
	{
		if ((texture != NULL && table_held[slot].texture == texture) || (sampler != NULL && table_held[slot].sampler == sampler))
		{
			table_held[slot].texture = NULL;
			table_held[slot].sampler = NULL;
			table_changes++;
		}
	}
}

SDL_GPUSampler *gpu_biased_sampler(float bias)
{
	if (gpu.device == NULL || SDL_fabsf(bias) < 0.01f)
	{
		return gpu.linear_repeat;
	}
	if (gpu.linear_repeat_biased == NULL || gpu.linear_repeat_bias != bias)
	{
		SDL_GPUSampler *fresh = make_sampler_biased(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERMIPMAPMODE_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
			gpu.maximum_anisotropy, false, bias);

		if (fresh == NULL)
		{
			return gpu.linear_repeat;
		}
		// (the old one let go once the GPU is done with it)
		if (gpu.linear_repeat_biased != NULL)
		{
			table_forget(NULL, gpu.linear_repeat_biased);
			backend_release_sampler(gpu.device, gpu.linear_repeat_biased);
		}
		gpu.linear_repeat_biased = fresh;
		gpu.linear_repeat_bias = bias;
	}
	return gpu.linear_repeat_biased;
}

static void apply_present_mode(void)
{
	SDL_GPUPresentMode mode = SDL_GPU_PRESENTMODE_VSYNC;

	if (!gpu.vsync)
	{
		if (backend_window_supports_present_mode(gpu.device, gpu.window, SDL_GPU_PRESENTMODE_IMMEDIATE))
		{
			mode = SDL_GPU_PRESENTMODE_IMMEDIATE;
		}
		else if (backend_window_supports_present_mode(gpu.device, gpu.window, SDL_GPU_PRESENTMODE_MAILBOX))
		{
			mode = SDL_GPU_PRESENTMODE_MAILBOX;
		}
	}
	if (!backend_set_swapchain_parameters(gpu.device, gpu.window, SDL_GPU_SWAPCHAINCOMPOSITION_SDR, mode))
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "GPU: cannot set the present mode: %s", SDL_GetError());
	}
}

bool gpu_create(SDL_Window *window, bool vsync, float anisotropy)
{
	// Validation layers on request: slow, but they explain every mistake
	bool debug = SDL_getenv("POTOP_GPU_DEBUG") != NULL;

	SDL_zero(gpu);
	gpu.device = backend_create_device(debug);
	if (gpu.device == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: no device (Vulkan needed): %s", SDL_GetError());
		return false;
	}
	if (window != NULL)
	{
		if (!backend_claim_window_for_device(gpu.device, window))
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: cannot draw into the window: %s", SDL_GetError());
			backend_destroy_device(gpu.device);
			gpu.device = NULL;
			return false;
		}
		gpu.window = window;
		gpu.vsync = vsync;
		// Three frames in flight (SDL's default two): the CPU may record one
		// more ahead while the GPU works (POTOP_FRAMES_IN_FLIGHT: 1..3)
		{
			const char *asked = SDL_getenv("POTOP_FRAMES_IN_FLIGHT");
			int frames = asked != NULL ? SDL_atoi(asked) : 3;

			if (!backend_set_allowed_frames_in_flight(gpu.device, (uint32_t)SDL_clamp(frames, 1, 3)))
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "GPU: cannot allow %d frames in flight: %s", frames, SDL_GetError());
			}
		}
		apply_present_mode();
		gpu.swapchain_format = backend_get_swapchain_texture_format(gpu.device, window);
		// (drawn straight only into a plain 8 bit picture: an sRGB one
		// would encode the post pass's already encoded colors again)
		gpu.direct_possible = gpu.swapchain_format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM
			|| gpu.swapchain_format == SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	}
	gpu.final_format = GPU_FINAL_FORMAT;

	gpu.depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
	gpu.shadow_depth_format = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
	gpu.scene_sample_count = SDL_GPU_SAMPLECOUNT_1;
	gpu.scene_samples = 1;
	if (!backend_texture_supports_format(gpu.device, gpu.depth_format, SDL_GPU_TEXTURETYPE_2D,
		SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER))
	{
		gpu.depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM;
		gpu.shadow_depth_format = SDL_GPU_TEXTUREFORMAT_D24_UNORM;
	}

	gpu.maximum_anisotropy = SDL_clamp(anisotropy, 1.0f, 16.0f);
	gpu.linear_repeat = make_sampler(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERMIPMAPMODE_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_REPEAT,
		gpu.maximum_anisotropy, false);
	gpu.linear_repeat_plain = make_sampler(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERMIPMAPMODE_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_REPEAT, 1.0f,
		false);
	gpu.linear_clamp = make_sampler(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERMIPMAPMODE_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE, 1.0f,
		false);
	gpu.nearest_clamp = make_sampler(SDL_GPU_FILTER_NEAREST, SDL_GPU_SAMPLERMIPMAPMODE_NEAREST, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		1.0f, false);
	gpu.shadow_compare = make_sampler(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERMIPMAPMODE_NEAREST, SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE,
		1.0f, true);

	SDL_Log("GPU: %s, window format %d, depth format %d%s", backend_get_device_driver(gpu.device), (int)gpu.swapchain_format,
		(int)gpu.depth_format, debug ? ", validation on" : "");
	return gpu.linear_repeat != NULL && gpu.linear_repeat_plain != NULL && gpu.linear_clamp != NULL && gpu.nearest_clamp != NULL && gpu.shadow_compare != NULL;
}

void gpu_set_anisotropy(float anisotropy)
{
	float wanted = SDL_clamp(anisotropy, 1.0f, 16.0f);
	SDL_GPUSampler *fresh;

	if (gpu.device == NULL || wanted == gpu.maximum_anisotropy)
	{
		return;
	}
	fresh = make_sampler(SDL_GPU_FILTER_LINEAR, SDL_GPU_SAMPLERMIPMAPMODE_LINEAR, SDL_GPU_SAMPLERADDRESSMODE_REPEAT, wanted, false);
	if (fresh == NULL)
	{
		return;
	}
	// (the old one is let go once the GPU is done with it; every binding
	// takes gpu.linear_repeat anew, and the texture table's slots are
	// written again: table_changes)
	table_forget(NULL, gpu.linear_repeat);
	backend_release_sampler(gpu.device, gpu.linear_repeat);
	gpu.linear_repeat = fresh;
	gpu.maximum_anisotropy = wanted;
	// (the biased one made again with it, when next asked)
	if (gpu.linear_repeat_biased != NULL)
	{
		table_forget(NULL, gpu.linear_repeat_biased);
		backend_release_sampler(gpu.device, gpu.linear_repeat_biased);
		gpu.linear_repeat_biased = NULL;
	}
}

void gpu_set_direct_present(bool direct)
{
	if (direct && !gpu.direct_possible && !gpu.direct_present)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "GPU: the window's picture (format %d) cannot be drawn into straight; copied to it",
			(int)gpu.swapchain_format);
	}
	gpu.direct_present = direct;
}

SDL_GPUTexture *gpu_final_target(void)
{
	if (gpu.command_buffer == NULL)
	{
		return NULL;
	}
	if (gpu.frame_direct && !gpu.frame_acquired)
	{
		uint64_t acquire_start = SDL_GetPerformanceCounter();
		SDL_GPUTexture *swapchain = NULL;
		uint32_t swapchain_width = 0;
		uint32_t swapchain_height = 0;

		gpu.frame_acquired = true;
		gpu_flush_uploads();
		if (!backend_wait_and_acquire_swapchain_texture(gpu.command_buffer, gpu.window, &swapchain, &swapchain_width, &swapchain_height))
		{
			swapchain = NULL;
		}
		frame_profile_end(FRAME_ACQUIRE, acquire_start);
		// (its own step in a frame's trace: the wait is the GPU's, still
		// busy with the frames before, not what the step before it did)
		trace_mark("the window's picture waited for (the GPU behind)");
		gpu.swapchain_texture = swapchain;
		if (swapchain != NULL)
		{
			// (its size may differ from the frame's for a frame while the
			// window is resized: the passes into it go by this)
			gpu.final_texture = swapchain;
			gpu.final_format = gpu.swapchain_format;
			gpu.final_width = swapchain_width;
			gpu.final_height = swapchain_height;
			gpu.window_width = swapchain_width;
			gpu.window_height = swapchain_height;
		}
		else
		{
			// (nothing to draw into: the frame is drawn into our own, and
			// thrown away)
			gpu.frame_direct = false;
		}
	}
	return gpu.final_texture;
}

void gpu_set_vsync(bool vsync)
{
	if (gpu.device != NULL && gpu.window != NULL && gpu.vsync != vsync)
	{
		gpu.vsync = vsync;
		apply_present_mode();
	}
}

void gpu_destroy(void)
{
	if (gpu.device == NULL)
	{
		return;
	}
	gpu_submit_work(NULL);
	backend_wait_for_idle(gpu.device);
	SDL_free(table_held);
	table_held = NULL;
	table_held_end = 0;
	backend_release_sampler(gpu.device, gpu.linear_repeat);
	backend_release_sampler(gpu.device, gpu.linear_repeat_plain);
	if (gpu.linear_repeat_biased != NULL)
	{
		backend_release_sampler(gpu.device, gpu.linear_repeat_biased);
	}
	backend_release_sampler(gpu.device, gpu.linear_clamp);
	backend_release_sampler(gpu.device, gpu.nearest_clamp);
	backend_release_sampler(gpu.device, gpu.shadow_compare);
	if (gpu.transfer_small != NULL)
	{
		frame_profile_count(FRAME_GPU_RELEASED, 1);
		backend_release_transfer_buffer(gpu.device, gpu.transfer_small);
		gpu.transfer_small = NULL;
	}
	if (gpu.transfer != NULL)
	{
		frame_profile_count(FRAME_GPU_RELEASED, 1);
		backend_release_transfer_buffer(gpu.device, gpu.transfer);
	}
	if (gpu.own_final_texture != NULL)
	{
		gpu_release_texture(gpu.own_final_texture);
	}
	SDL_free(gpu.staging);
	SDL_free(gpu.pending);
	SDL_free(gpu.mipmap_requests);
	vram_release_left();
	if (gpu.window != NULL)
	{
		backend_release_window_from_device(gpu.device, gpu.window);
	}
	backend_destroy_device(gpu.device);
	SDL_zero(gpu);
}

// ---------------------------------------------------------------------------
// Shaders

SDL_GPUShader *gpu_load_shader(const char *name, uint32_t samplers, uint32_t storage_buffers, uint32_t uniform_buffers)
{
	char path[256];
	size_t size = 0;
	void *code;
	SDL_GPUShaderCreateInfo info;
	SDL_GPUShader *shader;

	SDL_snprintf(path, sizeof(path), "shaders/spirv/%s.spv", name);
	code = file_io_load_data_file(path, &size);
	if (code == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: no shader %s (make shaders)", path);
		return NULL;
	}
	SDL_zero(info);
	info.code = code;
	info.code_size = size;
	info.entrypoint = "main";
	info.format = SDL_GPU_SHADERFORMAT_SPIRV;
	info.stage = SDL_strstr(name, ".frag") != NULL ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX;
	info.num_samplers = samplers;
	info.num_storage_buffers = storage_buffers;
	info.num_uniform_buffers = uniform_buffers;
	shader = backend_create_shader(gpu.device, &info);
	SDL_free(code);
	if (shader == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: shader %s: %s", name, SDL_GetError());
	}
	return shader;
}

// A pipeline made once the game is running (some hundreds of frames drawn),
// told in the log by its name with how long the driver took: none is
// expected then, and each is a wait in the frame and work for the driver's
// compiler
#define LATE_PIPELINE_FRAMES 600
static int frames_ended;

static void tell_late_pipeline(const char *kind, const char *name, uint64_t start)
{
	static int made_late;

	if (frames_ended < LATE_PIPELINE_FRAMES)
	{
		return;
	}
	made_late++;
	SDL_Log("GPU: the %s pipeline '%s' made while running, in %.1f ms (%d so far)", kind, name,
		1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency(), made_late);
}

SDL_GPUComputePipeline *gpu_load_compute(const char *name, const gpu_compute_layout_t *layout)
{
	char path[256];
	size_t size = 0;
	void *code;
	SDL_GPUComputePipelineCreateInfo info;
	SDL_GPUComputePipeline *pipeline;
	uint64_t start;

	SDL_snprintf(path, sizeof(path), "shaders/spirv/%s.spv", name);
	code = file_io_load_data_file(path, &size);
	if (code == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: no shader %s (make shaders)", path);
		return NULL;
	}
	SDL_zero(info);
	info.code = code;
	info.code_size = size;
	info.entrypoint = "main";
	info.format = SDL_GPU_SHADERFORMAT_SPIRV;
	info.num_samplers = layout->samplers;
	info.num_readonly_storage_buffers = layout->readonly_storage_buffers;
	info.num_readwrite_storage_buffers = layout->readwrite_storage_buffers;
	info.num_uniform_buffers = layout->uniform_buffers;
	info.num_readonly_storage_textures = layout->readonly_storage_textures;
	info.num_readwrite_storage_textures = layout->readwrite_storage_textures;
	info.threadcount_x = SDL_max(layout->threads_x, 1u);
	info.threadcount_y = 1;
	info.threadcount_z = 1;
	start = SDL_GetPerformanceCounter();
	pipeline = backend_create_compute_pipeline(gpu.device, &info);
	tell_late_pipeline("compute", name, start);
	SDL_free(code);
	if (pipeline == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: compute shader %s: %s", name, SDL_GetError());
	}
	return pipeline;
}

// ---------------------------------------------------------------------------
// Resources

uint32_t gpu_mip_count(uint32_t width, uint32_t height)
{
	uint32_t largest = SDL_max(width, height);
	uint32_t count = 1;

	while (largest > 1)
	{
		largest >>= 1;
		count++;
	}
	return count;
}

static void vram_track(void *resource, bool buffer, uint64_t bytes, const SDL_GPUTextureCreateInfo *info, uint32_t usage);
static void vram_made_by(const void *resource, const char *file);

SDL_GPUTexture *gpu_create_texture_for(const char *file, SDL_GPUTextureType type, SDL_GPUTextureFormat format, uint32_t width, uint32_t height,
	uint32_t layers, uint32_t levels, SDL_GPUTextureUsageFlags usage)
{
	SDL_GPUTextureCreateInfo info;
	SDL_GPUTexture *texture;

	SDL_zero(info);
	info.type = type;
	info.format = format;
	info.usage = usage;
	info.width = SDL_max(width, 1u);
	info.height = SDL_max(height, 1u);
	info.layer_count_or_depth = SDL_max(layers, 1u);
	info.num_levels = levels == 0 ? gpu_mip_count(info.width, info.height) : levels;
	info.sample_count = SDL_GPU_SAMPLECOUNT_1;
	texture = backend_create_texture(gpu.device, &info);
	frame_profile_count(FRAME_GPU_TEXTURES_MADE, 1);
	if (texture == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: texture %ux%u (format %d): %s", info.width, info.height, (int)format, SDL_GetError());
	}
	gpu_vram_track_texture(texture, &info);
	vram_made_by(texture, file);
	return texture;
}

SDL_GPUBuffer *gpu_create_buffer_for(const char *file, SDL_GPUBufferUsageFlags usage, uint32_t size)
{
	SDL_GPUBufferCreateInfo info;
	SDL_GPUBuffer *buffer;

	SDL_zero(info);
	info.usage = usage;
	info.size = SDL_max(size, 16u);
	buffer = backend_create_buffer(gpu.device, &info);
	frame_profile_count(FRAME_GPU_BUFFERS_MADE, 1);
	if (buffer == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: buffer of %u bytes: %s", size, SDL_GetError());
	}
	vram_track(buffer, true, info.size, NULL, usage);
	vram_made_by(buffer, file);
	return buffer;
}

// ---------------------------------------------------------------------------
// Uploads

// Loading many textures at once would pile up hundreds of megabytes: past
// this much waiting, the uploads go out first (never inside a pass: nobody
// uploads there)
#define STAGING_FLUSH_BYTES (64u * 1024u * 1024u)

static gpu_pending_upload_t *stage(const void *data, size_t size)
{
	size_t offset;
	gpu_pending_upload_t *upload;

	if (gpu.pending_count > 0 && gpu.staging_used + size > STAGING_FLUSH_BYTES)
	{
		gpu_flush_uploads();
	}
	offset = (gpu.staging_used + STAGING_ALIGNMENT - 1) & ~(size_t)(STAGING_ALIGNMENT - 1);

	if (offset + size > gpu.staging_capacity)
	{
		size_t capacity = SDL_max(gpu.staging_capacity, (size_t)STAGING_START_BYTES);
		uint8_t *grown;

		while (capacity < offset + size)
		{
			capacity *= 2;
		}
		grown = SDL_realloc(gpu.staging, capacity);
		if (grown == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: out of memory staging %zu bytes", size);
			return NULL;
		}
		gpu.staging = grown;
		gpu.staging_capacity = capacity;
	}
	if (gpu.pending_count == gpu.pending_capacity)
	{
		int capacity = SDL_max(64, gpu.pending_capacity * 2);
		gpu_pending_upload_t *grown = SDL_realloc(gpu.pending, sizeof(gpu_pending_upload_t) * (size_t)capacity);

		if (grown == NULL)
		{
			return NULL;
		}
		gpu.pending = grown;
		gpu.pending_capacity = capacity;
	}
	SDL_memcpy(gpu.staging + offset, data, size);
	gpu.staging_used = offset + size;
	upload = &gpu.pending[gpu.pending_count++];
	SDL_zerop(upload);
	upload->staging_offset = offset;
	upload->size = size;
	return upload;
}

void gpu_upload_texture(SDL_GPUTexture *texture, uint32_t level, uint32_t layer, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
	const void *data, size_t size)
{
	gpu_pending_upload_t *upload;

	if (texture == NULL || data == NULL || size == 0)
	{
		return;
	}
	upload = stage(data, size);
	if (upload == NULL)
	{
		return;
	}
	upload->texture = texture;
	upload->level = level;
	upload->layer = layer;
	upload->x = x;
	upload->y = y;
	upload->width = width;
	upload->height = height;
	upload->depth = 1;
}

void gpu_upload_volume(SDL_GPUTexture *texture, uint32_t width, uint32_t height, uint32_t depth, const void *data, size_t size)
{
	gpu_upload_texture(texture, 0, 0, 0, 0, width, height, data, size);
	if (gpu.pending_count > 0 && gpu.pending[gpu.pending_count - 1].texture == texture)
	{
		gpu.pending[gpu.pending_count - 1].depth = depth;
	}
}

void gpu_upload_buffer(SDL_GPUBuffer *buffer, uint32_t offset, const void *data, size_t size)
{
	gpu_pending_upload_t *upload;

	if (buffer == NULL || data == NULL || size == 0)
	{
		return;
	}
	upload = stage(data, size);
	if (upload == NULL)
	{
		return;
	}
	upload->buffer = buffer;
	upload->offset = offset;
}

void gpu_generate_mipmaps(SDL_GPUTexture *texture)
{
	if (texture == NULL)
	{
		return;
	}
	if (gpu.mipmap_count == gpu.mipmap_capacity)
	{
		int capacity = SDL_max(16, gpu.mipmap_capacity * 2);
		SDL_GPUTexture **grown = SDL_realloc(gpu.mipmap_requests, sizeof(SDL_GPUTexture *) * (size_t)capacity);

		if (grown == NULL)
		{
			return;
		}
		gpu.mipmap_requests = grown;
		gpu.mipmap_capacity = capacity;
	}
	gpu.mipmap_requests[gpu.mipmap_count++] = texture;
}

static void record_uploads(SDL_GPUCommandBuffer *command_buffer)
{
	SDL_GPUCopyPass *copy_pass;
	uint8_t *mapped;
	SDL_GPUTransferBuffer *transfer = NULL;

	if (gpu.pending_count > 0)
	{
		// (a frame's uploads through the small buffer, a load's through
		// the big one)
		if (gpu.staging_used <= STAGING_START_BYTES)
		{
			if (gpu.transfer_small == NULL)
			{
				SDL_GPUTransferBufferCreateInfo info;

				SDL_zero(info);
				info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
				info.size = STAGING_START_BYTES;
				gpu.transfer_small = backend_create_transfer_buffer(gpu.device, &info);
				frame_profile_count(FRAME_GPU_TRANSFERS_MADE, 1);
			}
			transfer = gpu.transfer_small;
		}
		if (transfer == NULL)
		{
			if (gpu.transfer == NULL || gpu.transfer_capacity < gpu.staging_used)
			{
				SDL_GPUTransferBufferCreateInfo info;

				if (gpu.transfer != NULL)
				{
					frame_profile_count(FRAME_GPU_RELEASED, 1);
					backend_release_transfer_buffer(gpu.device, gpu.transfer);
				}
				SDL_zero(info);
				info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
				info.size = (uint32_t)SDL_max(gpu.staging_capacity, (size_t)STAGING_START_BYTES);
				gpu.transfer = backend_create_transfer_buffer(gpu.device, &info);
				frame_profile_count(FRAME_GPU_TRANSFERS_MADE, 1);
				gpu.transfer_capacity = gpu.transfer != NULL ? info.size : 0;
				// (it is mapped cycled at every flush that needs it: its size
				// is what each of those may ask the driver to back anew)
				SDL_Log("GPU: the uploads' transfer buffer made, %.1f MB", (double)info.size / (1024.0 * 1024.0));
				if (gpu.transfer == NULL)
				{
					SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: transfer buffer of %u bytes: %s", info.size, SDL_GetError());
					gpu.pending_count = 0;
					gpu.staging_used = 0;
					return;
				}
			}
			transfer = gpu.transfer;
		}
		// Cycled: the last frame's uploads may still be reading the old one
		mapped = backend_map_transfer_buffer(gpu.device, transfer, true);
		if (mapped == NULL)
		{
			gpu.pending_count = 0;
			gpu.staging_used = 0;
			return;
		}
		SDL_memcpy(mapped, gpu.staging, gpu.staging_used);
		backend_unmap_transfer_buffer(gpu.device, transfer);

		copy_pass = backend_begin_copy_pass(command_buffer);
		for (int i = 0; i < gpu.pending_count; i++)
		{
			const gpu_pending_upload_t *upload = &gpu.pending[i];

			if (upload->texture != NULL)
			{
				SDL_GPUTextureTransferInfo source;
				SDL_GPUTextureRegion destination;

				SDL_zero(source);
				source.transfer_buffer = transfer;
				source.offset = (uint32_t)upload->staging_offset;
				SDL_zero(destination);
				destination.texture = upload->texture;
				destination.mip_level = upload->level;
				destination.layer = upload->layer;
				destination.x = upload->x;
				destination.y = upload->y;
				destination.w = upload->width;
				destination.h = upload->height;
				destination.d = SDL_max(upload->depth, 1u);
				backend_upload_to_texture(copy_pass, &source, &destination, false);
			}
			else if (upload->buffer != NULL)
			{
				SDL_GPUTransferBufferLocation source;
				SDL_GPUBufferRegion destination;

				source.transfer_buffer = transfer;
				source.offset = (uint32_t)upload->staging_offset;
				destination.buffer = upload->buffer;
				destination.offset = upload->offset;
				destination.size = (uint32_t)upload->size;
				backend_upload_to_buffer(copy_pass, &source, &destination, false);
			}
		}
		backend_end_copy_pass(copy_pass);
		gpu.uploaded_bytes += gpu.staging_used;
		frame_profile_count(FRAME_UPLOAD_FLUSHES, 1);
		frame_profile_count(FRAME_UPLOAD_KILOBYTES, (int32_t)((gpu.staging_used + 1023) / 1024));
	}
	for (int i = 0; i < gpu.mipmap_count; i++)
	{
		backend_generate_mipmaps_for_texture(command_buffer, gpu.mipmap_requests[i]);
	}
	gpu.pending_count = 0;
	gpu.staging_used = 0;
	gpu.mipmap_count = 0;
}

void gpu_flush_uploads(void)
{
	// (while work aside is recorded: they wait, and go with the frames)
	if (gpu.device == NULL || gpu.aside_command_buffer != NULL || (gpu.pending_count == 0 && gpu.mipmap_count == 0))
	{
		return;
	}
	{
		SDL_GPUCommandBuffer *command_buffer = gpu_commands();

		if (command_buffer != NULL)
		{
			record_uploads(command_buffer);
		}
	}
}

SDL_GPUCommandBuffer *gpu_commands(void)
{
	// (the work aside being recorded: everything goes there)
	if (gpu.aside_command_buffer != NULL)
	{
		return gpu.aside_command_buffer;
	}
	if (gpu.command_buffer != NULL)
	{
		return gpu.command_buffer;
	}
	if (gpu.work_command_buffer == NULL && gpu.device != NULL)
	{
		gpu.work_command_buffer = backend_acquire_command_buffer(gpu.device);
		if (gpu.work_command_buffer == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: no command buffer: %s", SDL_GetError());
		}
	}
	return gpu.work_command_buffer;
}

// Work aside begun and not submitted where the frames' own commands are
// about to be (gpu.h: the caller's mistake): sent as it is, so that what
// follows is recorded where it belongs
static void aside_left_open(const char *where)
{
	if (gpu.aside_command_buffer != NULL)
	{
		gpu_fence_t *fence;

		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: work aside was begun and not submitted before %s: submitted as it is", where);
		fence = gpu_aside_submit();
		gpu_fence_release(fence);
	}
}

void gpu_submit_work(SDL_GPUFence **fence_out)
{
	if (fence_out != NULL)
	{
		*fence_out = NULL;
	}
	aside_left_open("the work between frames was submitted");
	if (gpu.device == NULL || gpu.command_buffer != NULL)
	{
		return;
	}
	if (gpu.pending_count > 0 || gpu.mipmap_count > 0)
	{
		gpu_flush_uploads();
	}
	if (gpu.work_command_buffer == NULL)
	{
		return;
	}
	if (fence_out != NULL)
	{
		*fence_out = backend_submit_command_buffer_and_acquire_fence(gpu.work_command_buffer);
	}
	else
	{
		backend_submit_command_buffer(gpu.work_command_buffer);
	}
	gpu.work_command_buffer = NULL;
}

// ---------------------------------------------------------------------------
// Frames

bool gpu_begin_frame(void)
{
	uint64_t submit_start = SDL_GetPerformanceCounter();
	// What was recorded since the last frame goes first
	gpu_submit_work(NULL);
	frame_profile_end(FRAME_PRESENT, submit_start);
	gpu.command_buffer = backend_acquire_command_buffer(gpu.device);
	gpu.swapchain_texture = NULL;
	gpu.frame_direct = false;
	gpu.frame_acquired = false;
	gpu.final_texture = gpu.own_final_texture;
	gpu.final_format = GPU_FINAL_FORMAT;
	if (gpu.command_buffer == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: no command buffer: %s", SDL_GetError());
		return false;
	}
	// The window's picture is not asked for here but at the end
	// (gpu_end_frame): waiting for it (for a frame in flight to finish)
	// before the frame is recorded kept the GPU idle while the CPU
	// recorded; now the recording goes on while the GPU still works on the
	// frames before. The frame's size the window's now
	{
		int width = 0;
		int height = 0;

		if (gpu.window == NULL || !SDL_GetWindowSizeInPixels(gpu.window, &width, &height) || width <= 0 || height <= 0)
		{
			return false;
		}
		gpu.window_width = (uint32_t)width;
		gpu.window_height = (uint32_t)height;
	}
	if (gpu.own_final_texture == NULL || gpu.own_final_width != gpu.window_width || gpu.own_final_height != gpu.window_height)
	{
		if (gpu.own_final_texture != NULL)
		{
			gpu_release_texture(gpu.own_final_texture);
		}
		gpu.own_final_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, GPU_FINAL_FORMAT, gpu.window_width, gpu.window_height, 1, 1,
			SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		gpu.own_final_width = gpu.window_width;
		gpu.own_final_height = gpu.window_height;
		gpu.final_texture = gpu.own_final_texture;
	}
	gpu.final_width = gpu.window_width;
	gpu.final_height = gpu.window_height;
	// Drawn straight into the window's picture: asked for when first drawn
	// into (gpu_final_target), not here (as before: the recording goes on
	// while the GPU works on the frames before)
	gpu.frame_direct = gpu.direct_present && gpu.direct_possible && !gpu.capture_next && gpu.window != NULL;
	gpu.capture_next = false;
	return gpu.final_texture != NULL;
}

void gpu_end_frame(uint8_t **pixels_out, uint32_t *width_out, uint32_t *height_out)
{
	SDL_GPUTransferBuffer *download = NULL;
	SDL_GPUFence *fence;

	frames_ended++;
	if (pixels_out != NULL)
	{
		*pixels_out = NULL;
	}
	if (gpu.command_buffer == NULL)
	{
		return;
	}
	aside_left_open("the frame ended");
	gpu_flush_uploads();
	// Drawn straight into the window's picture: nothing to copy (and no
	// pixels to give: a screenshot's frame is drawn into our own,
	// capture_next)
	if (gpu.frame_direct && gpu.frame_acquired)
	{
		backend_submit_command_buffer(gpu.command_buffer);
		gpu.command_buffer = NULL;
		gpu.final_texture = gpu.own_final_texture;
		gpu.final_format = GPU_FINAL_FORMAT;
		return;
	}
	gpu.frame_direct = false;
	// The window's picture, as late as can be (gpu_begin_frame); its size
	// may differ from the frame's for a frame while the window is resized:
	// the blit scales
	if (gpu.window != NULL && gpu.final_texture != NULL)
	{
		uint64_t acquire_start = SDL_GetPerformanceCounter();
		uint32_t swapchain_width = 0;
		uint32_t swapchain_height = 0;

		if (!backend_wait_and_acquire_swapchain_texture(gpu.command_buffer, gpu.window, &gpu.swapchain_texture, &swapchain_width,
			&swapchain_height))
		{
			gpu.swapchain_texture = NULL;
		}
		frame_profile_end(FRAME_ACQUIRE, acquire_start);
		trace_mark("the window's picture waited for (the GPU behind)");
		if (gpu.swapchain_texture != NULL)
		{
			gpu.window_width = swapchain_width;
			gpu.window_height = swapchain_height;
		}
	}
	if (gpu.swapchain_texture != NULL && gpu.final_texture != NULL)
	{
		SDL_GPUBlitInfo blit;

		SDL_zero(blit);
		blit.source.texture = gpu.final_texture;
		blit.source.w = gpu.final_width;
		blit.source.h = gpu.final_height;
		blit.destination.texture = gpu.swapchain_texture;
		blit.destination.w = gpu.window_width;
		blit.destination.h = gpu.window_height;
		blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
		blit.filter = SDL_GPU_FILTER_NEAREST;
		backend_blit_texture(gpu.command_buffer, &blit);

		if (pixels_out != NULL)
		{
			SDL_GPUTransferBufferCreateInfo info;

			SDL_zero(info);
			info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
			info.size = gpu.final_width * gpu.final_height * 4;
			download = backend_create_transfer_buffer(gpu.device, &info);
			frame_profile_count(FRAME_GPU_TRANSFERS_MADE, 1);
			if (download != NULL)
			{
				SDL_GPUCopyPass *copy_pass = backend_begin_copy_pass(gpu.command_buffer);
				SDL_GPUTextureRegion source;
				SDL_GPUTextureTransferInfo destination;

				SDL_zero(source);
				source.texture = gpu.final_texture;
				source.w = gpu.final_width;
				source.h = gpu.final_height;
				source.d = 1;
				SDL_zero(destination);
				destination.transfer_buffer = download;
				backend_download_from_texture(copy_pass, &source, &destination);
				backend_end_copy_pass(copy_pass);
			}
		}
	}
	if (download == NULL)
	{
		backend_submit_command_buffer(gpu.command_buffer);
		gpu.command_buffer = NULL;
		return;
	}
	fence = backend_submit_command_buffer_and_acquire_fence(gpu.command_buffer);
	gpu.command_buffer = NULL;
	if (fence != NULL)
	{
		size_t size = (size_t)gpu.final_width * gpu.final_height * 4;
		uint8_t *pixels = SDL_malloc(size);
		void *mapped;

		backend_wait_for_fences(gpu.device, true, &fence, 1);
		backend_release_fence(gpu.device, fence);
		mapped = backend_map_transfer_buffer(gpu.device, download, false);
		if (pixels != NULL && mapped != NULL)
		{
			SDL_memcpy(pixels, mapped, size);
			*pixels_out = pixels;
			*width_out = gpu.final_width;
			*height_out = gpu.final_height;
		}
		else
		{
			SDL_free(pixels);
		}
		if (mapped != NULL)
		{
			backend_unmap_transfer_buffer(gpu.device, download);
		}
	}
	frame_profile_count(FRAME_GPU_RELEASED, 1);
	backend_release_transfer_buffer(gpu.device, download);
}


void gpu_clip_matrix(const float gl[16], float out[16])
{
	SDL_memcpy(out, gl, sizeof(float) * 16);
	// Column major: row 2 (z) becomes the average of rows 2 and 3, which
	// takes depth from -w..w to 0..w
	for (int column = 0; column < 4; column++)
	{
		out[column * 4 + 2] = 0.5f * gl[column * 4 + 2] + 0.5f * gl[column * 4 + 3];
	}
}

void gpu_set_scene_rect(int32_t x, int32_t y, int32_t width, int32_t height)
{
	gpu.scene_x = x;
	gpu.scene_y = y;
	gpu.scene_width = SDL_max(width, 0);
	gpu.scene_height = SDL_max(height, 0);
}

void gpu_set_scene_samples(int samples)
{
	static const SDL_GPUSampleCount counts[4] = { SDL_GPU_SAMPLECOUNT_1, SDL_GPU_SAMPLECOUNT_2, SDL_GPU_SAMPLECOUNT_4, SDL_GPU_SAMPLECOUNT_8 };
	int level = samples >= 8 ? 3 : samples >= 4 ? 2 : samples >= 2 ? 1 : 0;

	// (all three of the scene's targets must take it)
	while (level > 0 && !(backend_texture_supports_sample_count(gpu.device, GPU_SCENE_COLOR_FORMAT, counts[level])
		&& backend_texture_supports_sample_count(gpu.device, GPU_SCENE_DEPTH_VALUE_FORMAT, counts[level])
		&& backend_texture_supports_sample_count(gpu.device, gpu.depth_format, counts[level])))
	{
		level--;
	}
	gpu.scene_sample_count = counts[level];
	gpu.scene_samples = 1u << level;
	if (samples > 1)
	{
		SDL_Log("Multisampling the scene: %u samples a pixel", gpu.scene_samples);
	}
}

SDL_GPUGraphicsPipeline *gpu_make_pipeline(const gpu_pipeline_info_t *info, const char *name)
{
	SDL_GPUGraphicsPipelineCreateInfo create;
	SDL_GPUColorTargetDescription colors[4];
	SDL_GPUColorTargetDescription color;
	uint64_t start;
	SDL_GPUGraphicsPipeline *pipeline;
	uint32_t extra_count = SDL_min(info->extra_color_target_count, 3u);

	if (info->vertex_shader == NULL || info->fragment_shader == NULL)
	{
		return NULL;
	}
	SDL_zero(create);
	SDL_zero(color);
	create.vertex_shader = info->vertex_shader;
	create.fragment_shader = info->fragment_shader;
	create.vertex_input_state.vertex_buffer_descriptions = info->vertex_buffers;
	create.vertex_input_state.num_vertex_buffers = info->vertex_buffer_count;
	create.vertex_input_state.vertex_attributes = info->vertex_attributes;
	create.vertex_input_state.num_vertex_attributes = info->vertex_attribute_count;
	create.primitive_type = info->primitive;
	create.rasterizer_state.fill_mode = info->fill;
	create.rasterizer_state.cull_mode = info->cull;
	create.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
	if (info->depth_bias_constant != 0.0f || info->depth_bias_slope != 0.0f)
	{
		create.rasterizer_state.enable_depth_bias = true;
		create.rasterizer_state.depth_bias_constant_factor = info->depth_bias_constant;
		create.rasterizer_state.depth_bias_slope_factor = info->depth_bias_slope;
	}
	create.rasterizer_state.enable_depth_clip = true;
	create.multisample_state.sample_count = SDL_GPU_SAMPLECOUNT_1;
	if (info->multisampled && !info->depth_only && gpu.scene_samples > 1)
	{
		create.multisample_state.sample_count = gpu.scene_sample_count;
		create.multisample_state.enable_alpha_to_coverage = info->alpha_to_coverage;
	}
	create.depth_stencil_state.enable_depth_test = info->depth_test;
	create.depth_stencil_state.enable_depth_write = info->depth_write;
	create.depth_stencil_state.compare_op = info->depth_compare != 0 ? info->depth_compare : SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
	if (!info->depth_only)
	{
		color.format = info->color_format != 0 ? info->color_format : GPU_SCENE_COLOR_FORMAT;
		if (info->blend != GPU_BLEND_NONE)
		{
			color.blend_state.enable_blend = true;
			color.blend_state.src_color_blendfactor = info->blend == GPU_BLEND_ALPHA ? SDL_GPU_BLENDFACTOR_SRC_ALPHA : SDL_GPU_BLENDFACTOR_ONE;
			color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
			color.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
			color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
			color.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
			if (info->blend == GPU_BLEND_MULTIPLY)
			{
				color.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
				color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_COLOR;
				color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
				color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			}
			if (info->blend == GPU_BLEND_ADD)
			{
				color.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
				color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
				color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			}
			// Over the scene (its format: the water, the fog, the clouds, the
			// particles) the alpha stays: it marks the buildings' pixels for
			// the temporal anti-aliasing (taa.frag)
			if (info->color_format == 0)
			{
				color.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
				color.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			}
		}
		SDL_zeroa(colors);
		colors[0] = color;
		for (uint32_t i = 0; i < extra_count; i++)
		{
			colors[1 + i].format = info->extra_color_format;
		}
		// (the multisampled scene's depth values: location 1, no extra
		// targets with it)
		if (info->multisampled && gpu.scene_samples > 1)
		{
			colors[1].format = GPU_SCENE_DEPTH_VALUE_FORMAT;
			extra_count = 1;
		}
		for (uint32_t i = 1; info->color_only && i < 1 + extra_count; i++)
		{
			colors[i].blend_state.enable_color_write_mask = true;
			colors[i].blend_state.color_write_mask = 0;
		}
		for (uint32_t i = 0; info->no_color_write && i < 1 + extra_count; i++)
		{
			colors[i].blend_state.enable_color_write_mask = true;
			colors[i].blend_state.color_write_mask = 0;
		}
		create.target_info.color_target_descriptions = colors;
		create.target_info.num_color_targets = 1 + extra_count;
	}
	if (!info->no_depth)
	{
		create.target_info.has_depth_stencil_target = true;
		// (a shadow map's own)
		create.target_info.depth_stencil_format = info->depth_only ? (info->depth_format != 0 ? info->depth_format : gpu.shadow_depth_format)
			: gpu.depth_format;
	}
	start = SDL_GetPerformanceCounter();
	pipeline = backend_create_graphics_pipeline(gpu.device, &create);
	tell_late_pipeline("graphics", name, start);
	if (pipeline == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: pipeline %s: %s", name, SDL_GetError());
	}
	return pipeline;
}

// ---------------------------------------------------------------------------
// What is on the GPU, counted (gpu.h)

typedef struct
{
	void *resource;                // NULL: free; VRAM_GONE: was one (the ones after it are still found)
	uint64_t bytes;
	bool buffer;
	char name[40];                 // "": told by what it is
	const char *file;              // the source file that made it, without its folder (NULL: not told)
	// A texture's
	SDL_GPUTextureFormat format;
	uint32_t width;
	uint32_t height;
	uint32_t layers;
	uint32_t levels;
	uint32_t samples;
	uint32_t usage;                // its usage flags (a buffer's too)
} vram_entry_t;

#define VRAM_GONE ((void *)(uintptr_t)1)

static vram_entry_t *vram_entries = NULL;
static int vram_capacity = 0;      // a power of two
static int vram_used = 0;          // taken or gone
static SDL_SpinLock vram_lock = 0;

static uint32_t vram_slot(const void *resource, int capacity)
{
	uint64_t bits = (uint64_t)(uintptr_t)resource;

	return (uint32_t)((bits * 0x9E3779B97F4A7C15ull) >> 32) & (uint32_t)(capacity - 1);
}

// (under the lock) Room for one more: the table made larger, the gone left out
static bool vram_grow(void)
{
	int capacity = vram_capacity == 0 ? 1024 : vram_capacity * 2;
	vram_entry_t *grown;

	if (vram_capacity > 0 && (vram_used + 1) * 10 < vram_capacity * 6)
	{
		return true;
	}
	grown = SDL_calloc((size_t)capacity, sizeof(vram_entry_t));
	if (grown == NULL)
	{
		return vram_capacity > 0 && vram_used + 1 < vram_capacity;
	}
	vram_used = 0;
	for (int i = 0; i < vram_capacity; i++)
	{
		if (vram_entries[i].resource != NULL && vram_entries[i].resource != VRAM_GONE)
		{
			uint32_t slot = vram_slot(vram_entries[i].resource, capacity);

			while (grown[slot].resource != NULL)
			{
				slot = (slot + 1) & (uint32_t)(capacity - 1);
			}
			grown[slot] = vram_entries[i];
			vram_used++;
		}
	}
	SDL_free(vram_entries);
	vram_entries = grown;
	vram_capacity = capacity;
	return true;
}

// (under the lock) The entry of a resource, NULL if it is not in the table
static vram_entry_t *vram_find(const void *resource)
{
	uint32_t slot;

	if (vram_capacity == 0)
	{
		return NULL;
	}
	slot = vram_slot(resource, vram_capacity);
	while (vram_entries[slot].resource != NULL)
	{
		if (vram_entries[slot].resource == resource)
		{
			return &vram_entries[slot];
		}
		slot = (slot + 1) & (uint32_t)(vram_capacity - 1);
	}
	return NULL;
}

static void vram_track(void *resource, bool buffer, uint64_t bytes, const SDL_GPUTextureCreateInfo *info, uint32_t usage)
{
	if (resource == NULL)
	{
		return;
	}
	SDL_LockSpinlock(&vram_lock);
	if (vram_grow())
	{
		// (one of the same address, released behind our back: taken over)
		vram_entry_t *entry = vram_find(resource);

		if (entry == NULL)
		{
			uint32_t slot = vram_slot(resource, vram_capacity);

			while (vram_entries[slot].resource != NULL && vram_entries[slot].resource != VRAM_GONE)
			{
				slot = (slot + 1) & (uint32_t)(vram_capacity - 1);
			}
			entry = &vram_entries[slot];
			vram_used += entry->resource == NULL ? 1 : 0;
		}
		SDL_zerop(entry);
		entry->resource = resource;
		entry->bytes = bytes;
		entry->buffer = buffer;
		entry->usage = usage;
		if (info != NULL)
		{
			entry->format = info->format;
			entry->width = info->width;
			entry->height = info->height;
			entry->layers = info->layer_count_or_depth;
			entry->levels = info->num_levels;
			entry->samples = 1u << (uint32_t)info->sample_count;
		}
	}
	SDL_UnlockSpinlock(&vram_lock);
}

// Which source file made one (file: a string that stays, __FILE__)
static void vram_made_by(const void *resource, const char *file)
{
	const char *slash = file != NULL ? SDL_strrchr(file, '/') : NULL;
	vram_entry_t *entry;

	if (resource == NULL)
	{
		return;
	}
	SDL_LockSpinlock(&vram_lock);
	entry = vram_find(resource);
	if (entry != NULL)
	{
		entry->file = slash != NULL ? slash + 1 : file;
	}
	SDL_UnlockSpinlock(&vram_lock);
}

static void vram_forget(const void *resource)
{
	vram_entry_t *entry;

	if (resource == NULL)
	{
		return;
	}
	SDL_LockSpinlock(&vram_lock);
	entry = vram_find(resource);
	if (entry != NULL)
	{
		entry->resource = VRAM_GONE;
	}
	SDL_UnlockSpinlock(&vram_lock);
}

void gpu_vram_track_texture(SDL_GPUTexture *texture, const SDL_GPUTextureCreateInfo *info)
{
	uint64_t bytes = 0;
	uint32_t samples = 1u << (uint32_t)info->sample_count;

	if (texture == NULL)
	{
		return;
	}
	for (uint32_t level = 0; level < SDL_max(info->num_levels, 1u); level++)
	{
		// (a 3D texture's depth halves with its levels, an array's layers do not)
		uint32_t depth = info->type == SDL_GPU_TEXTURETYPE_3D ? SDL_max(info->layer_count_or_depth >> level, 1u)
			: SDL_max(info->layer_count_or_depth, 1u);

		bytes += (uint64_t)backend_calculate_texture_format_size(info->format, SDL_max(info->width >> level, 1u),
			SDL_max(info->height >> level, 1u), depth) * samples;
	}
	vram_track(texture, false, bytes, info, (uint32_t)info->usage);
}

void gpu_vram_name(void *texture_or_buffer, const char *name)
{
	vram_entry_t *entry;

	if (texture_or_buffer == NULL)
	{
		return;
	}
	SDL_LockSpinlock(&vram_lock);
	entry = vram_find(texture_or_buffer);
	if (entry != NULL)
	{
		SDL_strlcpy(entry->name, name, sizeof(entry->name));
	}
	SDL_UnlockSpinlock(&vram_lock);
}

// What is still waiting to go up into a texture or buffer being released
// goes nowhere: left in the list, the next flush would copy into a
// texture already gone (SDL frees it once no command buffer holds it, and
// the waiting uploads are in none yet); its mipmaps as well
static void forget_uploads(const SDL_GPUTexture *texture, const SDL_GPUBuffer *buffer)
{
	for (int i = 0; i < gpu.pending_count; i++)
	{
		gpu_pending_upload_t *upload = &gpu.pending[i];

		if ((texture != NULL && upload->texture == texture) || (buffer != NULL && upload->texture == NULL && upload->buffer == buffer))
		{
			upload->texture = NULL;
			upload->buffer = NULL;
		}
	}
	if (texture != NULL)
	{
		int kept = 0;

		for (int i = 0; i < gpu.mipmap_count; i++)
		{
			if (gpu.mipmap_requests[i] != texture)
			{
				gpu.mipmap_requests[kept++] = gpu.mipmap_requests[i];
			}
		}
		gpu.mipmap_count = kept;
	}
}

// What nobody released by the time the device goes: said (each is a leak of
// whoever made it) and released here, so that the device is left with
// nothing of its own, as Vulkan asks
static void vram_release_left(void)
{
	int left = 0;

	for (int i = 0; i < vram_capacity; i++)
	{
		vram_entry_t *entry = &vram_entries[i];

		if (entry->resource == NULL || entry->resource == VRAM_GONE)
		{
			continue;
		}
		if (left < 16)
		{
			if (entry->buffer)
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "GPU: a buffer never released: %s, %llu bytes", entry->name[0] != '\0' ? entry->name : "(no name)",
					(unsigned long long)entry->bytes);
			}
			else
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "GPU: a texture never released: %s, %u x %u, %u layers, format %d, usage 0x%x",
					entry->name[0] != '\0' ? entry->name : "(no name)", entry->width, entry->height, entry->layers, (int)entry->format, entry->usage);
			}
		}
		left++;
		if (entry->buffer)
		{
			backend_release_buffer(gpu.device, entry->resource);
		}
		else
		{
			backend_release_texture(gpu.device, entry->resource);
		}
		entry->resource = VRAM_GONE;
	}
	if (left > 16)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "GPU: ... and %d more never released", left - 16);
	}
}

void gpu_release_texture(SDL_GPUTexture *texture)
{
	if (texture == NULL)
	{
		return;
	}
	forget_uploads(texture, NULL);
	vram_forget(texture);
	table_forget(texture, NULL);
	frame_profile_count(FRAME_GPU_RELEASED, 1);
	backend_release_texture(gpu.device, texture);
}

void gpu_release_buffer(SDL_GPUBuffer *buffer)
{
	if (buffer == NULL)
	{
		return;
	}
	forget_uploads(NULL, buffer);
	vram_forget(buffer);
	frame_profile_count(FRAME_GPU_RELEASED, 1);
	backend_release_buffer(gpu.device, buffer);
}

static const char *vram_format_name(SDL_GPUTextureFormat format)
{
	switch (format)
	{
		case SDL_GPU_TEXTUREFORMAT_R8_UNORM: return "R8";
		case SDL_GPU_TEXTUREFORMAT_R8G8_UNORM: return "RG8";
		case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM: return "RGBA8";
		case SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB: return "RGBA8 sRGB";
		case SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM: return "BGRA8";
		case SDL_GPU_TEXTUREFORMAT_R16_UNORM: return "R16";
		case SDL_GPU_TEXTUREFORMAT_R16G16_UNORM: return "RG16";
		case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_UNORM: return "RGBA16";
		case SDL_GPU_TEXTUREFORMAT_R10G10B10A2_UNORM: return "RGB10A2";
		case SDL_GPU_TEXTUREFORMAT_R16_FLOAT: return "R16F";
		case SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT: return "RG16F";
		case SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT: return "RGBA16F";
		case SDL_GPU_TEXTUREFORMAT_R32_FLOAT: return "R32F";
		case SDL_GPU_TEXTUREFORMAT_R32G32_FLOAT: return "RG32F";
		case SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT: return "RGBA32F";
		case SDL_GPU_TEXTUREFORMAT_R11G11B10_UFLOAT: return "R11G11B10F";
		case SDL_GPU_TEXTUREFORMAT_R8_UINT: return "R8 uint";
		case SDL_GPU_TEXTUREFORMAT_R16_UINT: return "R16 uint";
		case SDL_GPU_TEXTUREFORMAT_R32_UINT: return "R32 uint";
		case SDL_GPU_TEXTUREFORMAT_D16_UNORM: return "D16";
		case SDL_GPU_TEXTUREFORMAT_D24_UNORM: return "D24";
		case SDL_GPU_TEXTUREFORMAT_D32_FLOAT: return "D32F";
		case SDL_GPU_TEXTUREFORMAT_D24_UNORM_S8_UINT: return "D24S8";
		case SDL_GPU_TEXTUREFORMAT_D32_FLOAT_S8_UINT: return "D32FS8";
		case SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM: return "BC1";
		case SDL_GPU_TEXTUREFORMAT_BC3_RGBA_UNORM: return "BC3";
		case SDL_GPU_TEXTUREFORMAT_BC4_R_UNORM: return "BC4";
		case SDL_GPU_TEXTUREFORMAT_BC5_RG_UNORM: return "BC5";
		case SDL_GPU_TEXTUREFORMAT_BC6H_RGB_UFLOAT: return "BC6H";
		case SDL_GPU_TEXTUREFORMAT_BC7_RGBA_UNORM: return "BC7";
		default: return NULL;
	}
}

// What an entry is told by: its name, or what it is
static void vram_describe(const vram_entry_t *entry, char *out, size_t out_size)
{
	if (entry->name[0] != '\0')
	{
		SDL_strlcpy(out, entry->name, out_size);
	}
	else if (entry->buffer)
	{
		// (a large one by its size, to be told apart: the small ones of a
		// use together)
		char size[32] = "";

		if (entry->bytes >= (uint64_t)4 * 1024 * 1024)
		{
			SDL_snprintf(size, sizeof(size), " of %.1f MB each", (double)entry->bytes / (1024.0 * 1024.0));
		}
		SDL_snprintf(out, out_size, "buffers%s:%s%s%s%s", size,
			(entry->usage & SDL_GPU_BUFFERUSAGE_VERTEX) != 0 ? " vertex" : "",
			(entry->usage & SDL_GPU_BUFFERUSAGE_INDEX) != 0 ? " index" : "",
			(entry->usage & SDL_GPU_BUFFERUSAGE_INDIRECT) != 0 ? " indirect" : "",
			(entry->usage & (SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ
				| SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE)) != 0 ? " storage" : "");
	}
	else
	{
		const char *format = vram_format_name(entry->format);
		char format_number[24];
		char layers[24] = "";
		char samples[24] = "";
		const char *use = (entry->usage & SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET) != 0 ? "depth target"
			: (entry->usage & SDL_GPU_TEXTUREUSAGE_COLOR_TARGET) != 0 ? "color target"
			: (entry->usage & (SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE)) != 0
				? "written by compute" : "sampled";

		if (format == NULL)
		{
			SDL_snprintf(format_number, sizeof(format_number), "format %d", (int)entry->format);
			format = format_number;
		}
		if (entry->layers > 1)
		{
			SDL_snprintf(layers, sizeof(layers), " x %u layers", entry->layers);
		}
		if (entry->samples > 1)
		{
			SDL_snprintf(samples, sizeof(samples), ", %u samples", entry->samples);
		}
		SDL_snprintf(out, out_size, "%s %ux%u%s%s%s, %s", format, entry->width, entry->height, layers, entry->levels > 1 ? " + levels" : "",
			samples, use);
	}
}

typedef struct
{
	char what[96];
	const char *file;
	int count;
	uint64_t bytes;
} vram_group_t;

static int SDLCALL vram_group_larger(const void *a, const void *b)
{
	const vram_group_t *first = a;
	const vram_group_t *second = b;

	return first->bytes < second->bytes ? 1 : first->bytes > second->bytes ? -1 : 0;
}

// Adds to the group of that file and what, a new one if there is none
static void vram_group_add(vram_group_t *groups, int *group_count, const char *file, const char *what, uint64_t bytes)
{
	int g = 0;

	while (g < *group_count && (SDL_strcmp(groups[g].what, what) != 0 || SDL_strcmp(groups[g].file, file) != 0))
	{
		g++;
	}
	if (g == *group_count)
	{
		SDL_strlcpy(groups[g].what, what, sizeof(groups[g].what));
		groups[g].file = file;
		(*group_count)++;
	}
	groups[g].count++;
	groups[g].bytes += bytes;
}

// The groups told, the largest first, the ones past the most summed
static void vram_groups_log(vram_group_t *groups, int group_count, int most)
{
	const double megabyte = 1024.0 * 1024.0;

	SDL_qsort(groups, (size_t)group_count, sizeof(vram_group_t), vram_group_larger);
	for (int g = 0; g < group_count && g < most; g++)
	{
		SDL_Log("  %8.1f MB  %5d x  %-20s %s", (double)groups[g].bytes / megabyte, groups[g].count, groups[g].file, groups[g].what);
	}
	if (group_count > most)
	{
		uint64_t rest = 0;

		for (int g = most; g < group_count; g++)
		{
			rest += groups[g].bytes;
		}
		SDL_Log("  %8.1f MB  in %d more kinds", (double)rest / megabyte, group_count - most);
	}
}

void gpu_vram_log(int most, const char *word)
{
	vram_group_t *files;
	vram_group_t *groups;
	int file_count = 0;
	int group_count = 0;
	int textures = 0;
	int buffers = 0;
	uint64_t texture_bytes = 0;
	uint64_t buffer_bytes = 0;
	const double megabyte = 1024.0 * 1024.0;

	SDL_LockSpinlock(&vram_lock);
	files = SDL_calloc((size_t)SDL_max(vram_capacity, 1), sizeof(vram_group_t));
	groups = SDL_calloc((size_t)SDL_max(vram_capacity, 1), sizeof(vram_group_t));
	for (int i = 0; files != NULL && groups != NULL && i < vram_capacity; i++)
	{
		const vram_entry_t *entry = &vram_entries[i];
		const char *file;
		char what[96];

		if (entry->resource == NULL || entry->resource == VRAM_GONE)
		{
			continue;
		}
		file = entry->file != NULL ? entry->file : "?";
		vram_describe(entry, what, sizeof(what));
		if (word != NULL && SDL_strcasestr(file, word) == NULL && SDL_strcasestr(what, word) == NULL)
		{
			continue;
		}
		if (entry->buffer)
		{
			buffers++;
			buffer_bytes += entry->bytes;
		}
		else
		{
			textures++;
			texture_bytes += entry->bytes;
		}
		vram_group_add(files, &file_count, file, "", entry->bytes);
		vram_group_add(groups, &group_count, file, what, entry->bytes);
	}
	SDL_UnlockSpinlock(&vram_lock);
	if (files != NULL && groups != NULL)
	{
		if (word == NULL && gpu.device != NULL)
		{
			backend_memory_t memory;
			uint64_t rays = backend_ray_bytes(gpu.device);
			uint64_t told = texture_bytes + buffer_bytes + rays;

			backend_memory(gpu.device, &memory);
			if (memory.driver_told)
			{
				SDL_Log("VRAM: %.0f MB are this game's, by the driver (the card has %.0f MB, and would give the game %.0f MB of them now)",
					(double)memory.driver_used / megabyte, (double)memory.card_size / megabyte, (double)memory.driver_budget / megabyte);
			}
			else
			{
				SDL_Log("VRAM: the driver does not tell what is the game's (the card has %.0f MB)", (double)memory.card_size / megabyte);
			}
			SDL_Log("  %8.1f MB  %5d x  textures", (double)texture_bytes / megabyte, textures);
			SDL_Log("  %8.1f MB  %5d x  buffers", (double)buffer_bytes / megabyte, buffers);
			SDL_Log("  %8.1f MB           the rays' structures", (double)rays / megabyte);
			SDL_Log("  %8.1f MB           padding, scratch memory, what is released and still in use",
				(double)(memory.used > told ? memory.used - told : 0) / megabyte);
			SDL_Log("  %8.1f MB           empty room in our %d memory blocks", (double)(memory.taken - memory.used) / megabyte, memory.blocks);
			if (memory.driver_told)
			{
				SDL_Log("  %8.1f MB           the driver's own (pipelines, the window's pictures)",
					(double)(memory.driver_used > memory.taken ? memory.driver_used - memory.taken : 0) / megabyte);
			}
			SDL_Log("  (and %.0f MB of the computer's own memory, for uploads and what is read back)", (double)memory.host_taken / megabyte);
		}
		else
		{
			SDL_Log("VRAM: with '%s': %d textures %.1f MB, %d buffers %.1f MB", word != NULL ? word : "", textures, (double)texture_bytes / megabyte,
				buffers, (double)buffer_bytes / megabyte);
		}
		SDL_Log("By the source file that made them:");
		vram_groups_log(files, file_count, most);
		SDL_Log("The largest (vram <word>: only the files or kinds with the word):");
		vram_groups_log(groups, group_count, most);
	}
	SDL_free(files);
	SDL_free(groups);
}

// ---------------------------------------------------------------------------
// Groups, and drawing inside a pass (gpu.h). A group is the
// lists the backend is given at every bind, kept ready

struct gpu_group_t
{
	gpu_level_t level;
	char name[32];
	uint32_t first_texture[GPU_STAGE_COUNT];
	uint32_t first_buffer[GPU_STAGE_COUNT];
	uint32_t texture_count[GPU_STAGE_COUNT];
	uint32_t buffer_count[GPU_STAGE_COUNT];
	SDL_GPUTextureSamplerBinding textures[GPU_STAGE_COUNT][GPU_GROUP_SLOTS];
	SDL_GPUBuffer *buffers[GPU_STAGE_COUNT][GPU_GROUP_SLOTS];
};

gpu_group_t *gpu_group_create(gpu_level_t level, const char *name)
{
	gpu_group_t *group = SDL_calloc(1, sizeof(*group));

	if (group == NULL)
	{
		return NULL;
	}
	group->level = level;
	SDL_strlcpy(group->name, name != NULL ? name : "", sizeof(group->name));
	return group;
}

void gpu_group_release(gpu_group_t *group)
{
	// (it owns nothing it holds)
	SDL_free(group);
}

void gpu_group_first_slots(gpu_group_t *group, gpu_stage_t stage, uint32_t first_texture, uint32_t first_buffer)
{
	if (group == NULL || stage >= GPU_STAGE_COUNT)
	{
		return;
	}
	group->first_texture[stage] = first_texture;
	group->first_buffer[stage] = first_buffer;
}

void gpu_group_set_texture(gpu_group_t *group, gpu_stage_t stage, uint32_t slot, gpu_texture_t *texture, gpu_sampler_t *sampler)
{
	if (group == NULL || stage >= GPU_STAGE_COUNT || slot >= GPU_GROUP_SLOTS)
	{
		SDL_assert(group == NULL || (stage < GPU_STAGE_COUNT && slot < GPU_GROUP_SLOTS));
		return;
	}
	group->textures[stage][slot].texture = texture;
	group->textures[stage][slot].sampler = sampler;
	group->texture_count[stage] = SDL_max(group->texture_count[stage], slot + 1);
}

void gpu_group_set_buffer(gpu_group_t *group, gpu_stage_t stage, uint32_t slot, gpu_buffer_t *buffer)
{
	if (group == NULL || stage >= GPU_STAGE_COUNT || slot >= GPU_GROUP_SLOTS)
	{
		SDL_assert(group == NULL || (stage < GPU_STAGE_COUNT && slot < GPU_GROUP_SLOTS));
		return;
	}
	group->buffers[stage][slot] = buffer;
	group->buffer_count[stage] = SDL_max(group->buffer_count[stage], slot + 1);
}

// Whether every slot up to the last one set holds something (an
// empty one is a mistake of whoever fills the group)
static bool group_whole(const gpu_group_t *group)
{
	for (int stage = 0; stage < GPU_STAGE_COUNT; stage++)
	{
		for (uint32_t slot = 0; slot < group->texture_count[stage]; slot++)
		{
			if (group->textures[stage][slot].texture == NULL || group->textures[stage][slot].sampler == NULL)
			{
				return false;
			}
		}
		for (uint32_t slot = 0; slot < group->buffer_count[stage]; slot++)
		{
			if (group->buffers[stage][slot] == NULL)
			{
				return false;
			}
		}
	}
	return true;
}

bool gpu_group_bind(gpu_render_pass_t *pass, const gpu_group_t *group)
{
	if (pass == NULL || group == NULL)
	{
		return false;
	}
	if (!group_whole(group))
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: the group \"%s\" has an empty slot; not bound", group->name);
		SDL_assert(false);
		return false;
	}
	if (group->texture_count[GPU_STAGE_VERTEX] > 0)
	{
		backend_bind_vertex_samplers(pass, group->first_texture[GPU_STAGE_VERTEX], group->textures[GPU_STAGE_VERTEX], group->texture_count[GPU_STAGE_VERTEX]);
	}
	if (group->texture_count[GPU_STAGE_FRAGMENT] > 0)
	{
		backend_bind_fragment_samplers(pass, group->first_texture[GPU_STAGE_FRAGMENT], group->textures[GPU_STAGE_FRAGMENT],
			group->texture_count[GPU_STAGE_FRAGMENT]);
	}
	if (group->buffer_count[GPU_STAGE_VERTEX] > 0)
	{
		backend_bind_vertex_storage_buffers(pass, group->first_buffer[GPU_STAGE_VERTEX], (SDL_GPUBuffer *const *)group->buffers[GPU_STAGE_VERTEX],
			group->buffer_count[GPU_STAGE_VERTEX]);
	}
	if (group->buffer_count[GPU_STAGE_FRAGMENT] > 0)
	{
		backend_bind_fragment_storage_buffers(pass, group->first_buffer[GPU_STAGE_FRAGMENT], (SDL_GPUBuffer *const *)group->buffers[GPU_STAGE_FRAGMENT],
			group->buffer_count[GPU_STAGE_FRAGMENT]);
	}
	return true;
}

gpu_render_pass_t *gpu_pass_begin(const gpu_color_target_t *colors, uint32_t color_count, const gpu_depth_target_t *depth)
{
	SDL_GPUColorTargetInfo color_infos[GPU_PASS_COLORS_MOST];
	SDL_GPUDepthStencilTargetInfo depth_info;
	SDL_GPUCommandBuffer *commands = gpu_commands();

	if (commands == NULL || color_count > GPU_PASS_COLORS_MOST || (color_count == 0 && depth == NULL))
	{
		SDL_assert(commands == NULL);
		return NULL;
	}
	SDL_zeroa(color_infos);
	for (uint32_t i = 0; i < color_count; i++)
	{
		if (colors[i].texture == NULL)
		{
			return NULL;
		}
		color_infos[i].texture = colors[i].texture;
		color_infos[i].mip_level = colors[i].level;
		color_infos[i].layer_or_depth_plane = colors[i].layer;
		color_infos[i].clear_color.r = colors[i].clear[0];
		color_infos[i].clear_color.g = colors[i].clear[1];
		color_infos[i].clear_color.b = colors[i].clear[2];
		color_infos[i].clear_color.a = colors[i].clear[3];
		color_infos[i].load_op = colors[i].load;
		color_infos[i].store_op = colors[i].store;
		color_infos[i].resolve_texture = colors[i].resolve_texture;
	}
	if (depth != NULL)
	{
		if (depth->texture == NULL)
		{
			return NULL;
		}
		SDL_zero(depth_info);
		depth_info.texture = depth->texture;
		depth_info.clear_depth = depth->clear;
		depth_info.load_op = depth->load;
		depth_info.store_op = depth->store;
		depth_info.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
		depth_info.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
	}
	return backend_begin_render_pass(commands, color_infos, color_count, depth != NULL ? &depth_info : NULL);
}

void gpu_pass_end(gpu_render_pass_t *pass)
{
	if (pass != NULL)
	{
		backend_end_render_pass(pass);
	}
}

void gpu_pass_viewport(gpu_render_pass_t *pass, float x, float y, float width, float height)
{
	SDL_GPUViewport viewport = { x, y, width, height, 0.0f, 1.0f };

	backend_set_viewport(pass, &viewport);
}

void gpu_pass_scissor(gpu_render_pass_t *pass, int x, int y, int width, int height)
{
	SDL_Rect rectangle = { x, y, width, height };

	backend_set_scissor(pass, &rectangle);
}

bool gpu_format_supported(SDL_GPUTextureFormat format, SDL_GPUTextureType type, SDL_GPUTextureUsageFlags usage)
{
	return gpu.device != NULL && backend_texture_supports_format(gpu.device, format, type, usage);
}

gpu_texture_t *gpu_create_multisampled_texture(SDL_GPUTextureFormat format, uint32_t width, uint32_t height, SDL_GPUTextureUsageFlags usage)
{
	SDL_GPUTextureCreateInfo info;
	SDL_GPUTexture *texture;

	SDL_zero(info);
	info.type = SDL_GPU_TEXTURETYPE_2D;
	info.format = format;
	info.usage = usage;
	info.width = width;
	info.height = height;
	info.layer_count_or_depth = 1;
	info.num_levels = 1;
	info.sample_count = gpu.scene_sample_count;
	texture = backend_create_texture(gpu.device, &info);
	frame_profile_count(FRAME_GPU_TEXTURES_MADE, 1);
	gpu_vram_track_texture(texture, &info);
	vram_made_by(texture, "render_target.c");
	return texture;
}

gpu_render_pass_t *gpu_pass_begin_described(const SDL_GPUColorTargetInfo *colors, uint32_t color_count, const SDL_GPUDepthStencilTargetInfo *depth)
{
	SDL_GPUCommandBuffer *commands = gpu_commands();

	return commands != NULL ? backend_begin_render_pass(commands, colors, color_count, depth) : NULL;
}

void gpu_pass_viewport_of(gpu_render_pass_t *pass, const SDL_GPUViewport *viewport)
{
	backend_set_viewport(pass, viewport);
}

void gpu_pass_scissor_of(gpu_render_pass_t *pass, const SDL_Rect *rectangle)
{
	backend_set_scissor(pass, rectangle);
}

void gpu_pass_depth_bias(gpu_render_pass_t *pass, float constant, float clamp, float slope)
{
	backend_set_depth_bias(pass, constant, clamp, slope);
}

void gpu_pass_textures(gpu_render_pass_t *pass, gpu_stage_t stage, uint32_t first_slot, const SDL_GPUTextureSamplerBinding *textures, uint32_t count)
{
	if (stage == GPU_STAGE_VERTEX)
	{
		backend_bind_vertex_samplers(pass, first_slot, textures, count);
	}
	else
	{
		backend_bind_fragment_samplers(pass, first_slot, textures, count);
	}
}

void gpu_pass_storage_buffers(gpu_render_pass_t *pass, gpu_stage_t stage, uint32_t first_slot, gpu_buffer_t *const *buffers, uint32_t count)
{
	if (stage == GPU_STAGE_VERTEX)
	{
		backend_bind_vertex_storage_buffers(pass, first_slot, (SDL_GPUBuffer *const *)buffers, count);
	}
	else
	{
		backend_bind_fragment_storage_buffers(pass, first_slot, (SDL_GPUBuffer *const *)buffers, count);
	}
}

void gpu_pass_vertex_bindings(gpu_render_pass_t *pass, uint32_t first_slot, const gpu_buffer_binding_t *bindings, uint32_t count)
{
	backend_bind_vertex_buffers(pass, first_slot, bindings, count);
}

void gpu_pass_index_binding(gpu_render_pass_t *pass, const gpu_buffer_binding_t *binding, SDL_GPUIndexElementSize index_size)
{
	backend_bind_index_buffer(pass, binding, index_size);
}

void gpu_draw_indirect(gpu_render_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset, uint32_t draw_count)
{
	backend_draw_primitives_indirect(pass, arguments, offset, draw_count);
}

gpu_compute_pass_t *gpu_compute_begin_described(const SDL_GPUStorageTextureReadWriteBinding *written_textures, uint32_t written_texture_count,
	const SDL_GPUStorageBufferReadWriteBinding *written_buffers, uint32_t written_buffer_count)
{
	SDL_GPUCommandBuffer *commands = gpu_commands();

	return commands != NULL ? backend_begin_compute_pass(commands, written_textures, written_texture_count, written_buffers, written_buffer_count)
		: NULL;
}

void gpu_compute_dispatch_indirect(gpu_compute_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset)
{
	backend_dispatch_compute_indirect(pass, arguments, offset);
}

bool gpu_timestamps_begin_frame(uint64_t nanoseconds[GPU_TIMESTAMP_SLOTS])
{
	SDL_memset(nanoseconds, 0, sizeof(uint64_t) * GPU_TIMESTAMP_SLOTS);
	return gpu.device != NULL && gpu.command_buffer != NULL && backend_timestamps_begin_frame(gpu.command_buffer, nanoseconds, GPU_TIMESTAMP_SLOTS);
}

uint32_t gpu_table_take(uint32_t count)
{
	uint32_t slots;
	uint32_t first;

	if (gpu.device == NULL)
	{
		return GPU_TABLE_NONE;
	}
	slots = backend_table_slots(gpu.device);
	if (slots > 0 && table_held == NULL)
	{
		table_held = SDL_calloc(slots, sizeof(*table_held));
	}
	if (table_held == NULL)
	{
		return GPU_TABLE_NONE;
	}
	first = backend_table_take(gpu.device, count);
	if (first == SDL_MAX_UINT32)
	{
		return GPU_TABLE_NONE;
	}
	SDL_memset(table_held + first, 0, sizeof(*table_held) * count);
	table_held_end = SDL_max(table_held_end, first + count);
	return first;
}

bool gpu_table_put(uint32_t slot, gpu_texture_t *texture, gpu_sampler_t *sampler)
{
	if (gpu.device == NULL || table_held == NULL || slot >= table_held_end || texture == NULL || sampler == NULL
		|| !backend_table_write(gpu.device, slot, texture, sampler))
	{
		return false;
	}
	table_held[slot].texture = texture;
	table_held[slot].sampler = sampler;
	return true;
}

void gpu_table_give_back(uint32_t first, uint32_t count)
{
	if (gpu.device == NULL || table_held == NULL || first == GPU_TABLE_NONE)
	{
		return;
	}
	for (uint32_t slot = first; slot < table_held_end && slot - first < count; slot++)
	{
		table_held[slot].texture = NULL;
		table_held[slot].sampler = NULL;
	}
	backend_table_give_back(gpu.device, first, count);
}

bool gpu_table_holds(uint32_t slot, const gpu_texture_t *texture, const gpu_sampler_t *sampler)
{
	return table_held != NULL && slot < table_held_end && texture != NULL && table_held[slot].texture == texture && table_held[slot].sampler == sampler;
}

uint32_t gpu_table_add(gpu_texture_t *texture, gpu_sampler_t *sampler)
{
	uint32_t slot = gpu_table_take(1);

	if (slot != GPU_TABLE_NONE && !gpu_table_put(slot, texture, sampler))
	{
		gpu_table_give_back(slot, 1);
		slot = GPU_TABLE_NONE;
	}
	return slot;
}

void gpu_table_remove(uint32_t slot)
{
	gpu_table_give_back(slot, 1);
}

void gpu_table_records(gpu_buffer_t *buffer)
{
	if (gpu.device != NULL && buffer != NULL)
	{
		backend_table_records(gpu.device, buffer);
	}
}

uint64_t gpu_table_changes(void)
{
	return table_changes;
}

void gpu_pass_draw_word(gpu_render_pass_t *pass, uint32_t word)
{
	backend_push_draw_word(pass, word);
}

bool gpu_occlusion_begin_frame(bool known[GPU_OCCLUSION_SLOTS], uint32_t pixels[GPU_OCCLUSION_SLOTS])
{
	SDL_memset(known, 0, sizeof(bool) * GPU_OCCLUSION_SLOTS);
	SDL_memset(pixels, 0, sizeof(uint32_t) * GPU_OCCLUSION_SLOTS);
	SDL_GPUCommandBuffer *commands = gpu.device != NULL ? gpu_commands() : NULL;

	return commands != NULL && backend_occlusion_begin_frame(commands, known, pixels, GPU_OCCLUSION_SLOTS);
}

void gpu_occlusion_begin(uint32_t slot)
{
	SDL_GPUCommandBuffer *commands = gpu.device != NULL ? gpu_commands() : NULL;

	if (commands != NULL && slot < GPU_OCCLUSION_SLOTS)
	{
		backend_occlusion_begin(commands, slot);
	}
}

void gpu_occlusion_end(uint32_t slot)
{
	SDL_GPUCommandBuffer *commands = gpu.device != NULL ? gpu_commands() : NULL;

	if (commands != NULL && slot < GPU_OCCLUSION_SLOTS)
	{
		backend_occlusion_end(commands, slot);
	}
}

bool gpu_statistics_begin_frame(bool known[GPU_STATISTICS_SLOTS], uint64_t counts[GPU_STATISTICS_SLOTS][GPU_STATISTIC_COUNT])
{
	SDL_memset(known, 0, sizeof(bool) * GPU_STATISTICS_SLOTS);
	SDL_memset(counts, 0, sizeof(uint64_t) * GPU_STATISTICS_SLOTS * GPU_STATISTIC_COUNT);
	SDL_GPUCommandBuffer *commands = gpu.device != NULL ? gpu_commands() : NULL;

	return commands != NULL && backend_statistics_begin_frame(commands, known, &counts[0][0], GPU_STATISTICS_SLOTS, GPU_STATISTIC_COUNT);
}

void gpu_statistics_begin(uint32_t slot)
{
	SDL_GPUCommandBuffer *commands = gpu.device != NULL ? gpu_commands() : NULL;

	if (commands != NULL && slot < GPU_STATISTICS_SLOTS)
	{
		backend_statistics_begin(commands, slot);
	}
}

void gpu_statistics_end(uint32_t slot)
{
	SDL_GPUCommandBuffer *commands = gpu.device != NULL ? gpu_commands() : NULL;

	if (commands != NULL && slot < GPU_STATISTICS_SLOTS)
	{
		backend_statistics_end(commands, slot);
	}
}

void gpu_timestamp(uint32_t slot)
{
	if (gpu.command_buffer != NULL && slot < GPU_TIMESTAMP_SLOTS)
	{
		backend_write_timestamp(gpu.command_buffer, slot);
	}
}

void gpu_wait_idle(void)
{
	if (gpu.device != NULL)
	{
		backend_wait_for_idle(gpu.device);
	}
}

const char *gpu_driver_name(void)
{
	return gpu.device != NULL ? backend_get_device_driver(gpu.device) : "none";
}

void gpu_group_map_clear(gpu_group_map_t *map)
{
	SDL_memset(map->texture, GPU_SLOT_NONE, sizeof(map->texture));
	SDL_memset(map->buffer, GPU_SLOT_NONE, sizeof(map->buffer));
	SDL_zeroa(map->texture_count);
	SDL_zeroa(map->buffer_count);
}

void gpu_group_map_texture(gpu_group_map_t *map, gpu_stage_t stage, uint32_t slot, uint32_t shader_slot)
{
	if (stage >= GPU_STAGE_COUNT || slot >= GPU_GROUP_SLOTS || shader_slot > 127)
	{
		SDL_assert(false);
		return;
	}
	map->texture[stage][slot] = (int8_t)shader_slot;
	map->texture_count[stage] = (uint8_t)SDL_max((uint32_t)map->texture_count[stage], slot + 1);
}

void gpu_group_map_buffer(gpu_group_map_t *map, gpu_stage_t stage, uint32_t slot, uint32_t shader_slot)
{
	if (stage >= GPU_STAGE_COUNT || slot >= GPU_GROUP_SLOTS || shader_slot > 127)
	{
		SDL_assert(false);
		return;
	}
	map->buffer[stage][slot] = (int8_t)shader_slot;
	map->buffer_count[stage] = (uint8_t)SDL_max((uint32_t)map->buffer_count[stage], slot + 1);
}

// (called for every material drawn: it looks only at the slots the map
// places, a material's color alone being one)
bool gpu_group_bind_mapped(gpu_render_pass_t *pass, const gpu_group_t *group, const gpu_group_map_t *map)
{
	if (pass == NULL || group == NULL || map == NULL)
	{
		return false;
	}
	// (first whether all it asks for is there: nothing bound by halves)
	for (int stage = 0; stage < GPU_STAGE_COUNT; stage++)
	{
		for (uint32_t slot = 0; slot < map->texture_count[stage]; slot++)
		{
			if (map->texture[stage][slot] >= 0 && (slot >= group->texture_count[stage] || group->textures[stage][slot].texture == NULL
				|| group->textures[stage][slot].sampler == NULL))
			{
				SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: the group \"%s\" has no texture in slot %u that its pipeline reads; not bound", group->name, slot);
				SDL_assert(false);
				return false;
			}
		}
		for (uint32_t slot = 0; slot < map->buffer_count[stage]; slot++)
		{
			if (map->buffer[stage][slot] >= 0 && (slot >= group->buffer_count[stage] || group->buffers[stage][slot] == NULL))
			{
				SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: the group \"%s\" has no buffer in slot %u that its pipeline reads; not bound", group->name, slot);
				SDL_assert(false);
				return false;
			}
		}
	}
	for (int stage = 0; stage < GPU_STAGE_COUNT; stage++)
	{
		// Runs of slots that follow each other in the group and in the
		// shaders go in one call
		for (uint32_t slot = 0; slot < map->texture_count[stage];)
		{
			uint32_t run = 1;

			if (map->texture[stage][slot] < 0)
			{
				slot++;
				continue;
			}
			while (slot + run < map->texture_count[stage] && map->texture[stage][slot + run] == map->texture[stage][slot] + (int8_t)run)
			{
				run++;
			}
			if (stage == GPU_STAGE_VERTEX)
			{
				backend_bind_vertex_samplers(pass, (uint32_t)map->texture[stage][slot], &group->textures[stage][slot], run);
			}
			else
			{
				backend_bind_fragment_samplers(pass, (uint32_t)map->texture[stage][slot], &group->textures[stage][slot], run);
			}
			slot += run;
		}
		for (uint32_t slot = 0; slot < map->buffer_count[stage];)
		{
			uint32_t run = 1;

			if (map->buffer[stage][slot] < 0)
			{
				slot++;
				continue;
			}
			while (slot + run < map->buffer_count[stage] && map->buffer[stage][slot + run] == map->buffer[stage][slot] + (int8_t)run)
			{
				run++;
			}
			if (stage == GPU_STAGE_VERTEX)
			{
				backend_bind_vertex_storage_buffers(pass, (uint32_t)map->buffer[stage][slot], (SDL_GPUBuffer *const *)&group->buffers[stage][slot], run);
			}
			else
			{
				backend_bind_fragment_storage_buffers(pass, (uint32_t)map->buffer[stage][slot], (SDL_GPUBuffer *const *)&group->buffers[stage][slot], run);
			}
			slot += run;
		}
	}
	return true;
}

void gpu_pass_pipeline(gpu_render_pass_t *pass, gpu_pipeline_t *pipeline)
{
	backend_bind_graphics_pipeline(pass, pipeline);
}

void gpu_pass_vertex_buffers(gpu_render_pass_t *pass, uint32_t first_slot, gpu_buffer_t *const *buffers, uint32_t count)
{
	SDL_GPUBufferBinding bindings[8];

	if (count > SDL_arraysize(bindings))
	{
		SDL_assert(false);
		return;
	}
	for (uint32_t i = 0; i < count; i++)
	{
		bindings[i].buffer = buffers[i];
		bindings[i].offset = 0;
	}
	backend_bind_vertex_buffers(pass, first_slot, bindings, count);
}

void gpu_pass_index_buffer(gpu_render_pass_t *pass, gpu_buffer_t *buffer, SDL_GPUIndexElementSize index_size)
{
	SDL_GPUBufferBinding binding = { buffer, 0 };

	backend_bind_index_buffer(pass, &binding, index_size);
}

void gpu_push_block(gpu_stage_t stage, uint32_t block, const void *data, uint32_t size)
{
	if (stage == GPU_STAGE_VERTEX)
	{
		backend_push_vertex_uniform_data(gpu_commands(), block, data, size);
	}
	else
	{
		backend_push_fragment_uniform_data(gpu_commands(), block, data, size);
	}
}

void gpu_draw(gpu_render_pass_t *pass, uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex, uint32_t first_instance)
{
	backend_draw_primitives(pass, vertex_count, instance_count, first_vertex, first_instance);
}

void gpu_draw_indexed(gpu_render_pass_t *pass, uint32_t index_count, uint32_t instance_count, uint32_t first_index, int32_t vertex_offset,
	uint32_t first_instance)
{
	backend_draw_indexed_primitives(pass, index_count, instance_count, first_index, vertex_offset, first_instance);
}

void gpu_draw_indexed_indirect(gpu_render_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset, uint32_t draw_count)
{
	backend_draw_indexed_primitives_indirect(pass, arguments, offset, draw_count);
}

bool gpu_rays_available(void)
{
	return gpu.device != NULL && backend_rays_available(gpu.device);
}

uint64_t gpu_ray_bytes(void)
{
	return gpu.device != NULL ? backend_ray_bytes(gpu.device) : 0;
}

gpu_ray_structure_t *gpu_ray_bottom_create(gpu_buffer_t *vertices, uint32_t vertex_offset, uint32_t vertex_stride, uint32_t vertex_count,
	gpu_buffer_t *indices, const gpu_ray_part_t *parts, uint32_t part_count)
{
	SDL_GPUCommandBuffer *commands = gpu_rays_available() ? gpu_commands() : NULL;

	if (commands == NULL)
	{
		return NULL;
	}
	// (the buffers' own uploads first: the building reads them)
	gpu_flush_uploads();
	return backend_ray_bottom_create(commands, vertices, vertex_offset, vertex_stride, vertex_count, indices, parts, part_count, false);
}

bool gpu_rays_packed_available(void)
{
	return gpu_rays_available() && backend_rays_packed_available(gpu.device);
}

gpu_ray_structure_t *gpu_ray_bottom_create_packed(gpu_buffer_t *vertices, uint32_t vertex_offset, uint32_t vertex_stride, uint32_t vertex_count,
	gpu_buffer_t *indices, const gpu_ray_part_t *parts, uint32_t part_count)
{
	SDL_GPUCommandBuffer *commands = gpu_rays_packed_available() ? gpu_commands() : NULL;

	if (commands == NULL)
	{
		return NULL;
	}
	gpu_flush_uploads();
	return backend_ray_bottom_create(commands, vertices, vertex_offset, vertex_stride, vertex_count, indices, parts, part_count, true);
}

uint64_t gpu_buffer_address(gpu_buffer_t *buffer)
{
	return gpu_rays_available() && buffer != NULL ? backend_buffer_address(gpu.device, buffer) : 0;
}

gpu_ray_structure_t *gpu_ray_top_create(uint32_t most_instances)
{
	return gpu_rays_available() ? backend_ray_top_create(gpu.device, most_instances) : NULL;
}

bool gpu_ray_top_set(gpu_ray_structure_t *top, const gpu_ray_instance_t *instances, uint32_t count)
{
	SDL_GPUCommandBuffer *commands = gpu_rays_available() && top != NULL ? gpu_commands() : NULL;

	return commands != NULL && backend_ray_top_set(commands, top, instances, count);
}

void gpu_ray_structure_release(gpu_ray_structure_t *structure)
{
	if (gpu.device != NULL && structure != NULL)
	{
		backend_ray_structure_release(gpu.device, structure);
	}
}

void gpu_table_rays(gpu_ray_structure_t *top)
{
	if (gpu.device != NULL && top != NULL)
	{
		backend_table_rays(gpu.device, top);
	}
}

bool gpu_shading_rate_available(void)
{
	return gpu.device != NULL && backend_shading_rate_available(gpu.device);
}

void gpu_pass_shading_rate(gpu_render_pass_t *pass, uint32_t width, uint32_t height)
{
	if (pass != NULL)
	{
		backend_set_shading_rate(pass, width, height);
	}
}

bool gpu_draws_counted(void)
{
	return gpu.device != NULL && backend_draws_counted(gpu.device);
}

void gpu_draw_indexed_indirect_count(gpu_render_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset, gpu_buffer_t *count_buffer,
	uint32_t count_offset, uint32_t most_draws)
{
	backend_draw_indexed_primitives_indirect_count(pass, arguments, offset, count_buffer, count_offset, most_draws);
}

gpu_compute_pass_t *gpu_compute_begin(const gpu_written_texture_t *written_textures, uint32_t written_texture_count,
	gpu_buffer_t *const *written_buffers, uint32_t written_buffer_count)
{
	SDL_GPUStorageTextureReadWriteBinding textures[GPU_COMPUTE_WRITTEN_MOST];
	SDL_GPUStorageBufferReadWriteBinding buffers[GPU_COMPUTE_WRITTEN_MOST];
	SDL_GPUCommandBuffer *commands = gpu_commands();

	if (commands == NULL || written_texture_count > GPU_COMPUTE_WRITTEN_MOST || written_buffer_count > GPU_COMPUTE_WRITTEN_MOST)
	{
		SDL_assert(commands == NULL);
		return NULL;
	}
	SDL_zeroa(textures);
	SDL_zeroa(buffers);
	for (uint32_t i = 0; i < written_texture_count; i++)
	{
		textures[i].texture = written_textures[i].texture;
		textures[i].mip_level = written_textures[i].level;
		textures[i].layer = written_textures[i].layer;
	}
	for (uint32_t i = 0; i < written_buffer_count; i++)
	{
		buffers[i].buffer = written_buffers[i];
	}
	return backend_begin_compute_pass(commands, textures, written_texture_count, buffers, written_buffer_count);
}

void gpu_side_by_side(bool side_by_side)
{
	SDL_GPUCommandBuffer *commands = gpu_commands();

	if (commands != NULL)
	{
		backend_side_by_side(commands, side_by_side);
	}
}

void gpu_compute_pipeline(gpu_compute_pass_t *pass, gpu_compute_pipeline_t *pipeline)
{
	backend_bind_compute_pipeline(pass, pipeline);
}

void gpu_compute_textures(gpu_compute_pass_t *pass, uint32_t first_slot, const gpu_sampled_texture_t *textures, uint32_t count)
{
	backend_bind_compute_samplers(pass, first_slot, textures, count);
}

void gpu_compute_read_textures(gpu_compute_pass_t *pass, uint32_t first_slot, gpu_texture_t *const *textures, uint32_t count)
{
	backend_bind_compute_storage_textures(pass, first_slot, (SDL_GPUTexture *const *)textures, count);
}

void gpu_compute_read_buffers(gpu_compute_pass_t *pass, uint32_t first_slot, gpu_buffer_t *const *buffers, uint32_t count)
{
	backend_bind_compute_storage_buffers(pass, first_slot, (SDL_GPUBuffer *const *)buffers, count);
}

void gpu_compute_push_block(uint32_t block, const void *data, uint32_t size)
{
	backend_push_compute_uniform_data(gpu_commands(), block, data, size);
}

void gpu_compute_dispatch(gpu_compute_pass_t *pass, uint32_t groups_x, uint32_t groups_y, uint32_t groups_z)
{
	backend_dispatch_compute(pass, groups_x, groups_y, groups_z);
}

void gpu_compute_end(gpu_compute_pass_t *pass)
{
	if (pass != NULL)
	{
		backend_end_compute_pass(pass);
	}
}

void gpu_release_compute_pipeline(gpu_compute_pipeline_t *pipeline)
{
	if (pipeline != NULL && gpu.device != NULL)
	{
		backend_release_compute_pipeline(gpu.device, pipeline);
	}
}

bool gpu_copy_buffer(gpu_buffer_t *source, uint32_t source_offset, gpu_buffer_t *destination, uint32_t destination_offset, uint32_t size)
{
	SDL_GPUBufferLocation from = { source, source_offset };
	SDL_GPUBufferLocation to = { destination, destination_offset };
	SDL_GPUCommandBuffer *commands = gpu_commands();
	SDL_GPUCopyPass *copy = commands != NULL && source != NULL && destination != NULL ? backend_begin_copy_pass(commands) : NULL;

	if (copy == NULL)
	{
		return false;
	}
	backend_copy_buffer_to_buffer(copy, &from, &to, size, false);
	backend_end_copy_pass(copy);
	return true;
}

bool gpu_copy_texture(gpu_texture_t *source, uint32_t source_level, uint32_t source_layer, gpu_texture_t *destination,
	uint32_t destination_level, uint32_t destination_layer, uint32_t width, uint32_t height)
{
	SDL_GPUTextureLocation from;
	SDL_GPUTextureLocation to;
	SDL_GPUCommandBuffer *commands = gpu_commands();
	SDL_GPUCopyPass *copy = commands != NULL && source != NULL && destination != NULL ? backend_begin_copy_pass(commands) : NULL;

	if (copy == NULL)
	{
		return false;
	}
	SDL_zero(from);
	from.texture = source;
	from.mip_level = source_level;
	from.layer = source_layer;
	SDL_zero(to);
	to.texture = destination;
	to.mip_level = destination_level;
	to.layer = destination_layer;
	backend_copy_texture_to_texture(copy, &from, &to, width, height, 1, false);
	backend_end_copy_pass(copy);
	return true;
}

gpu_readback_t *gpu_readback_create(uint32_t size)
{
	SDL_GPUTransferBufferCreateInfo info;
	SDL_GPUTransferBuffer *readback;

	if (gpu.device == NULL || size == 0)
	{
		return NULL;
	}
	SDL_zero(info);
	info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
	info.size = size;
	readback = backend_create_transfer_buffer(gpu.device, &info);
	frame_profile_count(FRAME_GPU_TRANSFERS_MADE, 1);
	return readback;
}

void gpu_readback_release(gpu_readback_t *readback)
{
	if (readback != NULL && gpu.device != NULL)
	{
		frame_profile_count(FRAME_GPU_RELEASED, 1);
		backend_release_transfer_buffer(gpu.device, readback);
	}
}

bool gpu_readback_texture(gpu_readback_t *readback, uint32_t offset, gpu_texture_t *texture, uint32_t level, uint32_t layer, uint32_t x,
	uint32_t y, uint32_t width, uint32_t height)
{
	SDL_GPUTextureRegion source;
	SDL_GPUTextureTransferInfo destination;
	SDL_GPUCommandBuffer *commands = gpu_commands();
	SDL_GPUCopyPass *copy = commands != NULL && readback != NULL && texture != NULL ? backend_begin_copy_pass(commands) : NULL;

	if (copy == NULL)
	{
		return false;
	}
	SDL_zero(source);
	source.texture = texture;
	source.mip_level = level;
	source.layer = layer;
	source.x = x;
	source.y = y;
	source.w = width;
	source.h = height;
	source.d = 1;
	SDL_zero(destination);
	destination.transfer_buffer = readback;
	destination.offset = offset;
	backend_download_from_texture(copy, &source, &destination);
	backend_end_copy_pass(copy);
	return true;
}

bool gpu_readback_buffer(gpu_readback_t *readback, uint32_t offset, gpu_buffer_t *buffer, uint32_t buffer_offset, uint32_t size)
{
	SDL_GPUBufferRegion source = { buffer, buffer_offset, size };
	SDL_GPUTransferBufferLocation destination = { readback, offset };
	SDL_GPUCommandBuffer *commands = gpu_commands();
	SDL_GPUCopyPass *copy = commands != NULL && readback != NULL && buffer != NULL ? backend_begin_copy_pass(commands) : NULL;

	if (copy == NULL)
	{
		return false;
	}
	backend_download_from_buffer(copy, &source, &destination);
	backend_end_copy_pass(copy);
	return true;
}

const void *gpu_readback_map(gpu_readback_t *readback)
{
	return readback != NULL && gpu.device != NULL ? backend_map_transfer_buffer(gpu.device, readback, false) : NULL;
}

void gpu_readback_unmap(gpu_readback_t *readback)
{
	if (readback != NULL && gpu.device != NULL)
	{
		backend_unmap_transfer_buffer(gpu.device, readback);
	}
}

gpu_copy_pass_t *gpu_copy_begin(void)
{
	SDL_GPUCommandBuffer *commands = gpu_commands();

	return commands != NULL ? backend_begin_copy_pass(commands) : NULL;
}

void gpu_copy_texture_at(gpu_copy_pass_t *copy, const SDL_GPUTextureLocation *source, const SDL_GPUTextureLocation *destination, uint32_t width,
	uint32_t height)
{
	backend_copy_texture_to_texture(copy, source, destination, width, height, 1, false);
}

void gpu_copy_buffer_at(gpu_copy_pass_t *copy, const SDL_GPUBufferLocation *source, const SDL_GPUBufferLocation *destination, uint32_t size)
{
	backend_copy_buffer_to_buffer(copy, source, destination, size, false);
}

void gpu_copy_read_texture(gpu_copy_pass_t *copy, const SDL_GPUTextureRegion *source, const SDL_GPUTextureTransferInfo *destination)
{
	backend_download_from_texture(copy, source, destination);
}

void gpu_copy_read_buffer(gpu_copy_pass_t *copy, const SDL_GPUBufferRegion *source, const SDL_GPUTransferBufferLocation *destination)
{
	backend_download_from_buffer(copy, source, destination);
}

void gpu_copy_end(gpu_copy_pass_t *copy)
{
	if (copy != NULL)
	{
		backend_end_copy_pass(copy);
	}
}

bool gpu_aside_separate(void)
{
	return gpu.device != NULL && backend_aside_separate(gpu.device);
}

void gpu_aside_textures(bool shared)
{
	if (gpu.device != NULL)
	{
		backend_share_new_textures(gpu.device, shared);
	}
}

bool gpu_aside_begin(void)
{
	if (gpu.device == NULL || gpu.aside_command_buffer != NULL)
	{
		return false;
	}
	// (the uploads waiting are the frames': recorded there first)
	gpu_flush_uploads();
	gpu.aside_command_buffer = backend_acquire_aside_command_buffer(gpu.device);
	if (gpu.aside_command_buffer == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "GPU: no command buffer for the work aside: %s", SDL_GetError());
		return false;
	}
	return true;
}

gpu_fence_t *gpu_aside_submit(void)
{
	SDL_GPUCommandBuffer *commands = gpu.aside_command_buffer;

	if (gpu.device == NULL || commands == NULL)
	{
		return NULL;
	}
	gpu.aside_command_buffer = NULL;
	return backend_submit_command_buffer_and_acquire_fence(commands);
}

bool gpu_fence_done(gpu_fence_t *fence)
{
	return fence == NULL || gpu.device == NULL || backend_query_fence(gpu.device, fence);
}

void gpu_fence_wait(gpu_fence_t *fence)
{
	if (fence != NULL && gpu.device != NULL)
	{
		backend_wait_for_fences(gpu.device, true, &fence, 1);
	}
}

void gpu_fence_release(gpu_fence_t *fence)
{
	if (fence != NULL && gpu.device != NULL)
	{
		backend_release_fence(gpu.device, fence);
	}
}

void gpu_release_shader(gpu_shader_t *shader)
{
	if (shader != NULL && gpu.device != NULL)
	{
		backend_release_shader(gpu.device, shader);
	}
}

void gpu_release_pipeline(gpu_pipeline_t *pipeline)
{
	if (pipeline != NULL && gpu.device != NULL)
	{
		backend_release_graphics_pipeline(gpu.device, pipeline);
	}
}
