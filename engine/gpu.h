// The GPU, through SDL_GPU (Vulkan on Linux, Android and Windows; Metal on
// Macs; D3D12 possible). One device for the whole game, kept in `gpu`
// below: the renderers draw into the passes the frame opens, and their
// uploads wait in a staging area until the next copy pass.
//
// A frame:
//   gpu_begin_frame         the command buffer, the window's texture
//   uploads                 gpu_upload_texture / gpu_upload_buffer: copied
//                           into the staging area, nothing reaches the GPU yet
//   gpu_flush_uploads       one copy pass with everything waiting (render
//                           and compute passes call it before they begin)
//   passes                  shadow maps, compute, the scene, the interface
//   gpu_end_frame           the final picture to the window (and a
//                           screenshot, if asked), submit
//
// Coordinates: clip space depth is 0..1 (not OpenGL's -1..1: see
// gpu_clip_matrix) and +Y is up; a texture's first row is its top, so a
// picture rendered into a texture is sampled with v = 0.5 - 0.5 * y.
//
// Shaders are GLSL, compiled to SPIR-V by `make shaders` into
// data/shaders/spirv/ (see the Makefile); their resources follow SDL_GPU's
// layout: vertex shaders take their textures from set 0 and uniform
// blocks from set 1, fragment shaders from sets 2 and 3 (common.glsl has
// macros for both).

#ifndef GPU_H
#define GPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <SDL3/SDL.h>

typedef struct
{
	SDL_GPUTexture *texture;       // NULL: a buffer
	SDL_GPUBuffer *buffer;
	uint32_t level;
	uint32_t layer;
	uint32_t x;
	uint32_t y;
	uint32_t width;
	uint32_t height;
	uint32_t depth;                // 3D textures: slices (0 or 1: one)
	uint32_t offset;               // into the buffer
	size_t staging_offset;
	size_t size;
} gpu_pending_upload_t;

typedef struct
{
	SDL_GPUDevice *device;
	SDL_Window *window;
	SDL_GPUTextureFormat swapchain_format;
	SDL_GPUTextureFormat depth_format;  // for the scene
	SDL_GPUTextureFormat shadow_depth_format; // for the shadow maps (depth_format, or 16 bits: render.shadow_depth_16_bit)
	// The scene's multisampling (render.msaa; render_target.h): its samples
	// per pixel, as the device can do them (1: none)
	SDL_GPUSampleCount scene_sample_count;
	uint32_t scene_samples;
	bool vsync;
	// Vulkan 1.1 asked for (SDL 3.4's Vulkan options; not with older SDL,
	// or if the device refused): the compute shaders' subgroup variants
	// (*.comp.subgroups.spv: one atomic a subgroup, not one a thread) may
	// be loaded
	bool vulkan_11;

	// The frame being recorded (NULL between frames)
	SDL_GPUCommandBuffer *command_buffer;
	// Work recorded between frames (the simulation, uploads), submitted
	// before the next frame begins or when someone needs its results
	SDL_GPUCommandBuffer *work_command_buffer;
	// The work aside being recorded (gpu_aside_begin): what gpu_commands
	// gives while there is one
	SDL_GPUCommandBuffer *aside_command_buffer;
	SDL_GPUTexture *swapchain_texture;  // NULL if the window cannot be drawn into now
	uint32_t window_width;
	uint32_t window_height;
	// The frame's picture, at the window's size: the scene goes in, the
	// interface on top, then it is copied to the window (and is what a
	// screenshot downloads). Drawn into straight (direct_present), it is
	// the window's own picture once gpu_final_target() asked for it; draw
	// into it only after that call
	SDL_GPUTexture *final_texture;
	SDL_GPUTextureFormat final_format;  // its format now: GPU_FINAL_FORMAT, or the window's straight
	uint32_t final_width;
	uint32_t final_height;
	SDL_GPUTexture *own_final_texture;  // the one copied to the window
	uint32_t own_final_width;
	uint32_t own_final_height;
	// The frame's picture drawn straight into the window's, not into our
	// own and copied there at the end: one full screen copy less (on a
	// laptop's shared memory or a phone's tiles worth a millisecond), but
	// the window's picture asked for before the post pass and the
	// interface, not after them (gpu_set_direct_present). Not for a frame
	// a screenshot is taken of (capture_next), nor where the window's
	// format is sRGB (the picture is already encoded)
	bool direct_present;
	bool direct_possible;
	bool capture_next;                  // the caller will want this frame's pixels: set before gpu_begin_frame
	bool frame_direct;                  // this frame is drawn straight
	bool frame_acquired;                // ...and the window's picture was asked for
	// Where in it the scene goes (pixels; a width of 0: all of it): the
	// editor's bars round it (gpu_set_scene_rect)
	int32_t scene_x;
	int32_t scene_y;
	int32_t scene_width;
	int32_t scene_height;

	// Uploads waiting for the next copy pass: their bytes in staging, in order
	uint8_t *staging;
	size_t staging_used;
	size_t staging_capacity;
	gpu_pending_upload_t *pending;
	int pending_count;
	int pending_capacity;
	SDL_GPUTexture **mipmap_requests;  // mipmaps to make after the uploads
	int mipmap_count;
	int mipmap_capacity;
	SDL_GPUTransferBuffer *transfer;
	uint32_t transfer_capacity;
	// ...and a small one for what a frame sends up (the interface's
	// vertices, a chunk, the objects touched): the big one grows to the
	// largest load ever staged (the textures at the start, 64 MB), and
	// being mapped cycled at every flush, several a frame, the driver was
	// asked for copies of all of that
	SDL_GPUTransferBuffer *transfer_small;

	// Samplers everyone uses
	SDL_GPUSampler *linear_repeat;      // trilinear, anisotropic (textures of things)
	SDL_GPUSampler *linear_repeat_plain; // trilinear, not anisotropic (the ground's broad maps: variation, cloud shadows)
	SDL_GPUSampler *linear_clamp;
	SDL_GPUSampler *nearest_clamp;      // exact texels (maps of the world, integer textures)
	SDL_GPUSampler *shadow_compare;     // depth comparison, 2x2 filtered
	float maximum_anisotropy;
	// The same with its levels of detail biased (sharper: the buildings'
	// textures under the temporal anti-aliasing, which softens them;
	// gpu_biased_sampler), made for the bias asked last
	SDL_GPUSampler *linear_repeat_biased;
	float linear_repeat_bias;

	// Statistics
	uint64_t uploaded_bytes;            // since the start
} gpu_t;

