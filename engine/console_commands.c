// The console's commands (console.h): the same in the game and in the
// editor. Answers go through SDL_Log: into the console and the terminal
// alike.

#include "console.h"
#include "profile.h"

#include <SDL3/SDL.h>

#include "potop_engine.h"
#include "map_file.h"
#include "road_lay.h"
#include "scatter_stones.h"
#include "scatter_test.h"
#include "soils.h"

#define LOOKED_AT_METERS 500.0f
#define SPAWNED_MOST 64                    // "spawn"'s, at once
#define SPAWN_ROW 8                        // so many side by side
#define SPAWN_APART_METERS 1.5f


// The next word of a command line; false at the end
static bool next_word(const char **cursor, char *word_out, size_t word_out_size)
{
	const char *start = *cursor;
	size_t length = 0;

	while (*start == ' ' || *start == '\t')
	{
		start++;
	}
	if (*start == '\0')
	{
		*cursor = start;
		return false;
	}
	while (start[length] != '\0' && start[length] != ' ' && start[length] != '\t')
	{
		length++;
	}
	SDL_strlcpy(word_out, start, SDL_min(length + 1, word_out_size));
	*cursor = start + length;
	return true;
}

static bool read_number(const char *text, float *value_out)
{
	char *end = NULL;
	double value = SDL_strtod(text, &end);

	if (end == text || (end != NULL && *end != '\0'))
	{
		return false;
	}
	*value_out = (float)value;
	return true;
}

// section.key, or a key alone where only one section has it
static bool find_setting(const char *name, char *section_out, size_t section_out_size, const char **key_out)
{
	const char *dot = SDL_strchr(name, '.');
	const char *section;
	const char *key;
	int found = 0;
	char options[512];

	options[0] = '\0';
	for (size_t i = 0; settings_field_name(i, &section, &key); i++)
	{
		bool match;

		if (dot != NULL)
		{
			match = SDL_strlen(section) == (size_t)(dot - name) && SDL_strncmp(section, name, (size_t)(dot - name)) == 0
				&& SDL_strcmp(key, dot + 1) == 0;
		}
		else
		{
			match = SDL_strcmp(key, name) == 0;
		}
		if (match)
		{
			if (found == 0)
			{
				SDL_strlcpy(section_out, section, section_out_size);
				*key_out = key;
			}
			SDL_snprintf(options + SDL_strlen(options), sizeof(options) - SDL_strlen(options), "%s%s.%s", found > 0 ? ", " : "", section,
				key);
			found++;
		}
	}
	if (found == 1)
	{
		return true;
	}
	if (found == 0)
	{
		SDL_Log("No setting '%s' (list shows them, Tab completes)", name);
	}
	else
	{
		SDL_Log("'%s' is in several sections: %s", name, options);
	}
	return false;
}

static void say_where(potop_t *potop)
{
	const camera_t *camera = &potop->camera;
	float yaw;
	float pitch;

	camera_get_heading(camera, &yaw, &pitch);
	if (camera->first_person)
	{
		SDL_Log("On foot at x %.1f z %.1f, feet at %.1f m; yaw %.1f, pitch %.1f", (double)camera->walker_x, (double)camera->walker_z,
			(double)camera->walker_feet, (double)yaw, (double)pitch);
	}
	else
	{
		SDL_Log("Looking at x %.1f z %.1f (ground %.1f m) from %.1f m; yaw %.1f, pitch %.1f", (double)camera->target_x,
			(double)camera->target_z, (double)camera->target_height, (double)camera->distance_meters, (double)yaw, (double)pitch);
	}
}

// Where the middle of the screen looks: what stands there, or the ground,
// whichever is nearer; false if neither
static bool looked_at(potop_t *potop, float point_out[3])
{
	vec3_t origin;
	vec3_t direction;
	vec3_t ground_hit;
	float from[3];
	float to[3];
	physics_cast_t cast;
	bool on_ground;
	bool on_body;

	camera_pixel_ray(&potop->camera, 0.5f, 0.5f, 1, 1, &origin, &direction);
	from[0] = origin.x;
	from[1] = origin.y;
	from[2] = origin.z;
	to[0] = origin.x + direction.x * LOOKED_AT_METERS;
	to[1] = origin.y + direction.y * LOOKED_AT_METERS;
	to[2] = origin.z + direction.z * LOOKED_AT_METERS;
	on_ground = terrain_raycast(&potop->world.terrain, origin, direction, LOOKED_AT_METERS, &ground_hit);
	on_body = physics_cast_segment(&potop->world.physics, from, to, &cast);
	if (on_ground && (!on_body || vec3_length(vec3_subtract(ground_hit, origin)) < cast.fraction * LOOKED_AT_METERS))
	{
		point_out[0] = ground_hit.x;
		point_out[1] = ground_hit.y;
		point_out[2] = ground_hit.z;
		return true;
	}
	if (on_body)
	{
		SDL_memcpy(point_out, cast.point, sizeof(cast.point));
	}
	return on_body;
}

// spawn: actors put down for trying them out, and sent about at a pace of
// theirs (those put down so, not the game's)
// The road's line: from the eye the way it looks, winding to one side and
// back every hundred meters (a path to and fro besides, as feet go), cut
// short at the map's edge. How many points
static int road_line_from_eye(const potop_t *potop, road_kind_t kind, float length_meters, road_line_point_t *line, int most)
{
	const float step_meters = 1.0f;
	const float edge_meters = 4.0f;
	float extent = (float)potop->world.terrain.size * potop->world.terrain.cell_size_meters;
	float yaw_degrees;
	float pitch_degrees;
	float yaw;
	float x = potop->camera.eye_position.x;
	float z = potop->camera.eye_position.z;
	int count = 0;

	camera_get_heading(&potop->camera, &yaw_degrees, &pitch_degrees);
	yaw = yaw_degrees * SDL_PI_F / 180.0f;
	x -= SDL_sinf(yaw) * 2.0f;
	z -= SDL_cosf(yaw) * 2.0f;
	while (count < most && (float)count * step_meters <= length_meters && x > edge_meters && z > edge_meters && x < extent - edge_meters
		&& z < extent - edge_meters)
	{
		float along = (float)count * step_meters;
		float heading = yaw + 0.5f * SDL_sinf(2.0f * SDL_PI_F * along / 100.0f)
			+ (kind == ROAD_PATH ? 0.35f * SDL_sinf(2.0f * SDL_PI_F * along / 23.0f) : 0.0f);

		line[count].x = x;
		line[count].z = z;
		x -= SDL_sinf(heading) * step_meters;
		z -= SDL_cosf(heading) * step_meters;
		count++;
	}
	return count;
}

static void road_command(potop_t *potop, const char *what, const char *how_long)
{
	static const char *const kind_names[ROAD_KIND_COUNT] = { "dirt", "path", "asphalt" };
	enum { MOST_POINTS = 4001 };
	world_t *world = &potop->world;
	float length_meters = 100.0f;
	road_line_point_t *line;
	uint64_t start = SDL_GetTicks();
	int kind = -1;
	int count;
	int pieces = 0;

	for (int i = 0; i < ROAD_KIND_COUNT; i++)
	{
		kind = SDL_strcmp(what, kind_names[i]) == 0 ? i : kind;
	}
	if (SDL_strcmp(what, "undo") == 0)
	{
		SDL_Log(road_undo(&world->terrain, &world->objects) ? "The last road is gone" : "There is no road on the map");
		world_touch_water(world);
		return;
	}
	if (SDL_strcmp(what, "off") == 0)
	{
		road_remove_all(&world->terrain, &world->objects);
		SDL_Log("The map has no roads now (the ground stays as they left it)");
		return;
	}
	if (kind < 0 || (how_long[0] != '\0' && (!read_number(how_long, &length_meters) || length_meters < 10.0f)))
	{
		SDL_Log("road dirt | path | asphalt [meters, 10 or more] | undo | off");
		return;
	}
	line = SDL_malloc(sizeof(road_line_point_t) * MOST_POINTS);
	count = line != NULL ? road_line_from_eye(potop, (road_kind_t)kind, length_meters, line, MOST_POINTS) : 0;
	if (!road_lay(&world->terrain, &world->objects, (road_kind_t)kind, line, count, (uint32_t)SDL_GetPerformanceCounter(), &pieces))
	{
		SDL_Log("The road could not be laid (too near the map's edge?)");
	}
	else
	{
		SDL_Log("A road of %d m (%s), %d on the map, %llu ms (road undo takes it away)", count - 1, kind_names[kind], world->terrain.roads->road_count,
			(unsigned long long)(SDL_GetTicks() - start));
		if (kind == ROAD_ASPHALT)
		{
			SDL_Log(pieces > 0 ? "%d pieces of asphalt on it" : "%d pieces of asphalt: no road_way_1 to road_way_4 in objects.ini, or not their models", pieces);
		}
		world_touch_water(world);
	}
	SDL_free(line);
}

static void spawn_command(potop_t *potop, const char *what, const char *how_many)
{
	static const char *const pace_names[3] = { "walk", "trot", "run" };
	static uint32_t spawned[SPAWNED_MOST];
	static uint32_t spawned_origins[SPAWNED_MOST]; // as each was put down first (actor_t.origin_id)
	static int spawned_count;
	actors_t *actors = &potop->world.actors;
	int pace = -1;
	int kept = 0;
	int type;
	float point[3];

	// (those gone meanwhile, another map's: forgotten)
	for (int i = 0; i < spawned_count; i++)
	{
		// (dead and another in its place since: that one)
		uint32_t id = actors_find(actors, spawned[i]) >= 0 ? spawned[i] : actors_find_origin(actors, spawned_origins[i]);

		if (id != 0)
		{
			spawned[kept] = id;
			spawned_origins[kept++] = spawned_origins[i];
		}
	}
	spawned_count = kept;
	for (int p = 0; p < 3 && what != NULL; p++)
	{
		pace = SDL_strcmp(what, pace_names[p]) == 0 ? p : pace;
	}
	type = what != NULL ? actors_find_type(actors, what) : -1;
	if (what != NULL && SDL_strcmp(what, "clear") == 0)
	{
		for (int i = 0; i < spawned_count; i++)
		{
			actors_remove(actors, spawned[i]);
		}
		SDL_Log("Spawn: %d gone", spawned_count);
		spawned_count = 0;
	}
	else if (what != NULL && SDL_strcmp(what, "hold") == 0)
	{
		bool held = false;

		for (int i = 0; i < spawned_count; i++)
		{
			held = held || actors->actors[actors_find(actors, spawned[i])].held;
		}
		for (int i = 0; i < spawned_count; i++)
		{
			actors_hold(actors, spawned[i], !held);
		}
		SDL_Log("Spawn: %d %s", spawned_count, held ? "let go on" : "held as they are (spawn hold again: let go on)");
	}
	else if (what != NULL && SDL_strcmp(what, "stay") == 0)
	{
		for (int i = 0; i < spawned_count; i++)
		{
			actors_stop(actors, spawned[i]);
		}
	}
	else if (pace < 0 && (type < 0 || actors->types[type].model < 0))
	{
		SDL_Log("spawn <actor type> [count] | walk | trot | run | stay | hold | clear; the types (data/actors/*.ini, data/actors.ini):");
		for (int i = 0; i < actors->type_count; i++)
		{
			SDL_Log("  %s%s", actors->types[i].name, actors->types[i].model < 0 ? " (no model)" : "");
		}
	}
	else if (!looked_at(potop, point))
	{
		SDL_Log("Spawn: nothing there (look at the ground)");
	}
	else if (pace >= 0)
	{
		int going = 0;

		// (side by side, not all to one spot)
		for (int i = 0; i < spawned_count; i++)
		{
			float x = point[0] + SPAWN_APART_METERS * (float)(i % SPAWN_ROW - SDL_min(spawned_count - 1, SPAWN_ROW - 1) / 2);
			float z = point[2] + SPAWN_APART_METERS * (float)(i / SPAWN_ROW);

			actors_set_pace(actors, spawned[i], (actor_pace_t)pace);
			going += actors_move_to(actors, &potop->world.navigation, &potop->world.terrain, &potop->world.water, spawned[i], x, z) ? 1 : 0;
		}
		SDL_Log("Spawn: %d of %d go to x %.1f z %.1f (%s)", going, spawned_count, (double)point[0], (double)point[2], what);
	}
	else
	{
		float count = 1.0f;
		int made = 0;

		if (how_many != NULL)
		{
			read_number(how_many, &count);
		}
		for (int i = 0; i < SDL_clamp((int)count, 1, SPAWNED_MOST) && spawned_count < SPAWNED_MOST; i++)
		{
			float x = point[0] + SPAWN_APART_METERS * (float)(i % SPAWN_ROW);
			float z = point[2] + SPAWN_APART_METERS * (float)(i / SPAWN_ROW);
			// (facing whoever looks)
			uint32_t id = actors_add(actors, &potop->world.terrain, type, x, z, SDL_atan2f(potop->camera.eye_position.x - x, potop->camera.eye_position.z - z));

			if (id != 0)
			{
				spawned[spawned_count] = id;
				spawned_origins[spawned_count++] = id;
				made++;
			}
		}
		SDL_Log("Spawn: %d '%s' at x %.1f z %.1f (%d put down so)", made, what, (double)point[0], (double)point[2], spawned_count);
	}
}

// The triangles of a model at one of its levels of detail
static int model_level_triangles(const object_model_t *model, int level)
{
	int triangles = 0;

	for (int k = 0; k < model->material_count; k++)
	{
		const object_material_t *material = &model->materials[k];

		triangles += (level > 0 && material->lods ? material->lod_index_count[level - 1] : material->index_count) / 3;
	}
	return triangles;
}

typedef struct
{
	int index;
	float distance_squared;
} found_object_t;

static int SDLCALL compare_found(const void *a, const void *b)
{
	float first = ((const found_object_t *)a)->distance_squared;
	float second = ((const found_object_t *)b)->distance_squared;

	return first < second ? -1 : (first > second ? 1 : 0);
}

// Why a type has no object on the map, as far as its rules tell
static void say_why_none(const object_type_t *type)
{
	if (type->model < 0)
	{
		SDL_Log("find: there is no '%s' on the map: its model, '%s', is not there or could not be read", type->name, type->model_path);
	}
	else if (type->spawn_per_hectare <= 0.0f)
	{
		SDL_Log("find: there is no '%s' on the map: objects.ini does not have it grow by itself (no spawn_per_hectare)", type->name);
	}
	else
	{
		SDL_Log("find: there is no '%s' on the map: it was planted before this was in objects.ini (regrow plants it anew), or the type's rules"
			" (soil, slope, height, water, neighbors) left it no place; %.3g a hectare asked", type->name, (double)type->spawn_per_hectare);
	}
}

// The console's find: to the nearest object of a type (or of all those with
// that in their names), or the which-th nearest, the eye turned to it
static void console_find(potop_t *potop, const char *name, int which)
{
	objects_t *objects = &potop->world.objects;
	const object_types_t *types = &objects->types;
	camera_t *camera = &potop->camera;
	float from_x = camera->first_person ? camera->walker_x : camera->target_x;
	float from_z = camera->first_person ? camera->walker_z : camera->target_z;
	bool *wanted = SDL_calloc((size_t)types->type_count + 1, sizeof(bool));
	found_object_t *found = SDL_malloc(sizeof(found_object_t) * ((size_t)objects->instance_count + 1));
	int exact = object_types_find(types, name);
	int wanted_count = 0;
	int last_wanted = -1;
	int count = 0;

	if (wanted == NULL || found == NULL)
	{
		SDL_free(wanted);
		SDL_free(found);
		return;
	}
	for (int t = 0; t < types->type_count; t++)
	{
		wanted[t] = exact >= 0 ? t == exact : SDL_strcasestr(types->types[t].name, name) != NULL;
		if (wanted[t])
		{
			wanted_count++;
			last_wanted = t;
		}
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];

		if (instance->type >= 0 && instance->type < types->type_count && wanted[instance->type]
			&& (instance->state & (OBJECT_STATE_DEAD | OBJECT_STATE_HIDDEN)) == 0)
		{
			float offset_x = instance->x - from_x;
			float offset_z = instance->z - from_z;

			found[count].index = i;
			found[count].distance_squared = offset_x * offset_x + offset_z * offset_z;
			count++;
		}
	}
	if (wanted_count == 0)
	{
		SDL_Log("find: no object type is called '%s', nor has it in its name (objects.ini, as read when the game started)", name);
	}
	else if (count == 0 && wanted_count == 1)
	{
		say_why_none(&types->types[last_wanted]);
	}
	else if (count == 0)
	{
		SDL_Log("find: none on the map of the %d types with '%s' in their names", wanted_count, name);
	}
	else if (which > count)
	{
		SDL_Log("find: there are only %d on the map", count);
	}
	else
	{
		const object_instance_t *instance;
		const object_type_t *type;
		float half_height = 0.5f;
		float away = 2.0f;
		float distance;
		float way_x = 0.0f;
		float way_z = 1.0f;

		SDL_qsort(found, (size_t)count, sizeof(found[0]), compare_found);
		instance = &objects->instances[found[which - 1].index];
		type = &types->types[instance->type];
		distance = SDL_sqrtf(found[which - 1].distance_squared);
		if (type->model >= 0 && type->model < objects->model_count && !objects->models[type->model].waiting)
		{
			const object_model_t *model = &objects->models[type->model];
			float height = SDL_max(model->bounds_maximum.y, 0.0f) * instance->scale;

			half_height = 0.5f * height;
			away = model->horizontal_radius * instance->scale + SDL_clamp(height, 1.5f, 15.0f);
		}
		// (on the side one comes from)
		if (distance > 0.5f)
		{
			way_x = (from_x - instance->x) / distance;
			way_z = (from_z - instance->z) / distance;
		}
		SDL_Log("find: '%s' at x %.1f z %.1f, %.0f m away (%d of %d on the map, the nearest first); back: goto %.1f %.1f", type->name,
			(double)instance->x, (double)instance->z, (double)distance, which, count, (double)from_x, (double)from_z);
		if (camera->first_person)
		{
			float eye;
			float aim = objects_instance_base_y(instance) + half_height;
			float across;

			camera_go_to(camera, &potop->world.terrain, instance->x + way_x * away, NAN, instance->z + way_z * away);
			// (from where it stands now: the map's edge may have held it)
			way_x = camera->walker_x - instance->x;
			way_z = camera->walker_z - instance->z;
			across = SDL_max(SDL_sqrtf(way_x * way_x + way_z * way_z), 0.01f);
			eye = camera->walker_feet + 1.7f;
			camera_set_heading(camera, &potop->settings.camera, SDL_atan2f(way_x, way_z) * 180.0f / SDL_PI_F,
				SDL_atan2f(aim - eye, across) * 180.0f / SDL_PI_F);
		}
		else
		{
			camera_go_to(camera, &potop->world.terrain, instance->x, NAN, instance->z);
		}
	}
	SDL_free(wanted);
	SDL_free(found);
}

