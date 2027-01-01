// The editor's pictures of the models. See thumbnails.h.

#include "thumbnails.h"

#include <SDL3/SDL.h>

#define PICTURE_TEXELS ((size_t)THUMBNAIL_PIXELS * THUMBNAIL_PIXELS)
#define PICTURE_BYTES (PICTURE_TEXELS * 4)

typedef struct
{
	float sphere[4];
	float unpack_place[4];         // the packed vertices' (object_model.h): the model's
	float unpack_uv[4];
} thumbnail_vertex_uniforms_t;

typedef struct
{
	int32_t alpha_tested;
	int32_t lighting_normals;
	int32_t mode;                  // 0: the color; 1: the normal
	int32_t plant;
} thumbnail_fragment_uniforms_t;

static const SDL_GPUVertexBufferDescription vertex_buffers[2] =
{
	{ 0, OBJECT_MODEL_PACKED_BYTES, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 1, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },  // a plant's data
};
static const SDL_GPUVertexAttribute vertex_attributes[5] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 8 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM, 12 },
	{ 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 16 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
};

static gpu_pipeline_t *make_pipeline(const char *vertex_name, gpu_shader_t *fragment, int buffer_count, int attribute_count)
{
	gpu_shader_t *vertex = gpu_load_shader(vertex_name, 0, 0, 1);
	gpu_pipeline_t *pipeline = NULL;

	if (vertex != NULL && fragment != NULL)
	{
		gpu_pipeline_info_t info;

		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = vertex_buffers;
		info.vertex_buffer_count = buffer_count;
		info.vertex_attributes = vertex_attributes;
		info.vertex_attribute_count = attribute_count;
		info.cull = SDL_GPU_CULLMODE_NONE;
		info.depth_test = true;
		info.depth_write = true;
		info.color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
		pipeline = gpu_make_pipeline(&info, "thumbnails");
	}
	if (vertex != NULL)
	{
		gpu_release_shader(vertex);
	}
	return pipeline;
}

// Made for the first picture asked for (a game without the editor's object
// browser never does); failing, not tried again
static bool maker_ready(thumbnail_maker_t *maker)
{
	gpu_shader_t *fragment;

	if (maker->tried)
	{
		return maker->download != NULL;
	}
	maker->tried = true;
	fragment = gpu_load_shader("thumbnail.frag", 1, 0, 1);
	maker->pipeline = make_pipeline("thumbnail.vert", fragment, 1, 4);
	maker->plant_pipeline = make_pipeline("thumbnail_plant.vert", fragment, 2, 5);
	if (fragment != NULL)
	{
		gpu_release_shader(fragment);
	}
	maker->color_target = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, THUMBNAIL_PIXELS, THUMBNAIL_PIXELS, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	maker->depth_target = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.depth_format, THUMBNAIL_PIXELS, THUMBNAIL_PIXELS, 1, 1,
		SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
	maker->download = gpu_readback_create((uint32_t)(PICTURE_BYTES * 2));
	if (maker->pipeline == NULL || maker->plant_pipeline == NULL || maker->color_target == NULL || maker->depth_target == NULL || maker->download == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Thumbnails: cannot be made (%s); the object browser has none", SDL_GetError());
		thumbnail_maker_destroy(maker);
		maker->tried = true;
		return false;
	}
	return true;
}

void thumbnail_maker_destroy(thumbnail_maker_t *maker)
{
	if (gpu.device != NULL)
	{
		if (maker->pipeline != NULL)
		{
			gpu_release_pipeline(maker->pipeline);
		}
		if (maker->plant_pipeline != NULL)
		{
			gpu_release_pipeline(maker->plant_pipeline);
		}
		if (maker->color_target != NULL)
		{
			gpu_release_texture(maker->color_target);
		}
		if (maker->depth_target != NULL)
		{
			gpu_release_texture(maker->depth_target);
		}
		if (maker->download != NULL)
		{
			gpu_readback_release(maker->download);
		}
	}
	SDL_zerop(maker);
}

