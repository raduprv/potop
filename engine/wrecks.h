// The breakable buildings on the map (wreck.h's model, one each): read from
// data/wrecks/NAME.wreck, placed in the physics' world, their pieces drawn
// as objects of procedural types (objects_procedural_type: a box or a log
// of its size and material, drawn from the wreck atlas: wreck_mesh.h).
//
// The physics calls round each step of its world: wrecks_before_step,
// then wrecks_take_hits with the step's hit events (each to the buildings
// whose pieces it touches), then wrecks_after_step. Once a frame
// wrecks_update_objects moves the pieces' objects where their bodies are,
// makes objects for pieces cut in two and takes away those of pieces that
// are gone.
//
// A .wreck file (ini_parser.h's form, in the building's own frame: meters,
// y up, its foot at y 0):
//
//   [pieces]
//   box = MATERIAL, X Y Z, QX QY QZ QW, HALF_X HALF_Y HALF_Z
//   log = MATERIAL, X Y Z, QX QY QZ QW, RADIUS HALF_LENGTH
//   log = MATERIAL, X Y Z, QX QY QZ QW, RADIUS_AT_-X RADIUS_AT_+X HALF_LENGTH   (tapering)
//   [links]
//   link = PIECE_A, PIECE_B, TYPE, X Y Z
//
// Pieces are numbered in the order they come, from 0; PIECE_B -1 is the
// ground. MATERIAL: wood, brick, glass. TYPE: nails, mortar, foundation,
// glazing, notch. A log lies along its own X. (The whole form, [plaster]
// and [tiles] too: side_projects/common/wreck_file.h, which reads it.)
//
// What a building wears is only looks, side_projects/common's: its plaster
// (plaster.h) and its roof tiles (roof_tiles.h, bodies in the physics only
// while knocked loose); what breaks off it lies about as fragments
// (fragments.h), a pool of their own, never objects. wreck_looks.h draws
// them all.

#ifndef WRECKS_H
#define WRECKS_H

#include <stdbool.h>
#include <stdint.h>

#include "fragments.h"
#include "light_source.h"
#include "objects.h"
#include "particles.h"
#include "plaster.h"
#include "roof_tiles.h"
#include "terrain.h"
#include "water.h"
#include "wreck.h"
#include "wreck_skin.h"

#define WRECKS_MAX 16
#define WRECKS_PROFILES_MAX 1024       // kinds of board and beam whose cut lengths are made (wrecks_t's profiles)
#define WRECKS_TYPE_CACHE 8192          // places in wrecks_t's procedural types' lookup (a power of two)
#define WRECKS_NAME_LENGTH 64
#define WRECKS_SETTLE_STEPS 60
#define WRECKS_CUT_KILOGRAMS 1.5f      // the blast round a cutting charge's cut (WreckingBall's)
#define WRECKS_FELLINGS_MAX 8
// A tree cut low: what stood on the cut set turning away from the cut, as a
// felling notch makes a tree fall (else it drops straight onto its stump);
// WreckingBall's
#define WRECKS_FELLING_SPIN 0.2f       // radians a second it starts turning at
#define WRECKS_FELLING_STEPS 10        // how long it waits for the cut part to come loose
// What the wreck atlas' columns (wreck_mesh.h) are, a building's: its
// boards' wood (look 0) and their second wood (look 1, wreck_file.h), its
// beams' and logs' timber, its stones' (bricks', its floor's)
#define WRECKS_COLUMN_WOOD 0
#define WRECKS_COLUMN_WOOD_SECOND 1
#define WRECKS_COLUMN_TIMBER 2
#define WRECKS_COLUMN_STONE 3
#define WRECKS_COLUMN_ROLES 4
#define WRECKS_FLOOR_SLABS_MAX 8
#define WRECKS_OVERLAY_STATES 1         // wrecks_t's overlay
#define WRECKS_OVERLAY_STRESS 2
#define WRECKS_OVERLAYS 3        // a building's floor slabs (wreck_file.h's WRECK_FILE_SLABS_MAX)
#define WRECKS_BEAM_HALF_THICKNESS 0.035f // a wooden box at least 7 cm thick every way is a beam (the timber's look), thinner a board (WreckingBall's)
#define WRECKS_FORESEE_SECONDS 6.0f        // a thrown thing's way is followed this long ahead
#define WRECKS_FORESEE_STEP_SECONDS 0.05f  // (in steps of this)
#define WRECKS_FREEZE_BODIES_A_STEP 64     // [rest] freeze: this many loose bodies made static a step
#define WRECKS_FOOTPRINT_MARGIN_METERS 1.0f // round where a building stood, for a hit to thaw it
#define WRECKS_STANDING_NONE_SHARE 0.01f   // under this share of its mass standing, a building is all down
#define WRECKS_SMALL_GROUP_PIECES 4      // [cleanup]'s small wood: a loose group of this many pieces at most
#define WRECKS_BLAST_WAKE_METERS 60.0f  // a blast this near a building's foot wakes it (wrecks_t's rest_seconds); farther, only if it broke or woke something there
#define WRECKS_FALLEN_METERS 10.0f   // a loose piece this far under the ground fell through it: taken out