// The console's lod: a type's objects held at one level of detail
static void console_lod(objects_t *objects, const char *name, const char *wanted)
{
	const object_types_t *types = &objects->types;
	const object_model_t *model;
	int forced = 0;
	int count = 0;
	int type;

	if (name == NULL || (wanted == NULL && SDL_strcasecmp(name, "auto") == 0))
	{
		for (int t = 0; t < types->type_count; t++)
		{
			if (types->types[t].forced_level == 0)
			{
				continue;
			}
			count++;
			if (name != NULL)
			{
				objects_force_level(objects, t, 0);
			}
			else
			{
				SDL_Log("lod: '%s' held at level %d", types->types[t].name, types->types[t].forced_level - 1);
			}
		}
		SDL_Log("lod: %d types %s", count, name != NULL ? "by the distance again" : "held at a level");
		return;
	}
	type = object_types_find(types, name);
	if (type < 0)
	{
		SDL_Log("lod: no object type '%s'", name);
		return;
	}
	if (wanted != NULL && wanted[0] >= '0' && wanted[0] <= '3' && wanted[1] == '\0')
	{
		forced = wanted[0] - '0' + 1;
	}
	else if (wanted == NULL || SDL_strcasecmp(wanted, "auto") != 0)
	{
		SDL_Log("lod: lod <object type> 0..3 or auto");
		return;
	}
	objects_force_level(objects, type, forced);
	model = types->types[type].model >= 0 && types->types[type].model < objects->model_count ? &objects->models[types->types[type].model] : NULL;
	if (model == NULL || model->waiting)
	{
		SDL_Log("lod: '%s' has no model loaded yet (none of it on the map); held so once it comes", name);
		return;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		count += objects->instances[i].type == type ? 1 : 0;
	}
	if (!model->lods)
	{
		SDL_Log("lod: '%s' has one level only, %d triangles", name, model_level_triangles(model, 0));
	}
	else
	{
		SDL_Log("lod: '%s' has %d, %d, %d, %d triangles at levels 0..3", name, model_level_triangles(model, 0), model_level_triangles(model, 1),
			model_level_triangles(model, 2), model_level_triangles(model, 3));
	}
	if (forced > 0)
	{
		SDL_Log("lod: %d of '%s' at level %d", count, name, forced - 1);
	}
	else
	{
		SDL_Log("lod: %d of '%s' by the distance again", count, name);
	}
}

static bool populate_cliffs(potop_t *potop)
{
	const camera_t *camera = &potop->camera;
	uint64_t start = SDL_GetTicks();
	place_cliffs_result_t result;

	physics_wait(&potop->world.physics);
	if (!world_place_cliffs(&potop->world, camera->eye_position.x, camera->eye_position.z, &result))
	{
		SDL_Log("populate cliffs: out of memory");
		return false;
	}
	SDL_Log("populate cliffs: %d old ones away; %d cliffs and %d outcrops in %d runs, %d plants and stones out of their way (%llu ms)", result.removed,
		result.cliffs, result.outcrops, result.runs, result.cleared, (unsigned long long)(SDL_GetTicks() - start));
	if (result.no_models > 0)
	{
		SDL_Log("populate cliffs: %d of the 10 kinds (cliff_1..6, outcrop_1..4) have no model here", result.no_models);
	}
	if (result.nearest_meters >= 0.0f)
	{
		SDL_Log("populate cliffs: the nearest is %.0f m away, at %.0f, %.0f", (double)result.nearest_meters, (double)result.nearest_x,
			(double)result.nearest_z);
	}
	return true;
}

static bool populate_boulders(potop_t *potop)
{
	uint64_t start = SDL_GetTicks();
	place_boulders_result_t boulders;

	physics_wait(&potop->world.physics);
	if (!world_place_boulders(&potop->world, &boulders))
	{
		SDL_Log("populate boulders: out of memory");
		return false;
	}
	SDL_Log("populate boulders: %d old ones away; %d boulders in %d falls, %d plants and stones out of their way (%llu ms)",
		boulders.removed, boulders.boulders, boulders.falls, boulders.cleared, (unsigned long long)(SDL_GetTicks() - start));
	if (boulders.no_models > 0)
	{
		SDL_Log("populate boulders: %d of the 8 kinds (fallen_1..8) have no model here", boulders.no_models);
	}
	return true;
}

static bool populate_trees(potop_t *potop)
{
	uint64_t start = SDL_GetTicks();
	place_trees_result_t trees;

	physics_wait(&potop->world.physics);
	if (!world_place_trees(&potop->world, &trees))
	{
		SDL_Log("populate trees: out of memory");
		return false;
	}
	SDL_Log("populate trees: %d old ones away; woods over %.0f%% of the map: %d in oak woods, %d in beech, %d in spruce, %d at the edges; %d by the water, "
		"%d alone, %d in groves, %d palms, %d up the mountains (%llu ms)", trees.removed, (double)(trees.share * 100.0f), trees.low, trees.beech,
		trees.spruce, trees.edge, trees.by_water, trees.alone, trees.groves, trees.palms, trees.brush, (unsigned long long)(SDL_GetTicks() - start));
	if (trees.no_models > 0)
	{
		SDL_Log("populate trees: %d kinds' models do not load", trees.no_models);
	}
	return true;
}

static bool populate_rocks(potop_t *potop)
{
	uint64_t start = SDL_GetTicks();
	place_rocks_result_t rocks;

	physics_wait(&potop->world.physics);
	if (!world_place_rocks(&potop->world, &rocks))
	{
		SDL_Log("populate rocks: out of memory");
		return false;
	}
	SDL_Log("populate rocks: %d old ones away; by the water and rolled %d, small %d, boulders %d, outcrops %d, standing %d, tors %d, arches %d; "
		"%d plants and stones out of their way (%llu ms)", rocks.removed, rocks.river, rocks.woods, rocks.loose, rocks.outcrops, rocks.standing,
		rocks.tors, rocks.arches, rocks.cleared, (unsigned long long)(SDL_GetTicks() - start));
	if (rocks.hoodoos_x >= 0.0f)
	{
		SDL_Log("populate rocks: %d hoodoos, goto %.0f %.0f", rocks.hoodoos, (double)rocks.hoodoos_x, (double)rocks.hoodoos_z);
	}
	if (rocks.crags_x >= 0.0f)
	{
		SDL_Log("populate rocks: %d crags, goto %.0f %.0f", rocks.crags, (double)rocks.crags_x, (double)rocks.crags_z);
	}
	if (rocks.no_models > 0)
	{
		SDL_Log("populate rocks: %d of the 36 kinds have no model here", rocks.no_models);
	}
	return true;
}

static bool populate_shrubs(potop_t *potop)
{
	uint64_t start = SDL_GetTicks();
	place_shrubs_result_t shrubs;

	physics_wait(&potop->world.physics);
	if (!world_place_shrubs(&potop->world, &shrubs))
	{
		SDL_Log("populate shrubs: out of memory");
		return false;
	}
	SDL_Log("populate shrubs: %d old ones away; %d along the woods, %d in %d thickets (%llu ms)", shrubs.removed, shrubs.belts, shrubs.in_thickets,
		shrubs.thickets, (unsigned long long)(SDL_GetTicks() - start));
	if (shrubs.no_models > 0)
	{
		SDL_Log("populate shrubs: %d of the 5 kinds (hazel, hawthorn, hawthorn_flowers, dog_rose, juniper) are not in objects.ini or have no model",
			shrubs.no_models);
	}
	return true;
}

static bool populate_wood(potop_t *potop)
{
	uint64_t start = SDL_GetTicks();
	place_wood_result_t wood;

	physics_wait(&potop->world.physics);
	if (!world_place_wood(&potop->world, &wood))
	{
		SDL_Log("populate wood: out of memory");
		return false;
	}
	SDL_Log("populate wood: %d old pieces away; %d logs, %d stumps, %d branches, %d washed up (%llu ms)", wood.removed, wood.logs, wood.stumps,
		wood.branches, wood.by_water, (unsigned long long)(SDL_GetTicks() - start));
	return true;
}

static bool populate_plants(potop_t *potop)
{
	uint64_t start = SDL_GetTicks();
	place_plants_result_t plants;

	physics_wait(&potop->world.physics);
	if (!world_place_plants(&potop->world, &plants))
	{
		SDL_Log("populate plants: out of memory");
		return false;
	}
	SDL_Log("populate plants: %d old ones away; under broadleaved trees %d, under conifers %d, at the woods' edges %d, meadows %d, clay %d and its borders %d, "
		"sand %d, arid ground %d, high up %d, by the water %d, water lilies %d, at rocks' feet %d (%llu ms)", plants.removed, plants.added[PLACE_LEAFY],
		plants.added[PLACE_NEEDLES], plants.added[PLACE_EDGE], plants.added[PLACE_MEADOW], plants.added[PLACE_CLAY], plants.added[PLACE_CLAY_EDGE],
		plants.added[PLACE_SAND], plants.added[PLACE_ARID], plants.added[PLACE_HEIGHTS], plants.shore, plants.lilies, plants.feet,
		(unsigned long long)(SDL_GetTicks() - start));
	if (plants.no_models > 0)
	{
		SDL_Log("populate plants: %d kinds' models do not load", plants.no_models);
	}
	return true;
}

// The new populator, a piece at a time (what), or (NULL) every piece in its
// order: each goes by what the ones before it set
static void populate_command(potop_t *potop, const char *what)
{
	static const struct
	{
		const char *name;
		bool (*run)(potop_t *potop);
	} pieces[] = { { "cliffs", populate_cliffs }, { "boulders", populate_boulders }, { "trees", populate_trees }, { "rocks", populate_rocks },
		{ "shrubs", populate_shrubs }, { "wood", populate_wood }, { "plants", populate_plants } };
	bool any = false;

	for (int i = 0; i < (int)SDL_arraysize(pieces); i++)
	{
		if (what == NULL || SDL_strcmp(what, pieces[i].name) == 0)
		{
			any = true;
			if (!pieces[i].run(potop))
			{
				return;
			}
		}
	}
	if (!any)
	{
		SDL_Log("populate [cliffs|boulders|trees|rocks|shrubs|wood|plants] (none named: all, in this order)");
	}
}

// A stream's bed from where the middle of the screen looks, its bridge and
// its mill: words in any order
static void stream_command(potop_t *potop, const char *first, const char *second)
{
	static const char *const end_names[] = { "water", "the map's edge", "the lowest ground it got to" };
	const char *words[2] = { first, second };
	const char *type = "bridge_stone_10";
	bool with_mill = false;
	uint64_t start = SDL_GetTicks();
	place_river_result_t river;
	float at[3];

	for (int i = 0; i < 2; i++)
	{
		if (SDL_strcmp(words[i], "timber") == 0)
		{
			type = "bridge_timber_10";
		}
		else if (SDL_strcmp(words[i], "none") == 0)
		{
			type = NULL;
		}
		else if (SDL_strcmp(words[i], "mill") == 0)
		{
			with_mill = true;
		}
		else if (words[i][0] != '\0' && SDL_strcmp(words[i], "stone") != 0)
		{
			SDL_Log("stream [stone | timber | none] [mill] (its bridge, none said: stone; mill: a water mill by it)");
			return;
		}
	}
	if (potop->world.terrain.baked)
	{
		SDL_Log("stream: not on a baked map");
		return;
	}
	if (!looked_at(potop, at))
	{
		SDL_Log("stream: look at the ground where it should begin");
		return;
	}
	// (its water would wear its bed and banks away)
	if (!potop->world.no_erosion)
	{
		potop->world.no_erosion = true;
		SDL_Log("stream: the erosion is off now, till 'erosion on' or the next start");
	}
	if (!world_place_river(&potop->world, at[0], at[2], type, with_mill, &river))
	{
		SDL_Log("stream: out of memory");
		return;
	}
	if (!river.found)
	{
		SDL_Log("stream: no way down from there (shut in by hills, houses or roads, or too short)");
		return;
	}
	SDL_Log("stream: %.0f m from %.0f %.0f to %s at %.0f %.0f, %.1f m down, cut %.1f m at the deepest, %d plants and stones out of it (%llu ms)",
		(double)river.length_meters, (double)river.start[0], (double)river.start[1], end_names[river.end], (double)river.finish[0], (double)river.finish[1],
		(double)river.drop_meters, (double)river.deepest_cut, river.removed, (unsigned long long)(SDL_GetTicks() - start));
	if (river.from_lake)
	{
		SDL_Log("stream: it comes out of the lake there");
	}
	SDL_Log("stream: %d stones and plants along it, %.0f m3 of water in it; %s at its upper end, goto %.0f %.0f", river.dressed,
		(double)river.water_cubic_meters, river.spring ? "a spring" : "no spring (too many, or one was there)", (double)river.start[0], (double)river.start[1]);
	if (river.bridge)
	{
		SDL_Log("stream: the bridge, goto %.0f %.0f", (double)river.bridge_at[0], (double)river.bridge_at[1]);
	}
	else if (river.bridge_type_missing)
	{
		SDL_Log("stream: no bridge: no %s in objects.ini, or no model of it", type);
	}
	else if (type != NULL)
	{
		SDL_Log("stream: no bridge: no stretch straight and level enough");
	}
	if (river.mill)
	{
		SDL_Log("stream: the mill, goto %.0f %.0f", (double)river.mill_at[0], (double)river.mill_at[1]);
	}
	else if (with_mill)
	{
		SDL_Log(river.mill_type_missing ? "stream: no mill: no watermill in objects.ini, or no model of it" : "stream: no mill: no stretch straight and level enough");
	}
}

