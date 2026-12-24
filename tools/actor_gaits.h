// The gaits the engine does not have yet, tried on the actors' stage
// (tools/actor_stage.c, which includes engine/actors.c before this): the
// clip picked by the speed (walk, trot, run), each changing into the next
// at the same point of its step, and a leap over what is ahead without
// stopping. What proves right here is to be asked for in actors.c.

#ifndef ACTOR_GAITS_H
#define ACTOR_GAITS_H

#include "actor_stage_ground.h"

#define GAITS_FASTER 2.6f                  // meters a second it gains in a second
#define GAITS_SLOWER 3.2f                  // and loses
#define LEAP_OVER_METERS 0.10f             // how far its middle rises over what it leaps, more than standing

typedef struct
{
	float trot_cycle_meters;
	float trot_meters_per_second;
	float run_cycle_meters;
	float run_meters_per_second;
	float leap_takeoff_pitch_degrees;
	float leap_landing_pitch_degrees;
	float leap_center_meters;
	float leap_center_ahead_meters;
	float leap_start_center_meters;
	float leap_land_center_meters;
	float leap_run_phase;
} actor_paces_t;

typedef struct
{
	actor_paces_t paces;
	int walk;                              // its actions (-1: it has none)
	int trot;
	int run;
	int leap[3];                           // off, in the air, down
	float speed_wanted;
	float turn;                            // radians a second, to its left
	float phase;                           // of its step, whichever gait it goes in (0: its hind left foot comes down)
	int leap_part;                         // 0 none, 1 off, 2 in the air, 3 down
	float leap_seconds;
	float leap_air_seconds;
	float leap_from;                       // its middle's height as it leaves the ground
	float leap_rise;                       // meters a second
	float leap_x;
	float leap_z;
	float leap_over;                       // how high what it leaps is
} actor_gaits_t;

static float wrap_unit(float value)
{
	return value - SDL_floorf(value);
}

static void actor_gaits_begin(actor_gaits_t *gaits, const actors_t *actors, int type, const char *path)
{
	static const struct
	{
		const char *name;
		size_t at;
	} names[] = {
		{ "trot_cycle_meters", offsetof(actor_paces_t, trot_cycle_meters) }, { "trot_meters_per_second", offsetof(actor_paces_t, trot_meters_per_second) },
		{ "run_cycle_meters", offsetof(actor_paces_t, run_cycle_meters) }, { "run_meters_per_second", offsetof(actor_paces_t, run_meters_per_second) },
		{ "leap_takeoff_pitch_degrees", offsetof(actor_paces_t, leap_takeoff_pitch_degrees) },
		{ "leap_landing_pitch_degrees", offsetof(actor_paces_t, leap_landing_pitch_degrees) },
		{ "leap_center_meters", offsetof(actor_paces_t, leap_center_meters) },
		{ "leap_center_ahead_meters", offsetof(actor_paces_t, leap_center_ahead_meters) },
		{ "leap_start_center_meters", offsetof(actor_paces_t, leap_start_center_meters) },
		{ "leap_land_center_meters", offsetof(actor_paces_t, leap_land_center_meters) },
		{ "leap_run_phase", offsetof(actor_paces_t, leap_run_phase) }
	};
	const actor_model_t *model = &actors->models[actors->types[type].model];
	FILE *file = fopen(path, "r");
	char line[200];

	SDL_zerop(gaits);
	while (file != NULL && fgets(line, sizeof(line), file) != NULL)
	{
		char name[100];
		float value;

		if (sscanf(line, "%99s = %f", name, &value) == 2)
		{
			for (size_t k = 0; k < SDL_arraysize(names); k++)
			{
				if (SDL_strcmp(name, names[k].name) == 0)
				{
					*(float *)((char *)&gaits->paces + names[k].at) = value;
				}
			}
		}
	}
	if (file != NULL)
	{
		fclose(file);
	}
	gaits->walk = actors->types[type].walk_action;
	gaits->trot = actor_model_find_action(model, "trot");
	gaits->run = actor_model_find_action(model, "run");
	gaits->leap[0] = actor_model_find_action(model, "leap_start");
	gaits->leap[1] = actor_model_find_action(model, "leap_air");
	gaits->leap[2] = actor_model_find_action(model, "leap_land");
}

// Where in its clip a gait's step begins (its hind left foot comes down)
static float gait_begins(const actor_gaits_t *gaits, int action)
{
	// (a run's feet fall two by two: a quarter of its step off, none of them
	// is against the trot's by more than a third)
	return action == gaits->trot ? 0.5f : (action == gaits->run ? 0.75f : 0.0f);
}

static float gait_cycle_meters(const actor_gaits_t *gaits, const actor_type_t *type, int action)
{
	return action == gaits->run ? gaits->paces.run_cycle_meters : (action == gaits->trot ? gaits->paces.trot_cycle_meters : type->walk_cycle_meters);
}

