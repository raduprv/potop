// Objects placed on the map (trees, grass, rocks, houses) and their drawing.
//
// Every object is an instance of a type (see object_types.h): a position on
// the map, a turn around the vertical axis and a size. Objects stand on the
// ground: their height follows the terrain under them, so digging under a
// tree lowers it with the ground. Floating types (lily pads) ride the water
// surface instead. (Being carried off by the water comes later.)
//
// Objects are kept sorted into a coarse grid of square cells, so that
// drawing, culling and brushes only look at the cells that matter. Each
// type has a draw distance; over its last part the objects fade out with
// a screen space dither (no sorting or blending needed), so grass can stop
// at 60 meters while trees go on to the horizon.
//
// Drawing is instanced and GPU driven (see objects_t): the GPU picks the
// visible objects and groups them by model into one buffer of per object
// data (position, turn, size, fade), and every material of every model is
// drawn with a single indirect call, however many objects use it. Opaque materials go first; alpha tested materials
// (leaves) are cut out by their texture's alpha and drawn two sided.
// Objects are lit like the ground and cast shadows: big ones into both
// shadow maps, small ones (grass) only into the fine map near the camera's
// target, and some (lily pads) not at all.

#ifndef OBJECTS_H
#define OBJECTS_H

#include <stdbool.h>

#include "camera.h"
#include "hiz.h"
#include "impostors.h"
#include "object_model.h"
#include "object_types.h"
#include "settings.h"
#include "shadow_map.h"
#include "terrain.h"
#include "water.h"
#include "gpu.h"

// Side of the grid cells objects are sorted into
#define OBJECTS_GRID_CELL_METERS 32.0f

// objects_t.thumbnail_states
#define OBJECT_THUMBNAIL_ASKED 1
#define OBJECT_THUMBNAIL_DONE 2
#define OBJECTS_GRID_BLOCK_CELLS 8
// Fires burning at once (burning.h): each object on fire has a slot, its
// front and placement handed to object.frag (OBJECT_BURN_SLOTS there)
#define OBJECTS_BURN_SLOTS 8
#define OBJECTS_BURN_FLOATS 16        // a slot's: 4 vec4 (burning.c fills them, object.frag reads them)
#define OBJECTS_ADDED_BEFORE_SORT 4096 // added since the last sort (objects_sort): more, sorted again
#define OBJECTS_STRAYS_BEFORE_SORT 65536 // come loose or turned since: more, sorted again
#define OBJECTS_WINDOWS_PER_FRAME 100000 // the windows' pass (objects_light_windows): objects looked at a frame
// Objects standing on the ground (all but loose bodies) are set this deep
// into it, so erosion of a centimeter or two does not show under them;
// they are put back on the ground once it wore away more than that
#define OBJECTS_SINK_METERS 0.02f
#define OBJECTS_SINK_UNITS ((int32_t)(OBJECTS_SINK_METERS * (float)TERRAIN_HEIGHT_UNITS_PER_METER))
// Objects put back on changed ground per frame (the rest follow in the
// next frames; a whole new terrain at once)
#define OBJECTS_FOLLOW_BUDGET 10000
#define OBJECTS_FOLLOW_METERS 0.01f    // an object's ground moving less than this leaves it where it is (half of what it is sunk by)

// object_instance_t.state flags
#define OBJECT_STATE_FREE 0x01     // moved by the physics: position and rotation are its body's
#define OBJECT_STATE_UPROOTED 0x02 // was anchored and came loose (stays loose)
// The game can do something with it (what, the game decides): the
// interactive ray (OBJECTS_RAY_INTERACTIVE) and the player's target only
// see these. None is, until the game says (after each map load: a loaded
// map's are taken off)
#define OBJECT_STATE_INTERACTIVE 0x04
// A module's part (not its body: object_types.h, module): placed and moved
// with its module, never on its own, not kept in the map's file (its
// module puts it back); moved by its module's states (MODULE_PART_MOVES:
// off the grid, drawn as turning things are); not there in its module's
// state (MODULE_POSE_HIDDEN)
#define OBJECT_STATE_PART 0x08
#define OBJECT_STATE_MOVING 0x10
#define OBJECT_STATE_HIDDEN 0x20
// Gone in the game (into the silt, washed away, picked up, blown up): left
// where it is in the list, never drawn, hit, found by its id nor saved; the
// list is compacted only when a map is saved (objects_compact_dead), not
// sorted again for a pebble
#define OBJECT_STATE_DEAD 0x40
// Loose (OBJECT_STATE_FREE) and moving now, its body awake: nothing to the
// navigation, which goes by where things stand. One that lies still (its
// body asleep, or it has none) stands where it lies: a stone rolled off
// is gone round there, a felled tree is a wall across the way. Not kept
// in a map's file
#define OBJECT_STATE_AWAKE 0x80

// What changed in the list since its last sort, for those who keep things
// by the objects' indices (the physics' bodies, the navigation's regions):
// an object added at its end, one gone (OBJECT_STATE_DEAD), one come loose
// (OBJECT_STATE_FREE), one turned into another type in its place
// Objects moved without the physics, a frame, followed by the near map's
// moving layer round each (objects_note_moved); more: the whole layer
#define OBJECTS_MOVED_BOXES_MAX 1024

// What objects_t's draw_skip leaves out of the camera's picture
#define OBJECTS_SKIP_OTHERS 1u       // buildings, props, all that is no plant
#define OBJECTS_SKIP_PLANTS 2u       // the plants' models (bark and leaves)
#define OBJECTS_SKIP_IMPOSTORS 4u    // what is drawn as a picture of itself, far away
#define OBJECTS_SKIP_PLANT_LIGHT 8u  // the plants drawn, cut out and all, but their depth alone: not lit, no colour (what their lighting costs)

typedef enum
{
	OBJECT_CHANGE_ADDED,
	OBJECT_CHANGE_KILLED,
	OBJECT_CHANGE_FREED,
	OBJECT_CHANGE_RETYPED,
	OBJECT_CHANGE_STIRRED              // a loose one began to move, or came to rest (OBJECT_STATE_AWAKE): where it is now
} object_change_kind_t;

typedef struct
{
	int index;
	object_change_kind_t kind;
	float x;                       // where it was then
	float z;
} object_change_t;

// object_instance_t.damage
#define OBJECT_DAMAGE_INTACT 0
#define OBJECT_DAMAGE_DAMAGED 1
#define OBJECT_DAMAGE_DESTROYED 2

typedef struct
{
	// Its number, the same for as long as it is on the map (kept in the
	// map's file; never 0): what the editor shows and the game names it by.
	// Its index in objects_t.instances changes as others go
	uint32_t id;
	int type;                      // index into objects_t.types.types
	int group;                     // the layout it belongs to (0 = none), for removing whole layouts
	float x;                       // map position, meters
	float z;
	float ground_height;           // where it stands, kept up to date with the terrain
	float lift_meters;             // floating types: water depth under them
	float yaw_radians;             // as placed
	float scale;
	// How it is drawn: the rotation (quaternion x, y, z, w) and, for free
	// objects, the height of its origin (else ground_height + lift_meters)
	float rotation[4];
	float y;
	uint8_t state;                 // OBJECT_STATE_ flags
	uint8_t damage;                // OBJECT_DAMAGE_
	// A free object whose owner calls objects_touch each time it moves it
	// (objects_set_owner_touches): its GPU slot is not sent up again every
	// frame on the chance that it moved. (Here, with what the walks over
	// the free objects read: one line of memory each, not two)
	uint8_t owner_touches;
	// Its coming, going, moving and coming to rest build no region of the
	// navigation again, however the regions come to be compared (set by
	// who adds it: a broken building's pieces, a thrown stone; or before
	// it is killed: an object replaced by its breakable building). It
	// counts as any other object when a region is built for something else
	uint8_t navigation_ignores;
	// Laid down by a flood: 0 standing .. 1 flat, towards flatten_yaw
	float flatten;
	float flatten_yaw;
	int body;                      // the physics body (see physics.h), -1 if none
	int gpu_slot;                  // its place on the GPU (see objects_t), which sorting does not move
	// Picked by hand (harvest.h): how many times so far, game hours until
	// it can be again, the type it was before it turned (-1: it did not)
	uint8_t harvested;
	float regrow_hours;
	int harvest_original_type;
	uint32_t owner;                // whose it is: the actor's game number (actors_set_game_id; 0: no one's)
	// Its emissive groups put out (object_format.h, OBJECT_FILE_EMISSIVE_GROUPS):
	// group g's bit g - 1 (0: lit, as without groups; objects_set_emissive)
	uint32_t emissive_off[2];
	// A module's (its type's module >= 0): the state it is in, the one it
	// goes to (the same: it is there), how far it got (0..1), how long it
	// has been there (its state's hold_seconds)
	uint8_t module_state;
	uint8_t module_target;
	float module_progress;
	float module_held_seconds;
	// A module's part: how far its spinning turned it (turns, 0..1)
	double module_turns;
	// A module's part (OBJECT_STATE_PART): its module's id and which part
	uint32_t module_id;
	uint8_t module_part;
	// A tree with others beside it: towards x (1), -x (2), z (4), -z (8)
	// (objects_find_woods, once a map is loaded or planted; one put down
	// later: none)
	uint8_t wood_sides;
	// On fire (burning.h): its fire's slot + 1 (0: not burning), the
	// shader told through its GPU record
	uint8_t burn_slot;
	// A breakable building's piece (wrecks.c): its own place on the wreck
	// atlas, packed (wreck_mesh.h's wreck_mesh_piece_shift; 0: none), the
	// buildings' vertex shader moving its texture there; like pieces share
	// a model, not their knots
	uint32_t uv_shift;
} object_instance_t;