typedef struct
{
	bool used;
	char name[WRECKS_NAME_LENGTH];
	wreck_model_t *model;              // on the heap (its bodies point at it: it never moves)
	uint32_t piece_objects[WRECK_PIECES_MAX];   // each piece's object's id (0: none yet, or gone)
	bool piece_gone[WRECK_PIECES_MAX];          // its object taken away for good
	float piece_sizes[WRECK_PIECES_MAX][3];     // its size when its object was made (a cut piece is shorter: its object made anew)
	// Half the length of the whole piece a piece was cut from (its own,
	// for a piece never cut): a cut piece is drawn at its length rounded
	// down to wrecks_t's cut_step_meters, a model made when the building came
	float piece_whole[WRECK_PIECES_MAX];
	// A cut piece's model moved along its length off its middle (meters),
	// flush with the end it is held by (its length rounded: what it lacks
	// or has over at its broken end)
	float piece_offset[WRECK_PIECES_MAX];
	int placed_piece_count;                     // the pieces the building came with (the rest were cut off them)
	// Where it stood, seen from above (x and z, over its pieces as it
	// came): what comes to rest far outside it is cleared away ([cleanup])
	float footprint_low[2];
	float footprint_high[2];
	// The moving pieces drawn between the last two steps (the physics goes
	// at a fixed rate): where each was and is (x, y, z, then a quaternion)
	float pose_from[WRECK_PIECES_MAX][7];
	float pose_to[WRECK_PIECES_MAX][7];
	bool piece_moving[WRECK_PIECES_MAX];
	// When it was last hit from outside, blown at or put up (wrecks_t's
	// seconds), and when its loose pieces were last put to sleep for good
	// (wrecks_t's rest_seconds)
	double impact_seconds;
	double rested_seconds;
	// Each piece placed from its file, the cell of the details atlas it is
	// drawn with (wreck_file.h: u0 v0 u1 v1; 0 0 0 0 none: a door's leaf, a
	// window's glass), on the heap; NULL if none has one
	float (*cells)[4];
	// The middle of its pieces as placed (its frame's), which way a door
	// or a window looks out from (wreck_mesh_outside: the face lit at night)
	float detail_center[3];
	// A door or a window come loose: its glow put out for good
	bool piece_glow_out[WRECK_PIECES_MAX];
	// Each piece placed from its file that gives light (", lamp": the
	// lamps' light, wrecks_t.lamp_light, on its object's type)
	bool piece_lamp[WRECK_PIECES_MAX];
	// Where its lamps hung as it was put up (the world's): its rooms'
	// light by day comes from there for as long as the building is one
	// (lights.h's indoor lights: wrecks_indoor_lights), whatever becomes of
	// the lamps themselves; a stone through one puts out the lamp, not
	// the day
	float lamp_places[OBJECT_TYPE_LAMPS_MAX][3];
	int lamp_place_count;
	// Its mass as it was put up, and how much of that still stands (held to
	// the ground through whole links), worked out again when a link of it
	// breaks or a piece of it changes (standing_share)
	// (and its model's counts of broken links and changed pieces as it
	// was frozen: one more of either thaws it)
	int frozen_changes;
	int frozen_links;
	float placed_mass;
	float standing;
	int standing_links;
	int standing_changes;
	// Its death ([death] in its file, else wreck.ini's): what is left of
	// it then (WRECK_FILE_REMAINS_), and under what share of it standing
	// it dies of itself once frozen (0: never; then only to make room for
	// another). dying: to die at the next wrecks_update_objects. When it
	// was frozen (the one frozen longest makes room first)
	int death_remains;
	float death_below;
	bool dying;
	double frozen_seconds;
	// Cleared of its small wood since it last came to rest; and till when
	// it is left awake after, for what lay on that to settle
	bool cleared;
	// Its pieces' objects are where and what they should be, as of this
	// count of the model's piece_changes (wrecks_update_objects)
	bool objects_still;
	int objects_changes;
	bool watched_still;                         // its pieces' places were given to the fragments since it last moved or changed (update_looks)
	double settle_until;
	// Each group's settling (wrecks_t's settle_*): how long it has been
	// barely moving, the body that was (a group's number is used again),
	// and its own sleep threshold before it was let sleep through its
	// jitter (0: not raised)
	float group_still_seconds[WRECK_PIECES_MAX];
	b3BodyId group_still_body[WRECK_PIECES_MAX];
	float group_sleep_threshold[WRECK_PIECES_MAX];
	int looks_steps;                            // steps since it was placed (its plaster and tiles settle the first WRECKS_SETTLE_STEPS)
	plaster_t *plaster;                         // its plaster, NULL if none
	// Its own mesh (data/wrecks/NAME.wmesh beside it: a tree's), drawn
	// instead of its pieces (which then get no objects at all); its
	// version goes up each time it is bound again (pieces cut)
	wreck_skin_t skin;
	int skin_version;
	// The plant type it is the wreck of (object_types.h: the first whose
	// wreck it is, or the plant it replaced), -1 none: what stands of its
	// own mesh drawn as that plant (wreck_looks.c)
	int plant_type;
	// Put up in place of an object (wrecks_replace_plant): that object's
	// layout group and lift, to put it back if nothing of the building is
	// touched by the time it rests (reverting: at the next
	// wrecks_update_objects); and how much plaster and how many tiles it
	// was put up with
	bool replaced_object;
	bool reverting;
	int replaced_group;
	float replaced_lift;
	int placed_plaster;
	int placed_tiles;
	float scale;                                // as placed (1: the file's meters)
	float origin[3];                            // where its frame was put (its foot)
	float yaw_radians;                          // and turned
	roof_tiles_t *tiles;                        // its roof tiles, NULL if none
	// The water: how far from its foot it reaches (meters, level; 0: not
	// worked out yet), and whether the water touches it (it is then stepped
	// every step while awake, wreck.h)
	float water_reach;
	bool wet;
	int columns[WRECKS_COLUMN_ROLES];  // its columns of the atlas (its file's [looks], else the game's)
	int plaster_color;                 // its plaster's colour (its file's [looks] plaster, [plaster] colors; 0 the first)
	// Its floor ([floor]: stone slabs, never moving, never breaking): one
	// static body, its slabs' objects by id
	b3BodyId floor_body;
	uint32_t floor_objects[WRECKS_FLOOR_SLABS_MAX];
	int floor_count;
} wrecks_building_t;


