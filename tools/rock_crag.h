// A crag: hard stone broken along its joints. Three families of planes go
// through all of it, about square to each other, leaning together; between
// them it is in blocks, large and small, and the outer ones are gone. What
// is left has steps, notches and corners whose faces lie in the same few
// planes, whichever block they are of.
//
// A plan's lines for it, after "crag NAME" (rock_grow.h: the rest of a plan):
//
//   size X Y Z                 how far it reaches from its middle (x, z) and from the ground (y), meters
//   sink M                     how far it goes into the ground (0.4); its foot is closed: it can be turned any way
//   block X Y Z                how big its blocks are, about, along each family
//   lean YAW PITCH ROLL        how the families stand (degrees); pitch and roll: its beds' slope
//   skew DEGREES               how far from square they are to each other, at most (16)
//   ragged 0..1                how uneven what is gone is (0.3)
//   peak X Z                   where it is highest (0 0)
//   cuts N                     oblique breaks across all of it (1, at most 4)
//   cracks 0..1                how many of the joints left in it gape (0.4)
//   gape M                     how wide its upright joints have opened, about: real gaps in it, for a big one (0: none)
//   worn M                     how much its edges are broken off (0.03)
//   seed N

#ifndef ROCK_CRAG_H
#define ROCK_CRAG_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"

#define CRAG_MAX_PLANES 28                 // of a family
#define CRAG_MAX_CUTS 4

typedef struct
{
	char name[32];
	float size[3];
	float sink;
	float block[3];
	float lean[3];
	float skew;
	float ragged;
	float peak[2];
	int cuts;
	float cracks;
	float gape;
	float worn;
	uint32_t seed;
} rock_crag_t;

// One made
typedef struct
{
	rock_crag_t plan;
	float normals[3][3];                   // the families'
	float back[3][3];                      // from how far along each to a place
	int plane_counts[3];
	float planes[3][CRAG_MAX_PLANES];      // how far along the family's normal each is
	float tilts[3][CRAG_MAX_PLANES][2];    // a little off the family's: by the other two
	uint16_t *blocks;                      // each cell's between the planes: 0 gone, else its block's number
	float (*corners)[2][4];                // each block's own breaks: planes, by how far along each family (0: none)
	float cuts[CRAG_MAX_CUTS][4];
} crag_t;

void rock_crag_defaults(rock_crag_t *plan);
// (false: out of memory)
bool crag_create(crag_t *crag, const rock_crag_t *plan);
void crag_destroy(crag_t *crag);
// How far a point is out of it, about (under 0: in it); finest
// over 0: without what is too fine for a mesh, its cracks
float crag_distance(const crag_t *crag, const float at[3], float finest);
void crag_look(const crag_t *crag, const float at[3], rock_told_t *told);
void crag_bounds(const crag_t *crag, float low[3], float high[3]);

#endif
