// What lies and grows low. See place_plants.h.

#include "place_plants.h"

#include <SDL3/SDL.h>

#include "place_map.h"
#include "scatter_test.h"

// --- What may be changed to have it otherwise -----------------------------------

// A coarse cell's (4 x 4 m) chance of a patch of plants, by the place
static const float patch_chances[PLACE_SORTS] = {
	[PLACE_LEAFY] = 0.17f, [PLACE_NEEDLES] = 0.13f, [PLACE_EDGE] = 0.24f, [PLACE_MEADOW] = 0.15f, [PLACE_CLAY] = 0.10f, [PLACE_CLAY_EDGE] = 0.24f,
	[PLACE_SAND] = 0.07f, [PLACE_ARID] = 0.13f, [PLACE_HEIGHTS] = 0.08f
};
// They are thick in some spots so wide, gone in others: on the clay about
// half of it stays bare
#define THICK_METERS 26.0f
#define CLAY_BARE 0.5f
// Each kind has its own parts of the map, so wide: not the same mixture all over
#define KIND_METERS 140.0f
// Clay with grass so near is its border
#define CLAY_EDGE_METERS 7.0f
// How much of the land so wide about a spot has crowns over it: more is in
// the woods, less their edge, still less the open
#define WOODS_CELLS 5
#define IN_WOODS 0.34f
#define BY_WOODS 0.10f
// High up: where the land falls so much within so far
#define HEIGHTS_METERS 110.0f
#define HEIGHTS_FALL 45.0f
#define SLOPE_MOST 0.8f
// Their sizes differ so much more than objects.ini's scale says
#define SIZE_MORE 0.15f
// Weeds about a bush on the clay, and how near it
#define COURT_LEAST 4
#define COURT_MOST 8
#define COURT_METERS 1.9f
// At a rock's foot: of rocks so big from their middle out; a plant every so
// many meters round it, where there are any
#define FOOT_ROCK_METERS 0.7f
#define FOOT_EVERY_METERS 1.3f
#define FOOT_SHARE 0.4f
// By the water: tries a cell, and how far up the bank
#define SHORE_TRIES 7
#define SHORE_METERS 2.6f
// Water lilies: in water so deep, so far from any shore
#define LILY_CHANCE 0.05f
#define LILY_SHALLOWEST 0.35f
#define LILY_DEEPEST 1.7f
#define LILY_SHORE_METERS 5.0f
// Dead wood: a cell's chances under crowns (logs, stumps, a few branches
// together), as a share of it at the woods' edge and on the clay, and a
// branch washed up by the water
#define LOG_CHANCE 0.012f
#define STUMP_CHANCE 0.010f
#define BRANCHES_CHANCE 0.035f
#define WOOD_EDGE_SHARE 0.5f
#define WOOD_CLAY_SHARE 0.06f
#define WASHED_UP_CHANCE 0.02f

// --------------------------------------------------------------------------------

