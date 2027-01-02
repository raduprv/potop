// The cliffs at the mountains' feet. See place_cliffs.h.

#include "place_cliffs.h"

#include <SDL3/SDL.h>

#include "noise.h"
#include "roads.h"

// --- What may be changed to have it otherwise -----------------------------------

// The ground is looked at on a grid this coarse, each of its heights the
// mean of its cells and of its neighbours'
#define FIELD_CELL_METERS 4.0f
// A foot of a mountain: looked at so far up and so far down from a spot,
// it climbs at least so much (meters a meter) above and at most so much
// below
#define LOOK_METERS 16.0f
#define CLIMB_LEAST 0.55f
#define CLIMB_BELOW_MOST 0.27f
// A run goes on while its next spot still climbs so much above
#define CLIMB_LEAST_ON 0.45f
// It is a mountain's: so far up it is at least so much higher, and so far
// down it is no steeper than that (meters a meter; twice as far down a
// little more: no shelf half way up a mountain)
#define MOUNTAIN_METERS 50.0f
#define MOUNTAIN_RISE_METERS 16.0f
#define PLAIN_METERS 36.0f
#define PLAIN_MOST 0.2f
// The runs and the gaps between them come from a noise this wide; higher:
// more gaps (0: about half of the feet; steeper ones have fewer)
#define RUN_NOISE_METERS 170.0f
#define RUN_GAPS -0.1f
// Two beside each other share this much of their widths
#define SIDE_BY_SIDE 0.84f
// How sharply a run may turn from one to the next (cosine)
#define TURN_MOST 0.64f
// The ground hidden in the rock stays so far under its top, the rock's
// foot so far under the ground
#define UNDER_TOP_METERS 0.8f
#define FOOT_SINK_METERS 0.2f
// The mountain right behind a cliff is at most so much over its top
#define BURIED_MOST_METERS 2.0f
// Its foot goes down to the lowest ground before it, but so much at the
// most: where that is lower still, the ground is brought up to it
#define FOOT_DOWN_MOST_METERS 0.8f
// How steeply that runs out (meters a meter), from so far off the rock on
#define RAISED_SLOPE 0.5f
#define RAISED_LEVEL_METERS 1.5f
// From one to the next beside it the foot goes up or down so much at the
// most (the ground there is made so)
#define FOOT_STEP_METERS 0.6f
// Room round a run
#define RUN_ROOM_METERS 8.0f
// How far the changed ground takes to run out: in front, to the sides,
// behind
#define FRONT_OUT_METERS 6.0f
#define SIDE_OUT_METERS 5.0f
#define BEHIND_OUT_METERS 20.0f
// How steeply the earth behind a cliff goes up from its ends to its middle,
// and down away from it where no mountain meets it (meters a meter)
#define EARTH_SLOPE 1.2f
// (and how high it is at its ends, where the mountain lies as it was)
#define EARTH_ENDS_SLOPE 0.6f
#define EARTH_AWAY_SLOPE 0.3f
// A mountain steeper than these is cut back to them: from the line of the
// wall up, behind the rock, past its ends
#define CUT_SLOPE 0.9f
#define CUT_BEHIND_SLOPE 1.2f
#define CUT_BESIDE_SLOPE 1.5f
// How many times what was changed is smoothed
#define SMOOTH_TIMES 4
// No water within so much of what is changed
#define WATER_ROOM_METERS 3.0f

// The boulders that fell there (place_boulders): a fall's middle no nearer
// to the next than this, and a noise that leaves stretches with none (never
// under a cliff)
#define FALL_ROOM_METERS 24.0f
#define FALL_NOISE_METERS 120.0f
#define FALL_GAPS 0.05f
// (so many of the cliffs have one under them, where there is room)
#define FALL_UNDER_CLIFF 0.7f
// How many lesser ones lie round its big one
#define FALL_LEAST 4
#define FALL_MOST 12
// How far they lie along the foot, up from it, and out on the plain
#define FALL_ALONG_METERS 10.0f
#define FALL_UP_METERS 3.0f
#define FALL_OUT_METERS 12.0f
// Nothing stays lying on ground steeper than this
#define BOULDER_SLOPE_MOST 0.6f
// How much of its height sinks in, and how far it leans besides the way the
// ground does (radians)
#define BOULDER_SINK_LEAST 0.04f
#define BOULDER_SINK_MOST 0.2f
#define BOULDER_LEAN_MOST 0.3f
// (sunk deeper than so much of its height to hide its foot: not there)
#define BOULDER_BURIED_MOST 0.45f
// The other rocks (place_rocks). By the water: the patches' noise, how many
// tries a coarse cell of its edge gets, no deeper than, no farther than
#define RIVER_NOISE_METERS 45.0f
#define RIVER_GAPS 0.0f
#define RIVER_TRIES 3
#define RIVER_DEEP_METERS 0.45f
#define RIVER_BANK_METERS 2.5f
// In the woods: so many trees in the 12 m round about, the patches' noise,
// how likely a coarse cell there has a stone
#define WOODS_TREES 2
#define WOODS_NOISE_METERS 70.0f
#define WOODS_GAPS 0.0f
#define WOODS_CHANCE 0.1f
// Strewn out from the mountains' feet, thinner the farther
#define LOOSE_NEAR_METERS 16.0f
#define LOOSE_FAR_METERS 150.0f
#define LOOSE_ROOM_METERS 34.0f
// Small ones all over the plain: in patches, a coarse cell's chance in and
// out of one, how many more lie by it at the most and how near
#define PLAIN_NOISE_METERS 55.0f
#define PLAIN_CHANCE_MOST 0.06f
#define PLAIN_CHANCE_LEAST 0.006f
#define PLAIN_MORE 4
#define PLAIN_REACH_METERS 4.0f
// The hill's own rock coming through the grass: from one to the next, and
// from a cliff (those nearer are place_cliffs' own)
#define OUTCROP_ROOM_METERS 110.0f
#define OUTCROP_FROM_CLIFF_METERS 45.0f
// The two places with many of a kind, one of each on a map: how far they
// reach, how many tries to fill them, and for a place to have them
#define HOODOOS_METERS 95.0f
#define HOODOOS_TRIES 420
#define CRAGS_METERS 70.0f
#define CRAGS_TRIES 320
#define FIELD_TRIES 3000
// Standing ones, in the open; the tors on hilltops; the arches: the best
// place of so many tries
#define STANDING_ROOM_METERS 260.0f
#define TOR_ROOM_METERS 350.0f
#define TOR_RISE_METERS 4.0f
#define ARCH_ROOM_METERS 400.0f
#define ARCH_TRIES 4000
// Ground that falls so much within so far is a mountain's: none of these there
#define HEIGHTS_METERS 120.0f
#define HEIGHTS_FALL_METERS 35.0f
// (object_instance_t's flatten 1, objects_update_rotation)
#define FLATTEN_RADIANS 1.4f

// --------------------------------------------------------------------------------

#define CLIFF_KINDS 6
#define OUTCROP_KINDS 4
#define KINDS (CLIFF_KINDS + OUTCROP_KINDS)
// A model's tops are kept on a grid this fine (meters at size 1)
#define TOP_CELL_METERS 0.5f
// (the ground's own cells are a meter, it goes straight from one to the
// next: what hides it is asked within so many cells of these)
#define TOP_REACH 2
// The run of rock in a column of a model, from the front: none
#define NO_WALL -1e9f

static const char *const kind_names[KINDS] = { "cliff_1", "cliff_2", "cliff_3", "cliff_4", "cliff_5", "cliff_6",
	"outcrop_1", "outcrop_2", "outcrop_3", "outcrop_4" };

#define BOULDER_KINDS 8
// (the first BOULDER_BIG_KINDS may be a fall's big one)
#define BOULDER_BIG_KINDS 4
static const char *const boulder_names[BOULDER_KINDS] = { "fallen_1", "fallen_2", "fallen_3", "fallen_4", "fallen_5", "fallen_6", "fallen_7", "fallen_8" };

// The other rocks, by where they belong
typedef enum
{
	ROCK_RIVER,                    // rolled smooth: in shallow water, on the banks
	ROCK_WOODS,                    // among the trees
	ROCK_LOOSE,                    // on the plain, out from the mountains' feet
	ROCK_PLAIN,                    // small, all over the plain
	ROCK_OUTCROP,                  // the bedrock coming through the grass
	ROCK_CRAG,                     // all in one place
	ROCK_HOODOO,                   // all in another
	ROCK_STANDING,
	ROCK_TOR,
	ROCK_ARCH,
	ROCK_SORTS
} rock_sort_t;