// How many shared buffers there are (objects_t: the pool_ and the
// plant_pool_ ones)
#define OBJECTS_POOL_BUFFERS 6

typedef struct
{
	object_types_t types;
	object_texture_cache_t textures;
	object_model_t *models;        // one per distinct model file (and the procedural ones after them)
	int model_count;
	int model_capacity;
	// How many of the files' are loaded (the rest wait for the first object
	// of theirs, object_model_t.waiting), and the seconds that took
	int models_loaded;
	double models_seconds;
	// Far away, the models worth it are drawn as pictures of themselves
	// (see impostors.h): one per model (none: no albedo), made outside the
	// frames (objects_update_impostors) when impostors_pending
	impostor_t *impostors;
	int impostor_capacity;
	impostor_baker_t impostor_baker;
	bool impostors_pending;
	double impostors_gathered_seconds; // when the new ones were last put in the arrays (the clock; 0: not yet)
	bool impostors_enabled;        // objects.impostors (the settings)
	bool plant_impostors;          // objects.plant_impostors: the plants get impostors too
	bool impostors_everywhere;     // the console's "objects impostors all": at any distance (to look at them)
	bool impostors_tinted;         // the World window: impostors tinted, to tell them from the models
	// The culling's switch to impostors: the projection's focal length
	// times the scene's height in pixels, over a picture's (0: none)
	float impostor_factor;
	float plant_impostor_factor;   // the same for the plants' (objects.plant_impostor_pixels)
	gpu_pipeline_t *impostor_pipeline;
	gpu_pipeline_t *impostor_shadow_pipeline;   // their shadows in the far shadow map (impostor_shadow.vert)
	// Every impostor's atlases, a layer each, in arrays by kind (0: the
	// hemisphere's grid, 1: a plant's), albedo then normal: all of them
	// drawn in one call (draw_impostors)
	gpu_texture_t *impostor_arrays[2][2];
	// The editor's object in hand (its id; 0 none): no body while carried
	// (physics_drop_body; made again where it is put down)
	uint32_t carried_id;
	int impostor_first_draw;       // the impostors' draws, after every material's
	int impostor_draw_count;
	// The editor's pictures of the models (its object browser), a texture a
	// model (NULL: not made yet, or could not be), made a few a frame once
	// wanted (objects_update_thumbnails), of the models asked for alone: a
	// picture takes the whole model loaded
	gpu_texture_t **thumbnails;
	int thumbnail_capacity;
	bool thumbnails_wanted;
	uint8_t *thumbnail_states;     // a byte a model: OBJECT_THUMBNAIL_ASKED by the browser, then OBJECT_THUMBNAIL_DONE
	gpu_buffer_t *impostor_index_buffer;  // a square: two triangles
	// The groups of resources its draws bind (gpu.h): the impostors'
	// atlases, for the camera and for the far shadow map; the occlusion's
	// debug views' buffers. And a material's four textures as a group, for
	// who draws with them outside the objects' own draws
	// (objects_bind_plant_material): two a material of every model there is
	// room for (model_capacity; OBJECT_MODEL_MAX_MATERIALS a model), with the
	// plain sampler and with the buildings' sharper one, each made when
	// first asked for
	gpu_group_t **material_groups;
	int material_group_models;
	// The same in the texture table (gpu.h, gpu_table_*), for the objects'
	// own draws: the first of the material's four slots (GPU_TABLE_NONE: not
	// in the table yet); as many as the groups
	uint32_t *material_slots;
	// The draws' records there (gpu.h, gpu_table_records; common.glsl,
	// draw_records): DRAW_RECORD_WORDS words a draw of the table, read by
	// the shaders by the draw's number; a record's first word its
	// material's first slot (GPU_TABLE_NONE: none, the draw left out).
	// Made again (refresh_draw_records) when the draws' table is
	// (draw_table_stamp), when a texture or a sampler of the table's was
	// released, and for another bias of the buildings' sampler
	gpu_buffer_t *draw_record_buffer;
	uint32_t *draw_record_staging;
	int draw_record_capacity;          // in draws
	uint64_t draw_record_changes;      // gpu_table_changes() when they were made
	uint32_t draw_record_stamp;        // draw_table_stamp when they were made
	gpu_sampler_t *draw_record_sampler;
	// (what the records hold of the settings, as it was when they were
	// made: pbr_shading, the buildings' forced age, their relief off, the
	// snow on things)
	float draw_record_inputs[5];
	uint32_t draw_table_stamp;         // counts the draws' table's makings
	gpu_group_t *impostor_group;
	gpu_group_t *impostor_shadow_group;
	gpu_group_t *occlusion_debug_group;

	// The buildings' textures' level of detail bias this frame (the TAA's
	// render.taa_mip_bias while it is on, else 0)
	float texture_bias;

	object_instance_t *instances;  // sorted by grid cell unless grid_dirty
	int instance_count;
	int instance_capacity;
	object_instance_t *sort_scratch;

	// The grid: cell (i, j) holds instances grid_first[c] .. grid_first[c + 1] - 1
	// with c = j * grid_size + i; vertical extent and farthest draw distance
	// of what each cell holds, for culling whole cells. Free objects (moved
	// by the physics) are kept after the last cell, in grid_first[cells] ..
	// grid_first[cells + 1] - 1, and culled one by one
	int grid_size;
	int *grid_first;
	// Each cell's runs of one type (sorted by draw distance, a type's
	// objects lie together): cell c's are run_first[c] .. run_first[c + 1]
	// - 1, each where it starts in the instances and its type. The models
	// in view are marked by these, not object by object (objects_sort makes
	// them; run_cells: the cell count they were made for)
	int *run_first;
	int *run_start;
	int *run_type;
	float *run_distance;               // its type's draw distance (not asked of the types, each one far apart in memory)
	int run_count;
	int run_capacity;
	int run_cells;
	// Near first: each model's nearest visible cell this frame (the
	// camera's pass; FLT_MAX: not seen in a cell, a loose one: last), and
	// the draws ordered by it (objects_draw: what is near hides what is
	// behind it from the depth test before that is shaded)
	float *model_distance;
	int model_distance_capacity;
	// Per type: the nearest visible cell it was marked for this pass
	// (find_cells: a type is in most cells in view, its models marked once
	// for the nearest, not once a cell)
	float *type_marked_distance;
	int type_marked_capacity;
	// The camera's visible cells counted by how far they are, to put
	// their ranges in order without sorting them (find_cells)
	uint32_t *near_cell_counts;
	uint32_t *near_cell_order;
	int near_cell_order_capacity;
	bool model_distance_valid;
	// Their textures' streaming (object_model.h, objects_stream_textures):
	// model_distance was measured at all (the camera's pass, with a grid:
	// kept after the other passes say it is not this frame's); within how
	// many meters a texture is wanted whole, a level less each time as far
	// again (render.texture_full_meters); the models whose textures are
	// wanted whole whatever is near (1: its impostor waits to be baked of
	// them, 2: its thumbnail, 4: bound for someone else's drawing since the
	// wants were last told); and the frames since the wants were last told
	bool model_distance_measured;
	float texture_full_meters;
	uint8_t *textures_whole_wanted;
	int textures_whole_wanted_capacity;
	int texture_want_frames;
	int *draw_order;
	void *draw_order_keys;
	int draw_order_count;              // how many draws the order kept is of (the last frame's: the next starts from it)
	int draw_order_capacity;
	bool draw_order_ready;         // draw_order made for this frame's camera draws
	float *grid_minimum_y;
	float *grid_maximum_y;
	float *grid_draw_distance;
	// How far over its edge a cell's objects reach (m; at least
	// OBJECTS_GRID_REACH_METERS: an arch reaches forty)
	float *grid_reach;
	float grid_reach_most;         // the most any cell's has been since the last sort
	// The same of blocks of OBJECTS_GRID_BLOCK_CELLS cells a side (a block
	// with no objects: its distance 0): a pass throws out a block too
	// far or out of view without walking its cells. Made again when a
	// cell's change (block_stale)
	float *block_minimum_y;
	float *block_maximum_y;
	float *block_draw_distance;
	float *block_reach;
	int block_grid_size;               // the grid they were made for
	bool block_stale;
	bool grid_dirty;               // instances were removed (or a module added): sort again before use
	// Not all of them where the sort put them (the game changes the list
	// a little and does not sort it all again for that, see
	// objects_add_lifted, objects_set_free, objects_kill): those from
	// sorted_count on were added since (each found by its own position);
	// strays, those within come loose (OBJECT_STATE_FREE: not in their
	// cell any more) or turned into another type (out of their cell's order
	// by draw distance). Whoever goes by the cells goes through these too
	int sorted_count;
	int *strays;
	int *stray_slots;              // each stray's GPU slot (kept by the slot: the indices move when the list is compacted)
	int stray_count;
	int stray_capacity;
	uint8_t *stray_marks;          // per instance (instance_capacity): 1 if in the strays (each listed once)
	uint32_t sort_serial;          // counts the sorts (and the lists forgotten): the culling's order goes up whole after one
	// The changes since the last sort (object_change_t): change_serial of
	// the first is change_base; who keeps things by index goes on from the
	// serial it got to (objects_changes_since); a sort (a new generation)
	// begins it again
	object_change_t *changes;
	int change_count;
	int change_capacity;
	uint32_t change_base;
	// Within a cell, objects are sorted by their type's draw distance, the
	// farthest first: past the cell's distance only the start of it is drawn
	int *type_rank;                // per type: its place in that order
	int *floating;                 // indices of floating instances (valid while sorted)
	int floating_count;

	// Drawing is GPU driven (objects_cull.comp). Every object has a slot
	// on the GPU, a record of where and how it is drawn, which stays put
	// when the instances are sorted; the CPU sends up only the slots whose
	// objects changed (objects_touch). For each pass (the camera, the far
	// shadow map, the near one) the GPU picks the objects to draw (their
	// grid cell, as the CPU found it visible; their draw distance; their
	// box against the frustum) and writes them, grouped by model, into the
	// pass's instance buffer, with the indirect draw arguments of every
	// material.
	gpu_buffer_t *record_buffer;      // per slot: 8 words
	gpu_buffer_t *slot_cell_buffer;   // per slot: grid cell and flags
	uint32_t slot_capacity;            // slots the two hold
	gpu_buffer_t *type_buffer;
	gpu_buffer_t *model_buffer;
	gpu_buffer_t *draw_buffer;
	gpu_buffer_t *update_buffer;
	uint32_t update_capacity;          // entries
	// What is drawn is chosen on the GPU a pass at a time (objects.c's
	// pass_t), each into buffers of its own: the camera's, the far shadow
	// map's, the near one's moving layer, the near one's still layer, the
	// big water's mirror's. The still layer's keeps what was chosen while
	// it is drawn a part a frame (objects_prepare_shadow_still)
#define OBJECTS_PASSES 5
	gpu_buffer_t *cell_visible_buffers[OBJECTS_PASSES];
	uint32_t cell_visible_words;       // the staging's room (words)
	uint32_t cell_words_used;          // the grid's cells' words now (the visible bits; the dry bits after them, then the ranges)
	// The water (objects_follow_water's, this frame): the camera's pass
	// marks the cells with no water anywhere near (by its tiles) dry, and
	// their objects' pixels skip the water (ground_water.glsl)
	const water_t *dry_water;
	gpu_buffer_t *count_buffers[OBJECTS_PASSES];
	gpu_buffer_t *instance_buffers[OBJECTS_PASSES];
	uint32_t instance_capacity_per_pass[OBJECTS_PASSES];
	// Per slot, what the counting decided (its fade, below 0: not drawn), so
	// that the writing draws exactly what was counted
	gpu_buffer_t *decision_buffers[OBJECTS_PASSES];
	uint32_t decision_capacity[OBJECTS_PASSES];     // floats (two per slot, one per object looked at)
	gpu_buffer_t *argument_storage[OBJECTS_PASSES];
	gpu_buffer_t *argument_buffers[OBJECTS_PASSES];   // copies of the above, for the indirect draws
	gpu_compute_pipeline_t *cull_pipeline;
	gpu_compute_pipeline_t *cull_subgroups_pipeline; // its subgroup variant (NULL: none)
	bool use_subgroups;                // render.gpu_subgroups (taken at the draw: the next frame's culling)
	const hiz_t *occlusion;            // the terrain's depth pyramid (the game's), for the camera's pass
	gpu_compute_pipeline_t *update_pipeline;
	int prepared_pass;                 // the pass the instance buffer was last filled for, -1 none
	// The camera's view's four corners on its far plane (the world's; w 1),
	// for the cull to tell a box beside or behind the eye (objects_prepare)
	float view_corners[4][4];
	bool view_corners_given;
	// The big water's mirror's pass (objects_prepare_mirror)
	bool mirror_prepared;              // chosen this frame: objects_draw_mirror has what to draw
	int mirror_instance_bound;         // the most it may draw
	float mirror_detail;               // its picture's size over the scene's (objects seen that much smaller)
	bool mirror_impostors_only;        // whatever has an impostor drawn as it there, however near (render.water_mirror_impostors)
	float far_shadow_least_height;     // the far shadow map's pass leaves out what is lower (objects_prepare_sky_occlusion)
	bool far_shadow_no_plants;         // the far shadow map's pass leaves out the plants (render.debug_far_shadow_no_plants)
	// ...its plants as their impostors (their pictures from the sun's
	// side: two triangles a tree) from so far from far_shadow_eye on
	// (render.far_shadow_impostor_meters; below 0: as their meshes)
	float far_shadow_impostor_meters;
	vec3_t far_shadow_eye;
	// ...and nothing in it farther from far_shadow_eye than its own draw
	// distance and far_shadow_beyond_meters (render.far_shadow_beyond_meters);
	// false: all, however far (the whole map drawn at once: it is not
	// drawn again as the eye goes)
	// (a type's own far_shadow_draw_distance_meters in its place; the
	// meters below 0: only those)
	bool far_shadow_limited;
	bool preparing_sky_occlusion;      // the far pass is the sky's occlusion's now (objects_prepare_sky_occlusion): at level 2, not 3
	float far_shadow_beyond_meters;
	bool far_shadow_tell;              // the far map's draws written to the log, the next time they are begun (the console's farshadow)
	bool far_shadow_impostors_drawn;   // the far pass's culling told them apart (objects_render_shadow draws them)
	float far_shadow_small_meters;     // ...and always what is lower than this (stones, bushes: the near map has them)
	// The draws: each material of each model, in order
	int *draw_models;
	int *draw_materials;
	// What each is to the pass prepared (classify_draws; made again for
	// every pass drawn): draw_models goes through the draws once for each
	// kind, and leaves the others by this, their models not looked at
	uint8_t *draw_classes;
	int draw_class_capacity;
	int *draw_levels;                  // the level of detail each is drawn at (objects_cull.comp)
	uint32_t *draw_flags;              // objects.c's DRAW_ flags of each: whether its arguments are of the shared buffers, by the pass
	int draw_count;
	// The shadows' shared buffers: every model's vertices and indices (but
	// the plants', which the shadows draw each with its own wind) in one
	// vertex and one index buffer, so that every opaque material's shadow
	// is drawn by one indirect call of many draws, not one call each. The
	// draws that can (shadow_batch_count of them) come first in the table;
	// the culling writes their arguments into these buffers (DRAW_POOLED)
	gpu_buffer_t *pool_vertex_buffer;
	gpu_buffer_t *pool_index_buffer;
	int shadow_batch_count;
	bool draws_told;                   // the draws' batching told in the log (once)
	// The camera's: the buildings' models first in those, their weathering in
	// one more buffer alike; their opaque materials' draws
	// first in the table (building_batch_count of them), sorted by material,
	// so that the draws of one material (its textures, its look) in every
	// building go in one call (DRAW_POOLED_CAMERA)
	// (every other draw of those models is drawn from the shared buffers
	// by the camera too, with no buffers bound a model, DRAW_POOLED_CAMERA)
	gpu_buffer_t *pool_weathering_buffer;
	// The plants' shared buffers, of their own (a plant's vertices have
	// their plant data beside them, which the others have not): their
	// vertices, plant data and indices, a plant's draws drawn
	// from them as the others' are from theirs. The models that were there
	// when they were made (plant_pool_models: a plant come since is drawn
	// from its own buffers). The models keep their own buffers besides
	// until the tables are made: let go there where every draw of theirs
	// is made from the shared buffers (upload_tables)
	gpu_buffer_t *plant_pool_vertex_buffer;
	gpu_buffer_t *plant_pool_data_buffer;
	gpu_buffer_t *plant_pool_index_buffer;
	int plant_pool_models;
	// The shared buffers kept when only procedural models came (they are
	// never in them): each model's first index and vertex there as they
	// were made, for the tables made again without copying them anew
	bool pool_kept;
	uint32_t *pool_kept_bases;
	int pool_kept_model_count;
	// The shared buffers made anew copy a model's geometry from the ones
	// before, not from the model's own buffers, where it was in those
	// (model_in_pool: 1 from when its geometry was copied in, 0 again when
	// the model is loaded anew): the buffers before are kept, with their
	// bases, from when the tables are let go until the new ones are made
	// (the three shared ones: vertices, indices, weathering; then the
	// plants' three: vertices, data, indices)
	gpu_buffer_t *old_pool_buffers[OBJECTS_POOL_BUFFERS];
	uint32_t *old_pool_bases;
	int old_pool_model_count;
	uint8_t *model_in_pool;
	int model_in_pool_capacity;
	// For the rays (ray_scene.c; a trial): a bottom structure a model whose
	// geometry is in the shared buffers (a plant at its coarsest level of
	// detail, the others at their finest), a part a material (the cut out ones not solid), made a few a call
	// (ray_bottom_tried: asked for once, made or not); the instances near
	// the eye as objects_ray_instances last gathered them; how many
	// structures there are and of how many triangles (each model's own
	// count beside). The parts' records for the rays' shader
	// (OBJECTS_RAY_PARTS_A_MODEL a model, by the model's number:
	// objects.c's ray_part_record_t; ray_part_materials: a cut out part's
	// material, -1 for the others), their buffer on the card (for
	// ray_part_buffer_models models), sent again when a part was made
	// (ray_parts_dirty) or the texture table changed (ray_part_changes)
	gpu_ray_structure_t **ray_bottoms;
	uint8_t *ray_bottom_tried;
	uint32_t *ray_bottom_triangle_counts;
	void *ray_part_staging;
	int8_t *ray_part_materials;
	gpu_buffer_t *ray_part_buffer;
	int ray_part_buffer_models;
	uint64_t ray_part_changes;
	bool ray_parts_dirty;
	int ray_bottom_capacity;
	gpu_ray_instance_t *ray_instances;
	int ray_instance_capacity;
	int ray_bottom_count;
	uint64_t ray_bottom_triangles;
	// Room left in them for buildings' models that come later (a broken
	// building's piece of a new size): after the buildings' vertices, and at
	// the end of the indices. One that fits is copied in alone, the rest
	// left as they are (append_to_pool); how much is taken, and of how much
	uint32_t pool_building_vertices_used;
	uint32_t pool_building_vertices_room;
	uint32_t pool_indices_used;
	uint32_t pool_indices_room;
	int building_batch_count;
	// Levels of detail (object_format.h): the models that have them drawn
	// coarser the smaller they are on screen (objects.lod_*); lod_factor:
	// the projection's focal length times the scene's height in pixels
	bool lod_enabled;
	float lod_factor;
	float lod_distance_scale;
	float lod_foliage_kept;            // of a shuffled foliage, the share drawn at level 3 (halfway there at 2)
	bool leaves_prepass;               // the leaves' depth first, then lit where nearest (objects.leaves_prepass)
	bool leaves_before_bark;           // without it: the leaves before the bark (objects.leaves_before_bark)
	float impostor_least_meters;       // nothing drawn as its impostor nearer than this (objects.impostor_least_meters; 0: by its size alone)
	float lod_full_detail_meters;      // nothing leaves its full detail nearer than this (objects.lod_full_detail_meters; 0: by its size alone)
	float prop_lod_pixels;             // objects.prop_lod_pixels
	float wood_lod_nearer;             // objects.wood_lod_nearer
	float cull_shrink;                 // objects.cull_shrink
	float occlusion_shrink;            // objects.occlusion_shrink
	// What lies wholly under the water is not drawn farther than this from
	// the eye (m; objects.underwater_hide_meters; 0: all is): the cull asks
	// the ground's heights and the water on it (the terrain renderer's
	// R32F, the water's RG32F; the world gives them before objects_prepare,
	// with whether the eye is under the water) and, for the mirror's pass,
	// its plane's height (before objects_prepare_mirror)
	float underwater_hide_meters;
	gpu_texture_t *ground_height_texture;
	gpu_texture_t *ground_water_texture;
	gpu_texture_t *no_water_texture;  // (1 x 1, bound in their stead)
	bool eye_under_water;
	float mirror_plane_height;
	bool gpu_tables_ready;             // types, models and draws are up
	// The draws' classes (objects.c, draw classes; objects_cull.comp): the
	// call each draw of the shared buffers is drawn in, one a pipeline,
	// the culling putting a class's draws that have instances together
	// and in order. For the camera (0) and for the shadow maps (1): where
	// each class's draws start among the ordered ones, and how many it
	// has at most
	int class_first[2][9];
	int class_most[2][9];
	bool classes_ready;
	// (the draws in no class, for the camera and for the shadow maps, as
	// they come in the table: the ones draw_models still makes one by one)
	int *unclassed[2];
	int unclassed_count[2];
	int unclassed_capacity;
	bool classes_told;                 // told in the log (once)
	// (each model's nearest instance, the culling's own: objects_cull.comp)
	gpu_buffer_t *nearest_buffer;
	// The cells chosen on the card (objects_cull.comp, MODE_CELLS), where
	// the draws go by the texture table (the CPU's walk of them, find_cells,
	// otherwise, or with POTOP_CPU_CELLS in the environment): the cells'
	// table on the card (the dry bits first, then each cell's first and
	// last object, its heights, its types' farthest draw distance and its
	// first run, then the runs), sent again when the grid changed
	// (grid_stamp); a pass's cells and units of objects as the card found
	// them (cell_work_buffers: its header's word 1 how many units, word 2
	// how many instances the pass wanted).
	// The CPU then does not know what a pass looks at or draws: those two
	// numbers are read back some frames late (card_readbacks, trusted once
	// card_frames of them were recorded) and size the next frames' work
	// and the pass's instance buffer, which only grows: what a view wants
	// over it is not drawn until it has (card_short tells the log).
	// The camera's models in view and how near each is (model_in_view,
	// model_distance: the textures wanted, the moss shells' draws) come
	// from a walk of the cells every CELLS_WALK_FRAMES frames
	// (camera_seen_valid: model_in_view[PASS_CAMERA] is such a late one)
	bool pass_on_card[OBJECTS_PASSES];
	gpu_readback_t *card_readbacks[OBJECTS_PASSES];
	uint32_t card_frames[OBJECTS_PASSES];
	uint32_t card_units[OBJECTS_PASSES];
	uint32_t card_wanted[OBJECTS_PASSES];
	int camera_walk_frames;
	bool camera_seen_valid;
	bool water_all_dry_now;            // as the camera's pass last found the water
	gpu_buffer_t *cell_table_buffer;
	uint32_t cell_table_capacity_bytes;
	uint32_t *cell_table_staging;
	uint32_t cell_table_words;         // the staging's room
	uint32_t grid_stamp;               // counts the changes of the cells' tables
	uint32_t cell_table_stamp;         // grid_stamp as it was when the table went up
	gpu_buffer_t *cell_work_buffers[OBJECTS_PASSES];
	uint32_t cell_work_capacity_bytes[OBJECTS_PASSES];
	// Slots: the instance in each (-1: free), the free ones, the changed ones
	int *slot_instance;
	int slot_count;                    // slots in use or freed: 0 .. slot_count - 1
	int slot_array_capacity;
	int *free_slots;
	int free_slot_count;
	uint8_t *slot_dirty;
	int *dirty_slots;
	int dirty_count;
	uint32_t slot_map_generation;      // generation slot_instance was built for
	uint32_t *update_staging;
	uint32_t *cell_visible_staging;
	// Whether no water is near a cell (cell_dry in objects.c): a bit a
	// cell of the whole grid, kept from frame to frame. The cells within
	// the camera's reach are asked of the water again a few rows a frame
	// (refresh_dry_cells: all of them within DRY_REFRESH_FRAMES frames),
	// not every cell in view at every pass; a cell the water has just
	// reached is told dry for that long at most
	uint32_t *cell_dry_bits;
	int cell_dry_cells;                // the grid's cells they were made for
	int cell_dry_row;                  // the next row to ask again
	// The culling's order (objects_cull.comp): per instance, in the list's
	// order, its slot (ORDER_NONE: none, or a stray where the sort left it),
	// then the strays' slots; up whole after a sort, its tail (those added
	// since and the strays) when that changes. Each pass's ranges of it to
	// look at (the visible cells' objects within their draw distance, the
	// loose ones, the tail): the GPU looks at those, not at every slot
	gpu_buffer_t *order_buffer;
	uint32_t order_capacity_bytes;
	uint32_t *order_staging;
	uint32_t order_staging_capacity;   // entries
	uint32_t order_sort_serial;
	int order_instance_count;          // what the order on the GPU was made from
	int order_sorted_count;
	int order_stray_count;
	bool order_valid;
	uint32_t cell_visible_capacity_bytes[OBJECTS_PASSES];   // the visible cells' buffers hold the pass's ranges too, after the bits
	uint32_t *range_staging;           // two each: where in the order it starts, where in the work
	uint32_t range_staging_capacity;   // ranges
	// The camera's visible cells, their ranges kept to go up nearest first
	// (find_cells: the instances come out of each model roughly front to
	// back, less overdraw in a forest)
	struct objects_near_cell_s *near_cells;
	int near_cell_capacity;
	// What changed since the shadow maps were drawn: objects in the far map
	// (big ones) or only in the near one (grass)
	bool far_shadow_dirty;
	bool hidden;                       // not drawn (nor their shadows); everything else goes on
	// Kinds of them left out of the camera's picture alone, to see what each
	// costs (OBJECTS_SKIP_*; world.h's render_skip)
	uint32_t draw_skip;
	bool category_hidden[OBJECT_CATEGORIES_MAX]; // the editor's layers: a category's objects not drawn (nor their shadows), the rest as it is
	bool no_terrain_occlusion;         // what the terrain (and objects) hide is drawn all the same (the World window, to compare)
	// The occlusion culling seen (console: objects occlusion show|depth|all):
	// the camera's culling keeps the boxes it hid (where on screen, and the
	// pyramid's texels it read for them), drawn over the scene in red and
	// yellow; with the pyramid's depth too; or those it let be drawn too, in
	// green
	bool occlusion_shown;
	bool occlusion_depth_shown;
	bool relief_off;                   // a thatch's relief not marched into (console: objects relief on|off)
	bool windows_by_hour;              // objects_light_windows sets the houses' windows (true from the start; console: objects windows auto|on|off)
	int windows_minute;                // the minute it last did (-1: never)
	int windows_cursor;                // the pass over the objects with windows: the next one (OBJECTS_WINDOWS_PER_FRAME a frame)
	bool windows_pass;                 // under way
	// The loose objects the last sort left after the cells (nearly all of
	// them a broken building's pieces, lying still), gone over once and
	// kept till they change, not before every pass's culling
	// (refresh_loose): the models their types are drawn with, and the ones
	// among them whose slot goes up every frame (no owner tells of their
	// moves). As of generation, loose_serial (a type or an owner changed)
	// and this many models and types
	uint8_t *loose_models;
	int *loose_blanket;
	int loose_blanket_count;
	int loose_capacity;
	int loose_model_count;
	int loose_type_count;
	uint32_t loose_generation;
	uint32_t loose_serial;
	uint32_t loose_serial_kept;
	bool loose_valid;
	// By type: how far its model's box goes from its foot, for the rays'
	// first test (-1: no model; -2: not worked out yet; type_reach)
	float *type_reaches;
	int type_reaches_capacity;
	int type_reaches_model_count;
	uint8_t *window_types;                      // by type: whether a model of it has windows (type_has_windows)
	int window_types_capacity;
	int window_types_model_count;
	uint32_t *window_ids;                       // the ids of the objects that have windows, for the windows' pass (note_windows)
	int window_id_count;
	int window_id_capacity;
	bool age_overridden;               // every building as old as age_override, whatever its type's (console: objects age 0..1|off)
	float age_override;                //   (0 new .. 1 the oldest)
	bool occlusion_all_shown;          // those it let be drawn too (green)
	bool occlusion_drawn_only;         // the console's object_boxes: only the boxes of what is drawn (none of the hidden)
	float occlusion_drawn_meters;      // and of those, the ones within so far of the eye
	gpu_buffer_t *occlusion_debug_buffer;
	gpu_pipeline_t *occlusion_debug_pipeline;
	gpu_pipeline_t *occlusion_boxes_pipeline;   // the boxes in the world (occlusion_boxes.vert)
	float tiny_boxes_pixels;           // above 0: the objects drawn smaller than this on the screen framed (objects.tiny_boxes_pixels)
	bool occlusion_in_world;           // the console's check_hiz: the boxes drawn where they stand, not their outlines on the screen
	bool near_shadow_dirty;
	// Loose objects moved (falling, carried by the water): only the near
	// map's moving layer follows them (shadow_map_t.layer_texture)
	bool moving_shadows;
	// The same for the breakable buildings' pieces (wrecks.c): the moving
	// layer drawn whole for them only every render.wreck_shadow_update_seconds
	bool wreck_shadows;
	// Objects moved without the physics (objects_note_moved): the moving
	// layer follows them too, but only round them (their boxes, world: two
	// each, the least and the most corner), not the whole layer copied again
	bool marked_shadows;
	vec3_t moved_boxes[2 * OBJECTS_MOVED_BOXES_MAX];
	// (those over the list's room: one box round them all; the whole
	// moving layer is asked for them only if it touches the map)
	// How many were told as moved since the console's gpu_times last asked:
	// bodies the physics moved (far enough for their shadow to), and the
	// rest (doors, parts that spin, what the editor moved)
	uint32_t moved_told_bodies;
	uint32_t moved_told_others;
	bool moved_overflow;
	vec3_t moved_overflow_minimum;
	vec3_t moved_overflow_maximum;
	int moved_box_count;
	double spin_seconds;               // the clock the turning ones turn by (objects_update_spin)
	bool any_spins;                    // some instance turns: its slot goes up every frame
	// The instances that turn (their type spins), found again when the list
	// changes (generation), not looked for among every object every frame
	// The objects picked out and waiting to grow again (their ids; harvest.c),
	// found among all of them once when not known (a map loaded)
	uint32_t *regrow_ids;
	int regrow_count;
	int regrow_capacity;
	bool regrow_known;
	int *spin_instances;
	int spin_count;
	int spin_capacity;
	uint32_t spin_generation;
	bool spin_known;
	int shadow_free_filter;            // the next near shadow pass: OBJECTS_SHADOW_* (which objects)
	// Putting objects back on changed ground, over a few frames: the next
	// grid cell to look at, while a pass is on
	bool follow_pass_active;
	bool follow_pass_everything;
	int follow_cursor;
	// The grid cells the pass's chunks reach, a bit each (made when the
	// pass begins: the pass looks at these only, not at every cell of the
	// map for the chunks over it); follow_cell_count: the cells they were
	// made for (another now: every cell asked, as without them)
	uint32_t *follow_cell_bits;
	int follow_cell_capacity;
	int follow_cell_count;
	float draw_distance_scale;     // from the settings, multiplies every type's draw distance
	// The farthest any type is drawn, as of the draw tables (upload_tables;
	// of this many types): not asked of every type at every pass
	float farthest_draw_distance;
	int farthest_draw_type_count;
	// The camera's view distance (camera.h): none drawn for it past this,
	// across the ground from the center (0: no limit); the shadows' passes
	// as before (what stands beyond may shade what is seen)
	float view_distance_meters;
	float view_center_x;
	float view_center_z;
	int next_group;                // the next layout gets this group number
	// The instances by id (objects_find_id): open addressing, index + 1 per
	// slot (0: empty); made again after instances went (they move)
	int *id_slots;
	int id_slot_capacity;
	int id_slot_used;              // slots taken (an id changed leaves its old slot behind)
	bool id_slots_stale;
	uint32_t id_random;            // where new ids come from
	// Counts every change to the instance list (adds, removals, sorting),
	// so the physics knows when its object indices are stale
	uint32_t generation;
	// Per model: whether any object on the map may show it (its type's
	// model, damaged or destroyed); the draws of the others are skipped
	// (made again when generation moves)
	uint8_t *model_used;
	int model_used_capacity;
	uint32_t model_used_generation;
	bool model_used_valid;
	// Per pass (the camera, the near shadow map): the models of the objects
	// in the grid cells found in view (find_cells), a narrower model_used;
	// the far shadow map has none (everything in view there)
	uint8_t *model_in_view[OBJECTS_PASSES];
	int model_in_view_capacity[OBJECTS_PASSES];
	bool model_in_view_valid[OBJECTS_PASSES];
	// Counts the times the GPU's tables were let go (objects_shadow_still_serial)
	uint32_t tables_serial;

	gpu_pipeline_t *pipeline;            // opaque materials, back faces culled
	gpu_pipeline_t *alpha_pipeline;      // alpha tested, two sided
	gpu_pipeline_t *alpha_culled_pipeline; // alpha tested, one sided (a building's details: its windows, seen from inside, were drawn for nothing)
	gpu_pipeline_t *shadow_pipeline;
	gpu_pipeline_t *shadow_alpha_pipeline;
	// The plants' (object_format.h, OBJECT_FILE_PLANT: plant.vert, plant.frag)
	gpu_pipeline_t *plant_pipeline;
	gpu_pipeline_t *plant_alpha_pipeline;
	gpu_pipeline_t *plant_shadow_pipeline;
	// The plants' depth alone, cut out and not lit (plant_depth.frag; what
	// their lighting costs, OBJECTS_SKIP_PLANT_LIGHT): [0] the bark's, [1]
	// the cut out leaves'. NULL: not made
	gpu_pipeline_t *plant_depth_pipelines[2];
	gpu_pipeline_t *plant_leaves_lit_pipeline;  // after the leaves' depth: lit where they are the nearest (plant_leaves_lit.frag)
	gpu_pipeline_t *plant_far_pipeline;         // the far foliage's triangles and the far wood (object_model.h, leaf_triangles, far_wood; plant_far.frag)
	// The props' (triplanar or weathered materials, object_format.h:
	// prop.vert, prop.frag); their shadows are the others'
	// (all of these: the vertices packed, the materials by the texture table)
	gpu_pipeline_t *prop_pipeline;
	gpu_pipeline_t *rock_pipeline;      // stone's (prop.vert, rock.frag); NULL: drawn as the other props
	// No water near the eye this frame, the world says before the camera's
	// draw (world_render.c, from the water looked for in view): the shells
	// of the moss under water are not drawn at all. They went through
	// every prop in view, a draw a layer, each vertex put out of view by
	// the shader where it was far: millions of vertices for nothing
	bool no_water_near;
	// The models whose moss's shells are drawn this frame (1; find_shell_models,
	// before the camera's draw): those with an object within the shells'
	// reach of the camera's eye that stands where there is water. The
	// others' are not drawn at all
	uint8_t *shell_models;
	int shell_model_capacity;
	int shell_model_count;             // how many of them this frame
	vec3_t camera_eye;                 // the camera's eye as objects_prepare last had it
	gpu_pipeline_t *building_pipeline;  // the buildings' aged materials' (building.vert, building.frag); NULL: drawn as the others
	gpu_pipeline_t *prop_shell_pipeline;   // the moss under water's shells (prop_shell_packed.vert, prop_shell.frag; NULL: none)
	// How much snow lies on things now (0..1): the bark, the branches' sag,
	// the props and the models (main.c: from the snowfall, as on the ground)
	float snow_amount;
	// What objects_update_hidden last told the types' table by (it is asked
	// every frame): nothing walked while these stand
	bool hidden_known;
	int hidden_type_count;
	uint32_t hidden_table_generation;
	uint32_t type_table_generation;   // counts the types' tables made (type_table)
	float *type_table;             // the GPU's per type table, kept (type_buffer: 4 floats a type)
	float *model_table;            // and its per model one (objects_cull.comp's models), kept for objects_instance_level
	int model_table_count;
	bool pbr_shading;                             // render.pbr_shading, for the frame being drawn
	int drawn_instance_count;      // last frame
	// The camera's objects held as they were last culled (the console's
	// objects_hold, the stutter hunt): no cells found, nothing sent, the
	// GPU draws from the instances and arguments it has. Only with the
	// camera and the objects left alone: what moves or comes is not seen
	bool cull_held;
	bool camera_cull_made;         // the camera's pass was culled, its buffers hold what to draw
	int camera_cull_bound;         // ... and how many it may draw at most
	int draw_call_count;           // last frame
	int shadow_draw_call_count;    // the shadow maps', all of the frame before's (what is counted now: shadow_draw_calls_counted)
	int shadow_draw_calls_counted;
	// One object can be highlighted (picking, selection): its index, valid
	// while the instance list does not change (generation)
	// The ray's cells: stamped with ray_stamp when looked at (each once a ray)
	uint32_t *ray_cell_stamps;
	uint32_t ray_stamp;
	bool highlight_valid;
	int highlight_instance;
	uint32_t highlight_generation;
	float highlight_color[3];
	float highlight_uniform[4];     // color and time, as the shaders get it
	// The wind in the plants (object.vert): per model its sway and flutter
	// (from its type), and the wind's uniforms for the frame
	float *model_wind;
	int model_wind_count;
	float wind_uniform[8];
	float look[8];                     // the buildings' look (settings: roof_*, wood_dulled), for prop_body.glsl
	// The modules on the map (object_modules.c): each module's index, then
	// its parts' (as module_entries says where each starts), made again
	// when generation moves
	int *module_entries;               // per module: its first index in module_indices
	int *module_indices;               // the module's index, then its parts', for each module in turn
	int module_count;
	int module_capacity;
	int module_index_capacity;
	uint32_t module_generation;
	bool module_list_valid;
	// The fires burning (burning.h fills them each frame): per slot, the
	// object's placement and its fire's front, for object.frag
	float burn_uniforms[OBJECTS_BURN_SLOTS * OBJECTS_BURN_FLOATS];
} objects_t;

