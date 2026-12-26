// The trial road. See road_test.h.

#include "road_test.h"

#include <SDL3/SDL.h>

#include "gpu.h"
#include "material_map.h"

#define ROAD_LENGTH_METERS 100.0f
#define ROAD_POINT_COUNT 201               // one every half a meter
#define ROAD_FIRST_METERS 2.0f             // starts so far ahead
#define ROAD_BEND_RADIANS 0.5f             // turns this far to one side, then as far to the other
// How far from its middle its dirt may reach at most (the shader's), and
// how many cells away from a pixel the shader's gather may look (the
// borders between cells moved by noise, the four cells round it)
#define ROAD_MOST_HALF_WIDTH_METERS 2.8f
#define ROAD_GATHER_CELLS 2.6f

// How much of the ground's color its earth takes, and over how many texels
// either way that is smoothed (twice: some three meters)
#define ROAD_TINT_SHARE 0.3f
#define ROAD_TINT_REACH_TEXELS 4

typedef struct
{
	float x;
	float z;
} road_point_t;

// The nearest spot of the road to (x, z): how far to its side (positive to
// its right), how far from its nearer end (negative past it), its side's
// direction
typedef struct
{
	float across;
	float to_end;
	float side_x;
	float side_z;
} road_spot_t;

static road_spot_t nearest_spot(const road_point_t *points, float x, float z)
{
	const float segment_meters = ROAD_LENGTH_METERS / (float)(ROAD_POINT_COUNT - 1);
	float nearest_squared = 1e30f;
	road_spot_t spot = { 0.0f, 0.0f, 1.0f, 0.0f };

	for (int i = 0; i < ROAD_POINT_COUNT - 1; i++)
	{
		float direction_x = (points[i + 1].x - points[i].x) / segment_meters;
		float direction_z = (points[i + 1].z - points[i].z) / segment_meters;
		float from_x = x - points[i].x;
		float from_z = z - points[i].z;
		float along = from_x * direction_x + from_z * direction_z;
		float on_segment = SDL_clamp(along, 0.0f, segment_meters);
		float away_x = from_x - direction_x * on_segment;
		float away_z = from_z - direction_z * on_segment;
		float distance_squared = away_x * away_x + away_z * away_z;

		if (distance_squared < nearest_squared)
		{
			float whole;

			// (past its ends the first and the last segment go on straight:
			// the distance to the side does not jump there)
			if (i > 0)
			{
				along = SDL_max(along, 0.0f);
			}
			if (i < ROAD_POINT_COUNT - 2)
			{
				along = SDL_min(along, segment_meters);
			}
			nearest_squared = distance_squared;
			whole = (float)i * segment_meters + along;
			away_x = from_x - direction_x * along;
			away_z = from_z - direction_z * along;
			spot.side_x = -direction_z;
			spot.side_z = direction_x;
			spot.across = SDL_sqrtf(away_x * away_x + away_z * away_z);
			if (away_x * spot.side_x + away_z * spot.side_z < 0.0f)
			{
				spot.across = -spot.across;
			}
			spot.to_end = SDL_min(whole, ROAD_LENGTH_METERS - whole);
		}
	}
	return spot;
}

