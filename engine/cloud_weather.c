// Where the volumetric clouds are. See cloud_weather.h.

#include "cloud_weather.h"
#include "math3d.h"

#include <SDL3/SDL.h>

// Remaking the field takes some milliseconds: not more often than this
// while a setting is being dragged
#define REBUILD_INTERVAL_MILLISECONDS 200

typedef enum
{
	FAMILY_HUMILIS = 0,    // fair weather puffs: low, flat topped
	FAMILY_MEDIOCRIS,      // heaps
	FAMILY_CONGESTUS,      // towers
	FAMILY_CUMULONIMBUS,   // the tallest, and wide
	FAMILY_STRATUS,        // flat sheets
	FAMILY_COUNT
} family_t;

// How high a cloud of each family stands, of its width: from, to
static const float family_tops[FAMILY_COUNT][2] =
{
	{ 0.17f, 0.25f },
	{ 0.28f, 0.34f },
	{ 0.48f, 0.62f },
	{ 0.68f, 0.72f },
	{ 0.10f, 0.13f },
};

// Under one over this much coverage the clouds thin out to none at 0
#define CLOUD_LAST_COVERAGE 20.0f

// A cloud's place on the map: a round patch of the field
typedef struct
{
	float x;                  // center (meters, 0 .. CLOUD_WEATHER_METERS)
	float z;
	float width;              // meters
	float top;                // a heap's: how high it stands over the layer's bottom (meters)
	bool sheet;               // a flat sheet, not a heap
} patch_t;

// ---------------------------------------------------------------------------
// Random numbers

static uint32_t next_random(uint32_t *state)
{
	uint32_t value = *state = *state * 747796405u + 2891336453u;

	value = ((value >> ((value >> 28u) + 4u)) ^ value) * 277803737u;
	return (value >> 22u) ^ value;
}

static float random_unit(uint32_t *state)
{
	return (float)(next_random(state) >> 8) * (1.0f / 16777216.0f);
}

static float random_range(uint32_t *state, float low, float high)
{
	return low + (high - low) * random_unit(state);
}
// ---------------------------------------------------------------------------
// The clouds' places


// A smooth random field over the map, 0..1, repeating with it (groups of
// clouds with clear sky between them)
static float cluster_field(float x, float z, int32_t period, uint32_t seed)
{
	float u = x / CLOUD_WEATHER_METERS * (float)period;
	float v = z / CLOUD_WEATHER_METERS * (float)period;
	int32_t cell_u = (int32_t)SDL_floorf(u);
	int32_t cell_v = (int32_t)SDL_floorf(v);
	float fu = u - (float)cell_u;
	float fv = v - (float)cell_v;
	float corners[4];

	fu = fu * fu * (3.0f - 2.0f * fu);
	fv = fv * fv * (3.0f - 2.0f * fv);
	for (int32_t c = 0; c < 4; c++)
	{
		uint32_t wrapped_u = (uint32_t)(((cell_u + (c & 1)) % period + period) % period);
		uint32_t wrapped_v = (uint32_t)(((cell_v + (c >> 1)) % period + period) % period);
		uint32_t state = wrapped_u * 73856093u ^ wrapped_v * 19349663u ^ seed;

		corners[c] = random_unit(&state);
	}
	return (corners[0] + (corners[1] - corners[0]) * fu) * (1.0f - fv) + (corners[2] + (corners[3] - corners[2]) * fu) * fv;
}

static family_t pick_family(float towers, uint32_t *random)
{
	// Shares of each cumulus family with no towers, half and full, blended
	static const float shares[3][4] =
	{
		{ 0.6f, 0.4f, 0.0f, 0.0f },
		{ 0.1f, 0.6f, 0.3f, 0.0f },
		{ 0.0f, 0.3f, 0.4f, 0.3f },
	};
	float position = clamp_float(towers, 0.0f, 1.0f) * 2.0f;
	int32_t low = SDL_min((int32_t)position, 1);
	float blend = position - (float)low;
	float pick = random_unit(random);

	for (int32_t f = 0; f < 4; f++)
	{
		float share = shares[low][f] + (shares[low + 1][f] - shares[low][f]) * blend;

		if (pick < share)
		{
			return (family_t)f;
		}
		pick -= share;
	}
	return FAMILY_MEDIOCRIS;
}