// The model's bounding sphere: the center of its box, and the farthest
// vertex from it
static void bounding_sphere(const object_model_t *model, float sphere_out[4])
{
	float minimum[3] = { model->bounds_minimum.x, model->bounds_minimum.y, model->bounds_minimum.z };
	float maximum[3] = { model->bounds_maximum.x, model->bounds_maximum.y, model->bounds_maximum.z };
	float farthest = 0.0f;

	if (model->collision_positions != NULL && model->collision_vertex_count > 0)
	{
		for (int k = 0; k < 3; k++)
		{
			minimum[k] = 1e30f;
			maximum[k] = -1e30f;
		}
		for (int i = 0; i < model->collision_vertex_count; i++)
		{
			for (int k = 0; k < 3; k++)
			{
				minimum[k] = SDL_min(minimum[k], model->collision_positions[3 * i + k]);
				maximum[k] = SDL_max(maximum[k], model->collision_positions[3 * i + k]);
			}
		}
	}
	for (int k = 0; k < 3; k++)
	{
		sphere_out[k] = 0.5f * (minimum[k] + maximum[k]);
	}
	if (model->collision_positions != NULL && model->collision_vertex_count > 0)
	{
		for (int i = 0; i < model->collision_vertex_count; i++)
		{
			float dx = model->collision_positions[3 * i] - sphere_out[0];
			float dy = model->collision_positions[3 * i + 1] - sphere_out[1];
			float dz = model->collision_positions[3 * i + 2] - sphere_out[2];

			farthest = SDL_max(farthest, dx * dx + dy * dy + dz * dz);
		}
		farthest = SDL_sqrtf(farthest);
	}
	else
	{
		float dx = maximum[0] - minimum[0];
		float dy = maximum[1] - minimum[1];
		float dz = maximum[2] - minimum[2];

		farthest = 0.5f * SDL_sqrtf(dx * dx + dy * dy + dz * dz);
	}
	// (all it draws inside too: a plant's hull is only its stems, its
	// foliage reaching past them, a sprawling shrub's far past; the
	// pictures were cut at the hull's sphere. Its drawn box's corners, the
	// farthest a vertex of it can be)
	for (int corner = 0; corner < 8; corner++)
	{
		float x = (corner & 1) ? model->bounds_maximum.x : model->bounds_minimum.x;
		float y = (corner & 2) ? model->bounds_maximum.y : model->bounds_minimum.y;
		float z = (corner & 4) ? model->bounds_maximum.z : model->bounds_minimum.z;
		float dx = x - sphere_out[0];
		float dy = y - sphere_out[1];
		float dz = z - sphere_out[2];
		float distance = SDL_sqrtf(dx * dx + dy * dy + dz * dz);

		// (only when the drawn box is well past the hull: a corner of a box
		// round a round crown is farther than anything in it)
		if (distance > farthest * 1.15f)
		{
			farthest = SDL_max(farthest, distance * 0.92f);
		}
	}
	sphere_out[3] = SDL_max(farthest, 0.01f);
}

// The model's color, then its normals, into pictures_out, straight from the
// GPU
static bool draw_pictures(thumbnail_maker_t *maker, const object_model_t *model, const object_model_place_t *geometry, const float sphere[4],
	uint8_t *pictures_out)
{
	gpu_fence_t *fence = NULL;
	const uint8_t *mapped;

	// The model's buffers may still be on their way up
	gpu_flush_uploads();
	gpu_submit_work(NULL);
	// (between frames; the work's commands, sent below with their fence)
	if (gpu_commands() == NULL)
	{
		return false;
	}
	for (int mode = 0; mode < 2; mode++)
	{
		SDL_GPUColorTargetInfo color;
		SDL_GPUDepthStencilTargetInfo depth;
		gpu_render_pass_t *pass;
		// (from where the caller says its geometry is, or its own buffers)
		gpu_buffer_binding_t vertex_binding = { geometry != NULL ? geometry->vertex_buffer : model->vertex_buffer,
			geometry != NULL ? geometry->vertex_offset : 0 };
		gpu_buffer_binding_t index_binding = { geometry != NULL ? geometry->index_buffer : model->index_buffer,
			geometry != NULL ? geometry->index_offset : 0 };

		if (vertex_binding.buffer == NULL || index_binding.buffer == NULL)
		{
			return false;
		}

		SDL_zero(color);
		color.texture = maker->color_target;
		// The empty parts: nothing covered; no normal
		color.clear_color.r = mode == 0 ? 0.0f : 0.5f;
		color.clear_color.g = mode == 0 ? 0.0f : 0.5f;
		color.clear_color.b = mode == 0 ? 0.0f : 0.5f;
		color.clear_color.a = mode == 0 ? 0.0f : 0.5f;
		color.load_op = SDL_GPU_LOADOP_CLEAR;
		color.store_op = SDL_GPU_STOREOP_STORE;
		SDL_zero(depth);
		depth.texture = maker->depth_target;
		depth.clear_depth = 1.0f;
		depth.load_op = SDL_GPU_LOADOP_CLEAR;
		depth.store_op = SDL_GPU_STOREOP_DONT_CARE;
		depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
		depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
		pass = gpu_pass_begin_described(&color, 1, &depth);
		if (pass == NULL)
		{
			return false;
		}
		if (model->plant)
		{
			gpu_buffer_binding_t plant_bindings[2] = { vertex_binding,
				{ geometry != NULL ? geometry->plant_buffer : model->plant_buffer, geometry != NULL ? geometry->plant_offset : 0 } };

			gpu_pass_pipeline(pass, maker->plant_pipeline);
			gpu_pass_vertex_bindings(pass, 0, plant_bindings, 2);
		}
		else
		{
			gpu_pass_pipeline(pass, maker->pipeline);
			gpu_pass_vertex_bindings(pass, 0, &vertex_binding, 1);
		}
		gpu_pass_index_binding(pass, &index_binding, geometry != NULL ? SDL_GPU_INDEXELEMENTSIZE_32BIT : model->index_size);
		{
			SDL_GPUViewport viewport = { 0.0f, 0.0f, (float)THUMBNAIL_PIXELS, (float)THUMBNAIL_PIXELS, 0.0f, 1.0f };
			thumbnail_vertex_uniforms_t vertex_uniforms;

			SDL_memcpy(vertex_uniforms.sphere, sphere, sizeof(vertex_uniforms.sphere));
			SDL_memcpy(vertex_uniforms.unpack_place, model->unpack_place, sizeof(vertex_uniforms.unpack_place));
			SDL_memcpy(vertex_uniforms.unpack_uv, model->unpack_uv, sizeof(vertex_uniforms.unpack_uv));
			gpu_pass_viewport_of(pass, &viewport);
			for (int k = 0; k < model->material_count; k++)
			{
				const object_material_t *material = &model->materials[k];
				gpu_sampled_texture_t texture_binding = { material->texture, gpu.linear_repeat };
				thumbnail_fragment_uniforms_t fragment_uniforms = { material->alpha_tested ? 1 : 0, material->lighting_normals ? 1 : 0, mode,
					model->plant ? 1 : 0 };

				// (a plant's baked snow: not in the picture)
				if (material->texture == NULL || material->index_count == 0 || material->snow_cover)
				{
					continue;
				}
				gpu_push_block(GPU_STAGE_VERTEX, 0, &vertex_uniforms, sizeof(vertex_uniforms));
				gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, &texture_binding, 1);
				gpu_push_block(GPU_STAGE_FRAGMENT, 0, &fragment_uniforms, sizeof(fragment_uniforms));
				gpu_draw_indexed(pass, (uint32_t)material->index_count, 1, (uint32_t)material->index_offset, 0, 0);
			}
		}
		gpu_pass_end(pass);
		{
			gpu_copy_pass_t *copy = gpu_copy_begin();
			SDL_GPUTextureRegion source;
			SDL_GPUTextureTransferInfo destination;

			SDL_zero(source);
			source.texture = maker->color_target;
			source.w = THUMBNAIL_PIXELS;
			source.h = THUMBNAIL_PIXELS;
			source.d = 1;
			SDL_zero(destination);
			destination.transfer_buffer = maker->download;
			destination.offset = (uint32_t)(PICTURE_BYTES * (size_t)mode);
			gpu_copy_read_texture(copy, &source, &destination);
			gpu_copy_end(copy);
		}
	}
	gpu_submit_work(&fence);
	if (fence == NULL)
	{
		return false;
	}
	gpu_fence_wait(fence);
	gpu_fence_release(fence);
	mapped = gpu_readback_map(maker->download);
	if (mapped == NULL)
	{
		return false;
	}
	SDL_memcpy(pictures_out, mapped, PICTURE_BYTES * 2);
	gpu_readback_unmap(maker->download);
	return true;
}

