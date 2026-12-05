// The world WreckingBall simulates: a Box3D world with a heightmap ground,
// breakable buildings (engine/wreck.h's model, each read from a .wreck
// file) and the balls thrown at them. Stepped at a fixed rate.
//
// A .wreck file is the engine's form (engine/wrecks.h): [pieces] box and
// log lines, [links] link lines, in the building's own frame with its
// foot at y 0. A building is placed at a point of the ground, turned
// round the vertical.

#ifndef WB_WORLD_H
#define WB_WORLD_H

#include <stdbool.h>
#include <stdint.h>

#include "box3d/box3d.h"
#include "plaster.h"
#include "roof_tiles.h"
#include "shallow_water.h"
#include "wb_render.h"
#include "wb_tree.h"
#include "wreck.h"
#include "wreck_file.h"
#include "wreck_skin.h"

// What the wreck atlas' columns are, a building's (the game's wrecks.h
// WRECKS_COLUMN_*): its boards' two woods, its timber, its stone
#define WB_COLUMN_WOOD 0
#define WB_COLUMN_WOOD_SECOND 1
#define WB_COLUMN_TIMBER 2
#define WB_COLUMN_STONE 3
#define WB_COLUMN_ROLES 4

#define WB_WORLD_STEPS_PER_SECOND 60
#define WB_TERRAIN_CELLS 128                 // a side, in cells
#define WB_TERRAIN_CELL_METERS 0.5f
#define WB_TERRAIN_HEIGHT_MAX 20.0f          // how high and how deep the ground can be shaped
#define WB_TERRAIN_DEPTH_MAX 10.0f
#define WB_BALLS_MAX 8                       // (no more than fragments.h's FRAGMENTS_TRACKED_MAX)
#define WB_BUILDINGS_MAX 32
#define WB_CONTACT_SPEED 0.5f            // meters a second two pieces in one another are pushed apart at, at most
#define WB_BLASTS_KEPT 16
// A blast does not look at a building where its push (newton seconds a
// square meter, at the building's nearest corner of its box) is less than
// this: tried, nothing breaks under some 20-30 (a 3 kg blast some 30 m
// away), and working out the push on every piece of every building is what
// makes a blast slow
#define WB_BLAST_FELT_IMPULSE 15.0f
#define WB_FALLEN_HEIGHT -30.0f             // what falls below this went off the world's edge: taken away
#define WB_BOMB_RADIUS 0.2f
#define WB_BOMB_DENSITY 1500.0f              // kilograms a cubic meter: 50 kg
#define WB_BOMB_ARM_SECONDS 0.05f            // (not set off by the hand that throws it)
#define WB_BOMB_KNOCK_SPEED 4.0f             // meters a second

typedef struct
{
	b3BodyId body;
	float radius;
	bool used;
	// A bomb: goes off at the first knock after it is armed (its speed
	// changing by more than WB_BOMB_KNOCK_SPEED in a step)
	bool explosive;
	float kilograms;                   // of explosive
	float age_seconds;
	b3Vec3 last_velocity;
} wb_ball_t;

// A cutting charge stuck on a piece: when set off, the piece it is on is
// shattered (taken out of its model, as a crushed one is) and a small
// blast goes off round it. What a shaped charge does to a column: cut
// through it where it is, without pushing it (a loaded column cannot be
// pushed)
#define WB_CHARGES_MAX 16
#define WB_CHARGE_KILOGRAMS 1.5f             // the blast round it, for the rest (and how it looks)

typedef struct
{
	bool used;
	int building;
	int piece;
	float local_point[3];              // on the piece, in its own frame
	float local_normal[3];             // out of its face there
} wb_charge_t;

// A tree cut by a charge: what stood on the cut is set turning away from
// the charge (as a felling notch makes a tree fall), and gravity takes it
// over (else it drops straight down onto its stump and crumples into it)
#define WB_FELLING_SPIN 0.2f            // radians a second it starts turning at
#define WB_FELLING_FRAMES 10            // how long it waits for the cut part to come loose
typedef struct
{
	int building;                      // -1: none
	float cut[3];
	float away[3];                     // level, away from the charge
	int frames_left;
} wb_felling_t;

