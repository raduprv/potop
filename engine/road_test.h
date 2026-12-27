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

#include "objects.h"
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

// Lays an old asphalt road's pieces over the one just laid (the same place
// given), end to end, each turned and tilted to the ground under it, some
// meters of it gone here and there and wherever the ground is too uneven,
// a slab or some chunks left there (road_slab_1, road_chunks.. if objects.ini
// has them): objects
// of the types road_way_1.. (tools/rock_roadside.h's ways; objects.ini), a
// map saved with them there keeps them. How many; 0: no such types
int road_test_lay_asphalt(const terrain_t *terrain, objects_t *objects, float x, float z, float yaw_degrees);

// How well grass grows at a spot by the trial road, of what it would
// without one (0..1): none in its ruts nor on its asphalt, a little between
// the ruts, right up to its sides. 1: no road there
float road_test_growth(float x, float z);

// Takes it away
void road_test_clear(terrain_t *terrain, terrain_renderer_t *renderer);
// ...and every asphalt road there is
void road_test_clear_asphalt(objects_t *objects);

#endif
