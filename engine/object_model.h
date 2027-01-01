// 3D object models: the game's own .pobj files (see object_format.h, made
// by tools/potop_convert from glTF) and Eternal Lands' .e3d. An object
// named "objects/tree.e3d" is loaded from objects/tree.pobj when there is
// one.
//
// An .e3d file holds one vertex buffer, one index buffer and a list of
// materials, each a texture plus a range of the indices. Textures sit next
// to the model and are named in the file (usually DDS, see dds.h).
//
// Eternal Lands has Z up; the game has Y up with the map's rows along +Z,
// so a model point (x, y, z) becomes (x, z, -y): a rotation, not a mirror,
// so triangle winding and lighting stay correct. Units are meters in both.

#ifndef OBJECT_MODEL_H
#define OBJECT_MODEL_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "math3d.h"
#include "mesh_bvh.h"
#include "object_format.h"
#include "texture_cache.h"

#define OBJECT_MODEL_MAX_MATERIALS 16
// object.frag's samplers (objects and actors): the shadow maps (0, 1), the
// variation (2), the base color (3), the clouds' shadows (4), the normal
// map (5), occlusion-roughness-metal (6), emissive (7), the ground's (8:
// the ground, the water, the sky's occlusion, its layers)
#define OBJECT_FRAGMENT_SAMPLERS 12
#define OBJECT_MODEL_NAME_LENGTH 128
// A vertex in its vertex buffer: position, normal, uv
#define OBJECT_MODEL_VERTEX_BYTES (8 * (int)sizeof(float))
// The same vertex packed, with its tangent (20 bytes for their 48): its
// position 16 bits a coordinate, of its model's box (object_model_t's
// unpack_place), and a spare; its normal 8 bits a coordinate, and a
// spare; its uv 16 bits each, of its model's uvs' range (unpack_uv); its
// tangent 8 bits each.
// On the card a model's vertices are the packed ones: the draws have
// records to unpack them by (objects.h). (The tools' previews draw their
// own meshes from floats and a buffer of tangents)
#define OBJECT_MODEL_PACKED_BYTES 20

typedef struct
{
	gpu_texture_t *texture;       // RGBA8, mipmapped, owned by the texture cache: the base color (sRGB)
	// What the physically based shading takes (see object_format.h); a
	// shared neutral one (object_default_texture) where the model has none
	gpu_texture_t *normal_texture;
	gpu_texture_t *orm_texture;   // occlusion, roughness, metal
	gpu_texture_t *emissive_texture;
	// It has maps of its own (.pobj): lit physically when render.pbr_shading
	// is on. Without (.e3d), the plain diffuse light, which costs less and
	// looks the same with the neutral maps
	bool shaded;
	bool alpha_tested;             // leaves and such: cut out by alpha, drawn two sided
	bool double_sided;             // OBJECT_MATERIAL_DOUBLE_SIDED (a building's cut out details without it: one sided)
	bool no_shadow;                // OBJECT_MATERIAL_NO_SHADOW: not in the shadow maps (a window's glass)
	bool solid;                    // in the collision shape (not alpha tested nor OBJECT_MATERIAL_PASSABLE)
	bool lighting_normals;         // OBJECT_MATERIAL_LIGHTING_NORMALS: not turned round on a face's back
	bool triplanar;                // OBJECT_MATERIAL_TRIPLANAR: its textures from the sides, triplanar_meters a repeat
	bool weathered;                // OBJECT_MATERIAL_WEATHERED: moss, lichen, snow on it (prop.frag)
	bool rock;                     // stone (rock.frag): weathered and triplanar, or named OBJECT_FILE_ROCK_MATERIAL
	bool collision_only;           // OBJECT_MATERIAL_COLLISION_ONLY: in the collision shape, not drawn (dropped once that is made)
	bool aged;                     // OBJECT_MATERIAL_AGED: weathered as a building (building.frag)
	bool thatch;                   // OBJECT_MATERIAL_THATCH: its relief marched into (building.frag)
	float triplanar_meters;
	// For rays through the model's triangles (mesh_bvh.h; the sky's
	// occlusion): where its triangles are among the rays' (numbers in
	// collision_indices / 3: the solid materials' first, then the others';
	// none: count 0), how much of its surface is there (its picture's mean
	// alpha: a leaf card is mostly holes; 1: all, or not known) and the
	// mean colour of what is there (linear: what light through a leaf
	// takes, what a solid thing sends back; ray_colour_known false: its
	// picture could not be read, ray_colour is white)
	// (the part of its picture its triangles use, an atlas being many
	// plants' twigs: ray_uv_minimum .. ray_uv_maximum, texture coordinates)
	int ray_first_triangle;
	int ray_triangle_count;
	float ray_cover;
	float ray_colour[3];
	bool ray_colour_known;
	float ray_uv_minimum[2];
	float ray_uv_maximum[2];
	int index_offset;              // first index of the material
	int index_count;
	// Levels of detail (object_format.h, OBJECT_MATERIAL_LODS): the first
	// lod_index_count[k] indices draw it at level k + 1
	bool lods;
	bool shuffled;                 // OBJECT_MATERIAL_SHUFFLED: any first part (whole cards) is the whole thinned out
	int lod_index_count[3];
	// OBJECT_MATERIAL_LOD_MESHES: the levels are meshes of their own, here
	// (their first indices; else the material's own index_offset)
	bool lod_meshes;
	int lod_index_offset[3];
	// The least scale any of those meshes has its textures at, of the
	// material's own mesh's (1: the same; a baked rock's far levels have
	// places of their own on its texture, smaller ones: tools/rock_bake.c).
	// The textures' streaming leaves out less for it
	float lod_texture_scale;
	// A plant's (object_format.h, OBJECT_FILE_PLANT): drawn with the plants'
	// shaders
	bool plant;
	float moss;
	float tips;
	bool fruit;                    // a plant's fruit (its material named "fruit"): each shakes in the wind as one, as the leaves do
	bool leaf_triangles;           // a plant's far foliage as triangles, not cut out (OBJECT_FILE_LEAF_TRIANGLES_MATERIAL)
	bool far_wood;                 // a plant's far trunk and first branches as prisms (OBJECT_FILE_FAR_WOOD_MATERIAL)
	bool snow_cover;               // a plant's snow baked in (OBJECT_FILE_SNOW_MATERIAL): the snow lying on its boughs
} object_material_t;