extern gpu_t gpu;

// Makes the device and claims the window (NULL: no window, for the tests
// that run without one). False if no driver can do it (the game cannot run
// then)
bool gpu_create(SDL_Window *window, bool vsync, float anisotropy);
void gpu_destroy(void);
void gpu_set_vsync(bool vsync);
// The textures' sampler made again when the anisotropy changed (1..16)
void gpu_set_anisotropy(float anisotropy);

// The scene's multisampling: 1 (none), 2, 4 or 8 samples per pixel, or
// fewer if the device cannot do as many. Before the renderers make their
// pipelines (they are made for it: a change takes effect at the next start)
void gpu_set_scene_samples(int samples);
// The scene drawn into this part of the frame's picture (pixels from its
// top left), the rest left to the interface; a width of 0: all of it
void gpu_set_scene_rect(int32_t x, int32_t y, int32_t width, int32_t height);

// gpu.linear_repeat with its levels of detail biased by bias (negative:
// sharper); 0, or none made: gpu.linear_repeat itself
SDL_GPUSampler *gpu_biased_sampler(float bias);

// A shader from data/shaders/spirv/<name>.spv (name with its extension,
// "terrain.vert"), with the number of each kind of resource it uses
SDL_GPUShader *gpu_load_shader(const char *name, uint32_t samplers, uint32_t storage_buffers, uint32_t uniform_buffers);

typedef struct
{
	uint32_t samplers;
	uint32_t readonly_storage_buffers;
	uint32_t readwrite_storage_buffers;
	uint32_t uniform_buffers;
	uint32_t threads_x;            // its local size
	uint32_t readonly_storage_textures;
	uint32_t readwrite_storage_textures;
} gpu_compute_layout_t;

SDL_GPUComputePipeline *gpu_load_compute(const char *name, const gpu_compute_layout_t *layout);

// Textures: levels 0 means a full mipmap chain
SDL_GPUTexture *gpu_create_texture(SDL_GPUTextureType type, SDL_GPUTextureFormat format, uint32_t width, uint32_t height,
	uint32_t layers, uint32_t levels, SDL_GPUTextureUsageFlags usage);
SDL_GPUBuffer *gpu_create_buffer(SDL_GPUBufferUsageFlags usage, uint32_t size);

// What is on the GPU, counted: every texture and buffer made here (or told
// with gpu_vram_track_texture: the multisampled targets, made apart) is
// kept in a table with its size until it is released, which is why the
// engine releases them through gpu_release_* and never SDL's own. A
// texture's size is its levels', layers' and samples' texels in its
// format; what the driver adds (padding, its own copies) and what SDL
// keeps (the swapchain, its transfer buffers) are not in it, so the sum is
// below what the card reports. gpu_vram_name gives one a name to be told
// by; gpu_vram_log lists the lot, summed by name (or, unnamed, by what it
// is: format, size, use), the largest most first
void gpu_vram_track_texture(SDL_GPUTexture *texture, const SDL_GPUTextureCreateInfo *info);
void gpu_vram_name(void *texture_or_buffer, const char *name);
void gpu_release_texture(SDL_GPUTexture *texture);
void gpu_release_buffer(SDL_GPUBuffer *buffer);
void gpu_vram_log(int most);
uint32_t gpu_mip_count(uint32_t width, uint32_t height);

// Uploads: the data is copied now (it can be freed at once) and reaches
// the GPU at the next flush. Rows are tightly packed
// A whole 3D texture's level 0 (slices one after the other)
void gpu_upload_volume(SDL_GPUTexture *texture, uint32_t width, uint32_t height, uint32_t depth, const void *data, size_t size);
void gpu_upload_texture(SDL_GPUTexture *texture, uint32_t level, uint32_t layer, uint32_t x, uint32_t y, uint32_t width, uint32_t height,
	const void *data, size_t size);
void gpu_upload_buffer(SDL_GPUBuffer *buffer, uint32_t offset, const void *data, size_t size);
void gpu_generate_mipmaps(SDL_GPUTexture *texture);
// Everything waiting goes to the GPU: recorded into gpu_commands()
void gpu_flush_uploads(void);

// Where GPU work goes now: the frame's command buffer while a frame is
// recorded, else the work command buffer (made when first asked for)
SDL_GPUCommandBuffer *gpu_commands(void);
// Submits the work recorded between frames (if any); with fence_out, a
// fence to wait for it (NULL if nothing was submitted; release it)
void gpu_submit_work(SDL_GPUFence **fence_out);

