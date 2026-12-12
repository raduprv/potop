// The sky's occlusion. See sky_occlusion.h.

#include "sky_occlusion.h"

#include <SDL3/SDL.h>

#include "math3d.h"
#include "profile.h"

// Each direction's depth map is at most this big (texels per side)
static const int LARGEST_VIEW = 8192;

const float sky_occlusion_layer_heights[SKY_OCCLUSION_LAYERS] = { 2.0f, 6.0f, 15.0f, 35.0f };
const float SKY_OCCLUSION_BOUNCE_FARTHEST = 400.0f;

typedef struct
{
	float light_view_projection[16];
	float direction[4];
	int32_t map_size;
	float cell_size;
	float lift;
	int32_t bounce_size;
	float depth_range;
	float padding[3];
} bounce_uniforms_t;

typedef struct
{
	int32_t bounce_size;
	float farthest;
	float padding[2];
} bounce_finish_uniforms_t;

typedef struct
{
	float light_view_projection[16];
	float direction[4];
	float layer_heights[4];
	int32_t map_size;
	float cell_size;
	float lift;
	int32_t layer_size;
} layers_uniforms_t;

typedef struct
{
	float light_view_projection[16];
	float direction[4];
	int32_t map_size;
	float cell_size;
	float lift;
	int32_t ground_size;
} accumulate_uniforms_t;

// (SDL_GPU's Vulkan binds 4 KB of a uniform block at most: what is
// longer reads nothing, or garbage)
typedef struct
{
	int32_t width;
	int32_t height;
	int32_t padding[2];
} finish_uniforms_t;

static void release_texture(SDL_GPUTexture **texture)
{
	if (*texture != NULL && gpu.device != NULL)
	{
		gpu_release_texture(*texture);
	}
	*texture = NULL;
}

bool sky_occlusion_create(sky_occlusion_t *occlusion)
{
	gpu_compute_layout_t accumulate_layout = { 2, 0, 0, 1, 256, 0, 2 };
	gpu_compute_layout_t finish_layout = { 0, 0, 0, 1, 256, 0, 3 };
	gpu_compute_layout_t layers_layout = { 2, 0, 0, 1, 256, 0, 2 };
	gpu_compute_layout_t bounce_layout = { 2, 0, 0, 1, 256, 0, 1 };
	gpu_compute_layout_t bounce_finish_layout = { 0, 0, 0, 1, 256, 0, 2 };

	SDL_zerop(occlusion);
	if (gpu.device == NULL)
	{
		occlusion->failed = true;
		return false;
	}
	if (!SDL_GPUTextureSupportsFormat(gpu.device, SDL_GPU_TEXTUREFORMAT_R8_UNORM, SDL_GPU_TEXTURETYPE_2D,
		SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE))
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Sky occlusion: the GPU cannot write R8 textures from compute shaders; none");
		occlusion->failed = true;
		return false;
	}
	occlusion->accumulate_pipeline = gpu_load_compute("sky_occlusion_accumulate.comp", &accumulate_layout);
	occlusion->finish_pipeline = gpu_load_compute("sky_occlusion_finish.comp", &finish_layout);
	occlusion->finish_layers_pipeline = gpu_load_compute("sky_occlusion_finish_layers.comp", &finish_layout);
	occlusion->layers_pipeline = gpu_load_compute("sky_occlusion_layers.comp", &layers_layout);
	occlusion->bounce_pipeline = gpu_load_compute("sky_occlusion_bounce.comp", &bounce_layout);
	occlusion->bounce_finish_pipeline = gpu_load_compute("sky_occlusion_bounce_finish.comp", &bounce_finish_layout);
	occlusion->failed = occlusion->accumulate_pipeline == NULL || occlusion->finish_pipeline == NULL || occlusion->finish_layers_pipeline == NULL
		|| occlusion->layers_pipeline == NULL
		|| occlusion->bounce_pipeline == NULL || occlusion->bounce_finish_pipeline == NULL;
	return !occlusion->failed;
}

static void stop_working(sky_occlusion_t *occlusion)
{
	release_texture(&occlusion->sum_texture);
	release_texture(&occlusion->weight_texture);
	release_texture(&occlusion->next_texture);
	release_texture(&occlusion->layer_sum_texture);
	release_texture(&occlusion->layer_weight_texture);
	release_texture(&occlusion->next_layers_texture);
	release_texture(&occlusion->bounce_sums_texture);
	release_texture(&occlusion->next_bounce_texture);
	shadow_map_destroy(&occlusion->view);
	occlusion->working = false;
	// (a part being worked out again is of what was there)
	sky_occlusion_refresh_stop(occlusion);
}

void sky_occlusion_destroy(sky_occlusion_t *occlusion)
{
	stop_working(occlusion);
	sky_occlusion_refresh_destroy(occlusion);
	SDL_free(occlusion->cells_cpu);
	SDL_free(occlusion->cell_sums);
	SDL_free(occlusion->ground_cpu);
	SDL_free(occlusion->light_blocks);
	SDL_free(occlusion->light_mips);
	occlusion->cells_cpu = NULL;
	occlusion->cell_sums = NULL;
	occlusion->ground_cpu = NULL;
	occlusion->light_blocks = NULL;
	occlusion->light_mips = NULL;
	occlusion->ground_levels = 1;
	release_texture(&occlusion->texture);
	release_texture(&occlusion->layers_texture);
	release_texture(&occlusion->bounce_texture);
	if (gpu.device != NULL)
	{
		if (occlusion->layers_pipeline != NULL)
		{
			SDL_ReleaseGPUComputePipeline(gpu.device, occlusion->layers_pipeline);
		}
		if (occlusion->bounce_pipeline != NULL)
		{
			SDL_ReleaseGPUComputePipeline(gpu.device, occlusion->bounce_pipeline);
		}
		if (occlusion->bounce_finish_pipeline != NULL)
		{
			SDL_ReleaseGPUComputePipeline(gpu.device, occlusion->bounce_finish_pipeline);
		}
		if (occlusion->accumulate_pipeline != NULL)
		{
			SDL_ReleaseGPUComputePipeline(gpu.device, occlusion->accumulate_pipeline);
		}
		if (occlusion->finish_pipeline != NULL)
		{
			SDL_ReleaseGPUComputePipeline(gpu.device, occlusion->finish_pipeline);
		}
		if (occlusion->finish_layers_pipeline != NULL)
		{
			SDL_ReleaseGPUComputePipeline(gpu.device, occlusion->finish_layers_pipeline);
		}
	}
	SDL_zerop(occlusion);
}

void sky_occlusion_forget(sky_occlusion_t *occlusion, bool request)
{
	stop_working(occlusion);
	SDL_free(occlusion->cells_cpu);
	SDL_free(occlusion->cell_sums);
	SDL_free(occlusion->ground_cpu);
	SDL_free(occlusion->light_blocks);
	SDL_free(occlusion->light_mips);
	occlusion->cells_cpu = NULL;
	occlusion->cell_sums = NULL;
	occlusion->ground_cpu = NULL;
	occlusion->light_blocks = NULL;
	occlusion->light_mips = NULL;
	occlusion->ground_levels = 1;
	occlusion->ground_size = 0;
	occlusion->cpu_pending = false;
	release_texture(&occlusion->texture);
	release_texture(&occlusion->layers_texture);
	release_texture(&occlusion->bounce_texture);
	occlusion->ready = false;
	occlusion->map_size = 0;
	occlusion->layer_size = 0;
	occlusion->bounce_size = 0;
	occlusion->given_up = false;
	occlusion->requested = request && !occlusion->failed;
}

// Spread evenly over the sky (equal solid angles), from the zenith down to
// lowest degrees above the horizon: heights evenly between, turned by the
// golden angle one after the other
int sky_occlusion_make_directions(float directions[SKY_OCCLUSION_MOST_DIRECTIONS][4], int count, float lowest_degrees)
{
	float lowest_sine = SDL_sinf(SDL_clamp(lowest_degrees, 0.0f, 80.0f) * SDL_PI_F / 180.0f);
	const float golden_angle = 2.39996323f;

	count = SDL_clamp(count, 4, SKY_OCCLUSION_MOST_DIRECTIONS);
	for (int k = 0; k < count; k++)
	{
		float up = 1.0f - (1.0f - lowest_sine) * ((float)k + 0.5f) / (float)count;
		float across = SDL_sqrtf(SDL_max(1.0f - up * up, 0.0f));
		float angle = golden_angle * (float)k;

		directions[k][0] = across * SDL_cosf(angle);
		directions[k][1] = up;
		directions[k][2] = across * SDL_sinf(angle);
		directions[k][3] = 0.0f;
	}
	return count;
}