// What is left of a building that died (its model destroyed, its place
// among the live ones free): the objects of its pieces, by id, its bodies
// if they stay solid, its plaster and roof tiles as they were, still
// drawn. Nothing of it moves, breaks or burns again; kept to be taken
// away with the rest (wrecks_clear)
typedef struct
{
	char name[64];
	int *objects;
	int object_count;
	b3BodyId *bodies;
	int body_count;
	b3BodyId floor_body;               // its floor's (its slabs' objects among the objects)
	plaster_t *plaster;
	roof_tiles_t *tiles;
} wrecks_remains_t;

typedef struct wrecks_s
{
	wreck_settings_t settings;
	// [looks]: the atlas' columns a building's boards, beams and stones are
	// drawn from, unless its file says its own (WRECKS_COLUMN_*)
	int columns[WRECKS_COLUMN_ROLES];
	float board_gap;                            // [looks]: meters between two boards side by side as drawn (each drawn half that smaller all round)
	light_source_t lamp_light;                  // [lamps] (light_source.h's keys): the light a building's lamp piece gives (lights.h)
	int lamped_type_count;                      // the object types when their lamps were last found (wrecks.c's lamp_types)
	// [cuts]: a cut piece of a board or a beam is drawn at its length
	// rounded down to step_meters (shorter: never in what it touches), and
	// not at all under vanish_meters long (the physics keeps its exact
	// size). Every such length of every board and beam a building has is
	// made when the first building with them comes (each kind of board
	// once: profiles), so a cut makes no model while the game runs, and
	// they go in the shared buffers with the rest
	float cut_step_meters;
	float vanish_meters;
	struct
	{
		uint32_t hash;                          // its cross-section, material, look and long axis (0: none)
		int steps_made;                         // its lengths made, step_meters each, up to this many steps
	} profiles[WRECKS_PROFILES_MAX];
	int profile_count;
	// The procedural types made, by their key's hash (looked up without
	// going over all the types; checked against the model's name)
	uint32_t type_cache_hashes[WRECKS_TYPE_CACHE];
	int type_cache_types[WRECKS_TYPE_CACHE];
	wrecks_building_t buildings[WRECKS_MAX];
	int frame_index;                   // the physics' steps
	// What the buildings wear and shed: [plaster], [tiles], and [looks]
	// fragment_seconds (how long a fragment lies about; 0: for good)
	plaster_settings_t plaster;
	roof_tiles_settings_t tiles;
	fragments_t *fragments;            // on the heap (big)
	// Where they are: the physics' world and the ground (given when the
	// first building is placed)
	b3WorldId physics;
	const terrain_t *terrain;
	// The things thrown at the buildings (wrecks_add_projectile), and the
	// blasts since the last step
	fragments_projectile_t projectiles[FRAGMENTS_TRACKED_MAX];
	int projectile_count;
	float blasts[FRAGMENTS_TRACKED_MAX][4];
	int blast_count;
	// [plants] impulse: a plant object with a wreck (object_types.h) hit
	// with this many newton seconds (a bullet's mass times its speed; a
	// blast's push through a square meter where it stands) is replaced by
	// it; less leaves it as it is (it stays a plant: wind, impostor)
	float plant_impulse;
	// [plants] landing_softness, self_softness: a wreck with leaves (a
	// plant's) lands this softly instead of as [model] says (-1: as it says)
	float plant_landing_softness;
	float plant_self_softness;
	float plant_landed_damping;                 // [plants] landed_damping: a fallen branch's turning slowed this much once it touches the ground
	float plant_airborne_damping;               // [plants] airborne_damping: a branch's turning slowed this much as soon as it breaks off (the air on its foliage)
	float plant_landed_share;                   // [plants] landed_share: ...a branch at most this share of its tree's wood (a trunk falls on as it fell)
	float plant_landed_rolling;                 // [plants] landed_rolling: ...and its round logs' rolling resistance this
	float plant_landed_friction;                // [plants] landed_friction: ...and their friction at least this
	// [rest] seconds: this long after a building was last hit, blown at or
	// put up, its loose pieces are put to sleep and its core rests, however
	// they still shake (a board on a corner never settles, and a village
	// of rubble would stay awake); hit again, it wakes. 0: never (a chain
	// of things knocking each other over that takes longer)
	float rest_seconds;
	// [cleanup]: as a building comes to rest, its loose wood no longer than
	// small_meters (twigs, ends of boards; a group of at most
	// WRECKS_SMALL_GROUP_PIECES) taken away at once, a puff of dust where
	// each was (particles.ini's cleanup_effect), then the building left
	// awake settle_seconds (cleanup_settle_seconds) for what lay on it to settle before it sleeps.
	// small_meters 0: never
	float small_meters;
	// far_meters: and whatever came to rest wholly further than this
	// outside where the building stood (seen from above), of any size or
	// material (a board flung across the yard). 0: never. Not a plant's
	// (a felled tree lies outside where it stood)
	float far_meters;
	float cleanup_settle_seconds;
	char cleanup_effect[32];
	// The puffs of the pieces cleared away at a step (position, rotation,
	// half sizes: 10 numbers each), played at the next
	// wrecks_update_objects: the step itself starts no particles
	float (*cleanup_puffs)[10];
	int cleanup_puff_count;
	int cleanup_puff_capacity;
	particles_t *particles;                     // the world's: for that dust (NULL: none)
	// [rest] speed, spin, still_seconds, threshold: a loose group barely
	// moving (under speed m/s and spin rad/s) for still_seconds is let
	// sleep sooner (its sleep threshold raised to threshold m/s), so that
	// small things (a barrel, a board) settle quickly; moving again (twice
	// as fast), it gets its own back. still_seconds 0: never
	float settle_speed;
	float settle_spin;
	float settle_seconds;
	float settle_threshold;
	// [rest] freeze: a building at rest has its loose pieces made static
	// where they lie (0: only put to sleep, and anything that touches them
	// wakes them). Thawed, all of them, by something from outside hitting
	// one of them where the building stood with at least thaw_push (its
	// mass times its speed, kg m/s: a boulder, not a pebble or a boot)
	// while any of the building stands; by a piece of it coming down; by a
	// blast there, by fire in it, by water that moves a piece. Not a
	// plant's (a felled tree lies outside where it stood)
	float rest_freeze;
	float thaw_push;
	// wrecks_foresee does nothing while this is set (the console's wreck
	// foresee off): an object is then replaced by its wreck only when hit
	bool foresee_off;
	// [death], for the files that do not say: remains, below
	int death_remains;
	float death_below;
	wrecks_remains_t *remains;
	int remains_count;
	int remains_capacity;
	double seconds;                             // the simulation's time, its steps summed
	// The water (the physics' own, given each step; NULL: none): its pieces
	// float, sink, are carried and pushed by it (wreck.h). [water]: depths
	// under minimum_depth meters are none; a building is looked at every
	// look_steps steps, and woken (its [rest] begun anew) when the water
	// touching it would move a piece of it, as it would a body of the
	// physics' (dragging it with a share of what holds it down, or bearing
	// it up)
	// The debug overlay (F1, again for the next, again off): each piece of
	// each building drawn over by a box (wrecks_draw_looks) of its state's
	// color (WRECKS_OVERLAY_STATES: standing, frozen, loose and awake,
	// loose and asleep) or of how near it is to giving way
	// (WRECKS_OVERLAY_STRESS: its links' and its own, from the last support
	// pass); 0 none
	int overlay;
	const water_t *water;
	float water_minimum_depth;
	int water_look_steps;
	// Trees cut by a cutting charge, waiting to be set falling (building
	// -1: none)
	struct
	{
		int building;
		float cut[3];
		float away[3];                          // level, away from where the cut came from
		int steps_left;
	} fellings[WRECKS_FELLINGS_MAX];
	// Goes up whenever what the plaster, the tiles and the fragments look
	// like changed (wreck_looks.c gathers them again only then)
	int looks_generation;
} wrecks_t;