// The frame. begin: false if there is nothing to draw into (minimized);
// the passes are skipped then, but uploads still flush at the end
bool gpu_begin_frame(void);
// The final picture goes to the window; with pixels_out, it is also
// downloaded (RGBA8, rows from the top, width * height * 4 bytes, SDL_free
// it), which waits for the GPU
void gpu_end_frame(uint8_t **pixels_out, uint32_t *width_out, uint32_t *height_out);

// Draws the frame straight into the window's picture (see direct_present)
void gpu_set_direct_present(bool direct);
// The frame's picture, to draw into now (the window's own drawn straight:
// asked for here, at the first call); NULL if there is none (minimized).
// gpu.final_format is the format to draw with
SDL_GPUTexture *gpu_final_target(void);

// The frame's own picture's format (the passes into it made for it, and
// for gpu.swapchain_format when drawn straight)
#define GPU_FINAL_FORMAT SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM
// Formats the passes draw into: the scene is linear light in floats
// (brighter than white is kept, for post.h)
#define GPU_SCENE_COLOR_FORMAT SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT
// The multisampled scene's second target: each sample's depth, which its
// resolve averages into the plain depth (render_target.h; scene_depth.glsl)
#define GPU_SCENE_DEPTH_VALUE_FORMAT SDL_GPU_TEXTUREFORMAT_R32_FLOAT

typedef enum
{
	GPU_BLEND_NONE = 0,
	GPU_BLEND_ALPHA,               // straight alpha (the interface)
	GPU_BLEND_PREMULTIPLIED,       // premultiplied: alpha 0 adds (particles)
	GPU_BLEND_ADD,                 // added to what is there (the color only; negative takes away)
	GPU_BLEND_MULTIPLY             // what is there times the color (the color only: ambient occlusion)
} gpu_blend_t;

// Most of what a graphics pipeline needs, with the game's usual defaults
// for the rest: triangle lists, counterclockwise front faces, depth 0..1
typedef struct
{
	SDL_GPUShader *vertex_shader;
	SDL_GPUShader *fragment_shader;
	const SDL_GPUVertexBufferDescription *vertex_buffers;
	uint32_t vertex_buffer_count;
	const SDL_GPUVertexAttribute *vertex_attributes;
	uint32_t vertex_attribute_count;
	SDL_GPUPrimitiveType primitive;       // 0: triangle list
	SDL_GPUCullMode cull;
	SDL_GPUFillMode fill;
	bool depth_test;
	bool depth_write;
	SDL_GPUCompareOp depth_compare;       // 0: less or equal
	float depth_bias_constant;            // polygon offset (shadow maps)
	float depth_bias_slope;
	gpu_blend_t blend;
	bool depth_only;                      // a shadow map: no color target
	SDL_GPUTextureFormat color_format;    // 0: the scene's
	bool no_depth;                        // the interface: no depth target
	// More color targets after the first, unblended, all of this format
	// (the water's rays for its reflections)
	uint32_t extra_color_target_count;
	SDL_GPUTextureFormat extra_color_format;
	// Drawn in the scene's first part (the land, the things on it, the
	// sky: render_target.h): with multisampling, gpu.scene_sample_count
	// samples and the depth value target after the color (its shaders
	// write it: scene_depth.glsl). Nothing changes without multisampling
	bool multisampled;
	// ... and the cut out leaves' edges smoothed by their alpha (its
	// shaders write their coverage as the alpha: alpha_cutout in
	// scene_depth.glsl)
	bool alpha_to_coverage;
	// depth_only: a depth target of this format (0: the shadow maps')
	SDL_GPUTextureFormat depth_format;
	// Drawn into the scene's targets, but only the depth is written (the
	// plants' depth before they are lit); with alpha to coverage, the
	// samples' the shader's alpha covers
	bool no_color_write;
	// Drawn into the scene's targets, but only its color is written: not
	// the samples' depth values beside it (a view for looking into things,
	// drawn over the scene)
	bool color_only;
} gpu_pipeline_info_t;

SDL_GPUGraphicsPipeline *gpu_make_pipeline(const gpu_pipeline_info_t *info, const char *name);

// ---------------------------------------------------------------------------
// Drawing inside a pass, without SDL_GPU's names (docs/claude/05_vulkan_plan.md:
// the renderers are moved onto these one file at a time, and then the
// GPU underneath changed from SDL_GPU to Vulkan without touching them).
// While SDL_GPU is underneath, the types are SDL_GPU's own under other
// names, so a file that has moved and one that has not hand each other
// textures and passes as they are. Formats, compare operations and the
// like keep SDL_GPU's constants for good: a vocabulary, not a dependency.

typedef SDL_GPUTexture gpu_texture_t;
typedef SDL_GPUBuffer gpu_buffer_t;
typedef SDL_GPUSampler gpu_sampler_t;
typedef SDL_GPUShader gpu_shader_t;
typedef SDL_GPUGraphicsPipeline gpu_pipeline_t;
typedef SDL_GPURenderPass gpu_render_pass_t;

// What a pass draws with is bound in groups, by how often it changes:
//   the scene's     what every lit shader reads (the shadow maps, the
//                   clouds' shadow, the sky's occlusion ...): once a pass;
//   a material's    a thing's own textures: once a material (or, where
//                   the card keeps every texture in one table, never);
//   a draw's        what one renderer needs beside those: once a run of
//                   its draws.
// A group is made once, where its pipeline is made or its resources are
// loaded, and bound by its handle; it is not put together again each
// frame. What one of its slots holds may be changed (a texture made again
// at another size, one borrowed from elsewhere that became another): by
// gpu_group_set_*, at the time it changes, not at every draw.
typedef enum
{
	GPU_LEVEL_SCENE = 0,
	GPU_LEVEL_MATERIAL,
	GPU_LEVEL_DRAW,
	GPU_LEVEL_COUNT
} gpu_level_t;

