// Terrain rendering.
//
// The mesh is one small static grid (TERRAIN_CHUNK_SIZE quads per side) that
// is drawn once per visible chunk with a different offset. Heights come from
// a float texture holding the whole map, read in the vertex shader, so the
// geometry never has to be rebuilt when the terrain changes: only the
// modified chunks of the texture are re-uploaded.
//
// Culling is a plain loop over chunks with a box-in-frustum test; visible
// chunks are drawn front to back so the depth test rejects hidden pixels
// early.
//
// Level of detail: the index buffer holds the grid at several steps (every
// vertex, every second, every fourth, ...). Each chunk picks a step from
// its distance to the camera, and vertices that the next coarser step drops
// slide smoothly onto the coarse surface as the distance grows
// ("geomorphing"), so levels change without popping and neighboring chunks
// of different levels meet without cracks.

#ifndef TERRAIN_RENDERER_H
#define TERRAIN_RENDERER_H

#include <stdbool.h>

#include "camera.h"
#include "gpu.h"
#include "hiz.h"
#include "materials.h"
#include "settings.h"
#include "shadow_map.h"
#include "soils.h"
#include "terrain.h"
#include "water.h"

// Widest reach of the material normal, in cells
#define TERRAIN_NORMAL_REACH_LIMIT 16

// Chunks prepared for upload at once
#define TERRAIN_UPLOAD_BATCH 32

// Steps 1, 2, 4, 8, 16, 32 cells between vertices
#define TERRAIN_LOD_LEVEL_COUNT 6

typedef enum
{
	TERRAIN_DEBUG_VIEW_NONE = 0,
	TERRAIN_DEBUG_VIEW_SOIL,
	TERRAIN_DEBUG_VIEW_MATERIALS,  // what the material map shows, flat colors
	TERRAIN_DEBUG_VIEW_COUNT
} terrain_debug_view_t;

