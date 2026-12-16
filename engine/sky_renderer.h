// The sky: one triangle over the whole screen at the far plane, colored per
// pixel by the direction it looks (sky.vert, sky.frag, sky.glsl).

#ifndef SKY_RENDERER_H
#define SKY_RENDERER_H

#include <stdbool.h>

#include "camera.h"
#include "gpu.h"
#include "settings.h"
#include "terrain.h"

typedef struct
{
	gpu_pipeline_t *pipeline;          // the triangle comes from the vertex index, no buffers
	gpu_texture_t *moon_texture;       // the moon's map: color, height (sky.frag)
	// What sky.frag reads beside the scene: the flat clouds' field, the
	// volumetric clouds' dome, the moon's map. The first two are borrowed
	// (sky_renderer_draw is handed them): kept here to tell when one became
	// another, and the group told then
	gpu_group_t *group;
	gpu_texture_t *variation_texture;
	gpu_texture_t *dome_texture;
} sky_renderer_t;

bool sky_renderer_create(sky_renderer_t *renderer);
void sky_renderer_destroy(sky_renderer_t *renderer);

// Into the scene pass, after everything solid (the scene's uniforms are
// pushed already: the sky reads the camera, sun and clouds from them)
// dome_texture: the volumetric clouds' dome (they hide the stars; NULL:
// none, as the scene's fog_parameters.w says)
void sky_renderer_draw(sky_renderer_t *renderer, gpu_render_pass_t *pass, gpu_texture_t *variation_texture, gpu_texture_t *dome_texture);

// Seen from high up the land ends below eye level: the sine of the angle
// down to where the haze swallows it (for the scene's uniforms)
float sky_horizon_drop(const camera_t *camera, const terrain_t *terrain, const render_settings_t *settings);

#endif
