// What the trial scatters (scatter_test.h's grass, scatter_stones.h's
// stones) both need of the ground they are laid on, and of the squares of it
// (tiles) they are laid in, round the eye.

#ifndef SCATTER_GROUND_H
#define SCATTER_GROUND_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "math3d.h"
#include "scene_uniforms.h"
#include "terrain.h"

// The card's steps of choosing a frame's: each waits for the one before.
// What one scatter does and what the other does at the same step have
// nothing to do with each other: side by side (gpu.h, gpu_side_by_side)
typedef enum
{
	SCATTER_STEP_BEGIN = 0,                // the lists emptied
	SCATTER_STEP_CULL,                     // filled
	SCATTER_STEP_END,                      // their draws' counts cut to what there is room for
	SCATTER_STEP_COPY,                     // copied to where the draws read them
	SCATTER_STEP_COUNT
} scatter_step_t;

// What the scatters need of the world, as the renderers have it
typedef struct
{
	gpu_texture_t *water_texture;         // RG32F (water_gpu_depth_texture)
	gpu_texture_t *overlay_texture;       // R16F: snow (ground_overlay.h; NULL: none)
	gpu_texture_t *variation_texture;
	gpu_texture_t *cloud_shadow_texture;  // NULL: the variation texture stands in
	gpu_texture_t *sky_occlusion_texture; // the sky's light on the ground (sky_occlusion.h; NULL: none)
	gpu_texture_t *sky_layers_texture;    // its layers, the light the land round sends back (NULL with it)
	int map_size;                          // cells per side
	float cell_size_meters;
	float max_height_meters;
	const float *wind_uniform;             // objects_t.wind_uniform (8 floats: the plants' wind)
	const scene_uniforms_t *scene;
	gpu_texture_t *far_shadow_texture;
	gpu_texture_t *near_shadow_texture;   // (none: the far one)
} scatter_world_t;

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
