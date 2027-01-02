// The trial of the new scatter. See scatter_test.h.

#include "scatter_test.h"

#include <SDL3/SDL.h>

#include "lights.h"
#include "material_map.h"
#include "math3d.h"
#include "noise_lattice.h"
#include "roads.h"
#include "scatter_ground.h"
#include "scatter_stones.h"

#define KIND_COUNT 21
#define SHAPES_PER_KIND 6
#define LEVEL_COUNT 3
#define SHAPE_COUNT (KIND_COUNT * SHAPES_PER_KIND)
#define DRAW_COUNT (SHAPE_COUNT * LEVEL_COUNT)
#define DRAW_ARGUMENT_WORDS 5              // index count, instances, first index, vertex offset, first instance

// Tiles laid a frame as the eye moves on, one after the other; and when
// many are missing (the start, a jump), side by side
#define TILES_A_FRAME 1
#define TILES_AT_ONCE 32
#define MANY_TILES_MISSING 60
// A tile whose ground changes all the time is laid again no sooner than this
#define TILE_AGAIN_MILLISECONDS 4000
// The room for the tufts shown, a shape's at each level (past it: not drawn)
#define SHOWN_ROOM_0 1500u
#define SHOWN_ROOM_1 7000u
#define SHOWN_ROOM_2 24000u
// A blade's curve is worked out in so many steps at every level
#define CURVE_STEPS 20
// No part of a blade lower than this, but its foot
#define LOWEST_METERS 0.012f
// Levels of detail from these distances; past FULL_METERS they thin out
// (each as much wider as they are fewer: they cover the ground as much)
#define LEVEL_1_METERS 7.0f
#define LEVEL_2_METERS 18.0f
#define FULL_METERS 22.0f
// The share of them that stands nearer than that at most
#define NEAR_SHARE 0.8f
// How far off other ground counts at the grass's sides: it goes on into it
// about so far, thinning
#define EDGE_METERS 1.8f
// The records' packing (scatter_test.comp and .vert have the same)
#define LEAST_SIZE 0.5f
#define SIZE_RANGE 1.1f
#define MOST_HALF_WIDTH_METERS 0.045f
#define SHOWN_WORDS 6
#define MOST_RISE 2.0f
#define CULL_THREADS 64
#define MOST_GROUPS 60000
// The stones looked at for a tile, those that keep the tufts off
#define MOST_STONES 512
// From here to the reach the tufts thin to none; the clumps come in from
// CLUMPS_FROM_METERS to the tufts' reach, and go from CLUMPS_FADE_METERS
// to their own
#define FADE_FROM_METERS 76.0f
#define CLUMPS_FROM_METERS 68.0f
#define CLUMPS_FADE_METERS 220.0f
// (radians, in a gale)
#define GALE_BOW 0.4f

#define MODE_BEGIN 1
#define MODE_CULL 2
#define MODE_END 3

// A tuft as placed: where, then bytes: its size, its turn, its threshold
// (it goes as the share kept falls under it), its shape; the ground's rise
// there along x and z, over MOST_RISE (signed 16 bits each)
typedef struct
{
	float x;
	float y;
	float z;
	uint32_t packed;
	int16_t rise[2];
} tuft_t;

// A square of the ground (of its layer's size), its tufts in a slot of their own of the card's
// buffer (the slots go round as the eye moves on)
struct scatter_tile_t
{
	int32_t x;                             // which: from x times its side on
	int32_t z;
	bool placed;
	bool laid;                             // laid at least once where it is now
	uint32_t ground_revision;              // its ground's when it was laid
	uint64_t again_ticks;                  // when it was last laid again as its ground had changed (0: never)
	float lowest;                          // its tufts' feet
	float highest;
	uint16_t below[257];                   // how many of its tufts have a threshold under this (256: all of them)
};

typedef struct
{
	float center[3];                       // the middle of the blade there
	int8_t normal[4];
	uint8_t color[4];                      // rgb: the root of it, linear; a: how far up the blade
	int8_t side[4];                        // xyz: from the middle to its edge; w: how far, over MOST_HALF_WIDTH_METERS
} tuft_vertex_t;

typedef struct
{
	tuft_vertex_t *vertices;
	uint32_t *indices;
	uint32_t vertex_count;
	uint32_t vertex_capacity;
	uint32_t index_count;
	uint32_t index_capacity;
	bool failed;
} tuft_mesh_t;

typedef struct
{
	int blades;
	int blades_more;                       // up to so many more
	float foot_meters;                     // its foot's radius
	float length_meters;
	float length_more;
	float width_meters;
	float lean_degrees;
	float lean_more;
	float droop;
	float dry_share;
	float broken_share;
	bool folded;                           // two faces to a blade, a keel between them
	int straws;                            // stalks with seeds
} tuft_kind_t;

typedef enum
{
	KIND_FINE = 0,
	KIND_TALL,
	KIND_BROAD,
	KIND_LAID,
	KIND_SHORT,
	// The same five in the dry look, whatever the map's: on the clay, green
	// and straw together
	KIND_STEPPE_FINE,
	KIND_STEPPE_TALL,
	KIND_STEPPE_BROAD,
	KIND_STEPPE_LAID,
	KIND_STEPPE_SHORT,
	// Twigs fallen in the woods, lying on the leaves and the needles: thin
	// forked ones, longer sticks (add_twig, no blades)
	KIND_TWIG_SMALL,
	KIND_TWIG_STICK,
	// The woods' floor's, whatever the map's look: thin dark blades, arching
	// over (scatter_test.comp thins them by the sky they see)
	KIND_SHADE_TALL,
	KIND_SHADE_LOW,
	// An arid ground's own (soils.h's arid), whatever the map's look: dead
	// bunches, far between
	KIND_ARID_BUNCH,
	KIND_ARID_STUB,
	KIND_ARID_FALLEN,
	KIND_CLUMP,                            // far off: one for all the tufts of some two square meters
	KIND_ARID_CLUMP,                       // the same of the arid ground's
	KIND_STEPPE_CLUMP,                     // and of the clay's
	KIND_SHADE_CLUMP                       // and of the woods' floor
} tuft_kind_name_t;

static const tuft_kind_t kinds[KIND_COUNT] =
{
	{ 15, 8, 0.040f, 0.09f, 0.16f, 0.0097f, 4.0f, 30.0f, 0.75f, 0.16f, 0.06f, false, 0 },
	{ 14, 8, 0.050f, 0.24f, 0.32f, 0.0110f, 3.0f, 24.0f, 0.95f, 0.62f, 0.10f, false, 3 },
	{ 8, 5, 0.030f, 0.12f, 0.18f, 0.0187f, 8.0f, 34.0f, 0.95f, 0.14f, 0.08f, true, 0 },
	{ 10, 7, 0.050f, 0.08f, 0.18f, 0.0103f, 48.0f, 36.0f, 0.50f, 0.88f, 0.25f, false, 0 },
	{ 13, 8, 0.040f, 0.05f, 0.07f, 0.0086f, 4.0f, 32.0f, 0.55f, 0.22f, 0.0f, false, 0 },
	{ 15, 8, 0.040f, 0.09f, 0.16f, 0.0097f, 4.0f, 30.0f, 0.75f, 0.16f, 0.06f, false, 0 },
	{ 14, 8, 0.050f, 0.24f, 0.32f, 0.0110f, 3.0f, 24.0f, 0.95f, 0.62f, 0.10f, false, 3 },
	{ 8, 5, 0.030f, 0.12f, 0.18f, 0.0187f, 8.0f, 34.0f, 0.95f, 0.14f, 0.08f, true, 0 },
	{ 10, 7, 0.050f, 0.08f, 0.18f, 0.0103f, 48.0f, 36.0f, 0.50f, 0.88f, 0.25f, false, 0 },
	{ 13, 8, 0.040f, 0.05f, 0.07f, 0.0086f, 4.0f, 32.0f, 0.55f, 0.22f, 0.0f, false, 0 },
	{ 0 },                                 // (the twigs: twig_kinds)
	{ 0 },
	{ 17, 9, 0.035f, 0.17f, 0.19f, 0.0064f, 6.0f, 40.0f, 1.25f, 0.08f, 0.04f, false, 0 },
	{ 11, 6, 0.035f, 0.09f, 0.10f, 0.0068f, 10.0f, 46.0f, 1.10f, 0.12f, 0.04f, false, 0 },
	{ 44, 14, 0.075f, 0.09f, 0.08f, 0.0060f, 3.0f, 44.0f, 0.50f, 1.0f, 0.08f, false, 0 },
	{ 26, 10, 0.055f, 0.045f, 0.05f, 0.0062f, 6.0f, 50.0f, 0.40f, 1.0f, 0.05f, false, 0 },
	{ 30, 10, 0.070f, 0.08f, 0.07f, 0.0062f, 24.0f, 52.0f, 0.50f, 1.0f, 0.25f, false, 0 },
	// (always of the last level: three in ten of these, each 3.3 times as wide)
	{ 38, 10, 0.75f, 0.22f, 0.30f, 0.0215f, 4.0f, 24.0f, 0.45f, 0.12f, 0.0f, false, 0 },
	{ 36, 10, 0.75f, 0.09f, 0.09f, 0.0150f, 4.0f, 40.0f, 0.50f, 1.0f, 0.0f, false, 0 },
	{ 34, 10, 0.75f, 0.17f, 0.26f, 0.0195f, 6.0f, 28.0f, 0.50f, 0.45f, 0.0f, false, 0 },
	{ 28, 9, 0.75f, 0.15f, 0.18f, 0.0165f, 8.0f, 38.0f, 0.90f, 0.10f, 0.0f, false, 0 },
};

// What is laid round the eye in tiles of its own: the tufts, and past them
// the clumps
typedef struct
{
	float tile_meters;
	int spots;                             // along a tile's side, a tuft at most on each
	int capacity;                          // the tufts a tile has room for
	int tiles_a_side;                      // round the eye
	int first_tile;                        // its tiles' first among all
	uint32_t first_tuft;                   // its slots' first tuft in the card's buffer
	bool clumps;
} layer_t;

typedef enum
{
	NEAR_SPOTS = 76,
	NEAR_CAPACITY = 5248,                  // (more than its spots ever grow: nine in ten)
	NEAR_SIDE = 25,
	NEAR_TILES = NEAR_SIDE * NEAR_SIDE,
	FAR_SPOTS = 22,
	FAR_CAPACITY = FAR_SPOTS * FAR_SPOTS,
	FAR_SIDE = 19,
	FAR_TILES = FAR_SIDE * FAR_SIDE,
	TILE_COUNT = NEAR_TILES + FAR_TILES,
	TUFT_ROOM = NEAR_TILES * NEAR_CAPACITY + FAR_TILES * FAR_CAPACITY,
	LAYER_COUNT = 2
} layer_sizes_t;

