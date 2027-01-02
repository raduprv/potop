// The woods. See place_trees.h.

#include "place_trees.h"

#include <SDL3/SDL.h>

#include "place_map.h"

// --- What may be changed to have it otherwise -----------------------------------

// So much of the map is woods (0..1), but no more than so much of where they
// could be
#define WOODS_SHARE 0.42f
#define WOODS_SHARE_MOST 0.62f
// How wide the woods and the open land between them go, and the wandering
// of their edges
#define WOODS_WIDE_METERS 420.0f
#define WOODS_EDGE_METERS 110.0f
// Their clearings: how wide, how many (the noise over this is one; lower:
// more)
#define CLEARING_METERS 48.0f
#define CLEARINGS 0.5f
// A stand: about so wide, one or two kinds a little more of it than the
// others. Mixed well: there is one model of a kind, and many of the same
// side by side show it
#define STAND_METERS 120.0f
#define STAND_FIRST 0.22f
#define STAND_SECOND 0.14f
// So many trees are of the kinds of another height's woods
#define STRAYS 0.25f
// No two of a kind so near each other, if another is to be had in so many
// picks
#define ALIKE_METERS 16.0f
#define ALIKE_PICKS 5
// Their sizes differ so much more than objects.ini's scale says
#define SIZE_MORE 0.18f
// Trees grow in no steeper ground (meters a meter), nor where it falls so
// much within HEIGHTS_METERS: those are mountains (spruces go up higher)
#define TREE_SLOPE_MOST 0.6f
#define HEIGHTS_METERS 120.0f
#define TREE_FALL_MOST 42.0f
#define SPRUCE_FALL_MOST 60.0f
// Kinds by how high the land is (0 the lowest of the map's open land, 1 the
// highest, more near a mountain's foot): this share of the woods, the
// lowest, are oaks, lindens, chestnuts.., the next beeches, the rest
// spruces, whatever the map is like
#define LOW_SHARE 0.48f
#define BEECH_SHARE 0.24f
#define FOOT_COUNTS 0.35f
#define FOOT_METERS 200.0f
// By the water
#define BY_WATER_METERS 13.0f
#define BY_WATER_CHANCE 0.22f
// A tree's room: its crown a share of its model's reach; two crowns may come
// so near each other (1: they touch)
#define CROWN_SHARE 0.55f
#define CROWN_ROOM 0.9f
#define TRUNK_METERS 0.45f
// How many tries a coarse cell gets (4 x 4 m)
#define WOODS_TRIES 3
// In the open, which is not to lie bare (villages and fields come before the
// trees and take their room from all this): a cell's chance of a tree alone,
// of a grove of so many, so wide
#define ALONE_CHANCE 0.005f
#define GROUP_CHANCE 0.002f
#define GROUP_LEAST 3
#define GROUP_MOST 9
#define GROUP_METERS 14.0f
#define ALONE_ROOM_METERS 9.0f
// On the cracked clay: a tree here and there, no more
#define CLAY_CHANCE 0.002f
#define CLAY_ROOM_METERS 20.0f
// Palms on the sand, in patches
#define PALM_CHANCE 0.03f
// Up the mountains, where there is earth on them (grassy shelves, saddles): a
// few dwarf pines and junipers in patches, a spruce here and there, small.
// None over so much of the map's highest point (snow), none with its foot
// half over bare rock
#define BRUSH_CHANCE 0.05f
#define BRUSH_SPRUCES 0.25f
#define BRUSH_NOISE_METERS 32.0f
#define BRUSH_HEIGHT_MOST 0.8f
#define BRUSH_SLOPE_MOST 0.95f
#define BRUSH_EARTH_METERS 1.5f
// Dead wood: a cell's chance in the woods
#define WOOD_CHANCE 0.03f

// --------------------------------------------------------------------------------

typedef enum
{
	TREES_WATER,
	TREES_LOW,
	TREES_BEECH,
	TREES_SPRUCE,
	TREES_EDGE,
	TREES_PALMS,
	TREES_BRUSH,
	TREES_SORTS
} tree_sort_t;

