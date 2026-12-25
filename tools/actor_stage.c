// The actors' stage: an actor's clips tried without the game or a graphics
// card. The engine's own actors.c moves it, picks its clips, mixes them and
// bends its legs (included whole below, as it is: what is seen here is what
// it does), on a small ground of its own with slopes, stones and logs; a
// plain renderer draws it from the side, the front, above and beside, into
// a video, or a sheet of frames in a row. How far its feet slide while they
// are down, and how deep they go, is measured from the drawn pose.
//
//     tools/actor_stage --data DIR TYPE ACT [--video OUT.mp4] [--sheet OUT.png]
//                       [--from S] [--to S] [--frames N] [--columns N]
//                       [--view side|front|above|beside|DEGREES,UP] [--near METERS]
//                       [--shells N] [--up METERS] [--ahead METERS] [--trace] [--seed N]
//     tools/actor_stage --data DIR TYPE ACT --look OUT.png [--from S] [--size WxH]
//
// --look: one large picture, its fur in all its shells. --up, --ahead:
// looks at so high over its feet, so far ahead of its middle. --trace: what
// it does, each step.
//
// DIR holds actors.ini (or TYPE.ini) and actors/TYPE.pact. The acts:
// tools/actor_stage --list.

#include "../engine/actors.c"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "../game/game.h"
#include "actor_stage_ground.h"
#include "actor_stage_picture.h"

#define STEP_SECONDS (1.0f / 60.0f)
#define VAULT_BACK_METERS 7.0f             // so much further off it begins, to come at the ledge running
#define DOWN_METERS 0.006f                 // a sole this near the ground is down

typedef enum
{
	ACT_PLAY,                              // a clip by itself, on the spot (or moved as it was made for)
	ACT_ENGINE                             // the engine's walking, running, turning, jumping
} act_kind_t;

typedef struct
{
	const char *name;
	const char *what;
	act_kind_t kind;
	stage_scene_t scene;
	float seconds;
	const char *clip;                      // ACT_PLAY
} act_t;

static const act_t acts[] = {
	{ "stand", "standing", ACT_PLAY, STAGE_FLAT, 6.0f, "idle" },
	{ "eat", "eating", ACT_PLAY, STAGE_FLAT, 6.0f, "eat" },
	{ "lie", "lying down", ACT_PLAY, STAGE_FLAT, 3.0f, "lie_down" },
	{ "sleep", "asleep", ACT_PLAY, STAGE_FLAT, 7.0f, "sleep_idle" },
	{ "up", "getting up", ACT_PLAY, STAGE_FLAT, 2.5f, "get_up" },
	{ "break", "what it does between its walks", ACT_PLAY, STAGE_FLAT, 5.5f, "idle_break" },
	{ "roar", "roaring", ACT_PLAY, STAGE_FLAT, 3.0f, "roar" },
	{ "attack", "striking", ACT_PLAY, STAGE_FLAT, 2.0f, "attack" },
	{ "die", "dying", ACT_PLAY, STAGE_FLAT, 3.0f, "die" },
	{ "walk", "walking, straight", ACT_ENGINE, STAGE_FLAT, 5.0f, NULL },
	{ "turn", "turning on the spot, left then right", ACT_ENGINE, STAGE_FLAT, 7.0f, NULL },
	{ "curve", "walking round to the left, then to the right", ACT_ENGINE, STAGE_FLAT, 8.0f, NULL },
	{ "slope", "walking up a slope and along it", ACT_ENGINE, STAGE_SLOPE, 8.0f, NULL },
	{ "stones", "walking over low stones", ACT_ENGINE, STAGE_STONES, 7.0f, NULL },
	{ "jump", "the engine's jump, onto a ledge", ACT_ENGINE, STAGE_LEDGE, 5.0f, NULL },
	{ "trot", "trotting", ACT_ENGINE, STAGE_FLAT, 5.0f, NULL },
	{ "run", "running", ACT_ENGINE, STAGE_FLAT, 5.0f, NULL },
	{ "gaits", "standing, walk, trot, run and back", ACT_ENGINE, STAGE_FLAT, 11.0f, NULL },
	{ "leap", "running, over logs", ACT_ENGINE, STAGE_LOGS, 8.0f, NULL },
	{ "across", "running, its way round a log: over it", ACT_ENGINE, STAGE_LOGS, 8.0f, NULL },
	{ "vault", "running, onto a ledge", ACT_ENGINE, STAGE_LEDGE, 5.0f, NULL },
	{ "wild", "by its own mind (game/wild.c), someone after it", ACT_ENGINE, STAGE_WILD, 60.0f, NULL },
	{ "yard", "the same, chased into a fence with one side open", ACT_ENGINE, STAGE_WILD, 30.0f, NULL },
	{ "hunt", "a fox and a hare, each by its own mind (game/wild.c)", ACT_ENGINE, STAGE_WILD, 70.0f, NULL },
	{ "flee", "a bear by its own mind (game/bear.c), badly hurt: away, someone after it", ACT_ENGINE, STAGE_WILD, 24.0f, NULL },
	{ "charge", "a bear provoked: at someone who stands, then runs, then stands", ACT_ENGINE, STAGE_WILD, 40.0f, NULL },
	{ "circle", "trotting and running round curves", ACT_ENGINE, STAGE_FLAT, 12.0f, NULL }
};

// ---------------------------------------------------------------------------
// What the actors' code asks of the rest of the engine: the ground, from
// the stage; the graphics card, nothing

gpu_t gpu;
static char data_directory[400];
static const char *wanted_type;
static const stage_ground_t *stage_ground;
static float stage_way[8][2];
static int stage_way_count;
static int stage_way_jump = -1;
static int stage_rays;                     // cast so far
static navigation_t *stage_navigation;     // empty: what is asked of it is answered below

void file_io_data_path(const char *relative_path, char *path_out, size_t path_out_size)
{
	SDL_snprintf(path_out, path_out_size, "%s/%s", data_directory, relative_path);
}

// (told for actors.ini: the type's own file is looked for below)
bool file_io_data_file_exists(const char *relative_path)
{
	return true;
}

void *file_io_load_data_file(const char *relative_path, size_t *size_out)
{
	char path[600];
	void *data;

	SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, relative_path);
	data = SDL_LoadFile(path, size_out);
	if (data == NULL && SDL_strcmp(relative_path, "actors.ini") == 0)
	{
		SDL_snprintf(path, sizeof(path), "%s/%s.ini", data_directory, wanted_type);
		data = SDL_LoadFile(path, size_out);
	}
	return data;
}

gpu_shader_t *gpu_load_shader(const char *name, uint32_t samplers, uint32_t storage_buffers, uint32_t uniform_buffers)
{
	return (gpu_shader_t *)&gpu;
}

