// Physics: the objects as rigid bodies (Box3D), pushed around by the water.
//
// Box3D knows nothing about our water. The water acts on bodies as forces,
// computed here every simulation step from the water grid:
//   - buoyancy (Archimedes): each body has a few sample points spread over
//     its shape, each standing for a share of the volume the body displaces
//     (its mass over its density). A point under the surface pushes up with
//     the weight of the water its share displaces, at that point, so long
//     things roll and tilt the way they float;
//   - drag: the water flowing past a point pushes it along, with the square
//     of the speed between the water and the point.
// What floats and what sinks follows from the density alone.
//
// Which objects become bodies is up to objects.ini (physics = static or
// body, see object_types.h). Bodies are made for the objects on the map and
// follow the object list: objects added or removed get or lose their body.
// Anchored objects (trees) are static bodies until the water or a hit
// pulls harder than their anchor; then they come loose, tip over if they
// are trees, and drift. Loose objects that stop moving go to sleep and cost
// next to nothing; a hit or flowing water wakes them again. A loose object
// is drawn where its body is (see OBJECT_STATE_FREE in objects.h); one that
// leaves the map is removed.
//
// Static objects that block water (houses, stone walls) are written into the
// water simulation as walls (water_t.obstacle_centimeters).
//
// Breakable objects (damage_newtons) take damage from the water and from
// hits: intact, damaged, destroyed, each with its own model if objects.ini
// names one, throwing out debris when destroyed.
//
// Objects with physics = flood have no body: water flowing fast enough lays
// them down in its direction (or tears them out); they stand up again once
// it is gone.
//
// The ground is a set of Box3D height fields, one per terrain chunk, made
// only where bodies move (most of a big map never needs one). Tools and
// stamps redo them at once; erosion only once it has changed the ground
// noticeably (terrain_resync_meters), checked now and then.

#ifndef PHYSICS_H
#define PHYSICS_H

#include <stdbool.h>
#include <stdint.h>

#include "box3d/box3d.h"
#include "objects.h"
#include "settings.h"
#include "terrain.h"
#include "water.h"

#define PHYSICS_SAMPLES_MAX 27

// Collision data of an object type, made the first time a body needs it
typedef struct
{
	bool built;
	// Asked of the step's thread (physics.c's want_type): built there
	// before the step, the bodies that wait for it made the step after
	bool wanted;
	bool usable;                   // false: no model or no shape could be made
	object_shape_t shape;          // never OBJECT_SHAPE_AUTO
	b3HullData *hull;              // at size 1, in model space
	b3MeshData *mesh;
	// The model's triangles, for its body while it stands (static and
	// anchored ones: a house's walls, a tree with its branches); made the
	// first time one needs it. Once torn loose it moves with the shape above
	b3MeshData *standing_mesh;
	bool standing_mesh_tried;
	b3Capsule capsule;
	b3Sphere sphere;
	float volume;                  // of the shape, at size 1
	float sample_points[PHYSICS_SAMPLES_MAX][3];
	int sample_count;
	float sample_height;           // vertical reach of one sample point
	// A small one (largest_extent times its size under the settings'
	// small_body_meters) is pushed by the water at one point only: its
	// middle, its whole height
	float center_point[3];
	float whole_height;
	float largest_extent;
	float top;                     // highest point of the model (for tipping trees over)
	float bottom;
	float footprint_half_width_x;  // the model's box, for the water walls
	float footprint_half_width_z;
	float footprint_center_x;
	float footprint_center_z;
	float height;
} physics_type_t;

typedef enum
{
	PHYSICS_BODY_STATIC = 0,       // never moves
	PHYSICS_BODY_ANCHORED,         // static until torn loose
	PHYSICS_BODY_DYNAMIC
} physics_body_kind_t;