// What grows where: how likely it is to be a patch's kind there, how many a
// patch has, how wide it is (meters from its middle out). None anywhere: a
// field's (sunflowers), or the water's (shore below); their old ones go too
#define PLANT_KINDS 86
static const struct
{
	const char *name;
	float weights[PLACE_SORTS];
	int least;
	int most;
	float wide;
} plant_kinds[PLANT_KINDS] = {
	{ "fern1", { [PLACE_LEAFY] = 3.0f, [PLACE_NEEDLES] = 1.5f, [PLACE_EDGE] = 1.0f }, 3, 8, 4.0f },
	{ "fern1_procedural", { [PLACE_LEAFY] = 3.0f, [PLACE_NEEDLES] = 1.5f, [PLACE_EDGE] = 1.0f }, 3, 8, 4.0f },
	{ "fern2", { [PLACE_LEAFY] = 3.0f, [PLACE_NEEDLES] = 1.5f, [PLACE_EDGE] = 1.0f }, 3, 8, 4.0f },
	{ "fern2_procedural", { [PLACE_LEAFY] = 3.0f, [PLACE_NEEDLES] = 1.5f, [PLACE_EDGE] = 1.0f }, 3, 8, 4.0f },
	{ "ramsons", { [PLACE_LEAFY] = 2.0f }, 10, 20, 2.5f },
	{ "ramsons_leaves", { [PLACE_LEAFY] = 1.5f }, 8, 18, 2.5f },
	{ "lily_of_the_valley", { [PLACE_LEAFY] = 1.5f }, 8, 16, 1.5f },
	{ "violet", { [PLACE_LEAFY] = 1.5f }, 7, 14, 1.5f },
	{ "snowdrop", { [PLACE_LEAFY] = 1.2f }, 7, 14, 1.3f },
	{ "wood_anemone", { [PLACE_LEAFY] = 2.0f }, 9, 20, 2.2f },
	{ "celandine", { [PLACE_LEAFY] = 1.0f }, 7, 14, 2.0f },
	{ "crocus", { [PLACE_LEAFY] = 0.4f, [PLACE_HEIGHTS] = 1.5f }, 6, 14, 1.8f },
	{ "chanterelle", { [PLACE_LEAFY] = 0.6f, [PLACE_NEEDLES] = 1.8f }, 2, 5, 1.0f },
	{ "saffron_milk_cap", { [PLACE_NEEDLES] = 1.8f }, 2, 5, 1.2f },
	{ "parasol", { [PLACE_LEAFY] = 0.6f, [PLACE_EDGE] = 0.5f }, 1, 3, 1.5f },
	{ "blueberry_procedural", { [PLACE_NEEDLES] = 2.5f, [PLACE_HEIGHTS] = 1.5f }, 3, 7, 3.0f },
	{ "cranberry", { [PLACE_NEEDLES] = 1.5f, [PLACE_HEIGHTS] = 1.0f }, 3, 7, 2.5f },
	{ "foxglove", { [PLACE_EDGE] = 1.5f, [PLACE_LEAFY] = 0.3f }, 3, 8, 2.0f },
	{ "fireweed", { [PLACE_EDGE] = 2.0f, [PLACE_HEIGHTS] = 1.5f, [PLACE_NEEDLES] = 0.2f }, 5, 14, 3.0f },
	{ "nettle", { [PLACE_EDGE] = 2.5f, [PLACE_LEAFY] = 0.4f }, 6, 15, 2.5f },
	{ "burdock", { [PLACE_EDGE] = 1.5f, [PLACE_CLAY_EDGE] = 0.5f }, 1, 3, 2.0f },
	{ "belladonna", { [PLACE_EDGE] = 0.7f, [PLACE_LEAFY] = 0.3f }, 1, 2, 1.5f },
	{ "henbane", { [PLACE_EDGE] = 0.4f, [PLACE_CLAY] = 0.5f, [PLACE_CLAY_EDGE] = 0.6f }, 1, 3, 2.0f },
	{ "valerian", { [PLACE_EDGE] = 1.5f, [PLACE_MEADOW] = 0.5f }, 3, 7, 2.5f },
	{ "mugwort", { [PLACE_EDGE] = 1.5f, [PLACE_CLAY] = 1.2f, [PLACE_CLAY_EDGE] = 1.5f }, 3, 7, 2.5f },
	{ "bush1", { [PLACE_EDGE] = 2.0f, [PLACE_MEADOW] = 0.25f, [PLACE_CLAY] = 0.35f }, 1, 3, 4.0f },
	{ "bush2", { [PLACE_EDGE] = 2.0f, [PLACE_MEADOW] = 0.2f, [PLACE_CLAY] = 0.3f }, 1, 2, 4.0f },
	{ "tall_grass_1", { [PLACE_EDGE] = 1.0f, [PLACE_MEADOW] = 1.6f, [PLACE_CLAY_EDGE] = 1.0f }, 5, 12, 3.0f },
	{ "tall_grass_2", { [PLACE_EDGE] = 1.0f, [PLACE_MEADOW] = 1.6f, [PLACE_CLAY_EDGE] = 1.0f }, 5, 12, 3.0f },
	{ "tall_grass_3", { [PLACE_EDGE] = 1.0f, [PLACE_MEADOW] = 1.6f, [PLACE_CLAY_EDGE] = 1.0f }, 5, 12, 3.0f },
	{ "tall_grass_4", { [PLACE_EDGE] = 1.0f, [PLACE_MEADOW] = 1.6f, [PLACE_CLAY_EDGE] = 1.0f }, 5, 12, 3.0f },
	{ "rudbeckia", { [PLACE_MEADOW] = 1.2f, [PLACE_CLAY_EDGE] = 1.0f }, 6, 14, 3.0f },
	{ "rudbeckia2", { [PLACE_MEADOW] = 1.2f, [PLACE_CLAY_EDGE] = 1.0f }, 6, 14, 3.0f },
	{ "yarrow", { [PLACE_MEADOW] = 1.5f, [PLACE_CLAY_EDGE] = 1.0f, [PLACE_HEIGHTS] = 1.2f }, 5, 12, 3.0f },
	{ "echinacea", { [PLACE_MEADOW] = 1.2f }, 5, 12, 3.0f },
	{ "poppy", { [PLACE_MEADOW] = 1.5f, [PLACE_CLAY_EDGE] = 2.0f }, 8, 18, 4.0f },
	{ "cornflower", { [PLACE_MEADOW] = 1.3f, [PLACE_CLAY_EDGE] = 1.5f }, 7, 15, 3.5f },
	{ "campanula", { [PLACE_MEADOW] = 1.0f, [PLACE_EDGE] = 0.8f, [PLACE_HEIGHTS] = 1.5f }, 5, 11, 2.5f },
	{ "chicory", { [PLACE_MEADOW] = 0.6f, [PLACE_CLAY] = 1.6f, [PLACE_CLAY_EDGE] = 1.5f }, 3, 8, 3.0f },
	{ "wild_carrot", { [PLACE_MEADOW] = 1.2f, [PLACE_CLAY_EDGE] = 0.8f, [PLACE_EDGE] = 0.6f }, 5, 11, 3.0f },
	{ "buttercup", { [PLACE_MEADOW] = 1.0f, [PLACE_EDGE] = 0.5f }, 7, 15, 2.5f },
	{ "daisy", { [PLACE_MEADOW] = 0.4f, [PLACE_CLAY_EDGE] = 1.2f }, 7, 16, 2.0f },
	{ "clover_red", { [PLACE_MEADOW] = 0.3f, [PLACE_CLAY_EDGE] = 1.0f }, 7, 14, 2.0f },
	{ "clover_white", { [PLACE_MEADOW] = 0.3f, [PLACE_CLAY_EDGE] = 1.0f }, 7, 14, 2.0f },
	{ "dandelion", { [PLACE_MEADOW] = 0.3f, [PLACE_CLAY] = 0.5f, [PLACE_CLAY_EDGE] = 1.0f }, 4, 10, 2.5f },
	{ "dandelion_2", { [PLACE_MEADOW] = 0.3f, [PLACE_CLAY] = 0.5f, [PLACE_CLAY_EDGE] = 1.0f }, 4, 10, 2.5f },
	{ "thistle", { [PLACE_MEADOW] = 0.3f, [PLACE_CLAY] = 2.0f, [PLACE_CLAY_EDGE] = 1.5f }, 3, 7, 2.5f },
	{ "plantain", { [PLACE_CLAY] = 1.6f, [PLACE_CLAY_EDGE] = 1.2f }, 4, 9, 2.0f },
	{ "mullein", { [PLACE_MEADOW] = 0.3f, [PLACE_CLAY] = 1.5f, [PLACE_CLAY_EDGE] = 1.0f }, 1, 4, 3.5f },
	{ "bunchgrass", { [PLACE_CLAY] = 2.2f, [PLACE_CLAY_EDGE] = 0.8f, [PLACE_SAND] = 1.0f, [PLACE_ARID] = 2.5f }, 3, 8, 3.5f },
	{ "bunchgrass_patch", { [PLACE_CLAY] = 1.2f, [PLACE_SAND] = 0.5f, [PLACE_ARID] = 1.5f }, 1, 3, 3.0f },
	{ "dead_shrub", { [PLACE_CLAY] = 0.5f, [PLACE_SAND] = 0.7f, [PLACE_ARID] = 1.2f }, 1, 2, 4.0f },
	{ "dead_shrub2", { [PLACE_CLAY] = 0.5f, [PLACE_SAND] = 0.7f, [PLACE_ARID] = 1.2f }, 1, 2, 4.0f },
	{ "sagebrush", { [PLACE_CLAY] = 0.25f, [PLACE_SAND] = 0.4f, [PLACE_ARID] = 2.5f }, 1, 4, 5.0f },
	{ "sagebrush2", { [PLACE_CLAY] = 0.25f, [PLACE_SAND] = 0.4f, [PLACE_ARID] = 2.5f }, 1, 4, 5.0f },
	{ "creosote", { [PLACE_SAND] = 1.2f, [PLACE_ARID] = 2.0f }, 1, 3, 6.0f },
	{ "creosote2", { [PLACE_SAND] = 1.2f, [PLACE_ARID] = 2.0f }, 1, 3, 6.0f },
	{ "barrel_cactus", { [PLACE_SAND] = 0.8f, [PLACE_ARID] = 1.0f }, 1, 3, 3.0f },
	{ "hedgehog_cactus", { [PLACE_SAND] = 0.8f, [PLACE_ARID] = 1.0f }, 1, 3, 2.0f },
	{ "hedgehog_cactus2", { [PLACE_SAND] = 0.8f, [PLACE_ARID] = 1.0f }, 1, 3, 2.0f },
	{ "organ_pipe", { [PLACE_SAND] = 0.5f, [PLACE_ARID] = 0.6f }, 1, 1, 3.0f },
	{ "organ_pipe2", { [PLACE_SAND] = 0.5f, [PLACE_ARID] = 0.6f }, 1, 1, 3.0f },
	{ "organ_pipe3", { [PLACE_SAND] = 0.5f, [PLACE_ARID] = 0.6f }, 1, 1, 3.0f },
	{ "opuntia", { [PLACE_SAND] = 1.0f, [PLACE_ARID] = 1.2f }, 1, 3, 3.0f },
	{ "opuntia2", { [PLACE_SAND] = 1.0f, [PLACE_ARID] = 1.2f }, 1, 3, 3.0f },
	{ "cholla", { [PLACE_SAND] = 0.7f, [PLACE_ARID] = 1.0f }, 1, 2, 4.0f },
	{ "cholla2", { [PLACE_SAND] = 0.7f, [PLACE_ARID] = 1.0f }, 1, 2, 4.0f },
	{ "saguaro", { [PLACE_SAND] = 0.7f, [PLACE_ARID] = 0.8f }, 1, 2, 9.0f },
	{ "saguaro2", { [PLACE_SAND] = 0.7f, [PLACE_ARID] = 0.8f }, 1, 2, 9.0f },
	{ "ocotillo", { [PLACE_SAND] = 0.4f, [PLACE_ARID] = 1.0f }, 1, 2, 6.0f },
	{ "ocotillo2", { [PLACE_SAND] = 0.4f, [PLACE_ARID] = 1.0f }, 1, 2, 6.0f },
	{ "agave", { [PLACE_SAND] = 0.5f, [PLACE_ARID] = 1.0f }, 1, 3, 3.0f },
	{ "agave_bloom", { [PLACE_SAND] = 0.1f, [PLACE_ARID] = 0.2f }, 1, 1, 3.0f },
	{ "yucca", { [PLACE_SAND] = 0.6f, [PLACE_ARID] = 1.2f }, 1, 3, 4.0f },
	{ "yucca_bloom", { [PLACE_SAND] = 0.2f, [PLACE_ARID] = 0.3f }, 1, 1, 4.0f },
	{ "sunflower", { 0.0f }, 1, 1, 1.0f },
	{ "sunflower2", { 0.0f }, 1, 1, 1.0f },
	{ "reed", { 0.0f }, 1, 1, 1.0f },
	{ "cattail", { 0.0f }, 1, 1, 1.0f },
	{ "cattail_patch", { 0.0f }, 1, 1, 1.0f },
	{ "yellow_flag", { 0.0f }, 1, 1, 1.0f },
	{ "sedge", { 0.0f }, 1, 1, 1.0f },
	{ "horsetail", { 0.0f }, 1, 1, 1.0f },
	{ "marsh_marigold", { 0.0f }, 1, 1, 1.0f },
	{ "water_lily", { 0.0f }, 1, 1, 1.0f },
	{ "lotus", { 0.0f }, 1, 1, 1.0f }
};

// --- The shrubs, what may be changed --------------------------------------------

