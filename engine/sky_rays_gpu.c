#include "sky_rays_gpu.h"

#include "gpu.h"
#include "profile.h"

// (a buffer of nothing cannot be made: a scene with no objects)
#define SKY_RAYS_LEAST_BYTES 64

static void release_buffer(SDL_GPUBuffer **buffer)
{
	if (*buffer != NULL)
	{
		gpu_release_buffer(*buffer);
		*buffer = NULL;
	}
}

// A buffer the shader reads, with data in it (size bytes; none: zeros)
static SDL_GPUBuffer *make_filled(const void *data, size_t size, const char *name)
{
	static const uint8_t nothing[SKY_RAYS_LEAST_BYTES];
	SDL_GPUBuffer *buffer;

	if (size > 0xfffffff0u)
	{
		return NULL;
	}
	buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)SDL_max(size, (size_t)SKY_RAYS_LEAST_BYTES));
	if (buffer == NULL)
	{
		return NULL;
	}
	gpu_vram_name(buffer, name);
	if (data != NULL && size > 0)
	{
		gpu_upload_buffer(buffer, 0, data, size);
	}
	else
	{
		gpu_upload_buffer(buffer, 0, nothing, sizeof(nothing));
	}
	return buffer;
}

static bool load_pipeline(sky_rays_gpu_t *rays)
{
	gpu_compute_layout_t layout;

	if (rays->pipeline != NULL)
	{
		return true;
	}
	if (rays->failed)
	{
		return false;
	}
	SDL_zero(layout);
	layout.samplers = 1;
	layout.readonly_storage_buffers = SKY_RAYS_BUFFERS;
	layout.readwrite_storage_buffers = 1;
	layout.uniform_buffers = 1;
	layout.threads_x = 64;
	rays->pipeline = gpu_load_compute("sky_rays.comp", &layout);
	if (rays->pipeline == NULL)
	{
		rays->failed = true;
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky occlusion: no sky_rays.comp (shaders not built?): no rays on the GPU");
		return false;
	}
	return true;
}

// What is on its way back is waited for and dropped
static void drop_pending(sky_rays_gpu_t *rays)
{
	if (rays->fence != NULL)
	{
		SDL_WaitForGPUFences(gpu.device, true, &rays->fence, 1);
		SDL_ReleaseGPUFence(gpu.device, rays->fence);
		rays->fence = NULL;
	}
	if (rays->download != NULL)
	{
		frame_profile_count(FRAME_GPU_RELEASED, 1);
		SDL_ReleaseGPUTransferBuffer(gpu.device, rays->download);
		rays->download = NULL;
	}
	rays->query_count = 0;
	rays->next_query = 0;
}

void sky_rays_gpu_forget(sky_rays_gpu_t *rays)
{
	if (gpu.device == NULL)
	{
		return;
	}
	// (what was recorded and not sent yet may still use the buffers)
	gpu_submit_work(NULL);
	drop_pending(rays);
	for (int i = 0; i < SKY_RAYS_BUFFERS; i++)
	{
		release_buffer(&rays->buffers[i]);
	}
	release_buffer(&rays->results);
	rays->height_texture = NULL;
}

void sky_rays_gpu_destroy(sky_rays_gpu_t *rays)
{
	sky_rays_gpu_forget(rays);
	if (rays->pipeline != NULL && gpu.device != NULL)
	{
		SDL_ReleaseGPUComputePipeline(gpu.device, rays->pipeline);
	}
	rays->pipeline = NULL;
}

bool sky_rays_gpu_scene(sky_rays_gpu_t *rays, const sky_rays_scene_t *scene)
{
	const sky_rays_geometry_t *geometry = scene->geometry;

	if (gpu.device == NULL || scene->height_texture == NULL || !load_pipeline(rays))
	{
		return false;
	}
	sky_rays_gpu_forget(rays);
	rays->buffers[SKY_RAYS_BUFFER_NODES] = make_filled(geometry->node_words, geometry->node_count * sizeof(float) * 8, "sky rays: nodes");
	rays->buffers[SKY_RAYS_BUFFER_TRIANGLES] = make_filled(geometry->triangle_words, geometry->triangle_count * sizeof(uint32_t) * 4,
		"sky rays: triangles");
	rays->buffers[SKY_RAYS_BUFFER_POSITIONS] = make_filled(geometry->positions, geometry->vertex_count * sizeof(float) * 3, "sky rays: vertices");
	rays->buffers[SKY_RAYS_BUFFER_MODELS] = make_filled(scene->model_words, scene->model_word_count * sizeof(uint32_t), "sky rays: models");
	rays->buffers[SKY_RAYS_BUFFER_OBJECTS] = make_filled(scene->object_words, scene->object_count * sizeof(float) * SKY_RAYS_OBJECT_FLOATS,
		"sky rays: objects");
	rays->buffers[SKY_RAYS_BUFFER_GRID] = make_filled(scene->grid_words, scene->grid_word_count * sizeof(uint32_t), "sky rays: grid");
	rays->buffers[SKY_RAYS_BUFFER_DIRECTIONS] = make_filled(scene->directions, (size_t)scene->uniforms.direction_count * sizeof(float) * 4,
		"sky rays: directions");
	for (int i = 0; i < SKY_RAYS_BUFFERS; i++)
	{
		if (i != SKY_RAYS_BUFFER_QUERIES && rays->buffers[i] == NULL)
		{
			sky_rays_gpu_forget(rays);
			return false;
		}
	}
	rays->uniforms = scene->uniforms;
	rays->height_texture = scene->height_texture;
	return true;
}