typedef struct
{
	bool used;
	b3BodyId id;
	int instance;                  // its object (index into objects_t.instances)
	float x;                       // where it is (the object's position, kept here too)
	float z;
	uint32_t mark;                 // for finding bodies whose object is gone
	physics_body_kind_t kind;
	float displaced_volume;        // cubic meters under water when fully submerged
	float mass;
	float anchor_newtons;
	float damage_newtons;
	double damage_ready_seconds;   // one step of damage at a time: none again before this (physics_t.clock_seconds)
	// Pulled out of the ground again and again (the water pressing it back
	// in): how many times lately, and until when that counts
	int rescues;
	double rescue_until_seconds;
	// Its place in the lists the water's push goes through (not every body
	// every step): the loose ones' list (bucket -1), the anchored or
	// breakable ones' bucket of their ground tile (0..), none (-2: static
	// and unbreakable, the water does nothing to it)
	int list_bucket;
	int list_previous;
	int list_next;
	uint32_t visit_stamp;          // looked at by the water's push this step already (physics_t.visit_stamp)
	float scale;
	bool awake;                    // as far as the move events tell
	// Woken by the water's flow: where it lay and how fast the water was;
	// asleep again where it lay, it is stuck (wedged, in a hollow), and
	// only a flow a good deal faster than stuck_flow wakes it again (0:
	// not stuck). Else it was woken every step, never moving
	float woken_at[3];
	float woken_flow;              // 0: not woken by the flow
	float stuck_flow;
	bool in_ice;                   // under the ice that bears when it came: held in it (disabled) until it goes
	// Where the last two steps left it (x, y, z, then the rotation x, y, z,
	// w): its object is drawn in between (see physics_interpolate)
	float pose_previous[7];
	float pose_current[7];
	bool pose_known;
	// Where it was when its shadow was last asked to be drawn again: a
	// body awake but lying still (a boulder in the water, pushed and
	// going nowhere) does not ask again until it has gone or turned a
	// little from there
	float shadow_pose[7];
	// What the water did to it the last time it was looked at (for the
	// inspector)
	float water_submerged;         // fraction under water
	float water_buoyancy_newtons;
	float water_drag_newtons;      // horizontal
	float water_flow_meters_per_second; // fastest flow at its points
} physics_body_t;

typedef struct
{
	b3HeightFieldData *field;
	b3ShapeId shape;
	bool exists;
	// Asked of the step's thread, with the heights it is to have
	// (physics.c's pending tiles): made, or made again, before the step
	bool queued;
} physics_tile_t;

struct wrecks_s;