// Along the woods, out of the crowns but so near one: a belt with gaps (the
// noise over this, so wide, has it), a coarse cell's chance of a shrub
#define BELT_METERS 9.0f
#define BELT_GAP_METERS 42.0f
#define BELT_FROM -0.12f
#define BELT_CHANCE 0.5f
// (with more of the land about under crowns it is a gap within the woods)
#define BELT_WOODS_MOST 0.36f
// In the open: a cell's chance of a thicket's middle where they are
// thickest; a third or so of the open land has none (the noise, so wide)
#define THICKET_CHANCE 0.022f
#define THICKET_LAND_METERS 190.0f
#define THICKET_FROM -0.30f
#define THICKET_TO 0.25f
// How wide one is from its middle out, the long way up to so many times
// that; one shrub to so many square meters
#define THICKET_LEAST_METERS 2.5f
#define THICKET_MOST_METERS 7.0f
#define THICKET_LONGEST 2.4f
#define THICKET_SHRUB_AREA 6.5f
// On the clay, where it has dry grass, and high up, as a share of that
#define THICKET_CLAY_SHARE 0.45f
#define THICKET_HEIGHTS_SHARE 1.3f
// So much of one is of its own kind
#define THICKET_OWN_SHARE 0.6f
// A shrub's room, of its reach: they grow into one another
#define SHRUB_ROOM_SHARE 0.42f
#define SHRUB_ROOM_MOST 2.4f
#define SHRUB_SLOPE_MOST 0.7f
// So much of its reach stays clear of houses and roads
#define SHRUB_CLEAR_SHARE 0.85f
// Nothing small grows under one so far out, of its reach
#define SHRUB_SOLID_SHARE 0.35f

#define SHRUB_KINDS 5
static const struct
{
	const char *name;
	float weights[PLACE_SORTS];    // (PLACE_EDGE: along the woods)
} shrub_kinds[SHRUB_KINDS] = {
	{ "hazel", { [PLACE_EDGE] = 3.0f, [PLACE_MEADOW] = 1.2f } },
	{ "hawthorn", { [PLACE_EDGE] = 2.0f, [PLACE_MEADOW] = 2.5f, [PLACE_CLAY_EDGE] = 1.2f } },
	{ "hawthorn_flowers", { [PLACE_EDGE] = 0.8f, [PLACE_MEADOW] = 1.0f, [PLACE_CLAY_EDGE] = 0.4f } },
	{ "dog_rose", { [PLACE_EDGE] = 1.6f, [PLACE_MEADOW] = 1.8f, [PLACE_CLAY_EDGE] = 1.8f } },
	{ "juniper", { [PLACE_MEADOW] = 0.15f, [PLACE_CLAY_EDGE] = 0.6f, [PLACE_HEIGHTS] = 3.0f } }
};

// --------------------------------------------------------------------------------

// A fine map of what nothing grows in: rocks, logs, trunks (a bit each)
#define SOLID_CELL_METERS 0.5f
// A model's outline from above, filled, this many cells along its longer side
#define OUTLINE_CELLS 48

typedef struct
{
	uint8_t *cells;                // OUTLINE_CELLS x OUTLINE_CELLS, NULL: not made yet
	float first_x;
	float first_z;
	float cell_meters;             // at size 1
	float foot;                    // a tree's: a circle instead (below 0: not asked yet)
} outline_t;

typedef struct
{
	float x;
	float z;
	float room;
	int next;                      // in its coarse cell, -1: none
} low_plant_t;

typedef struct
{
	place_t place;
	outline_t *outlines;           // per type
	int solid_size;
	uint8_t *solid;
	uint8_t *crowns;               // per coarse cell: 1 broadleaved, 2 a conifer's
	float *woods;                  // per coarse cell: how much of the land about it has crowns
	low_plant_t *plants;
	int count;
	int capacity;
	int *first;                    // per coarse cell
	int types[PLANT_KINDS];
	float rooms[PLANT_KINDS];
	bool no_memory;
} low_t;

static uint8_t soil_at(const terrain_t *terrain, float x, float z)
{
	int i = SDL_clamp((int)(x / terrain->cell_size_meters + 0.5f), 0, terrain->size - 1);
	int j = SDL_clamp((int)(z / terrain->cell_size_meters + 0.5f), 0, terrain->size - 1);

	return terrain->soil_types[j * terrain->size + i];
}

static float water_depth_at(const place_t *place, float x, float z)
{
	const water_t *water = place->water;
	int i = SDL_clamp((int)(x / place->terrain->cell_size_meters + 0.5f), 0, place->terrain->size - 1);
	int j = SDL_clamp((int)(z / place->terrain->cell_size_meters + 0.5f), 0, place->terrain->size - 1);

	return water != NULL && water->depth != NULL && water->size == place->terrain->size
		? (float)water->depth[j * water->size + i] * TERRAIN_METERS_PER_HEIGHT_UNIT : 0.0f;
}

static float slope_at(const place_t *place, float x, float z)
{
	float across = terrain_sample_height_meters(place->terrain, x + 1.0f, z) - terrain_sample_height_meters(place->terrain, x - 1.0f, z);
	float along = terrain_sample_height_meters(place->terrain, x, z + 1.0f) - terrain_sample_height_meters(place->terrain, x, z - 1.0f);

	return 0.5f * SDL_sqrtf(across * across + along * along);
}

static bool on_map(const place_t *place, float x, float z)
{
	return x > 2.0f && z > 2.0f && x < place->map_meters - 2.0f && z < place->map_meters - 2.0f;
}

static int coarse_cell(const place_t *place, float x, float z)
{
	return SDL_clamp((int)(z / FIELD_CELL_METERS), 0, place->field_size - 1) * place->field_size
		+ SDL_clamp((int)(x / FIELD_CELL_METERS), 0, place->field_size - 1);
}

static bool is_conifer(const char *name)
{
	static const char *const parts[] = { "spruce", "pine", "thuja", "juniper", "cypress" };

	for (int k = 0; k < (int)SDL_arraysize(parts); k++)
	{
		if (SDL_strstr(name, parts[k]) != NULL)
		{
			return true;
		}
	}
	return false;
}

// --- What is solid ----------------------------------------------------------------

static void mark_solid(low_t *low, int i, int j)
{
	if (i >= 0 && j >= 0 && i < low->solid_size && j < low->solid_size)
	{
		size_t bit = (size_t)j * (size_t)low->solid_size + (size_t)i;

		low->solid[bit >> 3] |= (uint8_t)(1u << (bit & 7u));
	}
}

static bool is_solid(const low_t *low, float x, float z)
{
	int i = (int)(x / SOLID_CELL_METERS);
	int j = (int)(z / SOLID_CELL_METERS);
	size_t bit = (size_t)j * (size_t)low->solid_size + (size_t)i;

	if (x < 0.0f || z < 0.0f || i >= low->solid_size || j >= low->solid_size)
	{
		return true;
	}
	return (low->solid[bit >> 3] >> (bit & 7u) & 1u) != 0;
}

// Its lower 2.5 m from above (an arch: its legs), the holes in it filled
static bool make_outline(const object_model_t *model, outline_t *outline)
{
	float long_x = model->bounds_maximum.x - model->bounds_minimum.x;
	float long_z = model->bounds_maximum.z - model->bounds_minimum.z;
	int stack_count = 0;
	int *stack;

	outline->cells = SDL_calloc(OUTLINE_CELLS * OUTLINE_CELLS, 1);
	stack = SDL_malloc(sizeof(int) * OUTLINE_CELLS * OUTLINE_CELLS);
	if (outline->cells == NULL || stack == NULL)
	{
		SDL_free(stack);
		return false;
	}
	// (a cell free all round, for the filling to go round it)
	outline->cell_meters = SDL_max(SDL_max(long_x, long_z), 0.01f) / (float)(OUTLINE_CELLS - 2);
	outline->first_x = model->bounds_minimum.x - outline->cell_meters;
	outline->first_z = model->bounds_minimum.z - outline->cell_meters;
	for (int t = 0; t + 2 < model->collision_index_count; t += 3)
	{
		const float *a = &model->collision_positions[(size_t)model->collision_indices[t] * 3u];
		const float *b = &model->collision_positions[(size_t)model->collision_indices[t + 1] * 3u];
		const float *c = &model->collision_positions[(size_t)model->collision_indices[t + 2] * 3u];
		float longest = SDL_max(SDL_max(SDL_fabsf(b[0] - a[0]) + SDL_fabsf(b[2] - a[2]), SDL_fabsf(c[0] - a[0]) + SDL_fabsf(c[2] - a[2])),
			SDL_fabsf(c[0] - b[0]) + SDL_fabsf(c[2] - b[2]));
		int steps = SDL_clamp((int)(longest / outline->cell_meters) + 1, 1, 64);

		if (SDL_min(SDL_min(a[1], b[1]), c[1]) > 2.5f)
		{
			continue;
		}
		for (int u = 0; u <= steps; u++)
		{
			for (int v = 0; v <= steps - u; v++)
			{
				float p = (float)u / (float)steps;
				float q = (float)v / (float)steps;
				int i = SDL_clamp((int)((a[0] + (b[0] - a[0]) * p + (c[0] - a[0]) * q - outline->first_x) / outline->cell_meters), 0, OUTLINE_CELLS - 1);
				int j = SDL_clamp((int)((a[2] + (b[2] - a[2]) * p + (c[2] - a[2]) * q - outline->first_z) / outline->cell_meters), 0, OUTLINE_CELLS - 1);

				outline->cells[j * OUTLINE_CELLS + i] = 1;
			}
		}
	}
	// What can be come to from outside is no part of it
	stack[stack_count++] = 0;
	outline->cells[0] = 2;
	while (stack_count > 0)
	{
		int cell = stack[--stack_count];

		for (int k = 0; k < 4; k++)
		{
			int i = cell % OUTLINE_CELLS + (k == 0 ? 1 : k == 1 ? -1 : 0);
			int j = cell / OUTLINE_CELLS + (k == 2 ? 1 : k == 3 ? -1 : 0);

			if (i >= 0 && j >= 0 && i < OUTLINE_CELLS && j < OUTLINE_CELLS && outline->cells[j * OUTLINE_CELLS + i] == 0)
			{
				outline->cells[j * OUTLINE_CELLS + i] = 2;
				stack[stack_count++] = j * OUTLINE_CELLS + i;
			}
		}
	}
	for (int k = 0; k < OUTLINE_CELLS * OUTLINE_CELLS; k++)
	{
		outline->cells[k] = outline->cells[k] != 2 ? 1 : 0;
	}
	SDL_free(stack);
	return true;
}

