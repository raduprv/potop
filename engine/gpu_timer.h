// GPU time of each part of the frame, by the card's own clock: two of the
// frame's timestamps round each (gpu.h). On the engine's own Vulkan
// backend (make GPU_BACKEND=vulkan); SDL_GPU has no timer queries, and
// there everything here quietly does nothing and reports zeros
// (available says which). A part's time is from the moment the card
// reaches its first command to the moment it has done its last, with
// whatever else the card was busy with then: parts drawn in one pass
// overlap a little at their edges, and their sum is near the frame's, not
// exactly it. The console's gpu_times tells them.

#ifndef GPU_TIMER_H
#define GPU_TIMER_H

#include <stdbool.h>
#include <stdint.h>
#include "gpu.h"


typedef enum
{
	GPU_PASS_SHADOW = 0,           // the far shadow map: drawn whole, or its part of the frame
	GPU_PASS_NEAR_SHADOW,          // the near shadow map's still layer: drawn whole, or its part of the frame
	GPU_PASS_TERRAIN,
	GPU_PASS_OBJECTS,
	GPU_PASS_SKY,
	GPU_PASS_WATER,
	GPU_PASS_UPSCALE,              // the post processing: exposure, bloom, tone, the picture drawn at the window's size (told as "post")
	// (from here on: told by the console's gpu_times, not in the editor's
	// status line, which has room for the ones above)
	GPU_PASS_CULL_TESTS,           // the camera's objects: cleared, each tested and counted (objects_cull.comp)
	GPU_PASS_CULL_ORDER,           // ...then put in their draws' order: the offsets, the scatter, the arguments' copy
	GPU_PASS_CULL_MIRROR,          // the water mirror's objects, all of the above
	GPU_PASS_HIZ,                  // the depth pyramid (inside the water's marks: its time is taken out of the water's)
	GPU_PASS_AMBIENT,              // the ambient occlusion found, at half size (it and the two below are inside the water's marks, water or none: taken out of the water's)
	GPU_PASS_AMBIENT_HISTORY,      // ...its averaging with the frames before (half size)
	GPU_PASS_AMBIENT_APPLY,        // ...and its laying over the scene (full size)
	GPU_PASS_NEAR_MOVING,          // the near shadow map's moving layer: its objects chosen, the still layer copied under them, they drawn
	GPU_PASS_TAA,                  // the temporal anti-aliasing (inside the post's marks: taken out of the post's)
	GPU_PASS_CLOUDS_DOME,          // the volumetric clouds: their dome's part of the frame made (compute)
	GPU_PASS_CLOUDS_SHADOW,        // ...their shadows' map's part (compute)
	GPU_PASS_CLOUDS_DRAW,          // ...and the dome laid over the scene
	GPU_PASS_RAYS_BUILD,           // the rays' structures made again (ray_scene.c; in the frames it is)
	GPU_PASS_GRASS_SCATTER,        // the grass's blades placed (grass_scatter.comp; before the scene, in no other part)
	GPU_PASS_GRASS_DRAW,           // the grass drawn (between the objects and the actors: its time is taken out of the objects' part)
	GPU_PASS_SCATTER_PLACE,        // the trial scatter's tufts chosen (scatter_test.comp; before the scene, in no other part)
	GPU_PASS_SCATTER_DRAW,         // ...and drawn (after the grass: taken out of the objects' part too)
	GPU_PASS_STONES_PLACE,         // the scattered stones chosen (scatter_stones.comp; before the scene, in no other part)
	GPU_PASS_STONES_DRAW,          // ...and drawn (after the tufts: taken out of the objects' part too)
	GPU_PASS_STONES_SHADE,         // ...and the shade under them, over the terrain (in no other part)
	GPU_PASS_SKY_FILL,             // the sky's light on the ground by rays, a frame's texels (sky_fill.h; a trial)
	GPU_PASS_MIRROR,               // the water's mirror: its objects and terrain drawn (before the scene)
	GPU_PASS_ACTORS,               // the actors drawn (inside the objects' marks: taken out of the objects')
	GPU_PASS_FOG,                  // the fog: its volume made and laid over the scene
	GPU_PASS_PARTICLES,            // the lights' cores, the particles (with their copy of the depth) and the rain
	GPU_PASS_IN_SCENE,             // what the game itself draws in the scene (the world's draw_in_scene)
	GPU_PASS_GROUND_WORK,          // before the scene: the ground's overlay, the ice, the waterfalls
	GPU_PASS_UPLOADS,              // before the scene: the terrain's and the water's of this frame sent up, with every upload waiting
	GPU_PASS_PLANT_BARK,           // the plants' opaque parts drawn: trunks, branches (inside the objects' marks: taken out of the objects')
	GPU_PASS_PLANT_LEAVES,         // ...their cut-out parts: the leaves' cards (the same)
	GPU_PASS_PLANT_LEAVES_DEPTH,   // ...the leaves' depth alone first, objects.leaves_prepass (the same)
	GPU_PASS_IMPOSTORS,            // the far objects' pictures drawn (the same)
	GPU_PASS_RESOLVE,              // the scene's pass ended before the water: with multisampling its samples resolved and the depth copied (inside the water's marks: taken out of the water's)
	GPU_PASS_PUDDLES,              // the scene copied for the reflections and the puddles drawn over it (the same)
	GPU_PASS_ROCKS,                // the props that are stone drawn, rock.frag (inside the objects' marks: taken out of the objects')
	GPU_PASS_BUILDINGS,            // the buildings drawn, building.frag (the same: what is left in the objects' is none of these)
	GPU_PASS_OTHERS,               // the objects that are neither plants, props nor buildings: their opaque parts (the same)
	GPU_PASS_OTHERS_CUT_OUT,       // ...their cut-out parts, two sided and one sided (the same)
	GPU_PASS_PROPS,                // the props that are not stone, prop.frag (the same)
	GPU_PASS_MOSS_SHELLS,          // the shells of the moss under water on the props (the same)
	GPU_PASS_WRECK,                // the breakable buildings' looks, wreck_looks.c (the same)
	GPU_PASS_HUD,                  // the interface drawn over the picture
	GPU_PASS_FRAME,                // the whole frame, from its first command of the world's picture to the last before it is shown (not a part: what the others are parts of)
	GPU_PASS_COUNT
} gpu_pass_t;

