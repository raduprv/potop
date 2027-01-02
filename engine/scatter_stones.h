// A trial: the stones lying about, from some ten centimeters to twenty, on
// bare and arid earth, needles, fallen leaves and in the grass (anything bigger is an object, placed
// as one; anything smaller is in the ground's textures). On from the start;
// the console's scatter_stones turns them off and on. Nothing of it saved.
//
// Laid as the trial's tufts are (scatter_test.h): on tiles of the ground
// round the eye, each once, on the CPU, always the same for the same spot
// of the map; every frame the tiles in view are gathered here, the card
// (scatter_stones.comp) looks at each stone, chooses its level of detail by
// how big it is on screen and writes it into its shape's list. A stone is
// seen as far as it is some two pixels and a half wide.
//
// Two sorts of shapes: broken, angular and flattish, where the ground is
// bare; worn, rounder, in the grass. Their looks: six kinds of stone, their
// own pictures (tools/potop_texture pebbles: data/textures/pebble_*), read
// at some place in them, another for every stone.
//
// They cast no shadow into the shadow maps: a dark patch is laid on the
// ground under each, longer away from the sun (scatter_stones_shade.frag),
// over the terrain once it is drawn. No physics.

#ifndef SCATTER_STONES_H
#define SCATTER_STONES_H

#include <stdbool.h>
#include <stdint.h>

#include "camera.h"
#include "gpu.h"
#include "scatter_test.h"
#include "settings.h"
#include "terrain.h"

typedef struct stone_tile_t stone_tile_t;

typedef struct
{
	bool on;
	scatter_look_t look;                   // whose bare patches they were laid by (scatter_test_turf)
	gpu_compute_pipeline_t *cull_pipeline;
	gpu_pipeline_t *pipeline;
	gpu_pipeline_t *shade_pipeline;
	gpu_texture_t *color_array;            // a layer a kind of stone
	gpu_texture_t *normal_array;
	gpu_buffer_t *vertex_buffer;           // every shape at every level, then the patch of shade
	gpu_buffer_t *index_buffer;
	gpu_buffer_t *stone_buffer;            // the stones, a slot a tile
	gpu_buffer_t *group_buffer;            // which of them to look at this frame: a first one, how many, a compute group each
	gpu_buffer_t *shown_buffer;            // those of this frame, a range a draw
	gpu_buffer_t *count_buffer;            // the draws' arguments, as the shader counts them
	gpu_buffer_t *argument_buffer;         // a copy of those, for the draws
	stone_tile_t *tiles;
	void *laid;                            // the tiles laid in a frame, on their way to the card
	uint32_t *groups;                      // group_buffer's, as they are gathered
	uint32_t group_count;                  // this frame's (0: nothing to choose from)
	bool prepared;                         // this frame's are chosen
} scatter_stones_t;

// Turns them on. False: no shaders, no memory; they are off then
bool scatter_stones_start(scatter_stones_t *stones);

// Turns them off and frees all they had
void scatter_stones_stop(scatter_stones_t *stones);

// Another ground (a map loaded, made): every tile laid anew
void scatter_stones_forget(scatter_stones_t *stones);

// The stones in a square of the ground from (x, z) that something else
// should keep off: x, z and how far from there, at most so many of them;
// how many. (Worked out from the ground alone, whether they are on or not)
int scatter_stones_lying(const terrain_t *terrain, scatter_look_t look, float x, float z, float side_meters, float (*places_out)[3], int most);

// Lays the tiles that are missing (a few a frame) and gathers those in view,
// before the scene's pass; the card chooses in steps, as scatter_test.h's. look: the grass's
void scatter_stones_prepare(scatter_stones_t *stones, const camera_t *camera, const terrain_t *terrain, const render_settings_t *render,
	const scatter_world_t *world, scatter_look_t look);

void scatter_stones_step(scatter_stones_t *stones, const scatter_world_t *world, scatter_step_t step);

// Draws them, in the scene's pass (its block pushed)
void scatter_stones_draw(scatter_stones_t *stones, gpu_render_pass_t *pass, const scatter_world_t *world);

// The shade under them, over the terrain drawn
void scatter_stones_draw_shade(scatter_stones_t *stones, gpu_render_pass_t *pass);

#endif