// What a ray from the eye goes through: the object, how far along the ray
// (meters) and where
typedef struct
{
	int instance;
	float distance;
	vec3_t point;
} object_ray_hit_t;

typedef enum
{
	OBJECTS_RAY_INTERACTIVE = 0,   // only what the game can do something with (OBJECT_STATE_INTERACTIVE)
	OBJECTS_RAY_ALL                // everything, grass too (the editor, debugging)
} objects_ray_mode_t;

// The objects the ray (direction normalized) goes through before
// maximum_distance, nearest first: a ball around each first, then its box,
// then its triangles (a tree's crown counts, the air around it not). Only
// the grid cells along the ray (and their neighbours, for big objects
// reaching over) are looked at, and the loose objects. Returns the number
// of hits written (at most maximum_hits)
int objects_raycast(objects_t *objects, vec3_t origin, vec3_t direction, float maximum_distance, objects_ray_mode_t mode,
	object_ray_hit_t *hits, int maximum_hits);

// What the camera's culling draws an object as, seen from eye: its level
// of detail (0 the finest; objects_cull.comp's rule, worked out here for
// the one), or its impostor (*impostor_out); its mesh's triangles at that
// level and at the finest, how many levels its model has (1: no coarser
// ones). -1: no such object, or nothing known of its model yet
int objects_instance_level(const objects_t *objects, int instance, vec3_t eye, bool *impostor_out, int *triangles_out, int *finest_triangles_out,
	int *levels_out);

