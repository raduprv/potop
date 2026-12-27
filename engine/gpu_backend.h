// The seam between the GPU layer (gpu.c) and what does the work: the
// engine's own Vulkan backend (gpu_vulkan.c). The functions grew out of
// SDL_GPU's, one for each the layer used, with its arguments and its
// meaning (SDL_gpu.h has the words; a function's name is SDL's without the
// SDL_ and the GPU, in the engine's case): the vocabulary is still
// SDL_GPU's structs and constants, but nothing of SDL's GPU library runs.
// Its handle types (SDL_GPUTexture, ...), which SDL's header only names,
// are the backend's own structs.

#ifndef GPU_BACKEND_H
#define GPU_BACKEND_H

#include <SDL3/SDL.h>

SDL_GPUCommandBuffer *backend_acquire_command_buffer(SDL_GPUDevice *device);
// The work aside (gpu.h, gpu_aside_begin): a command buffer for its queue,
// submitted as any other; whether that queue is one of its own, run beside
// the frames'; and the textures made from here on shared between the two
// (or not: the frames' alone, as they are otherwise)
SDL_GPUCommandBuffer *backend_acquire_aside_command_buffer(SDL_GPUDevice *device);
bool backend_aside_separate(SDL_GPUDevice *device);
void backend_share_new_textures(SDL_GPUDevice *device, bool shared);
SDL_GPUComputePass *backend_begin_compute_pass(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUStorageTextureReadWriteBinding *storage_texture_bindings, Uint32 num_storage_texture_bindings, const SDL_GPUStorageBufferReadWriteBinding *storage_buffer_bindings, Uint32 num_storage_buffer_bindings);
SDL_GPUCopyPass *backend_begin_copy_pass(SDL_GPUCommandBuffer *command_buffer);
SDL_GPURenderPass *backend_begin_render_pass(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUColorTargetInfo *color_target_infos, Uint32 num_color_targets, const SDL_GPUDepthStencilTargetInfo *depth_stencil_target_info);
void backend_bind_compute_pipeline(SDL_GPUComputePass *compute_pass, SDL_GPUComputePipeline *compute_pipeline);
void backend_bind_compute_samplers(SDL_GPUComputePass *compute_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings, Uint32 num_bindings);
void backend_bind_compute_storage_buffers(SDL_GPUComputePass *compute_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings);
void backend_bind_compute_storage_textures(SDL_GPUComputePass *compute_pass, Uint32 first_slot, SDL_GPUTexture *const *storage_textures, Uint32 num_bindings);
void backend_bind_fragment_samplers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings, Uint32 num_bindings);
void backend_bind_fragment_storage_buffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings);
void backend_bind_graphics_pipeline(SDL_GPURenderPass *render_pass, SDL_GPUGraphicsPipeline *graphics_pipeline);
void backend_bind_index_buffer(SDL_GPURenderPass *render_pass, const SDL_GPUBufferBinding *binding, SDL_GPUIndexElementSize index_element_size);
void backend_bind_vertex_buffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUBufferBinding *bindings, Uint32 num_bindings);
void backend_bind_vertex_samplers(SDL_GPURenderPass *render_pass, Uint32 first_slot, const SDL_GPUTextureSamplerBinding *texture_sampler_bindings, Uint32 num_bindings);
void backend_bind_vertex_storage_buffers(SDL_GPURenderPass *render_pass, Uint32 first_slot, SDL_GPUBuffer *const *storage_buffers, Uint32 num_bindings);
void backend_blit_texture(SDL_GPUCommandBuffer *command_buffer, const SDL_GPUBlitInfo *info);
Uint32 backend_calculate_texture_format_size(SDL_GPUTextureFormat format, Uint32 width, Uint32 height, Uint32 depth_or_layer_count);
bool backend_claim_window_for_device(SDL_GPUDevice *device, SDL_Window *window);
void backend_copy_buffer_to_buffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUBufferLocation *source, const SDL_GPUBufferLocation *destination, Uint32 size, bool cycle);
void backend_copy_texture_to_texture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureLocation *source, const SDL_GPUTextureLocation *destination, Uint32 w, Uint32 h, Uint32 d, bool cycle);
SDL_GPUBuffer *backend_create_buffer(SDL_GPUDevice *device, const SDL_GPUBufferCreateInfo *createinfo);
SDL_GPUComputePipeline *backend_create_compute_pipeline(SDL_GPUDevice *device, const SDL_GPUComputePipelineCreateInfo *createinfo);
SDL_GPUDevice *backend_create_device(bool debug_mode);
SDL_GPUGraphicsPipeline *backend_create_graphics_pipeline(SDL_GPUDevice *device, const SDL_GPUGraphicsPipelineCreateInfo *createinfo);
SDL_GPUSampler *backend_create_sampler(SDL_GPUDevice *device, const SDL_GPUSamplerCreateInfo *createinfo);
SDL_GPUShader *backend_create_shader(SDL_GPUDevice *device, const SDL_GPUShaderCreateInfo *createinfo);
SDL_GPUTexture *backend_create_texture(SDL_GPUDevice *device, const SDL_GPUTextureCreateInfo *createinfo);
SDL_GPUTransferBuffer *backend_create_transfer_buffer(SDL_GPUDevice *device, const SDL_GPUTransferBufferCreateInfo *createinfo);
void backend_destroy_device(SDL_GPUDevice *device);
void backend_dispatch_compute(SDL_GPUComputePass *compute_pass, Uint32 groupcount_x, Uint32 groupcount_y, Uint32 groupcount_z);
void backend_dispatch_compute_indirect(SDL_GPUComputePass *compute_pass, SDL_GPUBuffer *buffer, Uint32 offset);
void backend_download_from_buffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUBufferRegion *source, const SDL_GPUTransferBufferLocation *destination);
void backend_download_from_texture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureRegion *source, const SDL_GPUTextureTransferInfo *destination);
void backend_draw_indexed_primitives(SDL_GPURenderPass *render_pass, Uint32 num_indices, Uint32 num_instances, Uint32 first_index, Sint32 vertex_offset, Uint32 first_instance);
void backend_draw_indexed_primitives_indirect(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 draw_count);
void backend_draw_primitives(SDL_GPURenderPass *render_pass, Uint32 num_vertices, Uint32 num_instances, Uint32 first_vertex, Uint32 first_instance);
void backend_draw_primitives_indirect(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, Uint32 draw_count);
void backend_end_compute_pass(SDL_GPUComputePass *compute_pass);
void backend_side_by_side(SDL_GPUCommandBuffer *command_buffer, bool side_by_side);
void backend_end_copy_pass(SDL_GPUCopyPass *copy_pass);
void backend_end_render_pass(SDL_GPURenderPass *render_pass);
bool backend_texture_supports_format(SDL_GPUDevice *device, SDL_GPUTextureFormat format, SDL_GPUTextureType type, SDL_GPUTextureUsageFlags usage);
bool backend_texture_supports_sample_count(SDL_GPUDevice *device, SDL_GPUTextureFormat format, SDL_GPUSampleCount sample_count);
void backend_generate_mipmaps_for_texture(SDL_GPUCommandBuffer *command_buffer, SDL_GPUTexture *texture);
const char *backend_get_device_driver(SDL_GPUDevice *device);
SDL_GPUTextureFormat backend_get_swapchain_texture_format(SDL_GPUDevice *device, SDL_Window *window);
void *backend_map_transfer_buffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer, bool cycle);
void backend_push_compute_uniform_data(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length);
void backend_push_fragment_uniform_data(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length);
void backend_push_vertex_uniform_data(SDL_GPUCommandBuffer *command_buffer, Uint32 slot_index, const void *data, Uint32 length);
bool backend_query_fence(SDL_GPUDevice *device, SDL_GPUFence *fence);
void backend_release_buffer(SDL_GPUDevice *device, SDL_GPUBuffer *buffer);
void backend_release_compute_pipeline(SDL_GPUDevice *device, SDL_GPUComputePipeline *compute_pipeline);
void backend_release_fence(SDL_GPUDevice *device, SDL_GPUFence *fence);
void backend_release_graphics_pipeline(SDL_GPUDevice *device, SDL_GPUGraphicsPipeline *graphics_pipeline);
void backend_release_sampler(SDL_GPUDevice *device, SDL_GPUSampler *sampler);
void backend_release_shader(SDL_GPUDevice *device, SDL_GPUShader *shader);
void backend_release_texture(SDL_GPUDevice *device, SDL_GPUTexture *texture);
void backend_release_transfer_buffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer);
void backend_release_window_from_device(SDL_GPUDevice *device, SDL_Window *window);
bool backend_set_allowed_frames_in_flight(SDL_GPUDevice *device, Uint32 allowed_frames_in_flight);
void backend_set_scissor(SDL_GPURenderPass *render_pass, const SDL_Rect *scissor);
// Not SDL_GPU's: the depth bias of the pass's pipelines that have one, from
// here to its end (gpu.h, gpu_pass_depth_bias)
void backend_set_depth_bias(SDL_GPURenderPass *render_pass, float constant, float clamp, float slope);
bool backend_set_swapchain_parameters(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUSwapchainComposition swapchain_composition, SDL_GPUPresentMode present_mode);
void backend_set_viewport(SDL_GPURenderPass *render_pass, const SDL_GPUViewport *viewport);
bool backend_submit_command_buffer(SDL_GPUCommandBuffer *command_buffer);
SDL_GPUFence *backend_submit_command_buffer_and_acquire_fence(SDL_GPUCommandBuffer *command_buffer);
void backend_unmap_transfer_buffer(SDL_GPUDevice *device, SDL_GPUTransferBuffer *transfer_buffer);
void backend_upload_to_buffer(SDL_GPUCopyPass *copy_pass, const SDL_GPUTransferBufferLocation *source, const SDL_GPUBufferRegion *destination, bool cycle);
void backend_upload_to_texture(SDL_GPUCopyPass *copy_pass, const SDL_GPUTextureTransferInfo *source, const SDL_GPUTextureRegion *destination, bool cycle);
bool backend_wait_and_acquire_swapchain_texture(SDL_GPUCommandBuffer *command_buffer, SDL_Window *window, SDL_GPUTexture **swapchain_texture, Uint32 *swapchain_texture_width, Uint32 *swapchain_texture_height);
bool backend_wait_for_fences(SDL_GPUDevice *device, bool wait_all, SDL_GPUFence *const *fences, Uint32 num_fences);
bool backend_wait_for_idle(SDL_GPUDevice *device);
bool backend_window_supports_present_mode(SDL_GPUDevice *device, SDL_Window *window, SDL_GPUPresentMode present_mode);

