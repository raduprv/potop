// Things of round wood (rail fences), from one sheet of it: a picture of a
// few poles' skins side by side, each unrolled, its two sides meeting, and
// every limb of the plan wrapped in one of them. As rock_planks.h's boards:
// far more detail than a baking of each, and one small set of textures.
//
// A plan with the line "sheet poles" (or "sheet wattle": twigs with their
// bark on, and stakes) and limb lines (rock_wood.h: their
// points and radii, rough, seed, ends cut, broken or point; how much bark is
// on one is its skin's affair) is made so. Its nails are heads, driven into
// the pole nearest to them, straight at its middle

#ifndef ROCK_POLES_H
#define ROCK_POLES_H

#include <stdbool.h>

#include "rock_bake.h"
#include "rock_planks.h"
#include "rock_sheet.h"
#include "rock_wood.h"

// triangles, errors: each level's. False: out of memory
// The place of round wood on a sheet that may have other things on it: its
// skins from left on, side by side, and a column of sawn ends at its right.
// Widths are in 2048ths of the sheet
#define POLES_SHEET_TALL 2.56f             // meters: the height of every sheet with poles on it
#define POLES_END_WIDTH 160
#define POLES_END_COUNT 10
#define POLES_KINDS 3
#define POLES_MOST_SKINS 12

typedef struct
{
	float meters;                          // how wide the sheet is
	float left;
	bool ropes;                            // its twigs are ropes
	bool metal;                            // its poles are tubes
	int counts[POLES_KINDS];               // skins of twigs, of thin poles, of thick ones
	float widths[POLES_KINDS];
	float radii[POLES_KINDS];              // a pole up to so thick has one of them (meters)
	float bark[POLES_MOST_SKINS];          // how much of it is left, each (a twig has all)
	float ring_scale;                      // of the lengths between a pole's rings of vertices
	float errors[PLANKS_LEVELS];
} poles_sheet_t;

// place: across the sheet (2048ths), from the first skin's left on; s up it (meters)
texel_t poles_texel(const poles_sheet_t *sheet, float place, float s);
void add_pole(prop_mesh_t *mesh, const poles_sheet_t *sheet, const rock_wood_t *plan, int level);

// which: PLANKS_POLES or PLANKS_WATTLE
bool poles_grow(planks_t which, const rock_wood_t *poles, int count, const float (*nails)[3], int nail_count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
