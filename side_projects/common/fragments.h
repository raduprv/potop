// fragments.h - what breaks off a building and lies about: shards of its
// pieces, plaster and roof tiles; only to be seen
//
// A pool of fragments, kept apart from everything else (the game's objects
// never see them, nor does the physics): each flies, tumbles, comes down,
// slides off what is too steep to lie on, lies there a while (its own
// share of the pool's seconds) and sinks out of sight. Taking one out
// costs nothing; the pool is gathered up again only when some go.
//
// What is under a fragment is asked of the host (fragments_host_t): the
// ground's height, and the first thing straight down. A lying one is
// looked at again now and then, and falls on if what it lay on went.
//
// The shapes they are drawn with are made here too (fragment_shape_mesh),
// so that every renderer draws the same ones: give each fragment's
// instance (fragments_draw) to the mesh of its shape.
//
// Plain C11 and the C library, on Box3D and engine/wreck.h.

#ifndef FRAGMENTS_H
#define FRAGMENTS_H

#include <stdbool.h>
#include <stdint.h>

#include "box3d/box3d.h"
#include "wreck.h"

// The shapes: unit meshes, each scaled by an instance's half sizes
typedef enum
{
	FRAGMENT_SHAPE_BOX,                // -1..1 on each axis
	FRAGMENT_SHAPE_SHARD_0,            // a flat slab, an uneven polygon in x and z (no nearer its middle than
	FRAGMENT_SHAPE_SHARD_1,            // FRAGMENT_SHARD_INNER), y -1..1: scale by (half across, half thickness,
	FRAGMENT_SHAPE_SHARD_2,            // half across); three of them, each its own
	FRAGMENT_SHAPE_FLAKE_0,            // the shards' faces up and down only, no sides (plaster on a wall)
	FRAGMENT_SHAPE_FLAKE_1,
	FRAGMENT_SHAPE_FLAKE_2,
	FRAGMENT_SHAPE_TILE,               // a beaver tail roof tile: square at its top (-z), round at its foot (+z), x and z -1..1, y -1..1
	FRAGMENT_SHAPE_RIDGE,              // a half round ridge tile: along x -1..1, its arch over y -1..1 up to z 1 (outer radius 1, inner FRAGMENT_RIDGE_INNER), open below z 0
	FRAGMENT_SHAPE_COUNT
} fragment_shape_t;

#define FRAGMENT_SHARD_INNER 0.68f      // a shard's edge is nowhere nearer its middle than this

// The sets of pictures a fragment can be drawn with (each renderer loads
// its own: albedo, normal, ambient occlusion / roughness / metal)
#define FRAGMENT_PICTURES_NONE -1       // plain, its color
#define FRAGMENT_PICTURES_PLASTER 0
#define FRAGMENT_PICTURES_TILES 1
#define FRAGMENT_PICTURES_WOOD 2
#define FRAGMENT_PICTURES_TIMBER 3
#define FRAGMENT_PICTURES_DETAILS 4     // the houses' details atlas (props/textures/house_details_*): a window's glass, in shards
#define FRAGMENT_PICTURES_SHINGLES 6    // the shingles' weathered wood (textures/shingle_wood*: tools/potop_texture old_timber); 5 is WreckingBall's brick
#define FRAGMENT_PICTURES_PLASTERS 7    // the plaster's other colours (plaster.h: plaster_color_pictures), from here on
#define FRAGMENT_PICTURES_PLASTERS_END 12 // (the plaster's others up to here)
#define FRAGMENT_PICTURES_SLATES 12     // the slates' (textures/slate*: tools/potop_texture slate)
#define FRAGMENT_PICTURES_SETS 13       // all of them (the plaster's first colour FRAGMENT_PICTURES_PLASTER, its others 7 to 11)

