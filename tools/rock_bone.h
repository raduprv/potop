// Bones: skulls, antlers, horns, ribs, whole skeletons. Modelled as in clay:
// a shape is a list of balls, rods, slabs and rings, each melted into what is
// before it in the list, or cut out of it; a bone is a shape put somewhere,
// as often as one likes. (In the rockator for its grid, its mesher and its
// baking: its material is named "wood" and drawn as any prop's.)
//
// A plan's lines for it (rock_grow.h: the rest of a plan):
//
//   shape NAME [unit M]          what follows are its lumps, in so many meters (0.01: centimeters)
//   ball X,Y,Z RX,RY,RZ          an egg: its middle, how far it reaches each way
//   slab X,Y,Z HX,HY,HZ [round R]     a block, its halves
//   ring X,Y,Z BIG,SMALL         round its own z
//   rod X,Y,Z,R X,Y,Z,R ..       through points with radii (2 to 12), in a curve
//     all of them:
//     both                       another on the other side: what is at x is at -x too
//     cut                        taken away
//     blend R                    melted into the rest so far (0)
//     turn YAW PITCH ROLL        balls, slabs, rings: degrees
//     flat F X,Y,Z               a rod: so much of its thickness that way (0.5: half; 2: twice)
//     straight                   a rod: no curve
//     as bone|antler|horn|tooth  what it is of (bone)
//   bone SHAPE X Y Z [options]   one of a shape
//     turn YAW PITCH ROLL        degrees; pitch: its +z end down
//     size S                     (1)
//     mirror                     its left its right
//     rest M                     moved up or down till it lies on the ground, so far in it
//     joined                     it moves with the one before it (rest: all of them together)
//     age 0..1                   0: yellow, whole; 1: bleached, cracked (0.6)
//     seed N

#ifndef ROCK_BONE_H
#define ROCK_BONE_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"

#define BONE_MAX_SHAPES 64
#define BONE_MAX_LUMPS 1536
#define BONE_MAX_POINTS 12
#define BONE_MAX_BONES 640

typedef enum
{
	LUMP_BALL,
	LUMP_SLAB,
	LUMP_RING,
	LUMP_ROD,
} lump_kind_t;

typedef enum
{
	OF_BONE,
	OF_ANTLER,
	OF_HORN,
	OF_TOOTH,
} bone_stuff_t;

typedef struct
{
	lump_kind_t kind;
	bone_stuff_t of;
	bool both;
	bool cut;
	bool straight;
	float blend;
	float at[3];
	float size[3];
	float round;
	float turn[3];
	float flat;                            // 0: round
	float flat_way[3];
	int point_count;
	float points[BONE_MAX_POINTS][4];
} rock_lump_t;

typedef struct
{
	char name[32];
	float unit;
	int first, end;                        // of the lumps
} rock_shape_t;

typedef struct
{
	int shape;
	float at[3];
	float turn[3];
	float size;
	bool mirrored;
	bool rests;
	bool joined;
	float sink;
	float age;
	uint32_t seed;
} rock_bone_t;

typedef struct
{
	int shape_count;
	rock_shape_t shapes[BONE_MAX_SHAPES];
	int lump_count;
	rock_lump_t lumps[BONE_MAX_LUMPS];
	int bone_count;
	rock_bone_t bones[BONE_MAX_BONES];
} rock_bones_t;

typedef struct lump_t lump_t;
typedef struct bone_t bone_t;

// All of a plan's, made
typedef struct
{
	const rock_bones_t *plan;
	lump_t *lumps;
	bone_t *bones;
	int bone_count;
	float low[3];
	float high[3];
	int counts[3];                         // the coarse cells: which bones are near each
	uint32_t *starts;
	uint16_t *lists;
} bones_t;

// (false: out of memory)
bool bones_create(bones_t *bones, const rock_bones_t *plan);
void bones_destroy(bones_t *bones);
void bone_bounds(const bones_t *bones, int bone, float low[3], float high[3]);
// How far a point is from those bones (under 0: in one), about. finest over
// 0: for a mesh with such a step, without what is too fine for it
float bones_distance(const bones_t *bones, int first, int end, const float at[3], float finest);
void bones_look(const bones_t *bones, const float at[3], rock_told_t *told);

#endif