static void mark_disc(low_t *low, float x, float z, float radius)
{
	int reach = (int)(radius / SOLID_CELL_METERS) + 1;
	int middle_i = (int)(x / SOLID_CELL_METERS);
	int middle_j = (int)(z / SOLID_CELL_METERS);

	for (int j = middle_j - reach; j <= middle_j + reach; j++)
	{
		for (int i = middle_i - reach; i <= middle_i + reach; i++)
		{
			float off_x = ((float)i + 0.5f) * SOLID_CELL_METERS - x;
			float off_z = ((float)j + 0.5f) * SOLID_CELL_METERS - z;

			if (off_x * off_x + off_z * off_z < radius * radius)
			{
				mark_solid(low, i, j);
			}
		}
	}
	mark_solid(low, middle_i, middle_j);
}

static void mark_instance(low_t *low, const object_instance_t *instance, bool tree)
{
	const objects_t *objects = low->place.objects;
	const object_model_t *model = &objects->models[objects->types.types[instance->type].model];
	outline_t *outline = &low->outlines[instance->type];
	float cosine = SDL_cosf(instance->yaw_radians);
	float sine = SDL_sinf(instance->yaw_radians);
	float reach = model->horizontal_radius * instance->scale;

	if (tree)
	{
		if (outline->foot < 0.0f)
		{
			outline->foot = place_foot_radius(objects, instance->type);
		}
		mark_disc(low, instance->x, instance->z, outline->foot * instance->scale + 0.1f);
		return;
	}
	// (a pebble, or one whose triangles are not there)
	if (reach < 0.6f || model->collision_positions == NULL || model->collision_index_count <= 0)
	{
		mark_disc(low, instance->x, instance->z, 0.8f * reach);
		return;
	}
	if (outline->cells == NULL && !make_outline(model, outline))
	{
		low->no_memory = true;
		return;
	}
	for (int j = (int)((instance->z - reach) / SOLID_CELL_METERS); j <= (int)((instance->z + reach) / SOLID_CELL_METERS); j++)
	{
		for (int i = (int)((instance->x - reach) / SOLID_CELL_METERS); i <= (int)((instance->x + reach) / SOLID_CELL_METERS); i++)
		{
			float off_x = (((float)i + 0.5f) * SOLID_CELL_METERS - instance->x) / instance->scale;
			float off_z = (((float)j + 0.5f) * SOLID_CELL_METERS - instance->z) / instance->scale;
			int u = (int)SDL_floorf((off_x * cosine - off_z * sine - outline->first_x) / outline->cell_meters);
			int v = (int)SDL_floorf((off_x * sine + off_z * cosine - outline->first_z) / outline->cell_meters);

			if (u >= 0 && v >= 0 && u < OUTLINE_CELLS && v < OUTLINE_CELLS && outline->cells[v * OUTLINE_CELLS + u] != 0)
			{
				mark_solid(low, i, j);
			}
		}
	}
}

// --- What sort of place -------------------------------------------------------------

// The crowns, what is solid, and how much of the land about has woods
static bool look_at_map(low_t *low)
{
	place_t *place = &low->place;
	const objects_t *objects = place->objects;
	int size = place->field_size;
	size_t cell_count = (size_t)size * (size_t)size;
	int rocks = object_types_find_category(&objects->types, "rocks");
	int *sums = SDL_calloc((size_t)(size + 1) * (size_t)(size + 1), sizeof(int));

	low->solid_size = (int)(place->map_meters / SOLID_CELL_METERS);
	low->solid = SDL_calloc(((size_t)low->solid_size * (size_t)low->solid_size >> 3) + 1, 1);
	low->outlines = SDL_calloc((size_t)SDL_max(objects->types.type_count, 1), sizeof(outline_t));
	low->crowns = SDL_calloc(cell_count, 1);
	low->woods = SDL_calloc(cell_count, sizeof(float));
	low->first = SDL_malloc(cell_count * sizeof(int));
	if (sums == NULL || low->solid == NULL || low->outlines == NULL || low->crowns == NULL || low->woods == NULL || low->first == NULL)
	{
		SDL_free(sums);
		return false;
	}
	for (size_t i = 0; i < cell_count; i++)
	{
		low->first[i] = -1;
	}
	for (int t = 0; t < objects->types.type_count; t++)
	{
		low->outlines[t].foot = -1.0f;
	}
	for (int n = 0; n < objects->instance_count; n++)
	{
		const object_instance_t *instance = &objects->instances[n];
		const object_type_t *type = &objects->types.types[instance->type];
		bool tree = place->tree_category >= 0 && type->category == place->tree_category;
		bool rock = (rocks >= 0 && type->category == rocks) || (place->wood_category >= 0 && type->category == place->wood_category);

		if (type->model < 0 || (!tree && !rock))
		{
			for (int k = 0; k < SHRUB_KINDS && type->model >= 0 && place->bush_category >= 0 && type->category == place->bush_category; k++)
			{
				if (SDL_strcmp(type->name, shrub_kinds[k].name) == 0)
				{
					mark_disc(low, instance->x, instance->z, SHRUB_SOLID_SHARE * objects->models[type->model].horizontal_radius * instance->scale);
				}
			}
			continue;
		}
		mark_instance(low, instance, tree);
		if (tree)
		{
			float crown = 0.85f * objects->models[type->model].horizontal_radius * instance->scale;
			uint8_t what = is_conifer(type->name) ? 2 : 1;

			for (int j = SDL_max((int)((instance->z - crown) / FIELD_CELL_METERS), 0); j <= SDL_min((int)((instance->z + crown) / FIELD_CELL_METERS), size - 1); j++)
			{
				for (int i = SDL_max((int)((instance->x - crown) / FIELD_CELL_METERS), 0); i <= SDL_min((int)((instance->x + crown) / FIELD_CELL_METERS), size - 1); i++)
				{
					float off_x = ((float)i + 0.5f) * FIELD_CELL_METERS - instance->x;
					float off_z = ((float)j + 0.5f) * FIELD_CELL_METERS - instance->z;

					if (off_x * off_x + off_z * off_z < crown * crown || crown < FIELD_CELL_METERS)
					{
						low->crowns[j * size + i] = what;
					}
				}
			}
		}
	}
	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			sums[(j + 1) * (size + 1) + i + 1] = (low->crowns[j * size + i] != 0 ? 1 : 0) + sums[j * (size + 1) + i + 1] + sums[(j + 1) * (size + 1) + i]
				- sums[j * (size + 1) + i];
		}
	}
	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			int low_i = SDL_max(i - WOODS_CELLS, 0);
			int low_j = SDL_max(j - WOODS_CELLS, 0);
			int high_i = SDL_min(i + WOODS_CELLS + 1, size);
			int high_j = SDL_min(j + WOODS_CELLS + 1, size);

			low->woods[j * size + i] = (float)(sums[high_j * (size + 1) + high_i] - sums[low_j * (size + 1) + high_i] - sums[high_j * (size + 1) + low_i]
				+ sums[low_j * (size + 1) + low_i]) / (float)((high_i - low_i) * (high_j - low_j));
		}
	}
	SDL_free(sums);
	return !low->no_memory;
}