static int16_t signed_unit(float value)
{
	return (int16_t)SDL_lroundf(SDL_clamp(value, -1.0f, 1.0f) * 32767.0f);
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

// Smooths the tint along one axis (step: from a texel to the next along it,
// line: from one line to the next, in texels)
static void smooth_tint(const float *from, float *to, int step, int line)
{
#pragma omp parallel for schedule(static)
	for (int i = 0; i < ROAD_TEXTURE_SIDE; i++)
	{
		for (int j = 0; j < ROAD_TEXTURE_SIDE; j++)
		{
			for (int k = 0; k < 3; k++)
			{
				float sum = 0.0f;

				for (int offset = -ROAD_TINT_REACH_TEXELS; offset <= ROAD_TINT_REACH_TEXELS; offset++)
				{
					int at = SDL_clamp(j + offset, 0, ROAD_TEXTURE_SIDE - 1);

					sum += from[(i * line + at * step) * 3 + k];
				}
				to[(i * line + j * step) * 3 + k] = sum / (float)(2 * ROAD_TINT_REACH_TEXELS + 1);
			}
		}
	}
}

// How the ground colors the road's earth over the window (texels_out: the
// texture's other half). Grass does not: the road's own earth is what is
// under it
static bool make_tint(const terrain_t *terrain, const material_set_t *materials, float window_x, float window_z, float texel_meters,
	int16_t *texels_out)
{
	const size_t texel_count = (size_t)ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE;
	float *tint = SDL_malloc(sizeof(float) * 3 * texel_count);
	float *smoothed = SDL_malloc(sizeof(float) * 3 * texel_count);
	float material_tints[MATERIAL_COUNT][3];
	float road_color[3];

	if (tint == NULL || smoothed == NULL)
	{
		SDL_free(tint);
		SDL_free(smoothed);
		return false;
	}
	material_average(materials, MATERIAL_TRAMPLED_DIRT, road_color);
	for (int material = 0; material < MATERIAL_COUNT; material++)
	{
		float color[3];

		material_average(materials, material, color);
		for (int k = 0; k < 3; k++)
		{
			float ratio = material == MATERIAL_GRASS ? 1.0f : color[k] / SDL_max(road_color[k], 0.01f);

			material_tints[material][k] = SDL_min(1.0f + ROAD_TINT_SHARE * (ratio - 1.0f), ROAD_TINT_MOST);
		}
	}
	for (int v = 0; v < ROAD_TEXTURE_SIDE; v++)
	{
		for (int u = 0; u < ROAD_TEXTURE_SIDE; u++)
		{
			int32_t cell_x = (int32_t)SDL_lroundf((window_x + ((float)u + 0.5f) * texel_meters) / terrain->cell_size_meters);
			int32_t cell_y = (int32_t)SDL_lroundf((window_z + ((float)v + 0.5f) * texel_meters) / terrain->cell_size_meters);
			int32_t index = terrain_index(terrain, SDL_clamp(cell_x, 0, terrain->size - 1), SDL_clamp(cell_y, 0, terrain->size - 1));
			int base = SDL_min(terrain->materials[(size_t)index * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_BASE], MATERIAL_COUNT - 1);

			SDL_memcpy(&tint[(v * ROAD_TEXTURE_SIDE + u) * 3], material_tints[base], sizeof(material_tints[base]));
		}
	}
	for (int pass = 0; pass < 2; pass++)
	{
		smooth_tint(tint, smoothed, 1, ROAD_TEXTURE_SIDE);
		smooth_tint(smoothed, tint, ROAD_TEXTURE_SIDE, 1);
	}
	for (size_t i = 0; i < texel_count; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			texels_out[i * 4 + (size_t)k] = signed_unit(tint[i * 3 + (size_t)k] / ROAD_TINT_MOST);
		}
		texels_out[i * 4 + 3] = 0;
	}
	SDL_free(tint);
	SDL_free(smoothed);
	return true;
}

static void unmark_cells(terrain_t *terrain)
{
	size_t cell_count = (size_t)terrain->size * (size_t)terrain->size;

	for (size_t i = 0; i < cell_count; i++)
	{
		uint8_t *spare = &terrain->materials[i * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_SPARE];

		// (the trial scatter's marks left: scatter_test.h)
		if (*spare == MATERIAL_ROAD)
		{
			*spare = MATERIAL_NONE;
		}
	}
	terrain_mark_materials_changed(terrain, 0, 0, terrain->size - 1, terrain->size - 1);
}

void road_test_clear(terrain_t *terrain, terrain_renderer_t *renderer)
{
	if (terrain->materials != NULL)
	{
		unmark_cells(terrain);
	}
	SDL_zeroa(renderer->road_window);
}

