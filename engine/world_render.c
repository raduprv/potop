// The world drawn (world.h: world_render): the shadow maps, the sky, the
// land, the water, the things on it, the weather, then exposure and tone
// into the swapchain. The application's interface goes over it after.

#include "world.h"

#include <SDL3/SDL.h>

#include "console.h"
#include "gpu.h"
#include "material_map.h"
#include "profile.h"
#include "scene_uniforms.h"
#include "water_gpu.h"

// F8: what the first actor type with a model finds in each navigation
// cell, and every actor's path on top; filled four times a second
static void update_navigation_overlay(world_t *world)
{
	navigation_t *navigation = &world->navigation;
	int type = -1;
	navigation_agent_t agent;

	if (!world->renderer.navigation_overlay || world->elapsed_seconds - world->navigation_overlay_seconds < 0.25)
	{
		return;
	}
	world->navigation_overlay_seconds = world->elapsed_seconds;
	for (int t = 0; t < world->actors.type_count && type < 0; t++)
	{
		if (world->actors.types[t].model >= 0)
		{
			type = t;
		}
	}
	if (type < 0)
	{
		SDL_zero(agent);
		agent.height_meters = 1.0f;
		agent.step_meters = 0.4f;
		agent.maximum_slope = 0.84f;
		agent.wade_depth_meters = 0.3f;
		agent.swim_depth_meters = 0.8f;
		agent.can_swim = true;
		agent.swim_meters_per_second = 1.0f;
	}
	else
	{
		agent = actors_agent(&world->actors, type);
	}
	if (world->navigation_overlay_size != navigation->size)
	{
		SDL_free(world->navigation_overlay);
		world->navigation_overlay = SDL_malloc((size_t)navigation->size * (size_t)navigation->size);
		world->navigation_overlay_size = world->navigation_overlay != NULL ? navigation->size : 0;
		if (world->navigation_overlay == NULL)
		{
			return;
		}
	}
	navigation_fill_overlay(navigation, &world->terrain, &world->water, &agent, world->navigation_overlay);
	// The paths: lines from each moving actor through its waypoints
	for (int i = 0; i < world->actors.count; i++)
	{
		const actor_t *actor = &world->actors.actors[i];
		float from_x = actor->x;
		float from_z = actor->z;

		if (!actor->moving)
		{
			continue;
		}
		for (int k = actor->path_index; k < actor->path_count; k++)
		{
			float to_x = actor->path[k][0];
			float to_z = actor->path[k][1];
			float length = SDL_sqrtf((to_x - from_x) * (to_x - from_x) + (to_z - from_z) * (to_z - from_z));
			int steps = SDL_max((int)(length / (0.5f * NAVIGATION_CELL_METERS)), 1);

			for (int step = 0; step <= steps; step++)
			{
				float amount = (float)step / (float)steps;
				int32_t cell_x = (int32_t)((from_x + (to_x - from_x) * amount) / NAVIGATION_CELL_METERS);
				int32_t cell_z = (int32_t)((from_z + (to_z - from_z) * amount) / NAVIGATION_CELL_METERS);

				if (cell_x >= 0 && cell_z >= 0 && cell_x < navigation->size && cell_z < navigation->size)
				{
					world->navigation_overlay[cell_z * navigation->size + cell_x] = step == steps ? NAVIGATION_OVERLAY_WAYPOINT
						: NAVIGATION_OVERLAY_PATH;
				}
			}
			from_x = to_x;
			from_z = to_z;
		}
	}
	terrain_renderer_upload_navigation(&world->renderer, navigation->size, NAVIGATION_CELL_METERS, world->navigation_overlay);
}

// Color settings are sRGB; shaders work in linear light (same as the
// renderers do)
static float color_to_linear(float value)
{
	return SDL_powf(value, 2.2f);
}

// Is the eye under water? If so, the color and thickness of the water
// around it, for data/shaders/underwater.glsl: the water's deep color lit by
// the sun and the sky, darker the deeper the eye, and murky brown with mud.
static void update_underwater(world_t *world, camera_t *camera)
{
	const water_t *water = &world->water;
	const render_settings_t *render = &world->lit_render;
	int32_t cell_x = (int32_t)SDL_floorf(camera->eye_position.x / water->cell_size_meters + 0.5f);
	int32_t cell_y = (int32_t)SDL_floorf(camera->eye_position.z / water->cell_size_meters + 0.5f);
	int32_t index;
	float depth;
	float level;
	float below;
	float mud;
	float concentration;
	float clarity = SDL_max(render->water_clarity_meters, 0.1f);
	float visibility = SDL_max(render->underwater_visibility_meters, 1.0f);
	vec3_t sun_direction = terrain_renderer_sun_direction(render);
	float light[3];
	float mud_color[3] = { color_to_linear(0.42f), color_to_linear(0.32f), color_to_linear(0.20f) };

	camera->underwater = false;
	if (cell_x < 0 || cell_y < 0 || cell_x >= water->size || cell_y >= water->size)
	{
		return;
	}
	index = cell_y * water->size + cell_x;
	depth = (float)water->depth[index] * TERRAIN_METERS_PER_HEIGHT_UNIT;
	level = (float)world->terrain.heights[index] * TERRAIN_METERS_PER_HEIGHT_UNIT + depth;
	if (depth < 0.1f || camera->eye_position.y > level - 0.02f)
	{
		return;
	}
	camera->underwater = true;
	camera->water_level = level;
	below = level - camera->eye_position.y;
	concentration = water_concentration_at(water, index);
	mud = clamp_float(concentration / 0.04f, 0.0f, 1.0f);
	for (int k = 0; k < 3; k++)
	{
		float sun = color_to_linear(render->sun_color[k]) * render->sun_intensity * SDL_max(sun_direction.y, 0.0f);
		float sky = color_to_linear(render->sky_color[k]) * render->ambient_intensity;

		// Near the surface the water glows in its shallow color; deeper
		// down it slowly turns the deep color and gets a little darker
		float depth_blend = 1.0f - SDL_expf(-below / (clarity * 6.0f));
		float water_color = lerp_float(color_to_linear(render->water_shallow_color[k]), color_to_linear(render->water_deep_color[k]), depth_blend);

		light[k] = (0.9f * sun + 2.0f * sky) * render->underwater_brightness * SDL_expf(-below / (visibility * 0.5f));
		camera->underwater_color[k] = lerp_float(water_color, mud_color[k], mud) * light[k];
	}
	// Things fade to 95% water color at the visibility distance
	camera->underwater_fog_per_meter = 3.0f * (1.0f + mud * 8.0f) / visibility;
}

// What the grass needs of the world (grass.h), as the renderers have it
static void grass_world_of(const world_t *world, const scene_uniforms_t *scene, grass_world_t *grass)
{
	const material_set_t *materials = &world->renderer.materials;

	SDL_zerop(grass);
	grass->height_texture = world->renderer.height_texture;
	grass->water_texture = water_gpu_depth_texture(&world->water);
	grass->flow_texture = water_gpu_flow_texture(&world->water);
	grass->normal_texture = world->renderer.normal_texture;
	grass->surface_texture = world->renderer.surface_texture;
	grass->material_texture = world->renderer.material_texture;
	grass->road_texture = world->renderer.roads.texture;
	SDL_memcpy(grass->road_window, world->renderer.roads.window, sizeof(grass->road_window));
	grass->overlay_texture = world->renderer.overlay_texture;
	grass->variation_texture = materials->variation_texture;
	grass->material_color_array = materials->color_height_array;
	grass->cloud_shadow_texture = clouds_shadow_texture();
	grass->sky_occlusion_texture = world->renderer.sky_occlusion_texture;
	grass->sky_layers_texture = world->renderer.sky_layers_texture;
	grass->scene = scene;
	grass->far_shadow_texture = world->shadow.depth_texture;
	grass->near_shadow_texture = world->near_shadow.size > 0 && world->shadow.size > 0 ? world->near_shadow.depth_texture : world->shadow.depth_texture;
	grass->grass_layer = materials->first_layer[MATERIAL_GRASS];
	for (int i = 0; i < MATERIAL_COUNT; i++)
	{
		grass->material_patches[i][0] = materials->patch_repeats_per_meter[i];
		grass->material_patches[i][1] = materials->patch_strength[i];
		grass->material_patches[i][2] = materials->patch_edge_meters[i];
		grass->material_patches[i][3] = 0.0f;
	}
	grass->grass_macro_repeats_per_meter = materials->macro_repeats_per_meter[MATERIAL_GRASS];
	grass->map_size = world->terrain.size;
	grass->cell_size_meters = world->terrain.cell_size_meters;
	grass->max_height_meters = world->terrain.max_height_meters;
	SDL_memcpy(grass->sun_direction, scene->sun_direction, sizeof(grass->sun_direction));
	grass->wind_uniform = world->objects.wind_uniform;
	grass->mask_buffer = world->grass_mask.buffer;
	grass_mask_window(&world->grass_mask, grass->mask_window);
	if (!world->settings->objects.grass_mask)
	{
		grass->mask_window[3] = 0.0f;
	}
}

// How far into the winter it is (0 none .. 1 its middle), for what the
// winter drove: the snow and the ice on the ground and the water, the rain
// falling as snow. There are no seasons in the engine (to be made again
// another way): never winter, and that code is kept and gets none
static float winter_now(const world_t *world)
{
	(void)world;
	return 0.0f;
}

// Snow on the ground (ground_overlay.h)
static void update_ground_overlay(world_t *world, const scene_uniforms_t *scene)
{
	if (!world->settings->render.ground_overlay)
	{
		// (switched on again: as the season says at once)
		world->ground_overlay.cleared = false;
		world->ground_overlay_seconds = world->elapsed_seconds;
		world->renderer.overlay_texture = NULL;
		return;
	}
	ground_overlay_inputs_t inputs;

	SDL_zero(inputs);
	inputs.normal_texture = world->renderer.normal_texture;
	inputs.sky_texture = world->sky_occlusion.texture != NULL && world->sky_occlusion.map_size == world->terrain.size ? world->sky_occlusion.texture
		: NULL;
	inputs.water_texture = water_gpu_depth_texture(&world->water);
	inputs.map_size = world->terrain.size;
	inputs.cell_size_meters = world->terrain.cell_size_meters;
	inputs.seconds = (float)SDL_max(world->elapsed_seconds - world->ground_overlay_seconds, 0.0);
	inputs.winter = winter_now(world);
	// (as rain_draw has it: snow as soon as the snow's months have begun)
	inputs.snowfall = rain_intensity(&world->rain, &world->settings->render)
		* SDL_min(4.0f * inputs.winter, 1.0f);
	inputs.sun_x = scene->sun_direction[0];
	inputs.sun_z = scene->sun_direction[2];
	inputs.sun_height = scene->sun_direction[1];
	inputs.snow_amount = world->objects.snow_amount;
	world->ground_overlay_seconds = world->elapsed_seconds;
	ground_overlay_update(&world->ground_overlay, &inputs);
	world->renderer.overlay_texture = world->ground_overlay.texture;
}

// The ice on the water (water_ice.h): it grows and melts, the water's
// simulation holds the water still under it, the renderer draws it
static void update_ice(world_t *world)
{
	water_ice_inputs_t inputs;

	if (!world->settings->render.water_ice)
	{
		world->water_iced = false;
		world->water.iced = false;
		if (world->ice.texture != NULL)
		{
			water_ice_release(&world->ice);
		}
		world->ice_seconds = world->elapsed_seconds;
		water_gpu_set_ice(&world->water, NULL);
		world->water_renderer.ice_texture = NULL;
		return;
	}
	SDL_zero(inputs);
	inputs.water_texture = water_gpu_depth_texture(&world->water);
	inputs.flow_texture = water_gpu_flow_texture(&world->water);
	inputs.height_texture = world->renderer.height_texture;
	inputs.map_size = world->terrain.size;
	inputs.seconds = (float)SDL_max(world->elapsed_seconds - world->ice_seconds, 0.0);
	inputs.winter = winter_now(world);
	inputs.snowfall = rain_intensity(&world->rain, &world->settings->render) * SDL_min(4.0f * inputs.winter, 1.0f);
	// Cold enough, all of the water held still: the ice over all of it
	world->water_iced = inputs.winter >= WATER_ICE_HOLDS_WINTER && world->ice.pipeline != NULL;
	world->water.iced = world->water_iced;
	inputs.frozen = world->water_iced;
	world->ice_seconds = world->elapsed_seconds;
	water_ice_update(&world->ice, &inputs);
	water_gpu_set_ice(&world->water, water_ice_texture(&world->ice));
	world->water_renderer.ice_texture = water_ice_texture(&world->ice);
}

// The moon's disc on the sky: how bright its lit part (linear light, white
// albedo), and the faint earthshine on its dark part, of that
#define MOON_DISC_BRIGHTNESS 1.6f
// The light turning this much draws the far shadow map again
#define FAR_SHADOW_FOR_TERRAIN 1u
#define FAR_SHADOW_FOR_OBJECTS 2u
#define FAR_SHADOW_FOR_LIGHT 4u
#define FAR_SHADOW_FOR_CAMERA 8u
// ...and the near map's still layer (world_t's near_shadow_reasons)
#define NEAR_SHADOW_FOR_OBJECTS 1u
#define NEAR_SHADOW_FOR_TERRAIN 4u
#define NEAR_SHADOW_FOR_EROSION 8u
#define NEAR_SHADOW_FOR_FAR 16u

// The far map with a view distance: a square round the camera, the view
// distance plus a step to each side, moved on by whole steps (so its texels
// stay on the same spots of the ground) once the camera is a step from its
// middle: what is seen is always inside it
static void follow_far_shadow_square(world_t *world, const camera_t *camera)
{
	float view = camera->view_distance_meters;
	float extent = (float)world->terrain.size * world->terrain.cell_size_meters;
	float step = SDL_max(0.25f * view, 250.0f);
	float half_side = view + step;
	float center_x = camera->first_person ? camera->eye_position.x : camera->target_x;
	float center_z = camera->first_person ? camera->eye_position.z : camera->target_z;

	// (none, or as big as the map: the whole map, as without one)
	if (view <= 0.0f || 2.0f * half_side >= extent)
	{
		half_side = 0.0f;
	}
	if (half_side != world->far_shadow_half_side)
	{
		world->far_shadow_half_side = half_side;
		world->far_shadow_center_x = SDL_floorf(center_x / step + 0.5f) * step;
		world->far_shadow_center_z = SDL_floorf(center_z / step + 0.5f) * step;
		world->shadow.needs_render = true;
		world->far_shadow_reasons |= FAR_SHADOW_FOR_CAMERA;
		return;
	}
	if (half_side > 0.0f && (SDL_fabsf(center_x - world->far_shadow_center_x) > step || SDL_fabsf(center_z - world->far_shadow_center_z) > step))
	{
		world->far_shadow_center_x = SDL_floorf(center_x / step + 0.5f) * step;
		world->far_shadow_center_z = SDL_floorf(center_z / step + 0.5f) * step;
		world->shadow.needs_render = true;
		world->far_shadow_reasons |= FAR_SHADOW_FOR_CAMERA;
	}
}
#define MOON_EARTHSHINE 0.015f

// The big water's mirror is drawn at this share of the scene's size (the
// ripples bend it anyway)
// (a third: the ripples crumple what it shows, and nobody tells it from
// half; the objects in it take their levels of detail by it too)
#define WATER_MIRROR_SCALE (1.0f / 3.0f)
// Deep water this far from the eye still gives the mirror its plane
#define WATER_MIRROR_REACH_METERS 400.0f
// The water's draws asked of the card (gpu.h's occlusion slots), and how
// long after none of them reached the picture the mirror is still drawn
// (water seen now and then between trunks keeps its mirror)
#define WATER_OCCLUSION_SLOT 0

const char *world_rock_cost_name(int test)
{
	static const char *const left_out[] = { "nothing (as it is)", "the moss, the lichen and the snow", "the crystals", "the sky looked up",
		"the shadows (the clouds', the maps')", "the water looked up", "the decals", "its textures (colour, normal, orm)", "everything: one grey",
		"of the first: the moss on dry land", "of the first: the lichen's round patches", "of the first: all the lichen",
		"of the first: the moss under water" };

	return left_out[SDL_clamp(test, 0, 12)];
}

// (Radu's: what moves farther from the eye than this does not have the
// near shadow map's moving layer drawn again for it; its shadow moves
// when the layer is next drawn for something else, the still layer's
// refresh at the latest)
#define NEAR_MOVING_SHADOW_METERS 200.0f
#define WATER_UNSHOWN_SECONDS 0.5
// (Radu's: far water of fewer pixels than this has the sky alone in it)
#define WATER_PLENTY_PIXELS 1000u
#define WATER_FEW_PIXELS 750u
// (Radu's: night for the mirror, the sun this far under the horizon)
#define WATER_MIRROR_NIGHT_SUN_DEGREES -15.0f
// The puddles' pass mirrors in water (and wet ground) this far from the eye
#define PUDDLE_WATER_METERS 50.0f