static const layer_t layers[LAYER_COUNT] =
{
	{ SCATTER_TEST_TILE_METERS, NEAR_SPOTS, NEAR_CAPACITY, NEAR_SIDE, 0, 0u, false },
	{ SCATTER_TEST_CLUMP_TILE_METERS, FAR_SPOTS, FAR_CAPACITY, FAR_SIDE, NEAR_TILES, NEAR_TILES * NEAR_CAPACITY, true },
};

SDL_COMPILE_TIME_ASSERT(near_tiles_reach, (float)(NEAR_SIDE / 2) * SCATTER_TEST_TILE_METERS >= SCATTER_TEST_REACH_METERS);
SDL_COMPILE_TIME_ASSERT(far_tiles_reach, (float)(FAR_SIDE / 2) * SCATTER_TEST_CLUMP_TILE_METERS >= SCATTER_TEST_CLUMP_REACH_METERS);

// What sets one look from another
typedef struct
{
	const char *name;
	float dry_times;                       // the kinds' dry shares times this
	int most_straws;
	// How the turf goes from none to whole (its noise), the chance of a
	// tuft where there is none, how much more where it is whole
	float turf_from;
	float turf_to;
	float bare_chance;
	float turf_chance;
	float earth[3];                        // the blades' feet (sRGB, as the rest)
	float dark[3];                         // a blade: anything between these two
	float light[3];
	float stalk[3];
	float straw[3];                        // a dry blade: between these two, or old
	float pale_straw[3];
	float old[3];
} look_t;

// (turf_from, turf_to: terrain_materials.glsl's scatter_turf has the same)
static const look_t looks[SCATTER_LOOK_COUNT] =
{
	{ "green", 0.12f, 1, 0.24f, 0.48f, 0.12f, 0.70f, { 0.17f, 0.21f, 0.09f }, { 0.27f, 0.37f, 0.13f }, { 0.46f, 0.56f, 0.25f }, { 0.55f, 0.57f, 0.32f },
		{ 0.60f, 0.53f, 0.34f }, { 0.72f, 0.64f, 0.43f }, { 0.42f, 0.35f, 0.24f } },
	{ "dry", 1.0f, 3, 0.36f, 0.66f, 0.05f, 0.85f, { 0.25f, 0.23f, 0.13f }, { 0.40f, 0.44f, 0.21f }, { 0.50f, 0.52f, 0.27f }, { 0.66f, 0.59f, 0.39f },
		{ 0.60f, 0.53f, 0.34f }, { 0.72f, 0.64f, 0.43f }, { 0.42f, 0.35f, 0.24f } },
};

// The arid ground's tufts are too few to be thinned out with the distance:
// one more or less is seen. All of their thresholds are under what is kept
// at the tufts' reach (gather_groups), and they are no wider far off
// (scatter_test.comp): they go only where the clumps have come in
#define ARID_MOST_THRESHOLD 0.21f
// ...the chance of one of their clumps, where they stand thickest
#define ARID_CLUMP_CHANCE 0.9f

// Where the cracked clay has dry grass on it: from none to whole between
// these of its noise (terrain_materials.glsl's scatter_steppe has the same):
// some two thirds of it, in patches over tens of meters
#define STEPPE_FROM 0.38f
#define STEPPE_TO 0.52f

// What grows on the woods' floor, on any map (turf_from, turf_to:
// terrain_materials.glsl's scatter_shade has the same)
static const look_t shade_look =
{
	"shade", 1.0f, 0, 0.42f, 0.64f, 0.028f, 0.30f, { 0.19f, 0.16f, 0.09f }, { 0.17f, 0.285f, 0.10f }, { 0.32f, 0.45f, 0.18f }, { 0.50f, 0.52f, 0.28f },
	{ 0.56f, 0.49f, 0.29f }, { 0.66f, 0.58f, 0.38f }, { 0.38f, 0.31f, 0.20f }
};
// Of its clumps' chance; and how much of it all there is on needles
#define SHADE_CLUMP_CHANCE 0.8f
#define SHADE_ON_NEEDLES 0.15f
// Its near tufts are few: thinned out with the distance as the meadow's
// (from FULL_METERS on) the ground was seen to fill up before the walker.
// Their thresholds are all under this: every one of them stands to some
// three times as far, near where the clumps come in
#define SHADE_MOST_THRESHOLD 0.333f
// Twigs: a spot's chance (some 90 a square meter) between their heaps, how
// much more in them; they go between these distances, by their thresholds
// (scatter_test.comp: FULL_METERS over 0.87 of it)
#define TWIG_CHANCE 0.014f
#define TWIG_HEAP_CHANCE 0.063f
#define TWIG_STICKS 0.22f
#define TWIG_THRESHOLD_LEAST 0.60f
#define TWIG_THRESHOLD_MOST 0.85f

// What grows on arid ground, on any map: as straw as it gets
static const look_t arid_look =
{
	"arid", 1.0f, 2, 0.50f, 0.72f, 0.0035f, 0.050f, { 0.45f, 0.35f, 0.24f }, { 0.44f, 0.43f, 0.24f }, { 0.55f, 0.52f, 0.31f }, { 0.74f, 0.65f, 0.50f },
	{ 0.66f, 0.56f, 0.42f }, { 0.79f, 0.71f, 0.57f }, { 0.48f, 0.39f, 0.31f }
};

// scatter_test.comp's block (std140)
typedef struct
{
	float planes[24];
	float eye[4];                          // w: FULL_METERS
	float levels[4];                       // level 1 from, level 2 from (m); cells a side, a cell (m)
	float reach[4];                        // they thin to none between these two (m); NEAR_SHARE
	float clumps[4];                       // the clumps: from, fading from, to (m), 1 the arid look
	float snow[4];                         // the snow line (of the highest ground), its shift with the sun, the highest ground (m), 1 the snow's map is there
	uint32_t room[4];                      // the shown a draw has room for, at each level
	int32_t control[4];                    // mode, the clumps' first shape, draws, the arid ground's first shape (up to the clumps')
} cull_uniforms_t;

// scatter_test.vert's block
typedef struct
{
	float wind[4];
	float gusts[4];
	float screen[4];                       // x: a pixel's size a meter off (meters)
} draw_uniforms_t;

typedef struct
{
	float azimuth;
	float lean;
	float droop;
	float length;
	float width;
	int segments;
	bool folded;
	float break_at;                        // how far up it is broken (over 1: not)
	bool seeds;
	vec3_t foot;
	vec3_t foot_color;
	vec3_t tip_color;
} blade_t;

// --- Chance ---------------------------------------------------------------

static _Thread_local uint32_t random_state = 1u;

static float random_unit(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return (float)(random_state >> 8) / 16777216.0f;
}

static float random_between(float least, float most)
{
	return least + (most - least) * random_unit();
}

// --- The shapes -----------------------------------------------------------