typedef struct physics_s
{
	bool created;
	b3WorldId world;
	// The breakable buildings in the world (wrecks.h; NULL: none): told
	// round each step of it, their bodies none of the physics' own
	struct wrecks_s *wrecks;
	// What stopped or pushed the walker in its last move (the debug window)
	int walker_planes_kept;        // planes that pushed it
	int walker_planes_skipped;     // planes let be (level, or leaning at head height)
	float walker_push_x;           // how far they pushed it, all told (meters)
	float walker_push_z;
	float walker_worst_normal[3];  // the plane that pushed most: its normal (as box3d gave it)
	float walker_worst_height;     //   and the point touched, over the feet
	float walker_worst_depth;      //   and how deep it was in
	b3BodyId ground;               // the static body all ground tiles hang on
	// While the world is busy (physics_busy: a step running; for now only
	// pretended, physics_pretend_busy) it is not asked anything. The
	// walker then goes by what was asked for it as the step began: the
	// planes round where it stood, with a capsule wider by walker_margin
	// (how far it may get meanwhile: its speed, how long the world is
	// usually busy), each taken for a flat wall from there on; and what is
	// under anyone's feet by what was last found near there (ground_cache:
	// every answer kept by where it was asked, and those round the walker
	// asked ahead)
	uint64_t busy_until;           // SDL_GetPerformanceCounter's: busy before this
	float pretend_busy_milliseconds; // after each step, so long (0: never busy)
	float busy_seconds_usual;      // how long it is busy, lately
	float walker_at[3];            // the walker as last told (physics_push_with_walker): x, feet, z
	float walker_speed;
	float walker_step_meters;
	bool walker_known;
	b3PlaneResult *walker_planes;       // as Box3D gave them, from walker_planes_at with the wider capsule
	int walker_plane_count;
	float walker_planes_at[3];
	float walker_margin;
	struct physics_ground_answer_t *ground_cache;
	int walker_moves_from_cache;   // since the last step (the debug window)

	// Ground tiles, one per terrain chunk
	physics_tile_t *tiles;
	int tiles_per_side;
	float tile_meters;
	float minimum_height;          // quantization range of the height fields
	float maximum_height;
	// The ice that bears (water_t.iced): the ground tiles are its surface
	// where there is water, and the water pushes nothing
	const water_t *ice_water;
	int tile_count_made;
	float terrain_check_timer;
	int resync_cursor;                 // the erosion's check goes on from this tile (it does a few a step)
	bool resync_unfinished;            // tiles left to check: the next step goes on with them

	physics_type_t *types;         // one per object type
	int type_count;

	physics_body_t *bodies;
	int body_capacity;
	int body_count;                // in use
	int *free_slots;
	int free_slot_count;

	uint32_t synced_generation;    // objects_t.generation at the last sync
	uint32_t mark;
	bool needs_full_sync;
	// Bodies are made near the focus (physics_set_focus) at once, the rest
	// a few milliseconds a step (a loaded map's thousands of them would
	// hold one frame up for long): how many so far, since when
	float focus_x;
	float focus_z;
	bool focus_set;
	int staggered_made;
	uint64_t staggered_start;
	// Bodies still to make after a sync ran out of time: gone on with a
	// slice of the objects a step (bodies_cursor: the next one), not a
	// pass over every object every step (millions on a big map)
	bool bodies_pending;
	int bodies_cursor;
	// Bodies are made a grid cell of the objects at a time (objects.h
	// OBJECTS_GRID_CELL_METERS), when something wants them there: the focus
	// near (BODIES_RANGE_METERS), the water moving in it, an actor in it
	// (physics_request_bodies); once made, a cell's stay. Per cell: 0 not
	// yet, 1 waiting in the queue, 2 made. The queue is made a little a step
	// (the next cell's objects from queue_cursor on)
	uint8_t *cell_states;
	int cell_grid_size;
	int *cell_queue;
	int queue_head;
	int queue_count;
	int queue_capacity;
	int queue_cursor;              // -1: the head cell not begun
	int worker_count;
	float contact_speed;           // (physics_settings_t's, given to the world)
	uint32_t random_state;

	// Water walls: rebuilt when the set of walls changes; the cells they
	// covered last time (to wake the water there when they go)
	uint64_t walls_hash;
	bool walls_dirty;
	int32_t *wall_rectangles;      // 4 per wall: inclusive cell rectangle
	int wall_count;
	int wall_capacity;

	// The bodies that moved in the last step: their objects are drawn
	// between where they were and where they are
	int *moved_slots;
	int moved_count;
	int moved_capacity;

	uint8_t *remove;               // per object: to be removed at the end of the step
	int remove_capacity;
	// What the game asked of the world since the last step (a push, a
	// blast on the breakable buildings, a cut...): done all together, in
	// the order asked, as the next step begins (physics.c's commands).
	// commands_done: how many times they were (one who pushed a body and
	// then reads its speed waits for this to change)
	struct physics_command_t *commands;
	int command_count;
	int command_capacity;
	uint32_t commands_done;
	float flood_timer;
	int flattened_count;           // objects laid down by the water
	float recover_timer;
	// Their ids (flattened_count of them): stood up again by going through
	// these, not every object
	uint32_t *flattened_ids;
	int flattened_capacity;
	// The bodies the water may push, listed per ground tile
	// (physics_body_t.list_bucket): the loose ones (moved to their new tile
	// as they go), the anchored and the breakable ones; the step goes through
	// the tiles where the water moves and the bodies that moved the step
	// before (awake_slots: those awake on dry land), not every loose body
	int *bucket_heads;             // tiles_per_side squared, -1: none
	int *awake_slots;
	int awake_count;
	int awake_capacity;
	uint32_t visit_stamp;
	double clock_seconds;          // the steps' time added up
	uint32_t change_serial;        // the object list's changes heard of so far (objects_changes_since)
	int *visit_slots;              // scratch: the bodies the water's push looks at this step
	int visit_capacity;
	int visit_count_this_step;

	// Statistics
	int awake_body_count;
	int dynamic_body_count;
	int static_body_count;
	// What a step's first part leaves for its last (physics.c's
	// step_prepare, step_follow): whether any object is to be removed, how
	// many objects there were, when the step began
	bool step_any_removed;
	int step_count_before;
	uint64_t step_start_counter;
	// How long the middle part took (step_world: Box3D's step, the
	// breakable buildings' hits and breaking), in
	// SDL_GetPerformanceCounter's ticks: it tells the frame's profile
	// nothing itself, the last part does for it
	uint64_t step_world_ticks;
	uint64_t step_wreck_ticks;
	bool step_on_thread;           // the step whose middle that was ran it on the thread
	// The types' collision data made on the step's thread, not where a
	// body first needs one (a house's mesh: milliseconds): types_deferred
	// while the step being prepared will run there; the types asked for
	// (copies of their type and model: the objects' arrays may move
	// meanwhile), built at the start of step_world; the objects waiting for
	// theirs (their indices, good while the objects' generation is this)
	bool types_deferred;
	struct physics_wanted_type *wanted_types;
	int wanted_type_count;
	int *waiting_instances;
	int waiting_count;
	int waiting_capacity;
	uint32_t waiting_generation;
	// The standing objects' bodies put into the world there too
	// (physics.c's pending bodies): asked while a step is prepared (the
	// object's body -3 meanwhile), made at the start of step_world, given
	// their slots and their objects at the start of step_follow
	struct physics_pending_body *pending_bodies;
	int pending_count;
	int pending_capacity;
	uint32_t pending_generation;
	// ...and the ground tiles (their heights taken from the terrain where
	// they are asked for; the height field and its body made there)
	struct physics_pending_tile *pending_tiles;
	int pending_tile_count;
	int pending_tile_capacity;
	// The middle part on a thread of its own (physics_step_start): the
	// thread waits for step_go, runs step_world with what was left for
	// it, and says it is done. step_state: 0 no step, 1 one running, 2
	// one done whose last part is still to be (physics_step_finish).
	// While it runs nothing else touches the Box3D world or the breakable
	// buildings' models (physics_busy)
	SDL_Thread *step_thread;
	SDL_Semaphore *step_go;
	SDL_AtomicInt step_state;
	SDL_AtomicInt step_quit;
	const physics_settings_t *step_settings;
	float step_seconds;
	double step_milliseconds;
	double world_step_milliseconds; // of that, Box3D's own step
	int uprooted_total;
	int removed_total;
} physics_t;