// The depth maps' side in texels: the map across at the texel asked, as
// far as the largest goes
static int view_size_for(const terrain_t *terrain, const render_settings_t *settings)
{
	float extent = (float)terrain->size * terrain->cell_size_meters;

	return clamp_int((int)SDL_ceilf(extent / SDL_max(settings->sky_occlusion_texel_meters, 0.05f)), 256, LARGEST_VIEW);
}

static SDL_GPUTexture *create_layers_texture(int layer_size);

static bool start_working(sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings)
{
	float extent = (float)terrain->size * terrain->cell_size_meters;
	int view_size = view_size_for(terrain, settings);
	// (the ground's texels: map_file_sky_ground_size)
	uint32_t ground_size = (uint32_t)map_file_sky_ground_size(terrain->size);

	stop_working(occlusion);
	occlusion->sum_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, ground_size, ground_size, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE);
	occlusion->weight_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, ground_size, ground_size, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE);
	occlusion->next_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8_UNORM, ground_size, ground_size, 1, 1,
		SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE);
	{
		uint32_t layer_size = (uint32_t)map_file_sky_layer_size(terrain->size, terrain->cell_size_meters);
		uint32_t rows = layer_size * SKY_OCCLUSION_LAYERS;

		occlusion->layer_sum_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, layer_size, rows, 1, 1,
			SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE);
		occlusion->layer_weight_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, layer_size, rows, 1, 1,
			SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE);
		occlusion->next_layers_texture = create_layers_texture((int)layer_size);
	}
	{
		uint32_t bounce_size = (uint32_t)map_file_sky_bounce_size(terrain->size, terrain->cell_size_meters);

		occlusion->bounce_sums_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, bounce_size, bounce_size * 5u,
			1, 1, SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE);
		occlusion->next_bounce_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, bounce_size, bounce_size,
			1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE);
	}
	if (occlusion->sum_texture == NULL || occlusion->weight_texture == NULL || occlusion->next_texture == NULL
		|| occlusion->layer_sum_texture == NULL || occlusion->layer_weight_texture == NULL || occlusion->next_layers_texture == NULL
		|| occlusion->bounce_sums_texture == NULL || occlusion->next_bounce_texture == NULL
		|| !shadow_map_create(&occlusion->view, view_size)
		|| occlusion->view.size <= 0)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Sky occlusion: no room on the GPU for working it out");
		stop_working(occlusion);
		return false;
	}
	occlusion->direction_count = sky_occlusion_make_directions(occlusion->directions, settings->sky_occlusion_directions,
		settings->sky_occlusion_lowest_degrees);
	occlusion->directions_done = 0;
	occlusion->working = true;
	occlusion->start_counter = SDL_GetPerformanceCounter();
	occlusion->steps_since_progress = 0;
	SDL_Log("Sky occlusion: working it out for a %dx%d map, %d directions, depth maps of %d texels (%.2f m each)", terrain->size,
		terrain->size, occlusion->direction_count, view_size, (double)(extent / (float)view_size));
	return true;
}

// One direction: its depth map, then every cell's share
static void do_direction(sky_occlusion_t *occlusion, const terrain_t *terrain, objects_t *objects, int prepared_pass,
	SDL_GPUTexture *height_texture, SDL_GPUBuffer *chunk_vertex_buffer, SDL_GPUBuffer *chunk_index_buffer, int chunk_index_count)
{
	const float *direction = occlusion->directions[occlusion->directions_done];
	vec3_t towards = vec3_make(direction[0], direction[1], direction[2]);
	SDL_GPURenderPass *pass;
	SDL_GPUCommandBuffer *command_buffer;
	SDL_GPUComputePass *compute;
	SDL_GPUStorageTextureReadWriteBinding targets[2];
	SDL_GPUTextureSamplerBinding samplers[2];
	accumulate_uniforms_t uniforms;
	float extent = (float)terrain->size * terrain->cell_size_meters;

	shadow_map_update_projection(&occlusion->view, terrain, towards);
	// (every object of the far shadow map, whatever the direction: set up
	// once a frame, drawn into each)
	objects->prepared_pass = prepared_pass;
	pass = shadow_map_begin(&occlusion->view);
	if (pass == NULL)
	{
		return;
	}
	shadow_map_render_terrain(&occlusion->view, pass, terrain, chunk_vertex_buffer, chunk_index_buffer, chunk_index_count, 0, height_texture, false);
	objects_render_shadow(objects, pass);
	shadow_map_end(&occlusion->view, pass);

	command_buffer = gpu_commands();
	SDL_zero(targets);
	targets[0].texture = occlusion->sum_texture;
	targets[1].texture = occlusion->weight_texture;
	compute = SDL_BeginGPUComputePass(command_buffer, targets, 2, NULL, 0);
	if (compute == NULL)
	{
		return;
	}
	samplers[0].texture = height_texture;
	samplers[0].sampler = gpu.nearest_clamp;
	samplers[1].texture = occlusion->view.depth_texture;
	samplers[1].sampler = gpu.nearest_clamp;
	SDL_zero(uniforms);
	SDL_memcpy(uniforms.light_view_projection, occlusion->view.light_view_projection.m, sizeof(uniforms.light_view_projection));
	SDL_memcpy(uniforms.direction, direction, sizeof(float) * 3);
	uniforms.direction[3] = occlusion->directions_done == 0 ? 1.0f : 0.0f;
	uniforms.map_size = terrain->size;
	uniforms.cell_size = terrain->cell_size_meters;
	// (off the ground by a texel and a half of the depth map: no acne)
	uniforms.lift = 1.5f * extent / (float)occlusion->view.size + 0.05f;
	uniforms.ground_size = map_file_sky_ground_size(terrain->size);
	SDL_BindGPUComputePipeline(compute, occlusion->accumulate_pipeline);
	SDL_BindGPUComputeSamplers(compute, 0, samplers, 2);
	SDL_PushGPUComputeUniformData(command_buffer, 0, &uniforms, sizeof(uniforms));
	SDL_DispatchGPUCompute(compute, (uint32_t)((uniforms.ground_size + 255) / 256), (uint32_t)uniforms.ground_size, 1);
	SDL_EndGPUComputePass(compute);

	// The layers in the air, from the same depth map
	{
		int layer_size = map_file_sky_layer_size(terrain->size, terrain->cell_size_meters);
		layers_uniforms_t layers;

		targets[0].texture = occlusion->layer_sum_texture;
		targets[1].texture = occlusion->layer_weight_texture;
		compute = SDL_BeginGPUComputePass(command_buffer, targets, 2, NULL, 0);
		if (compute != NULL)
		{
			SDL_zero(layers);
			SDL_memcpy(layers.light_view_projection, uniforms.light_view_projection, sizeof(layers.light_view_projection));
			SDL_memcpy(layers.direction, uniforms.direction, sizeof(layers.direction));
			SDL_memcpy(layers.layer_heights, sky_occlusion_layer_heights, sizeof(layers.layer_heights));
			layers.map_size = terrain->size;
			layers.cell_size = terrain->cell_size_meters;
			layers.lift = uniforms.lift;
			layers.layer_size = layer_size;
			SDL_BindGPUComputePipeline(compute, occlusion->layers_pipeline);
			SDL_BindGPUComputeSamplers(compute, 0, samplers, 2);
			SDL_PushGPUComputeUniformData(command_buffer, 0, &layers, sizeof(layers));
			SDL_DispatchGPUCompute(compute, (uint32_t)((layer_size + 255) / 256), (uint32_t)(layer_size * SKY_OCCLUSION_LAYERS), 1);
			SDL_EndGPUComputePass(compute);
		}
	}
	// What blocks the sky, which way and how far (the light it sends back)
	{
		int bounce_size = map_file_sky_bounce_size(terrain->size, terrain->cell_size_meters);
		bounce_uniforms_t bounce;

		SDL_zero(targets);
		targets[0].texture = occlusion->bounce_sums_texture;
		compute = SDL_BeginGPUComputePass(command_buffer, targets, 1, NULL, 0);
		if (compute != NULL)
		{
			SDL_zero(bounce);
			SDL_memcpy(bounce.light_view_projection, uniforms.light_view_projection, sizeof(bounce.light_view_projection));
			SDL_memcpy(bounce.direction, uniforms.direction, sizeof(bounce.direction));
			bounce.map_size = terrain->size;
			bounce.cell_size = terrain->cell_size_meters;
			bounce.lift = uniforms.lift;
			bounce.bounce_size = bounce_size;
			bounce.depth_range = occlusion->view.depth_far - occlusion->view.depth_near;
			SDL_BindGPUComputePipeline(compute, occlusion->bounce_pipeline);
			SDL_BindGPUComputeSamplers(compute, 0, samplers, 2);
			SDL_PushGPUComputeUniformData(command_buffer, 0, &bounce, sizeof(bounce));
			SDL_DispatchGPUCompute(compute, (uint32_t)((bounce_size + 255) / 256), (uint32_t)bounce_size, 1);
			SDL_EndGPUComputePass(compute);
		}
	}
	occlusion->directions_done++;
}