static float smooth(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

static vec3_t blend(vec3_t from, vec3_t to, float share)
{
	return vec3_add(vec3_scale(from, 1.0f - share), vec3_scale(to, share));
}

// An sRGB color, linear
static vec3_t color_of(float red, float green, float blue)
{
	return vec3_make(SDL_powf(red, 2.2f), SDL_powf(green, 2.2f), SDL_powf(blue, 2.2f));
}

static int8_t signed_byte(float value)
{
	return (int8_t)SDL_lroundf(SDL_clamp(value, -1.0f, 1.0f) * 127.0f);
}

static uint8_t unsigned_byte(float value)
{
	return (uint8_t)SDL_lroundf(SDL_clamp(value, 0.0f, 1.0f) * 255.0f);
}

// Adds a vertex, side_way to one side of center (its length: how far);
// its number in the shape
static uint32_t add_vertex(tuft_mesh_t *mesh, uint32_t shape_first, vec3_t center, vec3_t side_way, vec3_t normal, vec3_t color, float along)
{
	tuft_vertex_t *vertex;
	float reach = SDL_sqrtf(vec3_dot(side_way, side_way));
	vec3_t towards = reach > 1e-6f ? vec3_scale(side_way, 1.0f / reach) : vec3_make(0.0f, 0.0f, 0.0f);

	if (mesh->vertex_count == mesh->vertex_capacity)
	{
		uint32_t capacity = SDL_max(mesh->vertex_capacity * 2u, 4096u);
		tuft_vertex_t *grown = SDL_realloc(mesh->vertices, sizeof(tuft_vertex_t) * capacity);

		if (grown == NULL)
		{
			mesh->failed = true;
			return 0u;
		}
		mesh->vertices = grown;
		mesh->vertex_capacity = capacity;
	}
	vertex = &mesh->vertices[mesh->vertex_count++];
	vertex->center[0] = center.x;
	vertex->center[1] = center.y;
	vertex->center[2] = center.z;
	normal = vec3_normalize(normal);
	vertex->normal[0] = signed_byte(normal.x);
	vertex->normal[1] = signed_byte(normal.y);
	vertex->normal[2] = signed_byte(normal.z);
	vertex->normal[3] = 0;
	vertex->color[0] = unsigned_byte(SDL_sqrtf(color.x));
	vertex->color[1] = unsigned_byte(SDL_sqrtf(color.y));
	vertex->color[2] = unsigned_byte(SDL_sqrtf(color.z));
	vertex->color[3] = unsigned_byte(along);
	vertex->side[0] = signed_byte(towards.x);
	vertex->side[1] = signed_byte(towards.y);
	vertex->side[2] = signed_byte(towards.z);
	vertex->side[3] = signed_byte(reach / MOST_HALF_WIDTH_METERS);
	return mesh->vertex_count - 1u - shape_first;
}

static void add_triangle(tuft_mesh_t *mesh, uint32_t a, uint32_t b, uint32_t c)
{
	if (mesh->index_count + 3u > mesh->index_capacity)
	{
		uint32_t capacity = SDL_max(mesh->index_capacity * 2u, 8192u);
		uint32_t *grown = SDL_realloc(mesh->indices, sizeof(uint32_t) * capacity);

		if (grown == NULL)
		{
			mesh->failed = true;
			return;
		}
		mesh->indices = grown;
		mesh->index_capacity = capacity;
	}
	mesh->indices[mesh->index_count++] = a;
	mesh->indices[mesh->index_count++] = b;
	mesh->indices[mesh->index_count++] = c;
}

// Seeds along the stalk's top: slivers standing off it
static void add_seeds(tuft_mesh_t *mesh, uint32_t shape_first, vec3_t point, vec3_t direction, vec3_t side, vec3_t normal, vec3_t color,
	float along, float segment_meters, int count)
{
	for (int i = 0; i < count; i++)
	{
		float turn = random_between(0.0f, 2.0f * SDL_PI_F);
		float reach = random_between(0.010f, 0.022f) * (1.35f - along) * 2.0f * (count > 1 ? 1.0f : 1.6f);
		vec3_t outwards = vec3_add(vec3_scale(side, SDL_cosf(turn)), vec3_scale(normal, SDL_sinf(turn)));
		vec3_t from = vec3_subtract(point, vec3_scale(direction, segment_meters * (float)i / (float)count));
		vec3_t tip = vec3_add(from, vec3_add(vec3_scale(direction, reach * 1.3f), vec3_scale(outwards, reach * 0.55f)));
		vec3_t half_width = vec3_scale(vec3_cross(direction, outwards), count > 1 ? 0.0016f : 0.003f);
		uint32_t left = add_vertex(mesh, shape_first, from, vec3_scale(half_width, -1.0f), normal, vec3_scale(color, 0.9f), 1.0f);
		uint32_t right = add_vertex(mesh, shape_first, from, half_width, normal, color, 1.0f);
		uint32_t end = add_vertex(mesh, shape_first, tip, vec3_make(0.0f, 0.0f, 0.0f), normal, vec3_scale(color, 1.1f), 1.0f);

		add_triangle(mesh, left, right, end);
	}
}

// How far from upright a blade goes there (radians): more and more over
// towards its tip; near the ground no lower than level, or it went into it
static float blade_angle(const blade_t *blade, float along, float height)
{
	float angle = blade->lean + blade->droop * SDL_powf(along, 1.4f) * 1.3f + (along > blade->break_at ? 1.35f : 0.0f);

	return SDL_min(angle, 1.35f + 1.1f * smooth(0.04f, 0.16f, height));
}

// A blade from its foot up, bending over as it goes
static void add_blade(tuft_mesh_t *mesh, uint32_t shape_first, const blade_t *blade)
{
	vec3_t outwards = vec3_make(SDL_cosf(blade->azimuth), 0.0f, SDL_sinf(blade->azimuth));
	vec3_t side = vec3_make(-outwards.z, 0.0f, outwards.x);
	vec3_t point = blade->foot;
	int step_reached = 0;
	float twist = random_between(-0.7f, 0.7f);
	float segment_meters = blade->length / (float)blade->segments;
	const float shade = blade->segments == 1 ? 1.0f : 0.45f;
	uint32_t before[4] = { 0u, 0u, 0u, 0u };   // the left edge, the keel twice (a face each), the right edge

	side = vec3_normalize(vec3_add(vec3_scale(side, SDL_cosf(twist)), vec3_scale(outwards, SDL_sinf(twist))));
	for (int i = 0; i <= blade->segments; i++)
	{
		float along = (float)i / (float)blade->segments;
		float angle;
		bool tip = i == blade->segments;
		uint32_t now[4];
		vec3_t direction;
		vec3_t normal;
		vec3_t color;
		vec3_t half_width;
		float width;

		// (the curve by the same small steps at every level: a segment
		// follows it from where it starts to where it ends. One straight
		// along the way the blade points at its end lay on the ground)
		for (; step_reached < i * CURVE_STEPS / blade->segments; step_reached++)
		{
			float step_along = ((float)step_reached + 0.5f) / (float)CURVE_STEPS;
			float step_angle = blade_angle(blade, step_along, point.y);

			point = vec3_add(point, vec3_scale(vec3_add(vec3_scale(outwards, SDL_sinf(step_angle)), vec3_make(0.0f, SDL_cosf(step_angle), 0.0f)),
				blade->length / (float)CURVE_STEPS));
			point.y = SDL_max(point.y, LOWEST_METERS);
		}
		angle = blade_angle(blade, along, point.y);
		direction = vec3_add(vec3_scale(outwards, SDL_sinf(angle)), vec3_make(0.0f, SDL_cosf(angle), 0.0f));
		// (its width kept most of the way up, then the point; a stalk's nearly to its end)
		width = blade->seeds ? blade->width * (1.0f - 0.5f * along)
			: blade->width * (0.75f + 0.25f * smooth(0.0f, 0.3f, along)) * (1.0f - SDL_powf(along, 2.6f));
		normal = vec3_normalize(vec3_cross(side, direction));
		if (normal.y < 0.0f)
		{
			normal = vec3_scale(normal, -1.0f);
		}
		// (darker low down, in the tuft's own shade; a blade of one segment
		// none: dark at its foot it is dark nearly to its tip, a quarter
		// darker on the whole than the nearer levels)
		color = vec3_scale(blend(blade->foot_color, blade->tip_color, smooth(0.0f, 0.55f, along)), shade + (1.0f - shade) * smooth(0.0f, 0.6f, along));
		half_width = vec3_scale(side, width * 0.5f);
		{
			vec3_t rounding = vec3_scale(side, blade->folded ? 0.75f : -0.35f);
			vec3_t left_normal = vec3_add(normal, rounding);
			vec3_t right_normal = vec3_subtract(normal, rounding);

			if (tip && !blade->seeds)
			{
				// (one point, and one more for a folded blade's other face)
				now[0] = add_vertex(mesh, shape_first, point, vec3_make(0.0f, 0.0f, 0.0f), blade->folded ? left_normal : normal, color, along);
				now[3] = blade->folded ? add_vertex(mesh, shape_first, point, vec3_make(0.0f, 0.0f, 0.0f), right_normal, color, along) : now[0];
				now[1] = now[0];
				now[2] = now[3];
			}
			else
			{
				now[0] = add_vertex(mesh, shape_first, point, vec3_scale(half_width, -1.0f), left_normal, color, along);
				now[3] = add_vertex(mesh, shape_first, point, half_width, right_normal, color, along);
				now[1] = now[0];
				now[2] = now[3];
				if (blade->folded)
				{
					vec3_t keel = vec3_subtract(point, vec3_scale(normal, width * 0.42f));
					vec3_t keel_color = vec3_scale(color, 0.86f);

					now[1] = add_vertex(mesh, shape_first, keel, vec3_make(0.0f, 0.0f, 0.0f), left_normal, keel_color, along);
					now[2] = add_vertex(mesh, shape_first, keel, vec3_make(0.0f, 0.0f, 0.0f), right_normal, keel_color, along);
				}
			}
		}
		if (i > 0)
		{
			bool pointed = tip && !blade->seeds;

			if (blade->folded)
			{
				add_triangle(mesh, before[0], before[1], now[0]);
				add_triangle(mesh, before[2], before[3], now[3]);
				if (!pointed)
				{
					add_triangle(mesh, before[1], now[1], now[0]);
					add_triangle(mesh, before[2], now[3], now[2]);
				}
			}
			else
			{
				add_triangle(mesh, before[0], before[3], now[0]);
				if (!pointed)
				{
					add_triangle(mesh, before[3], now[3], now[0]);
				}
			}
		}
		// (none on the last level: specks smaller than a pixel)
		if (blade->seeds && along > 0.7f && blade->segments >= 5)
		{
			add_seeds(mesh, shape_first, point, direction, side, normal, color, along, segment_meters, blade->segments >= 8 ? 3 : 1);
		}
		SDL_memcpy(before, now, sizeof(before));
	}
}

// A tuft: fewer blades, wider, of fewer segments at each level further
static void add_tuft(tuft_mesh_t *mesh, const look_t *look, int kind_index, int shape, int level)
{
	// (together they cover as much at every level)
	static const float blade_shares[2][LEVEL_COUNT] = { { 1.0f, 0.55f, 0.30f }, { 1.0f, 0.70f, 0.42f } };
	static const float widths[2][LEVEL_COUNT] = { { 1.0f, 1.8f, 3.3f }, { 1.0f, 1.4f, 2.3f } };
	// (an arid ground's and the woods' stand alone, each change is seen:
	// smaller ones)
	const float *blade_share = blade_shares[look == &arid_look || look == &shade_look ? 1 : 0];
	const float *wider = widths[look == &arid_look || look == &shade_look ? 1 : 0];
	const tuft_kind_t *kind = &kinds[kind_index];
	const vec3_t earth = color_of(look->earth[0], look->earth[1], look->earth[2]);
	const vec3_t green = color_of(look->dark[0], look->dark[1], look->dark[2]);
	const vec3_t pale_green = color_of(look->light[0], look->light[1], look->light[2]);
	const vec3_t stalk_color = color_of(look->stalk[0], look->stalk[1], look->stalk[2]);
	const vec3_t straw = color_of(look->straw[0], look->straw[1], look->straw[2]);
	const vec3_t pale_straw = color_of(look->pale_straw[0], look->pale_straw[1], look->pale_straw[2]);
	const vec3_t old = color_of(look->old[0], look->old[1], look->old[2]);
	uint32_t shape_first = mesh->vertex_count;
	float heavy_side;
	int blade_count;

	random_state = scatter_spot_hash(kind_index * 17 + 3, shape * 31 + 5);
	blade_count = (int)SDL_ceilf((float)(kind->blades + (int)(random_unit() * (float)kind->blades_more)) * blade_share[level]);
	heavy_side = random_between(0.0f, 2.0f * SDL_PI_F);
	for (int i = 0; i < blade_count; i++)
	{
		blade_t blade;
		float around;
		float from_middle;
		bool dry;

		// (each blade's chances its own, whatever the blades before it
		// drew: a further level's are the nearer's first ones, where they
		// were. One run of chances for them all put them elsewhere at
		// every level, and the tuft changed before the eye)
		random_state = scatter_spot_hash(kind_index * 1009 + shape * 37 + 11, i * 53 + 7);
		around = random_between(0.0f, 2.0f * SDL_PI_F);
		from_middle = kind->foot_meters * SDL_sqrtf(random_unit());
		SDL_zero(blade);
		blade.foot = vec3_make(SDL_cosf(around) * from_middle, -0.004f - 0.06f * kind->foot_meters, SDL_sinf(around) * from_middle);
		blade.azimuth = random_unit() < 0.3f ? heavy_side + random_between(-0.6f, 0.6f) : around + random_between(-0.9f, 0.9f);
		dry = random_unit() < kind->dry_share * look->dry_times;
		if (dry)
		{
			blade.tip_color = random_unit() < 0.3f ? old : blend(straw, pale_straw, random_unit());
		}
		else
		{
			blade.tip_color = blend(green, pale_green, random_unit());
		}
		blade.tip_color = vec3_scale(blade.tip_color, random_between(0.8f, 1.15f));
		blade.foot_color = blend(earth, blade.tip_color, dry ? 0.6f : 0.45f);
		blade.length = kind->length_meters + kind->length_more * SDL_powf(random_unit(), 1.4f);
		blade.lean = (kind->lean_degrees + kind->lean_more * random_unit()) * SDL_PI_F / 180.0f;
		blade.droop = kind->droop * random_between(0.4f, 1.3f);
		blade.width = kind->width_meters * random_between(0.75f, 1.25f) * wider[level];
		blade.segments = level == 2 ? 1 : (level == 1 ? 2 : (blade.length > 0.2f ? 5 : (blade.length > 0.09f ? 4 : 2)));
		blade.folded = kind->folded && level == 0;
		blade.break_at = random_unit() < kind->broken_share ? random_between(0.35f, 0.75f) : 2.0f;
		add_blade(mesh, shape_first, &blade);
	}
	for (int i = 0; i < SDL_min(kind->straws, level == 2 ? 1 : look->most_straws); i++)
	{
		static const int straw_segments[LEVEL_COUNT] = { 10, 5, 3 };
		blade_t stalk;

		SDL_zero(stalk);
		random_state = scatter_spot_hash(kind_index * 1009 + shape * 37 + 11, i * 53 + 100003);
		stalk.tip_color = vec3_scale(stalk_color, random_between(0.8f, 1.15f));
		stalk.foot_color = blend(earth, stalk.tip_color, 0.6f);
		stalk.azimuth = random_between(0.0f, 2.0f * SDL_PI_F);
		stalk.foot = vec3_make(SDL_cosf(stalk.azimuth) * 0.02f, 0.0f, SDL_sinf(stalk.azimuth) * 0.02f);
		stalk.lean = random_between(0.03f, 0.28f);
		stalk.droop = random_between(0.1f, 0.45f);
		stalk.length = random_between(0.40f, 0.68f);
		// (hardly wider far off: their straw ran together into a pale band)
		stalk.width = 0.0048f * (level == 0 ? 1.0f : 1.4f);
		stalk.segments = straw_segments[level];
		stalk.break_at = 2.0f;
		stalk.seeds = true;
		add_blade(mesh, shape_first, &stalk);
	}
}

// --- The twigs ------------------------------------------------------------

#define TWIG_STEPS 6                       // along a piece, at the nearest level
#define TWIG_FORKS_MOST 4

typedef struct
{
	float length_meters;
	float length_more;
	float radius_meters;
	float radius_more;
	float bend;                            // from side to side, of its length
	float lift_meters;                     // how high it may arch off the ground
	int forks;
	int forks_more;
} twig_kind_t;

static const twig_kind_t twig_kinds[2] =
{
	{ 0.20f, 0.28f, 0.0036f, 0.0028f, 0.15f, 0.030f, 2, 2 },
	{ 0.55f, 0.70f, 0.0090f, 0.0100f, 0.14f, 0.050f, 1, 3 },
};

// A piece of one: where it goes, how thick it is there
typedef struct
{
	vec3_t points[TWIG_STEPS + 1];
	float radii[TWIG_STEPS + 1];
} twig_piece_t;

// From foot towards (on the ground's plane), crooked, its ends near the
// ground, its middle off it
static void grow_twig_piece(twig_piece_t *piece, vec3_t foot, float heading, float length, float radius_foot, float radius_tip, float bend, float lift, float end_height)
{
	vec3_t point = foot;
	float way = heading;
	float turn = random_between(-bend, bend) * 2.0f;

	for (int i = 0; i <= TWIG_STEPS; i++)
	{
		float along = (float)i / (float)TWIG_STEPS;

		// (knots)
		piece->radii[i] = (radius_foot + (radius_tip - radius_foot) * along) * random_between(0.84f, 1.16f);
		piece->points[i] = point;
		piece->points[i].y = SDL_max(foot.y + (end_height - foot.y) * along + lift * SDL_sinf(SDL_PI_F * along), 0.6f * piece->radii[i]);
		// (a knee now and then, not an even bow)
		way += turn / (float)TWIG_STEPS + random_between(-bend, bend);
		point.x += SDL_cosf(way) * length / (float)TWIG_STEPS;
		point.z += SDL_sinf(way) * length / (float)TWIG_STEPS;
	}
}

// Its skin: so many sides round it (2: a flat strip, for far off), a ring
// every so many steps; its belly dark, as in its own shade on the leaves;
// capped: pale wood where it broke off at its foot
static void add_twig_piece(tuft_mesh_t *mesh, uint32_t shape_first, const twig_piece_t *piece, int sides, int step, vec3_t bark, bool capped)
{
	uint32_t before = 0u;

	for (int i = 0; i <= TWIG_STEPS; i += step)
	{
		vec3_t ahead = vec3_subtract(piece->points[SDL_min(i + 1, TWIG_STEPS)], piece->points[SDL_max(i - 1, 0)]);
		vec3_t direction = vec3_normalize(ahead);
		vec3_t side = vec3_normalize(vec3_make(-direction.z, 0.0f, direction.x));
		vec3_t up = vec3_cross(side, direction);
		vec3_t ring_color = vec3_scale(bark, random_between(0.82f, 1.18f));
		uint32_t ring = 0u;

		if (up.y < 0.0f)
		{
			up = vec3_scale(up, -1.0f);
		}
		for (int k = 0; k < sides; k++)
		{
			// (the strip's two edges level; else from straight up round)
			float angle = sides == 2 ? SDL_PI_F * ((float)k + 0.5f) : 2.0f * SDL_PI_F * (float)k / (float)sides;
			vec3_t out = vec3_add(vec3_scale(up, SDL_cosf(angle)), vec3_scale(side, SDL_sinf(angle)));
			float shade = sides == 2 ? 0.85f : 0.30f + 0.70f * (0.5f + 0.5f * out.y);
			uint32_t vertex = add_vertex(mesh, shape_first, piece->points[i], vec3_scale(out, piece->radii[i]), sides == 2 ? up : out, vec3_scale(ring_color, shade), 0.0f);

			ring = k == 0 ? vertex : ring;
		}
		for (int k = 0; i > 0 && k < (sides == 2 ? 1 : sides); k++)
		{
			uint32_t next = (uint32_t)((k + 1) % sides);

			add_triangle(mesh, before + (uint32_t)k, before + next, ring + (uint32_t)k);
			add_triangle(mesh, before + next, ring + next, ring + (uint32_t)k);
		}
		if (i == 0 && capped && sides > 2)
		{
			vec3_t wood = color_of(0.66f, 0.54f, 0.37f);
			vec3_t back = vec3_scale(direction, -1.0f);
			uint32_t middle = add_vertex(mesh, shape_first, vec3_add(piece->points[0], vec3_scale(back, 0.5f * piece->radii[0])), vec3_make(0.0f, 0.0f, 0.0f), back, wood, 0.0f);

			for (int k = 0; k < sides; k++)
			{
				float angle = 2.0f * SDL_PI_F * (float)k / (float)sides;
				float angle_next = 2.0f * SDL_PI_F * (float)(k + 1) / (float)sides;
				uint32_t a = add_vertex(mesh, shape_first, piece->points[0], vec3_scale(vec3_add(vec3_scale(up, SDL_cosf(angle)), vec3_scale(side, SDL_sinf(angle))), piece->radii[0]), back, wood, 0.0f);
				uint32_t b = add_vertex(mesh, shape_first, piece->points[0], vec3_scale(vec3_add(vec3_scale(up, SDL_cosf(angle_next)), vec3_scale(side, SDL_sinf(angle_next))), piece->radii[0]), back, wood, 0.0f);

				add_triangle(mesh, middle, a, b);
			}
		}
		before = ring;
	}
}

// A twig lying there: a crooked piece and a few forks off it, most broken
// short; the same one at every level, of fewer sides and rings
static void add_twig(tuft_mesh_t *mesh, int kind_index, int shape, int level)
{
	static const float barks[6][3] = { { 0.48f, 0.42f, 0.35f }, { 0.40f, 0.33f, 0.26f }, { 0.53f, 0.50f, 0.44f }, { 0.45f, 0.37f, 0.28f }, { 0.45f, 0.45f, 0.35f }, { 0.37f, 0.31f, 0.26f } };
	static const int sides[LEVEL_COUNT] = { 5, 3, 2 };
	static const int steps[LEVEL_COUNT] = { 1, 2, 3 };
	const twig_kind_t *kind = &twig_kinds[kind_index];
	vec3_t bark = color_of(barks[shape % 6][0], barks[shape % 6][1], barks[shape % 6][2]);
	uint32_t shape_first = mesh->vertex_count;
	twig_piece_t main_piece;
	float length;
	float radius;
	float heading;
	int forks;

	random_state = scatter_spot_hash(kind_index * 7877 + 41, shape * 131 + 9);
	length = kind->length_meters + kind->length_more * random_unit();
	radius = kind->radius_meters + kind->radius_more * random_unit();
	heading = random_between(0.0f, 2.0f * SDL_PI_F);
	forks = kind->forks + (int)(random_unit() * ((float)kind->forks_more + 0.99f));
	// (its middle over the tuft's own: it turns and grows about that)
	grow_twig_piece(&main_piece, vec3_make(-0.5f * length * SDL_cosf(heading), 0.8f * radius, -0.5f * length * SDL_sinf(heading)), heading, length, radius, 0.45f * radius,
		kind->bend, kind->lift_meters * random_unit(), 0.5f * radius);
	add_twig_piece(mesh, shape_first, &main_piece, sides[level], steps[level], bark, kind_index == 1);
	for (int i = 0; i < SDL_min(forks, TWIG_FORKS_MOST); i++)
	{
		twig_piece_t fork;
		int at;
		float side;
		float fork_heading;
		float fork_length;
		vec3_t ahead;

		// (each its own chances: the same fork at every level)
		random_state = scatter_spot_hash(kind_index * 7877 + 41 + 17 * (i + 1), shape * 131 + 9);
		at = 1 + (int)(random_unit() * ((float)TWIG_STEPS - 1.01f));
		side = (i + shape) % 2 == 0 ? 1.0f : -1.0f;
		ahead = vec3_subtract(main_piece.points[at + 1], main_piece.points[at]);
		fork_heading = SDL_atan2f(ahead.z, ahead.x) + side * random_between(0.5f, 0.95f);
		// (a third of them stubs)
		fork_length = length * (random_unit() < 0.33f ? random_between(0.06f, 0.12f) : random_between(0.22f, 0.46f));
		grow_twig_piece(&fork, main_piece.points[at], fork_heading, fork_length, 0.72f * main_piece.radii[at], 0.3f * main_piece.radii[at], 1.3f * kind->bend, 0.0f,
			random_between(0.0f, 0.9f) * kind->lift_meters);
		if (level == 2 && fork_length < 0.2f * length)
		{
			continue;
		}
		add_twig_piece(mesh, shape_first, &fork, level == 0 ? 4 : sides[level], level == 0 ? 1 : 3, bark, false);
	}
}

// --- The placing ----------------------------------------------------------

float scatter_test_turf(scatter_look_t which, float x, float z)
{
	const look_t *look = &looks[which];
	float broad = noise_lattice_value(x * 0.28f + 31.0f, z * 0.28f + 11.0f);
	float middling = noise_lattice_value(x * 0.95f + 5.0f, z * 0.95f + 71.0f);
	float fine = noise_lattice_value(x * 3.1f, z * 3.1f + 9.0f);

	return smooth(look->turf_from, look->turf_to, broad * 0.55f + middling * 0.30f + fine * 0.15f);
}

float scatter_test_steppe(float x, float z)
{
	float wide = noise_lattice_value(x * 0.021f + 13.0f, z * 0.021f + 47.0f);
	float middling = noise_lattice_value(x * 0.105f + 71.0f, z * 0.105f + 3.0f);
	float fine = noise_lattice_value(x * 0.52f + 23.0f, z * 0.52f + 37.0f);

	return smooth(STEPPE_FROM, STEPPE_TO, wide * 0.58f + middling * 0.27f + fine * 0.15f);
}

// How thick the woods' floor's tufts stand there (0..1): patches of some
// meters, little between
static float shade_patch(float x, float z)
{
	return smooth(shade_look.turf_from, shade_look.turf_to, 0.7f * noise_lattice_value(x * 0.16f + 83.0f, z * 0.16f + 5.0f)
		+ 0.3f * noise_lattice_value(x * 0.75f + 41.0f, z * 0.75f + 67.0f));
}

// What a cell shows: what covers it, else its base
static uint8_t cell_shows(const uint8_t *cell)
{
	return cell[MATERIAL_MAP_COVER] != MATERIAL_NONE ? cell[MATERIAL_MAP_COVER] : cell[MATERIAL_MAP_BASE];
}

// How well tufts grow at a spot: 1 where the ground shows grass, less and
// less a meter or so on into what is beside it (needles, sand, clay), 0
// past that, under what stands there, by the roads as they say. By how much of
// the ground round about shows grass, the cells moved as the terrain moves
// them (terrain_materials.glsl's soil_warped_position, terrain_map_slots).
// all_grass: it is known that all of it does. ground: the ground asked for,
// in place of the grass (MATERIAL_ARID: its own tufts; the woods' leaves)
static float growth_at(const terrain_t *terrain, float x, float z, material_type_t ground, bool all_grass)
{
	float reach_cells = EDGE_METERS / terrain->cell_size_meters;
	float grid_x = x / terrain->cell_size_meters;
	float grid_z = z / terrain->cell_size_meters;
	float grassy = 0.0f;
	float all = 0.0f;
	int32_t cell_x;
	int32_t cell_z;
	const uint8_t *under;
	float by_road = 1.0f;

	if (!terrain_world_to_cell(terrain, x, z, &cell_x, &cell_z))
	{
		return 0.0f;
	}
	under = &terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_z) * TERRAIN_MATERIAL_BYTES];
	if ((under[MATERIAL_MAP_GROUND] & (MATERIAL_GROUND_NO_GRASS | MATERIAL_GROUND_HIDDEN)) != 0)
	{
		return 0.0f;
	}
	// (its cells reach some meters past its sides: by where it runs)
	if (under[MATERIAL_MAP_SPARE] != MATERIAL_NONE)
	{
		by_road = roads_growth(terrain, x, z);
	}
	if (all_grass || by_road <= 0.0f)
	{
		return by_road;
	}
	scatter_ground_warp(&grid_x, &grid_z);
	reach_cells = SDL_max(reach_cells, 1.0f);
	for (cell_z = (int32_t)SDL_ceilf(grid_z - reach_cells); (float)cell_z <= grid_z + reach_cells; cell_z++)
	{
		for (cell_x = (int32_t)SDL_ceilf(grid_x - reach_cells); (float)cell_x <= grid_x + reach_cells; cell_x++)
		{
			// (the nearer the more)
			float nearness = (reach_cells - SDL_fabsf((float)cell_x - grid_x)) * (reach_cells - SDL_fabsf((float)cell_z - grid_z));
			const uint8_t *cell = &terrain->materials[(size_t)terrain_index(terrain, SDL_clamp(cell_x, 0, terrain->size - 1),
				SDL_clamp(cell_z, 0, terrain->size - 1)) * TERRAIN_MATERIAL_BYTES];

			all += nearness;
			grassy += cell_shows(cell) == ground ? nearness : 0.0f;
		}
	}
	// (a half at a straight side: whole on its own ground)
	return all > 0.0f ? by_road * smooth(0.04f, 0.45f, grassy / all) : 0.0f;
}

