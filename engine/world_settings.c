// The world following its settings (world.h: world_follow_settings,
// world_apply_render_settings, world_regrow)

#include "world.h"
#include "water_gpu.h"

#include <SDL3/SDL.h>

#include "material_map.h"
#include "populate.h"

// How far the light moves as the day goes before the shadows are drawn
// again (degrees)
#define DAY_SHADOW_STEP_DEGREES 0.2f

// The snow (update_snow_amount below, ground_overlay.comp): how fast it
// covers things at full snowfall, how fast it melts after the winter
// (things load slower than the ground, a minute: ground_overlay.comp's;
// the branches step by step through their winter pictures)
static const float SNOW_THINGS_FILL_SECONDS = 300.0f;
static const float SNOW_MELT_SECONDS = 240.0f;
// Through the winter it melts this much slower (some mild days), not at all
// never: snow comes and goes all winter
static const float SNOW_WINTER_MELT_SHARE = 0.15f;
// A map started in the winter: this much of it to start with, times how far into the winter (as from the snow before)
static const float SNOW_START_SHARE = 0.5f;

// There are no seasons in the engine (to be made again another way). The
// snow gathering on things, the snow on the ground and the ice on the water
// (world_render.c) stay as code and get no winter
static const bool SNOW_FOLLOWS_THE_WEATHER = false;

// winter: how cold it is (0 the snow melts .. 1 it stays)
static void update_snow_amount(world_t *world, float winter)
{
	objects_t *objects = &world->objects;
	float seconds = (float)SDL_clamp(world->elapsed_seconds - world->snow_seconds, 0.0, 5.0);
	float snowfall = rain_intensity(&world->rain, &world->settings->render) * SDL_min(4.0f * winter, 1.0f);

	if (!world->snow_started)
	{
		objects->snow_amount = SNOW_START_SHARE * winter;
		world->snow_started = true;
	}
	else
	{
		objects->snow_amount += snowfall * seconds / SNOW_THINGS_FILL_SECONDS
			- (1.0f - (1.0f - SNOW_WINTER_MELT_SHARE) * winter) * seconds / SNOW_MELT_SECONDS;
		objects->snow_amount = SDL_clamp(objects->snow_amount, 0.0f, 1.0f);
	}
	world->snow_seconds = world->elapsed_seconds;
	// (the branches sag under it: their shadows follow now and then)
	if (SDL_fabsf(objects->snow_amount - world->snow_shadowed) > 0.05f)
	{
		world->snow_shadowed = objects->snow_amount;
		objects->far_shadow_dirty = true;
		objects->near_shadow_dirty = true;
	}
}

// Settings the interface changes that are used outside the renderers' own
// per frame reads
void world_refresh_settings(world_t *world)
{
	if (world->player_settings != NULL)
	{
		settings_with_map(&world->map_effective_settings, world->player_settings, &world->map_settings);
	}
}

void world_follow_settings(world_t *world)
{
	// (the player's settings, the map's on top: as they are now)
	world_refresh_settings(world);
	const render_settings_t *render = &world->settings->render;

	world->objects.draw_distance_scale = SDL_max(world->settings->objects.draw_distance_scale, 0.01f);
	world->objects.tiny_boxes_pixels = world->settings->objects.tiny_boxes_pixels;
	world->objects.lod_enabled = world->settings->objects.lod;
	// (the snow on things: its code kept, not called while nothing says
	// when it snows)
	if (SNOW_FOLLOWS_THE_WEATHER)
	{
		update_snow_amount(world, 0.0f);
	}
	objects_update_hidden(&world->objects);
	world->objects.lod_distance_scale = world->settings->objects.lod_distance_scale;
	world->objects.lod_foliage_kept = world->settings->objects.lod_foliage_kept;
	world->objects.leaves_prepass = world->settings->objects.leaves_prepass;
	world->objects.leaves_before_bark = world->settings->objects.leaves_before_bark;
	world->objects.lod_full_detail_meters = world->settings->objects.lod_full_detail_meters;
	world->objects.prop_lod_pixels = world->settings->objects.prop_lod_pixels;
	world->objects.wood_lod_nearer = world->settings->objects.wood_lod_nearer;
	world->objects.cull_shrink = world->settings->objects.cull_shrink;
	world->objects.occlusion_shrink = world->settings->objects.occlusion_shrink;
	world->objects.underwater_hide_meters = world->settings->objects.underwater_hide_meters;
	world->objects.textures.streaming = world->settings->render.texture_streaming;
	world->objects.texture_full_meters = world->settings->render.texture_full_meters;
	// The shadows follow the light: at once when it is moved by hand, in
	// steps as the day goes (each step redraws the shadow maps)
	{
		const render_settings_t *lit = &world->lit_render;
		// (the near map's still layer drawn a part a frame: it follows the
		// sun as fast as it is drawn, no step to wait for)
		float step = render->day_cycle && render->near_shadow_draw_seconds <= 0.0f ? DAY_SHADOW_STEP_DEGREES : 0.0f;
		float azimuth_change = SDL_fabsf(lit->sun_azimuth_degrees - world->drawn_sun_azimuth);

		azimuth_change = SDL_min(azimuth_change, 360.0f - azimuth_change);
		if (azimuth_change > step || SDL_fabsf(lit->sun_elevation_degrees - world->drawn_sun_elevation) > step)
		{
			world->drawn_sun_azimuth = lit->sun_azimuth_degrees;
			world->drawn_sun_elevation = lit->sun_elevation_degrees;
			// The near map only: the far one follows the light by its own
			// steps (render.far_shadow_turn_degrees). Marked as the
			// ground changing, the editor (which redraws the far map for
			// edits) redrew it at every step of the day
			world->near_shadow.needs_render = true;
			world->near_shadow_reasons |= NEAR_SHADOW_FOR_LIGHT;
		}
	}
}