typedef struct
{
	gpu_pipeline_t *pipeline;
	gpu_pipeline_t *wireframe_pipeline;
	// The same, the materials from the material map (terrain_map.frag)
	gpu_pipeline_t *map_pipeline;
	gpu_pipeline_t *map_wireframe_pipeline;
	gpu_buffer_t *vertex_buffer;  // the chunk grid: cell offsets (x, y), floats
	gpu_buffer_t *index_buffer;   // 16 bit, every level of detail one after the other
	int index_count;               // full detail grid, at the start of the buffer
	// A trial (the console's shading_rate): the levels of detail whose bit
	// is set are shaded in blocks of shading_block pixels a side
	// (gpu_pass_shading_rate), the others each pixel
	int shading_block;
	uint32_t shading_levels;
	int lod_index_offset[TERRAIN_LOD_LEVEL_COUNT]; // in indices
	int lod_index_count[TERRAIN_LOD_LEVEL_COUNT];

	gpu_texture_t *height_texture;  // R32F, meters
	// RGBA8, filtered: silt cover, ground wetness, bare bedrock (0..1 each)
	gpu_texture_t *surface_texture;
	// R8UI, one texel per water tile: terrain_tile_overlay_t, for the overlay
	gpu_texture_t *tile_texture;
	int tile_texture_size;
	uint8_t *tile_staging;
	int texture_map_size;          // size the textures were created for
	// RGBA8, filtered, one texel per soil_cells_per_texel cells: blurred
	// soil weights (sand, earth, clay, rock), so the shader needs a single
	// lookup instead of a few dozen for soft borders between soils
	gpu_texture_t *soil_weight_texture;
	int soil_cells_per_texel;
	uint16_t *soil_box_counts;     // per texel and soil: cells of that soil
	uint8_t *soil_weight_staging;
	float soil_blend_meters;       // from the settings, decides soil_cells_per_texel
	// RGBA8, filtered: per cell surface normal (x, z in rg) and the wider
	// "material" normal that decides grass, dirt and rock (x, z in ba).
	// Per pixel normals keep the lighting detail on far, coarse chunks.
	gpu_texture_t *normal_texture;
	// RGBA8, one texel per cell: the material map (material_map.h), read
	// exactly (its bytes are material ids)
	gpu_texture_t *material_texture;
	uint8_t *material_staging;     // one chunk's
	// The trial road's (road_test.h): where it runs, and the texture's
	// window: its corner x, z (m), its uv per meter, 1 if there is a road
	gpu_texture_t *road_texture;
	float road_window[4];
	// The trial scatter's look + 1 (scatter_test.h), set from outside before
	// drawing: its grass shown as earth with turf (0: as it is)
	int scatter_look;
	// What settles on it (ground_overlay.h: snow), set from outside
	// before drawing (NULL: nothing)
	gpu_texture_t *overlay_texture;
	gpu_texture_t *sky_occlusion_texture; // the sky's light on the ground: the sky it sees and its colour (sky_occlusion.h; NULL: none, set every frame)
	gpu_texture_t *sky_layers_texture;    // and in the air (its layers; NULL with it)
	float material_sun_azimuth_degrees; // the noon sun the bake goes by
	int material_normal_cells;     // reach of the material normal
	float material_normal_meters;  // from the settings

	material_set_t materials;

	// Chunks are prepared for upload in batches, in parallel, each in its
	// own slot; the uploads then go out one by one
	struct terrain_upload_slot_s *upload_slots;
	bool *chunk_needs_soil_blur;   // per chunk: its soil counts changed
	// Per chunk: changed but not uploaded yet (far away, see
	// far_terrain_upload_seconds), and when it last went up
	bool *chunk_pending_upload;
	// Per chunk, worked out every frame by terrain_renderer_upload: beyond
	// full detail or out of view, so its changes can wait (the water
	// renderer goes by it too; its tiles are the same squares)
	bool *chunk_far;
	bool *chunk_pending_shape;
	double *chunk_uploaded_seconds;
	bool any_chunk_pending;
	int64_t deferred_chunk_count;  // statistics: chunk uploads put off
	// Statistics since the last reset, for the F4 diagnostics
	double upload_milliseconds_sum;
	int64_t uploaded_chunk_count;
	int upload_frame_count;

	// Visible chunk list, rebuilt every frame
	struct visible_chunk_s
	{
		int chunk_x;
		int chunk_y;
		float distance_squared;
		int lod_level;
	} *visible_chunks;
	int visible_chunk_capacity;
	int visible_chunk_count;
	// The chunks' height ranges side by side (lowest, highest: two floats
	// a chunk), and those of blocks of chunks, copied from the terrain's
	// chunks when their serial moves: the culling reads these every
	// frame, not a line of memory per chunk out of the chunks themselves
	float *chunk_bounds;
	float *block_bounds;
	int bounds_chunks_per_side;        // the terrain they were copied for (0: none)
	uint32_t bounds_serial;
	const void *bounds_terrain;
	// The visible chunks' origins (cells, two int32 each), by level of
	// detail then near to far: the per instance vertex buffer (one draw per
	// level, instead of one per chunk), and where each level's run starts
	gpu_buffer_t *instance_buffer;
	int32_t *instance_staging;
	int instance_capacity;
	int level_first[TERRAIN_LOD_LEVEL_COUNT];
	int level_count[TERRAIN_LOD_LEVEL_COUNT];
	bool instances_ready;          // prepared this frame (terrain_renderer_prepare_draw)
	// The chunks with ground hidden under buildings (the material map's
	// MATERIAL_GROUND_HIDDEN, ground_footprints.h): at full detail each
	// drawn on its own with its quads but those left out (a quad whose four
	// cells are all hidden). Per chunk its indices (NULL: none hidden),
	// all of them one after the other in hole_index_buffer
	uint16_t **hole_indices;
	int *hole_index_counts;
	int *hole_index_offsets;
	int hole_chunk_slots;
	gpu_buffer_t *hole_index_buffer;
	bool holes_changed;
	int *holed_instances;          // this frame: the full detail chunks drawn with holes, their instances' places (after the rest)
	int *holed_chunks;             //   and which chunks
	int holed_count;
	int total_chunk_count;
	int chunks_per_lod_level[TERRAIN_LOD_LEVEL_COUNT]; // drawn last frame
	int triangles_drawn;           // last frame

	// 1x1 stand-ins while the overlays have nothing (the shader binds them anyway)
	gpu_texture_t *empty_integer_texture;

	bool wireframe;
	bool tile_overlay;             // tint the water tiles by state
	// The navigation overlay (F8): R8UI, one texel per navigation cell,
	// navigation_overlay_t (see navigation.h)
	bool navigation_overlay;
	gpu_texture_t *navigation_texture;
	int navigation_texture_size;
	float navigation_cell_meters;
	terrain_debug_view_t debug_view;
	// The bare bedrock and the silt as shown, per cell (two bytes, 0..255
	// each), and whether a chunk's
	// is there yet: it follows the ground a step at a time, so ground worn
	// down to the rock and covered again over and over (water running over
	// it) fades instead of flickering
	uint8_t *bare_shown;
	bool *chunk_bare_ready;
	// The wettest texel of each chunk's surface as it was last sent up (the
	// surface texture's green byte; 255: not known, taken for wet): whether
	// puddles may lie anywhere in sight (terrain_renderer_wet_seen)
	uint8_t *chunk_wetness_most;
	// Where each chunk's ground may hold a puddle of its own wetness, by
	// blocks of 8 cells a side (the bounds of those cells in each), and
	// whether that is known for the chunk as it is now (terrain_renderer.c's
	// find_puddle_blocks: found when asked for, a chunk a frame)
	uint8_t *chunk_puddle_blocks;
	// The water's mirror has no blades of grass in it: its ground, where
	// it is grass, in the blades' color (the world sets these before the
	// mirror's draw; terrain_body.glsl's mirror_grass, mirror_grass_dry)
	float mirror_grass[4];
	float mirror_grass_dry[4];
	bool plain_textures;       // set around a draw that needs no anisotropic filter (the water's mirror)
	uint8_t *chunk_puddle_state;
	// A baked map's whole terrain at once (a load): its normals made from
	// the heights on the GPU (terrain_normals.comp)
	gpu_compute_pipeline_t *normals_pipeline;
} terrain_renderer_t;