gpu_shader_t *lights_load_lit_shader(const char *name, uint32_t samplers, uint32_t storage_buffers, uint32_t uniform_buffers)
{
	return (gpu_shader_t *)&gpu;
}

gpu_pipeline_t *gpu_make_pipeline(const gpu_pipeline_info_t *info, const char *name)
{
	return (gpu_pipeline_t *)&gpu;
}

void gpu_release_shader(gpu_shader_t *shader)
{
}

void gpu_release_pipeline(gpu_pipeline_t *pipeline)
{
}

gpu_buffer_t *gpu_create_buffer(SDL_GPUBufferUsageFlags usage, uint32_t size)
{
	return (gpu_buffer_t *)&gpu;
}

void gpu_release_buffer(gpu_buffer_t *buffer)
{
}

void gpu_release_texture(gpu_texture_t *texture)
{
}

void gpu_upload_buffer(gpu_buffer_t *buffer, uint32_t offset, const void *data, size_t size)
{
}

void gpu_draw_indexed(gpu_render_pass_t *pass, uint32_t index_count, uint32_t instance_count, uint32_t first_index, int32_t vertex_offset,
	uint32_t first_instance)
{
}

void gpu_pass_index_binding(gpu_render_pass_t *pass, const gpu_buffer_binding_t *binding, SDL_GPUIndexElementSize index_size)
{
}

void gpu_pass_pipeline(gpu_render_pass_t *pass, gpu_pipeline_t *pipeline)
{
}

void gpu_pass_textures(gpu_render_pass_t *pass, gpu_stage_t stage, uint32_t first_slot, const SDL_GPUTextureSamplerBinding *textures, uint32_t count)
{
}

void gpu_pass_vertex_bindings(gpu_render_pass_t *pass, uint32_t first_slot, const gpu_buffer_binding_t *bindings, uint32_t count)
{
}

void gpu_push_block(gpu_stage_t stage, uint32_t block, const void *data, uint32_t size)
{
}

gpu_texture_t *clouds_shadow_texture(void)
{
	return NULL;
}

void frame_profile_path(uint64_t ticks, uint32_t actor, const char *type_name, int32_t expansions, const char *result, float distance)
{
}

void lights_bind(gpu_render_pass_t *pass)
{
}

void scene_ground_bind(gpu_render_pass_t *pass, uint32_t first)
{
}

void shadow_map_bind_for_shading(gpu_render_pass_t *pass, const shadow_map_t *far_shadow, const shadow_map_t *near_shadow)
{
}

void shadow_map_mark_moving(shadow_map_t *shadow, vec3_t minimum, vec3_t maximum)
{
}

gpu_texture_t *object_default_texture(object_default_texture_t which)
{
	return NULL;
}

void object_compute_tangents(const void *vertices, size_t stride, size_t position_offset, size_t normal_offset, size_t uv_offset,
	uint32_t vertex_count, const uint32_t *indices, uint32_t index_count, float *tangents_out)
{
	SDL_memset(tangents_out, 0, sizeof(float) * 4 * vertex_count);
}

void object_texture_bleed_transparent_colors(uint8_t *pixels, int width, int height)
{
}

uint32_t object_texture_packed_key(const uint8_t *packed, size_t packed_size, int width, int height, texture_cache_kind_t kind)
{
	return 0;
}

gpu_texture_t *object_texture_kept(const char *name, uint32_t key, int width, int height)
{
	return (gpu_texture_t *)&gpu;
}

gpu_texture_t *object_texture_upload(const uint8_t *pixels, int width, int height)
{
	return (gpu_texture_t *)&gpu;
}

gpu_texture_t *object_texture_upload_kept(const char *name, uint32_t key, const uint8_t *pixels, int width, int height, texture_cache_kind_t kind)
{
	return (gpu_texture_t *)&gpu;
}

bool physics_cast_segment(physics_t *physics, const float from[3], const float to[3], physics_cast_t *hit_out)
{
	// (what stands on the ground, looked at a centimeter apart)
	const float length = SDL_sqrtf((to[0] - from[0]) * (to[0] - from[0]) + (to[1] - from[1]) * (to[1] - from[1]) + (to[2] - from[2]) * (to[2] - from[2]));
	const int steps = SDL_max((int)(length / 0.01f), 1);

	stage_rays++;
	for (int k = 0; k <= steps; k++)
	{
		float share = (float)k / (float)steps;
		float ground = terrain_sample_height_meters(stage_ground->terrain, from[0] + (to[0] - from[0]) * share, from[2] + (to[2] - from[2]) * share);
		float top = stage_ground_top(stage_ground, from[0] + (to[0] - from[0]) * share, from[2] + (to[2] - from[2]) * share, ground);

		if (top > ground + 0.01f && from[1] + (to[1] - from[1]) * share <= top)
		{
			SDL_zerop(hit_out);
			for (int axis = 0; axis < 3; axis++)
			{
				hit_out->point[axis] = from[axis] + (to[axis] - from[axis]) * share;
			}
			hit_out->fraction = share;
			return true;
		}
	}
	return false;
}

bool physics_busy(const physics_t *physics)
{
	return false;
}

bool physics_walker_ground(physics_t *physics, float x, float z, float feet_height, float step_meters, bool around, float *height_out)
{
	return false;
}

bool water_ice_surface(const water_t *water, const terrain_t *terrain, float world_x, float world_z, float *height_out)
{
	return false;
}

bool water_sample(const water_t *water, float world_x, float world_z, float *depth_meters_out, float *velocity_x_out, float *velocity_z_out)
{
	*depth_meters_out = 0.0f;
	*velocity_x_out = 0.0f;
	*velocity_z_out = 0.0f;
	return false;
}

float navigation_surface_height_on(const navigation_t *navigation, const terrain_t *terrain, const navigation_agent_t *agent, float x,
	float z, float near_height, bool *object_out)
{
	float ground = terrain_sample_height_meters(terrain, x, z);
	float top = stage_ground_top(stage_ground, x, z, ground);
	bool on = top > ground + 0.002f && top <= near_height + (agent != NULL ? agent->step_meters : 0.4f);

	if (object_out != NULL)
	{
		*object_out = on;
	}
	return on ? top : ground;
}

float navigation_surface_height(const navigation_t *navigation, const terrain_t *terrain, const navigation_agent_t *agent, float x,
	float z, float near_height)
{
	return navigation_surface_height_on(navigation, terrain, agent, x, z, near_height, NULL);
}

