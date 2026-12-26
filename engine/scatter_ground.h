// What the trial scatters (scatter_test.h's grass, scatter_stones.h's
// stones) both need of the ground they are laid on, and of the squares of it
// (tiles) they are laid in, round the eye.

#ifndef SCATTER_GROUND_H
#define SCATTER_GROUND_H

#include <stdbool.h>
#include <stdint.h>

#include "math3d.h"
#include "terrain.h"

// A spot's own number, the same every time (never 0): what chance starts from there
uint32_t scatter_spot_hash(int32_t x, int32_t y);

// The ground's height on the terrain's own two triangles a cell (the
// quad split from corner 10 to corner 01, terrain_renderer.c), and how
// much it rises a meter along x and z
float scatter_ground_height(const terrain_t *terrain, float x, float z, float rise_out[2]);

// A place in cells moved as the terrain moves its materials' borders
// (terrain_materials.glsl's soil_warped_position, terrain_map_slots)
void scatter_ground_warp(float *grid_x, float *grid_z);

// The revisions of the ground (terrain_chunk_t) under the corners of a
// square from (x, z), and so far round it, added up: another sum, another
// ground
uint32_t scatter_ground_revision(const terrain_t *terrain, float x, float z, float side_meters, float around_meters);

// A slot's tile round the eye: the one of all that share the slot (every
// tiles_a_side-th) that is nearest
int32_t scatter_tile_of_slot(int32_t tiles_a_side, int32_t slot, int32_t eye_tile);

// How near the eye a square from (x, z) comes (level, meters)
float scatter_square_distance(float x, float z, float side_meters, vec3_t eye);

// Whether any of a box may be in view
bool scatter_box_seen(const frustum_t *frustum, const float low[3], const float high[3]);

#endif