typedef enum
{
	GPU_STAGE_VERTEX = 0,
	GPU_STAGE_FRAGMENT,
	GPU_STAGE_COUNT
} gpu_stage_t;

// The most textures, and the most buffers, a group holds for one stage
#define GPU_GROUP_SLOTS 16

typedef struct gpu_group_t gpu_group_t;

// An empty group (NULL: out of memory). name: for the log
gpu_group_t *gpu_group_create(gpu_level_t level, const char *name);
void gpu_group_release(gpu_group_t *group);
// Where the group's textures (and its buffers) start among a stage's, as
// its shaders number them: their X_FIRST (common.glsl), 0 unless set. Only
// SDL_GPU needs it, which numbers a stage's textures in one row; under
// Vulkan each level is a set of its own, counted from 0
void gpu_group_first_slots(gpu_group_t *group, gpu_stage_t stage, uint32_t first_texture, uint32_t first_buffer);
// Slot (from 0, within the group) of a stage: a texture with the sampler
// it is read through; a storage buffer the shaders read
void gpu_group_set_texture(gpu_group_t *group, gpu_stage_t stage, uint32_t slot, gpu_texture_t *texture, gpu_sampler_t *sampler);
void gpu_group_set_buffer(gpu_group_t *group, gpu_stage_t stage, uint32_t slot, gpu_buffer_t *buffer);
// For the draws that follow in the pass. False, and nothing bound, if a
// slot up to the last one set holds nothing: do not draw then
bool gpu_group_bind(gpu_render_pass_t *pass, const gpu_group_t *group);

// A render pass, recorded where the frame's or the work's commands are
// (gpu_commands): its color targets and its depth, each with what it
// starts from (SDL_GPU_LOADOP_LOAD: what the texture holds, _CLEAR, or
// _DONT_CARE: all of it drawn over) and whether what was drawn is kept
// (SDL_GPU_STOREOP_STORE, _DONT_CARE: nobody reads it after the pass, or
// _RESOLVE for a multisampled color: its samples averaged into
// resolve_texture and not kept). Said by who opens the pass, every time:
// nothing is kept or cleared by default. The viewport starts as the whole
// first target. NULL: nothing to draw into, nothing to end
typedef struct
{
	gpu_texture_t *texture;
	uint32_t level;
	uint32_t layer;
	SDL_GPULoadOp load;
	SDL_GPUStoreOp store;
	float clear[4];
	gpu_texture_t *resolve_texture;
} gpu_color_target_t;

typedef struct
{
	gpu_texture_t *texture;
	SDL_GPULoadOp load;
	SDL_GPUStoreOp store;
	float clear;
} gpu_depth_target_t;

#define GPU_PASS_COLORS_MOST 4

gpu_render_pass_t *gpu_pass_begin(const gpu_color_target_t *colors, uint32_t color_count, const gpu_depth_target_t *depth);
void gpu_pass_end(gpu_render_pass_t *pass);
// (depths 0 to 1)
void gpu_pass_viewport(gpu_render_pass_t *pass, float x, float y, float width, float height);
void gpu_pass_scissor(gpu_render_pass_t *pass, int x, int y, int width, int height);

// Moments marked in the frame's commands, read back as times on the card's
// own clock (the engine's own Vulkan backend alone: SDL_GPU has no such
// thing). gpu_timestamps_begin_frame, once a frame before any mark: begins
// the frame's set and gives the times of the set marked some frames ago,
// in nanoseconds, a slot each (0: not marked that frame, or not there
// yet); false: no such clock here. gpu_timestamp marks a slot where the
// commands are now, inside a pass or between passes; a slot once a frame.
// The difference between two slots is the card's time for what was
// recorded between them (gpu_timer.h keeps those by pass)
#define GPU_TIMESTAMP_SLOTS 128
bool gpu_timestamps_begin_frame(uint64_t nanoseconds[GPU_TIMESTAMP_SLOTS]);
void gpu_timestamp(uint32_t slot);

// Whether anything of some draws reached the picture: the card asked (an
// occlusion query; the engine's own Vulkan backend alone). A few slots a
// frame. gpu_occlusion_begin_frame, once a frame before any pass: begins
// the frame's set and gives the answers of a set of a few frames ago, a
// slot each: known (the slot was asked that frame and its answer is
// there) and pixels (how many of its draws' passed the depth test and
// were not discarded; UINT32_MAX for some, on a card that does not count
// them); false: no such thing here. gpu_occlusion_begin and
// gpu_occlusion_end round the draws asked about, both inside the same
// render pass; a slot once a frame
#define GPU_OCCLUSION_SLOTS 4
bool gpu_occlusion_begin_frame(bool known[GPU_OCCLUSION_SLOTS], uint32_t pixels[GPU_OCCLUSION_SLOTS]);
void gpu_occlusion_begin(uint32_t slot);
void gpu_occlusion_end(uint32_t slot);