// How much of the ground in a tile and round it, as far as growth_at looks,
// shows each: 0 none, 1 all of it, between them some
typedef struct
{
	float grass;
	float arid;
	float clay;
	float leaves;
	float needles;
	float any;                             // of all of these
} tile_ground_t;

static void tile_ground(const terrain_t *terrain, const layer_t *layer, const scatter_tile_t *tile, tile_ground_t *ground_out)
{
	// (the most the cells are moved, then the sides' reach)
	int32_t margin = (int32_t)SDL_ceilf(1.35f + SDL_max(EDGE_METERS / terrain->cell_size_meters, 1.0f)) + 1;
	int32_t first_x = (int32_t)SDL_floorf((float)tile->x * layer->tile_meters / terrain->cell_size_meters) - margin;
	int32_t first_z = (int32_t)SDL_floorf((float)tile->z * layer->tile_meters / terrain->cell_size_meters) - margin;
	int32_t side = (int32_t)SDL_ceilf(layer->tile_meters / terrain->cell_size_meters) + 2 * margin + 1;
	float each = 1.0f / (float)(side * side);
	int32_t counts[MATERIAL_COUNT] = { 0 };

	for (int32_t j = 0; j < side; j++)
	{
		for (int32_t i = 0; i < side; i++)
		{
			uint8_t shown = cell_shows(&terrain->materials[(size_t)terrain_index(terrain, SDL_clamp(first_x + i, 0, terrain->size - 1),
				SDL_clamp(first_z + j, 0, terrain->size - 1)) * TERRAIN_MATERIAL_BYTES]);

			if (shown < MATERIAL_COUNT)
			{
				counts[shown]++;
			}
		}
	}
	// (all of it exactly 1)
	ground_out->grass = counts[MATERIAL_GRASS] == side * side ? 1.0f : (float)counts[MATERIAL_GRASS] * each;
	ground_out->arid = counts[MATERIAL_ARID] == side * side ? 1.0f : (float)counts[MATERIAL_ARID] * each;
	ground_out->clay = counts[MATERIAL_CLAY] == side * side ? 1.0f : (float)counts[MATERIAL_CLAY] * each;
	ground_out->leaves = counts[MATERIAL_LEAVES] == side * side ? 1.0f : (float)counts[MATERIAL_LEAVES] * each;
	ground_out->needles = counts[MATERIAL_NEEDLES] == side * side ? 1.0f : (float)counts[MATERIAL_NEEDLES] * each;
	ground_out->any = ground_out->grass + ground_out->arid + ground_out->clay + ground_out->leaves + ground_out->needles;
}

