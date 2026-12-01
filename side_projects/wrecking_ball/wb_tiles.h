// wb_tiles.h - roof tiles over the buildings' roofs, in the physics only
// when knocked loose: each building's are side_projects/common's roof tiles
// (roof_tiles.h, shared with the game); this goes round WreckingBall's
// buildings with them. Drawn with data/textures/terracotta*
// (tools/potop_texture terracotta terracotta).

#ifndef WB_TILES_H
#define WB_TILES_H

#include "roof_tiles.h"
#include "wb_debris.h"
#include "wb_particles.h"
#include "wb_render.h"
#include "wb_world.h"

// Every building's tiles after a step of seconds
void wb_tiles_update(wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles, float seconds);
// Blasts (x, y, z, kilograms) knocking tiles loose (those right by one
// broken where they are, into debris)
void wb_tiles_blasts(wb_world_t *world, const float blasts[][4], int blast_count, wb_debris_t *debris);
void wb_tiles_draw(const wb_world_t *world, wb_render_t *render);

#endif
