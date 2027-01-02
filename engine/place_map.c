// What the new populator's pieces share. See place_map.h.

#include "place_map.h"

#include "roads.h"

static const char *const kind_names[KINDS] = { "cliff_1", "cliff_2", "cliff_3", "cliff_4", "cliff_5", "cliff_6",
	"outcrop_1", "outcrop_2", "outcrop_3", "outcrop_4" };

static const char *const boulder_names[BOULDER_KINDS] = { "fallen_1", "fallen_2", "fallen_3", "fallen_4", "fallen_5", "fallen_6", "fallen_7", "fallen_8" };

const rock_kind_t rock_kinds[ROCK_KINDS] = {
	{ "river_1", ROCK_RIVER }, { "river_2", ROCK_RIVER }, { "river_3", ROCK_RIVER }, { "river_4", ROCK_RIVER }, { "river_5", ROCK_RIVER },
	{ "boulder_small_1", ROCK_WOODS }, { "boulder_small_2", ROCK_WOODS }, { "river_rock_1", ROCK_WOODS }, { "river_rock_2", ROCK_WOODS },
	{ "boulder_holes_1", ROCK_WOODS },
	{ "boulder_1", ROCK_LOOSE }, { "boulder_2", ROCK_LOOSE }, { "boulder_3", ROCK_LOOSE }, { "boulder_4", ROCK_LOOSE },
	{ "outcrop_1", ROCK_OUTCROP }, { "outcrop_2", ROCK_OUTCROP }, { "outcrop_3", ROCK_OUTCROP },
	{ "hoodoo1", ROCK_HOODOO }, { "hoodoo2", ROCK_HOODOO }, { "hoodoo3", ROCK_HOODOO },
	{ "crag_1", ROCK_CRAG }, { "crag_3", ROCK_CRAG }, { "crag_4", ROCK_CRAG }, { "crag_7", ROCK_CRAG }, { "crag_2", ROCK_CRAG },
	{ "crag_5", ROCK_CRAG }, { "crag_6", ROCK_CRAG }, { "crag_8", ROCK_CRAG },
	{ "standing_1", ROCK_STANDING }, { "standing_2", ROCK_STANDING }, { "standing_3", ROCK_STANDING },
	{ "tor_1", ROCK_TOR },
	{ "arch_delicate", ROCK_ARCH }, { "arch_rainbow", ROCK_ARCH }, { "arch_gray", ROCK_ARCH },
	{ "arch_landscape", ROCK_ARCH }
};

bool place_make_field(place_t *place)
{
	const terrain_t *terrain = place->terrain;
	int cells = SDL_max((int)(FIELD_CELL_METERS / terrain->cell_size_meters + 0.5f), 1);
	int size = terrain->size / cells;
	float *means = SDL_malloc((size_t)size * (size_t)size * sizeof(float));

	place->field_size = size;
	place->field = SDL_malloc((size_t)size * (size_t)size * sizeof(float));
	place->taken = SDL_calloc((size_t)size * (size_t)size, 1);
	if (means == NULL || place->field == NULL || place->taken == NULL)
	{
		SDL_free(means);
		return false;
	}
#pragma omp parallel for schedule(static)
	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			int64_t sum = 0;

			for (int y = 0; y < cells; y++)
			{
				for (int x = 0; x < cells; x++)
				{
					sum += terrain->heights[terrain_index(terrain, i * cells + x, j * cells + y)];
				}
			}
			means[j * size + i] = (float)((double)sum / (double)(cells * cells)) * TERRAIN_METERS_PER_HEIGHT_UNIT;
		}
	}
#pragma omp parallel for schedule(static)
	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			float sum = 0.0f;

			for (int k = 0; k < 9; k++)
			{
				sum += means[clamp_int(j + k / 3 - 1, 0, size - 1) * size + clamp_int(i + k % 3 - 1, 0, size - 1)];
			}
			place->field[j * size + i] = sum / 9.0f;
		}
	}
	SDL_free(means);
	return true;
}

float place_field_at(const place_t *place, float x, float z)
{
	float across = SDL_clamp(x / FIELD_CELL_METERS - 0.5f, 0.0f, (float)(place->field_size - 1) - 0.001f);
	float down = SDL_clamp(z / FIELD_CELL_METERS - 0.5f, 0.0f, (float)(place->field_size - 1) - 0.001f);
	int i = (int)across;
	int j = (int)down;
	const float *row = &place->field[j * place->field_size + i];
	float share_x = across - (float)i;

	return mix_float(mix_float(row[0], row[1], share_x), mix_float(row[place->field_size], row[place->field_size + 1], share_x), down - (float)j);
}

