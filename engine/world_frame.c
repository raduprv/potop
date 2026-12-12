// A frame of the world (world.h: world_begin_frame, world_update_actors,
// world_simulate, world_end_frame)

#include "world.h"

#include <SDL3/SDL.h>

#include "profile.h"
#include "water_gpu.h"

static double milliseconds_since(uint64_t start)
{
	return 1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency();
}

void world_begin_frame(world_t *world, double frame_seconds)
{
	// (the player's settings, the map's on top: as they are now)
	world_refresh_settings(world);
	const render_settings_t *render = &world->settings->render;

	world->elapsed_seconds += frame_seconds;
	world->sky_seconds += frame_seconds * (double)world->sky_time_scale;
	if (render->day_cycle && !world->day_frozen && render->day_length_minutes > 0.0f)
	{
		double days = frame_seconds / (render->day_length_minutes * 60.0);

		world->day_hour = SDL_fmod(world->day_hour + days * 24.0, 24.0);
		world->harvest_hours_pending += days * 24.0;
		world->moon_age_days = SDL_fmod(world->moon_age_days + days, (double)SDL_max(render->moon_cycle_days, 1.0f));
	}
	daylight_apply(&world->settings->render, world->day_hour, world->moon_age_days, &world->lit_render, &world->daylight);
	// The houses' windows by the hour (objects_light_windows)
	objects_light_windows(&world->objects, world->day_hour, world->lit_render.night_amount);
	// The modules' moving parts, by their states (a mill's sails, a crane)
	objects_update_modules(&world->objects, (float)frame_seconds);
	// The rain follows the simulation's; it dims the light the frame is
	// drawn with
	world->rain.raining = world->water.raining;
	rain_update(&world->rain, (float)frame_seconds);
	rain_dim_light(&world->rain, &world->settings->render, &world->lit_render);
	trace_mark("the light");
	// Models and textures written while the game runs (the converter,
	// potop_plant) show at once
	// (their files looked at a few each frame; all of them at once, every
	// second, was a frame a few milliseconds longer every second)
	if (objects_files_changed_some(&world->objects, (float)frame_seconds))
	{
		// (a type's collision data being built from a model on the
		// physics' thread: not let go under it)
		if (physics_reads_models(&world->physics))
		{
			physics_wait(&world->physics);
		}
		if (objects_reload_changed(&world->objects))
		{
			world->terrain.shadow_dirty = true;
		}
	}
	trace_mark("models changed on disk");
	// The ground under the buildings (what stands changed, or the map)
	ground_footprints_update(&world->ground_footprints, &world->terrain, &world->objects, (float)frame_seconds);
	trace_mark("the ground under the buildings");
}


#define DOOR_LINK_OUT_METERS 0.9f       // a door's way through: its ends this far out before and behind its leaf

void world_update_door_links(world_t *world)
{
	// The doors as ways through what they stand in (navigation_link_t): each
	// its two ends a little out before and behind its leaf's middle, open
	// or shut as it is now
	{
		static uint32_t module_ids[NAVIGATION_LINKS_MAX];
		static int door_parts[NAVIGATION_LINKS_MAX];
		static navigation_link_t links[NAVIGATION_LINKS_MAX];
		int door_count = objects_door_list(&world->objects, module_ids, door_parts, NAVIGATION_LINKS_MAX);
		int link_count = 0;

		for (int k = 0; k < door_count; k++)
		{
			objects_door_info_t door;
			float middle_x;
			float middle_z;

			// (a door drawn on a wall: no way through it)
			if (!objects_door_info(&world->objects, module_ids[k], door_parts[k], &door) || !door.passage)
			{
				continue;
			}
			middle_x = door.hinge[0] + door.along[0] * door.width * 0.5f;
			middle_z = door.hinge[2] + door.along[2] * door.width * 0.5f;
			links[link_count].a[0] = middle_x + door.swing[0] * DOOR_LINK_OUT_METERS;
			links[link_count].a[1] = middle_z + door.swing[2] * DOOR_LINK_OUT_METERS;
			links[link_count].b[0] = middle_x - door.swing[0] * DOOR_LINK_OUT_METERS;
			links[link_count].b[1] = middle_z - door.swing[2] * DOOR_LINK_OUT_METERS;
			links[link_count].open = door.open && !door.moving;
			link_count++;
		}
		if (link_count > 0 || world->navigation.link_count > 0)
		{
			navigation_set_links(&world->navigation, links, link_count);
		}
	}
}

void world_update_actors(world_t *world, float seconds)
{
	if (world->navigation_off)
	{
		return;
	}
	// (the doors as they are now, for the ways the actors find)
	world_update_door_links(world);
	actors_move(&world->actors, &world->navigation, &world->terrain, &world->water, seconds);
	actors_update(&world->actors, seconds);
}

