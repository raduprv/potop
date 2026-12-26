// The ground under the trial scatters. See scatter_ground.h.

#include "scatter_ground.h"

#include <SDL3/SDL.h>

#include "noise_lattice.h"

uint32_t scatter_spot_hash(int32_t x, int32_t y)
{
	uint32_t hash = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;

	hash = (hash ^ (hash >> 13)) * 1274126177u;
	hash ^= hash >> 16;
	return hash != 0u ? hash : 1u;
}

float scatter_ground_height(const terrain_t *terrain, float x, float z, float rise_out[2])
{
	float grid_x = SDL_clamp(x / terrain->cell_size_meters, 0.0f, (float)(terrain->size - 1));
	float grid_z = SDL_clamp(z / terrain->cell_size_meters, 0.0f, (float)(terrain->size - 1));
	int32_t cell_x = (int32_t)grid_x;
	int32_t cell_z = (int32_t)grid_z;
	float within_x = grid_x - (float)cell_x;
	float within_z = grid_z - (float)cell_z;
	float height_10 = terrain_height_meters_clamped(terrain, cell_x + 1, cell_z);
	float height_01 = terrain_height_meters_clamped(terrain, cell_x, cell_z + 1);

	if (within_x + within_z <= 1.0f)
	{
		float height_00 = terrain_height_meters_clamped(terrain, cell_x, cell_z);

		rise_out[0] = (height_10 - height_00) / terrain->cell_size_meters;
		rise_out[1] = (height_01 - height_00) / terrain->cell_size_meters;
		return height_00 + within_x * (height_10 - height_00) + within_z * (height_01 - height_00);
	}
	{
		float height_11 = terrain_height_meters_clamped(terrain, cell_x + 1, cell_z + 1);

		rise_out[0] = (height_11 - height_01) / terrain->cell_size_meters;
		rise_out[1] = (height_11 - height_10) / terrain->cell_size_meters;
		return height_11 - (1.0f - within_x) * (height_11 - height_01) - (1.0f - within_z) * (height_11 - height_10);
	}
}

void scatter_ground_warp(float *grid_x, float *grid_z)
{
	const float blend_cells = 1.5f;
	float noise_x = *grid_x / (blend_cells * 2.5f);
	float noise_z = *grid_z / (blend_cells * 2.5f);

	*grid_x += blend_cells * 1.2f * (noise_lattice_value(noise_x, noise_z) - 0.5f
		+ 0.5f * (noise_lattice_value(noise_x * 2.7f + 5.1f, noise_z * 2.7f + 5.1f) - 0.5f));
	*grid_z += blend_cells * 1.2f * (noise_lattice_value(noise_x + 19.7f, noise_z + 19.7f) - 0.5f
		+ 0.5f * (noise_lattice_value(noise_x * 2.7f + 33.3f, noise_z * 2.7f + 33.3f) - 0.5f));
}

uint32_t scatter_ground_revision(const terrain_t *terrain, float x, float z, float side_meters, float around_meters)
{
	uint32_t sum = 0;

	for (int corner = 0; corner < 4; corner++)
	{
		float corner_x = x + ((corner & 1) != 0 ? side_meters + around_meters : -around_meters);
		float corner_z = z + ((corner & 2) != 0 ? side_meters + around_meters : -around_meters);
		int32_t cell_x = SDL_clamp((int32_t)(corner_x / terrain->cell_size_meters), 0, terrain->size - 1);
		int32_t cell_z = SDL_clamp((int32_t)(corner_z / terrain->cell_size_meters), 0, terrain->size - 1);

		sum += terrain->chunks[cell_z / TERRAIN_CHUNK_SIZE * terrain->chunks_per_side + cell_x / TERRAIN_CHUNK_SIZE].ground_revision;
	}
	return sum;
}

int32_t scatter_tile_of_slot(int32_t tiles_a_side, int32_t slot, int32_t eye_tile)
{
	int32_t first = eye_tile - tiles_a_side / 2;
	int32_t ahead = (slot - first) % tiles_a_side;

	return first + (ahead < 0 ? ahead + tiles_a_side : ahead);
}

float scatter_square_distance(float x, float z, float side_meters, vec3_t eye)
{
	float away_x = SDL_max(SDL_max(x - eye.x, eye.x - x - side_meters), 0.0f);
	float away_z = SDL_max(SDL_max(z - eye.z, eye.z - z - side_meters), 0.0f);

	return SDL_sqrtf(away_x * away_x + away_z * away_z);
}

bool scatter_box_seen(const frustum_t *frustum, const float low[3], const float high[3])
{
	for (int i = 0; i < 6; i++)
	{
		const plane_t *plane = &frustum->planes[i];

		// (its corner farthest inside that plane)
		if (plane->a * (plane->a > 0.0f ? high[0] : low[0]) + plane->b * (plane->b > 0.0f ? high[1] : low[1])
			+ plane->c * (plane->c > 0.0f ? high[2] : low[2]) + plane->d < 0.0f)
		{
			return false;
		}
	}
	return true;
}
