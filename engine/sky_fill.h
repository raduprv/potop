// The sky's light on the ground by the card's own rays (a trial of what
// is to fill the fine window round the eye, and the whole map's coarse
// one: docs/claude/05_vulkan_plan.md, stage 4): a square of the ground's
// texels round a place, each worked out by data/shaders/sky_fill.comp (a
// ray to each of the sky's directions, what it meets first and no more),
// a few a frame, then put in the place of what the sky's occlusion had
// there (sky_occlusion_patch: the ground's texture; the layers in the air
// stay as they were).
//
// Wants the rays' scene made (ray_scene.h: the console's rays on) round
// the eye: the objects a ray can meet are that scene's.

#ifndef SKY_FILL_H
#define SKY_FILL_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "ray_scene.h"
#include "settings.h"
#include "sky_occlusion.h"
#include "terrain.h"

// sky_fill_body.glsl's fill_block (sky_fill.comp's and sky_window.comp's)
typedef struct
{
	int32_t first_point;
	int32_t point_count;
	int32_t direction_count;
	int32_t map_size;
	int32_t rect_x;
	int32_t rect_y;
	int32_t rect_width;
	int32_t ground_size;
	float cell_size;
	float highest;
	float terrain_step_cells;
	float terrain_step_growth;
	float ray_meters;
	float leaf_light;
	float reflected;
	float least_light;
	float plain_colour[4];
	float window[4];
} sky_fill_uniforms_t;

// What every use of those rays has the same: how long a ray is and the
// least light where none is told, the land's march (as the sky's
// occlusion's own rays: sky_occlusion_refresh.c), and the land's colour
#define SKY_FILL_RAY_METERS 500.0f
#define SKY_FILL_LEAST_LIGHT 0.08f
#define SKY_FILL_TERRAIN_STEP_CELLS 0.5f
#define SKY_FILL_TERRAIN_STEP_GROWTH 0.04f
extern const float SKY_FILL_PLAIN_COLOUR[3];

typedef struct
{
	gpu_compute_pipeline_t *pipeline;
	bool failed;                       // the shader could not be loaded: not tried again
	gpu_buffer_t *directions;
	gpu_buffer_t *results;
	gpu_readback_t *download;
	gpu_fence_t *fence;                // the results are on their way back
	bool working;
	// The ground's texels worked out (whole blocks of four), and how far
	// it has got
	int rect_x;
	int rect_y;
	int rect_width;
	int rect_height;
	int point_count;
	int next_point;
	int points_a_frame;
	int direction_count;
	float highest;                     // the terrain's highest point (m)
	float ray_meters;                  // how far a ray goes through the objects
	float least_light;                 // the least a texel is let have (the console's sky_fill least)
	int frames;                        // frames it took part in
	uint64_t start_counter;
	// What the card's clock said of it (gpu_timer.h's sky: fill, which
	// comes some frames late): the sum as last seen, what was added
	// since it started, and for how many frames after the end it is
	// still listened for before the cost is told (0: not waiting)
	double timer_seen;
	double card_milliseconds;
	int told_in_frames;
	int told_texels;
	int told_frames;
	float told_texel_meters;
	// The whole map, a square after the other (sky_fill_map_start): which
	// square of how many a side, and where it is with it (0: the rays'
	// scene asked for round the square; 1: its points being asked; 2:
	// what came of them on its way back). The square's points on the
	// ground (the map's own points) and its texels of the layers in the
	// air; all the map's points asked so far, when it began
	gpu_compute_pipeline_t *map_pipeline;
	bool map_working;
	bool map_finished;                 // just done: who draws lets the fine window start over (and clears this)
	bool map_let_go;                   // the rays' scene to be given back to the eye
	int map_square;
	int map_side;
	int map_phase;
	int map_waited;                    // frames the rays' scene has been waited for round this square
	int map_ground[4];                 // x, z, across, down
	int map_layers[4];
	double map_points;
	uint64_t map_start;
} sky_fill_t;

// The square of half_side_meters round (x, z) asked for: points_a_frame
// texels each frame (0: 4096), rays of ray_meters through the objects (0:
// 500). False if it cannot start: no rays on this card, no sky occlusion
// worked out yet, one being worked out, no memory
bool sky_fill_start(sky_fill_t *fill, const sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings, float x, float z,
	float half_side_meters, int points_a_frame, float ray_meters);
// Inside a frame, after the rays' scene was seen to (and only while it is
// made: parts, the objects' parts' records, NULL: none yet): some more of
// the texels (gpu_times' sky: fill)
void sky_fill_step(sky_fill_t *fill, const sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings,
	gpu_texture_t *height_texture, gpu_buffer_t *parts, ray_scene_t *scene);
// The whole map's sky's light made this way, in the place of what the
// sky's occlusion had: its ground (a point at each of the map's points, a
// meter apart, each kept in the texels round it) and its layers in the
// air, a square of 256 m after the other, the rays' scene made round each
// in its turn (the eye's again at the end), points_a_frame points a frame
// (0: 16384). Told in the log as it goes. False if it cannot start
bool sky_fill_map_start(sky_fill_t *fill, sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings,
	int points_a_frame);
// Between frames: once every texel was asked, what came of them fetched
// and put into the sky's occlusion; and, a few frames later, what it cost
// the card told in the log (card_sum: the card's clock's sum for sky: fill
// as it stands, gpu_timer_t's milliseconds_sum)
void sky_fill_between_frames(sky_fill_t *fill, sky_occlusion_t *occlusion, double card_sum);
// Given up (a new map), and the last of it freed
void sky_fill_stop(sky_fill_t *fill);
void sky_fill_destroy(sky_fill_t *fill);

#endif
