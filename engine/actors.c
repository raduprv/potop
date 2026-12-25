// Actors: types, placement and drawing (see actors.h).

#include "lights.h"
#include "actors.h"
#include "actor_fur.h"
#include "physics.h"
#include "object_model.h"
#include "clouds.h"
#include "ini_parser.h"
#include "file_io.h"
#include "profile.h"
#include "gpu.h"
#include "terrain_renderer.h"
#include "scene_uniforms.h"

#include <SDL3/SDL.h>

// MAX_BONES in data/shaders/actor_skinning.glsl
#define ACTOR_MAX_BONES_DRAWN 64
#define PIVOT_DEGREES_PER_SECOND 90.0f     // pivot_degrees_per_second not given
#define JUMP_MIDDLE_SHARE 0.5f             // jump_center_meters not given: this much of its height
#define SPOT_TURN_FOUR_LEGS_DEGREES 20.0f  // spot_turn_degrees not given, on four legs
#define SPOT_TURN_WALK_FRACTION 0.4f        // its arc's walk then, if it has none
#define SPOT_TURN_GOING_SPEED 0.1f          // m/s: going at least this fast (forward or back), it turns freely

// ---------------------------------------------------------------------------
// data/actors.ini

typedef struct
{
	actors_t *actors;
	actor_type_t *current;
	char current_section[ACTOR_TYPE_NAME_LENGTH];
	const char *own_file;              // reading a type's own file (NULL: actors.ini)
} load_state_t;

static void set_type_defaults(actor_type_t *type, const char *name)
{
	SDL_zerop(type);
	SDL_strlcpy(type->name, name, sizeof(type->name));
	SDL_snprintf(type->model_path, sizeof(type->model_path), "actors/%s.pact", name);
	type->model = -1;
	type->scale = 1.0f;
	type->walk_meters_per_second = 1.5f;
	type->run_meters_per_second = 4.0f;
	type->blend_seconds = 0.25f;
	type->ground_align = 1.0f;
	SDL_strlcpy(type->idle_action_name, "idle", sizeof(type->idle_action_name));
	type->idle_action = -1;
	SDL_strlcpy(type->walk_action_name, "walk", sizeof(type->walk_action_name));
	type->walk_action = -1;
	type->turn_degrees_per_second = 180.0f;
	type->spot_turn_degrees = -1.0f;
	type->pivot_degrees_per_second = -1.0f;
	type->jump_up_meters = 0.0f;
	type->jump_down_meters = 0.0f;
	type->jump_actions[0] = type->jump_actions[1] = type->jump_actions[2] = -1;
	type->trot_action = -1;
	type->run_action = -1;
	type->trot_phase = 0.5f;
	type->run_phase = 0.75f;
	type->leap_actions[0] = type->leap_actions[1] = type->leap_actions[2] = -1;
	type->leap_center_meters = -1.0f;
	type->leap_start_center_meters = -1.0f;
	type->leap_land_center_meters = -1.0f;
	type->jump_takeoff_pitch_degrees = 12.0f;
	type->jump_landing_pitch_degrees = -12.0f;
	type->jump_center_meters = -1.0f;
	type->jump_center_ahead_meters = 0.0f;
	type->jump_start_center_meters = -1.0f;
	type->jump_land_center_meters = -1.0f;
	SDL_strlcpy(type->turn_left_action_name, "turn_left", sizeof(type->turn_left_action_name));
	type->turn_left_action = -1;
	SDL_strlcpy(type->turn_right_action_name, "turn_right", sizeof(type->turn_right_action_name));
	type->turn_right_action = -1;
	SDL_strlcpy(type->walk_left_action_name, "walk_left", sizeof(type->walk_left_action_name));
	type->walk_left_action = -1;
	SDL_strlcpy(type->walk_right_action_name, "walk_right", sizeof(type->walk_right_action_name));
	type->walk_right_action = -1;
	type->walk_turn_degrees = 15.0f;
	for (int g = 0; g < ACTOR_GAIT_COUNT; g++)
	{
		type->gait_actions[g] = -1;
	}
	type->walk_start_meters = 0.366f;
	type->walk_start_180_meters = 0.4f;
	type->walk_start_180_delay = 0.33f;
	type->walk_stop_meters = 0.327f;
	type->walk_stop_left_phase = 0.0f;
	type->walk_stop_right_phase = 0.5f;
	type->sidestep_meters_per_second = 0.833f;
	type->step_back_meters_per_second = 0.625f;
	type->acceleration = 3.0f;
	type->maximum_slope_degrees = 40.0f;
	type->vision_meters = 20.0f;
	type->sight_meters = 40.0f;
	type->sight_degrees = 220.0f;
	type->can_swim = true;
	type->path_groups = 1;
	type->swim_meters_per_second = 1.0f;
	type->wade_depth_meters = 0.3f;
	type->swim_depth_meters = 0.8f;
	type->step_meters = 0.4f;
	type->fly_meters_per_second = 12.0f;
	type->fly_height_minimum_meters = 15.0f;
	type->fly_height_maximum_meters = 60.0f;
	type->fly_ceiling_meters = 150.0f;
	type->circle_radius_meters = 12.0f;
	type->climb_meters_per_second = 4.0f;
	SDL_strlcpy(type->glide_action_name, "glide", sizeof(type->glide_action_name));
	type->glide_action = -1;
	type->ik = true;
}

// Whether it leaps over what is low in its way when it runs
static bool can_leap(const actor_type_t *type)
{
	return type->leap_over_meters > 0.0f && type->run_action >= 0 && type->leap_actions[0] >= 0 && type->leap_actions[1] >= 0 && type->leap_actions[2] >= 0;
}

static bool load_key(void *user_data, const char *section, const char *key, const char *value)
{
	load_state_t *state = user_data;
	actors_t *actors = state->actors;
	actor_type_t *type;

	if (SDL_strcmp(section, state->current_section) != 0)
	{
		int known = state->own_file != NULL ? actors_find_type(actors, section) : -1;

		SDL_strlcpy(state->current_section, section, sizeof(state->current_section));
		state->current = NULL;
		if (known >= 0)
		{
			SDL_Log("Actor type [%s]: from data/%s, not from actors.ini", section, state->own_file);
			state->current = &actors->types[known];
			set_type_defaults(state->current, section);
			return load_key(user_data, section, key, value);
		}
		if (actors->type_count == ACTOR_TYPES_MAX)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "More than %d actor types, [%s] ignored", ACTOR_TYPES_MAX, section);
			return true;
		}
		state->current = &actors->types[actors->type_count++];
		set_type_defaults(state->current, section);
	}
	type = state->current;
	if (type == NULL)
	{
		return true;
	}
	if (SDL_strcmp(key, "model") == 0)
	{
		SDL_snprintf(type->model_path, sizeof(type->model_path), "actors/%s.pact", value);
		return true;
	}
	if (SDL_strcmp(key, "scale") == 0)
	{
		return ini_value_to_float(value, &type->scale);
	}
	if (SDL_strcmp(key, "tail_swing") == 0)
	{
		return ini_value_to_float(value, &type->tail_swing);
	}
	if (SDL_strcmp(key, "whole_body") == 0)
	{
		return ini_value_to_bool(value, &type->whole_body);
	}
	if (SDL_strcmp(key, "front_degrees") == 0)
	{
		return ini_value_to_float(value, &type->front_degrees);
	}
	if (SDL_strcmp(key, "walk_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->walk_meters_per_second);
	}
	if (SDL_strcmp(key, "run_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->run_meters_per_second);
	}
	if (SDL_strcmp(key, "blend_seconds") == 0)
	{
		return ini_value_to_float(value, &type->blend_seconds);
	}
	if (SDL_strcmp(key, "ground_align") == 0)
	{
		return ini_value_to_float(value, &type->ground_align);
	}
	if (SDL_strcmp(key, "idle_action") == 0)
	{
		SDL_strlcpy(type->idle_action_name, value, sizeof(type->idle_action_name));
		return true;
	}
	if (SDL_strcmp(key, "walk_action") == 0)
	{
		SDL_strlcpy(type->walk_action_name, value, sizeof(type->walk_action_name));
		return true;
	}
	if (SDL_strcmp(key, "walk_cycle_meters") == 0)
	{
		return ini_value_to_float(value, &type->walk_cycle_meters);
	}
	if (SDL_strcmp(key, "turn_degrees_per_second") == 0)
	{
		return ini_value_to_float(value, &type->turn_degrees_per_second);
	}
	if (SDL_strcmp(key, "pivot_degrees_per_second") == 0)
	{
		return ini_value_to_float(value, &type->pivot_degrees_per_second);
	}
	if (SDL_strcmp(key, "jump_up_meters") == 0)
	{
		return ini_value_to_float(value, &type->jump_up_meters);
	}
	if (SDL_strcmp(key, "jump_down_meters") == 0)
	{
		return ini_value_to_float(value, &type->jump_down_meters);
	}
	if (SDL_strcmp(key, "jump_takeoff_pitch_degrees") == 0)
	{
		return ini_value_to_float(value, &type->jump_takeoff_pitch_degrees);
	}
	if (SDL_strcmp(key, "jump_landing_pitch_degrees") == 0)
	{
		return ini_value_to_float(value, &type->jump_landing_pitch_degrees);
	}
	if (SDL_strcmp(key, "jump_center_meters") == 0)
	{
		return ini_value_to_float(value, &type->jump_center_meters);
	}
	if (SDL_strcmp(key, "jump_center_ahead_meters") == 0)
	{
		return ini_value_to_float(value, &type->jump_center_ahead_meters);
	}
	if (SDL_strcmp(key, "jump_start_center_meters") == 0)
	{
		return ini_value_to_float(value, &type->jump_start_center_meters);
	}
	if (SDL_strcmp(key, "jump_land_center_meters") == 0)
	{
		return ini_value_to_float(value, &type->jump_land_center_meters);
	}
	if (SDL_strcmp(key, "trot_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->trot_meters_per_second);
	}
	if (SDL_strcmp(key, "trot_cycle_meters") == 0)
	{
		return ini_value_to_float(value, &type->trot_cycle_meters);
	}
	if (SDL_strcmp(key, "trot_phase") == 0)
	{
		return ini_value_to_float(value, &type->trot_phase);
	}
	if (SDL_strcmp(key, "run_cycle_meters") == 0)
	{
		return ini_value_to_float(value, &type->run_cycle_meters);
	}
	if (SDL_strcmp(key, "run_phase") == 0)
	{
		return ini_value_to_float(value, &type->run_phase);
	}
	if (SDL_strcmp(key, "leap_over_meters") == 0)
	{
		return ini_value_to_float(value, &type->leap_over_meters);
	}
	if (SDL_strcmp(key, "leap_takeoff_pitch_degrees") == 0)
	{
		return ini_value_to_float(value, &type->leap_takeoff_pitch_degrees);
	}
	if (SDL_strcmp(key, "leap_landing_pitch_degrees") == 0)
	{
		return ini_value_to_float(value, &type->leap_landing_pitch_degrees);
	}
	if (SDL_strcmp(key, "leap_center_meters") == 0)
	{
		return ini_value_to_float(value, &type->leap_center_meters);
	}
	if (SDL_strcmp(key, "leap_center_ahead_meters") == 0)
	{
		return ini_value_to_float(value, &type->leap_center_ahead_meters);
	}
	if (SDL_strcmp(key, "leap_start_center_meters") == 0)
	{
		return ini_value_to_float(value, &type->leap_start_center_meters);
	}
	if (SDL_strcmp(key, "leap_land_center_meters") == 0)
	{
		return ini_value_to_float(value, &type->leap_land_center_meters);
	}
	if (SDL_strcmp(key, "walk_left_action") == 0)
	{
		SDL_strlcpy(type->walk_left_action_name, value, sizeof(type->walk_left_action_name));
		return true;
	}
	if (SDL_strcmp(key, "walk_right_action") == 0)
	{
		SDL_strlcpy(type->walk_right_action_name, value, sizeof(type->walk_right_action_name));
		return true;
	}
	if (SDL_strcmp(key, "walk_turn_degrees") == 0)
	{
		return ini_value_to_float(value, &type->walk_turn_degrees);
	}
	if (SDL_strcmp(key, "turn_left_action") == 0)
	{
		SDL_strlcpy(type->turn_left_action_name, value, sizeof(type->turn_left_action_name));
		return true;
	}
	if (SDL_strcmp(key, "turn_right_action") == 0)
	{
		SDL_strlcpy(type->turn_right_action_name, value, sizeof(type->turn_right_action_name));
		return true;
	}
	if (SDL_strcmp(key, "walk_start_meters") == 0)
	{
		return ini_value_to_float(value, &type->walk_start_meters);
	}
	if (SDL_strcmp(key, "walk_start_180_meters") == 0)
	{
		return ini_value_to_float(value, &type->walk_start_180_meters);
	}
	if (SDL_strcmp(key, "walk_start_180_delay") == 0)
	{
		return ini_value_to_float(value, &type->walk_start_180_delay);
	}
	if (SDL_strcmp(key, "walk_stop_meters") == 0)
	{
		return ini_value_to_float(value, &type->walk_stop_meters);
	}
	if (SDL_strcmp(key, "walk_stop_left_phase") == 0)
	{
		return ini_value_to_float(value, &type->walk_stop_left_phase);
	}
	if (SDL_strcmp(key, "walk_stop_right_phase") == 0)
	{
		return ini_value_to_float(value, &type->walk_stop_right_phase);
	}
	if (SDL_strcmp(key, "sidestep_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->sidestep_meters_per_second);
	}
	if (SDL_strcmp(key, "step_back_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->step_back_meters_per_second);
	}
	if (SDL_strcmp(key, "turn_walk_fraction") == 0)
	{
		return ini_value_to_float(value, &type->turn_walk_fraction);
	}
	if (SDL_strcmp(key, "spot_turn_degrees") == 0)
	{
		return ini_value_to_float(value, &type->spot_turn_degrees);
	}
	if (SDL_strcmp(key, "respawn_seconds") == 0)
	{
		return ini_value_to_float(value, &type->respawn_seconds);
	}
	if (SDL_strcmp(key, "acceleration") == 0)
	{
		return ini_value_to_float(value, &type->acceleration);
	}
	if (SDL_strcmp(key, "maximum_slope_degrees") == 0)
	{
		return ini_value_to_float(value, &type->maximum_slope_degrees);
	}
	if (SDL_strcmp(key, "vision_meters") == 0)
	{
		return ini_value_to_float(value, &type->vision_meters);
	}
	if (SDL_strcmp(key, "sight_meters") == 0)
	{
		return ini_value_to_float(value, &type->sight_meters);
	}
	if (SDL_strcmp(key, "sight_degrees") == 0)
	{
		return ini_value_to_float(value, &type->sight_degrees);
	}
	if (SDL_strcmp(key, "can_swim") == 0)
	{
		return ini_value_to_bool(value, &type->can_swim);
	}
	if (SDL_strcmp(key, "opens_doors") == 0)
	{
		return ini_value_to_bool(value, &type->opens_doors);
	}
	if (SDL_strcmp(key, "path_groups") == 0)
	{
		int groups = 0;

		if (SDL_sscanf(value, " %d", &groups) != 1)
		{
			return false;
		}
		type->path_groups = (uint8_t)SDL_clamp(groups, 0, 255);
		return true;
	}
	if (SDL_strcmp(key, "swim_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->swim_meters_per_second);
	}
	if (SDL_strcmp(key, "wade_depth_meters") == 0)
	{
		return ini_value_to_float(value, &type->wade_depth_meters);
	}
	if (SDL_strcmp(key, "swim_depth_meters") == 0)
	{
		return ini_value_to_float(value, &type->swim_depth_meters);
	}
	if (SDL_strcmp(key, "height_meters") == 0)
	{
		return ini_value_to_float(value, &type->height_meters);
	}
	if (SDL_strcmp(key, "width_meters") == 0)
	{
		return ini_value_to_float(value, &type->width_meters);
	}
	if (SDL_strcmp(key, "step_meters") == 0)
	{
		return ini_value_to_float(value, &type->step_meters);
	}
	if (SDL_strcmp(key, "flies") == 0)
	{
		return ini_value_to_bool(value, &type->flies);
	}
	if (SDL_strcmp(key, "fly_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->fly_meters_per_second);
	}
	if (SDL_strcmp(key, "fly_height_minimum_meters") == 0)
	{
		return ini_value_to_float(value, &type->fly_height_minimum_meters);
	}
	if (SDL_strcmp(key, "fly_height_maximum_meters") == 0)
	{
		return ini_value_to_float(value, &type->fly_height_maximum_meters);
	}
	if (SDL_strcmp(key, "fly_ceiling_meters") == 0)
	{
		return ini_value_to_float(value, &type->fly_ceiling_meters);
	}
	if (SDL_strcmp(key, "circle_radius_meters") == 0)
	{
		return ini_value_to_float(value, &type->circle_radius_meters);
	}
	if (SDL_strcmp(key, "climb_meters_per_second") == 0)
	{
		return ini_value_to_float(value, &type->climb_meters_per_second);
	}
	if (SDL_strcmp(key, "ik") == 0)
	{
		return ini_value_to_bool(value, &type->ik);
	}
	if (SDL_strcmp(key, "ik_feet") == 0)
	{
		SDL_strlcpy(type->ik_feet, value, sizeof(type->ik_feet));
		return true;
	}
	if (SDL_strcmp(key, "glide_action") == 0)
	{
		SDL_strlcpy(type->glide_action_name, value, sizeof(type->glide_action_name));
		return true;
	}
	return false;
}

// Is the name one of a comma separated list (spaces around ignored)?
static bool name_in_list(const char *list, const char *name)
{
	size_t length = SDL_strlen(name);

	while (*list != '\0')
	{
		const char *end;

		while (*list == ' ' || *list == ',')
		{
			list++;
		}
		end = list;
		while (*end != '\0' && *end != ',')
		{
			end++;
		}
		{
			const char *last = end;

			while (last > list && last[-1] == ' ')
			{
				last--;
			}
			if ((size_t)(last - list) == length && SDL_strncmp(list, name, length) == 0)
			{
				return true;
			}
		}
		list = end;
	}
	return false;
}

// The legs whose feet stand on the ground: each foot bone (named in
// ik_feet, or starting with foot), its parent and grandparent bending
// Its tail's bones, one hung from another
static void find_tail(actor_type_t *type, const actor_model_t *model)
{
	type->tail_count = 0;
	for (int b = 0; b < model->bone_count && type->tail_swing > 0.0f && type->tail_count < ACTOR_MAX_TAIL; b++)
	{
		if (SDL_strncasecmp(model->bones[b].name, "tail", 4) == 0 && (type->tail_count == 0 || model->bones[b].parent == type->tail_bones[type->tail_count - 1]))
		{
			type->tail_bones[type->tail_count++] = b;
		}
	}
}

static void find_legs(actor_type_t *type, const actor_model_t *model)
{
	actor_file_key_t bind_local[ACTOR_FILE_MAX_BONES];
	actor_file_key_t bind_global[ACTOR_FILE_MAX_BONES];

	type->leg_count = 0;
	if (!type->ik || type->flies)
	{
		return;
	}
	for (int b = 0; b < model->bone_count; b++)
	{
		SDL_memcpy(bind_local[b].translation, model->bones[b].translation, sizeof(float) * 3);
		SDL_memcpy(bind_local[b].rotation, model->bones[b].rotation, sizeof(float) * 4);
	}
	actor_model_compose_global(model, bind_local, bind_global);
	for (int b = 0; b < model->bone_count && type->leg_count < ACTOR_MAX_LEGS; b++)
	{
		const char *name = model->bones[b].name;
		bool wanted = type->ik_feet[0] != '\0' ? name_in_list(type->ik_feet, name) : SDL_strncasecmp(name, "foot", 4) == 0;
		int lower;
		int upper;
		actor_leg_t *leg;

		if (!wanted)
		{
			continue;
		}
		lower = model->bones[b].parent;
		upper = lower >= 0 ? model->bones[lower].parent : -1;
		if (upper < 0)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Actor type [%s] foot '%s' has no two bones above it to bend: left out",
				type->name, name);
			continue;
		}
		leg = &type->legs[type->leg_count++];
		leg->upper = upper;
		leg->lower = lower;
		leg->foot = b;
		leg->bind_foot_height = bind_global[b].translation[1];
		leg->toes = b;
		for (int child = b + 1; child < model->bone_count; child++)
		{
			if (model->bones[child].parent == b)
			{
				leg->toes = child;
				break;
			}
		}
		SDL_memcpy(leg->bind_toes, bind_global[leg->toes].translation, sizeof(leg->bind_toes));
	}
	if (type->leg_count > 0)
	{
		SDL_Log("Actor type %s: %d feet on the ground", type->name, type->leg_count);
	}
}

// Loads each type's model; types sharing a file share the model
static void load_models(actors_t *actors)
{
	for (int t = 0; t < actors->type_count; t++)
	{
		actor_type_t *type = &actors->types[t];

		type->scale = SDL_max(type->scale, 0.01f);
		for (int m = 0; m < actors->model_count; m++)
		{
			if (SDL_strcmp(actors->models[m].path, type->model_path) == 0)
			{
				type->model = m;
				break;
			}
		}
		if (type->model < 0 && actor_model_load(&actors->models[actors->model_count], type->model_path))
		{
			type->model = actors->model_count++;
		}
		if (type->model >= 0)
		{
			type->idle_action = actor_model_find_action(&actors->models[type->model], type->idle_action_name);
			if (type->idle_action < 0 && actors->models[type->model].action_count > 0)
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Actor type [%s] has no action '%s', standing still in the first one",
					type->name, type->idle_action_name);
				type->idle_action = 0;
			}
			if (type->height_meters <= 0.0f)
			{
				const actor_model_t *model = &actors->models[type->model];

				type->height_meters = (model->bounds_maximum.y - SDL_min(model->bounds_minimum.y, 0.0f)) * type->scale;
			}
			if (type->width_meters <= 0.0f)
			{
				// Side to side (its front is +Z)
				const actor_model_t *model = &actors->models[type->model];

				type->width_meters = (model->bounds_maximum.x - model->bounds_minimum.x) * type->scale;
			}
			type->walk_action = actor_model_find_action(&actors->models[type->model], type->walk_action_name);
			if (type->walk_action < 0)
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Actor type [%s] has no action '%s': it will glide", type->name,
					type->walk_action_name);
			}
			find_legs(type, &actors->models[type->model]);
			find_tail(type, &actors->models[type->model]);
			// Optional: without them, the walk while it turns on the spot
			type->turn_left_action = actor_model_find_action(&actors->models[type->model], type->turn_left_action_name);
			type->turn_right_action = actor_model_find_action(&actors->models[type->model], type->turn_right_action_name);
			type->walk_left_action = actor_model_find_action(&actors->models[type->model], type->walk_left_action_name);
			type->walk_right_action = actor_model_find_action(&actors->models[type->model], type->walk_right_action_name);
			// Optional: its steps between standing and walking (people)
			{
				static const char *const gait_names[ACTOR_GAIT_COUNT] = { "walk_start", "walk_start_180", "walk_stop_l", "walk_stop_r", "step_left", "step_right",
					"step_back", "shuffle" };

				for (int g = 0; g < ACTOR_GAIT_COUNT; g++)
				{
					type->gait_actions[g] = actor_model_find_action(&actors->models[type->model], gait_names[g]);
				}
			}
			// Optional: its jump's clips
			{
				static const char *const jump_names[3] = { "jump_start", "jump_air", "jump_land" };

				for (int j = 0; j < 3; j++)
				{
					type->jump_actions[j] = actor_model_find_action(&actors->models[type->model], jump_names[j]);
				}
				// (its middle not given: half its height up, the same on
				// the ground and in the air)
				if (type->jump_center_meters < 0.0f)
				{
					type->jump_center_meters = JUMP_MIDDLE_SHARE * type->height_meters;
				}
				if (type->jump_start_center_meters < 0.0f)
				{
					type->jump_start_center_meters = type->jump_center_meters;
				}
				if (type->jump_land_center_meters < 0.0f)
				{
					type->jump_land_center_meters = type->jump_center_meters;
				}
			}
			// Optional: its faster gaits (each with its cycle's meters
			// given), and its leap from the run
			if (type->trot_cycle_meters > 0.0f && type->trot_meters_per_second > 0.0f)
			{
				type->trot_action = actor_model_find_action(&actors->models[type->model], "trot");
			}
			if (type->run_cycle_meters > 0.0f)
			{
				type->run_action = actor_model_find_action(&actors->models[type->model], "run");
			}
			if (type->run_action >= 0 && type->leap_over_meters > 0.0f)
			{
				static const char *const leap_names[3] = { "leap_start", "leap_air", "leap_land" };

				for (int j = 0; j < 3; j++)
				{
					type->leap_actions[j] = actor_model_find_action(&actors->models[type->model], leap_names[j]);
				}
				if (type->leap_center_meters < 0.0f)
				{
					type->leap_center_meters = JUMP_MIDDLE_SHARE * type->height_meters;
				}
				if (type->leap_start_center_meters < 0.0f)
				{
					type->leap_start_center_meters = type->leap_center_meters;
				}
				if (type->leap_land_center_meters < 0.0f)
				{
					type->leap_land_center_meters = type->leap_center_meters;
				}
			}
			// (clips it has and does not go by, their keys not given: told, or
			// it walks fast where it should run and no one knows why)
			{
				const actor_model_t *model = &actors->models[type->model];

				if (type->run_action < 0 && actor_model_find_action(model, "run") >= 0)
				{
					SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Actor type [%s] has a clip 'run' but no run_cycle_meters: its walk is played faster instead, and "
						"it does not leap", type->name);
				}
				if (type->trot_action < 0 && actor_model_find_action(model, "trot") >= 0)
				{
					SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Actor type [%s] has a clip 'trot' but no trot_cycle_meters and trot_meters_per_second: it does not trot",
						type->name);
				}
				if (type->run_action >= 0 && !can_leap(type) && actor_model_find_action(model, "leap_air") >= 0)
				{
					SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Actor type [%s] has clips to leap but no leap_over_meters: it does not", type->name);
				}
			}
			// Optional: without it, a flyer flaps on the way down too
			type->glide_action = type->flies ? actor_model_find_action(&actors->models[type->model], type->glide_action_name) : -1;
		}
		type->walk_meters_per_second = SDL_max(type->walk_meters_per_second, 0.05f);
		type->swim_meters_per_second = SDL_max(type->swim_meters_per_second, 0.05f);
		type->turn_degrees_per_second = SDL_max(type->turn_degrees_per_second, 1.0f);
		type->turn_walk_fraction = SDL_clamp(type->turn_walk_fraction, 0.0f, 1.0f);
		if (type->pivot_degrees_per_second < 0.0f)
		{
			type->pivot_degrees_per_second = PIVOT_DEGREES_PER_SECOND;
		}
		type->pivot_degrees_per_second = SDL_max(type->pivot_degrees_per_second, type->turn_degrees_per_second);
		if (type->spot_turn_degrees < 0.0f)
		{
			type->spot_turn_degrees = type->ground_align > 0.0f ? SPOT_TURN_FOUR_LEGS_DEGREES : 0.0f;
		}
		// (limited on the spot, it must be able to turn going: an arc of
		// its own if none is given)
		if (type->spot_turn_degrees > 0.0f && type->turn_walk_fraction <= 0.0f)
		{
			type->turn_walk_fraction = SPOT_TURN_WALK_FRACTION;
		}
		type->respawn_seconds = SDL_max(type->respawn_seconds, 0.0f);
		type->acceleration = SDL_clamp(type->acceleration, 0.1f, 100.0f);
		type->maximum_slope_degrees = SDL_clamp(type->maximum_slope_degrees, 1.0f, 89.0f);
		type->swim_depth_meters = SDL_max(type->swim_depth_meters, 0.05f);
		type->wade_depth_meters = SDL_clamp(type->wade_depth_meters, 0.0f, type->swim_depth_meters);
		type->step_meters = SDL_max(type->step_meters, 0.0f);
		type->blend_seconds = SDL_max(type->blend_seconds, 0.0f);
		type->walk_turn_degrees = SDL_clamp(type->walk_turn_degrees, 1.0f, 90.0f);
		type->ground_align = SDL_clamp(type->ground_align, 0.0f, 1.0f);
		type->fly_meters_per_second = SDL_max(type->fly_meters_per_second, 0.5f);
		type->fly_height_minimum_meters = SDL_max(type->fly_height_minimum_meters, 1.0f);
		type->fly_height_maximum_meters = SDL_max(type->fly_height_maximum_meters, type->fly_height_minimum_meters);
		type->fly_ceiling_meters = SDL_max(type->fly_ceiling_meters, type->fly_height_maximum_meters);
		type->circle_radius_meters = SDL_max(type->circle_radius_meters, 2.0f);
		type->climb_meters_per_second = SDL_max(type->climb_meters_per_second, 0.5f);
	}
}

// ---------------------------------------------------------------------------

static bool create_pipelines(actors_t *actors)
{
	// The vertices, and (for the camera's pipelines, not the shadows') the
	// tangents
	static const SDL_GPUVertexBufferDescription vertex_buffers[2] =
	{
		{ 0, sizeof(actor_file_vertex_t), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
		{ 1, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	};
	// Bone indices as integers, weights as 0..1
	static const SDL_GPUVertexAttribute attributes[6] =
	{
		{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(actor_file_vertex_t, position) },
		{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(actor_file_vertex_t, normal) },
		{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(actor_file_vertex_t, uv) },
		{ 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4, offsetof(actor_file_vertex_t, bones) },
		{ 4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, offsetof(actor_file_vertex_t, weights) },
		{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	};
	gpu_shader_t *vertex = gpu_load_shader("actor.vert", 0, 0, 2);
	gpu_shader_t *fragment = lights_load_lit_shader("object.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_shader_t *shadow_vertex = gpu_load_shader("actor_shadow.vert", 0, 0, 2);
	gpu_shader_t *shadow_fragment = gpu_load_shader("object_shadow.frag", 1, 0, 2);
	gpu_pipeline_info_t info;
	bool ok = vertex != NULL && fragment != NULL && shadow_vertex != NULL && shadow_fragment != NULL;

	if (ok)
	{
		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = vertex_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = attributes;
		info.vertex_attribute_count = 6;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		actors->pipeline = gpu_make_pipeline(&info, "actors");
		{
			// The fur's (missing: such skins are drawn bare)
			gpu_shader_t *fur_vertex = gpu_load_shader("actor_fur.vert", 0, 0, 2);
			gpu_shader_t *fur_fragment = lights_load_lit_shader("object.frag.fur", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);

			if (fur_vertex != NULL && fur_fragment != NULL)
			{
				info.vertex_shader = fur_vertex;
				info.fragment_shader = fur_fragment;
				actors->fur_pipeline = gpu_make_pipeline(&info, "actors' fur");
				info.vertex_shader = vertex;
				info.fragment_shader = fragment;
			}
			if (fur_vertex != NULL)
			{
				gpu_release_shader(fur_vertex);
			}
			if (fur_fragment != NULL)
			{
				gpu_release_shader(fur_fragment);
			}
		}
		info.cull = SDL_GPU_CULLMODE_NONE;
		actors->two_sided_pipeline = gpu_make_pipeline(&info, "actors (two sided)");
		info.vertex_shader = shadow_vertex;
		info.fragment_shader = shadow_fragment;
		info.vertex_buffer_count = 1;
		info.vertex_attribute_count = 5;
		info.depth_only = true;
		info.depth_bias_constant = 4.0f;
		info.depth_bias_slope = 2.0f;
		actors->shadow_pipeline = gpu_make_pipeline(&info, "actor shadows");
		ok = actors->pipeline != NULL && actors->two_sided_pipeline != NULL && actors->shadow_pipeline != NULL;
	}
	gpu_release_shader(vertex);
	gpu_release_shader(fragment);
	gpu_release_shader(shadow_vertex);
	gpu_release_shader(shadow_fragment);
	return ok;
}

static int SDLCALL compare_names(const void *a, const void *b)
{
	return SDL_strcmp(*(char *const *)a, *(char *const *)b);
}

// actors.ini's types, then those with a file of their own in data/actors/:
// theirs instead of what actors.ini has of them
static void load_types(actors_t *actors)
{
	load_state_t state;
	char folder[1024];
	char **files;
	int count = 0;
	bool found;

	SDL_zero(state);
	state.actors = actors;
	found = file_io_data_file_exists("actors.ini") && ini_parse_data_file("actors.ini", load_key, &state);
	file_io_data_path("actors", folder, sizeof(folder));
	files = SDL_GlobDirectory(folder, "*.ini", 0, &count);
	if (files != NULL)
	{
		// (always in the same order)
		SDL_qsort(files, (size_t)count, sizeof(files[0]), compare_names);
		for (int i = 0; i < count; i++)
		{
			char path[256];

			SDL_snprintf(path, sizeof(path), "actors/%s", files[i]);
			state.own_file = path;
			state.current = NULL;
			state.current_section[0] = '\0';
			found = ini_parse_data_file(path, load_key, &state) || found;
		}
		SDL_free(files);
	}
	if (!found)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "No data/actors.ini and no data/actors/*.ini: no actors");
	}
}

bool actors_create(actors_t *actors, const settings_t *settings)
{
	(void)settings;
	SDL_zerop(actors);
	actors->next_id = 1;
	if (!create_pipelines(actors))
	{
		return false;
	}

	load_types(actors);
	load_models(actors);
	actors->fur_shells = 24;
	for (int m = 0; m < actors->model_count && actors->fur_strands == NULL; m++)
	{
		if (actors->models[m].fur_buffer != NULL)
		{
			uint8_t *pixels = SDL_malloc((size_t)ACTOR_FUR_TEXELS * ACTOR_FUR_TEXELS * 4);

			if (pixels != NULL)
			{
				actor_fur_strands(pixels);
				actors->fur_strands = object_texture_upload(pixels, ACTOR_FUR_TEXELS, ACTOR_FUR_TEXELS);
				SDL_free(pixels);
			}
		}
	}
	return true;
}

void actors_destroy(actors_t *actors)
{
	for (int m = 0; m < actors->model_count; m++)
	{
		actor_model_destroy(&actors->models[m]);
	}
	if (actors->pipeline != NULL)
	{
		gpu_release_pipeline(actors->pipeline);
	}
	if (actors->two_sided_pipeline != NULL)
	{
		gpu_release_pipeline(actors->two_sided_pipeline);
	}
	if (actors->fur_pipeline != NULL)
	{
		gpu_release_pipeline(actors->fur_pipeline);
	}
	if (actors->fur_strands != NULL)
	{
		gpu_release_texture(actors->fur_strands);
	}
	if (actors->shadow_pipeline != NULL)
	{
		gpu_release_pipeline(actors->shadow_pipeline);
	}
	SDL_free(actors->actors);
	SDL_zerop(actors);
}

int actors_find_type(const actors_t *actors, const char *name)
{
	for (int t = 0; t < actors->type_count; t++)
	{
		if (SDL_strcmp(actors->types[t].name, name) == 0)
		{
			return t;
		}
	}
	return -1;
}

// ---------------------------------------------------------------------------
// Standing on the ground

#define ACTOR_LEAN_MAXIMUM_RADIANS 0.6f // about 35 degrees
// Feet on the ground
#define FOOT_NORMAL_METERS 0.05f       // the slope under a hoof, over this much
#define FOOT_TIP_SHARE 0.05f           // its toes' tip, so far ahead (of its height)
#define FOOT_AHEAD_SECONDS 0.12f       // a foot in the air rises for what it is over this much later
#define FOOT_UP_SECONDS 0.035f         // ...and so quickly (time constants)
#define FOOT_DOWN_SECONDS 0.07f
#define FOOT_LIFTED_SHARE 0.035f       // of its leg's length: its clip has it this far off the ground, it is up
#define FOOT_LANDED_SHARE 0.020f       // ...this near again, down
#define FOOT_STRAY_SHARE 0.20f         // down, it is left this far off its clip's place at the most
#define FOOT_REST_SHARE 0.07f          // standing a while, this far
#define FOOT_REST_SECONDS 0.6f
#define FOOT_SHIFT_SECONDS 0.07f       // up, what it was off is gone so soon (a time constant)
#define FOOT_STEP_SECONDS 0.34f        // a step of its own, a leg a meter long
#define FOOT_STEP_UP_SHARE 0.11f       // ...so high
#define FOOT_TURN_MOST 0.6f            // a planted foot's turn against its body (radians)
#define BODY_EASE_SECONDS 0.13f        // the body follows its feet with this time constant
#define BODY_PITCH_SHARE 0.7f          // on things, it leans along so much of the way from its back feet up to its front ones
#define BODY_ROLL_SHARE 0.3f           // ...and across, little: its legs bend for that
#define BODY_ROLL_MOST 0.10f           // (a slope)
#define LEG_SPARE_SHARE 0.08f          // what its legs can still reach down as it stands, of their length
#define IK_NORMAL_METERS 0.3f          // the ground's slope under a foot, over this much
#define IK_TILT_MAXIMUM_RADIANS 0.6f   // a foot turns with the slope at most this much
#define IK_LIFTED_METERS 0.15f         // a foot this far up (a step) no longer turns with the ground
#define PLACE_EASE_SECONDS 0.08f       // the body and feet follow the ground with this time constant
#define PLACE_REACH_EXTRA_METERS 0.3f  // what it stands on: within its step and this much of the body
#define PLACE_SNAP_METERS 1.5f         // a bigger change is taken at once (put somewhere else)

// left * right, quaternions (x, y, z, w)
static void quaternion_multiply(const float left[4], const float right[4], float out[4])
{
	float result[4];

	result[0] = left[3] * right[0] + left[0] * right[3] + left[1] * right[2] - left[2] * right[1];
	result[1] = left[3] * right[1] - left[0] * right[2] + left[1] * right[3] + left[2] * right[0];
	result[2] = left[3] * right[2] + left[0] * right[1] - left[1] * right[0] + left[2] * right[3];
	result[3] = left[3] * right[3] - left[0] * right[0] - left[1] * right[1] - left[2] * right[2];
	SDL_memcpy(out, result, sizeof(result));
}

static void quaternion_conjugate(const float rotation[4], float out[4])
{
	out[0] = -rotation[0];
	out[1] = -rotation[1];
	out[2] = -rotation[2];
	out[3] = rotation[3];
}

static void quaternion_rotate(const float rotation[4], const float vector[3], float out[3])
{
	float twice_cross[3] = {
		2.0f * (rotation[1] * vector[2] - rotation[2] * vector[1]),
		2.0f * (rotation[2] * vector[0] - rotation[0] * vector[2]),
		2.0f * (rotation[0] * vector[1] - rotation[1] * vector[0]) };
	float result[3];

	result[0] = vector[0] + rotation[3] * twice_cross[0] + (rotation[1] * twice_cross[2] - rotation[2] * twice_cross[1]);
	result[1] = vector[1] + rotation[3] * twice_cross[1] + (rotation[2] * twice_cross[0] - rotation[0] * twice_cross[2]);
	result[2] = vector[2] + rotation[3] * twice_cross[2] + (rotation[0] * twice_cross[1] - rotation[1] * twice_cross[0]);
	SDL_memcpy(out, result, sizeof(result));
}

static float vector_length(const float vector[3])
{
	return SDL_sqrtf(vector[0] * vector[0] + vector[1] * vector[1] + vector[2] * vector[2]);
}

// The shortest turn that takes the direction from onto the direction to
static void quaternion_between(const float from[3], const float to[3], float out[4])
{
	float from_length = vector_length(from);
	float to_length = vector_length(to);
	float a[3];
	float b[3];
	float dot;
	float length;

	if (from_length < 1e-6f || to_length < 1e-6f)
	{
		out[0] = out[1] = out[2] = 0.0f;
		out[3] = 1.0f;
		return;
	}
	for (int k = 0; k < 3; k++)
	{
		a[k] = from[k] / from_length;
		b[k] = to[k] / to_length;
	}
	dot = a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
	if (dot < -0.9999f)
	{
		// Opposite: half a turn around any axis across them
		float axis[3] = { 0.0f, -a[2], a[1] };

		if (vector_length(axis) < 1e-3f)
		{
			axis[0] = a[2];
			axis[1] = 0.0f;
			axis[2] = -a[0];
		}
		length = vector_length(axis);
		out[0] = axis[0] / length;
		out[1] = axis[1] / length;
		out[2] = axis[2] / length;
		out[3] = 0.0f;
		return;
	}
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
	out[3] = 1.0f + dot;
	length = SDL_sqrtf(out[0] * out[0] + out[1] * out[1] + out[2] * out[2] + out[3] * out[3]);
	for (int k = 0; k < 4; k++)
	{
		out[k] /= length;
	}
}

// That much of the turn (0: none, 1: all of it)
static void quaternion_scale(float rotation[4], float amount)
{
	float length;

	if (rotation[3] < 0.0f)
	{
		for (int k = 0; k < 4; k++)
		{
			rotation[k] = -rotation[k];
		}
	}
	for (int k = 0; k < 3; k++)
	{
		rotation[k] *= amount;
	}
	rotation[3] = 1.0f - amount + amount * rotation[3];
	length = SDL_sqrtf(rotation[0] * rotation[0] + rotation[1] * rotation[1] + rotation[2] * rotation[2] + rotation[3] * rotation[3]);
	for (int k = 0; k < 4; k++)
	{
		rotation[k] /= length;
	}
}

// The model's turn: in its own axes the nose up by the pitch (around -X,
// which lifts +Z), the +X side up by the roll (around +Z); then the yaw
// (turn: the yaw less the model's front)
static void compose_rotation(float turn, float pitch, float roll, float out[4])
{
	float yaw_rotation[4] = { 0.0f, SDL_sinf(0.5f * turn), 0.0f, SDL_cosf(0.5f * turn) };
	float lean_pitch[4] = { -SDL_sinf(0.5f * pitch), 0.0f, 0.0f, SDL_cosf(0.5f * pitch) };
	float lean_roll[4] = { 0.0f, 0.0f, SDL_sinf(0.5f * roll), SDL_cosf(0.5f * roll) };
	float lean[4];

	quaternion_multiply(lean_pitch, lean_roll, lean);
	quaternion_multiply(yaw_rotation, lean, out);
}

// Height and lean from the ground under the feet. Actors with legs found
// (see find_legs), once their feet are known: the ground under each foot,
// a plane fitted through those (the lean, as much as the type's
// ground_align says), and the body as low as its lowest foot needs (the
// legs bend for the others, see place_feet), though not more than a
// quarter of its height under the plane (a foot over a hole dangles).
// Others, and every actor's first moment: the ground sampled at the front,
// back, left and right of the feet's extent (in the model's own directions,
// after its yaw), the lean by the slopes between them, standing on the
// plane they make; upright ones (ground_align 0) on the lowest sample, so
// no foot floats. Every point keeps to the surface it was on (a rock, a
// deck): its last height is what it looks near. The body's height and lean
// and the feet's ground follow what is found within a few hundredths of a
// second, not at once: a foot stepping onto a rock does not jerk the body.
// One that steps on its feet (steps_on_its_feet): body_over_feet instead.
static navigation_agent_t agent_of(const actor_type_t *type);

// Whether its feet hold on to the ground (actor_t.foot_planted), and its
// body goes by what they stand on: on four legs, leaning with the ground
static bool steps_on_its_feet(const actor_type_t *type)
{
	return type->leg_count == 4 && type->ground_align > 0.0f;
}

// What a foot at (x, z) stands on, near a height: the terrain, or an
// object's top (its real shape's, if the physics has it); its normal over
// a hoof's width (an edge beside it is no slope)
static float foot_ground_at(const actors_t *actors, const actor_type_t *type, const terrain_t *terrain, const navigation_t *navigation,
	const navigation_agent_t *agent, float x, float z, float near_height, bool by_objects, float normal_out[3])
{
	float heights[3];

	for (int k = 0; k < (normal_out != NULL ? 3 : 1); k++)
	{
		float at_x = x + (k == 1 ? FOOT_NORMAL_METERS : 0.0f);
		float at_z = z + (k == 2 ? FOOT_NORMAL_METERS : 0.0f);
		float top;

		heights[k] = by_objects ? navigation_surface_height(navigation, terrain, agent, at_x, at_z, near_height) : terrain_sample_height_meters(terrain, at_x, at_z);
		if (by_objects && actors->physics != NULL && physics_walker_ground(actors->physics, at_x, at_z, near_height, type->step_meters, true, &top))
		{
			heights[k] = SDL_max(heights[k], top);
		}
	}
	if (normal_out != NULL)
	{
		float length;

		for (int k = 1; k < 3; k++)
		{
			heights[k] = SDL_fabsf(heights[k] - heights[0]) > FOOT_NORMAL_METERS ? heights[0] : heights[k];
		}
		normal_out[0] = -(heights[1] - heights[0]) / FOOT_NORMAL_METERS;
		normal_out[1] = 1.0f;
		normal_out[2] = -(heights[2] - heights[0]) / FOOT_NORMAL_METERS;
		length = vector_length(normal_out);
		for (int k = 0; k < 3; k++)
		{
			normal_out[k] /= length;
		}
	}
	return heights[0];
}

static float eased(float from, float to, float seconds, float time_constant)
{
	return from + (to - from) * (1.0f - SDL_expf(-seconds / time_constant));
}

// The ground under the feet of one that steps on them, and the body by it:
// with the terrain's slope as it is (terrain_forward, terrain_right, its
// height under the middle), and over what objects its feet are on (stones,
// a curb, a stair) level across, near enough, half way up with the front
// or the back ones; as low as the leg that reaches lowest needs, the
// others bend
static void body_over_feet(const actors_t *actors, actor_t *actor, const terrain_t *terrain, const navigation_t *navigation,
	const navigation_agent_t *agent, float turn, float center_height, bool by_objects, float seconds, float *slope_forward, float *slope_right, float *height)
{
	const actor_type_t *type = &actors->types[actor->type];
	float cosine = SDL_cosf(turn) * actor->scale;
	float sine = SDL_sinf(turn) * actor->scale;
	float over[4];
	float ends[2] = { 0.0f, 0.0f };        // the mean over the terrain: front, back
	float sides[2] = { 0.0f, 0.0f };       // on +X, on -X
	float middle_z = 0.0f;
	float length = 0.0f;
	float width = 0.0f;
	float reach = 0.0f;
	float mean = 0.0f;
	float under = 0.0f;
	float up_forward;
	float up_right;
	bool known = actor->feet_known && actor->ik_weight > 0.0f;

	for (int i = 0; i < 4; i++)
	{
		middle_z += 0.25f * type->legs[i].bind_toes[2];
	}
	for (int i = 0; i < 4; i++)
	{
		const actor_leg_t *leg = &type->legs[i];
		float x = known ? actor->foot_x[i] : actor->x + cosine * leg->bind_toes[0] + sine * leg->bind_toes[2];
		float z = known ? actor->foot_z[i] : actor->z - sine * leg->bind_toes[0] + cosine * leg->bind_toes[2];
		bool near_object = by_objects && navigation_objects_near(navigation, x, z);
		float ground = foot_ground_at(actors, type, terrain, navigation, agent, x, z, center_height, near_object, known ? actor->foot_normal[i] : NULL);

		// (its tip too: at the foot of a step, up on it, not into it)
		if (known && near_object)
		{
			float tip_x = x + SDL_sinf(turn) * FOOT_TIP_SHARE * type->height_meters;
			float tip_z = z + SDL_cosf(turn) * FOOT_TIP_SHARE * type->height_meters;

			ground = SDL_max(ground, foot_ground_at(actors, type, terrain, navigation, agent, tip_x, tip_z, center_height, true, NULL));
		}
		actor->foot_ground[i] = ground;
		if (known)
		{
			float wanted = ground;

			// (in the air: over what it is about to be over too)
			actor->foot_ahead[i] = ground;
			if (!actor->foot_planted[i] && near_object)
			{
				actor->foot_ahead[i] = foot_ground_at(actors, type, terrain, navigation, agent, x + actor->foot_speed[i][0] * FOOT_AHEAD_SECONDS,
					z + actor->foot_speed[i][1] * FOOT_AHEAD_SECONDS, center_height, true, NULL);
				wanted = SDL_max(ground, actor->foot_ahead[i]);
			}
			actor->foot_height[i] = !near_object || SDL_fabsf(wanted - actor->foot_height[i]) > PLACE_SNAP_METERS ? wanted
				: eased(actor->foot_height[i], wanted, seconds, actor->foot_planted[i] || wanted > actor->foot_height[i] ? FOOT_UP_SECONDS : FOOT_DOWN_SECONDS);
			ground = actor->foot_height[i];
		}
		over[i] = near_object ? ground - terrain_sample_height_meters(terrain, x, z) : 0.0f;
		mean += 0.25f * over[i];
		ends[leg->bind_toes[2] > middle_z ? 0 : 1] += 0.5f * over[i];
		sides[leg->bind_toes[0] > 0.0f ? 0 : 1] += 0.5f * over[i];
		length += 0.5f * SDL_fabsf(leg->bind_toes[2] - middle_z) * actor->scale;
		width += 0.5f * SDL_fabsf(leg->bind_toes[0]) * actor->scale;
		reach = SDL_max(reach, leg->bind_toes[2] > middle_z ? 0.5f * type->height_meters : 0.0f);
	}
	up_forward = BODY_PITCH_SHARE * (ends[0] - ends[1]) / SDL_max(length, 0.1f);
	up_right = SDL_clamp(BODY_ROLL_SHARE * (sides[0] - sides[1]) / SDL_max(width, 0.1f), -BODY_ROLL_MOST, BODY_ROLL_MOST);
	for (int i = 0; i < 4; i++)
	{
		const actor_leg_t *leg = &type->legs[i];
		float there = mean + (up_forward * (leg->bind_toes[2] - middle_z) + up_right * leg->bind_toes[0]) * actor->scale;

		under = SDL_min(under, over[i] - there + LEG_SPARE_SHARE * reach);
	}
	*slope_forward += up_forward;
	*slope_right += up_right;
	*height += mean + under - up_forward * middle_z * actor->scale;
}

static void place_on_ground(const actors_t *actors, actor_t *actor, const terrain_t *terrain, const water_t *water,
	const navigation_t *navigation, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	navigation_agent_t agent = agent_of(type);
	const actor_model_t *model = &actors->models[type->model];
	float turn = actor->yaw_radians - degrees_to_radians(type->front_degrees);
	float cosine = SDL_cosf(turn);
	float sine = SDL_sinf(turn);
	// Model space (x, z) to the map: turned around Y by turn
	float forward_x = sine * actor->scale;
	float forward_z = cosine * actor->scale;
	float right_x = cosine * actor->scale;
	float right_z = -sine * actor->scale;
	float back = model->feet_minimum_z;
	float front = model->feet_maximum_z;
	float middle_z = 0.5f * (back + front);
	// Narrow feet still give the sideways slope over a useful distance
	float half_width = SDL_max(0.5f * (model->feet_maximum_x - model->feet_minimum_x), 0.15f);
	float middle_x = 0.5f * (model->feet_minimum_x + model->feet_maximum_x);
	float length = SDL_max(front - back, 0.15f);
	float samples[4];
	float sample_offsets[4][2] = {
		{ middle_x, front }, { middle_x, back }, { middle_x + half_width, middle_z }, { middle_x - half_width, middle_z } };
	float lowest = 1e30f;
	float slope_forward;
	float slope_right;
	float plane_at_origin;
	float pitch;
	float roll;
	float align = type->ground_align;
	float depth = 0.0f;
	float velocity_x;
	float velocity_z;
	bool by_feet;
	float previous_y = actor->y;
	float center_height;
	// How much of the way to what it finds it goes this frame (1: all, the
	// first time and when paused)
	bool stepping = steps_on_its_feet(type);
	float easing = seconds > 0.0f && actor->placed ? 1.0f - SDL_expf(-seconds / (stepping ? BODY_EASE_SECONDS : PLACE_EASE_SECONDS)) : 1.0f;

	float ice_top = -1e30f;
	// The physics' shapes are asked what is underfoot only near the player
	// (navigation_detail_meters: further off no one sees a paw beside a tread)
	bool physics_rays = navigation == NULL || navigation_detail_near(navigation, actor->x, actor->z);

	if (water != NULL && !water_sample(water, actor->x, actor->z, &depth, &velocity_x, &velocity_z))
	{
		depth = 0.0f;
	}
	// On the ice: it stands on its surface, no water to wade or swim in
	if (water != NULL && water->iced && water_ice_surface(water, terrain, actor->x, actor->z, &ice_top))
	{
		depth = 0.0f;
	}
	else
	{
		ice_top = -1e30f;
	}
	// The deeper the water, the less the ground matters: afloat, it is level
	align *= 1.0f - SDL_clamp(depth / type->swim_depth_meters, 0.0f, 1.0f);
	actor->swimming = depth > type->swim_depth_meters;
	// Feet on the ground let go as the water lifts it
	actor->ik_weight = type->leg_count > 0 && navigation != NULL ? 1.0f - SDL_clamp(depth / type->swim_depth_meters, 0.0f, 1.0f)
		: 0.0f;
	// (its feet not on the ground under the ice)
	if (ice_top > -1e29f)
	{
		actor->ik_weight = 0.0f;
		align = 0.0f;
	}

	if (model->feet_maximum_z < model->feet_minimum_z || type->ground_align <= 0.0f)
	{
		// No feet found, or upright whatever it stands on (people): stand
		// on the point under the origin (not up on an anvil's stump its
		// front foot's reach is over)
		back = front = middle_z = middle_x = 0.0f;
		sample_offsets[0][1] = sample_offsets[1][1] = 0.0f;
		sample_offsets[2][1] = sample_offsets[3][1] = 0.0f;
	}
	// What it stands on under its middle first (within a little more than
	// its step of the body: a body tilted at a terrace's edge, its back
	// feet below, still finds the terrace under it), then each sample
	// against that: one that once fell to the ground beside a tread no
	// longer drags the body down into the terrace it walks on
	{
		navigation_agent_t placing = agent;

		placing.step_meters += PLACE_REACH_EXTRA_METERS;
		// (the navigation's alone: the physics' shapes only refine the
		// samples round it, within a step of it, so a wall of logs, each a
		// ledge, is not climbed log by log onto the roof)
		center_height = navigation != NULL && actor->placed ? navigation_surface_height(navigation, terrain, &placing, actor->x, actor->z,
			actor->center_ground) : actor->y;
		actor->center_ground = center_height;
		agent = placing;
	}
	for (int k = 0; k < 4; k++)
	{
		float x = actor->x + right_x * sample_offsets[k][0] + forward_x * sample_offsets[k][1];
		float z = actor->z + right_z * sample_offsets[k][0] + forward_z * sample_offsets[k][1];
		// (what it can be on there is what is within its step of the body:
		// a sample's own last height let one that once fell to the ground
		// beside a stair's tread stay there, the body sunk in the terrace
		// it walked on)
		float near_height = actor->placed ? center_height : (actor->ground_samples_known ? actor->ground_samples[k] : actor->y);

		samples[k] = navigation != NULL && !stepping ? navigation_surface_height(navigation, terrain, &agent, x, z, near_height)
			: terrain_sample_height_meters(terrain, x, z);
		// What the physics has there too, by the objects' real shapes: a
		// door's step, an inn's terrace, a stair no wider than a navigation
		// cell's quarter; anything up to a step over the body (people, and
		// the animals: on a terrace, up its stair)
		// Only where something stands (bare ground is the terrain's, which
		// the navigation gave) and near enough the player for it to be
		// seen: forty rays an actor a frame, everywhere, was a sixth of
		// the game's time
		if (actors->physics != NULL && actor->placed && physics_rays && !stepping)
		{
			float top;

			if ((navigation == NULL || navigation_objects_near(navigation, x, z))
				&& physics_walker_ground(actors->physics, x, z, near_height, type->step_meters, false, &top) && top > samples[k])
			{
				samples[k] = top;
			}
		}
		actor->ground_samples[k] = samples[k];
		lowest = SDL_min(lowest, samples[k]);
	}
	actor->ground_samples_known = navigation != NULL;
	// Rise per meter of the map along the model's front and right
	slope_forward = (samples[0] - samples[1]) / (length * actor->scale);
	slope_right = (samples[2] - samples[3]) / (2.0f * half_width * actor->scale);
	plane_at_origin = 0.25f * (samples[0] + samples[1] + samples[2] + samples[3])
		- slope_forward * middle_z * actor->scale - slope_right * middle_x * actor->scale;

	if (stepping)
	{
		body_over_feet(actors, actor, terrain, navigation, &agent, turn, center_height, navigation != NULL && physics_rays, seconds, &slope_forward, &slope_right,
			&plane_at_origin);
		lowest = plane_at_origin;
	}

	// The ground under each foot, where the animation put it last frame,
	// each foot looking near its own last height; only an object's top (a
	// deck, a boulder) bends the leg: on the terrain the animation stays as
	// it is (the body leans with the slope already)
	by_feet = actor->ik_weight > 0.0f && actor->feet_known && !stepping;
	if (by_feet)
	{
		for (int i = 0; i < type->leg_count; i++)
		{
			float foot_x = actor->foot_x[i];
			float foot_z = actor->foot_z[i];
			bool on_object = false;
			// (only an object's top bends the leg: with nothing by the
			// foot, or too far for anyone to see its legs, the terrain
			// under it and no more; three looks at the rectangles a leg
			// each frame, for every walker on the map, were the most of
			// what its placing cost)
			bool by_object = physics_rays && navigation_objects_near(navigation, foot_x, foot_z);
			float ground = by_object ? navigation_surface_height_on(navigation, terrain, &agent, foot_x, foot_z,
				actor->placed ? center_height : actor->foot_ground[i], &on_object) : terrain_sample_height_meters(terrain, foot_x, foot_z);
			float ground_x = by_object ? navigation_surface_height(navigation, terrain, &agent, foot_x + IK_NORMAL_METERS, foot_z, ground) : ground;
			float ground_z = by_object ? navigation_surface_height(navigation, terrain, &agent, foot_x, foot_z + IK_NORMAL_METERS, ground) : ground;
			float normal[3];

			// (and the physics' real shapes under the foot: a tread, a
			// terrace's flags; then level)
			if (actors->physics != NULL && by_object)
			{
				float top;

				if (physics_walker_ground(actors->physics, foot_x, foot_z, center_height, type->step_meters, true, &top) && top > ground + 0.01f)
				{
					ground = top;
					ground_x = top;
					ground_z = top;
					on_object = true;
				}
			}
			normal[0] = -(ground_x - ground) / IK_NORMAL_METERS;
			normal[1] = 1.0f;
			normal[2] = -(ground_z - ground) / IK_NORMAL_METERS;
			float normal_length = vector_length(normal);
			float wanted_weight = on_object ? 1.0f : 0.0f;

			actor->foot_ground[i] = ground;
			// What the foot stands on follows the ground found, eased, and so
			// does how much the leg bends for it
			actor->foot_height[i] = easing < 1.0f && SDL_fabsf(ground - actor->foot_height[i]) < PLACE_SNAP_METERS
				? actor->foot_height[i] + (ground - actor->foot_height[i]) * easing : ground;
			actor->foot_weight[i] = easing < 1.0f ? actor->foot_weight[i] + (wanted_weight - actor->foot_weight[i]) * easing
				: wanted_weight;
			for (int k = 0; k < 3; k++)
			{
				actor->foot_normal[i][k] = normal[k] / normal_length;
			}
		}
	}

	pitch = SDL_clamp(SDL_atanf(slope_forward), -ACTOR_LEAN_MAXIMUM_RADIANS, ACTOR_LEAN_MAXIMUM_RADIANS) * align;
	roll = SDL_clamp(SDL_atanf(slope_right), -ACTOR_LEAN_MAXIMUM_RADIANS, ACTOR_LEAN_MAXIMUM_RADIANS) * align;
	if (easing < 1.0f)
	{
		pitch = actor->lean_pitch + (pitch - actor->lean_pitch) * easing;
		roll = actor->lean_roll + (roll - actor->lean_roll) * easing;
	}
	actor->lean_pitch = pitch;
	actor->lean_roll = roll;
	compose_rotation(turn, pitch, roll, actor->rotation);

	actor->y = lerp_float(lowest, plane_at_origin, align);
	actor->y = SDL_max(actor->y, ice_top);
	if (depth > 0.0f)
	{
		// Afloat once the water is deeper than its swimming depth: the body
		// that deep under the surface (continuous with standing at that depth)
		float surface = terrain_sample_height_meters(terrain, actor->x, actor->z) + depth;

		actor->y = SDL_max(actor->y, surface - type->swim_depth_meters);
	}
	if (easing < 1.0f && SDL_fabsf(actor->y - previous_y) < PLACE_SNAP_METERS)
	{
		actor->y = previous_y + (actor->y - previous_y) * easing;
	}
	actor->placed = navigation != NULL;
}

// ---------------------------------------------------------------------------
// Animation

static const actor_model_t *model_of(const actors_t *actors, const actor_t *actor)
{
	return &actors->models[actors->types[actor->type].model];
}

// How long the action plays, in real seconds
static float action_length(const actor_model_t *model, int action)
{
	const actor_file_action_t *info = &model->actions[action];

	return info->duration_seconds > 0.0f ? info->duration_seconds : model->clips[info->clip].info.duration_seconds;
}

static void sample_action(const actor_model_t *model, int action, float seconds, actor_file_key_t *pose_out)
{
	const actor_file_action_t *info = &model->actions[action];
	float length = action_length(model, action);
	float clip_length = model->clips[info->clip].info.duration_seconds;

	if ((info->flags & ACTOR_ACTION_LOOP) != 0)
	{
		seconds = SDL_fmodf(seconds, length);
	}
	actor_model_sample_clip(model, info->clip, SDL_clamp(seconds, 0.0f, length) / length * clip_length, pose_out);
}

// Two bones from hip through knee to ankle, bent so the ankle gets to the
// target (or as near as the legs reach), the knee staying on the side it
// was on: the new knee and ankle
static void solve_two_bones(const float hip[3], const float knee[3], const float ankle[3], const float target[3], float knee_out[3],
	float ankle_out[3])
{
	float upper[3] = { knee[0] - hip[0], knee[1] - hip[1], knee[2] - hip[2] };
	float lower[3] = { ankle[0] - knee[0], ankle[1] - knee[1], ankle[2] - knee[2] };
	float to_target[3] = { target[0] - hip[0], target[1] - hip[1], target[2] - hip[2] };
	float upper_length = vector_length(upper);
	float lower_length = vector_length(lower);
	float distance = vector_length(to_target);
	float direction[3];
	float bend[3];
	float along;
	float bend_length;
	float cosine;
	float sine;

	if (distance < 1e-5f || upper_length < 1e-5f || lower_length < 1e-5f)
	{
		SDL_memcpy(knee_out, knee, sizeof(float) * 3);
		SDL_memcpy(ankle_out, ankle, sizeof(float) * 3);
		return;
	}
	for (int k = 0; k < 3; k++)
	{
		direction[k] = to_target[k] / distance;
	}
	distance = SDL_clamp(distance, SDL_fabsf(upper_length - lower_length) + 1e-3f, 0.999f * (upper_length + lower_length));
	// Which way the knee bends: its side of the line to the target
	along = upper[0] * direction[0] + upper[1] * direction[1] + upper[2] * direction[2];
	for (int k = 0; k < 3; k++)
	{
		bend[k] = upper[k] - direction[k] * along;
	}
	bend_length = vector_length(bend);
	if (bend_length < 1e-5f)
	{
		// Straight as animated: bend it forward (+Z), across the line
		float forward[3] = { 0.0f, 0.0f, 1.0f };

		along = direction[2];
		for (int k = 0; k < 3; k++)
		{
			bend[k] = forward[k] - direction[k] * along;
		}
		bend_length = SDL_max(vector_length(bend), 1e-5f);
	}
	cosine = (upper_length * upper_length + distance * distance - lower_length * lower_length) / (2.0f * upper_length * distance);
	cosine = SDL_clamp(cosine, -1.0f, 1.0f);
	sine = SDL_sqrtf(1.0f - cosine * cosine);
	for (int k = 0; k < 3; k++)
	{
		knee_out[k] = hip[k] + direction[k] * upper_length * cosine + bend[k] / bend_length * upper_length * sine;
		ankle_out[k] = hip[k] + direction[k] * distance;
	}
}

// Feet on the ground: each leg of the animated pose bent so its foot stands
// on what is under it (actor->foot_ground, from the move), as high above it
// as the animation lifts it above the body's ground plane, the foot turned
// with the slope while it is down. Then the skinning matrices. Where the
// animation put the feet is kept for the next move.
static bool walking_action(const actor_type_t *type, int action);
static float wrap_angle(float radians);

// A leg of the pose bent so its ankle gets to target and its foot is turned
// to foot_rotation (model space); its bones' turns back into the pose
static void bend_leg(const actor_model_t *model, const actor_leg_t *leg, const actor_file_key_t *global, const float target[3], const float foot_rotation[4],
	actor_file_key_t *pose)
{
	const float *hip = global[leg->upper].translation;
	const float *knee = global[leg->lower].translation;
	const float *ankle = global[leg->foot].translation;
	float new_knee[3];
	float new_ankle[3];
	float old_part[3];
	float new_part[3];
	float moved[3];
	float turn_upper[4];
	float turn_lower[4];
	float upper_rotation[4];
	float lower_rotation[4];
	float temporary[4];
	float parent_inverse[4];
	int parent = model->bones[leg->upper].parent;

	solve_two_bones(hip, knee, ankle, target, new_knee, new_ankle);
	for (int k = 0; k < 3; k++)
	{
		old_part[k] = knee[k] - hip[k];
		new_part[k] = new_knee[k] - hip[k];
	}
	quaternion_between(old_part, new_part, turn_upper);
	for (int k = 0; k < 3; k++)
	{
		old_part[k] = ankle[k] - knee[k];
		new_part[k] = new_ankle[k] - new_knee[k];
	}
	quaternion_rotate(turn_upper, old_part, moved);
	quaternion_between(moved, new_part, turn_lower);
	quaternion_multiply(turn_upper, global[leg->upper].rotation, upper_rotation);
	quaternion_multiply(turn_lower, turn_upper, temporary);
	quaternion_multiply(temporary, global[leg->lower].rotation, lower_rotation);
	if (parent >= 0)
	{
		quaternion_conjugate(global[parent].rotation, parent_inverse);
		quaternion_multiply(parent_inverse, upper_rotation, pose[leg->upper].rotation);
	}
	else
	{
		SDL_memcpy(pose[leg->upper].rotation, upper_rotation, sizeof(upper_rotation));
	}
	quaternion_conjugate(upper_rotation, parent_inverse);
	quaternion_multiply(parent_inverse, lower_rotation, pose[leg->lower].rotation);
	quaternion_conjugate(lower_rotation, parent_inverse);
	quaternion_multiply(parent_inverse, foot_rotation, pose[leg->foot].rotation);
}

// Which of the feet of one that stands is to step after its body: the one
// furthest off its place, if that is too far, one at a time (two, if it is
// far too much); -1: none
static int foot_to_step(const actor_t *actor, const float off[4], const float reaches[4])
{
	float limit = actor->feet_rest_seconds > FOOT_REST_SECONDS ? FOOT_REST_SHARE : FOOT_STRAY_SHARE;
	float most = 0.0f;
	int stepping = 0;
	int best = -1;

	for (int i = 0; i < 4; i++)
	{
		stepping += actor->foot_step[i] >= 0.0f ? 1 : 0;
		if (actor->foot_planted[i] && off[i] / reaches[i] > most)
		{
			most = off[i] / reaches[i];
			best = i;
		}
	}
	return most > (stepping == 0 ? limit : (stepping == 1 ? 1.6f * FOOT_STRAY_SHARE : 1e9f)) ? best : -1;
}

// The feet of one that steps on them (steps_on_its_feet; actor_t): those
// down held where they are on the map, those up let after their clip over
// what is under them, and the legs bent for it
static void step_feet(const actors_t *actors, actor_t *actor, const actor_model_t *model, actor_file_key_t *pose)
{
	static const float model_up[3] = { 0.0f, 1.0f, 0.0f };
	const actor_type_t *type = &actors->types[actor->type];
	const float seconds = actor->feet_seconds;
	const bool known = actor->feet_known;
	const float turn = actor->yaw_radians - degrees_to_radians(type->front_degrees);
	const float yaw_only[4] = { 0.0f, SDL_sinf(0.5f * turn), 0.0f, SDL_cosf(0.5f * turn) };
	const bool walks = walking_action(type, actor->action) && actor->action != type->idle_action;
	// (its feet hold standing and walking; lying down, dying, rearing up
	// they are its clip's)
	const bool holds = walks || (model->actions[actor->action].flags & ACTOR_ACTION_LOOP) != 0 || actor->action == type->idle_action;
	actor_file_key_t global[ACTOR_FILE_MAX_BONES];
	float inverse[4];
	float places[4][2];                    // its clip's toes, over the map
	float lifts[4];                        // ...and over the ground
	float reaches[4];
	float off[4];
	int to_step;
	// (setting out, its clips still mixed: feet that are to be gone by now
	// are taken up as standing ones are, not dragged)
	bool sets_out;

	actor->feet_seconds = 0.0f;
	actor->feet_rest_seconds += seconds;
	actor_model_compose_global(model, pose, global);
	quaternion_conjugate(actor->rotation, inverse);
	for (int i = 0; i < 4; i++)
	{
		const actor_leg_t *leg = &type->legs[i];
		const float *hip = global[leg->upper].translation;
		const float *knee = global[leg->lower].translation;
		const float *ankle = global[leg->foot].translation;
		const float *toes = global[leg->toes].translation;
		float scaled[3] = { toes[0] * actor->scale, toes[1] * actor->scale, toes[2] * actor->scale };
		float over[3];

		quaternion_rotate(yaw_only, scaled, over);
		places[i][0] = actor->x + over[0];
		places[i][1] = actor->z + over[2];
		lifts[i] = SDL_max(toes[1] - leg->bind_toes[1], 0.0f) * actor->scale;
		reaches[i] = (vector_length((float[3]){ knee[0] - hip[0], knee[1] - hip[1], knee[2] - hip[2] })
			+ vector_length((float[3]){ ankle[0] - knee[0], ankle[1] - knee[1], ankle[2] - knee[2] })) * actor->scale;
		if (!known)
		{
			// The first time: where its clip has them
			actor->foot_x[i] = places[i][0];
			actor->foot_z[i] = places[i][1];
			actor->foot_height[i] = actor->placed ? actor->foot_ground[i] : actor->y;
			actor->foot_planted[i] = holds && lifts[i] < FOOT_LANDED_SHARE * reaches[i];
			actor->foot_step[i] = -1.0f;
			actor->foot_shift[i][0] = actor->foot_shift[i][1] = 0.0f;
			actor->foot_speed[i][0] = actor->foot_speed[i][1] = 0.0f;
			actor->foot_yaw[i] = actor->foot_planted[i] ? actor->yaw_radians : 0.0f;
			actor->foot_normal[i][0] = actor->foot_normal[i][2] = 0.0f;
			actor->foot_normal[i][1] = 1.0f;
		}
		off[i] = SDL_sqrtf((actor->foot_x[i] - places[i][0]) * (actor->foot_x[i] - places[i][0]) + (actor->foot_z[i] - places[i][1]) * (actor->foot_z[i] - places[i][1]));
	}
	actor->feet_known = true;
	sets_out = walks && SDL_fabsf(actor->speed) < 1.2f * type->walk_meters_per_second;
	to_step = holds && !walks ? foot_to_step(actor, off, reaches) : -1;
	for (int i = 0; i < 4; i++)
	{
		const actor_leg_t *leg = &type->legs[i];
		const float *ankle = global[leg->foot].translation;
		const float *toes = global[leg->toes].translation;
		bool was_planted = actor->foot_planted[i];
		float before[2] = { actor->foot_x[i], actor->foot_z[i] };
		float foot[3] = { (ankle[0] - toes[0]) * actor->scale, (ankle[1] - toes[1]) * actor->scale, (ankle[2] - toes[2]) * actor->scale };
		float up = lifts[i];
		float foot_turn;
		float planted;
		float turn_foot[4];
		float tilt_foot[4];
		float temporary[4];
		float world_rotation[4];
		float foot_rotation[4];
		float part[3];
		float target[3];

		// Where it is over the map
		if (was_planted && (!holds || lifts[i] > FOOT_LIFTED_SHARE * reaches[i] || i == to_step || (sets_out && off[i] > FOOT_STRAY_SHARE * reaches[i])))
		{
			actor->foot_planted[i] = false;
			actor->foot_yaw[i] = SDL_clamp(wrap_angle(actor->foot_yaw[i] - actor->yaw_radians), -FOOT_TURN_MOST, FOOT_TURN_MOST);
			actor->foot_shift[i][0] = actor->foot_x[i] - places[i][0];
			actor->foot_shift[i][1] = actor->foot_z[i] - places[i][1];
			if (lifts[i] <= FOOT_LIFTED_SHARE * reaches[i] && holds)
			{
				actor->foot_step[i] = 0.0f;
				actor->foot_from[i][0] = actor->foot_x[i];
				actor->foot_from[i][1] = actor->foot_z[i];
				actor->feet_rest_seconds = 0.0f;
			}
		}
		if (actor->foot_planted[i])
		{
			// (walking, its clip and its body not quite at one: drawn after)
			if (off[i] > FOOT_STRAY_SHARE * reaches[i] && walks)
			{
				float kept = FOOT_STRAY_SHARE * reaches[i] / off[i];

				actor->foot_x[i] = places[i][0] + (actor->foot_x[i] - places[i][0]) * kept;
				actor->foot_z[i] = places[i][1] + (actor->foot_z[i] - places[i][1]) * kept;
			}
		}
		else
		{
			float left = SDL_expf(-seconds / FOOT_SHIFT_SECONDS);

			actor->foot_yaw[i] *= left;
			if (actor->foot_step[i] >= 0.0f)
			{
				float along;

				// (its clip lifts it now: that takes it on)
				actor->foot_step[i] = SDL_min(actor->foot_step[i] + seconds / (FOOT_STEP_SECONDS * SDL_sqrtf(reaches[i])), 1.0f);
				along = smoothstep_float(0.0f, 1.0f, actor->foot_step[i]);
				actor->foot_x[i] = actor->foot_from[i][0] + (places[i][0] - actor->foot_from[i][0]) * along;
				actor->foot_z[i] = actor->foot_from[i][1] + (places[i][1] - actor->foot_from[i][1]) * along;
				actor->foot_shift[i][0] = actor->foot_x[i] - places[i][0];
				actor->foot_shift[i][1] = actor->foot_z[i] - places[i][1];
				up += FOOT_STEP_UP_SHARE * reaches[i] * SDL_sinf(3.14159265f * actor->foot_step[i]);
				if (actor->foot_step[i] >= 1.0f || lifts[i] > FOOT_LIFTED_SHARE * reaches[i])
				{
					actor->foot_step[i] = -1.0f;
				}
			}
			else
			{
				actor->foot_shift[i][0] *= left;
				actor->foot_shift[i][1] *= left;
				actor->foot_x[i] = places[i][0] + actor->foot_shift[i][0];
				actor->foot_z[i] = places[i][1] + actor->foot_shift[i][1];
			}
			if (holds && actor->foot_step[i] < 0.0f && lifts[i] < FOOT_LANDED_SHARE * reaches[i] && !was_planted)
			{
				actor->foot_planted[i] = true;
				actor->foot_yaw[i] = wrap_angle(actor->yaw_radians + actor->foot_yaw[i]);
			}
		}
		if (seconds > 0.0f && known)
		{
			actor->foot_speed[i][0] = (actor->foot_x[i] - before[0]) / seconds;
			actor->foot_speed[i][1] = (actor->foot_z[i] - before[1]) / seconds;
		}
		// The foot turned as it came down, and with the ground there
		foot_turn = actor->foot_planted[i] ? SDL_clamp(wrap_angle(actor->foot_yaw[i] - actor->yaw_radians), -FOOT_TURN_MOST, FOOT_TURN_MOST) : actor->foot_yaw[i];
		turn_foot[0] = turn_foot[2] = 0.0f;
		turn_foot[1] = SDL_sinf(0.5f * (turn + foot_turn));
		turn_foot[3] = SDL_cosf(0.5f * (turn + foot_turn));
		planted = 1.0f - SDL_clamp(up / IK_LIFTED_METERS, 0.0f, 1.0f);
		quaternion_between(model_up, actor->foot_normal[i], tilt_foot);
		{
			float angle = 2.0f * SDL_acosf(SDL_clamp(SDL_fabsf(tilt_foot[3]), 0.0f, 1.0f));

			quaternion_scale(tilt_foot, planted * (angle > IK_TILT_MAXIMUM_RADIANS ? IK_TILT_MAXIMUM_RADIANS / angle : 1.0f));
		}
		quaternion_multiply(tilt_foot, turn_foot, temporary);
		quaternion_multiply(temporary, global[leg->foot].rotation, world_rotation);
		quaternion_multiply(inverse, world_rotation, foot_rotation);
		// Its ankle: over its toes, those on (or so far over) the ground
		quaternion_rotate(temporary, foot, part);
		part[0] += actor->foot_x[i] - actor->x;
		part[1] += actor->foot_height[i] + up + leg->bind_toes[1] * actor->scale - (actor->y - actor->root_lift);
		part[2] += actor->foot_z[i] - actor->z;
		quaternion_rotate(inverse, part, target);
		// (let go of the ground, jumping, swimming: as its clip has it)
		for (int k = 0; k < 3; k++)
		{
			target[k] = ankle[k] + (target[k] / actor->scale - ankle[k]) * actor->ik_weight;
		}
		if (actor->ik_weight < 1.0f)
		{
			const float *own = global[leg->foot].rotation;
			float sign = own[0] * foot_rotation[0] + own[1] * foot_rotation[1] + own[2] * foot_rotation[2] + own[3] * foot_rotation[3] < 0.0f ? -1.0f : 1.0f;
			float length = 0.0f;

			for (int k = 0; k < 4; k++)
			{
				foot_rotation[k] = own[k] + (sign * foot_rotation[k] - own[k]) * actor->ik_weight;
				length += foot_rotation[k] * foot_rotation[k];
			}
			for (int k = 0; k < 4; k++)
			{
				foot_rotation[k] /= SDL_max(SDL_sqrtf(length), 1e-6f);
			}
		}
		bend_leg(model, leg, global, target, foot_rotation, pose);
	}
	actor_model_compose_global(model, pose, global);
	actor_model_global_rows(model, global, actor->bone_rows);
}

static void place_feet(const actors_t *actors, actor_t *actor, const actor_model_t *model, actor_file_key_t *pose)
{
	static const float model_up[3] = { 0.0f, 1.0f, 0.0f };
	const actor_type_t *type = &actors->types[actor->type];
	actor_file_key_t global[ACTOR_FILE_MAX_BONES];
	float inverse[4];
	float up[3];
	float weight = actor->feet_known ? actor->ik_weight : 0.0f;
	float placement[3] = { actor->x, actor->y - actor->root_lift, actor->z };
	float new_foot_x[ACTOR_MAX_LEGS];
	float new_foot_z[ACTOR_MAX_LEGS];

	float turn = actor->yaw_radians - degrees_to_radians(type->front_degrees);
	float yaw_only[4] = { 0.0f, SDL_sinf(0.5f * turn), 0.0f, SDL_cosf(0.5f * turn) };

	actor_model_compose_global(model, pose, global);
	quaternion_conjugate(actor->rotation, inverse);
	quaternion_rotate(actor->rotation, model_up, up);
	for (int i = 0; i < type->leg_count; i++)
	{
		const actor_leg_t *leg = &type->legs[i];
		float *hip = global[leg->upper].translation;
		float *knee = global[leg->lower].translation;
		float *ankle = global[leg->foot].translation;
		float scaled[3] = { ankle[0] * actor->scale, ankle[1] * actor->scale, ankle[2] * actor->scale };
		float ankle_world[3];
		float plane;
		float delta;
		float reach;
		float target[3];
		float new_knee[3];
		float new_ankle[3];
		float turn_upper[4];
		float turn_lower[4];
		float turn_foot[4];
		float moved[3];
		float old_lower[3];
		float new_lower[3];
		float upper_rotation[4];
		float lower_rotation[4];
		float foot_rotation[4];
		float temporary[4];
		float planted;
		float leg_weight;

		// Where the foot is over the map, by the yaw alone: the lean (which
		// comes from the ground under the feet) must not move the feet over
		// it, or a foot by a rock's edge goes on and off it every frame
		quaternion_rotate(yaw_only, scaled, ankle_world);
		new_foot_x[i] = ankle_world[0] + placement[0];
		new_foot_z[i] = ankle_world[2] + placement[2];
		quaternion_rotate(actor->rotation, scaled, ankle_world);
		for (int k = 0; k < 3; k++)
		{
			ankle_world[k] += placement[k];
		}
		// Where the animation thinks the ground under the foot is: the body's
		// ground plane, at the point the ground was looked up at (the same
		// point for both: on an even slope they agree, and the leg is left
		// as animated)
		plane = actor->feet_known ? placement[1] - (up[0] * (actor->foot_x[i] - placement[0]) + up[2] * (actor->foot_z[i] - placement[2])) / up[1]
			: placement[1] - (up[0] * (new_foot_x[i] - placement[0]) + up[2] * (new_foot_z[i] - placement[2])) / up[1];
		if (!actor->feet_known)
		{
			// The first look for the ground under it starts there
			actor->foot_ground[i] = plane;
			actor->foot_height[i] = plane;
			actor->foot_weight[i] = 0.0f;
		}
		leg_weight = weight * actor->foot_weight[i];
		if (leg_weight <= 0.001f)
		{
			continue;
		}
		// The foot moves by how far the ground under it is from that
		reach = (vector_length((float[3]){ knee[0] - hip[0], knee[1] - hip[1], knee[2] - hip[2] })
			+ vector_length((float[3]){ ankle[0] - knee[0], ankle[1] - knee[1], ankle[2] - knee[2] })) * actor->scale;
		delta = SDL_clamp((actor->foot_height[i] - plane) * leg_weight, -0.5f * reach, reach);
		ankle_world[1] += delta;
		for (int k = 0; k < 3; k++)
		{
			ankle_world[k] -= placement[k];
		}
		quaternion_rotate(inverse, ankle_world, target);
		for (int k = 0; k < 3; k++)
		{
			target[k] /= actor->scale;
		}
		solve_two_bones(hip, knee, ankle, target, new_knee, new_ankle);

		// The thigh turns the knee where it goes; the calf, turned along,
		// turns the ankle where it goes
		quaternion_between((float[3]){ knee[0] - hip[0], knee[1] - hip[1], knee[2] - hip[2] },
			(float[3]){ new_knee[0] - hip[0], new_knee[1] - hip[1], new_knee[2] - hip[2] }, turn_upper);
		for (int k = 0; k < 3; k++)
		{
			old_lower[k] = ankle[k] - knee[k];
			new_lower[k] = new_ankle[k] - new_knee[k];
		}
		quaternion_rotate(turn_upper, old_lower, moved);
		quaternion_between(moved, new_lower, turn_lower);
		quaternion_multiply(turn_upper, global[leg->upper].rotation, upper_rotation);
		quaternion_multiply(turn_lower, turn_upper, temporary);
		quaternion_multiply(temporary, global[leg->lower].rotation, lower_rotation);
		// The foot keeps its turn in model space (the legs' bending does not
		// twist it), and turns with the slope while it is down
		{
			float normal[3];
			float lifted = ankle[1] - leg->bind_foot_height;

			quaternion_rotate(inverse, actor->foot_normal[i], normal);
			quaternion_between(model_up, normal, turn_foot);
			{
				float angle = 2.0f * SDL_acosf(SDL_clamp(SDL_fabsf(turn_foot[3]), 0.0f, 1.0f));

				planted = 1.0f - SDL_clamp(lifted * actor->scale / IK_LIFTED_METERS, 0.0f, 1.0f);
				quaternion_scale(turn_foot, leg_weight * planted * (angle > IK_TILT_MAXIMUM_RADIANS ? IK_TILT_MAXIMUM_RADIANS / angle : 1.0f));
			}
			quaternion_multiply(turn_foot, global[leg->foot].rotation, foot_rotation);
		}

		// Back to turns relative to the parents
		{
			float parent_inverse[4];

			int parent = model->bones[leg->upper].parent;

			if (parent >= 0)
			{
				quaternion_conjugate(global[parent].rotation, parent_inverse);
				quaternion_multiply(parent_inverse, upper_rotation, pose[leg->upper].rotation);
			}
			else
			{
				SDL_memcpy(pose[leg->upper].rotation, upper_rotation, sizeof(upper_rotation));
			}
			quaternion_conjugate(upper_rotation, parent_inverse);
			quaternion_multiply(parent_inverse, lower_rotation, pose[leg->lower].rotation);
			quaternion_conjugate(lower_rotation, parent_inverse);
			quaternion_multiply(parent_inverse, foot_rotation, pose[leg->foot].rotation);
		}
	}
	for (int i = 0; i < type->leg_count; i++)
	{
		actor->foot_x[i] = new_foot_x[i];
		actor->foot_z[i] = new_foot_z[i];
	}
	actor->feet_known = true;
	if (weight > 0.0f)
	{
		actor_model_compose_global(model, pose, global);
	}
	actor_model_global_rows(model, global, actor->bone_rows);
}

// Two poses mixed: from a toward b by amount (0..1)
static void mix_poses(int bone_count, actor_file_key_t *a, const actor_file_key_t *b, float amount)
{
	for (int bone = 0; bone < bone_count; bone++)
	{
		const float *to = b[bone].rotation;
		float *from = a[bone].rotation;
		float sign = from[0] * to[0] + from[1] * to[1] + from[2] * to[2] + from[3] * to[3] < 0.0f ? -1.0f : 1.0f;
		float length_squared = 0.0f;

		for (int k = 0; k < 3; k++)
		{
			a[bone].translation[k] += (b[bone].translation[k] - a[bone].translation[k]) * amount;
		}
		for (int k = 0; k < 4; k++)
		{
			from[k] += (sign * to[k] - from[k]) * amount;
			length_squared += from[k] * from[k];
		}
		for (int k = 0; k < 4; k++)
		{
			from[k] /= SDL_max(SDL_sqrtf(length_squared), 1e-6f);
		}
	}
}

static bool walking_action(const actor_type_t *type, int action);

// Its walk's pose bent round its curve (walk_curve): walk_left or
// walk_right at the same point of the step, mixed in so much
static void bend_walk(const actors_t *actors, const actor_t *actor, int action, float seconds, actor_file_key_t *pose)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	actor_file_key_t side_pose[ACTOR_FILE_MAX_BONES];
	int side = actor->walk_curve > 0.0f ? type->walk_left_action : type->walk_right_action;
	float length = action_length(model, action);
	float phase;

	if (action != type->walk_action || side < 0 || SDL_fabsf(actor->walk_curve) < 0.01f || length <= 0.0f)
	{
		return;
	}
	phase = SDL_fmodf(seconds, length) / length;
	phase = phase < 0.0f ? phase + 1.0f : phase;
	sample_action(model, side, phase * action_length(model, side), side_pose);
	mix_poses(model->bone_count, pose, side_pose, SDL_fabsf(actor->walk_curve));
}

// The pose's skinning matrices from the action and the crossfade
#define TAIL_SLOT_SECONDS 5.0f          // a tail whipped at most once in so long (tail_side)
#define TAIL_BOUT_CHANCE 0.6f
#define TAIL_LATER_SECONDS 0.07f        // each of its bones after the one before
#define TAIL_LAG_SECONDS 0.55f          // how much of its turning it hangs behind

// A number of its own for a creature and a time slot, 0 to 1
static float tail_chance(uint32_t id, int slot, uint32_t what)
{
	uint32_t value = id * 2654435761u ^ (uint32_t)slot * 2246822519u ^ what * 3266489917u;

	value ^= value >> 15;
	value *= 2246822519u;
	value ^= value >> 13;
	value *= 3266489917u;
	value ^= value >> 16;
	return (float)(value >> 8) / 16777216.0f;
}

// How far to a side its tail is flung at a time (radians): a slow sway that
// comes and goes, and in most TAIL_SLOT_SECONDS one bout of whipping
static float tail_side(uint32_t id, float seconds)
{
	const float own = 6.2831853f * tail_chance(id, 0, 1u);
	const int slot = (int)SDL_floorf(seconds / TAIL_SLOT_SECONDS);
	float side = (0.5f + 0.5f * SDL_sinf(0.23f * seconds + 2.0f * own)) * (0.13f * SDL_sinf(1.55f * seconds + own) + 0.07f * SDL_sinf(2.63f * seconds + 3.0f * own));

	// (one begun in the slot before may still go on)
	for (int k = slot - 1; k <= slot; k++)
	{
		float begins = ((float)k + tail_chance(id, k, 2u)) * TAIL_SLOT_SECONDS;
		float beats = 1.0f + SDL_floorf(3.0f * tail_chance(id, k, 3u));
		float beat_seconds = 0.75f + 0.45f * tail_chance(id, k, 4u);
		float along = (seconds - begins) / beat_seconds;

		if (tail_chance(id, k, 5u) < TAIL_BOUT_CHANCE && along > 0.0f && along < beats)
		{
			float hard = (0.45f + 0.75f * tail_chance(id, k, 6u)) * (tail_chance(id, k, 7u) < 0.5f ? -1.0f : 1.0f);
			// (over to one side and back past the middle, each beat; from
			// and to rest)
			float ends = SDL_min(along, beats - along);

			side += hard * SDL_sinf(6.2831853f * along) * smoothstep_float(0.0f, 0.25f, ends);
		}
	}
	return side;
}

// Its tail over what its clip has it do (actor_type_t.tail_swing): each
// bone after the one it hangs from, a little later
static void swing_tail(const actors_t *actors, const actor_t *actor, const actor_model_t *model, actor_file_key_t *pose)
{
	const actor_type_t *type = &actors->types[actor->type];
	actor_file_key_t global[ACTOR_FILE_MAX_BONES];

	if (type->tail_count < 2 || actor->tail_free <= 0.0f)
	{
		return;
	}
	actor_model_compose_global(model, pose, global);
	for (int k = 0; k < type->tail_count; k++)
	{
		int bone = type->tail_bones[k];
		int parent = model->bones[bone].parent;
		int next = k + 1 < type->tail_count ? type->tail_bones[k + 1] : bone;
		int from = k + 1 < type->tail_count ? bone : type->tail_bones[k - 1];
		float along[3] = { global[next].translation[0] - global[from].translation[0], global[next].translation[1] - global[from].translation[1],
			global[next].translation[2] - global[from].translation[2] };
		// (about the line across its side and its way: to a side it goes,
		// hanging or held out alike)
		float axis[3] = { 0.0f, -along[2], along[1] };
		float length = vector_length(axis);
		float angle = type->tail_swing * actor->tail_free * (1.0f - 0.45f * (float)k / (float)(type->tail_count - 1)) / (0.775f * (float)type->tail_count)
			* 1.25f * (tail_side(actor->id, actor->tail_seconds - TAIL_LATER_SECONDS * (float)k) + actor->tail_lag);
		float turn[4];
		float inverse[4];
		float own[3];
		float turned[4];

		if (length < 1e-5f || parent < 0)
		{
			continue;
		}
		for (int i = 0; i < 3; i++)
		{
			axis[i] /= length;
		}
		quaternion_conjugate(global[parent].rotation, inverse);
		quaternion_rotate(inverse, axis, own);
		for (int i = 0; i < 3; i++)
		{
			turn[i] = own[i] * SDL_sinf(-0.5f * angle);
		}
		turn[3] = SDL_cosf(0.5f * angle);
		quaternion_multiply(turn, pose[bone].rotation, turned);
		SDL_memcpy(pose[bone].rotation, turned, sizeof(turned));
	}
}

static void update_pose(const actors_t *actors, actor_t *actor)
{
	const actor_model_t *model = model_of(actors, actor);
	actor_file_key_t pose[ACTOR_FILE_MAX_BONES];
	actor_file_key_t old_pose[ACTOR_FILE_MAX_BONES];
	float blend_seconds = actors->types[actor->type].blend_seconds;

	actor->root_lift = 0.0f;
	if (actor->action < 0)
	{
		SDL_memcpy(actor->bone_rows, model->bind_rows, sizeof(float) * 12 * (size_t)model->bone_count);
		return;
	}
	sample_action(model, actor->action, actor->action_seconds, pose);
	bend_walk(actors, actor, actor->action, actor->action_seconds, pose);
	if (actor->previous_action >= 0 && actor->blend_left_seconds > 0.0f && blend_seconds > 0.0f)
	{
		// From the old pose to the new one, smoothly
		float amount = smoothstep_float(0.0f, 1.0f, 1.0f - actor->blend_left_seconds / blend_seconds);

		sample_action(model, actor->previous_action, actor->previous_seconds, old_pose);
		bend_walk(actors, actor, actor->previous_action, actor->previous_seconds, old_pose);
		mix_poses(model->bone_count, old_pose, pose, amount);
		SDL_memcpy(pose, old_pose, sizeof(actor_file_key_t) * (size_t)model->bone_count);
	}
	if (actors->types[actor->type].flies && model->bone_count > 0)
	{
		actor->root_lift = (pose[0].translation[1] - model->bones[0].translation[1]) * actor->scale;
	}
	swing_tail(actors, actor, model, pose);
	if (steps_on_its_feet(&actors->types[actor->type]))
	{
		step_feet(actors, actor, model, pose);
		return;
	}
	if (actors->types[actor->type].leg_count > 0)
	{
		place_feet(actors, actor, model, pose);
		return;
	}
	actor_model_pose_rows(model, pose, actor->bone_rows);
}

static void start_action(const actors_t *actors, actor_t *actor, int action)
{
	if (action == actor->action)
	{
		return;
	}
	actor->previous_action = actor->action;
	actor->previous_seconds = actor->action_seconds;
	actor->previous_rate = actor->action_rate;
	actor->blend_left_seconds = actor->previous_action >= 0 ? actors->types[actor->type].blend_seconds : 0.0f;
	actor->action = action;
	actor->action_seconds = 0.0f;
	actor->action_rate = 1.0f;
}

#define WALK_CURVE_PER_SECOND 2.5f      // its walk's bend eased this fast (all straight to all round a curve: 0.4 s)

static float walk_turn_radians_per_second(const actors_t *actors, const actor_t *actor, float speed);

// Debug: POTOP_ANIMATION_LOG=file and POTOP_ANIMATION_TYPE=name: every
// frame, each actor of that type's actions as they play (for
// tools/animation_check.py: the pose as drawn, its jumps)
static SDL_IOStream *animation_log;
static const char *animation_log_type;
static bool animation_log_tried;
static double animation_log_clock;

static void log_animation(const actors_t *actors, const actor_t *actor)
{
	const actor_model_t *model = model_of(actors, actor);

	SDL_IOprintf(animation_log, "%.4f %u %s %.4f %.3f %s %.4f %.4f %.3f %.3f\n", animation_log_clock, actor->id,
		actor->action >= 0 ? model->actions[actor->action].name : "-", (double)actor->action_seconds, (double)actor->action_rate,
		actor->previous_action >= 0 ? model->actions[actor->previous_action].name : "-", (double)actor->previous_seconds,
		(double)actor->blend_left_seconds, (double)actor->speed, (double)actor->walk_curve);
}

void actors_update(actors_t *actors, float seconds)
{
	if (!animation_log_tried)
	{
		const char *path = SDL_getenv("POTOP_ANIMATION_LOG");

		animation_log_tried = true;
		animation_log_type = SDL_getenv("POTOP_ANIMATION_TYPE");
		animation_log = path != NULL && animation_log_type != NULL ? SDL_IOFromFile(path, "w") : NULL;
	}
	animation_log_clock += seconds;
	actors->pose_clock++;
	for (int i = 0; i < actors->count; i++)
	{
		actor_t *actor = &actors->actors[i];
		const actor_model_t *model = model_of(actors, actor);

		actor->feet_seconds = SDL_min(actor->feet_seconds + seconds, 1.0f);
		if (actor->held)
		{
			continue;
		}
		if (actor->action >= 0)
		{
			const actor_file_action_t *info = &model->actions[actor->action];
			float length = action_length(model, actor->action);

			actor->action_seconds += seconds * actor->action_rate;
			if ((info->flags & ACTOR_ACTION_LOOP) == 0 && actor->action_seconds >= length)
			{
				int idle = actors->types[actor->type].idle_action;

				actor->action_seconds = length;
				// Once is once; dying is for good; jumping, its last pose
				// till the jump has it do the next thing (it stood idle a
				// frame between two of its clips)
				if (SDL_strncmp(info->name, "die", 3) != 0 && actor->jump_phase == 0 && idle >= 0 && idle != actor->action)
				{
					start_action(actors, actor, idle);
				}
			}
			else if ((info->flags & ACTOR_ACTION_LOOP) != 0 && actor->action_seconds >= length)
			{
				// Kept small, so the float keeps its precision
				actor->action_seconds = SDL_fmodf(actor->action_seconds, length);
			}
			else if ((info->flags & ACTOR_ACTION_LOOP) != 0 && actor->action_seconds < 0.0f && length > 0.0f)
			{
				// (played backwards: backing out)
				actor->action_seconds = length + SDL_fmodf(actor->action_seconds, length);
			}
		}
		if (actor->previous_action >= 0)
		{
			actor->previous_seconds += seconds * actor->previous_rate;
			actor->blend_left_seconds -= seconds;
			if (actor->blend_left_seconds <= 0.0f)
			{
				actor->previous_action = -1;
			}
		}
		// Its walk's bend: toward how fast it turns against how fast its
		// walk_left / walk_right turn at its speed (straight when it does
		// not walk), eased (a turn coming and going bends it smoothly)
		{
			const actor_type_t *type = &actors->types[actor->type];
			float wanted = 0.0f;

			if (actor->action == type->walk_action && type->walk_left_action >= 0 && type->walk_right_action >= 0 && SDL_fabsf(actor->speed) > 0.02f)
			{
				wanted = SDL_clamp(actor->turn_rate / SDL_max(walk_turn_radians_per_second(actors, actor, actor->speed), 1e-3f), -1.0f, 1.0f);
			}
			if (actor->walk_curve < wanted)
			{
				actor->walk_curve = SDL_min(actor->walk_curve + WALK_CURVE_PER_SECOND * seconds, wanted);
			}
			else
			{
				actor->walk_curve = SDL_max(actor->walk_curve - WALK_CURVE_PER_SECOND * seconds, wanted);
			}
		}
		// Its tail: by its clip alone lying, dying; else its own, late round
		// its turns
		if (actors->types[actor->type].tail_count > 0)
		{
			const actor_type_t *type = &actors->types[actor->type];
			bool loops = actor->action >= 0 && (model->actions[actor->action].flags & ACTOR_ACTION_LOOP) != 0;
			float free = actor->action >= 0 && (loops ? walking_action(type, actor->action) || actor->action == type->idle_action
				: SDL_strcmp(model->actions[actor->action].name, "eat") == 0) ? 1.0f : 0.0f;

			actor->tail_seconds = SDL_fmodf(actor->tail_seconds + seconds, 3600.0f);
			actor->tail_free += SDL_clamp(free - actor->tail_free, -2.0f * seconds, 2.0f * seconds);
			actor->tail_lag += (SDL_clamp(-TAIL_LAG_SECONDS * actor->turn_rate, -0.7f, 0.7f) - actor->tail_lag) * SDL_min(3.5f * seconds, 1.0f);
		}
		// The pose itself only when it is drawn (ensure_pose); a flyer's
		// now (its pose lifts it: where it is, its box, come from it)
		if (actors->types[actor->type].flies)
		{
			update_pose(actors, actor);
			actor->pose_frame = actors->pose_clock;
		}
		if (animation_log != NULL && SDL_strcmp(actors->types[actor->type].name, animation_log_type) == 0)
		{
			log_animation(actors, actor);
		}
	}
}

int actors_find(const actors_t *actors, uint32_t id)
{
	for (int next = actors->id_lists[id & (ACTOR_LISTS - 1)]; next != 0; next = actors->actors[next - 1].next_by_id)
	{
		if (actors->actors[next - 1].id == id)
		{
			return next - 1;
		}
	}
	return -1;
}

void actors_set_effort(actors_t *actors, uint32_t id, int effort)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		actors->actors[index].effort = (uint8_t)SDL_clamp(effort, ACTOR_EFFORT_ALL, ACTOR_EFFORT_ERRAND);
	}
}

void actors_set_pace(actors_t *actors, uint32_t id, actor_pace_t pace)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		actor_t *actor = &actors->actors[index];

		// (off at a run: its way looked at again, for what it leaps now
		// that it went round)
		if (pace == ACTOR_PACE_RUN && actor->pace != ACTOR_PACE_RUN && actor->moving && can_leap(&actors->types[actor->type]))
		{
			actor->path_dirty = true;
		}
		actor->pace = (uint8_t)pace;
	}
}

void actors_hold(actors_t *actors, uint32_t id, bool held)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		actors->actors[index].held = held;
	}
}

bool actors_leap(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);

	if (index < 0 || !can_leap(&actors->types[actors->actors[index].type]))
	{
		return false;
	}
	actors->actors[index].leap_asked = true;
	return true;
}

void actors_set_running(actors_t *actors, uint32_t id, bool running)
{
	actors_set_pace(actors, id, running ? ACTOR_PACE_RUN : ACTOR_PACE_WALK);
}

bool actors_play(actors_t *actors, uint32_t id, const char *action_name)
{
	int index = actors_find(actors, id);
	int action;

	if (index < 0)
	{
		return false;
	}
	action = actor_model_find_action(model_of(actors, &actors->actors[index]), action_name);
	if (action < 0)
	{
		return false;
	}
	// (a clip of its own, not its walk: a wanderer stops for it, or it
	// went on wandering once the clip was over)
	if (!walking_action(&actors->types[actors->actors[index].type], action))
	{
		actors->actors[index].wandering = false;
	}
	start_action(actors, &actors->actors[index], action);
	return true;
}

const char *actors_cycle_actions(actors_t *actors, int step)
{
	const char *first_name = NULL;

	for (int i = 0; i < actors->count; i++)
	{
		actor_t *actor = &actors->actors[i];
		const actor_model_t *model = model_of(actors, actor);
		int action;

		if (model->action_count == 0)
		{
			continue;
		}
		action = ((actor->action < 0 ? 0 : actor->action) + step + model->action_count) % model->action_count;
		start_action(actors, actor, action);
		if (first_name == NULL)
		{
			first_name = model->actions[action].name;
		}
	}
	return first_name;
}

bool actors_any_near(const actors_t *actors, float x, float z, float radius)
{
	for (int i = 0; i < actors->count; i++)
	{
		float dx = actors->actors[i].x - x;
		float dz = actors->actors[i].z - z;

		if (dx * dx + dz * dz <= radius * radius)
		{
			return true;
		}
	}
	return false;
}

// Flying (below)
static void pick_cruise_height(const actor_type_t *type, actor_t *actor);
static bool is_dying(const actors_t *actors, const actor_t *actor);
static bool plan_flight(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const char *why);

static float body_radius(const actors_t *actors, const actor_t *actor);

// One of a run of its own that goes wild: it brushes past things (not one
// that is kept whole out of them)
static bool brushes_past(const actor_type_t *type)
{
	return type->run_action >= 0 && !type->whole_body;
}

// A big body as thick as it is (actor_type_t.whole_body): its parts
#define BODY_BACK 1                    // from its middle to its rump, its hind legs
#define BODY_FRONT 2                   // from its middle to its chest, its forelegs
#define BODY_HEAD 4
#define BODY_WHOLE 7
#define BODY_TRUNK_RADIUS 0.94f        // its trunk's, of half its width
#define BODY_TRUNK_HEIGHT 0.60f        // its trunk's middle, of its height
#define BODY_CHEST_SHARE 0.50f         // its chest, of the way from its middle to its nose
#define BODY_HEAD_RADIUS 0.45f         // its head's, of half its width
#define BODY_HEAD_HEIGHT 0.74f
#define BODY_LEGS_RADIUS 0.36f
#define BODY_LEGS_HEIGHT 0.26f
#define BODY_ROOM_METERS 0.35f         // choosing a way: this much more to either side
#define BODY_FREE_SLACK 0.02f          // not touching: so much thinner than it is
#define BODY_BRUSH_SLACK 0.06f         // touching already: on along it, no deeper in than this
#define BODY_LEGS_SHARE 0.62f          // its feet, of the way to its rump

static float nose_meters(const actors_t *actors, const actor_t *actor)
{
	return model_of(actors, actor)->bounds_maximum.z * actors->types[actor->type].scale;
}

static float rump_meters(const actors_t *actors, const actor_t *actor)
{
	return -model_of(actors, actor)->bounds_minimum.z * actors->types[actor->type].scale;
}

static bool body_line_touches(const actors_t *actors, const actor_t *actor, float x, float z, float yaw, float from_along, float to_along, float height, float radius)
{
	float c = SDL_cosf(yaw);
	float s = SDL_sinf(yaw);
	float from[3] = { x + s * from_along, actor->y + height, z + c * from_along };
	float to[3] = { x + s * to_along, actor->y + height, z + c * to_along };

	return physics_capsule_touches(actors->physics, from, to, radius);
}

// Whether those parts of its body, standing at (x, z) turned to yaw, touch
// something. The whole of it at once, a little too thick, first: mostly
// nothing is near. slack: so much thinner (a step along a wall its flank
// is at is no step into it)
static bool body_touches(const actors_t *actors, const actor_t *actor, float x, float z, float yaw, int parts, float slack)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float half = 0.5f * (model->bounds_maximum.x - model->bounds_minimum.x) * type->scale;
	float nose = nose_meters(actors, actor);
	float rump = rump_meters(actors, actor);
	float trunk = BODY_TRUNK_RADIUS * half - slack;
	float head = BODY_HEAD_RADIUS * half - slack;
	float legs = BODY_LEGS_RADIUS * half - slack;
	float all = 0.40f * type->height_meters;
	float ends[2] = { (parts & BODY_BACK) != 0 ? -rump : 0.0f, (parts & BODY_HEAD) != 0 ? nose : ((parts & BODY_FRONT) != 0 ? BODY_CHEST_SHARE * nose + trunk : 0.0f) };

	if (actors->physics == NULL)
	{
		return false;
	}
	if (!body_line_touches(actors, actor, x, z, yaw, SDL_min(ends[0] + 0.3f * all, 0.0f), SDL_max(ends[1] - 0.3f * all, 0.0f), 0.55f * type->height_meters, all))
	{
		return false;
	}
	ends[0] = (parts & BODY_BACK) != 0 ? SDL_min(trunk - rump, 0.0f) : 0.0f;
	ends[1] = (parts & BODY_FRONT) != 0 ? BODY_CHEST_SHARE * nose : 0.0f;
	if ((parts & (BODY_BACK | BODY_FRONT)) != 0
		&& (body_line_touches(actors, actor, x, z, yaw, ends[0], ends[1], BODY_TRUNK_HEIGHT * type->height_meters, trunk)
			|| body_line_touches(actors, actor, x, z, yaw, (parts & BODY_BACK) != 0 ? -BODY_LEGS_SHARE * rump : 0.0f, (parts & BODY_FRONT) != 0 ? BODY_LEGS_SHARE * rump : 0.0f,
				BODY_LEGS_HEIGHT * type->height_meters, legs)))
	{
		return true;
	}
	return (parts & BODY_HEAD) != 0 && body_line_touches(actors, actor, x, z, yaw, BODY_CHEST_SHARE * nose, nose - head, BODY_HEAD_HEIGHT * type->height_meters, head);
}

// Whether those parts of its body may go to (x, z), turned to yaw: free
// there; or, where it touches something now, no deeper in it than brushing
// it (or it would be held by a wall its flank is at, able neither to step
// along it nor to turn from it)
static bool body_may_go(const actors_t *actors, const actor_t *actor, float x, float z, float yaw, int parts)
{
	return !body_touches(actors, actor, x, z, yaw, parts, BODY_FREE_SLACK)
		|| (body_touches(actors, actor, actor->x, actor->z, actor->yaw_radians, parts, BODY_FREE_SLACK)
			&& !body_touches(actors, actor, x, z, yaw, parts, BODY_BRUSH_SLACK));
}

// How much free there is ahead of its nose (or its chest, its legs), up to
// ROOM_MOST_METERS: looked at now and then, less and less far only where
// something is there
#define ROOM_MOST_METERS 0.8f
#define ROOM_LOOK_SECONDS 0.1f

static float room_ahead(const actors_t *actors, const actor_t *actor)
{
	static const float LOOKS[4] = { 0.4f, 0.2f, 0.1f, 0.05f };
	float s = SDL_sinf(actor->yaw_radians);
	float c = SDL_cosf(actor->yaw_radians);
	float free = 0.0f;

	if (!body_touches(actors, actor, actor->x + s * ROOM_MOST_METERS, actor->z + c * ROOM_MOST_METERS, actor->yaw_radians, BODY_FRONT | BODY_HEAD, BODY_FREE_SLACK))
	{
		return ROOM_MOST_METERS;
	}
	for (int k = 0; k < 4; k++)
	{
		float at = free + LOOKS[k];

		if (!body_touches(actors, actor, actor->x + s * at, actor->z + c * at, actor->yaw_radians, BODY_FRONT | BODY_HEAD, BODY_FREE_SLACK))
		{
			free = at;
		}
	}
	return free;
}

// Slower as it comes up to something, so it stops at it rather than
// against it
static float room_speed(const actors_t *actors, actor_t *actor, float wanted, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];

	if (!type->whole_body || wanted <= 0.0f || actors->physics == NULL)
	{
		actor->room_meters = ROOM_MOST_METERS;
		actor->room_look_in = 0.0f;
		return wanted;
	}
	actor->room_look_in -= seconds;
	if (actor->room_look_in <= 0.0f && !physics_busy(actors->physics))
	{
		actor->room_look_in = ROOM_LOOK_SECONDS;
		actor->room_meters = room_ahead(actors, actor);
	}
	else
	{
		actor->room_meters = SDL_max(actor->room_meters - actor->speed * seconds, 0.0f);
	}
	return actor->room_meters >= ROOM_MOST_METERS ? wanted : SDL_min(wanted, SDL_sqrtf(1.1f * SDL_max(actor->room_meters - 0.04f, 0.0f)));
}

static int tile_of(float meters)
{
	return (int)SDL_floorf(meters / ACTOR_TILE_METERS);
}

static uint32_t tile_list(int tile_x, int tile_z)
{
	uint32_t mixed = (uint32_t)tile_x * 73856093u ^ (uint32_t)tile_z * 19349663u;

	return (mixed ^ (mixed >> 15)) & (ACTOR_LISTS - 1);
}

// An actor into its lists (it is in none yet)
static void list_actor(actors_t *actors, int index)
{
	actor_t *actor = &actors->actors[index];
	int *by_id = &actors->id_lists[actor->id & (ACTOR_LISTS - 1)];
	int *in_tile;

	actor->tile_x = tile_of(actor->x);
	actor->tile_z = tile_of(actor->z);
	in_tile = &actors->tile_lists[tile_list(actor->tile_x, actor->tile_z)];
	actor->next_in_tile = *in_tile;
	*in_tile = index + 1;
	actor->next_by_id = *by_id;
	*by_id = index + 1;
	actors->widest_meters = SDL_max(actors->widest_meters, body_radius(actors, actor));
}

static void list_actors(actors_t *actors)
{
	SDL_zeroa(actors->tile_lists);
	SDL_zeroa(actors->id_lists);
	actors->widest_meters = 0.0f;
	for (int i = 0; i < actors->count; i++)
	{
		list_actor(actors, i);
	}
}

// On to a tile that is in the walk; false: past the last
static bool walk_tile(const actors_t *actors, actors_walk_t *walk)
{
	walk->x++;
	if (walk->x > walk->last_x)
	{
		walk->x = walk->first_x;
		walk->z++;
	}
	if (walk->z > walk->last_z)
	{
		return false;
	}
	walk->next = actors->tile_lists[tile_list(walk->x, walk->z)];
	return true;
}

actors_walk_t actors_walk(const actors_t *actors, float minimum_x, float minimum_z, float maximum_x, float maximum_z)
{
	actors_walk_t walk;

	// (a meter round: they have moved since they were put into the lists)
	walk.first_x = tile_of(minimum_x - 1.0f);
	walk.last_x = tile_of(maximum_x + 1.0f);
	walk.last_z = tile_of(maximum_z + 1.0f);
	walk.x = walk.first_x - 1;
	walk.z = tile_of(minimum_z - 1.0f);
	walk.next = 0;
	return walk;
}

int actors_walk_next(const actors_t *actors, actors_walk_t *walk)
{
	for (;;)
	{
		while (walk->next != 0)
		{
			int index = walk->next - 1;
			const actor_t *actor = &actors->actors[index];

			walk->next = actor->next_in_tile;
			// (another tile's, in the same list)
			if (actor->tile_x == walk->x && actor->tile_z == walk->z)
			{
				return index;
			}
		}
		if (!walk_tile(actors, walk))
		{
			// (asked again: still none)
			walk->x = walk->last_x;
			return -1;
		}
	}
}

// Over those round a stretch ahead of one, wide enough for the widest of
// them and for how far each gets meanwhile
static actors_walk_t walk_ahead(const actors_t *actors, const actor_t *actor, float direction_x, float direction_z, float length, float round)
{
	float end_x = actor->x + direction_x * length;
	float end_z = actor->z + direction_z * length;

	return actors_walk(actors, SDL_min(actor->x, end_x) - round, SDL_min(actor->z, end_z) - round, SDL_max(actor->x, end_x) + round,
		SDL_max(actor->z, end_z) + round);
}

uint32_t actors_add(actors_t *actors, const terrain_t *terrain, int type, float x, float z, float yaw_radians)
{
	actor_t *actor;

	if (type < 0 || type >= actors->type_count || actors->types[type].model < 0)
	{
		return 0;
	}
	if (actors->count == actors->capacity)
	{
		int capacity = SDL_max(16, actors->capacity * 2);
		actor_t *grown = SDL_realloc(actors->actors, sizeof(actor_t) * (size_t)capacity);

		if (grown == NULL)
		{
			return 0;
		}
		actors->actors = grown;
		actors->capacity = capacity;
	}
	actor = &actors->actors[actors->count++];
	SDL_zerop(actor);
	actor->id = actors->next_id++;
	actor->interactive = true;
	if (actors->next_id == 0)
	{
		actors->next_id = 1;
	}
	actor->type = type;
	actor->x = x;
	actor->z = z;
	actor->yaw_radians = yaw_radians;
	actor->spot_yaw_radians = yaw_radians;
	actor->home_x = x;
	actor->home_z = z;
	actor->home_yaw = yaw_radians;
	actor->origin_id = actor->id;
	actor->scale = actors->types[type].scale;
	actor->y = terrain_sample_height_meters(terrain, x, z);
	place_on_ground(actors, actor, terrain, NULL, NULL, 0.0f);
	actor->action = actors->types[type].idle_action;
	actor->action_rate = 1.0f;
	actor->previous_action = -1;
	actor->gait = -1;
	actor->stride_scale = 1.0f;
	actor->random_state = actor->id * 2654435761u;
	pick_cruise_height(&actors->types[type], actor);
	update_pose(actors, actor);
	actor->pose_frame = actors->pose_clock;
	list_actor(actors, actors->count - 1);
	actors->shadow_dirty = true;
	return actor->id;
}

bool actors_remove(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);

	if (index < 0)
	{
		return false;
	}
	actors->actors[index] = actors->actors[actors->count - 1];
	actors->count--;
	list_actors(actors);
	actors->shadow_dirty = true;
	return true;
}

uint32_t actors_find_origin(const actors_t *actors, uint32_t origin_id)
{
	for (int i = 0; i < actors->count; i++)
	{
		if (actors->actors[i].origin_id == origin_id)
		{
			return actors->actors[i].id;
		}
	}
	return 0;
}

bool actors_remove_nearest(actors_t *actors, float x, float z, float radius)
{
	int nearest = -1;
	float nearest_squared = radius * radius;

	for (int i = 0; i < actors->count; i++)
	{
		float dx = actors->actors[i].x - x;
		float dz = actors->actors[i].z - z;
		float squared = dx * dx + dz * dz;

		if (squared <= nearest_squared)
		{
			nearest = i;
			nearest_squared = squared;
		}
	}
	if (nearest < 0)
	{
		return false;
	}
	actors->actors[nearest] = actors->actors[actors->count - 1];
	actors->count--;
	list_actors(actors);
	actors->shadow_dirty = true;
	return true;
}

void actors_clear(actors_t *actors)
{
	if (actors->count > 0)
	{
		actors->shadow_dirty = true;
	}
	actors->count = 0;
	list_actors(actors);
}

// ---------------------------------------------------------------------------
// Moving about

// Whether an actor's ways go into the log (actors_t.log_paths; with
// log_paths_meters, only of those that near where the eye last was)
static bool path_logged(const actors_t *actors, const actor_t *actor)
{
	float dx;
	float dz;

	if (!actors->log_paths || actor == NULL || actors->log_paths_meters <= 0.0f || !actors->pose_eye_known)
	{
		return actors->log_paths;
	}
	dx = actor->x - actors->pose_eye.x;
	dz = actor->z - actors->pose_eye.z;
	return dx * dx + dz * dz <= actors->log_paths_meters * actors->log_paths_meters;
}

#define ARRIVE_METERS 0.3f            // at the goal
#define EXACT_ARRIVE_METERS 0.04f     // at the goal of an exact walk
#define EXACT_SHUFFLE_METERS 0.16f    // this near it, shuffled onto it
#define EXACT_SHUFFLE_SPEED 0.25f     // meters a second
#define SIDESTEP_METERS 0.7f          // an exact walk this short: turned onto it on the spot
#define SIDESTEP_LEAST_SECONDS 0.6f   // its slide no quicker than this
#define SIDESTEP_STEPS_RADIANS 0.5f   // a step or two with less than this to turn: its own steps (aside, back), not its turn's
#define SHUFFLE_METERS 0.12f          // nearer: a shuffle on the spot
#define SHUFFLE_SPEED 0.15f           // meters a second
#define GAIT_START_MORE_METERS 0.9f   // a walk's start only for a walk this much longer than it and its stop (shorter: as any walk)
#define GAIT_HOLD_MOST_SECONDS 2.5f   // turning on the spot for its start no longer than this
#define GAIT_START_RADIANS 0.8f       // facing the way this near: the walk's start straight on
#define GAIT_TURN_ABOUT_RADIANS 2.4f  // the way this far round behind: the start turning about
#define GAIT_PLAN_METERS 3.0f         // a stop planned from this near the goal
#define GAIT_STRIDE_LEAST 0.8f        // the stride stretched no more than this either way
#define GAIT_STRIDE_MOST 1.25f
#define WAYPOINT_METERS 0.6f          // past a waypoint on the way
// Its turns' inertia (inertial_turn): from still to its fastest turn in
// this long, and as long to stop
#define TURN_RAMP_SECONDS 0.2f
// Where a walk steers for (steer_point): this far ahead along the path at
// a standstill, more the faster (up to the most), found again this often
#define STEER_AHEAD_METERS 1.5f
#define STEER_AHEAD_PER_SPEED 0.8f    // meters more per meter a second
#define STEER_AHEAD_MOST_METERS 4.5f
#define STEER_SECONDS 0.2f
#define STEER_DIRECT_SHARE 0.6f       // the point ahead at least this much of that far off straight (a right corner's: 0.7), or it is the waypoint
#define STRAIGHT_WAYPOINT_METERS 0.25f
#define MESH_WAYPOINT_METERS 0.12f     // a path's corner is walked onto this close (the rectangles' slack), where it keeps to them and may not cut it
#define BODY_WAY_METERS 5.0f         // its body's straight way looked at this far (body_way_clear); the rest as it gets there
#define ARC_SECONDS 0.1f             // its turn's arc looked at this often (actor_t.arc_clear)
#define ARC_FREE_RADIANS 0.15f       // its way this little off its nose: no arc to speak of
#define ARC_RADIUS_LEAST_METERS 0.4f // an arc tighter than this is none: it turns on the spot (round a point so near it went for ever)
#define CORNER_SLACK_METERS 0.3f     // round a path's corner this far off it at the most: its pace there by that
#define SMALL_SLIDE_OFF_SHARE 0.1f    // of its step off a small thing, as it goes round it along its side
#define CORNER_BACK_LEAST_METERS 0.005f // a corner of its way cut short and its steps on refused: to the corner, if it is
#define CORNER_BACK_MOST_METERS 1.0f   // this far at least and at most
#define EDGE_SLIDE_SHARE 0.5f         // of its step, at the least, along a rectangle's edge its step is refused at
// What a way is worth looking for (ACTOR_EFFORT_*): the surfaces a search
// looks at, a base and so many more a meter to the goal as the crow flies
static const float EFFORT_SURFACES[3][2] = { { 0.0f, 0.0f }, { 150.0f, 10.0f }, { 300.0f, 30.0f } };
#define LONG_SEARCH_SURFACES 1000    // a search with all its effort that looks at this many: told in the log
#define SEARCH_AFTER_SECONDS 0.2f    // steps refused this long: its way searched again from where it stands
#define SEARCH_AGAIN_SECONDS 1.0f    // and not again sooner
// Its jump (jump_move): the phases; faced this near before it goes; no
// longer turning to it than this; without clips, gathered and landed this
// long; its arc's top this far over the higher of its ends; with a clip,
// its feet let go of the ground this soon as it gathers (the front ones
// leave it first)
#define JUMP_NONE 0
#define JUMP_TURN 1
#define JUMP_OFF 2
#define JUMP_AIR 3
#define JUMP_LAND 4
#define JUMP_FACE_RADIANS 0.12f
#define JUMP_TURN_MOST_SECONDS 4.0f
#define JUMP_OFF_SECONDS 0.25f
#define JUMP_LAND_SECONDS 0.2f
#define JUMP_OVER_METERS 0.25f
#define JUMP_GRAVITY 9.81f
#define JUMP_FEET_OFF_SECONDS 0.1f
// Its leap on the run: its middle's arc this far over what standing there
// has it at, and over what it leaps, its legs folded, but for so much of
// that; at this share of its run's speed at least; the way it goes and the
// leap's this near one line; what stands this far over the ground is in
// its way, looked for this far apart; so much of its way free over what it
// leaps (its back, its ears)
#define LEAP_OVER_METERS 0.10f
#define LEAP_FOLD_METERS 0.03f
#define LEAP_SPEED_SHARE 0.75f
#define LEAP_LINE_RADIANS 0.25f
#define LEAP_ASIDE_METERS 0.35f
#define LEAP_LOW_METERS 0.13f
#define LEAP_LOOK_METERS 0.15f
#define LEAP_LEGS_MOST 5               // so many legs of its way made one at the most
#define LEAP_SLACK_METERS 0.15f
#define HOP_WIDEST_METERS 0.9f         // jumped from standing: no wider than this
#define HOP_BEYOND_METERS 0.38f        // and down so far beyond it (its hind feet clear of it)
#define BLOCKED_SECONDS 1.0f           // its step refused: its whole body looked at for so long
#define LOW_SECONDS 0.6f               // a low thing in its way kept in mind this long
#define LEAP_ASKED_METERS 0.35f        // actors_leap: as high as over a log so thick
#define LEAP_WIDEST_METERS 1.7f        // seen by a ray: no wider than this
#define FASTEST_METERS_PER_SECOND 12.0f // no one on the ground goes faster
#define REACH_EDGE_METERS 2.0f         // a heading's reach ends this far from the map's edge
#define RUNNER_SIDE_SHARE 0.5f         // so much of its half width is stopped by things: it brushes past the rest
#define RUNNER_HOLD_SECONDS 0.1f       // one with a run of its own, its step blocked, tries again this soon
#define TURN_PULL 12.0f                // one with a run of its own turns no quicker than this pull outward (m/s2): no 160 degrees a second at full run
#define LOOK_SECONDS 0.5f             // how often it looks at the path ahead
#define STUCK_SECONDS 3.0f            // this long without getting half a meter: search again
#define STUCK_METERS 0.5f
#define STUCK_TURN_RADIANS 1.0f       // its way this far round: turning about, not stuck (its time counts a quarter)
#define MAXIMUM_REPLANS 3             // searches in a row that got nowhere: give up

static navigation_agent_t agent_of(const actor_type_t *type)
{
	navigation_agent_t agent;

	agent.height_meters = type->height_meters;
	agent.step_meters = type->step_meters;
	agent.maximum_slope = SDL_tanf(degrees_to_radians(type->maximum_slope_degrees));
	agent.wade_depth_meters = type->wade_depth_meters;
	agent.swim_depth_meters = type->swim_depth_meters;
	agent.can_swim = type->can_swim;
	agent.swim_meters_per_second = type->swim_meters_per_second;
	agent.radius_meters = 0.5f * type->width_meters;
	// (a shut door stops one that does not open doors: navigation.h)
	agent.groups = (uint8_t)((type->path_groups & ~NAVIGATION_GROUP_SHUT_DOOR) | (type->opens_doors ? 0u : NAVIGATION_GROUP_SHUT_DOOR));
	agent.opens_doors = type->opens_doors;
	agent.line_center_only = false;
	agent.jump_up_meters = type->jump_up_meters;
	agent.jump_down_meters = type->jump_down_meters;
	return agent;
}

navigation_agent_t actors_agent(const actors_t *actors, int type)
{
	return agent_of(&actors->types[type]);
}

static void push_event(actors_t *actors, actor_event_type_t type, const actor_t *actor)
{
	actor_event_t *event;

	if (actors->event_count == ACTOR_EVENT_QUEUE_SIZE)
	{
		// Nobody reads them: the oldest goes
		actors->event_first = (actors->event_first + 1) % ACTOR_EVENT_QUEUE_SIZE;
		actors->event_count--;
	}
	event = &actors->events[(actors->event_first + actors->event_count) % ACTOR_EVENT_QUEUE_SIZE];
	actors->event_count++;
	event->type = type;
	event->id = actor->id;
	event->game_id = actor->game_id;
	event->x = actor->x;
	event->z = actor->z;
}

bool actors_poll_event(actors_t *actors, actor_event_t *event_out)
{
	if (actors->event_count == 0)
	{
		return false;
	}
	*event_out = actors->events[actors->event_first];
	actors->event_first = (actors->event_first + 1) % ACTOR_EVENT_QUEUE_SIZE;
	actors->event_count--;
	return true;
}

uint32_t actors_nearest(const actors_t *actors, float x, float z, float radius)
{
	uint32_t nearest = 0;
	float nearest_squared = radius * radius;

	for (int i = 0; i < actors->count; i++)
	{
		float dx = actors->actors[i].x - x;
		float dz = actors->actors[i].z - z;
		float squared = dx * dx + dz * dz;

		if (squared <= nearest_squared)
		{
			nearest = actors->actors[i].id;
			nearest_squared = squared;
		}
	}
	return nearest;
}

static void stop_moving(actor_t *actor)
{
	actor->wandering = false;
	actor->moving = false;
	actor->path_count = 0;
	actor->path_index = 0;
	actor->steer_seconds = 0.0f;
}

// The log, for one actor: what it finds at a point
static void log_point(const actors_t *actors, const actor_t *actor, navigation_t *navigation, const terrain_t *terrain,
	const water_t *water, const char *what, float x, float z, float near_height)
{
	navigation_agent_t agent = agent_of(&actors->types[actor->type]);
	char text[512];
	bool standable;

	if (!path_logged(actors, actor) || actors->objects == NULL)
	{
		return;
	}
	standable = navigation_describe(navigation, terrain, water, actors->objects, &agent, x, z, near_height, text, sizeof(text));
	SDL_Log("  %s (%.1f, %.1f): %s%s", what, (double)x, (double)z, text, standable ? "" : " -- CANNOT STAND THERE");
}

// Searches a path from where the actor is to its goal (why: for the log;
// quiet: a failure is not logged). False if not even a step can be made
// (the actor stops; what then is the caller's)
static bool plan_path_logged(const actors_t *actors, actor_t *actor, const actor_type_t *type, navigation_t *navigation,
	const terrain_t *terrain, const water_t *water, const char *why, bool quiet);

static bool plan_path(const actors_t *actors, actor_t *actor, const actor_type_t *type, navigation_t *navigation, const terrain_t *terrain,
	const water_t *water, const char *why)
{
	return plan_path_logged(actors, actor, type, navigation, terrain, water, why, false);
}

static float water_depth_at(const water_t *water, float x, float z)
{
	float depth = 0.0f;
	float velocity_x;
	float velocity_z;

	if (water == NULL || !water_sample(water, x, z, &depth, &velocity_x, &velocity_z))
	{
		return 0.0f;
	}
	return depth;
}

static void push_event(actors_t *actors, actor_event_type_t type, const actor_t *actor);

// A search found no way: in water it waits and tries again every second
// (the flood may calm down), on dry ground it gives up
static void path_failed(actors_t *actors, actor_t *actor, const water_t *water)
{
	stop_moving(actor);
	if (water_depth_at(water, actor->x, actor->z) > 0.05f)
	{
		if (!actor->waiting && path_logged(actors, actor))
		{
			SDL_Log("Actor %u (%s): no way out of the water now; tries again every second", actor->id,
				actors->types[actor->type].name);
		}
		actor->waiting = true;
		actor->wait_seconds = 1.0f;
		return;
	}
	actor->waiting = false;
	push_event(actors, ACTOR_EVENT_NO_PATH, actor);
}

static float wrap_angle(float radians);

// How a leap on the run goes at a speed, from a height onto another, over
// something whose top is so high (all absolute; below them: nothing): the
// ground its clip covers before it is off, and the ground it flies over
static void leap_reach(const actors_t *actors, const actor_t *actor, float speed, float from_height, float to_height, float over, float *off_out,
	float *flight_out)
{
	const actor_type_t *type = &actors->types[actor->type];
	float higher = SDL_max(from_height, to_height);
	float top = higher + LEAP_OVER_METERS + SDL_max(over - higher - LEAP_FOLD_METERS, 0.0f);

	*off_out = type->run_meters_per_second * action_length(model_of(actors, actor), type->leap_actions[0]);
	*flight_out = speed * (SDL_sqrtf(2.0f * (top - from_height) / JUMP_GRAVITY) + SDL_sqrtf(2.0f * (top - to_height) / JUMP_GRAVITY));
}

// The top of what stands between two points of the ground (absolute), its
// body's width of it (roughly: along its middle only, a few rays); false:
// too high for it, or something hangs over it
static bool leap_top(const actors_t *actors, const actor_type_t *type, const navigation_t *navigation, const terrain_t *terrain, const float from[2],
	const float to[2], float ground, bool blocked, bool roughly, float *top_out)
{
	float dx = to[0] - from[0];
	float dz = to[1] - from[1];
	float length = SDL_max(SDL_sqrtf(dx * dx + dz * dz), 0.01f);
	// (a little more than its half width: not through a big rock's flank)
	float side_x = dz / length * (0.5f * type->width_meters + 0.05f);
	float side_z = -dx / length * (0.5f * type->width_meters + 0.05f);
	int steps = SDL_max((int)(length / (roughly ? 0.2f : 0.08f)), 1);
	float highest = ground + type->leap_over_meters;
	float seen = -1e9f;

	// (its way over it free: at its legs, folded, and at its back.
	// First: a wall is no leap, and that is two rays)
	for (int k = 0; k < 2 && actors->physics != NULL; k++)
	{
		float height = highest + (k == 0 ? 0.05f : type->height_meters);
		float here[3] = { from[0], height, from[1] };
		float there[3] = { to[0], height, to[1] };
		physics_cast_t hit;

		if (physics_cast_segment(actors->physics, here, there, &hit) && hit.body >= 0)
		{
			return false;
		}
	}
	for (int k = 0; k <= steps; k++)
	{
		float share = (float)k / (float)steps;
		float x = from[0] + dx * share;
		float z = from[1] + dz * share;

		*top_out = k == 0 ? terrain_sample_height_meters(terrain, x, z) : SDL_max(*top_out, terrain_sample_height_meters(terrain, x, z));
		for (int side = roughly ? 0 : -1; side <= (roughly ? 0 : 1) && actors->physics != NULL; side++)
		{
			float above[3] = { x + side_x * (float)side, highest + 0.05f, z + side_z * (float)side };
			float below[3] = { above[0], ground - 0.3f, above[2] };
			physics_cast_t hit;

			if (physics_cast_segment(actors->physics, above, below, &hit) && hit.body >= 0)
			{
				seen = SDL_max(seen, hit.point[1]);
			}
		}
	}
	// (something there that no body tells of: as high as the navigation has
	// it, at its worst)
	if (blocked && seen < ground + 0.05f)
	{
		for (int k = 0; k <= steps; k++)
		{
			float share = (float)k / (float)steps;

			seen = SDL_max(seen, navigation_obstacle_height(navigation, terrain, from[0] + dx * share, from[1] + dz * share));
		}
	}
	*top_out = SDL_max(*top_out, seen);
	return *top_out <= highest;
}

// Something low and narrow across the line between two points of its way,
// with room before it to come at a run and after it to land: where it is
// walked to and from (takeoff, landing), and its top
static bool leap_across(const actors_t *actors, const actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	const navigation_agent_t *agent, const float from[2], const float to[2], float from_height, float takeoff[2], float landing[2],
	float *landing_height_out, float *top_out)
{
	const actor_type_t *type = &actors->types[actor->type];
	float dx = to[0] - from[0];
	float dz = to[1] - from[1];
	float length = SDL_sqrtf(dx * dx + dz * dz);
	int steps = (int)(length / LEAP_LOOK_METERS);
	float height = from_height;
	float first = -1.0f;
	float last = -1.0f;
	bool blocked = false;
	float off;
	float flight;
	float middle;
	float before;
	float after;

	leap_reach(actors, actor, type->run_meters_per_second, 0.0f, 0.0f, type->leap_over_meters, &off, &flight);
	if (length < 2.0f * off + type->run_cycle_meters || steps < 4)
	{
		return false;
	}
	dx /= length;
	dz /= length;
	for (int k = 1; k <= steps; k++)
	{
		float along = (float)k * LEAP_LOOK_METERS;
		float x = from[0] + dx * along;
		float z = from[1] + dz * along;
		float ground = terrain_sample_height_meters(terrain, x, z);
		bool free = navigation_passable(navigation, terrain, water, agent, x, z, height)
			&& !navigation_small_blocks_step(navigation, agent, x - dx * LEAP_LOOK_METERS, z - dz * LEAP_LOOK_METERS, x, z, NULL, NULL);
		float surface = free ? navigation_surface_height(navigation, terrain, agent, x, z, height) : ground;

		// (what it could step onto, too: over it, not up and down it. On
		// top of something from the start, a bridge: that is its ground)
		if (!free || (surface > ground + LEAP_LOW_METERS && surface > height + LEAP_LOW_METERS))
		{
			first = first < 0.0f ? along - LEAP_LOOK_METERS : first;
			last = along;
			blocked |= !free;
			if (last - first > flight)
			{
				return false;
			}
			continue;
		}
		if (first >= 0.0f && last < along - LEAP_LOOK_METERS * 1.5f)
		{
			break;
		}
		height = first < 0.0f ? surface : height;
	}
	if (first < 0.0f)
	{
		return false;
	}
	// (a little off it on either side, and the leap's own reach round its
	// middle inside the leg)
	before = first - 0.1f;
	after = last + LEAP_LOOK_METERS + 0.1f;
	middle = 0.5f * (before + after);
	takeoff[0] = from[0] + dx * before;
	takeoff[1] = from[1] + dz * before;
	landing[0] = from[0] + dx * after;
	landing[1] = from[1] + dz * after;
	*landing_height_out = navigation_surface_height(navigation, terrain, agent, landing[0], landing[1], height);
	if (SDL_fabsf(*landing_height_out - height) > type->leap_over_meters
		|| !leap_top(actors, type, navigation, terrain, takeoff, landing, SDL_min(height, *landing_height_out), blocked, false, top_out))
	{
		return false;
	}
	leap_reach(actors, actor, type->run_meters_per_second, height, *landing_height_out, *top_out, &off, &flight);
	return flight - (after - before) >= type->run_cycle_meters - 2.0f * LEAP_SLACK_METERS
		&& middle >= off + 0.5f * (flight + type->run_cycle_meters)
		&& length - middle >= 0.5f * (flight + type->run_cycle_meters) + off
		&& navigation_line_passable(navigation, terrain, water, agent, from[0], from[1], from_height, takeoff[0], takeoff[1], NULL, NULL, NULL)
		&& navigation_line_passable(navigation, terrain, water, agent, landing[0], landing[1], *landing_height_out, to[0], to[1], NULL, NULL, NULL);
}

// Running, its way over what it can leap: where its path goes round
// something low and narrow, straight over it (between two of its corners,
// the furthest apart first). Each such leap one of its way's jumps, so it
// is jumped from standing if the run does not get it there right
static void plan_leaps(const actors_t *actors, actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	const navigation_agent_t *agent)
{
	const actor_type_t *type = &actors->types[actor->type];
	float from[2] = { actor->x, actor->z };
	float height = actor->y;

	for (int first = 0; first < actor->path_count; first++)
	{
		int legs = 1;

		while (legs < LEAP_LEGS_MOST && first + legs < actor->path_count && actor->path_jump[first + legs] == 0)
		{
			legs++;
		}
		for (; legs >= 1 && actor->path_jump[first] == 0; legs--)
		{
			int to = first + legs - 1;
			int more = 2 - (legs - 1);
			float takeoff[2];
			float landing[2];
			float landing_height;
			float top;

			if (actor->path_count + more > NAVIGATION_MAX_WAYPOINTS || !leap_across(actors, actor, navigation, terrain, water, agent, from, actor->path[to],
				height, takeoff, landing, &landing_height, &top))
			{
				continue;
			}
			// (the corners between out, the leap's two ends in)
			SDL_memmove(&actor->path[first + 2], &actor->path[to], (size_t)(actor->path_count - to) * sizeof(actor->path[0]));
			SDL_memmove(&actor->path_jump[first + 2], &actor->path_jump[to], (size_t)(actor->path_count - to) * sizeof(actor->path_jump[0]));
			SDL_memmove(&actor->path_jump_height[first + 2], &actor->path_jump_height[to], (size_t)(actor->path_count - to) * sizeof(actor->path_jump_height[0]));
			actor->path_count += more;
			actor->path[first][0] = takeoff[0];
			actor->path[first][1] = takeoff[1];
			actor->path_jump[first] = 0;
			actor->path[first + 1][0] = landing[0];
			actor->path[first + 1][1] = landing[1];
			actor->path_jump[first + 1] = 1;
			actor->path_jump_height[first + 1] = landing_height;
			actor->path_jump_over[first + 1] = top;
			actor->path_leap[first + 1] = 1;
			if (path_logged(actors, actor))
			{
				SDL_Log("Actor %u (%s): leaps from (%.2f, %.2f) to (%.2f, %.2f), over %.2f m", actor->id, type->name, (double)takeoff[0], (double)takeoff[1],
					(double)landing[0], (double)landing[1], (double)(top - height));
			}
			first++;
			break;
		}
		from[0] = actor->path[first][0];
		from[1] = actor->path[first][1];
		height = actor->path_jump[first] != 0 ? actor->path_jump_height[first]
			: navigation_surface_height(navigation, terrain, agent, from[0], from[1], height);
	}
	// The way's own jumps (a terrace's edge) leapt too, with the room for it
	// before and after
	for (int k = 1; k + 1 < actor->path_count; k++)
	{
		const float *takeoff = actor->path[k - 1];
		const float *landing = actor->path[k];
		const float *start = k >= 2 ? actor->path[k - 2] : from;
		float dx = landing[0] - takeoff[0];
		float dz = landing[1] - takeoff[1];
		float gap = SDL_sqrtf(dx * dx + dz * dz);
		float off;
		float flight;
		float room;
		float far_x;
		float far_z;
		float level = terrain_sample_height_meters(terrain, takeoff[0], takeoff[1]);

		if (actor->path_jump[k] == 0 || actor->path_leap[k] != 0 || actor->path_jump[k - 1] != 0 || gap < 0.01f
			|| SDL_fabsf(actor->path_jump_height[k] - level) > type->leap_over_meters)
		{
			continue;
		}
		if (k == 1)
		{
			from[0] = actor->x;
			from[1] = actor->z;
		}
		leap_reach(actors, actor, type->run_meters_per_second, level, actor->path_jump_height[k], -1e9f, &off, &flight);
		room = 0.5f * (flight + type->run_cycle_meters) + off - 0.5f * gap;
		far_x = landing[0] + dx / gap * room;
		far_z = landing[1] + dz / gap * room;
		actor->path_leap[k] = flight - gap >= type->run_cycle_meters - 2.0f * LEAP_SLACK_METERS
			&& SDL_fabsf(wrap_angle(SDL_atan2f(dx, dz) - SDL_atan2f(takeoff[0] - start[0], takeoff[1] - start[1]))) < LEAP_LINE_RADIANS
			&& (takeoff[0] - start[0]) * (takeoff[0] - start[0]) + (takeoff[1] - start[1]) * (takeoff[1] - start[1]) >= room * room
			&& navigation_line_passable(navigation, terrain, water, agent, landing[0], landing[1], actor->path_jump_height[k], far_x, far_z, NULL, NULL, NULL)
			? 1 : 0;
	}
}

static bool plan_path_logged(const actors_t *actors, actor_t *actor, const actor_type_t *type, navigation_t *navigation,
	const terrain_t *terrain, const water_t *water, const char *why, bool quiet)
{
	navigation_agent_t agent = agent_of(type);
	uint64_t start;
	navigation_result_t result;

	// (what its way is worth: a stroll is given up if it takes much
	// finding)
	if (actor->effort != ACTOR_EFFORT_ALL)
	{
		float goal_dx = actor->goal_x - actor->x;
		float goal_dz = actor->goal_z - actor->z;

		agent.search_most = (int32_t)(EFFORT_SURFACES[actor->effort][0] + EFFORT_SURFACES[actor->effort][1]
			* SDL_sqrtf(goal_dx * goal_dx + goal_dz * goal_dz));
	}
	start = SDL_GetPerformanceCounter();
	result = navigation_find_path(navigation, terrain, water, &agent, actor->x, actor->z, actor->y, actor->goal_x, actor->goal_z,
		actor->path, &actor->path_count, &actor->path_complete);
	// (one after someone, and its way took much finding: told, in the log)
	if (actor->effort == ACTOR_EFFORT_ALL && navigation->last_expansions >= LONG_SEARCH_SURFACES)
	{
		float goal_dx = actor->goal_x - actor->x;
		float goal_dz = actor->goal_z - actor->z;

		SDL_Log("Actor %u (%s): a long search, %d surfaces in %.1f ms, its goal %.0f m away at (%.1f, %.1f) from (%.1f, %.1f): %s, %d waypoints", actor->id,
			type->name, (int)navigation->last_expansions, (double)(SDL_GetPerformanceCounter() - start) * 1000.0
			/ (double)SDL_GetPerformanceFrequency(), (double)SDL_sqrtf(goal_dx * goal_dx + goal_dz * goal_dz), (double)actor->goal_x,
			(double)actor->goal_z, (double)actor->x, (double)actor->z, result == NAVIGATION_PATH_FOUND ? "found"
			: result == NAVIGATION_PATH_PARTIAL ? "a part of it" : "none", actor->path_count);
	}

	// (the waypoints it gets to by a jump)
	for (int k = 0; k < NAVIGATION_MAX_WAYPOINTS; k++)
	{
		actor->path_jump[k] = k < actor->path_count && navigation_path_jump(navigation, k, &actor->path_jump_height[k]) ? 1 : 0;
		actor->path_leap[k] = 0;
		actor->path_jump_over[k] = -1e9f;
	}
	if (actor->pace == ACTOR_PACE_RUN && can_leap(type) && result != NAVIGATION_PATH_NONE)
	{
		plan_leaps(actors, actor, navigation, terrain, water, &agent);
	}
	// (about to jump: not now, the new path says whether; in the air: it
	// lands first, and searches again from there)
	if (actor->jump_phase == JUMP_TURN || (actor->jump_phase == JUMP_OFF && !actor->leaping))
	{
		actor->jump_phase = JUMP_NONE;
	}
	else if (actor->jump_phase != JUMP_NONE)
	{
		actor->jump_replan = true;
	}

	{
		float dx = actor->goal_x - actor->x;
		float dz = actor->goal_z - actor->z;

		frame_profile_path(SDL_GetPerformanceCounter() - start, actor->id, type->name, navigation->last_expansions,
			result == NAVIGATION_PATH_FOUND ? "found" : result == NAVIGATION_PATH_PARTIAL ? "partial" : "none", SDL_sqrtf(dx * dx + dz * dz));
	}

	if (path_logged(actors, actor) && !(quiet && result == NAVIGATION_PATH_NONE))
	{
		SDL_Log("Actor %u (%s), %s: from (%.1f, %.1f, height %.2f) to (%.1f, %.1f): %s, %d waypoints%s, %d surfaces searched in %.2f ms",
			actor->id, type->name, why, (double)actor->x, (double)actor->z, (double)actor->y, (double)actor->goal_x, (double)actor->goal_z,
			result == NAVIGATION_PATH_FOUND ? "found" : result == NAVIGATION_PATH_PARTIAL ? "PARTIAL (as near as it gets)" : "NONE",
			actor->path_count, actor->path_complete ? "" : " (more after the last)", navigation->last_expansions,
			(double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency());
		for (int k = 0; k < actor->path_count; k++)
		{
			SDL_Log("  waypoint %d: (%.2f, %.2f)%s", k, (double)actor->path[k][0], (double)actor->path[k][1], actor->path_jump[k] != 0 ? ", by a jump" : "");
		}
		if (result != NAVIGATION_PATH_FOUND)
		{
			log_point(actors, actor, navigation, terrain, water, "start", actor->x, actor->z, actor->y);
			log_point(actors, actor, navigation, terrain, water, "goal", actor->goal_x, actor->goal_z,
				navigation_surface_height(navigation, terrain, NULL, actor->goal_x, actor->goal_z, actor->y));
			if (actor->path_count > 0)
			{
				float dx = actor->goal_x - actor->path[actor->path_count - 1][0];
				float dz = actor->goal_z - actor->path[actor->path_count - 1][1];

				SDL_Log("  the nearest it gets is %.1f m from the goal", (double)SDL_sqrtf(dx * dx + dz * dz));
			}
		}
	}

	actor->path_index = 0;
	actor->steer_seconds = 0.0f;
	actor->path_generation = navigation->generation;
	actor->look_seconds = LOOK_SECONDS;
	actor->path_partial = result == NAVIGATION_PATH_PARTIAL;
	if (result == NAVIGATION_PATH_NONE || actor->path_count == 0)
	{
		stop_moving(actor);
		return false;
	}
	actor->moving = true;
	return true;
}

bool actors_move_to(actors_t *actors, navigation_t *navigation, const terrain_t *terrain, const water_t *water, uint32_t id,
	float x, float z)
{
	int index = actors_find(actors, id);
	actor_t *actor;

	if (index < 0)
	{
		return false;
	}
	actor = &actors->actors[index];
	actor->straight = false;
	actor->wandering = false;
	actor->goal_x = x;
	actor->goal_z = z;
	actor->replans = 0;
	actor->stuck_seconds = 0.0f;
	actor->progress_x = actor->x;
	actor->progress_z = actor->z;
	actor->waiting = false;
	if (is_dying(actors, actor))
	{
		return false;
	}
	if (actors->types[actor->type].flies)
	{
		if (!plan_flight(actors, actor, navigation, terrain, "sent"))
		{
			push_event(actors, ACTOR_EVENT_NO_PATH, actor);
			return false;
		}
		return true;
	}
	if (!plan_path(actors, actor, &actors->types[actor->type], navigation, terrain, water, "sent"))
	{
		path_failed(actors, actor, water);
		return actor->waiting;
	}
	return true;
}

bool actors_walk_straight(actors_t *actors, uint32_t id, const float (*points)[2], int count)
{
	int index = actors_find(actors, id);
	actor_t *actor;

	if (index < 0 || count <= 0)
	{
		return false;
	}
	actor = &actors->actors[index];
	if (is_dying(actors, actor) || actors->types[actor->type].flies)
	{
		return false;
	}
	count = SDL_min(count, NAVIGATION_MAX_WAYPOINTS);
	for (int k = 0; k < count; k++)
	{
		actor->path[k][0] = points[k][0];
		actor->path[k][1] = points[k][1];
	}
	SDL_memset(actor->path_jump, 0, sizeof(actor->path_jump));
	actor->path_count = count;
	actor->path_index = 0;
	actor->steer_seconds = 0.0f;
	actor->path_complete = true;
	actor->path_partial = false;
	actor->straight = true;
	actor->arrive_meters = 0.0f;
	actor->arrive_face = false;
	actor->sidestep = false;
	actor->stride_scale = 1.0f;
	actor->start_held_seconds = 0.0f;
	actor->avoid_seconds = 0.0f;
	actor->crowd_seconds = 0.0f;
	actor->backing_meters = 0.0f;
	actor->goal_x = points[count - 1][0];
	actor->goal_z = points[count - 1][1];
	actor->replans = 0;
	actor->stuck_seconds = 0.0f;
	actor->progress_x = actor->x;
	actor->progress_z = actor->z;
	actor->waiting = false;
	actor->path_dirty = false;
	actor->wandering = false;
	actor->moving = true;
	return true;
}

bool actors_walk_straight_exact(actors_t *actors, uint32_t id, const float (*points)[2], int count, float face_yaw_radians)
{
	int index = actors_find(actors, id);
	actor_t *actor;

	if (index < 0 || count < 1)
	{
		return false;
	}
	actor = &actors->actors[index];
	// (a step or two away: no walk, turned on the spot onto it)
	if (count == 1 && SDL_sqrtf((points[0][0] - actor->x) * (points[0][0] - actor->x) + (points[0][1] - actor->z) * (points[0][1] - actor->z))
		< SIDESTEP_METERS)
	{
		stop_moving(actor);
		actor->facing = false;
		actor->sidestep = true;
		actor->sidestep_x = points[0][0];
		actor->sidestep_z = points[0][1];
		actor->arrive_face = true;
		actor->arrive_yaw = face_yaw_radians;
		return true;
	}
	if (!actors_walk_straight(actors, id, points, count))
	{
		return false;
	}
	actor->arrive_meters = EXACT_ARRIVE_METERS;
	actor->arrive_face = true;
	actor->arrive_yaw = face_yaw_radians;
	actor->sidestep = false;
	return true;
}

bool actors_wander(actors_t *actors, uint32_t id, float heading_radians, float share)
{
	int index = actors_find(actors, id);
	actor_t *actor;

	if (index < 0)
	{
		return false;
	}
	actor = &actors->actors[index];
	if (is_dying(actors, actor) || actors->types[actor->type].flies)
	{
		return false;
	}
	if (!actor->wandering)
	{
		stop_moving(actor);
		actor->sidestep = false;
		actor->facing = false;
		actor->waiting = false;
		actor->backing_meters = 0.0f;
		actor->straight_free_meters = 0.0f;
	}
	// (a straight walker: its body's checks, its standing turn limit)
	actor->straight = true;
	actor->wandering = true;
	actor->wander_heading = wrap_angle(heading_radians);
	actor->wander_share = SDL_clamp(share, -1.0f, 1.0f);
	return true;
}

void actors_mark_path_dirty(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		actors->actors[index].path_dirty = true;
	}
}

void actors_stop(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		actor_t *actor = &actors->actors[index];

		if (actors->types[actor->type].flies && actor->flight == ACTOR_FLIGHT_FLYING)
		{
			// A flyer cannot stop in the air: it circles where it is
			actor->goal_x = actor->x;
			actor->goal_z = actor->z;
			actor->path_partial = false;
			actor->moving = false;
			actor->flight = ACTOR_FLIGHT_CIRCLING;
			actor->circle_floor_height = actor->y;
			actor->circle_direction = 1.0f;
			return;
		}
		stop_moving(actor);
		actor->waiting = false;
	}
}

// Looks at the stretch of path it can see: if something changed there and
// the way is blocked now, searches again. False if it had to give up.
// A turn of turn radians wanted (wrapped), at most most_per_second: how
// much of it this frame, with inertia. The turning speed gains and loses
// at most its most in TURN_RAMP_SECONDS (no turn from still to full and
// back in a frame: that read as a robot), and is never more than it can
// lose again before it faces the way (no swinging past and back)
static float inertial_turn(actor_t *actor, float turn, float most_per_second, float seconds)
{
	float acceleration = most_per_second / TURN_RAMP_SECONDS;
	float can_stop = SDL_sqrtf(2.0f * acceleration * SDL_fabsf(turn));
	float wanted = (turn >= 0.0f ? 1.0f : -1.0f) * SDL_min(most_per_second, can_stop);
	float change = acceleration * seconds;
	float applied;

	actor->angular_speed = SDL_clamp(actor->angular_speed, -most_per_second, most_per_second);
	actor->angular_speed += SDL_clamp(wanted - actor->angular_speed, -change, change);
	applied = actor->angular_speed * seconds;
	// (the last bit: onto the way exactly, the turn over)
	if ((applied >= 0.0f) == (turn >= 0.0f) && SDL_fabsf(applied) >= SDL_fabsf(turn))
	{
		applied = turn;
		actor->angular_speed = 0.0f;
	}
	return applied;
}

// On a path, how fast it may turn at a speed (radians a second): standing,
// its pivot; from its walking pace up, its walk's curve; between the two,
// between (the slower it goes the tighter it turns, as one does)
static float path_turn_radians_per_second(const actor_type_t *type, float speed)
{
	float pivot = degrees_to_radians(type->pivot_degrees_per_second);
	float turning = degrees_to_radians(type->turn_degrees_per_second);
	float share = SDL_clamp(SDL_fabsf(speed) / type->walk_meters_per_second, 0.0f, 1.0f);

	turning = pivot + (turning - pivot) * share;
	return type->run_action >= 0 ? SDL_min(turning, TURN_PULL / SDL_max(SDL_fabsf(speed), 0.1f)) : turning;
}

// The fastest it goes round a circle of radius meters turning no faster
// than it may at that pace (path_turn_radians_per_second): from its
// walking pace up, its walk's curve; under it, the pace at which its
// turning (quicker the slower it goes) just makes the circle
static float arc_speed(const actor_type_t *type, float radius)
{
	float pivot = degrees_to_radians(type->pivot_degrees_per_second);
	float turning = degrees_to_radians(type->turn_degrees_per_second);
	float walk = type->walk_meters_per_second;

	if (turning * radius >= walk)
	{
		return type->run_action >= 0 ? SDL_min(turning * radius, SDL_sqrtf(TURN_PULL * radius)) : turning * radius;
	}
	return pivot * radius / (1.0f + (pivot - turning) * radius / walk);
}

// Whether an agent's middle can go the line between two points, over the
// rectangles of its width, by its rules
static bool body_line(const navigation_t *navigation, const terrain_t *terrain, const water_t *water, const navigation_agent_t *agent,
	float from_x, float from_z, float from_height, float to_x, float to_z)
{
	return navigation_line_passable(navigation, terrain, water, agent, from_x, from_z, from_height, to_x, to_z, NULL, NULL, NULL);
}

// Whether its body can go straight from where it is to a point: the
// line there over the rectangles (no wall, no drop, no deep water
// between), from its body's height and from where its middle stands (the
// first BODY_WAY_METERS of it). Every way it takes off its path's own
// lines is asked here first: the point ahead it steers for, a corner cut,
// a turn's arc
static bool body_way_clear(const actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	const navigation_agent_t *agent, float x, float z)
{
	float dx = x - actor->x;
	float dz = z - actor->z;
	float distance = SDL_sqrtf(dx * dx + dz * dz);
	float share = distance > BODY_WAY_METERS ? BODY_WAY_METERS / distance : 1.0f;

	return navigation_line_passable(navigation, terrain, water, agent, actor->x, actor->z, actor->y, x, z, NULL, NULL, NULL)
		&& body_line(navigation, terrain, water, agent, actor->x, actor->z, actor->center_ground, actor->x + dx * share,
			actor->z + dz * share);
}

// Where a walk on its path steers for (not a straight walker's: its
// waypoints are its mind's exact spots): a point a little ahead along the
// path (more the faster it goes), so it starts round a corner before it
// is at it, as one does; the waypoints it has cut past (one it is near and
// can walk straight past to the next) left behind. Only where its body
// can go straight to it (body_way_clear); else its waypoint.
// Found again every STEER_SECONDS and when its waypoint changes
static void steer_point(actors_t *actors, actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	float seconds, float *target_x, float *target_z)
{
	const actor_type_t *type = &actors->types[actor->type];
	navigation_agent_t agent = agent_of(type);
	float ahead = SDL_min(STEER_AHEAD_METERS + STEER_AHEAD_PER_SPEED * SDL_fabsf(actor->speed), STEER_AHEAD_MOST_METERS);

	actor->steer_seconds -= seconds;
	if (actor->steer_seconds > 0.0f && actor->steer_index == actor->path_index)
	{
		*target_x = actor->steer_x;
		*target_z = actor->steer_z;
		return;
	}
	actor->steer_seconds = STEER_SECONDS;
	// (waypoints cut past: near one, the next straight ahead walkable)
	for (int k = 0; k < 3 && actor->path_index < actor->path_count - 1; k++)
	{
		float dx = actor->path[actor->path_index][0] - actor->x;
		float dz = actor->path[actor->path_index][1] - actor->z;

		// (not past where it leaves the ground for a jump: that one it
		// stands on)
		if (dx * dx + dz * dz > ahead * ahead * 0.25f || actor->path_jump[actor->path_index + 1] != 0
			|| !body_way_clear(actor, navigation, terrain, water, &agent, actor->path[actor->path_index + 1][0],
				actor->path[actor->path_index + 1][1]))
		{
			break;
		}
		actor->path_index++;
	}
	actor->steer_index = actor->path_index;
	actor->steer_x = actor->path[actor->path_index][0];
	actor->steer_z = actor->path[actor->path_index][1];
	// Ahead along the path from where it is: past its waypoint as far as
	// is left
	{
		float from_x = actor->x;
		float from_z = actor->z;
		float left = ahead;
		float point_x = from_x;
		float point_z = from_z;

		for (int k = actor->path_index; k < actor->path_count && left > 0.0f; k++)
		{
			float dx = actor->path[k][0] - from_x;
			float dz = actor->path[k][1] - from_z;
			float length = SDL_sqrtf(dx * dx + dz * dz);
			float amount = length > left ? left / length : 1.0f;

			// (no further than where it leaves the ground for a jump)
			if (k > actor->path_index && actor->path_jump[k] != 0)
			{
				break;
			}
			point_x = from_x + dx * amount;
			point_z = from_z + dz * amount;
			left -= length;
			from_x = actor->path[k][0];
			from_z = actor->path[k][1];
		}
		// (only past its waypoint: short of it, the waypoint is on the way
		// anyway)
		// (and not round a corner so sharp that the point is as good as
		// under its own feet, its way doubling back by it: it turned
		// after that point round and round, the waypoint never reached)
		if (left < ahead - 1e-3f
			&& (point_x - actor->x) * (point_x - actor->x) + (point_z - actor->z) * (point_z - actor->z) >= STEER_DIRECT_SHARE * STEER_DIRECT_SHARE * ahead * ahead
			&& body_way_clear(actor, navigation, terrain, water, &agent, point_x, point_z))
		{
			float to_waypoint_x = actor->path[actor->path_index][0] - actor->x;
			float to_waypoint_z = actor->path[actor->path_index][1] - actor->z;

			if (to_waypoint_x * to_waypoint_x + to_waypoint_z * to_waypoint_z < ahead * ahead)
			{
				actor->steer_x = point_x;
				actor->steer_z = point_z;
			}
		}
	}
	*target_x = actor->steer_x;
	*target_z = actor->steer_z;
}

static bool look_ahead(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const water_t *water)
{
	const actor_type_t *type = &actors->types[actor->type];
	navigation_agent_t agent = agent_of(type);
	float points[NAVIGATION_MAX_WAYPOINTS + 1][2];
	int point_count = 1;
	float left = type->vision_meters;
	float minimum_x = actor->x;
	float minimum_z = actor->z;
	float maximum_x = actor->x;
	float maximum_z = actor->z;
	bool blocked = false;

	points[0][0] = actor->x;
	points[0][1] = actor->z;
	for (int k = actor->path_index; k < actor->path_count && left > 0.0f; k++)
	{
		float dx = actor->path[k][0] - points[point_count - 1][0];
		float dz = actor->path[k][1] - points[point_count - 1][1];
		float length = SDL_sqrtf(dx * dx + dz * dz);
		float amount = length > left ? left / length : 1.0f;

		points[point_count][0] = points[point_count - 1][0] + dx * amount;
		points[point_count][1] = points[point_count - 1][1] + dz * amount;
		minimum_x = SDL_min(minimum_x, points[point_count][0]);
		minimum_z = SDL_min(minimum_z, points[point_count][1]);
		maximum_x = SDL_max(maximum_x, points[point_count][0]);
		maximum_z = SDL_max(maximum_z, points[point_count][1]);
		point_count++;
		left -= length;
	}
	if (!navigation_changed_since(navigation, water, minimum_x, minimum_z, maximum_x, maximum_z, actor->path_generation))
	{
		return true;
	}
	actor->path_generation = navigation->generation;
	// From where it is, along the path: one line, so the surfaces carry on
	// from each to the next (on a bridge, it stays on the bridge)
	{
		float height = actor->y;
		float blocked_x = 0.0f;
		float blocked_z = 0.0f;
		float blocked_height = 0.0f;

		for (int k = 1; k < point_count && !blocked; k++)
		{
			blocked = !navigation_line_passable(navigation, terrain, water, &agent, points[k - 1][0], points[k - 1][1], height,
				points[k][0], points[k][1], &blocked_x, &blocked_z, &blocked_height);
			height = navigation_surface_height(navigation, terrain, &agent, points[k][0], points[k][1], height);
		}
		if (!blocked)
		{
			return true;
		}
		if (path_logged(actors, actor))
		{
			SDL_Log("Actor %u (%s): the path ahead is blocked", actor->id, type->name);
			log_point(actors, actor, navigation, terrain, water, "blocked at", blocked_x, blocked_z, blocked_height);
		}
	}
	return plan_path(actors, actor, type, navigation, terrain, water, "blocked ahead, searching again");
}

static float wrap_angle(float radians)
{
	while (radians > MATH3D_PI)
	{
		radians -= 2.0f * MATH3D_PI;
	}
	while (radians < -MATH3D_PI)
	{
		radians += 2.0f * MATH3D_PI;
	}
	return radians;
}

// Turning on the spot slower than this (radians a second) is standing
#define TURN_ON_SPOT_RADIANS 0.2f
#define TURN_START_RADIANS 0.5f       // its turn's steps start at this many a second (a few degrees' turn: none), go on down to the one above


// Whether an action is one of its walking ones: the walk, the idle, the
// turns on the spot (the others the game plays are left alone)
static bool walking_action(const actor_type_t *type, int action)
{
	return action == type->walk_action || action == type->idle_action || (action >= 0 && (action == type->trot_action || action == type->run_action)) || (action >= 0 && (action == type->turn_left_action
		|| action == type->turn_right_action || action == type->walk_left_action || action == type->walk_right_action));
}

// One of its walks: straight on, or round a curve
static bool walk_group_action(const actor_type_t *type, int action)
{
	return action >= 0 && (action == type->walk_action || action == type->walk_left_action || action == type->walk_right_action
		|| action == type->trot_action || action == type->run_action);
}

// Where in a gait's clip its step begins (its hind left foot comes down)
static float gait_begins(const actor_type_t *type, int action)
{
	return action == type->trot_action ? type->trot_phase : (action == type->run_action ? type->run_phase : 0.0f);
}

// The ground one loop of a gait's clip covers
static float gait_cycle_meters(const actors_t *actors, const actor_t *actor, int action)
{
	const actor_type_t *type = &actors->types[actor->type];

	if (action == type->trot_action || action == type->run_action)
	{
		return action == type->trot_action ? type->trot_cycle_meters : type->run_cycle_meters;
	}
	return (type->walk_cycle_meters > 0.0f ? type->walk_cycle_meters : type->walk_meters_per_second * action_length(model_of(actors, actor), type->walk_action))
		* actor->stride_scale;
}

// The gait for its speed (the walk, if it has no other): each kept a
// little past where the next begins
static int gait_for_speed(const actor_type_t *type, const actor_t *actor)
{
	float walk = type->walk_meters_per_second;
	float trot = type->trot_action >= 0 ? type->trot_meters_per_second : walk;
	float to_trot = (0.55f * walk + 0.45f * trot) * (actor->action == type->trot_action || actor->action == type->run_action ? 0.92f : 1.08f);
	float to_run = (0.55f * trot + 0.45f * type->run_meters_per_second) * (actor->action == type->run_action ? 0.92f : 1.08f);

	if (type->run_action >= 0 && actor->speed > to_run)
	{
		return type->run_action;
	}
	return type->trot_action >= 0 && actor->speed > to_trot ? type->trot_action : type->walk_action;
}

// Into one of its walks; from another of them at the same point of its
// step (they are made alike: the crossfade then only bends the curve, no
// legs crossed over)
static void start_walk(const actors_t *actors, actor_t *actor, int action)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float phase = -1.0f;

	if (action == actor->action)
	{
		return;
	}
	if (walk_group_action(type, actor->action) && walk_group_action(type, action))
	{
		float length = action_length(model, actor->action);

		phase = length > 0.0f ? SDL_fmodf(actor->action_seconds, length) / length : 0.0f;
		phase = phase < 0.0f ? phase + 1.0f : phase;
		phase += gait_begins(type, action) - gait_begins(type, actor->action);
		phase -= SDL_floorf(phase);
	}
	start_action(actors, actor, action);
	if (phase >= 0.0f)
	{
		actor->action_seconds = phase * action_length(model, action);
	}
}

// How fast it turns walking round its curve at this speed (radians a
// second): walk_turn_degrees a cycle of the walk
static float walk_turn_radians_per_second(const actors_t *actors, const actor_t *actor, float speed)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float cycle_meters = type->walk_cycle_meters;

	if (cycle_meters <= 0.0f)
	{
		cycle_meters = type->walk_meters_per_second * (type->walk_action >= 0 ? action_length(model, type->walk_action) : 1.0f);
	}
	return degrees_to_radians(type->walk_turn_degrees) * SDL_fabsf(speed) / SDL_max(cycle_meters, 0.05f);
}

// Walk (or swim) animation at the pace of its speed; turning on the spot,
// its turn (or the walk at its feet's pace round it); idle when it stands
static void choose_animation(actors_t *actors, actor_t *actor)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	// (walking already: on till it is all but still, no walk-idle-walk
	// flicker at the edge; round a curve the walk is bent: walk_curve)
	bool going = actor->speed > (walk_group_action(type, actor->action) ? 0.02f : 0.05f);
	float turning = SDL_fabsf(actor->turn_rate);
	float clip_seconds;
	float pace;

	if (type->walk_action < 0 || is_dying(actors, actor) || actor->gait >= 0 || actor->animation_held)
	{
		return;
	}
	// (a flinch plays out; then idle, and the walk again if it goes on)
	if (actor->action >= 0 && !walking_action(type, actor->action) && (model->actions[actor->action].flags & ACTOR_ACTION_LOOP) == 0)
	{
		return;
	}
	clip_seconds = action_length(model, type->walk_action);
	pace = type->walk_cycle_meters > 0.0f ? type->walk_cycle_meters / clip_seconds : type->walk_meters_per_second;
	if (actor->backing_meters > 0.0f && actor->speed < -0.02f)
	{
		// Stepping back: the walk backwards
		start_walk(actors, actor, type->walk_action);
		actor->action_rate = -SDL_clamp(-actor->speed / pace, 0.3f, 2.0f);
	}
	else if (going || actor->swimming)
	{
		start_walk(actors, actor, actor->swimming ? type->walk_action : gait_for_speed(type, actor));
		// Treading water when it is not going anywhere
		// (its stride stretched to end on a foot: the feet so much slower;
		// at least so fast, so a start does not glide, but not while it
		// slows to a stop: its last steps as slow as it goes, no stepping
		// in place)
		bool stopping = (!actor->moving && !actor->wandering) || (actor->moving && actor->path_index == actor->path_count - 1);
		float slowest = stopping ? 0.05f : 0.3f;

		actor->action_rate = going ? SDL_clamp(actor->speed / (pace * actor->stride_scale), slowest, 3.0f) : 0.5f;
		if (going && !actor->swimming && (type->trot_action >= 0 || type->run_action >= 0))
		{
			// Between two gaits its step is the mean of theirs, and both
			// clips go through it together: the feet of the one never
			// against those of the other
			bool between = actor->blend_left_seconds > 0.0f && walk_group_action(type, actor->previous_action) && type->blend_seconds > 0.0f;
			float cycle = gait_cycle_meters(actors, actor, actor->action);
			float cycles_per_second;

			if (between)
			{
				float before = gait_cycle_meters(actors, actor, actor->previous_action);

				cycle = before + (cycle - before) * smoothstep_float(0.0f, 1.0f, 1.0f - actor->blend_left_seconds / type->blend_seconds);
			}
			cycles_per_second = SDL_max(actor->speed, slowest * type->walk_meters_per_second) / cycle;
			actor->action_rate = cycles_per_second * action_length(model, actor->action);
			if (between)
			{
				actor->previous_rate = cycles_per_second * action_length(model, actor->previous_action);
			}
		}
	}
	else if (turning > (actor->action >= 0 && (actor->action == type->turn_left_action || actor->action == type->turn_right_action) ? TURN_ON_SPOT_RADIANS
			: TURN_START_RADIANS)
		&& (actor->action < 0 || walking_action(type, actor->action)))
	{
		int turn_action = actor->turn_rate > 0.0f ? type->turn_left_action : type->turn_right_action;

		if (turn_action >= 0)
		{
			// (its own turn, at the pace it turns: played as made at the
			// type's turning speed)
			start_action(actors, actor, turn_action);
			actor->action_rate = SDL_clamp(turning / degrees_to_radians(type->turn_degrees_per_second), 0.3f, 2.0f);
		}
		else
		{
			// The walk, its feet going round the body's middle: a four
			// legged one steps round on the spot
			start_action(actors, actor, type->walk_action);
			actor->action_rate = SDL_clamp(turning * body_radius(actors, actor) / pace, 0.3f, 1.5f);
		}
	}
	else if (actor->action >= 0 && actor->action != type->idle_action && walking_action(type, actor->action) && type->idle_action >= 0)
	{
		start_action(actors, actor, type->idle_action);
	}
}

// How far round itself another is kept off: its body's size, the larger
// of across and along (a hen is longer than wide), a little in (a circle
// round a longish body)
static float body_radius(const actors_t *actors, const actor_t *actor)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float along = (model->bounds_maximum.z - model->bounds_minimum.z) * type->scale;

	return 0.4f * SDL_max(type->width_meters, along);
}

#define NOSE_THERE_METERS 0.10f         // its nose this near something at the end of its walk: there
#define NOSE_THERE_RADIANS 0.9f
#define STRAIGHT_NEAR_END_METERS 0.8f   // stopped this near the end of a straight walk: got there

// Whether a body stands just ahead of a creature walking straight: a line
// from it, as far as its step and its body's reach, low (its feet) and at
// its middle; the ground does not count (a slope is walked up)
#define BACKWARDS_RADIANS 2.6f         // a step this far round from where it faces: backwards

static bool straight_blocked(const actors_t *actors, const actor_t *actor, float step_x, float step_z)
{
	const actor_type_t *type = &actors->types[actor->type];
	float length = SDL_sqrtf(step_x * step_x + step_z * step_z);
	// (out to its beak: its body's reach, the larger of across and along)
	float reach = length + body_radius(actors, actor) * 1.25f + 0.03f;
	// (people step up what is lower than a stride, a stair: looked for over it)
	float low = type->ground_align <= 0.0f ? type->step_meters + 0.03f : SDL_min(0.08f, 0.3f * type->height_meters);
	float heights[2] = { low, 0.6f * type->height_meters };

	if (actors->physics == NULL || length <= 0.0f)
	{
		return false;
	}
	// (a whole body: moved so far, turned that way first; back, as it is,
	// its rump first)
	if (type->whole_body)
	{
		float heading = SDL_atan2f(step_x, step_z);
		float turn = wrap_angle(heading - actor->yaw_radians);
		float further = (length + 0.03f) / length;
		bool back = SDL_fabsf(turn) > BACKWARDS_RADIANS;

		return !body_may_go(actors, actor, actor->x + step_x * further, actor->z + step_z * further, back ? actor->yaw_radians : heading,
			back ? BODY_BACK : (SDL_fabsf(turn) > 0.1f ? BODY_WHOLE : BODY_FRONT | BODY_HEAD));
	}
	for (int k = 0; k < 2; k++)
	{
		float from[3] = { actor->x, actor->y + heights[k], actor->z };
		float to[3] = { actor->x + step_x / length * reach, actor->y + heights[k], actor->z + step_z / length * reach };
		physics_cast_t hit;

		if (physics_cast_segment(actors->physics, from, to, &hit) && hit.body >= 0)
		{
			return true;
		}
	}
	return false;
}

#define BIG_BODY_HALF_METERS 0.9f     // a body longer than this each side of its middle swings wide turning

// Whether it is big enough that turning on the spot swings its body out
// past what its line ahead saw (a cow; not a sheep or a pig, which in a
// strunga or a sty would only be kept from turning)
static bool big_body(const actors_t *actors, const actor_t *actor)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);

	return SDL_max(-model->bounds_minimum.z, model->bounds_maximum.z) * type->scale > BIG_BODY_HALF_METERS;
}

// Whether its whole body fits standing at (x, z) turned to yaw: lines
// from its middle out to its four corners (its bounds a little in, as
// scaled), at its feet and at its middle, hit no body. A big one (a cow)
// turning on the spot swings its rump through what the line ahead never
// saw (a hay rack), and its legs then climb it
static bool body_fits(const actors_t *actors, const actor_t *actor, float x, float z, float yaw)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float heights[2] = { SDL_min(0.08f, 0.3f * type->height_meters), 0.6f * type->height_meters };
	float across[2] = { model->bounds_minimum.x * type->scale * 0.85f, model->bounds_maximum.x * type->scale * 0.85f };
	float along[2] = { model->bounds_minimum.z * type->scale * 0.9f, model->bounds_maximum.z * type->scale * 0.9f };
	float c = SDL_cosf(yaw);
	float s = SDL_sinf(yaw);

	if (actors->physics == NULL)
	{
		return true;
	}
	if (type->whole_body)
	{
		return !body_touches(actors, actor, x, z, yaw, BODY_WHOLE, BODY_BRUSH_SLACK);
	}
	for (int corner = 0; corner < 4; corner++)
	{
		float u = across[corner & 1];
		float v = along[corner >> 1];
		// (its own x to the world: right is (cos, -sin), ahead (sin, cos))
		float corner_x = x + u * c + v * s;
		float corner_z = z - u * s + v * c;

		for (int k = 0; k < 2; k++)
		{
			float from[3] = { x, actor->y + heights[k], z };
			float to[3] = { corner_x, actor->y + heights[k], corner_z };
			physics_cast_t hit;

			if (physics_cast_segment(actors->physics, from, to, &hit) && hit.body >= 0)
			{
				return false;
			}
		}
	}
	return true;
}

// Whether its body, turned so, would be in something it is not in now. A
// whole body (actor_type_t.whole_body) in something already, pushed there:
// not turned either, as long as it can step out of it, back or ahead
static bool turn_does_not_fit(const actors_t *actors, const actor_t *actor, float new_yaw)
{
	float s = SDL_sinf(actor->yaw_radians) * 0.1f;
	float c = SDL_cosf(actor->yaw_radians) * 0.1f;

	if (new_yaw == actor->yaw_radians || (actors->types[actor->type].whole_body && actors->physics != NULL
		? body_may_go(actors, actor, actor->x, actor->z, new_yaw, BODY_WHOLE) : body_fits(actors, actor, actor->x, actor->z, new_yaw)))
	{
		return false;
	}
	return body_fits(actors, actor, actor->x, actor->z, actor->yaw_radians)
		|| (actors->types[actor->type].whole_body && (!straight_blocked(actors, actor, -s, -c) || !straight_blocked(actors, actor, s, c)));
}

// Whether another one on the ground stands in the way of a creature
// walking straight: ahead of it within a little more than their bodies'
// reach, and not off to the side past them (it goes elsewhere rather than
// shove it: the shoved one sliding where it stands looks wrong)
static bool straight_actor_ahead(const actors_t *actors, const actor_t *actor, float step_x, float step_z)
{
	float length = SDL_sqrtf(step_x * step_x + step_z * step_z);
	float own = body_radius(actors, actor);
	float direction_x;
	float direction_z;
	actors_walk_t walk;
	int i;

	if (length <= 0.0f)
	{
		return false;
	}
	direction_x = step_x / length;
	direction_z = step_z / length;
	walk = walk_ahead(actors, actor, direction_x, direction_z, length + 0.1f, own + actors->widest_meters);
	while ((i = actors_walk_next(actors, &walk)) >= 0)
	{
		const actor_t *other = &actors->actors[i];
		float reach;
		float dx;
		float dz;
		float along;
		float aside;

		if (other == actor || actors->types[other->type].flies || is_dying(actors, other) || SDL_fabsf(other->y - actor->y) > 1.0f)
		{
			continue;
		}
		reach = own + body_radius(actors, other);
		dx = other->x - actor->x;
		dz = other->z - actor->z;
		along = dx * direction_x + dz * direction_z;
		aside = SDL_fabsf(dx * direction_z - dz * direction_x);
		if (along > 0.0f && along < reach + length + 0.1f && aside < reach * 0.9f)
		{
			return true;
		}
	}
	return false;
}

#define STEER_STEP_METERS 0.3f         // how far ahead a heading is tried (on top of its body's reach)
#define STEER_ANGLE_RADIANS 0.436f     // the headings tried: this apart (25 degrees), each side in turn
#define STEER_TRIES 5                  // so many each side (out to 125 degrees)
#define STEER_KEEP_SECONDS 1.5f        // the side it goes round on, kept this long
#define CROWD_WAIT_SECONDS 3.0f        // nothing free but others in the way: it waits this long
#define BACK_TURN_RADIANS 0.87f        // its way this far round (50 degrees) and its nose against something: back out first
#define BACK_NOSE_METERS 0.1f          // against something: a body this near past its reach ahead
#define BACK_CLEAR_METERS 0.35f        // clear: nothing this far past its reach ahead
#define BACK_CURVE_RADIANS 0.62f       // a whole body backing turns so much a meter (a curve of 1.6 m)
#define BACK_ROOM_RADIANS 1.0f         // ...till it has the room to turn so far on the spot
#define BACK_LEAST_METERS 0.25f
#define BACK_MOST_METERS 1.0f          // backing out, at most so far
#define BACK_SPEED_SHARE 0.35f         // backing out at this share of its walk

// Whether a heading is free for a straight walker (no body, no other just
// ahead along it); by_body_out: what was in the way, if anything
static bool heading_free(const actors_t *actors, const actor_t *actor, float heading, bool *by_body_out)
{
	float step_x = SDL_sinf(heading) * STEER_STEP_METERS;
	float step_z = SDL_cosf(heading) * STEER_STEP_METERS;

	if (straight_blocked(actors, actor, step_x, step_z))
	{
		*by_body_out = true;
		return false;
	}
	if (straight_actor_ahead(actors, actor, step_x, step_z))
	{
		return false;
	}
	return true;
}

// The heading a straight walker takes towards where it goes: that one if
// it is free, else the nearest free one round it, on the side it took
// last if it still goes round something (no swinging from side to side);
// false if none is free (all_bodies_out: only bodies were in the way, no
// others it could wait for)
static bool steer(const actors_t *actors, actor_t *actor, float wanted, float seconds, float *heading_out, bool *all_bodies_out)
{
	bool by_body = false;
	bool any_other = false;

	actor->avoid_seconds = SDL_max(actor->avoid_seconds - seconds, 0.0f);
	if (actor->avoid_side == 0)
	{
		actor->avoid_side = (actor->id & 1u) != 0 ? 1 : -1;
	}
	*heading_out = wanted;
	if (heading_free(actors, actor, wanted, &by_body))
	{
		return true;
	}
	any_other = any_other || !by_body;
	for (int k = 1; k <= STEER_TRIES; k++)
	{
		for (int pass = 0; pass < 2; pass++)
		{
			// (going round something: its side kept, the other only after)
			int side = pass == 0 ? actor->avoid_side : -actor->avoid_side;
			float heading = wanted + (float)side * (float)k * STEER_ANGLE_RADIANS;

			if (pass == 1 && actor->avoid_seconds > 0.0f)
			{
				continue;
			}
			by_body = false;
			if (heading_free(actors, actor, heading, &by_body))
			{
				actor->avoid_side = side;
				actor->avoid_seconds = STEER_KEEP_SECONDS;
				*heading_out = heading;
				return true;
			}
			any_other = any_other || !by_body;
		}
	}
	// (its side gave nothing: the other side, before it gives up)
	if (actor->avoid_seconds > 0.0f)
	{
		actor->avoid_seconds = 0.0f;
		actor->avoid_side = -actor->avoid_side;
	}
	*all_bodies_out = !any_other;
	return false;
}

// ---------------------------------------------------------------------------
// Wandering (actors_wander): free ahead, and the step itself

#define WANDER_PREDICT_SECONDS 0.5f    // another that goes: where it will be in this long counts too
#define WANDER_SIDE_SHARE 0.85f        // its sides' lines: this share of its half width out
#define WANDER_ON_GROUND_METERS 0.3f   // it stands on the ground itself: within this of the terrain
#define WANDER_GROUND_STEP_METERS 1.0f // the ground ahead looked at this far apart
#define WANDER_STEP_LOOK_SECONDS 0.1f  // its step's way is looked at this often
#define WANDER_RAYS_METERS 250.0f      // the physics' rays for the wanderers this near the eye; farther, the ground and the others only
#define WANDER_HOLD_SECONDS 0.5f       // its step blocked: it stands this long before it tries again

// Whether a point (another's middle, of radius) is across the stretch
// from (x, z) along (direction_x, direction_z), length long, half_width
// each side: ahead of it only (one behind or beside its middle is not in
// its way)
static bool across_stretch(float x, float z, float direction_x, float direction_z, float length, float half_width, float other_x, float other_z,
	float radius)
{
	float dx = other_x - x;
	float dz = other_z - z;
	float along = dx * direction_x + dz * direction_z;
	float aside = SDL_fabsf(dx * direction_z - dz * direction_x);

	return along > 0.0f && along < length + radius && aside < half_width + radius;
}

static bool heading_free_for(const actors_t *actors, const actor_t *actor, float heading_radians, float meters);

#define TURN_LOOK_RADIANS 0.4f         // its room to turn looked at so far apart

static bool turn_free(const actors_t *actors, const actor_t *actor, float turn_radians)
{
	int steps = SDL_max((int)SDL_ceilf(SDL_fabsf(turn_radians) / TURN_LOOK_RADIANS), 1);

	if (!actors->types[actor->type].whole_body || actors->physics == NULL)
	{
		return true;
	}
	for (int k = 1; k <= steps; k++)
	{
		if (body_touches(actors, actor, actor->x, actor->z, actor->yaw_radians + turn_radians * (float)k / (float)steps, BODY_WHOLE, BODY_FREE_SLACK))
		{
			return false;
		}
	}
	return true;
}

bool actors_turn_free(const actors_t *actors, uint32_t id, float turn_radians)
{
	int index = actors_find(actors, id);

	return index >= 0 && turn_free(actors, &actors->actors[index], turn_radians);
}

bool actors_heading_free(const actors_t *actors, uint32_t id, float heading_radians, float meters)
{
	int index = actors_find(actors, id);

	return index >= 0 && heading_free_for(actors, &actors->actors[index], heading_radians, meters);
}

static float pace_speed(const actor_type_t *type, uint8_t pace);

// How high over the ground its feet's rays go: over what it steps onto, for
// one with a run of its own (at a run every pebble stopped it)
static float low_ray_meters(const actor_type_t *type)
{
	if (brushes_past(type))
	{
		return SDL_min(type->step_meters, 0.35f * type->height_meters);
	}
	return type->ground_align <= 0.0f ? type->step_meters + 0.03f : SDL_min(0.08f, 0.3f * type->height_meters);
}

// A low thing across the way heading_radians says that it could leap: its
// near side's distance given (a ray's hit, the ray so far aside of its
// middle), the leap's middle ahead, half
// of what it goes over, the ground beyond and the thing's top out. Rays and
// the ground only, no way searched
static bool leap_seen(const actors_t *actors, const actor_t *actor, float heading_radians, float near_meters, float aside, bool roughly, float *middle_out,
	float *half_out, float *landing_height_out, float *top_out)
{
	const actor_type_t *type = &actors->types[actor->type];
	const terrain_t *terrain = actors->look_terrain;
	float direction_x = SDL_sinf(heading_radians);
	float direction_z = SDL_cosf(heading_radians);
	float beyond = near_meters + LEAP_WIDEST_METERS;
	float height = low_ray_meters(type);
	float ray_x = actor->x + direction_z * aside;
	float ray_z = actor->z - direction_x * aside;
	float from[3] = { ray_x + direction_x * beyond, 0.0f, ray_z + direction_z * beyond };
	float to[3] = { ray_x + direction_x * (near_meters - 0.1f), actor->y + height, ray_z + direction_z * (near_meters - 0.1f) };
	float takeoff[2];
	float landing[2];
	float start;
	float end;
	physics_cast_t hit;

	if (terrain == NULL || actors->physics == NULL)
	{
		return false;
	}
	// (its far side: looked at from beyond it)
	from[1] = terrain_sample_height_meters(terrain, from[0], from[2]) + height;
	if (!physics_cast_segment(actors->physics, from, to, &hit) || hit.body < 0)
	{
		return false;
	}
	start = near_meters - LEAP_ASIDE_METERS * 0.5f;
	end = beyond - (beyond - near_meters + 0.1f) * hit.fraction + LEAP_ASIDE_METERS * 0.5f;
	takeoff[0] = actor->x + direction_x * start;
	takeoff[1] = actor->z + direction_z * start;
	landing[0] = actor->x + direction_x * end;
	landing[1] = actor->z + direction_z * end;
	*middle_out = 0.5f * (start + end);
	*half_out = 0.5f * (end - start);
	*landing_height_out = terrain_sample_height_meters(terrain, landing[0], landing[1]);
	return SDL_fabsf(*landing_height_out - actor->y) <= type->leap_over_meters
		&& leap_top(actors, type, NULL, terrain, takeoff, landing, SDL_min(actor->y, *landing_height_out), false, roughly, top_out);
}

// How far the ground lets it go (a bank, deep water, the map's edge)
static float ground_reach(const actors_t *actors, const actor_t *actor, float direction_x, float direction_z, float meters)
{
	const terrain_t *terrain = actors->look_terrain;
	navigation_agent_t agent = agent_of(&actors->types[actor->type]);
	float map_meters;
	float before;
	float along = 0.0f;

	if (terrain == NULL)
	{
		return meters;
	}
	map_meters = (float)terrain->size * terrain->cell_size_meters;
	before = terrain_sample_height_meters(terrain, actor->x, actor->z);
	while (along < meters)
	{
		float step = SDL_min(WANDER_GROUND_STEP_METERS, meters - along);
		float x = actor->x + direction_x * (along + step);
		float z = actor->z + direction_z * (along + step);
		float height = terrain_sample_height_meters(terrain, x, z);
		float depth = 0.0f;
		float velocity_x;
		float velocity_z;

		// (by the edge already: any way but nearer to it)
		if ((x < REACH_EDGE_METERS && direction_x < 0.0f) || (z < REACH_EDGE_METERS && direction_z < 0.0f)
			|| (x > map_meters - REACH_EDGE_METERS && direction_x > 0.0f) || (z > map_meters - REACH_EDGE_METERS && direction_z > 0.0f)
			|| SDL_fabsf(height - before) > agent.maximum_slope * step + agent.step_meters
			|| (actors->look_water != NULL && water_sample(actors->look_water, x, z, &depth, &velocity_x, &velocity_z) && depth > agent.wade_depth_meters))
		{
			return along;
		}
		before = height;
		along += step;
	}
	return meters;
}

float actors_heading_reach(actors_t *actors, uint32_t id, float heading_radians, float meters, bool whole_body)
{
	int index = actors_find(actors, id);
	actor_t *actor;
	const actor_type_t *type;
	const actor_model_t *model;
	float direction_x = SDL_sinf(heading_radians);
	float direction_z = SDL_cosf(heading_radians);
	float half_width;
	float nose;
	float reach;
	float leapt = 0.0f;
	actors_walk_t walk;
	int other_index;

	if (index < 0)
	{
		return 0.0f;
	}
	actor = &actors->actors[index];
	type = &actors->types[actor->type];
	model = model_of(actors, actor);
	half_width = 0.5f * (model->bounds_maximum.x - model->bounds_minimum.x) * type->scale;
	nose = model->bounds_maximum.z * type->scale;
	whole_body = whole_body || actor->blocked_seconds > 0.0f;
	// (the ground first, it costs no ray)
	reach = ground_reach(actors, actor, direction_x, direction_z, nose + meters);
	walk = walk_ahead(actors, actor, direction_x, direction_z, reach, half_width + actors->widest_meters);
	while ((other_index = actors_walk_next(actors, &walk)) >= 0)
	{
		const actor_t *other = &actors->actors[other_index];
		float dx = other->x - actor->x;
		float dz = other->z - actor->z;
		float along = dx * direction_x + dz * direction_z;
		float radius;

		// (what is behind it or further than it looks: out at once)
		if (along <= 0.0f || along > reach + actors->widest_meters || other == actor || actors->types[other->type].flies || SDL_fabsf(other->y - actor->y) > 1.0f
			|| is_dying(actors, other))
		{
			continue;
		}
		radius = body_radius(actors, other);
		if (SDL_fabsf(dx * direction_z - dz * direction_x) < radius + half_width)
		{
			reach = SDL_min(reach, SDL_max(along - radius, 0.0f));
		}
	}
	if (actors->physics != NULL && reach > 0.0f && (!actors->pose_eye_known
		|| (actor->x - actors->pose_eye.x) * (actor->x - actors->pose_eye.x) + (actor->z - actors->pose_eye.z) * (actor->z - actors->pose_eye.z)
			< WANDER_RAYS_METERS * WANDER_RAYS_METERS))
	{
		bool jumps = can_leap(type);

		// (its middle's ray first: that one alone, if not its whole body)
		for (int ray = 0; ray < (whole_body ? 3 : 1); ray++)
		{
			float offset = ray == 0 ? 0.0f : (ray == 1 ? RUNNER_SIDE_SHARE : -RUNNER_SIDE_SHARE) * half_width;
			float x = actor->x + direction_z * offset;
			float z = actor->z - direction_x * offset;
			float far_x = x + direction_x * reach;
			float far_z = z + direction_z * reach;
			float height = low_ray_meters(type);
			// (down or up along the ground there, not into the air off a
			// hill)
			float from[3] = { x, actor->y + height, z };
			float to[3] = { far_x, (actors->look_terrain != NULL ? terrain_sample_height_meters(actors->look_terrain, far_x, far_z) : actor->y) + height, far_z };
			physics_cast_t hit;
			float middle;
			float half;
			float landing_height;
			float top;
			float off;
			float flight;

			// (over what it leaps already)
			if (leapt > 0.0f)
			{
				from[0] = x + direction_x * leapt;
				from[2] = z + direction_z * leapt;
				from[1] = terrain_sample_height_meters(actors->look_terrain, from[0], from[2]) + height;
			}
			if (reach <= leapt || !physics_cast_segment(actors->physics, from, to, &hit) || hit.body < 0)
			{
				continue;
			}
			hit.fraction = leapt + (reach - leapt) * hit.fraction;
			if (jumps && leapt <= 0.0f && leap_seen(actors, actor, heading_radians, hit.fraction, offset, true, &middle, &half, &landing_height, &top))
			{
				bool narrow = 2.0f * half - LEAP_ASIDE_METERS <= HOP_WIDEST_METERS;

				// (wide: only leapt on the run, with the room to come at it)
				leap_reach(actors, actor, type->run_meters_per_second, actor->y, landing_height, top, &off, &flight);
				if (reach >= middle + half + HOP_BEYOND_METERS
					&& (narrow || (actor->pace != ACTOR_PACE_WALK && middle >= off + 0.5f * flight + type->run_cycle_meters && 2.0f * half < flight)))
				{
					actor->low_near[0] = actor->x + direction_x * hit.fraction;
					actor->low_near[1] = actor->z + direction_z * hit.fraction;
					actor->low_middle[0] = actor->x + direction_x * middle;
					actor->low_middle[1] = actor->z + direction_z * middle;
					actor->low_seconds = LOW_SECONDS;
					leapt = middle + half;
					ray--;
					continue;
				}
			}
			reach = SDL_min(reach, hit.fraction);
		}
	}
	return SDL_max(reach - nose, 0.0f);
}

static bool heading_free_for(const actors_t *actors, const actor_t *actor, float heading_radians, float meters)
{
	const actor_type_t *type;
	const actor_model_t *model;
	float direction_x = SDL_sinf(heading_radians);
	float direction_z = SDL_cosf(heading_radians);
	float half_width;
	float nose;
	float length;
	float heights[2];
	actors_walk_t walk;
	int other_index;

	type = &actors->types[actor->type];
	model = model_of(actors, actor);
	half_width = 0.5f * (model->bounds_maximum.x - model->bounds_minimum.x) * type->scale;
	// (its nose: the far end of its bounds the way it goes, ahead or back)
	nose = SDL_max(model->bounds_maximum.z, -model->bounds_minimum.z) * type->scale;
	// (a whole body told to back, meters below 0: from its rump)
	if (type->whole_body && meters < 0.0f)
	{
		nose = rump_meters(actors, actor);
	}
	length = nose + SDL_fabsf(meters);
	heights[0] = low_ray_meters(type);
	heights[1] = 0.6f * type->height_meters;
	// Bodies: lines along its middle and both its sides, at its feet and
	// at its middle (one line slips between two fence posts); for those
	// near the eye (a bear a kilometer off goes by the ground alone)
	// (a whole body: the way as wide and high as it is, at its trunk, then
	// at its legs)
	if (actors->physics != NULL && type->whole_body)
	{
		// (a step's length: as body_may_go, it may be brushing something)
		float slack = SDL_fabsf(meters) < 0.5f ? BODY_BRUSH_SLACK : BODY_FREE_SLACK;
		float trunk = BODY_TRUNK_RADIUS * half_width - slack;
		float legs = BODY_LEGS_RADIUS * half_width - slack;

		if (body_line_touches(actors, actor, actor->x, actor->z, heading_radians, 0.0f, length - trunk, BODY_TRUNK_HEIGHT * type->height_meters, trunk)
			|| body_line_touches(actors, actor, actor->x, actor->z, heading_radians, 0.0f, length - legs, BODY_LEGS_HEIGHT * type->height_meters, legs)
			// (looking for a way, not at its next step: elbow room past its
			// nose, it does not go in where it could not turn round)
			|| (meters >= 0.5f && body_line_touches(actors, actor, actor->x, actor->z, heading_radians, nose, length - trunk - BODY_ROOM_METERS,
				SDL_max(BODY_TRUNK_HEIGHT * type->height_meters, trunk + BODY_ROOM_METERS + 0.15f), trunk + BODY_ROOM_METERS)))
		{
			return false;
		}
	}
	else if (actors->physics != NULL && (!actors->pose_eye_known
		|| (actor->x - actors->pose_eye.x) * (actor->x - actors->pose_eye.x) + (actor->z - actors->pose_eye.z) * (actor->z - actors->pose_eye.z)
			< WANDER_RAYS_METERS * WANDER_RAYS_METERS))
	{
		for (int side = -1; side <= 1; side++)
		{
			// (one with a run of its own brushes past things: half of it)
			float offset = (float)side * half_width * (brushes_past(type) ? RUNNER_SIDE_SHARE : WANDER_SIDE_SHARE);
			// (its side: right of the way is (cos, -sin) of the heading)
			float start_x = actor->x + direction_z * offset;
			float start_z = actor->z - direction_x * offset;

			for (int k = 0; k < 2; k++)
			{
				float from[3] = { start_x, actor->y + heights[k], start_z };
				float to[3] = { start_x + direction_x * length, actor->y + heights[k], start_z + direction_z * length };
				physics_cast_t hit;

				if (physics_cast_segment(actors->physics, from, to, &hit) && hit.body >= 0)
				{
					return false;
				}
			}
		}
	}
	// The ground ahead, for one that stands on it (not on a bridge, a
	// floor: the ground under those is not its way): a meter at a time,
	// no rise or drop steeper than it climbs, no water deeper than it
	// wades (a wanderer goes round a bank and a pond, it does not find a
	// way over them)
	if (actors->look_terrain != NULL && SDL_fabsf(actor->y - terrain_sample_height_meters(actors->look_terrain, actor->x, actor->z))
		< WANDER_ON_GROUND_METERS)
	{
		navigation_agent_t agent = agent_of(type);
		float before = terrain_sample_height_meters(actors->look_terrain, actor->x, actor->z);
		float along = 0.0f;

		while (along < length)
		{
			float step = SDL_min(WANDER_GROUND_STEP_METERS, length - along);
			float x;
			float z;
			float height;
			float depth = 0.0f;
			float velocity_x;
			float velocity_z;

			along += step;
			x = actor->x + direction_x * along;
			z = actor->z + direction_z * along;
			height = terrain_sample_height_meters(actors->look_terrain, x, z);
			if (SDL_fabsf(height - before) > agent.maximum_slope * step + agent.step_meters)
			{
				return false;
			}
			if (actors->look_water != NULL && water_sample(actors->look_water, x, z, &depth, &velocity_x, &velocity_z)
				&& depth > agent.wade_depth_meters)
			{
				return false;
			}
			before = height;
		}
	}
	// Others on the ground: where they are, and where they will be
	walk = walk_ahead(actors, actor, direction_x, direction_z, length, half_width + actors->widest_meters + FASTEST_METERS_PER_SECOND * WANDER_PREDICT_SECONDS);
	while ((other_index = actors_walk_next(actors, &walk)) >= 0)
	{
		const actor_t *other = &actors->actors[other_index];
		float radius;
		float later_x;
		float later_z;

		if (other == actor || actors->types[other->type].flies || is_dying(actors, other) || SDL_fabsf(other->y - actor->y) > 1.0f)
		{
			continue;
		}
		radius = body_radius(actors, other);
		later_x = other->x + SDL_sinf(other->yaw_radians) * other->speed * WANDER_PREDICT_SECONDS;
		later_z = other->z + SDL_cosf(other->yaw_radians) * other->speed * WANDER_PREDICT_SECONDS;
		if (across_stretch(actor->x, actor->z, direction_x, direction_z, length, half_width, other->x, other->z, radius)
			|| across_stretch(actor->x, actor->z, direction_x, direction_z, length, half_width, later_x, later_z, radius))
		{
			return false;
		}
	}
	return true;
}

// How fast it is to go at a low thing in its way that it means to jump
// (actor_t.low_near): at its run, if it can get up to that before it and it
// is not just walking (a leap, leap_by_eye), else slower and slower, to jump
// it from where it stops (hop_by_eye); wanted: how fast it goes otherwise
static float low_thing_speed(const actors_t *actors, actor_t *actor, float wanted, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	float sine = SDL_sinf(actor->yaw_radians);
	float cosine = SDL_cosf(actor->yaw_radians);
	float near_x = actor->low_near[0] - actor->x;
	float near_z = actor->low_near[1] - actor->z;
	float near;
	float middle;
	float off;
	float flight;
	float room;
	float least = LEAP_SPEED_SHARE * type->run_meters_per_second;

	actor->low_seconds -= seconds;
	if (actor->low_seconds <= 0.0f || wanted <= 0.0f)
	{
		return wanted;
	}
	near = near_x * sine + near_z * cosine;
	middle = (actor->low_middle[0] - actor->x) * sine + (actor->low_middle[1] - actor->z) * cosine;
	// (past it, or on its way to somewhere else)
	if (middle <= 0.0f || SDL_fabsf(near_x * cosine - near_z * sine) > LEAP_ASIDE_METERS + 0.2f * near)
	{
		return wanted;
	}
	if (actor->pace != ACTOR_PACE_WALK)
	{
		leap_reach(actors, actor, SDL_max(actor->speed, least), actor->y, actor->y, actor->y + 0.4f * type->leap_over_meters, &off, &flight);
		room = middle - off - 0.5f * (flight - type->run_cycle_meters);
		if (room > 0.0f && actor->speed * actor->speed + 2.0f * type->acceleration * room >= least * least)
		{
			return SDL_max(wanted, type->run_meters_per_second);
		}
	}
	near -= model_of(actors, actor)->bounds_maximum.z * type->scale;
	return SDL_min(wanted, SDL_sqrtf(2.0f * type->acceleration * SDL_max(near - 0.1f, 0.0f)) + 0.35f);
}

// Its step blocked by something low: over it with a jump from where it
// stands. False: nothing it can jump
static bool hop_by_eye(actors_t *actors, actor_t *actor, const terrain_t *terrain)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float direction_x = SDL_sinf(actor->yaw_radians);
	float direction_z = SDL_cosf(actor->yaw_radians);
	float half_width = 0.5f * (model->bounds_maximum.x - model->bounds_minimum.x) * type->scale;
	float look = model->bounds_maximum.z * type->scale + 0.4f;
	float height = low_ray_meters(type);

	if (!can_leap(type) || type->jump_actions[1] < 0 || actors->physics == NULL || actors->look_terrain == NULL)
	{
		return false;
	}
	for (int ray = 0; ray < 3; ray++)
	{
		float aside = ray == 0 ? 0.0f : (ray == 1 ? RUNNER_SIDE_SHARE : -RUNNER_SIDE_SHARE) * half_width;
		float x = actor->x + direction_z * aside;
		float z = actor->z - direction_x * aside;
		float from[3] = { x, actor->y + height, z };
		float to[3] = { x + direction_x * look, terrain_sample_height_meters(terrain, x + direction_x * look, z + direction_z * look) + height,
			z + direction_z * look };
		physics_cast_t hit;
		float middle;
		float half;
		float landing_height;
		float top;
		float beyond;

		if (!physics_cast_segment(actors->physics, from, to, &hit) || hit.body < 0)
		{
			continue;
		}
		if (!leap_seen(actors, actor, actor->yaw_radians, look * hit.fraction, aside, false, &middle, &half, &landing_height, &top)
			|| 2.0f * half - LEAP_ASIDE_METERS > HOP_WIDEST_METERS)
		{
			return false;
		}
		beyond = middle + half + HOP_BEYOND_METERS - 0.5f * LEAP_ASIDE_METERS;
		actor->jump_to[0] = actor->x + direction_x * beyond;
		actor->jump_to[2] = actor->z + direction_z * beyond;
		actor->jump_to[1] = terrain_sample_height_meters(terrain, actor->jump_to[0], actor->jump_to[2]);
		actor->jump_over = top;
		actor->jump_phase = JUMP_TURN;
		actor->jump_seconds = 0.0f;
		actor->jump_replan = false;
		actor->leaping = false;
		actor->low_seconds = 0.0f;
		actor->speed = 0.0f;
		return true;
	}
	return false;
}

// A wanderer's frame: turned toward its heading at its turning speed (a
// big body's turn it does not fit through not made), on at its share of
// the walk (eased), the step not taken if a body or another is just ahead
// of it; its speed for choose_animation (below 0: backing)
static void wander_move(actors_t *actors, actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	navigation_agent_t agent = agent_of(type);
	float map_meters = (float)terrain->size * terrain->cell_size_meters;
	float turn = wrap_angle(actor->wander_heading - actor->yaw_radians);
	// (walking: round its own curve, as its walk_left / walk_right turn;
	// standing: on the spot at its turning speed, its turn clips)
	float most = (SDL_fabsf(actor->speed) > 0.05f ? SDL_min(walk_turn_radians_per_second(actors, actor, actor->speed),
		degrees_to_radians(type->turn_degrees_per_second)) : degrees_to_radians(type->turn_degrees_per_second)) * seconds;
	float new_yaw;
	float wanted_speed;
	float step_x;
	float step_z;

	// (at a run: wider, by its pull)
	if (type->run_action >= 0 && SDL_fabsf(actor->speed) > type->walk_meters_per_second)
	{
		most = SDL_min(most, TURN_PULL / SDL_fabsf(actor->speed) * seconds);
	}
	// (a whole body backing: round a curve, as a car out of its place)
	if (type->whole_body && actor->wander_share < 0.0f)
	{
		most = BACK_CURVE_RADIANS * SDL_fabsf(actor->speed) * seconds;
	}
	new_yaw = wrap_angle(actor->yaw_radians + inertial_turn(actor, turn, SDL_max(most / seconds, 1e-3f), seconds));
	if (big_body(actors, actor) && turn_does_not_fit(actors, actor, new_yaw))
	{
		new_yaw = actor->yaw_radians;
		actor->angular_speed = 0.0f;
	}
	actor->yaw_radians = new_yaw;
	actor->spot_yaw_radians = new_yaw;
	turn = wrap_angle(actor->wander_heading - actor->yaw_radians);
	if (actor->wander_share >= 0.0f)
	{
		float ahead_x = actor->x + SDL_sinf(actor->yaw_radians) * 0.5f;
		float ahead_z = actor->z + SDL_cosf(actor->yaw_radians) * 0.5f;
		float rise = (navigation_surface_height(navigation, terrain, &agent, ahead_x, ahead_z, actor->y)
			- navigation_surface_height(navigation, terrain, &agent, actor->x, actor->z, actor->y)) / 0.5f;

		// (turning too: its walk kept, round an arc; slowed in a turn it
		// looked odd, a mind's turns are small)
		wanted_speed = low_thing_speed(actors, actor, actor->wander_share * pace_speed(type, actor->pace), seconds);
		wanted_speed /= 1.0f + 2.0f * SDL_max(rise, 0.0f);
		wanted_speed = room_speed(actors, actor, wanted_speed, seconds);
		actor->backing_meters = 0.0f;
	}
	else
	{
		wanted_speed = actor->wander_share * type->walk_meters_per_second;
		// (choose_animation's walk backwards)
		actor->backing_meters = 1.0f;
	}
	if (actor->wander_hold_seconds > 0.0f)
	{
		actor->wander_hold_seconds -= seconds;
		wanted_speed = 0.0f;
	}
	// (a one-shot of its own playing: still, as move_actor holds it)
	if (actor->action >= 0 && (model_of(actors, actor)->actions[actor->action].flags & ACTOR_ACTION_LOOP) == 0 && !walking_action(type, actor->action))
	{
		wanted_speed = 0.0f;
	}
	if (actor->speed < wanted_speed)
	{
		actor->speed = SDL_min(actor->speed + type->acceleration * seconds, wanted_speed);
	}
	else
	{
		actor->speed = SDL_max(actor->speed - 2.0f * type->acceleration * seconds, wanted_speed);
	}
	step_x = SDL_sinf(actor->yaw_radians) * actor->speed * seconds;
	step_z = SDL_cosf(actor->yaw_radians) * actor->speed * seconds;
	// (the same look as its mind's (actors_heading_free), just past its
	// nose: a stricter one here walked it in place where its mind saw the
	// way free)
	// (looked at every WANDER_STEP_LOOK_SECONDS, as far as it gets till
	// the next look: not six rays a frame for each of a hundred bears)
	actor->wander_look_in -= seconds;
	actor->blocked_seconds -= seconds;
	// (the physics in the middle of a step finds nothing: what was seen last
	// till it can be asked)
	if ((step_x != 0.0f || step_z != 0.0f) && actor->wander_look_in <= 0.0f && (actors->physics == NULL || !physics_busy(actors->physics)))
	{
		actor->wander_look_in = WANDER_STEP_LOOK_SECONDS;
		// (one with a run of its own: no ray at all where nothing stands near)
		actor->wander_step_free = (type->run_action >= 0 && !navigation_objects_near(navigation, actor->x, actor->z)) || heading_free_for(actors, actor, actor->speed >= 0.0f ? actor->yaw_radians : actor->yaw_radians + 3.14159265f,
			(actor->speed >= 0.0f ? 1.0f : -1.0f) * (SDL_fabsf(actor->speed) * (WANDER_STEP_LOOK_SECONDS + seconds) + 0.02f));
	}
	if ((step_x != 0.0f || step_z != 0.0f) && !actor->wander_step_free)
	{
		actor->wander_look_in = 0.0f;
		// (something low: over it, from here)
		if (actor->speed > 0.0f && hop_by_eye(actors, actor, terrain))
		{
			return;
		}
		actor->blocked_seconds = BLOCKED_SECONDS;
		// (it stands a while before it tries again: not a start and a stop
		// every frame against what is at its nose)
		actor->wander_hold_seconds = brushes_past(type) ? RUNNER_HOLD_SECONDS : WANDER_HOLD_SECONDS;
		step_x = 0.0f;
		step_z = 0.0f;
		actor->speed = 0.0f;
	}
	actor->x = SDL_clamp(actor->x + step_x, 0.5f, map_meters - 0.5f);
	actor->z = SDL_clamp(actor->z + step_z, 0.5f, map_meters - 0.5f);
}

// ---------------------------------------------------------------------------
// Steps between standing and walking (people's: their models' walk_start,
// walk_start_180, walk_stop_l / _r, step_left / _right / _back, shuffle):
// each clip moves it as far as it was made to, eased as its feet go, the
// walk's stride stretched a little before a stop so the stop begins as a
// foot lands just its length from the goal

// A clip started at once, no crossfade (its first pose the one before)
static void start_action_now(const actors_t *actors, actor_t *actor, int action, float seconds_into)
{
	(void)actors;
	actor->previous_action = -1;
	actor->blend_left_seconds = 0.0f;
	actor->action = action;
	actor->action_seconds = seconds_into;
	actor->action_rate = 1.0f;
}

// How far along its way a step is (0..1) at t of its length: a start
// gathering pace to the walk's, a stop losing it
static float gait_share(int gait, float t)
{
	if (gait == ACTOR_GAIT_START || gait == ACTOR_GAIT_START_180)
	{
		return t * t * (1.5f - 0.5f * t);
	}
	return 1.0f - (1.0f - t) * (1.0f - t);
}

static void begin_gait(actors_t *actors, actor_t *actor, int gait, float meters, float yaw, float turn_after)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);

	actor->gait = gait;
	actor->gait_seconds = 0.0f;
	actor->gait_length_seconds = SDL_max(action_length(model, type->gait_actions[gait]), 0.05f);
	actor->gait_meters = meters;
	actor->gait_done_meters = 0.0f;
	actor->gait_yaw = yaw;
	actor->gait_delay = gait == ACTOR_GAIT_START_180 ? SDL_clamp(type->walk_start_180_delay, 0.0f, 0.9f) : 0.0f;
	actor->gait_turn_after = turn_after;
	actor->speed = 0.0f;
	start_action_now(actors, actor, type->gait_actions[gait], 0.0f);
	if (path_logged(actors, actor))
	{
		SDL_Log("Actor %u (%s): %s, %.2f m%s", actor->id, type->name, model_of(actors, actor)->actions[type->gait_actions[gait]].name, (double)meters,
			actor->stride_scale != 1.0f ? " (its stride stretched)" : "");
	}
}

// The walk's pace, meters a second, as made
static float walk_pace(const actors_t *actors, const actor_t *actor)
{
	const actor_type_t *type = &actors->types[actor->type];
	float clip_seconds = SDL_max(action_length(model_of(actors, actor), type->walk_action), 0.05f);

	return type->walk_cycle_meters > 0.0f ? type->walk_cycle_meters / clip_seconds : type->walk_meters_per_second;
}

// A step under way: moved by it this frame (true), done at its end
static bool gait_move(actors_t *actors, actor_t *actor, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	float t;
	float u;
	float wanted;
	float step;

	if (actor->gait < 0)
	{
		return false;
	}
	actor->gait_seconds += seconds;
	t = SDL_clamp(actor->gait_seconds / actor->gait_length_seconds, 0.0f, 1.0f);
	u = actor->gait_delay > 0.0f ? SDL_clamp((t - actor->gait_delay) / (1.0f - actor->gait_delay), 0.0f, 1.0f) : t;
	wanted = actor->gait_meters * gait_share(actor->gait, u);
	step = wanted - actor->gait_done_meters;
	actor->x += SDL_sinf(actor->gait_yaw) * step;
	actor->z += SDL_cosf(actor->gait_yaw) * step;
	actor->gait_done_meters = wanted;
	actor->speed = 0.0f;
	if (t < 1.0f)
	{
		return true;
	}
	// Done: walking on from the walk's start (as the start ends), or there
	if (actor->gait == ACTOR_GAIT_START || actor->gait == ACTOR_GAIT_START_180)
	{
		actor->yaw_radians = wrap_angle(actor->yaw_radians + actor->gait_turn_after);
		actor->gait = -1;
		if (type->walk_action >= 0)
		{
			start_action_now(actors, actor, type->walk_action, 0.0f);
		}
		actor->speed = walk_pace(actors, actor);
		actor->walk_phase_last = 0.0f;
		return true;
	}
	actor->gait = -1;
	if (actor->moving && actor->path_count > 0)
	{
		actor->x = actor->path[actor->path_count - 1][0];
		actor->z = actor->path[actor->path_count - 1][1];
	}
	stop_moving(actor);
	actor->stride_scale = 1.0f;
	push_event(actors, ACTOR_EVENT_ARRIVED, actor);
	if (actor->arrive_face)
	{
		actor->facing = true;
		actor->face_x = actor->x + SDL_sinf(actor->arrive_yaw) * 2.0f;
		actor->face_z = actor->z + SDL_cosf(actor->arrive_yaw) * 2.0f;
	}
	if (type->idle_action >= 0)
	{
		start_action(actors, actor, type->idle_action);
	}
	return true;
}

// Off from standing: a start clip straight on (facing near enough the
// way), or turning about (the way behind it); between, it turns on the
// spot first (true: held still for that). Only for a walk long enough to
// start and stop in
static bool gait_start(actors_t *actors, actor_t *actor)
{
	const actor_type_t *type = &actors->types[actor->type];
	float dx;
	float dz;
	float off;
	float length = 0.0f;
	float from_x = actor->x;
	float from_z = actor->z;
	bool can_start = type->gait_actions[ACTOR_GAIT_START] >= 0;
	bool can_turn_about = type->gait_actions[ACTOR_GAIT_START_180] >= 0;

	if (actor->speed > 0.05f)
	{
		actor->start_held_seconds = 0.0f;
	}
	if (!can_start || actor->speed > 0.05f || actor->backing_meters > 0.0f || actor->swimming
		|| (actor->action >= 0 && actor->action == type->walk_action))
	{
		return false;
	}
	for (int k = actor->path_index; k < actor->path_count; k++)
	{
		length += SDL_sqrtf((actor->path[k][0] - from_x) * (actor->path[k][0] - from_x) + (actor->path[k][1] - from_z) * (actor->path[k][1] - from_z));
		from_x = actor->path[k][0];
		from_z = actor->path[k][1];
	}
	dx = actor->path[actor->path_index][0] - actor->x;
	dz = actor->path[actor->path_index][1] - actor->z;
	off = wrap_angle(SDL_atan2f(dx, dz) - actor->yaw_radians);
	if (can_turn_about && SDL_fabsf(off) > GAIT_TURN_ABOUT_RADIANS && length > type->walk_start_180_meters + type->walk_stop_meters + GAIT_START_MORE_METERS)
	{
		begin_gait(actors, actor, ACTOR_GAIT_START_180, type->walk_start_180_meters, wrap_angle(actor->yaw_radians + 3.14159265f), 3.14159265f);
		return true;
	}
	if (length < type->walk_start_meters + type->walk_stop_meters + GAIT_START_MORE_METERS)
	{
		return false;
	}
	if (SDL_fabsf(off) < GAIT_START_RADIANS)
	{
		begin_gait(actors, actor, ACTOR_GAIT_START, type->walk_start_meters, actor->yaw_radians, 0.0f);
		return true;
	}
	// (turned on the spot till it faces near enough; turning so too long,
	// its way swinging about: off as any walk)
	if (actor->start_held_seconds > GAIT_HOLD_MOST_SECONDS)
	{
		return false;
	}
	actor->start_held = true;
	return false;
}

// Walking to an exact goal: the stride stretched (or shortened) a little so
// a foot lands just a stop's length from it, and the stop begun as it
// does; true when it began
static bool gait_plan_stop(actors_t *actors, actor_t *actor)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float clip_seconds;
	float cycle;
	float phase;
	float last;
	float dx;
	float dz;
	float distance;
	const float feet[2] = { type->walk_stop_left_phase, type->walk_stop_right_phase };
	const int stops[2] = { ACTOR_GAIT_STOP_LEFT, ACTOR_GAIT_STOP_RIGHT };

	if (actor->arrive_meters <= 0.0f || actor->path_index < actor->path_count - 2 || type->walk_action < 0 || actor->action != type->walk_action
		|| actor->speed < 0.3f)
	{
		actor->stride_scale = 1.0f;
		return false;
	}
	clip_seconds = SDL_max(action_length(model, type->walk_action), 0.05f);
	cycle = type->walk_cycle_meters > 0.0f ? type->walk_cycle_meters : type->walk_meters_per_second * clip_seconds;
	phase = SDL_fmodf(actor->action_seconds / clip_seconds, 1.0f);
	last = actor->walk_phase_last;
	actor->walk_phase_last = phase;
	dx = actor->path[actor->path_count - 1][0] - actor->x;
	dz = actor->path[actor->path_count - 1][1] - actor->z;
	// (along what is left of its way: by a point before the goal too)
	distance = 0.0f;
	{
		float from_x = actor->x;
		float from_z = actor->z;

		for (int k = actor->path_index; k < actor->path_count; k++)
		{
			distance += SDL_sqrtf((actor->path[k][0] - from_x) * (actor->path[k][0] - from_x) + (actor->path[k][1] - from_z) * (actor->path[k][1] - from_z));
			from_x = actor->path[k][0];
			from_z = actor->path[k][1];
		}
	}
	// A foot landing now, the goal about a stop away (nearer it than the
	// next foot's landing would leave it): stopping on it
	for (int f = 0; f < 2; f++)
	{
		bool crossed = phase >= last ? (last < feet[f] && feet[f] <= phase) : (feet[f] > last || feet[f] <= phase);
		float next_left = distance - SDL_fabsf(feet[1 - f] - feet[f]) * cycle * actor->stride_scale;
		bool best_now = SDL_fabsf(distance - type->walk_stop_meters) <= SDL_fabsf(next_left - type->walk_stop_meters) || next_left < type->walk_stop_meters * 0.45f;

		if (crossed && best_now && type->gait_actions[stops[f]] >= 0 && distance > type->walk_stop_meters * 0.45f && distance < type->walk_stop_meters * 2.2f)
		{
			distance = SDL_sqrtf(dx * dx + dz * dz);
			float heading = SDL_atan2f(dx, dz);

			if (SDL_fabsf(wrap_angle(heading - actor->yaw_radians)) < 0.35f)
			{
				actor->yaw_radians = heading;
			}
			begin_gait(actors, actor, stops[f], distance, heading, 0.0f);
			actor->stride_scale = 1.0f;
			return true;
		}
	}
	// Nearing: the landing that leaves the stop's length best, and the
	// stride stretched to it
	actor->stride_scale = 1.0f;
	if (distance < GAIT_PLAN_METERS)
	{
		float best = 1e30f;
		float best_meters = 0.0f;

		for (int k = 0; k < 4; k++)
		{
			for (int f = 0; f < 2; f++)
			{
				float ahead = SDL_fmodf(feet[f] - phase + 2.0f, 1.0f) + (float)k;
				float meters = ahead * cycle;
				float left = distance - meters;

				if (type->gait_actions[stops[f]] < 0 || meters < 0.05f || left < type->walk_stop_meters * 0.45f)
				{
					continue;
				}
				if (SDL_fabsf(left - type->walk_stop_meters) < best)
				{
					best = SDL_fabsf(left - type->walk_stop_meters);
					best_meters = meters;
				}
			}
		}
		if (best_meters > 0.0f)
		{
			actor->stride_scale = SDL_clamp((distance - type->walk_stop_meters) / best_meters, GAIT_STRIDE_LEAST, GAIT_STRIDE_MOST);
		}
		if (SDL_getenv("POTOP_DEBUG_GAIT") != NULL)
		{
			SDL_Log("GAIT %u d %.3f phase %.3f last %.3f best_m %.3f scale %.3f speed %.2f rate %.2f", actor->id, (double)distance, (double)phase, (double)last,
				(double)best_meters, (double)actor->stride_scale, (double)actor->speed, (double)actor->action_rate);
		}
	}
	return false;
}

// Whether a step of its middle can be made, by the rectangles (where its
// body's middle can be, with all its room): onto them or along them it
// steps, not into a small thing (those are not in them); off them it does
// not; and one that is off them already (pushed there, started there) is
// let walk, back to them (navigation_step_passable)
static bool step_passable(const navigation_t *navigation, const terrain_t *terrain, const water_t *water, const navigation_agent_t *agent,
	const actor_t *actor, float step_x, float step_z)
{
	if (step_x * step_x + step_z * step_z < 1e-12f)
	{
		return true;
	}
	return navigation_step_passable(navigation, terrain, water, agent, actor->x, actor->z, actor->center_ground, actor->x + step_x,
		actor->z + step_z);
}

// Whether, short of its waypoint, it can go straight on to the next one
// from where it is (the corner cut)
static bool corner_cut_passable(const actors_t *actors, const actor_t *actor, const navigation_t *navigation, const terrain_t *terrain,
	const water_t *water)
{
	navigation_agent_t agent = agent_of(&actors->types[actor->type]);

	if (actor->path_index + 1 >= actor->path_count)
	{
		return true;
	}
	return body_way_clear(actor, navigation, terrain, water, &agent, actor->path[actor->path_index + 1][0], actor->path[actor->path_index + 1][1]);
}

// Whether its body has the room for its turn's arc to a point: the
// circle from the way it faces round to the point (its radius the point's
// distance over twice the sine of how far round it is), in two straight
// halves (body_way_clear's measure, the body's alone: the arc's middle is
// off the path's line). Further round than a quarter turn, or a circle
// tighter than ARC_RADIUS_LEAST_METERS (a point half a step off to its
// side: it went round and round it, never onto it): no arc, it turns on
// the spot
static bool turn_arc_clear(const actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	const navigation_agent_t *agent, float x, float z)
{
	float dx = x - actor->x;
	float dz = z - actor->z;
	float distance = SDL_sqrtf(dx * dx + dz * dz);
	float turn = wrap_angle(SDL_atan2f(dx, dz) - actor->yaw_radians);
	float radius;
	float middle_x;
	float middle_z;
	float side_x;
	float side_z;

	if (SDL_fabsf(turn) >= MATH3D_PI * 0.5f || distance < 1e-3f)
	{
		return false;
	}
	if (SDL_fabsf(SDL_sinf(turn)) < 1e-3f)
	{
		return true;
	}
	radius = distance / (2.0f * SDL_fabsf(SDL_sinf(turn)));
	if (radius < ARC_RADIUS_LEAST_METERS)
	{
		return false;
	}
	// (the way it turns: its side there)
	side_x = SDL_cosf(actor->yaw_radians) * (turn > 0.0f ? 1.0f : -1.0f);
	side_z = -SDL_sinf(actor->yaw_radians) * (turn > 0.0f ? 1.0f : -1.0f);
	// (half the arc: turned as far as the point is round)
	middle_x = actor->x + radius * (SDL_sinf(SDL_fabsf(turn)) * SDL_sinf(actor->yaw_radians) + (1.0f - SDL_cosf(turn)) * side_x);
	middle_z = actor->z + radius * (SDL_sinf(SDL_fabsf(turn)) * SDL_cosf(actor->yaw_radians) + (1.0f - SDL_cosf(turn)) * side_z);
	return body_line(navigation, terrain, water, agent, actor->x, actor->z, actor->center_ground, middle_x, middle_z)
		&& body_line(navigation, terrain, water, agent, middle_x, middle_z, actor->center_ground, x, z);
}

// Where its way goes on from the point it steers for, if that is one of
// its way's corners (its waypoint: not a point ahead past it, nor its
// path's end)
static bool next_corner(const actor_t *actor, float target_x, float target_z, float *next_x, float *next_z)
{
	if (actor->path_index + 1 >= actor->path_count || target_x != actor->path[actor->path_index][0] || target_z != actor->path[actor->path_index][1])
	{
		return false;
	}
	*next_x = actor->path[actor->path_index + 1][0];
	*next_z = actor->path[actor->path_index + 1][1];
	return true;
}

// Whether its path's waypoint is one it gets to by a jump, and it not
// jumping yet: its jump begun (jump_move's from here)
static bool jump_due(actor_t *actor)
{
	if (actor->jump_phase != JUMP_NONE || !actor->moving || actor->straight || actor->wandering || actor->swimming
		|| actor->path_index >= actor->path_count || actor->path_jump[actor->path_index] == 0)
	{
		return false;
	}
	actor->jump_phase = JUMP_TURN;
	actor->jump_seconds = 0.0f;
	actor->jump_replan = false;
	actor->leaping = false;
	actor->jump_over = actor->path_jump_over[actor->path_index];
	actor->jump_to[0] = actor->path[actor->path_index][0];
	actor->jump_to[1] = actor->path_jump_height[actor->path_index];
	actor->jump_to[2] = actor->path[actor->path_index][1];
	return true;
}

// How fast it is to go at a pace
static float pace_speed(const actor_type_t *type, uint8_t pace)
{
	if (pace == ACTOR_PACE_RUN)
	{
		return SDL_max(type->run_meters_per_second, type->walk_meters_per_second);
	}
	return pace == ACTOR_PACE_TROT && type->trot_action >= 0 ? type->trot_meters_per_second : type->walk_meters_per_second;
}

// Its way's next jump, when it comes to it running and can leap it: how far
// ahead the middle of the leap is, and half of what it goes over. False: not
// so (too slow, askew, too near to be off in time)
static bool leap_place(const actors_t *actors, const actor_t *actor, float *middle_out, float *off_out, float *flight_out, float *half_out)
{
	const actor_type_t *type = &actors->types[actor->type];
	int k = actor->path_index + 1;
	float dx;
	float dz;
	float to_x;
	float to_z;
	float gap;
	float sine = SDL_sinf(actor->yaw_radians);
	float cosine = SDL_cosf(actor->yaw_radians);

	if (!can_leap(type) || actor->pace != ACTOR_PACE_RUN || !actor->moving || actor->straight || actor->wandering || actor->swimming || k >= actor->path_count
		|| actor->path_jump[k] == 0 || actor->path_leap[k] == 0 || actor->speed < LEAP_SPEED_SHARE * type->run_meters_per_second)
	{
		return false;
	}
	dx = actor->path[k][0] - actor->path[k - 1][0];
	dz = actor->path[k][1] - actor->path[k - 1][1];
	gap = SDL_sqrtf(dx * dx + dz * dz);
	to_x = actor->path[k - 1][0] + 0.5f * dx - actor->x;
	to_z = actor->path[k - 1][1] + 0.5f * dz - actor->z;
	*middle_out = to_x * sine + to_z * cosine;
	*half_out = 0.5f * gap;
	leap_reach(actors, actor, actor->speed, actor->y, actor->path_jump_height[k], actor->path_jump_over[k], off_out, flight_out);
	return SDL_fabsf(to_x * cosine - to_z * sine) < LEAP_ASIDE_METERS && SDL_fabsf(wrap_angle(SDL_atan2f(dx, dz) - actor->yaw_radians)) < LEAP_LINE_RADIANS
		&& *middle_out - *half_out >= *off_out - LEAP_SLACK_METERS;
}

// Whether it is on its way to a leap (no slowing down)
static bool leap_ahead(const actors_t *actors, const actor_t *actor)
{
	float middle;
	float off;
	float flight;
	float half;

	return leap_place(actors, actor, &middle, &off, &flight, &half);
}

// The same with no way to go by, wandering: what one ray ahead meets
static bool leap_by_eye(actors_t *actors, const actor_t *actor, float *middle_out, float *off_out, float *flight_out, float *half_out,
	float *landing_height_out, float *top_out)
{
	const actor_type_t *type = &actors->types[actor->type];
	float direction_x = SDL_sinf(actor->yaw_radians);
	float direction_z = SDL_cosf(actor->yaw_radians);
	float height = low_ray_meters(type);
	float far_x;
	float far_z;
	float reach;
	physics_cast_t hit;

	if (!can_leap(type) || actor->pace == ACTOR_PACE_WALK || actors->physics == NULL || actors->look_terrain == NULL
		|| actor->speed < LEAP_SPEED_SHARE * type->run_meters_per_second)
	{
		return false;
	}
	// (asked to: over nothing, as if a log lay in the middle of the arc)
	if (actor->leap_asked)
	{
		float level = actor->y;

		leap_reach(actors, actor, actor->speed, level, level, level + LEAP_ASKED_METERS, off_out, flight_out);
		far_x = actor->x + direction_x * (*off_out + *flight_out);
		far_z = actor->z + direction_z * (*off_out + *flight_out);
		*landing_height_out = terrain_sample_height_meters(actors->look_terrain, far_x, far_z);
		*top_out = SDL_max(level, *landing_height_out) + LEAP_ASKED_METERS;
		leap_reach(actors, actor, actor->speed, level, *landing_height_out, *top_out, off_out, flight_out);
		*middle_out = *off_out + 0.5f * *flight_out;
		*half_out = 0.1f;
		if (SDL_fabsf(*landing_height_out - level) <= type->leap_over_meters
			&& actors_heading_reach(actors, actor->id, actor->yaw_radians, *off_out + *flight_out + type->run_cycle_meters, true) >= *off_out + *flight_out)
		{
			return true;
		}
	}
	leap_reach(actors, actor, actor->speed, 0.0f, 0.0f, type->leap_over_meters, off_out, flight_out);
	reach = *off_out + 0.5f * (*flight_out + type->run_cycle_meters);
	far_x = actor->x + direction_x * reach;
	far_z = actor->z + direction_z * reach;
	{
		float from[3] = { actor->x, actor->y + height, actor->z };
		float to[3] = { far_x, terrain_sample_height_meters(actors->look_terrain, far_x, far_z) + height, far_z };

		if (!physics_cast_segment(actors->physics, from, to, &hit) || hit.body < 0
			|| !leap_seen(actors, actor, actor->yaw_radians, reach * hit.fraction, 0.0f, false, middle_out, half_out, landing_height_out, top_out))
		{
			return false;
		}
	}
	leap_reach(actors, actor, actor->speed, actor->y, *landing_height_out, *top_out, off_out, flight_out);
	// (down on free ground: the reach has its rays go on beyond it)
	return actors_heading_reach(actors, actor->id, actor->yaw_radians, *off_out + *flight_out + type->run_cycle_meters, true) >= *off_out + *flight_out;
}

// Off on its leap, if its run's step is just there (the leap's clip goes on
// from the run's start) and its arc from here is the one nearest over what
// it leaps
static bool leap_due(actors_t *actors, actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	float middle;
	float off;
	float flight;
	float half;
	float landing_height = 0.0f;
	float top = 0.0f;

	if (type->run_action < 0 || actor->action != type->run_action || (actor->wandering && actors->physics != NULL && physics_busy(actors->physics)) || actor->action_seconds + actor->action_rate * seconds < action_length(model, actor->action)
		|| !(actor->wandering ? leap_by_eye(actors, actor, &middle, &off, &flight, &half, &landing_height, &top)
			: leap_place(actors, actor, &middle, &off, &flight, &half)) || SDL_fabsf(middle - off - 0.5f * flight) > 0.5f * type->run_cycle_meters
		|| off + flight < middle + half - LEAP_SLACK_METERS)
	{
		return false;
	}
	if (!actor->wandering)
	{
		actor->path_index++;
		landing_height = actor->path_jump_height[actor->path_index];
		top = actor->path_jump_over[actor->path_index];
	}
	actor->jump_phase = JUMP_OFF;
	actor->jump_seconds = 0.0f;
	actor->jump_replan = false;
	actor->leaping = true;
	actor->leap_asked = false;
	actor->jump_over = top;
	actor->jump_to[1] = landing_height;
	start_action(actors, actor, type->leap_actions[0]);
	// (its first pose is the run's: no fading)
	actor->previous_action = -1;
	actor->blend_left_seconds = 0.0f;
	return true;
}

// A jump done with, landed: its way goes on
static void jump_over_with(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const water_t *water)
{
	const actor_type_t *type = &actors->types[actor->type];

	actor->jump_phase = JUMP_NONE;
	if (actor->jump_replan)
	{
		actor->jump_replan = false;
		if (actor->moving && !plan_path(actors, actor, type, navigation, terrain, water, "landed, searching from here"))
		{
			path_failed(actors, actor, water);
		}
	}
	else if (!actor->wandering && actor->path_index < actor->path_count)
	{
		// (there: a waypoint as any other now, reached)
		actor->path_jump[actor->path_index] = 0;
		// (a leap ends well past it: on to the next)
		if (actor->leaping && actor->moving && actor->path_index + 1 < actor->path_count && actor->path_jump[actor->path_index + 1] == 0)
		{
			actor->path_index++;
		}
	}
	actor->leaping = false;
}

// Its leap on the run, never stopping: off (the run's pace, on its hind
// feet), over (its middle on the arc, level clip pitched evenly from how it
// leaves the ground to how it comes down), down and on into the run
static void leap_move(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const water_t *water, float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);
	navigation_agent_t agent = agent_of(type);
	float sine = SDL_sinf(actor->yaw_radians);
	float cosine = SDL_cosf(actor->yaw_radians);
	float pace = actor->speed / type->run_meters_per_second;

	actor->animation_held = true;
	if (actor->jump_phase == JUMP_OFF)
	{
		actor->x += sine * actor->speed * seconds;
		actor->z += cosine * actor->speed * seconds;
		place_on_ground(actors, actor, terrain, water, navigation, seconds);
		actor->ik_weight *= SDL_clamp(1.0f - actor->jump_seconds / JUMP_FEET_OFF_SECONDS, 0.0f, 1.0f);
		actor->action_rate = pace;
		if (actor->jump_seconds * pace < action_length(model, type->leap_actions[0]))
		{
			return;
		}
		{
			float over = SDL_max(actor->jump_over - SDL_max(actor->y, actor->jump_to[1]) - LEAP_FOLD_METERS, 0.0f);
			float from_height = actor->y + type->leap_start_center_meters * actor->scale;
			float to_height = actor->jump_to[1] + type->leap_land_center_meters * actor->scale;
			float top = SDL_max(from_height, to_height) + LEAP_OVER_METERS + over;
			float up_seconds = SDL_sqrtf(2.0f * (top - from_height) / JUMP_GRAVITY);
			float air = up_seconds + SDL_sqrtf(2.0f * (top - to_height) / JUMP_GRAVITY);
			float to_x = actor->x + sine * actor->speed * air;
			float to_z = actor->z + cosine * actor->speed * air;

			actor->jump_seconds -= action_length(model, type->leap_actions[0]) / pace;
			// (down on the ground as it is there, not at the way's point)
			actor->jump_to[1] = navigation_surface_height(navigation, terrain, &agent, to_x, to_z, actor->jump_to[1]);
			to_height = SDL_min(actor->jump_to[1] + type->leap_land_center_meters * actor->scale, top - 0.02f);
			actor->jump_air_seconds = up_seconds + SDL_sqrtf(2.0f * (top - to_height) / JUMP_GRAVITY);
			actor->jump_rise_speed = JUMP_GRAVITY * up_seconds;
			actor->jump_from[0] = actor->x;
			actor->jump_from[1] = from_height;
			actor->jump_from[2] = actor->z;
			actor->jump_to[0] = actor->x + sine * actor->speed * actor->jump_air_seconds;
			actor->jump_to[2] = actor->z + cosine * actor->speed * actor->jump_air_seconds;
		}
		actor->jump_phase = JUMP_AIR;
		start_action(actors, actor, type->leap_actions[1]);
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
	}
	if (actor->jump_phase == JUMP_AIR)
	{
		float t = SDL_min(actor->jump_seconds, actor->jump_air_seconds);
		float share = t / actor->jump_air_seconds;
		float middle = type->leap_center_meters * actor->scale;
		float ahead = type->leap_center_ahead_meters * actor->scale;
		float middle_up;
		float middle_ahead;

		actor->pitch_radians = degrees_to_radians(type->leap_takeoff_pitch_degrees
			+ (type->leap_landing_pitch_degrees - type->leap_takeoff_pitch_degrees) * share);
		middle_up = middle * SDL_cosf(actor->pitch_radians) + ahead * SDL_sinf(actor->pitch_radians);
		middle_ahead = -middle * SDL_sinf(actor->pitch_radians) + ahead * SDL_cosf(actor->pitch_radians);
		actor->x = actor->jump_from[0] + sine * (actor->speed * t + ahead - middle_ahead);
		actor->z = actor->jump_from[2] + cosine * (actor->speed * t + ahead - middle_ahead);
		actor->y = actor->jump_from[1] + actor->jump_rise_speed * t - 0.5f * JUMP_GRAVITY * t * t - middle_up;
		actor->ik_weight = 0.0f;
		compose_rotation(actor->yaw_radians - degrees_to_radians(type->front_degrees), actor->pitch_radians, 0.0f, actor->rotation);
		// (its clip spread over the flight, however long)
		actor->action_rate = 0.0f;
		actor->action_seconds = share * action_length(model, type->leap_actions[1]) * 0.999f;
		if (actor->jump_seconds < actor->jump_air_seconds)
		{
			return;
		}
		actor->jump_seconds -= actor->jump_air_seconds;
		actor->x = actor->jump_to[0];
		actor->y = actor->jump_to[1];
		actor->z = actor->jump_to[2];
		actor->center_ground = actor->jump_to[1];
		actor->pitch_radians = 0.0f;
		compose_rotation(actor->yaw_radians - degrees_to_radians(type->front_degrees), 0.0f, 0.0f, actor->rotation);
		actor->placed = false;
		actor->feet_known = false;
		actor->ground_samples_known = false;
		actor->progress_x = actor->x;
		actor->progress_z = actor->z;
		actor->stuck_seconds = 0.0f;
		actor->jump_phase = JUMP_LAND;
		actor->jump_phase_seconds = SDL_max(action_length(model, type->leap_actions[2]) / pace, 0.05f);
		start_action(actors, actor, type->leap_actions[2]);
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
		seconds = 0.0f;
	}
	// Down, and on
	{
		float step_x = sine * actor->speed * seconds;
		float step_z = cosine * actor->speed * seconds;

		if (seconds <= 0.0f || actor->wandering || step_passable(navigation, terrain, water, &agent, actor, step_x, step_z))
		{
			actor->x += step_x;
			actor->z += step_z;
		}
	}
	place_on_ground(actors, actor, terrain, water, navigation, seconds);
	actor->ik_weight *= SDL_clamp(actor->jump_seconds / actor->jump_phase_seconds, 0.0f, 1.0f);
	actor->action_rate = pace;
	if (actor->jump_seconds >= actor->jump_phase_seconds)
	{
		start_action(actors, actor, type->run_action);
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
		jump_over_with(actors, actor, navigation, terrain, water);
	}
}

// Its jump to its waypoint (one its path gets to by a jump: an edge it
// does not step, a terrace's): turned to face it on the spot, gathered
// (its "jump_start" clip's length), through the air on an arc that tops
// JUMP_OVER_METERS over the higher of its ends, falling as things fall,
// its body tilted by how it rises and falls round its middle, its feet
// let go of the ground (no IK); landed ("jump_land"), its feet taken up
// again as that plays, then on along its path. Without the clips it goes
// over as it walks. A path asked for while it is in the air is searched
// again from where it lands
static void jump_move(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	const actor_model_t *model = model_of(actors, actor);

	actor->turn_rate = 0.0f;
	actor->jump_seconds += seconds;
	if (actor->leaping)
	{
		leap_move(actors, actor, navigation, terrain, water, seconds);
		return;
	}
	if (actor->jump_phase == JUMP_TURN)
	{
		float turn = wrap_angle(SDL_atan2f(actor->jump_to[0] - actor->x, actor->jump_to[2] - actor->z) - actor->yaw_radians);

		actor->speed = 0.0f;
		actor->yaw_radians = wrap_angle(actor->yaw_radians + inertial_turn(actor, turn, degrees_to_radians(type->pivot_degrees_per_second),
			seconds));
		place_on_ground(actors, actor, terrain, water, navigation, seconds);
		choose_animation(actors, actor);
		if (SDL_fabsf(turn) < JUMP_FACE_RADIANS || actor->jump_seconds > JUMP_TURN_MOST_SECONDS)
		{
			actor->jump_phase = JUMP_OFF;
			actor->jump_seconds = 0.0f;
			actor->angular_speed = 0.0f;
			actor->jump_phase_seconds = type->jump_actions[0] >= 0 ? SDL_max(action_length(model, type->jump_actions[0]), 0.05f) : JUMP_OFF_SECONDS;
			if (type->jump_actions[0] >= 0)
			{
				start_action(actors, actor, type->jump_actions[0]);
			}
		}
		return;
	}
	if (actor->jump_phase == JUMP_OFF)
	{
		place_on_ground(actors, actor, terrain, water, navigation, seconds);
		if (type->jump_actions[0] >= 0)
		{
			actor->animation_held = true;
			actor->ik_weight *= SDL_clamp(1.0f - actor->jump_seconds / JUMP_FEET_OFF_SECONDS, 0.0f, 1.0f);
		}
		else
		{
			choose_animation(actors, actor);
		}
		if (actor->jump_seconds >= actor->jump_phase_seconds)
		{
			// (its body's middle goes the arc: from where the gathering
			// leaves it to where the landing takes it up)
			float from_height = actor->y + type->jump_start_center_meters * actor->scale;
			float to_height = actor->jump_to[1] + type->jump_land_center_meters * actor->scale;
			// (over what stands between, its legs folded, if that is higher)
			float over = actor->jump_over - SDL_max(actor->y, actor->jump_to[1]);
			float top = SDL_max(from_height, to_height) + SDL_max(JUMP_OVER_METERS, over + LEAP_OVER_METERS - LEAP_FOLD_METERS);
			float up_seconds = SDL_sqrtf(2.0f * (top - from_height) / JUMP_GRAVITY);
			float down_seconds = SDL_sqrtf(2.0f * (top - to_height) / JUMP_GRAVITY);

			actor->jump_from[0] = actor->x;
			actor->jump_from[1] = from_height;
			actor->jump_from[2] = actor->z;
			actor->jump_rise_speed = JUMP_GRAVITY * up_seconds;
			actor->jump_air_seconds = SDL_max(up_seconds + down_seconds, 0.1f);
			actor->jump_phase = JUMP_AIR;
			actor->jump_seconds = 0.0f;
			if (type->jump_actions[1] >= 0)
			{
				start_action(actors, actor, type->jump_actions[1]);
				// (its clips meet: the last pose of the one, pitched, is
				// the other's; faded, it would be pitched twice)
				actor->blend_left_seconds = 0.0f;
				actor->previous_action = -1;
			}
			if (path_logged(actors, actor))
			{
				SDL_Log("Actor %u (%s): jumps from (%.2f, %.2f, height %.2f) to (%.2f, %.2f, height %.2f), %.2f s in the air", actor->id, type->name,
					(double)actor->x, (double)actor->z, (double)actor->y, (double)actor->jump_to[0], (double)actor->jump_to[2], (double)actor->jump_to[1],
					(double)actor->jump_air_seconds);
			}
		}
		return;
	}
	if (actor->jump_phase == JUMP_AIR)
	{
		float t = SDL_min(actor->jump_seconds, actor->jump_air_seconds);
		float share = t / actor->jump_air_seconds;
		float across_x = actor->jump_to[0] - actor->jump_from[0];
		float across_z = actor->jump_to[2] - actor->jump_from[2];
		float across_speed = SDL_sqrtf(across_x * across_x + across_z * across_z) / actor->jump_air_seconds;
		// (nose up as the gathering left it, down to how the landing takes
		// it up, evenly: as it stops rising and falls. Without the clips:
		// eased into)
		float pitch = degrees_to_radians(type->jump_takeoff_pitch_degrees
			+ (type->jump_landing_pitch_degrees - type->jump_takeoff_pitch_degrees) * share);
		float middle = type->jump_center_meters * actor->scale;
		float ahead = type->jump_center_ahead_meters * actor->scale;
		float middle_up;
		float middle_ahead;

		actor->pitch_radians = type->jump_actions[1] >= 0 ? pitch : actor->pitch_radians + (pitch - actor->pitch_radians) * SDL_min(12.0f * seconds, 1.0f);
		// (the model turns round its root: its middle, so far up and ahead
		// of the root, is kept on the arc; nose up takes the middle back)
		middle_up = middle * SDL_cosf(actor->pitch_radians) + ahead * SDL_sinf(actor->pitch_radians);
		middle_ahead = -middle * SDL_sinf(actor->pitch_radians) + ahead * SDL_cosf(actor->pitch_radians);
		actor->x = actor->jump_from[0] + across_x * share + SDL_sinf(actor->yaw_radians) * (ahead - middle_ahead);
		actor->z = actor->jump_from[2] + across_z * share + SDL_cosf(actor->yaw_radians) * (ahead - middle_ahead);
		actor->y = actor->jump_from[1] + actor->jump_rise_speed * t - 0.5f * JUMP_GRAVITY * t * t - middle_up;
		actor->speed = across_speed;
		actor->ik_weight = 0.0f;
		compose_rotation(actor->yaw_radians - degrees_to_radians(type->front_degrees), actor->pitch_radians, 0.0f, actor->rotation);
		if (type->jump_actions[1] >= 0)
		{
			actor->animation_held = true;
		}
		else
		{
			choose_animation(actors, actor);
		}
		if (actor->jump_seconds >= actor->jump_air_seconds)
		{
			actor->x = actor->jump_to[0];
			actor->y = actor->jump_to[1];
			actor->z = actor->jump_to[2];
			actor->center_ground = actor->jump_to[1];
			actor->pitch_radians = 0.0f;
			// (level at once, as "jump_land" has it: its pitch is in the
			// clip; and its feet on the ground here, not where it left it)
			compose_rotation(actor->yaw_radians - degrees_to_radians(type->front_degrees), 0.0f, 0.0f, actor->rotation);
			actor->feet_known = false;
			actor->ground_samples_known = false;
			actor->speed = 0.0f;
			actor->progress_x = actor->x;
			actor->progress_z = actor->z;
			actor->stuck_seconds = 0.0f;
			actor->jump_phase = JUMP_LAND;
			actor->jump_seconds = 0.0f;
			actor->jump_phase_seconds = type->jump_actions[2] >= 0 ? SDL_max(action_length(model, type->jump_actions[2]), 0.05f) : JUMP_LAND_SECONDS;
			if (type->jump_actions[2] >= 0)
			{
				start_action(actors, actor, type->jump_actions[2]);
				if (type->jump_actions[1] >= 0)
				{
					actor->blend_left_seconds = 0.0f;
					actor->previous_action = -1;
				}
			}
		}
		return;
	}
	// Landed: its feet onto the ground again as it settles
	place_on_ground(actors, actor, terrain, water, navigation, seconds);
	actor->ik_weight *= SDL_clamp(actor->jump_seconds / actor->jump_phase_seconds, 0.0f, 1.0f);
	if (type->jump_actions[2] >= 0)
	{
		actor->animation_held = true;
	}
	else
	{
		choose_animation(actors, actor);
	}
	if (actor->jump_seconds >= actor->jump_phase_seconds)
	{
		jump_over_with(actors, actor, navigation, terrain, water);
	}
}

static void move_actor(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	navigation_agent_t agent = agent_of(type);
	float map_meters = (float)terrain->size * terrain->cell_size_meters;
	float depth = 0.0f;
	float current_x = 0.0f;
	float current_z = 0.0f;
	float wanted_speed = 0.0f;
	float yaw_before = actor->yaw_radians;
	float x_before = actor->x;
	float z_before = actor->z;
	bool turning_about = false;

	// A step between standing and walking under way: its clip moves it
	actor->animation_held = false;
	actor->start_held = false;
	if (actor->gait >= 0 && seconds > 0.0f)
	{
		gait_move(actors, actor, seconds);
		actor->turn_rate = 0.0f;
		place_on_ground(actors, actor, terrain, water, navigation, seconds);
		return;
	}
	// Its jump: begun where its path's next waypoint is one it gets to by
	// a jump (it stands where it leaves the ground: the waypoint before);
	// under way, nothing else; not yet off the ground and stopped: let be
	if (seconds > 0.0f && (actor->jump_phase == JUMP_TURN || (actor->jump_phase == JUMP_OFF && !actor->leaping)) && !actor->moving && !actor->wandering)
	{
		actor->jump_phase = JUMP_NONE;
	}
	if (seconds > 0.0f && (actor->jump_phase != JUMP_NONE || leap_due(actors, actor, navigation, terrain, seconds) || jump_due(actor)))
	{
		jump_move(actors, actor, navigation, terrain, water, seconds);
		return;
	}
	if (water != NULL && !water_sample(water, actor->x, actor->z, &depth, &current_x, &current_z))
	{
		depth = current_x = current_z = 0.0f;
	}
	// Waiting in the water: every second it tries again; out of it, it
	// tries a last time and gives up if that fails too
	if (actor->waiting && seconds > 0.0f && (actor->wait_seconds -= seconds) <= 0.0f)
	{
		actor->wait_seconds = 1.0f;
		actor->replans = 0;
		actor->stuck_seconds = 0.0f;
		actor->progress_x = actor->x;
		actor->progress_z = actor->z;
		if (plan_path_logged(actors, actor, type, navigation, terrain, water, "waiting in the water, trying again", true))
		{
			actor->waiting = false;
		}
		else if (water_depth_at(water, actor->x, actor->z) <= 0.05f)
		{
			if (path_logged(actors, actor))
			{
				SDL_Log("Actor %u (%s): out of the water and still no way: gives up", actor->id, type->name);
			}
			actor->waiting = false;
			push_event(actors, ACTOR_EVENT_NO_PATH, actor);
		}
	}
	// Wandering: its own frame (no path, no goal), then on the ground
	if (actor->wandering && seconds > 0.0f && !is_dying(actors, actor))
	{
		wander_move(actors, actor, navigation, terrain, seconds);
		{
			float turned = wrap_angle(actor->yaw_radians - yaw_before) / seconds;
			float ease = SDL_fabsf(turned) < SDL_fabsf(actor->turn_rate) ? 20.0f : 8.0f;

			actor->turn_rate += (turned - actor->turn_rate) * SDL_min(seconds * ease, 1.0f);
		}
		place_on_ground(actors, actor, terrain, water, navigation, seconds);
		choose_animation(actors, actor);
		return;
	}
	// Something hit it or fell across its way (the physics says so): it
	// searches again from where it is, now
	if (actor->moving && actor->path_dirty && actor->straight)
	{
		actor->path_dirty = false;
	}
	if (actor->moving && actor->path_dirty)
	{
		actor->path_dirty = false;
		if (!plan_path(actors, actor, type, navigation, terrain, water, "path marked dirty, searching again"))
		{
			path_failed(actors, actor, water);
		}
	}
	if (actor->moving && seconds > 0.0f && !actor->straight)
	{
		actor->look_seconds -= seconds;
		if (actor->look_seconds <= 0.0f)
		{
			actor->look_seconds = LOOK_SECONDS;
			if (!look_ahead(actors, actor, navigation, terrain, water))
			{
				path_failed(actors, actor, water);
			}
		}
	}
	// Off from standing by its walk's start; nearing an exact goal, its
	// stop planned and begun (people's steps)
	if (actor->moving && seconds > 0.0f && actor->straight && (gait_start(actors, actor) || gait_plan_stop(actors, actor)))
	{
		actor->turn_rate = 0.0f;
		place_on_ground(actors, actor, terrain, water, navigation, seconds);
		return;
	}
	if (actor->moving && seconds > 0.0f)
	{
		float target_x = actor->path[actor->path_index][0];
		float target_z = actor->path[actor->path_index][1];
		float dx = target_x - actor->x;
		float dz = target_z - actor->z;
		float distance = SDL_sqrtf(dx * dx + dz * dz);
		bool last = actor->path_index == actor->path_count - 1;

		// (an exact walk's last few centimeters: a shuffle onto the spot,
		// whichever way it faces, nothing in its way so near)
		if (last && actor->arrive_meters > 0.0f && distance < EXACT_SHUFFLE_METERS && distance > actor->arrive_meters)
		{
			float shuffle = SDL_min(distance, EXACT_SHUFFLE_SPEED * seconds);

			actor->x += dx / distance * shuffle;
			actor->z += dz / distance * shuffle;
			actor->speed = 0.0f;
			// (its feet shuffling, if it has that)
			if (type->gait_actions[ACTOR_GAIT_SHUFFLE] >= 0)
			{
				start_action(actors, actor, type->gait_actions[ACTOR_GAIT_SHUFFLE]);
				actor->animation_held = true;
			}
			distance -= shuffle;
			actor->progress_x = actor->x;
			actor->progress_z = actor->z;
			actor->stuck_seconds = 0.0f;
		}
		// (a straight walker's waypoints are its mind's spots, a door's
		// before it: reached close, or it cuts the corner into the jamb)
		// (a corner left short of it only where the way on is straight from
		// here: not over the edge of what it goes round)
		// (where it leaves the ground for a jump: stood on, as close)
		// (keeping to the rectangles: a corner is cut only where the way
		// on from here is over them, else walked onto: a step of its)
		if (distance < (last ? (actor->arrive_meters > 0.0f ? actor->arrive_meters : ARRIVE_METERS)
			: (actor->straight || actor->path_jump[actor->path_index + 1] != 0 ? STRAIGHT_WAYPOINT_METERS : WAYPOINT_METERS))
			&& (last || actor->straight
				|| distance < SDL_max(MESH_WAYPOINT_METERS, actor->speed * seconds)
				|| corner_cut_passable(actors, actor, navigation, terrain, water)))
		{
			if (!last)
			{
				actor->path_index++;
			}
			else if (actor->path_complete)
			{
				stop_moving(actor);
				push_event(actors, actor->path_partial ? ACTOR_EVENT_GOT_NEAR : ACTOR_EVENT_ARRIVED, actor);
				// (an exact walk's end: turned its way at once, no stop
				// between)
				if (actor->arrive_meters > 0.0f && actor->arrive_face)
				{
					actor->facing = true;
					actor->face_x = actor->x + SDL_sinf(actor->arrive_yaw) * 2.0f;
					actor->face_z = actor->z + SDL_cosf(actor->arrive_yaw) * 2.0f;
				}
			}
			else if (!plan_path(actors, actor, type, navigation, terrain, water, "end of a long path, searching on"))
			{
				path_failed(actors, actor, water);
			}
		}
		// (on where it leaves the ground: its jump, not a step more)
		if (jump_due(actor))
		{
			jump_move(actors, actor, navigation, terrain, water, seconds);
			return;
		}
	}
	if (actor->moving && seconds > 0.0f)
	{
		float target_x = actor->path[actor->path_index][0];
		float target_z = actor->path[actor->path_index][1];
		float heading;
		float turn;
		// (on a path: quicker the slower it goes, its pivot standing)
		float most = (actor->straight || actor->swimming ? degrees_to_radians(type->turn_degrees_per_second)
			: path_turn_radians_per_second(type, actor->speed)) * seconds;
		bool steered_off = false;
		bool turn_refused = false;
		bool creep_ahead = false;
		bool coming_up;

		// (not walking straight: round the corners, a point ahead)
		if (!actor->straight)
		{
			steer_point(actors, actor, navigation, terrain, water, seconds, &target_x, &target_z);
		}
		heading = SDL_atan2f(target_x - actor->x, target_z - actor->z);
		// (its nose at something and the end of its walk right there, a
		// feeder's: that is as near as it gets; no steps on and back)
		coming_up = type->whole_body && actor->straight && actor->arrive_meters <= 0.0f && actor->backing_meters <= 0.0f
			&& actor->path_index == actor->path_count - 1 && SDL_fabsf(wrap_angle(heading - actor->yaw_radians)) < NOSE_THERE_RADIANS
			&& (target_x - actor->x) * (target_x - actor->x) + (target_z - actor->z) * (target_z - actor->z)
				< (nose_meters(actors, actor) + STEER_STEP_METERS) * (nose_meters(actors, actor) + STEER_STEP_METERS);
		if (coming_up && (actor->room_meters < NOSE_THERE_METERS
			|| straight_actor_ahead(actors, actor, SDL_sinf(actor->yaw_radians) * 0.05f, SDL_cosf(actor->yaw_radians) * 0.05f)))
		{
			actor->speed = 0.0f;
			stop_moving(actor);
			push_event(actors, ACTOR_EVENT_ARRIVED, actor);
			heading = actor->yaw_radians;
		}
		// Walking straight, its nose against something and its way round
		// behind it: it backs out clear first (straight, no turning), then
		// turns; not if something (a body, another) is behind it too
		if (actor->straight && actor->arrive_meters <= 0.0f && !actor->swimming && actor->backing_meters <= 0.0f && actor->straight_free_meters <= 0.0f
			&& SDL_fabsf(wrap_angle(heading - actor->yaw_radians)) > BACK_TURN_RADIANS
			&& straight_blocked(actors, actor, SDL_sinf(actor->yaw_radians) * BACK_NOSE_METERS, SDL_cosf(actor->yaw_radians) * BACK_NOSE_METERS)
			&& !straight_blocked(actors, actor, -SDL_sinf(actor->yaw_radians) * 0.3f, -SDL_cosf(actor->yaw_radians) * 0.3f)
			&& !straight_actor_ahead(actors, actor, -SDL_sinf(actor->yaw_radians) * 0.3f, -SDL_cosf(actor->yaw_radians) * 0.3f))
		{
			actor->backing_meters = BACK_MOST_METERS;
			if (path_logged(actors, actor))
			{
				SDL_Log("Actor %u (%s): backing out at (%.2f, %.2f), its way %.0f degrees round", actor->id, type->name, (double)actor->x, (double)actor->z,
					(double)(SDL_fabsf(wrap_angle(heading - actor->yaw_radians)) * 57.29578f));
			}
		}
		if (actor->backing_meters > 0.0f)
		{
			float left = wrap_angle(heading - actor->yaw_radians);

			// (clear now, or something behind: done, it turns; a whole
			// body: as soon as it has the room to turn its way)
			if ((type->whole_body ? actor->backing_meters < BACK_MOST_METERS - BACK_LEAST_METERS && turn_free(actors, actor, SDL_clamp(left, -BACK_ROOM_RADIANS, BACK_ROOM_RADIANS))
				: !straight_blocked(actors, actor, SDL_sinf(actor->yaw_radians) * BACK_CLEAR_METERS, SDL_cosf(actor->yaw_radians) * BACK_CLEAR_METERS))
				|| straight_blocked(actors, actor, -SDL_sinf(actor->yaw_radians) * 0.2f, -SDL_cosf(actor->yaw_radians) * 0.2f)
				|| straight_actor_ahead(actors, actor, -SDL_sinf(actor->yaw_radians) * 0.2f, -SDL_cosf(actor->yaw_radians) * 0.2f))
			{
				actor->backing_meters = 0.0f;
			}
		}
		// Walking straight: round what is in its way (the nearest free
		// heading); nothing free: it waits for the others in the way a
		// while, a body all round ends the walk (there, if near its end)
		if (actor->backing_meters > 0.0f)
		{
			// (a whole body: on its curve already)
			heading = type->whole_body ? heading : actor->yaw_radians;
			most = type->whole_body ? BACK_CURVE_RADIANS * SDL_fabsf(actor->speed) * seconds : most;
		}
		// (its end right ahead: on to it, what is there is what it goes to)
		else if (actor->straight && actor->straight_free_meters <= 0.0f && !actor->swimming && !coming_up)
		{
			bool all_bodies = false;
			float steered = heading;

			if (!steer(actors, actor, heading, seconds, &steered, &all_bodies))
			{
				float dx = actor->goal_x - actor->x;
				float dz = actor->goal_z - actor->z;
				bool near_end = actor->path_index == actor->path_count - 1 && dx * dx + dz * dz < STRAIGHT_NEAR_END_METERS * STRAIGHT_NEAR_END_METERS;

				actor->crowd_seconds = all_bodies ? CROWD_WAIT_SECONDS + 1.0f : actor->crowd_seconds + seconds;
				if (near_end || actor->crowd_seconds > CROWD_WAIT_SECONDS)
				{
					if (path_logged(actors, actor))
					{
						SDL_Log("Actor %u (%s): its straight walk stopped at (%.2f, %.2f): %s all round, %.1f m from its end", actor->id, type->name,
							(double)actor->x, (double)actor->z, all_bodies ? "bodies" : "others", (double)SDL_sqrtf(dx * dx + dz * dz));
					}
					actor->speed = 0.0f;
					stop_moving(actor);
					push_event(actors, near_end ? ACTOR_EVENT_ARRIVED : ACTOR_EVENT_NO_PATH, actor);
					// (bodies all round where it set out from: caught in
					// something, a hen in a trough; the third time in a row
					// its next walk goes out free a little)
					if (all_bodies && !near_end && SDL_fabsf(actor->x - actor->progress_x) + SDL_fabsf(actor->z - actor->progress_z) < 0.05f
						&& ++actor->straight_blocks >= 3)
					{
						actor->straight_blocks = 0;
						actor->straight_free_meters = 0.6f;
					}
				}
				heading = actor->yaw_radians;
				steered_off = true;
			}
			else
			{
				actor->crowd_seconds = 0.0f;
				heading = steered;
			}
		}
		turn = wrap_angle(heading - actor->yaw_radians);
		// (on a path, its way far round: turning about, which is not being
		// stuck)
		turning_about = !actor->straight && SDL_fabsf(turn) > STUCK_TURN_RADIANS;
		{
			float new_yaw = wrap_angle(actor->yaw_radians + inertial_turn(actor, turn, SDL_max(most / seconds, 1e-3f), seconds));

			// (walking straight: a turn its body does not fit through is not
			// made; it goes on ahead to make room if it can (out of a door's
			// jambs), else backs out (its nose at a rack))
			if (actor->straight && !actor->swimming && actor->straight_free_meters <= 0.0f && new_yaw != actor->yaw_radians && big_body(actors, actor)
				&& turn_does_not_fit(actors, actor, new_yaw))
			{
				turn_refused = true;
				creep_ahead = !straight_blocked(actors, actor, SDL_sinf(actor->yaw_radians) * 0.3f, SDL_cosf(actor->yaw_radians) * 0.3f)
					&& !straight_actor_ahead(actors, actor, SDL_sinf(actor->yaw_radians) * 0.3f, SDL_cosf(actor->yaw_radians) * 0.3f);
				if (!creep_ahead && actor->backing_meters <= 0.0f
					&& !straight_blocked(actors, actor, -SDL_sinf(actor->yaw_radians) * 0.3f, -SDL_cosf(actor->yaw_radians) * 0.3f)
					&& !straight_actor_ahead(actors, actor, -SDL_sinf(actor->yaw_radians) * 0.3f, -SDL_cosf(actor->yaw_radians) * 0.3f))
				{
					actor->backing_meters = BACK_MOST_METERS * 0.5f;
				}
				new_yaw = actor->yaw_radians;
				actor->angular_speed = 0.0f;
			}
			actor->yaw_radians = new_yaw;
		}
		if (SDL_getenv("POTOP_DEBUG_ACTOR") != NULL && (uint32_t)SDL_atoi(SDL_getenv("POTOP_DEBUG_ACTOR")) == actor->id)
		{
			SDL_Log("DBG %u at (%.2f, %.2f, height %.2f) yaw %.0f heading %.0f speed %.2f backing %.2f crowd %.1f steered_off %d", actor->id, (double)actor->x, (double)actor->z, (double)actor->y,
				(double)(actor->yaw_radians * 57.3f), (double)(heading * 57.3f), (double)actor->speed, (double)actor->backing_meters, (double)actor->crowd_seconds, steered_off ? 1 : 0);
		}
		// Facing away, it turns before it goes; or, walking straight,
		// keeps some of its walk and goes round in an arc (turn_walk_fraction)
		wanted_speed = steered_off || !actor->moving ? 0.0f : SDL_max(SDL_cosf(turn), 0.0f);
		// (to be off by its walk's start: still till it faces the way)
		if (actor->start_held)
		{
			wanted_speed = 0.0f;
			actor->start_held_seconds += seconds;
		}
		if (actor->backing_meters > 0.0f)
		{
			wanted_speed = -BACK_SPEED_SHARE;
		}
		else if (turn_refused && creep_ahead)
		{
			// (room to turn ahead of it: on a little first)
			wanted_speed = SDL_max(wanted_speed, BACK_SPEED_SHARE);
		}
		if (actor->moving && !steered_off && actor->backing_meters <= 0.0f && actor->straight && !actor->swimming && type->turn_walk_fraction > 0.0f
			&& wanted_speed < type->turn_walk_fraction)
		{
			float dx = target_x - actor->x;
			float dz = target_z - actor->z;
			// (round in a circle of the walk over the turning speed: the goal
			// out of it, or it goes round it for ever)
			float turning = degrees_to_radians(type->turn_degrees_per_second);
			float arc = SDL_min(type->turn_walk_fraction, SDL_sqrtf(dx * dx + dz * dz) * turning * 0.5f / type->walk_meters_per_second);

			if (arc > wanted_speed)
			{
				float step = arc * type->walk_meters_per_second * seconds;
				float step_x = SDL_sinf(actor->yaw_radians) * step;
				float step_z = SDL_cosf(actor->yaw_radians) * step;

				// (its first step blocked: it turns on the spot, as before)
				if (actor->straight_free_meters > 0.0f
					|| (!straight_blocked(actors, actor, step_x, step_z) && !straight_actor_ahead(actors, actor, step_x, step_z)))
				{
					wanted_speed = arc;
				}
			}
		}
		if (actor->swimming)
		{
			wanted_speed *= type->swim_meters_per_second;
		}
		else
		{
			float ahead_x = actor->x + SDL_sinf(actor->yaw_radians) * 0.5f;
			float ahead_z = actor->z + SDL_cosf(actor->yaw_radians) * 0.5f;
			float rise = (navigation_surface_height(navigation, terrain, &agent, ahead_x, ahead_z, actor->y)
				- navigation_surface_height(navigation, terrain, &agent, actor->x, actor->z, actor->y)) / 0.5f;

			wanted_speed *= pace_speed(type, actor->pace);
			// Uphill is slow going, wading too
			wanted_speed /= 1.0f + 2.0f * SDL_max(rise, 0.0f);
			if (depth > type->wade_depth_meters)
			{
				wanted_speed *= 0.6f;
			}
			// On a path: no faster than it can turn onto the point it steers
			// for, round the circle that takes it there from the way it faces
			// (its radius the point's distance over twice the sine of how far
			// round the point is). A point inside its turning circle at its
			// pace it went round and round (a running cow, 6 m wide, for a
			// minute): it slows to where the turn fits
			if (!actor->straight && wanted_speed > 0.0f)
			{
				float to_x = target_x - actor->x;
				float to_z = target_z - actor->z;
				float off = SDL_fabsf(wrap_angle(SDL_atan2f(to_x, to_z) - actor->yaw_radians));
				float sine = SDL_sinf(SDL_min(off, MATH3D_PI * 0.5f));

				if (sine > 1e-3f)
				{
					wanted_speed = SDL_min(wanted_speed, arc_speed(type, SDL_sqrtf(to_x * to_x + to_z * to_z) / (2.0f * sine)));
				}
				// (and only where its body has the room for that circle's
				// arc: on a terrace two meters wide the arc swings it out
				// over the stairs, into the balustrade; no room: it turns
				// on the spot till the point is ahead, then goes straight)
				actor->arc_seconds -= seconds;
				if (actor->arc_seconds <= 0.0f)
				{
					actor->arc_seconds = ARC_SECONDS;
					actor->arc_clear = off <= ARC_FREE_RADIANS || turn_arc_clear(actor, navigation, terrain, water, &agent, target_x, target_z);
				}
				if (off > ARC_FREE_RADIANS && !actor->arc_clear)
				{
					wanted_speed = 0.0f;
				}
				// (to where it leaves the ground for a jump: all but still
				// there, it gathers itself)
				// (leapt on the run: not slowing down for it)
				if (actor->path_index + 1 < actor->path_count && actor->path_jump[actor->path_index + 1] != 0 && !leap_ahead(actors, actor)
					&& target_x == actor->path[actor->path_index][0] && target_z == actor->path[actor->path_index][1])
				{
					wanted_speed = SDL_min(wanted_speed, SDL_sqrtf(2.0f * type->acceleration * SDL_sqrtf(to_x * to_x + to_z * to_z)) + 0.15f);
				}
				// (to a corner of its way, not a point ahead past it: no
				// faster there than the corner's turn is made at, slowing
				// down for it as it comes, not past it and back)
				if (wanted_speed > 0.0f)
				{
					float next_x;
					float next_z;

					if (next_corner(actor, target_x, target_z, &next_x, &next_z))
					{
						float distance = SDL_sqrtf(to_x * to_x + to_z * to_z);
						float corner = SDL_fabsf(wrap_angle(SDL_atan2f(next_x - target_x, next_z - target_z) - SDL_atan2f(to_x, to_z)));
						float cosine = SDL_cosf(SDL_min(corner, MATH3D_PI) * 0.5f);
						// (the circle that rounds the corner no further off
						// it than the slack)
						float radius = cosine > 1e-3f ? CORNER_SLACK_METERS / (1.0f / cosine - 1.0f + 1e-6f) : 0.0f;
						float pace = arc_speed(type, radius);

						wanted_speed = SDL_min(wanted_speed, SDL_sqrtf(pace * pace + 2.0f * type->acceleration * distance));
					}
				}
			}
		}
		if (actor->straight && !actor->swimming)
		{
			wanted_speed = room_speed(actors, actor, wanted_speed, seconds);
		}
		// Do not overshoot the goal
		if (actor->path_index == actor->path_count - 1 && actor->path_complete)
		{
			// (the path's end, not the point it steers for)
			float dx = actor->path[actor->path_index][0] - actor->x;
			float dz = actor->path[actor->path_index][1] - actor->z;

			// (to end exactly: at its pace to the last few centimeters, then
			// a shuffle onto it; turned to it on the spot first when it is
			// not ahead, not round and round it)
			// Not an exact end: slowing down as it can (half its braking:
			// room to spare), all but still at the arrival, so its feet do
			// not step on in place after it stops
			if (actor->arrive_meters <= 0.0f)
			{
				float left = SDL_max(SDL_sqrtf(dx * dx + dz * dz) - ARRIVE_METERS, 0.0f);

				wanted_speed = SDL_min(wanted_speed, SDL_sqrtf(2.0f * type->acceleration * left) + 0.08f);
			}
			else
			{
				float off = SDL_fabsf(wrap_angle(SDL_atan2f(dx, dz) - actor->yaw_radians));

				float circle = SDL_max(actor->speed, walk_pace(actors, actor) * 0.5f) / SDL_max(degrees_to_radians(type->turn_degrees_per_second), 0.1f);

				// (the goal too near and too far round for its turning circle
				// at this pace: it would go round and round it)
				if (off > 1.0f && SDL_sqrtf(dx * dx + dz * dz) < 2.2f * circle + 0.2f && SDL_sqrtf(dx * dx + dz * dz) >= EXACT_SHUFFLE_METERS)
				{
					wanted_speed = 0.0f;
				}
				if (off > 0.7f && SDL_sqrtf(dx * dx + dz * dz) < 0.6f && SDL_sqrtf(dx * dx + dz * dz) >= EXACT_SHUFFLE_METERS
					&& type->gait_actions[ACTOR_GAIT_STOP_LEFT] < 0)
				{
					wanted_speed = 0.0f;
				}
			}
		}
	}
	// A one-shot of its own playing (eating, getting up, lying down, a
	// flinch): it does not go meanwhile, or it slid a meter eating; it goes
	// once that is over (choose_animation lets such a clip play out)
	if (actor->action >= 0 && !walking_action(type, actor->action) && !is_dying(actors, actor)
		&& (model_of(actors, actor)->actions[actor->action].flags & ACTOR_ACTION_LOOP) == 0 && actor->backing_meters <= 0.0f)
	{
		wanted_speed = 0.0f;
	}
	// Speed up and slow down gently
	if (actor->speed < wanted_speed)
	{
		actor->speed = SDL_min(actor->speed + type->acceleration * seconds, wanted_speed);
	}
	else
	{
		actor->speed = SDL_max(actor->speed - 2.0f * type->acceleration * seconds, wanted_speed);
	}
	if (seconds > 0.0f)
	{
		float step_x = SDL_sinf(actor->yaw_radians) * actor->speed * seconds;
		float step_z = SDL_cosf(actor->yaw_radians) * actor->speed * seconds;
		// Running water carries it, more the deeper it is
		float carried = SDL_clamp(depth / type->swim_depth_meters, 0.0f, 1.0f);

		// Walking straight, nothing searched: a body just ahead (a fence,
		// a feeder: their shapes, not the path finding's meter grid, far
		// too coarse for a hen) stops it, the walk over: there if that is
		// near the end of it, else it found no way (the mind picks another)
		bool by_body = false;

		// (backing out: so much less left of it)
		if (actor->backing_meters > 0.0f)
		{
			actor->backing_meters -= SDL_sqrtf(step_x * step_x + step_z * step_z);
		}
		// (caught: out free for a while; see actor_t.straight_blocks)
		if (actor->straight && actor->straight_free_meters > 0.0f)
		{
			actor->straight_free_meters -= SDL_sqrtf(step_x * step_x + step_z * step_z);
		}
		else if (actor->straight && actor->moving && (step_x != 0.0f || step_z != 0.0f)
			&& ((by_body = straight_blocked(actors, actor, step_x, step_z)) || straight_actor_ahead(actors, actor, step_x, step_z)))
		{
			// (the way it faces still blocked, turning to a free one: it
			// holds still till it faces that)
			step_x = 0.0f;
			step_z = 0.0f;
			actor->speed = 0.0f;
		}
		else if (actor->straight && actor->moving && (step_x != 0.0f || step_z != 0.0f))
		{
			actor->straight_blocks = 0;
		}
		// On its path, not where the path finding says it cannot be: a turn
		// wider than the way (running round a stair's top) is not made
		// through the balustrade, it stops short (its radius off) and turns
		// on the spot; unless it is somewhere it cannot be already (pushed
		// there): out it goes
		if (!actor->straight && !actor->swimming && actor->moving && actor->speed > 0.0f && (step_x != 0.0f || step_z != 0.0f)
			&& !step_passable(navigation, terrain, water, &agent, actor, step_x, step_z))
		{
			// (along the edge instead, a little to either side: its path
			// runs along it, its center a little over)
			static const float SLIDE_RADIANS[4] = { 0.5f, -0.5f, 1.0f, -1.0f };
			bool slid = false;

			for (int k = 0; k < 4 && !slid; k++)
			{
				float slide_cos = SDL_cosf(SLIDE_RADIANS[k]);
				float slide_sin = SDL_sinf(SLIDE_RADIANS[k]);
				float slide_x = (step_x * slide_cos + step_z * slide_sin) * slide_cos;
				float slide_z = (step_z * slide_cos - step_x * slide_sin) * slide_cos;

				if (step_passable(navigation, terrain, water, &agent, actor, slide_x, slide_z))
				{
					step_x = slide_x;
					step_z = slide_z;
					slid = true;
				}
			}
			// (a small thing it stands by in its way, its way planned from
			// inside the berth it is led round at: round it, along its
			// side and a little off it, the side its step leans to)
			if (!slid)
			{
				float away_x;
				float away_z;

				if (navigation_small_blocks_step(navigation, &agent, actor->x, actor->z, actor->x + step_x, actor->z + step_z, &away_x, &away_z))
				{
					float step_length = SDL_sqrtf(step_x * step_x + step_z * step_z);
					float side = step_x * -away_z + step_z * away_x >= 0.0f ? 1.0f : -1.0f;

					// (the side its step leans to; that one shut too, a wall
					// or another thing there: the other side, then straight
					// off the thing)
					for (int k = 0; k < 3 && !slid; k++)
					{
						float along = k == 0 ? side : k == 1 ? -side : 0.0f;
						float off = k == 2 ? 1.0f : SMALL_SLIDE_OFF_SHARE;
						float slide_x = (-away_z * along + away_x * off) * step_length;
						float slide_z = (away_x * along + away_z * off) * step_length;

						if (step_passable(navigation, terrain, water, &agent, actor, slide_x, slide_z))
						{
							step_x = slide_x;
							step_z = slide_z;
							slid = true;
						}
					}
				}
			}
			// (by the rectangles: a corner of its way cut short, and from
			// where it is the way on leaves them (the corner is where a
			// door's or a stair's portal is, it stands beside that): to the
			// corner then, which is on them and on its way)
			if (!slid && actor->path_index > 0
				&& actor->path_jump[actor->path_index] == 0)
			{
				float corner_dx = actor->path[actor->path_index - 1][0] - actor->x;
				float corner_dz = actor->path[actor->path_index - 1][1] - actor->z;
				float corner_distance = SDL_sqrtf(corner_dx * corner_dx + corner_dz * corner_dz);

				if (corner_distance > CORNER_BACK_LEAST_METERS && corner_distance < CORNER_BACK_MOST_METERS)
				{
					float back = SDL_min(corner_distance, SDL_sqrtf(step_x * step_x + step_z * step_z));
					float slide_x = corner_dx / corner_distance * back;
					float slide_z = corner_dz / corner_distance * back;

					if (step_passable(navigation, terrain, water, &agent, actor, slide_x, slide_z))
					{
						step_x = slide_x;
						step_z = slide_z;
						slid = true;
					}
				}
			}
			// (by the rectangles: their edges run along x or z, and a
			// corner cut a little short has it against one, its waypoint
			// nearly straight over it: along the edge then, to where the
			// rectangles go on, at half its step at the least)
			if (!slid)
			{
				float step_length = SDL_sqrtf(step_x * step_x + step_z * step_z);
				bool x_first = SDL_fabsf(step_x) >= SDL_fabsf(step_z);

				for (int k = 0; k < 2 && !slid; k++)
				{
					bool along_x = (k == 0) == x_first;
					float along = along_x ? step_x : step_z;
					float slide = (along < 0.0f ? -1.0f : 1.0f) * SDL_max(SDL_fabsf(along), step_length * EDGE_SLIDE_SHARE);
					float slide_x = along_x ? slide : 0.0f;
					float slide_z = along_x ? 0.0f : slide;

					if (step_passable(navigation, terrain, water, &agent, actor, slide_x, slide_z))
					{
						step_x = slide_x;
						step_z = slide_z;
						slid = true;
					}
				}
			}
			if (!slid)
			{
				step_x = 0.0f;
				step_z = 0.0f;
				actor->speed = 0.0f;
				// (refused a while: its way searched again from where it
				// stands)
				actor->guard_seconds += seconds;
				if (actor->guard_seconds >= SEARCH_AFTER_SECONDS && actor->search_wait <= 0.0f)
				{
					actor->search_again = true;
					actor->search_wait = SEARCH_AGAIN_SECONDS;
				}
			}
			else
			{
				actor->guard_seconds = 0.0f;
			}
		}
		else
		{
			actor->guard_seconds = 0.0f;
		}
		actor->search_wait -= seconds;
		actor->x += step_x + current_x * carried * seconds;
		actor->z += step_z + current_z * carried * seconds;
		actor->x = SDL_clamp(actor->x, 0.5f, map_meters - 0.5f);
		actor->z = SDL_clamp(actor->z, 0.5f, map_meters - 0.5f);
	}
	// Stuck: searches again, and gives up after a few tries
	if (actor->moving && seconds > 0.0f)
	{
		float dx = actor->x - actor->progress_x;
		float dz = actor->z - actor->progress_z;

		if (dx * dx + dz * dz > STUCK_METERS * STUCK_METERS)
		{
			actor->progress_x = actor->x;
			actor->progress_z = actor->z;
			actor->stuck_seconds = 0.0f;
			actor->replans = 0;
		}
		// (its steps refused: its way searched again
		// from where it stands, a few times; then given up)
		else if (actor->search_again && !actor->straight)
		{
			actor->search_again = false;
			if (++actor->replans > MAXIMUM_REPLANS || !plan_path(actors, actor, type, navigation, terrain, water, "steps refused, searching again"))
			{
				path_failed(actors, actor, water);
			}
		}
		// (turning about takes its time: a quarter of it counted, so one
		// that turns for ever is still found)
		else if ((actor->stuck_seconds += seconds * (turning_about ? 0.25f : 1.0f)) > STUCK_SECONDS)
		{
			actor->stuck_seconds = 0.0f;
			if (path_logged(actors, actor))
			{
				float ahead_x = actor->x + SDL_sinf(actor->yaw_radians) * 0.8f;
				float ahead_z = actor->z + SDL_cosf(actor->yaw_radians) * 0.8f;

				SDL_Log("Actor %u (%s): stuck at (%.1f, %.1f, height %.2f) for %.0f s, heading for waypoint %d of %d (%.1f, %.1f), try %d",
					actor->id, type->name, (double)actor->x, (double)actor->z, (double)actor->y, (double)STUCK_SECONDS, actor->path_index,
					actor->path_count, (double)actor->path[actor->path_index][0], (double)actor->path[actor->path_index][1],
					actor->replans + 1);
				log_point(actors, actor, navigation, terrain, water, "here", actor->x, actor->z, actor->y);
				log_point(actors, actor, navigation, terrain, water, "ahead", ahead_x, ahead_z, actor->y);
			}
			if (actor->straight)
			{
				// (no search: the game picks another way)
				stop_moving(actor);
				push_event(actors, ACTOR_EVENT_NO_PATH, actor);
			}
			else if (++actor->replans > MAXIMUM_REPLANS
				|| !plan_path(actors, actor, type, navigation, terrain, water, "stuck, searching again"))
			{
				path_failed(actors, actor, water);
			}
		}
	}
	// A step or two: turning on the spot to its way, sliding onto the
	// point as it turns (its turn's steps the feet's), at least a short
	// while; then it stands there, facing so
	if (!actor->moving && actor->sidestep && seconds > 0.0f && !is_dying(actors, actor))
	{
		float dx = actor->sidestep_x - actor->x;
		float dz = actor->sidestep_z - actor->z;
		float distance = SDL_sqrtf(dx * dx + dz * dz);
		float turn = wrap_angle(actor->arrive_yaw - actor->yaw_radians);
		float rate = degrees_to_radians(type->turn_degrees_per_second);
		float most = rate * seconds;
		float left = SDL_max(SDL_fabsf(turn) / rate, SIDESTEP_LEAST_SECONDS);
		float slide = SDL_min(distance, SDL_max(distance / left, 0.05f) * seconds);
		// (little to turn, and steps of its own: aside, back, forward, a
		// shuffle for a few centimeters, at their pace, turning meanwhile)
		float forward = dx * SDL_sinf(actor->yaw_radians) + dz * SDL_cosf(actor->yaw_radians);
		float lateral = dx * SDL_cosf(actor->yaw_radians) - dz * SDL_sinf(actor->yaw_radians);
		int step_action = -1;
		float step_speed = 0.0f;
		float step_rate = 1.0f;

		if (SDL_fabsf(turn) < SIDESTEP_STEPS_RADIANS && distance > 0.005f)
		{
			if (distance < SHUFFLE_METERS && type->gait_actions[ACTOR_GAIT_SHUFFLE] >= 0)
			{
				step_action = type->gait_actions[ACTOR_GAIT_SHUFFLE];
				step_speed = SHUFFLE_SPEED;
			}
			else if (SDL_fabsf(lateral) >= SDL_fabsf(forward) && type->gait_actions[lateral > 0.0f ? ACTOR_GAIT_STEP_LEFT : ACTOR_GAIT_STEP_RIGHT] >= 0)
			{
				step_action = type->gait_actions[lateral > 0.0f ? ACTOR_GAIT_STEP_LEFT : ACTOR_GAIT_STEP_RIGHT];
				step_speed = type->sidestep_meters_per_second;
			}
			else if (forward < 0.0f && type->gait_actions[ACTOR_GAIT_STEP_BACK] >= 0)
			{
				step_action = type->gait_actions[ACTOR_GAIT_STEP_BACK];
				step_speed = type->step_back_meters_per_second;
			}
			else if (forward >= 0.0f && type->walk_action >= 0 && type->gait_actions[ACTOR_GAIT_SHUFFLE] >= 0)
			{
				step_action = type->walk_action;
				step_rate = 0.6f;
				step_speed = walk_pace(actors, actor) * step_rate;
			}
		}
		if (step_action >= 0)
		{
			slide = SDL_min(distance, step_speed * seconds);
			start_action(actors, actor, step_action);
			actor->action_rate = step_rate;
			actor->animation_held = true;
		}

		actor->yaw_radians = wrap_angle(actor->yaw_radians + SDL_clamp(turn, -most, most));
		if (distance > 1e-4f)
		{
			actor->x += dx / distance * slide;
			actor->z += dz / distance * slide;
		}
		// (no turn to make: its steps all the same, the way it slides)
		if (step_action < 0 && SDL_fabsf(turn) < 0.02f && distance > 0.01f)
		{
			float side = dx * SDL_cosf(actor->yaw_radians) - dz * SDL_sinf(actor->yaw_radians);

			yaw_before = actor->yaw_radians - (side >= 0.0f ? 1.0f : -1.0f) * rate * 0.6f * seconds;
		}
		if (distance - slide < 0.005f && SDL_fabsf(turn) < 0.01f)
		{
			actor->x = actor->sidestep_x;
			actor->z = actor->sidestep_z;
			actor->yaw_radians = actor->arrive_yaw;
			actor->sidestep = false;
			push_event(actors, ACTOR_EVENT_ARRIVED, actor);
			if (step_action >= 0 && type->idle_action >= 0)
			{
				start_action(actors, actor, type->idle_action);
			}
		}
	}
	// Standing, it turns to look where the game wants it to
	if (!actor->moving && actor->facing && seconds > 0.0f && !is_dying(actors, actor))
	{
		float heading = SDL_atan2f(actor->face_x - actor->x, actor->face_z - actor->z);
		float turn = wrap_angle(heading - actor->yaw_radians);
		float new_yaw = wrap_angle(actor->yaw_radians + inertial_turn(actor, turn, degrees_to_radians(type->turn_degrees_per_second), seconds));

		// (a big straight walker's body not fitting that way round: it
		// stays as it is, near enough)
		if (!actor->straight || !big_body(actors, actor) || !turn_does_not_fit(actors, actor, new_yaw))
		{
			actor->yaw_radians = new_yaw;
		}
		else
		{
			actor->angular_speed = 0.0f;
		}
	}
	// (a test's log: a big one's body caught in something, each time it
	// gets so)
	if (path_logged(actors, actor) && actor->straight && big_body(actors, actor))
	{
		bool fits = body_fits(actors, actor, actor->x, actor->z, actor->yaw_radians);

		if (!fits && actor->body_fitted)
		{
			SDL_Log("Actor %u (%s): its body caught in something at (%.2f, %.2f)", actor->id, type->name, (double)actor->x, (double)actor->z);
		}
		actor->body_fitted = fits;
	}
	// Standing (one that walks straight, spot_turn_degrees), it turns no
	// farther than that from where it last went: a look (at a feeder), a
	// step aside, a bump from another. Going, its walk turns it round its
	// arc (turn_walk_fraction, given it by default above), on the spot
	// only where the arc's first step is blocked (not held there: held to
	// the limit and backing out instead, tested in the pens, they got stuck
	// walking in place three to thirty times as often)
	if (seconds > 0.0f && actor->straight && type->spot_turn_degrees > 0.0f && !actor->swimming && !is_dying(actors, actor))
	{
		float limit = degrees_to_radians(type->spot_turn_degrees);
		float moved_x = actor->x - x_before;
		float moved_z = actor->z - z_before;
		float going = SDL_sqrtf(moved_x * moved_x + moved_z * moved_z) / seconds;

		// (its yaw set from outside since: a new spot, there)
		if (SDL_fabsf(wrap_angle(yaw_before - actor->spot_yaw_radians)) > limit + 0.01f)
		{
			actor->spot_yaw_radians = yaw_before;
		}
		if (actor->moving || going >= SPOT_TURN_GOING_SPEED)
		{
			actor->spot_yaw_radians = actor->yaw_radians;
		}
		else
		{
			float off = wrap_angle(actor->yaw_radians - actor->spot_yaw_radians);

			if (SDL_fabsf(off) > limit)
			{
				actor->yaw_radians = wrap_angle(actor->spot_yaw_radians + (off > 0.0f ? limit : -limit));
			}
		}
	}
	// How fast it turns, eased (a frame's jitter does not start a turn's
	// animation): for choose_animation
	if (seconds > 0.0f)
	{
		float turned = wrap_angle(actor->yaw_radians - yaw_before) / seconds;

		// (quicker to settle than to start: no steps in place once it has
		// turned)
		float ease = SDL_fabsf(turned) < SDL_fabsf(actor->turn_rate) ? 20.0f : 8.0f;

		actor->turn_rate += (turned - actor->turn_rate) * SDL_min(seconds * ease, 1.0f);
	}
	place_on_ground(actors, actor, terrain, water, navigation, seconds);
	choose_animation(actors, actor);
}

// ---------------------------------------------------------------------------
// Flying

#define FLIGHT_WAYPOINT_METERS 4.0f        // past a waypoint on the way
#define FLIGHT_ACCELERATION 4.0f           // meters per second, per second, along its way
#define FLIGHT_VERTICAL_ACCELERATION 6.0f  // and up or down
#define FLIGHT_CLEARANCE_METERS 5.0f       // over what it sees ahead, at least
#define FLIGHT_LOOK_SECONDS 3.0f           // it sees as far ahead as it gets in this long
#define FLIGHT_BANK_MAXIMUM_RADIANS 0.8f   // about 45 degrees
#define FLIGHT_PITCH_MAXIMUM_RADIANS 0.5f
#define FLIGHT_GLIDE_SLOPE 0.4f            // coming down to land: meters down per meter on
#define FLIGHT_LAND_SEARCH_METERS 40.0f    // how far from its goal it looks for a spot to land
#define FLIGHT_RING_SAMPLES 24
#define FLIGHT_GRAVITY 9.81f

static float random_unit(actor_t *actor)
{
	// xorshift32
	uint32_t x = actor->random_state != 0 ? actor->random_state : 0x9E3779B9u;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	actor->random_state = x;
	return (float)(x >> 8) / 16777216.0f;
}

static void pick_cruise_height(const actor_type_t *type, actor_t *actor)
{
	actor->cruise_height = lerp_float(type->fly_height_minimum_meters, type->fly_height_maximum_meters, random_unit(actor));
	actor->cruise_seconds = 4.0f + 8.0f * random_unit(actor);
}

static bool is_dying(const actors_t *actors, const actor_t *actor)
{
	return actor->action >= 0 && SDL_strncmp(model_of(actors, actor)->actions[actor->action].name, "die", 3) == 0;
}

// The highest thing on a ring around (x, z), a few meters wide
static float ring_obstacle_height(const navigation_t *navigation, const terrain_t *terrain, float x, float z, float radius)
{
	float highest = -1e30f;

	for (int k = 0; k < FLIGHT_RING_SAMPLES; k++)
	{
		float angle = 2.0f * MATH3D_PI * (float)k / (float)FLIGHT_RING_SAMPLES;

		for (int band = -1; band <= 1; band++)
		{
			float distance = radius + 2.0f * (float)band;

			highest = SDL_max(highest, navigation_obstacle_height(navigation, terrain, x + SDL_sinf(angle) * distance,
				z + SDL_cosf(angle) * distance));
		}
	}
	return highest;
}

// A spot a flyer can come down on: dry ground with room for it, nothing
// standing there or within a wing's reach (no landing in a crown)
static bool landable(const actor_type_t *type, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	float x, float z)
{
	navigation_agent_t agent = agent_of(type);
	float ground = terrain_sample_height_meters(terrain, x, z);
	static const float offsets[5][2] = { { 0.0f, 0.0f }, { 1.5f, 0.0f }, { -1.5f, 0.0f }, { 0.0f, 1.5f }, { 0.0f, -1.5f } };

	if (water_depth_at(water, x, z) > 0.02f)
	{
		return false;
	}
	for (int k = 0; k < 5; k++)
	{
		float sample_x = x + offsets[k][0];
		float sample_z = z + offsets[k][1];

		if (navigation_obstacle_height(navigation, terrain, sample_x, sample_z) > terrain_sample_height_meters(terrain, sample_x, sample_z)
			+ 0.3f)
		{
			return false;
		}
	}
	return navigation_passable(navigation, terrain, water, &agent, x, z, ground);
}

// The nearest landable spot to (x, z), in rings two meters apart
static bool find_landing_spot(const actor_type_t *type, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	float x, float z, float *spot_x, float *spot_z)
{
	for (float radius = 0.0f; radius <= FLIGHT_LAND_SEARCH_METERS; radius += 2.0f)
	{
		int samples = SDL_max(1, (int)(2.0f * MATH3D_PI * radius / 2.0f));

		for (int k = 0; k < samples; k++)
		{
			float angle = 2.0f * MATH3D_PI * (float)k / (float)samples;
			float candidate_x = x + SDL_sinf(angle) * radius;
			float candidate_z = z + SDL_cosf(angle) * radius;

			if (landable(type, navigation, terrain, water, candidate_x, candidate_z))
			{
				*spot_x = candidate_x;
				*spot_z = candidate_z;
				return true;
			}
		}
	}
	return false;
}

// At the goal (or put out of its place by water): circles over it if the
// ring around it is clear low enough, else comes down on the nearest spot
// it can. report: the arrival is an event (not when the water drove it up)
static void begin_arrival(actors_t *actors, actor_t *actor, const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	bool report)
{
	const actor_type_t *type = &actors->types[actor->type];
	float goal_ground = terrain_sample_height_meters(terrain, actor->goal_x, actor->goal_z);
	float ring = ring_obstacle_height(navigation, terrain, actor->goal_x, actor->goal_z, type->circle_radius_meters);
	float lowest_circle = ring + FLIGHT_CLEARANCE_METERS;

	actor->path_count = 0;
	actor->path_index = 0;
	actor->steer_seconds = 0.0f;
	actor->circle_direction = random_unit(actor) < 0.5f ? -1.0f : 1.0f;
	if (lowest_circle <= goal_ground + type->fly_height_maximum_meters)
	{
		actor->flight = ACTOR_FLIGHT_CIRCLING;
		actor->moving = false;
		actor->circle_floor_height = lowest_circle;
	}
	else if (find_landing_spot(type, navigation, terrain, water, actor->goal_x, actor->goal_z, &actor->land_x, &actor->land_z))
	{
		actor->flight = ACTOR_FLIGHT_LANDING;
		actor->moving = true;
		actor->path[0][0] = actor->land_x;
		actor->path[0][1] = actor->land_z;
		actor->path_jump[0] = 0;
		actor->path_count = 1;
		actor->path_complete = true;
	}
	else
	{
		// Nowhere to come down: round over it as low as it can
		actor->flight = ACTOR_FLIGHT_CIRCLING;
		actor->moving = false;
		actor->circle_floor_height = lowest_circle;
	}
	if (path_logged(actors, actor))
	{
		SDL_Log("Actor %u (%s) at its goal (%.1f, %.1f): %s", actor->id, type->name, (double)actor->goal_x, (double)actor->goal_z,
			actor->flight == ACTOR_FLIGHT_LANDING ? "no room to circle, landing" : "circling");
		if (actor->flight == ACTOR_FLIGHT_LANDING)
		{
			SDL_Log("  lands at (%.1f, %.1f)", (double)actor->land_x, (double)actor->land_z);
		}
		else
		{
			SDL_Log("  at least at %.1f m (the ground %.1f m, the highest thing around %.1f m)", (double)actor->circle_floor_height,
				(double)goal_ground, (double)ring);
		}
	}
	if (report)
	{
		push_event(actors, actor->path_partial ? ACTOR_EVENT_GOT_NEAR : ACTOR_EVENT_ARRIVED, actor);
	}
}

// Searches a flight path to its goal and takes off along it; false if
// there is none (it stays where it is)
static bool plan_flight(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const char *why)
{
	const actor_type_t *type = &actors->types[actor->type];
	float start_ground = terrain_sample_height_meters(terrain, actor->x, actor->z);
	float goal_ground = terrain_sample_height_meters(terrain, actor->goal_x, actor->goal_z);
	uint64_t start = SDL_GetPerformanceCounter();
	navigation_result_t result;

	// Never so low a ceiling that it is under the bird already
	actor->ceiling_height = SDL_max(SDL_max(start_ground, goal_ground) + type->fly_ceiling_meters, actor->y + 1.0f);
	result = navigation_find_flight_path(navigation, terrain, actor->x, actor->z, actor->goal_x, actor->goal_z, actor->ceiling_height,
		actor->path, &actor->path_count, &actor->path_complete);
	if (path_logged(actors, actor))
	{
		SDL_Log("Actor %u (%s), %s: flying from (%.1f, %.1f, height %.1f) to (%.1f, %.1f) under %.1f m: %s, %d waypoints%s, %d blocks searched in %.2f ms",
			actor->id, type->name, why, (double)actor->x, (double)actor->z, (double)actor->y, (double)actor->goal_x, (double)actor->goal_z,
			(double)actor->ceiling_height,
			result == NAVIGATION_PATH_FOUND ? "found" : result == NAVIGATION_PATH_PARTIAL ? "PARTIAL (as near as it gets)" : "NONE",
			actor->path_count, actor->path_complete ? "" : " (more after the last)", navigation->last_expansions,
			(double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency());
		for (int k = 0; k < actor->path_count; k++)
		{
			SDL_Log("  waypoint %d: (%.1f, %.1f)", k, (double)actor->path[k][0], (double)actor->path[k][1]);
		}
	}
	actor->path_index = 0;
	actor->steer_seconds = 0.0f;
	actor->path_generation = navigation->generation;
	actor->path_partial = result == NAVIGATION_PATH_PARTIAL;
	if (result == NAVIGATION_PATH_NONE || actor->path_count == 0)
	{
		return false;
	}
	if (actor->flight == ACTOR_FLIGHT_LANDED)
	{
		// Up: off the ground at once, climbing
		actor->vertical_speed = type->climb_meters_per_second;
		actor->speed = SDL_max(actor->speed, 0.3f * type->fly_meters_per_second);
		pick_cruise_height(type, actor);
	}
	actor->flight = ACTOR_FLIGHT_FLYING;
	actor->moving = true;
	return true;
}

// Flapping, gliding down, or what it does on the ground; actions it was
// told to play (an attack) are left to finish
static void choose_flight_animation(actors_t *actors, actor_t *actor)
{
	const actor_type_t *type = &actors->types[actor->type];
	bool own = actor->action < 0 || actor->action == type->walk_action || actor->action == type->glide_action
		|| actor->action == type->idle_action;
	int wanted;

	if (!own || actor->flight == ACTOR_FLIGHT_FALLING || is_dying(actors, actor))
	{
		return;
	}
	if (actor->flight == ACTOR_FLIGHT_LANDED)
	{
		wanted = type->idle_action;
	}
	else if (type->glide_action >= 0 && actor->vertical_speed < -1.5f)
	{
		wanted = type->glide_action;
	}
	else
	{
		wanted = type->walk_action >= 0 ? type->walk_action : type->idle_action;
	}
	if (wanted >= 0)
	{
		start_action(actors, actor, wanted);
		// Flapping harder climbing
		actor->action_rate = wanted == type->walk_action ? SDL_clamp(1.0f + 0.1f * actor->vertical_speed, 0.8f, 1.5f) : 1.0f;
	}
}

static void move_flyer(actors_t *actors, actor_t *actor, navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	float seconds)
{
	const actor_type_t *type = &actors->types[actor->type];
	float map_meters = (float)terrain->size * terrain->cell_size_meters;
	float turn = actor->yaw_radians - degrees_to_radians(type->front_degrees);
	float target_x;
	float target_z;
	float wanted_speed = type->fly_meters_per_second;
	float wanted_height;
	float turn_rate = 0.0f;
	float look_meters;
	float ahead;

	actor->swimming = false;
	if (is_dying(actors, actor) && actor->flight != ACTOR_FLIGHT_LANDED)
	{
		actor->flight = ACTOR_FLIGHT_FALLING;
		actor->moving = false;
	}
	if (actor->flight == ACTOR_FLIGHT_LANDED)
	{
		if (seconds > 0.0f && !is_dying(actors, actor) && water_depth_at(water, actor->x, actor->z) > 0.05f)
		{
			// The water came: up, and round over where it stood (or down
			// again on the nearest dry spot)
			if (path_logged(actors, actor))
			{
				SDL_Log("Actor %u (%s): water under it, taking off", actor->id, type->name);
			}
			actor->goal_x = actor->x;
			actor->goal_z = actor->z;
			actor->path_partial = false;
			actor->ceiling_height = terrain_sample_height_meters(terrain, actor->x, actor->z) + type->fly_ceiling_meters;
			actor->vertical_speed = type->climb_meters_per_second;
			actor->speed = 0.3f * type->fly_meters_per_second;
			pick_cruise_height(type, actor);
			begin_arrival(actors, actor, navigation, terrain, water, false);
		}
		else
		{
			actor->speed = 0.0f;
			actor->vertical_speed = 0.0f;
			actor->pitch_radians = 0.0f;
			actor->bank_radians = 0.0f;
			place_on_ground(actors, actor, terrain, water, navigation, seconds);
			choose_flight_animation(actors, actor);
			return;
		}
	}
	if (seconds <= 0.0f)
	{
		compose_rotation(turn, actor->pitch_radians, actor->bank_radians, actor->rotation);
		return;
	}
	if (actor->flight == ACTOR_FLIGHT_FALLING)
	{
		float floor_height;
		float depth = water_depth_at(water, actor->x, actor->z);

		actor->vertical_speed -= FLIGHT_GRAVITY * seconds;
		actor->speed = SDL_max(actor->speed - 3.0f * seconds, 0.0f);
		actor->x = SDL_clamp(actor->x + SDL_sinf(actor->yaw_radians) * actor->speed * seconds, 0.5f, map_meters - 0.5f);
		actor->z = SDL_clamp(actor->z + SDL_cosf(actor->yaw_radians) * actor->speed * seconds, 0.5f, map_meters - 0.5f);
		actor->y += actor->vertical_speed * seconds;
		floor_height = navigation_surface_height(navigation, terrain, NULL, actor->x, actor->z, actor->y);
		if (depth > 0.0f)
		{
			floor_height = SDL_max(floor_height, terrain_sample_height_meters(terrain, actor->x, actor->z) + depth);
		}
		actor->pitch_radians += (-FLIGHT_PITCH_MAXIMUM_RADIANS - actor->pitch_radians) * SDL_min(2.0f * seconds, 1.0f);
		if (actor->y <= floor_height)
		{
			actor->y = floor_height;
			actor->flight = ACTOR_FLIGHT_LANDED;
			actor->vertical_speed = 0.0f;
			actor->speed = 0.0f;
			place_on_ground(actors, actor, terrain, water, navigation, seconds);
			return;
		}
		compose_rotation(turn, actor->pitch_radians, actor->bank_radians, actor->rotation);
		return;
	}
	if ((actor->cruise_seconds -= seconds) <= 0.0f)
	{
		pick_cruise_height(type, actor);
	}
	if (actor->flight == ACTOR_FLIGHT_FLYING && actor->path_dirty)
	{
		actor->path_dirty = false;
		if (!plan_flight(actors, actor, navigation, terrain, "path marked dirty, searching again"))
		{
			begin_arrival(actors, actor, navigation, terrain, water, false);
		}
	}
	// Along the path: past its waypoints, and at the goal
	if (actor->flight == ACTOR_FLIGHT_FLYING)
	{
		bool last = actor->path_index == actor->path_count - 1;
		float dx = actor->path[actor->path_index][0] - actor->x;
		float dz = actor->path[actor->path_index][1] - actor->z;
		float distance = SDL_sqrtf(dx * dx + dz * dz);

		if (last && actor->path_complete && distance < type->circle_radius_meters)
		{
			if (actor->path_partial)
			{
				// As near as it gets: that is its goal now
				actor->goal_x = actor->path[actor->path_index][0];
				actor->goal_z = actor->path[actor->path_index][1];
			}
			begin_arrival(actors, actor, navigation, terrain, water, true);
		}
		else if (!last && distance < FLIGHT_WAYPOINT_METERS)
		{
			actor->path_index++;
		}
		else if (last && !actor->path_complete && distance < FLIGHT_WAYPOINT_METERS
			&& !plan_flight(actors, actor, navigation, terrain, "end of a long path, searching on"))
		{
			begin_arrival(actors, actor, navigation, terrain, water, true);
		}
	}

	// Where it heads, how fast, and how high it would like to be
	switch (actor->flight)
	{
		case ACTOR_FLIGHT_CIRCLING:
		{
			float radial_x = actor->x - actor->goal_x;
			float radial_z = actor->z - actor->goal_z;
			// A point a little further round the circle: chasing it, it goes round
			float angle = SDL_atan2f(radial_x, radial_z) + actor->circle_direction * 0.7f;

			target_x = actor->goal_x + SDL_sinf(angle) * type->circle_radius_meters;
			target_z = actor->goal_z + SDL_cosf(angle) * type->circle_radius_meters;
			wanted_speed = 0.75f * type->fly_meters_per_second;
			// Up and down with its cruising height, never under what is around
			wanted_height = SDL_max(terrain_sample_height_meters(terrain, actor->goal_x, actor->goal_z) + actor->cruise_height,
				actor->circle_floor_height);
			break;
		}
		case ACTOR_FLIGHT_LANDING:
		{
			float land_ground = terrain_sample_height_meters(terrain, actor->land_x, actor->land_z);
			float dx = actor->land_x - actor->x;
			float dz = actor->land_z - actor->z;
			float distance = SDL_sqrtf(dx * dx + dz * dz);
			float small_radius = 0.5f * type->circle_radius_meters;

			if (distance < 0.6f && actor->y - land_ground < 0.4f)
			{
				// Down
				actor->flight = ACTOR_FLIGHT_LANDED;
				actor->moving = false;
				actor->path_count = 0;
				actor->speed = 0.0f;
				actor->vertical_speed = 0.0f;
				actor->pitch_radians = 0.0f;
				actor->bank_radians = 0.0f;
				place_on_ground(actors, actor, terrain, water, navigation, seconds);
				choose_flight_animation(actors, actor);
				if (path_logged(actors, actor))
				{
					SDL_Log("Actor %u (%s): landed at (%.1f, %.1f)", actor->id, type->name, (double)actor->x, (double)actor->z);
				}
				return;
			}
			if (actor->y - land_ground > distance * FLIGHT_GLIDE_SLOPE + 3.0f && distance < type->circle_radius_meters)
			{
				// Too high to come straight down: round over the spot, sinking
				float angle = SDL_atan2f(actor->x - actor->land_x, actor->z - actor->land_z) + actor->circle_direction * 0.9f;

				target_x = actor->land_x + SDL_sinf(angle) * small_radius;
				target_z = actor->land_z + SDL_cosf(angle) * small_radius;
				wanted_speed = 0.5f * type->fly_meters_per_second;
				wanted_height = land_ground + small_radius * FLIGHT_GLIDE_SLOPE;
			}
			else
			{
				target_x = actor->land_x;
				target_z = actor->land_z;
				wanted_speed = type->fly_meters_per_second * SDL_clamp(distance / 25.0f, 0.1f, 1.0f);
				wanted_height = land_ground + SDL_max(distance - 0.5f, 0.0f) * FLIGHT_GLIDE_SLOPE;
			}
			break;
		}
		default:
			target_x = actor->path[actor->path_index][0];
			target_z = actor->path[actor->path_index][1];
			wanted_height = SDL_min(terrain_sample_height_meters(terrain, actor->x, actor->z) + actor->cruise_height,
				actor->ceiling_height);
			break;
	}

	// Turning, slower in tight turns
	{
		float heading = SDL_atan2f(target_x - actor->x, target_z - actor->z);
		float wanted_turn = wrap_angle(heading - actor->yaw_radians);
		float applied = inertial_turn(actor, wanted_turn, degrees_to_radians(type->turn_degrees_per_second), seconds);

		actor->yaw_radians = wrap_angle(actor->yaw_radians + applied);
		turn_rate = applied / seconds;
		wanted_speed *= 0.45f + 0.55f * SDL_max(SDL_cosf(wanted_turn), 0.0f);
	}
	if (actor->speed < wanted_speed)
	{
		actor->speed = SDL_min(actor->speed + FLIGHT_ACCELERATION * seconds, wanted_speed);
	}
	else
	{
		actor->speed = SDL_max(actor->speed - FLIGHT_ACCELERATION * seconds, wanted_speed);
	}
	actor->x = SDL_clamp(actor->x + SDL_sinf(actor->yaw_radians) * actor->speed * seconds, 0.5f, map_meters - 0.5f);
	actor->z = SDL_clamp(actor->z + SDL_cosf(actor->yaw_radians) * actor->speed * seconds, 0.5f, map_meters - 0.5f);

	// Up or down: never lower than what it sees ahead allows (landing, only
	// the stretch before the spot counts)
	look_meters = SDL_max(actor->speed * FLIGHT_LOOK_SECONDS, 8.0f);
	if (actor->flight == ACTOR_FLIGHT_CIRCLING)
	{
		// Straight ahead leaves the circle: what is around it is known
		look_meters = 4.0f;
	}
	else if (actor->flight == ACTOR_FLIGHT_LANDING)
	{
		float dx = actor->land_x - actor->x;
		float dz = actor->land_z - actor->z;

		look_meters = SDL_min(look_meters, SDL_sqrtf(dx * dx + dz * dz) - 4.0f);
	}
	ahead = -1e30f;
	for (float distance = 0.0f; distance <= look_meters; distance += 2.0f)
	{
		ahead = SDL_max(ahead, navigation_obstacle_height(navigation, terrain, actor->x + SDL_sinf(actor->yaw_radians) * distance,
			actor->z + SDL_cosf(actor->yaw_radians) * distance));
	}
	if (ahead > -1e29f)
	{
		wanted_height = SDL_max(wanted_height, ahead + (actor->flight == ACTOR_FLIGHT_LANDING ? 1.0f : FLIGHT_CLEARANCE_METERS));
	}
	{
		float wanted_vertical = SDL_clamp((wanted_height - actor->y) * 0.8f, -2.0f * type->climb_meters_per_second,
			type->climb_meters_per_second);
		float change = FLIGHT_VERTICAL_ACCELERATION * seconds;
		float lowest = actor->flight == ACTOR_FLIGHT_LANDING ? terrain_sample_height_meters(terrain, actor->x, actor->z)
			: navigation_obstacle_height(navigation, terrain, actor->x, actor->z) + 0.5f;

		actor->vertical_speed += SDL_clamp(wanted_vertical - actor->vertical_speed, -change, change);
		actor->y += actor->vertical_speed * seconds;
		if (actor->y < lowest)
		{
			actor->y = lowest;
			actor->vertical_speed = SDL_max(actor->vertical_speed, 0.0f);
		}
	}

	// Nose where it goes, leaning into the turn (the lean that turns it at
	// that speed), both eased in
	{
		float wanted_pitch = SDL_clamp(SDL_atan2f(actor->vertical_speed, SDL_max(actor->speed, 2.0f)), -FLIGHT_PITCH_MAXIMUM_RADIANS,
			FLIGHT_PITCH_MAXIMUM_RADIANS);
		float wanted_bank = SDL_clamp(-SDL_atanf(turn_rate * actor->speed / FLIGHT_GRAVITY), -FLIGHT_BANK_MAXIMUM_RADIANS,
			FLIGHT_BANK_MAXIMUM_RADIANS);
		float ease = SDL_min(4.0f * seconds, 1.0f);

		actor->pitch_radians += (wanted_pitch - actor->pitch_radians) * ease;
		actor->bank_radians += (wanted_bank - actor->bank_radians) * ease;
	}
	turn = actor->yaw_radians - degrees_to_radians(type->front_degrees);
	compose_rotation(turn, actor->pitch_radians, actor->bank_radians, actor->rotation);
	choose_flight_animation(actors, actor);
}

// Whether something is where another would push it
static bool push_blocked(const actors_t *actors, const actor_t *actor, float step_x, float step_z)
{
	if (actors->types[actor->type].whole_body)
	{
		return !body_fits(actors, actor, actor->x + step_x, actor->z + step_z, actor->yaw_radians) && body_fits(actors, actor, actor->x, actor->z, actor->yaw_radians);
	}
	return straight_blocked(actors, actor, step_x, step_z);
}

// The ones on the ground do not stand in one another: two nearer than
// their body radii together are pushed apart, half the overlap each (a
// heavier one is not told from a lighter yet), along the line between them
static void keep_apart(actors_t *actors, const terrain_t *terrain)
{
	float map_meters = (float)terrain->size * terrain->cell_size_meters;

	for (int i = 0; i < actors->count; i++)
	{
		actor_t *first = &actors->actors[i];
		const actor_type_t *first_type = &actors->types[first->type];
		float first_radius = body_radius(actors, first);
		actors_walk_t walk;
		int j;

		if (first_type->flies || is_dying(actors, first) || first_radius <= 0.0f)
		{
			continue;
		}
		walk = walk_ahead(actors, first, 0.0f, 0.0f, 0.0f, first_radius + actors->widest_meters);
		while ((j = actors_walk_next(actors, &walk)) >= 0)
		{
			actor_t *second = &actors->actors[j];
			const actor_type_t *second_type = &actors->types[second->type];
			float reach = first_radius + body_radius(actors, second);
			float dx = second->x - first->x;
			float dz = second->z - first->z;
			float distance_squared = dx * dx + dz * dz;
			float distance;
			float push;

			// (each two once)
			if (j <= i || first->held || second->held || second_type->flies || distance_squared >= reach * reach || SDL_fabsf(second->y - first->y) > 1.0f || is_dying(actors, second))
			{
				continue;
			}
			distance = SDL_sqrtf(distance_squared);
			if (distance < 1e-4f)
			{
				// (on the very same spot: apart along some way)
				dx = 1.0f;
				dz = 0.0f;
				distance = 1.0f;
				push = 0.5f * reach;
			}
			else
			{
				push = 0.5f * (reach - distance);
			}
			// (not into a body: a hen pushed into a feeder's trough stays
			// caught in it; the one with a wall behind it stays, the other
			// takes all of the push)
			{
				bool first_free = !push_blocked(actors, first, -dx / distance * push, -dz / distance * push);
				bool second_free = !push_blocked(actors, second, dx / distance * push, dz / distance * push);
				float first_push = first_free ? (second_free ? push : 2.0f * push) : 0.0f;
				float second_push = second_free ? (first_free ? push : 2.0f * push) : 0.0f;

				first->x = SDL_clamp(first->x - dx / distance * first_push, 0.5f, map_meters - 0.5f);
				first->z = SDL_clamp(first->z - dz / distance * first_push, 0.5f, map_meters - 0.5f);
				second->x = SDL_clamp(second->x + dx / distance * second_push, 0.5f, map_meters - 0.5f);
				second->z = SDL_clamp(second->z + dz / distance * second_push, 0.5f, map_meters - 0.5f);
			}
		}
	}
}

// The dead whose time is up: gone, and a new one of each where that was put
// down, with its name and the game's number for it
static void respawn(actors_t *actors, const terrain_t *terrain, float seconds)
{
	// (from the end: one gone, the last takes its place; the new are last)
	for (int i = actors->count - 1; i >= 0 && seconds > 0.0f; i--)
	{
		actor_t *actor = &actors->actors[i];
		float after = actors->types[actor->type].respawn_seconds;
		actor_t dead;
		uint32_t id;
		int index;

		if (after <= 0.0f || !is_dying(actors, actor))
		{
			continue;
		}
		actor->dead_seconds += seconds;
		if (actor->dead_seconds < after)
		{
			continue;
		}
		dead = *actor;
		actors_remove(actors, dead.id);
		id = actors_add(actors, terrain, dead.type, dead.home_x, dead.home_z, dead.home_yaw);
		index = actors_find(actors, id);
		if (index < 0)
		{
			continue;
		}
		actors->actors[index].origin_id = dead.origin_id;
		actors->actors[index].interactive = dead.interactive;
		actors_set_name(actors, id, dead.name, dead.hostile);
		actors_set_game_id(actors, id, dead.game_id);
	}
}

void actors_move(actors_t *actors, navigation_t *navigation, const terrain_t *terrain, const water_t *water, float seconds)
{
	respawn(actors, terrain, seconds);
	list_actors(actors);
	// Their shadows follow on their own (see actors_any_near)
	for (int i = 0; i < actors->count; i++)
	{
		actor_t *actor = &actors->actors[i];

		if (actor->held)
		{
			continue;
		}
		if (actors->types[actor->type].flies)
		{
			move_flyer(actors, actor, navigation, terrain, water, seconds);
		}
		else
		{
			move_actor(actors, actor, navigation, terrain, water, seconds);
		}
	}
	keep_apart(actors, terrain);
}

uint32_t actors_pick(const actors_t *actors, vec3_t origin, vec3_t direction)
{
	uint32_t best = 0;
	float best_ratio = 1.0f;

	for (int i = 0; i < actors->count; i++)
	{
		const actor_t *actor = &actors->actors[i];
		const actor_model_t *model = model_of(actors, actor);
		float middle[3] = { actor->x - origin.x, actor->y + 0.5f * model->bounds_maximum.y * actor->scale - origin.y,
			actor->z - origin.z };
		float along = middle[0] * direction.x + middle[1] * direction.y + middle[2] * direction.z;
		float across[3];
		float distance;
		float tolerance;

		if (along <= 0.0f)
		{
			continue;
		}
		across[0] = middle[0] - direction.x * along;
		across[1] = middle[1] - direction.y * along;
		across[2] = middle[2] - direction.z * along;
		distance = SDL_sqrtf(across[0] * across[0] + across[1] * across[1] + across[2] * across[2]);
		tolerance = SDL_max(1.5f, 0.025f * along);
		if (distance / tolerance < best_ratio)
		{
			best_ratio = distance / tolerance;
			best = actor->id;
		}
	}
	return best;
}

int actors_raycast(const actors_t *actors, vec3_t origin, vec3_t direction, float maximum_distance, bool only_interactive,
	uint32_t *ids, float *distances, int maximum_hits)
{
	int count = 0;

	for (int i = 0; i < actors->count && maximum_hits > 0; i++)
	{
		const actor_t *actor = &actors->actors[i];
		const actor_model_t *model = model_of(actors, actor);
		const float *q = actor->rotation;
		float scale = SDL_max(actor->scale, 1e-4f);
		vec3_t offset = vec3_make(origin.x - actor->x, origin.y - (actor->y - actor->root_lift), origin.z - actor->z);
		vec3_t local[2];
		float near = 0.0f;
		float far = maximum_distance;
		float low[3] = { model->bounds_minimum.x, model->bounds_minimum.y, model->bounds_minimum.z };
		float high[3] = { model->bounds_maximum.x, model->bounds_maximum.y, model->bounds_maximum.z };
		bool missed = false;
		int place;

		if (only_interactive && !actor->interactive)
		{
			continue;
		}
		// Into the model's space: turned back, scaled down
		for (int k = 0; k < 2; k++)
		{
			vec3_t v = k == 0 ? offset : direction;
			vec3_t c1 = vec3_make(2.0f * (-q[1] * v.z + q[2] * v.y), 2.0f * (-q[2] * v.x + q[0] * v.z), 2.0f * (-q[0] * v.y + q[1] * v.x));
			vec3_t c2 = vec3_make(-q[1] * c1.z + q[2] * c1.y, -q[2] * c1.x + q[0] * c1.z, -q[0] * c1.y + q[1] * c1.x);

			local[k] = vec3_scale(vec3_add(v, vec3_add(vec3_scale(c1, q[3]), c2)), 1.0f / scale);
		}
		for (int axis = 0; axis < 3 && !missed; axis++)
		{
			float o = axis == 0 ? local[0].x : axis == 1 ? local[0].y : local[0].z;
			float d = axis == 0 ? local[1].x : axis == 1 ? local[1].y : local[1].z;

			if (SDL_fabsf(d) < 1e-9f)
			{
				missed = o < low[axis] || o > high[axis];
				continue;
			}
			{
				float t1 = (low[axis] - o) / d;
				float t2 = (high[axis] - o) / d;

				near = SDL_max(near, SDL_min(t1, t2));
				far = SDL_min(far, SDL_max(t1, t2));
				missed = near > far;
			}
		}
		if (missed)
		{
			continue;
		}
		if (count == maximum_hits && near >= distances[maximum_hits - 1])
		{
			continue;
		}
		place = count < maximum_hits ? count : maximum_hits - 1;
		while (place > 0 && distances[place - 1] > near)
		{
			ids[place] = ids[place - 1];
			distances[place] = distances[place - 1];
			place--;
		}
		ids[place] = actor->id;
		distances[place] = near;
		count = SDL_min(count + 1, maximum_hits);
	}
	return count;
}

static void actor_bounds(const actors_t *actors, const actor_t *actor, vec3_t *minimum_out, vec3_t *maximum_out);

// The ray (origin, direction) through a box (low, high): where it goes in
// (>= 0) and by which face (axis and side); false if it misses
static bool ray_box(const float origin[3], const float direction[3], const float low[3], const float high[3], float farthest,
	float *enter_out, int *axis_out, float *side_out)
{
	float near = 0.0f;
	float far = farthest;
	int axis_in = -1;
	float side_in = 0.0f;

	for (int axis = 0; axis < 3; axis++)
	{
		if (SDL_fabsf(direction[axis]) < 1e-12f)
		{
			if (origin[axis] < low[axis] || origin[axis] > high[axis])
			{
				return false;
			}
			continue;
		}
		{
			float t1 = (low[axis] - origin[axis]) / direction[axis];
			float t2 = (high[axis] - origin[axis]) / direction[axis];
			float enter = SDL_min(t1, t2);

			if (enter > near)
			{
				near = enter;
				axis_in = axis;
				side_in = t1 < t2 ? -1.0f : 1.0f;
			}
			far = SDL_min(far, SDL_max(t1, t2));
			if (near > far)
			{
				return false;
			}
		}
	}
	*enter_out = near;
	*axis_out = axis_in;
	*side_out = side_in;
	return true;
}

// A world point or direction into the actor's model space (w: 1 a point, 0
// a direction), and back
static void world_to_model(const actor_t *actor, const float world[3], float w, float out[3])
{
	float conjugate[4] = { -actor->rotation[0], -actor->rotation[1], -actor->rotation[2], actor->rotation[3] };
	float offset[3] = { world[0] - w * actor->x, world[1] - w * (actor->y - actor->root_lift), world[2] - w * actor->z };
	float scale = SDL_max(actor->scale, 1e-4f);

	quaternion_rotate(conjugate, offset, out);
	for (int k = 0; k < 3; k++)
	{
		out[k] /= scale;
	}
}

bool actors_hit_test(const actors_t *actors, vec3_t origin, vec3_t direction, float maximum_distance, actor_hit_t *hit_out)
{
	float world_origin[3] = { origin.x, origin.y, origin.z };
	float world_direction[3] = { direction.x, direction.y, direction.z };
	bool found = false;
	float nearest = maximum_distance;

	for (int i = 0; i < actors->count; i++)
	{
		const actor_t *actor = &actors->actors[i];
		const actor_model_t *model;
		vec3_t low;
		vec3_t high;
		float box_low[3];
		float box_high[3];
		float model_origin[3];
		float model_direction[3];
		float enter;
		int axis;
		float side;

		if (actors->types[actor->type].model < 0)
		{
			continue;
		}
		model = model_of(actors, actor);
		if (model->hit_boxes == NULL)
		{
			continue;
		}
		// (first the box round whatever pose it takes)
		actor_bounds(actors, actor, &low, &high);
		box_low[0] = low.x;
		box_low[1] = low.y;
		box_low[2] = low.z;
		box_high[0] = high.x;
		box_high[1] = high.y;
		box_high[2] = high.z;
		if (!ray_box(world_origin, world_direction, box_low, box_high, nearest, &enter, &axis, &side))
		{
			continue;
		}
		world_to_model(actor, world_origin, 1.0f, model_origin);
		world_to_model(actor, world_direction, 0.0f, model_direction);
		for (int b = 0; b < model->bone_count && b < ACTOR_FILE_MAX_BONES; b++)
		{
			float posed[12];
			float to_box[12];
			float box_origin[3];
			float box_direction[3];

			if (model->hit_box_vertices[b] == 0)
			{
				continue;
			}
			// The box's space to the model's, as posed: the pose's skinning
			// (global times inverse bind) after the bind pose's bone space
			actor_rows_multiply(&actor->bone_rows[b * 12], &model->bone_to_model[b * 12], posed);
			if (!actor_rows_invert(posed, to_box))
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				box_origin[k] = to_box[k * 4] * model_origin[0] + to_box[k * 4 + 1] * model_origin[1] + to_box[k * 4 + 2] * model_origin[2]
					+ to_box[k * 4 + 3];
				box_direction[k] = to_box[k * 4] * model_direction[0] + to_box[k * 4 + 1] * model_direction[1]
					+ to_box[k * 4 + 2] * model_direction[2];
			}
			// (the same parameter all the way: affine maps keep it, so t is
			// meters along the world's ray)
			if (ray_box(box_origin, box_direction, &model->hit_boxes[b * 6], &model->hit_boxes[b * 6 + 3], nearest, &enter, &axis, &side))
			{
				float box_normal[3] = { 0.0f, 0.0f, 0.0f };
				float model_normal[3];
				float length;

				found = true;
				nearest = enter;
				hit_out->id = actor->id;
				hit_out->distance = enter;
				hit_out->bone = b;
				hit_out->zone = model->bone_zones[b];
				for (int k = 0; k < 3; k++)
				{
					hit_out->point[k] = world_origin[k] + world_direction[k] * enter;
				}
				if (axis < 0)
				{
					// (it starts inside: against the ray)
					for (int k = 0; k < 3; k++)
					{
						hit_out->normal[k] = -world_direction[k];
					}
					continue;
				}
				box_normal[axis] = side;
				for (int k = 0; k < 3; k++)
				{
					model_normal[k] = posed[k * 4] * box_normal[0] + posed[k * 4 + 1] * box_normal[1] + posed[k * 4 + 2] * box_normal[2];
				}
				quaternion_rotate(actor->rotation, model_normal, hit_out->normal);
				length = vector_length(hit_out->normal);
				for (int k = 0; k < 3; k++)
				{
					hit_out->normal[k] /= SDL_max(length, 1e-6f);
				}
			}
		}
	}
	return found;
}

bool actors_kill(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);
	actor_t *actor;
	int action;

	if (index < 0)
	{
		return false;
	}
	actor = &actors->actors[index];
	if (is_dying(actors, actor))
	{
		return false;
	}
	stop_moving(actor);
	actor->speed = 0.0f;
	action = actor_model_find_action_prefix(model_of(actors, actor), "die");
	if (action >= 0)
	{
		start_action(actors, actor, action);
	}
	actors->shadow_dirty = true;
	return true;
}

void actors_set_dead(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);
	actor_t *actor;
	int action;

	if (index < 0)
	{
		return;
	}
	actor = &actors->actors[index];
	stop_moving(actor);
	actor->speed = 0.0f;
	action = actor_model_find_action_prefix(model_of(actors, actor), "die");
	if (action >= 0)
	{
		start_action(actors, actor, action);
		actor->previous_action = -1;
		actor->blend_left_seconds = 0.0f;
		actor->action_seconds = action_length(model_of(actors, actor), action);
	}
	if (actors->types[actor->type].flies)
	{
		actor->flight = ACTOR_FLIGHT_LANDED;
	}
	actors->shadow_dirty = true;
}

void actors_set_game_id(actors_t *actors, uint32_t id, uint32_t game_id)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		actors->actors[index].game_id = game_id;
	}
}

uint32_t actors_find_by_game_id(const actors_t *actors, uint32_t game_id)
{
	for (int i = 0; i < actors->count && game_id != 0; i++)
	{
		if (actors->actors[i].game_id == game_id)
		{
			return actors->actors[i].id;
		}
	}
	return 0;
}

bool actors_is_dead(const actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);

	return index >= 0 && is_dying(actors, &actors->actors[index]);
}

bool actors_hurt(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);
	int action;

	if (index < 0 || is_dying(actors, &actors->actors[index]))
	{
		return false;
	}
	action = actor_model_find_action_prefix(model_of(actors, &actors->actors[index]), "pain");
	if (action < 0)
	{
		return false;
	}
	// (again from its start, if it was already flinching)
	actors->actors[index].action_seconds = 0.0f;
	start_action(actors, &actors->actors[index], action);
	return true;
}

// ---------------------------------------------------------------------------
// Drawing

// A box around the actor whatever way it faces and whatever pose it takes
// (poses stay within twice the bind pose's reach)
static void actor_bounds(const actors_t *actors, const actor_t *actor, vec3_t *minimum_out, vec3_t *maximum_out)
{
	const actor_model_t *model = &actors->models[actors->types[actor->type].model];
	float reach = 0.0f;
	float height = model->bounds_maximum.y * actor->scale;

	reach = SDL_max(reach, SDL_fabsf(model->bounds_minimum.x));
	reach = SDL_max(reach, SDL_fabsf(model->bounds_maximum.x));
	reach = SDL_max(reach, SDL_fabsf(model->bounds_minimum.z));
	reach = SDL_max(reach, SDL_fabsf(model->bounds_maximum.z));
	reach *= 2.0f * actor->scale;
	*minimum_out = vec3_make(actor->x - reach, actor->y - actor->root_lift - reach, actor->z - reach);
	*maximum_out = vec3_make(actor->x + reach, actor->y - actor->root_lift + SDL_max(height * 2.0f, reach), actor->z + reach);
}

// actor_block in data/shaders/actor_skinning.glsl
typedef struct
{
	float placement[4];
	float rotation[4];
	float highlight[4];
	float bone_rows[ACTOR_MAX_BONES_DRAWN * 12];
} actor_uniforms_t;

// The material block of object.frag and object_shadow.frag
typedef struct
{
	float highlight_parameters[4];
	int32_t alpha_tested;
	int32_t pbr;
	int32_t lighting_normals;        // 1: lit by its normals the same from either side (a fur's tufts)
	int32_t padding;
	float padding_more[4];           // (object.frag's deciduous: none)
} actor_material_uniforms_t;

// Posed nearer than this every frame, farther every second frame, past the
// second every fourth (meters from the camera)
static const float POSE_EVERY_FRAME_METERS = 30.0f;
static const float POSE_EVERY_SECOND_METERS = 60.0f;
// Not posed for longer than this (frames): its feet's places are stale, the
// ground under them looked for elsewhere; they start over (as at its birth)
static const uint32_t POSE_STALE_FRAMES = 8u;

// Its pose made for this frame, if it was not (drawn twice a frame: the near
// shadow map, the scene; far away: only every few frames, the last kept).
// What is not drawn is not posed at all (actors_update leaves it: the pig
// behind the hill does not dance for nobody)
static void ensure_pose(actors_t *actors, actor_t *actor)
{
	uint32_t age = actors->pose_clock - actor->pose_frame;
	uint32_t interval = 1u;

	if (age == 0u)
	{
		return;
	}
	if (actors->pose_eye_known)
	{
		float dx = actor->x - actors->pose_eye.x;
		float dy = actor->y - actors->pose_eye.y;
		float dz = actor->z - actors->pose_eye.z;
		float squared = dx * dx + dy * dy + dz * dz;

		interval = squared > POSE_EVERY_SECOND_METERS * POSE_EVERY_SECOND_METERS ? 4u
			: (squared > POSE_EVERY_FRAME_METERS * POSE_EVERY_FRAME_METERS ? 2u : 1u);
	}
	if (age < interval)
	{
		return;
	}
	if (age > POSE_STALE_FRAMES)
	{
		actor->feet_known = false;
	}
	update_pose(actors, actor);
	actor->pose_frame = actors->pose_clock;
}

// What of an actor is drawn
typedef enum
{
	ACTOR_PART_WHOLE,                  // all its triangles
	ACTOR_PART_FUR,                    // the skin that grows fur, in its shells
	ACTOR_PART_TUFTS                   // what is cut out beside it
} actor_part_t;

static void draw_actor(actors_t *actors, gpu_render_pass_t *pass, actor_t *actor, uint32_t color_sampler_slot,
	const float highlight_parameters[4], actor_part_t part)
{
	const actor_model_t *model = &actors->models[actors->types[actor->type].model];
	int bone_count = SDL_min(model->bone_count, ACTOR_MAX_BONES_DRAWN);
	actor_uniforms_t uniforms;
	actor_material_uniforms_t material;
	gpu_buffer_binding_t vertex_binding = { model->vertex_buffer, 0 };
	gpu_buffer_binding_t index_binding = { model->index_buffer, 0 };
	gpu_sampled_texture_t texture_binding = { model->texture, gpu.linear_repeat };
	uint32_t first_index = part == ACTOR_PART_TUFTS ? (uint32_t)model->fur_index_count : 0u;
	uint32_t index_count = part == ACTOR_PART_FUR ? (uint32_t)model->fur_index_count : (uint32_t)model->index_count - first_index;
	int shells = 0;

	if (index_count == 0u)
	{
		return;
	}
	ensure_pose(actors, actor);

	uniforms.placement[0] = actor->x;
	uniforms.placement[1] = actor->y - actor->root_lift;
	uniforms.placement[2] = actor->z;
	uniforms.placement[3] = actor->scale;
	SDL_memcpy(uniforms.rotation, actor->rotation, sizeof(uniforms.rotation));
	uniforms.highlight[0] = actor->id == actors->highlight_id ? 1.0f : 0.0f;
	uniforms.highlight[1] = uniforms.highlight[2] = uniforms.highlight[3] = 0.0f;
	if (part == ACTOR_PART_FUR)
	{
		float dx = actor->x - actors->pose_eye.x;
		float dy = uniforms.placement[1] + 0.5f * model->bounds_maximum.y * actor->scale - actors->pose_eye.y;
		float dz = actor->z - actors->pose_eye.z;

		shells = actor_fur_shells(SDL_sqrtf(dx * dx + dy * dy + dz * dz) / SDL_max(actor->scale, 0.01f), actors->fur_shells, &uniforms.highlight[2]);
		uniforms.highlight[1] = (float)shells;
	}
	SDL_memcpy(uniforms.bone_rows, actor->bone_rows, sizeof(float) * 12 * (size_t)bone_count);
	gpu_push_block(GPU_STAGE_VERTEX, 1, &uniforms,
		(uint32_t)(offsetof(actor_uniforms_t, bone_rows) + sizeof(float) * 12 * (size_t)SDL_max(bone_count, 1)));
	SDL_zero(material);
	SDL_memcpy(material.highlight_parameters, highlight_parameters, sizeof(material.highlight_parameters));
	material.alpha_tested = model->alpha_tested && part != ACTOR_PART_FUR ? 1 : 0;
	material.lighting_normals = part == ACTOR_PART_TUFTS ? 1 : 0;
	material.pbr = actors->pbr_shading && model->shaded ? 1 : 0;
	gpu_push_block(GPU_STAGE_FRAGMENT, 1, &material, sizeof(material));
	gpu_pass_index_binding(pass, &index_binding, model->index_size);
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, color_sampler_slot, &texture_binding, 1);
	if (color_sampler_slot == 3)
	{
		// The camera's pass: the tangents and the shading maps too
		gpu_buffer_binding_t vertex_bindings[2] = { { model->vertex_buffer, 0 }, { part == ACTOR_PART_FUR ? model->fur_buffer : model->tangent_buffer, 0 } };
		gpu_sampled_texture_t maps[3] =
		{
			{ model->normal_texture != NULL ? model->normal_texture : object_default_texture(OBJECT_DEFAULT_NORMAL), gpu.linear_repeat },
			{ model->orm_texture != NULL ? model->orm_texture : object_default_texture(OBJECT_DEFAULT_ORM), gpu.linear_repeat },
			{ model->emissive_texture != NULL ? model->emissive_texture : object_default_texture(OBJECT_DEFAULT_EMISSIVE), gpu.linear_repeat },
		};

		if (part == ACTOR_PART_FUR)
		{
			// (its strands in the emissive map's place: object.frag)
			maps[2].texture = actors->fur_strands;
		}
		gpu_pass_vertex_bindings(pass, 0, vertex_bindings, 2);
		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 5, maps, 3);
	}
	else
	{
		gpu_pass_vertex_bindings(pass, 0, &vertex_binding, 1);
	}
	// (an instance a shell, the skin the last)
	gpu_draw_indexed(pass, index_count, (uint32_t)shells + 1u, first_index, 0, 0);
}

void actors_draw(actors_t *actors, gpu_render_pass_t *pass, const camera_t *camera, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, gpu_texture_t *variation_texture, float time_seconds)
{
	frustum_t frustum;
	float highlight_parameters[4] = { actors->highlight_color[0], actors->highlight_color[1], actors->highlight_color[2], time_seconds };
	gpu_sampled_texture_t variation_binding = { variation_texture, gpu.linear_repeat };
	gpu_texture_t *cloud_shadows = clouds_shadow_texture();
	gpu_sampled_texture_t cloud_shadow_binding = { cloud_shadows != NULL ? cloud_shadows : variation_texture, gpu.linear_repeat };
	gpu_pipeline_t *bound = NULL;

	actors->drawn_count = 0;
	if (actors->count == 0)
	{
		return;
	}
	frustum = frustum_from_matrix(camera->view_projection);
	shadow_map_bind_for_shading(pass, shadow, near_shadow);
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 2, &variation_binding, 1);
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 4, &cloud_shadow_binding, 1);
	scene_ground_bind(pass, 8);
	actors->pose_eye = camera->eye_position;
	actors->pose_eye_known = true;
	for (int i = 0; i < actors->count; i++)
	{
		actor_t *actor = &actors->actors[i];
		vec3_t minimum;
		vec3_t maximum;
		gpu_pipeline_t *wanted;

		actor_bounds(actors, actor, &minimum, &maximum);
		if (!frustum_contains_box(&frustum, minimum, maximum))
		{
			continue;
		}
		// Its fur, and beside it what is cut out of its texture
		if (actors->models[actors->types[actor->type].model].fur_buffer != NULL && actors->fur_pipeline != NULL && actors->fur_strands != NULL)
		{
			gpu_pass_pipeline(pass, actors->two_sided_pipeline);
			lights_bind(pass);
			draw_actor(actors, pass, actor, 3, highlight_parameters, ACTOR_PART_TUFTS);
			gpu_pass_pipeline(pass, actors->fur_pipeline);
			lights_bind(pass);
			draw_actor(actors, pass, actor, 3, highlight_parameters, ACTOR_PART_FUR);
			bound = NULL;
			actors->drawn_count++;
			continue;
		}
		// Cut out textures (fur, feathers) are seen from both sides
		wanted = actors->models[actors->types[actor->type].model].alpha_tested ? actors->two_sided_pipeline : actors->pipeline;
		if (wanted != bound)
		{
			gpu_pass_pipeline(pass, wanted);
			lights_bind(pass);
			bound = wanted;
		}
		draw_actor(actors, pass, actor, 3, highlight_parameters, ACTOR_PART_WHOLE);
		actors->drawn_count++;
	}
}

void actors_mark_shadow(const actors_t *actors, shadow_map_t *shadow)
{
	frustum_t frustum = frustum_from_matrix(shadow->light_view_projection);

	// (the same boxes actors_render_shadow culls by: whatever it draws is
	// within one; they are generous, two reaches round, twice the height)
	for (int i = 0; i < actors->count; i++)
	{
		vec3_t minimum;
		vec3_t maximum;

		actor_bounds(actors, &actors->actors[i], &minimum, &maximum);
		if (frustum_contains_box(&frustum, minimum, maximum))
		{
			shadow_map_mark_moving(shadow, minimum, maximum);
		}
	}
}

void actors_render_shadow(actors_t *actors, gpu_render_pass_t *pass, const shadow_map_t *shadow)
{
	frustum_t frustum;
	static const float no_highlight[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

	actors->shadow_dirty = false;
	if (actors->count == 0)
	{
		return;
	}
	frustum = frustum_from_matrix(shadow->light_view_projection);
	gpu_pass_pipeline(pass, actors->shadow_pipeline);
	for (int i = 0; i < actors->count; i++)
	{
		actor_t *actor = &actors->actors[i];
		vec3_t minimum;
		vec3_t maximum;

		actor_bounds(actors, actor, &minimum, &maximum);
		if (frustum_contains_box(&frustum, minimum, maximum))
		{
			draw_actor(actors, pass, actor, 0, no_highlight, ACTOR_PART_WHOLE);
		}
	}
}

void actors_set_name(actors_t *actors, uint32_t id, const char *name, bool hostile)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		SDL_strlcpy(actors->actors[index].name, name != NULL ? name : "", sizeof(actors->actors[index].name));
		actors->actors[index].hostile = hostile;
	}
}

void actors_look_at(actors_t *actors, uint32_t id, float x, float z)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		// (looking at something: it stands for it)
		actors->actors[index].wandering = false;
		actors->actors[index].facing = true;
		actors->actors[index].face_x = x;
		actors->actors[index].face_z = z;
	}
}

void actors_stop_looking(actors_t *actors, uint32_t id)
{
	int index = actors_find(actors, id);

	if (index >= 0)
	{
		actors->actors[index].facing = false;
	}
}
