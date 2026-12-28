// The plant editor's view of the plant (tools/plant_editor.c): the plant
// drawn with the game's own object shaders (object.vert, object.frag), so
// it looks as it will in the game (its atlas from memory, its bark from
// its files), standing on a patch of ground marked in meters, in the sun
// and the wind. No shadows yet.

#ifndef PLANT_PREVIEW_H
#define PLANT_PREVIEW_H

#include <stdbool.h>

#include "gpu.h"
#include "plant_grow.h"

typedef struct
{
	gpu_pipeline_t *pipeline;        // solid: the trunk, the bark, the ground
	gpu_pipeline_t *alpha_pipeline;  // cut out (the ground has none: unused)
	// The plant: the game's plants' shaders (plant.vert, plant.frag)
	gpu_pipeline_t *plant_pipeline;
	gpu_pipeline_t *plant_alpha_pipeline;
	gpu_buffer_t *plant_buffer;              // what each vertex is on the plant
	object_file_plant_material_t plant_materials[PLANT_MATERIAL_COUNT];
	gpu_buffer_t *vertex_buffer;             // position, normal, uv
	gpu_buffer_t *tangent_buffer;
	gpu_buffer_t *index_buffer;              // 32 bit, the materials one after the other
	uint32_t first_index[PLANT_MATERIAL_COUNT];
	uint32_t index_count[PLANT_MATERIAL_COUNT];
	bool lods[PLANT_MATERIAL_COUNT];
	uint32_t lod_index_count[PLANT_MATERIAL_COUNT][3];
	uint32_t wood_first_index[PLANT_MATERIAL_COUNT][3];         // its wood's own at each level of detail (plant_mesh_t's wood_levels)...
	uint32_t wood_index_count[PLANT_MATERIAL_COUNT][3];
	bool wood_levels[PLANT_MATERIAL_COUNT];  // ...where it has them
	float minimum[3];
	float maximum[3];
	gpu_buffer_t *instance_buffer;           // the one plant (and the ground), where it stands
	gpu_buffer_t *light_buffers[2];          // the local lights: none
	gpu_buffer_t *ground_vertex_buffer;
	gpu_buffer_t *ground_tangent_buffer;
	gpu_buffer_t *ground_index_buffer;
	gpu_texture_t *ground_texture;
	gpu_texture_t *atlas_texture;            // the atlas
	gpu_texture_t *palette_texture;          // the plant in view a far level's (plant_far_level): its colours, for its leaves and wood (NULL: not one)
	gpu_texture_t *bark_textures[3];         // NULL: plain (bark_plain), the neutral maps
	gpu_texture_t *bark_plain;
	gpu_texture_t *wood_textures[3];         // a stump's wood inside (the branches' material): NULL: the bark's
	gpu_texture_t *shadow_dummy;             // the shadow maps' places (no shadows)
	gpu_texture_t *neutral;                  // gray: the variation, the clouds' shadows
	bool has_plant;
} plant_preview_t;

// How it is seen
typedef struct
{
	float eye[3];
	float target[3];
	float vertical_fov_degrees;
	float aspect;
	float sun_azimuth_degrees;
	float sun_elevation_degrees;
	float wind;                               // 0: still .. 1: a gale
	float sway;                               // the plant's own (its recipe's: plant_recipe_wind)
	float flutter;
	float stiffness;                          // how hard it must blow before it bends (0..1)
	float ambient;                            // the sky's light (the game's render.ambient_intensity)
	float time_seconds;
	int detail;                               // the level of detail (0: all; 1..3: fewer branches, see object_format.h)
	float new_growth;                         // how much of its lighter tips shows (0..1)
	float foliage_kept;                       // of the foliage's cards, the first this many (0..1; shuffled, so evenly thinned)
} plant_view_t;

bool plant_preview_create(plant_preview_t *preview);
void plant_preview_destroy(plant_preview_t *preview);

void plant_preview_set_mesh(plant_preview_t *preview, const plant_mesh_t *mesh);
// The colours of a far level's triangles (plant_far_level; the mesh set is
// that one); NULL: the plant as it is, its atlas and bark
void plant_preview_set_palette(plant_preview_t *preview, const uint8_t *palette);
void plant_preview_set_atlas(plant_preview_t *preview, const plant_atlas_t *atlas);
// The bark from its files (three: color, normal, arm; empty: none, a plain
// color: plain_color, sRGB), as seen from here or under the data directory
// A stump's wood inside from its files (three: color, normal, arm; empty:
// none, the branches' material then the bark's)
void plant_preview_set_wood(plant_preview_t *preview, const char (*wood)[PLANT_PATH_LENGTH], const char *data_directory);
void plant_preview_set_bark(plant_preview_t *preview, const char (*bark)[PLANT_PATH_LENGTH], const float plain_color[3],
	const char *data_directory);

// Draws the ground and the plant into the scene's pass (a render target of
// the scene's format and depth); the scene's block is pushed here
void plant_preview_draw(plant_preview_t *preview, gpu_render_pass_t *pass, const plant_view_t *view);

// The light the scene is cleared to (linear): the sky
void plant_preview_sky(float color_out[4]);

#endif