bool navigation_passable(const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	const navigation_agent_t *agent, float x, float z, float near_height)
{
	// (what it cannot step on, its half width round)
	const float reach = agent != NULL ? agent->radius_meters : 0.1f;

	for (int k = 0; k < 9; k++)
	{
		float there_x = x + reach * (float)(k % 3 - 1);
		float there_z = z + reach * (float)(k / 3 - 1);

		if (stage_ground_top(stage_ground, there_x, there_z, 0.0f) > near_height + (agent != NULL ? agent->step_meters : 0.3f))
		{
			return false;
		}
	}
	return true;
}

bool navigation_step_passable(const navigation_t *navigation, const terrain_t *terrain, const water_t *water, const navigation_agent_t *agent,
	float from_x, float from_z, float height, float to_x, float to_z)
{
	return true;
}

bool navigation_line_passable(const navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	const navigation_agent_t *agent, float from_x, float from_z, float from_height, float to_x, float to_z, float *blocked_x,
	float *blocked_z, float *blocked_height)
{
	return true;
}

bool navigation_small_blocks_step(const navigation_t *navigation, const navigation_agent_t *agent, float from_x, float from_z, float to_x,
	float to_z, float *away_x_out, float *away_z_out)
{
	return false;
}

bool navigation_objects_near(const navigation_t *navigation, float x, float z)
{
	return true;
}

bool navigation_detail_near(const navigation_t *navigation, float x, float z)
{
	return true;
}

bool navigation_changed_since(navigation_t *navigation, const water_t *water, float minimum_x, float minimum_z,
	float maximum_x, float maximum_z, uint32_t generation)
{
	return false;
}

bool navigation_describe(navigation_t *navigation, const terrain_t *terrain, const water_t *water, const objects_t *objects,
	const navigation_agent_t *agent, float x, float z, float near_height, char *text_out, size_t text_size)
{
	text_out[0] = '\0';
	return true;
}

float navigation_obstacle_height(const navigation_t *navigation, const terrain_t *terrain, float x, float z)
{
	return terrain_sample_height_meters(terrain, x, z);
}

navigation_result_t navigation_find_flight_path(navigation_t *navigation, const terrain_t *terrain, float from_x, float from_z,
	float to_x, float to_z, float ceiling_height, float waypoints_out[NAVIGATION_MAX_WAYPOINTS][2], int *waypoint_count_out,
	bool *complete_out)
{
	return navigation_find_path(navigation, terrain, NULL, NULL, from_x, from_z, 0.0f, to_x, to_z, waypoints_out, waypoint_count_out, complete_out);
}

// The act's own way
navigation_result_t navigation_find_path(navigation_t *navigation, const terrain_t *terrain, const water_t *water,
	const navigation_agent_t *agent, float from_x, float from_z, float from_height, float to_x, float to_z,
	float waypoints_out[NAVIGATION_MAX_WAYPOINTS][2], int *waypoint_count_out, bool *complete_out)
{
	for (int k = 0; k < stage_way_count; k++)
	{
		waypoints_out[k][0] = stage_way[k][0];
		waypoints_out[k][1] = stage_way[k][1];
	}
	*waypoint_count_out = stage_way_count;
	*complete_out = true;
	return NAVIGATION_PATH_FOUND;
}

bool navigation_path_jump(const navigation_t *navigation, int waypoint, float *height_out)
{
	if (waypoint != stage_way_jump)
	{
		return false;
	}
	*height_out = STAGE_GROUND_METERS + STAGE_LEDGE_METERS;
	return true;
}

// ---------------------------------------------------------------------------
// What a mind (game/wild.c) asks of the engine and the game: the stage's one
// actor and someone after it

static actors_t *mind_actors;
static const act_t *mind_act;
static double mind_seconds;
static float chaser[2];
static bool chaser_steps;
static int mind_rounds;
static bool mind_told;
static float mind_light = 1.0f;

static bool mind_wanted(const act_t *act)
{
	return act->scene == STAGE_WILD;
}

// The one after it: stands, comes at a walk, rushes it, gives up, comes
// again
static void chaser_move(const actor_t *actor, float seconds)
{
	float dx = actor->x - chaser[0];
	float dz = actor->z - chaser[1];
	float distance = SDL_max(SDL_sqrtf(dx * dx + dz * dz), 0.01f);
	float speed = 0.0f;

	if (SDL_strcmp(mind_act->name, "yard") == 0)
	{
		speed = 5.0f;
	}
	else if (SDL_strcmp(mind_act->name, "hunt") == 0)
	{
		speed = 0.0f;
	}
	else if (SDL_strcmp(mind_act->name, "flee") == 0)
	{
		speed = 4.0f;
	}
	else if (SDL_strcmp(mind_act->name, "charge") == 0)
	{
		// (away from it, round the map's middle, so as not to leave it)
		speed = mind_seconds > 14.0 && mind_seconds < 26.0 ? -5.0f : 0.0f;
		if (speed < 0.0f)
		{
			float x = chaser[0] - 64.0f;
			float z = chaser[1] - 64.0f;
			float out = SDL_max(SDL_sqrtf(x * x + z * z), 0.01f);

			chaser[0] += (z / out - 0.3f * x / out) * -speed * seconds;
			chaser[1] += (-x / out - 0.3f * z / out) * -speed * seconds;
		}
		return;
	}
	else if (mind_seconds > 18.0)
	{
		speed = mind_seconds < 24.0 ? 1.5f : mind_seconds < 36.0 ? 6.0f : mind_seconds < 48.0 ? 0.0f : 3.0f;
	}
	chaser_steps = speed > 1.0f;
	if (distance > 1.0f)
	{
		chaser[0] += dx / distance * speed * seconds;
		chaser[1] += dz / distance * speed * seconds;
	}
}

bool potop_actor_stand_near(potop_t *potop, uint32_t id, float x, float z, float meters, float *x_out, float *z_out)
{
	*x_out = x;
	*z_out = z;
	return navigation_passable(stage_navigation, stage_ground->terrain, NULL, NULL, x, z, STAGE_GROUND_METERS);
}

void potop_actor_set_effort(potop_t *potop, uint32_t id, int effort)
{
}

bool potop_actor_go_to(potop_t *potop, uint32_t id, float x, float z)
{
	stage_way[0][0] = x;
	stage_way[0][1] = z;
	stage_way_count = 1;
	return actors_move_to(mind_actors, stage_navigation, stage_ground->terrain, NULL, id, x, z);
}

bool potop_actor_play(potop_t *potop, uint32_t id, const char *action)
{
	return actors_play(mind_actors, id, action);
}

static actor_t *mind_actor(uint32_t id)
{
	int index = actors_find(mind_actors, id);

	return index >= 0 ? &mind_actors->actors[index] : NULL;
}