// What grows where, and how likely it is to be a stand's own kind there
#define TREE_KINDS 42
static const struct
{
	const char *name;
	tree_sort_t sort;
	float weight;
} tree_kinds[TREE_KINDS] = {
	{ "weeping_willow", TREES_WATER, 4.0f }, { "poplar", TREES_WATER, 3.0f }, { "bald_cypress", TREES_WATER, 2.5f },
	{ "oak", TREES_LOW, 3.0f }, { "hornbeam", TREES_LOW, 2.5f }, { "linden", TREES_LOW, 3.0f }, { "maple", TREES_LOW, 2.5f },
	{ "chestnut", TREES_LOW, 3.0f }, { "poplar", TREES_LOW, 2.0f },
	{ "chestnut", TREES_BEECH, 1.0f }, { "linden", TREES_BEECH, 1.0f },
	{ "beech", TREES_BEECH, 5.0f }, { "hornbeam", TREES_BEECH, 1.0f }, { "maple", TREES_BEECH, 1.0f }, { "norway_spruce", TREES_BEECH, 1.0f },
	{ "spruce_1", TREES_BEECH, 0.5f }, { "birch_silver", TREES_BEECH, 1.0f }, { "thuja_1", TREES_BEECH, 0.5f }, { "thuja_2", TREES_BEECH, 0.5f },
	{ "spruce_1", TREES_SPRUCE, 3.0f }, { "spruce_2", TREES_SPRUCE, 3.0f }, { "norway_spruce", TREES_SPRUCE, 3.0f },
	{ "norway_spruce2", TREES_SPRUCE, 3.0f }, { "mountain_pine", TREES_SPRUCE, 0.3f },
	{ "thuja_1", TREES_SPRUCE, 1.5f }, { "thuja_2", TREES_SPRUCE, 1.5f }, { "scots_pine", TREES_SPRUCE, 3.0f },
	{ "birch_silver", TREES_EDGE, 4.0f }, { "poplar", TREES_EDGE, 2.0f }, { "linden", TREES_EDGE, 1.0f }, { "maple", TREES_EDGE, 1.0f },
	 { "cherry_leaves_flower", TREES_EDGE, 1.0f }, { "cherry_tree_flower", TREES_EDGE, 1.0f },
	{ "scots_pine", TREES_EDGE, 1.0f },
	{ "date_palm", TREES_PALMS, 1.0f }, { "date_palm_dry", TREES_PALMS, 1.0f }, { "date_palm_dry2", TREES_PALMS, 1.0f },
	{ "date_palm_clump", TREES_PALMS, 1.0f }, { "date_palm_young", TREES_PALMS, 1.0f },
	{ "mountain_pine", TREES_BRUSH, 3.0f }, { "mountain_pine_brushes", TREES_BRUSH, 3.0f }, { "creeping_juniper", TREES_BRUSH, 2.0f }
};

// What takes room: a tree (by its crown), a rock or a log (by its foot)
typedef struct
{
	float x;
	float z;
	float crown;                   // 0: it has none
	float foot;
	int type;
	float scale;                   // 0: on the map already
	int next;                      // the next one of its coarse cell, -1: none
} growth_t;

typedef struct
{
	place_t place;
	int types[TREE_KINDS];         // -1: not there
	growth_t *growths;
	int count;
	int capacity;
	int *first;                    // per coarse cell, -1: none
	float widest_crown;
	float widest_foot;
	float *woods;                  // per coarse cell: how far into a wood (over 0; its edge 0; below: open land)
	float *level;                  // per coarse cell: how high the land is, 0..1 and more
	float beech_from;              // the levels where the kinds change
	float spruce_from;
	float *fall;                   // per coarse cell: how far the ground falls round about (meters)
	bool no_memory;
} woods_t;

// --- Room -----------------------------------------------------------------------

static int cell_of(const place_t *place, float x, float z)
{
	return SDL_clamp((int)(z / FIELD_CELL_METERS), 0, place->field_size - 1) * place->field_size
		+ SDL_clamp((int)(x / FIELD_CELL_METERS), 0, place->field_size - 1);
}

static bool keep_growth(woods_t *woods, growth_t growth)
{
	int cell = cell_of(&woods->place, growth.x, growth.z);

	if (woods->count >= woods->capacity)
	{
		int capacity = SDL_max(woods->capacity * 2, 16384);
		growth_t *grown = SDL_realloc(woods->growths, sizeof(growth_t) * (size_t)capacity);

		if (grown == NULL)
		{
			woods->no_memory = true;
			return false;
		}
		woods->growths = grown;
		woods->capacity = capacity;
	}
	growth.next = woods->first[cell];
	woods->first[cell] = woods->count;
	woods->growths[woods->count++] = growth;
	woods->widest_crown = SDL_max(woods->widest_crown, growth.crown);
	woods->widest_foot = SDL_max(woods->widest_foot, growth.foot);
	return true;
}

static bool room_for(const woods_t *woods, float x, float z, float crown, float foot, float crown_room)
{
	const place_t *place = &woods->place;
	float reach = SDL_max((crown + (crown > 0.0f ? woods->widest_crown : 0.0f)) * crown_room, foot + woods->widest_foot);
	int low_x = SDL_max((int)((x - reach) / FIELD_CELL_METERS), 0);
	int low_z = SDL_max((int)((z - reach) / FIELD_CELL_METERS), 0);
	int high_x = SDL_min((int)((x + reach) / FIELD_CELL_METERS), place->field_size - 1);
	int high_z = SDL_min((int)((z + reach) / FIELD_CELL_METERS), place->field_size - 1);

	for (int j = low_z; j <= high_z; j++)
	{
		for (int i = low_x; i <= high_x; i++)
		{
			for (int n = woods->first[j * place->field_size + i]; n >= 0; n = woods->growths[n].next)
			{
				const growth_t *other = &woods->growths[n];
				float away = (other->x - x) * (other->x - x) + (other->z - z) * (other->z - z);
				float apart = other->foot + foot;

				if (crown > 0.0f && other->crown > 0.0f)
				{
					apart = SDL_max(apart, (other->crown + crown) * crown_room);
				}
				if (away < apart * apart)
				{
					return false;
				}
			}
		}
	}
	return true;
}