typedef struct
{
	bool used;
	wreck_model_t *model;              // on the heap: its bodies point at it
	char path[256];
	float x;                           // where it was placed, and its turn
	float z;
	float yaw_radians;
	float minimum[3];                  // the box it stood in when placed
	float maximum[3];
	bool knows_water;                  // its model was given the water (wreck_model_set_water)
	wb_leaf_t *leaves;                 // a tree's (on the heap), NULL for the rest
	int leaf_count;
	// Its own mesh, if its file has one beside it (NAME.wmesh: a tree's
	// from tools/potop_plant --wreck), drawn instead of its pieces: the
	// vertices in its frame as put up (on the heap), the triangles (each
	// material's in turn: a tree's wood, then its foliage) and the materials'
	// pictures (RGBA8; the caller
	// frees them once drawn: wb_world_release_skin_pictures)
	wreck_skin_t skin;                 // (wreck_skin.h: its vertices in its frame as put up, bound again when pieces are cut)
	uint8_t *skin_pictures[WB_SKIN_MATERIALS_MAX];
	int skin_picture_sizes[WB_SKIN_MATERIALS_MAX][2];
	plaster_t *plaster;                // its plaster (only looks: plaster.h), NULL if none
	roof_tiles_t *tiles;               // its roof tiles (roof_tiles.h), NULL if none
	float *lying_seconds;              // a tree's: each piece, how long the loose bit it is in has lain still (NULL: not a tree)
	// Each piece placed from its file, the cell of the details atlas it is
	// drawn with (wreck_file.h: u0 v0 u1 v1; 0 0 0 0 none), on the heap;
	// NULL if none has one
	float (*cells)[4];
	int columns[WB_COLUMN_ROLES];      // its columns of the wreck atlas (its file's [looks], else the world's)
	int plaster_color;                 // its plaster's colour (its file's [looks] plaster: [plaster] colors; 0 the first)
	// Its floor ([floor]: stone slabs, never moving): their static body
	b3BodyId floor_body;
	wreck_file_slab_t floor[WRECK_FILE_SLABS_MAX];
	int floor_count;
} wb_building_t;

typedef struct
{
	b3WorldId world;
	wreck_settings_t settings;
	float tree_landing_softness;       // the ground's softness under trees ([trees] landing_softness), < 0: as for the rest
	float tree_self_softness;          // a tree's fall on its own loose pieces ([trees] self_softness), < 0: as for the rest
	float tree_fallen_seconds;         // a bit fallen off a tree, lying still this long, goes ([trees] fallen_seconds; 0: never)
	float tree_fallen_volume;          // only those this small (cubic meters: twigs and branches, not a trunk) ([trees] fallen_volume)
	float wood_texture_meters;         // meters the wood's pictures cover, a repeat ([looks] wood_texture_meters)
	bool wood_textured;                // the wreck atlas is on the GPU (WB_PICTURES_WOOD): wood and stone drawn from it
	int columns[WB_COLUMN_ROLES];      // the wreck atlas' columns buildings are drawn from (data/wreck.ini's [looks]), unless their files say
	bool details_textured;             // the details atlas loaded (doors, windows: wb_building_t's cells)
	float debris_seconds;              // a shard lies about this long (each 0.3 to 1.7 times it), then sinks out of sight and goes ([looks] debris_seconds; 0: for good)
	plaster_settings_t plaster;        // plaster's numbers ([plaster]: plaster.h; textured once its pictures are on the GPU)
	roof_tiles_settings_t tiles;       // roof tiles' numbers ([tiles]: roof_tiles.h)
	// The ground: heights at the cells' corners, (WB_TERRAIN_CELLS + 1)
	// a side, row by row along z; its corner at (-half, -half)
	float terrain_heights[(WB_TERRAIN_CELLS + 1) * (WB_TERRAIN_CELLS + 1)];
	b3HeightFieldData *terrain_field;
	b3BodyId terrain_body;
	wb_building_t buildings[WB_BUILDINGS_MAX];
	wb_ball_t balls[WB_BALLS_MAX];
	int next_ball;
	int frame_index;
	shallow_water_t water;
	// The blasts since they were last taken (for how they look): x, y, z,
	// kilograms
	float blasts[WB_BLASTS_KEPT][4];
	int blast_count;
	wb_charge_t charges[WB_CHARGES_MAX];
	// Trees a charge cut through, to tip over once what stood on the cut
	// comes loose (wb_world_detonate_charges): the cut and which way
	wb_felling_t fellings[WB_CHARGES_MAX];
} wb_world_t;

// A cutting charge stuck on the first piece a ray from origin along
// direction meets (through glass); false if it meets none, or there are
// WB_CHARGES_MAX
bool wb_world_place_charge(wb_world_t *world, const float origin[3], const float direction[3]);
// How many charges are stuck on pieces
int wb_world_charge_count(const wb_world_t *world);
// Where a charge is now and how it is turned (its piece's turn), and its
// own outward way; false if there is none there
bool wb_world_charge_place(const wb_world_t *world, int index, float position[3], float rotation[4], float local_normal[3]);
// Every charge set off: their pieces shattered, a small blast round each;
// how many went off (the charges whose pieces are gone go with them)
int wb_world_detonate_charges(wb_world_t *world);

// The world with its ground; settings_path: an ini of the model's numbers
// (data/wreck.ini, say; NULL or missing: the model's own)
// A building's floor slabs (placed: its static body made anew), and its
// columns of the atlas ("key = value" lines, as a .wreck's [looks]; NULL
// or empty: the world's)
void wb_world_floor_building(wb_world_t *world, int number, const wreck_file_slab_t *slabs, int count);
void wb_world_look_building(wb_world_t *world, int number, const char *looks_text);
bool wb_world_create(wb_world_t *world, const char *settings_path);
// One number of the settings file (section, key, its text) into the world:
// the model's, or our own ([trees]); false when it is not known
bool wb_world_set_setting(void *world, const char *section, const char *key, const char *value);
void wb_world_destroy(wb_world_t *world);