// Whether a part of the picture is left out (world.h's render_skip)
static bool skipped(const world_t *world, int part)
{
	return (world->render_skip & (1u << part)) != 0;
}

// The mirror has no blades of grass: its ground, where it is grass, takes
// a blade's color on average over the ground's own. As grass.comp's
// blade_color and grass.vert make a blade's: the ground's grass color
// times the tint; lighter and yellower up to the tip (a quarter more red,
// a fifth more green, less blue, by up to as much as its height: about a
// third of that on average), darker at the root (0.8 to 1: 0.9); a share
// of them dry, mixed 0.65 towards straw. Times render.water_mirror_grass,
// to set by eye what the light on the blades adds
static void mirror_grass_color(world_t *world)
{
	const objects_settings_t *settings = &world->settings->objects;
	static const float tip[3] = { 1.075f, 1.06f, 0.955f };
	static const float straw[3] = { 0.32f, 0.26f, 0.12f };
	float dry = SDL_clamp(settings->grass_dry_share, 0.0f, 1.0f);
	float gain = SDL_clamp(world->lit_render.water_mirror_grass, 0.0f, 4.0f);
	// (the trial scatter's ground has its grass's color already)
	bool grass = settings->grass && !world->grass_hidden && !skipped(world, WORLD_SKIP_GRASS) && !world->scatter_test.on;

	for (int c = 0; c < 3; c++)
	{
		world->renderer.mirror_grass[c] = settings->grass_tint[c] * tip[c] * 0.9f * (1.0f - 0.65f * dry) * gain;
		world->renderer.mirror_grass_dry[c] = straw[c] * tip[c] * 0.9f * 0.65f * dry * gain;
	}
	world->renderer.mirror_grass[3] = grass && gain > 0.0f ? 1.0f : 0.0f;
	world->renderer.mirror_grass_dry[3] = 0.0f;
}

// Whether the near shadow map is off: by hand (the World window, the
// debug setting) or under the clouds (near_shadow_clouded)
static bool near_shadow_is_off(const world_t *world)
{
	return world->near_shadow_off || world->settings->render.debug_near_shadow_off || world->near_shadow_clouded;
}

// Whether the clouds keep the sun off all of the near shadow map's square
// (and a little round it, so the sun's edge coming is seen before it is
// there): less of its light than the settings' near_shadow_cloud_cutoff
// gets through at every one of a grid of points over it (the clouds'
// shadow is soft: a few points tell). Once so, until a tenth more than
// that gets through somewhere, so it does not flicker at the edge (the map
// is drawn again each time it comes back). Not with the
// cutoff 0, nor without the volumetric clouds' shadow map
static bool near_square_clouded(world_t *world, const camera_t *camera)
{
	float cutoff = SDL_clamp(world->settings->render.near_shadow_cloud_cutoff, 0.0f, 0.5f);
	float extent = SDL_max(world->lit_render.near_shadow_meters, 10.0f) * 1.3f;
	vec3_t sun = terrain_renderer_sun_direction(&world->lit_render);
	float towards_sun[3] = { sun.x, sun.y, sun.z };
	float cloud_parameters[4];
	float cloud_motion[3];
	float most = 0.0f;

	world->near_shadow_sun = 1.0f;
	world->sun_through_clouds = 1.0f;
	if (!world->lit_render.volumetric_clouds || world->clouds.failed)
	{
		return false;
	}
	terrain_renderer_cloud_uniforms(&world->lit_render, (float)world->sky_seconds, cloud_parameters, cloud_motion);
	for (int row = 0; row < 5; row++)
	{
		for (int column = 0; column < 5; column++)
		{
			float position[3] =
			{
				camera->target_x + ((float)column / 4.0f - 0.5f) * extent,
				camera->target_height,
				camera->target_z + ((float)row / 4.0f - 0.5f) * extent
			};

			float through = clouds_sun_through(&world->clouds, cloud_parameters, cloud_motion, towards_sun, position);

			most = SDL_max(most, through);
			if (row == 2 && column == 2)
			{
				// (the square's middle: where the eye looks)
				world->sun_through_clouds = through;
			}
		}
	}
	world->near_shadow_sun = most;
	return cutoff > 0.0f && most < (world->near_shadow_clouded ? cutoff * 1.1f : cutoff);
}

// The card chooses this frame's tufts and scattered stones: a step of the one
// beside the same step of the other, each step waited for once for both
// (console: scatter_beside off: one after the other, to compare)
static void choose_scattered(world_t *world, const grass_world_t *grass_world)
{
	bool tufts = world->scatter_test.group_count > 0;
	bool stones = world->scatter_stones.group_count > 0;

	if (!tufts && !stones)
	{
		return;
	}
	// (the frame's uploads go up only after this: the tiles laid, the
	// groups have to be there before the shaders read them)
	gpu_flush_uploads();
	gpu_timer_begin(&world->gpu_timer, GPU_PASS_SCATTER_PLACE);
	if (world->scatters_apart)
	{
		for (int step = 0; step < SCATTER_STEP_COUNT; step++)
		{
			scatter_test_step(&world->scatter_test, grass_world, (scatter_step_t)step);
		}
		for (int step = 0; step < SCATTER_STEP_COUNT; step++)
		{
			scatter_stones_step(&world->scatter_stones, grass_world, (scatter_step_t)step);
		}
	}
	else
	{
		for (int step = 0; step < SCATTER_STEP_COUNT; step++)
		{
			scatter_test_step(&world->scatter_test, grass_world, (scatter_step_t)step);
			gpu_side_by_side(tufts);
			scatter_stones_step(&world->scatter_stones, grass_world, (scatter_step_t)step);
			gpu_side_by_side(false);
		}
	}
	gpu_timer_end(&world->gpu_timer, GPU_PASS_SCATTER_PLACE);
}