// A plant's vertex on the GPU: object_file_plant_vertex_t (plant.vert's
// plant_data). Its baked snow and its month cell went with the seasons
static const int OBJECT_PLANT_VERTEX_FLOATS = 4;

typedef struct
{
	char name[OBJECT_MODEL_NAME_LENGTH]; // file path relative to data/
	// Its vertices, packed (OBJECT_MODEL_PACKED_BYTES each)
	gpu_buffer_t *vertex_buffer;
	// What unpacks the packed ones: the box's middle and its half side (the
	// greatest: a position is that times -1..1, from the middle), the uvs'
	// least and their range
	float unpack_place[4];
	float unpack_uv[4];
	// A plant's: float[4] per vertex (OBJECT_PLANT_VERTEX_FLOATS): what it
	// is on the plant (object_file_plant_vertex_t); NULL: not a plant
	gpu_buffer_t *plant_buffer;
	// A building's (any OBJECT_MATERIAL_AGED material): float[4] per vertex,
	// its weathering (object_file_weathering_vertex_t; open, no edge, no
	// shelter where the file has none); NULL: none aged
	gpu_buffer_t *weathering_buffer;
	// Its type's age (objects.ini, set by objects.c): how weathered its aged
	// materials look, how much that differs from one to the next, how high
	// the dirt splashes up its walls (meters)
	float age;
	float age_random;
	float dirt_meters;
	gpu_buffer_t *index_buffer;
	SDL_GPUIndexElementSize index_size; // 16 or 32 bit
	// What it was made with, told apart from the buffers themselves: who
	// holds a model's geometry elsewhere (the objects' shared buffers,
	// objects.c) may let its own buffers go, and it is still a plant, a
	// building's. Set when it is loaded or made
	bool geometry;                 // vertices and indices
	bool tangents;
	bool plant;                    // a plant's data a vertex (plant_buffer)
	bool weathering;               // a building's weathering a vertex (weathering_buffer)
	// How many vertices and indices its buffers hold (the objects' shared
	// buffers copy them, objects.c)
	uint32_t vertex_total;
	uint32_t index_total;
	int material_count;
	object_material_t materials[OBJECT_MODEL_MAX_MATERIALS];
	vec3_t bounds_minimum;         // in game axes (Y up), meters
	vec3_t bounds_maximum;
	float horizontal_radius;       // farthest point from the vertical axis
	// Emissive groups (object_format.h, OBJECT_FILE_EMISSIVE_GROUPS): the
	// first is group 1 (the whole part of a vertex's U)
	int emissive_group_count;
	object_file_emissive_group_t emissive_groups[OBJECT_FILE_MAX_EMISSIVE_GROUPS];
	// Its particle effects (object_format.h, OBJECT_FILE_EFFECTS), played
	// where each of its objects stands (object_effects.h)
	int effect_count;
	object_file_effect_t effects[OBJECT_FILE_MAX_EFFECTS];
	// Where it covers the ground (object_format.h, OBJECT_FILE_FOOTPRINT):
	// worked into the material map where its objects stand (ground_footprints.h)
	int footprint_count;
	object_file_footprint_t footprints[OBJECT_FILE_MAX_FOOTPRINTS];
	// Its places for the creatures and people (object_format.h,
	// OBJECT_FILE_SPOTS)
	int spot_count;
	object_file_spot_t spots[OBJECT_FILE_MAX_SPOTS];
	bool lods;                     // any of its materials has levels of detail
	// Only its name known yet: its file is loaded when an object of it first
	// comes (objects_need_type). Nothing else of it is told until then
	bool waiting;
	bool still;                    // OBJECT_FILE_STILL: the wind leaves it be
	// A plant's own wind (its first plant material's, object_format.h): its
	// type's in objects.ini win where they are given
	bool wind_given;
	float sway;
	float flutter;
	float stiffness;
	float moss;                    // its weathered materials': how much moss, lichen grow (0..1, object_format.h)
	float lichen;
	float lod_errors[3];           // its levels' own meshes: how far off each is (meters at size 1, object_format.h)
	// Its levels of detail by distance (OBJECT_FILE_LOD_METERS:
	// meters, exactly; 0: by the game's settings)
	float lod_meters[3];
	// The shape on the CPU side, for collision shapes (game axes, meters):
	// x, y, z per vertex, three indices per triangle. The solid materials'
	// triangles first (collision_index_count of them: physics, navigation,
	// water), then the rest (leaves, branches) up to pick_index_count, which
	// rays go through too (the mouse's). All at full detail: the levels of
	// detail's own meshes are left out
	float *collision_positions;
	int collision_vertex_count;
	uint32_t *collision_indices;
	int collision_index_count;
	int pick_index_count;
	// The tree of boxes over those pick_index_count / 3 triangles (mesh_bvh.h;
	// no nodes: none made), for a ray to look at a handful of a tree's
	// leaves instead of at each
	mesh_bvh_t bvh;
	// The file it came from (relative to data/: the .pobj or the .e3d) and
	// when that was last written, for reloading it when it changes
	char file_path[OBJECT_MODEL_NAME_LENGTH + 8];
	SDL_Time file_time;
	bool own_textures;             // its textures are its own (a .pobj's): released with it on a reload
} object_model_t;