// Rebuilds what the render settings size at creation: the terrain
// textures and the shadow maps
void world_apply_render_settings(world_t *world)
{
	// (the player's settings, the map's on top: as they are now)
	world_refresh_settings(world);
	materials_destroy(&world->renderer.materials);
	if (!materials_load(&world->renderer.materials, &world->settings->render))
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Reloading the terrain materials failed");
	}
	shadow_map_destroy(&world->near_shadow);
	shadow_map_destroy(&world->shadow);
	// (the still layer being drawn went with the map)
	world->near_still_drawing = false;
	world->far_next_drawing = false;
	shadow_map_create(&world->shadow, world->settings->render.shadow_map_size);
	shadow_map_create(&world->near_shadow, world->settings->render.shadow_map_size > 0 ? world->settings->render.near_shadow_map_size : 0);
	world->shadow.needs_render = true;
	world->near_shadow.needs_render = true;
	world->last_shadow_render_seconds = 0.0;
	world->last_near_shadow_render_seconds = 0.0;
	SDL_Log("Graphics rebuilt: textures %d, anisotropy %.0f, shadow maps %d and %d", world->settings->render.texture_size,
		(double)world->settings->render.anisotropy, world->shadow.size, world->near_shadow.size);
}

void world_regrow(world_t *world)
{
	world_regrow_categories(world, UINT32_MAX);
}

void world_regrow_categories(world_t *world, uint32_t category_mask)
{
	// (the player's settings, the map's on top: as they are now)
	world_refresh_settings(world);
	objects_clear_spawned(&world->objects, category_mask);
	// (the water as it stands now: the willows and reeds go by it)
	water_gpu_sync(&world->water, &world->terrain);
	// (each time elsewhere: the same seed grew the same trees again)
	world->regrow_count++;
	populate_map_categories(&world->objects, &world->terrain, &world->water, &world->settings->objects, category_mask, world->regrow_count);
	// (off for now, TODO.md's "Trees in a wood")
	// objects_find_woods(&world->objects);
	material_map_restamp(&world->terrain, &world->objects);
	// (the light round the eye was worked out under what stood there before)
	world->ray_scene.made = false;
	world->sky_window.stale = true;
}

bool world_place_cliffs(world_t *world, float from_x, float from_z, place_cliffs_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	// (the water as it stands now: none of it is touched)
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_cliffs(&world->objects, &world->terrain, &world->water, from_x, from_z, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	world_touch_water(world);
	return placed;
}

bool world_place_boulders(world_t *world, place_boulders_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_boulders(&world->objects, &world->terrain, &world->water, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	return placed;
}

bool world_place_trees(world_t *world, place_trees_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_trees(&world->objects, &world->terrain, &world->water, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	return placed;
}

bool world_place_river(world_t *world, float from_x, float from_z, const char *bridge_type, bool with_mill, place_river_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_river(&world->objects, &world->terrain, &world->water, from_x, from_z, bridge_type, with_mill, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	world_touch_water(world);
	return placed;
}

bool world_place_shrubs(world_t *world, place_shrubs_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_shrubs(&world->objects, &world->terrain, &world->water, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	return placed;
}

bool world_place_wood(world_t *world, place_wood_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_wood(&world->objects, &world->terrain, &world->water, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	return placed;
}

bool world_place_plants(world_t *world, place_plants_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_plants(&world->objects, &world->terrain, &world->water, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	return placed;
}

bool world_place_rocks(world_t *world, place_rocks_result_t *result)
{
	bool placed;

	world_refresh_settings(world);
	water_gpu_sync(&world->water, &world->terrain);
	placed = place_rocks(&world->objects, &world->terrain, &world->water, result);
	material_map_restamp(&world->terrain, &world->objects);
	world->ray_scene.made = false;
	world->sky_window.stale = true;
	return placed;
}