// Not SDL_GPU's (it has none): moments marked in the commands recorded,
// read back some frames later as times on the card's own clock. A set of
// slots a frame. backend_timestamps_begin_frame begins the frame's set in
// the frame's command buffer and gives the oldest set's times in
// nanoseconds (0: a slot not marked that frame, or not there yet); false:
// the backend or the card has no such clock. backend_write_timestamp
// marks a slot, once a frame
bool backend_timestamps_begin_frame(SDL_GPUCommandBuffer *command_buffer, Uint64 *nanoseconds, Uint32 slot_count);
// Not SDL_GPU's either: whether anything of some draws reached the
// picture (gpu.h's gpu_occlusion_*). backend_occlusion_begin_frame begins
// the frame's set in the frame's command buffer, outside any pass, and
// gives an older set's answers; false: none here
bool backend_occlusion_begin_frame(SDL_GPUCommandBuffer *command_buffer, bool *known, Uint32 *pixels, Uint32 slot_count);
void backend_occlusion_begin(SDL_GPUCommandBuffer *command_buffer, Uint32 slot);
void backend_occlusion_end(SDL_GPUCommandBuffer *command_buffer, Uint32 slot);
// Not SDL_GPU's either: what the card did for some draws, counted (gpu.h's
// gpu_statistics_*): as the occlusion's, a slot's counts statistic_count
// in a row in counts
bool backend_statistics_begin_frame(SDL_GPUCommandBuffer *command_buffer, bool *known, Uint64 *counts, Uint32 slot_count, Uint32 statistic_count);
void backend_statistics_begin(SDL_GPUCommandBuffer *command_buffer, Uint32 slot);
void backend_statistics_end(SDL_GPUCommandBuffer *command_buffer, Uint32 slot);
// Not SDL_GPU's either: the texture table, one set of every texture put in
// it, bound with every graphics pipeline (set 4), a shader reading the one
// whose slot it is given. backend_table_take gives the first of so many slots side by
// side (UINT32_MAX: no such room), backend_table_write
// puts a texture in one taken; a slot given back is given out again only
// once the commands that may read it have run. backend_table_slots: how
// many there are. backend_push_draw_word: a number the next
// draws' shaders read (common.glsl, draw_word), with nothing else changed
Uint32 backend_table_slots(SDL_GPUDevice *device);
Uint32 backend_table_take(SDL_GPUDevice *device, Uint32 count);
bool backend_table_write(SDL_GPUDevice *device, Uint32 slot, SDL_GPUTexture *texture, SDL_GPUSampler *sampler);
void backend_table_give_back(SDL_GPUDevice *device, Uint32 first, Uint32 count);
void backend_push_draw_word(SDL_GPURenderPass *render_pass, Uint32 word);
// A call of as many draws as a word of a buffer on the card says (at most
// most_draws; the arguments past the count are to draw nothing: where the
// card cannot count, all most_draws are made). backend_draws_counted:
// whether there is such a call at all
bool backend_draws_counted(SDL_GPUDevice *device);
// Rays (gpu.h's gpu_rays_available and what follows it there, where the
// structures and the instance are told).
// The buildings are recorded into the command buffer given
struct gpu_ray_structure;
struct gpu_ray_instance;
bool backend_rays_available(SDL_GPUDevice *device);
// (whether a bottom structure is built from positions of four 16 bit
// signed normalized numbers: packed_positions below)
bool backend_rays_packed_available(SDL_GPUDevice *device);
Uint64 backend_ray_bytes(SDL_GPUDevice *device);
// The card's memory now, in bytes
typedef struct
{
	Uint64 card_size;
	bool driver_told;              // the two after it (VK_EXT_memory_budget)
	Uint64 driver_used;            // this process's, all that the driver counts
	Uint64 driver_budget;          // what the process may have in all before the driver starts moving things out
	Uint64 taken;                  // the backend's blocks on the card
	Uint64 used;                   // of those, what resources sit in
	int blocks;
	Uint64 host_taken;             // the blocks in the computer's memory
} backend_memory_t;
void backend_memory(SDL_GPUDevice *device, backend_memory_t *memory);
struct gpu_ray_part;
struct gpu_ray_structure *backend_ray_bottom_create(SDL_GPUCommandBuffer *command_buffer, SDL_GPUBuffer *vertices, Uint32 vertex_offset,
	Uint32 vertex_stride, Uint32 vertex_count, SDL_GPUBuffer *indices, const struct gpu_ray_part *parts, Uint32 part_count,
	bool packed_positions);