// (as engine/senses.c; in the light there is: dusk for every third seed)
float potop_actor_sight(potop_t *potop, uint32_t id, float x, float y, float z, float visibility)
{
	const actor_t *actor = mind_actor(id);
	const actor_type_t *type;
	physics_cast_t hit;
	float from[3];
	float distance;

	if (actor == NULL)
	{
		return 0.0f;
	}
	visibility *= mind_light;
	type = &mind_actors->types[actor->type];
	from[0] = actor->x;
	from[1] = actor->y + 0.85f * type->height_meters;
	from[2] = actor->z;
	distance = SDL_sqrtf((x - from[0]) * (x - from[0]) + (z - from[2]) * (z - from[2]));
	if (distance >= type->sight_meters * visibility
		|| SDL_fabsf(wrap_angle(SDL_atan2f(x - from[0], z - from[2]) - actor->yaw_radians)) > 0.5f * degrees_to_radians(type->sight_degrees)
		|| physics_cast_segment(NULL, from, (float[3]){ x, y, z }, &hit))
	{
		return 0.0f;
	}
	distance /= type->sight_meters * visibility;
	return 1.0f - distance * distance;
}

bool potop_actor_kill(potop_t *potop, uint32_t id)
{
	return actors_kill(mind_actors, id);
}

bool potop_actor_leap(potop_t *potop, uint32_t id)
{
	return actors_leap(mind_actors, id);
}

bool potop_can_look(const potop_t *potop)
{
	return true;
}

float potop_actor_heading_reach(potop_t *potop, uint32_t id, float heading_radians, float meters, bool whole_body)
{
	return actors_heading_reach(mind_actors, id, heading_radians, meters, whole_body);
}

bool potop_actor_get(const potop_t *potop, uint32_t id, potop_actor_info_t *info_out)
{
	const actor_t *actor = mind_actor(id);

	SDL_zerop(info_out);
	if (actor == NULL)
	{
		return false;
	}
	info_out->dead = actors_is_dead(mind_actors, id);
	info_out->id = id;
	SDL_strlcpy(info_out->type_name, mind_actors->types[actor->type].name, sizeof(info_out->type_name));
	info_out->moving = actor->moving;
	info_out->wandering = actor->wandering;
	info_out->x = actor->x;
	info_out->y = actor->y;
	info_out->z = actor->z;
	info_out->yaw_radians = actor->yaw_radians;
	return true;
}

bool potop_actor_wander(potop_t *potop, uint32_t id, float heading_radians, float share)
{
	return actors_wander(mind_actors, id, heading_radians, share);
}

void potop_actor_stop(potop_t *potop, uint32_t id)
{
	actors_stop(mind_actors, id);
}

void potop_actor_set_pace(potop_t *potop, uint32_t id, int pace)
{
	actors_set_pace(mind_actors, id, (actor_pace_t)pace);
}

void potop_actor_look_at(potop_t *potop, uint32_t id, float x, float z)
{
	actors_look_at(mind_actors, id, x, z);
}

void potop_actor_stop_looking(potop_t *potop, uint32_t id)
{
	mind_actor(id)->facing = false;
}

float potop_actor_sees_player(potop_t *potop, uint32_t id)
{
	const actor_t *actor = mind_actor(id);
	float dx = chaser[0] - actor->x;
	float dz = chaser[1] - actor->z;
	float off = SDL_fabsf(wrap_angle(SDL_atan2f(dx, dz) - actor->yaw_radians));

	return off < 1.9f ? SDL_max(1.0f - SDL_sqrtf(dx * dx + dz * dz) / 40.0f, 0.0f) : 0.0f;
}

int potop_noises_heard(const potop_t *potop, float x, float y, float z, double since_seconds, potop_noise_t *noises_out, int maximum)
{
	if (!chaser_steps)
	{
		return 0;
	}
	SDL_zerop(noises_out);
	noises_out->kind = POTOP_NOISE_STEP;
	noises_out->x = chaser[0];
	noises_out->z = chaser[1];
	noises_out->radius_meters = 15.0f;
	return 1;
}

double potop_world_time(const potop_t *potop)
{
	return mind_seconds;
}

void potop_camera_get(const potop_t *potop, potop_camera_info_t *info_out)
{
	SDL_zerop(info_out);
	info_out->first_person = true;
	info_out->walker_x = chaser[0];
	info_out->walker_z = chaser[1];
}

int potop_actors_near(const potop_t *potop, float x, float z, float radius, uint32_t *ids_out, int maximum)
{
	int count = 0;

	for (int i = 0; i < mind_actors->count && count < maximum; i++)
	{
		float dx = mind_actors->actors[i].x - x;
		float dz = mind_actors->actors[i].z - z;

		if (dx * dx + dz * dz <= radius * radius)
		{
			ids_out[count++] = mind_actors->actors[i].id;
		}
	}
	return count;
}

float potop_world_extent_meters(const potop_t *potop)
{
	return (float)stage_ground->terrain->size;
}

bool potop_console_add_command(potop_t *potop, const char *name, const char *usage, const char *help,
	void (*function)(void *user, const char *arguments), void *user)
{
	return true;
}

bool potop_actor_heading_free(potop_t *potop, uint32_t id, float heading_radians, float meters)
{
	return actors_heading_reach(mind_actors, id, heading_radians, meters, true) >= meters;
}

void potop_actor_set_running(potop_t *potop, uint32_t id, bool running)
{
	actors_set_running(mind_actors, id, running);
}

uint32_t potop_actor_spawn(potop_t *potop, const char *type_name, float x, float z, float yaw_radians)
{
	return 0;
}

void potop_light_at(const potop_t *potop, float x, float y, float z, potop_light_info_t *light_out)
{
	SDL_zerop(light_out);
}

void potop_notify(potop_t *potop, const char *text, float seconds, potop_notify_style_t style)
{
	if (mind_told)
	{
		printf("event %.2f 0 told: %s\n", mind_seconds, text);
	}
}

float potop_world_ground_height(const potop_t *potop, float x, float z)
{
	return terrain_sample_height_meters(stage_ground->terrain, x, z);
}

void game_trace_event(game_t *game, potop_t *potop, uint32_t actor_id, const char *text)
{
	mind_rounds++;
	if (mind_told && SDL_strcmp(text, "wild_round") != 0)
	{
		printf("event %.2f %u %s\n", mind_seconds, actor_id, text);
	}
}

// ---------------------------------------------------------------------------
// Its feet

// What a foot has done
typedef struct
{
	int bone;
	float sole[2][3];                      // the toes' joint and tip, down on the ground, in the model's space
	bool down;
	float place[2];                        // where it was the frame before
	float slid;                            // this time down
	float slid_most;
	float slid_sum;
	int times_down;
	float deepest;
	float deepest_at;                      // seconds
	float low;                             // its height over the ground now
} foot_track_t;

typedef struct
{
	foot_track_t feet[ACTOR_MAX_LEGS];
	int count;
} tracks_t;

