// Wood: trunks lying dead, stumps, branches, stakes and woven rods, split
// rails, boards. Every piece is its own, none is straight. (In the rockator
// for its grid, its mesher and its baking: what it makes is no stone, its
// material is named "wood" and drawn as any prop's.)
//
// A plan's lines for it, a piece each (rock_grow.h: the rest of a plan):
//
//   limb THROUGH.. [options]     a round one, through points X,Y,Z,RADIUS, from its thick end on (2 to 24)
//     bark 0..1                  how much of its bark is left (1)
//     ends A B                   cut, broken, round or point: its first end's, its last's (cut cut)
//     flare 0..                  wider at its first end, as a trunk at its roots (0)
//     hollow 0..1                rotten out, from both its ends, so much of its radius (0)
//     join M                     grown together with what is before it in the plan, rounded so far (0: only touching)
//   board X,Y,Z X,Y,Z WIDTH THICK [options]     sawn or split, from one end to the other
//     roll DEGREES               round its length (0: its width lies flat, or, of an upright one, along x)
//     ends A B                   cut, broken or point
//     bow M                      bent so far out in its middle (its own, a little, without it)
//     twist DEGREES              from one end to the other
//   both:
//     age 0..1                   0: fresh, tan; 1: long out in the weather, silver gray (0.8)
//     rough 0..                  how uneven (1)
//     seed N                     (else by its place in the plan)
//   nail X,Y,Z                   an iron one's head, and the rust under it

#ifndef ROCK_WOOD_H
#define ROCK_WOOD_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"

#define WOOD_MAX_POINTS 24
#define WOOD_MAX_NAILS 512

typedef enum
{
	WOOD_CUT,
	WOOD_BROKEN,
	WOOD_ROUND,
	WOOD_POINT,
} wood_end_t;

typedef struct
{
	bool board;
	int point_count;
	float points[WOOD_MAX_POINTS][4];      // x, y, z, radius
	float bark;
	wood_end_t ends[2];
	float flare;
	float hollow;
	float join;
	float width, thick;                    // a board's
	float roll, twist;
	float bow;
	float nails[3];                        // where along it (0: none): for a board from a sheet (rock_planks.h)
	float age;
	float rough;
	uint32_t seed;
} rock_wood_t;

typedef struct wood_piece_t wood_piece_t;

// All of a plan's, made
typedef struct
{
	wood_piece_t *pieces;
	int piece_count;
	float nails[WOOD_MAX_NAILS][3];
	int nail_count;
	float low[3];
	float high[3];
	int counts[3];                         // the coarse cells: which pieces are near each
	uint32_t *starts;
	uint32_t *lists;                       // piece, first segment, last: 3 numbers each
} wood_t;

void rock_wood_defaults(rock_wood_t *plan);
// (false: out of memory)
bool wood_create(wood_t *wood, const rock_wood_t *plans, int count, const float (*nails)[3], int nail_count);
void wood_destroy(wood_t *wood);
// finest over 0: for a mesh with such a step, without its bark's furrows and its grain
float wood_distance(const wood_t *wood, const float at[3], float finest);
// The pieces from one on that are grown together: the first after them
int wood_group_end(const wood_t *wood, int first);
void wood_group_bounds(const wood_t *wood, int first, int end, float low[3], float high[3]);
// As wood_distance, from those alone
float wood_group_distance(const wood_t *wood, int first, int end, const float at[3], float finest);
// How far a point is off the nearest piece's side, in or out of it
float wood_off(const wood_t *wood, const float at[3]);
void wood_look(const wood_t *wood, const float at[3], rock_told_t *told);

#endif