static bool is_gait(const actor_gaits_t *gaits, int action)
{
	return action >= 0 && (action == gaits->walk || action == gaits->trot || action == gaits->run);
}

// The gait for a speed: each kept a little past where the next begins
static int gait_for(const actor_gaits_t *gaits, const actor_type_t *type, const actor_t *actor, float speed)
{
	float to_trot = 0.55f * type->walk_meters_per_second + 0.45f * gaits->paces.trot_meters_per_second;
	float to_run = 0.55f * gaits->paces.trot_meters_per_second + 0.45f * gaits->paces.run_meters_per_second;

	to_trot *= actor->action == gaits->walk ? 1.08f : 0.92f;
	to_run *= actor->action == gaits->run ? 0.92f : 1.08f;
	return speed > to_run && gaits->run >= 0 ? gaits->run : (speed > to_trot && gaits->trot >= 0 ? gaits->trot : gaits->walk);
}

static void gait_set(actor_gaits_t *gaits, const actors_t *actors, actor_t *actor, int action)
{
	start_action(actors, actor, action);
	actor->action_seconds = wrap_unit(gaits->phase + gait_begins(gaits, action)) * action_length(model_of(actors, actor), action);
}

// Going at that speed from the start
static void actor_gaits_going(actor_gaits_t *gaits, actors_t *actors, actor_t *actor, float speed)
{
	actor->speed = speed;
	gaits->phase = 0.0f;
	gait_set(gaits, actors, actor, gait_for(gaits, &actors->types[actor->type], actor, speed));
	actor->previous_action = -1;
	actor->blend_left_seconds = 0.0f;
}

// Off over what is ahead if its step is there and the arc clears it
static bool leap_due(actor_gaits_t *gaits, const actors_t *actors, const actor_t *actor, const stage_ground_t *ground, float seconds)
{
	const actor_model_t *model = model_of(actors, actor);
	float cycles = actor->speed * seconds / gaits->paces.run_cycle_meters;
	float height;
	float off_meters;
	float air_seconds;
	float ahead;

	if (actor->action != gaits->run || gaits->leap[0] < 0 || gaits->leap[1] < 0 || gaits->leap[2] < 0 || wrap_unit(gaits->phase + gait_begins(gaits, gaits->run)) + cycles < 1.0f
		|| !stage_ground_obstacle(ground, actor->x, actor->z, actor->yaw_radians, &ahead, &height))
	{
		return false;
	}
	off_meters = actor->speed * action_length(model, gaits->leap[0]);
	air_seconds = 2.0f * SDL_sqrtf(2.0f * (height + LEAP_OVER_METERS) / JUMP_GRAVITY);
	gaits->leap_over = height;
	// (the arc's top nearest over it: this step, or the next one is nearer)
	return SDL_fabsf(ahead - off_meters - 0.5f * actor->speed * air_seconds) <= 0.5f * gaits->paces.run_cycle_meters;
}