// What the card did for some draws, counted by it (a pipeline statistics
// query; the engine's own Vulkan backend alone, where the card has them):
// the triangles given, the vertices shaded, the triangles past the
// clipping, the fragments shaded. As the occlusion's above:
// gpu_statistics_begin_frame once a frame before any pass, giving the
// counts of a set of a few frames ago (known: the slot was asked that
// frame and its answer is there); gpu_statistics_begin and
// gpu_statistics_end round the draws, both inside the same render pass,
// a slot once a frame, one slot open at a time
#define GPU_STATISTICS_SLOTS 13
typedef enum
{
	GPU_STATISTIC_TRIANGLES = 0,       // the triangles given (the input assembly's)
	GPU_STATISTIC_VERTICES,            // the vertex shader run
	GPU_STATISTIC_CLIPPED,             // the triangles past the clipping and the culling
	GPU_STATISTIC_FRAGMENTS,           // the fragment shader run
	GPU_STATISTIC_COUNT
} gpu_statistic_t;
bool gpu_statistics_begin_frame(bool known[GPU_STATISTICS_SLOTS], uint64_t counts[GPU_STATISTICS_SLOTS][GPU_STATISTIC_COUNT]);
void gpu_statistics_begin(uint32_t slot);
void gpu_statistics_end(uint32_t slot);

// The texture table (the engine's own Vulkan backend alone): every texture
// put in it can be read by any vertex or fragment shader, by the slot it
// was given (common.glsl, TABLE_SET), with nothing bound for it by the
// draw: a draw's material becomes a number. gpu_table_take gives the first
// of so many slots side by side (a material's textures: one number tells
// them all), GPU_TABLE_NONE where there is no table or no such room;
// gpu_table_put puts a texture in one of them, once: a slot is never
// written again while commands that read it may still run, so what
// changes (a texture streamed in sharper) takes new slots and gives the
// old ones back (gpu_table_give_back). gpu_table_holds: whether the slot
// still holds that texture with that sampler; no longer once either has
// been released (the slot is then not to be read: its owner takes new
// ones). gpu_table_add and gpu_table_remove: one slot taken and put,
// given back.
//
// The draws' records, beside the table: one buffer of words (made with
// SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ) that every shader compiled
// for the table reads by the draw's number (common.glsl, draw_records): a
// draw's material and whatever else is its own, with nothing pushed or
// bound for it. gpu_table_records names the buffer (another one waits for
// what was sent to run: a rare thing). gpu_pass_draw_word: the number of
// the first draw of the pass's next call; a call of many draws
// (gpu_draw_indexed_indirect) gives each its own, counted from it.
// gpu_table_changes: counts up whenever a slot's texture or sampler is
// released, for who keeps slots in records to know to look at them again
#define GPU_TABLE_NONE 0xFFFFFFFFu
bool gpu_table_available(void);
uint32_t gpu_table_take(uint32_t count);
bool gpu_table_put(uint32_t slot, gpu_texture_t *texture, gpu_sampler_t *sampler);
void gpu_table_give_back(uint32_t first, uint32_t count);
bool gpu_table_holds(uint32_t slot, const gpu_texture_t *texture, const gpu_sampler_t *sampler);
uint32_t gpu_table_add(gpu_texture_t *texture, gpu_sampler_t *sampler);
void gpu_table_remove(uint32_t slot);
void gpu_table_records(gpu_buffer_t *buffer);
void gpu_pass_draw_word(gpu_render_pass_t *pass, uint32_t word);
uint64_t gpu_table_changes(void);

// Until everything sent to the GPU has run (before releasing what it may
// still use, or to time something)
void gpu_wait_idle(void);
// The backend's name ("vulkan"), for the logs
const char *gpu_driver_name(void);

// Whether the device can make textures of a format, of a type, for a use
bool gpu_format_supported(SDL_GPUTextureFormat format, SDL_GPUTextureType type, SDL_GPUTextureUsageFlags usage);

// A render target of the scene's samples a pixel (gpu.scene_sample_count;
// gpu_create_texture makes plain ones)
gpu_texture_t *gpu_create_multisampled_texture(SDL_GPUTextureFormat format, uint32_t width, uint32_t height, SDL_GPUTextureUsageFlags usage);

// The plain way, for a renderer that draws a few times a frame (a pass
// over the screen, a debug view): what its shaders read given slot by
// slot, with no group to keep; a pass described with SDL_GPU's own
// structs, which like its constants are the layer's vocabulary until the
// Vulkan backend is the only one. What is bound this way stays bound
// through the pass's pipelines until bound over. A renderer that draws
// hundreds of times a frame keeps groups instead (the objects): under
// Vulkan a group is a set written once, a plain bind a set written at the
// draw.
typedef SDL_GPUBufferBinding gpu_buffer_binding_t;

gpu_render_pass_t *gpu_pass_begin_described(const SDL_GPUColorTargetInfo *colors, uint32_t color_count, const SDL_GPUDepthStencilTargetInfo *depth);
void gpu_pass_viewport_of(gpu_render_pass_t *pass, const SDL_GPUViewport *viewport);
void gpu_pass_scissor_of(gpu_render_pass_t *pass, const SDL_Rect *rectangle);
// The depth bias of what is drawn from here to the pass's end by the
// pipelines that have one, in place of their own (clamp: the most it may
// come to, in the depth's own units; 0: no most)
void gpu_pass_depth_bias(gpu_render_pass_t *pass, float constant, float clamp, float slope);
void gpu_pass_textures(gpu_render_pass_t *pass, gpu_stage_t stage, uint32_t first_slot, const SDL_GPUTextureSamplerBinding *textures, uint32_t count);
void gpu_pass_storage_buffers(gpu_render_pass_t *pass, gpu_stage_t stage, uint32_t first_slot, gpu_buffer_t *const *buffers, uint32_t count);
// (vertex and index buffers from an offset in bytes)
void gpu_pass_vertex_bindings(gpu_render_pass_t *pass, uint32_t first_slot, const gpu_buffer_binding_t *bindings, uint32_t count);
void gpu_pass_index_binding(gpu_render_pass_t *pass, const gpu_buffer_binding_t *binding, SDL_GPUIndexElementSize index_size);
// draw_count draws whose arguments (vertex count, instance count, first
// vertex, first instance: four words each) are in a buffer
void gpu_draw_indirect(gpu_render_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset, uint32_t draw_count);

