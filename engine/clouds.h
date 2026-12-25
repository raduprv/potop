// Volumetric clouds, drawn over the finished scene when
// render.volumetric_clouds is on; otherwise the sky keeps its
// flat cloud sheet (cheap, for weak devices). Where they are: a field over
// a map of the sky, how much cloud and how high (cloud_weather.h); the same
// field casts their shadows on the land.
//
// The 3D noise the shape is made of is computed on the CPU the first time
// it is needed (about half a second, on all cores): a 128^3 texture of the
// broad billows (Perlin-Worley in red, Worley octaves in green, blue,
// alpha) and a 32^3 one of the detail that eats their edges.
//
// The clouds start well above the highest mountain (settings.h,
// CLOUD_MINIMUM_HEIGHT_METERS), so nothing on the map is ever inside them
// and they can be marched once for every direction around the eye, into a
// dome (clouds_dome.glsl), instead of once for every pixel:
//   dome       a sixteenth of its texels is marched again each frame and
//              blended with what they held: turning the camera costs
//              nothing, and the jittered marches average into smooth
//              clouds. While the eye moves enough for the clouds to shift,
//              all of it, coarsely (a march for 2x2 texels); after a jump,
//              all of it finely
//   composite  clouds_composite.frag looks each pixel's direction up in the
//              dome, unless the land is nearer than the clouds
// The layer is curved (CLOUD_PLANET_RADIUS, common.glsl), so the clouds
// reach down to the horizon and fade into its haze.
//
// Above it, the flocks: a thin layer of small white clouds (altocumulus,
// cirrocumulus) made of the shape noise's Worley cells alone, only where
// the sky is painted for them, marched into the same dome after the big
// clouds and seen through them.

#ifndef CLOUDS_H
#define CLOUDS_H

#include <stdbool.h>

#include "cloud_weather.h"
#include "gpu.h"
#include "scene_uniforms.h"
#include "settings.h"

typedef struct
{
	cloud_weather_t weather;             // where the clouds are and their shapes
	gpu_texture_t *shape_texture;
	gpu_texture_t *detail_texture;
	gpu_compute_pipeline_t *dome_pipeline;
	gpu_compute_pipeline_t *shadow_pipeline;
	gpu_texture_t *shadow_texture;      // the clouds' shadows on the land (see clouds_shadow_texture)
	uint64_t shadow_ticks;               // when it was last made (ns)
	bool shadow_ready;
	uint32_t shadows_made;               // how many times it was made whole, and read back (the console's cloud_shade)
	uint32_t shadows_read;
	int32_t field_debug;                 // the debug bits it was last drawn with (render.cloud_field_debug)
	uint32_t shadow_rows_made;           // of the shadow map being made in parts: its rows done (0: none under way)
	// The shadow map read back for the CPU (clouds_sun_through): sent for
	// when it is made, read a few frames on (the frame's own command buffer
	// gives no fence to wait by; it is long there by then)
	gpu_readback_t *shadow_download;
	float *shadow_read;                  // each texel: how much of the sun the clouds take away (as the texture's r)
	bool shadow_read_ready;
	bool shadow_download_pending;
	uint32_t shadow_download_frame;      // the frame it was sent for
	gpu_pipeline_t *composite_pipeline;
	gpu_texture_t *dome_texture;
	SDL_GPUTextureUsageFlags dome_usage;
	uint32_t dome_size;                  // texels a side
	bool dome_half;                      // it holds the upper half of the sky only (the eye is under the clouds)
	bool dome_blends;                    // the format can be read and written in one shader
	bool dome_valid;                     // every texel has been marched since the last forget
	float dome_eye[3];                   // the eye last frame
	bool failed;
	uint32_t frame;
	// The still dome's refresh, on the clock (not by frames: the same at
	// 30 and at 400 frames a second)
	uint64_t refresh_ticks;              // when the last frame was drawn (ns)
	float passes_due;                    // sixteenths of the dome owed by the clock
	bool whole_sixteenths;               // a pass a whole sixteenth of the dome, as it was (the console's cloud_pieces 16: to compare the two)
	uint32_t pass_count;                 // quarters of sixteenths marched so far (which band of the blocks, which texel of each next)
	// The dome's marches as work aside (the console's cloud_aside; gpu.h,
	// gpu_aside_begin): what a frame would march is sent to the card apart
	// from the frames (to its compute queue, where it has one), the marches
	// kept in a picture of the work's own (staged_texture: the dome's size;
	// a still pass's marches at their own texels, so a piece of work holds
	// as many passes as are owed, the coarse dome's at their cells); the
	// frame that finds it done puts them into the dome
	// (clouds_dome_apply.comp: the same passes, their texels read and
	// written, no march).
	// One piece of work at a time. The dome whole and fine, at first or
	// after a jump, is marched by the frame as ever, and what is under way
	// then is let go (job_discard)
	bool aside;
	gpu_compute_pipeline_t *aside_pipeline;
	gpu_compute_pipeline_t *apply_pipeline;
	gpu_texture_t *staged_texture;
	gpu_fence_t *job_fence;              // the work under way (NULL: none)
	bool job_discard;                    // ... is not to be put into the dome
	float job_dome[4];                   // the dome's and the refresh's numbers it was marched with
	float job_refresh[4];
	uint32_t job_first_pass;             // the still dome's passes it marched: the first's number and how many (0: the coarse dome)
	uint32_t job_passes;
	uint64_t job_ticks;                  // when it was sent (ns)
	uint32_t jobs_done;                  // since the console last asked: how many were put into the dome,
	uint32_t jobs_passes;                // how many of the still dome's passes (a 64th of it each) they marched, those sent,
	uint32_t jobs_coarse;                // how many of them were the coarse dome whole,
	uint32_t jobs_dropped;               // how many let go,
	uint32_t jobs_waited;                // how many waited for (the clouds' map or the flocks' about to change under them),
	double jobs_seconds;                 // the time from sent to found done, of those done, summed
	uint64_t jobs_since_ticks;           // when the console last asked
	// The flocks (settings.h, flock_*): where the sky window painted them,
	// as a texture over the cloud map, and how far they have grown or
	// dissolved (added to the Amount setting, on the sky's clock)
	gpu_texture_t *flock_texture;
	uint32_t flock_revision;             // the paint's revision in it
	bool flock_uploaded;
	bool flock_painted;                  // some of the map has them
	float flock_growth;
	float flock_amount_seen;             // the Amount the growth started from (a new one starts it over)
	float flock_clock;                   // the sky's clock last frame (seconds)
} clouds_t;