#define ROCK_KINDS 36
static const struct
{
	const char *name;
	rock_sort_t sort;
} rock_kinds[ROCK_KINDS] = {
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

// What a model is like, seen from above: +z its front (at size 1)
typedef struct
{
	int type;                      // -1: not there
	int columns;                   // along x
	int rows;                      // along z
	float first_x;
	float first_z;
	float *tops;                   // its highest point over each cell (0: none there)
	float *hides;                  // how high the rock before a cell, seen from its front, hides what is there
	float *wall_front;             // per column: where its wall stands (z; NO_WALL: no wall there)
	float *wall_back;              // where its rock ends behind
	float *earth;                  // how high the earth may stand behind it: no steps from a column to the next
	int first_column;              // those with a wall
	int last_column;
	float stones_front;            // how far out its loose stones lie (z)
	float back_top;                // the highest of earth
	float deep;                    // the mean from front to back
} cliff_shape_t;

typedef struct
{
	int kind;
	float x;
	float z;
	float out_x;                   // the way it faces
	float out_z;
	float scale;
	float foot;                    // the ground's height at its foot (meters)
	float stands;                  // the lowest its foot may be seen from, once all the ground is fitted
} cliff_spot_t;

typedef struct
{
	objects_t *objects;
	terrain_t *terrain;
	const water_t *water;
	float map_meters;
	cliff_shape_t shapes[KINDS];
	int boulder_types[BOULDER_KINDS]; // -1: not there
	int rock_types[ROCK_KINDS];    // (and here)
	int field_size;
	float *field;                  // the coarse heights (meters)
	uint8_t *taken;                // per coarse cell: what was built or laid out is there (1), a cliff (2), room round a run that is done (4)
	noise_context_t noise;
	random_t random;
	cliff_spot_t *spots;
	int spot_count;
	int spot_capacity;
	int run_first;                 // the spot the run being made began with
} place_t;

static float smooth_between(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

static float mix_float(float from, float to, float share)
{
	return from + (to - from) * share;
}

// --- The models -----------------------------------------------------------------

static void shape_free(cliff_shape_t *shape)
{
	SDL_free(shape->tops);
	SDL_free(shape->hides);
	SDL_free(shape->wall_front);
	SDL_free(shape->wall_back);
	SDL_free(shape->earth);
	shape->tops = NULL;
	shape->hides = NULL;
	shape->wall_front = NULL;
	shape->wall_back = NULL;
	shape->earth = NULL;
}

// The highest point of the model over each cell, from its solid triangles
static void shape_tops(cliff_shape_t *shape, const object_model_t *model, float *tops)
{
	for (int i = 0; i + 2 < model->collision_index_count; i += 3)
	{
		const float *a = &model->collision_positions[(size_t)model->collision_indices[i] * 3];
		const float *b = &model->collision_positions[(size_t)model->collision_indices[i + 1] * 3];
		const float *c = &model->collision_positions[(size_t)model->collision_indices[i + 2] * 3];
		float double_area = (b[0] - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (b[2] - a[2]);
		int low_x = (int)SDL_floorf((SDL_min(a[0], SDL_min(b[0], c[0])) - shape->first_x) / TOP_CELL_METERS - 0.5f);
		int high_x = (int)SDL_ceilf((SDL_max(a[0], SDL_max(b[0], c[0])) - shape->first_x) / TOP_CELL_METERS - 0.5f);
		int low_z = (int)SDL_floorf((SDL_min(a[2], SDL_min(b[2], c[2])) - shape->first_z) / TOP_CELL_METERS - 0.5f);
		int high_z = (int)SDL_ceilf((SDL_max(a[2], SDL_max(b[2], c[2])) - shape->first_z) / TOP_CELL_METERS - 0.5f);

		if (SDL_fabsf(double_area) < 1e-9f)
		{
			continue;
		}
		for (int row = SDL_max(low_z, 0); row <= SDL_min(high_z, shape->rows - 1); row++)
		{
			for (int column = SDL_max(low_x, 0); column <= SDL_min(high_x, shape->columns - 1); column++)
			{
				float x = shape->first_x + ((float)column + 0.5f) * TOP_CELL_METERS;
				float z = shape->first_z + ((float)row + 0.5f) * TOP_CELL_METERS;
				float share_b = ((x - a[0]) * (c[2] - a[2]) - (c[0] - a[0]) * (z - a[2])) / double_area;
				float share_c = ((b[0] - a[0]) * (z - a[2]) - (x - a[0]) * (b[2] - a[2])) / double_area;

				if (share_b >= 0.0f && share_c >= 0.0f && share_b + share_c <= 1.0f)
				{
					float *top = &tops[row * shape->columns + column];

					*top = SDL_max(*top, a[1] + share_b * (b[1] - a[1]) + share_c * (c[1] - a[1]));
				}
			}
		}
	}
}

static bool shape_make(cliff_shape_t *shape, const object_model_t *model)
{
	float *running;
	float highest = 0.0f;
	float wall_least;
	int walls = 0;

	// (a margin of a cell round it: nothing there)
	shape->first_x = model->bounds_minimum.x - TOP_CELL_METERS;
	shape->first_z = model->bounds_minimum.z - TOP_CELL_METERS;
	shape->columns = (int)SDL_ceilf((model->bounds_maximum.x - shape->first_x) / TOP_CELL_METERS) + 1;
	shape->rows = (int)SDL_ceilf((model->bounds_maximum.z - shape->first_z) / TOP_CELL_METERS) + 1;
	shape->tops = SDL_calloc((size_t)shape->columns * (size_t)shape->rows, sizeof(float));
	shape->wall_front = SDL_calloc((size_t)shape->columns, sizeof(float));
	shape->wall_back = SDL_calloc((size_t)shape->columns, sizeof(float));
	shape->earth = SDL_calloc((size_t)shape->columns, sizeof(float));
	shape->hides = SDL_calloc((size_t)shape->columns * (size_t)shape->rows, sizeof(float));
	running = SDL_calloc((size_t)shape->columns * (size_t)shape->rows, sizeof(float));
	if (shape->tops == NULL || shape->wall_front == NULL || shape->wall_back == NULL || shape->earth == NULL || shape->hides == NULL
		|| running == NULL)
	{
		SDL_free(running);
		return false;
	}
	shape_tops(shape, model, shape->tops);
	// From the front back, the highest so far of each column: what stands
	// no higher is not seen from before it
	for (int column = 0; column < shape->columns; column++)
	{
		float so_far = 0.0f;

		for (int row = shape->rows - 1; row >= 0; row--)
		{
			so_far = SDL_max(so_far, shape->tops[row * shape->columns + column]);
			running[row * shape->columns + column] = so_far;
		}
		highest = SDL_max(highest, so_far);
	}
	for (int row = 0; row < shape->rows; row++)
	{
		for (int column = 0; column < shape->columns; column++)
		{
			float least = 1e9f;

			for (int x = column - TOP_REACH; x <= column + TOP_REACH; x++)
			{
				least = SDL_min(least, x >= 0 && x < shape->columns && row + TOP_REACH < shape->rows ? running[(row + TOP_REACH) * shape->columns + x] : 0.0f);
			}
			shape->hides[row * shape->columns + column] = least;
		}
	}
	SDL_free(running);
	wall_least = SDL_min(1.6f, 0.4f * highest);
	shape->first_column = shape->columns;
	shape->last_column = -1;
	shape->stones_front = model->bounds_maximum.z;
	for (int column = 0; column < shape->columns; column++)
	{
		int front = -1;
		int back = -1;

		for (int row = shape->rows - 1; row >= 0; row--)
		{
			if (shape->tops[row * shape->columns + column] >= wall_least)
			{
				front = front < 0 ? row : front;
				back = row;
			}
		}
		shape->wall_front[column] = NO_WALL;
		if (front < 0 || front - back < 1)
		{
			continue;
		}
		shape->wall_front[column] = shape->first_z + ((float)front + 0.5f) * TOP_CELL_METERS;
		shape->wall_back[column] = shape->first_z + ((float)back + 0.5f) * TOP_CELL_METERS;
		shape->first_column = SDL_min(shape->first_column, column);
		shape->last_column = column;
		shape->deep += shape->wall_front[column] - shape->wall_back[column];
		walls++;
	}
	if (walls < 3)
	{
		return false;
	}
	shape->deep /= (float)walls;
	// (a column with no wall among those that have one: as the one before)
	for (int column = shape->first_column + 1; column < shape->last_column; column++)
	{
		if (shape->wall_front[column] <= NO_WALL)
		{
			shape->wall_front[column] = shape->wall_front[column - 1];
			shape->wall_back[column] = shape->wall_back[column - 1];
		}
	}
	// The earth behind it: under what hides it there, as the mountain lies
	// at its ends, up from them no steeper than earth lies
	for (int column = shape->first_column; column <= shape->last_column; column++)
	{
		int back = clamp_int((int)((shape->wall_back[column] - shape->first_z) / TOP_CELL_METERS), 0, shape->rows - 1);

		shape->earth[column] = SDL_max(shape->hides[back * shape->columns + column] - UNDER_TOP_METERS,
			EARTH_ENDS_SLOPE * (shape->wall_front[column] - shape->wall_back[column]));
	}
	for (int column = shape->first_column; column <= shape->last_column; column++)
	{
		float before = column > shape->first_column ? shape->earth[column - 1] : shape->earth[column];

		shape->earth[column] = SDL_min(shape->earth[column], before + EARTH_SLOPE * TOP_CELL_METERS);
	}
	for (int column = shape->last_column; column >= shape->first_column; column--)
	{
		float after = column < shape->last_column ? shape->earth[column + 1] : shape->earth[column];

		shape->earth[column] = SDL_min(shape->earth[column], after + EARTH_SLOPE * TOP_CELL_METERS);
		shape->back_top = SDL_max(shape->back_top, shape->earth[column]);
	}
	return true;
}

static float shape_half_width(const cliff_shape_t *shape)
{
	return 0.5f * (float)(shape->last_column - shape->first_column + 1) * TOP_CELL_METERS;
}

// Where the middle of its wall is, from its origin (x)
static float shape_middle(const cliff_shape_t *shape)
{
	return shape->first_x + 0.5f * (float)(shape->first_column + shape->last_column + 1) * TOP_CELL_METERS;
}

// --- The mountains' feet --------------------------------------------------------

static bool make_field(place_t *place)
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

static float field_at(const place_t *place, float x, float z)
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
static bool way_up(const place_t *place, float x, float z, float *up_x, float *up_z)
{
	const float span = 8.0f;
	float slope_x = field_at(place, x + span, z) - field_at(place, x - span, z);
	float slope_z = field_at(place, x, z + span) - field_at(place, x, z - span);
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
static float foot_score(const place_t *place, float x, float z, float up_x, float up_z, float climb_least, float *climb_out)
{
	float here = field_at(place, x, z);
	float above = (field_at(place, x + up_x * LOOK_METERS, z + up_z * LOOK_METERS) - here) / LOOK_METERS;
	float below = (here - field_at(place, x - up_x * LOOK_METERS, z - up_z * LOOK_METERS)) / LOOK_METERS;

	*climb_out = above;
	if (above < climb_least || below > CLIMB_BELOW_MOST
		|| field_at(place, x + up_x * MOUNTAIN_METERS, z + up_z * MOUNTAIN_METERS) - here < MOUNTAIN_RISE_METERS
		|| here - field_at(place, x - up_x * PLAIN_METERS, z - up_z * PLAIN_METERS) > PLAIN_MOST * PLAIN_METERS
		|| here - field_at(place, x - up_x * 2.0f * PLAIN_METERS, z - up_z * 2.0f * PLAIN_METERS) > 2.4f * PLAIN_MOST * PLAIN_METERS)
	{
		return -1.0f;
	}
	return above - SDL_max(below, 0.0f);
}

// The ground itself so far up (or down) from a spot, the mean of it some
// meters to both sides
static float ground_along(const place_t *place, float x, float z, float up_x, float up_z, float along)
{
	float sum = 0.0f;

	for (int k = -2; k <= 2; k++)
	{
		sum += terrain_sample_height_meters(place->terrain, x + up_x * along - up_z * 2.0f * (float)k, z + up_z * along + up_x * 2.0f * (float)k);
	}
	return sum / 5.0f;
}

// The foot nearest to a spot, up or down the slope from it: moved there,
// its way up told. False: there is none
static bool snap_to_foot(const place_t *place, float *x, float *z, float *up_x, float *up_z, float *climb_out)
{
	float best = 0.0f;
	float best_x = 0.0f;
	float best_z = 0.0f;

	if (!way_up(place, *x, *z, up_x, up_z))
	{
		return false;
	}
	for (float along = -10.0f; along <= 10.0f; along += 1.0f)
	{
		float at_x = *x + *up_x * along;
		float at_z = *z + *up_z * along;
		float climb;
		// (rather a near one than one a little better far off)
		float score = foot_score(place, at_x, at_z, *up_x, *up_z, CLIMB_LEAST_ON, &climb) - 0.01f * SDL_fabsf(along);

		if (score > best)
		{
			best = score;
			best_x = at_x;
			best_z = at_z;
			*climb_out = climb;
		}
	}
	if (best <= 0.0f)
	{
		return false;
	}
	*x = best_x;
	*z = best_z;
	if (!way_up(place, *x, *z, up_x, up_z))
	{
		return false;
	}
	// The coarse heights tell it to within some meters: where the ground
	// itself begins to climb, from below
	for (float along = -12.0f; along <= 8.0f; along += 0.5f)
	{
		float here = ground_along(place, *x, *z, *up_x, *up_z, along);

		if (ground_along(place, *x, *z, *up_x, *up_z, along + 3.0f) - here >= 3.0f * CLIMB_LEAST_ON
			&& ground_along(place, *x, *z, *up_x, *up_z, along + 8.0f) - here >= 8.0f * CLIMB_LEAST_ON)
		{
			*x += *up_x * along;
			*z += *up_z * along;
			return true;
		}
	}
	return false;
}

// --- What is there already ------------------------------------------------------

static void mark_taken(place_t *place, float x, float z, float radius, uint8_t what)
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
static bool any_taken(const place_t *place, float x, float z, float radius, uint8_t what)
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
static bool is_nature(const place_t *place, const object_instance_t *instance)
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
	return place->objects->types.types[instance->type].spawn_per_hectare > 0.0f;
}

static int kind_of_type(const place_t *place, int type)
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
static void mark_built(place_t *place)
{
	const objects_t *objects = place->objects;
	const terrain_t *terrain = place->terrain;

	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		int model = objects->types.types[instance->type].model;

		if ((instance->state & OBJECT_STATE_DEAD) == 0 && model >= 0 && !is_nature(place, instance)
			&& kind_of_type(place, instance->type) < 0)
		{
			mark_taken(place, instance->x, instance->z, objects->models[model].horizontal_radius * instance->scale + 1.0f, 1);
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

static bool any_water(const place_t *place, float x, float z, float radius)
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

// --- The runs -------------------------------------------------------------------

// How far from its middle a cliff's ground is changed at the most
static float spot_reach(const cliff_shape_t *shape, float scale)
{
	return SDL_max(shape_half_width(shape) * scale + SIDE_OUT_METERS, (shape->deep + SDL_max(shape->stones_front, 0.0f)) * scale + BEHIND_OUT_METERS);
}

// The height of the ground before a foot: the mean along its width
static float foot_height(const place_t *place, float x, float z, float out_x, float out_z, float half_width)
{
	float sum = 0.0f;

	for (int k = -2; k <= 2; k++)
	{
		float across = half_width * 0.45f * (float)k;

		sum += terrain_sample_height_meters(place->terrain, x + out_x * 1.5f + out_z * across, z + out_z * 1.5f - out_x * across);
	}
	return sum / 5.0f;
}

// How high the mountain stands over a foot so far behind it: the least of
// a width's middle and both its sides
static float risen_behind(const place_t *place, float x, float z, float up_x, float up_z, float half_width, float behind)
{
	float least = 1e9f;

	for (int k = -1; k <= 1; k++)
	{
		float across = 0.75f * half_width * (float)k;

		least = SDL_min(least, terrain_sample_height_meters(place->terrain, x + up_x * behind - up_z * across, z + up_z * behind + up_x * across));
	}
	return least - ground_along(place, x, z, up_x, up_z, -1.5f);
}

// The kind that goes best with a place: as high at its back as the
// mountain is there, or a little less; not the one beside it again
static int pick_kind(place_t *place, float x, float z, float up_x, float up_z, bool outcrop, int not_this)
{
	float best = 1e9f;
	int picked = -1;

	for (int k = outcrop ? CLIFF_KINDS : 0; k < (outcrop ? KINDS : CLIFF_KINDS); k++)
	{
		const cliff_shape_t *shape = &place->shapes[k];
		float behind;
		float risen;
		float off;

		if (shape->type < 0)
		{
			continue;
		}
		behind = shape->deep + 2.5f;
		risen = risen_behind(place, x, z, up_x, up_z, shape_half_width(shape), behind);
		off = shape->back_top - risen;
		// (too high stands out like a tooth: worse than too low)
		off = off > 0.0f ? 1.6f * off : -off;
		off += 2.5f * random_float(&place->random) + (k == not_this ? 4.0f : 0.0f);
		if (off < best)
		{
			best = off;
			picked = k;
		}
	}
	return picked;
}

static bool add_spot(place_t *place, const cliff_spot_t *spot)
{
	if (place->spot_count >= place->spot_capacity)
	{
		int capacity = SDL_max(place->spot_capacity * 2, 256);
		cliff_spot_t *grown = SDL_realloc(place->spots, sizeof(cliff_spot_t) * (size_t)capacity);

		if (grown == NULL)
		{
			return false;
		}
		place->spots = grown;
		place->spot_capacity = capacity;
	}
	place->spots[place->spot_count++] = *spot;
	return true;
}

// A cliff (or an outcrop) at a foot, if there is room for it
static bool try_spot(place_t *place, float x, float z, float up_x, float up_z, bool outcrop, int not_this, cliff_spot_t *spot)
{
	int kind = pick_kind(place, x, z, up_x, up_z, outcrop, not_this);
	const cliff_shape_t *shape;
	const object_type_t *type;
	float half_width;
	float reach;

	if (kind < 0)
	{
		return false;
	}
	shape = &place->shapes[kind];
	type = &place->objects->types.types[shape->type];
	spot->kind = kind;
	spot->scale = mix_float(type->scale_minimum, type->scale_maximum, random_float(&place->random));
	half_width = shape_half_width(shape) * spot->scale;
	reach = spot_reach(shape, spot->scale);
	if (x < reach || z < reach || x > place->map_meters - reach || z > place->map_meters - reach
		|| any_taken(place, x, z, SDL_max(half_width, shape->deep * spot->scale) + 2.0f, 1) || any_taken(place, x, z, half_width, 4)
		|| any_water(place, x, z, reach + WATER_ROOM_METERS))
	{
		return false;
	}
	spot->x = x;
	spot->z = z;
	spot->out_x = -up_x;
	spot->out_z = -up_z;
	spot->foot = foot_height(place, x, z, spot->out_x, spot->out_z, half_width);
	// (no mountain behind all of it: the ground heaped up to its top would
	// be a hump of its own)
	if (risen_behind(place, x, z, up_x, up_z, half_width, (shape->deep + 7.0f) * spot->scale) < shape->back_top * spot->scale - 1.5f)
	{
		return false;
	}
	// (a mountain so steep there that it stands over the cliff as a wall
	// of earth: no)
	return ground_along(place, x, z, up_x, up_z, (shape->deep + 2.0f) * spot->scale) - spot->foot < shape->back_top * spot->scale + BURIED_MOST_METERS + 1.0f;
}

// On along a foot from a cliff, to one side (1, -1)
static bool run_on(place_t *place, cliff_spot_t from, float side)
{
	for (;;)
	{
		float half_from = shape_half_width(&place->shapes[from.kind]) * from.scale;
		cliff_spot_t next;
		float x = from.x;
		float z = from.z;
		float up_x;
		float up_z;
		float climb = 0.0f;
		float step_x = -from.out_z * side;
		float step_z = from.out_x * side;
		// (half of the one before, half of a middling one: moved up to it
		// once it is known which)
		float step = (half_from + 6.5f) * SIDE_BY_SIDE;
		bool ends = false;

		x += step_x * step;
		z += step_z * step;
		if (!snap_to_foot(place, &x, &z, &up_x, &up_z, &climb) || -(up_x * from.out_x + up_z * from.out_z) < TURN_MOST
			|| any_taken(place, x, z, 1.0f, 2))
		{
			return true;
		}
		ends = noise_simplex(&place->noise, x / RUN_NOISE_METERS, z / RUN_NOISE_METERS) + 1.2f * (climb - CLIMB_LEAST) < RUN_GAPS;
		if (!try_spot(place, x, z, up_x, up_z, ends, from.kind, &next))
		{
			return true;
		}
		{
			float half_next = shape_half_width(&place->shapes[next.kind]) * next.scale;
			float move = (half_from + half_next) * SIDE_BY_SIDE - SDL_sqrtf((x - from.x) * (x - from.x) + (z - from.z) * (z - from.z));

			next.x += next.out_z * -side * move;
			next.z += next.out_x * side * move;
			next.foot = foot_height(place, next.x, next.z, next.out_x, next.out_z, half_next);
			// (beside each other their feet are near one height)
			if (SDL_fabsf(next.foot - from.foot) > 3.0f)
			{
				return true;
			}
			next.foot = SDL_clamp(next.foot, from.foot - FOOT_STEP_METERS, from.foot + FOOT_STEP_METERS);
			if (!add_spot(place, &next))
			{
				return false;
			}
			mark_taken(place, next.x, next.z, half_next * 0.8f, 2);
		}
		if (ends)
		{
			return true;
		}
		from = next;
	}
}

typedef struct
{
	float score;
	int cell;
} candidate_t;

static int compare_candidates(const void *a, const void *b)
{
	const candidate_t *first = a;
	const candidate_t *second = b;

	return first->score != second->score ? (first->score > second->score ? -1 : 1) : first->cell - second->cell;
}

static bool find_spots(place_t *place, int *runs_out)
{
	int size = place->field_size;
	candidate_t *candidates = NULL;
	int count = 0;
	int capacity = 0;

	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			float x = ((float)i + 0.5f) * FIELD_CELL_METERS;
			float z = ((float)j + 0.5f) * FIELD_CELL_METERS;
			float up_x;
			float up_z;
			float climb;
			float score;

			if (!way_up(place, x, z, &up_x, &up_z))
			{
				continue;
			}
			score = foot_score(place, x, z, up_x, up_z, CLIMB_LEAST, &climb);
			if (score <= 0.0f || noise_simplex(&place->noise, x / RUN_NOISE_METERS, z / RUN_NOISE_METERS) + 1.2f * (climb - CLIMB_LEAST) < RUN_GAPS)
			{
				continue;
			}
			if (count >= capacity)
			{
				candidate_t *grown;

				capacity = SDL_max(capacity * 2, 4096);
				grown = SDL_realloc(candidates, sizeof(candidate_t) * (size_t)capacity);
				if (grown == NULL)
				{
					SDL_free(candidates);
					return false;
				}
				candidates = grown;
			}
			candidates[count].score = score;
			candidates[count++].cell = j * size + i;
		}
	}
	if (count > 0)
	{
		SDL_qsort(candidates, (size_t)count, sizeof(candidate_t), compare_candidates);
	}
	for (int n = 0; n < count; n++)
	{
		float x = ((float)(candidates[n].cell % size) + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)(candidates[n].cell / size) + 0.5f) * FIELD_CELL_METERS;
		float up_x;
		float up_z;
		float climb;
		cliff_spot_t spot;

		if (!snap_to_foot(place, &x, &z, &up_x, &up_z, &climb) || any_taken(place, x, z, 16.0f, 2)
			|| !try_spot(place, x, z, up_x, up_z, false, -1, &spot))
		{
			continue;
		}
		place->run_first = place->spot_count;
		if (!add_spot(place, &spot))
		{
			SDL_free(candidates);
			return false;
		}
		mark_taken(place, spot.x, spot.z, shape_half_width(&place->shapes[spot.kind]) * spot.scale * 0.8f, 2);
		(*runs_out)++;
		if (!run_on(place, spot, 1.0f) || !run_on(place, spot, -1.0f))
		{
			SDL_free(candidates);
			return false;
		}
		for (int k = place->run_first; k < place->spot_count; k++)
		{
			const cliff_spot_t *done = &place->spots[k];

			mark_taken(place, done->x, done->z, shape_half_width(&place->shapes[done->kind]) * done->scale + RUN_ROOM_METERS, 4);
		}
	}
	SDL_free(candidates);
	return true;
}

// --- The ground -----------------------------------------------------------------

// A spot of the map as a cliff has it: across it, and out from it (meters
// at size 1), in which of its columns, how far past them (meters)
typedef struct
{
	float out;
	int column;
	float beside;
	float top;                     // the rock's there, at size 1 (0: none)
	float hides;                   // how high the rock before it hides what is there, at size 1
} cliff_place_t;

static cliff_place_t place_on_cliff(const cliff_shape_t *shape, const cliff_spot_t *spot, float x, float z)
{
	float offset_x = x - spot->x;
	float offset_z = z - spot->z;
	// (its +x: its front turned a quarter; the spot is the middle of its wall)
	float across = (offset_x * spot->out_z - offset_z * spot->out_x) / spot->scale + shape_middle(shape);
	cliff_place_t at;
	int column = (int)SDL_floorf((across - shape->first_x) / TOP_CELL_METERS);
	int row;

	at.out = (offset_x * spot->out_x + offset_z * spot->out_z) / spot->scale;
	at.column = clamp_int(column, shape->first_column, shape->last_column);
	at.beside = (float)SDL_abs(column - at.column) * TOP_CELL_METERS * spot->scale;
	row = (int)SDL_floorf((at.out - shape->first_z) / TOP_CELL_METERS);
	at.top = column >= 0 && column < shape->columns && row >= 0 && row < shape->rows ? shape->tops[row * shape->columns + column] : 0.0f;
	// (behind it: as its last row)
	at.hides = column >= 0 && column < shape->columns && row < shape->rows ? shape->hides[SDL_max(row, 0) * shape->columns + column] : 0.0f;
	return at;
}

// The ground fitted to a cliff; or, held_only, only kept out of its front
// and under its top (after the others' ground was fitted to them)
static void fit_ground(place_t *place, const cliff_spot_t *spot, bool held_only)
{
	terrain_t *terrain = place->terrain;
	const cliff_shape_t *shape = &place->shapes[spot->kind];
	float cell = terrain->cell_size_meters;
	float reach = spot_reach(shape, spot->scale) * 1.3f;
	int32_t bounds[4] = {
		clamp_int((int32_t)((spot->x - reach) / cell), 0, terrain->size - 1), clamp_int((int32_t)((spot->z - reach) / cell), 0, terrain->size - 1),
		clamp_int((int32_t)((spot->x + reach) / cell) + 1, 0, terrain->size - 1),
		clamp_int((int32_t)((spot->z + reach) / cell) + 1, 0, terrain->size - 1) };

	for (int32_t j = bounds[1]; j <= bounds[3]; j++)
	{
		for (int32_t i = bounds[0]; i <= bounds[2]; i++)
		{
			cliff_place_t at = place_on_cliff(shape, spot, (float)i * cell, (float)j * cell);
			int32_t *units = &terrain->heights[terrain_index(terrain, i, j)];
			float now = (float)((double)*units / (double)TERRAIN_HEIGHT_UNITS_PER_METER);
			float front = shape->wall_front[at.column];
			float back = shape->wall_back[at.column];
			float then = now;

			if (at.out > front)
			{
				// Before its wall: level, as far as its stones lie, then
				// out to what was there
				float beside = 1.0f - smooth_between(0.0f, SIDE_OUT_METERS, at.beside);
				float away = (at.out - SDL_max(shape->stones_front, front + 1.0f)) * spot->scale;
				float level = beside * (1.0f - smooth_between(0.0f, FRONT_OUT_METERS, away));

				if (beside <= 0.0f)
				{
					continue;
				}
				then = mix_float(now, spot->foot, level);
				if (held_only)
				{
					// (right before the wall alone)
					then = at.beside <= 0.0f && (at.out - front) * spot->scale < 2.5f ? SDL_min(now, spot->foot) : now;
				}
			}
			else
			{
				float in = (front - at.out) * spot->scale;
				float deep = (front - back) * spot->scale;
				float past = SDL_max(in - deep, 0.0f);
				// A mountain is cut back where it would stand out of the
				// rock: never by a step
				float most = spot->foot + SDL_max(at.hides * spot->scale - UNDER_TOP_METERS, CUT_SLOPE * in) + CUT_BEHIND_SLOPE * past
					+ CUT_BESIDE_SLOPE * at.beside;
				// The earth behind it, up out of sight in the rock, then
				// on till the mountain is higher, or down and out
				float earth = spot->foot + shape->earth[at.column] * spot->scale * smooth_between(0.2f * deep, SDL_max(0.9f * deep, 0.5f), in)
					- EARTH_AWAY_SLOPE * SDL_max(past - 1.0f, 0.0f) - EARTH_SLOPE * at.beside;

				then = SDL_min(held_only ? now : SDL_max(now, earth), most);
			}
			*units = (int32_t)SDL_lround((double)then * (double)TERRAIN_HEIGHT_UNITS_PER_METER);
		}
	}
	terrain_fix_layers(terrain, bounds[0], bounds[1], bounds[2], bounds[3]);
	terrain_mark_cells_changed(terrain, bounds[0], bounds[1], bounds[2], bounds[3]);
}

// What was changed since 'before', smoothed a little: where one cliff's
// ground meets another's, or what was there
static bool smooth_changed(place_t *place, const int32_t *before)
{
	terrain_t *terrain = place->terrain;
	int32_t size = terrain->size;
	int32_t count = 0;
	int32_t filled = 0;
	int32_t *cells;
	int32_t *heights;

	for (int32_t i = 0; i < size * size; i++)
	{
		count += terrain->heights[i] != before[i] ? 1 : 0;
	}
	cells = SDL_malloc((size_t)SDL_max(count, 1) * sizeof(int32_t));
	heights = SDL_malloc((size_t)SDL_max(count, 1) * sizeof(int32_t));
	if (cells == NULL || heights == NULL)
	{
		SDL_free(cells);
		SDL_free(heights);
		return false;
	}
	for (int32_t i = 0; i < size * size; i++)
	{
		if (terrain->heights[i] != before[i] && i % size > 0 && i % size < size - 1 && i / size > 0 && i / size < size - 1)
		{
			cells[filled++] = i;
		}
	}
	for (int time = 0; time < SMOOTH_TIMES; time++)
	{
		for (int32_t n = 0; n < filled; n++)
		{
			int64_t sum = 0;

			for (int k = 0; k < 9; k++)
			{
				sum += terrain->heights[cells[n] + (k / 3 - 1) * size + k % 3 - 1];
			}
			heights[n] = (int32_t)(sum / 9);
		}
		for (int32_t n = 0; n < filled; n++)
		{
			terrain->heights[cells[n]] = heights[n];
		}
	}
	SDL_free(cells);
	SDL_free(heights);
	return true;
}

// The lowest ground right before a cliff's wall, once all is fitted: its
// foot goes under that
static float lowest_foot(const place_t *place, const cliff_spot_t *spot)
{
	const cliff_shape_t *shape = &place->shapes[spot->kind];
	float lowest = spot->foot;

	for (int column = shape->first_column; column <= shape->last_column; column++)
	{
		float across = (shape->first_x + ((float)column + 0.5f) * TOP_CELL_METERS - shape_middle(shape)) * spot->scale;
		float out = (shape->wall_front[column] + 1.0f) * spot->scale;

		lowest = SDL_min(lowest, terrain_sample_height_meters(place->terrain, spot->x + spot->out_x * out + spot->out_z * across,
			spot->z + spot->out_z * out - spot->out_x * across));
	}
	// (not much deeper: the ground behind it would stand over its top;
	// raise_to_foot does the rest)
	return SDL_max(lowest, spot->foot - FOOT_DOWN_MOST_METERS);
}

// The ground brought up to a cliff's foot wherever it would hang over it
static void raise_to_foot(place_t *place, const cliff_spot_t *spot)
{
	terrain_t *terrain = place->terrain;
	const cliff_shape_t *shape = &place->shapes[spot->kind];
	float cell = terrain->cell_size_meters;
	float reach = spot_reach(shape, spot->scale) * 1.3f;
	int32_t bounds[4] = {
		clamp_int((int32_t)((spot->x - reach) / cell), 0, terrain->size - 1), clamp_int((int32_t)((spot->z - reach) / cell), 0, terrain->size - 1),
		clamp_int((int32_t)((spot->x + reach) / cell) + 1, 0, terrain->size - 1),
		clamp_int((int32_t)((spot->z + reach) / cell) + 1, 0, terrain->size - 1) };
	bool raised = false;

	for (int32_t j = bounds[1]; j <= bounds[3]; j++)
	{
		for (int32_t i = bounds[0]; i <= bounds[2]; i++)
		{
			cliff_place_t at = place_on_cliff(shape, spot, (float)i * cell, (float)j * cell);
			int32_t *units = &terrain->heights[terrain_index(terrain, i, j)];
			float before = SDL_max((at.out - shape->wall_front[at.column]) * spot->scale, 0.0f);
			float behind = SDL_max((shape->wall_back[at.column] - at.out) * spot->scale, 0.0f);
			float away = SDL_sqrtf(before * before + behind * behind + at.beside * at.beside);
			float least = spot->stands - RAISED_SLOPE * SDL_max(away - RAISED_LEVEL_METERS, 0.0f);
			int32_t least_units = (int32_t)SDL_lround((double)least * (double)TERRAIN_HEIGHT_UNITS_PER_METER);

			// (not on and on down a slope)
			if (away < FRONT_OUT_METERS && *units < least_units)
			{
				*units = least_units;
				raised = true;
			}
		}
	}
	if (raised)
	{
		terrain_mark_cells_changed(terrain, bounds[0], bounds[1], bounds[2], bounds[3]);
	}
}

// --- The objects ----------------------------------------------------------------

// What grows or lies where the cliffs come, out
static int clear_nature(place_t *place)
{
	objects_t *objects = place->objects;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int removed = 0;

	if (remove == NULL)
	{
		return 0;
	}
	// (by the coarse cells: most objects are near no cliff)
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];

		if (!is_nature(place, instance) || !any_taken(place, instance->x, instance->z, FIELD_CELL_METERS * 2.0f, 2))
		{
			continue;
		}
		for (int n = 0; n < place->spot_count; n++)
		{
			const cliff_spot_t *spot = &place->spots[n];
			const cliff_shape_t *shape = &place->shapes[spot->kind];
			cliff_place_t at;

			if (SDL_fabsf(instance->x - spot->x) > 20.0f || SDL_fabsf(instance->z - spot->z) > 20.0f)
			{
				continue;
			}
			at = place_on_cliff(shape, spot, instance->x, instance->z);
			if (at.top > 0.05f || (at.beside <= 0.5f && at.out <= shape->wall_front[at.column] + 1.0f && at.out >= shape->wall_back[at.column] - 0.5f))
			{
				remove[i] = 1;
				break;
			}
		}
	}
	removed = objects_remove_flagged(objects, remove);
	SDL_free(remove);
	return removed;
}

