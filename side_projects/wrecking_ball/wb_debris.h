// Debris, only to be seen: when a piece is shattered (its hit points gone,
// crushed, cut by a charge or burnt away) it leaves shards of its material
// in its place (glass slivers, wood splinters, lumps of brick, bits of ash)
// that fly off, tumble, land and lie there; plaster and roof tiles leave
// theirs too. The physics never sees them: they cost the drawing, nothing
// else. The pool is side_projects/common's fragments (fragments.h, shared
// with the game); this is WreckingBall's side of it: its world as what the
// fragments ask of one, its balls as the things thrown, its renderer.

#ifndef WB_DEBRIS_H
#define WB_DEBRIS_H

#include <stdbool.h>
#include <stdint.h>

#include "fragments.h"
#include "wb_particles.h"
#include "wb_render.h"
#include "wb_world.h"

typedef fragments_t wb_debris_t;

// The world (and its particles, for dust; may be NULL) as the fragments'
// host: host_user must outlive the calls that use host
typedef struct
{
	const wb_world_t *world;
	wb_particles_t *particles;
} wb_debris_host_user_t;

void wb_debris_host(const wb_world_t *world, wb_particles_t *particles, wb_debris_host_user_t *host_user, fragments_host_t *host);
// The balls in the air, as the things thrown at the buildings; how many
int wb_debris_projectiles(const wb_world_t *world, fragments_projectile_t projectiles[WB_BALLS_MAX]);
// A fragment's instance to the renderer: with its pictures if they are
// there, else plain
void wb_debris_draw_instance(void *render, const fragment_instance_t *instance);

void wb_debris_clear(wb_debris_t *debris);
// The pieces shattered since the last call to shards (and a puff of dust
// into particles, if given); blasts (x, y, z, kilograms, as
// wb_world_take_blasts gives them) throw them off
void wb_debris_watch(wb_debris_t *debris, const wb_world_t *world, const float blasts[][4], int blast_count, wb_particles_t *particles);
void wb_debris_update(wb_debris_t *debris, const wb_world_t *world, float seconds);
void wb_debris_draw(const wb_debris_t *debris, wb_render_t *render);

#endif
