// The roads for the shaders. See road_texture.h.

#include "road_texture.h"

#include <SDL3/SDL.h>

#include "material_map.h"
#include "roads.h"

#define TEXEL_FLOATS 4

// How much of the ground's color a road's earth takes
#define TINT_SHARE 0.3f
// ...where it is that ground itself, its crust crushed: nearly all of it,
// somewhat darker than where no wheel went
#define TINT_CRUST_SHARE 0.75f
#define CRUST_TONE 0.86f
#define TINT_MOST 4.0f
// The ground looked at round a point of the road: so many steps either way
#define TINT_STEPS 2
#define TINT_STEP_METERS 1.3f

void road_texture_destroy(road_texture_t *road_texture)
{
	if (road_texture->texture != NULL)
	{
		gpu_release_texture(road_texture->texture);
	}
	SDL_free(road_texture->texels);
	SDL_zerop(road_texture);
}

// A material's average color, linear
static void material_average(const material_set_t *materials, int material, float color_out[3])
{
	int layer = materials->first_layer[material];

	for (int i = 0; i < 3; i++)
	{
		color_out[i] = layer >= 0 && layer < MATERIAL_MAX_LAYERS ? SDL_powf((float)materials->layer_average[layer][i] / 255.0f, 2.2f) : 0.2f;
	}
}

// How each ground colors a road's earth. Grass does not: the road's own
// earth is what is under it
static void make_material_tints(const material_set_t *materials, float tints_out[MATERIAL_COUNT][3])
{
	float road_color[3];

	material_average(materials, MATERIAL_TRAMPLED_DIRT, road_color);
	for (int material = 0; material < MATERIAL_COUNT; material++)
	{
		bool crust = material == MATERIAL_CLAY || material == MATERIAL_ARID;
		float color[3];

		material_average(materials, material, color);
		for (int k = 0; k < 3; k++)
		{
			float ratio = material == MATERIAL_GRASS ? 1.0f : color[k] / SDL_max(road_color[k], 0.01f);

			tints_out[material][k] = SDL_min((1.0f + (crust ? TINT_CRUST_SHARE : TINT_SHARE) * (ratio - 1.0f)) * (crust ? CRUST_TONE : 1.0f), TINT_MOST);
		}
	}
}

static void tint_at(const terrain_t *terrain, float tints[MATERIAL_COUNT][3], float x, float z, float tint_out[3])
{
	const float each = 1.0f / (float)((2 * TINT_STEPS + 1) * (2 * TINT_STEPS + 1));

	tint_out[0] = 0.0f;
	tint_out[1] = 0.0f;
	tint_out[2] = 0.0f;
	for (int j = -TINT_STEPS; j <= TINT_STEPS; j++)
	{
		for (int i = -TINT_STEPS; i <= TINT_STEPS; i++)
		{
			int32_t cell_x = (int32_t)SDL_lroundf((x + (float)i * TINT_STEP_METERS) / terrain->cell_size_meters);
			int32_t cell_z = (int32_t)SDL_lroundf((z + (float)j * TINT_STEP_METERS) / terrain->cell_size_meters);
			int32_t index = terrain_index(terrain, SDL_clamp(cell_x, 0, terrain->size - 1), SDL_clamp(cell_z, 0, terrain->size - 1));
			int base = SDL_min(terrain->materials[(size_t)index * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_BASE], MATERIAL_COUNT - 1);

			for (int k = 0; k < 3; k++)
			{
				tint_out[k] += tints[base][k] * each;
			}
		}
	}
}

void road_texture_update(road_texture_t *road_texture, const terrain_t *terrain, const material_set_t *materials, bool ground_changed)
{
	const roads_t *roads = terrain->roads;
	int32_t chunk_total = terrain->chunks_per_side * terrain->chunks_per_side;
	int first_texel = (chunk_total + ROAD_TEXTURE_WIDE - 1) / ROAD_TEXTURE_WIDE * ROAD_TEXTURE_WIDE;
	float tints[MATERIAL_COUNT][3];
	float *texels;
	int rows;
	size_t bytes;

	if (roads == NULL)
	{
		road_texture->window[3] = 0.0f;
		road_texture->serial = 0;
		return;
	}
	if (road_texture->serial == roads->serial && !ground_changed)
	{
		return;
	}
	rows = (first_texel + roads->chunk_segment_count * ROAD_SEGMENT_TEXELS + ROAD_TEXTURE_WIDE - 1) / ROAD_TEXTURE_WIDE;
	// (some to spare: not a new one for every road laid)
	rows = SDL_max((rows + 15) / 16 * 16, road_texture->rows);
	bytes = sizeof(float) * TEXEL_FLOATS * ROAD_TEXTURE_WIDE * (size_t)rows;
	texels = SDL_calloc(1, bytes);
	if (texels == NULL)
	{
		return;
	}
	make_material_tints(materials, tints);
	for (int32_t chunk = 0; chunk < chunk_total; chunk++)
	{
		texels[(size_t)chunk * TEXEL_FLOATS] = (float)roads->chunk_first[chunk];
		texels[(size_t)chunk * TEXEL_FLOATS + 1] = (float)roads->chunk_count[chunk];
	}
#pragma omp parallel for schedule(static)
	for (int32_t i = 0; i < roads->chunk_segment_count; i++)
	{
		const road_segment_t *segment = &roads->segments[roads->chunk_segments[i]];
		float *texel = &texels[((size_t)first_texel + (size_t)i * ROAD_SEGMENT_TEXELS) * TEXEL_FLOATS];

		texel[0] = segment->from_x;
		texel[1] = segment->from_z;
		texel[2] = segment->to_x;
		texel[3] = segment->to_z;
		texel[4] = segment->from_start;
		texel[5] = segment->from_end;
		texel[6] = (float)((int)roads->roads[segment->road].kind + (segment->open_start ? ROAD_BIT_OPEN_START : 0)
			+ (segment->open_end ? ROAD_BIT_OPEN_END : 0));
		tint_at(terrain, tints, segment->from_x, segment->from_z, &texel[8]);
		texel[11] = segment->from_heading;
		tint_at(terrain, tints, segment->to_x, segment->to_z, &texel[12]);
		texel[15] = segment->to_heading;
	}
	if (road_texture->texture == NULL || road_texture->rows != rows)
	{
		if (road_texture->texture != NULL)
		{
			gpu_release_texture(road_texture->texture);
		}
		road_texture->texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32G32B32A32_FLOAT, ROAD_TEXTURE_WIDE,
			(uint32_t)rows, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		road_texture->rows = rows;
		SDL_free(road_texture->texels);
		road_texture->texels = NULL;
		if (road_texture->texture == NULL)
		{
			road_texture->rows = 0;
			road_texture->window[3] = 0.0f;
			SDL_free(texels);
			return;
		}
		gpu_vram_name(road_texture->texture, "roads");
	}
	if (road_texture->texels == NULL || SDL_memcmp(road_texture->texels, texels, bytes) != 0)
	{
		gpu_upload_texture(road_texture->texture, 0, 0, 0, 0, ROAD_TEXTURE_WIDE, (uint32_t)rows, texels, bytes);
		SDL_free(road_texture->texels);
		road_texture->texels = texels;
	}
	else
	{
		SDL_free(texels);
	}
	road_texture->window[0] = (float)first_texel;
	road_texture->window[1] = (float)terrain->chunks_per_side;
	road_texture->window[2] = 0.0f;
	road_texture->window[3] = 1.0f;
	road_texture->serial = roads->serial;
}