Uint64 backend_buffer_address(SDL_GPUDevice *device, SDL_GPUBuffer *buffer);
struct gpu_ray_structure *backend_ray_top_create(SDL_GPUDevice *device, Uint32 most_instances);
bool backend_ray_top_set(SDL_GPUCommandBuffer *command_buffer, struct gpu_ray_structure *top, const struct gpu_ray_instance *instances, Uint32 count);
void backend_ray_structure_release(SDL_GPUDevice *device, struct gpu_ray_structure *structure);
void backend_table_rays(SDL_GPUDevice *device, struct gpu_ray_structure *top);
// The fragment shader run once for a block of width by height pixels (1,
// 2 or 4 each; depth and coverage stay a pixel's) for the pass's next
// draws, until set again or the pass ends: every pass begins at 1 by 1.
// Where the card has it (backend_shading_rate_available; the engine's own
// backend alone), else nothing changes
bool backend_shading_rate_available(SDL_GPUDevice *device);
void backend_set_shading_rate(SDL_GPURenderPass *render_pass, Uint32 width, Uint32 height);
void backend_draw_indexed_primitives_indirect_count(SDL_GPURenderPass *render_pass, SDL_GPUBuffer *buffer, Uint32 offset, SDL_GPUBuffer *count_buffer,
	Uint32 count_offset, Uint32 most_draws);
// The draws' records: a buffer every vertex and fragment shader can read
// beside the table (common.glsl, draw_records), by the draw's number
void backend_table_records(SDL_GPUDevice *device, SDL_GPUBuffer *buffer);
void backend_write_timestamp(SDL_GPUCommandBuffer *command_buffer, Uint32 slot);

#endif