// The painted sky at a point (neutral without one)
static float painted(const cloud_paint_t *paint, cloud_paint_channel_t channel, float x, float z)
{
	return paint != NULL ? cloud_paint_sample(paint, channel, x, z) : 0.5f;
}

static int32_t place_patches(const render_settings_t *settings, const cloud_paint_t *paint, patch_t **patches_out)
{
	float spacing = SDL_max(settings->cloud_tiling_meters, 300.0f);
	int32_t cells = SDL_max((int32_t)SDL_lroundf(CLOUD_WEATHER_METERS / spacing), 2);
	float cell_meters = CLOUD_WEATHER_METERS / (float)cells;
	float coverage = clamp_float(settings->cloud_coverage, 0.0f, 1.0f);
	bool overcast = coverage >= 0.9f;
	float size = SDL_sqrtf(clamp_float(settings->cloud_size, 0.25f, 8.0f));
	float thickness = SDL_max(settings->cloud_thickness_meters, 10.0f);
	// A cell has a cloud, or not, by the coverage: to half of it. From there
	// to 0.9 the sky fills by degrees: a second and a third cloud in a cell,
	// each by its own chance, and more and more of them the overcast's
	// sheets, wider as they come, so that 0.9 (three sheets a cell, all of
	// them) is the last step of it and not a leap. (Where the sky is
	// painted, by the coverage there: any cell may fill.)
	int32_t per_cell = overcast || paint != NULL || coverage > 0.5f ? 3 : 1;
	patch_t *patches = SDL_malloc(sizeof(patch_t) * (size_t)(cells * cells * per_cell));
	int32_t count = 0;

	if (patches == NULL)
	{
		*patches_out = NULL;
		return 0;
	}
	for (int32_t cell_z = 0; cell_z < cells; cell_z++)
	{
		for (int32_t cell_x = 0; cell_x < cells; cell_x++)
		{
			uint32_t random = (uint32_t)(cell_z * cells + cell_x) * 2654435761u + 977u;

			for (int32_t k = 0; k < per_cell; k++)
			{
				float x = ((float)cell_x + random_unit(&random)) * cell_meters;
				float z = ((float)cell_z + random_unit(&random)) * cell_meters;
				float cluster = cluster_field(x, z, 12, 4242u) * 0.7f + cluster_field(x, z, 34, 777u) * 0.3f;
				// The painted sky: twice as many clouds .. none (see cloud_paint.h)
				float more = painted(paint, CLOUD_PAINT_COVERAGE, x, z) * 2.0f;
				float chance = clamp_float(SDL_min(coverage * more, 1.0f) * 1.5f + (cluster - 0.5f) * 1.2f * SDL_min(more, 1.0f), 0.0f, 1.0f)
					* clamp_float(more * 4.0f, 0.0f, 1.0f)
					// (the last of them go by degrees to none at no coverage: the
					// groups' own chance left some there, not drawn in the sky
					// (clouds_dome.glsl, march_heaps) but shading the land)
					* clamp_float(coverage * more * CLOUD_LAST_COVERAGE, 0.0f, 1.0f);
				// (how far the sky here is on its way from half covered to
				// overcast, 0..1)
				float filling = clamp_float((SDL_min(coverage * more, 1.0f) - 0.5f) / 0.4f, 0.0f, 1.0f);
				float towers = clamp_float(settings->cloud_towers + (painted(paint, CLOUD_PAINT_KIND, x, z) - 0.5f) * 2.0f, 0.0f, 1.0f);
				family_t family;
				float width;
				float stands;
				patch_t *patch;

				if (k == 1)
				{
					// (the second: from half the coverage, sure by three quarters or so)
					chance = clamp_float(filling * (1.5f + (cluster - 0.5f) * 1.2f * SDL_min(more, 1.0f)), 0.0f, 1.0f) * clamp_float(more * 4.0f, 0.0f, 1.0f);
				}
				else if (k == 2)
				{
					// (the third: from 0.65, sure near 0.9)
					chance = clamp_float(clamp_float((filling - 0.375f) / 0.625f, 0.0f, 1.0f) * (1.2f + (cluster - 0.5f) * 1.2f * SDL_min(more, 1.0f)), 0.0f, 1.0f)
						* clamp_float(more * 4.0f, 0.0f, 1.0f);
				}
				if (!overcast && random_unit(&random) >= chance)
				{
					continue;
				}
				family = overcast ? FAMILY_STRATUS : pick_family(towers, &random);
				// (a sheet in its stead: few at first, nearly all by 0.9)
				if (!overcast && filling > 0.0f && random_unit(&random) < filling * filling)
				{
					family = FAMILY_STRATUS;
				}
				stands = random_range(&random, family_tops[family][0], family_tops[family][1]);
				width = cell_meters * random_range(&random, 0.6f, 1.0f) * size;
				if (family == FAMILY_CUMULONIMBUS)
				{
					width *= 1.3f;
				}
				else if (family == FAMILY_STRATUS)
				{
					// (the overcast's: half as wide where the sky begins to
					// fill, growing to it)
					width = cell_meters * random_range(&random, 1.6f, 2.4f) * size * (overcast ? 1.0f : 0.5f + 0.5f * filling);
				}
				// No taller than the layer
				width = SDL_min(width, thickness / stands);
				patch = &patches[count++];
				patch->x = x;
				patch->z = z;
				patch->width = width;
				patch->top = random_range(&random, 0.0f, 0.04f) * thickness + stands * width;
				patch->sheet = family == FAMILY_STRATUS;
			}
		}
	}
	*patches_out = patches;
	return count;
}

