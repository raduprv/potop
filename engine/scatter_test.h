// A trial of the new scatter (the console's scatter_test): tufts of grass
// made of triangles alone, no texture, nothing cut out, over a disc of the
// ground round the eye (SCATTER_TEST_RADIUS_METERS). Kept in memory alone,
// nothing of it saved; the blades of grass.h grow on outside it as before.
//
// The tufts are placed once, on the CPU, when the trial is laid: a few
// kinds, each a few shapes, each shape three levels of detail. Every frame
// the card (scatter_test.comp) picks those in view, thins them with the
// distance, chooses each one's level and writes it into its shape's list,
// drawn by one indirect draw a list. Lit as the blades are (grass.frag).
// They cast no shadows, as the blades.
//
// In the disc the ground's grass is shown as its earth (the cells marked
// in the material map's spare byte, MATERIAL_SCATTER), with patches of
// short turf over it: where they are is one function of the place
// (scatter_turf, terrain_materials.glsl's and the one here), read by the
// ground and by the placing both, so the tufts stand on the patches.

#ifndef SCATTER_TEST_H
#define SCATTER_TEST_H

#include <stdbool.h>
#include <stdint.h>

#include "camera.h"
#include "gpu.h"
#include "grass.h"
#include "settings.h"
#include "terrain.h"
#include "terrain_renderer.h"

#define SCATTER_TEST_RADIUS_METERS 64.0f

// What grows (the ground's turf goes by it too: terrain_renderer.h's
// scatter_window's w is this + 1)
typedef enum
{
	SCATTER_LOOK_GREEN = 0,                // a meadow's: thick, green, few bare patches
	SCATTER_LOOK_DRY,                      // an arid land's: straw, bare earth between
	SCATTER_LOOK_COUNT
} scatter_look_t;

// A look by its name ("green", "dry"); SCATTER_LOOK_COUNT: none of them
scatter_look_t scatter_test_look(const char *name);

typedef struct
{
	gpu_compute_pipeline_t *cull_pipeline;
	gpu_pipeline_t *pipeline;
	gpu_buffer_t *vertex_buffer;           // every shape at every level, one after the other
	gpu_buffer_t *index_buffer;
	gpu_buffer_t *tuft_buffer;             // the tufts placed (scatter_test.comp)
	gpu_buffer_t *shown_buffer;            // those of this frame, a range a draw
	gpu_buffer_t *count_buffer;            // the draws' arguments, as the shader counts them
	gpu_buffer_t *argument_buffer;         // a copy of those, for the draws
	uint32_t tuft_count;                   // 0: no trial laid
	bool uploaded;                         // what was laid has reached the card
	bool prepared;                         // this frame's are chosen
} scatter_test_t;

// Lays it round (x, z), in place of the one before. False: no shaders, no
// memory, no material map
bool scatter_test_lay(scatter_test_t *scatter, terrain_t *terrain, terrain_renderer_t *renderer, scatter_look_t look, float x, float z);

// Takes it away and frees what it had (terrain, renderer: NULL when they
// go too)
void scatter_test_clear(scatter_test_t *scatter, terrain_t *terrain, terrain_renderer_t *renderer);

// Chooses this frame's tufts, before the scene's pass
void scatter_test_prepare(scatter_test_t *scatter, const camera_t *camera, const grass_world_t *world);

// Draws them, in the scene's pass (its block pushed), scene_height pixels high
void scatter_test_draw(scatter_test_t *scatter, gpu_render_pass_t *pass, const camera_t *camera, uint32_t scene_height,
	const render_settings_t *render, const grass_world_t *world);

#endif