static void render_frame(world_t *world, camera_t *camera, const world_render_options_t *options, int pixel_width, int pixel_height)
{
	int scene_width;
	int scene_height;

	uint64_t section_start = SDL_GetPerformanceCounter();
	int64_t chunks_before = world->renderer.uploaded_chunk_count;

	gpu_timer_begin_frame(&world->gpu_timer);
	// (the whole frame: ended by who shows it, after the interface)
	gpu_timer_begin(&world->gpu_timer, GPU_PASS_FRAME);
	// The console's rock_cost all: the stone's shader with each of its parts
	// left out in turn, the rocks' time with it (half a second for the
	// frames drawn before to come back from the card, then a second and a
	// half summed)
	if (world->rock_cost_hunting)
	{
		uint64_t since = SDL_GetTicks() - world->rock_cost_ticks;

		if (!world->rock_cost_settled && since >= 500)
		{
			gpu_timer_reset(&world->gpu_timer);
			world->rock_cost_settled = true;
		}
		else if (world->rock_cost_settled && since >= 2000)
		{
			world->rock_cost_results[world->rock_cost_test] = gpu_timer_average(&world->gpu_timer, GPU_PASS_ROCKS);
			world->rock_cost_settled = false;
			world->rock_cost_ticks = SDL_GetTicks();
			if (world->rock_cost_test < 12)
			{
				world->rock_cost_test++;
			}
			else
			{
				SDL_Log("rock_cost all: the rocks' milliseconds a frame (gpu_times' rocks), the stone's shader leaving out:");
				for (int test = 0; test <= 12; test++)
				{
					SDL_Log("  %d  %6.3f  %+7.3f  %s", test, world->rock_cost_results[test], world->rock_cost_results[test] - world->rock_cost_results[0],
						world_rock_cost_name(test));
				}
				world->rock_cost_test = 0;
				world->rock_cost_hunting = false;
			}
		}
	}
	// Whether the water drawn a few frames ago reached the picture, by the
	// card's own word (the water's mirror is not drawn for water behind
	// trees and houses, which the boxes asked of the depth pyramid cannot
	// tell). No answer for a frame (the water not drawn in it, the answer
	// not there yet) counts as shown: the mirror is there the moment the
	// water is drawn again
	{
		bool known[GPU_OCCLUSION_SLOTS];
		uint32_t pixels[GPU_OCCLUSION_SLOTS];

		world->water_asked = gpu_occlusion_begin_frame(known, pixels);
		if (world->water_asked && known[WATER_OCCLUSION_SLOT])
		{
			world->water_pixels = pixels[WATER_OCCLUSION_SLOT];
		}
		// (enough from WATER_PLENTY_PIXELS up; too little once under
		// WATER_FEW_PIXELS for WATER_UNSHOWN_SECONDS: not on and off at the edge)
		if (!world->water_asked || !known[WATER_OCCLUSION_SLOT] || pixels[WATER_OCCLUSION_SLOT] >= WATER_PLENTY_PIXELS
			|| (world->water_plenty && pixels[WATER_OCCLUSION_SLOT] >= WATER_FEW_PIXELS))
		{
			world->water_shown_seconds = world->elapsed_seconds;
		}
		world->water_plenty = world->elapsed_seconds - world->water_shown_seconds < WATER_UNSHOWN_SECONDS;
	}
	// The card's rays, where it has them: the rays' scene and the fine
	// window of the sky's light on from the first frame (Radu's; the
	// console's rays off, sky_window off)
	if (!world->rays_started)
	{
		world->rays_started = true;
		if (gpu_rays_available())
		{
			world->ray_scene.on = true;
			// (and the local lights' shadows by them: the console's light_shadows off)
			world->light_shadows = true;
			world->ray_scene.reach_meters = world->ray_scene.reach_meters > 0.0f ? world->ray_scene.reach_meters : 150.0f;
			world->sky_window.on = true;
		}
	}
	terrain_update_chunk_bounds(&world->terrain);
	frame_profile_end(FRAME_CHUNK_BOUNDS, section_start);
	objects_follow_terrain(&world->objects, &world->terrain);
	{
		uint64_t water_start = SDL_GetPerformanceCounter();

		objects_follow_water(&world->objects, &world->terrain, &world->water);
		frame_profile_end(FRAME_FOLLOW_WATER, water_start);
	}
	frame_profile_end(FRAME_OBJECTS_FOLLOW, section_start);
	trace_mark("objects follow the ground and the water");
	// Where the grass thins away round what stands (before the moved
	// objects' marks are taken by the shadows)
	if (world->settings->objects.grass && world->settings->objects.grass_mask)
	{
		grass_mask_update(&world->grass_mask, &world->objects, camera->eye_position.x, camera->eye_position.z);
		trace_mark("the grass's mask");
	}
	section_start = SDL_GetPerformanceCounter();
	// The areas that block paths (a locked gate), as they are now
	if (!world->navigation_off)
	{
		navigation_blocker_t blockers[NAVIGATION_BLOCKERS_MAX];
		int blocker_count = 0;

		for (int i = 0; i < world->areas.count && blocker_count < NAVIGATION_BLOCKERS_MAX; i++)
		{
			const area_t *area = &world->areas.areas[i];

			if (area->blocks != 0)
			{
				navigation_blocker_t *blocker = &blockers[blocker_count++];

				SDL_zerop(blocker);
				blocker->x = area->x;
				blocker->z = area->z;
				blocker->half_width_meters = area->half_width_meters;
				blocker->half_depth_meters = area->half_depth_meters;
				blocker->yaw_radians = area->yaw_radians;
				blocker->groups = area->blocks;
			}
		}
		navigation_set_blockers(&world->navigation, blockers, blocker_count);
		// Before the upload, which clears the terrain's change flags
		navigation_set_detail(&world->navigation, camera->first_person ? camera->eye_position.x : camera->target_x,
			camera->first_person ? camera->eye_position.z : camera->target_z, world->settings->simulation.navigation_detail_meters);
		navigation_update(&world->navigation, &world->terrain, &world->objects, world->elapsed_seconds);
		update_navigation_overlay(world);
	}
	frame_profile_end(FRAME_NAVIGATION, section_start);
	trace_mark("paths follow the map");
	section_start = SDL_GetPerformanceCounter();
	// (a flood takes the cover away, silt buries it)
	{
		uint64_t part_start = SDL_GetPerformanceCounter();

		material_map_clear_flooded_cover(&world->terrain, &world->water,
			world->soils->silt_visible_millimeters * 0.001f * (float)TERRAIN_HEIGHT_UNITS_PER_METER);
		frame_profile_end(FRAME_FLOODED_COVER, part_start);
		terrain_renderer_upload(&world->renderer, &world->terrain, &world->water, world->soils, camera, &world->lit_render,
			world->elapsed_seconds);
		part_start = SDL_GetPerformanceCounter();
		terrain_renderer_upload_tiles(&world->renderer, &world->water);
		frame_profile_end(FRAME_TERRAIN_TILES, part_start);
	}
	frame_profile_end(FRAME_TERRAIN_UPLOAD, section_start);
	trace_mark("terrain textures and chunks");
	frame_profile_count(FRAME_CHUNK_UPLOADS, (int32_t)(world->renderer.uploaded_chunk_count - chunks_before));
	section_start = SDL_GetPerformanceCounter();
	// The objects shown or hidden (the World window): their shadows go too
	{
		if (world->objects.hidden != world->objects_were_hidden)
		{
			world->objects_were_hidden = world->objects.hidden;
			world->objects.far_shadow_dirty = true;
			world->objects.near_shadow_dirty = true;
		}
	}
	// Objects and the ground changing: the near map (see below); the far one
	// only in the editor (far_shadow_follows_edits), else it follows the
	// light alone
	if (world->objects.far_shadow_dirty || world->objects.near_shadow_dirty)
	{
		world->near_shadow_reasons |= NEAR_SHADOW_FOR_OBJECTS;
	}
	if (world->objects.far_shadow_dirty)
	{
		world->near_shadow.needs_render = true;
		world->shadow.needs_render = world->shadow.needs_render || world->far_shadow_follows_edits;
		world->far_shadow_reasons |= world->far_shadow_follows_edits ? FAR_SHADOW_FOR_OBJECTS : 0u;
		// (what is in the far map told again when it is next drawn: the list
		// kept has the objects as they were, those gone, none of the new)
		world->far_list_kept = false;
		world->objects.far_shadow_dirty = false;
	}
	if (world->objects.near_shadow_dirty)
	{
		// Grass and such only show in the near map
		world->near_shadow.needs_render = true;
		world->objects.near_shadow_dirty = false;
	}
	// (actors are only in the near map's moving layer: below)
	if (world->terrain.shadow_dirty)
	{
		world->shadow.needs_render = world->shadow.needs_render || world->far_shadow_follows_edits;
		world->far_shadow_reasons |= world->far_shadow_follows_edits ? FAR_SHADOW_FOR_TERRAIN : 0u;
		// (what stands on it went up or down with it)
		world->far_list_kept = false;
		world->near_shadow.needs_render = true;
		world->near_shadow_reasons |= NEAR_SHADOW_FOR_TERRAIN;
		world->terrain.shadow_dirty = false;
	}
	// The light turned (the sun along its path, the moon taking over at
	// night): the far map again
	{
		vec3_t light = terrain_renderer_sun_direction(&world->lit_render);

		if (vec3_dot(light, world->far_shadow_light) < SDL_cosf(SDL_max(world->settings->render.far_shadow_turn_degrees, 0.01f) * SDL_PI_F / 180.0f))
		{
			world->shadow.needs_render = true;
			world->far_shadow_reasons |= FAR_SHADOW_FOR_LIGHT;
		}
	}
	follow_far_shadow_square(world, camera);
	// Erosion: only the near map, and only if the ground changed in its
	// square
	if (world->terrain.eroded_shadow_pending)
	{
		const int32_t *rectangle = world->terrain.eroded_rectangle;
		float cell = world->terrain.cell_size_meters;
		float half = 0.5f * world->near_shadow.extent_meters;

		if (world->near_shadow.size > 0 && world->terrain.eroded_rectangle_valid
			&& (float)(rectangle[2] + 1) * cell >= world->near_shadow.center.x - half && (float)rectangle[0] * cell <= world->near_shadow.center.x + half
			&& (float)(rectangle[3] + 1) * cell >= world->near_shadow.center.z - half && (float)rectangle[1] * cell <= world->near_shadow.center.z + half)
		{
			world->near_shadow.needs_render = true;
			world->near_shadow_reasons |= NEAR_SHADOW_FOR_EROSION;
		}
		world->terrain.eroded_shadow_pending = false;
		world->terrain.eroded_rectangle_valid = false;
	}

	// The sky's occlusion: worked out a few directions a frame when asked
	// (U), or when the map has none, whether it is drawn with or not (the
	// snow goes by it, the game asks it where it is dark or covered)
	if (!world->sky_occlusion.ready && !world->sky_occlusion.working
		&& !world->sky_occlusion.given_up)
	{
		world->sky_occlusion.requested = true;
	}
	if (world->sky_occlusion.map_size != 0 && world->sky_occlusion.map_size != world->terrain.size)
	{
		sky_occlusion_forget(&world->sky_occlusion, true);
	}
	if (world->sky_occlusion.requested || world->sky_occlusion.working)
	{
		sky_occlusion_step(&world->sky_occlusion, &world->terrain, &world->objects, &world->lit_render, world->renderer.height_texture,
			world->renderer.vertex_buffer, world->renderer.index_buffer, world->renderer.index_count);
		// (it draws with the far shadow pass's lists, its own objects in
		// them now: the ones kept for the far map are gone)
		world->far_list_kept = false;
	}

	// The sun does not move, so the shadow map only changes with the
	// terrain; while the terrain keeps changing (a brush held down) it is
	// redrawn at most every shadow_update_interval_seconds
	// (a map switched back on: drawn again, it was left as it was)
	{
		bool far_off = world->far_shadow_off || world->settings->render.debug_far_shadow_off;
		bool near_off;

		world->near_shadow_clouded = near_square_clouded(world, camera);
		near_off = near_shadow_is_off(world);

		if (world->shadows_were_off[0] && !far_off)
		{
			world->shadow.needs_render = true;
		}
		if (world->shadows_were_off[1] && !near_off)
		{
			world->near_shadow.needs_render = true;
		}
		// (its texels pinned to the ground or not, switched: drawn again)
		if (world->far_shadow_was_pinned != world->settings->render.far_shadow_pinned)
		{
			world->far_shadow_was_pinned = world->settings->render.far_shadow_pinned;
			world->shadow.needs_render = true;
		}
		// (its plants switched on or off: drawn again)
		if (world->far_shadow_had_plants != !world->settings->render.debug_far_shadow_no_plants)
		{
			world->far_shadow_had_plants = !world->settings->render.debug_far_shadow_no_plants;
			world->shadow.needs_render = true;
		}
		world->shadows_were_off[0] = far_off;
		world->shadows_were_off[1] = near_off;
	}
	// (the turning ones, a windmill's sails, to where the clock has them)
	objects_update_spin(&world->objects, world->elapsed_seconds);
	// (drawn again every so often, asked for: to see what it costs)
	if (world->settings->render.debug_far_shadow_every_seconds > 0.0f
		&& world->elapsed_seconds - world->last_shadow_render_seconds >= (double)world->settings->render.debug_far_shadow_every_seconds)
	{
		world->shadow.needs_render = true;
	}
	// Over several frames, into a map of its own (far_shadow_draw_seconds):
	// the terrain the first frame, then a part of the objects' draws a
	// frame, and the map taken when all are made. Begun whenever the one
	// before is done and the sun has moved at all, or something asked
	// (not the first time: there is nothing to use meanwhile)
	// Its part of a frame comes after the near map's, below, and not in a
	// frame in which that did one of its heavier things (near_busy): the
	// two maps' work is not to fall into the same frame
	bool far_spread = world->settings->render.far_shadow_draw_seconds > 0.0f && world->shadow.size > 0 && world->last_shadow_render_seconds != 0.0
		&& !(world->far_shadow_off || world->settings->render.debug_far_shadow_off);
	bool near_busy = false;
	// The work done in the background over several frames takes turns
	// (render.background_turns): a frame the far map's part, the next the
	// clouds' (their dome's passes, their shadow map's rows), the next the
	// near map's still layer's, so no frame carries two of them. Each
	// measures what it owes by the clock, and makes up at its turn for the
	// frames it sat out. Not the near map's moving layer: that follows
	// what is seen
	bool in_turns = world->settings->render.background_turns;
	bool far_turn;
	bool near_turn;

	world->background_turn = (world->background_turn + 1u) % 3u;
	far_turn = !in_turns || world->background_turn == 0u;
	near_turn = !in_turns || world->background_turn == 2u;
	world->clouds_work = !in_turns ? CLOUDS_WORK_EVERY_FRAME : (world->background_turn == 1u ? CLOUDS_WORK_THIS_TURN : CLOUDS_WORK_NOT_NOW);
	// (the stutters' hunt: the clouds' work left out)
	if ((world->background_skip & (1u << WORLD_HUNT_CLOUD_WORK)) != 0u)
	{
		world->clouds_work = CLOUDS_WORK_NOT_NOW;
	}

	if (far_spread)
	{
		// (below)
	}
	else if (world->shadow.needs_render && !(world->far_shadow_off || world->settings->render.debug_far_shadow_off)
		&& (world->elapsed_seconds - world->last_shadow_render_seconds >= world->lit_render.shadow_update_interval_seconds
			|| world->last_shadow_render_seconds == 0.0))
	{
		world->last_shadow_render_seconds = SDL_max(world->elapsed_seconds, 1e-6);
		// (the far pass's lists are this drawing's: not the ones kept)
		world->far_list_kept = false;
		world->far_shadow_light = terrain_renderer_sun_direction(&world->lit_render);
		world->objects.far_shadow_small_meters = SDL_max(world->settings->render.far_shadow_least_meters, 0.0f);
		world->objects.far_shadow_impostor_meters = world->settings->render.far_shadow_impostor_meters;
		world->objects.far_shadow_eye = camera->eye_position;
		world->objects.far_shadow_limited = false;
		frame_profile_count(FRAME_SHADOW_REDRAWS, 1);
		frame_profile_count(FRAME_FAR_SHADOW_FOR_TERRAIN, (world->far_shadow_reasons & FAR_SHADOW_FOR_TERRAIN) != 0u);
		frame_profile_count(FRAME_FAR_SHADOW_FOR_OBJECTS, (world->far_shadow_reasons & FAR_SHADOW_FOR_OBJECTS) != 0u);
		frame_profile_count(FRAME_FAR_SHADOW_FOR_LIGHT, (world->far_shadow_reasons & FAR_SHADOW_FOR_LIGHT) != 0u);
		frame_profile_count(FRAME_FAR_SHADOW_FOR_CAMERA, (world->far_shadow_reasons & FAR_SHADOW_FOR_CAMERA) != 0u);
		world->far_shadow_reasons = 0u;
		if (world->settings->render.far_shadow_pinned)
		{
			shadow_map_update_projection_pinned(&world->shadow, &world->terrain, terrain_renderer_sun_direction(&world->lit_render),
				world->far_shadow_center_x, world->far_shadow_center_z, world->far_shadow_half_side);
		}
		else
		{
			shadow_map_update_projection_around(&world->shadow, &world->terrain, terrain_renderer_sun_direction(&world->lit_render),
				world->far_shadow_center_x, world->far_shadow_center_z, world->far_shadow_half_side);
		}
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_SHADOW);
		world->objects.far_shadow_no_plants = world->settings->render.debug_far_shadow_no_plants;
		objects_prepare_shadow(&world->objects, &world->shadow, NULL);
		world->objects.far_shadow_no_plants = false;
		{
			gpu_render_pass_t *pass = shadow_map_begin(&world->shadow);

			if (pass != NULL)
			{
				// The level of detail whose cells are about a texel: finer
				// only multiplies the triangles (a big map's whole terrain
				// at full detail took hundreds of milliseconds)
				int level = 0;
				float texel_meters = world->shadow.extent_meters / (float)SDL_max(world->shadow.size, 1);

				while (level < TERRAIN_LOD_LEVEL_COUNT - 1 && (float)(2 << level) * world->terrain.cell_size_meters <= texel_meters)
				{
					level++;
				}
				shadow_map_render_terrain(&world->shadow, pass, &world->terrain, world->renderer.vertex_buffer, world->renderer.index_buffer,
					world->renderer.lod_index_count[level], world->renderer.lod_index_offset[level], world->renderer.height_texture,
					world->far_shadow_half_side > 0.0f);
				objects_render_shadow(&world->objects, pass);
				shadow_map_end(&world->shadow, pass);
			}
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_SHADOW);
		// The near map shares the far one's view: redo it too
		world->near_shadow.needs_render = true;
		world->near_shadow_reasons |= NEAR_SHADOW_FOR_FAR;
		world->last_near_shadow_render_seconds = 0.0;
	}

	// The near cascade follows the camera's target, in two layers. The still
	// one (the terrain, what stands) is drawn again when the target has
	// moved a sixth of the square (the shadows near its edge fade into the
	// far map anyway), or when something changed (as often as the far map).
	// The moving one (loose objects falling or floating, the actors) goes
	// over a copy of it each frame something moves: a stone's shadow falls
	// with it, a bear's walks with it, the forest is not drawn again
	if (world->near_shadow.size > 0 && world->shadow.size > 0 && !near_shadow_is_off(world))
	{
		vec3_t target = vec3_make(camera->target_x, camera->target_height, camera->target_z);
		float extent = SDL_max(world->lit_render.near_shadow_meters, 10.0f);
		float moved_x = target.x - world->near_shadow.center.x;
		float moved_z = target.z - world->near_shadow.center.z;
		bool moved = moved_x * moved_x + moved_z * moved_z > (extent / 6.0f) * (extent / 6.0f) || world->near_shadow.extent_meters != extent;
		bool changed = world->near_shadow.needs_render
			&& (world->elapsed_seconds - world->last_near_shadow_render_seconds >= world->lit_render.shadow_update_interval_seconds
				|| world->last_near_shadow_render_seconds == 0.0);
		// Actors in the square move all the time: their shadows follow at
		// their own pace (0: every frame)
		bool actors_moved = !options->paused && world->elapsed_seconds - world->last_moving_shadow_render_seconds
			>= world->lit_render.actor_shadow_update_seconds && actors_any_near(&world->actors, target.x, target.z, extent * 0.75f);
		// Breakable buildings' pieces moving (a collapse): at their own pace
		bool wrecks_moved = world->objects.wreck_shadows
			&& world->elapsed_seconds - world->last_wreck_shadow_render_seconds >= world->lit_render.wreck_shadow_update_seconds;
		// The still layer over several frames (the settings'
		// near_shadow_draw_seconds), into a layer of its own: begun when
		// it is to be drawn again, a part of the objects' draws each frame
		// after, then taken for the map's (and the moving layer drawn
		// again whole over it, with the new matrices)
		float draw_seconds = world->settings->render.near_shadow_draw_seconds;
		bool spread = draw_seconds > 0.0f;
		bool still_taken = false;
		// (spread over frames: begun, and gone on with, at its turn)
		bool still_again = (moved || changed) && !(spread && world->near_still_drawing) && (!spread || near_turn);
		bool moving_again;

		// (the still layer: begun, or its part of this frame where it is
		// spread over several; the moving one timed apart, below)
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_NEAR_SHADOW);

		if (!spread)
		{
			world->near_still_drawing = false;
		}
		if (world->near_still_drawing)
		{
			// (the objects' tables made again meanwhile: what was chosen
			// cannot be drawn any more. From the start, the next frame)
			if (world->near_still_tables_serial != objects_shadow_still_serial(&world->objects))
			{
				world->near_still_drawing = false;
				world->near_shadow.needs_render = true;
			}
			// (its part at its turn: what the clock says it owes by then)
			else if (near_turn)
			{
				double share = (world->elapsed_seconds - world->near_still_began_seconds) / (double)draw_seconds;
				// (how many there are is known after the first part: a few)
				int wanted = world->near_still_draws_total > 0 ? (int)SDL_ceil(share * (double)world->near_still_draws_total) : 4;
				int count = SDL_max(wanted - world->near_still_draws_made, 1);
				bool drawn = world->near_still_copy_began_seconds != 0.0;
				bool copied = false;

				if (!drawn)
				{
					gpu_render_pass_t *pass = shadow_map_begin_next_still(&world->near_shadow, &world->near_still_view, false);

					if (pass != NULL)
					{
						// The plants: all their draws, in the strips of the map
						// that are due by now (whole strips: not all the
						// plants' vertices every frame)
						uint32_t size = (uint32_t)world->near_shadow.size;
						uint32_t strips = (uint32_t)SDL_clamp(world->settings->render.near_shadow_plant_strips, 1, 1024);
						uint32_t strip_rows = SDL_max(size / strips, 1u);
						uint32_t wanted_rows = share >= 1.0 ? size : SDL_min((uint32_t)(SDL_max(share, 0.0) * (double)strips) * strip_rows, size);

						world->near_still_draws_total = objects_render_shadow_still(&world->objects, pass, world->near_still_draws_made, count);
						if (wanted_rows > world->near_still_plant_rows)
						{
							SDL_Rect strip = { 0, (int)world->near_still_plant_rows, (int)size, (int)(wanted_rows - world->near_still_plant_rows) };

							gpu_pass_scissor_of(pass, &strip);
							frame_profile_count(FRAME_NEAR_STILL_PLANT_DRAWS, objects_render_shadow_still_plants(&world->objects, pass));
							near_busy = true;
							world->near_still_plant_rows = wanted_rows;
						}
						gpu_pass_end(pass);
						frame_profile_count(FRAME_NEAR_STILL_DRAWS, SDL_min(count, SDL_max(world->near_still_draws_total - world->near_still_draws_made, 0)));
						world->near_still_draws_made += count;
					}
					if (pass == NULL || (world->near_still_draws_made >= world->near_still_draws_total
						&& world->near_still_plant_rows >= (uint32_t)world->near_shadow.size))
					{
						// (all drawn: taken the next frame)
						world->near_still_copy_began_seconds = SDL_max(world->elapsed_seconds, 1e-6);
					}
				}
				else
				{
					// (all drawn the frame before: taken now. The map is
					// copied from it whole when the moving layer next goes
					// over it, some 64 MB between two textures on the GPU,
					// once a layer: it used to be copied a few rows a frame
					// into a map of its own, for a hitch that was the
					// foliage's fill, not the copy's)
					copied = true;
				}
				if (copied)
				{
					shadow_map_take_next_still(&world->near_shadow, &world->near_still_view);
					world->near_still_drawing = false;
					still_taken = true;
					near_busy = true;
					frame_profile_count(FRAME_NEAR_STILL_TAKEN, 1);
				}
			}
		}
		// (what moved off the map has no shadow on it: forgotten)
		objects_moved_shadows_on_map(&world->objects, &world->near_shadow, camera->eye_position.x, camera->eye_position.z,
			NEAR_MOVING_SHADOW_METERS);
		moving_again = still_again || still_taken || world->objects.moving_shadows || world->objects.marked_shadows
			|| world->actors.shadow_dirty || actors_moved || wrecks_moved;

		if (still_again)
		{
			gpu_render_pass_t *pass;

			world->last_near_shadow_render_seconds = SDL_max(world->elapsed_seconds, 1e-6);
			frame_profile_count(FRAME_NEAR_SHADOW_REDRAWS, 1);
			// (why: for a stutter's line)
			frame_profile_count(FRAME_NEAR_SHADOW_FOR_OBJECTS, (world->near_shadow_reasons & NEAR_SHADOW_FOR_OBJECTS) != 0u);
			frame_profile_count(FRAME_NEAR_SHADOW_FOR_TERRAIN, (world->near_shadow_reasons & NEAR_SHADOW_FOR_TERRAIN) != 0u);
			frame_profile_count(FRAME_NEAR_SHADOW_FOR_EROSION, (world->near_shadow_reasons & NEAR_SHADOW_FOR_EROSION) != 0u);
			frame_profile_count(FRAME_NEAR_SHADOW_FOR_FAR, (world->near_shadow_reasons & NEAR_SHADOW_FOR_FAR) != 0u);
			frame_profile_count(FRAME_NEAR_SHADOW_FOR_LIGHT, (world->near_shadow_reasons & NEAR_SHADOW_FOR_LIGHT) != 0u);
			frame_profile_count(FRAME_NEAR_SHADOW_FOR_CAMERA, moved);
			frame_profile_count(FRAME_NEAR_SHADOW_FOR_OTHER, !moved && world->near_shadow_reasons == 0u);
			world->near_shadow_reasons = 0u;
			// The near map looks from where the sun is now (as of the
			// day's last step: world_settings.c), not from where it was
			// when the far map was last drawn: that one follows the sun
			// by degrees, and the near one, drawn again at every step,
			// came out the same until it did. The far map's own view,
			// worked out again for this light (a copy: the far map itself
			// stays as it was drawn)
			{
				shadow_map_t sunward = world->shadow;
				render_settings_t stepped = world->lit_render;

				stepped.sun_azimuth_degrees = world->drawn_sun_azimuth;
				stepped.sun_elevation_degrees = world->drawn_sun_elevation;
				shadow_map_update_projection_around(&sunward, &world->terrain, terrain_renderer_sun_direction(&stepped),
					world->far_shadow_center_x, world->far_shadow_center_z, world->far_shadow_half_side);
				if (spread)
				{
					// (the map as it will be; the one in use stays as it is)
					world->near_still_view = world->near_shadow;
					shadow_map_update_near_projection(&world->near_still_view, &sunward, target, extent);
				}
				else
				{
					shadow_map_update_near_projection(&world->near_shadow, &sunward, target, extent);
				}
			}
			if (spread)
			{
				// This frame: the objects chosen, the layer cleared, the
				// ground drawn. The objects' draws from the next frame on
				if (objects_prepare_shadow_still(&world->objects, &world->near_still_view, camera))
				{
					pass = shadow_map_begin_next_still(&world->near_shadow, &world->near_still_view, true);
					if (pass != NULL)
					{
						shadow_map_render_terrain(&world->near_still_view, pass, &world->terrain, world->renderer.vertex_buffer,
							world->renderer.index_buffer, world->renderer.index_count, 0, world->renderer.height_texture, true);
						gpu_pass_end(pass);
						world->near_still_drawing = true;
						world->near_still_draws_made = 0;
						world->near_still_draws_total = 0;
						world->near_still_copy_began_seconds = 0.0;
						world->near_still_plant_rows = 0;
						world->near_still_began_seconds = world->elapsed_seconds;
						world->near_still_tables_serial = objects_shadow_still_serial(&world->objects);
						world->near_shadow.needs_render = false;
						frame_profile_count(FRAME_NEAR_STILL_BEGUN, 1);
						near_busy = true;
					}
				}
				else
				{
					// (not now: asked again the next frame)
					world->near_shadow.needs_render = true;
					world->last_near_shadow_render_seconds = 0.0;
				}
				// (the map in use is as it was: its moving layer too, not
				// drawn again for the still one's beginning; it was, whole,
				// in every frame a spread still layer began)
				still_again = false;
				moving_again = still_taken || world->objects.moving_shadows || world->objects.marked_shadows || world->actors.shadow_dirty
					|| actors_moved || wrecks_moved;
			}
			else
			{
				objects_prepare_shadow_layer(&world->objects, &world->near_shadow, camera, OBJECTS_SHADOW_STILL);
				pass = shadow_map_begin_still(&world->near_shadow);
				if (pass != NULL)
				{
					shadow_map_render_terrain(&world->near_shadow, pass, &world->terrain, world->renderer.vertex_buffer,
						world->renderer.index_buffer, world->renderer.index_count, 0, world->renderer.height_texture, true);
					objects_render_shadow(&world->objects, pass);
					shadow_map_end(&world->near_shadow, pass);
				}
			}
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_NEAR_SHADOW);
		if (moving_again)
		{
			gpu_render_pass_t *pass;

			gpu_timer_begin(&world->gpu_timer, GPU_PASS_NEAR_MOVING);
			world->moving_shadow_frames++;
			world->moving_shadow_why[0] += still_again || still_taken ? 1 : 0;
			world->moving_shadow_why[1] += world->objects.moving_shadows ? 1 : 0;
			world->moving_shadow_why[2] += world->objects.marked_shadows ? 1 : 0;
			world->moving_shadow_why[3] += world->actors.shadow_dirty || actors_moved ? 1 : 0;
			world->moving_shadow_why[4] += wrecks_moved ? 1 : 0;
			// The still layer copied in again only round what moves: the
			// actors, the objects moved without the physics (marked);
			// anything else that moved (a loose object falling, floating) is
			// not marked: the whole of it then, as when it was drawn again
			bool whole = still_again || still_taken || world->objects.moving_shadows || wrecks_moved;

			world->last_moving_shadow_render_seconds = SDL_max(world->elapsed_seconds, 1e-6);
			world->objects.moving_shadows = false;
			// (drawn whole: the pieces where they are now, whatever asked)
			if (whole)
			{
				world->last_wreck_shadow_render_seconds = SDL_max(world->elapsed_seconds, 1e-6);
				world->objects.wreck_shadows = false;
			}
			world->actors.shadow_dirty = false;
			frame_profile_count(FRAME_MOVING_SHADOW_REDRAWS, 1);
			objects_prepare_shadow_layer(&world->objects, &world->near_shadow, camera, OBJECTS_SHADOW_LOOSE);
			actors_mark_shadow(&world->actors, &world->near_shadow);
			objects_mark_moved_shadows(&world->objects, &world->near_shadow);
			pass = shadow_map_begin_moving(&world->near_shadow, whole);
			if (pass != NULL)
			{
				objects_render_shadow(&world->objects, pass);
				wreck_looks_render_shadow(&world->wreck_looks, pass);
				if (!world->actors_hidden)
				{
					actors_render_shadow(&world->actors, pass, &world->near_shadow);
				}
				gpu_pass_end(pass);
			}
			gpu_timer_end(&world->gpu_timer, GPU_PASS_NEAR_MOVING);
		}
	}
	// The far map's part of this frame (see far_spread, above)
	if (far_spread && !near_busy && far_turn)
	{
		float draw_seconds = world->settings->render.far_shadow_draw_seconds;

		// (the far map drawn a part a frame: timed as the whole one above is)
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_SHADOW);
		vec3_t light = terrain_renderer_sun_direction(&world->lit_render);

		// (the objects' tables made again under it: from the start)
		if (world->far_next_drawing && world->far_next_tables_serial != objects_shadow_still_serial(&world->objects))
		{
			world->far_next_drawing = false;
			world->shadow.needs_render = true;
		}
		if (!world->far_next_drawing)
		{
			bool sun_moved = vec3_length(vec3_subtract(light, world->far_shadow_light)) > 0.0003f;
			bool due = world->elapsed_seconds - world->last_shadow_render_seconds >= world->lit_render.shadow_update_interval_seconds;
			// (what is in it goes by how far the eye is: again once that
			// went half the meters it has to spare, the sun still or not)
			float beyond_meters = world->settings->render.far_shadow_beyond_meters;
			bool eye_moved = vec3_length(vec3_subtract(camera->eye_position, world->far_list_eye))
				> (beyond_meters >= 0.0f ? SDL_max(0.5f * beyond_meters, 10.0f) : 25.0f);

			if ((world->shadow.needs_render || sun_moved || eye_moved) && due)
			{
				world->far_next_view = world->shadow;
				if (world->settings->render.far_shadow_pinned)
				{
					shadow_map_update_projection_pinned(&world->far_next_view, &world->terrain, light, world->far_shadow_center_x,
						world->far_shadow_center_z, world->far_shadow_half_side);
				}
				else
				{
					shadow_map_update_projection_around(&world->far_next_view, &world->terrain, light, world->far_shadow_center_x,
						world->far_shadow_center_z, world->far_shadow_half_side);
				}
				float small_meters = SDL_max(world->settings->render.far_shadow_least_meters, 0.0f);
				float impostor_meters = world->settings->render.far_shadow_impostor_meters;
				bool no_plants = world->settings->render.debug_far_shadow_no_plants;
				float turn = SDL_max(world->settings->render.far_shadow_turn_degrees, 0.01f) * SDL_PI_F / 180.0f;
				// (the eye: a tenth of the way to where the impostors
				// begin, or of the square's step where all are)
				float eye_meters = impostor_meters > 0.0f ? SDL_max(0.1f * impostor_meters, 10.0f) : 1e30f;
				bool kept = world->far_list_kept && world->far_list_tables_serial == objects_shadow_still_serial(&world->objects)
					&& world->far_list_center_x == world->far_shadow_center_x && world->far_list_center_z == world->far_shadow_center_z
					&& world->far_list_half_side == world->far_shadow_half_side && vec3_dot(light, world->far_list_light) >= SDL_cosf(turn)
					&& vec3_length(vec3_subtract(camera->eye_position, world->far_list_eye)) <= eye_meters
					&& !eye_moved && world->far_list_beyond_meters == beyond_meters
					&& world->far_list_small_meters == small_meters && world->far_list_impostor_meters == impostor_meters
					&& world->far_list_no_plants == no_plants && world->far_list_pinned == world->settings->render.far_shadow_pinned;

				if (!kept)
				{
					world->objects.far_shadow_small_meters = small_meters;
					world->objects.far_shadow_impostor_meters = impostor_meters;
					world->objects.far_shadow_eye = camera->eye_position;
					world->objects.far_shadow_no_plants = no_plants;
					world->objects.far_shadow_limited = true;
					world->objects.far_shadow_beyond_meters = beyond_meters;
					kept = objects_prepare_shadow_far(&world->objects, &world->far_next_view);
					world->far_list_kept = kept;
					world->far_list_tables_serial = objects_shadow_still_serial(&world->objects);
					world->far_list_center_x = world->far_shadow_center_x;
					world->far_list_center_z = world->far_shadow_center_z;
					world->far_list_half_side = world->far_shadow_half_side;
					world->far_list_light = light;
					world->far_list_eye = camera->eye_position;
					world->far_list_small_meters = small_meters;
					world->far_list_impostor_meters = impostor_meters;
					world->far_list_beyond_meters = beyond_meters;
					world->far_list_no_plants = no_plants;
					world->far_list_pinned = world->settings->render.far_shadow_pinned;
				}
				if (kept)
				{
					gpu_render_pass_t *pass = shadow_map_begin_next_map(&world->shadow, &world->far_next_view, true);

					if (pass != NULL)
					{
						int level = 0;
						float texel_meters = world->far_next_view.extent_meters / (float)SDL_max(world->shadow.size, 1);

						while (level < TERRAIN_LOD_LEVEL_COUNT - 1 && (float)(2 << level) * world->terrain.cell_size_meters <= texel_meters)
						{
							level++;
						}
						// (cleared; the terrain over the next frames)
						gpu_pass_end(pass);
						world->far_next_chunks_made = 0;
						world->far_next_terrain_level = level;
						world->far_next_drawing = true;
						frame_profile_count(FRAME_FAR_NEXT_BEGUN, 1);
						world->far_next_light = light;
						world->far_next_draws_made = 0;
						world->far_next_draws_total = 0;
						world->far_next_began_seconds = world->elapsed_seconds;
						world->far_next_tables_serial = objects_shadow_still_serial(&world->objects);
						world->shadow.needs_render = false;
						world->far_shadow_reasons = 0u;
					}
				}
				world->objects.far_shadow_no_plants = false;
			}
		}
		else
		{
			// The first tenth of the time: the terrain, a part of its chunks
			// a frame; the rest: the objects' draws
			const double terrain_share = 0.1;
			double whole_share = (world->elapsed_seconds - world->far_next_began_seconds) / (double)draw_seconds;
			double share = (whole_share - terrain_share) / (1.0 - terrain_share);
			int chunk_count = world->terrain.chunks_per_side * world->terrain.chunks_per_side;
			bool terrain_left = world->far_next_chunks_made < chunk_count;
			// (how many there are is known after the first part: a few)
			int wanted = world->far_next_draws_total > 0 ? (int)SDL_ceil(SDL_max(share, 0.0) * (double)world->far_next_draws_total) : 4;
			int count = SDL_max(wanted - world->far_next_draws_made, 1);
			gpu_render_pass_t *pass = shadow_map_begin_next_map(&world->shadow, &world->far_next_view, false);

			if (pass != NULL && terrain_left)
			{
				int level = world->far_next_terrain_level;
				int chunks_wanted = (int)SDL_ceil(SDL_min(whole_share / terrain_share, 1.0) * (double)chunk_count);
				int chunks = SDL_max(chunks_wanted - world->far_next_chunks_made, SDL_max(chunk_count / 64, 1));

				shadow_map_render_terrain_part(&world->far_next_view, pass, &world->terrain, world->renderer.vertex_buffer,
					world->renderer.index_buffer, world->renderer.lod_index_count[level], world->renderer.lod_index_offset[level],
					world->renderer.height_texture, world->far_shadow_half_side > 0.0f, world->far_next_chunks_made, chunks);
				gpu_pass_end(pass);
				world->far_next_chunks_made += chunks;
			}
			else if (pass != NULL)
			{
				world->far_next_draws_total = objects_render_shadow_far(&world->objects, pass, world->far_next_draws_made, count);
				gpu_pass_end(pass);
				frame_profile_count(FRAME_FAR_NEXT_FIRST_DRAW, world->far_next_draws_made);
				frame_profile_count(FRAME_FAR_NEXT_DRAWS, SDL_min(count, SDL_max(world->far_next_draws_total - world->far_next_draws_made, 0)));
				world->far_next_draws_made += count;
			}
			if (pass == NULL || (!terrain_left && world->far_next_draws_made >= world->far_next_draws_total))
			{
				if (pass != NULL)
				{
					shadow_map_take_next_map(&world->shadow, &world->far_next_view);
					world->far_shadow_light = world->far_next_light;
					world->last_shadow_render_seconds = SDL_max(world->elapsed_seconds, 1e-6);
					frame_profile_count(FRAME_SHADOW_REDRAWS, 1);
					// (a near map that goes by the far one's view: with it)
					if (world->settings->render.near_shadow_draw_seconds <= 0.0f)
					{
						world->near_shadow.needs_render = true;
						world->near_shadow_reasons |= NEAR_SHADOW_FOR_FAR;
						world->last_near_shadow_render_seconds = 0.0;
					}
				}
				else
				{
					world->shadow.needs_render = true;
				}
				world->far_next_drawing = false;
			}
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_SHADOW);
	}
	frame_profile_end(FRAME_SHADOWS, section_start);
	trace_mark("shadow maps");

	update_underwater(world, camera);
	{
		// Linear light, as the scene is drawn
		float clear_color[4] = { SDL_powf(world->lit_render.sky_color[0], 2.2f), SDL_powf(world->lit_render.sky_color[1], 2.2f),
			SDL_powf(world->lit_render.sky_color[2], 2.2f), 1.0f };
		scene_uniforms_t scene;
		grass_world_t grass_world;
		gpu_render_pass_t *pass;
		// (water on screen: for its mirror and for the scene's copy)
		bool water_in_view = false;

		if (camera->underwater)
		{
			// What is not drawn is far away: the water's color, not the sky
			for (int i = 0; i < 3; i++)
			{
				clear_color[i] = camera->underwater_color[i];
			}
		}
		world->water_renderer.film_meters = world->settings->water.film_millimeters * 0.001f;
		world->water_renderer.thin_meters = world->settings->water.thin_water_millimeters * 0.001f;
		world->water_renderer.moving_speed = world->settings->water.sleep_speed_meters_per_second;
		scene_uniforms_fill(&scene, camera, &world->terrain, &world->lit_render, &world->shadow, &world->near_shadow,
			(float)world->elapsed_seconds);
		scene.temporal_jitter[0] = world->temporal_jitter[0];
		scene.temporal_jitter[1] = world->temporal_jitter[1];
		// The leaves' cut outs smoothed by alpha to coverage (scene_depth.glsl)
		scene.temporal_jitter[2] = gpu.scene_samples > 1 ? 1.0f : 0.0f;
		// The shadow maps switched off in the World window (debugging)
		if (world->far_shadow_off || world->settings->render.debug_far_shadow_off)
		{
			scene.shadow_texel_size = 0.0f;
		}
		if (near_shadow_is_off(world))
		{
			scene.near_shadow_texel_size = 0.0f;
		}
		// The clouds go by the sky's clock (the console's time)
		terrain_renderer_cloud_uniforms(&world->lit_render, (float)world->sky_seconds, scene.cloud_parameters, scene.cloud_motion);
		scene.padding[2] = (float)SDL_fmod(world->sky_seconds, 1.0e6);
		// The stars: how much they show, and the hour they turn with
		scene.fog_parameters[1] = world->daylight.star_visibility;
		// The moon on the sky (whatever lights the scene)
		{
			float azimuth = world->daylight.moon_azimuth_degrees * SDL_PI_F / 180.0f;
			float elevation = world->daylight.moon_elevation_degrees * SDL_PI_F / 180.0f;
			float phase = world->daylight.moon_phase;

			scene.moon[0] = SDL_cosf(elevation) * SDL_cosf(azimuth);
			scene.moon[1] = SDL_sinf(elevation);
			scene.moon[2] = SDL_cosf(elevation) * SDL_sinf(azimuth);
			scene.moon[3] = world->settings->render.day_cycle && world->daylight.moon_lights ? 1.0f : 0.0f;
			scene.moon_shape[0] = phase;
			scene.moon_shape[1] = SDL_cosf(0.5f * SDL_clamp(world->settings->render.moon_size_degrees, 0.1f, 20.0f) * SDL_PI_F / 180.0f);
			// Size 0: no moon on the sky (its light stays)
			scene.moon_shape[2] = world->settings->render.day_cycle && world->settings->render.moon_size_degrees > 0.0f ? MOON_DISC_BRIGHTNESS : 0.0f;
			// The earth lights the dark part a little, most near new moon
			{
				float near_new = 0.5f * (1.0f + SDL_cosf(2.0f * SDL_PI_F * phase));

				scene.moon_shape[3] = MOON_EARTHSHINE * near_new * near_new;
			}
		}
		scene.fog_parameters[2] = (float)world->day_hour;
		// The aurora over the north (away from the noon sun), and its faint
		// green in the light from the sky
		{
			float azimuth = world->settings->render.sun_azimuth_degrees * SDL_PI_F / 180.0f;
			float shown;

			aurora_update(&world->aurora, (float)(world->elapsed_seconds - world->aurora_seconds));
			world->aurora_seconds = world->elapsed_seconds;
			shown = aurora_intensity(&world->aurora, world->settings->render.aurora_strength, world->daylight.sun_elevation_degrees);
			scene.aurora[0] = -SDL_cosf(azimuth);
			scene.aurora[1] = -SDL_sinf(azimuth);
			scene.aurora[2] = shown;
			scene.aurora[3] = (float)SDL_fmod(world->elapsed_seconds, 10000.0);
			scene.sky_color[0] += AURORA_SKY_TINT_RED * shown;
			scene.sky_color[1] += AURORA_SKY_TINT_GREEN * shown;
			scene.sky_color[2] += AURORA_SKY_TINT_BLUE * shown;
		}
		// The rain (rain.h): how hard, how wet things are, its clock
		// (snow does not wet things nor ring the water)
		scene.weather[0] = camera->underwater ? 0.0f : rain_intensity(&world->rain, &world->settings->render)
			* (1.0f - SDL_min(4.0f * winter_now(world), 1.0f));
		// (snow does not wet things: as much of the wetness as falls as rain)
		scene.weather[1] = world->rain.wetness
			* (1.0f - SDL_min(4.0f * winter_now(world), 1.0f));
		scene.weather[3] = world->objects.snow_amount;
		// (what lies under water takes no snow: ground_water.glsl)
		scene_ground_set(world->renderer.height_texture, water_gpu_depth_texture(&world->water));
		// (the one there is, while a new one is worked out too)
		world->renderer.sky_occlusion_texture = world->settings->render.sky_occlusion && world->sky_occlusion.texture != NULL
			&& world->sky_occlusion.map_size == world->terrain.size ? world->sky_occlusion.texture : NULL;
		scene.sky_occlusion[0] = world->lit_render.sky_occlusion_intensity;
		scene.sky_occlusion[1] = world->renderer.sky_occlusion_texture != NULL ? 1.0f : 0.0f;
		scene.sky_occlusion[2] = (float)world->sky_occlusion.layer_size;
		// (how much of its light's colour shows: none while its ground's
		// texture is the single channel the GPU just worked out, until that
		// is fetched; scene.glsl's sky_light_hue)
		scene.sky_occlusion[3] = world->renderer.sky_occlusion_texture != NULL && !world->sky_occlusion.cpu_pending
			? SDL_clamp(world->settings->render.sky_occlusion_colour, 0.0f, 1.0f) : 0.0f;
		// (the shaders' work left out, to see what it costs: none, but while
		// measuring)
		for (int group = 0; group < WORLD_SHADER_GROUP_COUNT; group++)
		{
			scene.shader_skip[group] = (float)world->shader_skip[group];
		}
		// (the gusts' waves over the meadow, on the ground too: terrain.frag)
		SDL_memcpy(scene.wind, world->objects.wind_uniform, sizeof(scene.wind));
		scene.gusts[0] = world->objects.wind_uniform[4];
		scene.gusts[1] = world->objects.wind_uniform[5];
		scene.gusts[2] = (float)world->rock_cost_test;
		scene.gusts[3] = world->settings->render.grass_gust_sheen;
		world->renderer.sky_layers_texture = world->renderer.sky_occlusion_texture != NULL ? world->sky_occlusion.layers_texture : NULL;
		scene_ground_set_sky_occlusion(world->renderer.sky_occlusion_texture,
			world->renderer.sky_occlusion_texture != NULL ? world->sky_occlusion.layers_texture : NULL);
		scene.ground_map[0] = (float)world->terrain.size;
		scene.ground_map[1] = world->terrain.cell_size_meters;
		scene.ground_map[2] = scene_ground_ready() ? 1.0f : 0.0f;
		scene.ground_map[3] = 0.0f;
		scene.weather[2] = (float)SDL_fmod(world->elapsed_seconds, 3600.0);
		{
			float azimuth = world->daylight.sun_azimuth_degrees * SDL_PI_F / 180.0f;

			scene.twilight[0] = SDL_cosf(azimuth);
			scene.twilight[1] = SDL_sinf(azimuth);
			scene.twilight[2] = world->daylight.twilight_glow;
			scene.twilight[3] = world->daylight.twilight_brightness;
		}
		// The volumetric clouds' dome, for the sky to hide the stars behind
		// them: 1 the whole sphere, 2 its upper half (see clouds_volume.glsl)
		scene.fog_parameters[3] = world->lit_render.volumetric_clouds && !world->clouds.failed && world->clouds.dome_texture != NULL
			? (world->clouds.dome_half ? 2.0f : 1.0f) : 0.0f;
		// The sky leaves its flat clouds to the volumetric ones
		scene.padding[0] = world->lit_render.volumetric_clouds && !world->clouds.failed ? 1.0f : 0.0f;
		// ... and the land takes their shadows from them, once they are there
		scene.padding[1] = scene.padding[0] > 0.5f && clouds_shadow_texture() != NULL ? 1.0f : 0.0f;
		// Where the eye is on the clouds' map, for the sky window
		world->sky_eye[0] = scene.eye_position[0] - scene.cloud_motion[0];
		world->sky_eye[1] = scene.eye_position[2] - scene.cloud_motion[1];
		// The fires and torches near the eye, for this camera (uploaded
		// before the scene's pass begins)
		{
			lights_frame_t frame;
			static float indoor_places[WRECKS_MAX * OBJECT_TYPE_LAMPS_MAX][3];

			frame.indoor_places = indoor_places;
			frame.indoor_place_count = wrecks_indoor_lights(&world->wrecks, indoor_places, (int)SDL_arraysize(indoor_places));
			frame.indoor_source = &world->wrecks.lamp_light;
			frame.enabled = world->lit_render.local_lights;
			frame.intensity_scale = world->lit_render.local_light_intensity;
			frame.darkness = lights_darkness(world->daylight.sun_elevation_degrees);
			SDL_memcpy(frame.view_projection, scene.view_projection, sizeof(frame.view_projection));
			SDL_memcpy(frame.eye, scene.eye_position, sizeof(frame.eye));
			// (as render_target_begin will make it)
			frame.scene_pixels[0] = (float)SDL_max((int)SDL_lroundf((float)pixel_width * SDL_clamp(world->lit_render.render_scale, 0.25f, 2.0f)), 1);
			frame.scene_pixels[1] = (float)SDL_max((int)SDL_lroundf((float)pixel_height * SDL_clamp(world->lit_render.render_scale, 0.25f, 2.0f)), 1);
			frame.seconds = world->elapsed_seconds;
			frame.enabled_decals = world->settings->render.decals;
			frame.window_lights = world->lit_render.window_lights;
			frame.window_light_intensity = world->lit_render.window_light_intensity;
			// (shadows: with the rays' scene as it was made the frame before)
			frame.shadows = world->light_shadows && world->ray_scene.on && world->ray_scene.made;
			// The lamps go with the day, until the game (or the console)
			// says otherwise
			if (world->settings->render.lamps_with_the_day)
			{
				lights_set_lamps(&world->lights, LIGHTS_LAMPS_AUTOMATIC);
			}
			else if (world->lights.lamps == LIGHTS_LAMPS_AUTOMATIC)
			{
				lights_set_lamps(&world->lights, frame.darkness > 0.5f ? LIGHTS_LAMPS_ON : LIGHTS_LAMPS_OFF);
			}
			decals_update(&world->decals, world->elapsed_seconds);
			lights_update(&world->lights, &world->particles, &world->objects, &world->decals, &frame);
		}
		trace_mark("scene uniforms, sky, lights");
		// The objects' culling, before the scene's pass (with the depth
		// pyramid of the frame before, see hiz.h). Far objects become
		// their impostors once smaller on screen than objects.impostor_pixels:
		// the focal length (the projection's) times the scene's height in
		// pixels, over that
		{
			uint64_t cull_start = SDL_GetPerformanceCounter();
			float scene_pixels = (float)pixel_height * SDL_clamp(world->lit_render.render_scale, 0.25f, 1.0f);

			world->objects.impostor_factor = world->objects.impostors_everywhere ? 1e-6f
				: camera->projection.m[5] * scene_pixels / SDL_max(world->settings->objects.impostor_pixels, 1.0f);
			world->objects.plant_impostor_factor = world->objects.impostors_everywhere ? 1e-6f
				: camera->projection.m[5] * scene_pixels / SDL_max(world->settings->objects.plant_impostor_pixels, 1.0f);
			// The levels of detail: a model's height on screen in pixels is
			// its height times this over its distance (half the focal length
			// times the scene's height: m[5] is over half the screen)
			world->objects.lod_factor = 0.5f * camera->projection.m[5] * scene_pixels;

			// (the console's check_hiz: this frame's cull kept, with its
			// camera, then held from the next frame on)
			if (world->hiz_check == 1)
			{
				world->hiz_check_camera = *camera;
				world->hiz_check = 2;
				SDL_Log("check_hiz: the view kept, its eye at %.1f, %.1f, %.1f", camera->eye_position.x, camera->eye_position.y,
					camera->eye_position.z);
			}
			else if (world->hiz_check == 2)
			{
				world->objects_cull_held = true;
				world->hiz_check = 3;
			}
			world->objects.cull_held = world->objects_cull_held || (world->background_skip & (1u << WORLD_HUNT_OBJECTS_CULL)) != 0u;
			// (what lies wholly under the water, far off, is not drawn: the
			// cull asks the ground's heights and the water on it)
			world->objects.ground_height_texture = world->renderer.height_texture;
			world->objects.ground_water_texture = water_gpu_depth_texture(&world->water);
			world->objects.eye_under_water = camera->underwater;
			// (the rays' structures, where they are on: ray_scene.h)
			ray_scene_update(&world->ray_scene, &world->objects, &world->terrain, camera->eye_position);
			// (the objects others since: the fine window's light worked out
			// again, but not before the rays' scene holds the new ones, all
			// of their models made)
			if (world->sky_window.stale && world->ray_scene.on && world->ray_scene.made && !world->ray_scene.anchored
				&& !world->ray_scene.more_to_make && !world->objects.grid_dirty && world->ray_scene.grid_stamp == world->objects.grid_stamp)
			{
				world->sky_window.stale = false;
				sky_window_again(&world->sky_window);
			}
			// (the fine window of the sky's light round the eye, where it
			// lies now and some more of it worked out: sky_window.h)
			if (sky_window_place(&world->sky_window, &world->sky_occlusion, &world->terrain, camera->eye_position))
			{
				// (no rays of its own while the rays' scene is made
				// round the whole map's squares, away from the eye)
				sky_window_step(&world->sky_window, &world->sky_occlusion, &world->terrain, &world->lit_render, world->renderer.height_texture,
					world->ray_scene.on && world->ray_scene.made && !world->ray_scene.anchored ? world->objects.ray_part_buffer : NULL);
			}
			sky_window_scene(&world->sky_window, &scene);
			// (the sky's light on the ground by rays, some more of it, a
			// square's or the whole map's: sky_fill.h)
			if (world->ray_scene.on)
			{
				sky_fill_step(&world->sky_fill, &world->sky_occlusion, &world->terrain, &world->lit_render, world->renderer.height_texture,
					world->objects.ray_part_buffer, &world->ray_scene);
			}
			// (the whole map just made anew: the fine window starts over on it)
			if (world->sky_fill.map_finished)
			{
				world->sky_fill.map_finished = false;
				sky_window_forget(&world->sky_window);
			}
			frame_profile_end(FRAME_OBJECTS_CULL, cull_start);
		}
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_GROUND_WORK);
		update_ground_overlay(world, &scene);
		trace_mark("ground overlay (snow)");
		update_ice(world);
		waterfalls_update(&world->waterfalls, &world->particles, &world->terrain, &world->water,
			camera->first_person ? camera->walker_x : camera->target_x,
			camera->first_person ? camera->walker_z : camera->target_z, world->elapsed_seconds, world->water_iced);
		gpu_timer_end(&world->gpu_timer, GPU_PASS_GROUND_WORK);
		trace_mark("ice, waterfalls");
		grass_world_of(world, &scene, &grass_world);
		// (what was drawn the frame before hides the blades behind it, as
		// it hides the objects: objects occlusion off, neither)
		grass_world.occlusion = world->objects.no_terrain_occlusion ? NULL : world->objects.occlusion;
		grass_world.scatter_frozen = (world->background_skip & (1u << WORLD_HUNT_GRASS_SCATTER)) != 0u;
		// What the camera sees of the objects (objects.h), and the grass's
		// blades in view, made anew (grass.h). Neither knows of the other:
		// a step of the grass beside a step of the culling. (GPU_PASS_
		// GRASS_SCATTER then tells what the grass takes after the objects'
		// tests are done, not all it takes)
		uint64_t cull_start = SDL_GetPerformanceCounter();
		bool culling = objects_prepare(&world->objects, camera);

		frame_profile_end(FRAME_OBJECTS_CULL, cull_start);
		trace_mark("objects culled");
		// (the editor's grass layer hidden: not made either, not only not drawn)
		// (the trial scatter in place of the blades, where it is on)
		if (!world->grass_hidden && !skipped(world, WORLD_SKIP_GRASS) && !world->scatter_test.on)
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_GRASS_SCATTER);
			grass_prepare(&world->grass, camera, &world->lit_render, &world->settings->objects, &grass_world, culling);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_GRASS_SCATTER);
		}
		else
		{
			world->grass.prepared = false;
			world->grass.scattered = false;
		}
		objects_prepare_offsets(&world->objects);
		grass_prepare_counts(&world->grass, &grass_world, culling);
		objects_prepare_finish(&world->objects);
		grass_prepare_finish(&world->grass, culling);
		world->renderer.scatter_look = world->scatter_test.on ? (int)world->scatter_test.look + 1 : 0;
		world->scatter_test.prepared = false;
		world->scatter_test.group_count = 0;
		if (world->scatter_test.on && world->settings->objects.grass && !world->grass_hidden && !skipped(world, WORLD_SKIP_GRASS))
		{
			scatter_test_prepare(&world->scatter_test, camera, &world->terrain, &world->lit_render, &grass_world,
				world->scatter_stones.on);
		}
		world->scatter_stones.prepared = false;
		world->scatter_stones.group_count = 0;
		if (world->scatter_stones.on)
		{
			scatter_stones_prepare(&world->scatter_stones, camera, &world->terrain, &world->lit_render, &grass_world, world->scatter_test.look);
		}
		choose_scattered(world, &grass_world);
		trace_mark("grass");
		// The big water's mirror (water_mirror.h), before the scene's own
		// pass: the objects, the plants and the ground drawn from under the
		// water's plane, smaller (not the sky: the surface mirrors that by
		// itself, clouds and all). With what the scene has (its light, its
		// weather, its shadow maps), by the mirrored camera; the ground's
		// chunks found for that camera, then again for the scene's, below
		// Only with the reflections on, and its water in view to show it.
		// The water in view is looked for once a frame, here, for it, for
		// the scene's copy and for the puddles' pass (below)
		world->water_renderer.mirror_texture = NULL;
		SDL_zero(world->water_seen);
		// (the depth pyramid's level for the CPU, sent for a few frames ago)
		hiz_read_update(&world->hiz);
		if (world->lit_render.water_reflections && !camera->underwater)
		{
			// (the water asked of the pyramid, with the objects' occlusion
			// culling on: off, neither)
			water_renderer_seen(&world->water, &world->terrain, camera, PUDDLE_WATER_METERS, WATER_MIRROR_LEAST_DEPTH_METERS,
				WATER_MIRROR_REACH_METERS, world->objects.no_terrain_occlusion ? NULL : &world->hiz, &world->water_seen);
			trace_mark("the water in view looked for");
		}
		// (the moss's shells under water, objects.h: none drawn where the
		// water was looked for and none is near the eye, shown or hidden
		// by what is in front. Not looked for, the eye under it: drawn)
		world->objects.no_water_near = world->lit_render.water_reflections && !camera->underwater && !world->water_seen.near
			&& world->water_seen.hidden == 0;
		water_in_view = !world->water_hidden && !skipped(world, WORLD_SKIP_WATER) && world->water_seen.any;
		world->water_mirror_state = WORLD_MIRROR_OFF;
		world->water_mirror_draws = 0;
		if (world->lit_render.water_mirror && world->lit_render.water_reflections)
		{
			float level = 0.0f;
			float since = (float)(world->elapsed_seconds - world->water_mirror_elapsed);
			camera_t mirror_camera;
			bool wanted;

			world->water_mirror_elapsed = world->elapsed_seconds;
			// (the plane: the deep water's in view; none, no mirror)
			// (water within PUDDLE_WATER_METERS: its mirror whatever the
			// card said, there the moment it is seen; at night none)
			bool water_shown = world->water_seen.near || world->water_plenty;
			bool night = world->daylight.sun_elevation_degrees < WATER_MIRROR_NIGHT_SUN_DEGREES;

			wanted = water_mirror_level(&world->water_mirror, water_in_view && world->water_seen.deep && water_shown && !night,
				world->water_seen.deep_level, since, &level);
			world->water_mirror_state = !water_in_view ? (world->water_seen.hidden > 0 ? WORLD_MIRROR_HIDDEN : WORLD_MIRROR_NO_WATER)
				: (wanted ? WORLD_MIRROR_FAILED : (!world->water_seen.deep ? WORLD_MIRROR_NO_DEEP : (night ? WORLD_MIRROR_NIGHT : WORLD_MIRROR_NO_PIXEL)));
			if (wanted && water_mirror_camera(camera, level, &mirror_camera))
			{
				scene_uniforms_t mirror_scene = scene;
				brush_outline_t no_brush;
				// (nothing where the land is not: the surface mirrors its own
				// sky there, the volumetric clouds with it)
				float nothing[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				int mirror_width = 0;
				int mirror_height = 0;
				gpu_render_pass_t *mirror_pass;
				int mirror_draws = 0;

				SDL_zero(no_brush);
				scene_uniforms_set_camera(&mirror_scene, &mirror_camera);
				mirror_scene.temporal_jitter[0] = 0.0f;
				mirror_scene.temporal_jitter[1] = 0.0f;
				// (the pixels' alpha 1 wherever something is drawn: no marks)
				mirror_scene.temporal_jitter[3] = 1.0f;
				terrain_renderer_prepare_draw(&world->renderer, &world->terrain, &mirror_camera, &world->lit_render);
				mirror_grass_color(world);
				// (what the mirrored camera sees of the objects and the
				// plants, chosen on the GPU before the mirror's pass)
				world->objects.mirror_plane_height = level;
				gpu_timer_begin(&world->gpu_timer, GPU_PASS_CULL_MIRROR);
				objects_prepare_mirror(&world->objects, &mirror_camera, WATER_MIRROR_SCALE, world->lit_render.water_mirror_impostors);
				gpu_timer_end(&world->gpu_timer, GPU_PASS_CULL_MIRROR);
				// (the scene's kind of target: its pipelines draw into it)
				world->water_mirror.target.world_scene = true;
				gpu_timer_begin(&world->gpu_timer, GPU_PASS_MIRROR);
				mirror_pass = render_target_begin(&world->water_mirror.target, pixel_width, pixel_height,
					WATER_MIRROR_SCALE * world->lit_render.render_scale, nothing, &mirror_width, &mirror_height);
				if (mirror_pass != NULL)
				{
					SDL_GPUViewport mirror_viewport = { 0.0f, 0.0f, (float)mirror_width, (float)mirror_height, 0.0f, 1.0f };

					gpu_pass_viewport_of(mirror_pass, &mirror_viewport);
					scene_uniforms_push(&mirror_scene);
					mirror_draws = objects_draw_mirror(&world->objects, mirror_pass, &world->lit_render, &world->shadow, &world->near_shadow,
						world->renderer.materials.variation_texture, (float)world->elapsed_seconds);
					if (!skipped(world, WORLD_SKIP_TERRAIN))
					{
						world->renderer.plain_textures = true;
						terrain_renderer_draw(&world->renderer, mirror_pass, &world->terrain, &mirror_camera, &world->lit_render, &no_brush,
							&world->shadow, &world->near_shadow);
						world->renderer.plain_textures = false;
					}
					render_target_end(&world->water_mirror.target, mirror_pass);
					world->water_renderer.mirror_texture = world->water_mirror.target.color_texture;
					world->water_renderer.mirror_level = level;
					world->water_mirror_state = WORLD_MIRROR_DRAWN;
					world->water_mirror_draws = mirror_draws;
				}
				{
					char mirror_drawn[64];

					SDL_snprintf(mirror_drawn, sizeof(mirror_drawn), "the water's mirror drawn (%d object draws)", mirror_draws);
					trace_mark(mirror_drawn);
				}
				gpu_timer_end(&world->gpu_timer, GPU_PASS_MIRROR);
			}
		}
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_UPLOADS);
		terrain_renderer_prepare_draw(&world->renderer, &world->terrain, camera, &world->lit_render);
		water_renderer_prepare(&world->water_renderer, &world->water, &world->terrain, camera, &world->lit_render);
		// (what changed outside the steps: a building put up from the
		// console, the game paused. Not while a physics step runs, nor
		// when one is done whose end is still to come: the buildings are
		// already where it put them, their pieces' objects not yet. They
		// are read together, between steps, world.c)
		if (!physics_busy(&world->physics) && !physics_step_pending(&world->physics))
		{
			wreck_looks_prepare(&world->wreck_looks, &world->wrecks);
		}
		gpu_flush_uploads();
		gpu_timer_end(&world->gpu_timer, GPU_PASS_UPLOADS);
		trace_mark("uploads flushed");
		world->scene_target.world_scene = true;
		pass = render_target_begin(&world->scene_target, pixel_width, pixel_height, world->lit_render.render_scale, clear_color,
			&scene_width, &scene_height);
		if (pass != NULL)
		{
			SDL_GPUViewport viewport = { 0.0f, 0.0f, (float)scene_width, (float)scene_height, 0.0f, 1.0f };

			gpu_pass_viewport_of(pass, &viewport);
			scene_uniforms_push(&scene);
		}
		if (pass == NULL)
		{
			return;
		}
		// (the water reads its mirror by a pixel's place in this target)
		world->water_renderer.mirror_scene_width = scene_width;
		world->water_renderer.mirror_scene_height = scene_height;
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_OBJECTS);
		objects_draw(&world->objects, pass, &world->lit_render, &world->shadow, &world->near_shadow,
			world->renderer.materials.variation_texture, (float)world->elapsed_seconds);
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_WRECK);
		gpu_timer_count_begin(GPU_PASS_WRECK);
		wreck_looks_draw(&world->wreck_looks, pass, &world->lit_render, &world->shadow, &world->near_shadow,
			world->renderer.materials.variation_texture);
		gpu_timer_count_end(GPU_PASS_WRECK);
		gpu_timer_end(&world->gpu_timer, GPU_PASS_WRECK);
		{
			char objects_drawn[64];

			SDL_snprintf(objects_drawn, sizeof(objects_drawn), "objects drawn (%d draws)", world->objects.draw_call_count);
			trace_mark(objects_drawn);
		}
		if (!world->grass_hidden && !skipped(world, WORLD_SKIP_GRASS))
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_GRASS_DRAW);
			grass_draw(&world->grass, pass, &world->lit_render, &world->settings->objects, &grass_world);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_GRASS_DRAW);
		}
		if (world->scatter_test.prepared)
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_SCATTER_DRAW);
			gpu_timer_count_begin(GPU_PASS_SCATTER_DRAW);
			scatter_test_draw(&world->scatter_test, pass, camera, (uint32_t)scene_height, &world->lit_render, &grass_world);
			gpu_timer_count_end(GPU_PASS_SCATTER_DRAW);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_SCATTER_DRAW);
		}
		if (world->scatter_stones.prepared)
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_STONES_DRAW);
			gpu_timer_count_begin(GPU_PASS_STONES_DRAW);
			scatter_stones_draw(&world->scatter_stones, pass, &grass_world);
			gpu_timer_count_end(GPU_PASS_STONES_DRAW);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_STONES_DRAW);
		}
		trace_mark("grass drawn");
		world->actors.pbr_shading = world->lit_render.pbr_shading;
		world->actors.fur_shells = world->lit_render.fur_shells;
		if (!world->actors_hidden && !skipped(world, WORLD_SKIP_ACTORS))
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_ACTORS);
			actors_draw(&world->actors, pass, camera, &world->shadow, &world->near_shadow, world->renderer.materials.variation_texture,
				(float)world->elapsed_seconds);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_ACTORS);
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_OBJECTS);
		trace_mark("actors drawn");
		// The terrain last of the opaque things: its shading is the dearest
		// per pixel, and what stands on it (houses, trees, grass, animals)
		// is drawn already: the depth test turns its hidden pixels away
		// before they are shaded
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_TERRAIN);
		if (!skipped(world, WORLD_SKIP_TERRAIN))
		{
			// (the trial: world.h, terrain_shading_block; the levels of
			// detail it is for, all of them if none was told)
			world->renderer.shading_block = world->terrain_shading_block;
			world->renderer.shading_levels = world->terrain_shading_levels != 0u ? world->terrain_shading_levels : 0xFFFFFFFFu;
			terrain_renderer_draw(&world->renderer, pass, &world->terrain, camera, &world->lit_render, &options->brush, &world->shadow,
				&world->near_shadow);
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_TERRAIN);
		if (world->scatter_stones.prepared && !skipped(world, WORLD_SKIP_TERRAIN))
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_STONES_SHADE);
			scatter_stones_draw_shade(&world->scatter_stones, pass);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_STONES_SHADE);
		}
		trace_mark("terrain drawn");
		// Under water there is no sky to see: what is not drawn is the
		// water's color (the clear color)
		if (!camera->underwater && !skipped(world, WORLD_SKIP_SKY))
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_SKY);
			sky_renderer_draw(&world->sky_renderer, pass, world->renderer.materials.variation_texture,
				scene.fog_parameters[3] > 0.0f ? world->clouds.dome_texture : NULL);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_SKY);
		}
		world->water_renderer.shading_block = world->water_shading_block;
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_WATER);
		// A pause before the water: the depth so far (terrain, objects) into
		// the pyramid the next frame's culling uses (hiz.h), and the
		// reflections march over the scene drawn so far: a copy of it (the
		// water is drawn into the same target)
		{
			// (the puddles mirror the same copy: wanted whenever there may be some)
			bool no_water = world->water_hidden || skipped(world, WORLD_SKIP_WATER);
			// (and only where one may lie: wet from the rain, or in the view
			// and within the puddles' reach of the eye (puddles.frag's
			// PUDDLE_REACH, 50 m: a pond behind the eye does not count)
			// ground wet enough for one (puddles.glsl: over a twentieth, of
			// eight tenths of the surface's wetness: 16 of its byte's 255) or
			// water on it; on dry land far from any, the pass over the whole
			// screen and the scene's copy for it found nothing to draw)
			bool puddles = world->lit_render.puddles && !camera->underwater && !skipped(world, WORLD_SKIP_PUDDLES);
			// (why: 1 the rain, 2 wet ground in view, 3 water in view; 0 not)
			int puddles_why = !puddles ? 0 : (scene.weather[1] > 0.05f ? 1 : 0);

			world->wet_seen_microseconds = 0.0f;
			SDL_zero(world->wet_seen);
			if (puddles && puddles_why == 0)
			{
				uint64_t wet_start = SDL_GetPerformanceCounter();

				puddles_why = terrain_renderer_wet_seen(&world->renderer, &world->terrain, &world->water, world->soils, camera, PUDDLE_WATER_METERS, 15,
					world->objects.no_terrain_occlusion ? NULL : &world->hiz, &world->wet_seen) ? 2
					: (world->water_seen.near ? 3 : 0);
				world->wet_seen_microseconds = 1e6f * (float)(SDL_GetPerformanceCounter() - wet_start) / (float)SDL_GetPerformanceFrequency();
			}
			bool capture;

			puddles = puddles_why != 0;
			capture = world->lit_render.water_reflections && !camera->underwater && (puddles || water_in_view);
			world->puddles_why = puddles_why;
			world->scene_copied = false;
			const clouds_t *mirrored_clouds = world->lit_render.volumetric_clouds && !world->clouds.failed ? &world->clouds : NULL;
			bool drawn = false;

			gpu_timer_begin(&world->gpu_timer, GPU_PASS_RESOLVE);
			render_target_pause(&world->scene_target, pass);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_RESOLVE);
			// (the ambient occlusion over
			// what is drawn so far: before the water, which takes the scene's
			// color as it is for its reflections)
			if (world->settings->render.ambient_occlusion && !camera->underwater && !skipped(world, WORLD_SKIP_AMBIENT))
			{
				bool shadows = world->lit_render.shadow_strength > 0.0f;

				// (its three passes each timed: ambient_occlusion_draw's marks;
				// by rays where asked for and the scene's structure is made)
				world->ambient_occlusion.rays = world->ray_occlusion && world->ray_scene.on && world->ray_scene.made;
				world->ambient_occlusion.ray_parts = world->objects.ray_part_buffer;
				ambient_occlusion_draw(&world->ambient_occlusion, world->scene_target.color_texture, world->scene_target.depth_texture,
					(uint32_t)world->scene_target.width, (uint32_t)world->scene_target.height, &scene, &world->settings->render,
					shadows ? world->shadow.depth_texture : NULL, shadows ? world->near_shadow.depth_texture : NULL, world->sun_through_clouds);
			}
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_HIZ);
			hiz_build(&world->hiz, world->scene_target.depth_texture, (uint32_t)world->scene_target.width,
				(uint32_t)world->scene_target.height, camera->view_projection.m);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_HIZ);
			trace_mark("sky drawn, depth pyramid");
			if (capture)
			{
				gpu_timer_begin(&world->gpu_timer, GPU_PASS_PUDDLES);
				water_renderer_capture(&world->water_renderer, world->scene_target.color_texture, world->scene_target.depth_texture,
					world->scene_target.width, world->scene_target.height);
				world->scene_copied = world->water_renderer.captured;
				if (puddles && world->water_renderer.captured)
				{
					puddles_draw(&world->puddles, world->scene_target.color_texture, world->scene_target.width, world->scene_target.height,
						world->water_renderer.scene_color, world->water_renderer.scene_depth, &scene, camera, &world->renderer,
						water_gpu_depth_texture(&world->water), world->water_renderer.mirror_texture, world->water_renderer.mirror_level);
				}
				gpu_timer_end(&world->gpu_timer, GPU_PASS_PUDDLES);
				// The reflections at half size: the water in passes of its own
				if (world->lit_render.water_reflections_half_size && !no_water)
				{
					drawn = water_renderer_draw_split(&world->water_renderer, world->scene_target.color_texture,
						world->scene_target.depth_texture, world->scene_target.width, world->scene_target.height, &scene, &world->water,
						&world->terrain, &world->renderer, camera, &world->lit_render, &world->shadow, &world->near_shadow,
						mirrored_clouds);
				}
			}
			pass = render_target_resume(&world->scene_target);
			if (pass == NULL)
			{
				return;
			}
			scene_uniforms_push(&scene);
			if (!drawn && !no_water)
			{
				if (world->water_shading_block > 1)
				{
					gpu_pass_shading_rate(pass, (uint32_t)world->water_shading_block, (uint32_t)world->water_shading_block);
				}
				// (too little far water to tell what is in it: the sky alone)
				world->water_renderer.sky_alone = !world->water_seen.near && !world->water_plenty;
				gpu_occlusion_begin(WATER_OCCLUSION_SLOT);
				water_renderer_draw(&world->water_renderer, pass, &world->water, &world->terrain, &world->renderer, camera,
					&world->lit_render, &world->shadow, &world->near_shadow, mirrored_clouds);
				gpu_occlusion_end(WATER_OCCLUSION_SLOT);
				if (world->water_shading_block > 1)
				{
					gpu_pass_shading_rate(pass, 1, 1);
				}
			}
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_WATER);
		trace_mark("water drawn");
		// The volumetric clouds over the sky and the land, up to the terrain
		// (they read the scene's depth: a pass of their own, without it;
		// the scene's own again after). Before the valley fog: it lies over
		// them where the eye looks through it
		if (world->lit_render.volumetric_clouds && !world->clouds.failed && !camera->underwater && !skipped(world, WORLD_SKIP_CLOUDS))
		{
			gpu_render_pass_t *cloud_pass;

			render_target_pause(&world->scene_target, pass);
			cloud_pass = clouds_draw(&world->clouds, world->scene_target.color_texture, world->scene_target.depth_texture,
				(uint32_t)world->scene_target.width, (uint32_t)world->scene_target.height, &scene, &world->lit_render, &world->cloud_paint, world->clouds_work);
			if (cloud_pass != NULL)
			{
				render_target_pause(&world->scene_target, cloud_pass);
				gpu_timer_end(&world->gpu_timer, GPU_PASS_CLOUDS_DRAW);
			}
			pass = render_target_resume(&world->scene_target);
			if (pass == NULL)
			{
				return;
			}
			scene_uniforms_push(&scene);
		}
		else
		{
			// Their dome would be stale when they come back
			clouds_forget(&world->clouds);
		}
		trace_mark("clouds");
		// The valley fog over it all (fog.h: a pass of its own)
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_FOG);
		if (world->lit_render.fog_mode != FOG_MODE_OFF && !camera->underwater && !skipped(world, WORLD_SKIP_FOG))
		{
			float wind_radians = world->lit_render.wind_direction_degrees * SDL_PI_F / 180.0f;
			float wind[2] =
			{
				SDL_cosf(wind_radians) * world->lit_render.wind_speed_meters_per_second,
				SDL_sinf(wind_radians) * world->lit_render.wind_speed_meters_per_second,
			};

			fog_update(&world->fog, &world->terrain, &world->water, &world->lit_render, (float)world->day_hour, world->elapsed_seconds);
			render_target_pause(&world->scene_target, pass);
			fog_draw(&world->fog, world->scene_target.color_texture, world->scene_target.depth_texture, (uint32_t)world->scene_target.width,
				(uint32_t)world->scene_target.height, &scene, &world->lit_render, world->shadow.depth_texture, world->near_shadow.depth_texture,
				(float)world->day_hour, wind, world->elapsed_seconds, (float)world->terrain.size * world->terrain.cell_size_meters);
			pass = render_target_resume(&world->scene_target);
			if (pass == NULL)
			{
				return;
			}
			scene_uniforms_push(&scene);
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_FOG);
		trace_mark("fog");
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_PARTICLES);
		if (!skipped(world, WORLD_SKIP_PARTICLES))
		{
			lights_draw_cores(&world->lights, pass, camera);
		}
		// (the scene's depth so far, for the soft particles: a copy, outside
		// the pass, only while some are playing)
		if (particles_emitter_count(&world->particles) > 0 && !skipped(world, WORLD_SKIP_PARTICLES))
		{
			render_target_pause(&world->scene_target, pass);
			particles_capture_depth(&world->particles, world->scene_target.depth_texture, world->scene_target.width,
				world->scene_target.height);
			pass = render_target_resume(&world->scene_target);
			if (pass == NULL)
			{
				return;
			}
			scene_uniforms_push(&scene);
		}
		if (!skipped(world, WORLD_SKIP_PARTICLES))
		{
			particles_draw(&world->particles, pass, camera, &world->lit_render, scene_height);
		}
		trace_mark("lights, particles");
		// The rainbow and the rain over everything (the clouds too), with
		// the depth test (rain.h)
		if (!camera->underwater && !skipped(world, WORLD_SKIP_RAIN)
			&& (rain_intensity(&world->rain, &world->settings->render) > 0.0f
				|| rainbow_intensity(&world->rain, &world->settings->render, world->daylight.sun_elevation_degrees) > 0.0f))
		{
			rain_world_t rain_world;

			render_target_pause(&world->scene_target, pass);
			pass = render_target_resume(&world->scene_target);
			if (pass == NULL)
			{
				return;
			}
			scene_uniforms_push(&scene);
			SDL_zero(rain_world);
			rain_world.height_texture = world->renderer.height_texture;
			rain_world.water_texture = water_gpu_depth_texture(&world->water);
			rain_world.map_size = world->terrain.size;
			rain_world.cell_size_meters = world->terrain.cell_size_meters;
			{
				float wind_radians = world->lit_render.wind_direction_degrees * SDL_PI_F / 180.0f;

				rain_world.wind[0] = SDL_cosf(wind_radians) * world->lit_render.wind_speed_meters_per_second * 0.4f;
				rain_world.wind[1] = SDL_sinf(wind_radians) * world->lit_render.wind_speed_meters_per_second * 0.4f;
			}
			rain_world.seconds = (float)world->elapsed_seconds;
			rain_world.screen_height = (float)world->scene_target.height;
			// What falls: snow as soon as the snow's months have begun (a
			// week or so of sleet), rain again as they end
			rain_world.snow = SDL_min(4.0f * winter_now(world), 1.0f);
			rain_draw(&world->rain, pass, camera, &world->lit_render, &rain_world, world->daylight.sun_elevation_degrees);
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_PARTICLES);
		trace_mark("rain");
		// What the application draws over everything of the world (the
		// weapon in hand)
		if (options->draw_in_scene != NULL)
		{
			gpu_timer_begin(&world->gpu_timer, GPU_PASS_IN_SCENE);
			options->draw_in_scene(options->user, pass, scene_width, scene_height);
			gpu_timer_end(&world->gpu_timer, GPU_PASS_IN_SCENE);
		}
		// The occlusion culling seen, over everything (objects.h). (The
		// scene's uniforms again: what the application drew pushed its own
		// in their place, the weapon's view, and the boxes were drawn by it)
		scene_uniforms_push(&scene);
		objects_draw_occlusion_debug(&world->objects, pass, camera->near_distance, camera->far_distance, (uint32_t)scene_width, (uint32_t)scene_height);
		gpu_timer_begin(&world->gpu_timer, GPU_PASS_UPSCALE);
		render_target_end(&world->scene_target, pass);
		{
			// The temporal anti-aliasing: the pixels averaged with where
			// they were (the camera's motion), the weapon in hand held still
			gpu_texture_t *picture = world->scene_target.color_texture;

			if (world->temporal_active)
			{
				// (this frame's clip space to the world from this eye, on by
				// how far the eye went since, into last frame's)
				mat4_t moved = mat4_identity();
				mat4_t reprojection;
				float still_depth = 0.0f;

				moved.m[12] = world->temporal_eye.x - world->temporal_previous_eye.x;
				moved.m[13] = world->temporal_eye.y - world->temporal_previous_eye.y;
				moved.m[14] = world->temporal_eye.z - world->temporal_previous_eye.z;
				reprojection = mat4_multiply(world->temporal_previous_view_projection, mat4_multiply(moved, world->temporal_inverse));

				if (!world->temporal_previous_valid)
				{
					post_temporal_reset(&world->post);
				}
				if (camera->first_person)
				{
					// (the depth, 0..1, of 0.6 m off)
					const float still_meters = 0.6f;
					float n = camera->near_distance;
					float f = camera->far_distance;

					still_depth = f * (still_meters - n) / (still_meters * (f - n));
				}
				gpu_timer_begin(&world->gpu_timer, GPU_PASS_TAA);
				picture = post_temporal(&world->post, world->scene_target.color_texture, world->scene_target.depth_texture, world->scene_target.width,
					world->scene_target.height, reprojection.m, world->lit_render.taa_history_weight, still_depth, world->lit_render.taa_sharpness);
				gpu_timer_end(&world->gpu_timer, GPU_PASS_TAA);
				world->temporal_previous_view_projection = world->temporal_view_projection;
				world->temporal_previous_eye = world->temporal_eye;
				world->temporal_previous_valid = true;
			}
			else
			{
				post_temporal_reset(&world->post);
				world->temporal_previous_valid = false;
			}
			post_draw(&world->post, picture, world->scene_target.width, world->scene_target.height, &world->lit_render, world->elapsed_seconds,
				options->capture);
		}
		gpu_timer_end(&world->gpu_timer, GPU_PASS_UPSCALE);
		trace_mark("post (exposure, bloom, tone)");
	}
}