void console_run_command(console_t *console, potop_t *potop, const char *line, console_actions_t *actions)
{
	const char *cursor = line;
	char command[32];
	char first[96];
	char second[96];
	char third[96];
	bool has_first;
	bool has_second;
	bool has_third;
	const char *after_first;
	const char *after_command;

	SDL_zerop(actions);
	SDL_Log("> %s", line);
	// (a physics step running on its thread: ended first. The commands
	// ask and change the world and the breakable buildings as they are)
	physics_wait(&potop->world.physics);
	if (!next_word(&cursor, command, sizeof(command)))
	{
		return;
	}
	after_command = cursor;
	has_first = next_word(&cursor, first, sizeof(first));
	after_first = cursor;
	has_second = next_word(&cursor, second, sizeof(second));
	has_third = next_word(&cursor, third, sizeof(third));

	if (SDL_strcmp(command, "help") == 0)
	{
		for (int i = 0; i < console_command_count; i++)
		{
			const console_command_t *entry = &console_commands[i];

			if (!has_first || SDL_strcmp(first, entry->name) == 0)
			{
				SDL_Log("  %s %s  -  %s", entry->name, entry->usage, entry->help);
			}
		}
		for (int i = 0; i < console->added_count; i++)
		{
			const console_added_command_t *entry = &console->added[i];

			if (!has_first || SDL_strcmp(first, entry->name) == 0)
			{
				SDL_Log("  %s %s  -  %s", entry->name, entry->usage, entry->help);
			}
		}
		if (!has_first)
		{
			SDL_Log("  Tab completes, Up and Down bring back what was typed, Page Up and Down scroll, ` or Escape closes");
		}
	}
	else if (SDL_strcmp(command, "list") == 0)
	{
		const char *section;
		const char *key;
		int shown = 0;

		for (size_t i = 0; settings_field_name(i, &section, &key); i++)
		{
			char name[128];
			char value[64];

			SDL_snprintf(name, sizeof(name), "%s.%s", section, key);
			if (has_first && SDL_strstr(name, first) == NULL)
			{
				continue;
			}
			settings_get_text(&potop->settings, section, key, value, sizeof(value));
			SDL_Log("  %s = %s", name, value);
			shown++;
		}
		if (shown == 0)
		{
			SDL_Log("No setting has '%s' in its name", has_first ? first : "");
		}
	}
	else if (SDL_strcmp(command, "get") == 0 || SDL_strcmp(command, "set") == 0)
	{
		bool set = command[0] == 's';
		char section[32];
		const char *key;
		char value[64];

		if (!has_first || (set && !has_second))
		{
			SDL_Log(set ? "set <setting> <value>" : "get <setting>");
			return;
		}
		if (!find_setting(first, section, sizeof(section), &key))
		{
			return;
		}
		if (set)
		{
			// The value is the rest of the line (a color is "r, g, b")
			char text[CONSOLE_INPUT_LENGTH];
			size_t length;

			while (*after_first == ' ' || *after_first == '\t')
			{
				after_first++;
			}
			SDL_strlcpy(text, after_first, sizeof(text));
			length = SDL_strlen(text);
			while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\t'))
			{
				text[--length] = '\0';
			}
			if (!settings_set_text(&potop->settings, section, key, text))
			{
				SDL_Log("'%s' does not read as a value of %s.%s", text, section, key);
				return;
			}
		}
		settings_get_text(&potop->settings, section, key, value, sizeof(value));
		SDL_Log("  %s.%s = %s", section, key, value);
	}
	else if (SDL_strcmp(command, "mapset") == 0 || SDL_strcmp(command, "mapunset") == 0)
	{
		bool set = command[3] == 's';
		char section[32];
		const char *key;
		char full_key[MAP_SETTING_KEY_LENGTH];
		char text[CONSOLE_INPUT_LENGTH];
		char value[64];

		if (!has_first || (set && !has_second))
		{
			SDL_Log(set ? "mapset <setting> <value>" : "mapunset <setting>");
			return;
		}
		if (!find_setting(first, section, sizeof(section), &key))
		{
			return;
		}
		SDL_snprintf(full_key, sizeof(full_key), "%s.%s", section, key);
		text[0] = '\0';
		if (set)
		{
			// The value is the rest of the line (a color is "r, g, b")
			size_t length;

			while (*after_first == ' ' || *after_first == '\t')
			{
				after_first++;
			}
			SDL_strlcpy(text, after_first, sizeof(text));
			length = SDL_strlen(text);
			while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\t'))
			{
				text[--length] = '\0';
			}
		}
		if (!map_settings_set(&potop->world.map_settings, full_key, text))
		{
			SDL_Log(set ? "'%s' does not read as a value of %s (or the map has %d of its own already)" : "%s: cannot", set ? text : full_key,
				full_key, MAP_SETTINGS_MAX);
			return;
		}
		world_refresh_settings(&potop->world);
		settings_get_text(potop->world.settings, section, key, value, sizeof(value));
		SDL_Log("  the map's %s %s; the world goes by %s (saved with the map)", full_key, set ? text : "taken away", value);
	}
	else if (SDL_strcmp(command, "mapsettings") == 0)
	{
		const map_settings_t *map = &potop->world.map_settings;

		if (map->count == 0)
		{
			SDL_Log("The map has no settings of its own");
		}
		for (int i = 0; i < map->count; i++)
		{
			const char *dot = SDL_strchr(map->entries[i].key, '.');
			char section[32];
			char mine[64];
			char used[64];

			mine[0] = used[0] = '\0';
			if (dot != NULL)
			{
				SDL_strlcpy(section, map->entries[i].key, SDL_min(sizeof(section), (size_t)(dot - map->entries[i].key) + 1));
				settings_get_text(&potop->settings, section, dot + 1, mine, sizeof(mine));
				settings_get_text(potop->world.settings, section, dot + 1, used, sizeof(used));
			}
			SDL_Log("  %s = %s (the player's %s: the world goes by %s)", map->entries[i].key, map->entries[i].value, mine, used);
		}
	}
	else if (SDL_strcmp(command, "apply") == 0)
	{
		actions->apply_render = true;
		SDL_Log("Applying the render settings");
	}
	else if (SDL_strcmp(command, "where") == 0)
	{
		say_where(potop);
	}
	else if (SDL_strcmp(command, "goto") == 0)
	{
		float x;
		float z;
		float height = NAN;

		if (!has_second || !read_number(first, &x) || !read_number(second, &z) || (has_third && !read_number(third, &height)))
		{
			SDL_Log("goto <x> <z> [height]  (meters)");
			return;
		}
		camera_go_to(&potop->camera, &potop->world.terrain, x, height, z);
		say_where(potop);
	}
	else if (SDL_strcmp(command, "find") == 0)
	{
		float which = 1.0f;

		if (!has_first || (has_second && (!read_number(second, &which) || which < 1.0f)))
		{
			SDL_Log("find <object type> [which]  (which: 1 the nearest, 2 the next...)");
			return;
		}
		console_find(potop, first, (int)which);
	}
	else if (SDL_strcmp(command, "bake") == 0 && has_first && SDL_strcmp(first, "paths") == 0)
	{
		potop_bake_paths(potop);
	}
	else if (SDL_strcmp(command, "log") == 0 && has_first && SDL_strcmp(first, "paths") == 0)
	{
		// (the walkers' ways into the log, as the tests have them: each
		// search, its waypoints, where one is stuck and why)
		// (with a number: only of those within so many meters of the eye)
		float meters = 0.0f;

		if (has_second && read_number(second, &meters) && meters > 0.0f)
		{
			potop->world.actors.log_paths = true;
			potop->world.actors.log_paths_meters = meters;
			SDL_Log("The ways of the walkers within %.0f m of you are logged", (double)meters);
		}
		else
		{
			potop->world.actors.log_paths = !potop->world.actors.log_paths;
			potop->world.actors.log_paths_meters = 0.0f;
			SDL_Log("The walkers' ways are %s", potop->world.actors.log_paths ? "logged" : "not logged");
		}
	}
	else if (SDL_strcmp(command, "navmesh") == 0)
	{
		char text[768];

		navigation_mesh_describe(&potop->world.navigation, text, sizeof(text));
		SDL_Log("%s", text);
	}
	else if (SDL_strcmp(command, "path") == 0)
	{
		// (from where you stand to x z, for an actor type: the points its
		// walk would take)
		float x;
		float z;
		float points[256][2];
		bool complete = false;
		int count;

		if (!has_third || !read_number(second, &x) || !read_number(third, &z))
		{
			SDL_Log("path <actor type> <x> <z>  (from where you stand)");
			return;
		}
		count = potop_find_path(potop, first, potop->camera.walker_x, potop->camera.walker_z, x, z, points, 256, &complete);
		SDL_Log("path for %s from %.2f %.2f to %.2f %.2f: %d points%s", first, potop->camera.walker_x, potop->camera.walker_z, x, z, count,
			complete ? "" : " (not all the way)");
		for (int k = 0; k < count; k++)
		{
			int type = actors_find_type(&potop->world.actors, first);
			navigation_agent_t agent = actors_agent(&potop->world.actors, type);
			float ground = terrain_sample_height_meters(&potop->world.terrain, points[k][0], points[k][1]);

			SDL_Log("  %.2f %.2f  (ground %.2f, its surface %.2f)", points[k][0], points[k][1], ground,
				navigation_surface_height(&potop->world.navigation, &potop->world.terrain, &agent, points[k][0], points[k][1], ground + 0.5f));
		}
	}
	else if (SDL_strcmp(command, "water") == 0)
	{
		// (the CPU's copy of the water: read back from the GPU as tiles
		// change, a step or so behind)
		water_t *water = &potop->world.water;
		float x;
		float z;
		int32_t cell_x;
		int32_t cell_y;
		int32_t tile;
		char line[256];

		if (has_second)
		{
			if (!read_number(first, &x) || !read_number(second, &z))
			{
				SDL_Log("water [x z]");
				return;
			}
		}
		else
		{
			// Where the middle of the screen looks: the nearer of the
			// objects (a roof) and the ground
			int pixel_width = 1;
			int pixel_height = 1;
			vec3_t origin;
			vec3_t direction;
			vec3_t ground_hit;
			object_ray_hit_t hit;
			float nearest = potop->camera.far_distance;
			bool found = false;

			SDL_GetWindowSizeInPixels(potop->window, &pixel_width, &pixel_height);
			camera_pixel_ray(&potop->camera, (float)pixel_width * 0.5f, (float)pixel_height * 0.5f, pixel_width, pixel_height, &origin,
				&direction);
			if (terrain_raycast(&potop->world.terrain, origin, direction, nearest, &ground_hit))
			{
				nearest = vec3_length(vec3_subtract(ground_hit, origin));
				x = ground_hit.x;
				z = ground_hit.z;
				found = true;
			}
			if (objects_raycast(&potop->world.objects, origin, direction, nearest, OBJECTS_RAY_ALL, &hit, 1) > 0 && hit.distance < nearest)
			{
				x = hit.point.x;
				z = hit.point.z;
				found = true;
			}
			if (!found)
			{
				SDL_Log("water: the middle of the screen looks at nothing (water x z)");
				return;
			}
		}
		if (water->depth == NULL)
		{
			SDL_Log("water: no water simulation on this map");
			return;
		}
		cell_x = (int32_t)SDL_floorf(x / water->cell_size_meters + 0.5f);
		cell_y = (int32_t)SDL_floorf(z / water->cell_size_meters + 0.5f);
		if (cell_x < 0 || cell_y < 0 || cell_x >= water->size || cell_y >= water->size)
		{
			SDL_Log("water: %.1f %.1f is off the map", (double)x, (double)z);
			return;
		}
		tile = water_tile_index_of_cell(water, cell_x, cell_y);
		{
			static const char *const state_names[] = { "dry", "sleeping", "active" };
			int index = cell_y * water->size + cell_x;
			int state = water->tile_state[tile];

			SDL_Log("water at %.2f %.2f: cell %d %d, ground %.3f m, depth %.1f mm, wall %u cm%s; tile %d (%s, max depth %.1f mm)",
				(double)x, (double)z, cell_x, cell_y, (double)terrain_sample_height_meters(&potop->world.terrain,
				(float)cell_x * water->cell_size_meters, (float)cell_y * water->cell_size_meters),
				(double)((float)water->depth[index] * TERRAIN_METERS_PER_HEIGHT_UNIT * 1000.0f),
				water->obstacle_centimeters != NULL ? (unsigned)water->obstacle_centimeters[index] : 0u, water->baked ? " (baked)" : "",
				tile, state >= 0 && state < 3 ? state_names[state] : "?",
				(double)((float)water->tile_max_depth[tile] * TERRAIN_METERS_PER_HEIGHT_UNIT * 1000.0f));
		}
		// The cells round it: depth in mm (. dry), the wall's height in cm
		// after a slash where there is one; north (smaller z) on top
		for (int dy = -2; dy <= 2; dy++)
		{
			int length = SDL_snprintf(line, sizeof(line), "  z %5d:", cell_y + dy);

			for (int dx = -2; dx <= 2; dx++)
			{
				int at_x = cell_x + dx;
				int at_y = cell_y + dy;
				char part[32];

				if (at_x < 0 || at_y < 0 || at_x >= water->size || at_y >= water->size)
				{
					SDL_strlcpy(part, "       -    ", sizeof(part));
				}
				else
				{
					int at = at_y * water->size + at_x;
					float millimeters = (float)water->depth[at] * TERRAIN_METERS_PER_HEIGHT_UNIT * 1000.0f;
					unsigned wall = water->obstacle_centimeters != NULL ? water->obstacle_centimeters[at] : 0u;
					char depth_text[16];

					if (millimeters <= 0.0f)
					{
						SDL_strlcpy(depth_text, ".", sizeof(depth_text));
					}
					else
					{
						SDL_snprintf(depth_text, sizeof(depth_text), "%.1f", (double)millimeters);
					}
					if (wall > 0u)
					{
						SDL_snprintf(part, sizeof(part), " %7s/%-4u%s", depth_text, wall, dx == 0 && dy == 0 ? "*" : " ");
					}
					else
					{
						SDL_snprintf(part, sizeof(part), " %7s     %s", depth_text, dx == 0 && dy == 0 ? "*" : " ");
					}
				}
				if (length > 0 && length < (int)sizeof(line))
				{
					length += SDL_snprintf(line + length, sizeof(line) - (size_t)length, "%s", part);
				}
			}
			SDL_Log("%s", line);
		}
	}
	else if (SDL_strcmp(command, "cell") == 0)
	{
		// (what an actor type finds at x z: navigation_describe)
		float x;
		float z;
		char text[512];
		int type;
		navigation_agent_t agent;

		if (!has_third || !read_number(second, &x) || !read_number(third, &z) || (type = actors_find_type(&potop->world.actors, first)) < 0)
		{
			SDL_Log("cell <actor type> <x> <z>");
			return;
		}
		agent = actors_agent(&potop->world.actors, type);
		// (the cell as its surfaces have it, there again if they were let go)
		navigation_ensure_cells(&potop->world.navigation, x, z);
		// (the surface nearest the ground, then any above it, a meter at a time)
		for (int up = 0; up <= 4; up++)
		{
			float near = terrain_sample_height_meters(&potop->world.terrain, x, z) + (float)up;

			navigation_describe(&potop->world.navigation, &potop->world.terrain, &potop->world.water, &potop->world.objects, &agent, x, z, near,
				text, sizeof(text));
			SDL_Log("cell %.2f %.2f near %.1f: %s", x, z, near, text);
		}
	}
	else if (SDL_strcmp(command, "module") == 0)
	{
		objects_t *objects = &potop->world.objects;
		const camera_t *camera = &potop->camera;
		float x = camera->first_person ? camera->walker_x : camera->target_x;
		float z = camera->first_person ? camera->walker_z : camera->target_z;
		int index = objects_nearest_module(objects, x, z, 40.0f);
		const module_file_t *module = objects_module_of(objects, index);
		const object_instance_t *instance;

		if (module == NULL)
		{
			SDL_Log("module: no module within 40 m of (%.1f, %.1f)", (double)x, (double)z);
			return;
		}
		instance = &objects->instances[index];
		if (has_first)
		{
			if (!objects_set_module_state(objects, instance->id, first, -1))
			{
				SDL_Log("module: '%s' has no state '%s'", objects->types.types[instance->type].name, first);
				return;
			}
		}
		SDL_Log("module '%s' (id %u) at (%.1f, %.1f): in '%s'%s%s", objects->types.types[instance->type].name, (unsigned)instance->id,
			(double)instance->x, (double)instance->z, module->states[instance->module_state].name,
			instance->module_target != instance->module_state ? ", going to " : "",
			instance->module_target != instance->module_state ? module->states[instance->module_target].name : "");
		for (int s = 0; s < module->state_count; s++)
		{
			SDL_Log("  state '%s': %.1f s to get there%s%s", module->states[s].name, (double)module->states[s].seconds,
				module->states[s].next >= 0 ? ", then on to " : "", module->states[s].next >= 0 ? module->states[module->states[s].next].name : "");
		}
	}
	else if (SDL_strcmp(command, "camera") == 0)
	{
		float values[6];
		int count = 0;

		if (has_first && SDL_strcmp(first, "off") == 0)
		{
			potop->camera.fixed = false;
			SDL_Log("Camera: back to the walker");
			return;
		}
		// (the first number is the first word; the rest after it)
		if (has_first && read_number(first, &values[0]))
		{
			count = 1 + SDL_sscanf(after_first, "%f %f %f %f %f", &values[1], &values[2], &values[3], &values[4], &values[5]);
		}
		if (count != 3 && count != 6)
		{
			SDL_Log("camera <x> <y> <z> [<at x> <at y> <at z>] | off  (meters; first person)");
			return;
		}
		if (!potop->camera.first_person)
		{
			camera_set_first_person(&potop->camera, &potop->settings.camera, &potop->world.terrain, true);
		}
		potop->camera.fixed = true;
		potop->camera.fixed_eye[0] = values[0];
		potop->camera.fixed_eye[1] = values[1];
		potop->camera.fixed_eye[2] = values[2];
		if (count == 6)
		{
			camera_look_at(&potop->camera, &potop->settings.camera, values[3], values[4], values[5]);
		}
		SDL_Log("Camera: the eye at (%.2f, %.2f, %.2f)%s", (double)values[0], (double)values[1], (double)values[2], count == 6 ? ", looking at the point" : "");
	}
	else if (SDL_strcmp(command, "look") == 0)
	{
		float yaw;
		float pitch;

		camera_get_heading(&potop->camera, &yaw, &pitch);
		if (!has_first || !read_number(first, &yaw) || (has_second && !read_number(second, &pitch)))
		{
			SDL_Log("look <yaw> [pitch]  (degrees)");
			return;
		}
		camera_set_heading(&potop->camera, &potop->settings.camera, yaw, pitch);
		say_where(potop);
	}
	else if (SDL_strcmp(command, "distance") == 0)
	{
		float distance;

		if (!has_first || !read_number(first, &distance))
		{
			SDL_Log("distance <meters>");
			return;
		}
		potop->camera.distance_meters = SDL_clamp(distance, potop->settings.camera.minimum_distance_meters,
			potop->settings.camera.maximum_distance_meters);
		say_where(potop);
	}
	else if (SDL_strcmp(command, "time") == 0)
	{
		float speed;

		if (has_first)
		{
			if (!read_number(first, &speed) || speed < 0.0f)
			{
				SDL_Log("time [speed]  (0 or more: 1 as the game, 60 a minute a second)");
				return;
			}
			potop->world.sky_time_scale = speed;
		}
		SDL_Log("The sky's clock goes %g times as fast as the game's (at %.0f s)", (double)potop->world.sky_time_scale, potop->world.sky_seconds);
	}
	else if (SDL_strcmp(command, "hour") == 0)
	{
		float hour;

		if (has_first)
		{
			if (!read_number(first, &hour) || hour < 0.0f || hour > 24.0f)
			{
				SDL_Log("hour [0..24]  (18.5 is half past six in the evening)");
				return;
			}
			potop->world.day_hour = SDL_fmod((double)hour, 24.0);
			daylight_apply(&potop->settings.render, potop->world.day_hour, potop->world.moon_age_days, &potop->world.lit_render, &potop->world.daylight);
		}
		SDL_Log("It is %02d:%02d%s%s", (int)potop->world.day_hour, (int)(SDL_fmod(potop->world.day_hour, 1.0) * 60.0),
			potop->world.day_frozen ? " (frozen)" : "", potop->settings.render.day_cycle ? "" : " (the day cycle is off: render.day_cycle)");
	}
	else if (SDL_strcmp(command, "moon") == 0)
	{
		static const char *const phases[8] = { "new", "a waxing crescent", "first quarter", "waxing gibbous", "full",
			"waning gibbous", "last quarter", "a waning crescent" };
		float age;
		float cycle = SDL_max(potop->settings.render.moon_cycle_days, 1.0f);

		if (has_first)
		{
			if (!read_number(first, &age))
			{
				SDL_Log("moon [age]  (days since new: 0 new, %.1f full)", (double)(0.5f * cycle));
				return;
			}
			potop->world.moon_age_days = SDL_fmod(SDL_fmod((double)age, (double)cycle) + (double)cycle, (double)cycle);
			daylight_apply(&potop->settings.render, potop->world.day_hour, potop->world.moon_age_days, &potop->world.lit_render, &potop->world.daylight);
		}
		SDL_Log("The moon is %.1f days old of %.1f: %s, %.0f%% lit, %s (azimuth %.0f, elevation %.0f degrees)", potop->world.moon_age_days,
			(double)cycle, phases[(int)SDL_floorf(potop->world.daylight.moon_phase * 8.0f + 0.5f) % 8], (double)(potop->world.daylight.moon_lit * 100.0f),
			potop->world.daylight.moon_elevation_degrees > 0.0f ? "up" : "down", (double)potop->world.daylight.moon_azimuth_degrees,
			(double)potop->world.daylight.moon_elevation_degrees);
	}
	else if (SDL_strcmp(command, "objects") == 0)
	{
		if (has_first && SDL_strcmp(first, "windows") == 0)
		{
			// The houses' windows (their emissive groups named "window"): by
			// the hour, on their own (auto), or all lit, or all dark (on,
			// off: the hour left alone till auto again)
			objects_t *objects = &potop->world.objects;

			if (has_second && SDL_strcmp(second, "auto") == 0)
			{
				objects->windows_by_hour = true;
				objects->windows_minute = -1;
			}
			else if (has_second && (SDL_strcmp(second, "on") == 0 || SDL_strcmp(second, "off") == 0))
			{
				bool lit = SDL_strcmp(second, "on") == 0;
				int houses = 0;

				objects->windows_by_hour = false;
				for (int i = 0; i < objects->instance_count; i++)
				{
					int count = objects_emissive_group_count(objects, i);

					for (int g = 1; g <= count; g++)
					{
						if (SDL_strncmp(objects_emissive_group(objects, i, g)->name, "window", 6) == 0)
						{
							objects_set_emissive(objects, i, g, lit);
						}
					}
					houses += count > 0 ? 1 : 0;
				}
				SDL_Log("Windows: all %s (%d objects with emissive groups)", lit ? "lit" : "dark", houses);
				return;
			}
			SDL_Log("Windows: %s", objects->windows_by_hour ? "by the hour" : "as last set (objects windows auto: by the hour)");
			return;
		}
		if (has_first && SDL_strcmp(first, "age") == 0)
		{
			// Every building as old as asked (0 new .. 1 the oldest: its
			// streaks, its worn edges, the moss under its jetties), none
			// more or less by where it stands; off: each its type's again
			if (has_second && SDL_strcmp(second, "off") == 0)
			{
				potop->world.objects.age_overridden = false;
			}
			else if (has_second)
			{
				potop->world.objects.age_overridden = true;
				potop->world.objects.age_override = SDL_clamp((float)SDL_atof(second), 0.0f, 1.0f);
			}
			if (potop->world.objects.age_overridden)
			{
				SDL_Log("Buildings' age: %.2f for all", (double)potop->world.objects.age_override);
			}
			else
			{
				SDL_Log("Buildings' age: each its type's (objects.ini)");
			}
			return;
		}
		if (has_first && SDL_strcmp(first, "relief") == 0)
		{
			// A thatch's relief (parallax) marched into, or the surface flat
			// with its normals alone (to compare, and what it costs)
			if (has_second && (SDL_strcmp(second, "on") == 0 || SDL_strcmp(second, "off") == 0))
			{
				potop->world.objects.relief_off = SDL_strcmp(second, "off") == 0;
			}
			SDL_Log("Relief (thatch parallax): %s", potop->world.objects.relief_off ? "off" : "on");
			return;
		}
		if (has_first && SDL_strcmp(first, "occlusion") == 0)
		{
			// What the last frame's depth hid (the terrain, the houses, the
			// rest: hiz.h) left out, or drawn all the same (to see whether
			// the occlusion culling hides what it should not)
			// (show: the boxes it hid outlined over the scene, in red, the
			// pyramid's texels read for each in yellow; depth: the pyramid
			// itself under them too; all: those it let be drawn too, in
			// green; hide: none)
			if (has_second && (SDL_strcmp(second, "on") == 0 || SDL_strcmp(second, "off") == 0))
			{
				potop->world.objects.no_terrain_occlusion = SDL_strcmp(second, "off") == 0;
			}
			else if (has_second && (SDL_strcmp(second, "show") == 0 || SDL_strcmp(second, "depth") == 0 || SDL_strcmp(second, "all") == 0
				|| SDL_strcmp(second, "hide") == 0))
			{
				potop->world.objects.occlusion_shown = SDL_strcmp(second, "hide") != 0;
				potop->world.objects.occlusion_depth_shown = SDL_strcmp(second, "depth") == 0;
				potop->world.objects.occlusion_all_shown = SDL_strcmp(second, "all") == 0;
			}
			SDL_Log("Occlusion culling: %s, %s", potop->world.objects.no_terrain_occlusion ? "off" : "on",
				!potop->world.objects.occlusion_shown ? "not shown" : (potop->world.objects.occlusion_depth_shown ? "shown with the pyramid"
				: (potop->world.objects.occlusion_all_shown ? "shown, the drawn too" : "shown")));
			return;
		}
		SDL_Log("objects occlusion [on|off|show|depth|all|hide], objects relief [on|off]");
	}
	else if (SDL_strcmp(command, "regrow") == 0)
	{
		// What populate_map spawns (objects.ini's spawn_per_hectare), taken
		// away and grown again; the layouts' and the placed things stay
		const object_types_t *types = &potop->world.objects.types;
		int rock_category = object_types_find_category(types, "rocks");
		uint32_t rock_mask = rock_category >= 0 && rock_category < 32 ? 1u << rock_category : 0u;
		uint32_t mask = UINT32_MAX;
		int before = potop->world.objects.instance_count;

		if (has_first && SDL_strcmp(first, "plants") == 0)
		{
			mask = ~rock_mask;
		}
		else if (has_first && SDL_strcmp(first, "rocks") == 0)
		{
			mask = rock_mask;
		}
		else if (has_first && SDL_strcmp(first, "all") != 0)
		{
			// (a category's name may have a space, dead wood: the rest of
			// the line after it)
			char name[192];
			const char *rest = after_first;
			int category;

			while (*rest == ' ' || *rest == '\t')
			{
				rest++;
			}
			SDL_snprintf(name, sizeof(name), "%s%s%s", first, *rest != '\0' ? " " : "", rest);
			category = object_types_find_category(types, name);

			if (category < 0 || category >= 32)
			{
				SDL_Log("regrow: no category '%s'", name);
				return;
			}
			mask = 1u << category;
		}
		physics_wait(&potop->world.physics);
		world_regrow_categories(&potop->world, mask);
		SDL_Log("Regrown: %d objects on the map (%d before)", potop->world.objects.instance_count, before);
	}
	else if (SDL_strcmp(command, "populate") == 0)
	{
		populate_command(potop, has_first ? first : NULL);
	}
	else if (SDL_strcmp(command, "aurora") == 0)
	{
		// The game's say (aurora_set): on (with a strength) or off
		float strength = potop->world.aurora.strength > 0.0f ? potop->world.aurora.strength : 1.0f;

		if (has_first && (SDL_strcmp(first, "on") == 0 || SDL_strcmp(first, "off") == 0))
		{
			if (has_second && !read_number(second, &strength))
			{
				SDL_Log("aurora [on|off] [strength]");
				return;
			}
			aurora_set(&potop->world.aurora, SDL_strcmp(first, "on") == 0, strength);
		}
		else if (has_first)
		{
			SDL_Log("aurora [on|off] [strength]");
			return;
		}
		SDL_Log("Aurora: %s (strength %.2f%s)", potop->world.aurora.on ? "on" : "off", (double)potop->world.aurora.strength,
			potop->world.aurora.on && potop->world.daylight.sun_elevation_degrees > -4.0f ? ", waiting for the dark" : "");
	}
	else if (SDL_strcmp(command, "rain") == 0)
	{
		// The simulation's rain (water.raining, the R key's), and how hard
		// it looks (render.rain_intensity)
		float intensity = potop->settings.render.rain_intensity;

		if (has_first && (SDL_strcmp(first, "on") == 0 || SDL_strcmp(first, "off") == 0))
		{
			if (has_second && (!read_number(second, &intensity) || intensity < 0.0f || intensity > 1.0f))
			{
				SDL_Log("rain [on|off] [intensity 0..1]");
				return;
			}
			world_touch_water(&potop->world);
			potop->world.water.raining = SDL_strcmp(first, "on") == 0;
			potop->settings.render.rain_intensity = intensity;
		}
		else if (has_first)
		{
			SDL_Log("rain [on|off] [intensity 0..1]");
			return;
		}
		SDL_Log("Rain: %s (intensity %.2f)", potop->world.water.raining ? "on" : "off", (double)potop->settings.render.rain_intensity);
	}
	else if (SDL_strcmp(command, "rainbow") == 0)
	{
		// The game's say (rainbow_set): on (with a strength) or off
		float strength = potop->world.rain.rainbow_strength > 0.0f ? potop->world.rain.rainbow_strength : 1.0f;

		if (has_first && (SDL_strcmp(first, "on") == 0 || SDL_strcmp(first, "off") == 0))
		{
			if (has_second && !read_number(second, &strength))
			{
				SDL_Log("rainbow [on|off] [strength]");
				return;
			}
			rainbow_set(&potop->world.rain, SDL_strcmp(first, "on") == 0, strength);
		}
		else if (has_first)
		{
			SDL_Log("rainbow [on|off] [strength]");
			return;
		}
		SDL_Log("Rainbow: %s (strength %.2f)%s", potop->world.rain.rainbow_on ? "on" : "off", (double)potop->world.rain.rainbow_strength,
			potop->world.rain.rainbow_on && (potop->world.daylight.sun_elevation_degrees < 0.0f || potop->world.daylight.sun_elevation_degrees > 42.0f)
				? ", but the sun is not where one shows (above the horizon, under 42 degrees)" : "");
	}
	else if (SDL_strcmp(command, "spawn") == 0)
	{
		spawn_command(potop, has_first ? first : NULL, has_second ? second : NULL);
	}
	else if (SDL_strcmp(command, "decal") == 0)
	{
		// A decal where the middle of the screen looks (the ground or what
		// stands there), for trying them out
		decals_t *decals = &potop->world.decals;
		int kind = has_first ? decals_find_kind(decals, first) : -1;
		float size = 0.0f;
		vec3_t origin;
		vec3_t direction;
		float from[3];
		float to[3];
		physics_cast_t cast;

		if (has_first && SDL_strcmp(first, "clear") == 0)
		{
			decals_clear(decals);
			SDL_Log("Decals: all gone");
		}
		else if (kind < 0)
		{
			SDL_Log("decal <kind> [size meters], or decal clear; the kinds (data/decals.ini):");
			for (int i = 0; i < decals->kind_count; i++)
			{
				SDL_Log("  %s", decals->kinds[i].name);
			}
		}
		else
		{
			if (has_second)
			{
				read_number(second, &size);
			}
			camera_pixel_ray(&potop->camera, 0.5f, 0.5f, 1, 1, &origin, &direction);
			from[0] = origin.x;
			from[1] = origin.y;
			from[2] = origin.z;
			to[0] = origin.x + direction.x * 500.0f;
			to[1] = origin.y + direction.y * 500.0f;
			to[2] = origin.z + direction.z * 500.0f;
			// (what stands there, or the ground, whichever is nearer)
			{
				vec3_t ground_hit;
				bool on_ground = terrain_raycast(&potop->world.terrain, origin, direction, 500.0f, &ground_hit);
				bool on_body = physics_cast_segment(&potop->world.physics, from, to, &cast);
				float ground_distance = on_ground ? vec3_length(vec3_subtract(ground_hit, origin)) : 1e30f;

				if (on_ground && (!on_body || ground_distance < cast.fraction * 500.0f))
				{
					const terrain_t *terrain = &potop->world.terrain;
					float step = terrain->cell_size_meters;
					float slope_x = terrain_sample_height_meters(terrain, ground_hit.x + step, ground_hit.z)
						- terrain_sample_height_meters(terrain, ground_hit.x - step, ground_hit.z);
					float slope_z = terrain_sample_height_meters(terrain, ground_hit.x, ground_hit.z + step)
						- terrain_sample_height_meters(terrain, ground_hit.x, ground_hit.z - step);
					float length = SDL_sqrtf(slope_x * slope_x + 4.0f * step * step + slope_z * slope_z);

					cast.point[0] = ground_hit.x;
					cast.point[1] = ground_hit.y;
					cast.point[2] = ground_hit.z;
					cast.normal[0] = -slope_x / length;
					cast.normal[1] = 2.0f * step / length;
					cast.normal[2] = -slope_z / length;
					on_body = true;
				}
				if (on_body)
				{
					decals_add(decals, kind, cast.point, cast.normal, size, potop->world.elapsed_seconds);
					SDL_Log("Decal '%s' at x %.2f y %.2f z %.2f (%d now)", decals->kinds[kind].name, (double)cast.point[0], (double)cast.point[1],
						(double)cast.point[2], decals->count);
				}
				else
				{
					SDL_Log("Decal: nothing there (look at the ground or at something standing)");
				}
			}
		}
	}
	else if (SDL_strcmp(command, "wreck") == 0)
	{
		vec3_t origin;
		vec3_t direction;
		vec3_t ground_hit;

		if (!has_first)
		{
			SDL_Log("wreck <name> | clear | ball | blast [kg] | stats | values [part] | foresee [on|off]  (data/wrecks/NAME.wreck, where the middle of the screen looks at the ground)");
			return;
		}
		if (SDL_strcmp(first, "clear") == 0)
		{
			wrecks_clear(&potop->world.wrecks, &potop->world.objects);
			SDL_Log("Wrecks: all taken away");
			return;
		}
		camera_pixel_ray(&potop->camera, 0.5f, 0.5f, 1, 1, &origin, &direction);
		// The ball gun's ball (explosives.ini's ball) thrown from the eye
		// where the screen's middle looks, as the weapon throws it
		if (SDL_strcmp(first, "stats") == 0)
		{
			wrecks_log_stats(&potop->world.wrecks);
			return;
		}
		// Looking ahead of a thrown thing for the objects it will hit, to
		// put up their wrecks before it lands (wrecks_foresee)
		if (SDL_strcmp(first, "foresee") == 0)
		{
			if (has_second)
			{
				potop->world.wrecks.foresee_off = SDL_strcmp(second, "off") == 0 || SDL_strcmp(second, "0") == 0;
			}
			SDL_Log("Wrecks: looking ahead of what is thrown is %s", potop->world.wrecks.foresee_off ? "off" : "on");
			return;
		}
		if (SDL_strcmp(first, "values") == 0)
		{
			wrecks_log_values(&potop->world.wrecks, has_second ? second : NULL);
			return;
		}
		if (SDL_strcmp(first, "ball") == 0)
		{
			float from[3] = { origin.x + direction.x * 0.9f, origin.y + direction.y * 0.9f, origin.z + direction.z * 0.9f };
			float towards[3] = { direction.x, direction.y, direction.z };

			explosives_throw(&potop->session.explosives, &potop->world, explosives_find(&potop->session.explosives, "ball"), from, towards, -1);
			return;
		}
		// A blast of so many kilograms where the middle of the screen looks
		// (the first thing there: a piece, the ground), on the buildings alone
		if (SDL_strcmp(first, "blast") == 0)
		{
			float from[3] = { origin.x, origin.y, origin.z };
			float to[3] = { origin.x + direction.x * 300.0f, origin.y + direction.y * 300.0f, origin.z + direction.z * 300.0f };
			float kilograms = SDL_max((float)SDL_atof(after_first), 0.0f);
			physics_cast_t cast;

			if (kilograms <= 0.0f)
			{
				kilograms = 3.0f;
			}
			if (!physics_cast_segment(&potop->world.physics, from, to, &cast))
			{
				// (the ground beyond the physics' tiles)
				if (!terrain_raycast(&potop->world.terrain, origin, direction, 300.0f, &ground_hit))
				{
					SDL_Log("Wrecks: nothing there for a blast (300 m at most)");
					return;
				}
				cast.point[0] = ground_hit.x;
				cast.point[1] = ground_hit.y + 0.5f;
				cast.point[2] = ground_hit.z;
			}
			{
				// (a little back from what it hit, towards the eye)
				float at[3] = { cast.point[0] - direction.x * 0.2f, cast.point[1] - direction.y * 0.2f, cast.point[2] - direction.z * 0.2f };

				wrecks_blast_plants(&potop->world.wrecks, potop->world.physics.world, &potop->world.objects, &potop->world.terrain, at, kilograms);
				wrecks_blast(&potop->world.wrecks, at, kilograms);
			}
			return;
		}
		if (!terrain_raycast(&potop->world.terrain, origin, direction, 300.0f, &ground_hit))
		{
			SDL_Log("Wrecks: look at the ground where it should stand (300 m at most)");
			return;
		}
		// (its front, +Z, towards the one placing it; the ground under it
		// made level first: nothing of it in the ground, nothing in the air)
		wrecks_place_level(&potop->world.wrecks, potop->world.physics.world, &potop->world.objects, &potop->world.terrain, &potop->world.water, first,
			ground_hit.x, ground_hit.z, SDL_atan2f(origin.x - ground_hit.x, origin.z - ground_hit.z));
	}
	else if (SDL_strcmp(command, "burn") == 0)
	{
		vec3_t origin;
		vec3_t direction;
		object_ray_hit_t hit;

		if (has_first && SDL_strcmp(first, "clear") == 0)
		{
			burning_clear(&potop->world.burning, &potop->world.objects, &potop->world.particles);
			SDL_Log("Burning: every fire out");
			return;
		}
		camera_pixel_ray(&potop->camera, 0.5f, 0.5f, 1, 1, &origin, &direction);
		if (objects_raycast(&potop->world.objects, origin, direction, 60.0f, OBJECTS_RAY_ALL, &hit, 1) < 1)
		{
			SDL_Log("Burning: no object there (look at one, 60 m at most)");
			return;
		}
		{
			float point[3] = { hit.point.x, hit.point.y, hit.point.z };
			const object_instance_t *instance = &potop->world.objects.instances[hit.instance];

			SDL_Log("Burning: '%s' (object %u) at (%.2f, %.2f, %.2f)", potop->world.objects.types.types[instance->type].name, (unsigned)instance->id,
				(double)point[0], (double)point[1], (double)point[2]);
			if (!burning_ignite(&potop->world.burning, &potop->world.objects, &potop->world.particles, hit.instance, point))
			{
				SDL_Log("Burning: it is burning already, or there are as many fires as there can be");
			}
		}
	}
	else if (SDL_strcmp(command, "effect") == 0)
	{
		char name[PARTICLES_EFFECT_NAME_LENGTH];
		float x;
		float y;
		float z;
		int effect;

		if (has_first && SDL_strcmp(first, "stop") == 0)
		{
			particles_stop_all(&potop->world.particles);
			SDL_Log("Effects: all stopped");
			return;
		}
		if (!has_first)
		{
			SDL_Log("effect <name> [<x> <y> <z>] | stop  (a particles.ini effect where the middle of the screen looks, or at a point: meters, y its height)");
			return;
		}
		if (SDL_sscanf(after_first, "%f %f %f", &x, &y, &z) != 3)
		{
			// (where the middle of the screen looks: the ground or what
			// stands there, whichever is nearer)
			vec3_t origin;
			vec3_t direction;
			vec3_t ground_hit;
			float from[3];
			float to[3];
			physics_cast_t cast;
			bool on_ground;
			bool on_body;
			float ground_distance;

			camera_pixel_ray(&potop->camera, 0.5f, 0.5f, 1, 1, &origin, &direction);
			from[0] = origin.x;
			from[1] = origin.y;
			from[2] = origin.z;
			to[0] = origin.x + direction.x * 500.0f;
			to[1] = origin.y + direction.y * 500.0f;
			to[2] = origin.z + direction.z * 500.0f;
			on_ground = terrain_raycast(&potop->world.terrain, origin, direction, 500.0f, &ground_hit);
			on_body = physics_cast_segment(&potop->world.physics, from, to, &cast);
			ground_distance = on_ground ? vec3_length(vec3_subtract(ground_hit, origin)) : 1e30f;
			if (on_body && ground_distance > cast.fraction * 500.0f)
			{
				x = cast.point[0];
				y = cast.point[1];
				z = cast.point[2];
			}
			else if (on_ground)
			{
				x = ground_hit.x;
				y = ground_hit.y;
				z = ground_hit.z;
			}
			else
			{
				SDL_Log("Effects: nothing there (look at the ground or at something standing, or give a point)");
				return;
			}
		}
		SDL_strlcpy(name, first, sizeof(name));
		effect = particles_find_effect(&potop->world.particles, name);
		if (effect < 0)
		{
			SDL_Log("Effects: particles.ini has no [%s]", name);
			return;
		}
		SDL_Log("Effects: [%s] at (%.2f, %.2f, %.2f): emitter %u", name, (double)x, (double)y, (double)z,
			particles_play(&potop->world.particles, effect, x, y, z));
	}
	else if (SDL_strcmp(command, "torch") == 0)
	{
		player_t *player = &potop->session.player;

		player->light_on = has_first ? SDL_strcmp(first, "on") == 0 : !player->light_on;
		SDL_Log("The torch: %s%s", player->light_on ? "lit" : "out", player->light_on && !potop->camera.first_person ? " (shown on foot)" : "");
	}
	else if (SDL_strcmp(command, "lights") == 0)
	{
		// The lamps: on, off, or with the day (the game's API: lights_set_lamps)
		if (has_first && SDL_strcmp(first, "on") == 0)
		{
			potop->settings.render.lamps_with_the_day = false;
			lights_set_lamps(&potop->world.lights, LIGHTS_LAMPS_ON);
		}
		else if (has_first && SDL_strcmp(first, "off") == 0)
		{
			potop->settings.render.lamps_with_the_day = false;
			lights_set_lamps(&potop->world.lights, LIGHTS_LAMPS_OFF);
		}
		else if (has_first && SDL_strcmp(first, "auto") == 0)
		{
			potop->settings.render.lamps_with_the_day = true;
			lights_set_lamps(&potop->world.lights, LIGHTS_LAMPS_AUTOMATIC);
		}
		else if (has_first)
		{
			SDL_Log("lights [on|off|auto]");
			return;
		}
		SDL_Log("Lamps: %s; %d lights lighting, %d placed", potop->settings.render.lamps_with_the_day ? "with the day"
			: (potop->world.lights.lamps == LIGHTS_LAMPS_ON ? "on" : "off"), potop->world.lights.count, potop->world.lights.placed_count);
	}
	else if (SDL_strcmp(command, "awake") == 0)
	{
		// The bodies the physics keeps awake: which, and what the water
		// does to each (the first few; awake N: that many)
		physics_log_awake(&potop->world.physics, &potop->world.objects, has_first ? SDL_max(SDL_atoi(first), 0) : 12);
	}
	else if (SDL_strcmp(command, "thread") == 0)
	{
		// The physics step's middle on a thread of its own, or where the
		// simulation calls it (thread on, thread off)
		if (has_first)
		{
			potop->world.settings->physics.own_thread = SDL_strcmp(first, "off") != 0 && SDL_strcmp(first, "0") != 0;
		}
		SDL_Log("Physics: its steps %s; the world busy %.1f ms a step lately", potop->world.settings->physics.own_thread
			? "on a thread of their own" : "where the simulation calls them", (double)potop->world.physics.busy_seconds_usual * 1000.0);
	}
	else if (SDL_strcmp(command, "busy") == 0)
	{
		// The physics taken for busy so many milliseconds after each step
		// (a step on another thread, pretended): the walker goes by what
		// was asked ahead for it, the rays find nothing, the physics is
		// not stepped meanwhile. busy 0: never
		if (has_first)
		{
			physics_pretend_busy(&potop->world.physics, (float)SDL_atof(first));
		}
		SDL_Log("Physics: taken for busy %.0f ms after each step; the walker's last margin %.2f m, %d planes kept for it, %d of its moves by them since the last step",
			(double)potop->world.physics.pretend_busy_milliseconds, (double)potop->world.physics.walker_margin,
			potop->world.physics.walker_plane_count, potop->world.physics.walker_moves_from_cache);
	}
	else if (SDL_strcmp(command, "sky_refresh") == 0)
	{
		// The sky's occlusion round the eye worked out again on the CPU
		// ("sky_refresh 16": the square 16 m either way; sky_occlusion.h)
		float half_side = has_first ? (float)SDL_atof(first) : 16.0f;

		if (!sky_occlusion_refresh_start(&potop->world.sky_occlusion, &potop->world.terrain, &potop->world.objects, &potop->settings.render,
			potop->camera.eye_position.x, potop->camera.eye_position.z, half_side > 0.0f ? half_side : 16.0f))
		{
			SDL_Log("sky_refresh: cannot start (no sky occlusion worked out yet, or one being worked out)");
		}
	}
	else if (SDL_strcmp(command, "sky_refresh_gpu") == 0 || SDL_strcmp(command, "sky_compare") == 0)
	{
		// The same, the rays on the GPU, a few points each frame
		// ("sky_refresh_gpu 64 8192": 64 m either way, 8192 points a frame);
		// sky_compare: and then on the CPU too, how the two differ told in
		// the log
		float half_side = has_first ? (float)SDL_atof(first) : 16.0f;

		if (!sky_occlusion_refresh_start_gpu(&potop->world.sky_occlusion, &potop->world.terrain, &potop->world.objects, &potop->settings.render,
			potop->world.renderer.height_texture, potop->camera.eye_position.x, potop->camera.eye_position.z, half_side > 0.0f ? half_side : 16.0f,
			has_second ? SDL_atoi(second) : 0, SDL_strcmp(command, "sky_compare") == 0))
		{
			SDL_Log("%s: cannot start (no sky occlusion worked out yet, or one being worked out)", command);
		}
	}
	else if (SDL_strcmp(command, "sky_window") == 0)
	{
		// The fine window of the sky's light round the eye, a trial
		// (sky_window.h): "sky_window on [texels a frame]", "sky_window
		// off", "sky_window again" (all of it worked out anew),
		// "sky_window least 0.08", "sky_window rays 500" (a ray's length);
		// alone: how far it has got. Wants the rays' scene (turned on here
		// if it is off)
		sky_window_t *window = &potop->world.sky_window;

		if (has_first && SDL_strcmp(first, "on") == 0)
		{
			window->on = true;
			window->failed = false;
			if (has_second)
			{
				window->texels_a_frame = SDL_clamp(SDL_atoi(second), 64, SKY_WINDOW_SIZE * SKY_WINDOW_SIZE);
			}
			if (!potop->world.ray_scene.on)
			{
				potop->world.ray_scene.on = true;
				potop->world.ray_scene.reach_meters = potop->world.ray_scene.reach_meters > 0.0f ? potop->world.ray_scene.reach_meters : 150.0f;
				potop->world.ray_scene.made = false;
			}
		}
		else if (has_first && SDL_strcmp(first, "off") == 0)
		{
			window->on = false;
		}
		else if (has_first && SDL_strcmp(first, "again") == 0)
		{
			sky_window_again(window);
		}
		else if (has_second && SDL_strcmp(first, "least") == 0)
		{
			window->least_light = (float)SDL_clamp(SDL_atof(second), 0.001, 1.0);
			sky_window_again(window);
		}
		else if (has_second && SDL_strcmp(first, "rays") == 0)
		{
			window->ray_meters = (float)SDL_clamp(SDL_atof(second), 1.0, 5000.0);
			sky_window_again(window);
		}
		SDL_Log("sky_window: %s%s; %d of the %d tiles within %.0f m of the eye worked out by rays (the window keeps %.0f m across; %d texels "
			"a frame, 2 points each; rays of %.0f m, the rays' scene's objects within %.0f m of the eye; no texel under %.3f of the sky's light)",
			window->on ? "on" : "off", window->failed ? ", but it could not be made (no rays or no texture table here, or its shader not built)" : "",
			window->worked_count, window->worked_most, (double)SKY_WINDOW_WORKED_METERS, (double)((float)SKY_WINDOW_SIZE * SKY_WINDOW_TEXEL_METERS),
			window->texels_a_frame > 0 ? window->texels_a_frame : 4096,
			(double)(window->ray_meters > 0.0f ? window->ray_meters : 500.0f), (double)potop->world.ray_scene.reach_meters,
			(double)(window->least_light > 0.0f ? window->least_light : 0.08f));
	}
	else if (SDL_strcmp(command, "sky_fill") == 0)
	{
		// The sky's light on the ground round the eye by the card's own
		// rays, a trial (sky_fill.h): "sky_fill 32 4096 500": 32 m either
		// way, 4096 texels a frame, rays of 500 m through the objects;
		// "sky_fill least 0.08": the least light a texel is let have.
		// Wants the rays' scene (rays on)
		sky_fill_t *fill = &potop->world.sky_fill;

		if (has_first && SDL_strcmp(first, "map") == 0)
		{
			// ("sky_fill map": the whole map's sky's light made this way,
			// at once: nothing is drawn until it is done)
			if (!potop->world.ray_scene.on)
			{
				potop->world.ray_scene.on = true;
				potop->world.ray_scene.reach_meters = potop->world.ray_scene.reach_meters > 0.0f ? potop->world.ray_scene.reach_meters : 150.0f;
				potop->world.ray_scene.made = false;
			}
			// (done between this frame and the next: potop_app.c)
			fill->map_asked = true;
		}
		else if (has_second && SDL_strcmp(first, "least") == 0)
		{
			fill->least_light = (float)SDL_clamp(SDL_atof(second), 0.001, 1.0);
			SDL_Log("sky_fill: no texel under %.3f of the sky's light from now on", (double)fill->least_light);
		}
		else if (!potop->world.ray_scene.on)
		{
			SDL_Log("sky_fill: the rays' scene is off (rays on [meters] first: what a ray can meet is what is in it)");
		}
		else
		{
			float half_side = has_first ? (float)SDL_atof(first) : 32.0f;

			if (!sky_fill_start(fill, &potop->world.sky_occlusion, &potop->world.terrain, &potop->settings.render,
				potop->camera.eye_position.x, potop->camera.eye_position.z, half_side > 0.0f ? half_side : 32.0f,
				has_second ? SDL_atoi(second) : 0, has_third ? (float)SDL_atof(third) : 0.0f))
			{
				SDL_Log("sky_fill: cannot start (no rays on this card, no sky occlusion worked out yet, or one being worked out)");
			}
			else if (half_side + potop->world.sky_fill.ray_meters > potop->world.ray_scene.reach_meters)
			{
				SDL_Log("sky_fill: the rays' scene holds the objects within %.0f m of the eye: farther ones are not met (rays on <meters> for more)",
					(double)potop->world.ray_scene.reach_meters);
			}
		}
	}
	else if (SDL_strcmp(command, "sky_bake_rays") == 0)
	{
		// The whole map's sky occlusion by rays on the GPU, a square after
		// the other ("sky_bake_rays 8192": 8192 points a frame, 128 rays each;
		// fewer: the frames go smoother and it takes longer)
		if (!sky_occlusion_refresh_whole(&potop->world.sky_occlusion, &potop->world.terrain, &potop->world.objects, &potop->settings.render,
			potop->world.renderer.height_texture, has_first ? SDL_atoi(first) : 0))
		{
			SDL_Log("sky_bake_rays: cannot start (no sky occlusion worked out yet, or one being worked out)");
		}
	}
	else if (SDL_strcmp(command, "render_skip") == 0)
	{
		// A part of the picture left out or put back, to see what it costs
		// ("render_skip fog"; "render_skip none": all back; alone: which are out)
		if (has_first && SDL_strcmp(first, "none") == 0)
		{
			potop->world.render_skip = 0;
		}
		for (int part = 0; has_first && part < WORLD_SKIP_COUNT; part++)
		{
			if (SDL_strcmp(first, world_render_skip_name(part)) == 0)
			{
				potop->world.render_skip ^= 1u << part;
			}
		}
		for (int part = 0; part < WORLD_SKIP_COUNT; part++)
		{
			SDL_Log("render_skip: %-10s %s", world_render_skip_name(part), (potop->world.render_skip & (1u << part)) != 0 ? "LEFT OUT" : "drawn");
		}
	}
	else if (SDL_strcmp(command, "render_only") == 0)
	{
		// Every part of the picture left out but the one or two named
		// ("render_only plants", "render_only plants terrain"), to see one
		// alone; "render_skip none" puts all back. The plants' lighting and
		// the anti-aliasing are not parts of the picture to leave out here:
		// they stay as they are
		uint32_t every = (1u << WORLD_SKIP_COUNT) - 1u;
		uint32_t kept = (1u << WORLD_SKIP_PLANT_LIGHT) | (1u << WORLD_SKIP_TAA);
		bool known = false;

		for (int part = 0; part < WORLD_SKIP_COUNT; part++)
		{
			if ((has_first && SDL_strcmp(first, world_render_skip_name(part)) == 0)
				|| (has_second && SDL_strcmp(second, world_render_skip_name(part)) == 0))
			{
				kept |= 1u << part;
				known = true;
			}
		}
		if (known)
		{
			// (what was left out of those two stays left out)
			potop->world.render_skip = (every & ~kept) | (potop->world.render_skip & ((1u << WORLD_SKIP_PLANT_LIGHT) | (1u << WORLD_SKIP_TAA)));
		}
		else
		{
			SDL_Log("render_only: which part? (render_skip lists them)");
		}
		for (int part = 0; part < WORLD_SKIP_COUNT; part++)
		{
			SDL_Log("render_only: %-11s %s", world_render_skip_name(part), (potop->world.render_skip & (1u << part)) != 0 ? "LEFT OUT" : "drawn");
		}
	}
	else if (SDL_strcmp(command, "rays") == 0)
	{
		// A trial: the scene's structures for the rays made and kept, to
		// see what they cost ("rays on", "rays on 200": within so many
		// meters of the eye; "rays off"; alone: what there is)
		ray_scene_t *scene = &potop->world.ray_scene;

		if (!gpu_rays_available())
		{
			SDL_Log("rays: this card has none");
		}
		else
		{
			if (has_first && SDL_strcmp(first, "on") == 0)
			{
				double reach = has_second ? SDL_atof(second) : 150.0;

				scene->on = true;
				scene->reach_meters = (float)SDL_clamp(reach, 16.0, 2000.0);
				scene->made = false;
			}
			else if (has_first && SDL_strcmp(first, "off") == 0)
			{
				scene->on = false;
			}
			else if (has_first && SDL_strcmp(first, "ao") == 0)
			{
				// ("rays ao on", "rays ao on 30": a ray so many meters
				// long; "rays ao off"; "rays far 0.5": a far hit hiding
				// so much)
				ambient_occlusion_t *occlusion = &potop->world.ambient_occlusion;

				potop->world.ray_occlusion = has_second && SDL_strcmp(second, "on") == 0;
				if (potop->world.ray_occlusion)
				{
					occlusion->ray_reach_meters = has_third ? (float)SDL_clamp(SDL_atof(third), 0.5, 2000.0) : 30.0f;
					occlusion->ray_far_share = 0.0f;
					if (occlusion->ray_history_weight <= 0.0f)
					{
						occlusion->ray_history_weight = 0.95f;
						occlusion->ray_smooth_reach = 2;
					}
					if (!scene->on)
					{
						scene->on = true;
						scene->reach_meters = scene->reach_meters > 0.0f ? scene->reach_meters : 150.0f;
						scene->made = false;
					}
				}
				SDL_Log("rays: the ambient occlusion's first step %s (a ray of %.1f m; rays far <share>: how much a far hit hides, now %.2f)",
					potop->world.ray_occlusion ? "by rays" : "from the depth, as it was", (double)occlusion->ray_reach_meters,
					(double)occlusion->ray_far_share);
			}
			else if (has_second && SDL_strcmp(first, "far") == 0)
			{
				potop->world.ambient_occlusion.ray_far_share = (float)SDL_clamp(SDL_atof(second), 0.0, 1.0);
			}
			else if (has_second && SDL_strcmp(first, "smooth") == 0)
			{
				// ("rays smooth 2": this frame's rays smoothed over two
				// half size pixels each way, five by five, before they
				// join the history; 1 three by three, 0 not)
				potop->world.ambient_occlusion.ray_smooth_reach = SDL_clamp(SDL_atoi(second), 0, 3);
			}
			else if (has_second && SDL_strcmp(first, "history") == 0)
			{
				// (how much of the frames before stays each frame: 0.875
				// is the screen's own, about eight frames; 0.95 twenty)
				potop->world.ambient_occlusion.ray_history_weight = (float)SDL_clamp(SDL_atof(second), 0.5, 0.99);
			}
			SDL_Log("rays: %s, within %.0f m of the eye: %d instances (the ground's patch of %d triangles one of them), room for %u",
				scene->on ? "on" : "off", (double)scene->reach_meters, scene->instance_count, scene->ground_triangles, scene->top_room);
			SDL_Log("rays: %d models have a structure, of %.2f million triangles in all%s; every structure together: %.1f MB of the card",
				potop->world.objects.ray_bottom_count, (double)potop->world.objects.ray_bottom_triangles / 1e6,
				scene->more_to_make ? " (more are being made)" : "", (double)gpu_ray_bytes() / 1048576.0);
			SDL_Log("rays: the scene's structure made again %d times since this was last asked (gpu_times: rays: build)", scene->makings);
			scene->makings = 0;
		}
	}
	else if (SDL_strcmp(command, "shading_rate") == 0)
	{
		// A trial: the terrain's or the water's pixels shaded in blocks
		// ("shading_rate terrain 2": 2 by 2; 1: each pixel; alone: as it is)
		int block = has_second ? SDL_atoi(second) : 0;

		if (!gpu_shading_rate_available())
		{
			SDL_Log("shading_rate: this card has none");
		}
		else if (has_second && block != 1 && block != 2 && block != 4)
		{
			SDL_Log("shading_rate: blocks of 1, 2 or 4 pixels a side");
		}
		else
		{
			if (has_second && SDL_strcmp(first, "terrain") == 0)
			{
				// ("shading_rate terrain 2 123": the levels of detail 1, 2
				// and 3 alone, 0 the finest, nearest the eye; none told: all)
				potop->world.terrain_shading_block = block;
				potop->world.terrain_shading_levels = 0u;
				for (const char *digit = third; has_third && *digit != '\0'; digit++)
				{
					if (*digit >= '0' && *digit < '0' + TERRAIN_LOD_LEVEL_COUNT)
					{
						potop->world.terrain_shading_levels |= 1u << (*digit - '0');
					}
				}
			}
			else if (has_second && SDL_strcmp(first, "water") == 0)
			{
				potop->world.water_shading_block = block;
			}
			else if (has_first)
			{
				SDL_Log("shading_rate: terrain or water, then 1, 2 or 4");
			}
			SDL_Log("shading_rate: the terrain in blocks of %d (levels of detail: %s%s%s%s%s%s%s), the water in blocks of %d",
				SDL_max(potop->world.terrain_shading_block, 1), potop->world.terrain_shading_levels == 0u ? "all" : "",
				(potop->world.terrain_shading_levels & 1u) != 0u ? "0" : "", (potop->world.terrain_shading_levels & 2u) != 0u ? "1" : "",
				(potop->world.terrain_shading_levels & 4u) != 0u ? "2" : "", (potop->world.terrain_shading_levels & 8u) != 0u ? "3" : "",
				(potop->world.terrain_shading_levels & 16u) != 0u ? "4" : "", (potop->world.terrain_shading_levels & 32u) != 0u ? "5" : "",
				SDL_max(potop->world.water_shading_block, 1));
			// (how many chunks the last frame drew at each level)
			SDL_Log("shading_rate: the terrain's chunks at each level of detail last frame: %d %d %d %d %d %d",
				potop->world.renderer.chunks_per_lod_level[0], potop->world.renderer.chunks_per_lod_level[1],
				potop->world.renderer.chunks_per_lod_level[2], potop->world.renderer.chunks_per_lod_level[3],
				potop->world.renderer.chunks_per_lod_level[4], potop->world.renderer.chunks_per_lod_level[5]);
		}
	}
	else if (SDL_strcmp(command, "gpu_times") == 0)
	{
		// The card's own time for each part of the frame (gpu_timer.h), a
		// mean of the frames since this was last asked
		gpu_timer_t *timer = &potop->world.gpu_timer;
		double total = 0.0;

		if (!timer->available)
		{
			SDL_Log("gpu_times: this card has no timers");
		}
		else
		{
			SDL_Log("gpu_times: the card's milliseconds a frame, over the last %d frames", timer->frame_count);
			for (int pass = 0; pass < GPU_PASS_COUNT; pass++)
			{
				double milliseconds = gpu_timer_average(timer, (gpu_pass_t)pass);

				// (the whole frame is not a part: told after them)
				if (pass == GPU_PASS_FRAME)
				{
					continue;
				}
				total += milliseconds;
				// (a part that ran in some of the frames alone: what it costs a frame it runs in)
				if (gpu_timer_statistics_slot((gpu_pass_t)pass) >= 0 && gpu_timer_count_average(timer, (gpu_pass_t)pass, GPU_STATISTIC_TRIANGLES) > 0.0)
				{
					// (what the card did for it, counted, a frame: in millions;
					// the fragments as many times the scene's pixels)
					double screen = (double)SDL_max(potop->world.scene_target.width * potop->world.scene_target.height, 1);
					double fragments = gpu_timer_count_average(timer, (gpu_pass_t)pass, GPU_STATISTIC_FRAGMENTS);

					SDL_Log("  %-15s %6.3f   %.2f M triangles (%.2f M past the clipping), %.2f M vertices, %.2f M fragments (%.2fx the screen)",
						gpu_timer_pass_name((gpu_pass_t)pass), milliseconds,
						gpu_timer_count_average(timer, (gpu_pass_t)pass, GPU_STATISTIC_TRIANGLES) * 1e-6,
						gpu_timer_count_average(timer, (gpu_pass_t)pass, GPU_STATISTIC_CLIPPED) * 1e-6,
						gpu_timer_count_average(timer, (gpu_pass_t)pass, GPU_STATISTIC_VERTICES) * 1e-6, fragments * 1e-6, fragments / screen);
				}
				else if (timer->frames_run[pass] > 0 && timer->frames_run[pass] < timer->frame_count)
				{
					SDL_Log("  %-15s %6.3f   (in %d of the frames, %.3f in each of them)", gpu_timer_pass_name((gpu_pass_t)pass), milliseconds,
						timer->frames_run[pass], timer->milliseconds_sum[pass] / (double)timer->frames_run[pass]);
				}
				else
				{
					SDL_Log("  %-15s %6.3f", gpu_timer_pass_name((gpu_pass_t)pass), milliseconds);
				}
			}
			{
				double frame = gpu_timer_average(timer, GPU_PASS_FRAME);

				SDL_Log("  %-15s %6.3f (the parts timed)", "together", total);
				SDL_Log("  %-15s %6.3f (from the world's picture begun to the interface drawn: %.3f of it in no part above; what the card "
					"does before that, the water's steps and the particles' of the frame's update, is in neither)",
					"whole frame", frame, SDL_max(frame - total, 0.0));
			}
			SDL_Log("  the water's pixels in the picture, the card's last answer: %u (%s)", potop->world.water_pixels,
				potop->world.water_plenty ? "enough for the mirror" : "too few: the sky alone in it, where it is far");
			// (why the scene was copied and the puddles drawn, the last frame)
			{
				static const char *const puddles_why[] = { "none", "the rain", "wet ground in view", "water in view" };
				int why = SDL_clamp(potop->world.puddles_why, 0, 3);

				SDL_Log("  the scene copied for the water and the puddles, the last frame: %s (%s)", potop->world.scene_copied ? "yes" : "no",
					puddles_why[why]);
			}
			// (why the near shadow map's moving layer was drawn: world.h)
			SDL_Log("  near: moving was drawn in %d frames: %d for the still layer, %d whole for too much moving, %d for what moved (bodies, doors, spinning parts), "
				"%d for actors, %d for breakable buildings' pieces", potop->world.moving_shadow_frames, potop->world.moving_shadow_why[0],
				potop->world.moving_shadow_why[1], potop->world.moving_shadow_why[2], potop->world.moving_shadow_why[3],
				potop->world.moving_shadow_why[4]);
			SDL_Log("  told as moved a frame, anywhere on the land: %.1f bodies of the physics, %.1f others (doors, spinning parts)",
				(double)potop->world.objects.moved_told_bodies / (double)SDL_max(timer->frame_count, 1),
				(double)potop->world.objects.moved_told_others / (double)SDL_max(timer->frame_count, 1));
			potop->world.objects.moved_told_bodies = 0;
			potop->world.objects.moved_told_others = 0;
			potop->world.moving_shadow_frames = 0;
			SDL_zeroa(potop->world.moving_shadow_why);
			gpu_timer_reset(timer);
		}
	}
	else if (SDL_strcmp(command, "gpu_costs") == 0)
	{
		// What each part of the picture costs: the frame's time with each
		// left out in turn, told in the log ("gpu_costs 600": 600 frames
		// each, 300 if not told; the frame rate must be unlimited)
		world_render_costs(&potop->world, has_first ? SDL_atoi(first) : 0);
	}
	else if (SDL_strcmp(command, "reload") == 0)
	{
		// The models and textures written on disk since they were loaded,
		// loaded again (the game does not look for them on its own)
		bool changed = world_reload_changed_files(&potop->world);

		SDL_Log(changed ? "reload: what changed on disk was loaded again" : "reload: no model or texture changed on disk");
	}
	else if (SDL_strcmp(command, "seen_boxes") == 0)
	{
		potop->seen_boxes = !potop->seen_boxes;
		SDL_Log(potop->seen_boxes ? "seen_boxes: the nearest water found in view boxed in blue, the ground that may hold a puddle in orange (through what hides them)"
			: "seen_boxes: off");
	}
	else if (SDL_strcmp(command, "world_hold") == 0)
	{
		// Only the picture each frame: no actors, simulation, weapons,
		// particles, water read back or textures streamed
		// (potop_engine.h, world_held)
		potop->world_held = !potop->world_held;
		SDL_Log(potop->world_held ? "world_hold: the world stands, only its picture drawn each frame (world_hold again lets it go)"
			: "world_hold: the world goes on");
	}
	else if (SDL_strcmp(command, "check_hiz") == 0)
	{
		// The occlusion culling looked at from outside: the camera's
		// objects held as this frame culls them, the boxes it hid (red)
		// and let be drawn (green) shown, the camera's view drawn where it
		// was; the eye then free to go and see what is drawn behind a hill
		// (world.h, hiz_check). Again: all back as it was
		if (potop->world.hiz_check == 0)
		{
			potop->world.hiz_check = 1;
			potop->world.objects_cull_held = false;
			potop->world.objects.occlusion_shown = true;
			potop->world.objects.occlusion_all_shown = true;
			potop->world.objects.occlusion_drawn_only = false;
			potop->world.objects.occlusion_depth_shown = false;
			potop->world.objects.occlusion_in_world = true;
			SDL_Log("check_hiz: the objects held as culled from here, the view's outline in yellow, the boxes the occlusion hid in red, those it let be drawn in green, those in view it did not judge (drawn) in blue%s; fly off and look (check_hiz again ends it)",
				potop->world.objects.no_terrain_occlusion ? " (the OCCLUSION CULLING IS OFF: objects occlusion on)" : "");
		}
		else
		{
			potop->world.hiz_check = 0;
			potop->world.objects_cull_held = false;
			potop->world.objects.occlusion_shown = false;
			potop->world.objects.occlusion_all_shown = false;
			potop->world.objects.occlusion_in_world = false;
			SDL_Log("check_hiz: off, the objects culled each frame again");
		}
	}
	else if (SDL_strcmp(command, "object_boxes") == 0)
	{
		// The boxes of the objects the camera's cull lets be drawn, each
		// frame, where they stand: green those the occlusion judged, blue
		// those it did not (objects_cull.comp; the first 4096 the cull
		// comes upon, and only with the occlusion culling on)
		if (potop->world.hiz_check != 0)
		{
			SDL_Log("object_boxes: check_hiz is on (check_hiz again ends it)");
		}
		else
		{
			// ("object_boxes 120": within 120 m of the eye; 50 if not told)
			bool shown = has_first || !potop->world.objects.occlusion_drawn_only;
			float meters = has_first ? SDL_max((float)SDL_atof(first), 1.0f) : 50.0f;

			potop->world.objects.occlusion_drawn_meters = meters;

			potop->world.objects.occlusion_drawn_only = shown;
			potop->world.objects.occlusion_shown = shown;
			potop->world.objects.occlusion_all_shown = shown;
			potop->world.objects.occlusion_in_world = shown;
			potop->world.objects.occlusion_depth_shown = false;
			if (shown)
			{
				SDL_Log("object_boxes: the boxes of the objects drawn within %.0f m, green those the occlusion judged, blue those it did not%s", meters,
					potop->world.objects.no_terrain_occlusion ? " (the OCCLUSION CULLING IS OFF: none to show; objects occlusion on)" : "");
			}
			else
			{
				SDL_Log("object_boxes: off");
			}
		}
	}
	else if (SDL_strcmp(command, "objects_hold") == 0)
	{
		// The camera's objects drawn from the last cull, nothing found or
		// sent for them each frame (objects.h, cull_held): to see what of a
		// frame's time is the culling's. The camera left alone meanwhile
		potop->world.objects_cull_held = !potop->world.objects_cull_held;
		SDL_Log(potop->world.objects_cull_held ? "objects_hold: the objects drawn as last culled; leave the camera alone (objects_hold again culls them)"
			: "objects_hold: the objects culled each frame again");
	}
	else if (SDL_strcmp(command, "stutter_times") == 0)
	{
		// When the stutters come, with everything as it is, and what was
		// going on in each: the frames recorded with where their time went
		// and what was counted in them (profile.h; "stutter_times 60 1.5";
		// "stutter_times stop" ends it now)
		if (has_first && SDL_strcmp(first, "stop") == 0)
		{
			frame_profile_record_stop();
		}
		else
		{
			// (the interface not drawn meanwhile: out of what is measured)
			ui_backend_hide_while_recording(true);
			frame_profile_record(has_first ? SDL_atof(first) : 0.0, has_second ? SDL_atof(second) : 0.0);
		}
	}
	else if (SDL_strcmp(command, "stutter_hunt") == 0)
	{
		// Where the stutters come from: some seconds with everything, then
		// with each part of the picture and of the background's work left
		// out in turn, the frames much longer than the usual counted in
		// each ("stutter_hunt 20 1.5": 20 s each, a stutter 1.5 ms over the
		// usual frame; "stutter_hunt stop"). The frame rate unlimited, the
		// camera left alone
		if (has_first && SDL_strcmp(first, "stop") == 0)
		{
			world_stutter_hunt_stop(&potop->world);
		}
		else
		{
			ui_backend_hide_while_recording(true);
			world_stutter_hunt(&potop->world, has_first ? SDL_atof(first) : 0.0, has_second ? SDL_atof(second) : 0.0);
		}
	}
	else if (SDL_strcmp(command, "shader_skip") == 0)
	{
		// A part of a group of shaders' work left out or put back, to see
		// what it costs and what it does ("shader_skip plants wind";
		// "shader_skip plants none": all back; "shader_skip plants": which
		// are out)
		int group = has_first ? world_shader_group(first) : -1;

		if (group < 0)
		{
			SDL_Log("shader_skip: which shaders? (plants)");
		}
		else
		{
			if (has_second && SDL_strcmp(second, "none") == 0)
			{
				potop->world.shader_skip[group] = 0;
			}
			for (int part = 0; has_second && part < world_shader_part_count(group); part++)
			{
				if (SDL_strcmp(second, world_shader_part_name(group, part)) == 0)
				{
					potop->world.shader_skip[group] ^= 1u << part;
				}
			}
			for (int part = 0; part < world_shader_part_count(group); part++)
			{
				SDL_Log("shader_skip %s: %-13s %s", world_shader_group_name(group), world_shader_part_name(group, part),
					(potop->world.shader_skip[group] & (1u << part)) != 0 ? "LEFT OUT" : "done");
			}
		}
	}
	else if (SDL_strcmp(command, "gpu_profile") == 0)
	{
		// What each part of a group of shaders' work costs: the frame's
		// time with each left out in turn, told in the log ("gpu_profile
		// plants 1000": 1000 frames each, 500 if not told; the frame rate
		// must be unlimited; "render_only plants" first: the plants alone)
		int group = has_first ? world_shader_group(first) : -1;

		if (group < 0)
		{
			SDL_Log("gpu_profile: which shaders? (plants)");
		}
		else
		{
			world_shader_profile(&potop->world, group, has_second ? SDL_atoi(second) : 0);
		}
	}
	else if (SDL_strcmp(command, "sky_refresh_stop") == 0)
	{
		// What is being worked out again given up (the whole map: the
		// squares done stay)
		sky_occlusion_refresh_stop(&potop->world.sky_occlusion);
	}
	else if (SDL_strcmp(command, "sky_probe") == 0)
	{
		// What the sky's occlusion's rays do at the object looked at, just
		// this side of it, or at the ground looked at
		// (sky_occlusion_refresh_probe), told in the log
		vec3_t origin;
		vec3_t direction;
		object_ray_hit_t hit;

		camera_pixel_ray(&potop->camera, 0.5f, 0.5f, 1, 1, &origin, &direction);
		if (objects_raycast(&potop->world.objects, origin, direction, 60.0f, OBJECTS_RAY_ALL, &hit, 1) < 1)
		{
			vec3_t ground;

			// (no object: the ground looked at, the texels round that point)
			if (terrain_raycast(&potop->world.terrain, origin, direction, 60.0f, &ground))
			{
				SDL_Log("sky_probe: the ground at x %.1f z %.1f", (double)ground.x, (double)ground.z);
				sky_occlusion_refresh_probe(&potop->world.sky_occlusion, &potop->world.terrain, &potop->world.objects, &potop->settings.render,
					vec3_add(ground, vec3_scale(direction, -0.05f)), ground.x, ground.z);
			}
			else
			{
				SDL_Log("sky_probe: nothing there (look at an object or the ground, 60 m at most)");
			}
		}
		else
		{
			SDL_Log("sky_probe: %s, %.1f m away", potop->world.objects.types.types[potop->world.objects.instances[hit.instance].type].name,
				(double)hit.distance);
			sky_occlusion_refresh_probe(&potop->world.sky_occlusion, &potop->world.terrain, &potop->world.objects, &potop->settings.render,
				vec3_add(hit.point, vec3_scale(direction, -0.05f)), potop->world.objects.instances[hit.instance].x,
				potop->world.objects.instances[hit.instance].z);
		}
	}
	else if (SDL_strcmp(command, "lod") == 0)
	{
		console_lod(&potop->world.objects, has_first ? first : NULL, has_second ? second : NULL);
	}
	else if (SDL_strcmp(command, "vram") == 0)
	{
		// Where the card's memory goes: what the driver counts, then every
		// texture and buffer by the source file that made it and by kind,
		// the largest first (gpu.h); "vram <word>": those with the word
		gpu_vram_log(40, has_first ? first : NULL);
	}
	else if (SDL_strcmp(command, "textures") == 0 && has_first)
	{
		// The models' textures with the word in their path, each with
		// what it is at ("textures house_details")
		object_texture_cache_log(&potop->world.objects.textures, first);
	}
	else if (SDL_strcmp(command, "textures") == 0)
	{
		// The models' textures' streaming: how many, how many of them
		// whole, the memory they take against what they would whole
		int streamed = 0;
		int whole = 0;
		double megabytes = 0.0;
		double whole_megabytes = 0.0;

		object_texture_cache_stream_statistics(&potop->world.objects.textures, &streamed, &whole, &megabytes, &whole_megabytes);
		SDL_Log("Textures: %d of the models' %d are streamed, %d of them whole now; %.0f MB on the GPU of %.0f MB whole (streaming %s, whole within %.0f m)",
			streamed, potop->world.objects.textures.count, whole, megabytes, whole_megabytes,
			potop->world.objects.textures.streaming ? "on" : "off", (double)potop->world.objects.texture_full_meters);
		// (and who holds the large ones there)
		objects_log_textures(&potop->world.objects);
	}
	else if (SDL_strcmp(command, "farshadow") == 0)
	{
		// The far shadow map's draws written to the log, in the order they
		// are made over its frames, the next time it is begun
		potop->world.objects.far_shadow_tell = true;
		SDL_Log("The far shadow map's draws: told when it is next begun (render.far_shadow_draw_seconds above 0)");
	}
	else if (SDL_strcmp(command, "erosion") == 0)
	{
		if (has_first && SDL_strcmp(first, "on") != 0 && SDL_strcmp(first, "off") != 0)
		{
			SDL_Log("erosion [on | off]");
			return;
		}
		if (has_first)
		{
			potop->world.no_erosion = SDL_strcmp(first, "off") == 0;
		}
		SDL_Log("The erosion is %s", potop->world.no_erosion ? "off: the water wears nothing away and does not soak in" : "on");
	}
	else if (SDL_strcmp(command, "stream") == 0)
	{
		stream_command(potop, has_first ? first : "", has_second ? second : "");
	}
	else if (SDL_strcmp(command, "road") == 0)
	{
		road_command(potop, has_first ? first : "", has_second ? second : "");
	}
	else if (SDL_strcmp(command, "arizona") == 0)
	{
		// (the brush is half way to nothing at 0.62 of its radius: made as
		// much wider, so that its edge comes where it was asked)
		const float brush_share = 0.62f;
		float eye_x = potop->camera.first_person ? potop->camera.walker_x : potop->camera.target_x;
		float eye_z = potop->camera.first_person ? potop->camera.walker_z : potop->camera.target_z;
		float radius_meters;
		int soil = has_second ? -1 : SOIL_ARID;

		for (int i = 0; i < SOIL_TYPE_COUNT && has_second; i++)
		{
			soil = SDL_strcmp(second, soil_kinds[i].name) == 0 ? i : soil;
		}
		if (!has_first || !read_number(first, &radius_meters) || radius_meters <= 0.0f || soil < 0)
		{
			SDL_Log("arizona <radius in meters> [soil's name: arid without one]");
		}
		else if (!edit_terrain(&potop->world, EDIT_PAINT_SOIL, eye_x, eye_z, radius_meters / brush_share, 0.0f, (soil_type_t)soil, 0.0f))
		{
			SDL_Log("arizona: a baked map's ground stays as it is, open the .active one");
		}
		else
		{
			SDL_Log("The ground is %s now, %.0f m round you", soil_kinds[soil].name, (double)radius_meters);
		}
	}
	else if (SDL_strcmp(command, "scatter_beside") == 0)
	{
		potop->world.scatters_apart = has_first ? SDL_strcmp(first, "off") == 0 : !potop->world.scatters_apart;
		SDL_Log("The scattered grass and stones are chosen %s", potop->world.scatters_apart ? "one after the other" : "side by side");
	}
	else if (SDL_strcmp(command, "scatter_stones") == 0)
	{
		scatter_stones_t *stones = &potop->world.scatter_stones;
		bool on = has_first ? SDL_strcmp(first, "on") == 0 : !stones->on;

		if (has_first && !on && SDL_strcmp(first, "off") != 0)
		{
			SDL_Log("scatter_stones: on or off");
		}
		else if (on)
		{
			// (on already: made again, its pictures read again)
			if (scatter_stones_start(stones))
			{
				SDL_Log("The small stones are on");
			}
		}
		else
		{
			scatter_stones_stop(stones);
			SDL_Log("The small stones are off");
		}
	}
	else if (SDL_strcmp(command, "scatter_test") == 0)
	{
		scatter_look_t look = has_first ? scatter_test_look(first) : SCATTER_LOOK_GREEN;

		if (has_first && SDL_strcmp(first, "off") == 0)
		{
			scatter_test_stop(&potop->world.scatter_test);
			SDL_Log("The grass is off");
		}
		else if (look == SCATTER_LOOK_COUNT)
		{
			SDL_Log("scatter_test: green, dry or off");
		}
		else if (scatter_test_start(&potop->world.scatter_test, look))
		{
			SDL_Log("The grass: %s", has_first ? first : "green");
		}
	}
	else if (SDL_strcmp(command, "rock_cost") == 0)
	{
		// The stone's shader with a part of it left out, to see in
		// gpu_times' rocks what that part costs (prop_body.glsl, rock_test)
		// ("rock_cost all": each in turn, two seconds each, a table at the
		// end; stand still, the rocks in view)
		if (has_first && SDL_strcmp(first, "all") == 0)
		{
			potop->world.rock_cost_test = 0;
			potop->world.rock_cost_hunting = true;
			potop->world.rock_cost_settled = false;
			potop->world.rock_cost_ticks = SDL_GetTicks();
			SDL_Log("rock_cost all: 26 seconds, the picture changing as each part is left out; stand still");
		}
		else
		{
			if (has_first)
			{
				potop->world.rock_cost_test = SDL_clamp(SDL_atoi(first), 0, 12);
				potop->world.rock_cost_hunting = false;
			}
			SDL_Log("rock_cost %d: the stone's shader leaves out %s (0 to 12, or all; then gpu_times twice, and its rocks row against 0's)",
				potop->world.rock_cost_test, world_rock_cost_name(potop->world.rock_cost_test));
		}
	}
	else if (SDL_strcmp(command, "ao_depth") == 0)
	{
		// What the ambient occlusion's search reads: a small copy of the
		// scene's depth, or the depth itself (as it was), to compare the look
		// and gpu_times
		if (has_first)
		{
			potop->world.ambient_occlusion.from_full = SDL_strcmp(first, "full") == 0;
		}
		SDL_Log("ao_depth: the ambient occlusion searches %s (ao_depth copy | full; gpu_times' ao: find, the copy's making in it)",
			potop->world.ambient_occlusion.from_full ? "the scene's own depth, as it was" : "a small copy of the depth");
	}
	else if (SDL_strcmp(command, "taa_bytes") == 0 || SDL_strcmp(command, "bloom_bytes") == 0)
	{
		// The temporal anti-aliasing's pictures or the bloom's levels of 4
		// bytes a pixel (the default) or 8 (as they were), to compare the look and gpu_times
		bool temporal = SDL_strcmp(command, "taa_bytes") == 0;
		bool *small = temporal ? &potop->world.post.temporal_small : &potop->world.post.bloom_small;

		if (has_first)
		{
			*small = SDL_atoi(first) == 4;
		}
		SDL_Log("%s: %s of %d bytes a pixel (%s 4 | 8; gpu_times' taa and post)", command,
			temporal ? "the temporal anti-aliasing's pictures are" : "the bloom's levels are", *small ? 4 : 8, command);
	}
	else if (SDL_strcmp(command, "cloud_shade") == 0)
	{
		// All that decides the clouds' shade on the land, as it is now: to
		// find why it stays when the clouds are gone
		const world_t *world = &potop->world;
		const clouds_t *clouds = &world->clouds;
		const render_settings_t *asked = &potop->settings.render;
		const render_settings_t *drawn = &world->lit_render;
		const cloud_paint_t *paint = &world->cloud_paint;
		double painted[CLOUD_PAINT_CHANNELS] = { 0.0 };
		float mean = 0.0f;
		float most = 0.0f;

		clouds_shade_read(clouds, &mean, &most);
		for (size_t t = 0; t < (size_t)CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE; t++)
		{
			for (int channel = 0; channel < CLOUD_PAINT_CHANNELS; channel++)
			{
				painted[channel] += (double)paint->values[t * CLOUD_PAINT_CHANNELS + (size_t)channel];
			}
		}
		SDL_Log("cloud_shade: settings asked: volumetric %d type %d coverage %.3f density %.3f shadows %.3f thickness %.0f, flocks amount %.3f density %.3f",
			asked->volumetric_clouds, asked->cloud_type, (double)asked->cloud_coverage, (double)asked->cloud_density,
			(double)asked->cloud_shadow_strength, (double)asked->cloud_thickness_meters, (double)asked->flock_amount, (double)asked->flock_density);
		SDL_Log("cloud_shade: settings drawn: volumetric %d type %d coverage %.3f density %.3f shadows %.3f thickness %.0f, flocks amount %.3f density %.3f painted %d",
			drawn->volumetric_clouds, drawn->cloud_type, (double)drawn->cloud_coverage, (double)drawn->cloud_density,
			(double)drawn->cloud_shadow_strength, (double)drawn->cloud_thickness_meters, (double)drawn->flock_amount, (double)drawn->flock_density,
			clouds->flock_painted);
		SDL_Log("cloud_shade: the cloud map: made %d for coverage %.3f, %d clouds, %.1f s ago; painted, the means of its channels (of 255; 128: nothing painted): %.1f %.1f %.1f %.1f",
			clouds->weather.made, (double)clouds->weather.made_for[0], (int)clouds->weather.patch_count,
			(double)(SDL_GetTicks() - clouds->weather.made_ticks) * 1e-3, painted[0] / (CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE),
			painted[1] / (CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE), painted[2] / (CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE),
			painted[3] / (CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE));
		SDL_Log("cloud_shade: the shade's map: ready %d, made %u times, the last %.2f s ago, %u rows of the next; read back %u times, mean %.4f, most %.4f; the frames' work %d, the hunt's skip %u, drawn %u frames, failed %d",
			clouds->shadow_ready, clouds->shadows_made, (double)(SDL_GetTicksNS() - clouds->shadow_ticks) * 1e-9, clouds->shadow_rows_made,
			clouds->shadows_read, (double)mean, (double)most,
			(int)world->clouds_work, world->background_skip, clouds->frame, clouds->failed);
		SDL_Log("cloud_shade: the sun here: %.3f of it through the clouds, %.3f at most round the eye; near shadows: clouded %d, off %d, its cutoff %.2f; debug: the ground without the clouds' shade %d, near shadows off %d",
			(double)world->sun_through_clouds, (double)world->near_shadow_sun, world->near_shadow_clouded, world->near_shadow_off,
			(double)world->settings->render.near_shadow_cloud_cutoff, asked->debug_terrain_cloud_shadow_off, asked->debug_near_shadow_off);
	}
	else if (SDL_strcmp(command, "cloud_pieces") == 0)
	{
		// The still dome's work a pass: a sixteenth of it (16, as it was)
		// or a quarter of that (64), to time the two under the same sky
		if (has_first)
		{
			potop->world.clouds.whole_sixteenths = SDL_atoi(first) == 16;
			potop->world.clouds.pass_count = 0;
		}
		SDL_Log("cloud_pieces: the still dome is marched in %d pieces a refresh (cloud_pieces 16 | 64; gpu_times tells what a frame of theirs costs)",
			potop->world.clouds.whole_sixteenths ? 16 : 64);
	}
	else if (SDL_strcmp(command, "light_shadows") == 0)
	{
		// The local lights' shadows by rays (lights.glsl's LIGHT_SHADOWS):
		// on or off, to compare the look and gpu_times at night
		world_t *world = &potop->world;

		if (has_first)
		{
			world->light_shadows = SDL_strcmp(first, "on") == 0;
		}
		SDL_Log("light_shadows %s (light_shadows on | off): the fires', torches' and windows' light %s", world->light_shadows ? "on" : "off",
			!world->light_shadows ? "casts no shadows"
				: (!gpu_rays_available() ? "would cast shadows, but the card has no rays"
					: (world->ray_scene.on && world->ray_scene.made ? "casts shadows on the ground, the grass, the plants, the objects, rocks, buildings, the actors and the wrecks' pieces, a ray a light a pixel, within the rays' scene"
						: "would cast shadows, but the rays' scene is off (rays on)")));
	}
	else if (SDL_strcmp(command, "layout") == 0)
	{
		// A layout of layouts.ini put down in front of the camera, as the
		// map editor puts one (the ground levelled, the plants cleared,
		// its objects a group): its middle its footprint and a few meters
		// more away, the way the camera looks. Alone: their names
		const layouts_t *layouts = &potop->world.layouts;

		if (!has_first)
		{
			SDL_Log("layout <name>: one of layouts.ini's put down in front of the camera. There are %d:", layouts->count);
			for (int i = 0; i < layouts->count; i++)
			{
				SDL_Log("  %s (%.0f m across)", layouts->layouts[i].name, (double)layouts->layouts[i].footprint_meters * 2.0);
			}
		}
		else
		{
			// (a name may have a space: the rest of the line after its first word)
			char name[192];
			const char *rest = after_first;
			int layout;

			while (*rest == ' ' || *rest == '\t')
			{
				rest++;
			}
			SDL_snprintf(name, sizeof(name), "%s%s%s", first, *rest != '\0' ? " " : "", rest);
			layout = layouts_find(layouts, name);
			if (layout < 0)
			{
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "layout: layouts.ini has no \"%s\" (layout alone: their names)", name);
			}
			else
			{
				float yaw;
				float pitch;
				float away = layouts->layouts[layout].footprint_meters + 6.0f;
				float x;
				float z;
				int before = potop->world.objects.instance_count;

				// (0 looks towards -Z, turning counterclockwise from above: camera.h)
				camera_get_heading(&potop->camera, &yaw, &pitch);
				x = potop->camera.eye_position.x - SDL_sinf(yaw * SDL_PI_F / 180.0f) * away;
				z = potop->camera.eye_position.z - SDL_cosf(yaw * SDL_PI_F / 180.0f) * away;
				if (potop_edit_place_layout(potop, layout, x, z))
				{
					SDL_Log("layout: \"%s\" put down at %.1f, %.1f, %.0f m ahead: %d objects", name, (double)x, (double)z, (double)away,
						potop->world.objects.instance_count - before);
				}
				else
				{
					SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "layout: \"%s\" could not be put down at %.1f, %.1f", name, (double)x, (double)z);
				}
			}
		}
	}
	else if (SDL_strcmp(command, "cloud_aside") == 0)
	{
		// The clouds' dome marched as work aside (clouds.h), or by the
		// frames as it was: to compare the two in gpu_times and by the
		// stutters. And what the work aside did since last asked
		clouds_t *clouds = &potop->world.clouds;
		uint64_t now = SDL_GetTicksNS();
		double seconds = clouds->jobs_since_ticks != 0 ? (double)(now - clouds->jobs_since_ticks) * 1e-9 : 0.0;

		if (has_first)
		{
			clouds->aside = SDL_strcmp(first, "on") == 0;
		}
		SDL_Log("cloud_aside %s (cloud_aside on | off): the clouds' dome is marched %s", clouds->aside ? "on" : "off",
			!clouds->aside ? "by the frames, as it was"
				: (gpu_aside_separate() ? "apart from the frames, on the card's compute queue" : "apart from the frames, on their own queue (the "
					"card has no other that computes: nothing to gain)"));
		if (clouds->aside && clouds->aside_pipeline == NULL)
		{
			SDL_Log("  ...but its shaders are not there (make shaders): by the frames still");
		}
		if (seconds > 0.0 && (clouds->jobs_done > 0 || clouds->jobs_dropped > 0))
		{
			SDL_Log("  in the last %.1f s: %u pieces of work put into the dome (%.1f a second; %.2f ms each from sent to found done, by the clock: "
				"the frames it waited behind and the frame that looked, not what it cost the card), %u let go, %u waited for",
				seconds, clouds->jobs_done, (double)clouds->jobs_done / seconds,
				clouds->jobs_done > 0 ? clouds->jobs_seconds * 1000.0 / (double)clouds->jobs_done : 0.0, clouds->jobs_dropped, clouds->jobs_waited);
			// (the work done, to set beside what the refresh asks for:
			// below it, the dome falls behind)
			SDL_Log("  they marched %u passes of the still dome, a 64th of it each (%.1f a second; the refresh of %.2f s asks for %.1f), and "
				"the coarse dome whole %u times (the eye moving)", clouds->jobs_passes, (double)clouds->jobs_passes / seconds,
				(double)potop->settings.render.cloud_refresh_seconds,
				64.0 / (double)SDL_max(potop->settings.render.cloud_refresh_seconds, 0.01f), clouds->jobs_coarse);
		}
		clouds->jobs_passes = 0;
		clouds->jobs_coarse = 0;
		clouds->jobs_done = 0;
		clouds->jobs_dropped = 0;
		clouds->jobs_waited = 0;
		clouds->jobs_seconds = 0.0;
		clouds->jobs_since_ticks = now;
	}
	else if (SDL_strcmp(command, "stutters") == 0)
	{
		// The shortest frame told as a stutter (stutters 15; stutters 0:
		// any the frame's usual length makes one)
		// ("stutters on", "stutters off": whether they are told at all;
		// not until asked)
		if (has_first && (SDL_strcmp(first, "on") == 0 || SDL_strcmp(first, "off") == 0))
		{
			frame_profile_tell_stutters(SDL_strcmp(first, "on") == 0 ? 1 : 0);
		}
		else if (has_first)
		{
			frame_profile_set_stutter_floor(SDL_atof(first));
		}
		{
			double floor_milliseconds = frame_profile_set_stutter_floor(0.0);

			frame_profile_set_stutter_floor(floor_milliseconds);
			SDL_Log("Stutters: %s, from %.1f ms (stutters on, stutters off; stutters N sets the least; 0: by the usual frame alone)",
				frame_profile_tell_stutters(-1) ? "told" : "not told", floor_milliseconds);
		}
	}
	else if (SDL_strcmp(command, "profile") == 0)
	{
		// Where the frames' time went on the CPU since the last time
		// (profile.h): a big "acquire" is the CPU waiting for a busy GPU
		// (or vsync); shadows, objects cull and terrain upload are inside
		// render
		char sections[1024];
		int frames;

		// (profile frame: the next frame, step by step)
		if (has_first && SDL_strcmp(first, "frame") == 0)
		{
			int later = has_second ? SDL_atoi(second) : 0;

			trace_next_frame(later);
			SDL_Log("Profile: a frame step by step in %d frames, in the log", later + 1);
			return;
		}
		frames = frame_profile_take_averages(sections, sizeof(sections));
		if (frames > 0)
		{
			SDL_Log("Profile, ms a frame over %d frames: %s", frames, sections);
		}
		else
		{
			SDL_Log("Profile: no frames yet (profile again in a while)");
		}
	}
	else if (SDL_strcmp(command, "noclip") == 0)
	{
		potop->camera.noclip = !potop->camera.noclip;
		SDL_Log(potop->camera.noclip ? "Noclip: flying through everything (on foot: W A S D where you look, Space up, Ctrl down, Shift fast)"
			: "Noclip: off, walking again");
	}
	else if (SDL_strcmp(command, "freeze") == 0)
	{
		potop->world.day_frozen = !potop->world.day_frozen;
		SDL_Log(potop->world.day_frozen ? "The day stands still at %02d:%02d (freeze again lets it go)" : "The day goes on from %02d:%02d",
			(int)potop->world.day_hour, (int)(SDL_fmod(potop->world.day_hour, 1.0) * 60.0));
	}
	else if (SDL_strcmp(command, "paint") == 0)
	{
		static const char *const channels[CLOUD_PAINT_CHANNELS] = { "coverage", "heaviness", "kind", "flocks" };
		int channel = -1;
		float value;

		for (int c = 0; c < CLOUD_PAINT_CHANNELS && has_first; c++)
		{
			channel = SDL_strcmp(first, channels[c]) == 0 ? c : channel;
		}
		if (channel < 0 || !has_second || !read_number(second, &value))
		{
			SDL_Log("paint <coverage|heaviness|kind|flocks> <0..1> [km]");
			return;
		}
		if (has_third)
		{
			// A brush around the eye, on the clouds' map (the wind taken off)
			float kilometers;
			float parameters[4];
			float motion[3];
			float eye_x = potop->camera.first_person ? potop->camera.walker_x : potop->camera.target_x;
			float eye_z = potop->camera.first_person ? potop->camera.walker_z : potop->camera.target_z;

			if (!read_number(third, &kilometers) || kilometers <= 0.0f)
			{
				SDL_Log("paint <coverage|heaviness|kind|flocks> <-1..1> <km>");
				return;
			}
			terrain_renderer_cloud_uniforms(&potop->settings.render, (float)potop->world.sky_seconds, parameters, motion);
			cloud_paint_brush(&potop->world.cloud_paint, (cloud_paint_channel_t)channel, (eye_x - motion[0]) / CLOUD_WEATHER_METERS,
				(eye_z - motion[1]) / CLOUD_WEATHER_METERS, kilometers * 1000.0f / CLOUD_WEATHER_METERS, clamp_float(value, -1.0f, 1.0f), false);
			SDL_Log("Painted %s %+.2f, %.1f km around you", channels[channel], (double)value, (double)kilometers);
			return;
		}
		{
			uint8_t byte = (uint8_t)SDL_lroundf(clamp_float(value, 0.0f, 1.0f) * 255.0f);

			for (size_t t = 0; t < (size_t)CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE; t++)
			{
				potop->world.cloud_paint.values[t * 4 + (size_t)channel] = byte;
			}
			potop->world.cloud_paint.revision++;
			if (channel != CLOUD_PAINT_FLOCKS)
			{
				potop->world.cloud_paint.placing_revision++;
			}
			potop->world.cloud_paint.changed_ticks = SDL_GetTicks();
			SDL_Log("The whole sky's %s at %.2f", channels[channel], (double)byte / 255.0);
		}
	}
	else if (SDL_strcmp(command, "load") == 0 || SDL_strcmp(command, "save") == 0 || SDL_strcmp(command, "bake") == 0)
	{
		// The rest of the line is the name (it may have spaces); done with
		// the interface's requests, this frame
		char name[MAP_FILE_NAME_LENGTH];
		size_t length;

		while (*after_command == ' ' || *after_command == '\t')
		{
			after_command++;
		}
		SDL_strlcpy(name, after_command, sizeof(name));
		length = SDL_strlen(name);
		while (length > 0 && (name[length - 1] == ' ' || name[length - 1] == '\t'))
		{
			name[--length] = '\0';
		}
		if (length == 0)
		{
			SDL_Log("%s <name>: which map? (maps lists them)", command);
		}
		else if (command[0] == 'l')
		{
			actions->load_map = true;
			SDL_strlcpy(actions->map_name, name, sizeof(actions->map_name));
		}
		else
		{
			char clean[MAP_FILE_NAME_LENGTH];

			// (save: as the kind the map is; bake: baked)
			map_file_clean_name(name, clean, sizeof(clean));
			actions->save_map = true;
			actions->map_baked = command[0] == 'b' || potop->world.terrain.baked;
			SDL_strlcpy(actions->map_name, clean, sizeof(actions->map_name));
		}
	}
	else if (SDL_strcmp(command, "maps") == 0)
	{
		map_file_entry_t *entries = SDL_malloc(sizeof(map_file_entry_t) * MAP_FILE_LIST_MAX);
		int count = entries != NULL ? map_file_list(entries, MAP_FILE_LIST_MAX) : 0;

		for (int i = 0; i < count; i++)
		{
			SDL_Log("  %s  (%s, %.1f MB)", entries[i].name, entries[i].baked ? "baked" : "active", (double)entries[i].size_bytes / (1024.0 * 1024.0));
		}
		if (count == 0)
		{
			SDL_Log("No saved maps yet");
		}
		SDL_free(entries);
	}
	else if (SDL_strcmp(command, "screenshot") == 0)
	{
		actions->screenshot = true;
	}
	else if (SDL_strcmp(command, "clear") == 0)
	{
		console_clear(console);
	}
	else if (SDL_strcmp(command, "quit") == 0)
	{
		actions->quit = true;
	}
	else if (!console_run_added(console, command, after_command))
	{
		SDL_Log("Unknown command '%s' (help lists them)", command);
	}
}

bool console_add_command(console_t *console, const char *name, const char *usage, const char *help, console_command_function_t function, void *user)
{
	console_added_command_t *entry;

	if (console->added_count >= CONSOLE_ADDED_MAX)
	{
		return false;
	}
	entry = &console->added[console->added_count++];
	SDL_strlcpy(entry->name, name, sizeof(entry->name));
	SDL_strlcpy(entry->usage, usage != NULL ? usage : "", sizeof(entry->usage));
	SDL_strlcpy(entry->help, help != NULL ? help : "", sizeof(entry->help));
	entry->function = function;
	entry->user = user;
	return true;
}

bool console_run_added(console_t *console, const char *command, const char *arguments)
{
	for (int i = 0; i < console->added_count; i++)
	{
		if (SDL_strcmp(console->added[i].name, command) == 0)
		{
			while (*arguments == ' ' || *arguments == '\t')
			{
				arguments++;
			}
			console->added[i].function(console->added[i].user, arguments);
			return true;
		}
	}
	return false;
}
