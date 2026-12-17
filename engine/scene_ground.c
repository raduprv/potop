// The ground and water textures the objects' shaders read. See
// scene_uniforms.h (scene_ground_set). Apart from scene_uniforms.c: the
// tools' previews link this alone.

#include "scene_uniforms.h"

#include "gpu.h"
#include "scene_group.h"

static gpu_texture_t *ground_height_texture;
static gpu_texture_t *ground_water_texture;
static gpu_texture_t *ground_stand_in;      // 1x1 R32F, zero
static gpu_texture_t *ground_sky_occlusion;
static gpu_texture_t *ground_sky_layers;
static gpu_texture_t *ground_sky_bounce;
static gpu_texture_t *sky_stand_in;         // 1x1 R8, white (not read: scene sky_occlusion.y 0)

void scene_ground_set(gpu_texture_t *height_texture, gpu_texture_t *water_texture)
{
	ground_height_texture = height_texture;
	ground_water_texture = water_texture;
}

void scene_ground_set_sky_occlusion(gpu_texture_t *sky_occlusion_texture, gpu_texture_t *layers_texture, gpu_texture_t *bounce_texture)
{
	ground_sky_occlusion = sky_occlusion_texture;
	ground_sky_layers = layers_texture;
	ground_sky_bounce = bounce_texture;
}

static gpu_texture_t *sky_texture(gpu_texture_t *texture)
{
	if (texture != NULL)
	{
		return texture;
	}
	if (sky_stand_in == NULL)
	{
		uint8_t white = 255;

		sky_stand_in = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8_UNORM, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (sky_stand_in != NULL)
		{
			gpu_upload_texture(sky_stand_in, 0, 0, 0, 0, 1, 1, &white, 1);
		}
	}
	return sky_stand_in;
}

bool scene_ground_ready(void)
{
	return ground_height_texture != NULL && ground_water_texture != NULL;
}

void scene_ground_bind(gpu_render_pass_t *pass, uint32_t first)
{
	gpu_sampled_texture_t bindings[5];

	if (ground_stand_in == NULL)
	{
		float zero = 0.0f;

		ground_stand_in = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (ground_stand_in != NULL)
		{
			gpu_upload_texture(ground_stand_in, 0, 0, 0, 0, 1, 1, &zero, sizeof(zero));
		}
	}
	bindings[0].texture = scene_ground_ready() ? ground_height_texture : ground_stand_in;
	bindings[0].sampler = gpu.nearest_clamp;
	bindings[1].texture = scene_ground_ready() ? ground_water_texture : ground_stand_in;
	bindings[1].sampler = gpu.nearest_clamp;
	bindings[2].texture = sky_texture(ground_sky_occlusion);
	bindings[2].sampler = gpu.linear_clamp;
	bindings[3].texture = sky_texture(ground_sky_layers);
	bindings[3].sampler = gpu.linear_clamp;
	bindings[4].texture = sky_texture(ground_sky_bounce);
	bindings[4].sampler = gpu.linear_clamp;
	if (bindings[0].texture != NULL && bindings[2].texture != NULL)
	{
		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, first, bindings, 5);
	}
}

void scene_ground_release(void)
{
	if (ground_stand_in != NULL)
	{
		gpu_release_texture(ground_stand_in);
		ground_stand_in = NULL;
	}
	if (sky_stand_in != NULL)
	{
		gpu_release_texture(sky_stand_in);
		sky_stand_in = NULL;
	}
}

void scene_ground_fill_scene_group(gpu_group_t *scene)
{
	if (ground_stand_in == NULL)
	{
		float zero = 0.0f;

		ground_stand_in = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (ground_stand_in != NULL)
		{
			gpu_upload_texture(ground_stand_in, 0, 0, 0, 0, 1, 1, &zero, sizeof(zero));
		}
	}
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_GROUND_HEIGHT, scene_ground_ready() ? ground_height_texture : ground_stand_in,
		gpu.nearest_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_GROUND_WATER, scene_ground_ready() ? ground_water_texture : ground_stand_in,
		gpu.nearest_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_SKY_OCCLUSION, sky_texture(ground_sky_occlusion), gpu.linear_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_SKY_LAYERS, sky_texture(ground_sky_layers), gpu.linear_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_SKY_BOUNCE, sky_texture(ground_sky_bounce), gpu.linear_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_VERTEX, SCENE_VERTEX_TEXTURE_SKY_OCCLUSION, sky_texture(ground_sky_occlusion), gpu.linear_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_VERTEX, SCENE_VERTEX_TEXTURE_SKY_LAYERS, sky_texture(ground_sky_layers), gpu.linear_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_VERTEX, SCENE_VERTEX_TEXTURE_SKY_BOUNCE, sky_texture(ground_sky_bounce), gpu.linear_clamp);
}