// How the pictures go on (an instance's placing's w): planar, over the
// face the instance's y faces out of
//   w >= 0: a flake's, turned w radians about its face's out;
//   FRAGMENT_PLACING_PANEL: a plaster square's, its own x and y the panel's
#define FRAGMENT_PLACING_PANEL -1.0f

// One fragment as drawn: its shape at a place, turned, scaled by its half
// sizes; its pictures (FRAGMENT_PICTURES_NONE: plain) with placing (u and v
// of its middle on them in meters, one over the meters they cover, then
// the w above), or its color (0xRRGGBB) if those cannot be drawn. Where it
// was a step before (fragments_step), for drawing it between the two: the
// same place and turn if it did not move in the last step (a rotation all
// 0: not given, the same)
typedef struct
{
	fragment_shape_t shape;
	int pictures;
	float position[3];
	float rotation[4];                 // x y z w
	float previous_position[3];
	float previous_rotation[4];
	float scale[3];
	float placing[4];
	uint32_t color;
} fragment_instance_t;

typedef void (*fragment_draw_t)(void *user, const fragment_instance_t *instance);

// A shape's mesh into the caller's arrays (each at least
// FRAGMENT_MESH_VERTICES_MAX and FRAGMENT_MESH_INDICES_MAX): positions and
// normals (3 floats each), triangles counter clockwise seen from outside;
// how many indices (0 for no such shape), vertices into vertex_count
#define FRAGMENT_RIDGE_INNER 0.85f     // a ridge tile's inner radius, its outer's 1
#define FRAGMENT_MESH_VERTICES_MAX 128
#define FRAGMENT_MESH_INDICES_MAX 192
int fragment_shape_mesh(fragment_shape_t shape, float positions[][3], float normals[][3], int *vertex_count, uint16_t *indices);

// What the fragments ask of the world they are in
typedef struct
{
	void *user;
	// The ground's height at (x, z)
	float (*ground_height)(void *user, float x, float z);
	// The first thing straight down from origin within length (the ground
	// too, if it is in the physics): where, and which way it faces; false
	// if nothing. NULL: only the ground
	bool (*cast_down)(void *user, const float origin[3], float length, float hit[3], float normal[3]);
	// A puff of dust (of size meters) where something broke up; NULL: none
	void (*dust)(void *user, const float position[3], float size);
} fragments_host_t;

// Things thrown at the buildings (balls, grenades) as their plaster and
// tiles see them: where each went since the last look
typedef struct
{
	b3BodyId body;
	float radius;
} fragments_projectile_t;

#define FRAGMENTS_TRACKED_MAX 16

typedef struct
{
	b3BodyId bodies[FRAGMENTS_TRACKED_MAX];
	float places[FRAGMENTS_TRACKED_MAX][3];
	int count;
} fragments_tracks_t;

typedef struct
{
	float before[3];
	float now[3];
	float velocity[3];
	float radius;
} fragments_segment_t;

// The way each projectile went since it was last looked at (one seen for
// the first time: none yet); how many segments (at most count)
int fragments_track(fragments_tracks_t *tracks, const fragments_projectile_t *projectiles, int count, fragments_segment_t *segments);

#define FRAGMENTS_MAX 20000            // at most (past it the oldest go)
#define FRAGMENTS_WATCHED_MAX 32       // buildings watched for shattered pieces (fragments_watch)

typedef struct
{
	float position[3];
	float velocity[3];
	float rotation[4];
	float previous_position[3];        // where it was before the step it last moved in (moved_step)
	float previous_rotation[4];
	uint32_t moved_step;
	float spin[3];                     // radians a second, about the world's axes
	float half_extents[3];             // y the thinnest (it lies flat on it)
	float yaw;                         // how it lies, once down
	float floor_height;                // where it comes down (the top of what is under it)
	uint32_t color;
	fragment_shape_t shape;
	int pictures;                      // FRAGMENT_PICTURES_NONE: plain
	float picture_place[3];            // where on them (meters), and one over the meters they cover
	float floor_normal[3];             // which way what is under it faces (steep: it slides off, does not lie there)
	bool floor_known;                  // floor_height looked up yet
	bool lying;
	double lying_since;                // when it lay down, by the pool's clock
	bool listed;                       // among the pool's busy ones (below)
	float life_share;                  // its own share of the pool's seconds (they do not all go at once)
} fragment_t;