// sum / weight into result (width x height)
static bool divide(SDL_GPUCommandBuffer *command_buffer, SDL_GPUComputePipeline *pipeline, SDL_GPUTexture *sum, SDL_GPUTexture *weight,
	SDL_GPUTexture *result, int width, int height)
{
	SDL_GPUStorageTextureReadWriteBinding targets[3];
	SDL_GPUComputePass *compute;
	finish_uniforms_t uniforms;

	SDL_zero(targets);
	targets[0].texture = sum;
	targets[1].texture = weight;
	targets[2].texture = result;
	compute = SDL_BeginGPUComputePass(command_buffer, targets, 3, NULL, 0);
	if (compute == NULL)
	{
		return false;
	}
	SDL_zero(uniforms);
	uniforms.width = width;
	uniforms.height = height;
	SDL_BindGPUComputePipeline(compute, pipeline);
	SDL_PushGPUComputeUniformData(command_buffer, 0, &uniforms, sizeof(uniforms));
	SDL_DispatchGPUCompute(compute, (uint32_t)((width + 255) / 256), (uint32_t)height, 1);
	SDL_EndGPUComputePass(compute);
	return true;
}

static void finish(sky_occlusion_t *occlusion, const terrain_t *terrain, SDL_GPUTexture *height_texture)
{
	SDL_GPUCommandBuffer *command_buffer = gpu_commands();
	int layer_size = map_file_sky_layer_size(terrain->size, terrain->cell_size_meters);
	int bounce_size = map_file_sky_bounce_size(terrain->size, terrain->cell_size_meters);
	int ground_size = map_file_sky_ground_size(terrain->size);
	bool bounced = false;

	(void)height_texture;
	{
		SDL_GPUStorageTextureReadWriteBinding targets[2];
		SDL_GPUComputePass *compute;
		bounce_finish_uniforms_t uniforms;

		SDL_zero(targets);
		targets[0].texture = occlusion->bounce_sums_texture;
		targets[1].texture = occlusion->next_bounce_texture;
		compute = SDL_BeginGPUComputePass(command_buffer, targets, 2, NULL, 0);
		if (compute != NULL)
		{
			SDL_zero(uniforms);
			uniforms.bounce_size = bounce_size;
			uniforms.farthest = SKY_OCCLUSION_BOUNCE_FARTHEST;
			SDL_BindGPUComputePipeline(compute, occlusion->bounce_finish_pipeline);
			SDL_PushGPUComputeUniformData(command_buffer, 0, &uniforms, sizeof(uniforms));
			SDL_DispatchGPUCompute(compute, (uint32_t)((bounce_size + 255) / 256), (uint32_t)bounce_size, 1);
			SDL_EndGPUComputePass(compute);
			bounced = true;
		}
	}
	if (bounced && divide(command_buffer, occlusion->finish_pipeline, occlusion->sum_texture, occlusion->weight_texture, occlusion->next_texture,
			ground_size, ground_size)
		&& divide(command_buffer, occlusion->finish_layers_pipeline, occlusion->layer_sum_texture, occlusion->layer_weight_texture,
			occlusion->next_layers_texture, layer_size, layer_size))
	{
		// The new ones in (the old drawn until now)
		release_texture(&occlusion->texture);
		release_texture(&occlusion->layers_texture);
		occlusion->texture = occlusion->next_texture;
		// (a single channel, a single level, until it is fetched: take_ground)
		occlusion->ground_levels = 1;
		occlusion->next_texture = NULL;
		occlusion->layers_texture = occlusion->next_layers_texture;
		occlusion->next_layers_texture = NULL;
		occlusion->layer_size = layer_size;
		release_texture(&occlusion->bounce_texture);
		occlusion->bounce_texture = occlusion->next_bounce_texture;
		occlusion->next_bounce_texture = NULL;
		occlusion->bounce_size = bounce_size;
		occlusion->map_size = terrain->size;
		// (R8 as the kernel wrote it, until its bytes are fetched between
		// frames: compressed then, take_ground)
		occlusion->ground_size = ground_size;
		occlusion->ready = true;
		occlusion->log_pending = true;
		occlusion->cpu_pending = true;
		SDL_Log("Sky occlusion: worked out in %.1f s (%d directions)",
			(double)(SDL_GetPerformanceCounter() - occlusion->start_counter) / (double)SDL_GetPerformanceFrequency(), occlusion->direction_count);
	}
	stop_working(occlusion);
}

// Its progress logged every this many frames it works
#define SKY_OCCLUSION_PROGRESS_FRAMES 1000

bool sky_occlusion_step(sky_occlusion_t *occlusion, const terrain_t *terrain, objects_t *objects, const render_settings_t *settings,
	SDL_GPUTexture *height_texture, SDL_GPUBuffer *chunk_vertex_buffer, SDL_GPUBuffer *chunk_index_buffer, int chunk_index_count)
{
	int per_frame = SDL_clamp(settings->sky_occlusion_directions_per_frame, 1, 32);
	int prepared_pass;

	if (occlusion->failed || height_texture == NULL || chunk_vertex_buffer == NULL || gpu.command_buffer == NULL)
	{
		return false;
	}
	if (occlusion->requested)
	{
		occlusion->requested = false;
		if (!start_working(occlusion, terrain, settings))
		{
			occlusion->given_up = true;
			return false;
		}
	}
	if (!occlusion->working)
	{
		return false;
	}
	objects_prepare_sky_occlusion(objects, &occlusion->view, settings->sky_occlusion_least_height);
	prepared_pass = objects->prepared_pass;
	for (int i = 0; i < per_frame && occlusion->directions_done < occlusion->direction_count; i++)
	{
		do_direction(occlusion, terrain, objects, prepared_pass, height_texture, chunk_vertex_buffer, chunk_index_buffer, chunk_index_count);
	}
	objects->prepared_pass = -1;
	// (how far it has come, every SKY_OCCLUSION_PROGRESS_FRAMES frames: a
	// big map's takes minutes)
	if (++occlusion->steps_since_progress >= SKY_OCCLUSION_PROGRESS_FRAMES && occlusion->directions_done < occlusion->direction_count)
	{
		double seconds = (double)(SDL_GetPerformanceCounter() - occlusion->start_counter) / (double)SDL_GetPerformanceFrequency();
		double share = (double)occlusion->directions_done / (double)SDL_max(occlusion->direction_count, 1);

		occlusion->steps_since_progress = 0;
		SDL_Log("Sky occlusion: %d of %d directions (%.0f%%), %.0f s so far, about %.0f s left", occlusion->directions_done,
			occlusion->direction_count, 100.0 * share, seconds, share > 0.0 ? seconds * (1.0 - share) / share : 0.0);
	}
	if (occlusion->directions_done >= occlusion->direction_count)
	{
		occlusion->steps_since_progress = 0;
		finish(occlusion, terrain, height_texture);
	}
	return true;
}