// One of the Halton sequence's numbers (0..1): the jitter's pattern
static float halton(uint32_t index, uint32_t base)
{
	float result = 0.0f;
	float fraction = 1.0f;

	while (index > 0)
	{
		fraction /= (float)base;
		result += fraction * (float)(index % base);
		index /= base;
	}
	return result;
}

static const char *const skip_names[WORLD_SKIP_COUNT] =
{
	"objects", "plants", "plant_light", "impostors", "grass", "actors", "terrain", "sky", "ambient", "water", "puddles", "clouds", "fog", "particles", "rain", "taa"
};

const char *world_render_skip_name(int part)
{
	return part >= 0 && part < WORLD_SKIP_COUNT ? skip_names[part] : "";
}

// How many frames each part is given to settle before it is measured (the
// fog's froxels, the anti-aliasing's history, the culling a frame behind)
#define COSTS_SETTLE_FRAMES 40

void world_render_costs(world_t *world, int frames_each)
{
	if (world->render_costs.running || world->shader_profile.running)
	{
		return;
	}
	SDL_zero(world->render_costs);
	world->render_costs.running = true;
	world->render_costs.frames_each = SDL_clamp(frames_each > 0 ? frames_each : 300, 20, 5000);
	world->render_costs.skip_before = world->render_skip;
	world->render_costs.last_counter = SDL_GetPerformanceCounter();
	// (what is left out already stays out all along: the parts are
	// measured on top of it; one of those costs nothing more)
	SDL_Log("Render costs: measuring, %d frames with each of %d parts left out in turn and as many with everything between them (about %d "
		"frames in all); leave the camera alone%s%s", world->render_costs.frames_each, WORLD_SKIP_COUNT,
		(2 * WORLD_SKIP_COUNT + 1) * (world->render_costs.frames_each + COSTS_SETTLE_FRAMES),
		world->settings->render.vsync ? "; VSYNC IS ON: the numbers will mean nothing" : "",
		world->settings->render.max_fps > 0.0f ? "; MAX_FPS IS SET: the numbers will mean nothing" : "");
}

