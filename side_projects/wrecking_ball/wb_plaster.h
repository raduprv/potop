// wb_plaster.h - plaster boards over a building's frame, only looks
//
// A panel of plaster (a construction file's [plaster]: wreck_file.h) is not
// in the physics: it is cut into small bits (the world's plaster_cell_size)
// and each bit is held by the piece straight behind it (a wall's thickness
// deep at most; nothing there: it falls at once), going with it. A bit
// falls off, a shard of debris, when:
//
//   - a ball goes through it (bits round where it went, plaster_hole_scale
//     times the ball's radius);
//   - a blast is near (plaster_blast_reach a cube root of a kilogram: the
//     nearer, the surer);
//   - what holds it is gone or crushed, or moved off where it was put up
//     (more than a few plaster_crack_meters); cut while the building
//     settles, the part behind it holds it, if one is (cut later: it falls);
//   - the frame under it is bent: two bits beside each other held by
//     different pieces, pulled apart or pushed together by more than
//     plaster_crack_meters;
//   - a slice burns behind it (within plaster_fire_reach).

#ifndef WB_PLASTER_H
#define WB_PLASTER_H

#include "wb_debris.h"
#include "wb_particles.h"
#include "wb_render.h"
#include "wb_world.h"
#include "wreck_file.h"

#define WB_PLASTER_PANELS_MAX 512       // read from a file at most

typedef struct wb_plaster_s wb_plaster_t;

// Plaster panels (in the world) over a model put up (finished): each bit
// given to what stands behind it, as it stands now. NULL out of memory
wb_plaster_t *wb_plaster_create(const wb_world_t *world, const wreck_model_t *model, const wreck_file_plaster_t *panels, int count);
void wb_plaster_free(wb_plaster_t *plaster);

// Every building's plaster after a step: bits moved with what holds them,
// and those that fall off to debris (a puff of dust now and then)
void wb_plaster_update(wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles);
// Blasts (x, y, z, kilograms, as wb_world_take_blasts gives them) shaking
// bits off
void wb_plaster_blasts(wb_world_t *world, const float blasts[][4], int blast_count, wb_debris_t *debris);
void wb_plaster_draw(const wb_world_t *world, wb_render_t *render);

#endif