// Reads data/wreck.ini (the model's numbers, as side_projects/damage's
// damage.ini, [looks], [cuts], [plaster] and [tiles])
void wrecks_initialize(wrecks_t *wrecks);
void wrecks_shutdown(wrecks_t *wrecks, objects_t *objects);

// Each plaster bit, roof tile and fragment as it is drawn (wreck_looks.h)
void wrecks_draw_looks(const wrecks_t *wrecks, fragment_draw_t draw, void *user);

// A building of data/wrecks/NAME.wreck placed on the ground at (x, z),
// turned yaw (radians) round the vertical; its number, -1 if it cannot be
void wrecks_place(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const char *name, float x, float z,
	float yaw_radians);
// The ground under a building (its number, as wrecks_place_at gives it)
// made level at its foot's height, a little past its pieces, sloping back
// to the ground round it over a few meters; the objects standing where it
// is (trees, stones; not its own pieces) taken away. Nothing of it under
// the ground, nothing hanging in the air
void wrecks_level_ground(wrecks_t *wrecks, int number, objects_t *objects, terrain_t *terrain, water_t *water);
// A building taken away (its bodies and its objects)
void wrecks_remove(wrecks_t *wrecks, int number, objects_t *objects);
// wrecks_place on the ground made level under it first (wrecks_level_ground);
// its number, -1 if it could not be placed
int wrecks_place_level(wrecks_t *wrecks, b3WorldId world, objects_t *objects, terrain_t *terrain, water_t *water, const char *name, float x,
	float z, float yaw_radians);