// PLACE_SORTS: nothing grows there
static place_sort_t sort_at(const low_t *low, float x, float z)
{
	const place_t *place = &low->place;
	int cell = coarse_cell(place, x, z);

	switch (soil_at(place->terrain, x, z))
	{
	case SOIL_SAND:
		return PLACE_SAND;
	case SOIL_ARID:
		return PLACE_ARID;
	case SOIL_CLAY:
		// (the dry grass the ground grows there itself: as its border)
		if (scatter_test_steppe(x, z) > 0.4f)
		{
			return PLACE_CLAY_EDGE;
		}
		for (int k = 0; k < 8; k++)
		{
			float angle = (float)k * SDL_PI_F / 4.0f;
			float out = (k & 1) != 0 ? CLAY_EDGE_METERS : 0.6f * CLAY_EDGE_METERS;

			if (soil_at(place->terrain, x + SDL_cosf(angle) * out, z + SDL_sinf(angle) * out) == SOIL_EARTH)
			{
				return PLACE_CLAY_EDGE;
			}
		}
		return PLACE_CLAY;
	case SOIL_EARTH:
		break;
	default:
		return PLACE_SORTS;
	}
	if (low->crowns[cell] != 0 && low->woods[cell] > BY_WOODS)
	{
		return low->crowns[cell] == 2 ? PLACE_NEEDLES : PLACE_LEAFY;
	}
	return low->woods[cell] > BY_WOODS ? PLACE_EDGE : PLACE_MEADOW;
}

// Whether a thing so wide may stand or lie there
static bool is_free(const low_t *low, float x, float z, float radius)
{
	const place_t *place = &low->place;

	return on_map(place, x, z) && !place_any_taken(place, x, z, 0.3f, 1) && !is_solid(low, x, z)
		&& !is_solid(low, x - radius, z) && !is_solid(low, x + radius, z) && !is_solid(low, x, z - radius) && !is_solid(low, x, z + radius);
}

static bool has_room(const low_t *low, float x, float z, float room)
{
	const place_t *place = &low->place;
	int middle_i = (int)(x / FIELD_CELL_METERS);
	int middle_j = (int)(z / FIELD_CELL_METERS);

	for (int j = SDL_max(middle_j - 1, 0); j <= SDL_min(middle_j + 1, place->field_size - 1); j++)
	{
		for (int i = SDL_max(middle_i - 1, 0); i <= SDL_min(middle_i + 1, place->field_size - 1); i++)
		{
			for (int n = low->first[j * place->field_size + i]; n >= 0; n = low->plants[n].next)
			{
				const low_plant_t *other = &low->plants[n];
				float apart = 0.8f * (room + other->room);

				if ((other->x - x) * (other->x - x) + (other->z - z) * (other->z - z) < apart * apart)
				{
					return false;
				}
			}
		}
	}
	return true;
}

static bool take_room(low_t *low, float x, float z, float room)
{
	int cell = coarse_cell(&low->place, x, z);

	if (low->count == low->capacity)
	{
		int capacity = SDL_max(low->capacity * 2, 65536);
		low_plant_t *plants = SDL_realloc(low->plants, sizeof(low_plant_t) * (size_t)capacity);

		if (plants == NULL)
		{
			low->no_memory = true;
			return false;
		}
		low->plants = plants;
		low->capacity = capacity;
	}
	low->plants[low->count] = (low_plant_t){ x, z, room, low->first[cell] };
	low->first[cell] = low->count++;
	return true;
}

static bool add_plant(low_t *low, int kind, float x, float z)
{
	place_t *place = &low->place;
	random_t *random = &place->random;
	const object_type_t *type;
	float scale;
	float room;

	if (kind < 0 || low->types[kind] < 0)
	{
		return false;
	}
	type = &place->objects->types.types[low->types[kind]];
	scale = mix_float(type->scale_minimum, type->scale_maximum, random_range(random, 0.0f, 1.0f)) * random_range(random, 1.0f - SIZE_MORE, 1.0f + SIZE_MORE);
	// (low plants grow into one another: half of what they reach)
	room = SDL_clamp(0.5f * low->rooms[kind] * scale, 0.06f, 1.6f);
	return is_free(low, x, z, 0.5f * room) && has_room(low, x, z, room) && take_room(low, x, z, room)
		&& objects_add(place->objects, place->terrain, low->types[kind], x, z, random_range(random, 0.0f, 2.0f * SDL_PI_F), scale, 0);
}

static int find_kind(const low_t *low, const char *name)
{
	for (int k = 0; k < PLANT_KINDS; k++)
	{
		if (SDL_strcmp(plant_kinds[k].name, name) == 0)
		{
			return low->types[k] >= 0 ? k : -1;
		}
	}
	return -1;
}

// A kind for a patch there: by its weight for the place, and more of it in
// its own parts of the map
static int pick_kind(low_t *low, place_sort_t sort, float x, float z)
{
	float weights[PLANT_KINDS];
	float all = 0.0f;
	float pick;

	for (int k = 0; k < PLANT_KINDS; k++)
	{
		weights[k] = 0.0f;
		if (low->types[k] >= 0 && plant_kinds[k].weights[sort] > 0.0f)
		{
			float own = 0.5f + 0.5f * noise_simplex(&low->place.noise, x / KIND_METERS + 37.0f * (float)k, z / KIND_METERS - 19.0f * (float)k);

			weights[k] = plant_kinds[k].weights[sort] * (0.06f + 2.5f * own * own * own);
			all += weights[k];
		}
	}
	pick = random_range(&low->place.random, 0.0f, all);
	for (int k = 0; k < PLANT_KINDS; k++)
	{
		if (weights[k] > 0.0f)
		{
			pick -= weights[k];
			if (pick <= 0.0f)
			{
				return k;
			}
		}
	}
	return -1;
}

// A spot of a patch: thick in the middle, thin outwards
static void spot_about(random_t *random, float x, float z, float wide, float *spot_x, float *spot_z)
{
	float angle = random_range(random, 0.0f, 2.0f * SDL_PI_F);
	float out = wide * random_range(random, 0.0f, 1.0f);

	*spot_x = x + SDL_cosf(angle) * out;
	*spot_z = z + SDL_sinf(angle) * out;
}

static void grow_patch(low_t *low, int cell, place_plants_result_t *result)
{
	place_t *place = &low->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);
	place_sort_t sort = on_map(place, x, z) ? sort_at(low, x, z) : PLACE_SORTS;
	float thick = 0.5f + 0.5f * noise_fbm(&place->noise, x / THICK_METERS, z / THICK_METERS, 2, 0.5f);
	float chance;
	int kind;
	int many;
	bool high = false;

	if (sort == PLACE_SORTS)
	{
		return;
	}
	chance = patch_chances[sort] * (sort == PLACE_CLAY ? SDL_max(thick - CLAY_BARE, 0.0f) * 7.0f : 0.3f + 1.4f * thick);
	if (random_range(random, 0.0f, 1.0f) > chance)
	{
		return;
	}
	if (sort == PLACE_MEADOW || sort == PLACE_EDGE)
	{
		float lowest;

		place_ring_about(place, x, z, HEIGHTS_METERS, &lowest);
		if (place_field_at(place, x, z) - lowest > HEIGHTS_FALL)
		{
			if (random_range(random, 0.0f, 1.0f) * patch_chances[sort] > patch_chances[PLACE_HEIGHTS])
			{
				return;
			}
			sort = PLACE_HEIGHTS;
			high = true;
		}
	}
	kind = pick_kind(low, sort, x, z);
	if (kind < 0)
	{
		return;
	}
	many = plant_kinds[kind].least + (int)random_range(random, 0.0f, (float)(plant_kinds[kind].most - plant_kinds[kind].least) + 0.99f);
	for (int n = 0; n < many; n++)
	{
		float spot_x;
		float spot_z;
		place_sort_t there;

		spot_about(random, x, z, plant_kinds[kind].wide, &spot_x, &spot_z);
		if (!on_map(place, spot_x, spot_z))
		{
			continue;
		}
		there = sort_at(low, spot_x, spot_z);
		if (high && (there == PLACE_MEADOW || there == PLACE_EDGE))
		{
			there = PLACE_HEIGHTS;
		}
		if (there == PLACE_SORTS || plant_kinds[kind].weights[there] <= 0.0f || water_depth_at(place, spot_x, spot_z) > 0.03f
			|| slope_at(place, spot_x, spot_z) > SLOPE_MOST || !add_plant(low, kind, spot_x, spot_z))
		{
			continue;
		}
		result->added[sort]++;
		// A bush alone on the clay has weeds about its foot
		if (sort == PLACE_CLAY && SDL_strncmp(plant_kinds[kind].name, "bush", 4) == 0)
		{
			static const char *const court[] = { "thistle", "mugwort", "bunchgrass", "plantain", "chicory", "bunchgrass" };
			int weeds = COURT_LEAST + (int)random_range(random, 0.0f, (float)(COURT_MOST - COURT_LEAST) + 0.99f);

			for (int w = 0; w < weeds; w++)
			{
				float weed_x;
				float weed_z;

				spot_about(random, spot_x, spot_z, COURT_METERS, &weed_x, &weed_z);
				result->added[sort] += add_plant(low, find_kind(low, court[SDL_min((int)random_range(random, 0.0f, 6.0f), 5)]), weed_x, weed_z) ? 1 : 0;
			}
		}
	}
}