static float reach_of(const objects_t *objects, int type)
{
	return objects->models[objects->types.types[type].model].horizontal_radius;
}

// The rocks on the map: nothing grows in them
static void find_rocks_there(woods_t *woods)
{
	const objects_t *objects = woods->place.objects;
	int rocks = object_types_find_category(&objects->types, "rocks");

	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		const object_type_t *type = &objects->types.types[instance->type];

		if (type->category == rocks && type->model >= 0)
		{
			const object_model_t *model = &objects->models[type->model];
			growth_t rock;
			// (long ones, a cliff, an arch: as a row of circles along them)
			float long_x = model->bounds_maximum.x - model->bounds_minimum.x;
			float long_z = model->bounds_maximum.z - model->bounds_minimum.z;
			float wide = SDL_min(long_x, long_z) * instance->scale;
			float length = SDL_max(long_x, long_z) * instance->scale;
			int circles = SDL_clamp((int)SDL_ceilf(length / SDL_max(wide, 0.5f)), 1, 8);
			float side_x = long_x >= long_z ? SDL_cosf(instance->yaw_radians) : SDL_sinf(instance->yaw_radians);
			float side_z = long_x >= long_z ? -SDL_sinf(instance->yaw_radians) : SDL_cosf(instance->yaw_radians);

			SDL_zero(rock);
			rock.foot = 0.5f * wide;
			for (int n = 0; n < circles; n++)
			{
				float along = circles > 1 ? (length - wide) * ((float)n / (float)(circles - 1) - 0.5f) : 0.0f;

				rock.x = instance->x + side_x * along;
				rock.z = instance->z + side_z * along;
				keep_growth(woods, rock);
			}
		}
	}
}

// --- The land -------------------------------------------------------------------

static soil_type_t soil_at(const terrain_t *terrain, float x, float z)
{
	int32_t cell_x;
	int32_t cell_y;

	if (!terrain_world_to_cell(terrain, x, z, &cell_x, &cell_y))
	{
		return SOIL_ROCK;
	}
	return (soil_type_t)terrain->soil_types[terrain_index(terrain, cell_x, cell_y)];
}

static bool fertile(const place_t *place, float x, float z)
{
	return soil_at(place->terrain, x, z) == SOIL_EARTH;
}

static float slope_at(const place_t *place, float x, float z)
{
	float slope_x = (place_field_at(place, x + 4.0f, z) - place_field_at(place, x - 4.0f, z)) / 8.0f;
	float slope_z = (place_field_at(place, x, z + 4.0f) - place_field_at(place, x, z - 4.0f)) / 8.0f;

	return SDL_sqrtf(slope_x * slope_x + slope_z * slope_z);
}

static int compare_floats(const void *a, const void *b)
{
	float first = *(const float *)a;
	float second = *(const float *)b;

	return first < second ? -1 : (first > second ? 1 : 0);
}