// Where a model's geometry is on the card when not in its own buffers (the
// objects' shared ones): each buffer and the byte its part starts at
// there; its indices 32 bit, counted from its own first vertex
typedef struct
{
	gpu_buffer_t *vertex_buffer;
	uint32_t vertex_offset;
	gpu_buffer_t *plant_buffer;    // a plant's
	uint32_t plant_offset;
	gpu_buffer_t *index_buffer;
	uint32_t index_offset;
} object_model_place_t;

// Textures shared between models: many models use the same few texture
// atlases, which are loaded once and looked up by path here
typedef struct
{
	char path[OBJECT_MODEL_NAME_LENGTH + 128];
	gpu_texture_t *texture;
	SDL_Time file_time;            // when its file was written (0: not a file of its own, a .pobj's)
	bool data;                     // values, not colors (normals, orm): its alpha is data too (a height), never bled into
	// Streaming (object_texture_cache_stream). Where its compressed levels
	// are on the disk (relative to data/; "": none, it stays as it went
	// up), the largest first from blocks_offset on; its whole size and
	// levels; how many of the largest are not on the GPU now
	char blocks_file[320];
	uint32_t blocks_offset;
	uint32_t width;
	uint32_t height;
	uint32_t level_count;
	uint32_t left_out;
	uint32_t wanted;               // the fewest left out anything asked for since object_texture_cache_want_none (UINT32_MAX: nothing did)
	double needed_seconds;         // when it was last wanted as large as it is, or larger
	bool pinned;                   // someone holds its texture outside the models (object_texture_cache_get): never changed
} object_texture_entry_t;

struct object_texture_stream;

typedef struct
{
	object_texture_entry_t *entries;
	int count;
	int capacity;
	float anisotropy;              // applied to every texture loaded
	// Streaming: on (a texture goes up small, its larger levels when
	// wanted), the entry of a texture (a table by its pointer, made again
	// when lookup_dirty), the thread that reads the levels
	bool streaming;
	uint32_t *lookup;
	int lookup_capacity;
	bool lookup_dirty;
	struct object_texture_stream *stream;
	// Textures changed for whole ones outside the stream (asked for by
	// name while small: object_texture_cache_get), for whoever points the
	// models at textures to take (object_texture_cache_take_change)
	gpu_texture_t **changed_old;
	gpu_texture_t **changed_new;
	int changed_count;
	int changed_capacity;
} object_texture_cache_t;