// The way up there (a unit), false where it is level
bool place_way_up(const place_t *place, float x, float z, float *up_x, float *up_z)
{
	const float span = 8.0f;
	float slope_x = place_field_at(place, x + span, z) - place_field_at(place, x - span, z);
	float slope_z = place_field_at(place, x, z + span) - place_field_at(place, x, z - span);
	float length = SDL_sqrtf(slope_x * slope_x + slope_z * slope_z);

	if (length < 0.4f)
	{
		return false;
	}
	*up_x = slope_x / length;
	*up_z = slope_z / length;
	return true;
}

// How much of a mountain's foot a spot is: how much more it climbs above
// than below (below 0: it is none)
float place_foot_score(const place_t *place, float x, float z, float up_x, float up_z, float climb_least, float *climb_out)
{
	float here = place_field_at(place, x, z);
	float above = (place_field_at(place, x + up_x * LOOK_METERS, z + up_z * LOOK_METERS) - here) / LOOK_METERS;
	float below = (here - place_field_at(place, x - up_x * LOOK_METERS, z - up_z * LOOK_METERS)) / LOOK_METERS;

	*climb_out = above;
	if (above < climb_least || below > CLIMB_BELOW_MOST
		|| place_field_at(place, x + up_x * MOUNTAIN_METERS, z + up_z * MOUNTAIN_METERS) - here < MOUNTAIN_RISE_METERS
		|| here - place_field_at(place, x - up_x * PLAIN_METERS, z - up_z * PLAIN_METERS) > PLAIN_MOST * PLAIN_METERS
		|| here - place_field_at(place, x - up_x * 2.0f * PLAIN_METERS, z - up_z * 2.0f * PLAIN_METERS) > 2.4f * PLAIN_MOST * PLAIN_METERS)
	{
		return -1.0f;
	}
	return above - SDL_max(below, 0.0f);
}

void place_mark_taken(place_t *place, float x, float z, float radius, uint8_t what)
{
	int low_x = SDL_max((int)((x - radius) / FIELD_CELL_METERS), 0);
	int low_z = SDL_max((int)((z - radius) / FIELD_CELL_METERS), 0);
	int high_x = SDL_min((int)((x + radius) / FIELD_CELL_METERS), place->field_size - 1);
	int high_z = SDL_min((int)((z + radius) / FIELD_CELL_METERS), place->field_size - 1);

	for (int j = low_z; j <= high_z; j++)
	{
		for (int i = low_x; i <= high_x; i++)
		{
			float offset_x = ((float)i + 0.5f) * FIELD_CELL_METERS - x;
			float offset_z = ((float)j + 0.5f) * FIELD_CELL_METERS - z;

			// (the cell it stands in, and those whose middle it reaches)
			if (offset_x * offset_x + offset_z * offset_z <= radius * radius || (i == (int)(x / FIELD_CELL_METERS) && j == (int)(z / FIELD_CELL_METERS)))
			{
				place->taken[j * place->field_size + i] |= what;
			}
		}
	}
}

// Whether anything of 'what' is in the circle
bool place_any_taken(const place_t *place, float x, float z, float radius, uint8_t what)
{
	int low_x = SDL_max((int)((x - radius) / FIELD_CELL_METERS), 0);
	int low_z = SDL_max((int)((z - radius) / FIELD_CELL_METERS), 0);
	int high_x = SDL_min((int)((x + radius) / FIELD_CELL_METERS), place->field_size - 1);
	int high_z = SDL_min((int)((z + radius) / FIELD_CELL_METERS), place->field_size - 1);

	for (int j = low_z; j <= high_z; j++)
	{
		for (int i = low_x; i <= high_x; i++)
		{
			float offset_x = ((float)i + 0.5f) * FIELD_CELL_METERS - x;
			float offset_z = ((float)j + 0.5f) * FIELD_CELL_METERS - z;

			if ((place->taken[j * place->field_size + i] & what) != 0 && offset_x * offset_x + offset_z * offset_z <= radius * radius)
			{
				return true;
			}
		}
	}
	return false;
}

// What grows or lies there by objects.ini's rules: it makes room
// (and so do what place_boulders and place_rocks brought)
bool place_is_nature(const place_t *place, const object_instance_t *instance)
{
	if (instance->group != 0)
	{
		return false;
	}
	for (int k = 0; k < BOULDER_KINDS; k++)
	{
		if (place->boulder_types[k] == instance->type)
		{
			return true;
		}
	}
	for (int k = 0; k < ROCK_KINDS; k++)
	{
		if (place->rock_types[k] == instance->type)
		{
			return true;
		}
	}
	{
		int category = place->objects->types.types[instance->type].category;

		if (category >= 0 && (category == place->tree_category || category == place->wood_category || category == place->bush_category))
		{
			return true;
		}
	}
	return place->objects->types.types[instance->type].spawn_per_hectare > 0.0f;
}