// The costs' measuring, a frame on: the frame just done counted to the
// step it was of, the next step begun when this one has its frames, all
// told at the end
static void costs_step(world_t *world)
{
	uint64_t now = SDL_GetPerformanceCounter();
	double milliseconds = (double)(now - world->render_costs.last_counter) * 1000.0 / (double)SDL_GetPerformanceFrequency();
	int step = world->render_costs.step;
	double *sum;

	if (!world->render_costs.running)
	{
		return;
	}
	sum = step % 2 == 0 ? &world->render_costs.whole[step / 2] : &world->render_costs.without[(step - 1) / 2];
	world->render_costs.last_counter = now;
	if (world->render_costs.frame >= COSTS_SETTLE_FRAMES)
	{
		*sum += milliseconds;
	}
	world->render_costs.frame++;
	if (world->render_costs.frame < COSTS_SETTLE_FRAMES + world->render_costs.frames_each)
	{
		return;
	}
	*sum /= (double)world->render_costs.frames_each;
	step++;
	world->render_costs.step = step;
	world->render_costs.frame = 0;
	if (step <= 2 * WORLD_SKIP_COUNT)
	{
		world->render_skip = world->render_costs.skip_before | (step % 2 == 0 ? 0 : 1u << ((step - 1) / 2));
		return;
	}
	{
		double least = world->render_costs.whole[0];
		double most = world->render_costs.whole[0];
		double mean = 0.0;
		double told = 0.0;

		for (int k = 0; k <= WORLD_SKIP_COUNT; k++)
		{
			least = SDL_min(least, world->render_costs.whole[k]);
			most = SDL_max(most, world->render_costs.whole[k]);
			mean += world->render_costs.whole[k] / (double)(WORLD_SKIP_COUNT + 1);
		}
		SDL_Log("Render costs: a frame with everything%s %.2f ms (%.0f a second) on average, from %.2f to %.2f over the %d times it was "
			"measured; each part below is against the two on either side of it", world->render_costs.skip_before != 0
			? " but what render_skip or render_only left out (those parts cost nothing below)" : "", mean, 1000.0 / SDL_max(mean, 1e-3), least,
			most, WORLD_SKIP_COUNT + 1);
		for (int part = 0; part < WORLD_SKIP_COUNT; part++)
		{
			double whole = 0.5 * (world->render_costs.whole[part] + world->render_costs.whole[part + 1]);
			double saved = whole - world->render_costs.without[part];
			// (how far the two frames with everything round it are apart:
			// the cost is no surer than that)
			double unsure = SDL_fabs(world->render_costs.whole[part] - world->render_costs.whole[part + 1]);

			told += saved;
			SDL_Log("Render costs:   %-10s costs %+.2f ms (%+.0f%% of the frame), give or take %.2f", skip_names[part], saved,
				100.0 * saved / SDL_max(whole, 1e-3), unsure);
		}
		SDL_Log("Render costs: the parts together %.2f ms of the %.2f; the rest is what they share and what cannot be left out (the shadow "
			"maps, the culling, the simulations, the post processing, the CPU)", told, mean);
	}
	world->render_skip = world->render_costs.skip_before;
	world->render_costs.running = false;
}

