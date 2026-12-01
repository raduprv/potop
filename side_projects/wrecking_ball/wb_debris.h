// Debris, only to be seen: when a piece is shattered (its hit points gone,
// crushed, cut by a charge or burnt away) it leaves shards of its material
// in its place (glass slivers, wood splinters, lumps of brick, bits of ash)
// that fly off, tumble, land and lie there. The physics never sees them:
// they cost the drawing, nothing else.
//
// Where a shard lies is found with a ray down; the ones lying are looked
// at again a few at a time, and fall on if what they lay on went.

#ifndef WB_DEBRIS_H
#define WB_DEBRIS_H

#include <stdbool.h>
#include <stdint.h>

#include "wb_particles.h"
#include "wb_render.h"
#include "wb_world.h"
#include "wreck.h"

#define WB_DEBRIS_MAX 20000            // shards at most (past it the oldest go)

typedef struct
{
	float position[3];
	float velocity[3];
	float rotation[4];
	float spin[3];                     // radians a second, about the world's axes
	float half_extents[3];             // y the thinnest (it lies flat on it)
	float yaw;                         // how it lies, once down
	float floor_height;                // where it comes down (the top of what is under it)
	uint32_t color;
	wb_mesh_t mesh;                    // a box (zeroed: WB_MESH_BOX), or one of the uneven shard slabs
	int pictures;                      // drawn with this set of pictures (wb_render.h), -1: plain (its color)
	float picture_place[3];            // where on them (meters), and one over the meters they cover
	float floor_normal[3];             // which way what is under it faces (steep: it slides off, does not lie there)
	bool floor_known;                  // floor_height looked up yet
	bool lying;
	float lying_seconds;               // how long it has lain (its share of the world's debris_seconds: it sinks into the ground and goes)
	float life_share;                  // its own share of debris_seconds (each its own: they do not all go at once)
} wb_shard_t;

typedef struct
{
	wb_shard_t shards[WB_DEBRIS_MAX];
	wb_shard_t compacted[WB_DEBRIS_MAX]; // (where those still lying are gathered, when some go)
	int count;
	int oldest;                        // once full: the next one written over
	int next_checked;                  // the lying ones are looked at again from here
	uint32_t random_state;
	// Which pieces of each building were already gone (new ones shatter)
	bool gone[WB_BUILDINGS_MAX][WRECK_PIECES_MAX];
	int piece_counts[WB_BUILDINGS_MAX];
	// Where each piece was when last seen (x, y, z, then the turn): a piece
	// is often taken out of the world by the time it is seen gone
	float last_places[WB_BUILDINGS_MAX][WRECK_PIECES_MAX][7];
} wb_debris_t;

void wb_debris_clear(wb_debris_t *debris);
// The pieces shattered since the last call to shards (and a puff of dust
// into particles, if given); blasts (x, y, z, kilograms, as
// wb_world_take_blasts gives them) throw them off
void wb_debris_watch(wb_debris_t *debris, const wb_world_t *world, const float blasts[][4], int blast_count, wb_particles_t *particles);
// One shard more, thrown from a place (half its sizes: y its thinnest),
// drawn with a mesh (WB_MESH_BOX, a WB_MESH_SHARD_, the tile), plain or
// with a set of pictures (-1: plain; a piece of them anywhere, they cover
// picture_meters)
void wb_debris_throw(wb_debris_t *debris, const float position[3], const float velocity[3], const float rotation[4], const float half_extents[3],
	uint32_t color, wb_mesh_t mesh, int pictures, float picture_meters);
// One shard more, lying where it is as it is (a loose thing come to rest
// in the physics, left as debris: its place and turn kept); it falls if
// what is under it goes
void wb_debris_place(wb_debris_t *debris, const wb_world_t *world, const float position[3], const float rotation[4], const float half_extents[3],
	uint32_t color, wb_mesh_t mesh, int pictures, float picture_meters);
void wb_debris_update(wb_debris_t *debris, const wb_world_t *world, float seconds);
void wb_debris_draw(const wb_debris_t *debris, wb_render_t *render);

#endif