// Which kind stands there: short and laid ones where the turf thins, the
// tall ones together
static int kind_at(const look_t *look, float x, float z, float turf)
{
	float chance = random_unit();
	bool tall_place = noise_lattice_value(x * 0.45f + 90.0f, z * 0.45f) > 0.60f;

	if (look == &looks[SCATTER_LOOK_GREEN])
	{
		if (turf < 0.25f)
		{
			return chance < 0.50f ? KIND_SHORT : (chance < 0.80f ? KIND_FINE : KIND_BROAD);
		}
		if (tall_place)
		{
			return chance < 0.30f ? KIND_TALL : (chance < 0.65f ? KIND_FINE : (chance < 0.85f ? KIND_BROAD : KIND_SHORT));
		}
		return chance < 0.42f ? KIND_FINE : (chance < 0.67f ? KIND_BROAD : (chance < 0.75f ? KIND_TALL : KIND_SHORT));
	}

	if (turf < 0.25f)
	{
		return chance < 0.55f ? KIND_SHORT : (chance < 0.85f ? KIND_LAID : KIND_FINE);
	}
	if (tall_place)
	{
		return chance < 0.34f ? KIND_TALL : (chance < 0.55f ? KIND_LAID : (chance < 0.80f ? KIND_FINE : KIND_SHORT));
	}
	return chance < 0.40f ? KIND_FINE : (chance < 0.52f ? KIND_BROAD : (chance < 0.62f ? KIND_LAID : (chance < 0.66f ? KIND_TALL : KIND_SHORT)));
}

// Which of the arid ground's stands there: alone mostly the small ones
static int arid_kind(float patch)
{
	float chance = random_unit();
	float bunches = 0.25f + 0.30f * patch;

	return chance < bunches ? KIND_ARID_BUNCH : (chance < bunches + 0.20f ? KIND_ARID_FALLEN : KIND_ARID_STUB);
}

// How thick the arid ground's tufts stand there (0..1): some meters of them
// together, hardly any between
static float arid_patch(float x, float z)
{
	return smooth(arid_look.turf_from, arid_look.turf_to, 0.7f * noise_lattice_value(x * 0.13f + 53.0f, z * 0.13f + 17.0f)
		+ 0.3f * noise_lattice_value(x * 0.61f + 3.0f, z * 0.61f + 29.0f));
}

// The ground's a tile's tufts are placed by (as far round it as growth_at looks)
static uint32_t tile_revision(const terrain_t *terrain, const layer_t *layer, const scatter_tile_t *tile)
{
	return scatter_ground_revision(terrain, (float)tile->x * layer->tile_meters, (float)tile->z * layer->tile_meters, layer->tile_meters,
		EDGE_METERS + 3.0f * terrain->cell_size_meters);
}