bool thumbnail_make(thumbnail_maker_t *maker, const object_model_t *model, const object_model_place_t *geometry, uint8_t *rgba_out)
{
	float sphere[4];
	uint8_t *pictures;
	// The light from over the viewer's left shoulder (model axes; the view
	// thumbnail.glsl's VIEW_DIRECTION)
	float light[3] = { 0.15f, 0.85f, 0.75f };
	float light_length = SDL_sqrtf(light[0] * light[0] + light[1] * light[1] + light[2] * light[2]);

	if (!maker_ready(maker))
	{
		return false;
	}
	pictures = SDL_malloc(PICTURE_BYTES * 2);
	if (pictures == NULL)
	{
		return false;
	}
	bounding_sphere(model, sphere);
	if (!draw_pictures(maker, model, geometry, sphere, pictures))
	{
		SDL_free(pictures);
		return false;
	}
	// Lit as the editor's pictures want it: some light all round, the
	// rest from the one side (the leaves' wrapped, as they are drawn)
	for (size_t i = 0; i < PICTURE_TEXELS; i++)
	{
		const uint8_t *albedo = pictures + 4 * i;
		const uint8_t *normal_texel = pictures + PICTURE_BYTES + 4 * i;
		float normal[3];
		float length;
		float facing = 0.0f;
		float lit;

		for (int k = 0; k < 3; k++)
		{
			normal[k] = (float)normal_texel[k] / 127.5f - 1.0f;
		}
		length = SDL_sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
		if (length > 1e-3f)
		{
			facing = (normal[0] * light[0] + normal[1] * light[1] + normal[2] * light[2]) / (length * light_length);
		}
		// (a plant's leaves: written a quarter as long, lit wrapped round)
		lit = length < 0.5f ? 0.55f + 0.6f * (facing * 0.5f + 0.5f) : 0.4f + 0.85f * SDL_max(facing, 0.0f);
		for (int k = 0; k < 3; k++)
		{
			float linear = SDL_powf((float)albedo[k] / 255.0f, 2.2f) * lit;

			rgba_out[4 * i + k] = (uint8_t)SDL_clamp(SDL_powf(linear, 1.0f / 2.2f) * 255.0f + 0.5f, 0.0f, 255.0f);
		}
		rgba_out[4 * i + 3] = albedo[3] >= 128 ? 255 : 0;
	}
	SDL_free(pictures);
	return true;
}
