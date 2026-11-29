// Particles: see wb_particles.h

#include "wb_particles.h"

#include <SDL3/SDL.h>

void wb_particles_clear(wb_particles_t *particles)
{
	particles->count = 0;
	if (particles->random_state == 0)
	{
		particles->random_state = 0x9e3779b9u;
	}
}

float wb_particles_random(wb_particles_t *particles)
{
	uint32_t value = particles->random_state;

	// (xorshift: quick, and the same run to run)
	if (value == 0)
	{
		value = 0x9e3779b9u;
	}
	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	particles->random_state = value;
	return (float)(value & 0xffffff) / (float)0xffffff;
}

float wb_particles_fullness(const wb_particles_t *particles)
{
	return (float)particles->count / (float)WB_PARTICLES_MAX;
}

void wb_particles_emit(wb_particles_t *particles, wb_particle_kind_t kind, const float position[3], float scale)
{
	wb_particle_t *particle;
	float spread;

	if (particles->count >= WB_PARTICLES_MAX)
	{
		return;
	}
	particle = &particles->particles[particles->count++];
	SDL_memcpy(particle->position, position, sizeof(particle->position));
	particle->kind = kind;
	particle->age_seconds = 0.0f;
	particle->seed = wb_particles_random(particles);
	switch (kind)
	{
	case WB_PARTICLE_FLAME:
		spread = 0.25f;
		particle->life_seconds = 0.45f + 0.35f * wb_particles_random(particles);
		particle->size = scale * (0.18f + 0.12f * wb_particles_random(particles));
		particle->velocity[1] = 1.2f + 0.8f * wb_particles_random(particles);
		break;
	case WB_PARTICLE_EMBER:
		spread = 0.8f;
		particle->life_seconds = 1.2f + 1.3f * wb_particles_random(particles);
		particle->size = 0.025f + 0.02f * wb_particles_random(particles);
		particle->velocity[1] = 1.5f + 1.5f * wb_particles_random(particles);
		break;
	case WB_PARTICLE_DUST:
		spread = 0.9f;
		particle->life_seconds = 1.2f + 1.0f * wb_particles_random(particles);
		particle->size = scale * (0.3f + 0.2f * wb_particles_random(particles));
		particle->velocity[1] = 0.2f + 0.4f * wb_particles_random(particles);
		break;
	default:
		spread = 0.3f;
		particle->life_seconds = 3.0f + 2.5f * wb_particles_random(particles);
		particle->size = scale * (0.25f + 0.15f * wb_particles_random(particles));
		particle->velocity[1] = 0.7f + 0.6f * wb_particles_random(particles);
		break;
	}
	particle->velocity[0] = spread * (wb_particles_random(particles) * 2.0f - 1.0f);
	particle->velocity[2] = spread * (wb_particles_random(particles) * 2.0f - 1.0f);
}

void wb_particles_update(wb_particles_t *particles, float seconds)
{
	// A breeze the smoke drifts off with, meters a second along x and z
	const float breeze[2] = { 0.35f, 0.15f };
	int kept = 0;

	for (int i = 0; i < particles->count; i++)
	{
		wb_particle_t *particle = &particles->particles[i];

		particle->age_seconds += seconds;
		if (particle->age_seconds >= particle->life_seconds)
		{
			continue;
		}
		switch (particle->kind)
		{
		case WB_PARTICLE_FLAME:
			// (hot air: it speeds up as it rises)
			particle->velocity[1] += 2.0f * seconds;
			break;
		case WB_PARTICLE_EMBER:
			// (tossed about: a wander that turns with its age)
			particle->velocity[0] += SDL_sinf(particle->age_seconds * 7.0f + particle->seed * 40.0f) * 3.0f * seconds;
			particle->velocity[2] += SDL_cosf(particle->age_seconds * 6.0f + particle->seed * 30.0f) * 3.0f * seconds;
			break;
		case WB_PARTICLE_DUST:
			// (slowed by the air till it hangs)
			for (int k = 0; k < 3; k++)
			{
				particle->velocity[k] *= 1.0f - SDL_min(2.0f * seconds, 1.0f);
			}
			break;
		default:
			// (slowed by the air, carried off by the breeze)
			for (int k = 0; k < 2; k++)
			{
				int axis = k == 0 ? 0 : 2;

				particle->velocity[axis] += (breeze[k] - particle->velocity[axis]) * 0.6f * seconds;
			}
			break;
		}
		for (int k = 0; k < 3; k++)
		{
			particle->position[k] += particle->velocity[k] * seconds;
		}
		particles->particles[kept++] = *particle;
	}
	particles->count = kept;
}

void wb_particles_draw(const wb_particles_t *particles, wb_render_t *render)
{
	for (int i = 0; i < particles->count; i++)
	{
		const wb_particle_t *particle = &particles->particles[i];
		float life = particle->age_seconds / particle->life_seconds;
		float color[3];
		float size;
		float alpha;

		switch (particle->kind)
		{
		case WB_PARTICLE_FLAME:
		{
			// White yellow at its root, orange, then a dull red as it dies
			float cooling = SDL_clamp(life * 1.4f, 0.0f, 1.0f);

			// (dim each: many of them overlap, and they add up)
			color[0] = 0.9f;
			color[1] = 0.55f - 0.42f * cooling;
			color[2] = 0.16f - 0.14f * cooling;
			size = particle->size * (1.0f + 0.4f * SDL_sinf(SDL_PI_F * life)) * (1.0f - 0.6f * life);
			alpha = (1.0f - life) * SDL_clamp(life * 10.0f, 0.0f, 1.0f);
			wb_render_add_particle(render, true, particle->position, size, color, alpha);
			break;
		}
		case WB_PARTICLE_EMBER:
			color[0] = 1.6f;
			color[1] = 0.8f;
			color[2] = 0.25f;
			// (flickering as it goes)
			alpha = (1.0f - life) * (0.6f + 0.4f * SDL_sinf(particle->age_seconds * 25.0f + particle->seed * 60.0f));
			wb_render_add_particle(render, true, particle->position, particle->size, color, alpha);
			break;
		case WB_PARTICLE_DUST:
		{
			float paleness = 0.32f + 0.1f * particle->seed;

			color[0] = paleness * 1.05f;
			color[1] = paleness * 0.95f;
			color[2] = paleness * 0.82f;
			size = particle->size * (1.0f + 2.5f * SDL_sqrtf(life));
			alpha = 0.35f * (1.0f - life) * SDL_clamp(life * 8.0f, 0.0f, 1.0f);
			wb_render_add_particle(render, false, particle->position, size, color, alpha);
			break;
		}
		default:
		{
			float darkness = 0.09f + 0.06f * particle->seed;

			color[0] = darkness * 1.05f;
			color[1] = darkness;
			color[2] = darkness * 0.95f;
			size = particle->size * (1.0f + 4.0f * SDL_sqrtf(life));
			alpha = 0.4f * (1.0f - life) * (1.0f - life) * SDL_clamp(life * 6.0f, 0.0f, 1.0f);
			wb_render_add_particle(render, false, particle->position, size, color, alpha);
			break;
		}
		}
	}
}