static int remove_old(place_t *place)
{
	objects_t *objects = place->objects;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int removed = 0;

	if (remove == NULL)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		remove[i] = kind_of_type(place, objects->instances[i].type) >= 0 ? 1 : 0;
	}
	removed = objects_remove_flagged(objects, remove);
	SDL_free(remove);
	return removed;
}

static void add_objects(place_t *place, place_cliffs_result_t *result, float from_x, float from_z)
{
	objects_t *objects = place->objects;

	result->nearest_meters = -1.0f;
	for (int n = 0; n < place->spot_count; n++)
	{
		const cliff_spot_t *spot = &place->spots[n];
		const cliff_shape_t *shape = &place->shapes[spot->kind];
		float middle = shape_middle(shape) * spot->scale;
		// (the object's origin from the middle of its wall)
		float x = spot->x - spot->out_z * middle;
		float z = spot->z + spot->out_x * middle;
		float away;
		object_instance_t *instance;

		if (!objects_add(objects, place->terrain, shape->type, x, z, SDL_atan2f(spot->out_x, spot->out_z), spot->scale, 0))
		{
			continue;
		}
		// Its foot where it was fitted, wherever the ground under its
		// origin, hidden in the rock, went
		instance = &objects->instances[objects->instance_count - 1];
		instance->lift_meters = spot->stands - FOOT_SINK_METERS - instance->ground_height;
		instance->y = instance->ground_height + instance->lift_meters;
		result->cliffs += spot->kind < CLIFF_KINDS ? 1 : 0;
		result->outcrops += spot->kind < CLIFF_KINDS ? 0 : 1;
		away = SDL_sqrtf((x - from_x) * (x - from_x) + (z - from_z) * (z - from_z));
		if (result->nearest_meters < 0.0f || away < result->nearest_meters)
		{
			result->nearest_meters = away;
			result->nearest_x = spot->x;
			result->nearest_z = spot->z;
		}
	}
}