static void leap_move(actor_gaits_t *gaits, const actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, float seconds)
{
	const actor_model_t *model = model_of(actors, actor);
	const actor_paces_t *paces = &gaits->paces;
	float sine = SDL_sinf(actor->yaw_radians);
	float cosine = SDL_cosf(actor->yaw_radians);

	gaits->leap_seconds += seconds;
	if (gaits->leap_part == 1)
	{
		actor->x += sine * actor->speed * seconds;
		actor->z += cosine * actor->speed * seconds;
		place_on_ground(actors, actor, terrain, NULL, navigation, seconds);
		actor->ik_weight = 0.0f;
		if (gaits->leap_seconds < action_length(model, gaits->leap[0]))
		{
			return;
		}
		gaits->leap_seconds -= action_length(model, gaits->leap[0]);
		gaits->leap_part = 2;
		gaits->leap_from = actor->y + paces->leap_start_center_meters * actor->scale;
		gaits->leap_x = actor->x;
		gaits->leap_z = actor->z;
		{
			float to = terrain_sample_height_meters(terrain, actor->x + sine * 2.0f, actor->z + cosine * 2.0f) + paces->leap_land_center_meters * actor->scale;
			float top = SDL_max(gaits->leap_from, to) + LEAP_OVER_METERS + SDL_max(gaits->leap_over - 0.12f, 0.0f);
			float up = SDL_sqrtf(2.0f * (top - gaits->leap_from) / JUMP_GRAVITY);

			gaits->leap_rise = JUMP_GRAVITY * up;
			gaits->leap_air_seconds = up + SDL_sqrtf(2.0f * (top - to) / JUMP_GRAVITY);
		}
		start_action(actors, actor, gaits->leap[1]);
		// (its first pose is the last one of the clip before: no fading)
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
	}
	if (gaits->leap_part == 2)
	{
		float t = SDL_min(gaits->leap_seconds, gaits->leap_air_seconds);
		float share = t / gaits->leap_air_seconds;
		float pitch = degrees_to_radians(paces->leap_takeoff_pitch_degrees + (paces->leap_landing_pitch_degrees - paces->leap_takeoff_pitch_degrees) * share);
		float middle = paces->leap_center_meters * actor->scale;
		float ahead = paces->leap_center_ahead_meters * actor->scale;
		float middle_up = middle * SDL_cosf(pitch) + ahead * SDL_sinf(pitch);
		float middle_ahead = -middle * SDL_sinf(pitch) + ahead * SDL_cosf(pitch);

		actor->x = gaits->leap_x + sine * (actor->speed * t + ahead - middle_ahead);
		actor->z = gaits->leap_z + cosine * (actor->speed * t + ahead - middle_ahead);
		actor->y = gaits->leap_from + gaits->leap_rise * t - 0.5f * JUMP_GRAVITY * t * t - middle_up;
		compose_rotation(actor->yaw_radians - degrees_to_radians(actors->types[actor->type].front_degrees), pitch, 0.0f, actor->rotation);
		actor->ik_weight = 0.0f;
		// (the update after this moves the clip on: set to where it is less that)
		actor->action_rate = 0.0f;
		actor->action_seconds = share * action_length(model, gaits->leap[1]) * 0.999f;
		if (gaits->leap_seconds < gaits->leap_air_seconds)
		{
			return;
		}
		actor->x = gaits->leap_x + sine * actor->speed * gaits->leap_seconds;
		actor->z = gaits->leap_z + cosine * actor->speed * gaits->leap_seconds;
		actor->y = terrain_sample_height_meters(terrain, actor->x, actor->z);
		gaits->leap_seconds -= gaits->leap_air_seconds;
		gaits->leap_part = 3;
		actor->placed = false;
		place_on_ground(actors, actor, terrain, NULL, navigation, 0.0f);
		actor->ik_weight = 0.0f;
		start_action(actors, actor, gaits->leap[2]);
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
		actor->action_rate = actor->speed / paces->run_meters_per_second;
		return;
	}
	actor->x += sine * actor->speed * seconds;
	actor->z += cosine * actor->speed * seconds;
	place_on_ground(actors, actor, terrain, NULL, navigation, seconds);
	actor->ik_weight = 0.0f;
	if (gaits->leap_seconds >= action_length(model, gaits->leap[2]) - seconds)
	{
		gaits->leap_part = 0;
		gaits->phase = wrap_unit(paces->leap_run_phase - gait_begins(gaits, gaits->run));
		gait_set(gaits, actors, actor, gaits->run);
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
	}
}

static void actor_gaits_move(actor_gaits_t *gaits, actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain,
	const stage_ground_t *ground, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);

	if (gaits->leap_part != 0)
	{
		leap_move(gaits, actors, actor, navigation, terrain, seconds);
		return;
	}
	actor->speed += SDL_clamp(gaits->speed_wanted - actor->speed, -GAITS_SLOWER * seconds, GAITS_FASTER * seconds);
	if (leap_due(gaits, actors, actor, ground, seconds))
	{
		gaits->leap_part = 1;
		gaits->leap_seconds = 0.0f;
		start_action(actors, actor, gaits->leap[0]);
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
		leap_move(gaits, actors, actor, navigation, terrain, seconds);
		return;
	}
	actor->turn_rate = gaits->turn;
	actor->yaw_radians = wrap_angle(actor->yaw_radians + gaits->turn * seconds);
	actor->x += SDL_sinf(actor->yaw_radians) * actor->speed * seconds;
	actor->z += SDL_cosf(actor->yaw_radians) * actor->speed * seconds;
	place_on_ground(actors, actor, terrain, NULL, navigation, seconds);
	if (actor->speed < 0.05f)
	{
		if (actor->action != type->idle_action)
		{
			start_action(actors, actor, type->idle_action);
			gaits->phase = 0.0f;
		}
		return;
	}
	{
		int wanted = gait_for(gaits, type, actor, actor->speed);
		float cycle = gait_cycle_meters(gaits, type, wanted);
		float cycles_per_second;

		if (wanted != actor->action)
		{
			gait_set(gaits, actors, actor, wanted);
		}
		// Between two gaits the step is the mean of theirs, and both clips
		// go through it together: the feet of the one never against those
		// of the other
		if (actor->blend_left_seconds > 0.0f && is_gait(gaits, actor->previous_action))
		{
			float share = smoothstep_float(0.0f, 1.0f, 1.0f - actor->blend_left_seconds / type->blend_seconds);
			float before = gait_cycle_meters(gaits, type, actor->previous_action);

			cycle = before + (cycle - before) * share;
		}
		cycles_per_second = SDL_max(actor->speed, 0.25f * type->walk_meters_per_second) / cycle;
		gaits->phase = wrap_unit(gaits->phase + cycles_per_second * seconds);
		// (the update after this moves them on)
		actor->action_rate = cycles_per_second * action_length(model, actor->action);
		if (is_gait(gaits, actor->previous_action))
		{
			actor->previous_rate = cycles_per_second * action_length(model, actor->previous_action);
		}
	}
}

#endif