// Where the woods are, how high the land is: once for every coarse cell
static bool lay_out(woods_t *woods, place_trees_result_t *result)
{
	place_t *place = &woods->place;
	int size = place->field_size;
	int cells = size * size;
	float *away = place_distance_from_feet(place);
	float *sorted = SDL_malloc((size_t)cells * sizeof(float));
	int open = 0;
	int wanted;
	float edge;

	woods->woods = SDL_malloc((size_t)cells * sizeof(float));
	woods->level = SDL_malloc((size_t)cells * sizeof(float));
	woods->fall = SDL_malloc((size_t)cells * sizeof(float));
	if (away == NULL || sorted == NULL || woods->woods == NULL || woods->level == NULL || woods->fall == NULL)
	{
		SDL_free(away);
		SDL_free(sorted);
		return false;
	}
#pragma omp parallel for schedule(static)
	for (int cell = 0; cell < cells; cell++)
	{
		float x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;
		float lowest;

		place_ring_about(place, x, z, HEIGHTS_METERS, &lowest);
		woods->fall[cell] = place_field_at(place, x, z) - lowest;
	}
	// How high: against all the land that is no mountain
	for (int cell = 0; cell < cells; cell++)
	{
		if (woods->fall[cell] < TREE_FALL_MOST)
		{
			sorted[open++] = place->field[cell];
		}
	}
	SDL_qsort(sorted, (size_t)open, sizeof(float), compare_floats);
#pragma omp parallel for schedule(static)
	for (int cell = 0; cell < cells; cell++)
	{
		float x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;
		float foot = 1.0f - SDL_clamp(away[cell] / FOOT_METERS, 0.0f, 1.0f);
		int low = 0;
		int high = open;

		while (low < high)
		{
			int middle = (low + high) / 2;

			if (sorted[middle] < place->field[cell])
			{
				low = middle + 1;
			}
			else
			{
				high = middle;
			}
		}
		woods->level[cell] = (float)low / (float)SDL_max(open, 1);
		woods->woods[cell] = 0.65f * noise_simplex(&place->noise, x / WOODS_WIDE_METERS, z / WOODS_WIDE_METERS)
			+ 0.22f * noise_simplex(&place->noise, x / WOODS_EDGE_METERS + 50.0f, z / WOODS_EDGE_METERS)
			+ 0.07f * noise_simplex(&place->noise, x / 30.0f - 20.0f, z / 30.0f) + 0.08f * foot;
		// (the noise: no border runs along a height's line)
		woods->level[cell] += FOOT_COUNTS * foot + 0.1f * noise_simplex(&place->noise, x / 90.0f, z / 90.0f + 30.0f);
	}
	// The edge of the woods: as high as leaves the share asked for over it
	open = 0;
	for (int cell = 0; cell < cells; cell++)
	{
		float x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;

		if (woods->fall[cell] < SPRUCE_FALL_MOST && fertile(place, x, z) && slope_at(place, x, z) < TREE_SLOPE_MOST)
		{
			sorted[open++] = woods->woods[cell];
		}
	}
	SDL_qsort(sorted, (size_t)open, sizeof(float), compare_floats);
	wanted = SDL_min((int)(WOODS_SHARE * (float)cells), (int)(WOODS_SHARE_MOST * (float)open));
	edge = wanted > 0 ? sorted[open - wanted] : 1e9f;
	result->share = (float)wanted / (float)cells;
	open = 0;
	for (int cell = 0; cell < cells; cell++)
	{
		float x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;

		woods->woods[cell] -= edge;
		if (woods->woods[cell] > 0.0f && woods->fall[cell] < SPRUCE_FALL_MOST && fertile(place, x, z)
			&& slope_at(place, x, z) < TREE_SLOPE_MOST)
		{
			sorted[open++] = woods->level[cell];
		}
	}
	SDL_qsort(sorted, (size_t)open, sizeof(float), compare_floats);
	woods->beech_from = open > 0 ? sorted[(int)(LOW_SHARE * (float)(open - 1))] : 1e9f;
	woods->spruce_from = open > 0 ? sorted[(int)((LOW_SHARE + BEECH_SHARE) * (float)(open - 1))] : 1e9f;
	SDL_free(away);
	SDL_free(sorted);
	return true;
}

// --- The trees ------------------------------------------------------------------

// One of a sort's kinds by their weights; random: 0..1. -1: none is there
static int kind_of_sort(const woods_t *woods, tree_sort_t sort, float random)
{
	float sum = 0.0f;
	int last = -1;

	for (int k = 0; k < TREE_KINDS; k++)
	{
		sum += tree_kinds[k].sort == sort && woods->types[k] >= 0 ? tree_kinds[k].weight : 0.0f;
	}
	random *= sum;
	for (int k = 0; k < TREE_KINDS; k++)
	{
		if (tree_kinds[k].sort == sort && woods->types[k] >= 0)
		{
			last = k;
			random -= tree_kinds[k].weight;
			if (random <= 0.0f)
			{
				break;
			}
		}
	}
	return last;
}

// What the stand there is of: the nearest of points strewn over the map,
// its first and second kind drawn by it alone
static int stand_kind(woods_t *woods, tree_sort_t sort, float x, float z)
{
	const place_t *place = &woods->place;
	float nearest = 1e9f;
	uint64_t which = 0;
	random_t random;
	float first;
	float second;
	float share = random_range(&woods->place.random, 0.0f, 1.0f);
	int column = (int)(x / STAND_METERS);
	int row = (int)(z / STAND_METERS);

	for (int k = 0; k < 9; k++)
	{
		int i = column + k % 3 - 1;
		int j = row + k / 3 - 1;
		uint64_t seed = ((uint64_t)(uint32_t)(i + 7) * 0x9E3779B97F4A7C15ull) ^ ((uint64_t)(uint32_t)(j + 7) * 0xC2B2AE3D27D4EB4Full) ^ place->terrain->seed;
		float offset_x;
		float offset_z;

		random_seed(&random, seed);
		offset_x = ((float)i + random_range(&random, 0.0f, 1.0f)) * STAND_METERS - x;
		offset_z = ((float)j + random_range(&random, 0.0f, 1.0f)) * STAND_METERS - z;
		if (offset_x * offset_x + offset_z * offset_z < nearest)
		{
			nearest = offset_x * offset_x + offset_z * offset_z;
			which = seed;
		}
	}
	random_seed(&random, which + 0x57A2Dull + (uint64_t)sort);
	first = random_range(&random, 0.0f, 1.0f);
	second = random_range(&random, 0.0f, 1.0f);
	return kind_of_sort(woods, sort, share < STAND_FIRST ? first : (share < STAND_FIRST + STAND_SECOND ? second
		: random_range(&woods->place.random, 0.0f, 1.0f)));
}