void clouds_destroy(clouds_t *clouds);

// Whether this frame is one for the clouds' work in the background (the
// dome's passes, the shadow map): every frame, as the clock says; or in
// turns with the shadow maps' (world_render.c), this one theirs or not
typedef enum
{
	CLOUDS_WORK_EVERY_FRAME,
	CLOUDS_WORK_THIS_TURN,
	CLOUDS_WORK_NOT_NOW,
} clouds_work_t;

// Draws the clouds over the scene's color target (outside any pass: opens
// and returns its own, which the caller ends). scene: the uniforms pushed
// for the scene in this command buffer. paint: the painted sky (may be NULL).
gpu_render_pass_t *clouds_draw(clouds_t *clouds, gpu_texture_t *color_texture, gpu_texture_t *depth_texture, uint32_t width,
	uint32_t height, const scene_uniforms_t *scene, const render_settings_t *settings,
	const cloud_paint_t *paint, clouds_work_t work);

// The dome is to be marched anew (the clouds were not drawn for a while)
void clouds_forget(clouds_t *clouds);

// The volumetric clouds' shadow map, for every shader that shades with the
// clouds (cloud_shade in clouds.glsl): over the cloud map, how much
// of the sun the clouds above each patch take away (r). Made by
// clouds_draw now and then (a frame old when the land reads it); NULL until
// it is there or with the volumetric clouds off: then the flat sheet's
// shadows stay (the shaders are told by scene.cloud_shadow_ready)
gpu_texture_t *clouds_shadow_texture(void);

// The shade as last read back, over the whole cloud map: its mean and its
// most (0..1; 0 if there is none yet): the console's cloud_shade
void clouds_shade_read(const clouds_t *clouds, float *mean_out, float *most_out);

// How much of the sun's light the clouds let through to a point of the land
// (0 none .. 1 all), as the shaders' cloud_light has it (the point traced
// towards the sun up to the clouds' base, the shadow map looked up there),
// from the shadow map as last read back (a moment old). cloud_parameters,
// cloud_motion: the scene's (terrain_renderer_cloud_uniforms). 1 while
// there is no map read, or the shaders do not shade by it
float clouds_sun_through(const clouds_t *clouds, const float cloud_parameters[4], const float cloud_motion[3], const float towards_sun[3],
	const float position[3]);

#endif
