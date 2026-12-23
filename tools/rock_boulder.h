// A boulder: one rough stone, from a block lying in the grass to a slab
// standing on end, taller than a man. A box at heart, its corners knocked off
// by a dozen planes, its edges worn round, more here than there; then the
// weather: swells and hollows, flat breaks, knobs, pits, a crack or two.
//
// A plan's line for it (rock_grow.h: the rest of a plan):
//
//   boulder X Y Z                its middle: what of it is under the ground is not seen
//     size X Y Z                 how far it reaches from its middle, each way (meters)
//     turn YAW PITCH ROLL        degrees
//     point 0..1                 how much narrower it is at its top (0.1)
//     peak X Z                   where its top is, off its middle, by its size (0 0)
//     knocked 0..1               how much of its corners is gone (0.5)
//     round M                    how round its edges are (0.05)
//     rough 0..                  how uneven it is (1)
//     worn 0..1                  how far a river has rolled it round (0); such a one has its own color, bands, veins
//     pits 0..1                  how pitted (0.4)
//     cracks N                   that run into it (0, at most 3)
//     beds M                     layered: how thick its beds are, about (0: not)
//     seed N

#ifndef ROCK_BOULDER_H
#define ROCK_BOULDER_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"

#define BOULDER_PLANES 18
#define BOULDER_MAX_CRACKS 3

typedef struct
{
	float at[3];
	float size[3];
	float turn[3];
	float point;
	float peak[2];
	float knocked;
	float round;
	float rough;
	float worn;
	float pits;
	int cracks;
	float beds;
	uint32_t seed;
} rock_boulder_t;

// One made
typedef struct
{
	rock_boulder_t plan;
	float axes[3][3];                      // its own directions, in the world's
	float reach;                           // no part of it is farther from its middle
	float planes[BOULDER_PLANES][4];
	float cracks[BOULDER_MAX_CRACKS][4];
} boulder_t;

void rock_boulder_defaults(rock_boulder_t *plan);
void boulder_create(boulder_t *boulder, const rock_boulder_t *plan);
// How far a point is out of it, about (under 0: in it). finest over 0: for a
// mesh with such a step, without what is too fine for it
float boulder_distance(const boulder_t *boulder, const float at[3], float finest);
void boulder_look(const boulder_t *boulder, const float at[3], rock_told_t *told);
void boulder_bounds(const boulder_t *boulder, float low[3], float high[3]);

#endif