#define GPU_PASS_STATUS_COUNT GPU_PASS_CULL_TESTS

// Frames between issuing a query and reading it back
#define GPU_TIMER_LATENCY 4

typedef struct
{
	bool available;
	// Accumulated since the last reset
	double milliseconds_sum[GPU_PASS_COUNT];
	int frames_run[GPU_PASS_COUNT];    // the frames a part ran in at all (the parts that go now and then: what one going costs)
	int frame_count;
	// The same over the last moments only (the status line, cleared each
	// time it is shown): the long average above follows a change slowly
	double recent_milliseconds_sum[GPU_PASS_COUNT];
	int recent_frame_count;
	// What the card did in some of the parts, counted (gpu.h's
	// gpu_statistics_*): summed over the frames whose counts came back,
	// since the last reset
	bool statistics_available;
	uint64_t statistics_sum[GPU_STATISTICS_SLOTS][GPU_STATISTIC_COUNT];
	int statistics_frames[GPU_STATISTICS_SLOTS];
} gpu_timer_t;

void gpu_timer_create(gpu_timer_t *timer);
void gpu_timer_destroy(gpu_timer_t *timer);

// At the start of a frame: collects the results of the oldest frame.
void gpu_timer_begin_frame(gpu_timer_t *timer);

// Around one part, once a frame each (a second time in a frame is not
// taken). A part inside another is counted in both.
void gpu_timer_begin(gpu_timer_t *timer, gpu_pass_t pass);
void gpu_timer_end(gpu_timer_t *timer, gpu_pass_t pass);
// The same for who has no timer at hand (a renderer marking its own
// parts): nothing marked where there is no clock or no frame
void gpu_timer_mark_begin(gpu_pass_t pass);
void gpu_timer_mark_end(gpu_pass_t pass);

// Average milliseconds per frame of a pass since the last reset (a pass that
// runs only now and then, like the shadow map, is averaged over all frames).
double gpu_timer_average(const gpu_timer_t *timer, gpu_pass_t pass);
void gpu_timer_reset(gpu_timer_t *timer);

// Milliseconds per frame since gpu_timer_reset_recent, and that reset.
double gpu_timer_recent_average(const gpu_timer_t *timer, gpu_pass_t pass);
void gpu_timer_reset_recent(gpu_timer_t *timer);

const char *gpu_timer_pass_name(gpu_pass_t pass);

// The parts whose work is counted too, each its statistics slot (gpu.h):
// -1 for the others. gpu_timer_count_begin and gpu_timer_count_end round
// such a part (inside its render pass, one open at a time); a part's
// counts a frame, averaged over the frames counted (0: none yet)
int gpu_timer_statistics_slot(gpu_pass_t pass);
void gpu_timer_count_begin(gpu_pass_t pass);
void gpu_timer_count_end(gpu_pass_t pass);
double gpu_timer_count_average(const gpu_timer_t *timer, gpu_pass_t pass, gpu_statistic_t statistic);

#endif