static void place_start(place_t *place, objects_t *objects, terrain_t *terrain, const water_t *water, uint64_t salt)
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
}

bool place_cliffs(objects_t *objects, terrain_t *terrain, const water_t *water, float from_x, float from_z, place_cliffs_result_t *result)
{
	place_t place;
	int32_t *before;
	bool ok;

	SDL_zerop(result);
	result->nearest_meters = -1.0f;
	place_start(&place, objects, terrain, water, 0xC11FFull);
	result->removed = remove_old(&place);
	for (int k = 0; k < KINDS; k++)
	{
		cliff_shape_t *shape = &place.shapes[k];

		if (shape->type < 0 || !objects_need_type(objects, shape->type)
			|| !shape_make(shape, &objects->models[objects->types.types[shape->type].model]))
		{
			shape->type = -1;
			result->no_models++;
		}
	}
	before = SDL_malloc((size_t)terrain->size * (size_t)terrain->size * sizeof(int32_t));
	ok = before != NULL && make_field(&place);
	if (ok)
	{
		mark_built(&place);
		SDL_memcpy(before, terrain->heights, (size_t)terrain->size * (size_t)terrain->size * sizeof(int32_t));
		ok = find_spots(&place, &result->runs);
	}
	if (ok)
	{
		for (int pass = 0; pass < 2; pass++)
		{
			for (int n = 0; n < place.spot_count; n++)
			{
				fit_ground(&place, &place.spots[n], pass == 1);
			}
			if (pass == 0)
			{
				smooth_changed(&place, before);
			}
		}
		for (int n = 0; n < place.spot_count; n++)
		{
			place.spots[n].stands = lowest_foot(&place, &place.spots[n]);
		}
		for (int n = 0; n < place.spot_count; n++)
		{
			raise_to_foot(&place, &place.spots[n]);
		}
		terrain->shadow_dirty = true;
		result->cleared = clear_nature(&place);
		add_objects(&place, result, from_x, from_z);
		objects_sort(objects);
	}
	for (int k = 0; k < KINDS; k++)
	{
		shape_free(&place.shapes[k]);
	}
	SDL_free(before);
	SDL_free(place.field);
	SDL_free(place.taken);
	SDL_free(place.spots);
	return ok;
}