static void to_world(const actor_t *actor, const float *rows, const float point[3], float out[3])
{
	float p[3];

	for (int k = 0; k < 3; k++)
	{
		p[k] = (rows[k * 4] * point[0] + rows[k * 4 + 1] * point[1] + rows[k * 4 + 2] * point[2] + rows[k * 4 + 3]) * actor->scale;
	}
	quaternion_rotate(actor->rotation, p, out);
	out[0] += actor->x;
	out[1] += actor->y - actor->root_lift;
	out[2] += actor->z;
}

static void tracks_begin(tracks_t *tracks, const actor_model_t *model)
{
	SDL_zerop(tracks);
	for (int b = 0; b < model->bone_count && tracks->count < ACTOR_MAX_LEGS; b++)
	{
		if (SDL_strncasecmp(model->bones[b].name, "toe", 3) == 0)
		{
			foot_track_t *foot = &tracks->feet[tracks->count++];

			foot->bone = b;
			for (int k = 0; k < 2; k++)
			{
				// (its joint's place as it stands, out of the inverse bind)
				foot->sole[k][0] = -model->bones[b].inverse_bind[3];
				foot->sole[k][1] = 0.0f;
				foot->sole[k][2] = -model->bones[b].inverse_bind[11] + 0.026f * (float)k;
			}
		}
	}
}

static void tracks_step(tracks_t *tracks, const actor_t *actor, const stage_ground_t *ground, const terrain_t *terrain, float seconds)
{
	for (int i = 0; i < tracks->count; i++)
	{
		foot_track_t *foot = &tracks->feet[i];
		const float *rows = &actor->bone_rows[foot->bone * 12];
		float p[2][3];
		float under[2];
		int lower;

		for (int k = 0; k < 2; k++)
		{
			to_world(actor, rows, foot->sole[k], p[k]);
			under[k] = p[k][1] - stage_ground_top(ground, p[k][0], p[k][2], terrain_sample_height_meters(terrain, p[k][0], p[k][2]));
		}
		lower = under[1] < under[0] ? 1 : 0;
		foot->low = under[lower];
		if (under[lower] < foot->deepest)
		{
			foot->deepest = under[lower];
			foot->deepest_at = seconds;
		}
		if (under[0] < DOWN_METERS)
		{
			if (foot->down)
			{
				float x = p[0][0] - foot->place[0];
				float z = p[0][2] - foot->place[1];

				foot->slid += SDL_sqrtf(x * x + z * z);
			}
			else
			{
				foot->slid = 0.0f;
				foot->times_down++;
			}
			foot->down = true;
		}
		else if (foot->down)
		{
			foot->down = false;
			foot->slid_most = SDL_max(foot->slid_most, foot->slid);
			foot->slid_sum += foot->slid;
		}
		foot->place[0] = p[0][0];
		foot->place[1] = p[0][2];
	}
}

static void tracks_tell(const tracks_t *tracks, const actor_model_t *model)
{
	for (int i = 0; i < tracks->count; i++)
	{
		const foot_track_t *foot = &tracks->feet[i];
		int over = foot->times_down - (foot->down ? 1 : 0);

		printf("  %-16s down %2d times, slides %.1f cm each (the most %.1f), deepest %.1f cm (at %.2f s)\n", model->bones[foot->bone].name, foot->times_down,
			(double)(over > 0 ? 100.0f * foot->slid_sum / (float)over : 100.0f * foot->slid), (double)(100.0f * SDL_max(foot->slid_most, foot->slid)),
			(double)(100.0f * foot->deepest), (double)foot->deepest_at);
	}
}

// ---------------------------------------------------------------------------
// The acts

// What an act has it do at a time
static void direct(const act_t *act, actors_t *actors, uint32_t id, const terrain_t *terrain, float seconds, float before)
{
	navigation_t *navigation = stage_navigation;
	actor_t *actor = &actors->actors[actors_find(actors, id)];

	if (act->kind == ACT_PLAY && before < 0.0f)
	{
		actors_play(actors, id, act->clip);
	}
	if (SDL_strcmp(act->name, "turn") == 0)
	{
		if (before < 0.5f && seconds >= 0.5f)
		{
			actors_look_at(actors, id, actor->x - 1.0f, actor->z - 6.0f);
			actor->yaw_radians = 0.05f;
			actors_look_at(actors, id, actor->x + 0.8f, actor->z - 6.0f);
		}
		if (before < 3.8f && seconds >= 3.8f)
		{
			actors_look_at(actors, id, actor->x - 0.4f, actor->z + 6.0f);
		}
	}
	else if (SDL_strcmp(act->name, "curve") == 0)
	{
		const actor_type_t *type = &actors->types[actor->type];
		float rate = degrees_to_radians(type->walk_turn_degrees) * type->walk_meters_per_second / type->walk_cycle_meters;

		// (always a little further round: a wanderer's walk)
		actors_wander(actors, id, wrap_angle(actor->yaw_radians + (seconds < 4.0f ? 1.0f : -1.0f) * SDL_min(3.0f * rate, 1.4f)), 1.0f);
	}
	else if (mind_wanted(act))
	{
		// (its mind, below; asked to leap as "foxes leap" does)
		if (before < 3.0f && seconds >= 3.0f)
		{
			actors_leap(actors, id);
		}
	}
	else if (SDL_strcmp(act->name, "gaits") == 0)
	{
		if (before < 0.5f && seconds >= 0.5f)
		{
			actors_move_to(actors, navigation, terrain, NULL, id, stage_way[stage_way_count - 1][0], stage_way[stage_way_count - 1][1]);
		}
		actors_set_pace(actors, id, seconds < 2.3f || seconds >= 8.0f ? ACTOR_PACE_WALK : seconds < 4.3f || seconds >= 6.6f ? ACTOR_PACE_TROT : ACTOR_PACE_RUN);
		if (before < 9.5f && seconds >= 9.5f)
		{
			actors_stop(actors, id);
		}
	}
	else if (act->kind == ACT_ENGINE && before < 0.3f && seconds >= 0.3f)
	{
		actors_set_pace(actors, id, SDL_strcmp(act->name, "trot") == 0 || SDL_strcmp(act->name, "circle") == 0 ? ACTOR_PACE_TROT
			: SDL_strcmp(act->name, "run") == 0 || act->scene == STAGE_LOGS || SDL_strcmp(act->name, "vault") == 0 ? ACTOR_PACE_RUN : ACTOR_PACE_WALK);
		actors_move_to(actors, navigation, terrain, NULL, id, stage_way[stage_way_count - 1][0], stage_way[stage_way_count - 1][1]);
	}
}