bool sky_rays_gpu_ask(sky_rays_gpu_t *rays, const float *queries, int count)
{
	if (gpu.device == NULL || rays->pipeline == NULL || rays->height_texture == NULL || rays->fence != NULL || count <= 0)
	{
		return false;
	}
	// (the list before may still be in what was recorded and not sent)
	gpu_submit_work(NULL);
	drop_pending(rays);
	release_buffer(&rays->buffers[SKY_RAYS_BUFFER_QUERIES]);
	release_buffer(&rays->results);
	rays->buffers[SKY_RAYS_BUFFER_QUERIES] = make_filled(queries, (size_t)count * sizeof(float) * SKY_RAYS_QUERY_FLOATS, "sky rays: points");
	rays->results = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
		(uint32_t)SDL_max((size_t)count * sizeof(float) * SKY_RAYS_RESULT_FLOATS, (size_t)SKY_RAYS_LEAST_BYTES));
	if (rays->buffers[SKY_RAYS_BUFFER_QUERIES] == NULL || rays->results == NULL)
	{
		release_buffer(&rays->buffers[SKY_RAYS_BUFFER_QUERIES]);
		release_buffer(&rays->results);
		return false;
	}
	gpu_vram_name(rays->results, "sky rays: what comes of the points");
	rays->query_count = count;
	rays->next_query = 0;
	return true;
}

sky_rays_gpu_state_t sky_rays_gpu_step(sky_rays_gpu_t *rays, int most_points, float *results)
{
	SDL_GPUCommandBuffer *commands;

	if (gpu.device == NULL || rays->pipeline == NULL || rays->query_count <= 0 || rays->results == NULL)
	{
		return SKY_RAYS_GPU_FAILED;
	}
	// On their way back: there yet?
	if (rays->fence != NULL)
	{
		const void *mapped;

		if (!SDL_QueryGPUFence(gpu.device, rays->fence))
		{
			return SKY_RAYS_GPU_WORKING;
		}
		SDL_ReleaseGPUFence(gpu.device, rays->fence);
		rays->fence = NULL;
		mapped = SDL_MapGPUTransferBuffer(gpu.device, rays->download, false);
		if (mapped == NULL)
		{
			drop_pending(rays);
			return SKY_RAYS_GPU_FAILED;
		}
		SDL_memcpy(results, mapped, (size_t)rays->query_count * sizeof(float) * SKY_RAYS_RESULT_FLOATS);
		SDL_UnmapGPUTransferBuffer(gpu.device, rays->download);
		drop_pending(rays);
		return SKY_RAYS_GPU_DONE;
	}
	// Some more of the points (what was put up goes first)
	gpu_flush_uploads();
	commands = gpu_commands();
	if (commands == NULL)
	{
		return SKY_RAYS_GPU_FAILED;
	}
	{
		SDL_GPUStorageBufferReadWriteBinding target;
		SDL_GPUTextureSamplerBinding sampler;
		SDL_GPUComputePass *pass;
		sky_rays_uniforms_t uniforms = rays->uniforms;
		int count = SDL_min(SDL_max(most_points, 64), rays->query_count - rays->next_query);

		SDL_zero(target);
		target.buffer = rays->results;
		pass = SDL_BeginGPUComputePass(commands, NULL, 0, &target, 1);
		if (pass == NULL)
		{
			return SKY_RAYS_GPU_FAILED;
		}
		SDL_zero(sampler);
		sampler.texture = rays->height_texture;
		sampler.sampler = gpu.nearest_clamp;
		uniforms.first_query = rays->next_query;
		uniforms.query_count = count;
		SDL_BindGPUComputePipeline(pass, rays->pipeline);
		SDL_BindGPUComputeSamplers(pass, 0, &sampler, 1);
		SDL_BindGPUComputeStorageBuffers(pass, 0, rays->buffers, SKY_RAYS_BUFFERS);
		SDL_PushGPUComputeUniformData(commands, 0, &uniforms, sizeof(uniforms));
		SDL_DispatchGPUCompute(pass, (uint32_t)((count + 63) / 64), 1, 1);
		SDL_EndGPUComputePass(pass);
		rays->next_query += count;
	}
	if (rays->next_query < rays->query_count)
	{
		gpu_submit_work(NULL);
		return SKY_RAYS_GPU_WORKING;
	}
	// The last of them: all sent for
	{
		SDL_GPUTransferBufferCreateInfo info;
		SDL_GPUCopyPass *copy;
		SDL_GPUBufferRegion source;
		SDL_GPUTransferBufferLocation destination;

		SDL_zero(info);
		info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
		info.size = (uint32_t)((size_t)rays->query_count * sizeof(float) * SKY_RAYS_RESULT_FLOATS);
		rays->download = SDL_CreateGPUTransferBuffer(gpu.device, &info);
		frame_profile_count(FRAME_GPU_TRANSFERS_MADE, 1);
		if (rays->download == NULL)
		{
			gpu_submit_work(NULL);
			drop_pending(rays);
			return SKY_RAYS_GPU_FAILED;
		}
		copy = SDL_BeginGPUCopyPass(commands);
		SDL_zero(source);
		source.buffer = rays->results;
		source.size = info.size;
		SDL_zero(destination);
		destination.transfer_buffer = rays->download;
		SDL_DownloadFromGPUBuffer(copy, &source, &destination);
		SDL_EndGPUCopyPass(copy);
		gpu_submit_work(&rays->fence);
		if (rays->fence == NULL)
		{
			// (a frame being recorded: this is for between frames)
			drop_pending(rays);
			return SKY_RAYS_GPU_FAILED;
		}
	}
	return SKY_RAYS_GPU_WORKING;
}