void scene_ground_bind_sky(gpu_render_pass_t *pass, uint32_t first)
{
	gpu_sampled_texture_t bindings[4];

	bindings[0].texture = scene_ground_ready() ? ground_height_texture : ground_stand_in;
	bindings[0].sampler = gpu.nearest_clamp;
	bindings[1].texture = sky_texture(ground_sky_occlusion);
	bindings[1].sampler = gpu.linear_clamp;
	bindings[2].texture = sky_texture(ground_sky_layers);
	bindings[2].sampler = gpu.linear_clamp;
	bindings[3].texture = sky_texture(ground_sky_bounce);
	bindings[3].sampler = gpu.linear_clamp;
	if (bindings[0].texture != NULL && bindings[1].texture != NULL)
	{
		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, first, bindings, 4);
	}
}

void scene_ground_bind_sky_vertex(gpu_render_pass_t *pass, uint32_t first)
{
	gpu_sampled_texture_t bindings[2];

	bindings[0].texture = sky_texture(ground_sky_occlusion);
	bindings[0].sampler = gpu.linear_clamp;
	bindings[1].texture = sky_texture(ground_sky_layers);
	bindings[1].sampler = gpu.linear_clamp;
	if (bindings[0].texture != NULL && bindings[1].texture != NULL)
	{
		gpu_pass_textures(pass, GPU_STAGE_VERTEX, first, bindings, 2);
	}
}

void scene_ground_bind_sky_compute(gpu_compute_pass_t *compute, uint32_t first)
{
	gpu_sampled_texture_t bindings[3];

	if (ground_stand_in == NULL)
	{
		float zero = 0.0f;

		ground_stand_in = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (ground_stand_in != NULL)
		{
			gpu_upload_texture(ground_stand_in, 0, 0, 0, 0, 1, 1, &zero, sizeof(zero));
		}
	}
	bindings[0].texture = scene_ground_ready() ? ground_height_texture : ground_stand_in;
	bindings[0].sampler = gpu.nearest_clamp;
	bindings[1].texture = sky_texture(ground_sky_occlusion);
	bindings[1].sampler = gpu.linear_clamp;
	bindings[2].texture = sky_texture(ground_sky_layers);
	bindings[2].sampler = gpu.linear_clamp;
	if (bindings[0].texture != NULL && bindings[1].texture != NULL && bindings[2].texture != NULL)
	{
		gpu_compute_textures(compute, first, bindings, 3);
	}
}

void scene_ground_bind_sky_vertex4(gpu_render_pass_t *pass, uint32_t first, gpu_texture_t *far_shadow)
{
	gpu_sampled_texture_t bindings[4];

	bindings[0].texture = sky_texture(ground_sky_occlusion);
	bindings[0].sampler = gpu.linear_clamp;
	bindings[1].texture = sky_texture(ground_sky_layers);
	bindings[1].sampler = gpu.linear_clamp;
	bindings[2].texture = sky_texture(ground_sky_bounce);
	bindings[2].sampler = gpu.linear_clamp;
	bindings[3].texture = far_shadow;
	bindings[3].sampler = gpu.shadow_compare;
	if (bindings[0].texture != NULL && bindings[1].texture != NULL && bindings[2].texture != NULL && far_shadow != NULL)
	{
		gpu_pass_textures(pass, GPU_STAGE_VERTEX, first, bindings, 4);
	}
}

// (here, not in scene_uniforms.c: the tools link this file alone)
void scene_uniforms_set_look(scene_uniforms_t *scene, mat4_t projection, const float eye[3], const float target[3])
{
	vec3_t eye_point = vec3_make(eye[0], eye[1], eye[2]);
	vec3_t target_point = vec3_make(target[0], target[1], target[2]);
	vec3_t up = vec3_make(0.0f, 1.0f, 0.0f);
	mat4_t view_projection = mat4_multiply(projection, mat4_look_at(eye_point, target_point, up));
	mat4_t relative = mat4_multiply(projection, mat4_look_at(vec3_make(0.0f, 0.0f, 0.0f), vec3_subtract(target_point, eye_point), up));
	mat4_t inverse;

	gpu_clip_matrix(view_projection.m, scene->view_projection);
	mat4_inverse(view_projection, &inverse);
	SDL_memcpy(scene->inverse_view_projection, inverse.m, sizeof(scene->inverse_view_projection));
	gpu_clip_matrix(relative.m, scene->view_projection_relative);
	mat4_inverse(relative, &inverse);
	SDL_memcpy(scene->inverse_view_projection_relative, inverse.m, sizeof(scene->inverse_view_projection_relative));
	SDL_memcpy(scene->eye_position, eye, sizeof(float) * 3);
}