// The tufts of a tile, the last to go with the distance first (by their
// thresholds): of a far tile the first part alone is looked at
// stones: none where a scattered stone lies (scatter_stones.h)
static void place_tile(const terrain_t *terrain, const look_t *look, const layer_t *layer, bool stones, scatter_tile_t *tile, tuft_t *tufts_out)
{
	static _Thread_local tuft_t placed[NEAR_CAPACITY];
	const float spot_meters = layer->tile_meters / (float)layer->spots;
	uint32_t count = 0;
	uint32_t next[256];
	tile_ground_t ground;
	float taken[MOST_STONES][3];
	int taken_count = 0;

	SDL_zeroa(tile->below);
	tile->lowest = 1e9f;
	tile->highest = -1e9f;
	tile_ground(terrain, layer, tile, &ground);
	if (stones && !layer->clumps && ground.any > 0.0f)
	{
		taken_count = scatter_stones_lying(terrain, (scatter_look_t)(look - looks), (float)tile->x * layer->tile_meters, (float)tile->z * layer->tile_meters,
			layer->tile_meters, taken, MOST_STONES);
	}
	for (int32_t j = 0; j < layer->spots && ground.any > 0.0f; j++)
	{
		for (int32_t i = 0; i < layer->spots; i++)
		{
			float x;
			float z;
			float turf;
			float growth;
			float size;
			float rise[2];
			int shape;
			bool arid = false;
			bool steppe = false;
			bool shade = false;
			bool twig = false;
			float most_threshold = 1.0f;
			float least_threshold = 0.0f;
			tuft_t *tuft;

			random_state = scatter_spot_hash(tile->x * layer->spots + i, tile->z * layer->spots + j);
			x = (float)tile->x * layer->tile_meters + ((float)i + random_unit()) * spot_meters;
			z = (float)tile->z * layer->tile_meters + ((float)j + random_unit()) * spot_meters;
			turf = 0.0f;
			growth = 0.0f;
			// (one chance for both: a spot too bare already is not looked at further)
			{
				float drawn = random_unit();
				float chance;

				if (count == (uint32_t)layer->capacity)
				{
					continue;
				}
				if (ground.arid > 0.0f && drawn < (layer->clumps ? ARID_CLUMP_CHANCE : arid_look.bare_chance + arid_look.turf_chance))
				{
					turf = arid_patch(x, z);
					growth = growth_at(terrain, x, z, MATERIAL_ARID, ground.arid >= 1.0f);
					arid = drawn < (layer->clumps ? ARID_CLUMP_CHANCE * turf : arid_look.bare_chance + arid_look.turf_chance * turf) * growth;
				}
				if (!arid)
				{
					bool green = false;

					if (ground.grass > 0.0f)
					{
						turf = scatter_test_turf((scatter_look_t)(look - looks), x, z);
						chance = drawn / ((layer->clumps ? 0.95f * turf + 0.001f : look->bare_chance + look->turf_chance * turf));
						if (chance <= 1.0f)
						{
							growth = growth_at(terrain, x, z, MATERIAL_GRASS, ground.grass >= 1.0f);
							green = chance < growth;
						}
					}
					// (the clay's, where the meadow has none there)
					if (!green && ground.clay > 0.0f)
					{
						const look_t *dry = &looks[SCATTER_LOOK_DRY];
						float grown = scatter_test_steppe(x, z);

						if (grown > 0.0f)
						{
							turf = scatter_test_turf(SCATTER_LOOK_DRY, x, z);
							chance = drawn / (grown * (layer->clumps ? 0.9f * turf + 0.001f : dry->bare_chance + dry->turf_chance * turf));
							if (chance <= 1.0f)
							{
								growth = growth_at(terrain, x, z, MATERIAL_CLAY, ground.clay >= 1.0f);
								steppe = chance < growth;
								turf *= grown;
							}
						}
					}
					// (the woods' floor's, where none of the others stand)
					if (!green && !steppe && ground.leaves + ground.needles > 0.0f)
					{
						turf = shade_patch(x, z);
						chance = drawn / (layer->clumps ? SHADE_CLUMP_CHANCE * turf + 0.001f : shade_look.bare_chance + shade_look.turf_chance * turf);
						if (chance <= 1.0f)
						{
							growth = ground.leaves > 0.0f ? growth_at(terrain, x, z, MATERIAL_LEAVES, ground.leaves >= 1.0f) : 0.0f;
							growth += ground.needles > 0.0f ? SHADE_ON_NEEDLES * growth_at(terrain, x, z, MATERIAL_NEEDLES, ground.needles >= 1.0f) : 0.0f;
							shade = chance < growth;
						}
					}
					// (the twigs: by the other end of the same chance, heaps of
					// them here and there)
					if (!green && !steppe && !shade && !layer->clumps && ground.leaves + ground.needles > 0.0f && 1.0f - drawn < TWIG_CHANCE + TWIG_HEAP_CHANCE)
					{
						float heap = smooth(0.45f, 0.75f, 0.6f * noise_lattice_value(x * 0.37f + 19.0f, z * 0.37f + 59.0f) + 0.4f * noise_lattice_value(x * 1.3f + 7.0f, z * 1.3f + 91.0f));

						chance = (1.0f - drawn) / (TWIG_CHANCE + TWIG_HEAP_CHANCE * heap);
						if (chance <= 1.0f)
						{
							growth = ground.leaves > 0.0f ? growth_at(terrain, x, z, MATERIAL_LEAVES, ground.leaves >= 1.0f) : 0.0f;
							growth += ground.needles > 0.0f ? growth_at(terrain, x, z, MATERIAL_NEEDLES, ground.needles >= 1.0f) : 0.0f;
							growth = SDL_min(growth, 1.0f);
							twig = chance < growth;
							turf = 0.5f;
						}
					}
					if (!green && !steppe && !shade && !twig)
					{
						continue;
					}
				}
			}
			{
				bool free_spot = true;

				for (int k = 0; k < taken_count && free_spot; k++)
				{
					float away_x = x - taken[k][0];
					float away_z = z - taken[k][1];

					free_spot = away_x * away_x + away_z * away_z > taken[k][2] * taken[k][2];
				}
				if (!free_spot)
				{
					continue;
				}
			}
			shape = (arid ? (layer->clumps ? KIND_ARID_CLUMP : arid_kind(turf)) : steppe ? (layer->clumps ? KIND_STEPPE_CLUMP : KIND_STEPPE_FINE + kind_at(&looks[SCATTER_LOOK_DRY], x, z, turf))
				: twig ? (random_unit() < TWIG_STICKS ? KIND_TWIG_STICK : KIND_TWIG_SMALL)
				: shade ? (layer->clumps ? KIND_SHADE_CLUMP : (random_unit() < 0.25f + 0.45f * turf ? KIND_SHADE_TALL : KIND_SHADE_LOW))
				: (layer->clumps ? KIND_CLUMP : kind_at(look, x, z, turf))) * SHAPES_PER_KIND + SDL_min((int)(random_unit() * SHAPES_PER_KIND), SHAPES_PER_KIND - 1);
			size = random_between(0.75f, 1.25f) * (0.8f + 0.4f * turf) * (0.6f + 0.4f * growth);
			if (!layer->clumps && (arid || shade))
			{
				most_threshold = arid ? ARID_MOST_THRESHOLD : SHADE_MOST_THRESHOLD;
			}
			else if (twig)
			{
				least_threshold = TWIG_THRESHOLD_LEAST;
				most_threshold = TWIG_THRESHOLD_MOST;
			}
			tuft = &placed[count++];
			tuft->x = x;
			tuft->y = scatter_ground_height(terrain, x, z, rise);
			tuft->z = z;
			tuft->rise[0] = (int16_t)SDL_lroundf(SDL_clamp(rise[0] / MOST_RISE, -1.0f, 1.0f) * 32767.0f);
			tuft->rise[1] = (int16_t)SDL_lroundf(SDL_clamp(rise[1] / MOST_RISE, -1.0f, 1.0f) * 32767.0f);
			tuft->packed = (uint32_t)unsigned_byte((size - LEAST_SIZE) / SIZE_RANGE) | (uint32_t)unsigned_byte(random_unit()) << 8
				| (uint32_t)unsigned_byte(least_threshold + random_unit() * (most_threshold - least_threshold)) << 16 | (uint32_t)shape << 24;
			tile->below[((tuft->packed >> 16) & 255u) + 1u]++;
			tile->lowest = SDL_min(tile->lowest, tuft->y);
			tile->highest = SDL_max(tile->highest, tuft->y);
		}
	}
	// (below[t]: how many have a threshold under t)
	for (int threshold = 0; threshold < 256; threshold++)
	{
		tile->below[threshold + 1] = (uint16_t)(tile->below[threshold + 1] + tile->below[threshold]);
		next[threshold] = tile->below[threshold];
	}
	for (uint32_t i = 0; i < count; i++)
	{
		tufts_out[next[(placed[i].packed >> 16) & 255u]++] = placed[i];
	}
	tile->placed = true;
	tile->ground_revision = tile_revision(terrain, layer, tile);
}

// --- The trial ------------------------------------------------------------