// An R8 (texel_bytes 1) or RGBA8 (4) texture, SAMPLER and
// COMPUTE_STORAGE_WRITE, with these bytes
static SDL_GPUTexture *upload_bytes(int width, int height, int texel_bytes, const uint8_t *bytes)
{
	SDL_GPUTexture *texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D,
		texel_bytes == 4 ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM : SDL_GPU_TEXTUREFORMAT_R8_UNORM, (uint32_t)width, (uint32_t)height, 1, 1,
		SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE);

	if (texture != NULL)
	{
		gpu_upload_texture(texture, 0, 0, 0, 0, (uint32_t)width, (uint32_t)height, bytes, (size_t)width * (size_t)height * (size_t)texel_bytes);
	}
	return texture;
}

// The layers' texture: the four layers in one texel (written by the bake,
// or uploaded)
static SDL_GPUTexture *create_layers_texture(int layer_size)
{
	return gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, (uint32_t)layer_size, (uint32_t)layer_size, 1, 1,
		SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE);
}

// A BC1 block of 16 colours (x fastest; red, green, blue): its two ends
// (the corners of the box the colours are in, 5, 6 and 5 bits), two steps
// between them, and 2 bits a colour for which
static void bc1_block(const uint8_t colours[16][3], uint8_t block[8])
{
	int least[3] = { 255, 255, 255 };
	int most[3] = { 0, 0, 0 };
	int ends[4][3];
	uint32_t bits = 0;
	uint16_t first;
	uint16_t second;

	for (int i = 0; i < 16; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			least[k] = SDL_min(least[k], colours[i][k]);
			most[k] = SDL_max(most[k], colours[i][k]);
		}
	}
	// (the end above the largest, the one below the least, colour by colour:
	// the block's colours are between them, near a step if not an end)
	first = (uint16_t)(((most[0] * 31 + 254) / 255) << 11 | ((most[1] * 63 + 254) / 255) << 5 | ((most[2] * 31 + 254) / 255));
	second = (uint16_t)((least[0] * 31 / 255) << 11 | (least[1] * 63 / 255) << 5 | (least[2] * 31 / 255));
	if (first < second)
	{
		uint16_t swapped = first;

		first = second;
		second = swapped;
	}
	// (the ends as the GPU reads them back; with first over second the
	// block has its four colours, none see-through)
	ends[0][0] = (first >> 11) * 255 / 31;
	ends[0][1] = ((first >> 5) & 63) * 255 / 63;
	ends[0][2] = (first & 31) * 255 / 31;
	ends[1][0] = (second >> 11) * 255 / 31;
	ends[1][1] = ((second >> 5) & 63) * 255 / 63;
	ends[1][2] = (second & 31) * 255 / 31;
	for (int k = 0; k < 3; k++)
	{
		ends[2][k] = (2 * ends[0][k] + ends[1][k]) / 3;
		ends[3][k] = (ends[0][k] + 2 * ends[1][k]) / 3;
	}
	for (int i = 0; first != second && i < 16; i++)
	{
		int nearest = 0;
		int nearest_error = 1 << 30;

		for (int e = 0; e < 4; e++)
		{
			int error = 0;

			for (int k = 0; k < 3; k++)
			{
				error += (colours[i][k] - ends[e][k]) * (colours[i][k] - ends[e][k]);
			}
			if (error < nearest_error)
			{
				nearest_error = error;
				nearest = e;
			}
		}
		bits |= (uint32_t)nearest << (2 * i);
	}
	block[0] = (uint8_t)(first & 255);
	block[1] = (uint8_t)(first >> 8);
	block[2] = (uint8_t)(second & 255);
	block[3] = (uint8_t)(second >> 8);
	block[4] = (uint8_t)(bits & 255);
	block[5] = (uint8_t)((bits >> 8) & 255);
	block[6] = (uint8_t)((bits >> 16) & 255);
	block[7] = (uint8_t)(bits >> 24);
}

// What a linear value (0..1) is kept as: the sRGB byte the ground's texture
// holds (the GPU turns it back as it reads: its steps the finest in the
// dark, where the sky's light on the ground mostly is)
static uint8_t srgb_byte(float linear)
{
	float value = SDL_clamp(linear, 0.0f, 1.0f);

	value = value <= 0.0031308f ? value * 12.92f : 1.055f * SDL_powf(value, 1.0f / 2.4f) - 0.055f;
	return (uint8_t)(value * 255.0f + 0.5f);
}

// The same for each of a byte's values (a byte of the ground's: how much
// of the sky's light comes, linear)
static const uint8_t *srgb_bytes(void)
{
	static uint8_t bytes[256];
	static bool made;

	if (!made)
	{
		for (int i = 0; i < 256; i++)
		{
			bytes[i] = srgb_byte((float)i / 255.0f);
		}
		made = true;
	}
	return bytes;
}

// A BC1 block of 16 greys (x fastest; each the byte of all three colours):
// its ends greys too, of the 32 its five bits of red and blue have, the
// green set to what reads back nearest them (a grey's own six bits of green
// would leave it a little green or purple, each block its own way), two
// steps between them
static void bc1_grey_block(const uint8_t values[16], uint8_t block[8])
{
	int least = 255;
	int most = 0;
	int ends[4];
	uint32_t bits = 0;
	uint16_t colours[2];

	for (int i = 0; i < 16; i++)
	{
		least = SDL_min(least, (int)values[i]);
		most = SDL_max(most, (int)values[i]);
	}
	for (int e = 0; e < 2; e++)
	{
		// (the end above the largest, the one below the least: a block all
		// of one grey between two of the 32 has both next to it, and the
		// steps between them)
		int level = e == 0 ? (most * 31 + 254) / 255 : least * 31 / 255;

		int green = 0;

		// (as the GPU reads its five bits back; and of the green's six,
		// the ones that read back nearest that)
		ends[e] = (level << 3) | (level >> 2);
		for (int g = 1; g < 64; g++)
		{
			if (SDL_abs(((g << 2) | (g >> 4)) - ends[e]) < SDL_abs(((green << 2) | (green >> 4)) - ends[e]))
			{
				green = g;
			}
		}
		colours[e] = (uint16_t)(level << 11 | green << 5 | level);
	}
	ends[2] = (2 * ends[0] + ends[1]) / 3;
	ends[3] = (ends[0] + 2 * ends[1]) / 3;
	for (int i = 0; colours[0] != colours[1] && i < 16; i++)
	{
		int nearest = 0;

		for (int e = 1; e < 4; e++)
		{
			if (SDL_abs((int)values[i] - ends[e]) < SDL_abs((int)values[i] - ends[nearest]))
			{
				nearest = e;
			}
		}
		bits |= (uint32_t)nearest << (2 * i);
	}
	block[0] = (uint8_t)(colours[0] & 255);
	block[1] = (uint8_t)(colours[0] >> 8);
	block[2] = (uint8_t)(colours[1] & 255);
	block[3] = (uint8_t)(colours[1] >> 8);
	block[4] = (uint8_t)(bits & 255);
	block[5] = (uint8_t)((bits >> 8) & 255);
	block[6] = (uint8_t)((bits >> 16) & 255);
	block[7] = (uint8_t)(bits >> 24);
}

// A block of the ground's light: 16 colours as the texture keeps them (sRGB
// bytes), grey ones by bc1_grey_block
static void light_block(const uint8_t colours[16][3], uint8_t block[8])
{
	uint8_t greys[16];
	bool grey = true;

	for (int i = 0; i < 16; i++)
	{
		grey = grey && colours[i][0] == colours[i][1] && colours[i][1] == colours[i][2];
		greys[i] = colours[i][0];
	}
	if (grey)
	{
		bc1_grey_block(greys, block);
	}
	else
	{
		bc1_block(colours, block);
	}
}