int world_simulate(world_t *world, double game_seconds, float focus_x, float focus_z, bool exactly_one, void (*step)(void *user, float step_seconds),
	void *user)
{
	const simulation_settings_t *simulation = &world->settings->simulation;
	const float step_seconds = 1.0f / (float)SDL_max(1, simulation->steps_per_second);
	uint64_t start = SDL_GetPerformanceCounter();
	int steps = 0;

	// (the bodies near the eye are made first; round the actors too: they
	// stand on them, their straight walks stop at them)
	physics_set_focus(&world->physics, focus_x, focus_z);
	for (int a = 0; a < world->actors.count; a++)
	{
		physics_request_bodies(&world->physics, &world->objects, world->actors.actors[a].x, world->actors.actors[a].z, PHYSICS_ACTOR_BODIES_METERS);
	}
	// The water the GPU sent back since the last frame
	{
		uint64_t poll_start = SDL_GetPerformanceCounter();

		water_gpu_poll(&world->water);
		frame_profile_end(FRAME_POLL, poll_start);
		world->water_copy_milliseconds = milliseconds_since(poll_start);
	}
	trace_mark("water copies in");
	world->simulation_accumulator_seconds += game_seconds;
	if (exactly_one)
	{
		world->simulation_accumulator_seconds = step_seconds;
	}
	// As many steps as the time asks for, never more than the most per
	// frame, and none once the frame's budget is spent: a machine that
	// cannot keep up slows the game down (the time left is dropped, not owed)
	while (world->simulation_accumulator_seconds >= step_seconds)
	{
		if (steps >= simulation->maximum_steps_per_frame
			|| (steps > 0 && !exactly_one && milliseconds_since(start) >= simulation->maximum_milliseconds_per_frame))
		{
			world->simulation_accumulator_seconds = 0.0;
			break;
		}
		if (step != NULL)
		{
			step(user, step_seconds);
		}
		else
		{
			world_step(world, step_seconds);
		}
		world->simulation_accumulator_seconds -= step_seconds;
		steps++;
	}
	trace_mark("simulation steps");
	return steps;
}

// The lights the actors carry follow them (a dead or gone actor's go out)
static void follow_actor_lights(world_t *world)
{
	const uint32_t first_key = 0x40000000u;

	for (int i = 0; i < LIGHTS_MOVING_MAX; i++)
	{
		moving_light_t *moving = &world->lights.moving[i];
		int index;
		const actor_t *actor;
		const actor_type_t *type;
		float top;

		if (!moving->used || moving->key < first_key)
		{
			continue;
		}
		index = actors_find(&world->actors, moving->key - first_key);
		if (index < 0 || actors_is_dead(&world->actors, moving->key - first_key))
		{
			moving->used = false;
			continue;
		}
		actor = &world->actors.actors[index];
		type = &world->actors.types[actor->type];
		top = type->model >= 0 ? world->actors.models[type->model].bounds_maximum.y * actor->scale : 1.6f;
		// (held about at the shoulder, a step to the side)
		moving->position[0] = actor->x + SDL_cosf(actor->yaw_radians) * 0.35f;
		moving->position[1] = actor->y - actor->root_lift + top * 0.8f;
		moving->position[2] = actor->z - SDL_sinf(actor->yaw_radians) * 0.35f;
	}
}

void world_end_frame(world_t *world, const camera_t *camera, float seconds, bool held, bool exact)
{
	// (the player's settings, the map's on top: as they are now)
	world_refresh_settings(world);
	follow_actor_lights(world);
	const float step_seconds = 1.0f / (float)SDL_max(1, world->settings->simulation.steps_per_second);
	float blend = exact ? 1.0f : (float)(world->simulation_accumulator_seconds / step_seconds);
	uint64_t particles_start = SDL_GetPerformanceCounter();
	// Around the walker, or where the camera looks from above
	float eye[3] = { camera->first_person ? camera->eye_position.x : camera->target_x, camera->eye_position.y,
		camera->first_person ? camera->eye_position.z : camera->target_z };

	fireflies_update(&world->fireflies, &world->particles, &world->terrain, &world->water, eye, world->settings->render.fireflies,
		world->settings->render.day_cycle ? lights_darkness(world->daylight.sun_elevation_degrees) : 0.0f, seconds);
	object_effects_update(&world->object_effects, &world->particles, &world->objects, &world->water, eye, world->settings->objects.effects_meters,
		seconds);
	burning_update(&world->burning, &world->objects, &world->particles, seconds);
	particles_update(&world->particles, seconds, world->renderer.height_texture, water_gpu_depth_texture(&world->water), world->terrain.size,
		world->terrain.cell_size_meters);
	frame_profile_end(FRAME_PARTICLES, particles_start);
	trace_mark("fireflies, particles");
	// The water's textures, and its copy back to the CPU
	{
		uint64_t end_start = SDL_GetPerformanceCounter();

		water_gpu_end_frame(&world->water, &world->terrain, camera->target_x, camera->target_z);
		frame_profile_end(FRAME_WATER_END, end_start);
		world->water_copy_milliseconds += milliseconds_since(end_start);
	}
	trace_mark("water textures");
	// Moving bodies and the water's surface drawn between the last two
	// steps (they go at a fixed rate)
	if (!world->physics_off)
	{
		float physics_blend = blend;

		// (the physics lagging: its bodies by when its last step came,
		// world.h; a step just missed for the first time: where they are)
		if (world->physics_lagging && world->physics_step_came != 0)
		{
			double since = (double)(SDL_GetPerformanceCounter() - world->physics_step_came) / (double)SDL_GetPerformanceFrequency();

			physics_blend = (float)SDL_clamp(since / world->physics_step_apart_seconds, 0.0, 1.0);
		}
		else if (world->physics_step_missed)
		{
			physics_blend = 1.0f;
		}
		physics_interpolate(&world->physics, &world->objects, physics_blend);
		wrecks_interpolate(&world->wrecks, &world->objects, physics_blend);
		// (the plaster, the tiles, the shards: in their shader)
		world->wreck_looks.blend = physics_blend;
	}
	world->water_renderer.step_blend = world->water_frozen || held ? 1.0f : blend;
	// New or changed models' impostors (baked or from the cache; between
	// frames, as baking waits for the GPU)
	objects_update_impostors(&world->objects);
	objects_update_thumbnails(&world->objects);
	// Their textures' larger levels, as what is near wants them
	objects_stream_textures(&world->objects);
	trace_mark("physics drawn between steps, impostors");
}
