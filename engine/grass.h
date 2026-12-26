// Grass: blades, made on the GPU every frame around the eye (no objects,
// nothing kept), on the ground the terrain shows as grass.
//
// grass.comp scatters them: a grid fixed to the world, so the blades stay
// put as the eye moves, fine near the eye and coarser ring after ring
// farther out, the blades thinning with the square of the distance (and
// growing wider), out to objects.grass_distance where they sink into the
// ground. It keeps those in view, on grass (as terrain.frag decides grass:
// soil, slope, sun, silt, bare rock, cliffs, snow), not drowned, and writes
// them with the indirect draw's arguments. grass.vert makes each one, a
// strip of seven vertices bowed the way it leans: a little its own way,
// with the wind (the gusts that roll through the trees) and laid down the
// way the water flows over it, or flat in the silt it left; colored as the
// ground's grass under it. grass.frag lights it as the terrain is lit, the
// sun shining through it from behind.
//
// The blades receive the shadows but cast none (a blade's shadow is lost in
// the grass's own shade, which grass.frag darkens low down).

#ifndef GRASS_H
#define GRASS_H

#include <stdbool.h>

#include "camera.h"
#include "gpu.h"
#include "hiz.h"
#include "materials.h"
#include "settings.h"
#include "scene_uniforms.h"
#include "shadow_map.h"

typedef struct
{
	gpu_compute_pipeline_t *scatter_pipeline;
	gpu_compute_pipeline_t *map_scatter_pipeline; // the same from the material map (grass_map.comp)
	// Their subgroup variants (gpu.vulkan_11; NULL: none)
	gpu_compute_pipeline_t *scatter_subgroups_pipeline;
	gpu_compute_pipeline_t *map_scatter_subgroups_pipeline;
	bool use_subgroups;            // this frame's say (render.gpu_subgroups)
	gpu_pipeline_t *pipeline;
	gpu_buffer_t *blade_buffer;           // grass.vert's instances: 8 floats a blade
	uint32_t blade_capacity;               // blades it holds
	gpu_buffer_t *count_buffer;           // the count, then the draw's arguments
	gpu_buffer_t *argument_buffer;        // a copy of those, for the indirect draw
	gpu_buffer_t *no_occlusion_buffer;    // bound in the pyramid's place where there is none (a float)
	bool prepared;                         // grass_prepare filled them for this frame
	bool scattered;                        // ...and its two later steps are still to come
	bool counts_cleared;                   // the count buffer's counts were set to zero once (the shader does it after each frame's arguments)
	bool failed;                           // the shaders did not load: no grass
	uint32_t candidate_count;              // statistics: grid spots looked at, last frame
	uint32_t blade_estimate;               // blades expected at most, last frame
} grass_t;

// What the grass needs of the world, as the renderers have it
typedef struct
{
	gpu_texture_t *height_texture;        // R32F, meters
	gpu_texture_t *water_texture;         // RG32F (water_gpu_depth_texture)
	gpu_texture_t *flow_texture;          // RGBA16F (water_gpu_flow_texture)
	gpu_texture_t *soil_weight_texture;   // the terrain renderer's
	gpu_texture_t *normal_texture;
	gpu_texture_t *surface_texture;
	gpu_texture_t *material_texture;      // RGBA8: the material map (material_map.h)
	bool material_map;                     // read it (render.material_map)
	gpu_texture_t *road_texture;          // where the trial road runs (road_test.h; NULL: none), its window
	float road_window[4];
	gpu_texture_t *overlay_texture;       // R16F: snow (ground_overlay.h; NULL: none)
	gpu_texture_t *variation_texture;
	gpu_texture_t *material_color_array;
	gpu_texture_t *cloud_shadow_texture;  // NULL: the variation texture stands in
	gpu_texture_t *sky_occlusion_texture; // the sky's light on the ground (sky_occlusion.h; NULL: none)
	gpu_texture_t *sky_layers_texture;    // its layers, the light the land round sends back (NULL with it)
	int grass_layer;                       // the grass material's first layer in the arrays
	float grass_macro_repeats_per_meter;
	float soil_blend_cells;
	int map_size;                          // cells per side
	float cell_size_meters;
	float max_height_meters;
	float sun_direction[3];                // towards the sun
	float material_patches[MATERIAL_COUNT][4]; // terrain.frag's (repeats per meter, strength, edge meters, -)
	const float *wind_uniform;             // objects_t.wind_uniform (8 floats: the plants' wind)
	// Where the blades thin away round what stands (grass_mask.h): its
	// buffer, its window (grass_mask_window; side 0: none, the material
	// map's no grass bit instead)
	gpu_buffer_t *mask_buffer;
	float mask_window[4];
	// The depth pyramid of the frame before (hiz.h; NULL: none): a blade
	// behind what was drawn then (a house, a hill) is left out
	const hiz_t *occlusion;
	// What the scatter works out once a blade (its color, the sky's light,
	// the sun the shadow maps and the clouds leave it) wants the scene's
	// block and the two shadow maps (the near one: the far one, unused)
	const scene_uniforms_t *scene;
	gpu_texture_t *far_shadow_texture;
	gpu_texture_t *near_shadow_texture;
	// (the stutters' hunt: the blades of the last frame kept, the scatter not run)
	bool scatter_frozen;
} grass_world_t;

bool grass_create(grass_t *grass);
void grass_destroy(grass_t *grass);

// Scatters the blades in view, before the scene's pass begins; then counts
// them, then hands the counts to the draw. Each step waits for the one
// before it; beside: the card runs it beside the step of the objects'
// culling just before it (objects_prepare), which has waited for all else
void grass_prepare(grass_t *grass, const camera_t *camera, const render_settings_t *render, const objects_settings_t *settings,
	const grass_world_t *world, bool beside);
void grass_prepare_counts(grass_t *grass, const grass_world_t *world, bool beside);
void grass_prepare_finish(grass_t *grass, bool beside);

// Draws them, in the scene's pass (its block pushed)
void grass_draw(grass_t *grass, gpu_render_pass_t *pass, const render_settings_t *render, const objects_settings_t *settings,
	const grass_world_t *world);

#endif
