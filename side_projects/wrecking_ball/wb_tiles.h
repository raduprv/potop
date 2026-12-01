// wb_tiles.h - roof tiles over a building's roof, in the physics only when
// knocked loose
//
// A tiled slope (a construction file's [tiles]: wreck_file.h; its own x
// along the eaves, y up the slope, z out of it, its middle on the boards)
// is laid with beaver tail tiles in rows, each row half a tile on from the
// one under it, each tile resting on the two under it. On the roof a tile
// is only looks, held by the piece straight behind it and going with it.
// Knocked loose it is a body of its own in the physics (not a piece of the
// wreck): it slides down the roof and falls, and breaks into shards where
// it hits something hard (and soon after a blast most of those its roof
// throws off break where they are); one down on the ground and still lies there a
// while (tiles_linger_seconds) and then goes, out of the physics and the
// world (too many loose: the oldest of those at once); on a roof or a beam
// it stays in the physics. Drawn with data/textures/terracotta*
// (tools/potop_texture terracotta terracotta). A tile comes loose when:
//
//   - a ball goes through it (tiles round where it went, tiles_hole_scale
//     times the ball's radius);
//   - a blast is near (tiles_blast_reach a cube root of a kilogram; in
//     most of that, broken where it is, its shards thrown off);
//   - what holds it is gone or crushed, or moved off where it was put up
//     (tiles_moved_meters); cut while the building settles, the part behind
//     it holds it, if one is (cut later: it comes loose);
//   - what it lies on near its top or its foot moves off as much, or goes
//     (a board sliding out from under it);
//   - a slice burns behind it;
//   - a loose tile sliding down knocks it off.

#ifndef WB_TILES_H
#define WB_TILES_H

#include "wb_debris.h"
#include "wb_particles.h"
#include "wb_render.h"
#include "wb_world.h"
#include "wreck_file.h"

#define WB_TILE_PANELS_MAX 64          // read from a file at most

typedef struct wb_tiles_s wb_tiles_t;

// Tiled slopes (in the world) over a model put up (finished): each tile
// given to what is behind it. NULL out of memory
wb_tiles_t *wb_tiles_create(const wb_world_t *world, const wreck_model_t *model, const wreck_file_plaster_t *panels, int count);
// (its loose tiles' bodies out of the physics too)
void wb_tiles_free(wb_tiles_t *tiles);

// Every building's tiles after a step of seconds
void wb_tiles_update(wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles, float seconds);
// Blasts (x, y, z, kilograms) knocking tiles loose (those right by one
// broken where they are, into debris)
void wb_tiles_blasts(wb_world_t *world, const float blasts[][4], int blast_count, wb_debris_t *debris);
void wb_tiles_draw(const wb_world_t *world, wb_render_t *render);

#endif
