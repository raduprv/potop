// A trial of the roads drawn by the terrain's shader (the console's
// road_test): one cart road a hundred meters long, laid from the eye
// onwards over whatever is there, following the ground. Kept in memory
// alone, nothing of it saved.
//
// Its cells are marked in the material map's spare byte (MATERIAL_ROAD;
// over them the renderer uploads it as their cover), and where the road
// runs is in a small texture of its own (ROAD_TEXTURE_SIDE texels a side,
// ROAD_TEXTURE_TEXELS_PER_METER), read by the shaders only at the marked
// cells: how far to the side of its middle a spot is (signed) and how far
// from its nearer end, both over ROAD_TEXTURE_REACH_METERS, and which way
// its side is (x, z). Under that, in the texture's other half, the same
// window over again: how the ground there colors the road's earth (what it
// is multiplied by, over ROAD_TINT_MOST), smoothed over some meters, so
// that it changes along the road and not where one ground meets another.
// What it looks like is all in the shaders
// (terrain_materials.glsl, road_dirt).

#ifndef ROAD_TEST_H
#define ROAD_TEST_H

#include <stdbool.h>

#include "terrain.h"
#include "terrain_renderer.h"

// (terrain_materials.glsl has the same: ROAD_REACH_METERS)
#define ROAD_TEXTURE_REACH_METERS 8.0f
#define ROAD_TEXTURE_SIDE 256
#define ROAD_TINT_MOST 4.0f
#define ROAD_TEXTURE_TEXELS_PER_METER 2.0f

// Lays it from (x, z) towards the heading (degrees, the camera's: 0 looks
// towards -Z), in place of the one before. False: no memory, no texture
bool road_test_lay(terrain_t *terrain, terrain_renderer_t *renderer, float x, float z, float yaw_degrees);

// Takes it away
void road_test_clear(terrain_t *terrain, terrain_renderer_t *renderer);

#endif
