// wb_plaster.c - plaster over the buildings' frames (see wb_plaster.h)

#include "wb_plaster.h"

void wb_plaster_update(wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles)
{
	wb_debris_host_user_t host_user;
	fragments_host_t host;
	fragments_projectile_t projectiles[WB_BALLS_MAX];
	int projectile_count = wb_debris_projectiles(world, projectiles);

	wb_debris_host(world, particles, &host_user, &host);
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];

		if (building->used && building->plaster != NULL)
		{
			plaster_update(building->plaster, &world->plaster, building->model, projectiles, projectile_count, debris, &host);
		}
	}
}

void wb_plaster_blasts(wb_world_t *world, const float blasts[][4], int blast_count, wb_debris_t *debris)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];

		if (building->used && building->plaster != NULL)
		{
			plaster_blasts(building->plaster, &world->plaster, blasts, blast_count, debris);
		}
	}
}

void wb_plaster_draw(const wb_world_t *world, wb_render_t *render)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];

		if (building->used && building->plaster != NULL)
		{
			plaster_draw(building->plaster, &world->plaster, wb_debris_draw_instance, render);
		}
	}
}