static bool make_pipelines(scatter_test_t *scatter)
{
	static const SDL_GPUVertexBufferDescription buffers[2] =
	{
		{ 0, sizeof(tuft_vertex_t), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
		{ 1, sizeof(uint32_t) * SHOWN_WORDS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	};
	static const SDL_GPUVertexAttribute attributes[7] =
	{
		{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
		{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 12 },
		{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 16 },
		{ 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 20 },
		{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT4, 0 },
		{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT, 16 },
		{ 6, 1, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 20 },
	};
	gpu_compute_layout_t layout;
	gpu_pipeline_info_t info;

	SDL_zero(layout);
	layout.samplers = 6;
	layout.readonly_storage_buffers = 2;
	layout.readwrite_storage_buffers = 2;
	layout.uniform_buffers = 2;
	layout.threads_x = CULL_THREADS;
	scatter->cull_pipeline = gpu_load_compute("scatter_test.comp", &layout);
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("scatter_test.vert", 0, 0, 2);
	// (where the card has rays, the one whose local lights cast shadows by
	// them: lights.glsl's LIGHT_SHADOWS; the plain one if it was not built)
	info.fragment_shader = gpu_rays_available() ? gpu_load_shader("grass.frag.shadows", 3, LIGHTS_STORAGE_BUFFERS, 1) : NULL;
	if (info.fragment_shader == NULL)
	{
		info.fragment_shader = gpu_load_shader("grass.frag", 3, LIGHTS_STORAGE_BUFFERS, 1);
	}
	info.vertex_buffers = buffers;
	info.vertex_buffer_count = 2;
	info.vertex_attributes = attributes;
	info.vertex_attribute_count = 7;
	info.primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.depth_test = true;
	info.depth_write = true;
	info.multisampled = true;
	if (info.vertex_shader != NULL && info.fragment_shader != NULL)
	{
		scatter->pipeline = gpu_make_pipeline(&info, "scatter trial");
	}
	if (info.vertex_shader != NULL)
	{
		gpu_release_shader(info.vertex_shader);
	}
	if (info.fragment_shader != NULL)
	{
		gpu_release_shader(info.fragment_shader);
	}
	return scatter->cull_pipeline != NULL && scatter->pipeline != NULL;
}

scatter_look_t scatter_test_look(const char *name)
{
	int look = 0;

	while (look < SCATTER_LOOK_COUNT && SDL_strcasecmp(looks[look].name, name) != 0)
	{
		look++;
	}
	return (scatter_look_t)look;
}

void scatter_test_stop(scatter_test_t *scatter)
{
	gpu_buffer_t *buffers[7] = { scatter->vertex_buffer, scatter->index_buffer, scatter->tuft_buffer, scatter->group_buffer, scatter->shown_buffer,
		scatter->count_buffer, scatter->argument_buffer };

	for (int i = 0; i < 7; i++)
	{
		if (buffers[i] != NULL)
		{
			gpu_release_buffer(buffers[i]);
		}
	}
	if (scatter->cull_pipeline != NULL)
	{
		gpu_release_compute_pipeline(scatter->cull_pipeline);
	}
	if (scatter->pipeline != NULL)
	{
		gpu_release_pipeline(scatter->pipeline);
	}
	SDL_free(scatter->tiles);
	SDL_free(scatter->laid);
	SDL_free(scatter->groups);
	SDL_zerop(scatter);
}

void scatter_test_forget(scatter_test_t *scatter)
{
	for (int i = 0; scatter->tiles != NULL && i < TILE_COUNT; i++)
	{
		scatter->tiles[i].placed = false;
	}
}

bool scatter_test_start(scatter_test_t *scatter, scatter_look_t look)
{
	const uint32_t room[LEVEL_COUNT] = { SHOWN_ROOM_0, SHOWN_ROOM_1, SHOWN_ROOM_2 };
	uint32_t arguments[DRAW_COUNT][DRAW_ARGUMENT_WORDS];
	uint32_t shown_first = 0;
	tuft_mesh_t mesh;
	bool made;

	scatter_test_stop(scatter);
	SDL_zero(mesh);
	for (int shape = 0; shape < SHAPE_COUNT; shape++)
	{
		int kind = shape / SHAPES_PER_KIND;

		for (int level = 0; level < LEVEL_COUNT; level++)
		{
			uint32_t *draw = arguments[shape * LEVEL_COUNT + level];

			draw[2] = mesh.index_count;
			draw[3] = mesh.vertex_count;
			if (kind == KIND_TWIG_SMALL || kind == KIND_TWIG_STICK)
			{
				add_twig(&mesh, kind - KIND_TWIG_SMALL, shape % SHAPES_PER_KIND, level);
			}
			else
			{
				// (the clumps have one, the last)
				add_tuft(&mesh, kind == KIND_ARID_CLUMP || (kind >= KIND_ARID_BUNCH && kind <= KIND_ARID_FALLEN) ? &arid_look
					: (kind == KIND_STEPPE_CLUMP || (kind >= KIND_STEPPE_FINE && kind <= KIND_STEPPE_SHORT) ? &looks[SCATTER_LOOK_DRY]
					: (kind == KIND_SHADE_CLUMP || kind == KIND_SHADE_TALL || kind == KIND_SHADE_LOW ? &shade_look : &looks[look])), kind, shape % SHAPES_PER_KIND,
					kind >= KIND_CLUMP ? 2 : level);
			}
			draw[0] = mesh.index_count - draw[2];
			draw[1] = 0;
			draw[4] = shown_first;
			shown_first += room[level];
		}
	}
	scatter->tiles = SDL_calloc(TILE_COUNT, sizeof(scatter_tile_t));
	scatter->laid = SDL_malloc(sizeof(tuft_t) * NEAR_CAPACITY * TILES_AT_ONCE);
	scatter->groups = SDL_malloc(sizeof(uint32_t) * 2 * MOST_GROUPS);
	made = !mesh.failed && scatter->tiles != NULL && scatter->laid != NULL && scatter->groups != NULL && make_pipelines(scatter);
	if (made)
	{
		scatter->vertex_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, mesh.vertex_count * (uint32_t)sizeof(tuft_vertex_t));
		scatter->index_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, mesh.index_count * (uint32_t)sizeof(uint32_t));
		scatter->tuft_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)TUFT_ROOM * (uint32_t)sizeof(tuft_t));
		scatter->group_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, sizeof(uint32_t) * 2 * MOST_GROUPS);
		scatter->shown_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			shown_first * SHOWN_WORDS * (uint32_t)sizeof(uint32_t));
		scatter->count_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, sizeof(arguments));
		scatter->argument_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDIRECT, sizeof(arguments));
		made = scatter->vertex_buffer != NULL && scatter->index_buffer != NULL && scatter->tuft_buffer != NULL && scatter->group_buffer != NULL
			&& scatter->shown_buffer != NULL && scatter->count_buffer != NULL && scatter->argument_buffer != NULL;
	}
	if (made)
	{
		gpu_vram_name(scatter->tuft_buffer, "scatter trial");
		gpu_vram_name(scatter->shown_buffer, "scatter trial");
		gpu_upload_buffer(scatter->vertex_buffer, 0, mesh.vertices, sizeof(tuft_vertex_t) * mesh.vertex_count);
		gpu_upload_buffer(scatter->index_buffer, 0, mesh.indices, sizeof(uint32_t) * mesh.index_count);
		gpu_upload_buffer(scatter->count_buffer, 0, arguments, sizeof(arguments));
		// (made on first use: here, not by many threads at once)
		noise_lattice();
		scatter->look = look;
		scatter->on = true;
	}
	SDL_free(mesh.vertices);
	SDL_free(mesh.indices);
	if (!made)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "The trial scatter: its shaders or buffers are not there; no grass");
		scatter_test_stop(scatter);
	}
	return made;
}

// Lays the tiles round the eye that are not there yet, or whose ground
// changed, the nearest first, a few a frame
static void lay_tiles(scatter_test_t *scatter, const terrain_t *terrain, const layer_t *layer, vec3_t eye)
{
	int32_t eye_x = (int32_t)SDL_floorf(eye.x / layer->tile_meters);
	int32_t eye_z = (int32_t)SDL_floorf(eye.z / layer->tile_meters);
	uint64_t now = SDL_GetTicks();
	int chosen[TILES_AT_ONCE];
	float distances[TILES_AT_ONCE];
	int chosen_count = 0;
	int missing = 0;

	for (int slot = 0; slot < layer->tiles_a_side * layer->tiles_a_side; slot++)
	{
		scatter_tile_t *tile = &scatter->tiles[layer->first_tile + slot];
		int32_t x = scatter_tile_of_slot(layer->tiles_a_side, slot % layer->tiles_a_side, eye_x);
		int32_t z = scatter_tile_of_slot(layer->tiles_a_side, slot / layer->tiles_a_side, eye_z);
		float distance;
		int at;

		if (tile->x != x || tile->z != z)
		{
			tile->x = x;
			tile->z = z;
			tile->placed = false;
			tile->laid = false;
			tile->again_ticks = 0;
		}
		if (tile->placed && (tile->ground_revision == tile_revision(terrain, layer, tile)
			|| (tile->again_ticks != 0 && now < tile->again_ticks + TILE_AGAIN_MILLISECONDS)))
		{
			continue;
		}
		missing++;
		// (kept in order, the nearest first)
		distance = scatter_square_distance((float)tile->x * layer->tile_meters, (float)tile->z * layer->tile_meters, layer->tile_meters, eye);
		if (chosen_count == TILES_AT_ONCE && distance >= distances[chosen_count - 1])
		{
			continue;
		}
		at = chosen_count < TILES_AT_ONCE ? chosen_count++ : chosen_count - 1;
		for (; at > 0 && distances[at - 1] > distance; at--)
		{
			distances[at] = distances[at - 1];
			chosen[at] = chosen[at - 1];
		}
		distances[at] = distance;
		chosen[at] = slot;
	}
	if (missing >= MANY_TILES_MISSING)
	{
#pragma omp parallel for schedule(dynamic)
		for (int i = 0; i < chosen_count; i++)
		{
			place_tile(terrain, &looks[scatter->look], layer, scatter->stones, &scatter->tiles[layer->first_tile + chosen[i]], (tuft_t *)scatter->laid + (size_t)(i * layer->capacity));
		}
	}
	else
	{
		chosen_count = SDL_min(chosen_count, TILES_A_FRAME);
		for (int i = 0; i < chosen_count; i++)
		{
			place_tile(terrain, &looks[scatter->look], layer, scatter->stones, &scatter->tiles[layer->first_tile + chosen[i]], (tuft_t *)scatter->laid + (size_t)(i * layer->capacity));
		}
	}
	for (int i = 0; i < chosen_count; i++)
	{
		scatter_tile_t *tile = &scatter->tiles[layer->first_tile + chosen[i]];

		// (laid once already: again)
		tile->again_ticks = tile->laid ? now : 0;
		tile->laid = true;
		gpu_upload_buffer(scatter->tuft_buffer, (layer->first_tuft + (uint32_t)(chosen[i] * layer->capacity)) * (uint32_t)sizeof(tuft_t),
			(tuft_t *)scatter->laid + (size_t)(i * layer->capacity), sizeof(tuft_t) * tile->below[256]);
	}
}