// Highlights one object (-1: none) in a color (sRGB, 0..1); valid until the
// instance list changes
void objects_set_highlight(objects_t *objects, int instance, const float color[3]);

// Loads the shaders, data/objects.ini and every model it names. The
// terrain sets the size of the grid.
bool objects_create(objects_t *objects, const terrain_t *terrain, const settings_t *settings);
void objects_destroy(objects_t *objects);

// Models and textures written on disk since they were loaded (the
// converter or potop_tree run while the game is open) are loaded again and
// drawn from now on, wherever they stand. Their collision shapes stay as
// they were until the game starts again. True if anything changed. Every
// file's time is looked at: a few milliseconds, so only when asked for
// (the console's "reload"), not on its own while the game runs
bool objects_reload_changed(objects_t *objects);

// A model made while the game runs (object_model_make) on one of the
// procedural types (object_types.h): the type whose model is named key,
// made now from the vertices if there is none yet (vertices NULL: only
// looked for). Placed as any type is (objects_add), drawn as any object.
// -1 if none is free or the GPU refused.
int objects_procedural_type(objects_t *objects, const char *key, const float *vertices, const float *tangents, uint32_t vertex_count,
	const uint16_t *indices, uint32_t index_count, const object_material_t *material);

// A map of another size: the grid is made anew for it and every object
// removed. Returns false if memory ran out.
bool objects_resize_map(objects_t *objects, const terrain_t *terrain);