// Whether ground that may hold a puddle of its own wetness (not the
// rain's: that is everywhere) lies within reach_meters of the camera's eye
// and in its view. By the chunks first (one with a texel as wet as least, a
// byte as the surface texture has it, and in view), then by a chunk's
// blocks of 8 cells a side: the bounds of the cells that may hold one
// (wet, nearly flat, hollow or under a patch of the noise enough: as
// puddles.glsl tells, not generously: a few such cells at least, and a
// small puddle may go without its reflection), that ground itself against
// the view. Wet ground that can show no puddle, or lies behind the eye in a
// chunk reaching in front, does not count. A chunk's blocks are found when
// first asked for and again after its ground or wetness changed, a chunk a
// call; one not found yet is taken for wet
// seen_out: the block that told (the first found, not the nearest), for
// the debug lines: its cells' middle, how far across the ground from the
// eye (m), its chunk's wettest texel. Its place 0 when told by a chunk
// whose blocks are not found yet
typedef struct
{
	float x;
	float z;
	float distance;
	int wetness;
	float box[6];                      // the box that was in view: its least x, y, z, its most
} terrain_wet_seen_t;

bool terrain_renderer_wet_seen(terrain_renderer_t *renderer, const terrain_t *terrain, const water_t *water, const soil_settings_t *soil_settings,
	const camera_t *camera, float reach_meters, int least, const hiz_t *occlusion, terrain_wet_seen_t *seen_out);