int place_kind_of_type(const place_t *place, int type)
{
	for (int k = 0; k < KINDS; k++)
	{
		if (place->shapes[k].type == type)
		{
			return k;
		}
	}
	return -1;
}

// What was built, laid out or put there by hand (but the cliffs)
void place_mark_built(place_t *place)
{
	const objects_t *objects = place->objects;
	const terrain_t *terrain = place->terrain;

	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		int model = objects->types.types[instance->type].model;

		if ((instance->state & OBJECT_STATE_DEAD) == 0 && model >= 0 && !place_is_nature(place, instance)
			&& place_kind_of_type(place, instance->type) < 0)
		{
			const object_model_t *shape = &objects->models[model];
			float long_x = (shape->bounds_maximum.x - shape->bounds_minimum.x) * instance->scale;
			float long_z = (shape->bounds_maximum.z - shape->bounds_minimum.z) * instance->scale;
			float middle_x = 0.5f * (shape->bounds_maximum.x + shape->bounds_minimum.x) * instance->scale;
			float middle_z = 0.5f * (shape->bounds_maximum.z + shape->bounds_minimum.z) * instance->scale;

			if (SDL_fabsf(middle_x) < 0.25f * long_x && SDL_fabsf(middle_z) < 0.25f * long_z)
			{
				place_mark_taken(place, instance->x, instance->z, shape->horizontal_radius * instance->scale + 1.0f, 1);
				continue;
			}
			// (one that reaches out from its origin to one side, a bridge:
			// its own rectangle, not a circle as wide as it is long)
			for (float across = -0.5f * long_x; across < 0.5f * long_x + FIELD_CELL_METERS; across += FIELD_CELL_METERS)
			{
				for (float out = -0.5f * long_z; out < 0.5f * long_z + FIELD_CELL_METERS; out += FIELD_CELL_METERS)
				{
					float at_x = middle_x + SDL_min(across, 0.5f * long_x);
					float at_z = middle_z + SDL_min(out, 0.5f * long_z);
					float yaw_cosine = SDL_cosf(instance->yaw_radians);
					float yaw_sine = SDL_sinf(instance->yaw_radians);

					place_mark_taken(place, instance->x + at_x * yaw_cosine + at_z * yaw_sine, instance->z - at_x * yaw_sine + at_z * yaw_cosine, 2.0f, 1);
				}
			}
		}
	}
	for (int j = 0; j < place->field_size && terrain->roads != NULL; j++)
	{
		for (int i = 0; i < place->field_size; i++)
		{
			road_spot_t road;

			if (roads_at(terrain, ((float)i + 0.5f) * FIELD_CELL_METERS, ((float)j + 0.5f) * FIELD_CELL_METERS, &road))
			{
				place->taken[j * place->field_size + i] |= 1;
			}
		}
	}
}

bool place_any_water(const place_t *place, float x, float z, float radius)
{
	const water_t *water = place->water;
	int low_x;
	int low_z;
	int high_x;
	int high_z;

	if (water == NULL || water->depth == NULL)
	{
		return false;
	}
	low_x = clamp_int((int)((x - radius) / water->cell_size_meters), 0, water->size - 1);
	low_z = clamp_int((int)((z - radius) / water->cell_size_meters), 0, water->size - 1);
	high_x = clamp_int((int)((x + radius) / water->cell_size_meters), 0, water->size - 1);
	high_z = clamp_int((int)((z + radius) / water->cell_size_meters), 0, water->size - 1);
	for (int j = low_z; j <= high_z; j++)
	{
		for (int i = low_x; i <= high_x; i++)
		{
			// (a film of it after a rain is no water)
			if (water->depth[j * water->size + i] > TERRAIN_HEIGHT_UNITS_PER_METER / 20)
			{
				return true;
			}
		}
	}
	return false;
}

void place_start(place_t *place, objects_t *objects, terrain_t *terrain, const water_t *water, uint64_t salt)
{
	SDL_zerop(place);
	place->objects = objects;
	place->terrain = terrain;
	place->water = water;
	place->map_meters = (float)terrain->size * terrain->cell_size_meters;
	noise_initialize(&place->noise, (uint64_t)terrain->seed * 0x9E3779B97F4A7C15ull + salt);
	random_seed(&place->random, (uint64_t)terrain->seed + salt);
	for (int k = 0; k < KINDS; k++)
	{
		place->shapes[k].type = object_types_find(&objects->types, kind_names[k]);
	}
	for (int k = 0; k < BOULDER_KINDS; k++)
	{
		place->boulder_types[k] = object_types_find(&objects->types, boulder_names[k]);
	}
	for (int k = 0; k < ROCK_KINDS; k++)
	{
		place->rock_types[k] = object_types_find(&objects->types, rock_kinds[k].name);
	}
	place->tree_category = object_types_find_category(&objects->types, "trees");
	place->wood_category = object_types_find_category(&objects->types, "dead wood");
	place->bush_category = object_types_find_category(&objects->types, "bushes");
}