// The game can do something with it, or not (OBJECT_STATE_INTERACTIVE);
// false if there is no such object
bool objects_set_interactive(objects_t *objects, uint32_t id, bool interactive);
// Its emissive groups (object_format.h, OBJECT_FILE_EMISSIVE_GROUPS: a
// house's windows, a panel's lamps), by its index in objects->instances:
// how many (0: none), one's description (group 1 .. the count; NULL: none
// such), lit or put out (group 0: all of them; false: no such group), and
// whether it is lit now
// Its places for the creatures and people (object_format.h, OBJECT_FILE_SPOTS):
// how many; one as it stands in the world (position, the way one faces
// there round Y, an area's half sizes along its own turned x and z, the
// spots it leads to); NULL if there is no such one
int objects_spot_count(const objects_t *objects, int instance_index);
const object_file_spot_t *objects_spot_world(const objects_t *objects, int instance_index, int spot, float position_out[3], float *yaw_radians_out,
	float extents_out[2]);
int objects_emissive_group_count(const objects_t *objects, int instance_index);
const object_file_emissive_group_t *objects_emissive_group(const objects_t *objects, int instance_index, int group);
bool objects_set_emissive(objects_t *objects, int instance_index, int group, bool lit);
// A building's part (a breakable building's door or window: wrecks.c) with
// all its glow put out, or lit again: its emissive groups' words all set
// (the buildings' vertex shader moves its texture WRECK_MESH_UNLIT across,
// which prop_body.glsl takes for no glow)
void objects_put_out(objects_t *objects, int instance_index, bool out);
bool objects_emissive_lit(const objects_t *objects, int instance_index, int group);
// The houses' windows lit by the hour, on their own (objects_t.windows_by_hour):
// from dusk on most, each its own time; put out one by one late in the
// evening, a few from before dawn; by day all lit (the day drowns them).
// Called every frame, does something only when the minute changes
void objects_light_windows(objects_t *objects, double hour, float night_amount);
// Whose it is (an actor's game number; 0: no one's); false if there is no
// such object
bool objects_set_owner(objects_t *objects, uint32_t id, uint32_t owner);
// No object is interactive any more
void objects_clear_interactive(objects_t *objects);

