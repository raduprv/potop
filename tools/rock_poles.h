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
#include "rock_wood.h"

// triangles, errors: each level's. False: out of memory
// which: PLANKS_POLES or PLANKS_WATTLE
bool poles_grow(planks_t which, const rock_wood_t *poles, int count, const float (*nails)[3], int nail_count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