// --- The boulders ---------------------------------------------------------------

// How a rock lies
typedef struct
{
	float slope_most;              // no steeper ground (meters a meter)
	float lean_most;               // of its own, besides the ground's (radians)
	bool with_ground;              // leans as the ground does
	float sink_least;              // of its height
	float sink_most;
	float buried_most;             // no more of its height in the ground
	bool all_round;                // (nowhere round its foot, not only in its middle)
	bool in_water;                 // may lie in water
	bool spares_trees;             // not where a tree stands; else the tree goes
} rock_lie_t;

static const rock_lie_t boulder_lie = { BOULDER_SLOPE_MOST, BOULDER_LEAN_MOST, true, BOULDER_SINK_LEAST, BOULDER_SINK_MOST, BOULDER_BURIED_MOST,
	false, false, false };
static const rock_lie_t sort_lies[ROCK_SORTS] = {
	{ 0.5f, 0.15f, true, 0.1f, 0.4f, 0.7f, false, true, true },    // river
	{ 0.6f, 0.2f, true, 0.1f, 0.35f, 0.6f, false, false, true },   // woods
	{ 0.45f, 0.2f, true, 0.05f, 0.2f, 0.45f, false, false, false }, // loose
	{ 0.6f, 0.25f, true, 0.08f, 0.35f, 0.6f, false, false, true }, // plain
	{ 0.35f, 0.04f, true, 0.02f, 0.12f, 0.45f, false, false, false }, // outcrop
	{ 0.5f, 0.06f, false, 0.05f, 0.25f, 0.5f, false, false, false }, // crag
	{ 0.5f, 0.04f, false, 0.01f, 0.08f, 0.35f, false, false, false }, // hoodoo
	{ 0.35f, 0.07f, false, 0.03f, 0.1f, 0.35f, false, false, false }, // standing
	{ 0.35f, 0.0f, false, 0.01f, 0.02f, 0.25f, true, false, false }, // tor
	{ 0.3f, 0.0f, false, 0.01f, 0.02f, 0.16f, true, false, false }  // arch
};

typedef struct
{
	int type;
	bool there;                    // on the map already: only in the others' way
	float x;
	float z;
	float radius;
	float scale;
	float yaw;
	float height;                  // where its origin goes (meters)
	float lean;                    // from upright (radians), towards lean_yaw
	float lean_yaw;
	int next;                      // the next one of its coarse cell, -1: none
} boulder_t;

#define BIG_ROCKS_MOST 512
// (wider than this: a tor or an arch, kept out of by its box)
#define WIDE_ROCK_METERS 12.0f

// A cliff on the map (or a tor, an arch), as a box seen from above
typedef struct
{
	float x;
	float z;
	float out_x;                   // its front
	float out_z;
	float low_x;                   // along its own axes (meters)
	float high_x;
	float low_z;
	float high_z;
} cliff_box_t;

typedef struct
{
	place_t place;
	cliff_box_t *cliffs;
	int cliff_count;
	boulder_t *boulders;
	int count;
	int capacity;
	int *first;                    // per coarse cell: its first boulder, -1: none
	float widest;                  // the widest of them (its radius)
	int *first_tree;               // per coarse cell its first tree (an instance), -1: none; NULL: not asked
	int *next_tree;                // per instance: the next one of its cell
} falls_t;

static cliff_box_t box_of(const object_model_t *model, float x, float z, float yaw, float scale)
{
	cliff_box_t box;

	box.x = x;
	box.z = z;
	box.out_x = SDL_sinf(yaw);
	box.out_z = SDL_cosf(yaw);
	box.low_x = model->bounds_minimum.x * scale;
	box.high_x = model->bounds_maximum.x * scale;
	box.low_z = model->bounds_minimum.z * scale;
	box.high_z = model->bounds_maximum.z * scale;
	return box;
}

static bool find_cliffs(falls_t *falls)
{
	place_t *place = &falls->place;
	const objects_t *objects = place->objects;

	// (and room for the tors and arches to come)
	falls->cliffs = SDL_malloc(sizeof(cliff_box_t) * ((size_t)objects->instance_count + BIG_ROCKS_MOST));
	if (falls->cliffs == NULL)
	{
		return false;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		const object_model_t *model;

		if (kind_of_type(place, instance->type) < 0 || objects->types.types[instance->type].model < 0)
		{
			continue;
		}
		model = &objects->models[objects->types.types[instance->type].model];
		falls->cliffs[falls->cliff_count++] = box_of(model, instance->x, instance->z, instance->yaw_radians, instance->scale);
		mark_taken(place, instance->x, instance->z, model->horizontal_radius * instance->scale + 6.0f, 2);
	}
	return true;
}

static bool in_box(const cliff_box_t *box, float x, float z, float radius)
{
	float offset_x = x - box->x;
	float offset_z = z - box->z;
	float across = offset_x * box->out_z - offset_z * box->out_x;
	float out = offset_x * box->out_x + offset_z * box->out_z;

	return across > box->low_x - radius && across < box->high_x + radius && out > box->low_z - radius && out < box->high_z + radius;
}

// Whether a circle reaches into a cliff
static bool in_cliff(const falls_t *falls, float x, float z, float radius)
{
	if (!any_taken(&falls->place, x, z, FIELD_CELL_METERS, 2))
	{
		return false;
	}
	for (int n = 0; n < falls->cliff_count; n++)
	{
		if (in_box(&falls->cliffs[n], x, z, radius))
		{
			return true;
		}
	}
	return false;
}

// The boulder nearest to a spot whose circle the given one reaches into, -1:
// none
static int boulder_at(const falls_t *falls, float x, float z, float radius)
{
	const place_t *place = &falls->place;
	int i = (int)(x / FIELD_CELL_METERS);
	int j = (int)(z / FIELD_CELL_METERS);
	int reach_cells = (int)SDL_ceilf((falls->widest + radius) / FIELD_CELL_METERS);

	for (int row = SDL_max(j - reach_cells, 0); row <= SDL_min(j + reach_cells, place->field_size - 1); row++)
	{
		for (int column = SDL_max(i - reach_cells, 0); column <= SDL_min(i + reach_cells, place->field_size - 1); column++)
		{
			for (int n = falls->first[row * place->field_size + column]; n >= 0; n = falls->boulders[n].next)
			{
				const boulder_t *boulder = &falls->boulders[n];
				float reach = boulder->radius + radius;

				if ((boulder->x - x) * (boulder->x - x) + (boulder->z - z) * (boulder->z - z) < reach * reach)
				{
					return n;
				}
			}
		}
	}
	return -1;
}

// How it lies there: leaning as the ground does and a little besides, its
// whole foot in the ground. False: it would have to sink too deep
static bool lay_boulder(falls_t *falls, boulder_t *boulder, const rock_lie_t *lie)
{
	place_t *place = &falls->place;
	const objects_t *objects = place->objects;
	const object_model_t *model = &objects->models[objects->types.types[boulder->type].model];
	float half = SDL_max(boulder->radius, 1.0f);
	float rise_x = (terrain_sample_height_meters(place->terrain, boulder->x + half, boulder->z)
		- terrain_sample_height_meters(place->terrain, boulder->x - half, boulder->z)) / (2.0f * half);
	float rise_z = (terrain_sample_height_meters(place->terrain, boulder->x, boulder->z + half)
		- terrain_sample_height_meters(place->terrain, boulder->x, boulder->z - half)) / (2.0f * half);
	float tall = model->bounds_maximum.y * boulder->scale;
	float ground = terrain_sample_height_meters(place->terrain, boulder->x, boulder->z);
	float lean = random_range(&place->random, 0.0f, lie->lean_most);
	float lean_yaw = random_range(&place->random, 0.0f, 2.0f * SDL_PI_F);
	float lowest = 1e9f;
	float highest = -1e9f;
	object_instance_t trial;

	if (rise_x * rise_x + rise_z * rise_z > lie->slope_most * lie->slope_most)
	{
		return false;
	}
	// (the way it tips, as a slope: down the ground's, and its own)
	rise_x = (lie->with_ground ? -rise_x : 0.0f) + SDL_tanf(lean) * SDL_sinf(lean_yaw);
	rise_z = (lie->with_ground ? -rise_z : 0.0f) + SDL_tanf(lean) * SDL_cosf(lean_yaw);
	boulder->lean = SDL_atanf(SDL_sqrtf(rise_x * rise_x + rise_z * rise_z));
	boulder->lean_yaw = SDL_atan2f(rise_x, rise_z);
	SDL_zero(trial);
	trial.yaw_radians = boulder->yaw;
	trial.flatten = boulder->lean / FLATTEN_RADIANS;
	trial.flatten_yaw = boulder->lean_yaw;
	objects_update_rotation(&trial);
	// Round its foot: where each point would touch the ground
	for (int k = 0; k < 16; k++)
	{
		float angle = (float)k * SDL_PI_F / 8.0f;
		float side_x = SDL_cosf(angle);
		float side_z = SDL_sinf(angle);
		float x = (side_x > 0.0f ? model->bounds_maximum.x : -model->bounds_minimum.x) * side_x * boulder->scale;
		float z = (side_z > 0.0f ? model->bounds_maximum.z : -model->bounds_minimum.z) * side_z * boulder->scale;
		const float *q = trial.rotation;
		float turned_x = (1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2])) * x + 2.0f * (q[0] * q[2] + q[3] * q[1]) * z;
		float turned_y = 2.0f * (q[0] * q[1] + q[3] * q[2]) * x + 2.0f * (q[1] * q[2] - q[3] * q[0]) * z;
		float turned_z = 2.0f * (q[0] * q[2] - q[3] * q[1]) * x + (1.0f - 2.0f * (q[0] * q[0] + q[1] * q[1])) * z;

		float under = terrain_sample_height_meters(place->terrain, boulder->x + turned_x, boulder->z + turned_z) - turned_y;

		lowest = SDL_min(lowest, under);
		highest = SDL_max(highest, under);
	}
	boulder->height = SDL_min(lowest, ground) - random_range(&place->random, lie->sink_least, lie->sink_most) * tall;
	return (lie->all_round ? SDL_max(highest, ground) : ground) - boulder->height < lie->buried_most * tall;
}

static bool keep_boulder(falls_t *falls, boulder_t boulder)
{
	const place_t *place = &falls->place;
	int cell = clamp_int((int)(boulder.z / FIELD_CELL_METERS), 0, place->field_size - 1) * place->field_size
		+ clamp_int((int)(boulder.x / FIELD_CELL_METERS), 0, place->field_size - 1);

	if (falls->count >= falls->capacity)
	{
		int capacity = SDL_max(falls->capacity * 2, 1024);
		boulder_t *grown = SDL_realloc(falls->boulders, sizeof(boulder_t) * (size_t)capacity);

		if (grown == NULL)
		{
			return false;
		}
		falls->boulders = grown;
		falls->capacity = capacity;
	}
	boulder.next = falls->first[cell];
	falls->first[cell] = falls->count;
	falls->widest = SDL_max(falls->widest, SDL_min(boulder.radius, WIDE_ROCK_METERS));
	falls->boulders[falls->count++] = boulder;
	return true;
}