// The tiles in view, each cut into groups of CULL_THREADS tufts, as many
// as can show at its nearest: the groups' first tufts and counts, uploaded.
// How many groups
static uint32_t gather_groups(scatter_test_t *scatter, const frustum_t *frustum, vec3_t eye)
{
	uint32_t group_count = 0;

	for (int index = 0; index < TILE_COUNT; index++)
	{
		const scatter_tile_t *tile = &scatter->tiles[index];
		const layer_t *layer = &layers[index < NEAR_TILES ? 0 : 1];
		uint32_t first_tuft = layer->first_tuft + (uint32_t)((index - layer->first_tile) * layer->capacity);
		float reach = layer->clumps ? SCATTER_TEST_CLUMP_REACH_METERS : SCATTER_TEST_REACH_METERS;
		float around = layer->clumps ? 1.6f : 0.6f;
		float low[3] = { (float)tile->x * layer->tile_meters - around, tile->lowest - 0.3f, (float)tile->z * layer->tile_meters - around };
		float high[3] = { low[0] + layer->tile_meters + 2.0f * around, tile->highest + 1.2f, low[2] + layer->tile_meters + 2.0f * around };
		float distance;
		float kept;
		uint32_t count;

		if (!tile->placed || tile->below[256] == 0)
		{
			continue;
		}
		distance = scatter_square_distance((float)tile->x * layer->tile_meters, (float)tile->z * layer->tile_meters, layer->tile_meters, eye);
		if (distance >= reach || !scatter_box_seen(frustum, low, high)
			|| (layer->clumps && distance + 1.42f * layer->tile_meters < CLUMPS_FROM_METERS))
		{
			continue;
		}
		// (as scatter_test.comp has it, from the nearest it can be: never fewer)
		kept = layer->clumps ? 1.0f - smooth(CLUMPS_FADE_METERS, reach, distance)
			: SDL_min(FULL_METERS / SDL_max(distance, 0.01f), NEAR_SHARE) * (1.0f - smooth(FADE_FROM_METERS, reach, distance));
		count = tile->below[SDL_min((int)(kept / 0.87f * 255.0f) + 2, 256)];
		for (uint32_t first = 0; first < count && group_count < MOST_GROUPS; first += CULL_THREADS)
		{
			scatter->groups[group_count * 2] = first_tuft + first;
			scatter->groups[group_count * 2 + 1] = SDL_min(count - first, (uint32_t)CULL_THREADS);
			group_count++;
		}
	}
	gpu_upload_buffer(scatter->group_buffer, 0, scatter->groups, sizeof(uint32_t) * 2 * group_count);
	return group_count;
}

// This frame's, from the gathering to the steps
static cull_uniforms_t begun;

static void dispatch(const scatter_test_t *scatter, const scatter_world_t *world, cull_uniforms_t *uniforms, int mode, uint32_t groups)
{
	// (what is not there: anything stands in, not read, as the blades' scatter has it)
	gpu_sampled_texture_t samplers[6] =
	{
		{ world->variation_texture, gpu.linear_repeat },
		{ world->sky_occlusion_texture != NULL ? world->sky_occlusion_texture : world->variation_texture, gpu.linear_clamp },
		{ world->sky_layers_texture != NULL ? world->sky_layers_texture : world->variation_texture, gpu.linear_clamp },
		{ world->cloud_shadow_texture != NULL ? world->cloud_shadow_texture : world->variation_texture, gpu.linear_repeat },
		{ world->water_texture, gpu.nearest_clamp },
		{ world->overlay_texture != NULL ? world->overlay_texture : world->variation_texture, gpu.nearest_clamp },
	};
	SDL_GPUStorageBufferReadWriteBinding read_write[2];
	gpu_buffer_t *read_only[2] = { scatter->tuft_buffer, scatter->group_buffer };
	gpu_compute_pass_t *compute;

	SDL_zeroa(read_write);
	read_write[0].buffer = scatter->shown_buffer;
	read_write[1].buffer = scatter->count_buffer;
	compute = gpu_compute_begin_described(NULL, 0, read_write, 2);
	if (compute == NULL)
	{
		return;
	}
	gpu_compute_pipeline(compute, scatter->cull_pipeline);
	gpu_compute_textures(compute, 0, samplers, 6);
	gpu_compute_read_buffers(compute, 0, read_only, 2);
	uniforms->control[0] = mode;
	gpu_compute_push_block(0, world->scene, sizeof(*world->scene));
	gpu_compute_push_block(1, uniforms, sizeof(*uniforms));
	gpu_compute_dispatch(compute, groups, 1, 1);
	gpu_compute_end(compute);
}

void scatter_test_prepare(scatter_test_t *scatter, const camera_t *camera, const terrain_t *terrain, const render_settings_t *render,
	const scatter_world_t *world, bool stones)
{
	cull_uniforms_t uniforms;
	frustum_t frustum = frustum_from_matrix(camera->view_projection);
	uint32_t group_count;

	scatter->prepared = false;
	scatter->group_count = 0;
	if (!scatter->on || terrain->materials == NULL || gpu_commands() == NULL || world->scene == NULL || world->variation_texture == NULL
		|| world->water_texture == NULL || world->far_shadow_texture == NULL || world->near_shadow_texture == NULL)
	{
		return;
	}
	// (the stones come or gone: the tufts laid anew round them)
	if (scatter->stones != stones)
	{
		scatter_test_forget(scatter);
		scatter->stones = stones;
	}
	for (int i = 0; i < LAYER_COUNT; i++)
	{
		lay_tiles(scatter, terrain, &layers[i], camera->eye_position);
	}
	group_count = gather_groups(scatter, &frustum, camera->eye_position);
	if (group_count == 0)
	{
		return;
	}
	SDL_zero(uniforms);
	for (int i = 0; i < 6; i++)
	{
		uniforms.planes[4 * i] = frustum.planes[i].a;
		uniforms.planes[4 * i + 1] = frustum.planes[i].b;
		uniforms.planes[4 * i + 2] = frustum.planes[i].c;
		uniforms.planes[4 * i + 3] = frustum.planes[i].d;
	}
	uniforms.eye[0] = camera->eye_position.x;
	uniforms.eye[1] = camera->eye_position.y;
	uniforms.eye[2] = camera->eye_position.z;
	uniforms.eye[3] = FULL_METERS;
	uniforms.levels[0] = LEVEL_1_METERS;
	uniforms.levels[1] = LEVEL_2_METERS;
	uniforms.levels[2] = (float)world->map_size;
	uniforms.levels[3] = world->cell_size_meters;
	uniforms.reach[0] = FADE_FROM_METERS;
	uniforms.reach[1] = SCATTER_TEST_REACH_METERS;
	uniforms.reach[2] = NEAR_SHARE;
	uniforms.clumps[0] = CLUMPS_FROM_METERS;
	uniforms.clumps[1] = CLUMPS_FADE_METERS;
	uniforms.clumps[2] = SCATTER_TEST_CLUMP_REACH_METERS;
	uniforms.clumps[3] = scatter->look == SCATTER_LOOK_DRY ? 1.0f : 0.0f;
	uniforms.control[1] = KIND_CLUMP * SHAPES_PER_KIND;
	uniforms.control[3] = KIND_ARID_BUNCH * SHAPES_PER_KIND;
	uniforms.snow[0] = render->snow_height_fraction;
	uniforms.snow[1] = render->snow_aspect_shift;
	uniforms.snow[2] = world->max_height_meters;
	uniforms.snow[3] = world->overlay_texture != NULL ? 1.0f : 0.0f;
	uniforms.room[0] = SHOWN_ROOM_0;
	uniforms.room[1] = SHOWN_ROOM_1;
	uniforms.room[2] = SHOWN_ROOM_2;
	uniforms.control[2] = DRAW_COUNT;
	begun = uniforms;
	scatter->group_count = group_count;
}

void scatter_test_step(scatter_test_t *scatter, const scatter_world_t *world, scatter_step_t step)
{
	const uint32_t draw_groups = (DRAW_COUNT + CULL_THREADS - 1) / CULL_THREADS;

	if (scatter->group_count == 0)
	{
		return;
	}
	switch (step)
	{
		case SCATTER_STEP_BEGIN:
			dispatch(scatter, world, &begun, MODE_BEGIN, draw_groups);
			break;
		case SCATTER_STEP_CULL:
			dispatch(scatter, world, &begun, MODE_CULL, scatter->group_count);
			break;
		case SCATTER_STEP_END:
			dispatch(scatter, world, &begun, MODE_END, draw_groups);
			break;
		case SCATTER_STEP_COPY:
		{
			gpu_copy_pass_t *copy = gpu_copy_begin();
			SDL_GPUBufferLocation source = { scatter->count_buffer, 0 };
			SDL_GPUBufferLocation destination = { scatter->argument_buffer, 0 };

			if (copy != NULL)
			{
				gpu_copy_buffer_at(copy, &source, &destination, sizeof(uint32_t) * DRAW_COUNT * DRAW_ARGUMENT_WORDS);
				gpu_copy_end(copy);
				scatter->prepared = true;
			}
			break;
		}
		default:
			break;
	}
}

void scatter_test_draw(scatter_test_t *scatter, gpu_render_pass_t *pass, const camera_t *camera, uint32_t scene_height,
	const render_settings_t *render, const scatter_world_t *world)
{
	draw_uniforms_t uniforms;

	if (!scatter->prepared || pass == NULL)
	{
		return;
	}
	SDL_zero(uniforms);
	if (world->wind_uniform != NULL)
	{
		SDL_memcpy(uniforms.wind, world->wind_uniform, sizeof(float) * 4);
		uniforms.gusts[0] = world->wind_uniform[4];
		uniforms.gusts[1] = world->wind_uniform[5];
	}
	uniforms.gusts[2] = GALE_BOW;
	uniforms.gusts[3] = render->grass_gust_sheen;
	// (the matrix's second row, without where the eye is: as long as the
	// view's own zoom, its turn changes nothing of it)
	{
		const float *m = camera->view_projection.m;
		float zoom = SDL_sqrtf(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]);

		uniforms.screen[0] = 2.0f / (SDL_max(zoom, 0.01f) * (float)SDL_max(scene_height, 1u));
	}
	gpu_pass_pipeline(pass, scatter->pipeline);
	{
		gpu_buffer_binding_t vertices[2] = { { scatter->vertex_buffer, 0 }, { scatter->shown_buffer, 0 } };
		gpu_sampled_texture_t fragment_samplers[3] =
		{
			{ world->far_shadow_texture, gpu.shadow_compare },
			{ world->near_shadow_texture, gpu.shadow_compare },
			{ world->variation_texture, gpu.linear_repeat },
		};

		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, fragment_samplers, 3);
		lights_bind(pass);
		gpu_pass_vertex_bindings(pass, 0, vertices, 2);
	}
	gpu_pass_index_buffer(pass, scatter->index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
	gpu_push_block(GPU_STAGE_VERTEX, 1, &uniforms, sizeof(uniforms));
	gpu_draw_indexed_indirect(pass, scatter->argument_buffer, 0, DRAW_COUNT);
}