void object_texture_cache_initialize(object_texture_cache_t *cache, float anisotropy);
void object_texture_cache_destroy(object_texture_cache_t *cache);

// Helpers for textures (also used by actor_model.c). Bleeding gives the
// transparent pixels of a cut out RGBA8 texture their opaque neighbors'
// color, so mipmaps do not grow dark fringes; the upload makes a mipmapped
// RGBA8 texture of the pixels (NULL if the GPU refuses)
void object_texture_bleed_transparent_colors(uint8_t *pixels, int width, int height);
gpu_texture_t *object_texture_upload(const uint8_t *pixels, int width, int height);

// A texture whose pixels come packed inside a model's or an actor's file
// (zlib'd RGBA8), kept like the ones of files of their own: compressed
// (BC7) with its levels in data/cache/textures (texture_cache.h), a quarter
// of the memory of the RGBA8 it would go up as, and next time neither
// unpacked nor worked on. The key: of the packed bytes, its size and kind
// (and with texture_cache_key_* whatever else changes the pixels made of
// them); name: the file's path and which of its textures. _kept: from the
// cache, NULL if it is not there (made then, and given to _upload_kept:
// compressed and saved, or as object_texture_upload where its size is not
// in whole blocks)
uint32_t object_texture_packed_key(const uint8_t *packed, size_t packed_size, int width, int height, texture_cache_kind_t kind);
gpu_texture_t *object_texture_kept(const char *name, uint32_t key, int width, int height);
gpu_texture_t *object_texture_upload_kept(const char *name, uint32_t key, const uint8_t *pixels, int width, int height,
	texture_cache_kind_t kind);

// Streaming: a texture's largest levels are on the GPU only while
// something near enough to show them is drawn with it. With
// cache->streaming a model's textures go up small (64 texels a side at
// least, as their sizes allow); who draws them says each frame or so how
// large it wants each (want_none, then want for each texture in use: how
// many of its largest levels it can go without, the fewest kept), and
// object_texture_cache_stream, called every frame outside one, brings one
// texture at a time to what is wanted: its levels read from its cached file
// on a thread of its own, sent up a few megabytes a frame into a new
// texture, and the two changed over: true then, with the old texture (the
// caller's to point everything at the new one, then release) and the new.
// A larger one at once; a smaller only after OBJECT_TEXTURE_HOLD_SECONDS
// of not being wanted as large. Without cache->streaming all go back to
// their whole size the same way.
// object_texture_cache_whole: whether the texture has all the levels it
// can have (true for one that is not streamed): what bakes pictures of a
// model (its thumbnail) waits for, asking for it meanwhile
#define OBJECT_TEXTURE_HOLD_SECONDS 20.0
// A change made outside the stream (see changed_old), the oldest first:
// false when there is none left. The caller's as the stream's: everything
// pointed at the new texture, the old one released
bool object_texture_cache_take_change(object_texture_cache_t *cache, gpu_texture_t **old_out, gpu_texture_t **new_out);
// A texture of the cache's about to be kept outside the models by its
// pointer (not asked for by name: a model's own, found through it): never
// changed from now on, and whole; the texture to keep (another, if it had
// to be made whole: see changed_old), the same if it is not the cache's
gpu_texture_t *object_texture_cache_pin(object_texture_cache_t *cache, gpu_texture_t *texture);
// The entries whose path has text in it, a line each to the log: its size,
// how many of its levels are left out, what is wanted of it, whether it is
// streamed or why not (the console's "textures <text>")
void object_texture_cache_log(const object_texture_cache_t *cache, const char *text);
// Its bytes on the GPU now, and how small it could be let down to
size_t object_texture_entry_bytes(const object_texture_entry_t *entry, size_t *least_out);
void object_texture_cache_want_none(object_texture_cache_t *cache);
void object_texture_cache_want(object_texture_cache_t *cache, gpu_texture_t *texture, uint32_t left_out);
bool object_texture_cache_whole(object_texture_cache_t *cache, gpu_texture_t *texture);
bool object_texture_cache_stream(object_texture_cache_t *cache, double seconds, gpu_texture_t **old_out, gpu_texture_t **new_out);
// Whether one is on its way, or wanted larger than it is
bool object_texture_cache_stream_busy(const object_texture_cache_t *cache);
// How many are streamed, how many of those whole, and the megabytes on the
// GPU against what they would be whole (the console's)
void object_texture_cache_stream_statistics(const object_texture_cache_t *cache, int *streamed_out, int *whole_out, double *megabytes_out,
	double *whole_megabytes_out);

