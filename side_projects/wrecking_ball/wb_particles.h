// Particles, moved on the CPU and drawn as soft spots facing the camera
// (wb_render_add_particle): flames, embers and smoke, for what burns.

#ifndef WB_PARTICLES_H
#define WB_PARTICLES_H

#include <stdbool.h>
#include <stdint.h>

#include "wb_render.h"

#define WB_PARTICLES_MAX 12000

typedef enum
{
	WB_PARTICLE_FLAME,                 // a tongue of fire: rises fast, yellow to red, gone in under a second
	WB_PARTICLE_EMBER,                 // a spark: small, bright, rises and wanders
	WB_PARTICLE_SMOKE,                 // a puff: rises slowly, grows, thins over seconds
	WB_PARTICLE_DUST                   // what a shattered piece leaves in the air: pale, spreads, settles in a second or two
} wb_particle_kind_t;

typedef struct
{
	float position[3];
	float velocity[3];
	float age_seconds;
	float life_seconds;
	float size;                        // how big it starts (each kind grows or shrinks from it)
	float seed;                        // 0 to 1: each one a little different
	wb_particle_kind_t kind;
} wb_particle_t;

typedef struct
{
	wb_particle_t particles[WB_PARTICLES_MAX];
	int count;
	uint32_t random_state;
} wb_particles_t;

void wb_particles_clear(wb_particles_t *particles);
// One more, at a point, scale times its usual size; none when full
void wb_particles_emit(wb_particles_t *particles, wb_particle_kind_t kind, const float position[3], float scale);
// A number from 0 to 1, from the particles' own sequence
float wb_particles_random(wb_particles_t *particles);
// How full they are, 0 to 1 (for whoever emits to hold back)
float wb_particles_fullness(const wb_particles_t *particles);
void wb_particles_update(wb_particles_t *particles, float seconds);
void wb_particles_draw(const wb_particles_t *particles, wb_render_t *render);

#endif