// Whether one of a type stands near there
static bool alike_near(const woods_t *woods, int type, float x, float z)
{
	const place_t *place = &woods->place;
	int reach = (int)SDL_ceilf(ALIKE_METERS / FIELD_CELL_METERS);
	int column = (int)(x / FIELD_CELL_METERS);
	int row = (int)(z / FIELD_CELL_METERS);

	for (int j = SDL_max(row - reach, 0); j <= SDL_min(row + reach, place->field_size - 1); j++)
	{
		for (int i = SDL_max(column - reach, 0); i <= SDL_min(column + reach, place->field_size - 1); i++)
		{
			for (int n = woods->first[j * place->field_size + i]; n >= 0; n = woods->growths[n].next)
			{
				const growth_t *other = &woods->growths[n];

				if (other->type == type && other->scale > 0.0f
					&& (other->x - x) * (other->x - x) + (other->z - z) * (other->z - z) < ALIKE_METERS * ALIKE_METERS)
				{
					return true;
				}
			}
		}
	}
	return false;
}

// The kind for a spot in the woods
static int pick_kind(woods_t *woods, tree_sort_t sort, float x, float z)
{
	static const tree_sort_t heights[3] = { TREES_LOW, TREES_BEECH, TREES_SPRUCE };
	random_t *random = &woods->place.random;
	int kind = -1;

	for (int pick = 0; pick < ALIKE_PICKS; pick++)
	{
		tree_sort_t of = sort;

		if (sort != TREES_EDGE && random_range(random, 0.0f, 1.0f) < STRAYS)
		{
			of = heights[SDL_min((int)random_range(random, 0.0f, 3.0f), 2)];
		}
		kind = of == TREES_EDGE ? kind_of_sort(woods, of, random_range(random, 0.0f, 1.0f)) : stand_kind(woods, of, x, z);
		if (kind < 0 || !alike_near(woods, woods->types[kind], x, z))
		{
			break;
		}
	}
	return kind;
}

// One tree, if it has room. size: 0 the smallest of its kind .. 1 the biggest
static bool add_tree(woods_t *woods, int kind, float x, float z, float size, float crown_room)
{
	place_t *place = &woods->place;
	const object_type_t *type;
	growth_t tree;

	if (kind < 0 || x < 2.0f || z < 2.0f || x > place->map_meters - 2.0f || z > place->map_meters - 2.0f)
	{
		return false;
	}
	type = &place->objects->types.types[woods->types[kind]];
	SDL_zero(tree);
	tree.type = woods->types[kind];
	tree.x = x;
	tree.z = z;
	tree.scale = mix_float(type->scale_minimum, type->scale_maximum, SDL_clamp(size, 0.0f, 1.0f))
		* random_range(&place->random, 1.0f - SIZE_MORE, 1.0f + SIZE_MORE);
	tree.crown = CROWN_SHARE * reach_of(place->objects, tree.type) * tree.scale;
	tree.foot = SDL_max(TRUNK_METERS, type->footprint_meters) * tree.scale;
	if (place_any_taken(place, x, z, 1.0f, 1) || !room_for(woods, x, z, tree.crown, tree.foot, crown_room)
		|| (tree_kinds[kind].sort != TREES_WATER && place_any_water(place, x, z, 1.5f)))
	{
		return false;
	}
	return keep_growth(woods, tree);
}

// In the water no deeper than a hand or two (a willow's, a cypress' feet)
static bool deep_water(const place_t *place, float x, float z)
{
	const water_t *water = place->water;

	return water != NULL && water->depth != NULL
		&& water->depth[SDL_clamp((int)(z / water->cell_size_meters), 0, water->size - 1) * water->size
			+ SDL_clamp((int)(x / water->cell_size_meters), 0, water->size - 1)] > TERRAIN_HEIGHT_UNITS_PER_METER / 5;
}

