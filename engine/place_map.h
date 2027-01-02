// What the new populator's pieces (place_cliffs.c, place_trees.c) look at
// and share: the coarse heights, where the mountains' feet are, what was
// built, what is nature and makes room. Theirs alone: the game has their own
// headers.

#ifndef PLACE_MAP_H
#define PLACE_MAP_H

#include <stdbool.h>

#include <SDL3/SDL.h>

#include "noise.h"
#include "objects.h"
#include "terrain.h"
#include "water.h"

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

// (object_instance_t's flatten 1, objects_update_rotation)
#define FLATTEN_RADIANS 1.4f

#define CLIFF_KINDS 6
#define OUTCROP_KINDS 4
#define KINDS (CLIFF_KINDS + OUTCROP_KINDS)

#define BOULDER_KINDS 8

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
typedef struct
{
	const char *name;
	rock_sort_t sort;
} rock_kind_t;

extern const rock_kind_t rock_kinds[ROCK_KINDS];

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
	int tree_category;             // objects.ini's: trees, dead wood (-1: not there)
	int wood_category;
	int bush_category;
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

static inline float smooth_between(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

static inline float mix_float(float from, float to, float share)
{
	return from + (to - from) * share;
}

bool place_make_field(place_t *place);
float place_field_at(const place_t *place, float x, float z);
// The way up there (a unit), false where it is level
bool place_way_up(const place_t *place, float x, float z, float *up_x, float *up_z);
// How much of a mountain's foot a spot is: how much more it climbs above
// than below (below 0: it is none)
float place_foot_score(const place_t *place, float x, float z, float up_x, float up_z, float climb_least, float *climb_out);
void place_mark_taken(place_t *place, float x, float z, float radius, uint8_t what);
// Whether anything of 'what' is in the circle
bool place_any_taken(const place_t *place, float x, float z, float radius, uint8_t what);
// What grows or lies there by objects.ini's rules: it makes room
// (and so do what the other pieces brought, and every tree)
bool place_is_nature(const place_t *place, const object_instance_t *instance);
int place_kind_of_type(const place_t *place, int type);
// What was built, laid out or put there by hand (but the cliffs)
void place_mark_built(place_t *place);
bool place_any_water(const place_t *place, float x, float z, float radius);
void place_start(place_t *place, objects_t *objects, terrain_t *terrain, const water_t *water, uint64_t salt);
// How far every coarse cell is from a mountain's foot (meters): the feet
// 0, then across the cells there and back
float *place_distance_from_feet(const place_t *place);
// The mean of the coarse heights so far round a spot, and the lowest there
float place_ring_about(const place_t *place, float x, float z, float radius, float *lowest);
float place_random_spot(random_t *random, int cell);
// How wide a tree's or a stump's wood is at its foot, from its middle out
// (meters at size 1; 0: it lies, or has no wood). Goes through its whole
// model: ask once a type
float place_foot_radius(const objects_t *objects, int type);
// How far what stands there goes into the ground (0 or below: a
// lift_meters), so that the whole rim of its foot, that wide, is in it
float place_sink(const terrain_t *terrain, float x, float z, float foot_radius);

#endif