// The field (cloud_weather.h, field_texture): each patch a soft
// round patch as wide as it, full over its inner half and falling away to
// its rim. Two kinds of them, each with its own two bytes of a texel, for
// they stand at different heights and one lies over the other:
//   the heaps (all but the stratus), standing on the layer's bottom: how
//   much of one there is (the most of those over the texel), and how high
//   its top (of the layer's thickness; lower towards a heap's rim);
//   the sheets (the stratus), thin: how much (the most of those over the
//   texel). All at one height, the shader's: with each at a height of its own,
//   a sheet climbed from one's to the next's where they overlap, a patch
//   of it tilted.
// Where several heaps lie over a texel their tops are weighed by how much
// each is there: they go smoothly from one's to the next's (the highest
// jumps along a line: a wall). The two kinds are not weighed together:
// between a heap on the bottom and a sheet higher up there is no cloud
// halfway, and the heap was cut away slantwise along the sheet's rim
static void make_field(uint8_t *field, const patch_t *patches, int32_t patch_count, float thickness)
{
	float texel_meters = CLOUD_WEATHER_METERS / (float)CLOUD_FIELD_SIZE;
	// (for each texel: the heaps' amounts' sum and their tops' weighed by them)
	float *weighed = SDL_calloc((size_t)CLOUD_FIELD_SIZE * CLOUD_FIELD_SIZE * 2, sizeof(float));

	SDL_memset(field, 0, (size_t)CLOUD_FIELD_SIZE * CLOUD_FIELD_SIZE * 4);
	if (weighed == NULL)
	{
		return;
	}
	for (int32_t s = 0; s < patch_count; s++)
	{
		const patch_t *patch = &patches[s];
		float radius = patch->width * 0.5f;
		bool sheet = patch->sheet;
		// (a heap's top)
		float level = sheet ? 0.0f : clamp_float(patch->top / thickness, 0.08f, 1.0f);
		int32_t first_x = (int32_t)SDL_floorf((patch->x - radius) / texel_meters);
		int32_t last_x = (int32_t)SDL_ceilf((patch->x + radius) / texel_meters);
		int32_t first_z = (int32_t)SDL_floorf((patch->z - radius) / texel_meters);
		int32_t last_z = (int32_t)SDL_ceilf((patch->z + radius) / texel_meters);

		if (radius <= 0.0f)
		{
			continue;
		}
		for (int32_t j = first_z; j <= last_z; j++)
		{
			float dz = ((float)j + 0.5f) * texel_meters - patch->z;
			int32_t row = ((j % CLOUD_FIELD_SIZE) + CLOUD_FIELD_SIZE) % CLOUD_FIELD_SIZE;

			for (int32_t i = first_x; i <= last_x; i++)
			{
				float dx = ((float)i + 0.5f) * texel_meters - patch->x;
				float inward = 1.0f - SDL_sqrtf(dx * dx + dz * dz) / radius;
				int32_t column = ((i % CLOUD_FIELD_SIZE) + CLOUD_FIELD_SIZE) % CLOUD_FIELD_SIZE;
				size_t place = (size_t)row * CLOUD_FIELD_SIZE + (size_t)column;
				uint8_t *texel = &field[place * 4];
				float *sums = &weighed[place * 2];

				if (inward <= 0.0f)
				{
					continue;
				}
				// (full over the inner half, a smooth fall to the rim)
				float amount = clamp_float(inward * 2.0f, 0.0f, 1.0f);

				amount = amount * amount * (3.0f - 2.0f * amount);
				uint8_t cover = (uint8_t)SDL_lroundf(amount * 255.0f);

				texel[sheet ? 2 : 0] = SDL_max(texel[sheet ? 2 : 0], cover);
				if (!sheet)
				{
					sums[0] += amount;
					// (lower towards its rim: a dome, not a drum)
					sums[1] += amount * level * (0.35f + 0.65f * amount);
				}
			}
		}
	}
	for (size_t t = 0; t < (size_t)CLOUD_FIELD_SIZE * CLOUD_FIELD_SIZE; t++)
	{
		if (weighed[2 * t] > 0.0f)
		{
			field[4 * t + 1] = (uint8_t)SDL_lroundf(clamp_float(weighed[2 * t + 1] / weighed[2 * t], 0.0f, 1.0f) * 255.0f);
		}
	}
	SDL_free(weighed);
}