// --- The stutters' hunt (world.h) ---------------------------------------------

#define HUNT_SETTLE_SECONDS 1.5
#define HUNT_PARTS (WORLD_SKIP_COUNT + WORLD_HUNT_COUNT)

static const char *const hunt_names[WORLD_HUNT_COUNT] = { "far_shadow", "near_shadow", "cloud_work", "grass_scatter", "objects_cull" };

static int compare_floats(const void *first, const void *second)
{
	float a = *(const float *)first;
	float b = *(const float *)second;

	return a < b ? -1 : (a > b ? 1 : 0);
}

// What a step of the hunt leaves out: put in force
static void hunt_apply(world_t *world, int step)
{
	int part = step >= 1 && step <= HUNT_PARTS ? step - 1 : -1;

	world->render_skip = world->stutter_hunt.skip_before | (part >= 0 && part < WORLD_SKIP_COUNT ? 1u << part : 0u);
	world->background_skip = part >= WORLD_SKIP_COUNT ? 1u << (part - WORLD_SKIP_COUNT) : 0u;
	world->far_shadow_off = world->stutter_hunt.far_shadow_was_off || (world->background_skip & (1u << WORLD_HUNT_FAR_SHADOW)) != 0u;
	world->near_shadow_off = world->stutter_hunt.near_shadow_was_off || (world->background_skip & (1u << WORLD_HUNT_NEAR_SHADOW)) != 0u;
}