// A building of a .wreck file placed at (x, z) on the ground, turned
// yaw_radians round the vertical; its number, -1 when it cannot be read
// or there are WB_BUILDINGS_MAX already
int wb_world_add_building(wb_world_t *world, const char *path, float x, float z, float yaw_radians);
// A tree made up from a seed (wb_tree.h) standing at (x, z) on the
// ground; its number, -1 if there are WB_BUILDINGS_MAX already. (Its path
// is "tree:SEED", which wb_world_add_building takes too.)
int wb_world_add_tree(wb_world_t *world, float x, float z, uint32_t seed);
// A building made in code: an empty model to add pieces and links to (in
// the world's frame), then wb_world_end_building with its number. Paths
// starting "built:" are the caller's: wb_world_reset_buildings leaves them
// out (the caller puts them up again). NULL if there are WB_BUILDINGS_MAX
wreck_model_t *wb_world_begin_building(wb_world_t *world, const char *path, int *number);
// (none at all if nothing was added to it)
void wb_world_end_building(wb_world_t *world, int number);
// Plaster panels (in the world) over a building put up, held by what stands
// behind them (wb_plaster.h); what it had before goes
void wb_world_plaster_building(wb_world_t *world, int number, const wreck_file_plaster_t *panels, int count);
// Tiled slopes (in the world) over a building put up (wb_tiles.h); what it
// had before goes
void wb_world_tile_building(wb_world_t *world, int number, const wreck_file_plaster_t *panels, int count);
void wb_world_remove_building(wb_world_t *world, int number);
// Every building and ball taken away
void wb_world_clear(wb_world_t *world);
// Every building again as it was placed (the balls cleared)
// As wb_world_add_building, but moved out (the nearest free place round the
// point) if it would stand in another building
int wb_world_add_building_apart(wb_world_t *world, const char *path, float x, float z, float yaw_radians);

// A building's skin pictures freed (they are on the GPU now)
void wb_world_release_skin_pictures(wb_world_t *world, int building);
// The vertices of a building's own mesh held again by the right pieces,
// if pieces were cut since (a vertex goes to a new piece nearer to it than
// the one holding it); whether any changed
bool wb_world_rebind_skin(wb_world_t *world, int building);

void wb_world_reset_buildings(wb_world_t *world);

int wb_world_building_count(const wb_world_t *world);
// The box round every building as placed; false when there is none
bool wb_world_buildings_bounds(const wb_world_t *world, float minimum[3], float maximum[3]);
// Summed over the buildings
int wb_world_piece_count(const wb_world_t *world);
int wb_world_broken_link_count(const wb_world_t *world);

void wb_world_step(wb_world_t *world);

// A ball from a point, flying along a direction at a speed (meters a
// second); the oldest goes when there are WB_BALLS_MAX
void wb_world_throw_ball(wb_world_t *world, const float origin[3], const float direction[3], float speed);
// The same with a bomb in it: a smaller ball that goes off as kilograms
// of explosive where it first knocks into anything
void wb_world_throw_bomb(wb_world_t *world, const float origin[3], const float direction[3], float speed, float kilograms);
// A blast of kilograms of explosive at a point
void wb_world_blast(wb_world_t *world, const float position[3], float kilograms);
// Sets alight what can burn within radius of a point, in every building
// (the fire spreads by itself from there, wreck.h): how many slices caught
int wb_world_ignite(wb_world_t *world, const float position[3], float radius);
// The blasts since the last call (x, y, z, kilograms each): how many,
// copied into blasts; then forgotten
int wb_world_take_blasts(wb_world_t *world, float blasts[WB_BLASTS_KEPT][4]);
// Whether a piece is gone (crushed, or taken away when it fell off the
// world): not to be drawn
bool wb_world_piece_fallen(const wreck_model_t *model, int piece_index);
// The same as wb_world_cast_ray, and the normal of what it hit
bool wb_world_cast_ray_normal(const wb_world_t *world, const float origin[3], const float direction[3], float distance, float hit_point[3],
	float normal[3]);
// The first thing along a ray (direction of unit length) within a
// distance; false if nothing
bool wb_world_cast_ray(const wb_world_t *world, const float origin[3], const float direction[3], float distance, float hit_point[3]);

float wb_world_terrain_height(const wb_world_t *world, float x, float z);
// The ground raised (meters over 0) or lowered (under) round a point, most
// in the middle, none past radius; the physics and the water know of it
// only after wb_world_terrain_changed (heavier: call it now and then)
void wb_world_sculpt(wb_world_t *world, float x, float z, float radius, float meters);
void wb_world_terrain_changed(wb_world_t *world);
// Half the ground's side, in meters
float wb_world_terrain_half_size(void);

#endif