// ---------------------------------------------------------------------------

bool cloud_weather_update(cloud_weather_t *weather, const render_settings_t *settings, const cloud_paint_t *paint, bool *rebuilt_out)
{
	float wanted[5] = { settings->cloud_coverage, settings->cloud_tiling_meters, settings->cloud_size, settings->cloud_towers,
		settings->cloud_thickness_meters };
	uint64_t now = SDL_GetTicks();
	uint64_t start;
	patch_t *patches = NULL;
	uint8_t *field;
	uint32_t revision = paint != NULL ? paint->placing_revision : 0u;

	*rebuilt_out = false;
	if (weather->made && SDL_memcmp(wanted, weather->made_for, sizeof(wanted)) == 0 && weather->made_revision == revision)
	{
		return true;
	}
	if (weather->made && now - weather->made_ticks < REBUILD_INTERVAL_MILLISECONDS)
	{
		return true;
	}
	start = SDL_GetPerformanceCounter();
	if (weather->field_texture == NULL)
	{
		// (read by the clouds' work aside too: gpu.h, gpu_aside_textures)
		gpu_aside_textures(true);
		weather->field_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, CLOUD_FIELD_SIZE,
			CLOUD_FIELD_SIZE, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		gpu_aside_textures(false);
		if (weather->field_texture == NULL)
		{
			return false;
		}
	}
	weather->patch_count = place_patches(settings, paint, &patches);
	field = SDL_malloc((size_t)CLOUD_FIELD_SIZE * CLOUD_FIELD_SIZE * 4);
	if (patches != NULL && field != NULL)
	{
		make_field(field, patches, weather->patch_count, SDL_max(settings->cloud_thickness_meters, 10.0f));
		gpu_upload_texture(weather->field_texture, 0, 0, 0, 0, CLOUD_FIELD_SIZE, CLOUD_FIELD_SIZE, field,
			(size_t)CLOUD_FIELD_SIZE * CLOUD_FIELD_SIZE * 4);
		SDL_memcpy(weather->made_for, wanted, sizeof(wanted));
		weather->made_revision = revision;
		weather->made = true;
		weather->made_ticks = now;
		*rebuilt_out = true;
		SDL_Log("Clouds: %d placed in %.0f ms", weather->patch_count,
			(double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency());
	}
	SDL_free(patches);
	SDL_free(field);
	return weather->made;
}

void cloud_weather_destroy(cloud_weather_t *weather)
{
	if (gpu.device != NULL && weather->field_texture != NULL)
	{
		gpu_release_texture(weather->field_texture);
	}
	SDL_zerop(weather);
}