// The material map's bases worked out where the terrain asks for it
// (material_map_update by the renderer's rules): before every upload, and
// before a map is saved
void terrain_renderer_bake_materials(const terrain_renderer_t *renderer, terrain_t *terrain, const render_settings_t *settings);

// What the surface texture shows of a cell (silt, the ground's wetness,
// the bare bedrock; 0..255 each), as of now: from the layers, or a baked
// map's baked_surface
void terrain_surface_bytes(const terrain_t *terrain, const water_t *water, const soil_settings_t *soil_settings, int32_t index,
	uint8_t bytes_out[TERRAIN_BAKED_SURFACE_BYTES]);

// Brush outline drawn on the terrain: everything within radius of the
// segment start-end (a circle when they are the same point, a capsule for
// line stamps); radius <= 0 hides it
typedef struct
{
	float start_x;
	float start_z;
	float end_x;
	float end_z;
	float radius;
} brush_outline_t;

bool terrain_renderer_create(terrain_renderer_t *renderer, const render_settings_t *settings);
void terrain_renderer_destroy(terrain_renderer_t *renderer);

// Uploads every chunk flagged as changed: heights, soil types and the
// surface state (silt, wetness, bare bedrock, which needs the water's
// moisture). Recreates the textures if the map size changed. Returns true
// if anything was uploaded.
// Sends changed chunks to the GPU. Chunks beyond full detail or out of
// view go at most every settings->far_terrain_upload_seconds (now_seconds
// is the game's clock); the terrain's change flags are cleared either way
// (the renderer remembers what it still owes).
bool terrain_renderer_upload(terrain_renderer_t *renderer, terrain_t *terrain, water_t *water, const soil_settings_t *soil_settings,
	const camera_t *camera, const render_settings_t *settings, double now_seconds);

// What the tile overlay shows for a tile (values of tile_texture)
typedef enum
{
	TERRAIN_TILE_OVERLAY_DRY = 0,
	TERRAIN_TILE_OVERLAY_SLEEPING,
	TERRAIN_TILE_OVERLAY_ACTIVE,
	TERRAIN_TILE_OVERLAY_ACTIVE_WITH_MUD,
	TERRAIN_TILE_OVERLAY_SLEEPING_WITH_MUD
} terrain_tile_overlay_t;

// Uploads the water tile states for the overlay (only while it is on).
void terrain_renderer_upload_tiles(terrain_renderer_t *renderer, const water_t *water);

// Uploads the navigation overlay: size * size values of navigation_overlay_t
void terrain_renderer_upload_navigation(terrain_renderer_t *renderer, int size, float cell_meters, const uint8_t *values);

// Direction towards the sun from the render settings.
vec3_t terrain_renderer_sun_direction(const render_settings_t *settings);


// Cloud shadow uniforms for the given time: parameters = coverage,
// softness, strength, 1 / tiling; motion = wind offset x, z, cloud height.
// The distance the terrain's first level of detail ends at (each next
// level twice as far; 0: none), and the eye's height over the ground the
// distances are measured with: the water takes its levels by them too
float terrain_renderer_lod_base(const terrain_t *terrain, const render_settings_t *settings);
float terrain_renderer_lod_eye_height(const terrain_t *terrain, const camera_t *camera);

void terrain_renderer_cloud_uniforms(const render_settings_t *settings, float time_seconds, float parameters_out[4], float motion_out[3]);

// Before the scene pass: the visible chunks found and their origins sent
// up (a pass cannot send anything)
void terrain_renderer_prepare_draw(terrain_renderer_t *renderer, const terrain_t *terrain, const camera_t *camera,
	const render_settings_t *settings);

// Draws the visible chunks into the scene pass (the scene's uniforms are
// already pushed): one instanced draw per level of detail
void terrain_renderer_draw(terrain_renderer_t *renderer, gpu_render_pass_t *pass, const terrain_t *terrain, const camera_t *camera,
	const render_settings_t *settings, const brush_outline_t *brush, const shadow_map_t *shadow, const shadow_map_t *near_shadow);

#endif