static void grow_by_water(woods_t *woods, int cell, place_trees_result_t *result)
{
	place_t *place = &woods->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);

	if (random_range(random, 0.0f, 1.0f) > BY_WATER_CHANCE || woods->fall[cell] > TREE_FALL_MOST
		|| noise_simplex(&place->noise, x / 60.0f + 90.0f, z / 60.0f) < -0.1f || !place_any_water(place, x, z, BY_WATER_METERS)
		|| deep_water(place, x, z) || soil_at(place->terrain, x, z) == SOIL_ROCK || soil_at(place->terrain, x, z) == SOIL_ARID
		|| slope_at(place, x, z) > TREE_SLOPE_MOST)
	{
		return;
	}
	result->by_water += add_tree(woods, stand_kind(woods, TREES_WATER, x, z), x, z, random_range(random, 0.2f, 1.0f), CROWN_ROOM) ? 1 : 0;
}

static void grow_woods(woods_t *woods, int cell, place_trees_result_t *result)
{
	place_t *place = &woods->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);
	// (0 at the edge .. 1 well in)
	float inside = smooth_between(0.0f, 0.14f, woods->woods[cell]);
	float level = woods->level[cell];
	tree_sort_t sort = level > woods->spruce_from ? TREES_SPRUCE : (level > woods->beech_from ? TREES_BEECH : TREES_LOW);
	float size;

	if (woods->woods[cell] <= 0.0f || !fertile(place, x, z) || slope_at(place, x, z) > TREE_SLOPE_MOST
		|| woods->fall[cell] > (sort == TREES_SPRUCE ? SPRUCE_FALL_MOST : TREE_FALL_MOST)
		|| noise_simplex(&place->noise, x / CLEARING_METERS, z / CLEARING_METERS - 60.0f) > CLEARINGS)
	{
		return;
	}
	if (random_range(random, 0.0f, 1.0f) < 0.55f * (1.0f - inside))
	{
		sort = TREES_EDGE;
	}
	size = mix_float(random_range(random, 0.0f, 0.5f), random_range(random, 0.35f, 1.0f), inside);
	if (add_tree(woods, pick_kind(woods, sort, x, z), x, z, size, CROWN_ROOM))
	{
		result->low += sort == TREES_LOW ? 1 : 0;
		result->beech += sort == TREES_BEECH ? 1 : 0;
		result->spruce += sort == TREES_SPRUCE ? 1 : 0;
		result->edge += sort == TREES_EDGE ? 1 : 0;
	}
}

static void grow_alone(woods_t *woods, int cell, place_trees_result_t *result)
{
	place_t *place = &woods->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);
	float chance = random_range(random, 0.0f, 1.0f);

	if (soil_at(place->terrain, x, z) == SOIL_CLAY)
	{
		if (chance < CLAY_CHANCE && woods->fall[cell] < TREE_FALL_MOST && slope_at(place, x, z) < 0.4f && room_for(woods, x, z, 0.0f, CLAY_ROOM_METERS, 1.0f))
		{
			result->alone += add_tree(woods, kind_of_sort(woods, TREES_LOW, random_range(random, 0.0f, 1.0f)), x, z, random_range(random, 0.0f, 0.8f), 1.0f) ? 1 : 0;
		}
		return;
	}
	if (chance > ALONE_CHANCE + GROUP_CHANCE || woods->woods[cell] > -0.02f || woods->fall[cell] > TREE_FALL_MOST
		|| !fertile(place, x, z) || slope_at(place, x, z) > 0.4f || !room_for(woods, x, z, 0.0f, ALONE_ROOM_METERS, 1.0f))
	{
		return;
	}
	if (chance < ALONE_CHANCE)
	{
		// (with all the light to itself: as big as they get)
		tree_sort_t sort = woods->level[cell] > woods->spruce_from ? TREES_SPRUCE : TREES_LOW;

		result->alone += add_tree(woods, kind_of_sort(woods, sort, random_range(random, 0.0f, 1.0f)), x, z, random_range(random, 0.75f, 1.0f), 1.0f) ? 1 : 0;
		return;
	}
	{
		tree_sort_t sort = woods->level[cell] > woods->spruce_from ? TREES_SPRUCE : TREES_LOW;

		for (int n = (int)random_range(random, (float)GROUP_LEAST, (float)GROUP_MOST + 0.9f); n > 0; n--)
		{
			float turn = random_range(random, 0.0f, 2.0f * SDL_PI_F);
			float out = GROUP_METERS * SDL_sqrtf(random_range(random, 0.0f, 1.0f));
			float at_x = x + out * SDL_cosf(turn);
			float at_z = z + out * SDL_sinf(turn);

			// (the smaller the farther out)
			if (fertile(place, at_x, at_z) && slope_at(place, at_x, at_z) < 0.4f)
			{
				result->groves += add_tree(woods, pick_kind(woods, random_range(random, 0.0f, 1.0f) < 0.35f ? TREES_EDGE : sort, at_x, at_z), at_x, at_z,
					1.0f - 0.8f * out / GROUP_METERS * random_range(random, 0.4f, 1.0f), CROWN_ROOM) ? 1 : 0;
			}
		}
	}
}