// The instance with that id (its index now), -1 if there is none
int objects_find_id(objects_t *objects, uint32_t id);

// An object gone (OBJECT_STATE_DEAD: see there), or those flagged (remove:
// one byte per instance; a module's parts with their module), or those of
// a group; how many
void objects_kill(objects_t *objects, int index);
int objects_kill_flagged(objects_t *objects, const uint8_t *remove);
int objects_kill_group(objects_t *objects, int group);
// The dead taken out of the list for good (a map saved): a sort follows
int objects_compact_dead(objects_t *objects);
// An object turned into another type where it stands, its id and the rest
// kept (picked out, grown again): false if there is no such type
bool objects_retype(objects_t *objects, int index, int type);
// The changes from serial on (those since the last sort): a pointer to the
// first, how many (*count_out); the serial to go on from next time
// (*next_out). NULL, 0 and the serial of the first if the list was sorted
// since (generation changed: go through it all)
const object_change_t *objects_changes_since(const objects_t *objects, uint32_t serial, int *count_out, uint32_t *next_out);

// Each instance within radius of (x, z) (its middle), visited (index; the
// visit says false to stop): by the grid's cells round the circle and the
// loose objects after them, all of them only while the grid is not sorted.
// Not a pass over every object (millions on a big map)
typedef bool (*objects_visit_t)(const objects_t *objects, int index, void *user);
void objects_visit_circle(const objects_t *objects, float x, float z, float radius, objects_visit_t visit, void *user);
// Gives an instance another id (a loaded map's); false if another has it
// (or it is 0)
bool objects_set_id(objects_t *objects, int index, uint32_t id);