// The same at a height (its foot's) and a scale (a tree standing for a
// plant object as big as it was: wrecks_replace_plant)
int wrecks_place_at(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const char *name, const float foot[3],
	float yaw_radians, float scale);

// A plant object (its index in objects) with a wreck replaced by it: the
// object goes, the wreck stands where it stood, as big and turned; the
// wreck's number, -1 if it has none or there is no room
int wrecks_replace_plant(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, int instance);
// A hit of so many newton seconds on an object: a plant with a wreck,
// replaced by it if it is enough ([plants] impulse)
void wrecks_hit_plant(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, int instance, float impulse);
// A cutting charge along a ray (from origin, direction of length 1, as
// far as reach): the first breakable piece it meets taken out whole, a
// little blast round it, and a tree cut so set falling away; a plant with
// a wreck in the way first replaced by it. Whether anything was cut
bool wrecks_cut(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const float origin[3], const float direction[3],
	float reach);
// A thing just thrown (a ball, a grenade), told of as it leaves the hand:
// the object with a wreck it will strike first, by its speed and gravity,
// is replaced by its wreck now, the frames before it gets there, not in
// the step it strikes; and so are those a charge of kilograms would break
// where it comes down (0: it is no charge). A guess: what it misses rests
// untouched and is put back as the object it was
void wrecks_foresee(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, b3BodyId body, float kilograms);
// A blast's push on the plants with a wreck round it: those it pushes hard
// enough replaced by theirs (call it before wrecks_blast, which then
// breaks them)
void wrecks_blast_plants(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const float position[3],
	float kilograms);

