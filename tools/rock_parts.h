// Things made of parts (rock_goods.c, rock_machines.c): where a part
// stands, and the parts any sheet can have. A thing is made anew for every
// level of detail, the same each time

#ifndef ROCK_PARTS_H
#define ROCK_PARTS_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_poles.h"
#include "rock_sheet.h"

// Kept off a strip's sides (2048ths): far off, the picture's smaller levels
// have what is beside it in them. What is painted there is what comes after
// the other side
static inline float part_inset(float width)
{
	float inset = 0.075f * width;

	return inset < 1.5f ? 1.5f : (inset > 14.0f ? 14.0f : inset);
}

typedef struct
{
	prop_mesh_t *mesh;
	int level;
	uint32_t seed;                         // the thing's
	uint32_t drawn;                        // of its chances
	float axes[3][3];                      // where what is made now stands: its x, y, z out there
	float origin[3];
	float lap;                             // part_lathe's: each time its strip goes on beside itself, from so much farther up it (0: the same)
} assembly_t;

// 0..1; -1..1
float part_chance(assembly_t *assembly);
float part_any(assembly_t *assembly);
void part_turned(const assembly_t *assembly, const float in[3], float out[3]);
void part_placed(const assembly_t *assembly, const float in[3], float out[3]);
// What follows stands there, turned by so much about y, then x (radians)
void part_stand(assembly_t *assembly, const float base[3], float x, float y, float z, float about_y, float about_x);
// place: across the sheet (2048ths), s up it (meters); the tangent: the way place grows, s along tangent x normal
uint32_t part_vertex(assembly_t *assembly, const float at[3], const float normal[3], const float tangent[3], float place, float s);
void part_face(assembly_t *assembly, const float corners[4][3], const float normal[3], const float tangent[3], const float places[4][2]);
// A round thing through places with radii, its strip once round it
void part_tube(assembly_t *assembly, const float (*path)[4], int count, int sides_most, float left, float width, float from, bool caps);
// Turned on a lathe: its outline (along way, radius), outward where it runs
// along way, its strip as many times round it as keeps it its size (one whose
// two sides meet). meters: how wide the sheet is
void part_lathe(assembly_t *assembly, const float base[3], const float way[3], const float (*profile)[2], int count, int sides_most, float left, float width, float meters, float from);

#endif