bool physics_create(physics_t *physics, const objects_t *objects, const physics_settings_t *settings);
void physics_destroy(physics_t *physics);

// A new map (or one of another size): every body and ground tile goes;
// the bodies come back from the objects at the next step
void physics_reset(physics_t *physics, objects_t *objects, terrain_t *terrain);

// The walker (first person) as a capsule (feet at feet_height) moving by
// (move_x, move_z) from (*x, *z): what stands in the way (houses, trees,
// rocks, heavy loose things, by their real shapes) stops it, and it slides
// along; things lower than step_meters it steps over (the ground is the
// caller's). *x and *z get where it ends up
void physics_move_walker(physics_t *physics, float *x, float *z, float feet_height, float move_x, float move_z, float step_meters);

// The walker (first person) walks into loose bodies (barrels, logs, boats,
// small stones): each one its capsule (feet at feet_height, velocity_x and
// velocity_z in meters per second) touches gets pushed along, as much as a
// walker of walker_kilograms can push something that heavy. Anchored and
// static ones are left alone (the walker does not get through them, see
// the navigation)
// Where the player is (the camera's target, or the walker): bodies are made
// there first
void physics_set_focus(physics_t *physics, float x, float z);

void physics_push_with_walker(physics_t *physics, float x, float feet_height, float z, float velocity_x, float velocity_z,
	float walker_kilograms);

// The objects of the bodies that moved in the last step, drawn amount (0
// to 1) of the way from where the step before left them to where the last
// step did: the physics runs at a fixed rate (30 steps a second), frames
// come faster, and without this a moving barrel jumps every few frames.
// Every frame, before drawing; the next step puts them back where they are
void physics_interpolate(physics_t *physics, objects_t *objects, float amount);

// The bodies awake now, logged (the console's awake): how many of each
// type, and the first few with where they are, how fast they move and
// what the water does to them (for finding what keeps bodies from sleeping)
void physics_log_awake(const physics_t *physics, const objects_t *objects, int listed_most);

// One simulation step: bodies follow the object list, the water pushes
// them, Box3D moves them, objects follow their bodies. objects may get
// objects removed (gone off the map, destroyed, washed away).
void physics_step(physics_t *physics, objects_t *objects, terrain_t *terrain, water_t *water, const physics_settings_t *settings,
	float step_seconds);

// What a straight line from one point to another meets first (the
// projectiles: projectiles.h): the ground's tiles or a body (its object)
typedef struct
{
	float point[3];
	float normal[3];
	float fraction;                // of the way from the start
	int body;                      // index into physics_t.bodies (-1: the ground)
	int instance;                  // its object (-1: the ground)
} physics_cast_t;

bool physics_cast_segment(physics_t *physics, const float from[3], const float to[3], physics_cast_t *hit_out);

// Whether an object's body is within radius of the line between two points
// (a capsule; the ground does not count; false while the world is busy)
bool physics_capsule_touches(physics_t *physics, const float from[3], const float to[3], float radius);

