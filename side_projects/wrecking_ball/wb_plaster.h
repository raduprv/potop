// wb_plaster.h - plaster over the buildings' frames, only looks: each
// building's is side_projects/common's plaster (plaster.h, shared with the
// game); this goes round WreckingBall's buildings with it

#ifndef WB_PLASTER_H
#define WB_PLASTER_H

#include "plaster.h"
#include "wb_debris.h"
#include "wb_particles.h"
#include "wb_render.h"
#include "wb_world.h"

// Every building's plaster after a step: bits moved with what holds them,
// and those that fall off to debris (a puff of dust now and then)
void wb_plaster_update(wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles);
// Blasts (x, y, z, kilograms, as wb_world_take_blasts gives them) shaking
// bits off
void wb_plaster_blasts(wb_world_t *world, const float blasts[][4], int blast_count, wb_debris_t *debris);
void wb_plaster_draw(const wb_world_t *world, wb_render_t *render);

#endif