// Loads a type's models if they are not yet (objects_add and objects_retype
// do; anyone who reads a model's size before the first object of it is
// there asks first). False: it has none, or its file does not load
bool objects_need_type(objects_t *objects, int type);

// Adds an object standing on the terrain (with a new id); returns false
// if the type has no model or memory ran out
bool objects_add(objects_t *objects, const terrain_t *terrain, int type, float x, float z, float yaw_radians, float scale, int group);

// The same, lifted above the ground (a crystal ball on its stand)
bool objects_add_lifted(objects_t *objects, const terrain_t *terrain, int type, float x, float z, float yaw_radians, float scale,
	int group, float lift_meters);

// A new group number for the objects of one layout
int objects_new_group(objects_t *objects);

// Removes the objects of a group; returns how many
int objects_remove_group(objects_t *objects, int group);

// The group of the grouped object nearest to (x, z) within radius, 0 if none
int objects_nearest_group(const objects_t *objects, float x, float z, float radius);

// A circle to clear of vegetation
typedef struct
{
	float x;
	float z;
	float radius;
} objects_clear_circle_t;

// Removes the vegetation (types the map is populated with, not belonging
// to a group) touching any of the circles: within its radius plus half the
// plant's own reach, so no tree crown grows through a roof
int objects_clear_vegetation(objects_t *objects, const objects_clear_circle_t *circles, int circle_count);

// What is hidden (objects_set_category_hidden), told to the types' table;
// the GPU's copy follows, and the shadows when it changed
void objects_update_hidden(objects_t *objects);
// A category's objects hidden (none of them drawn,
// nor their shadows; they stay, and their bodies) or shown again
void objects_set_category_hidden(objects_t *objects, int category, bool hidden);
// The turning ones (a type's spin: a windmill's sails) turned to where
// the clock says: their slots go up again, the near map's moving layer
// follows them. Once a frame, before the shadows
void objects_update_spin(objects_t *objects, double seconds);
// An object moved without the physics (turning, a module's part: a door, a
// windmill's sails): the box it is drawn within whichever way it is turned
// kept for the near map's moving layer (too many: the whole layer again)
void objects_note_moved(objects_t *objects, int k);
// An object put somewhere else by hand (the editor): told as one replaced, so
// its body is made again where it is now (physics)
void objects_note_replaced(objects_t *objects, int k);
// The boxes kept marked on the near map (shadow_map_mark_moving), and let go
void objects_mark_moved_shadows(objects_t *objects, shadow_map_t *shadow);
// For the rays (a trial): the objects within reach_meters of the eye, each
// as an instance of its model's bottom structure (made here, a few a
// call: more_to_make tells that some are still to be), numbered by its
// model. Returns how many; the array is the objects' own, with room for
// one more after the last (the caller's ground).
// objects_ray_parts_refresh: each frame the rays are on, the parts'
// records brought up to date on the card (objects_t.ray_part_buffer: what
// a shader that asks of the cut out parts' triangles reads, NULL until
// there is one). objects_ray_release: the structures let go
#define OBJECTS_RAY_PARTS_A_MODEL 16
int objects_ray_instances(objects_t *objects, vec3_t eye, float reach_meters, gpu_ray_instance_t **instances_out, bool *more_to_make);
void objects_ray_parts_refresh(objects_t *objects);
void objects_ray_release(objects_t *objects);
// A body the physics moved (object k, at its new place; place_before:
// where its shadow was last drawn): marked as objects_note_moved's are, a
// box round both places, so that the moving layer is drawn again only
// round it (the whole layer if they are too many)
void objects_note_body_moved(objects_t *objects, int k, const float place_before[3]);
// What moved, against the near shadow map, before its moving layer is
// decided on: the marked boxes that are off the map forgotten
// (marked_shadows tells whether any is left), and those farther from the
// eye than most_meters with them (too far for the layer to be drawn
// again for them alone)
void objects_moved_shadows_on_map(objects_t *objects, const shadow_map_t *shadow, float eye_x, float eye_z, float most_meters);

// Modules (module_format.h, object_modules.c). Placing a module's type
// places its parts with it (objects_add); removing any of it removes all of
// it. Once a frame its moving parts follow its state; seconds since the
// last frame (0: paused)
void objects_update_modules(objects_t *objects, float seconds);
// Sends module (an instance's id) towards the state named (or numbered,
// for state_name NULL); false if it is not a module or has no such state
bool objects_set_module_state(objects_t *objects, uint32_t id, const char *state_name, int state);
// The module's file and the state it is in (-1: id is not a module;
// going_to: the one it goes to, the same once there)
const module_file_t *objects_module_of(const objects_t *objects, int instance_index);
int objects_module_state(objects_t *objects, uint32_t id, int *going_to);
// The module nearest (x, z) within radius (an instance index, -1: none)
int objects_nearest_module(const objects_t *objects, float x, float z, float radius);

// Doors (a module's parts flagged MODULE_PART_DOOR: a farm's doors and
// gates), each closed or open on its own, by its module's id and its part
// number. Set: it swings there (its state's seconds; turned back on the
// way, back from where it got); false if there is no such door
bool objects_set_door(objects_t *objects, uint32_t module_id, int door_part, bool open);
// 1 open (or opening), 0 closed (or closing), -1 no such door
int objects_door(objects_t *objects, uint32_t module_id, int door_part);
// A module's door by its part's name ("door1"); -1 if none
int objects_door_find(objects_t *objects, uint32_t module_id, const char *name);
typedef struct
{
	float hinge[3];                // its hinges' foot (world)
	float along[3];                // from the hinges across the leaf, shut (horizontal, unit)
	float swing[3];                // the side it swings open to (horizontal, unit)
	float width;                   // the leaf's, meters
	float height;
	bool open;                     // open or opening
	bool moving;                   // swinging now
	bool passage;                  // a way through when open (not a door drawn on a wall)
} objects_door_info_t;

// Where a door is and how it swings; false if there is no such door
bool objects_door_info(objects_t *objects, uint32_t module_id, int door_part, objects_door_info_t *info_out);
// Every door on the map (its module's id, its part), at most maximum; how many
int objects_door_list(objects_t *objects, uint32_t *module_ids_out, int *door_parts_out, int maximum);
// The nearest door along a ray (its model's bounds as it stands now),
// within maximum_distance: its module's id, its part, how far; false if none
bool objects_door_at(objects_t *objects, vec3_t origin, vec3_t direction, float maximum_distance, uint32_t *module_id_out, int *door_part_out,
	float *distance_out);
// (objects.c's: the parts placed after a module's body was added, at the
// end of the list; a removal grown to whole modules; parts put back on
// their module's ground)
void object_modules_place_parts(objects_t *objects, const terrain_t *terrain, int module_index);
void object_modules_widen_removal(objects_t *objects, uint8_t *remove);
void object_modules_renumber(objects_t *objects, uint32_t old_id, uint32_t new_id);

// A random size and turn for a new object of the type
void objects_random_placement(const objects_t *objects, int type, float random_a, float random_b, float *yaw_out, float *scale_out);

// Removes every object within the radius (of the category, or of any with
// category -1); returns how many
int objects_remove_in_radius(objects_t *objects, float x, float z, float radius, int category);

// Removes every object of the categories flagged (one per category of the
// types', true: remove) within the radius of (x, z), or over the whole map
// with a radius under 0; returns how many
int objects_remove_categories(objects_t *objects, float x, float z, float radius, const bool *categories);

// Removes the objects flagged (one byte per object, non-zero: remove),
// keeping the order of the rest; returns how many
int objects_remove_flagged(objects_t *objects, const uint8_t *remove);

// Removes the object nearest to (x, z) if it is within radius
bool objects_remove_nearest(objects_t *objects, float x, float z, float radius);

// Removes all objects (with only_spawned, only the vegetation: objects of
// types the map is populated with that belong to no layout)
void objects_clear(objects_t *objects, bool only_spawned);
// Removes the vegetation (as objects_clear's only_spawned) of the categories
// whose bits are set in category_mask
void objects_clear_spawned(objects_t *objects, uint32_t category_mask);