// A BC1 block's 16 colours (sRGB bytes, as light_block took them)
static void bc1_decode(const uint8_t block[8], uint8_t colours[16][3])
{
	uint32_t ends[2] = { (uint32_t)block[0] | ((uint32_t)block[1] << 8), (uint32_t)block[2] | ((uint32_t)block[3] << 8) };
	uint32_t bits = (uint32_t)block[4] | ((uint32_t)block[5] << 8) | ((uint32_t)block[6] << 16) | ((uint32_t)block[7] << 24);
	int palette[4][3];

	for (int e = 0; e < 2; e++)
	{
		int red = (int)(ends[e] >> 11) & 31;
		int green = (int)(ends[e] >> 5) & 63;
		int blue = (int)ends[e] & 31;

		palette[e][0] = (red << 3) | (red >> 2);
		palette[e][1] = (green << 2) | (green >> 4);
		palette[e][2] = (blue << 3) | (blue >> 2);
	}
	for (int k = 0; k < 3; k++)
	{
		// (the first end the greater: two steps between them; else one, and black)
		palette[2][k] = ends[0] > ends[1] ? (2 * palette[0][k] + palette[1][k] + 1) / 3 : (palette[0][k] + palette[1][k] + 1) / 2;
		palette[3][k] = ends[0] > ends[1] ? (palette[0][k] + 2 * palette[1][k] + 1) / 3 : 0;
	}
	for (int i = 0; i < 16; i++)
	{
		const int *colour = palette[(bits >> (2 * i)) & 3u];

		colours[i][0] = (uint8_t)colour[0];
		colours[i][1] = (uint8_t)colour[1];
		colours[i][2] = (uint8_t)colour[2];
	}
}

// What an sRGB byte is in linear light, for each of its values
static const float *linear_of_srgb(void)
{
	static float values[256];
	static bool made;

	if (!made)
	{
		for (int i = 0; i < 256; i++)
		{
			float value = (float)i / 255.0f;

			values[i] = value <= 0.04045f ? value / 12.92f : SDL_powf((value + 0.055f) / 1.055f, 2.4f);
		}
		made = true;
	}
	return values;
}

// How many levels the ground's BC1 texture of size a side has: halved while
// it is still whole blocks
static int ground_level_count(int size)
{
	int levels = 1;

	while ((size >> levels) >= 4 && (size >> levels) % 4 == 0)
	{
		levels++;
	}
	return levels;
}

// A level's blocks: the first's are light_blocks, the rest in light_mips
static uint8_t *level_blocks(const sky_occlusion_t *occlusion, int level)
{
	size_t offset = 0;

	if (level == 0)
	{
		return occlusion->light_blocks;
	}
	for (int l = 1; l < level; l++)
	{
		size_t across = (size_t)(occlusion->ground_size >> l) / 4;

		offset += across * across * 8;
	}
	return occlusion->light_mips + offset;
}

// The ground's smaller levels made again over the part of the first that
// changed (texels; all of it: 0, 0, ground_size, ground_size): each texel
// the mean, in linear light, of the four under it in the level before,
// whole blocks at a time, and sent up
static void make_ground_levels(sky_occlusion_t *occlusion, int x, int y, int width, int height)
{
	const float *linear = linear_of_srgb();

	if (occlusion->texture == NULL || occlusion->light_blocks == NULL || occlusion->light_mips == NULL || !occlusion->ground_compressed)
	{
		return;
	}
	for (int level = 1; level < occlusion->ground_levels; level++)
	{
		int across = (occlusion->ground_size >> level) / 4;
		int parent_across = (occlusion->ground_size >> (level - 1)) / 4;
		// (the blocks of this level any changed texel is under)
		int first_x = SDL_clamp((x >> level) / 4, 0, across - 1);
		int first_y = SDL_clamp((y >> level) / 4, 0, across - 1);
		int last_x = SDL_clamp((((x + width - 1) >> level)) / 4, first_x, across - 1);
		int last_y = SDL_clamp((((y + height - 1) >> level)) / 4, first_y, across - 1);
		int columns = last_x - first_x + 1;
		int rows = last_y - first_y + 1;
		const uint8_t *parent = level_blocks(occlusion, level - 1);
		uint8_t *blocks = level_blocks(occlusion, level);
		uint8_t *packed = SDL_malloc((size_t)columns * (size_t)rows * 8);

		if (packed == NULL)
		{
			return;
		}
		#pragma omp parallel for schedule(static) if (rows >= 16)
		for (int row = 0; row < rows; row++)
		{
			for (int column = 0; column < columns; column++)
			{
				int block_x = first_x + column;
				int block_y = first_y + row;
				// (the four blocks under it: 8 x 8 texels)
				uint8_t under[4][16][3];
				uint8_t colours[16][3];
				uint8_t *block = blocks + ((size_t)block_y * (size_t)across + (size_t)block_x) * 8;

				for (int k = 0; k < 4; k++)
				{
					bc1_decode(parent + ((size_t)(block_y * 2 + (k >> 1)) * (size_t)parent_across + (size_t)(block_x * 2 + (k & 1))) * 8, under[k]);
				}
				for (int i = 0; i < 16; i++)
				{
					int texel_x = (i % 4) * 2;
					int texel_y = (i / 4) * 2;

					for (int c = 0; c < 3; c++)
					{
						float sum = 0.0f;

						for (int k = 0; k < 4; k++)
						{
							int under_x = texel_x + (k & 1);
							int under_y = texel_y + (k >> 1);

							sum += linear[under[(under_y / 4) * 2 + under_x / 4][(under_y % 4) * 4 + under_x % 4][c]];
						}
						colours[i][c] = srgb_byte(sum * 0.25f);
					}
				}
				light_block(colours, block);
				SDL_memcpy(packed + ((size_t)row * (size_t)columns + (size_t)column) * 8, block, 8);
			}
		}
		gpu_upload_texture(occlusion->texture, (uint32_t)level, 0, (uint32_t)(first_x * 4), (uint32_t)(first_y * 4), (uint32_t)(columns * 4),
			(uint32_t)(rows * 4), packed, (size_t)columns * (size_t)rows * 8);
		SDL_free(packed);
	}
}

// The ground's texture of its bytes (how much of the sky's light comes, a
// byte a texel): BC1, sRGB, where the GPU has it and the size is in whole
// blocks (half a byte a texel, with room for the light's colour), else
// RGBA8. light: its blocks as they were saved, the light's colour in them
// (NULL: none, grey ones made of the bytes). blocks_out: the blocks, kept on
// the CPU for the parts worked out again and for saving (SDL_free them;
// NULL without BC1)
static SDL_GPUTexture *upload_ground(int size, const uint8_t *bytes, const uint8_t *light, bool *compressed_out, uint8_t **blocks_out)
{
	bool compressed = size >= 4 && size % 4 == 0
		&& SDL_GPUTextureSupportsFormat(gpu.device, SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB, SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREUSAGE_SAMPLER);
	int blocks_across = size / 4;
	size_t block_bytes = (size_t)blocks_across * (size_t)blocks_across * 8;
	uint8_t *blocks = compressed ? SDL_malloc(block_bytes) : NULL;
	const uint8_t *srgb = srgb_bytes();
	SDL_GPUTexture *texture;

	*compressed_out = blocks != NULL;
	*blocks_out = NULL;
	if (blocks == NULL)
	{
		size_t count = (size_t)size * (size_t)size;
		uint8_t *colours = SDL_malloc(count * 4);

		if (colours == NULL)
		{
			return NULL;
		}
		for (size_t i = 0; i < count; i++)
		{
			SDL_memset(&colours[i * 4], srgb[bytes[i]], 3);
			colours[i * 4 + 3] = 255;
		}
		texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB, (uint32_t)size, (uint32_t)size, 1, 1,
			SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (texture != NULL)
		{
			gpu_upload_texture(texture, 0, 0, 0, 0, (uint32_t)size, (uint32_t)size, colours, count * 4);
		}
		SDL_free(colours);
		return texture;
	}
	if (light != NULL)
	{
		SDL_memcpy(blocks, light, block_bytes);
	}
	else
	{
		#pragma omp parallel for schedule(static)
		for (int block_y = 0; block_y < blocks_across; block_y++)
		{
			for (int block_x = 0; block_x < blocks_across; block_x++)
			{
				uint8_t values[16];

				for (int i = 0; i < 16; i++)
				{
					values[i] = srgb[bytes[(size_t)(block_y * 4 + i / 4) * (size_t)size + (size_t)(block_x * 4 + i % 4)]];
				}
				bc1_grey_block(values, blocks + ((size_t)block_y * (size_t)blocks_across + (size_t)block_x) * 8);
			}
		}
	}
	// (with its smaller levels, filled by take_ground: make_ground_levels)
	texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_BC1_RGBA_UNORM_SRGB, (uint32_t)size, (uint32_t)size, 1,
		(uint32_t)ground_level_count(size), SDL_GPU_TEXTUREUSAGE_SAMPLER);
	if (texture != NULL)
	{
		gpu_upload_texture(texture, 0, 0, 0, 0, (uint32_t)size, (uint32_t)size, blocks, block_bytes);
		SDL_Log("Sky occlusion: the ground's is %dx%d, BC1, %.0f MB%s", size, size, (double)block_bytes / (1024.0 * 1024.0),
			light != NULL ? ", with its light's colour as saved" : "");
		*blocks_out = blocks;
	}
	else
	{
		SDL_free(blocks);
	}
	return texture;
}

