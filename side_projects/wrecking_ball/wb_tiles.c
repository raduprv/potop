// wb_tiles.c - roof tiles over the buildings' roofs (see wb_tiles.h)

#include "wb_tiles.h"

void wb_tiles_update(wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles, float seconds)
{
	wb_debris_host_user_t host_user;
	fragments_host_t host;
	fragments_projectile_t projectiles[WB_BALLS_MAX];
	int projectile_count = wb_debris_projectiles(world, projectiles);

	wb_debris_host(world, particles, &host_user, &host);
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];

		if (building->used && building->tiles != NULL)
		{
			roof_tiles_update(building->tiles, &world->tiles, building->model, projectiles, projectile_count, debris, &host, seconds);
		}
	}
}

void wb_tiles_blasts(wb_world_t *world, const float blasts[][4], int blast_count, wb_debris_t *debris)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];

		if (building->used && building->tiles != NULL)
		{
			roof_tiles_blasts(building->tiles, &world->tiles, blasts, blast_count, debris);
		}
	}
}

void wb_tiles_draw(const wb_world_t *world, wb_render_t *render)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];

		if (building->used && building->tiles != NULL)
		{
			roof_tiles_draw(building->tiles, &world->tiles, wb_debris_draw_instance, render);
		}
	}
}