bool road_test_lay(terrain_t *terrain, terrain_renderer_t *renderer, float x, float z, float yaw_degrees)
{
	const float segment_meters = ROAD_LENGTH_METERS / (float)(ROAD_POINT_COUNT - 1);
	const float texel_meters = 1.0f / ROAD_TEXTURE_TEXELS_PER_METER;
	road_point_t points[ROAD_POINT_COUNT];
	float minimum_x = 1e30f;
	float minimum_z = 1e30f;
	float maximum_x = -1e30f;
	float maximum_z = -1e30f;
	float window_x;
	float window_z;
	int16_t *texels;

	if (terrain->materials == NULL)
	{
		return false;
	}
	texels = SDL_malloc(sizeof(int16_t) * 4 * ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE * 2);
	if (texels == NULL)
	{
		return false;
	}
	if (renderer->road_texture == NULL)
	{
		renderer->road_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM, ROAD_TEXTURE_SIDE,
			ROAD_TEXTURE_SIDE * 2, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (renderer->road_texture == NULL)
		{
			SDL_free(texels);
			return false;
		}
		gpu_vram_name(renderer->road_texture, "road trial");
	}

	// Its middle: an S, bending to one side and back
	{
		float yaw = yaw_degrees * SDL_PI_F / 180.0f;
		float at_x = x - SDL_sinf(yaw) * ROAD_FIRST_METERS;
		float at_z = z - SDL_cosf(yaw) * ROAD_FIRST_METERS;

		for (int i = 0; i < ROAD_POINT_COUNT; i++)
		{
			float share = ((float)i + 0.5f) / (float)(ROAD_POINT_COUNT - 1);
			float heading = yaw + ROAD_BEND_RADIANS * SDL_sinf(2.0f * SDL_PI_F * share);

			points[i].x = at_x;
			points[i].z = at_z;
			minimum_x = SDL_min(minimum_x, at_x);
			minimum_z = SDL_min(minimum_z, at_z);
			maximum_x = SDL_max(maximum_x, at_x);
			maximum_z = SDL_max(maximum_z, at_z);
			at_x -= SDL_sinf(heading) * segment_meters;
			at_z -= SDL_cosf(heading) * segment_meters;
		}
	}

	// Its texture, the road in the middle of the window
	window_x = 0.5f * (minimum_x + maximum_x) - 0.5f * ROAD_TEXTURE_SIDE * texel_meters;
	window_z = 0.5f * (minimum_z + maximum_z) - 0.5f * ROAD_TEXTURE_SIDE * texel_meters;
#pragma omp parallel for schedule(static)
	for (int v = 0; v < ROAD_TEXTURE_SIDE; v++)
	{
		for (int u = 0; u < ROAD_TEXTURE_SIDE; u++)
		{
			road_spot_t spot = nearest_spot(points, window_x + ((float)u + 0.5f) * texel_meters, window_z + ((float)v + 0.5f) * texel_meters);
			int16_t *texel = &texels[(v * ROAD_TEXTURE_SIDE + u) * 4];

			texel[0] = signed_unit(spot.across / ROAD_TEXTURE_REACH_METERS);
			texel[1] = signed_unit(spot.to_end / ROAD_TEXTURE_REACH_METERS);
			texel[2] = signed_unit(spot.side_x);
			texel[3] = signed_unit(spot.side_z);
		}
	}
	if (!make_tint(terrain, &renderer->materials, window_x, window_z, texel_meters, &texels[ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE * 4]))
	{
		SDL_free(texels);
		return false;
	}
	gpu_upload_texture(renderer->road_texture, 0, 0, 0, 0, ROAD_TEXTURE_SIDE, ROAD_TEXTURE_SIDE * 2, texels,
		sizeof(int16_t) * 4 * ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE * 2);
	SDL_free(texels);
	renderer->road_window[0] = window_x;
	renderer->road_window[1] = window_z;
	renderer->road_window[2] = ROAD_TEXTURE_TEXELS_PER_METER / (float)ROAD_TEXTURE_SIDE;
	renderer->road_window[3] = 1.0f;

	// Its cells
	{
		float cell_size = terrain->cell_size_meters;
		float reach = ROAD_MOST_HALF_WIDTH_METERS + ROAD_GATHER_CELLS * cell_size;
		int32_t first_x = SDL_max((int32_t)SDL_floorf((minimum_x - reach) / cell_size), 0);
		int32_t first_y = SDL_max((int32_t)SDL_floorf((minimum_z - reach) / cell_size), 0);
		int32_t last_x = SDL_min((int32_t)SDL_ceilf((maximum_x + reach) / cell_size), terrain->size - 1);
		int32_t last_y = SDL_min((int32_t)SDL_ceilf((maximum_z + reach) / cell_size), terrain->size - 1);

		unmark_cells(terrain);
		for (int32_t cell_y = first_y; cell_y <= last_y; cell_y++)
		{
			for (int32_t cell_x = first_x; cell_x <= last_x; cell_x++)
			{
				road_spot_t spot = nearest_spot(points, (float)cell_x * cell_size, (float)cell_y * cell_size);

				if (SDL_fabsf(spot.across) <= reach && spot.to_end >= -reach)
				{
					terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_y) * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_SPARE] = MATERIAL_ROAD;
				}
			}
		}
	}
	return true;
}