// Reeds in the water's edge, sedges and flowers that want it moist above;
// water lilies on what is a lake
static void grow_by_water(low_t *low, int cell, place_plants_result_t *result)
{
	static const char *const wet[] = { "reed", "reed", "cattail", "cattail_patch", "yellow_flag" };
	static const char *const moist[] = { "sedge", "sedge", "horsetail", "marsh_marigold", "yellow_flag", "valerian", "tall_grass_1" };
	place_t *place = &low->place;
	random_t *random = &place->random;
	float middle_x = ((float)(cell % place->field_size) + 0.5f) * FIELD_CELL_METERS;
	float middle_z = ((float)(cell / place->field_size) + 0.5f) * FIELD_CELL_METERS;
	float patch;
	float deep;

	if (!on_map(place, middle_x, middle_z) || !place_any_water(place, middle_x, middle_z, 5.0f))
	{
		return;
	}
	patch = 0.45f + 0.9f * noise_simplex(&place->noise, middle_x / 17.0f, middle_z / 17.0f + 90.0f);
	deep = water_depth_at(place, middle_x, middle_z);
	for (int n = 0; n < SHORE_TRIES; n++)
	{
		float x = place_random_spot(random, cell % place->field_size);
		float z = place_random_spot(random, cell / place->field_size);
		float depth = water_depth_at(place, x, z);

		if (!on_map(place, x, z) || soil_at(place->terrain, x, z) == SOIL_ROCK || depth > 0.45f || slope_at(place, x, z) > 1.2f
			|| random_range(random, 0.0f, 1.0f) > patch)
		{
			continue;
		}
		if (depth > 0.03f || place_any_water(place, x, z, 0.6f))
		{
			result->shore += add_plant(low, find_kind(low, wet[SDL_min((int)random_range(random, 0.0f, 5.0f), 4)]), x, z) ? 1 : 0;
		}
		else if (place_any_water(place, x, z, SHORE_METERS))
		{
			result->shore += add_plant(low, find_kind(low, moist[SDL_min((int)random_range(random, 0.0f, 7.0f), 6)]), x, z) ? 1 : 0;
		}
	}
	if (deep > LILY_SHALLOWEST && deep < LILY_DEEPEST && random_range(random, 0.0f, 1.0f) < LILY_CHANCE * 2.0f * SDL_max(patch, 0.0f))
	{
		int kind = find_kind(low, random_range(random, 0.0f, 1.0f) < 0.8f ? "water_lily" : "lotus");
		int many = 3 + (int)random_range(random, 0.0f, 5.0f);

		for (int k = 0; k < 8; k++)
		{
			float angle = (float)k * SDL_PI_F / 4.0f;

			if (water_depth_at(place, middle_x + SDL_cosf(angle) * LILY_SHORE_METERS, middle_z + SDL_sinf(angle) * LILY_SHORE_METERS) < 0.2f)
			{
				return;
			}
		}
		for (int n = 0; n < many; n++)
		{
			float x;
			float z;

			spot_about(random, middle_x, middle_z, 4.0f, &x, &z);
			deep = water_depth_at(place, x, z);
			result->lilies += deep > 0.6f * LILY_SHALLOWEST && deep < LILY_DEEPEST && add_plant(low, kind, x, z) ? 1 : 0;
		}
	}
}

// Weeds and a bush where a big rock meets the ground: from outside in, till
// the rock
static void grow_at_rocks(low_t *low, place_plants_result_t *result)
{
	static const char *const grassy[] = { "fern1", "fern2", "tall_grass_1", "tall_grass_2", "tall_grass_3", "nettle", "bush1", "mugwort" };
	static const char *const bare[] = { "bunchgrass", "bunchgrass", "thistle", "mullein", "mugwort", "bush1" };
	static const char *const arid[] = { "bunchgrass", "sagebrush", "dead_shrub", "agave", "opuntia", "barrel_cactus" };
	place_t *place = &low->place;
	random_t *random = &place->random;
	const objects_t *objects = place->objects;
	int rocks = object_types_find_category(&objects->types, "rocks");
	int count = objects->instance_count;

	for (int n = 0; n < count && rocks >= 0; n++)
	{
		const object_type_t *type = &objects->types.types[objects->instances[n].type];
		float x = objects->instances[n].x;
		float z = objects->instances[n].z;
		float reach;
		int many;

		if (type->category != rocks || type->model < 0)
		{
			continue;
		}
		reach = objects->models[type->model].horizontal_radius * objects->instances[n].scale;
		many = (int)(2.0f * SDL_PI_F * reach * FOOT_SHARE / FOOT_EVERY_METERS);
		if (reach < FOOT_ROCK_METERS)
		{
			continue;
		}
		for (int k = 0; k < many; k++)
		{
			float angle = random_range(random, 0.0f, 2.0f * SDL_PI_F);
			float way_x = SDL_cosf(angle);
			float way_z = SDL_sinf(angle);
			float out = reach + 1.0f;
			const char *name;
			place_sort_t sort;

			while (out > 0.3f * reach && !is_solid(low, x + way_x * out, z + way_z * out))
			{
				out -= 0.25f;
			}
			if (out <= 0.3f * reach)
			{
				continue;
			}
			out += random_range(random, 0.45f, 0.95f);
			if (!on_map(place, x + way_x * out, z + way_z * out) || water_depth_at(place, x + way_x * out, z + way_z * out) > 0.03f
				|| slope_at(place, x + way_x * out, z + way_z * out) > SLOPE_MOST)
			{
				continue;
			}
			sort = sort_at(low, x + way_x * out, z + way_z * out);
			if (sort == PLACE_SORTS)
			{
				continue;
			}
			name = sort == PLACE_SAND || sort == PLACE_ARID ? arid[SDL_min((int)random_range(random, 0.0f, 6.0f), 5)]
				: sort == PLACE_CLAY || sort == PLACE_CLAY_EDGE ? bare[SDL_min((int)random_range(random, 0.0f, 6.0f), 5)]
				: grassy[SDL_min((int)random_range(random, 0.0f, 8.0f), 7)];
			result->feet += add_plant(low, find_kind(low, name), x + way_x * out, z + way_z * out) ? 1 : 0;
		}
	}
}

// --- Both pieces ------------------------------------------------------------------

static void low_free(low_t *low)
{
	if (low->outlines != NULL)
	{
		for (int t = 0; t < low->place.objects->types.type_count; t++)
		{
			SDL_free(low->outlines[t].cells);
		}
	}
	SDL_free(low->outlines);
	SDL_free(low->solid);
	SDL_free(low->crowns);
	SDL_free(low->woods);
	SDL_free(low->plants);
	SDL_free(low->first);
	SDL_free(low->place.field);
	SDL_free(low->place.taken);
}

static bool shuffled_cells(place_t *place, int **cells_out)
{
	int count = place->field_size * place->field_size;
	int *cells = SDL_malloc((size_t)count * sizeof(int));

	*cells_out = cells;
	if (cells == NULL)
	{
		return false;
	}
	for (int n = 0; n < count; n++)
	{
		cells[n] = n;
	}
	for (int n = count - 1; n > 0; n--)
	{
		int other = SDL_min((int)random_range(&place->random, 0.0f, (float)(n + 1)), n);
		int kept = cells[n];

		cells[n] = cells[other];
		cells[other] = kept;
	}
	return true;
}