static bool tree_at(const falls_t *falls, float x, float z, float radius)
{
	const place_t *place = &falls->place;
	int i = (int)(x / FIELD_CELL_METERS);
	int j = (int)(z / FIELD_CELL_METERS);

	for (int row = SDL_max(j - 1, 0); row <= SDL_min(j + 1, place->field_size - 1); row++)
	{
		for (int column = SDL_max(i - 1, 0); column <= SDL_min(i + 1, place->field_size - 1); column++)
		{
			for (int n = falls->first_tree[row * place->field_size + column]; n >= 0; n = falls->next_tree[n])
			{
				const object_instance_t *tree = &place->objects->instances[n];

				if ((tree->x - x) * (tree->x - x) + (tree->z - z) * (tree->z - z) < radius * radius)
				{
					return true;
				}
			}
		}
	}
	return false;
}

// (between its half length and its half width)
static float rock_radius(const objects_t *objects, int type, float scale)
{
	const object_model_t *model = &objects->models[objects->types.types[type].model];

	return 0.25f * scale * (model->bounds_maximum.x - model->bounds_minimum.x + model->bounds_maximum.z - model->bounds_minimum.z);
}

// One boulder there, if there is room for it. Returns false when there is
// none (or no memory)
static bool add_boulder(falls_t *falls, int type, float x, float z, float scale, const rock_lie_t *lie)
{
	place_t *place = &falls->place;
	boulder_t boulder;

	if (type < 0)
	{
		return false;
	}
	SDL_zero(boulder);
	boulder.type = type;
	boulder.x = x;
	boulder.z = z;
	boulder.scale = scale;
	boulder.radius = rock_radius(place->objects, type, scale);
	boulder.yaw = random_range(&place->random, 0.0f, 2.0f * SDL_PI_F);
	if (x < 8.0f || z < 8.0f || x > place->map_meters - 8.0f || z > place->map_meters - 8.0f || any_taken(place, x, z, boulder.radius + 1.0f, 1)
		|| (!lie->in_water && any_water(place, x, z, boulder.radius + WATER_ROOM_METERS)) || boulder_at(falls, x, z, boulder.radius * 0.9f) >= 0
		|| (lie->spares_trees && tree_at(falls, x, z, boulder.radius + 0.4f))
		|| in_cliff(falls, x, z, boulder.radius * 0.6f) || !lay_boulder(falls, &boulder, lie))
	{
		return false;
	}
	return keep_boulder(falls, boulder);
}

// What came down the mountain at one spot of its foot: a big one, lesser
// ones strewn round it, the smaller the nearer to the slope
static bool add_fall(falls_t *falls, float x, float z, float up_x, float up_z)
{
	random_t *random = &falls->place.random;
	int lesser = FALL_LEAST + (int)(random_range(random, 0.0f, 1.0f) * random_range(random, 0.0f, 1.0f) * (float)(FALL_MOST - FALL_LEAST + 1));
	bool any = false;

	for (int tries = 0; tries < 8 && !any; tries++)
	{
		float along = random_range(random, -6.0f, 6.0f);
		float out = random_range(random, 1.0f, FALL_OUT_METERS);

		any = add_boulder(falls, falls->place.boulder_types[SDL_min((int)random_range(random, 0.0f, (float)BOULDER_BIG_KINDS), BOULDER_BIG_KINDS - 1)],
			x - up_z * along - up_x * out, z + up_x * along - up_z * out, random_range(random, 0.8f, 1.5f), &boulder_lie);
	}
	if (!any)
	{
		return false;
	}
	for (int n = 0; n < lesser; n++)
	{
		for (int tries = 0; tries < 6; tries++)
		{
			float size = random_range(random, 0.0f, 1.0f);
			float along = (random_range(random, -1.0f, 1.0f) + random_range(random, -1.0f, 1.0f)) * 0.5f * FALL_ALONG_METERS;
			float out = mix_float(-FALL_UP_METERS, FALL_OUT_METERS, random_range(random, 0.0f, 1.0f) * (0.45f + 0.55f * size));

			if (add_boulder(falls, falls->place.boulder_types[SDL_min((int)random_range(random, 0.0f, (float)BOULDER_KINDS), BOULDER_KINDS - 1)],
				x - up_z * along - up_x * out, z + up_x * along - up_z * out, 0.35f + 0.75f * size * size, &boulder_lie))
			{
				break;
			}
		}
	}
	return true;
}

static bool find_falls(falls_t *falls, int *falls_out)
{
	place_t *place = &falls->place;
	int size = place->field_size;
	int *cells = SDL_malloc((size_t)size * (size_t)size * sizeof(int));
	int count = 0;

	if (cells == NULL)
	{
		return false;
	}
	for (int cell = 0; cell < size * size; cell++)
	{
		float x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;
		float up_x;
		float up_z;
		float climb;

		if (way_up(place, x, z, &up_x, &up_z) && foot_score(place, x, z, up_x, up_z, CLIMB_LEAST_ON, &climb) > 0.0f
			&& (any_taken(place, x, z, FIELD_CELL_METERS, 2) || noise_simplex(&place->noise, x / FALL_NOISE_METERS, z / FALL_NOISE_METERS) > FALL_GAPS))
		{
			cells[count++] = cell;
		}
	}
	// Under the cliffs first: the ground fitted to them no longer climbs
	// as a mountain's foot does
	for (int n = 0; n < falls->cliff_count; n++)
	{
		const cliff_box_t *box = &falls->cliffs[n];
		float along = random_range(&place->random, box->low_x, box->high_x);
		float x = box->x + box->out_x * box->high_z + box->out_z * along;
		float z = box->z + box->out_z * box->high_z - box->out_x * along;

		if (random_range(&place->random, 0.0f, 1.0f) < FALL_UNDER_CLIFF
			&& !any_taken(place, x, z, FALL_ROOM_METERS * random_range(&place->random, 0.7f, 1.6f), 8) && add_fall(falls, x, z, -box->out_x, -box->out_z))
		{
			mark_taken(place, x, z, 0.1f, 8);
			(*falls_out)++;
		}
	}
	// (in no order: a grid's would show)
	for (int n = count - 1; n > 0; n--)
	{
		int other = SDL_min((int)random_range(&place->random, 0.0f, (float)(n + 1)), n);
		int kept = cells[n];

		cells[n] = cells[other];
		cells[other] = kept;
	}
	for (int n = 0; n < count; n++)
	{
		float x = ((float)(cells[n] % size) + random_range(&place->random, 0.0f, 1.0f)) * FIELD_CELL_METERS;
		float z = ((float)(cells[n] / size) + random_range(&place->random, 0.0f, 1.0f)) * FIELD_CELL_METERS;
		float up_x;
		float up_z;

		if (any_taken(place, x, z, FALL_ROOM_METERS * random_range(&place->random, 0.7f, 1.6f), 8) || !way_up(place, x, z, &up_x, &up_z)
			|| !add_fall(falls, x, z, up_x, up_z))
		{
			continue;
		}
		mark_taken(place, x, z, 0.1f, 8);
		(*falls_out)++;
	}
	SDL_free(cells);
	return true;
}

// Takes away what must go: the rocks of some types there were (types), or
// (NULL) the plants and stones in the new ones' way. Returns how many went
static int clear_boulders(falls_t *falls, const int *types, int type_count, int boxes_first)
{
	place_t *place = &falls->place;
	objects_t *objects = place->objects;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int removed;

	if (remove == NULL)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];

		if (!is_nature(place, instance) || kind_of_type(place, instance->type) >= 0)
		{
			continue;
		}
		if (types == NULL)
		{
			int in_way = boulder_at(falls, instance->x, instance->z, 0.2f);

			// (what is there already is in its own way)
			remove[i] = (in_way >= 0 && !falls->boulders[in_way].there) ? 1 : 0;
			for (int n = boxes_first; n < falls->cliff_count && !remove[i]; n++)
			{
				remove[i] = in_box(&falls->cliffs[n], instance->x, instance->z, 1.0f) ? 1 : 0;
			}
			continue;
		}
		for (int k = 0; k < type_count; k++)
		{
			remove[i] |= types[k] == instance->type ? 1 : 0;
		}
	}
	removed = objects_remove_flagged(objects, remove);
	SDL_free(remove);
	return removed;
}

static bool falls_start(falls_t *falls)
{
	place_t *place = &falls->place;
	int cells;

	if (!make_field(place))
	{
		return false;
	}
	cells = place->field_size * place->field_size;
	falls->first = SDL_malloc((size_t)cells * sizeof(int));
	if (falls->first == NULL)
	{
		return false;
	}
	for (int cell = 0; cell < cells; cell++)
	{
		falls->first[cell] = -1;
	}
	mark_built(place);
	return find_cliffs(falls);
}

static void falls_free(falls_t *falls)
{
	SDL_free(falls->cliffs);
	SDL_free(falls->boulders);
	SDL_free(falls->first);
	SDL_free(falls->first_tree);
	SDL_free(falls->next_tree);
	SDL_free(falls->place.field);
	SDL_free(falls->place.taken);
}

// Returns how many
static int add_falls(falls_t *falls)
{
	objects_t *objects = falls->place.objects;
	int added = 0;

	for (int n = 0; n < falls->count; n++)
	{
		const boulder_t *boulder = &falls->boulders[n];
		object_instance_t *instance;

		if (boulder->there || !objects_add(objects, falls->place.terrain, boulder->type, boulder->x, boulder->z, boulder->yaw, boulder->scale, 0))
		{
			continue;
		}
		instance = &objects->instances[objects->instance_count - 1];
		instance->lift_meters = boulder->height - instance->ground_height;
		instance->y = boulder->height;
		instance->flatten = boulder->lean / FLATTEN_RADIANS;
		instance->flatten_yaw = boulder->lean_yaw;
		objects_update_rotation(instance);
		objects_touch(objects, objects->instance_count - 1);
		added++;
	}
	objects_sort(objects);
	return added;
}

// The types whose model is there, the others -1. Returns how many are not
static int need_types(objects_t *objects, int *types, int count)
{
	int missing = 0;

	for (int k = 0; k < count; k++)
	{
		if (types[k] < 0 || !objects_need_type(objects, types[k]))
		{
			types[k] = -1;
			missing++;
		}
	}
	return missing;
}

bool place_boulders(objects_t *objects, terrain_t *terrain, const water_t *water, place_boulders_result_t *result)
{
	falls_t falls;
	bool ok;

	SDL_zerop(result);
	SDL_zero(falls);
	place_start(&falls.place, objects, terrain, water, 0xB0D1Eull);
	result->removed = clear_boulders(&falls, falls.place.boulder_types, BOULDER_KINDS, 0);
	result->no_models = need_types(objects, falls.place.boulder_types, BOULDER_KINDS);
	ok = falls_start(&falls) && find_falls(&falls, &result->falls);
	if (ok)
	{
		result->cleared = clear_boulders(&falls, NULL, 0, falls.cliff_count);
		result->boulders = add_falls(&falls);
	}
	falls_free(&falls);
	return ok;
}

// --- The other rocks ------------------------------------------------------------

// The fallen boulders on the map: the others keep out of them
static bool find_fallen(falls_t *falls)
{
	const place_t *place = &falls->place;
	const objects_t *objects = place->objects;

	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];

		for (int k = 0; k < BOULDER_KINDS; k++)
		{
			if (place->boulder_types[k] == instance->type && objects->types.types[instance->type].model >= 0)
			{
				boulder_t boulder;

				SDL_zero(boulder);
				boulder.type = instance->type;
				boulder.there = true;
				boulder.x = instance->x;
				boulder.z = instance->z;
				boulder.radius = rock_radius(objects, instance->type, instance->scale);
				if (!keep_boulder(falls, boulder))
				{
					return false;
				}
			}
		}
	}
	return true;
}