// What is awake in the physics, and why (each building's groups, loose
// tiles; the fragments): to the log
void wrecks_log_stats(const wrecks_t *wrecks);
// The model's settings the game goes by (data/wreck.ini's, read at the
// start), those whose name has part (NULL or empty: all), and what each
// building placed has of the support pass's (its own copy, made when it
// was placed) with its last pass's rounds
void wrecks_log_values(const wrecks_t *wrecks, const char *part);

// Every building taken away (its bodies and its objects)
void wrecks_clear(wrecks_t *wrecks, objects_t *objects);

int wrecks_count(const wrecks_t *wrecks);
// How whole a building is, 1 as it was put up to 0 with nothing of it left
// standing: the share of its mass still held to the ground through whole
// links. -1: no such building
float wrecks_standing_share(wrecks_t *wrecks, int building_index);

// Round a step of the physics' world (see above)
void wrecks_before_step(wrecks_t *wrecks);
void wrecks_take_hits(wrecks_t *wrecks, b3WorldId world);
void wrecks_after_step(wrecks_t *wrecks, float step_seconds);

// After each step of the physics: the pieces' objects made, retyped and
// taken away, and where the moving ones are going
void wrecks_update_objects(wrecks_t *wrecks, objects_t *objects, const terrain_t *terrain);

// Once a frame: the moving pieces drawn between the last two steps
// (blend: how far from the one before to the last, 0..1)
void wrecks_interpolate(wrecks_t *wrecks, objects_t *objects, float blend);

// A blast of so many kilograms of explosive (world meters): on every
// building
void wrecks_blast(wrecks_t *wrecks, const float position[3], float kilograms);

// A thing thrown at the buildings (a launcher's grenade, a ball): their
// models mind its speed, so it goes on through what it breaks; and when
// it is gone
void wrecks_add_projectile(wrecks_t *wrecks, b3BodyId body, float radius);
void wrecks_remove_projectile(wrecks_t *wrecks, b3BodyId body);

// Where the buildings' rooms get their light by day from (lights.h's
// indoor lights; the light itself is the lamps', lamp_light): each
// building's lamps' places as it was put up, at most capacity of them.
// Returns how many
int wrecks_indoor_lights(const wrecks_t *wrecks, float (*places)[3], int capacity);

#endif
