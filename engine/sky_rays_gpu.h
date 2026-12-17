// The sky's occlusion by rays on the GPU (sky_rays.comp): a scene (the
// models' trees, the objects, their grid, the sky's directions:
// sky_rays_pack.h) is put up, then points are asked, a list at a time, and
// worked out a few each frame so that the frames go on being drawn: what
// comes of each is what sky_occlusion_refresh.c's point_light gives (the
// light seen, the sum of the rays' facing, what is sent back). All of it
// between frames, from the thread that draws.

#ifndef SKY_RAYS_GPU_H
#define SKY_RAYS_GPU_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <SDL3/SDL.h>

#include "sky_rays_pack.h"
#include "gpu.h"

// The read only buffers, in the shader's order
enum
{
	SKY_RAYS_BUFFER_NODES,
	SKY_RAYS_BUFFER_TRIANGLES,
	SKY_RAYS_BUFFER_POSITIONS,
	SKY_RAYS_BUFFER_MODELS,
	SKY_RAYS_BUFFER_OBJECTS,
	SKY_RAYS_BUFFER_GRID,
	SKY_RAYS_BUFFER_QUERIES,
	SKY_RAYS_BUFFER_DIRECTIONS,
	SKY_RAYS_BUFFERS
};

typedef enum
{
	SKY_RAYS_GPU_WORKING,
	SKY_RAYS_GPU_DONE,
	SKY_RAYS_GPU_FAILED
} sky_rays_gpu_state_t;

typedef struct
{
	gpu_compute_pipeline_t *pipeline;
	bool failed;                       // the shader could not be loaded: not tried again
	gpu_buffer_t *buffers[SKY_RAYS_BUFFERS];
	gpu_buffer_t *results;
	gpu_readback_t *download;
	gpu_fence_t *fence;               // the list's last points are on their way back
	gpu_texture_t *height_texture;    // the terrain's (not its own)
	sky_rays_uniforms_t uniforms;
	int query_count;
	int next_query;
} sky_rays_gpu_t;

// A scene put up in the place of the one there was (the data is copied:
// free it at once). model_words: the models, then their ranges.
// directions: four floats each. uniforms: all but the points' (first_query,
// query_count). height_texture: the terrain's points' heights (R32F,
// meters), which must stay while the scene does. False if it cannot be
typedef struct
{
	const sky_rays_geometry_t *geometry;
	const uint32_t *model_words;
	size_t model_word_count;
	const float *object_words;
	size_t object_count;
	const uint32_t *grid_words;
	size_t grid_word_count;
	const float *directions;
	sky_rays_uniforms_t uniforms;
	gpu_texture_t *height_texture;
} sky_rays_scene_t;

bool sky_rays_gpu_scene(sky_rays_gpu_t *rays, const sky_rays_scene_t *scene);
// A list of points asked of the scene (SKY_RAYS_QUERY_FLOATS floats each,
// copied); the one before must be done. False if it cannot be
bool sky_rays_gpu_ask(sky_rays_gpu_t *rays, const float *queries, int count);
// Once a frame: at most most_points more of the list are worked out; once
// all are and have come back, they are put in results
// (SKY_RAYS_RESULT_FLOATS floats each) and it is done
sky_rays_gpu_state_t sky_rays_gpu_step(sky_rays_gpu_t *rays, int most_points, float *results);
// What is on its way is waited for and dropped, the scene freed (the
// pipeline stays)
void sky_rays_gpu_forget(sky_rays_gpu_t *rays);
void sky_rays_gpu_destroy(sky_rays_gpu_t *rays);

#endif