// Loads a model from the data directory; its textures come from the cache
// (loaded on first use). Returns false (after logging why) if anything is
// missing or malformed.
// Whether there is a file to load it from
bool object_model_file_exists(const char *relative_path);
bool object_model_load(object_model_t *model, const char *relative_path, object_texture_cache_t *cache);
// For now, a timer: to the log, how long the trees for rays (bvh) of the
// models loaded since the last time this was asked took to build
void object_model_tell_ray_trees(void);
// Frees the model's buffers; the textures belong to the cache
void object_model_destroy(object_model_t *model);
// Its buffers on the card let go, the model kept (what it was made with
// stays told: geometry, tangents, plant, weathering): for who holds its
// geometry elsewhere and draws it from there (the objects' shared buffers)
void object_model_release_buffers(object_model_t *model);

// A model made while the game runs (a breakable building's piece: objects.h,
// objects_procedural_type), from its vertices (OBJECT_MODEL_VERTEX_BYTES
// each: position, normal, uv), their tangents (4 floats each: along the
// texture's U, w the bitangent's sign) and 16 bit indices, drawn with one
// material (its textures the cache's). A material aged: a building's
// part, its indices kept as 32 bit so it goes in the shared buffers as the
// loaded models do, weathered as one open to the sky (no edge, no shelter,
// barely any moss or lichen: a fresh cut), drawn with the buildings in
// their calls; else never in the shared buffers. No collision shape (what
// made it moves it). False if the GPU refused.
bool object_model_make(object_model_t *model, const char *name, const float *vertices, const float *tangents, uint32_t vertex_count,
	const uint16_t *indices, uint32_t index_count, const object_material_t *material);

// The mean of a part of a cache's texture (texture_cache_level_mean: the
// colour, then how much of it is there), from a small level of its
// compressed levels, read from its file; false if it has none
bool object_texture_cache_mean(object_texture_cache_t *cache, gpu_texture_t *texture, const float uv_minimum[2], const float uv_maximum[2],
	float mean_out[4]);

// The texture at the path (relative to data/), from the cache, loaded on
// its first use; data: values, not colors (a normal map, an orm map). NULL
// if it cannot be loaded.
gpu_texture_t *object_texture_cache_get(object_texture_cache_t *cache, const char *relative_path, bool data);

// Reloading what changed on disk (objects_reload_changed): true if the
// model's file was written since it was loaded (and a moment ago, so it is
// not half written)
bool object_model_file_changed(const object_model_t *model);

// The cache's texture files written since they were loaded: each loaded
// anew in place, the old one handed out (old_out, new_out, up to max) for
// the models to be pointed at the new one, then released by the caller.
// Returns how many
int object_texture_cache_reload_changed(object_texture_cache_t *cache, gpu_texture_t **old_out, gpu_texture_t **new_out, int max);

// Takes a texture out of the cache and releases it (nothing if it is not
// in it)
void object_texture_cache_drop(object_texture_cache_t *cache, gpu_texture_t *texture);

// The neutral maps for what a model does not have: a flat normal, no
// occlusion, rough and not metal and reflecting nothing (its alpha 0: the
// diffuse light alone, as such models were made for), no light of its own
// (made on first use; released by object_default_textures_release at the
// end)
typedef enum
{
	OBJECT_DEFAULT_NORMAL = 0,
	OBJECT_DEFAULT_ORM,
	OBJECT_DEFAULT_EMISSIVE,
	OBJECT_DEFAULT_COUNT
} object_default_texture_t;

gpu_texture_t *object_default_texture(object_default_texture_t which);
void object_default_textures_release(void);

// A texture of a single color (RGBA8, 4x4), for a material's factor alone;
// NULL if the GPU refuses
gpu_texture_t *object_texture_solid(const uint8_t color[4]);

// Tangents from texture coordinates (summed over the triangles, made square
// to the normals; w the bitangent's sign), for vertices of any layout:
// stride bytes apart, the position, normal (float[3]) and uv (float[2]) at
// those offsets in each. tangents_out: float[4] per vertex
void object_compute_tangents(const void *vertices, size_t stride, size_t position_offset, size_t normal_offset, size_t uv_offset,
	uint32_t vertex_count, const uint32_t *indices, uint32_t index_count, float *tangents_out);

#endif