bool place_plants(objects_t *objects, terrain_t *terrain, const water_t *water, place_plants_result_t *result)
{
	low_t low;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int *cells = NULL;
	bool ok = remove != NULL;

	SDL_zerop(result);
	SDL_zero(low);
	place_start(&low.place, objects, terrain, water, 0x91A27ull);
	for (int k = 0; k < PLANT_KINDS; k++)
	{
		low.types[k] = object_types_find(&objects->types, plant_kinds[k].name);
		for (int n = 0; n < objects->instance_count && ok && low.types[k] >= 0; n++)
		{
			// (a garden's own stay: they are a layout's)
			if (objects->instances[n].type == low.types[k] && objects->instances[n].group == 0)
			{
				remove[n] = 1;
			}
		}
		if (low.types[k] >= 0 && !objects_need_type(objects, low.types[k]))
		{
			low.types[k] = -1;
			result->no_models++;
		}
		low.rooms[k] = low.types[k] >= 0 ? objects->models[objects->types.types[low.types[k]].model].horizontal_radius : 0.0f;
	}
	if (ok)
	{
		result->removed = objects_remove_flagged(objects, remove);
	}
	ok = ok && place_make_field(&low.place);
	if (ok)
	{
		place_mark_built(&low.place);
		ok = look_at_map(&low) && shuffled_cells(&low.place, &cells);
	}
	if (ok)
	{
		int count = low.place.field_size * low.place.field_size;

		grow_at_rocks(&low, result);
		for (int n = 0; n < count; n++)
		{
			grow_by_water(&low, cells[n], result);
		}
		for (int n = 0; n < count; n++)
		{
			grow_patch(&low, cells[n], result);
		}
		objects_sort(objects);
	}
	ok = ok && !low.no_memory;
	SDL_free(cells);
	SDL_free(remove);
	low_free(&low);
	return ok;
}

// A piece of dead wood there, lying with the ground (a stump: sunk into it)
static bool add_wood(low_t *low, const int *types, int count, float x, float z, bool lies)
{
	place_t *place = &low->place;
	random_t *random = &place->random;
	objects_t *objects = place->objects;
	const object_type_t *type;
	const object_model_t *model;
	object_instance_t *instance;
	int which;
	float scale;
	float reach;
	float half;
	float fall_x;
	float fall_z;
	float fall;

	if (count == 0)
	{
		return false;
	}
	which = types[SDL_min((int)random_range(random, 0.0f, (float)count), count - 1)];
	if (!objects_need_type(objects, which))
	{
		return false;
	}
	type = &objects->types.types[which];
	model = &objects->models[type->model];
	scale = mix_float(type->scale_minimum, type->scale_maximum, random_range(random, 0.0f, 1.0f)) * random_range(random, 0.9f, 1.1f);
	reach = model->horizontal_radius * scale;
	if (!is_free(low, x, z, 0.3f * reach) || !is_free(low, x, z, 0.8f * reach) || slope_at(place, x, z) > 0.45f || !has_room(low, x, z, 0.5f * reach)
		|| !take_room(low, x, z, 0.5f * reach))
	{
		return false;
	}
	if (!lies)
	{
		return objects_add_lifted(objects, place->terrain, which, x, z, random_range(random, 0.0f, 2.0f * SDL_PI_F), scale, 0,
			place_sink(place->terrain, x, z, place_foot_radius(objects, which) * scale));
	}
	half = SDL_clamp(reach, 0.5f, 3.0f);
	fall_x = (terrain_sample_height_meters(place->terrain, x - half, z) - terrain_sample_height_meters(place->terrain, x + half, z)) / (2.0f * half);
	fall_z = (terrain_sample_height_meters(place->terrain, x, z - half) - terrain_sample_height_meters(place->terrain, x, z + half)) / (2.0f * half);
	fall = SDL_sqrtf(fall_x * fall_x + fall_z * fall_z);
	if (!objects_add(objects, place->terrain, which, x, z, random_range(random, 0.0f, 2.0f * SDL_PI_F), scale, 0))
	{
		return false;
	}
	instance = &objects->instances[objects->instance_count - 1];
	instance->flatten = SDL_atanf(fall) / FLATTEN_RADIANS;
	instance->flatten_yaw = SDL_atan2f(fall_x, fall_z);
	objects_update_rotation(instance);
	objects_touch(objects, objects->instance_count - 1);
	return true;
}

bool place_wood(objects_t *objects, terrain_t *terrain, const water_t *water, place_wood_result_t *result)
{
	low_t low;
	place_t *place = &low.place;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int *types[3] = { NULL, NULL, NULL };
	int counts[3] = { 0, 0, 0 };
	int *cells = NULL;
	bool ok = remove != NULL;

	SDL_zerop(result);
	SDL_zero(low);
	place_start(place, objects, terrain, water, 0x10665ull);
	// Logs, stumps, branches, by their names
	for (int k = 0; k < 3; k++)
	{
		types[k] = SDL_malloc((size_t)SDL_max(objects->types.type_count, 1) * sizeof(int));
		ok = ok && types[k] != NULL;
	}
	for (int t = 0; t < objects->types.type_count && ok; t++)
	{
		const object_type_t *type = &objects->types.types[t];

		if (place->wood_category >= 0 && type->category == place->wood_category && !type->procedural && type->module_type < 0)
		{
			int sort = SDL_strstr(type->name, "stump") != NULL ? 1 : SDL_strstr(type->name, "branch") != NULL ? 2 : 0;

			types[sort][counts[sort]++] = t;
		}
	}
	for (int n = 0; n < objects->instance_count && ok; n++)
	{
		remove[n] = objects->instances[n].group == 0 && place->wood_category >= 0
			&& objects->types.types[objects->instances[n].type].category == place->wood_category ? 1 : 0;
	}
	if (ok)
	{
		result->removed = objects_remove_flagged(objects, remove);
	}
	ok = ok && place_make_field(place);
	if (ok)
	{
		place_mark_built(place);
		ok = look_at_map(&low) && shuffled_cells(place, &cells);
	}
	for (int n = 0; ok && n < place->field_size * place->field_size; n++)
	{
		random_t *random = &place->random;
		int cell = cells[n];
		float x = place_random_spot(random, cell % place->field_size);
		float z = place_random_spot(random, cell / place->field_size);
		place_sort_t sort = on_map(place, x, z) ? sort_at(&low, x, z) : PLACE_SORTS;
		float share = sort == PLACE_LEAFY || sort == PLACE_NEEDLES ? 1.0f : sort == PLACE_EDGE ? WOOD_EDGE_SHARE
			: sort == PLACE_CLAY || sort == PLACE_CLAY_EDGE ? WOOD_CLAY_SHARE : 0.0f;

		if (sort == PLACE_SORTS || water_depth_at(place, x, z) > 0.03f)
		{
			continue;
		}
		if (random_range(random, 0.0f, 1.0f) < WASHED_UP_CHANCE && place_any_water(place, x, z, 1.5f))
		{
			result->by_water += add_wood(&low, types[2], counts[2], x, z, true) ? 1 : 0;
			continue;
		}
		if (random_range(random, 0.0f, 1.0f) < LOG_CHANCE * share)
		{
			result->logs += add_wood(&low, types[0], counts[0], x, z, true) ? 1 : 0;
		}
		else if (random_range(random, 0.0f, 1.0f) < STUMP_CHANCE * share)
		{
			result->stumps += add_wood(&low, types[1], counts[1], x, z, false) ? 1 : 0;
		}
		else if (random_range(random, 0.0f, 1.0f) < BRANCHES_CHANCE * share)
		{
			int many = 1 + (int)random_range(random, 0.0f, 2.99f);

			for (int k = 0; k < many; k++)
			{
				float spot_x;
				float spot_z;

				spot_about(random, x, z, 3.0f, &spot_x, &spot_z);
				result->branches += on_map(place, spot_x, spot_z) && water_depth_at(place, spot_x, spot_z) <= 0.03f
					&& add_wood(&low, types[2], counts[2], spot_x, spot_z, true) ? 1 : 0;
			}
		}
	}
	if (ok)
	{
		objects_sort(objects);
	}
	ok = ok && !low.no_memory;
	for (int k = 0; k < 3; k++)
	{
		SDL_free(types[k]);
	}
	SDL_free(cells);
	SDL_free(remove);
	low_free(&low);
	return ok;
}

// --- The shrubs -------------------------------------------------------------------

// Their own types, how far they reach, how wide their wood is at its foot
typedef struct
{
	int types[SHRUB_KINDS];        // -1: not there
	float reach[SHRUB_KINDS];
	float foot[SHRUB_KINDS];
} shrubs_t;

static int pick_shrub(random_t *random, const shrubs_t *shrubs, place_sort_t sort)
{
	float all = 0.0f;
	float pick;
	int last = -1;

	for (int k = 0; k < SHRUB_KINDS; k++)
	{
		all += shrubs->types[k] >= 0 ? shrub_kinds[k].weights[sort] : 0.0f;
	}
	pick = random_range(random, 0.0f, all);
	for (int k = 0; k < SHRUB_KINDS; k++)
	{
		if (shrubs->types[k] >= 0 && shrub_kinds[k].weights[sort] > 0.0f)
		{
			last = k;
			pick -= shrub_kinds[k].weights[sort];
			if (pick <= 0.0f)
			{
				break;
			}
		}
	}
	return last;
}