static void way_of(const act_t *act, const actor_type_t *type)
{
	stage_way_count = 2;
	stage_way_jump = -1;
	stage_way[0][0] = stage_way[1][0] = STAGE_START_X;
	stage_way[0][1] = STAGE_START_Z;
	stage_way[1][1] = STAGE_START_Z + (act->seconds + 1.0f) * type->walk_meters_per_second;
	if (SDL_strcmp(act->name, "trot") == 0 || SDL_strcmp(act->name, "run") == 0 || SDL_strcmp(act->name, "leap") == 0 || SDL_strcmp(act->name, "gaits") == 0)
	{
		stage_way_count = 1;
		stage_way[0][1] = STAGE_START_Z + 34.0f;
	}
	if (SDL_strcmp(act->name, "across") == 0)
	{
		// (the first log's end, then the second's, as a walker goes)
		static const float corners[5][2] = { { 1.5f, 6.0f }, { 1.5f, 7.0f }, { -1.7f, 14.0f }, { -1.7f, 15.0f }, { 0.0f, 28.0f } };

		stage_way_count = 5;
		for (int k = 0; k < 5; k++)
		{
			stage_way[k][0] = STAGE_START_X + corners[k][0];
			stage_way[k][1] = STAGE_START_Z + corners[k][1];
		}
	}
	if (SDL_strcmp(act->name, "circle") == 0)
	{
		// (round corners: trotting, then at a run)
		static const float corners[7][2] = { { 0.0f, 7.0f }, { 6.0f, 10.0f }, { 9.0f, 4.0f }, { 2.0f, 1.0f }, { -9.0f, 6.0f }, { -9.0f, 18.0f }, { 8.0f, 20.0f } };

		stage_way_count = 7;
		for (int k = 0; k < 7; k++)
		{
			stage_way[k][0] = STAGE_START_X + corners[k][0];
			stage_way[k][1] = STAGE_START_Z + corners[k][1];
		}
	}
	if (act->scene == STAGE_SLOPE)
	{
		stage_way_count = 3;
		stage_way[1][1] = STAGE_START_Z + 3.6f;
		stage_way[2][0] = STAGE_START_X + 4.0f;
		stage_way[2][1] = STAGE_START_Z + 4.0f;
	}
	if (act->scene == STAGE_LEDGE)
	{
		stage_way_count = 4;
		stage_way_jump = 2;
		stage_way[1][1] = STAGE_LEDGE_Z - 0.50f;
		stage_way[2][0] = stage_way[3][0] = STAGE_START_X;
		stage_way[2][1] = STAGE_LEDGE_Z + 0.35f;
		stage_way[3][1] = STAGE_LEDGE_Z + 1.6f;
		// (at a run: from further off, and with room to land)
		if (SDL_strcmp(act->name, "vault") == 0)
		{
			stage_way[0][1] = STAGE_START_Z - VAULT_BACK_METERS;
			stage_way[3][1] = STAGE_LEDGE_Z + 9.0f;
		}
	}
}

// The mesh as the pose has it, in the world
static void pose_mesh(const actor_t *actor, stage_mesh_t *mesh)
{
	#pragma omp parallel for schedule(static)
	for (uint32_t v = 0; v < mesh->vertex_count; v++)
	{
		const actor_file_vertex_t *from = &mesh->source[v];
		float rows[12] = { 0.0f };
		float normal[3];

		for (int k = 0; k < ACTOR_FILE_INFLUENCES; k++)
		{
			const float *bone = &actor->bone_rows[from->bones[k] * 12];

			for (int m = 0; from->weights[k] > 0 && m < 12; m++)
			{
				rows[m] += bone[m] * (float)from->weights[k] / 255.0f;
			}
		}
		to_world(actor, rows, from->position, mesh->places[v]);
		for (int k = 0; k < 3; k++)
		{
			normal[k] = rows[k * 4] * from->normal[0] + rows[k * 4 + 1] * from->normal[1] + rows[k * 4 + 2] * from->normal[2];
		}
		quaternion_rotate(actor->rotation, normal, mesh->normals[v]);
		for (int k = 0; k < 3; k++)
		{
			const float *fur = mesh->fur[v];

			normal[k] = rows[k * 4] * fur[0] + rows[k * 4 + 1] * fur[1] + rows[k * 4 + 2] * fur[2];
		}
		quaternion_rotate(actor->rotation, normal, mesh->combed[v]);
	}
}

typedef struct
{
	const char *type;
	const char *act;
	const char *video;
	const char *sheet;
	const char *look;
	const char *view;
	int width;
	int height;
	int shells;                            // -1: a look's all, the others' none
	float up;
	float ahead;
	float from;
	float to;
	int frames;
	int columns;
	float near_meters;
	bool trace;
	int seed;                              // a mind's acts: another beginning (0: the act's own)
} options_t;