static void grow_palms(woods_t *woods, int cell, place_trees_result_t *result)
{
	place_t *place = &woods->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);

	if (random_range(random, 0.0f, 1.0f) < PALM_CHANCE && soil_at(place->terrain, x, z) == SOIL_SAND && slope_at(place, x, z) < 0.35f
		&& noise_simplex(&place->noise, x / 70.0f, z / 70.0f + 15.0f) > 0.15f)
	{
		result->palms += add_tree(woods, kind_of_sort(woods, TREES_PALMS, random_range(random, 0.0f, 1.0f)), x, z, random_range(random, 0.0f, 1.0f),
			CROWN_ROOM) ? 1 : 0;
	}
}

// Up the mountains, over where the woods end
static void grow_brush(woods_t *woods, int cell, place_trees_result_t *result)
{
	place_t *place = &woods->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);
	bool spruce = random_range(random, 0.0f, 1.0f) < BRUSH_SPRUCES;

	if (random_range(random, 0.0f, 1.0f) > BRUSH_CHANCE || woods->fall[cell] < TREE_FALL_MOST
		|| (woods->woods[cell] > 0.0f && woods->fall[cell] < SPRUCE_FALL_MOST)
		|| place_field_at(place, x, z) > BRUSH_HEIGHT_MOST * place->terrain->max_height_meters || slope_at(place, x, z) > BRUSH_SLOPE_MOST
		|| (!spruce && noise_simplex(&place->noise, x / BRUSH_NOISE_METERS - 70.0f, z / BRUSH_NOISE_METERS) < -0.1f))
	{
		return;
	}
	for (int k = 0; k < 8; k++)
	{
		float angle = (float)k * SDL_PI_F / 4.0f;

		if (!fertile(place, x + BRUSH_EARTH_METERS * SDL_cosf(angle), z + BRUSH_EARTH_METERS * SDL_sinf(angle)))
		{
			return;
		}
	}
	result->brush += add_tree(woods, kind_of_sort(woods, spruce ? TREES_SPRUCE : TREES_BRUSH, random_range(random, 0.0f, 1.0f)), x, z,
		random_range(random, 0.0f, spruce ? 0.5f : 1.0f), CROWN_ROOM) ? 1 : 0;
}

static void lay_dead_wood(woods_t *woods, int cell, const int *wood_types, int wood_count, place_trees_result_t *result)
{
	place_t *place = &woods->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);
	const object_type_t *type;
	growth_t wood;

	if (wood_count == 0 || random_range(random, 0.0f, 1.0f) > WOOD_CHANCE || woods->woods[cell] < 0.02f || !fertile(place, x, z)
		|| slope_at(place, x, z) > 0.4f || woods->fall[cell] > SPRUCE_FALL_MOST || place_any_water(place, x, z, 2.0f) || place_any_taken(place, x, z, 2.0f, 1))
	{
		return;
	}
	SDL_zero(wood);
	wood.type = wood_types[SDL_min((int)random_range(random, 0.0f, (float)wood_count), wood_count - 1)];
	type = &place->objects->types.types[wood.type];
	wood.x = x;
	wood.z = z;
	wood.scale = mix_float(type->scale_minimum, type->scale_maximum, random_range(random, 0.0f, 1.0f));
	wood.foot = 0.6f * reach_of(place->objects, wood.type) * wood.scale;
	if (room_for(woods, x, z, 0.0f, wood.foot, 1.0f) && keep_growth(woods, wood))
	{
		result->dead_wood++;
	}
}

static int remove_trees(place_t *place)
{
	objects_t *objects = place->objects;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int removed;

	if (remove == NULL)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		int category = objects->types.types[objects->instances[i].type].category;

		// (a yard's own trees stay: they are a layout's)
		remove[i] = objects->instances[i].group == 0 && category >= 0 && (category == place->tree_category || category == place->wood_category) ? 1 : 0;
	}
	removed = objects_remove_flagged(objects, remove);
	SDL_free(remove);
	return removed;
}

static void woods_free(woods_t *woods)
{
	SDL_free(woods->growths);
	SDL_free(woods->first);
	SDL_free(woods->woods);
	SDL_free(woods->level);
	SDL_free(woods->fall);
	SDL_free(woods->place.field);
	SDL_free(woods->place.taken);
}

