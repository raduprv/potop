// Debris: see wb_debris.h

#include "wb_debris.h"

#include <SDL3/SDL.h>

// The renderer's mesh for each of the fragments' shapes
static const wb_mesh_t SHAPE_MESHES[FRAGMENT_SHAPE_COUNT] = { WB_MESH_BOX, WB_MESH_SHARD_0, WB_MESH_SHARD_1, WB_MESH_SHARD_2, WB_MESH_FLAKE_0,
	WB_MESH_FLAKE_1, WB_MESH_FLAKE_2, WB_MESH_TILE, WB_MESH_RIDGE };

static float host_ground_height(void *user, float x, float z)
{
	const wb_debris_host_user_t *host_user = user;

	return wb_world_terrain_height(host_user->world, x, z);
}

static bool host_cast_down(void *user, const float origin[3], float length, float hit[3], float normal[3])
{
	const wb_debris_host_user_t *host_user = user;
	const float down[3] = { 0.0f, -1.0f, 0.0f };

	return wb_world_cast_ray_normal(host_user->world, origin, down, length, hit, normal);
}

static void host_dust(void *user, const float position[3], float size)
{
	const wb_debris_host_user_t *host_user = user;

	if (host_user->particles != NULL)
	{
		wb_particles_emit(host_user->particles, WB_PARTICLE_DUST, position, size);
	}
}

void wb_debris_host(const wb_world_t *world, wb_particles_t *particles, wb_debris_host_user_t *host_user, fragments_host_t *host)
{
	host_user->world = world;
	host_user->particles = particles;
	host->user = host_user;
	host->ground_height = host_ground_height;
	host->cast_down = host_cast_down;
	host->dust = host_dust;
}

int wb_debris_projectiles(const wb_world_t *world, fragments_projectile_t projectiles[WB_BALLS_MAX])
{
	int count = 0;

	for (int b = 0; b < WB_BALLS_MAX; b++)
	{
		const wb_ball_t *ball = &world->balls[b];

		if (ball->used && b3Body_IsValid(ball->body))
		{
			projectiles[count].body = ball->body;
			projectiles[count].radius = ball->radius;
			count++;
		}
	}
	return count;
}

void wb_debris_draw_instance(void *render, const fragment_instance_t *instance)
{
	wb_mesh_t mesh = SHAPE_MESHES[instance->shape];

	if (instance->pictures < 0
		|| !wb_render_add_pictured(render, mesh, instance->pictures, instance->position, instance->rotation, instance->scale, instance->placing))
	{
		wb_render_add(render, mesh, instance->position, instance->rotation, instance->scale, instance->color);
	}
}

void wb_debris_clear(wb_debris_t *debris)
{
	fragments_clear(debris);
}

void wb_debris_watch(wb_debris_t *debris, const wb_world_t *world, const float blasts[][4], int blast_count, wb_particles_t *particles)
{
	wb_debris_host_user_t host_user;
	fragments_host_t host;

	wb_debris_host(world, particles, &host_user, &host);
	for (int b = 0; b < WB_BUILDINGS_MAX && b < FRAGMENTS_WATCHED_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];

		fragments_watch(debris, b, building->used ? building->model : NULL, blasts, blast_count, building->used ? (const float (*)[4])building->cells : NULL,
			WRECK_PIECES_MAX, &host);
	}
}

void wb_debris_update(wb_debris_t *debris, const wb_world_t *world, float seconds)
{
	wb_debris_host_user_t host_user;
	fragments_host_t host;

	wb_debris_host(world, NULL, &host_user, &host);
	debris->seconds = world->debris_seconds;
	fragments_update(debris, &host, seconds);
}

void wb_debris_draw(const wb_debris_t *debris, wb_render_t *render)
{
	fragments_draw(debris, wb_debris_draw_instance, render);
}