static int perform(const options_t *options, const act_t *act)
{
	actors_t *actors = SDL_calloc(1, sizeof(actors_t));
	terrain_t terrain;
	stage_ground_t ground;
	stage_mesh_t mesh = { 0 };
	stage_picture_t picture = { 0 };
	tracks_t tracks;
	uint32_t id;
	int type;
	int frame_count;
	int shown = 0;
	char path[600];
	FILE *video = NULL;
	stage_sheet_t sheet = { 0 };
	const actor_model_t *model;

	stage_navigation = SDL_calloc(1, sizeof(navigation_t));
	if (actors == NULL || stage_navigation == NULL || !stage_ground_create(&ground, &terrain, act->scene))
	{
		return 1;
	}
	stage_ground = &ground;
	wanted_type = options->type;
	if (!actors_create(actors, NULL) || (type = actors_find_type(actors, options->type)) < 0 || actors->types[type].model < 0)
	{
		fprintf(stderr, "No actor '%s' in %s\n", options->type, data_directory);
		return 1;
	}
	// (any: physics_cast_segment here does not look at it)
	actors->physics = (physics_t *)&gpu;
	way_of(act, &actors->types[type]);
	actors->look_terrain = &terrain;
	mind_actors = actors;
	mind_act = act;
	chaser[0] = 60.0f;
	chaser[1] = 20.0f;
	id = actors_add(actors, &terrain, type, STAGE_START_X, STAGE_START_Z - (SDL_strcmp(act->name, "vault") == 0 ? VAULT_BACK_METERS : 0.0f), 0.0f);
	if (mind_wanted(act))
	{
		bool yard = SDL_strcmp(act->name, "yard") == 0;

		// (in the middle; in the yard's mouth, the one after it behind it)
		actors->actors[0].x = 64.0f;
		actors->actors[0].z = yard ? 48.0f : 40.0f;
		chaser[1] = yard ? 38.0f : 10.0f;
		chaser[0] = 64.0f;
		if (options->seed > 0)
		{
			actors->actors[0].x = 20.0f + (float)(options->seed * 37 % 88);
			actors->actors[0].z = 20.0f + (float)(options->seed * 53 % 88);
			chaser[0] = actors->actors[0].x + 9.0f * SDL_sinf((float)options->seed);
			chaser[1] = actors->actors[0].z + 9.0f * SDL_cosf((float)options->seed);
		}
		if (SDL_strcmp(act->name, "charge") == 0)
		{
			chaser[0] = actors->actors[0].x + 25.0f * SDL_sinf((float)options->seed);
			chaser[1] = actors->actors[0].z + 25.0f * SDL_cosf((float)options->seed);
		}
		if (SDL_strcmp(act->name, "hunt") == 0)
		{
			int other = actors_find_type(actors, SDL_strcmp(options->type, "hare") == 0 ? "fox" : "hare");
			float way = 1.3f * (float)options->seed;

			// (no one else about; for every other seed someone who stands by
			// and looks on)
			chaser[0] = chaser[1] = -1000.0f;
			if (options->seed % 2 == 1)
			{
				chaser[0] = 64.0f + 17.0f * SDL_sinf(way + 1.2f);
				chaser[1] = 64.0f + 17.0f * SDL_cosf(way + 1.2f);
			}
			mind_light = options->seed % 3 == 0 ? 0.3f : 1.0f;
			actors->actors[0].x = 64.0f;
			actors->actors[0].z = 64.0f;
			if (other < 0 || actors_add(actors, &terrain, other, 64.0f + 22.0f * SDL_sinf(way), 64.0f + 22.0f * SDL_cosf(way), 2.1f * (float)options->seed) == 0)
			{
				fprintf(stderr, "hunt: no fox or no hare in %s (their .ini and .pact in actors/)\n", data_directory);
				return 1;
			}
		}
	}
	model = &actors->models[actors->types[type].model];
	tracks_begin(&tracks, model);
	SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, actors->types[type].model_path);
	if (id == 0 || !stage_mesh_load(&mesh, path))
	{
		fprintf(stderr, "Cannot read %s\n", path);
		return 1;
	}
	if (options->video != NULL)
	{
		char command[1200];

		stage_picture_create(&picture, STAGE_VIDEO_WIDTH, STAGE_VIDEO_HEIGHT, SDL_max(options->shells, 0));
		SDL_snprintf(command, sizeof(command), "ffmpeg -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r 60 -i - -c:v libx264 -crf 20 -preset fast "
			"-pix_fmt yuv420p -movflags +faststart '%s'", STAGE_VIDEO_WIDTH, STAGE_VIDEO_HEIGHT, options->video);
		video = popen(command, "w");
	}
	else if (options->look != NULL)
	{
		stage_picture_create(&picture, options->width, options->height, options->shells < 0 ? 24 : options->shells);
	}
	else if (options->sheet != NULL)
	{
		stage_picture_create(&picture, STAGE_CELL_WIDTH, STAGE_CELL_HEIGHT, SDL_max(options->shells, 0));
		stage_sheet_create(&sheet, options->frames, options->columns);
	}
	frame_count = (int)(act->seconds / STEP_SECONDS);
	for (int frame = 0; frame < frame_count; frame++)
	{
		float seconds = (float)frame * STEP_SECONDS;
		actor_t *actor = &actors->actors[actors_find(actors, id)];
		stage_eye_t eye;
		bool wanted = options->look != NULL ? shown == 0 && seconds >= options->from : options->sheet != NULL && shown < options->frames
			&& seconds >= options->from + (options->to - options->from) * (float)shown / (float)SDL_max(options->frames - 1, 1) - 1e-4f;

		direct(act, actors, id, &terrain, seconds, seconds - STEP_SECONDS);
		if (mind_wanted(act))
		{
			static game_t game;

			game.wild_random = frame == 0 ? 0x9e3779b9u + (uint32_t)options->seed * 7919u : game.wild_random;
			mind_seconds = seconds;
			chaser_move(actor, STEP_SECONDS);
			mind_told = options->trace;
			game_update_wild(&game, (potop_t *)&gpu, STEP_SECONDS);
			if (SDL_strcmp(act->name, "flee") == 0 || SDL_strcmp(act->name, "charge") == 0)
			{
				game_update_bears(&game, (potop_t *)&gpu, STEP_SECONDS);
				if (frame == 60)
				{
					game_bear_hurt(&game, (potop_t *)&gpu, id, act->name[0] == 'f' ? 0.2f : 0.9f, true);
				}
				if (options->trace && game.bear_count > 0)
				{
					printf("bear %.3f %s %.2f %.2f chaser %.2f %.2f far %.2f speed %.2f in %.2f path %d clip %s\n", (double)seconds, game_bear_state_name(game.bears[0].state),
						(double)actor->x, (double)actor->z, (double)chaser[0], (double)chaser[1], (double)SDL_sqrtf((actor->x - chaser[0]) * (actor->x - chaser[0])
						+ (actor->z - chaser[1]) * (actor->z - chaser[1])), (double)actor->speed, (double)(stage_ground_top(&ground, actor->x, actor->z, 1.0f) - actor->y),
						game.bears[0].on_path, model->actions[actor->action].name);
				}
			}
			for (int i = 1; i < game.wild_count && options->trace; i++)
			{
				const actor_t *second = mind_actor(game.wild[i].actor_id);

				printf("other %.3f %s %.2f %.2f speed %.2f clip %s\n", (double)seconds, game_wild_state_name(game.wild[i].state), (double)second->x, (double)second->z,
					(double)second->speed, mind_actors->models[mind_actors->types[second->type].model].actions[second->action].name);
			}
			if (options->trace && game.wild_count > 0)
			{
				printf("mind %.3f %s %.2f %.2f chaser %.2f %.2f rays %d rounds %d speed %.2f in %.2f clip %s\n", (double)seconds, game_wild_state_name(game.wild[0].state),
					(double)actor->x, (double)actor->z, (double)chaser[0], (double)chaser[1], stage_rays, mind_rounds, (double)actor->speed,
					(double)(stage_ground_top(&ground, actor->x, actor->z, 1.0f) - actor->y), model->actions[actor->action].name);
			}
		}
		if (act->kind == ACT_ENGINE)
		{
			actors_move(actors, stage_navigation, &terrain, NULL, STEP_SECONDS);
		}
		actors_update(actors, STEP_SECONDS);
		update_pose(actors, actor);
		if (options->trace)
		{
			printf("%.3f x %.2f z %.2f y %.3f yaw %.2f speed %.2f %s %.3f, before %s, jump %d%s, waypoint %d of %d\n", (double)seconds, (double)actor->x,
				(double)actor->z, (double)actor->y, (double)actor->yaw_radians, (double)actor->speed, model->actions[actor->action].name, (double)actor->action_seconds,
				actor->previous_action >= 0 ? model->actions[actor->previous_action].name : "-", actor->jump_phase, actor->leaping ? " leaping" : "",
				actor->path_index, actor->path_count);
		}
		if (seconds >= options->from && seconds <= options->to)
		{
			tracks_step(&tracks, actor, &ground, &terrain, seconds);
		}
		// (a video is of --from to --to too)
		if (video != NULL ? seconds < options->from || seconds > options->to : !wanted)
		{
			continue;
		}
		pose_mesh(actor, &mesh);
		eye.at[0] = actor->x;
		eye.at[1] = actor->y + options->up;
		eye.at[2] = actor->z;
		eye.yaw = actor->yaw_radians;
		eye.at[0] += SDL_sinf(eye.yaw) * options->ahead;
		eye.at[2] += SDL_cosf(eye.yaw) * options->ahead;
		// (the jumps seen from a height that stays)
		if (act->scene == STAGE_LOGS || act->scene == STAGE_LEDGE)
		{
			eye.at[1] = terrain_sample_height_meters(&terrain, actor->x, actor->z) + (act->scene == STAGE_LEDGE ? 0.45f : 0.35f);
		}
		eye.turning = SDL_strcmp(act->name, "turn") == 0 || SDL_strcmp(act->name, "curve") == 0 || SDL_strcmp(act->name, "circle") == 0 || mind_wanted(act);
		if (video != NULL)
		{
			stage_picture_video(&picture, &mesh, &ground, &eye);
			fwrite(picture.pixels, 3, (size_t)picture.width * (size_t)picture.height, video);
		}
		else
		{
			stage_picture_view(&picture, &mesh, &ground, &eye, options->view, options->near_meters);
			if (options->look != NULL)
			{
				stage_picture_save(&picture, options->look);
				break;
			}
			stage_sheet_put(&sheet, shown, &picture);
		}
		shown++;
	}
	printf("%s, %s: %s\n", options->type, act->name, act->what);
	tracks_tell(&tracks, model);
	if (video != NULL && pclose(video) != 0)
	{
		fprintf(stderr, "ffmpeg did not write %s\n", options->video);
		return 1;
	}
	if (options->sheet != NULL && options->video == NULL && options->look == NULL && !stage_sheet_save(&sheet, options->sheet))
	{
		fprintf(stderr, "Cannot write %s\n", options->sheet);
		return 1;
	}
	stage_picture_destroy(&picture);
	stage_mesh_destroy(&mesh);
	stage_ground_destroy(&ground, &terrain);
	actors_destroy(actors);
	SDL_free(actors);
	SDL_free(stage_navigation);
	return 0;
}

