// The scene block. See scene_uniforms.h.

#include "scene_uniforms.h"

#include "gpu.h"
#include "sky_renderer.h"
#include "terrain_renderer.h"

_Static_assert(sizeof(scene_uniforms_t) == 6 * 16 * 4 + 16 * 27, "scene_uniforms_t must match scene_block in scene.glsl");

static float srgb_to_linear(float value)
{
	return SDL_powf(value, 2.2f);
}

// How much wider (half its width, in the map's texels) a shadow's edge is
// for all of the near map's depth between what casts it and where it falls
// (shadows.glsl, near_shadow_half_width): the map's depth and its texel in
// meters from its matrix, which takes meters to -1..1, the map 0..1 of that;
// the sun's disc 0.0093 its width over its distance, times penumbra
static float near_shadow_widening(const shadow_map_t *map, float penumbra)
{
	const float *matrix = map->light_view_projection.m;
	float across = SDL_sqrtf(matrix[0] * matrix[0] + matrix[4] * matrix[4] + matrix[8] * matrix[8]);
	float deep = SDL_sqrtf(matrix[2] * matrix[2] + matrix[6] * matrix[6] + matrix[10] * matrix[10]);
	float depth_meters = 2.0f / SDL_max(deep, 1e-9f);
	float texel_meters = 2.0f / SDL_max(across * (float)map->size, 1e-9f);

	return 0.5f * 0.0093f * penumbra * depth_meters / SDL_max(texel_meters, 1e-6f);
}

void scene_uniforms_set_camera(scene_uniforms_t *scene, const camera_t *camera)
{
	gpu_clip_matrix(camera->view_projection.m, scene->view_projection);
	gpu_clip_matrix(camera->view_projection_relative.m, scene->view_projection_relative);
	SDL_memcpy(scene->inverse_view_projection_relative, camera->inverse_view_projection_relative.m, sizeof(scene->inverse_view_projection_relative));
	SDL_memcpy(scene->inverse_view_projection, camera->inverse_view_projection.m, sizeof(scene->inverse_view_projection));
	scene->eye_position[0] = camera->eye_position.x;
	scene->eye_position[1] = camera->eye_position.y;
	scene->eye_position[2] = camera->eye_position.z;
}

void scene_uniforms_fill(scene_uniforms_t *scene, const camera_t *camera, const terrain_t *terrain, const render_settings_t *settings,
	const shadow_map_t *far_shadow, const shadow_map_t *near_shadow, float time_seconds)
{
	vec3_t sun = terrain_renderer_sun_direction(settings);
	bool near_used = near_shadow != NULL && near_shadow->size > 0 && far_shadow->size > 0;

	SDL_zerop(scene);
	gpu_clip_matrix(camera->view_projection.m, scene->view_projection);
	gpu_clip_matrix(camera->view_projection_relative.m, scene->view_projection_relative);
	SDL_memcpy(scene->inverse_view_projection_relative, camera->inverse_view_projection_relative.m, sizeof(scene->inverse_view_projection_relative));
	SDL_memcpy(scene->inverse_view_projection, camera->inverse_view_projection.m, sizeof(scene->inverse_view_projection));
	SDL_memcpy(scene->light_view_projection, far_shadow->light_view_projection.m, sizeof(scene->light_view_projection));
	SDL_memcpy(scene->near_light_view_projection,
		near_used ? near_shadow->light_view_projection.m : far_shadow->light_view_projection.m, sizeof(scene->near_light_view_projection));
	scene->eye_position[0] = camera->eye_position.x;
	scene->eye_position[1] = camera->eye_position.y;
	scene->eye_position[2] = camera->eye_position.z;
	scene->time_seconds = time_seconds;
	scene->sun_direction[0] = sun.x;
	scene->sun_direction[1] = sun.y;
	scene->sun_direction[2] = sun.z;
	scene->ambient_intensity = settings->ambient_intensity;
	scene->leaf_light[0] = SDL_max(settings->leaf_through, 0.0f);
	scene->leaf_light[1] = SDL_max(settings->leaf_glow_power, 0.25f);
	scene->leaf_light[2] = SDL_max(settings->leaf_glow, 0.0f);
	scene->leaf_light[3] = SDL_max(settings->crown_shade, 0.0f);
	// (nothing left out: world_render.c sets it while it measures)
	SDL_zero(scene->shader_skip);
	SDL_zero(scene->shadow_quick);
	scene->shadow_quick[0] = settings->leaf_shadow_quick ? 1.0f : 0.0f;
	scene->shadow_quick[1] = settings->impostor_shadow_quick ? 1.0f : 0.0f;
	scene->shadow_quick[2] = settings->terrain_shadow_quick ? 1.0f : 0.0f;
	// (none until who draws tells of one: sky_window_scene)
	SDL_zero(scene->sky_window);
	SDL_zero(scene->sky_window_more);
	SDL_zero(scene->shadow_soft);
	scene->shadow_soft[0] = SDL_clamp(settings->shadow_penumbra, 0.0f, 8.0f);
	scene->shadow_soft[1] = settings->shadow_penumbra_quick ? 1.0f : 0.0f;
	scene_uniforms_set_bounce(scene);
	for (int i = 0; i < 3; i++)
	{
		scene->sun_color[i] = srgb_to_linear(settings->sun_color[i]) * settings->sun_intensity;
		scene->sky_color[i] = srgb_to_linear(settings->sky_color[i]);
		scene->sky_zenith_color[i] = srgb_to_linear(settings->sky_zenith_color[i]);
	}
	scene->fog_density = settings->fog_density;
	scene->fog_parameters[0] = SDL_max(settings->fog_height_meters, 10.0f);
	scene->fog_parameters[1] = 0.0f;   // the stars (the game sets them: daylight.h)
	scene->fog_parameters[2] = 0.0f;   // the hour
	scene->fog_parameters[3] = 0.0f;   // the clouds' dome (the game sets it)
	SDL_zero(scene->twilight);         // the game sets it
	scene->shadow_strength = far_shadow->size > 0 ? settings->shadow_strength : 0.0f;
	scene->shadow_texel_size = far_shadow->size > 0 ? 1.0f / (float)far_shadow->size : 0.0f;
	scene->near_shadow_texel_size = near_used ? 1.0f / (float)near_shadow->size : 0.0f;
	scene->shadow_soft[3] = near_used ? near_shadow_widening(near_shadow, scene->shadow_soft[0]) : 0.0f;
	scene->sky_horizon_drop = sky_horizon_drop(camera, terrain, settings);
	terrain_renderer_cloud_uniforms(settings, time_seconds, scene->cloud_parameters, scene->cloud_motion);
	scene->underwater_color[0] = camera->underwater_color[0];
	scene->underwater_color[1] = camera->underwater_color[1];
	scene->underwater_color[2] = camera->underwater_color[2];
	scene->underwater_color[3] = camera->underwater ? 1.0f : 0.0f;
	scene->underwater_parameters[0] = camera->water_level;
	scene->underwater_parameters[1] = camera->underwater_fog_per_meter;
	scene->underwater_parameters[2] = time_seconds;
}

void scene_uniforms_push(const scene_uniforms_t *scene)
{
	gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_SCENE, scene, sizeof(*scene));
	gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_SCENE, scene, sizeof(*scene));
}