// A group whose slots are not a row from a first one in some pipeline's
// shaders: where each of its slots sits there, stage by stage, or
// GPU_SLOT_NONE for one those shaders do not read. Kept with the pipeline
// it describes (made once). Only SDL_GPU needs it, which numbers a
// stage's textures in one row and the shaders' numbers grew by hand: the
// material's color at 3, its maps at 5 to 7, the clouds' shadow between
// them at 4. Under Vulkan a group is a set and the map is not looked at
#define GPU_SLOT_NONE (-1)

typedef struct
{
	int8_t texture[GPU_STAGE_COUNT][GPU_GROUP_SLOTS];
	int8_t buffer[GPU_STAGE_COUNT][GPU_GROUP_SLOTS];
	// One past the last slot the map places, a stage: a bind looks no
	// further (kept by the two functions below: write a map through them)
	uint8_t texture_count[GPU_STAGE_COUNT];
	uint8_t buffer_count[GPU_STAGE_COUNT];
} gpu_group_map_t;

// Every slot GPU_SLOT_NONE: the start of a map
void gpu_group_map_clear(gpu_group_map_t *map);
// A group's slot at a slot of the shaders
void gpu_group_map_texture(gpu_group_map_t *map, gpu_stage_t stage, uint32_t slot, uint32_t shader_slot);
void gpu_group_map_buffer(gpu_group_map_t *map, gpu_stage_t stage, uint32_t slot, uint32_t shader_slot);
// As gpu_group_bind, each slot where the map says (the slots it leaves
// out may be empty in the group)
bool gpu_group_bind_mapped(gpu_render_pass_t *pass, const gpu_group_t *group, const gpu_group_map_t *map);

void gpu_pass_pipeline(gpu_render_pass_t *pass, gpu_pipeline_t *pipeline);
// The vertex buffers from a first slot (each from its start), the index
// buffer (from its start)
void gpu_pass_vertex_buffers(gpu_render_pass_t *pass, uint32_t first_slot, gpu_buffer_t *const *buffers, uint32_t count);
void gpu_pass_index_buffer(gpu_render_pass_t *pass, gpu_buffer_t *buffer, SDL_GPUIndexElementSize index_size);
// A renderer's block of numbers for the draws that follow, for a stage:
// the scene's is block 0 (scene.glsl), a renderer's own block 1. Copied at
// once
#define GPU_BLOCK_SCENE 0u
#define GPU_BLOCK_DRAW 1u
void gpu_push_block(gpu_stage_t stage, uint32_t block, const void *data, uint32_t size);
// Vertices straight from their index (no buffers), or from the buffers bound
void gpu_draw(gpu_render_pass_t *pass, uint32_t vertex_count, uint32_t instance_count, uint32_t first_vertex, uint32_t first_instance);
void gpu_draw_indexed(gpu_render_pass_t *pass, uint32_t index_count, uint32_t instance_count, uint32_t first_index, int32_t vertex_offset,
	uint32_t first_instance);
// draw_count draws whose arguments (index count, instance count, first
// index, vertex offset, first instance: five words each) are in a buffer
// from an offset in bytes: written by a compute pass, not read on the CPU
void gpu_draw_indexed_indirect(gpu_render_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset, uint32_t draw_count);
// The same, of as many draws as the word at count_offset of a buffer on
// the card says (made with SDL_GPU_BUFFERUSAGE_INDIRECT; a compute pass
// wrote it), at most most_draws: for draws put together on the card, the
// CPU never knowing how many. The arguments past the count are to draw
// nothing (no instances): where the card or the backend cannot count
// (gpu_draws_counted false), all most_draws are made
bool gpu_draws_counted(void);
// Rays: what a ray from a fragment shader hits (GLSL's rayQueryEXT, the
// scene's structure at set 4, binding 2: common.glsl's scene_rays), where
// the card and the backend have them (gpu_rays_available; the engine's own
// backend with the texture table, on a card with acceleration structures
// and ray query). A bottom structure holds a model's triangles: positions
// three floats at the start of each vertex of a vertex buffer, 32 bit
// indices counted from its first vertex, both made with
// SDL_GPU_BUFFERUSAGE_VERTEX or _INDEX; it is built once, by a command
// recorded where the frame's commands are (not inside a pass), after
// whatever wrote those buffers. A top structure holds instances of bottom
// ones, each placed by three rows of a matrix (its fourth 0 0 0 1) and
// carrying a number a shader gets back at a hit; made once for at most so
// many, then set as often as the scene changes (a command too). The top
// one the shaders read is told once: gpu_table_rays. All NULL or false
// where there are no rays
struct gpu_ray_structure;
typedef struct gpu_ray_structure gpu_ray_structure_t;
typedef struct gpu_ray_instance
{
	float transform[12];           // three rows of four: the model's place in the world
	gpu_ray_structure_t *bottom;
	uint32_t number;               // 24 bits: what a shader reads at a hit (rayQueryGetIntersectionInstanceCustomIndexEXT)
	// Its triangles are there from their front alone, for a ray that
	// asks so (gl_RayFlagsCullBackFacingTrianglesEXT; any other ray meets
	// both sides, as it does every side of the other instances'): the
	// front is the side (v1 - v0) x (v2 - v0) points to
	bool one_sided;
	// The kinds it is of, a bit each: a ray meets it if its own mask has
	// one of them (0: every kind, as 0xFF)
	uint8_t mask;
} gpu_ray_instance_t;
bool gpu_rays_available(void);
// (how many bytes of the card the structures there are take)
uint64_t gpu_ray_bytes(void);
// A bottom structure's parts (at most GPU_RAY_PARTS_MAX): each so many
// triangles from a byte of the index buffer, a shader getting the part's
// place at a hit (rayQueryGetIntersectionGeometryIndexEXT). Solid: a ray
// takes its triangles as hit; not: a ray's shader is asked of each it
// meets and confirms it or goes on, as for a leaf's card by its picture
#define GPU_RAY_PARTS_MAX 16
typedef struct gpu_ray_part
{
	uint32_t index_offset;
	uint32_t triangle_count;
	bool solid;
} gpu_ray_part_t;
gpu_ray_structure_t *gpu_ray_bottom_create(gpu_buffer_t *vertices, uint32_t vertex_offset, uint32_t vertex_stride, uint32_t vertex_count,
	gpu_buffer_t *indices, const gpu_ray_part_t *parts, uint32_t part_count);
