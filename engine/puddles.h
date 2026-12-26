#ifndef PUDDLES_H
#define PUDDLES_H

#include "camera.h"
#include "scene_uniforms.h"
#include "terrain_renderer.h"

#include <SDL3/SDL.h>
#include <stdbool.h>
#include "gpu.h"

// Puddles: after rain the ground holds water in its hollows (and the thin
// water the simulation leaves on it is one as it is). Where they are is
// worked out the same way in two places (puddles.glsl): the terrain's
// shader gives them their look (flat, darker, a mirror of the sky), and
// here, after the scene is drawn and copied for the water (water_renderer_
// capture), a pass over the screen gives them what they mirror: for each
// pixel on the ground (its depth's point at the ground's height) with a
// puddle, the water's screen space march (water_ssr.glsl) from the flat
// surface, blended over by Fresnel and how sure the march is.
// render.puddles: off, neither.

typedef struct
{
	gpu_pipeline_t *pipeline;
} puddles_t;

// Its pipeline: at the start (made with the first puddle seen, the driver's
// compiler held up that frame). Without it they mirror the sky alone
void puddles_create(puddles_t *puddles);
void puddles_destroy(puddles_t *puddles);

// Over color_texture (the scene's, width x height), from the copy of it
// and its depth (water_renderer_capture's); the ground's textures the
// terrain renderer's, the water's depth (NULL: none). The big water's
// mirror, if drawn this frame (NULL: not), and its plane's height: the thin
// water at that height, the lake's edge, mirrors by it and not by the march
void puddles_draw(puddles_t *puddles, gpu_texture_t *color_texture, int width, int height, gpu_texture_t *scene_color,
	gpu_texture_t *scene_depth, const scene_uniforms_t *scene, const camera_t *camera, const terrain_renderer_t *terrain_renderer,
	gpu_texture_t *water_depth_texture, gpu_texture_t *mirror_texture, float mirror_level);

#endif