static const char *hunt_step_name(int step)
{
	if (step == 0)
	{
		return "everything";
	}
	if (step > HUNT_PARTS)
	{
		return "everything again";
	}
	return step - 1 < WORLD_SKIP_COUNT ? skip_names[step - 1] : hunt_names[step - 1 - WORLD_SKIP_COUNT];
}

// The stutters that come on a clock (found with stutter_times: one every
// three seconds, a frame or two long): two of them this far apart, give or
// take the slack, are counted as beats of that series. Stutters nearer each
// other than a moment are one
#define HUNT_SERIES_SECONDS 3.0
#define HUNT_SERIES_SLACK_SECONDS 0.035
#define HUNT_SAME_SECONDS 0.1
#define HUNT_TIMES_MOST 512

// The step's frames counted: its usual frame (the median), those much
// longer, the longest, and the beats of the series
static void hunt_count(world_t *world)
{
	int step = world->stutter_hunt.step;
	int count = world->stutter_hunt.frame_count;
	float *frames = world->stutter_hunt.frames;
	double seconds = 0.0;
	double worst = 0.0;
	double usual;
	int stutters = 0;
	int beats = 0;
	// (when each stutter was, those a moment apart taken as one, for the
	// series: as many as a step can hold on its clock, and some)
	double times[HUNT_TIMES_MOST];
	int time_count = 0;
	float *sorted = SDL_malloc(sizeof(float) * (size_t)SDL_max(count, 1));

	if (sorted == NULL)
	{
		return;
	}
	for (int k = 0; k < count; k++)
	{
		sorted[k] = frames[k];
		worst = SDL_max(worst, (double)frames[k]);
	}
	SDL_qsort(sorted, (size_t)count, sizeof(float), compare_floats);
	usual = count > 0 ? (double)sorted[count / 2] : 0.0;
	SDL_free(sorted);
	for (int k = 0; k < count; k++)
	{
		seconds += (double)frames[k] * 0.001;
		if ((double)frames[k] <= usual + world->stutter_hunt.over_milliseconds)
		{
			continue;
		}
		stutters++;
		if (time_count < HUNT_TIMES_MOST && (time_count == 0 || seconds - times[time_count - 1] > HUNT_SAME_SECONDS))
		{
			times[time_count++] = seconds;
		}
	}
	// The series: a stutter with another one its period before or after
	for (int k = 0; k < time_count; k++)
	{
		bool paired = false;

		for (int other = 0; other < time_count && !paired; other++)
		{
			paired = SDL_fabs(SDL_fabs(times[other] - times[k]) - HUNT_SERIES_SECONDS) <= HUNT_SERIES_SLACK_SECONDS;
		}
		beats += paired ? 1 : 0;
	}
	world->stutter_hunt.told[step].frames = count;
	world->stutter_hunt.told[step].beats = beats;
	world->stutter_hunt.told[step].stutters = stutters;
	world->stutter_hunt.told[step].usual = usual;
	world->stutter_hunt.told[step].worst = worst;
	world->stutter_hunt.told[step].seconds = seconds;
}