// The same from packed positions: four 16 bit signed normalized numbers
// at the start of each vertex (x, y, z of -1..1, the fourth not read),
// where the card builds from such (gpu_rays_packed_available: it says so
// of the format; else NULL). What scales and places them is the caller's,
// in its instances' matrices
bool gpu_rays_packed_available(void);
gpu_ray_structure_t *gpu_ray_bottom_create_packed(gpu_buffer_t *vertices, uint32_t vertex_offset, uint32_t vertex_stride, uint32_t vertex_count,
	gpu_buffer_t *indices, const gpu_ray_part_t *parts, uint32_t part_count);
// Where a vertex or an index buffer is in the card's memory, for a shader
// to read it by (GLSL's buffer_reference; a ray's shader, what a triangle
// it met holds): 0 where there are no rays. Its as long as the buffer
uint64_t gpu_buffer_address(gpu_buffer_t *buffer);
gpu_ray_structure_t *gpu_ray_top_create(uint32_t most_instances);
bool gpu_ray_top_set(gpu_ray_structure_t *top, const gpu_ray_instance_t *instances, uint32_t count);
void gpu_ray_structure_release(gpu_ray_structure_t *structure);
// (a compute shader reads it as set 3, binding 2: after its own three sets)
void gpu_table_rays(gpu_ray_structure_t *top);
// The fragment shader run once for a block of width by height pixels (1,
// 2 or 4 each) for the pass's next draws: their insides are shaded more
// coarsely, their edges and depth stay a pixel's. Until set again or the
// pass ends (every pass begins at 1 by 1). Nothing changes where the card
// or the backend has no such thing (gpu_shading_rate_available false)
bool gpu_shading_rate_available(void);
void gpu_pass_shading_rate(gpu_render_pass_t *pass, uint32_t width, uint32_t height);
void gpu_draw_indexed_indirect_count(gpu_render_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset, gpu_buffer_t *count_buffer,
	uint32_t count_offset, uint32_t most_draws);

// A compute pass, recorded where the frame's or the work's commands are
// (gpu_commands). What it writes, storage textures (a level and a layer
// each) and buffers, is said when it begins, in the shader's order of
// them (READWRITE_SET); what it reads is given after its pipeline, each
// kind from a first slot: textures with their samplers, storage textures
// read as they are, buffers. Its block of numbers is pushed like a
// draw's. No groups: a compute pass has resources of its own and there
// are a few tens of them a frame, not thousands.
// NULL from the begin: nothing to end, nothing recorded
typedef SDL_GPUComputePipeline gpu_compute_pipeline_t;
typedef SDL_GPUComputePass gpu_compute_pass_t;
typedef SDL_GPUTextureSamplerBinding gpu_sampled_texture_t;

typedef struct
{
	gpu_texture_t *texture;
	uint32_t level;
	uint32_t layer;
} gpu_written_texture_t;

#define GPU_COMPUTE_WRITTEN_MOST 8

gpu_compute_pass_t *gpu_compute_begin(const gpu_written_texture_t *written_textures, uint32_t written_texture_count,
	gpu_buffer_t *const *written_buffers, uint32_t written_buffer_count);
// (what it writes described with SDL_GPU's own structs: see the plain way
// above)
gpu_compute_pass_t *gpu_compute_begin_described(const SDL_GPUStorageTextureReadWriteBinding *written_textures, uint32_t written_texture_count,
	const SDL_GPUStorageBufferReadWriteBinding *written_buffers, uint32_t written_buffer_count);
void gpu_compute_pipeline(gpu_compute_pass_t *pass, gpu_compute_pipeline_t *pipeline);
// (its three counts of groups read from a buffer, at an offset in bytes)
void gpu_compute_dispatch_indirect(gpu_compute_pass_t *pass, gpu_buffer_t *arguments, uint32_t offset);
void gpu_compute_textures(gpu_compute_pass_t *pass, uint32_t first_slot, const gpu_sampled_texture_t *textures, uint32_t count);
void gpu_compute_read_textures(gpu_compute_pass_t *pass, uint32_t first_slot, gpu_texture_t *const *textures, uint32_t count);
void gpu_compute_read_buffers(gpu_compute_pass_t *pass, uint32_t first_slot, gpu_buffer_t *const *buffers, uint32_t count);
void gpu_compute_push_block(uint32_t block, const void *data, uint32_t size);
void gpu_compute_dispatch(gpu_compute_pass_t *pass, uint32_t groups_x, uint32_t groups_y, uint32_t groups_z);
void gpu_compute_end(gpu_compute_pass_t *pass);
// Between a true and a false: the compute passes and the buffers' copies
// begun do not wait for the buffers written before them, so the card runs
// them beside what came just before. Only for what neither reads nor writes
// a buffer written since the last pass that did wait. What comes after the
// false waits for all of it
void gpu_side_by_side(bool side_by_side);
void gpu_release_compute_pipeline(gpu_compute_pipeline_t *pipeline);