typedef struct
{
	fragment_t items[FRAGMENTS_MAX];
	fragment_t compacted[FRAGMENTS_MAX]; // (where those still lying are gathered, when some go)
	int count;
	int oldest;                        // once full: the next one written over
	int next_checked;                  // the lying ones are looked at again from here
	// The busy ones (flying, or sinking out of sight): the only ones gone
	// over every update. Those lying still are looked at a few times a
	// second, for the ones whose time is nearly up
	int busy[FRAGMENTS_MAX];
	int busy_count;
	double clock;                      // seconds of updates so far
	double next_lying_look;
	uint32_t random_state;
	// A fragment lies about this long (each 0.3 to 1.7 times it), then sinks
	// out of sight and goes (0: for good)
	float seconds;
	// Which pieces of each watched building were already gone (new ones
	// shatter), and where each was when last seen (x, y, z, then its turn:
	// a piece is often out of the world by the time it is seen gone)
	bool gone[FRAGMENTS_WATCHED_MAX][WRECK_PIECES_MAX];
	int piece_counts[FRAGMENTS_WATCHED_MAX];
	float last_places[FRAGMENTS_WATCHED_MAX][WRECK_PIECES_MAX][7];
} fragments_t;

// (big: on the heap or static)
void fragments_clear(fragments_t *fragments);

// The pieces of a building (watched as slot, 0 to FRAGMENTS_WATCHED_MAX - 1;
// model NULL: the building is gone) shattered since the last look, to
// shards of their material; blasts (x, y, z, kilograms) throw them off.
// cells: each piece's cell of the details atlas (wreck_file.h: u0 v0 u1 v1,
// u1 <= u0 none; a cell's height twice its width), the first cell_count
// pieces (NULL: none): glass with one breaks to shards of its picture
// (FRAGMENT_PICTURES_DETAILS), each the bit of it that was there
void fragments_watch(fragments_t *fragments, int slot, const wreck_model_t *model, const float blasts[][4], int blast_count,
	const float (*cells)[4], int cell_count, const fragments_host_t *host);

// A piece about to be taken away on purpose (tidied up, not broken): no
// shards for it when it goes
void fragments_forget(fragments_t *fragments, int slot, int piece);

// One more, thrown from a place (half its sizes: y its thinnest), plain or
// with a set of pictures (a piece of them anywhere, they cover
// picture_meters; 0: plain)
void fragments_throw(fragments_t *fragments, const float position[3], const float velocity[3], const float rotation[4], const float half_extents[3],
	uint32_t color, fragment_shape_t shape, int pictures, float picture_meters);
// One more, lying where it is as it is (a loose thing come to rest in the
// physics: its place and turn kept); it falls if what is under it goes
void fragments_place(fragments_t *fragments, const fragments_host_t *host, const float position[3], const float rotation[4],
	const float half_extents[3], uint32_t color, fragment_shape_t shape, int pictures, float picture_meters);

// Whether any moved, sank or went (what is drawn changed)
bool fragments_update(fragments_t *fragments, const fragments_host_t *host, float seconds);
// The steps counted, for all that is drawn as fragments (these, the
// plaster, the roof tiles): each thing keeps where it was before the step
// it last moved in, and is drawn from there to where it is while that is
// the step just done. fragments_next_step: once a step, before anything
// of it moves (who never calls it draws nothing in between)
void fragments_next_step(void);
uint32_t fragments_step(void);
void fragments_draw(const fragments_t *fragments, fragment_draw_t draw, void *user);

#endif