// What the hunt found up to the step before this one, told; and what it
// changed put back
static void hunt_end(world_t *world, int steps_done)
{
	double whole = 0.0;
	int wholes = 0;

	hunt_apply(world, 0);
	world->render_skip = world->stutter_hunt.skip_before;
	world->background_skip = 0u;
	// (the terminal written to again: the table below)
	frame_profile_set_quiet(false);
	SDL_free(world->stutter_hunt.frames);
	world->stutter_hunt.frames = NULL;
	world->stutter_hunt.running = false;
	// (the stutters a second with everything: the first step's and, if it
	// got there, the last one's)
	for (int step = 0; step < steps_done; step++)
	{
		if ((step == 0 || step > HUNT_PARTS) && world->stutter_hunt.told[step].seconds > 0.0)
		{
			whole += (double)world->stutter_hunt.told[step].stutters / world->stutter_hunt.told[step].seconds;
			wholes++;
		}
	}
	whole = wholes > 0 ? whole / (double)wholes : 0.0;
	SDL_Log("Stutter hunt: a stutter is a frame %.1f ms longer than its step's usual one; each step %.0f s, a part left out in each",
		world->stutter_hunt.over_milliseconds, world->stutter_hunt.seconds_each);
	SDL_Log("Stutter hunt: \"3 s beats\": the stutters with another one %.0f s before or after, those of the series on that clock (about %.0f "
		"in a step while it goes on)", HUNT_SERIES_SECONDS, world->stutter_hunt.seconds_each / HUNT_SERIES_SECONDS);
	SDL_Log("Stutter hunt:   %-17s %9s %8s %9s %10s %9s %10s", "left out", "usual ms", "frames", "stutters", "a second", "worst ms", "3 s beats");
	for (int step = 0; step < steps_done; step++)
	{
		double a_second = world->stutter_hunt.told[step].seconds > 0.0
			? (double)world->stutter_hunt.told[step].stutters / world->stutter_hunt.told[step].seconds : 0.0;
		bool a_part = step >= 1 && step <= HUNT_PARTS;

		// (the series gone: next to none of the beats the first step had)
		bool series_gone = a_part && world->stutter_hunt.told[0].beats >= 3
			&& world->stutter_hunt.told[step].beats * 4 <= world->stutter_hunt.told[0].beats;

		SDL_Log("Stutter hunt:   %-17s %9.2f %8d %9d %10.2f %9.1f %10d%s%s", a_part ? hunt_step_name(step) : (step == 0 ? "(nothing)" : "(nothing, again)"),
			world->stutter_hunt.told[step].usual, world->stutter_hunt.told[step].frames, world->stutter_hunt.told[step].stutters, a_second,
			world->stutter_hunt.told[step].worst, world->stutter_hunt.told[step].beats,
			a_part && whole > 0.0 && a_second < 0.5 * whole ? "   <-- fewer than half" : "", series_gone ? "   <-- the 3 s series gone" : "");
	}
	if (steps_done <= HUNT_PARTS + 1)
	{
		SDL_Log("Stutter hunt: stopped before its end; the steps above are those it finished");
	}
}

void world_stutter_hunt(world_t *world, double seconds_each, double over_milliseconds)
{
	if (world->stutter_hunt.running || world->render_costs.running || world->shader_profile.running)
	{
		return;
	}
	SDL_zero(world->stutter_hunt);
	world->stutter_hunt.seconds_each = SDL_clamp(seconds_each > 0.0 ? seconds_each : 20.0, 2.0, 600.0);
	world->stutter_hunt.over_milliseconds = over_milliseconds > 0.0 ? over_milliseconds : 1.5;
	// (as many frames as a step can have at a few thousand a second)
	world->stutter_hunt.frame_capacity = (int)(world->stutter_hunt.seconds_each * 4000.0);
	world->stutter_hunt.frames = SDL_malloc(sizeof(float) * (size_t)world->stutter_hunt.frame_capacity);
	if (world->stutter_hunt.frames == NULL)
	{
		return;
	}
	world->stutter_hunt.running = true;
	world->stutter_hunt.skip_before = world->render_skip;
	world->stutter_hunt.far_shadow_was_off = world->far_shadow_off;
	world->stutter_hunt.near_shadow_was_off = world->near_shadow_off;
	world->stutter_hunt.last_counter = SDL_GetPerformanceCounter();
	world->stutter_hunt.step_began = world->stutter_hunt.last_counter;
	hunt_apply(world, 0);
	SDL_Log("Stutter hunt: %.0f s with everything, then with each of %d parts left out in turn, then with everything again (%.0f minutes "
		"in all); leave the camera alone. stutter_hunt stop ends it and tells what it has", world->stutter_hunt.seconds_each, HUNT_PARTS,
		(double)(HUNT_PARTS + 2) * (world->stutter_hunt.seconds_each + HUNT_SETTLE_SECONDS) / 60.0);
	// (nothing written to the terminal from here to the table, the
	// stutters' own lines neither: writing them makes stutters)
	frame_profile_set_quiet(true);
}

void world_stutter_hunt_stop(world_t *world)
{
	if (world->stutter_hunt.running)
	{
		hunt_end(world, world->stutter_hunt.step);
	}
}

// The hunt, a frame on: the frame just done kept for its step, the next
// step begun when this one's time is up, all told after the last
static void hunt_step(world_t *world)
{
	uint64_t now = SDL_GetPerformanceCounter();
	double frequency = (double)SDL_GetPerformanceFrequency();
	double milliseconds = (double)(now - world->stutter_hunt.last_counter) * 1000.0 / frequency;
	double since = (double)(now - world->stutter_hunt.step_began) / frequency;

	if (!world->stutter_hunt.running)
	{
		return;
	}
	world->stutter_hunt.last_counter = now;
	// (the first while not counted: what was switched settles, a shadow
	// map switched back on is drawn again)
	if (since >= HUNT_SETTLE_SECONDS && world->stutter_hunt.frame_count < world->stutter_hunt.frame_capacity)
	{
		world->stutter_hunt.frames[world->stutter_hunt.frame_count++] = (float)milliseconds;
	}
	if (since < HUNT_SETTLE_SECONDS + world->stutter_hunt.seconds_each)
	{
		return;
	}
	hunt_count(world);
	world->stutter_hunt.step++;
	world->stutter_hunt.frame_count = 0;
	world->stutter_hunt.step_began = now;
	if (world->stutter_hunt.step > HUNT_PARTS + 1)
	{
		hunt_end(world, world->stutter_hunt.step);
		return;
	}
	hunt_apply(world, world->stutter_hunt.step);
	// (in the game's console alone: the terminal is left alone meanwhile)
	SDL_LogInfo(CONSOLE_LOG_GAME_ONLY, "Stutter hunt: %d of %d, without %s", world->stutter_hunt.step + 1, HUNT_PARTS + 2,
		hunt_step_name(world->stutter_hunt.step));
}

// The shaders' parts that can be left out (world.h's shader_skip), a group
// at a time: the plants' as data/shaders/plant_parts.glsl numbers them
static const char *const plant_part_names[] =
{
	"shadows", "clouds", "lights", "water", "bark_maps", "bark_shine", "moss_snow", "surroundings", "leaf_through", "leaf_colour", "haze",
	"wind", "sky_light", "crown_shade", "snow_sag"
};

typedef struct
{
	const char *name;
	const char *const *part_names;
	int part_count;
} shader_group_t;

static const shader_group_t shader_groups[WORLD_SHADER_GROUP_COUNT] =
{
	{ "plants", plant_part_names, (int)SDL_arraysize(plant_part_names) }
};

_Static_assert(SDL_arraysize(plant_part_names) <= WORLD_SHADER_PARTS_MOST, "more parts than world.h's shader_profile has room for");

int world_shader_group(const char *name)
{
	for (int group = 0; group < WORLD_SHADER_GROUP_COUNT; group++)
	{
		if (SDL_strcmp(name, shader_groups[group].name) == 0)
		{
			return group;
		}
	}
	return -1;
}

const char *world_shader_group_name(int group)
{
	return group >= 0 && group < WORLD_SHADER_GROUP_COUNT ? shader_groups[group].name : "";
}

int world_shader_part_count(int group)
{
	return group >= 0 && group < WORLD_SHADER_GROUP_COUNT ? shader_groups[group].part_count : 0;
}

const char *world_shader_part_name(int group, int part)
{
	return part >= 0 && part < world_shader_part_count(group) ? shader_groups[group].part_names[part] : "";
}

void world_shader_profile(world_t *world, int group, int frames_each)
{
	int part_count = world_shader_part_count(group);

	if (world->shader_profile.running || world->render_costs.running || part_count == 0)
	{
		return;
	}
	SDL_zero(world->shader_profile);
	world->shader_profile.running = true;
	world->shader_profile.group = group;
	world->shader_profile.frames_each = SDL_clamp(frames_each > 0 ? frames_each : 500, 20, 5000);
	world->shader_profile.skip_before = world->shader_skip[group];
	world->shader_profile.last_counter = SDL_GetPerformanceCounter();
	SDL_Log("Shader profile: measuring the %s' shaders, %d frames with each of %d parts of their work left out in turn and as many with "
		"everything between them (about %d frames in all; the picture goes wrong meanwhile; the shaders must have been compiled with "
		"SHADER_DEFINES=-DSHADER_PROFILE, the Makefile says how: else every part costs nothing); leave the camera alone%s%s",
		shader_groups[group].name, world->shader_profile.frames_each, part_count,
		(2 * part_count + 1) * (world->shader_profile.frames_each + COSTS_SETTLE_FRAMES),
		world->settings->render.vsync ? "; VSYNC IS ON: the numbers will mean nothing" : "",
		world->settings->render.max_fps > 0.0f ? "; MAX_FPS IS SET: the numbers will mean nothing" : "");
}

// The shaders' measuring, a frame on (as costs_step, a group's parts for
// the picture's)
static void profile_step(world_t *world)
{
	uint64_t now = SDL_GetPerformanceCounter();
	double milliseconds = (double)(now - world->shader_profile.last_counter) * 1000.0 / (double)SDL_GetPerformanceFrequency();
	int group = world->shader_profile.group;
	int step = world->shader_profile.step;
	int part_count;
	double *sum;

	if (!world->shader_profile.running)
	{
		return;
	}
	part_count = shader_groups[group].part_count;
	sum = step % 2 == 0 ? &world->shader_profile.whole[step / 2] : &world->shader_profile.without[(step - 1) / 2];
	world->shader_profile.last_counter = now;
	if (world->shader_profile.frame >= COSTS_SETTLE_FRAMES)
	{
		*sum += milliseconds;
	}
	world->shader_profile.frame++;
	if (world->shader_profile.frame < COSTS_SETTLE_FRAMES + world->shader_profile.frames_each)
	{
		return;
	}
	*sum /= (double)world->shader_profile.frames_each;
	step++;
	world->shader_profile.step = step;
	world->shader_profile.frame = 0;
	if (step <= 2 * part_count)
	{
		world->shader_skip[group] = world->shader_profile.skip_before | (step % 2 == 0 ? 0 : 1u << ((step - 1) / 2));
		return;
	}
	{
		double least = world->shader_profile.whole[0];
		double most = world->shader_profile.whole[0];
		double mean = 0.0;
		double told = 0.0;

		for (int k = 0; k <= part_count; k++)
		{
			least = SDL_min(least, world->shader_profile.whole[k]);
			most = SDL_max(most, world->shader_profile.whole[k]);
			mean += world->shader_profile.whole[k] / (double)(part_count + 1);
		}
		SDL_Log("Shader profile: the %s; a frame with all of their work%s%s %.2f ms (%.0f a second) on average, from %.2f to %.2f over the "
			"%d times it was measured; each part below is against the two on either side of it", shader_groups[group].name,
			world->shader_profile.skip_before != 0 ? " but what shader_skip left out" : "",
			world->render_skip != 0 ? ", of the picture render_skip or render_only left" : "", mean, 1000.0 / SDL_max(mean, 1e-3), least, most,
			part_count + 1);
		for (int part = 0; part < part_count; part++)
		{
			double whole = 0.5 * (world->shader_profile.whole[part] + world->shader_profile.whole[part + 1]);
			double saved = whole - world->shader_profile.without[part];
			double unsure = SDL_fabs(world->shader_profile.whole[part] - world->shader_profile.whole[part + 1]);

			told += saved;
			SDL_Log("Shader profile:   %-13s costs %+.3f ms (%+.1f%% of the frame), give or take %.3f", shader_groups[group].part_names[part],
				saved, 100.0 * saved / SDL_max(whole, 1e-3), unsure);
		}
		SDL_Log("Shader profile: the parts together %.2f ms; not what the %s cost in all (gpu_costs tells that): the rest is what cannot be "
			"left out (the pixels cut away, the picture read, the vertices), and a part left out can make another cheaper or dearer",
			told, shader_groups[group].name);
	}
	world->shader_skip[group] = world->shader_profile.skip_before;
	world->shader_profile.running = false;
}

void world_render(world_t *world, camera_t *camera, const world_render_options_t *options, int pixel_width, int pixel_height)
{
	// (the player's settings, the map's on top: as they are now)
	world_refresh_settings(world);
	costs_step(world);
	profile_step(world);
	hunt_step(world);
	world->objects.draw_skip = (skipped(world, WORLD_SKIP_OBJECTS) ? OBJECTS_SKIP_OTHERS : 0u)
		| (skipped(world, WORLD_SKIP_PLANTS) ? OBJECTS_SKIP_PLANTS : 0u) | (skipped(world, WORLD_SKIP_IMPOSTORS) ? OBJECTS_SKIP_IMPOSTORS : 0u)
		| (skipped(world, WORLD_SKIP_PLANT_LIGHT) ? OBJECTS_SKIP_PLANT_LIGHT : 0u);
	// The temporal anti-aliasing: the buildings drawn a fraction of a pixel
	// off (eight places in turn; prop_vertex.glsl), the rest as it is; the
	// camera's view kept for the reprojection
	world->temporal_jitter[0] = 0.0f;
	world->temporal_jitter[1] = 0.0f;
	// (only while the eye goes forward or back, when asked: a millimeter a
	// frame along where it looks, more that way than sideways, and a
	// quarter of a second after it stops; turning round, going sideways or
	// standing is not: Radu, things far off flickered with it standing)
	{
		vec3_t eye = camera->eye_position;
		float dx = eye.x - world->temporal_last_eye.x;
		float dy = eye.y - world->temporal_last_eye.y;
		float dz = eye.z - world->temporal_last_eye.z;
		vec4_t near_point = mat4_transform(camera->inverse_view_projection, (vec4_t){ 0.0f, 0.0f, -1.0f, 1.0f });
		vec4_t far_point = mat4_transform(camera->inverse_view_projection, (vec4_t){ 0.0f, 0.0f, 1.0f, 1.0f });
		float fx = far_point.x / far_point.w - near_point.x / near_point.w;
		float fy = far_point.y / far_point.w - near_point.y / near_point.w;
		float fz = far_point.z / far_point.w - near_point.z / near_point.w;
		float length = SDL_sqrtf(fx * fx + fy * fy + fz * fz);
		float along = length > 1e-6f ? (dx * fx + dy * fy + dz * fz) / length : 0.0f;
		float moved_squared = dx * dx + dy * dy + dz * dz;

		if (along * along > 1e-6f && along * along > 0.5f * moved_squared)
		{
			world->temporal_moving_until = world->elapsed_seconds + 0.25;
		}
		world->temporal_last_eye = eye;
		world->temporal_active = world->lit_render.taa && !skipped(world, WORLD_SKIP_TAA)
			&& (!world->settings->render.taa_when_moving || world->elapsed_seconds < world->temporal_moving_until);
	}
	if (world->temporal_active)
	{
		float scale = SDL_clamp(world->lit_render.render_scale, 0.25f, 2.0f);
		int width = SDL_max((int)SDL_lroundf((float)pixel_width * scale), 1);
		int height = SDL_max((int)SDL_lroundf((float)pixel_height * scale), 1);
		uint32_t index = world->temporal_frame % 8u + 1u;

		world->temporal_frame++;
		world->temporal_view_projection = camera->view_projection_relative;
		world->temporal_inverse = camera->inverse_view_projection_relative;
		world->temporal_eye = camera->eye_position;
		// (in clip space: a pixel is 2 / the size)
		world->temporal_jitter[0] = (halton(index, 2u) - 0.5f) * 2.0f / (float)width;
		world->temporal_jitter[1] = (halton(index, 3u) - 0.5f) * 2.0f / (float)height;
	}
	render_frame(world, camera, options, pixel_width, pixel_height);
}