// Bytes from a buffer into another, a level of a layer of a texture into
// another's (the same format, the sizes in texels of that level), on the
// GPU: recorded where the frame's or the work's commands are, not inside a
// render or a compute pass. false: not recorded
bool gpu_copy_buffer(gpu_buffer_t *source, uint32_t source_offset, gpu_buffer_t *destination, uint32_t destination_offset, uint32_t size);
bool gpu_copy_texture(gpu_texture_t *source, uint32_t source_level, uint32_t source_layer, gpu_texture_t *destination,
	uint32_t destination_level, uint32_t destination_layer, uint32_t width, uint32_t height);

// Reading back from the GPU: a block of memory the CPU can read, into
// which copies of a texture's texels or a buffer's bytes are recorded
// (where the frame's or the work's commands are, not inside a pass), each
// at an offset in bytes. The bytes are there once those commands have run:
// who reads either waits for the fence of the work it submitted
// (gpu_submit_work) or reads some frames after the frame it recorded in
// (the engine's readers count eight). Mapped before that, it holds what
// it held before, or a part of each.
typedef SDL_GPUTransferBuffer gpu_readback_t;
typedef SDL_GPUFence gpu_fence_t;

gpu_readback_t *gpu_readback_create(uint32_t size);
void gpu_readback_release(gpu_readback_t *readback);
// (a texture's: a rectangle of a level of a layer, rows from the top, in
// the texture's own format)
bool gpu_readback_texture(gpu_readback_t *readback, uint32_t offset, gpu_texture_t *texture, uint32_t level, uint32_t layer, uint32_t x,
	uint32_t y, uint32_t width, uint32_t height);
bool gpu_readback_buffer(gpu_readback_t *readback, uint32_t offset, gpu_buffer_t *buffer, uint32_t buffer_offset, uint32_t size);
// Its bytes, until the unmap (NULL: could not be mapped; nothing to unmap)
const void *gpu_readback_map(gpu_readback_t *readback);
void gpu_readback_unmap(gpu_readback_t *readback);

// The plain way (see the passes'): several copies and readbacks in a row,
// described with SDL_GPU's structs (a rectangle of a texture at an offset
// in it, a part of a buffer)
typedef SDL_GPUCopyPass gpu_copy_pass_t;

gpu_copy_pass_t *gpu_copy_begin(void);
void gpu_copy_texture_at(gpu_copy_pass_t *copy, const SDL_GPUTextureLocation *source, const SDL_GPUTextureLocation *destination, uint32_t width,
	uint32_t height);
void gpu_copy_buffer_at(gpu_copy_pass_t *copy, const SDL_GPUBufferLocation *source, const SDL_GPUBufferLocation *destination, uint32_t size);
void gpu_copy_read_texture(gpu_copy_pass_t *copy, const SDL_GPUTextureRegion *source, const SDL_GPUTextureTransferInfo *destination);
void gpu_copy_read_buffer(gpu_copy_pass_t *copy, const SDL_GPUBufferRegion *source, const SDL_GPUTransferBufferLocation *destination);
void gpu_copy_end(gpu_copy_pass_t *copy);

// Work aside: passes recorded into commands of their own and sent to the
// card apart from the frames, to be run when it has room and asked about
// later: what has no place in a particular frame (the clouds' dome, a
// window of the sky's light). Where the card has a queue that computes and
// does not draw, on that one, beside the frames' (gpu_aside_separate);
// else on the frames' queue, before the frame being recorded.
//   gpu_aside_begin();  ... compute passes, copies ...
//   fence = gpu_aside_submit();   later: gpu_fence_done(fence), gpu_fence_release(fence)
// The rules, the caller's to keep:
// - what it writes is nobody else's until its fence is done (a texture of
//   two: one written aside, one read by the frames, changed over then);
// - what it reads was written by commands already submitted, not by the
//   frame being recorded, and is not written again until it is done
//   (uploads asked for meanwhile go with the frames, after it);
// - the textures it reads or writes are made between
//   gpu_aside_textures(true) and (false): shared between the two queues
//   (buffers always are);
// - compute passes and copies alone: no drawing, no window, no timings
//   (gpu_timer's marks are the frame's).
// Not inside a pass, and one at a time; submitted before the frame it was
// begun in ends
bool gpu_aside_separate(void);
void gpu_aside_textures(bool shared);
bool gpu_aside_begin(void);
gpu_fence_t *gpu_aside_submit(void);

// The fence gpu_submit_work gave: whether that work has run, waiting until
// it has, letting the fence go (always, once)
bool gpu_fence_done(gpu_fence_t *fence);
void gpu_fence_wait(gpu_fence_t *fence);
void gpu_fence_release(gpu_fence_t *fence);

void gpu_release_shader(gpu_shader_t *shader);
void gpu_release_pipeline(gpu_pipeline_t *pipeline);

// OpenGL style clip space (depth -1..1, what math3d makes) to SDL_GPU's
// (depth 0..1): for matrices that place vertices on the screen or in a
// shadow map. Matrices only used to look things up keep OpenGL's
void gpu_clip_matrix(const float gl[16], float out[16]);

#endif
