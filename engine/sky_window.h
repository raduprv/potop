// The fine window of the sky's light round the eye (Radu's hybrid; the
// plan, docs/claude/05_vulkan_plan.md, stage 4, 3b): where the sky's
// occlusion's own map has a texel every half meter or meter over the
// whole land, worked out once, this has one every quarter of a meter over
// the square the eye stands in, worked out by the card's rays as the game
// runs (sky_window.comp, sky_fill_body.glsl: a ray to each of the sky's
// directions, what it meets first and no more). A texel keeps the light
// on the ground and, beside it, how much comes a little over the ground
// (SKY_WINDOW_OVER_METERS: the top of the small things, a terrace's floor).
//
// It lies on the map by its texels' own numbers, wrapped round its size:
// as the eye goes, what comes in on one side takes the place of what left
// on the other. A tile (eight texels a side) that comes in is first laid
// down from the coarse map (what reads the window sees what it would have
// seen without it), then worked out by rays when its turn comes, the
// nearest to the middle first, so many texels a frame. Kept in the card's
// memory alone.
//
// What draws reads it out of the texture table (sky_occlusion.glsl's
// sky_window_at, the shaders compiled with SKY_WINDOW: the terrain's
// second ones and the objects' table ones), melting into the coarse map
// towards its edge. Only where the card has rays and the engine's own
// backend draws; off until the console's sky_window on (a trial).

#ifndef SKY_WINDOW_H
#define SKY_WINDOW_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "math3d.h"
#include "scene_uniforms.h"
#include "settings.h"
#include "sky_occlusion.h"
#include "terrain.h"

// Its texels a side (a power of two) and a texel's side: 256 m across
#define SKY_WINDOW_SIZE 1024
#define SKY_WINDOW_TEXEL_METERS 0.25f
// A tile: so many texels a side (sky_window.comp's TILE; one work group)
#define SKY_WINDOW_TILE 8
#define SKY_WINDOW_TILES (SKY_WINDOW_SIZE / SKY_WINDOW_TILE)
// How high over the ground a texel's other value is
#define SKY_WINDOW_OVER_METERS 0.35f

typedef struct
{
	bool on;                           // asked for (the console's sky_window)
	bool failed;                       // its shader or its texture could not be had: not tried again
	gpu_compute_pipeline_t *pipeline;
	gpu_texture_t *texture;            // RGBA8, SKY_WINDOW_SIZE a side: the light on the ground, how much a little over it (square roots)
	uint32_t slot;                     // its place in the texture table
	bool slot_taken;
	gpu_buffer_t *directions;
	int direction_count;
	int directions_asked;              // the settings' count and lowest they were made for
	float directions_lowest;
	gpu_buffer_t *laid_tiles;          // the frame's tiles to lay down from the coarse map (two ints each)
	gpu_buffer_t *worked_tiles;        // and those to work out by rays
	int32_t *tile_list;                // room for either list
	// Each tile's state, by its number on the map wrapped round the
	// window's tiles: 0 holds another place's (or nothing), 1 laid down
	// from the coarse map, 2 worked out by rays
	uint8_t *tile_states;
	// The window's tiles' places from its middle, the nearest first
	int16_t *tile_order;
	bool placed;
	int first_tile[2];                 // the window's first tile on the map (x, z)
	int cursor;                        // in tile_order: every tile before it is worked out
	int worked_count;                  // tiles worked out, of those in the window
	int texels_a_frame;                // by rays (the console's)
	float ray_meters;
	float least_light;
	float highest;                     // the terrain's highest point (m)
	bool highest_known;
	const void *occlusion_texture;     // the coarse map's texture the tiles were laid down from (another: all again)
} sky_window_t;

// Each frame, before the scene's uniforms are told: where the window lies
// (round the eye, moved when the eye has gone some way from its middle),
// and what of it now holds another place's. False: there is none now
bool sky_window_place(sky_window_t *window, const sky_occlusion_t *occlusion, const terrain_t *terrain, vec3_t eye);
// The scene's words of it (none: all zero)
void sky_window_scene(const sky_window_t *window, scene_uniforms_t *scene);
// Inside the frame, after the rays' scene was seen to: the tiles come in
// laid down from the coarse map and, where that scene is made (parts: the
// objects' parts' records, NULL: none), some more worked out by rays
// (gpu_times' sky: fill)
void sky_window_step(sky_window_t *window, const sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings,
	gpu_texture_t *height_texture, gpu_buffer_t *parts);
// Everything to be worked out again (the console's; something changed)
void sky_window_again(sky_window_t *window);
// A new map: nothing of it holds
void sky_window_forget(sky_window_t *window);
void sky_window_destroy(sky_window_t *window);

#endif