// How far every coarse cell is from a mountain's foot (meters): the feet
// 0, then across the cells there and back
float *place_distance_from_feet(const place_t *place)
{
	int size = place->field_size;
	float *away = SDL_malloc((size_t)size * (size_t)size * sizeof(float));

	if (away == NULL)
	{
		return NULL;
	}
#pragma omp parallel for schedule(static)
	for (int cell = 0; cell < size * size; cell++)
	{
		float x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;
		float up_x;
		float up_z;
		float climb;

		away[cell] = (place->taken[cell] & 2) != 0
			|| (place_way_up(place, x, z, &up_x, &up_z) && place_foot_score(place, x, z, up_x, up_z, CLIMB_LEAST_ON, &climb) > 0.0f) ? 0.0f : 1e9f;
	}
	for (int pass = 0; pass < 2; pass++)
	{
		int step = pass == 0 ? 1 : -1;

		for (int n = 0; n < size * size; n++)
		{
			int cell = pass == 0 ? n : size * size - 1 - n;
			int i = cell % size;
			int j = cell / size;
			bool beside = pass == 0 ? i > 0 : i < size - 1;
			bool other = pass == 0 ? i < size - 1 : i > 0;
			bool before = pass == 0 ? j > 0 : j < size - 1;
			float least = away[cell];

			least = beside ? SDL_min(least, away[cell - step] + FIELD_CELL_METERS) : least;
			least = before ? SDL_min(least, away[cell - step * size] + FIELD_CELL_METERS) : least;
			least = before && beside ? SDL_min(least, away[cell - step * size - step] + FIELD_CELL_METERS * 1.414f) : least;
			least = before && other ? SDL_min(least, away[cell - step * size + step] + FIELD_CELL_METERS * 1.414f) : least;
			away[cell] = least;
		}
	}
	return away;
}

// The mean of the coarse heights so far round a spot, and the lowest there
float place_ring_about(const place_t *place, float x, float z, float radius, float *lowest)
{
	float sum = 0.0f;

	*lowest = 1e9f;
	for (int k = 0; k < 8; k++)
	{
		float angle = (float)k * SDL_PI_F / 4.0f;
		float height = place_field_at(place, x + radius * SDL_cosf(angle), z + radius * SDL_sinf(angle));

		sum += height;
		*lowest = SDL_min(*lowest, height);
	}
	return sum / 8.0f;
}

float place_random_spot(random_t *random, int cell)
{
	return ((float)cell + random_range(random, 0.0f, 1.0f)) * FIELD_CELL_METERS;
}

float place_foot_radius(const objects_t *objects, int type)
{
	const object_model_t *model = objects->types.types[type].model >= 0 ? &objects->models[objects->types.types[type].model] : NULL;
	float widest = 0.0f;
	float tall;

	if (model == NULL || model->collision_positions == NULL || model->collision_indices == NULL)
	{
		return 0.0f;
	}
	tall = model->bounds_maximum.y;
	if (model->horizontal_radius > 1.5f * tall)
	{
		return 0.0f;
	}
	for (int i = 0; i < model->collision_index_count; i++)
	{
		const float *at = &model->collision_positions[(size_t)model->collision_indices[i] * 3u];

		if (at[1] < 0.012f * tall)
		{
			widest = SDL_max(widest, at[0] * at[0] + at[2] * at[2]);
		}
	}
	// (no low bough taken for its foot)
	return SDL_min(SDL_sqrtf(widest), 0.1f * tall);
}

float place_sink(const terrain_t *terrain, float x, float z, float foot_radius)
{
	float ground = terrain_sample_height_meters(terrain, x, z);
	float lowest = ground;

	if (foot_radius <= 0.0f)
	{
		return 0.0f;
	}
	for (int k = 0; k < 12; k++)
	{
		float angle = (float)k * SDL_PI_F / 6.0f;

		lowest = SDL_min(lowest, terrain_sample_height_meters(terrain, x + SDL_cosf(angle) * foot_radius, z + SDL_sinf(angle) * foot_radius));
	}
	// (and a little more: the drawn ground is not as smooth as that)
	return lowest < ground - 0.01f ? lowest - ground - 0.04f : 0.0f;
}