static void make_cell_sums(sky_occlusion_t *occlusion);

// The ground's bytes taken (ground, ground_size a side: the occlusion's
// own from now on): kept for saving, the texture made of them
// (upload_ground, in the place of the one there; light: its blocks with the
// light's colour as they were saved, NULL: grey, copied), and the cells the
// game asks, each the mean of its texels, with their sums. False (and the
// bytes freed) if the texture cannot be made: the one there stays
static bool take_ground(sky_occlusion_t *occlusion, uint8_t *ground, int ground_size, const uint8_t *light)
{
	int map_size = occlusion->map_size;
	int per_cell = map_size > 0 ? ground_size / map_size : 0;
	bool compressed = false;
	uint8_t *blocks = NULL;
	SDL_GPUTexture *texture = ground != NULL && per_cell >= 1 && per_cell * map_size == ground_size
		? upload_ground(ground_size, ground, light, &compressed, &blocks) : NULL;

	if (texture == NULL)
	{
		SDL_free(ground);
		return false;
	}
	// (a part being worked out again reads the cells that go now)
	sky_occlusion_refresh_stop(occlusion);
	occlusion->ground_compressed = compressed;
	SDL_free(occlusion->light_blocks);
	occlusion->light_blocks = blocks;
	release_texture(&occlusion->texture);
	occlusion->texture = texture;
	SDL_free(occlusion->ground_cpu);
	occlusion->ground_cpu = ground;
	occlusion->ground_size = ground_size;
	// Its smaller levels (the texture has them, as upload_ground made it)
	SDL_free(occlusion->light_mips);
	occlusion->light_mips = NULL;
	occlusion->ground_levels = blocks != NULL ? ground_level_count(ground_size) : 1;
	if (occlusion->ground_levels > 1)
	{
		size_t bytes = 0;
		uint64_t start = SDL_GetPerformanceCounter();

		for (int level = 1; level < occlusion->ground_levels; level++)
		{
			size_t across = (size_t)(ground_size >> level) / 4;

			bytes += across * across * 8;
		}
		// (zeros, black, where they could not be made: no memory)
		occlusion->light_mips = SDL_calloc(bytes, 1);
		if (occlusion->light_mips != NULL)
		{
			make_ground_levels(occlusion, 0, 0, ground_size, ground_size);
			SDL_Log("Sky occlusion: the ground's %d smaller levels made in %.0f ms (%.1f MB more)", occlusion->ground_levels - 1,
				(double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency(), (double)bytes / (1024.0 * 1024.0));
		}
	}
	SDL_free(occlusion->cells_cpu);
	occlusion->cells_cpu = SDL_malloc((size_t)map_size * (size_t)map_size);
	if (occlusion->cells_cpu != NULL)
	{
		#pragma omp parallel for schedule(static)
		for (int z = 0; z < map_size; z++)
		{
			for (int x = 0; x < map_size; x++)
			{
				int sum = 0;

				for (int k = 0; k < per_cell * per_cell; k++)
				{
					sum += ground[(size_t)(z * per_cell + k / per_cell) * (size_t)ground_size + (size_t)(x * per_cell + k % per_cell)];
				}
				occlusion->cells_cpu[(size_t)z * (size_t)map_size + (size_t)x] = (uint8_t)((sum + per_cell * per_cell / 2) / (per_cell * per_cell));
			}
		}
	}
	make_cell_sums(occlusion);
	return true;
}

// The cells' summed-area table (from cells_cpu; none without it)
static void make_cell_sums(sky_occlusion_t *occlusion)
{
	int size = occlusion->map_size;
	int stride = size + 1;

	SDL_free(occlusion->cell_sums);
	occlusion->cell_sums = NULL;
	if (occlusion->cells_cpu == NULL || size <= 0)
	{
		return;
	}
	occlusion->cell_sums = SDL_calloc((size_t)stride * (size_t)stride, sizeof(uint32_t));
	if (occlusion->cell_sums == NULL)
	{
		return;
	}
	for (int z = 0; z < size; z++)
	{
		uint32_t row = 0;

		for (int x = 0; x < size; x++)
		{
			row += occlusion->cells_cpu[z * size + x];
			occlusion->cell_sums[(z + 1) * stride + x + 1] = occlusion->cell_sums[z * stride + x + 1] + row;
		}
	}
}

void sky_occlusion_patch(sky_occlusion_t *occlusion, int ground_x, int ground_y, int ground_width, int ground_height, const uint8_t *ground,
	const uint8_t *ground_hue, int layer_x, int layer_y, int layer_width, int layer_height, const uint8_t *layers, uint32_t *cell_sums)
{
	int ground_size = occlusion->ground_size;
	int map_size = occlusion->map_size;
	int per_cell = map_size > 0 ? ground_size / map_size : 0;

	if (!occlusion->ready || occlusion->texture == NULL || occlusion->ground_cpu == NULL || per_cell < 1 || ground == NULL
		|| ground_x < 0 || ground_y < 0 || ground_width <= 0 || ground_height <= 0 || ground_x + ground_width > ground_size
		|| ground_y + ground_height > ground_size || ground_x % 4 != 0 || ground_y % 4 != 0 || ground_width % 4 != 0 || ground_height % 4 != 0
		|| 4 % per_cell != 0)
	{
		SDL_free(cell_sums);
		return;
	}
	for (int row = 0; row < ground_height; row++)
	{
		SDL_memcpy(&occlusion->ground_cpu[(size_t)(ground_y + row) * (size_t)ground_size + (size_t)ground_x], &ground[(size_t)row * (size_t)ground_width],
			(size_t)ground_width);
	}
	// The texture's part: each texel how much comes times its colour, as the
	// texture keeps it (sRGB bytes)
	{
		size_t texels = (size_t)ground_width * (size_t)ground_height;
		bool compressed = occlusion->ground_compressed && occlusion->light_blocks != NULL;
		int blocks_across = ground_width / 4;
		int blocks_down = ground_height / 4;
		size_t packed_bytes = compressed ? (size_t)blocks_across * (size_t)blocks_down * 8 : texels * 4;
		uint8_t *colours = SDL_malloc(texels * 3);
		uint8_t *packed = SDL_malloc(packed_bytes);
		const uint8_t *srgb = srgb_bytes();

		for (size_t i = 0; colours != NULL && packed != NULL && i < texels; i++)
		{
			for (int k = 0; k < 3; k++)
			{
				int hue = ground_hue != NULL ? ground_hue[i * 3 + (size_t)k] : 255;

				// (white light: the byte's own, as the whole bake's is)
				colours[i * 3 + (size_t)k] = hue == 255 ? srgb[ground[i]] : srgb_byte((float)ground[i] * (float)hue / (255.0f * 255.0f));
			}
		}
		for (int block_y = 0; colours != NULL && packed != NULL && compressed && block_y < blocks_down; block_y++)
		{
			for (int block_x = 0; block_x < blocks_across; block_x++)
			{
				uint8_t block_colours[16][3];
				uint8_t *block = packed + ((size_t)block_y * (size_t)blocks_across + (size_t)block_x) * 8;

				for (int i = 0; i < 16; i++)
				{
					SDL_memcpy(block_colours[i], &colours[((size_t)(block_y * 4 + i / 4) * (size_t)ground_width + (size_t)(block_x * 4 + i % 4)) * 3], 3);
				}
				light_block(block_colours, block);
				// (and in the blocks kept: what is saved)
				SDL_memcpy(occlusion->light_blocks + ((size_t)(ground_y / 4 + block_y) * (size_t)(ground_size / 4) + (size_t)(ground_x / 4 + block_x)) * 8,
					block, 8);
			}
		}
		for (size_t i = 0; colours != NULL && packed != NULL && !compressed && i < texels; i++)
		{
			SDL_memcpy(&packed[i * 4], &colours[i * 3], 3);
			packed[i * 4 + 3] = 255;
		}
		if (colours != NULL && packed != NULL)
		{
			gpu_upload_texture(occlusion->texture, 0, 0, (uint32_t)ground_x, (uint32_t)ground_y, (uint32_t)ground_width, (uint32_t)ground_height,
				packed, packed_bytes);
			// (and the smaller levels over it)
			if (compressed && occlusion->ground_levels > 1)
			{
				make_ground_levels(occlusion, ground_x, ground_y, ground_width, ground_height);
			}
		}
		SDL_free(colours);
		SDL_free(packed);
	}
	if (layers != NULL && occlusion->layers_texture != NULL && layer_width > 0 && layer_height > 0 && layer_x >= 0 && layer_y >= 0
		&& layer_x + layer_width <= occlusion->layer_size && layer_y + layer_height <= occlusion->layer_size)
	{
		gpu_upload_texture(occlusion->layers_texture, 0, 0, (uint32_t)layer_x, (uint32_t)layer_y, (uint32_t)layer_width, (uint32_t)layer_height,
			layers, (size_t)layer_width * (size_t)layer_height * 4);
	}
	// The cells the game asks: each the mean of its texels, as take_ground's
	if (occlusion->cells_cpu != NULL)
	{
		for (int z = ground_y / per_cell; z < (ground_y + ground_height) / per_cell; z++)
		{
			for (int x = ground_x / per_cell; x < (ground_x + ground_width) / per_cell; x++)
			{
				int sum = 0;

				for (int k = 0; k < per_cell * per_cell; k++)
				{
					sum += occlusion->ground_cpu[(size_t)(z * per_cell + k / per_cell) * (size_t)ground_size + (size_t)(x * per_cell + k % per_cell)];
				}
				occlusion->cells_cpu[(size_t)z * (size_t)map_size + (size_t)x] = (uint8_t)((sum + per_cell * per_cell / 2) / (per_cell * per_cell));
			}
		}
		if (cell_sums != NULL)
		{
			SDL_free(occlusion->cell_sums);
			occlusion->cell_sums = cell_sums;
		}
		else
		{
			make_cell_sums(occlusion);
		}
	}
	else
	{
		SDL_free(cell_sums);
	}
}

bool sky_occlusion_upload(sky_occlusion_t *occlusion, int map_size, int ground_size, const uint8_t *ground, const uint8_t *light, int layer_size,
	const uint8_t *layers, int bounce_size, const uint8_t *bounce)
{
	uint8_t *ground_copy;

	if (occlusion->failed || ground == NULL || layers == NULL || bounce == NULL || map_size <= 0 || ground_size <= 0 || layer_size <= 0
		|| bounce_size <= 0)
	{
		return false;
	}
	stop_working(occlusion);
	release_texture(&occlusion->texture);
	release_texture(&occlusion->layers_texture);
	release_texture(&occlusion->bounce_texture);
	occlusion->cpu_pending = false;
	occlusion->map_size = map_size;
	ground_copy = SDL_malloc((size_t)ground_size * (size_t)ground_size);
	if (ground_copy != NULL)
	{
		SDL_memcpy(ground_copy, ground, (size_t)ground_size * (size_t)ground_size);
	}
	// (the texture, the bytes kept for saving, and the cells on the CPU:
	// what the game asks)
	take_ground(occlusion, ground_copy, ground_size, light);
	{
		// (one under the other, as the map file has them, into one texel)
		size_t layer_count = (size_t)layer_size * (size_t)layer_size;
		uint8_t *packed = SDL_malloc(layer_count * SKY_OCCLUSION_LAYERS);

		if (packed != NULL)
		{
			for (size_t i = 0; i < layer_count; i++)
			{
				for (int k = 0; k < SKY_OCCLUSION_LAYERS; k++)
				{
					packed[i * SKY_OCCLUSION_LAYERS + (size_t)k] = layers[(size_t)k * layer_count + i];
				}
			}
			occlusion->layers_texture = create_layers_texture(layer_size);
			if (occlusion->layers_texture != NULL)
			{
				gpu_upload_texture(occlusion->layers_texture, 0, 0, 0, 0, (uint32_t)layer_size, (uint32_t)layer_size, packed,
					layer_count * SKY_OCCLUSION_LAYERS);
			}
			SDL_free(packed);
		}
	}
	occlusion->bounce_texture = upload_bytes(bounce_size, bounce_size, 4, bounce);
	if (occlusion->texture == NULL || occlusion->layers_texture == NULL || occlusion->bounce_texture == NULL)
	{
		release_texture(&occlusion->texture);
		release_texture(&occlusion->layers_texture);
		release_texture(&occlusion->bounce_texture);
		occlusion->map_size = 0;
		return false;
	}
	occlusion->layer_size = layer_size;
	occlusion->bounce_size = bounce_size;
	occlusion->ready = true;
	occlusion->requested = false;
	return true;
}

// An R8 (texel_bytes 1) or RGBA8 (4) texture's bytes (SDL_free them),
// waiting for the GPU; NULL if it fails
static uint8_t *download_bytes(SDL_GPUTexture *texture, int width, int height, int texel_bytes)
{
	size_t size = (size_t)width * (size_t)height * (size_t)texel_bytes;
	SDL_GPUTransferBuffer *download;
	SDL_GPUTransferBufferCreateInfo info;
	SDL_GPUCommandBuffer *command_buffer;
	SDL_GPUCopyPass *copy_pass;
	SDL_GPUTextureRegion source;
	SDL_GPUTextureTransferInfo destination;
	SDL_GPUFence *fence = NULL;
	uint8_t *bytes = NULL;

	if (texture == NULL || size == 0 || gpu.device == NULL)
	{
		return NULL;
	}
	SDL_zero(info);
	info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
	info.size = (uint32_t)size;
	download = SDL_CreateGPUTransferBuffer(gpu.device, &info);
	frame_profile_count(FRAME_GPU_TRANSFERS_MADE, 1);
	if (download == NULL)
	{
		return NULL;
	}
	gpu_flush_uploads();
	command_buffer = gpu_commands();
	copy_pass = command_buffer != NULL ? SDL_BeginGPUCopyPass(command_buffer) : NULL;
	if (copy_pass != NULL)
	{
		SDL_zero(source);
		source.texture = texture;
		source.w = (uint32_t)width;
		source.h = (uint32_t)height;
		source.d = 1;
		SDL_zero(destination);
		destination.transfer_buffer = download;
		SDL_DownloadFromGPUTexture(copy_pass, &source, &destination);
		SDL_EndGPUCopyPass(copy_pass);
		gpu_submit_work(&fence);
	}
	if (fence != NULL)
	{
		void *mapped;

		SDL_WaitForGPUFences(gpu.device, true, &fence, 1);
		SDL_ReleaseGPUFence(gpu.device, fence);
		mapped = SDL_MapGPUTransferBuffer(gpu.device, download, false);
		bytes = mapped != NULL ? SDL_malloc(size) : NULL;
		if (bytes != NULL)
		{
			SDL_memcpy(bytes, mapped, size);
		}
		if (mapped != NULL)
		{
			SDL_UnmapGPUTransferBuffer(gpu.device, download);
		}
	}
	frame_profile_count(FRAME_GPU_RELEASED, 1);
	SDL_ReleaseGPUTransferBuffer(gpu.device, download);
	return bytes;
}

// The ground just worked out, R8 on the GPU as the kernel wrote it: fetched,
// and taken (take_ground: compressed, its cells on the CPU)
static void take_worked_out(sky_occlusion_t *occlusion)
{
	if (occlusion->cpu_pending)
	{
		occlusion->cpu_pending = false;
		take_ground(occlusion, download_bytes(occlusion->texture, occlusion->ground_size, occlusion->ground_size, 1), occlusion->ground_size, NULL);
	}
}

uint8_t *sky_occlusion_download(sky_occlusion_t *occlusion, uint8_t **layers_out, uint8_t **bounce_out, uint8_t **light_out)
{
	uint8_t *cells;

	if (light_out != NULL)
	{
		*light_out = NULL;
	}

	if (layers_out != NULL)
	{
		*layers_out = NULL;
	}
	if (bounce_out != NULL)
	{
		*bounce_out = NULL;
	}
	if (!occlusion->ready || occlusion->map_size <= 0)
	{
		return NULL;
	}
	// (just worked out, not fetched yet: now)
	take_worked_out(occlusion);
	cells = occlusion->ground_cpu != NULL ? SDL_malloc((size_t)occlusion->ground_size * (size_t)occlusion->ground_size) : NULL;
	if (cells != NULL)
	{
		SDL_memcpy(cells, occlusion->ground_cpu, (size_t)occlusion->ground_size * (size_t)occlusion->ground_size);
	}
	if (cells != NULL && layers_out != NULL && occlusion->layer_size > 0)
	{
		uint8_t *packed = download_bytes(occlusion->layers_texture, occlusion->layer_size, occlusion->layer_size, 4);
		size_t layer_count = (size_t)occlusion->layer_size * (size_t)occlusion->layer_size;

		// (back one under the other, as the map file keeps them)
		*layers_out = packed != NULL ? SDL_malloc(layer_count * SKY_OCCLUSION_LAYERS) : NULL;
		if (*layers_out != NULL)
		{
			for (size_t i = 0; i < layer_count; i++)
			{
				for (int k = 0; k < SKY_OCCLUSION_LAYERS; k++)
				{
					(*layers_out)[(size_t)k * layer_count + i] = packed[i * SKY_OCCLUSION_LAYERS + (size_t)k];
				}
			}
		}
		SDL_free(packed);
	}
	if (cells != NULL && bounce_out != NULL && occlusion->bounce_size > 0)
	{
		*bounce_out = download_bytes(occlusion->bounce_texture, occlusion->bounce_size, occlusion->bounce_size, 4);
	}
	// (the ground's light with its colour: the blocks as the texture has them)
	if (cells != NULL && light_out != NULL && occlusion->light_blocks != NULL && occlusion->ground_size % 4 == 0)
	{
		size_t block_bytes = (size_t)(occlusion->ground_size / 4) * (size_t)(occlusion->ground_size / 4) * 8;

		*light_out = SDL_malloc(block_bytes);
		if (*light_out != NULL)
		{
			SDL_memcpy(*light_out, occlusion->light_blocks, block_bytes);
		}
	}
	return cells;
}

void sky_occlusion_log(sky_occlusion_t *occlusion)
{
	uint8_t *cells;
	uint8_t *layers = NULL;
	size_t count;
	uint64_t histogram[10] = { 0 };
	uint64_t sum = 0;
	int least = 255;
	double layer_means[SKY_OCCLUSION_LAYERS] = { 0 };

	if (!occlusion->log_pending)
	{
		return;
	}
	occlusion->log_pending = false;
	cells = sky_occlusion_download(occlusion, &layers, NULL, NULL);
	if (cells == NULL)
	{
		SDL_free(layers);
		return;
	}
	count = (size_t)occlusion->ground_size * (size_t)occlusion->ground_size;
	for (size_t i = 0; i < count; i++)
	{
		sum += cells[i];
		least = SDL_min(least, (int)cells[i]);
		histogram[SDL_min(cells[i] * 10 / 255, 9)]++;
	}
	if (layers != NULL)
	{
		size_t layer_count = (size_t)occlusion->layer_size * (size_t)occlusion->layer_size;

		for (int k = 0; k < SKY_OCCLUSION_LAYERS; k++)
		{
			uint64_t layer_sum = 0;

			for (size_t i = 0; i < layer_count; i++)
			{
				layer_sum += layers[(size_t)k * layer_count + i];
			}
			layer_means[k] = (double)layer_sum / (double)layer_count / 255.0;
		}
	}
	SDL_Log("Sky occlusion: the cells see %.2f of the sky on average, at least %.2f; by tenths: %.0f%% %.0f%% %.0f%% %.0f%% %.0f%% %.0f%% %.0f%% %.0f%% %.0f%% %.0f%%",
		(double)sum / (double)count / 255.0, (double)least / 255.0,
		100.0 * (double)histogram[0] / (double)count, 100.0 * (double)histogram[1] / (double)count, 100.0 * (double)histogram[2] / (double)count,
		100.0 * (double)histogram[3] / (double)count, 100.0 * (double)histogram[4] / (double)count, 100.0 * (double)histogram[5] / (double)count,
		100.0 * (double)histogram[6] / (double)count, 100.0 * (double)histogram[7] / (double)count, 100.0 * (double)histogram[8] / (double)count,
		100.0 * (double)histogram[9] / (double)count);
	SDL_Log("Sky occlusion: in the air (%dx%d a layer), %.0f m up %.2f, %.0f m %.2f, %.0f m %.2f, %.0f m %.2f on average", occlusion->layer_size,
		occlusion->layer_size, (double)sky_occlusion_layer_heights[0], layer_means[0], (double)sky_occlusion_layer_heights[1], layer_means[1],
		(double)sky_occlusion_layer_heights[2], layer_means[2], (double)sky_occlusion_layer_heights[3], layer_means[3]);
	SDL_free(cells);
	SDL_free(layers);
}

void sky_occlusion_between_frames(sky_occlusion_t *occlusion)
{
	take_worked_out(occlusion);
	sky_occlusion_refresh_take(occlusion);
	sky_occlusion_log(occlusion);
}

float sky_occlusion_open_at(const sky_occlusion_t *occlusion, float cell_size_meters, float x, float z)
{
	const uint8_t *cells = occlusion->cells_cpu;
	int size = occlusion->map_size;
	float u;
	float v;
	int cell_x;
	int cell_z;
	int next_x;
	int next_z;
	float fraction_x;
	float fraction_z;
	float top;
	float bottom;

	if (cells == NULL || size <= 0 || cell_size_meters <= 0.0f)
	{
		return 1.0f;
	}
	// (a cell's value is at its corner, as the terrain's heights are)
	u = SDL_clamp(x / cell_size_meters, 0.0f, (float)(size - 1));
	v = SDL_clamp(z / cell_size_meters, 0.0f, (float)(size - 1));
	cell_x = (int)u;
	cell_z = (int)v;
	next_x = SDL_min(cell_x + 1, size - 1);
	next_z = SDL_min(cell_z + 1, size - 1);
	fraction_x = u - (float)cell_x;
	fraction_z = v - (float)cell_z;
	top = (float)cells[cell_z * size + cell_x] + ((float)cells[cell_z * size + next_x] - (float)cells[cell_z * size + cell_x]) * fraction_x;
	bottom = (float)cells[next_z * size + cell_x] + ((float)cells[next_z * size + next_x] - (float)cells[next_z * size + cell_x]) * fraction_x;
	return (top + (bottom - top) * fraction_z) / 255.0f;
}

float sky_occlusion_open_around(const sky_occlusion_t *occlusion, float cell_size_meters, float x, float z, float radius_meters)
{
	int size = occlusion->map_size;
	int stride = size + 1;
	int first_x;
	int first_z;
	int last_x;
	int last_z;
	const uint32_t *sums = occlusion->cell_sums;
	uint32_t total;
	int count;

	if (sums == NULL || size <= 0 || cell_size_meters <= 0.0f)
	{
		return sky_occlusion_open_at(occlusion, cell_size_meters, x, z);
	}
	first_x = clamp_int((int)SDL_floorf((x - radius_meters) / cell_size_meters + 0.5f), 0, size - 1);
	first_z = clamp_int((int)SDL_floorf((z - radius_meters) / cell_size_meters + 0.5f), 0, size - 1);
	last_x = clamp_int((int)SDL_floorf((x + radius_meters) / cell_size_meters + 0.5f), 0, size - 1);
	last_z = clamp_int((int)SDL_floorf((z + radius_meters) / cell_size_meters + 0.5f), 0, size - 1);
	// (the cells first..last both ways: four corners of the table)
	total = sums[(last_z + 1) * stride + last_x + 1] - sums[first_z * stride + last_x + 1] - sums[(last_z + 1) * stride + first_x]
		+ sums[first_z * stride + first_x];
	count = (last_x - first_x + 1) * (last_z - first_z + 1);
	return (float)total / (255.0f * (float)count);
}