// How near the next crown is, looked for so far round (coarse cells)
static float crown_away(const low_t *low, float x, float z, float most)
{
	const place_t *place = &low->place;
	int middle_i = (int)(x / FIELD_CELL_METERS);
	int middle_j = (int)(z / FIELD_CELL_METERS);
	int reach = (int)(most / FIELD_CELL_METERS) + 1;
	float nearest = 1e9f;

	for (int j = SDL_max(middle_j - reach, 0); j <= SDL_min(middle_j + reach, place->field_size - 1); j++)
	{
		for (int i = SDL_max(middle_i - reach, 0); i <= SDL_min(middle_i + reach, place->field_size - 1); i++)
		{
			if (low->crowns[j * place->field_size + i] != 0)
			{
				float off_x = ((float)i + 0.5f) * FIELD_CELL_METERS - x;
				float off_z = ((float)j + 0.5f) * FIELD_CELL_METERS - z;

				nearest = SDL_min(nearest, off_x * off_x + off_z * off_z);
			}
		}
	}
	return SDL_sqrtf(nearest);
}

// size: 0 the smallest of its kind .. 1 the biggest
static bool add_shrub(low_t *low, const shrubs_t *shrubs, int kind, float x, float z, float size)
{
	place_t *place = &low->place;
	random_t *random = &place->random;
	const object_type_t *type;
	float scale;
	float room;
	uint8_t soil;

	if (kind < 0 || !on_map(place, x, z))
	{
		return false;
	}
	type = &place->objects->types.types[shrubs->types[kind]];
	scale = mix_float(type->scale_minimum, type->scale_maximum, SDL_clamp(size, 0.0f, 1.0f)) * random_range(random, 1.0f - SIZE_MORE, 1.0f + SIZE_MORE);
	room = SDL_clamp(SHRUB_ROOM_SHARE * shrubs->reach[kind] * scale, 0.3f, SHRUB_ROOM_MOST);
	soil = soil_at(place->terrain, x, z);
	return (soil == SOIL_EARTH || soil == SOIL_CLAY) && slope_at(place, x, z) < SHRUB_SLOPE_MOST && !place_any_water(place, x, z, 1.5f)
		// (its branches too off what was built, off the roads)
		&& !place_any_taken(place, x, z, SHRUB_CLEAR_SHARE * shrubs->reach[kind] * scale, 1)
		&& is_free(low, x, z, room) && has_room(low, x, z, room) && take_room(low, x, z, room)
		&& objects_add_lifted(place->objects, place->terrain, shrubs->types[kind], x, z, random_range(random, 0.0f, 2.0f * SDL_PI_F), scale, 0,
			place_sink(place->terrain, x, z, shrubs->foot[kind] * scale));
}

static void grow_belt(low_t *low, const shrubs_t *shrubs, int cell, place_shrubs_result_t *result)
{
	place_t *place = &low->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);
	float away;

	if (random_range(random, 0.0f, 1.0f) > BELT_CHANCE || low->crowns[cell] != 0 || low->woods[cell] < BY_WOODS || low->woods[cell] > BELT_WOODS_MOST
		|| soil_at(place->terrain, x, z) != SOIL_EARTH
		|| noise_simplex(&place->noise, x / BELT_GAP_METERS + 11.0f, z / BELT_GAP_METERS - 43.0f) < BELT_FROM)
	{
		return;
	}
	away = crown_away(low, x, z, BELT_METERS);
	if (away > BELT_METERS)
	{
		return;
	}
	// (the smaller the farther out: the wood comes down to the grass)
	result->belts += add_shrub(low, shrubs, pick_shrub(random, shrubs, PLACE_EDGE), x, z,
		1.0f - 0.9f * smooth_between(2.5f, BELT_METERS, away) * random_range(random, 0.6f, 1.0f)) ? 1 : 0;
}

static void grow_thicket(low_t *low, const shrubs_t *shrubs, int cell, place_shrubs_result_t *result)
{
	place_t *place = &low->place;
	random_t *random = &place->random;
	float x = place_random_spot(random, cell % place->field_size);
	float z = place_random_spot(random, cell / place->field_size);
	float drawn = random_range(random, 0.0f, 1.0f);
	float chance = THICKET_CHANCE;
	place_sort_t sort;
	float lowest;
	float wide;
	float longer;
	float turn;
	int own;
	int many;
	int grown = 0;

	// (the cheap questions first)
	if (drawn > THICKET_CHANCE * THICKET_HEIGHTS_SHARE || !on_map(place, x, z))
	{
		return;
	}
	sort = sort_at(low, x, z);
	if (sort != PLACE_MEADOW && sort != PLACE_CLAY_EDGE)
	{
		return;
	}
	chance *= smooth_between(THICKET_FROM, THICKET_TO, noise_simplex(&place->noise, x / THICKET_LAND_METERS - 80.0f, z / THICKET_LAND_METERS + 25.0f));
	place_ring_about(place, x, z, HEIGHTS_METERS, &lowest);
	if (place_field_at(place, x, z) - lowest > HEIGHTS_FALL)
	{
		sort = PLACE_HEIGHTS;
	}
	chance *= sort == PLACE_CLAY_EDGE ? THICKET_CLAY_SHARE : (sort == PLACE_HEIGHTS ? THICKET_HEIGHTS_SHARE : 1.0f);
	own = drawn < chance ? pick_shrub(random, shrubs, sort) : -1;
	if (own < 0)
	{
		return;
	}
	// (most of them small)
	wide = random_range(random, 0.0f, 1.0f);
	wide = mix_float(THICKET_LEAST_METERS, THICKET_MOST_METERS, wide * wide);
	longer = random_range(random, 1.0f, THICKET_LONGEST);
	turn = random_range(random, 0.0f, 2.0f * SDL_PI_F);
	many = SDL_max((int)(SDL_PI_F * wide * wide * longer / THICKET_SHRUB_AREA), 2);
	// (tries: those without room or off their ground are lost)
	for (int n = 0; n < many * 3 && grown < many; n++)
	{
		float angle = random_range(random, 0.0f, 2.0f * SDL_PI_F);
		float out = n == 0 ? 0.0f : SDL_sqrtf(random_range(random, 0.0f, 1.0f));
		float along = SDL_cosf(angle) * out * wide * longer;
		float across = SDL_sinf(angle) * out * wide;
		float at_x = x + along * SDL_cosf(turn) - across * SDL_sinf(turn);
		float at_z = z + along * SDL_sinf(turn) + across * SDL_cosf(turn);
		int kind = random_range(random, 0.0f, 1.0f) < THICKET_OWN_SHARE ? own : pick_shrub(random, shrubs, sort);

		grown += add_shrub(low, shrubs, kind, at_x, at_z, 1.0f - 0.95f * out * random_range(random, 0.5f, 1.0f)) ? 1 : 0;
	}
	result->in_thickets += grown;
	result->thickets += grown > 0 ? 1 : 0;
}

bool place_shrubs(objects_t *objects, terrain_t *terrain, const water_t *water, place_shrubs_result_t *result)
{
	low_t low;
	shrubs_t shrubs;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int *cells = NULL;
	bool ok = remove != NULL;

	SDL_zerop(result);
	SDL_zero(low);
	SDL_zero(shrubs);
	place_start(&low.place, objects, terrain, water, 0x54B0Bull);
	for (int k = 0; k < SHRUB_KINDS; k++)
	{
		shrubs.types[k] = object_types_find(&objects->types, shrub_kinds[k].name);
		for (int n = 0; n < objects->instance_count && ok && shrubs.types[k] >= 0; n++)
		{
			if (objects->instances[n].type == shrubs.types[k] && objects->instances[n].group == 0)
			{
				remove[n] = 1;
			}
		}
		if (shrubs.types[k] < 0 || !objects_need_type(objects, shrubs.types[k]))
		{
			shrubs.types[k] = -1;
			result->no_models++;
			continue;
		}
		shrubs.reach[k] = objects->models[objects->types.types[shrubs.types[k]].model].horizontal_radius;
		shrubs.foot[k] = place_foot_radius(objects, shrubs.types[k]);
	}
	if (ok)
	{
		result->removed = objects_remove_flagged(objects, remove);
	}
	ok = ok && place_make_field(&low.place);
	if (ok)
	{
		place_mark_built(&low.place);
		ok = look_at_map(&low) && shuffled_cells(&low.place, &cells);
	}
	if (ok && result->no_models < SHRUB_KINDS)
	{
		int count = low.place.field_size * low.place.field_size;

		for (int n = 0; n < count; n++)
		{
			grow_thicket(&low, &shrubs, cells[n], result);
		}
		for (int n = 0; n < count; n++)
		{
			grow_belt(&low, &shrubs, cells[n], result);
		}
		objects_sort(objects);
	}
	ok = ok && !low.no_memory;
	SDL_free(cells);
	SDL_free(remove);
	low_free(&low);
	return ok;
}