static bool find_trees(falls_t *falls)
{
	const place_t *place = &falls->place;
	const objects_t *objects = place->objects;
	int cells = place->field_size * place->field_size;
	int trees = object_types_find_category(&objects->types, "trees");

	falls->first_tree = SDL_malloc((size_t)cells * sizeof(int));
	falls->next_tree = SDL_malloc((size_t)SDL_max(objects->instance_count, 1) * sizeof(int));
	if (falls->first_tree == NULL || falls->next_tree == NULL)
	{
		return false;
	}
	for (int cell = 0; cell < cells; cell++)
	{
		falls->first_tree[cell] = -1;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];

		if (objects->types.types[instance->type].category == trees)
		{
			int cell = clamp_int((int)(instance->z / FIELD_CELL_METERS), 0, place->field_size - 1) * place->field_size
				+ clamp_int((int)(instance->x / FIELD_CELL_METERS), 0, place->field_size - 1);

			falls->next_tree[i] = falls->first_tree[cell];
			falls->first_tree[cell] = i;
		}
	}
	return true;
}

// How many trees stand in the coarse cell and those round it
static int trees_about(const falls_t *falls, int cell)
{
	int size = falls->place.field_size;
	int count = 0;

	for (int k = 0; k < 9; k++)
	{
		int i = cell % size + k % 3 - 1;
		int j = cell / size + k / 3 - 1;

		if (i < 0 || j < 0 || i >= size || j >= size)
		{
			continue;
		}
		for (int n = falls->first_tree[j * size + i]; n >= 0; n = falls->next_tree[n])
		{
			count++;
		}
	}
	return count;
}

// How far every coarse cell is from a mountain's foot (meters): the feet
// 0, then across the cells there and back
static float *distance_from_feet(const place_t *place)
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
			|| (way_up(place, x, z, &up_x, &up_z) && foot_score(place, x, z, up_x, up_z, CLIMB_LEAST_ON, &climb) > 0.0f) ? 0.0f : 1e9f;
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
static float ring_about(const place_t *place, float x, float z, float radius, float *lowest)
{
	float sum = 0.0f;

	*lowest = 1e9f;
	for (int k = 0; k < 8; k++)
	{
		float angle = (float)k * SDL_PI_F / 4.0f;
		float height = field_at(place, x + radius * SDL_cosf(angle), z + radius * SDL_sinf(angle));

		sum += height;
		*lowest = SDL_min(*lowest, height);
	}
	return sum / 8.0f;
}

static bool on_heights(const place_t *place, float x, float z)
{
	float lowest;

	ring_about(place, x, z, HEIGHTS_METERS, &lowest);
	return field_at(place, x, z) - lowest > HEIGHTS_FALL_METERS;
}

static float random_spot(random_t *random, int cell)
{
	return ((float)cell + random_range(random, 0.0f, 1.0f)) * FIELD_CELL_METERS;
}

// One of the kinds of a sort, the first so many of them (0: any), -1: there is none
static int random_type(place_t *place, rock_sort_t sort, int first_of)
{
	int types[ROCK_KINDS];
	int count = 0;

	for (int k = 0; k < ROCK_KINDS && (first_of == 0 || count < first_of); k++)
	{
		if (rock_kinds[k].sort == sort && place->rock_types[k] >= 0)
		{
			types[count++] = place->rock_types[k];
		}
	}
	return count > 0 ? types[SDL_min((int)random_range(&place->random, 0.0f, (float)count), count - 1)] : -1;
}

// A big one (of the first kinds of its sort) and some lesser round it
static bool add_group(falls_t *falls, rock_sort_t sort, int big_kinds, float x, float z, float big_scale, int lesser, float lesser_least,
	float lesser_most, float reach)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;

	if (!add_boulder(falls, random_type(place, sort, big_kinds), x, z, big_scale, &sort_lies[sort]))
	{
		return false;
	}
	for (int n = 0; n < lesser; n++)
	{
		for (int tries = 0; tries < 6; tries++)
		{
			float size = random_range(random, 0.0f, 1.0f);
			float turn = random_range(random, 0.0f, 2.0f * SDL_PI_F);
			float out = reach * random_range(random, 0.25f, 1.0f);

			if (add_boulder(falls, random_type(place, sort, 0), x + out * SDL_cosf(turn), z + out * SDL_sinf(turn),
				mix_float(lesser_least, lesser_most, size * size), &sort_lies[sort]))
			{
				break;
			}
		}
	}
	return true;
}

static void find_river_rocks(falls_t *falls, int cell)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	const water_t *water = place->water;
	int size = place->field_size;
	float middle_x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
	float middle_z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;

	if (water == NULL || water->depth == NULL || noise_simplex(&place->noise, middle_x / RIVER_NOISE_METERS, middle_z / RIVER_NOISE_METERS) < RIVER_GAPS
		|| !any_water(place, middle_x, middle_z, FIELD_CELL_METERS))
	{
		return;
	}
	for (int n = 0; n < RIVER_TRIES; n++)
	{
		float x = random_spot(random, cell % size);
		float z = random_spot(random, cell / size);
		int column = clamp_int((int)(x / water->cell_size_meters), 0, water->size - 1);
		int row = clamp_int((int)(z / water->cell_size_meters), 0, water->size - 1);
		float share = random_range(random, 0.0f, 1.0f);

		if ((float)water->depth[row * water->size + column] <= RIVER_DEEP_METERS * (float)TERRAIN_HEIGHT_UNITS_PER_METER
			&& any_water(place, x, z, RIVER_BANK_METERS))
		{
			add_boulder(falls, random_type(place, ROCK_RIVER, 0), x, z, 0.5f + share * share, &sort_lies[ROCK_RIVER]);
		}
	}
}

static void find_woods_rocks(falls_t *falls, int cell)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	int size = place->field_size;
	float x = random_spot(random, cell % size);
	float z = random_spot(random, cell / size);
	float share = random_range(random, 0.0f, 1.0f);

	if (random_range(random, 0.0f, 1.0f) > WOODS_CHANCE || noise_simplex(&place->noise, x / WOODS_NOISE_METERS + 40.0f, z / WOODS_NOISE_METERS) < WOODS_GAPS
		|| trees_about(falls, cell) < WOODS_TREES)
	{
		return;
	}
	// (one in five has some small ones by it)
	add_group(falls, ROCK_WOODS, 0, x, z, 0.6f + 1.6f * share * share, random_range(random, 0.0f, 1.0f) < 0.2f ? 3 : 0, 0.5f, 1.2f, 3.5f);
}

static void find_loose_rocks(falls_t *falls, int cell, float away)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	int size = place->field_size;
	float x = random_spot(random, cell % size);
	float z = random_spot(random, cell / size);
	float far_off = (away - LOOSE_NEAR_METERS) / (LOOSE_FAR_METERS - LOOSE_NEAR_METERS);

	// (the farther, the more room between two)
	if (away < LOOSE_NEAR_METERS || away > LOOSE_FAR_METERS || on_heights(place, x, z)
		|| any_taken(place, x, z, LOOSE_ROOM_METERS * (1.0f + 2.0f * far_off) * random_range(random, 0.7f, 1.6f), 16))
	{
		return;
	}
	if (add_group(falls, ROCK_LOOSE, 0, x, z, random_range(random, 0.7f, 1.7f), (int)random_range(random, 0.0f, 4.9f - 3.0f * far_off), 0.3f, 0.9f, 6.0f))
	{
		mark_taken(place, x, z, 0.1f, 16);
	}
}

// Small ones over the plain: the old small ones, a few rolled by a river
// that is gone, a few broken
static void find_plain_rocks(falls_t *falls, int cell)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	int size = place->field_size;
	float x = random_spot(random, cell % size);
	float z = random_spot(random, cell / size);
	float patch = smooth_between(-0.3f, 0.6f, noise_simplex(&place->noise, x / PLAIN_NOISE_METERS, z / PLAIN_NOISE_METERS + 70.0f));
	int more;

	if (random_range(random, 0.0f, 1.0f) > mix_float(PLAIN_CHANCE_LEAST, PLAIN_CHANCE_MOST, patch) || on_heights(place, x, z))
	{
		return;
	}
	more = (int)(random_range(random, 0.0f, 1.0f) * random_range(random, 0.0f, 1.0f) * ((float)PLAIN_MORE + 1.0f) + patch);
	for (int n = 0; n <= more; n++)
	{
		float which = random_range(random, 0.0f, 1.0f);
		float share = random_range(random, 0.0f, 1.0f);
		rock_sort_t sort = which < 0.55f ? ROCK_WOODS : (which < 0.8f ? ROCK_RIVER : ROCK_LOOSE);
		float scale = sort == ROCK_WOODS ? 0.5f + 1.5f * share * share : (sort == ROCK_RIVER ? 0.4f + 0.8f * share * share : 0.25f + 0.5f * share * share);
		float off_x = n == 0 ? 0.0f : random_range(random, -PLAIN_REACH_METERS, PLAIN_REACH_METERS);
		float off_z = n == 0 ? 0.0f : random_range(random, -PLAIN_REACH_METERS, PLAIN_REACH_METERS);

		add_boulder(falls, random_type(place, sort, 0), x + off_x, z + off_z, scale, &sort_lies[ROCK_PLAIN]);
	}
}

static void find_outcrops(falls_t *falls, int cell)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	int size = place->field_size;
	float x = random_spot(random, cell % size);
	float z = random_spot(random, cell / size);

	if (any_taken(place, x, z, OUTCROP_ROOM_METERS * random_range(random, 0.6f, 1.7f), 32) || any_taken(place, x, z, OUTCROP_FROM_CLIFF_METERS, 2)
		|| on_heights(place, x, z) || !add_boulder(falls, random_type(place, ROCK_OUTCROP, 0), x, z, random_range(random, 0.6f, 1.2f), &sort_lies[ROCK_OUTCROP]))
	{
		return;
	}
	mark_taken(place, x, z, 0.1f, 32);
	// What came off it, close by
	for (int n = (int)random_range(random, 1.0f, 6.9f); n > 0; n--)
	{
		float turn = random_range(random, 0.0f, 2.0f * SDL_PI_F);
		float out = falls->boulders[falls->first[clamp_int((int)(z / FIELD_CELL_METERS), 0, size - 1) * size
			+ clamp_int((int)(x / FIELD_CELL_METERS), 0, size - 1)]].radius * random_range(random, 1.1f, 2.2f);

		add_boulder(falls, random_type(place, ROCK_LOOSE, 0), x + out * SDL_cosf(turn), z + out * SDL_sinf(turn), random_range(random, 0.25f, 0.7f),
			&sort_lies[ROCK_LOOSE]);
	}
}

// The best place for many of a kind together: open, nothing built, no water
// nor cliffs, level enough, few trees in the way. False: there is none
static bool find_area(falls_t *falls, float reach, float *x_out, float *z_out)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	float best = -1e9f;

	for (int tries = 0; tries < FIELD_TRIES; tries++)
	{
		float x = random_range(random, reach, place->map_meters - reach);
		float z = random_range(random, reach, place->map_meters - reach);
		float score = 0.0f;

		if (on_heights(place, x, z) || any_taken(place, x, z, 2.0f * reach, 64))
		{
			continue;
		}
		for (int k = 0; k < 24; k++)
		{
			float angle = (float)k * SDL_PI_F / 4.0f + (float)(k / 8);
			float out = reach * (float)(1 + k / 8) / 3.0f;
			float at_x = x + out * SDL_cosf(angle);
			float at_z = z + out * SDL_sinf(angle);
			float climb = SDL_fabsf(field_at(place, at_x + 6.0f, at_z) - field_at(place, at_x - 6.0f, at_z))
				+ SDL_fabsf(field_at(place, at_x, at_z + 6.0f) - field_at(place, at_x, at_z - 6.0f));

			score -= SDL_max(climb / 12.0f - 0.15f, 0.0f) * 4.0f;
			score -= any_taken(place, at_x, at_z, 10.0f, 1 | 2) ? 1.0f : 0.0f;
			score -= any_water(place, at_x, at_z, 8.0f) ? 1.0f : 0.0f;
			score -= 0.1f * (float)trees_about(falls, clamp_int((int)(at_z / FIELD_CELL_METERS), 0, place->field_size - 1) * place->field_size
				+ clamp_int((int)(at_x / FIELD_CELL_METERS), 0, place->field_size - 1));
		}
		if (score > best)
		{
			best = score;
			*x_out = x;
			*z_out = z;
		}
	}
	return best > -1e9f;
}