// Sorts the objects into the grid if anything was added or removed
void objects_sort(objects_t *objects);

// Where the object's origin is drawn
static inline float objects_instance_base_y(const object_instance_t *instance)
{
	return (instance->state & OBJECT_STATE_FREE) ? instance->y : instance->ground_height + instance->lift_meters;
}

// The model the object is drawn with (its damaged or destroyed look); -1:
// not drawn (destroyed without a model for it)
int objects_instance_model(const objects_t *objects, const object_instance_t *instance);
// A plant type's material for a mesh drawn elsewhere with the plants'
// shaders (a breakable tree's own mesh: wreck_looks.c, plant.vert's
// WRECK_SKIN): its blocks pushed and its pictures bound as for the
// camera's plants (camera) or a shadow map's; its foliage (cut_out) or its
// wood (the bark, else the first not cut out); false if the type is no
// plant or has no such material
bool objects_bind_plant_material(const objects_t *objects, gpu_render_pass_t *pass, int type, bool cut_out, bool camera);
// That material's picture (NULL: none)
gpu_texture_t *objects_plant_material_texture(objects_t *objects, int type, bool cut_out);

// Recomputes the drawn rotation of an object that is not free: its yaw,
// tipped over by its flatten amount
void objects_update_rotation(object_instance_t *instance);

// A placed object starts moving with the physics (or stops): moves it out
// of the grid (or back into it)
void objects_set_free(objects_t *objects, int instance_index, bool free);
// A loose object's body woke or fell asleep (OBJECT_STATE_AWAKE): those
// who go by where things stand are told (OBJECT_CHANGE_STIRRED)
void objects_set_awake(objects_t *objects, int instance_index, bool awake);

// Moves objects standing on changed terrain (chunks with objects_dirty) to
// the new ground height, OBJECTS_FOLLOW_BUDGET of them a frame
void objects_follow_terrain(objects_t *objects, terrain_t *terrain);

// The object's look or place changed (outside objects.c: the physics laying
// it down, damaging it): its GPU slot goes up again before the next draw
void objects_touch(objects_t *objects, int instance_index);
// A free object's slot goes up every frame, moved or not, unless whoever
// moves it says here that it calls objects_touch itself each time it does
// (a broken building's pieces: thousands, nearly all lying still)
void objects_set_owner_touches(objects_t *objects, int instance_index, bool owner_touches);

// Puts one object back on the ground under it (after the ground changed)
void objects_refresh_ground(objects_t *objects, const terrain_t *terrain, int instance_index);

// Lifts floating objects to the water surface (once per frame); keeps the
// water for the camera's pass (its dry cells)
void objects_follow_water(objects_t *objects, const terrain_t *terrain, const water_t *water);

// Finds what the camera sees and uploads it, before the scene's pass
// begins (objects_draw draws it). In three steps, always one after the
// other, each waiting on the card for the one before: work of others may go
// beside a step (gpu_side_by_side). False: nothing begun, nothing waited for
// (none, hidden, or the cull held); the other two then do nothing
bool objects_prepare(objects_t *objects, const camera_t *camera);
void objects_prepare_offsets(objects_t *objects);
void objects_prepare_finish(objects_t *objects);
// Makes (or lets go of) the models' impostors when they changed: outside
// the frames (between gpu_end_frame and the next gpu_begin_frame)
void objects_update_impostors(objects_t *objects);

// The editor's pictures of the models, a few a frame once thumbnails_wanted
// (between frames: baking waits for the GPU)
void objects_update_thumbnails(objects_t *objects);

// Draws what objects_prepare found, in the scene's pass (its scene block
// already pushed). variation_texture is the terrain's noise texture, used
// for the cloud shadows.
void objects_draw(objects_t *objects, gpu_render_pass_t *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, gpu_texture_t *variation_texture, float time_seconds);

// The same for the big water's mirror (water_mirror.h): what the mirrored
// camera sees chosen (after objects_prepare, before the mirror's pass;
// detail: the mirror's picture's size over the scene's; impostors_only:
// whatever has an impostor as it, however near), then drawn into
// its pass with the camera's pipelines; the camera's own stays prepared.
// No occlusion culling, no highlight, no moss shells. Returns whether
// there is anything to draw, and the draw calls made
bool objects_prepare_mirror(objects_t *objects, const camera_t *mirrored, float detail, bool impostors_only);
int objects_draw_mirror(objects_t *objects, gpu_render_pass_t *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, gpu_texture_t *variation_texture, float time_seconds);

// The same for a shadow map: prepared before shadow_map_begin, rendered
// in its pass. Without a camera: the far map, every object that casts
// shadows there. With one: the near map, culled to what the map sees and
// to the objects the camera draws.
void objects_prepare_shadow(objects_t *objects, const shadow_map_t *shadow, const camera_t *camera);
// Which objects a near shadow pass draws: all, the ones standing still
// (the near map's still layer), or only the loose ones (its moving layer:
// falling, floating, thrown)
typedef enum
{
	OBJECTS_SHADOW_ALL = 0,
	OBJECTS_SHADOW_STILL,
	OBJECTS_SHADOW_LOOSE
} objects_shadow_layer_t;
void objects_prepare_shadow_layer(objects_t *objects, const shadow_map_t *shadow, const camera_t *camera, objects_shadow_layer_t layer);
void objects_render_shadow(objects_t *objects, gpu_render_pass_t *pass);
// The near map's still layer drawn over several frames. Prepared once
// (what is in the map's view chosen into buffers of its own, kept until
// the next time; false: not now, the GPU's tables were just made: ask
// again the next frame); then, a frame at a time, the draws from first on, count
// of them: returns how many there are in all (first + count at least
// that: all drawn). Those are all but the plants: a plant's draw is all
// of its kind there, and what costs is the map's texels their leaves
// cover, so objects_render_shadow_still_plants draws them all (returns
// how many draws) and the caller sets the pass's scissor to a strip of
// the map a time, until all of it is covered. objects_shadow_still_serial changes when what was
// prepared can no longer be drawn (the models' tables made again): begin
// again
bool objects_prepare_shadow_still(objects_t *objects, const shadow_map_t *shadow, const camera_t *camera);
int objects_render_shadow_still(objects_t *objects, gpu_render_pass_t *pass, int first, int count);
// The far shadow map's, a part a frame too: objects_prepare_shadow_far
// tells what is in it once (as objects_prepare_shadow with no camera;
// false: not this frame); objects_render_shadow_far draws the draws from
// first on, count of them (the plants' impostors a draw a model), and
// returns how many there are in all. The far pass's lists stay as they
// were told until it is prepared again; the objects' tables made again
// meanwhile (objects_shadow_still_serial): from the start
bool objects_prepare_shadow_far(objects_t *objects, const shadow_map_t *shadow);
int objects_render_shadow_far(objects_t *objects, gpu_render_pass_t *pass, int first, int count);
int objects_render_shadow_still_plants(objects_t *objects, gpu_render_pass_t *pass);
uint32_t objects_shadow_still_serial(const objects_t *objects);
// The far map's objects for the sky's occlusion (sky_occlusion.h): only
// those at least least_height meters tall (a fern does not shade itself)
void objects_prepare_sky_occlusion(objects_t *objects, const shadow_map_t *shadow, float least_height);
// The occlusion culling seen (objects_t.occlusion_shown), over the scene
// drawn: the boxes the camera's culling hid, the pyramid's texels it read
// for them, and with occlusion_depth_shown the pyramid's level 0 (near
// and far: the camera's, for its depth made linear)
void objects_draw_occlusion_debug(objects_t *objects, gpu_render_pass_t *pass, float near_distance, float far_distance, uint32_t scene_width,
	uint32_t scene_height);

// The models' textures brought to what is drawn near (object_model.h's
// streaming): every frame, outside one. Each model's textures are wanted by
// how far its nearest object in view is (whole within texture_full_meters,
// a level less each doubling; farther for the rocks whose far levels of
// detail have less of the texture a meter), whole while a picture of it waits to be
// baked; one texture at a time is changed, and every model pointed at the
// new one
void objects_stream_textures(objects_t *objects);
// Every texture brought to what is wanted now, the call waiting for it (the
// loading screen; between frames)
void objects_textures_now(objects_t *objects);
// The models in view and how near each is, walked at the next frame, not
// some frames later
void objects_look_again(objects_t *objects);
// Which trees stand in a wood, and on which of their sides others do
// (object_instance_t.wood_sides): the whole list gone through twice, once a
// map's objects are all there (loaded, planted, grown again)
void objects_find_woods(objects_t *objects);
// Every object of a type drawn at one level however far it is
// (object_type_t.forced_level; 0: by the rules again). Goes for every type
// that shares its model
void objects_force_level(objects_t *objects, int type_index, int forced_level);
// Who holds the textures' large levels on the GPU, to the log: the
// megabytes for each reason, and the largest ones with the model that asks
// for each (the console's textures)
void objects_log_textures(const objects_t *objects);

#endif