bool place_trees(objects_t *objects, terrain_t *terrain, const water_t *water, place_trees_result_t *result)
{
	woods_t woods;
	place_t *place = &woods.place;
	int *wood_types = SDL_malloc((size_t)SDL_max(objects->types.type_count, 1) * sizeof(int));
	int wood_count = 0;
	int *cells = NULL;
	int count = 0;
	bool ok;

	SDL_zerop(result);
	SDL_zero(woods);
	place_start(place, objects, terrain, water, 0x7EE5ull);
	result->removed = remove_trees(place);
	for (int k = 0; k < TREE_KINDS; k++)
	{
		woods.types[k] = object_types_find(&objects->types, tree_kinds[k].name);
		if (woods.types[k] < 0)
		{
			continue;
		}
		if (!objects_need_type(objects, woods.types[k]))
		{
			woods.types[k] = -1;
			result->no_models++;
		}
	}
	// (a tree objects.ini has and the table not would be left out unsaid)
	for (int t = 0; t < objects->types.type_count; t++)
	{
		bool known = objects->types.types[t].category != place->tree_category || place->tree_category < 0;

		for (int k = 0; k < TREE_KINDS && !known; k++)
		{
			known = SDL_strcmp(tree_kinds[k].name, objects->types.types[t].name) == 0;
		}
		if (!known)
		{
			SDL_Log("populate trees: %s is in none of the woods (tree_kinds, place_trees.c)", objects->types.types[t].name);
		}
	}
	for (int t = 0; t < objects->types.type_count && wood_types != NULL; t++)
	{
		const object_type_t *type = &objects->types.types[t];

		if (type->category >= 0 && type->category == place->wood_category && !type->procedural && type->module_type < 0 && objects_need_type(objects, t))
		{
			wood_types[wood_count++] = t;
		}
	}
	ok = wood_types != NULL && place_make_field(place);
	if (ok)
	{
		count = place->field_size * place->field_size;
		cells = SDL_malloc((size_t)count * sizeof(int));
		woods.first = SDL_malloc((size_t)count * sizeof(int));
		ok = cells != NULL && woods.first != NULL;
	}
	if (ok)
	{
		for (int n = 0; n < count; n++)
		{
			cells[n] = n;
			woods.first[n] = -1;
		}
		// (in no order: a grid's would show)
		for (int n = count - 1; n > 0; n--)
		{
			int other = SDL_min((int)random_range(&place->random, 0.0f, (float)(n + 1)), n);
			int kept = cells[n];

			cells[n] = cells[other];
			cells[other] = kept;
		}
		place_mark_built(place);
		find_rocks_there(&woods);
		ok = lay_out(&woods, result);
	}
	if (ok)
	{
		for (int n = 0; n < count; n++)
		{
			grow_by_water(&woods, cells[n], result);
		}
		for (int tries = 0; tries < WOODS_TRIES; tries++)
		{
			for (int n = 0; n < count; n++)
			{
				grow_woods(&woods, cells[n], result);
			}
		}
		for (int n = 0; n < count; n++)
		{
			grow_palms(&woods, cells[n], result);
			grow_brush(&woods, cells[n], result);
			grow_alone(&woods, cells[n], result);
			lay_dead_wood(&woods, cells[n], wood_types, wood_count, result);
		}
		{
			// Each type's foot, worked out when the first of it comes
			float *feet = SDL_malloc(sizeof(float) * (size_t)objects->types.type_count);

			for (int k = 0; feet != NULL && k < objects->types.type_count; k++)
			{
				feet[k] = -1.0f;
			}
			for (int n = 0; n < woods.count; n++)
			{
				const growth_t *growth = &woods.growths[n];
				float lift = 0.0f;

				if (growth->scale <= 0.0f)
				{
					continue;
				}
				if (feet != NULL && objects_need_type(objects, growth->type))
				{
					if (feet[growth->type] < 0.0f)
					{
						feet[growth->type] = place_foot_radius(objects, growth->type);
					}
					// (on a slope: as deep as its lower side needs)
					lift = place_sink(terrain, growth->x, growth->z, feet[growth->type] * growth->scale);
				}
				objects_add_lifted(objects, terrain, growth->type, growth->x, growth->z, random_range(&place->random, 0.0f, 2.0f * SDL_PI_F), growth->scale, 0, lift);
			}
			SDL_free(feet);
		}
		objects_sort(objects);
		// How many of each: one that hardly grows anywhere is seen here
		{
			char line[1024] = "";

			for (int k = 0; k < TREE_KINDS; k++)
			{
				int many = 0;
				bool told = woods.types[k] < 0;

				for (int other = 0; other < k; other++)
				{
					told = told || woods.types[other] == woods.types[k];
				}
				for (int n = 0; n < woods.count && !told; n++)
				{
					many += woods.growths[n].scale > 0.0f && woods.growths[n].type == woods.types[k] ? 1 : 0;
				}
				if (!told)
				{
					size_t length = SDL_strlen(line);

					SDL_snprintf(line + length, sizeof(line) - length, "%s%s %d", length > 0 ? ", " : "", tree_kinds[k].name, many);
				}
			}
			SDL_Log("populate trees: %s", line);
		}
	}
	ok = ok && !woods.no_memory;
	SDL_free(cells);
	SDL_free(wood_types);
	woods_free(&woods);
	return ok;
}