// Many of one sort in one place: close together in its middle, the biggest
// there, thinning out to its uneven edge
static bool fill_area(falls_t *falls, rock_sort_t sort, float reach, int tries, float scale_least, float scale_most, float *x_out, float *z_out)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	int before = falls->count;

	if (random_type(place, sort, 0) < 0 || !find_area(falls, reach, x_out, z_out))
	{
		return false;
	}
	for (int n = 0; n < tries; n++)
	{
		float turn = random_range(random, 0.0f, 2.0f * SDL_PI_F);
		// (its edge wanders in and out)
		float edge = reach * (0.75f + 0.35f * noise_simplex(&place->noise, 1.4f * SDL_cosf(turn) + 300.0f, 1.4f * SDL_sinf(turn)));
		float share = SDL_sqrtf(random_range(random, 0.0f, 1.0f));
		float x = *x_out + edge * share * SDL_cosf(turn);
		float z = *z_out + edge * share * SDL_sinf(turn);
		float middle = 1.0f - share;
		// (and gaps to walk through)
		float there = noise_simplex(&place->noise, x / 18.0f, z / 18.0f) + 0.9f * middle;

		if (there > -0.15f)
		{
			add_boulder(falls, random_type(place, sort, 0), x, z, mix_float(scale_least, scale_most, SDL_clamp(0.75f * middle
				+ 0.5f * random_range(random, 0.0f, 1.0f), 0.0f, 1.0f)), &sort_lies[sort]);
		}
	}
	mark_taken(place, *x_out, *z_out, reach * 0.8f, 64 | 32);
	return falls->count > before;
}

static void find_standing(falls_t *falls, int cell, float away)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;
	int size = place->field_size;
	float x = random_spot(random, cell % size);
	float z = random_spot(random, cell / size);

	if (away < 30.0f || trees_about(falls, cell) > 0 || any_taken(place, x, z, STANDING_ROOM_METERS * random_range(random, 0.8f, 1.3f), 32)
		|| on_heights(place, x, z))
	{
		return;
	}
	if (add_group(falls, ROCK_STANDING, 0, x, z, random_range(random, 0.9f, 1.3f), (int)random_range(random, 0.0f, 2.9f), 0.5f, 1.0f, 8.0f))
	{
		mark_taken(place, x, z, 0.1f, 32);
	}
}

// A tor or an arch: too wide for boulder_at's circles, a box among the cliffs
static bool add_big(falls_t *falls, rock_sort_t sort, int type, float x, float z)
{
	place_t *place = &falls->place;
	const objects_t *objects = place->objects;
	const object_model_t *model;
	float radius;

	if (type < 0 || falls->cliff_count >= objects->instance_count + BIG_ROCKS_MOST)
	{
		return false;
	}
	model = &objects->models[objects->types.types[type].model];
	radius = model->horizontal_radius;
	if (any_taken(place, x, z, radius + 2.0f, 1 | 2) || any_water(place, x, z, radius + WATER_ROOM_METERS) || x < radius || z < radius
		|| x > place->map_meters - radius || z > place->map_meters - radius || !add_boulder(falls, type, x, z, 1.0f, &sort_lies[sort]))
	{
		return false;
	}
	falls->cliffs[falls->cliff_count++] = box_of(model, x, z, falls->boulders[falls->count - 1].yaw, 1.0f);
	mark_taken(place, x, z, radius + 6.0f, 2);
	mark_taken(place, x, z, 0.1f, 64);
	return true;
}

// On the top of a hill
static void find_tors(falls_t *falls, int cell, float away)
{
	place_t *place = &falls->place;
	int size = place->field_size;
	float x = ((float)(cell % size) + 0.5f) * FIELD_CELL_METERS;
	float z = ((float)(cell / size) + 0.5f) * FIELD_CELL_METERS;
	float here = field_at(place, x, z);
	float lowest;

	if (away < 60.0f || here - ring_about(place, x, z, 80.0f, &lowest) < TOR_RISE_METERS || here < lowest || on_heights(place, x, z)
		|| any_taken(place, x, z, TOR_ROOM_METERS, 64))
	{
		return;
	}
	// (the highest round about)
	for (int k = 0; k < 24; k++)
	{
		float angle = (float)k * SDL_PI_F / 4.0f;
		float radius = 12.0f * (float)(1 + k / 8);

		if (field_at(place, x + radius * SDL_cosf(angle), z + radius * SDL_sinf(angle)) > here + 0.3f)
		{
			return;
		}
	}
	add_big(falls, ROCK_TOR, random_type(place, ROCK_TOR, 0), x, z);
}

// Two of each: where the ground is levelest under it and highest round about
static void find_arches(falls_t *falls)
{
	place_t *place = &falls->place;
	random_t *random = &place->random;

	for (int n = 0; n < 2 * ROCK_KINDS; n++)
	{
		int kind = n % ROCK_KINDS;
		float best = -1e9f;
		float best_x = 0.0f;
		float best_z = 0.0f;
		float radius;

		if (rock_kinds[kind].sort != ROCK_ARCH || place->rock_types[kind] < 0)
		{
			continue;
		}
		radius = place->objects->models[place->objects->types.types[place->rock_types[kind]].model].horizontal_radius;
		for (int again = 0; again < 8; again++)
		{
			best = -1e9f;
			for (int tries = 0; tries < ARCH_TRIES / 8; tries++)
			{
				float x = random_range(random, radius, place->map_meters - radius);
				float z = random_range(random, radius, place->map_meters - radius);
				float here = field_at(place, x, z);
				float lowest;
				float uneven = SDL_fabsf(here - ring_about(place, x, z, radius, &lowest)) + (here - lowest);
				float score;

				if (any_taken(place, x, z, ARCH_ROOM_METERS, 64) || on_heights(place, x, z))
				{
					continue;
				}
				score = SDL_min(here - ring_about(place, x, z, 120.0f, &lowest), 8.0f) - 3.0f * SDL_max(uneven, 0.0f);
				if (score > best)
				{
					best = score;
					best_x = x;
					best_z = z;
				}
			}
			if (best > -1e9f && add_big(falls, ROCK_ARCH, place->rock_types[kind], best_x, best_z))
			{
				break;
			}
		}
	}
}

static bool find_rocks(falls_t *falls, place_rocks_result_t *result)
{
	place_t *place = &falls->place;
	int count = place->field_size * place->field_size;
	int *cells = SDL_malloc((size_t)count * sizeof(int));
	float *away = distance_from_feet(place);
	bool ok = cells != NULL && away != NULL;

	if (ok)
	{
		for (int n = 0; n < count; n++)
		{
			cells[n] = n;
		}
		// (in no order: a grid's would show)
		for (int n = count - 1; n > 0; n--)
		{
			int other = SDL_min((int)random_range(&place->random, 0.0f, (float)(n + 1)), n);
			int kept = cells[n];

			cells[n] = cells[other];
			cells[other] = kept;
		}
		// The big and rare first, the rest round them
		find_arches(falls);
		if (!fill_area(falls, ROCK_HOODOO, HOODOOS_METERS, HOODOOS_TRIES, 0.35f, 1.5f, &result->hoodoos_x, &result->hoodoos_z))
		{
			result->hoodoos_x = -1.0f;
		}
		if (!fill_area(falls, ROCK_CRAG, CRAGS_METERS, CRAGS_TRIES, 0.35f, 1.5f, &result->crags_x, &result->crags_z))
		{
			result->crags_x = -1.0f;
		}
		for (int pass = 0; pass < 7; pass++)
		{
			static const rock_sort_t order[7] = { ROCK_TOR, ROCK_STANDING, ROCK_OUTCROP, ROCK_LOOSE, ROCK_RIVER, ROCK_WOODS, ROCK_PLAIN };

			for (int n = 0; n < count; n++)
			{
				int cell = cells[n];

				switch (order[pass])
				{
					case ROCK_TOR: find_tors(falls, cell, away[cell]); break;
					case ROCK_STANDING: find_standing(falls, cell, away[cell]); break;
					case ROCK_OUTCROP: find_outcrops(falls, cell); break;
					case ROCK_LOOSE: find_loose_rocks(falls, cell, away[cell]); break;
					case ROCK_RIVER: find_river_rocks(falls, cell); break;
					case ROCK_WOODS: find_woods_rocks(falls, cell); break;
					case ROCK_PLAIN: find_plain_rocks(falls, cell); break;
					default: break;
				}
			}
		}
	}
	SDL_free(cells);
	SDL_free(away);
	return ok;
}

// The outcrops out on the plain, this one's own: no cliff near them
static int remove_outcrops(place_t *place)
{
	objects_t *objects = place->objects;
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int *cliffs = SDL_malloc((size_t)SDL_max(objects->instance_count, 1) * sizeof(int));
	int cliff_count = 0;
	int removed;

	if (remove == NULL || cliffs == NULL)
	{
		SDL_free(remove);
		SDL_free(cliffs);
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		int kind = kind_of_type(place, objects->instances[i].type);

		if (kind >= 0 && kind < CLIFF_KINDS)
		{
			cliffs[cliff_count++] = i;
		}
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *outcrop = &objects->instances[i];

		if (kind_of_type(place, outcrop->type) < CLIFF_KINDS)
		{
			continue;
		}
		remove[i] = 1;
		for (int n = 0; n < cliff_count && remove[i]; n++)
		{
			const object_instance_t *cliff = &objects->instances[cliffs[n]];

			if (SDL_fabsf(cliff->x - outcrop->x) < 0.7f * OUTCROP_FROM_CLIFF_METERS
				&& SDL_fabsf(cliff->z - outcrop->z) < 0.7f * OUTCROP_FROM_CLIFF_METERS)
			{
				remove[i] = 0;
			}
		}
	}
	removed = objects_remove_flagged(objects, remove);
	SDL_free(remove);
	SDL_free(cliffs);
	return removed;
}

bool place_rocks(objects_t *objects, terrain_t *terrain, const water_t *water, place_rocks_result_t *result)
{
	falls_t falls;
	place_t *place = &falls.place;
	int boxes;
	bool ok;

	SDL_zerop(result);
	SDL_zero(falls);
	place_start(place, objects, terrain, water, 0x40C5ull);
	result->removed = remove_outcrops(place) + clear_boulders(&falls, place->rock_types, ROCK_KINDS, 0);
	result->no_models = need_types(objects, place->rock_types, ROCK_KINDS);
	ok = falls_start(&falls);
	boxes = falls.cliff_count;
	ok = ok && find_fallen(&falls) && find_trees(&falls) && find_rocks(&falls, result);
	if (ok)
	{
		for (int n = 0; n < falls.count; n++)
		{
			for (int k = 0; k < ROCK_KINDS && !falls.boulders[n].there; k++)
			{
				if (place->rock_types[k] == falls.boulders[n].type)
				{
					int *counts[ROCK_SORTS] = { &result->river, &result->woods, &result->loose, NULL, &result->outcrops, &result->crags, &result->hoodoos,
						&result->standing, &result->tors, &result->arches };

					(*counts[rock_kinds[k].sort])++;
				}
			}
		}
		result->cleared = clear_boulders(&falls, NULL, 0, boxes);
		add_falls(&falls);
	}
	falls_free(&falls);
	return ok;
}
