// Impostors: an object far away drawn as a picture of itself. A model worth
// one (enough triangles, big enough) gets an atlas of pictures of it taken
// from all round and from above (a hemisphere, unfolded on a square grid,
// see data/shaders/impostor.glsl): its colors, and its normals with their
// depth. Drawn, a square faces the eye and shows the three pictures taken
// from nearest where the eye is, blended, lit like the object would be
// (impostor.frag).
//
// The objects' culling picks, for each object, the model or its impostor:
// the impostor once the object is smaller on screen than a picture of the
// atlas (IMPOSTOR_CELL_PIXELS across), so that it never shows less detail
// than the model would there. The shadow maps keep drawing the models.
//
// The atlases are baked on the GPU when a model is loaded, and kept in
// data/cache/impostors/ (compressed), under a key made of the model's and
// its textures' files and when they were written, and of how the pictures
// are made: a model or texture changed on disk is baked again, the rest
// loads from the cache.

#ifndef IMPOSTORS_H
#define IMPOSTORS_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "object_model.h"

#define IMPOSTOR_GRID 8                // pictures across the grid (impostor.glsl)
#define IMPOSTOR_CELL_PIXELS 64        // each picture's size
#define IMPOSTOR_ATLAS_PIXELS (IMPOSTOR_GRID * IMPOSTOR_CELL_PIXELS)
// A plant's (a model with a plant buffer): pictures larger, from round it
// at a few heights only (impostor.glsl): a row a height, a column a side
#define IMPOSTOR_PLANT_AZIMUTHS 8      // impostor.glsl's
#define IMPOSTOR_PLANT_ELEVATIONS 3
#define IMPOSTOR_PLANT_CELL_PIXELS 128
// The editor's pictures of the models (impostor_make_thumbnail)
#define IMPOSTOR_THUMBNAIL_PIXELS 128
// The baker's targets: the largest atlas of either
#define IMPOSTOR_BAKE_WIDTH (IMPOSTOR_PLANT_AZIMUTHS * IMPOSTOR_PLANT_CELL_PIXELS)
#define IMPOSTOR_BAKE_HEIGHT IMPOSTOR_ATLAS_PIXELS
// Models with fewer triangles than this, or smaller (bounding sphere
// radius), are cheaper drawn as they are
#define IMPOSTOR_MINIMUM_TRIANGLES 150
#define IMPOSTOR_MINIMUM_RADIUS_METERS 1.0f
// Raise when the pictures are made differently: every cached atlas is
// baked again
#define IMPOSTOR_VERSION 2
// impostor.frag's samplers: the shadow maps (0, 1), the variation (2), the
// color atlases (3, the plants' 6), the clouds' shadows (4), the normal
// atlases (5, the plants' 7): arrays, a layer a model
#define IMPOSTOR_FRAGMENT_SAMPLERS 8
// The atlases' levels: all impostor.frag reads (its IMPOSTOR_MAXIMUM_LOD
// 3; further down the pictures' cells run together)
#define IMPOSTOR_ATLAS_LEVELS 4

typedef struct
{
	// Its atlases as made (until moved into the arrays: in_array), both
	// compressed (texture_cache.h: BC7 blocks, IMPOSTOR_ATLAS_LEVELS
	// levels; SDL_free them)
	uint8_t *albedo_blocks;        // sRGB color, alpha covered
	uint8_t *normal_blocks;        // normal in the model's axes * 0.5 + 0.5 (a plant's leaves a quarter as long), alpha depth
	float sphere[4];               // the model's bounding sphere: center, radius (model axes, meters at size 1)
	float look[4];                 // x: how leafy, 0..1 (its triangles' share in cut out materials): lit like leaves; y: a plant's (1); z, w: pictures across, down its atlas
	// How far its pictures are covered to the sides of their middle, of
	// the sphere's radius (0..1; the widest of them all): the square it is
	// drawn on is that wide, not the sphere's whole width (a tall tree
	// fills a third of that; impostor.vert). 0: not known
	float across;
	int atlas_width;               // its atlases' size
	int atlas_height;
	int month_index;               // a plant's: the month its foliage's pictures are of (0 January; -1 not a plant)
	// Moved into the objects' arrays (objects_t.impostor_arrays: albedo and
	// normal then let go): which layer of its kind's
	bool in_array;
	int layer;
} impostor_t;

// Where a model's geometry is on the card when not in its own buffers (the
// objects' shared ones): each buffer and the byte its part starts at
// there; its indices 32 bit, counted from its own first vertex
typedef struct
{
	gpu_buffer_t *vertex_buffer;
	uint32_t vertex_offset;
	gpu_buffer_t *tangent_buffer;
	uint32_t tangent_offset;
	gpu_buffer_t *plant_buffer;    // a plant's
	uint32_t plant_offset;
	gpu_buffer_t *index_buffer;
	uint32_t index_offset;
} impostor_geometry_t;

typedef struct
{
	// The model's geometry for the next picture made (impostor_make,
	// impostor_make_thumbnail), set by the caller; NULL: its own buffers
	const impostor_geometry_t *geometry;
	gpu_pipeline_t *bake_pipeline;
	gpu_pipeline_t *plant_bake_pipeline; // a plant's: its plant data too (impostor_bake_plant.vert)
	gpu_texture_t *color_target;  // a whole atlas, baked into
	gpu_texture_t *depth_target;
	gpu_readback_t *download;
	// Statistics, since created
	int baked;
	int loaded;                    // from the cache
	int held_back;                 // not baked: their textures were not whole (impostor_make)
	double seconds;
} impostor_baker_t;

bool impostor_baker_create(impostor_baker_t *baker);
void impostor_baker_destroy(impostor_baker_t *baker);

// Whether a model is worth an impostor
bool impostor_worth_one(const object_model_t *model);

// A picture of the model for the editor's object browser: one, from a three
// quarter view, lit (sRGB RGBA, IMPOSTOR_THUMBNAIL_PIXELS square, alpha 0 or
// 255; a plant's foliage as in month). Outside a frame (it waits for the
// GPU). False if it could not be baked
bool impostor_make_thumbnail(impostor_baker_t *baker, const object_model_t *model, float month, uint8_t *rgba_out);

// The model's impostor, from the cache or baked (which waits for the GPU).
// Outside a frame (between gpu_end_frame and gpu_begin_frame). A plant's
// foliage as it is in month (season.h: its autumn, its pictures). False if it could not be
// made (logged)
// may_bake false (the model's textures are not all there whole: streamed):
// from the cache only; not there, false and baker->held_back counts one
// (asked again when they are)
bool impostor_make(impostor_baker_t *baker, impostor_t *impostor, const object_model_t *model, const object_texture_cache_t *textures,
	float month, bool may_bake);
void impostor_release(impostor_t *impostor);

#endif