int main(int argc, char **argv)
{
	options_t options = { .view = "side", .from = 0.0f, .to = 0.0f, .frames = 12, .columns = 4, .near_meters = 2.2f, .width = 1280, .height = 800, .shells = -1, .up = 0.24f };
	const act_t *act = NULL;

	SDL_strlcpy(data_directory, ".", sizeof(data_directory));
	for (int k = 1; k < argc; k++)
	{
		const char *value = k + 1 < argc ? argv[k + 1] : "";

		if (SDL_strcmp(argv[k], "--list") == 0)
		{
			for (size_t a = 0; a < SDL_arraysize(acts); a++)
			{
				printf("  %-8s %s\n", acts[a].name, acts[a].what);
			}
			return 0;
		}
		if (SDL_strcmp(argv[k], "--seed") == 0)
		{
			options.seed = SDL_atoi(value);
			k++;
			continue;
		}
		if (SDL_strcmp(argv[k], "--trace") == 0)
		{
			options.trace = true;
			continue;
		}
		if (argv[k][0] != '-')
		{
			if (options.type == NULL)
			{
				options.type = argv[k];
			}
			else
			{
				options.act = argv[k];
			}
			continue;
		}
		k++;
		if (SDL_strcmp(argv[k - 1], "--data") == 0)
		{
			SDL_strlcpy(data_directory, value, sizeof(data_directory));
		}
		else if (SDL_strcmp(argv[k - 1], "--video") == 0)
		{
			options.video = value;
		}
		else if (SDL_strcmp(argv[k - 1], "--sheet") == 0)
		{
			options.sheet = value;
		}
		else if (SDL_strcmp(argv[k - 1], "--look") == 0)
		{
			options.look = value;
		}
		else if (SDL_strcmp(argv[k - 1], "--shells") == 0)
		{
			options.shells = SDL_clamp(SDL_atoi(value), 0, 32);
		}
		else if (SDL_strcmp(argv[k - 1], "--up") == 0)
		{
			options.up = (float)SDL_atof(value);
		}
		else if (SDL_strcmp(argv[k - 1], "--ahead") == 0)
		{
			options.ahead = (float)SDL_atof(value);
		}
		else if (SDL_strcmp(argv[k - 1], "--size") == 0)
		{
			if (sscanf(value, "%dx%d", &options.width, &options.height) != 2 || options.width < 16 || options.height < 16 || options.width > 4096
				|| options.height > 4096)
			{
				fprintf(stderr, "--size WxH\n");
				return 1;
			}
		}
		else if (SDL_strcmp(argv[k - 1], "--view") == 0)
		{
			options.view = value;
		}
		else if (SDL_strcmp(argv[k - 1], "--from") == 0)
		{
			options.from = (float)SDL_atof(value);
		}
		else if (SDL_strcmp(argv[k - 1], "--to") == 0)
		{
			options.to = (float)SDL_atof(value);
		}
		else if (SDL_strcmp(argv[k - 1], "--frames") == 0)
		{
			options.frames = SDL_clamp(SDL_atoi(value), 1, 64);
		}
		else if (SDL_strcmp(argv[k - 1], "--columns") == 0)
		{
			options.columns = SDL_clamp(SDL_atoi(value), 1, 12);
		}
		else if (SDL_strcmp(argv[k - 1], "--near") == 0)
		{
			options.near_meters = (float)SDL_atof(value);
		}
		else
		{
			fprintf(stderr, "What is '%s'?\n", argv[k - 1]);
			return 1;
		}
	}
	for (size_t a = 0; options.act != NULL && a < SDL_arraysize(acts); a++)
	{
		if (SDL_strcmp(options.act, acts[a].name) == 0)
		{
			act = &acts[a];
		}
	}
	if (options.type == NULL || act == NULL)
	{
		fprintf(stderr, "Usage: actor_stage --data DIR TYPE ACT [--video OUT.mp4] [--sheet OUT.png] (--list: the acts)\n");
		return 1;
	}
	if (options.to <= options.from)
	{
		options.to = act->seconds - 0.05f;
	}
	return perform(&options, act);
}