// An object's body gone at once (the editor takes it up: objects_t.carried_id
// keeps it without one until it is put down)
void physics_drop_body(physics_t *physics, objects_t *objects, int instance_index);

// The bodies of the objects within radius of (x, z) wanted (an actor walks
// there, a game's script): made soon (a few milliseconds a step), and kept
void physics_request_bodies(physics_t *physics, const objects_t *objects, float x, float z, float radius);
#define PHYSICS_ACTOR_BODIES_METERS 48.0f // round each actor (its feet stand on them, its straight walks stop at them)

// What the walker's feet stand on at (x, z): the highest top of a solid
// object (one level enough to stand on) under a step over the feet's last
// height, under its middle or the edge of its foot; false where there is
// none (the terrain then)
// around: the four rays round the middle too (a foot, the player); else
// the one (a body's sample)
bool physics_walker_ground(physics_t *physics, float x, float z, float feet_height, float step_meters, bool around, float *height_out);

// What follows changes the Box3D world, and is not done at once: it is
// kept and done as the next step begins, in the order asked (a push does
// nothing before a step anyway; while a step runs, later on another
// thread, the world is not to be touched). physics_t's commands_done says
// when it was.
//
// The step in parts, its middle on a thread of its own (the settings'
// own_thread), for who calls the steps (world.c), in this order:
//
// physics_step_finish: if a step's middle is done, its last part (the
//   objects to where their bodies went, the hits, the removals); true if
//   so. Nothing, and false, while one still runs (physics_step_running)
//   or none was started.
// physics_step_prepare: the next one's first part (what the game asked of
//   the world since, the bodies after the objects); false: no step.
// physics_step_start: its middle, on the thread. From here the world is
//   busy (physics_busy) until it is done; the caller goes on.
//
// physics_wait: until no step runs (before anything that touches the
// world or the breakable buildings from outside the steps: the console, a
// map loaded). physics_step itself is the three parts in one, where it is
// called.
bool physics_step_running(const physics_t *physics);
bool physics_step_pending(const physics_t *physics);
bool physics_step_finish(physics_t *physics, objects_t *objects, terrain_t *terrain, water_t *water, const physics_settings_t *settings);
bool physics_step_prepare(physics_t *physics, objects_t *objects, terrain_t *terrain, water_t *water, const physics_settings_t *settings,
	float step_seconds);
void physics_step_start(physics_t *physics, const physics_settings_t *settings, float step_seconds);
void physics_wait(physics_t *physics);
// Whether the step's thread may be reading models now (types' collision
// data being built there): wait for it before a model is let go
bool physics_reads_models(const physics_t *physics);

// Whether the world is busy now and answers from what it kept (see
// physics_t's busy_until): a ray then finds nothing
// (physics_cast_segment: false), a body has no speed
// (physics_body_velocity: 0), the walker goes by the planes and the
// ground kept for it. Who cannot do with that waits for it to be false
bool physics_busy(const physics_t *physics);
// The world taken for busy this many milliseconds after each step (the
// console's physics busy), and not stepped meanwhile: how the game goes
// on while a step runs on another thread, before there is one. 0: never
void physics_pretend_busy(physics_t *physics, float milliseconds);

// A push (newton seconds) on a body at a point (a loose one moves; one held
// fast, nothing)
void physics_push_body(physics_t *physics, int body, const float impulse[3], const float point[3]);
// A body made this heavy (its spin keeps its shape: the inertia scaled
// alike); for a thing whose model is another's made small (a grenade)
void physics_set_body_mass(physics_t *physics, int body, float mass_kilograms);
// The breakable buildings' (wrecks.h), asked of the physics for the same
// reason: a blast (wrecks_blast_plants, wrecks_blast), a cutting charge
// (wrecks_cut), an object with a wreck hit (wrecks_hit_plant: the object's
// id), a thing thrown at them or no longer (wrecks_add_projectile,
// wrecks_remove_projectile) and what it will strike (wrecks_foresee)
void physics_wreck_blast(physics_t *physics, const float position[3], float kilograms);
void physics_wreck_cut(physics_t *physics, const float origin[3], const float direction[3], float reach);
void physics_wreck_hit_object(physics_t *physics, uint32_t object_id, float impulse);
void physics_wreck_projectile(physics_t *physics, b3BodyId body, float radius, bool thrown);
void physics_wreck_foresee(physics_t *physics, b3BodyId body, float kilograms);

// A body's velocity now (meters a second; zeros if it is none)
void physics_body_velocity(const physics_t *physics, int body, float velocity_out[3]);

#endif
