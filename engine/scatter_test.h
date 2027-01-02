// The grass: tufts made of triangles alone, no texture, nothing cut out,
// wherever the ground shows grass. On from the start; the console's
// scatter_test tells which look it has, or turns it off (the bare ground's
// texture). Nothing of it saved.
//
// The tufts stand on tiles of the ground (SCATTER_TEST_TILE_METERS a side)
// round the eye, out to SCATTER_TEST_REACH_METERS: a tile is laid once, on
// the CPU, as the eye comes near, always the same for the same spot of the
// map, and kept until it is far away or its ground changes. A few kinds,
// each a few shapes, each shape three levels of detail. Every frame the
// tiles in view are gathered here, of a far one only as many tufts as can
// show there; the card (scatter_test.comp) looks at those one by one,
// chooses each one's level and writes it into its shape's list, drawn by
// one indirect draw a list. Lit by grass.frag. They cast no shadows. Past them, out to
// SCATTER_TEST_CLUMP_REACH_METERS, clumps: a mesh of a dozen wide blades for
// all the tufts of some two square meters, colored as the ground there
// (scatter_meadow), on larger tiles, laid and chosen the same way.
//
// The ground's grass is shown as the dirt's texture with patches of the
// grass's own (turf) over it (terrain.frag's scatter_soil): where they are is one function of the place
// (scatter_turf, terrain_materials.glsl's and scatter_test.c's turf_at),
// read by the ground and by the placing both, so the tufts stand on them.
//
// The cracked clay has patches of the dry look's grass, on any map (kinds of
// their own, KIND_STEPPE_*): where, scatter_steppe tells (scatter_test_steppe
// here), and the ground under them turns from clay to earth and straw turf.
//
// The woods' floor (fallen leaves; hardly the needles) has thin dark grass in
// patches (KIND_SHADE_*), where the sky is seen: under thick crowns the card
// leaves them out. The ground there is greened by the same (scatter_shade).
// Fallen twigs lie on it too (KIND_TWIG_*), on the needles as well: tubes of
// triangles, no texture, gone some 30 to 40 m off.

#ifndef SCATTER_TEST_H
#define SCATTER_TEST_H

#include <stdbool.h>
#include <stdint.h>

#include "camera.h"
#include "gpu.h"
#include "scatter_ground.h"
#include "settings.h"
#include "terrain.h"

#define SCATTER_TEST_TILE_METERS 8.0f
#define SCATTER_TEST_REACH_METERS 96.0f
// (the clumps past them)
#define SCATTER_TEST_CLUMP_TILE_METERS 32.0f
#define SCATTER_TEST_CLUMP_REACH_METERS 288.0f

// What grows (the ground's turf goes by it too: terrain_renderer.h's
// scatter_look is this + 1)
typedef enum
{
	SCATTER_LOOK_GREEN = 0,                // a meadow's: thick, green, few bare patches
	SCATTER_LOOK_DRY,                      // an arid land's: straw, bare earth between
	SCATTER_LOOK_COUNT
} scatter_look_t;

// A look by its name ("green", "dry"); SCATTER_LOOK_COUNT: none of them
scatter_look_t scatter_test_look(const char *name);

// How much turf a look's ground has there (0..1): terrain_materials.glsl's
// scatter_turf
float scatter_test_turf(scatter_look_t look, float x, float z);

// How much of dry grass the cracked clay has there (0..1), in patches:
// terrain_materials.glsl's scatter_steppe
float scatter_test_steppe(float x, float z);

typedef struct scatter_tile_t scatter_tile_t;

typedef struct
{
	bool on;
	scatter_look_t look;
	gpu_compute_pipeline_t *cull_pipeline;
	gpu_pipeline_t *pipeline;
	gpu_buffer_t *vertex_buffer;           // every shape at every level, one after the other
	gpu_buffer_t *index_buffer;
	gpu_buffer_t *tuft_buffer;             // the tufts, a slot a tile
	gpu_buffer_t *group_buffer;            // which of them to look at this frame: a first one, how many, a compute group each
	gpu_buffer_t *shown_buffer;            // those of this frame, a range a draw
	gpu_buffer_t *count_buffer;            // the draws' arguments, as the shader counts them
	gpu_buffer_t *argument_buffer;         // a copy of those, for the draws
	scatter_tile_t *tiles;
	void *laid;                            // the tiles laid in a frame, on their way to the card
	uint32_t *groups;                      // group_buffer's, as they are gathered
	uint32_t group_count;                  // this frame's (0: nothing to choose from)
	bool stones;                           // laid round the scattered stones (scatter_stones.h)
	bool prepared;                         // this frame's are chosen
} scatter_test_t;

// Turns it on with that look (again: another look). False: no shaders, no
// memory; it is off then
bool scatter_test_start(scatter_test_t *scatter, scatter_look_t look);

// Turns it off and frees all it had
void scatter_test_stop(scatter_test_t *scatter);

// Another ground (a map loaded, made): every tile laid anew
void scatter_test_forget(scatter_test_t *scatter);

// Lays the tiles that are missing (a few a frame) and gathers those in view,
// before the scene's pass; then, the uploads sent (gpu_flush_uploads), the
// card chooses this frame's tufts (scatter_test_step, every step in order). stones: the scattered stones are there
// (scatter_stones.h): no tufts on them
void scatter_test_prepare(scatter_test_t *scatter, const camera_t *camera, const terrain_t *terrain, const render_settings_t *render,
	const scatter_world_t *world, bool stones);

void scatter_test_step(scatter_test_t *scatter, const scatter_world_t *world, scatter_step_t step);

// Draws them, in the scene's pass (its block pushed), scene_height pixels high
void scatter_test_draw(scatter_test_t *scatter, gpu_render_pass_t *pass, const camera_t *camera, uint32_t scene_height,
	const render_settings_t *render, const scatter_world_t *world);

#endif
