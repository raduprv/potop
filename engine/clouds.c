// Volumetric clouds. See clouds.h.

#include "clouds.h"
#include "file_io.h"
#include "math3d.h"

#include "gpu_timer.h"
#include "profile.h"
#include <SDL3/SDL.h>

#define SHAPE_SIZE 128
#define DETAIL_SIZE 64
// The shape noise repeats every this many meters, the detail every this many
#define SHAPE_TILE_METERS 1400.0f
#define DETAIL_TILE_METERS 200.0f
// The noise, computed once and kept in the preference directory (change
// the name when the noise changes)
#define NOISE_CACHE_NAME "cache/cloud_noise_4.bin"
// Clouds are marched no farther than this, nor than they are seen
// (render.cloud_view_kilometers; the layer's top reaches the horizon about
// 35 km away, see CLOUD_PLANET_RADIUS)
#define MAXIMUM_DISTANCE_METERS 80000.0f
// The planet the clouds' layer is curved over (common.glsl, CLOUD_PLANET_RADIUS)
#define CLOUD_PLANET_RADIUS_METERS 200000.0f
// The dome's format, and its size (texels a side) when render.cloud_dome_size
// is 0: about this many times the screen's height (2048 at 1440 pixels,
// about 0.07 degrees a texel under the clouds: two pixels)
// How much of the clouds' light from the sky is gone at full night
#define CLOUD_NIGHT_DARKENING 0.8f

#define DOME_FORMAT SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT
#define DOME_AUTO_PER_PIXEL 1.4f
#define DOME_MINIMUM_SIZE 512
#define DOME_MAXIMUM_SIZE 4096
// With the eye this far under the clouds (or less) the dome holds the upper
// half of the sky only (DOME_BAND in dome_mapping.glsl: the curved layer,
// as far as the clouds are seen, comes down to a little under the horizon)
#define DOME_HALF_MAXIMUM_EYE_METERS 600.0f
// The share of each march in what a texel ends up holding while the eye
// moves (coarse: less of the old view lingers). Still, it comes from the
// settings (cloud_refresh_seconds, cloud_memory_seconds)
#define DOME_WEIGHT_MOVING 0.7f
// Sixteenths of the dome marched in one frame at most (a slow frame does
// not try to catch up on all it owes)
// (a pass: a quarter of a sixteenth of the dome, clouds_dome.glsl; no more
// of them a frame than a quarter of the dome, as before the sixteenths
// were quartered)
#define DOME_MAXIMUM_PASSES 16
#define DOME_PASSES_A_REFRESH 64.0f
// The shadow map made in so many parts, rows of it, one each frame the
// clouds have for their work (clouds_draw's work_turn)
#define SHADOW_MAP_PARTS 32
// The clouds' shadow map: texels a side over the cloud map (about 50 m
// each), and how often it is made again (the clouds change slowly: wind
// moves the map, not them). The CPU's copy keeps every other texel of every
// other row (clouds_sun_through asks for a point's light, not for an edge)
#define SHADOW_MAP_SIZE 1024
#define SHADOW_READ_SIZE (SHADOW_MAP_SIZE / 2)
#define SHADOW_REFRESH_SECONDS 0.5
// The flocks: at a trend of 1 they go from none to all in this long (the
// sky's clock), and their layer is this thick for the size of each (at
// least, at most: meters)
#define FLOCK_TREND_SECONDS 300.0f
#define FLOCK_THICKNESS_SHARE 0.35f
#define FLOCK_MINIMUM_THICKNESS 40.0f
#define FLOCK_MAXIMUM_THICKNESS 400.0f

// The shadow map the land reads (see clouds_shadow_texture): one sky, so one
static gpu_texture_t *shadow_for_shading = NULL;
// The eye moves when, seen from the nearest clouds, it shifts by more than
// this (radians a frame; a dome texel is about 0.0016): then the whole dome
// is marched each frame, coarsely. Jumps (meters): all of it, finely
#define DOME_MOVING_RADIANS 0.0004f
#define DOME_JUMP_METERS 500.0f

// ---------------------------------------------------------------------------
// Tiling noise (period in cells: wraps around)

// PCG's output permutation, chained over the coordinates: well mixed (a
// plain xor of products leaves the feature points lined up in rows)
static uint32_t pcg(uint32_t value)
{
	uint32_t state = value * 747796405u + 2891336453u;
	uint32_t word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;

	return (word >> 22u) ^ word;
}

static uint32_t hash3(int x, int y, int z, uint32_t seed)
{
	return pcg(pcg(pcg(pcg(seed) + (uint32_t)x) + (uint32_t)y) + (uint32_t)z);
}

static float hash_unit(uint32_t h)
{
	return (float)(h & 0xFFFFFFu) * (1.0f / 16777216.0f);
}

static int wrap(int value, int period)
{
	return ((value % period) + period) % period;
}

// Worley: 1 near a feature point, 0 far from all of them (inverted, so it
// reads like billows)
static float worley(float x, float y, float z, int period, uint32_t seed)
{
	int cell_x = (int)SDL_floorf(x);
	int cell_y = (int)SDL_floorf(y);
	int cell_z = (int)SDL_floorf(z);
	float nearest = 1e9f;

	for (int k = -1; k <= 1; k++)
	{
		for (int j = -1; j <= 1; j++)
		{
			for (int i = -1; i <= 1; i++)
			{
				int neighbor_x = cell_x + i;
				int neighbor_y = cell_y + j;
				int neighbor_z = cell_z + k;
				uint32_t h = hash3(wrap(neighbor_x, period), wrap(neighbor_y, period), wrap(neighbor_z, period), seed);
				float point_x = (float)neighbor_x + hash_unit(h);
				float point_y = (float)neighbor_y + hash_unit(h * 747796405u + 1u);
				float point_z = (float)neighbor_z + hash_unit(h * 2891336453u + 7u);
				float dx = point_x - x;
				float dy = point_y - y;
				float dz = point_z - z;

				nearest = SDL_min(nearest, dx * dx + dy * dy + dz * dz);
			}
		}
	}
	return 1.0f - SDL_min(SDL_sqrtf(nearest), 1.0f);
}

static float fade(float t)
{
	return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

// The dot product with a gradient picked by h: a direction spread evenly
// over the sphere (the usual twelve cube edges leave ridges along the axes
// and diagonals)
static float gradient_dot(uint32_t h, float x, float y, float z)
{
	float height = hash_unit(h) * 2.0f - 1.0f;
	float angle = hash_unit(pcg(h)) * 6.28318531f;
	float ring = SDL_sqrtf(SDL_max(1.0f - height * height, 0.0f));

	// Scaled like the cube edges' (length about 1.4), so the octaves keep
	// their range
	return (ring * SDL_cosf(angle) * x + height * y + ring * SDL_sinf(angle) * z) * 1.41421356f;
}

// Perlin, about -1 .. 1
static float perlin(float x, float y, float z, int period, uint32_t seed)
{
	int cell_x = (int)SDL_floorf(x);
	int cell_y = (int)SDL_floorf(y);
	int cell_z = (int)SDL_floorf(z);
	float fx = x - (float)cell_x;
	float fy = y - (float)cell_y;
	float fz = z - (float)cell_z;
	float u = fade(fx);
	float v = fade(fy);
	float w = fade(fz);
	float corners[8];

	for (int c = 0; c < 8; c++)
	{
		int i = c & 1;
		int j = (c >> 1) & 1;
		int k = (c >> 2) & 1;
		uint32_t h = hash3(wrap(cell_x + i, period), wrap(cell_y + j, period), wrap(cell_z + k, period), seed);

		corners[c] = gradient_dot(h, fx - (float)i, fy - (float)j, fz - (float)k);
	}
	{
		float x00 = corners[0] + (corners[1] - corners[0]) * u;
		float x10 = corners[2] + (corners[3] - corners[2]) * u;
		float x01 = corners[4] + (corners[5] - corners[4]) * u;
		float x11 = corners[6] + (corners[7] - corners[6]) * u;
		float y0 = x00 + (x10 - x00) * v;
		float y1 = x01 + (x11 - x01) * v;

		return y0 + (y1 - y0) * w;
	}
}

// Worley octaves at 'frequency' cells per tile and twice and four times that
static float worley_octaves(float u, float v, float w, int frequency, uint32_t seed)
{
	return worley(u * (float)frequency, v * (float)frequency, w * (float)frequency, frequency, seed) * 0.625f
		+ worley(u * (float)(frequency * 2), v * (float)(frequency * 2), w * (float)(frequency * 2), frequency * 2, seed + 1u) * 0.25f
		+ worley(u * (float)(frequency * 4), v * (float)(frequency * 4), w * (float)(frequency * 4), frequency * 4, seed + 2u) * 0.125f;
}

static float remap(float value, float old_low, float old_high, float new_low, float new_high)
{
	return new_low + (value - old_low) / SDL_max(old_high - old_low, 1e-4f) * (new_high - new_low);
}

static uint8_t to_byte(float value)
{
	return (uint8_t)SDL_clamp((int)(value * 255.0f + 0.5f), 0, 255);
}

static void make_shape(uint8_t *texels)
{
#pragma omp parallel for schedule(dynamic, 1)
	for (int z = 0; z < SHAPE_SIZE; z++)
	{
		for (int y = 0; y < SHAPE_SIZE; y++)
		{
			for (int x = 0; x < SHAPE_SIZE; x++)
			{
				float u = ((float)x + 0.5f) / (float)SHAPE_SIZE;
				float v = ((float)y + 0.5f) / (float)SHAPE_SIZE;
				float w = ((float)z + 0.5f) / (float)SHAPE_SIZE;
				float perlin_octaves = 0.0f;
				float amplitude = 1.0f;
				float total = 0.0f;
				uint8_t *texel = &texels[(((size_t)z * SHAPE_SIZE + (size_t)y) * SHAPE_SIZE + (size_t)x) * 4];

				for (int octave = 0; octave < 4; octave++)
				{
					int frequency = 4 << octave;

					perlin_octaves += perlin(u * (float)frequency, v * (float)frequency, w * (float)frequency, frequency, 11u + (uint32_t)octave) * amplitude;
					total += amplitude;
					amplitude *= 0.5f;
				}
				perlin_octaves = perlin_octaves / total * 0.5f + 0.5f;
				{
					// Perlin-Worley: the Perlin's smooth hills dented by the cells
					float cells = worley_octaves(u, v, w, 4, 21u);
					float perlin_worley = remap(perlin_octaves, cells - 1.0f, 1.0f, 0.0f, 1.0f);

					texel[0] = to_byte(perlin_worley);
					texel[1] = to_byte(worley_octaves(u, v, w, 4, 31u));
					texel[2] = to_byte(worley_octaves(u, v, w, 8, 41u));
					texel[3] = to_byte(worley_octaves(u, v, w, 16, 51u));
				}
			}
		}
	}
}

static void make_detail(uint8_t *texels)
{
#pragma omp parallel for schedule(dynamic, 1)
	for (int z = 0; z < DETAIL_SIZE; z++)
	{
		for (int y = 0; y < DETAIL_SIZE; y++)
		{
			for (int x = 0; x < DETAIL_SIZE; x++)
			{
				float u = ((float)x + 0.5f) / (float)DETAIL_SIZE;
				float v = ((float)y + 0.5f) / (float)DETAIL_SIZE;
				float w = ((float)z + 0.5f) / (float)DETAIL_SIZE;
				uint8_t *texel = &texels[(((size_t)z * DETAIL_SIZE + (size_t)y) * DETAIL_SIZE + (size_t)x) * 4];

				texel[0] = to_byte(worley_octaves(u, v, w, 2, 61u));
				texel[1] = to_byte(worley_octaves(u, v, w, 4, 71u));
				texel[2] = to_byte(worley_octaves(u, v, w, 8, 81u));
				texel[3] = 255;
			}
		}
	}
}

// Stretches each channel so that its 2nd and 98th percentiles become 0 and
// 255: the noises come out bunched in the middle, the clouds want contrast
static void normalize_channels(uint8_t *texels, size_t texel_count, int channels)
{
	for (int c = 0; c < channels; c++)
	{
		size_t histogram[256] = { 0 };
		size_t seen = 0;
		int low = 0;
		int high = 255;

		for (size_t i = 0; i < texel_count; i++)
		{
			histogram[texels[i * 4 + (size_t)c]]++;
		}
		for (int v = 0; v < 256; v++)
		{
			seen += histogram[v];
			if (seen <= texel_count / 50)
			{
				low = v;
			}
			if (seen < texel_count - texel_count / 50)
			{
				high = v + 1;
			}
		}
		high = SDL_max(high, low + 1);
		for (size_t i = 0; i < texel_count; i++)
		{
			uint8_t *value = &texels[i * 4 + (size_t)c];

			*value = (uint8_t)SDL_clamp(((int)*value - low) * 255 / (high - low), 0, 255);
		}
	}
}

// ---------------------------------------------------------------------------

static bool create(clouds_t *clouds)
{
	uint64_t start = SDL_GetPerformanceCounter();
	size_t shape_bytes = (size_t)SHAPE_SIZE * SHAPE_SIZE * SHAPE_SIZE * 4;
	size_t detail_bytes = (size_t)DETAIL_SIZE * DETAIL_SIZE * DETAIL_SIZE * 4;
	uint8_t *shape = SDL_malloc(shape_bytes);
	uint8_t *detail = SDL_malloc(detail_bytes);
	gpu_pipeline_info_t info;
	bool ok = shape != NULL && detail != NULL;

	if (ok)
	{
		char path[1024] = "";
		size_t cached_size = 0;
		uint8_t *cached = file_io_preference_path(NOISE_CACHE_NAME, path, sizeof(path)) ? file_io_load_file(path, &cached_size) : NULL;

		if (cached != NULL && cached_size == shape_bytes + detail_bytes)
		{
			SDL_memcpy(shape, cached, shape_bytes);
			SDL_memcpy(detail, cached + shape_bytes, detail_bytes);
		}
		else
		{
			uint8_t *both = SDL_malloc(shape_bytes + detail_bytes);

			make_shape(shape);
			make_detail(detail);
			normalize_channels(shape, (size_t)SHAPE_SIZE * SHAPE_SIZE * SHAPE_SIZE, 4);
			normalize_channels(detail, (size_t)DETAIL_SIZE * DETAIL_SIZE * DETAIL_SIZE, 3);
			if (both != NULL && path[0] != '\0')
			{
				SDL_memcpy(both, shape, shape_bytes);
				SDL_memcpy(both + shape_bytes, detail, detail_bytes);
				file_io_save_file(path, both, shape_bytes + detail_bytes);
			}
			SDL_free(both);
		}
		SDL_free(cached);
		// (read by the work aside too: gpu.h, gpu_aside_textures)
		gpu_aside_textures(true);
		clouds->shape_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_3D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SHAPE_SIZE, SHAPE_SIZE, SHAPE_SIZE,
			1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		clouds->detail_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_3D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, DETAIL_SIZE, DETAIL_SIZE,
			DETAIL_SIZE, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		gpu_aside_textures(false);
		ok = clouds->shape_texture != NULL && clouds->detail_texture != NULL;
	}
	if (ok)
	{
		gpu_upload_volume(clouds->shape_texture, SHAPE_SIZE, SHAPE_SIZE, SHAPE_SIZE, shape, shape_bytes);
		gpu_upload_volume(clouds->detail_texture, DETAIL_SIZE, DETAIL_SIZE, DETAIL_SIZE, detail, detail_bytes);
	}
	SDL_free(shape);
	SDL_free(detail);
	if (ok)
	{
		// Blending in the dome needs its format read and written in one
		// shader; where it cannot be, each march simply replaces the last
		SDL_GPUTextureUsageFlags usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_SIMULTANEOUS_READ_WRITE;
		gpu_compute_layout_t layout;

		clouds->dome_blends = gpu_format_supported(DOME_FORMAT, SDL_GPU_TEXTURETYPE_2D, usage);
		if (!clouds->dome_blends)
		{
			usage = SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE;
			SDL_Log("Volumetric clouds: the dome cannot blend (the clouds will be grainier)");
		}
		clouds->dome_usage = usage;
		SDL_zero(layout);
		layout.samplers = 4;
		layout.readwrite_storage_textures = 1;
		layout.uniform_buffers = 2;
		layout.threads_x = 64;
		clouds->dome_pipeline = gpu_load_compute(clouds->dome_blends ? "clouds_dome_blend.comp" : "clouds_dome.comp", &layout);
		// (the work aside's: the marches into its own picture, and that
		// put into the dome; without them the console's cloud_aside does nothing)
		clouds->aside_pipeline = gpu_load_compute("clouds_dome_aside.comp", &layout);
		layout.samplers = 5;
		clouds->apply_pipeline = gpu_load_compute(clouds->dome_blends ? "clouds_dome_apply_blend.comp" : "clouds_dome_apply.comp", &layout);
		layout.samplers = 4;
		clouds->shadow_pipeline = gpu_load_compute("clouds_shadow.comp", &layout);
		clouds->shadow_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, SHADOW_MAP_SIZE,
			SHADOW_MAP_SIZE, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE);

		SDL_zero(info);
		info.vertex_shader = gpu_load_shader("clouds.vert", 0, 0, 1);
		info.fragment_shader = gpu_load_shader("clouds_composite.frag", 2, 0, 2);
		info.cull = SDL_GPU_CULLMODE_NONE;
		info.no_depth = true;
		info.blend = GPU_BLEND_PREMULTIPLIED;
		clouds->composite_pipeline = gpu_make_pipeline(&info, "volumetric clouds");
		gpu_release_shader(info.fragment_shader);
		gpu_release_shader(info.vertex_shader);
		ok = clouds->dome_pipeline != NULL && clouds->composite_pipeline != NULL && clouds->shadow_pipeline != NULL
			&& clouds->shadow_texture != NULL;
	}
	if (ok)
	{
		SDL_Log("Volumetric clouds: noise made in %.0f ms",
			(double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency());
	}
	return ok;
}

static void release_texture(gpu_texture_t **texture)
{
	if (*texture != NULL)
	{
		gpu_release_texture(*texture);
		*texture = NULL;
	}
}

void clouds_destroy(clouds_t *clouds)
{
	if (gpu.device != NULL)
	{
		cloud_weather_destroy(&clouds->weather);
		if (shadow_for_shading == clouds->shadow_texture)
		{
			shadow_for_shading = NULL;
		}
		release_texture(&clouds->shadow_texture);
		gpu_readback_release(clouds->shadow_download);
		if (clouds->shadow_pipeline != NULL)
		{
			gpu_release_compute_pipeline(clouds->shadow_pipeline);
		}
		// (the work aside under way: run before what it reads is let go)
		if (clouds->job_fence != NULL)
		{
			gpu_fence_wait(clouds->job_fence);
			gpu_fence_release(clouds->job_fence);
		}
		release_texture(&clouds->staged_texture);
		if (clouds->aside_pipeline != NULL)
		{
			gpu_release_compute_pipeline(clouds->aside_pipeline);
		}
		if (clouds->apply_pipeline != NULL)
		{
			gpu_release_compute_pipeline(clouds->apply_pipeline);
		}
		release_texture(&clouds->dome_texture);
		release_texture(&clouds->flock_texture);
		release_texture(&clouds->shape_texture);
		release_texture(&clouds->detail_texture);
		if (clouds->dome_pipeline != NULL)
		{
			gpu_release_compute_pipeline(clouds->dome_pipeline);
		}
		if (clouds->composite_pipeline != NULL)
		{
			gpu_release_pipeline(clouds->composite_pipeline);
		}
	}
	SDL_free(clouds->shadow_read);
	SDL_zerop(clouds);
}

void clouds_forget(clouds_t *clouds)
{
	clouds->dome_valid = false;
}

gpu_texture_t *clouds_shadow_texture(void)
{
	return shadow_for_shading;
}

// How the dome is marched this frame, and how many times (passes_out).
// Still: as many quarters of a sixteenth of it as the clock says are due
// (each 4x4 block one texel, the shader picks which; a quarter of the
// blocks' rows a pass), the whole of it every
// cloud_refresh_seconds, maybe none this frame; moving: all of it coarsely;
// after a jump or at first, all of it finely. The dome is seen from the eye
// alone, so how far it may move before the clouds shift depends on how
// near they are: tens of meters under them, nothing at all inside them
// work_turn false: not a frame for the clouds' work (the shadow maps have
// it): nothing marched, what the clock says is due kept for their next one
static void choose_refresh(clouds_t *clouds, const float eye[3], float base_height, float top_height, const render_settings_t *settings,
	bool work_turn, int most_passes, float dome_out[4], float refresh_out[4], int32_t *passes_out)
{
	uint64_t now = SDL_GetTicksNS();
	float elapsed = clouds->refresh_ticks != 0 ? SDL_min((float)(now - clouds->refresh_ticks) * 1e-9f, 0.25f) : 0.0f;
	float refresh_seconds = SDL_max(settings->cloud_refresh_seconds, 0.01f);
	float memory_seconds = SDL_max(settings->cloud_memory_seconds, 0.01f);
	// (whole sixteenths, the console's: a quarter as many passes, each four times the work)
	float passes_a_refresh = clouds->whole_sixteenths ? DOME_PASSES_A_REFRESH * 0.25f : DOME_PASSES_A_REFRESH;

	float dx = eye[0] - clouds->dome_eye[0];
	float dy = eye[1] - clouds->dome_eye[1];
	float dz = eye[2] - clouds->dome_eye[2];
	float moved = SDL_sqrtf(dx * dx + dy * dy + dz * dz);
	float nearest = eye[1] < base_height ? base_height - eye[1] : eye[1] > top_height ? eye[1] - top_height : 0.0f;
	bool half = eye[1] < base_height && eye[1] < DOME_HALF_MAXIMUM_EYE_METERS;

	if (half != clouds->dome_half)
	{
		// The other mapping: everything anew
		clouds->dome_half = half;
		clouds->dome_valid = false;
	}
	clouds->refresh_ticks = now;
	dome_out[0] = (float)clouds->dome_size;
	dome_out[2] = (float)(clouds->frame & 15u);
	refresh_out[2] = 0.0f;
	refresh_out[3] = 0.0f;
	*passes_out = 1;
	// (not a dome to be marched whole, at first or after a jump: that one
	// now, whoever's frame it is. The eye is kept as every frame, so the
	// moving's test stays a frame's way)
	if (!work_turn && clouds->dome_valid && moved <= DOME_JUMP_METERS)
	{
		clouds->passes_due = SDL_min(clouds->passes_due + elapsed * passes_a_refresh / refresh_seconds, (float)most_passes);
		*passes_out = 0;
		dome_out[1] = 4.0f;
		dome_out[3] = 0.0f;
		refresh_out[0] = 1.0f;
		refresh_out[1] = 0.0f;
		SDL_memcpy(clouds->dome_eye, eye, sizeof(clouds->dome_eye));
		return;
	}
	if (!clouds->dome_valid || moved > DOME_JUMP_METERS)
	{
		dome_out[1] = 1.0f;
		dome_out[3] = 0.0f;
		refresh_out[0] = 1.0f;
		refresh_out[1] = (float)(clouds->frame & 1023u);
		clouds->dome_valid = true;
	}
	else if (moved > DOME_MOVING_RADIANS * SDL_max(nearest, 1.0f))
	{
		dome_out[1] = 2.0f;
		dome_out[3] = 1.0f;
		refresh_out[0] = DOME_WEIGHT_MOVING;
		refresh_out[1] = (float)(clouds->frame & 1023u);
	}
	else
	{
		// Each texel is marched once a refresh: what it held fades over the
		// memory's time
		clouds->passes_due = SDL_min(clouds->passes_due + elapsed * passes_a_refresh / refresh_seconds, (float)most_passes);
		*passes_out = (int32_t)clouds->passes_due;
		clouds->passes_due -= (float)*passes_out;
		dome_out[1] = 4.0f;
		dome_out[3] = 0.0f;
		refresh_out[0] = 1.0f - SDL_expf(-refresh_seconds / memory_seconds);
		// (the pass's texel and its jitter: set for each pass, see clouds_draw)
		refresh_out[1] = 0.0f;
	}
	if (!clouds->dome_blends)
	{
		refresh_out[0] = 1.0f;
	}
	SDL_memcpy(clouds->dome_eye, eye, sizeof(clouds->dome_eye));
}

// The dome at the size asked for (0: from the screen's height), made anew
// when that changes
static bool make_dome(clouds_t *clouds, int32_t asked_size, uint32_t screen_height)
{
	uint32_t size = asked_size > 0 ? (uint32_t)asked_size : (uint32_t)((float)screen_height * DOME_AUTO_PER_PIXEL);

	// A multiple of 8, in range
	size = (uint32_t)SDL_clamp((int32_t)size, DOME_MINIMUM_SIZE, DOME_MAXIMUM_SIZE);
	if (asked_size <= 0)
	{
		size = (size + 255u) / 256u * 256u;
	}
	size &= ~7u;
	if (clouds->dome_texture != NULL && clouds->dome_size == size)
	{
		return true;
	}
	release_texture(&clouds->dome_texture);
	clouds->dome_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, DOME_FORMAT, size, size, 1, 1, clouds->dome_usage);
	clouds->dome_size = clouds->dome_texture != NULL ? size : 0;
	clouds->dome_valid = false;
	// The work aside's picture (clouds.h): the dome's size. What is under
	// way was marched for the dome before: let go
	clouds->job_discard = true;
	release_texture(&clouds->staged_texture);
	gpu_aside_textures(true);
	clouds->staged_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, DOME_FORMAT, size, size, 1, 1,
		SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE);
	gpu_aside_textures(false);
	if (clouds->dome_texture != NULL)
	{
		// Cleared: a new texture holds whatever the memory held before (on
		// some drivers what another texture just let go of), and the dome
		// fills a texel in sixteen at a time, blending with what is there
		size_t bytes = (size_t)size * (size_t)size * 8;
		void *zeros = SDL_calloc(1, bytes);

		if (zeros != NULL)
		{
			gpu_upload_texture(clouds->dome_texture, 0, 0, 0, 0, size, size, zeros, bytes);
			SDL_free(zeros);
		}
		SDL_Log("Volumetric clouds: dome of %u x %u texels (%.0f MB)", size, size, (double)size * size * 8.0 / 1048576.0);
	}
	return clouds->dome_texture != NULL;
}

// The flocks' map (the paint's flocks channel) up to the GPU when it
// changed, and how far they have grown: uniforms for the shaders (flock: the
// layer's bottom, its thickness, the size of each, how many, 0: none at all;
// flock_wind: the wind's direction, for their rows)
static bool update_flocks(clouds_t *clouds, const render_settings_t *settings, const cloud_paint_t *paint, float sky_seconds,
	float flock_out[4], float flock_wind_out[4])
{
	float amount = clamp_float(settings->flock_amount, 0.0f, 1.0f);
	float elapsed = sky_seconds - clouds->flock_clock;
	float wind = degrees_to_radians(settings->wind_direction_degrees);
	float size = clamp_float(settings->flock_size_meters, 20.0f, 5000.0f);

	if (clouds->flock_texture == NULL)
	{
		gpu_aside_textures(true);
		clouds->flock_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8_UNORM, CLOUD_PAINT_SIZE, CLOUD_PAINT_SIZE,
			1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		gpu_aside_textures(false);
		clouds->flock_uploaded = false;
		if (clouds->flock_texture == NULL)
		{
			return false;
		}
	}
	if (!clouds->flock_uploaded || (paint != NULL && paint->revision != clouds->flock_revision))
	{
		uint8_t *texels = SDL_calloc((size_t)CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE, 1);

		if (texels == NULL)
		{
			return false;
		}
		clouds->flock_painted = false;
		if (paint != NULL)
		{
			for (size_t t = 0; t < (size_t)CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE; t++)
			{
				texels[t] = paint->values[t * 4 + CLOUD_PAINT_FLOCKS];
				clouds->flock_painted |= texels[t] != 0;
			}
			clouds->flock_revision = paint->revision;
		}
		gpu_upload_texture(clouds->flock_texture, 0, 0, 0, 0, CLOUD_PAINT_SIZE, CLOUD_PAINT_SIZE, texels,
			(size_t)CLOUD_PAINT_SIZE * CLOUD_PAINT_SIZE);
		SDL_free(texels);
		gpu_flush_uploads();
		clouds->flock_uploaded = true;
	}
	// Growing or dissolving, all of them at once: never past none or all,
	// so turning the trend round turns them at once. A new Amount starts over
	if (amount != clouds->flock_amount_seen)
	{
		clouds->flock_amount_seen = amount;
		clouds->flock_growth = 0.0f;
	}
	if (elapsed > 0.0f && elapsed < 60.0f)
	{
		clouds->flock_growth += clamp_float(settings->flock_trend, -1.0f, 1.0f) * elapsed / FLOCK_TREND_SECONDS;
	}
	clouds->flock_growth = clamp_float(clouds->flock_growth, -amount, 1.0f - amount);
	clouds->flock_clock = sky_seconds;

	flock_out[0] = SDL_max(settings->flock_height_meters, CLOUD_MINIMUM_HEIGHT_METERS);
	flock_out[1] = clamp_float(size * FLOCK_THICKNESS_SHARE, FLOCK_MINIMUM_THICKNESS, FLOCK_MAXIMUM_THICKNESS);
	flock_out[2] = size;
	flock_out[3] = clouds->flock_painted ? clamp_float(amount + clouds->flock_growth, 0.0f, 1.0f) : 0.0f;
	flock_wind_out[0] = SDL_cosf(wind);
	flock_wind_out[1] = SDL_sinf(wind);
	flock_wind_out[2] = clamp_float(settings->flock_density, 0.05f, 4.0f);
	flock_wind_out[3] = clamp_float(settings->flock_shade, 0.0f, 1.0f);
	return true;
}

// IEEE half precision to float
static float half_to_float(uint16_t half)
{
	uint32_t sign = (uint32_t)(half & 0x8000) << 16;
	uint32_t exponent = (half >> 10) & 0x1f;
	uint32_t mantissa = half & 0x3ff;
	uint32_t bits;
	float value;

	if (exponent == 0)
	{
		// (zero, or too small to matter here)
		bits = sign;
	}
	else if (exponent == 31)
	{
		bits = sign | 0x7f800000u | (mantissa << 13);
	}
	else
	{
		bits = sign | ((exponent + 112) << 23) | (mantissa << 13);
	}
	SDL_memcpy(&value, &bits, sizeof(value));
	return value;
}

// How many frames after it was sent for the shadow map is read (the frames
// in flight are fewer)
#define SHADOW_READ_FRAMES 8

// The shadow map sent for, taken once it is surely there
static void read_shadow(clouds_t *clouds)
{
	const uint16_t *mapped;

	if (!clouds->shadow_download_pending || clouds->frame - clouds->shadow_download_frame < SHADOW_READ_FRAMES)
	{
		return;
	}
	clouds->shadow_download_pending = false;
	if (clouds->shadow_read == NULL)
	{
		clouds->shadow_read = SDL_malloc(sizeof(float) * SHADOW_READ_SIZE * SHADOW_READ_SIZE);
	}
	mapped = clouds->shadow_read != NULL ? gpu_readback_map(clouds->shadow_download) : NULL;
	if (mapped == NULL)
	{
		return;
	}
	for (int row = 0; row < SHADOW_READ_SIZE; row++)
	{
		for (int column = 0; column < SHADOW_READ_SIZE; column++)
		{
			// (rgba, 16 bits each: the red)
			clouds->shadow_read[row * SHADOW_READ_SIZE + column] = half_to_float(mapped[4 * ((row * 2) * SHADOW_MAP_SIZE + column * 2)]);
		}
	}
	gpu_readback_unmap(clouds->shadow_download);
	clouds->shadow_read_ready = true;
	clouds->shadows_read++;
}

// The shadow map just made sent for (in the frame's command buffer, after
// the pass that makes it), unless the one before is still on its way
static void send_for_shadow(clouds_t *clouds)
{
	if (clouds->shadow_download_pending)
	{
		return;
	}
	if (clouds->shadow_download == NULL)
	{
		clouds->shadow_download = gpu_readback_create(SHADOW_MAP_SIZE * SHADOW_MAP_SIZE * 4 * sizeof(uint16_t));
		if (clouds->shadow_download == NULL)
		{
			return;
		}
	}
	if (!gpu_readback_texture(clouds->shadow_download, 0, clouds->shadow_texture, 0, 0, 0, 0, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE))
	{
		return;
	}
	clouds->shadow_download_pending = true;
	clouds->shadow_download_frame = clouds->frame;
}

void clouds_shade_read(const clouds_t *clouds, float *mean_out, float *most_out)
{
	double sum = 0.0;

	*mean_out = 0.0f;
	*most_out = 0.0f;
	if (clouds->shadow_read == NULL || !clouds->shadow_read_ready)
	{
		return;
	}
	for (int t = 0; t < SHADOW_READ_SIZE * SHADOW_READ_SIZE; t++)
	{
		sum += (double)clouds->shadow_read[t];
		*most_out = SDL_max(*most_out, clouds->shadow_read[t]);
	}
	*mean_out = (float)(sum / (SHADOW_READ_SIZE * SHADOW_READ_SIZE));
}

float clouds_sun_through(const clouds_t *clouds, const float cloud_parameters[4], const float cloud_motion[3], const float towards_sun[3],
	const float position[3])
{
	float climb;
	float on_sheet_x;
	float on_sheet_z;
	int texel_x;
	int texel_z;

	if (!clouds->shadow_read_ready || clouds->shadow_read == NULL || shadow_for_shading != clouds->shadow_texture || cloud_parameters[2] <= 0.0f)
	{
		return 1.0f;
	}
	// (as cloud_light, clouds.glsl: up to the clouds' base towards the sun
	// over the clouds' planet, cloud_ray_distance in common.glsl; the wind's
	// shift off; the map repeating)
	{
		float radius = CLOUD_PLANET_RADIUS_METERS + position[1];
		float rise = SDL_max(cloud_motion[2] - position[1], 0.0f);
		float across = rise * (2.0f * radius + rise);
		float down = radius * SDL_max(towards_sun[1], 0.0f);

		climb = across / (down + SDL_sqrtf(down * down + across));
	}
	on_sheet_x = position[0] + towards_sun[0] * climb - cloud_motion[0];
	on_sheet_z = position[2] + towards_sun[2] * climb - cloud_motion[1];
	// Between the four texels around the point, as the shaders' sampler
	// reads the texture: a texel of this copy is near a hundred meters of
	// the map, and its nearest alone made the value jump as a cloud's edge
	// went by
	{
		float at_x = on_sheet_x / CLOUD_WEATHER_METERS * (float)SHADOW_READ_SIZE - 0.5f;
		float at_z = on_sheet_z / CLOUD_WEATHER_METERS * (float)SHADOW_READ_SIZE - 0.5f;
		float part_x = at_x - SDL_floorf(at_x);
		float part_z = at_z - SDL_floorf(at_z);
		int next_x;
		int next_z;
		float taken;

		texel_x = (int)SDL_floorf(at_x);
		texel_z = (int)SDL_floorf(at_z);
		texel_x = ((texel_x % SHADOW_READ_SIZE) + SHADOW_READ_SIZE) % SHADOW_READ_SIZE;
		texel_z = ((texel_z % SHADOW_READ_SIZE) + SHADOW_READ_SIZE) % SHADOW_READ_SIZE;
		next_x = (texel_x + 1) % SHADOW_READ_SIZE;
		next_z = (texel_z + 1) % SHADOW_READ_SIZE;
		taken = (clouds->shadow_read[texel_z * SHADOW_READ_SIZE + texel_x] * (1.0f - part_x)
				+ clouds->shadow_read[texel_z * SHADOW_READ_SIZE + next_x] * part_x) * (1.0f - part_z)
			+ (clouds->shadow_read[next_z * SHADOW_READ_SIZE + texel_x] * (1.0f - part_x)
				+ clouds->shadow_read[next_z * SHADOW_READ_SIZE + next_x] * part_x) * part_z;
		return 1.0f - clamp_float(taken, 0.0f, 1.0f) * cloud_parameters[2];
	}
}

// The clouds' block (clouds_volume.glsl)
typedef struct
{
	float base_height;
	float thickness;
	float density;
	float steps;
	float shape_scale;
	float detail_scale;
	float maximum_distance;
	float frame;
	float vertical_factors[4];
	float dome[4];
	float refresh[4];
	float look[4];
	float flock[4];
	float flock_wind[4];
	float planet[4];
} cloud_uniforms_t;

// The work aside under way no more: its fence let go
static void end_job(clouds_t *clouds)
{
	gpu_fence_release(clouds->job_fence);
	clouds->job_fence = NULL;
}

// A pass of the still dome by its number, 64 of them a round (clouds_draw's
// own, the frames'): a band of the blocks' rows, a quarter of them (its
// first block and the one after its last), one of the sixteen texels of
// each block, the round's jitter. Returns its dispatch's groups
static uint32_t still_pass(uint32_t pass, uint32_t cells, float dome[4], float refresh[4])
{
	uint32_t quarter = pass & 3u;
	uint32_t first = quarter * cells / 4u * cells;
	uint32_t end = (quarter + 1u) * cells / 4u * cells;

	refresh[2] = (float)first;
	refresh[3] = (float)end;
	dome[2] = (float)((pass >> 2) & 15u);
	refresh[1] = (float)((pass >> 6) & 1023u);
	return (end - first + 63) / 64;
}

// A frame's share of the dome sent as work aside (clouds.h): the still
// dome's passes owed, all of them, a dispatch each; or the coarse dome
// whole. uniforms: this frame's, its dome and refresh as choose_refresh
// gave them
static bool start_job(clouds_t *clouds, const scene_uniforms_t *scene, cloud_uniforms_t *uniforms, int32_t passes)
{
	SDL_GPUStorageTextureReadWriteBinding written;
	gpu_sampled_texture_t textures[4] =
	{
		{ clouds->shape_texture, gpu.linear_repeat },
		{ clouds->detail_texture, gpu.linear_repeat },
		{ clouds->weather.field_texture, gpu.linear_repeat },
		{ clouds->flock_texture, gpu.linear_repeat },
	};
	uint32_t cells = clouds->dome_size / (uint32_t)uniforms->dome[1];
	bool still = uniforms->dome[1] == 4.0f;
	// (whole sixteenths, the console's cloud_pieces 16: four of these each)
	uint32_t count = still ? (uint32_t)passes * (clouds->whole_sixteenths ? 4u : 1u) : 0u;
	gpu_compute_pass_t *compute;

	if (!gpu_aside_begin())
	{
		return false;
	}
	SDL_zero(written);
	written.texture = clouds->staged_texture;
	compute = gpu_compute_begin_described(&written, 1, NULL, 0);
	if (compute != NULL)
	{
		gpu_compute_pipeline(compute, clouds->aside_pipeline);
		gpu_compute_textures(compute, 0, textures, 4);
		gpu_compute_push_block(0, scene, sizeof(*scene));
		for (uint32_t p = 0; p < count; p++)
		{
			uint32_t groups = still_pass(clouds->pass_count + p, cells, uniforms->dome, uniforms->refresh);

			gpu_compute_push_block(1, uniforms, sizeof(*uniforms));
			gpu_compute_dispatch(compute, groups, 1, 1);
		}
		if (!still)
		{
			gpu_compute_push_block(1, uniforms, sizeof(*uniforms));
			gpu_compute_dispatch(compute, (cells * cells + 63) / 64, 1, 1);
		}
		gpu_compute_end(compute);
	}
	clouds->job_first_pass = clouds->pass_count;
	clouds->job_passes = count;
	clouds->pass_count += count;
	clouds->jobs_passes += count;
	clouds->jobs_coarse += still ? 0u : 1u;
	clouds->job_fence = gpu_aside_submit();
	clouds->job_discard = compute == NULL;
	clouds->job_ticks = SDL_GetTicksNS();
	SDL_memcpy(clouds->job_dome, uniforms->dome, sizeof(clouds->job_dome));
	SDL_memcpy(clouds->job_refresh, uniforms->refresh, sizeof(clouds->job_refresh));
	return clouds->job_fence != NULL;
}

// What the work aside marched put into the dome, by the frame that found
// it done: the same cells, each texel blended with what it held as the
// march itself would have. uniforms: this frame's (a copy: its dome and
// refresh the work's)
static void apply_job(clouds_t *clouds, const scene_uniforms_t *scene, cloud_uniforms_t uniforms)
{
	SDL_GPUStorageTextureReadWriteBinding dome;
	gpu_sampled_texture_t textures[5] =
	{
		{ clouds->shape_texture, gpu.linear_repeat },
		{ clouds->detail_texture, gpu.linear_repeat },
		{ clouds->weather.field_texture, gpu.linear_repeat },
		{ clouds->flock_texture, gpu.linear_repeat },
		{ clouds->staged_texture, gpu.nearest_clamp },
	};
	uint32_t cells;
	gpu_compute_pass_t *compute;

	SDL_memcpy(uniforms.dome, clouds->job_dome, sizeof(uniforms.dome));
	SDL_memcpy(uniforms.refresh, clouds->job_refresh, sizeof(uniforms.refresh));
	cells = clouds->dome_size / (uint32_t)SDL_max(uniforms.dome[1], 1.0f);
	SDL_zero(dome);
	dome.texture = clouds->dome_texture;
	compute = gpu_compute_begin_described(&dome, 1, NULL, 0);
	if (compute == NULL)
	{
		return;
	}
	gpu_compute_pipeline(compute, clouds->apply_pipeline);
	gpu_compute_textures(compute, 0, textures, 5);
	gpu_compute_push_block(0, scene, sizeof(*scene));
	// (the same passes, each its texels; or the coarse dome's cells)
	for (uint32_t p = 0; p < clouds->job_passes; p++)
	{
		uint32_t groups = still_pass(clouds->job_first_pass + p, cells, uniforms.dome, uniforms.refresh);

		gpu_compute_push_block(1, &uniforms, sizeof(uniforms));
		gpu_compute_dispatch(compute, groups, 1, 1);
	}
	if (clouds->job_passes == 0)
	{
		gpu_compute_push_block(1, &uniforms, sizeof(uniforms));
		gpu_compute_dispatch(compute, (cells * cells + 63) / 64, 1, 1);
	}
	gpu_compute_end(compute);
}

gpu_render_pass_t *clouds_draw(clouds_t *clouds, gpu_texture_t *color_texture, gpu_texture_t *depth_texture, uint32_t width,
	uint32_t height, const scene_uniforms_t *scene, const render_settings_t *settings,
	const cloud_paint_t *paint, clouds_work_t work)
{
	gpu_render_pass_t *pass;
	int32_t passes = 1;
	bool shadows_due = false;
	// (in turns: three frames' passes may be owed at each of theirs)
	bool work_turn = work != CLOUDS_WORK_NOT_NOW;
	bool in_parts = work != CLOUDS_WORK_EVERY_FRAME;
	int most_passes = (in_parts ? 3 * DOME_MAXIMUM_PASSES : DOME_MAXIMUM_PASSES) / (clouds->whole_sixteenths ? 4 : 1);
	cloud_uniforms_t uniforms;
	// (the work aside: clouds.h)
	bool aside;
	bool inputs_changed = false;
	bool job_finished = false;
	bool dome_marked = false;
	// (no farther than half the cloud map: a cloud and its copy a map away
	// would be in the sky together)
	float view_meters = clamp_float(settings->cloud_view_kilometers, 1.0f, CLOUD_WEATHER_METERS * 0.0005f) * 1000.0f;

	if (clouds->composite_pipeline == NULL && !clouds->failed)
	{
		clouds->failed = !create(clouds);
		if (clouds->failed)
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Volumetric clouds: cannot make them; the flat ones stay");
		}
		// The noise goes up first
		gpu_flush_uploads();
	}
	if (clouds->composite_pipeline == NULL || gpu.command_buffer == NULL || !make_dome(clouds, settings->cloud_dome_size, height))
	{
		return NULL;
	}
	{
		bool rebuilt;

		if (!cloud_weather_update(&clouds->weather, settings, paint, &rebuilt))
		{
			return NULL;
		}
		if (rebuilt)
		{
			// The new map goes up before the march reads it, and the whole
			// dome follows it (and the shadows)
			gpu_flush_uploads();
			clouds->dome_valid = false;
			inputs_changed = true;
			clouds->job_discard = true;
		}
		// (a new cloud map: its shadows from their first row again)
		if (rebuilt)
		{
			clouds->shadow_rows_made = 0;
		}
		shadows_due = rebuilt || !clouds->shadow_ready || clouds->shadow_rows_made > 0
			|| (double)(SDL_GetTicksNS() - clouds->shadow_ticks) * 1e-9 > SHADOW_REFRESH_SECONDS;
		// (the first one whole and at once: the land has none to read)
		if (clouds->shadow_ready && !work_turn)
		{
			shadows_due = false;
		}
	}

	// (other parts of the clouds left out: the dome and the shadows anew)
	if (clouds->field_debug != settings->cloud_field_debug)
	{
		clouds->field_debug = settings->cloud_field_debug;
		clouds->dome_valid = false;
		clouds->shadow_rows_made = 0;
		shadows_due = true;
	}
	read_shadow(clouds);
	// The work aside (clouds.h). The flocks' picture about to go up anew
	// (update_flocks below), or the clouds' map just gone up: the work
	// under way reads them, and the frame's commands will write them once
	// it is submitted, so it is waited for (rare: the sky painted, a
	// setting moved). Then, the work found done: put into the dome below,
	// once the frame's own numbers are there
	aside = clouds->aside && clouds->aside_pipeline != NULL && clouds->apply_pipeline != NULL && clouds->staged_texture != NULL;
	inputs_changed |= clouds->flock_texture == NULL || !clouds->flock_uploaded || (paint != NULL && paint->revision != clouds->flock_revision);
	if (clouds->job_fence != NULL && (inputs_changed || !aside))
	{
		gpu_fence_wait(clouds->job_fence);
		clouds->jobs_waited++;
		clouds->job_discard |= !aside;
	}
	if (clouds->job_fence != NULL && gpu_fence_done(clouds->job_fence))
	{
		job_finished = !clouds->job_discard && clouds->dome_valid;
		if (job_finished)
		{
			clouds->jobs_done++;
			clouds->jobs_seconds += (double)(SDL_GetTicksNS() - clouds->job_ticks) * 1e-9;
		}
		else
		{
			clouds->jobs_dropped++;
		}
		end_job(clouds);
	}
	uniforms.base_height = SDL_max(settings->cloud_height_meters, CLOUD_MINIMUM_HEIGHT_METERS);
	uniforms.thickness = SDL_max(settings->cloud_thickness_meters, 10.0f);
	// (aside: a share is owed whenever none is under way, whoever's turn
	// the frame is; while one is, the clock's passes are kept)
	if (aside)
	{
		work_turn = clouds->job_fence == NULL && !inputs_changed;
		most_passes = DOME_MAXIMUM_PASSES / (clouds->whole_sixteenths ? 4 : 1);
	}
	choose_refresh(clouds, scene->eye_position, uniforms.base_height, uniforms.base_height + uniforms.thickness, settings, work_turn,
		most_passes, uniforms.dome, uniforms.refresh, &passes);
	uniforms.density = SDL_max(settings->cloud_density, 0.0f) * 0.02f;
	uniforms.steps = (float)SDL_clamp(settings->cloud_steps, CLOUD_MINIMUM_STEPS, 256);
	uniforms.shape_scale = 1.0f / (SHAPE_TILE_METERS * clamp_float(settings->cloud_size, 0.25f, 8.0f));
	uniforms.detail_scale = 1.0f / DETAIL_TILE_METERS;
	uniforms.maximum_distance = SDL_min(MAXIMUM_DISTANCE_METERS, view_meters);
	uniforms.frame = (float)(clouds->frame++ & 1023u);
	// The noises as lumpy upwards as across
	uniforms.vertical_factors[0] = uniforms.shape_scale;
	uniforms.vertical_factors[1] = uniforms.detail_scale;
	uniforms.vertical_factors[2] = view_meters;
	uniforms.vertical_factors[3] = (float)settings->cloud_field_debug;
	uniforms.look[0] = clamp_float(settings->cloud_towers, 0.0f, 1.0f);
	uniforms.look[1] = clamp_float(settings->cloud_base_darkness, 0.0f, 1.0f);
	uniforms.look[2] = clouds->dome_half ? 1.0f : 0.0f;
	uniforms.look[3] = clamp_float(settings->cloud_size, 0.25f, 8.0f);
	uniforms.planet[0] = clamp_float(settings->cloud_horizon_drop_meters, 0.0f, CLOUD_MAXIMUM_HORIZON_DROP_METERS);
	// At night the clouds have only the dark sky's light and the moon's:
	// their light from the sky is let down with the night (the stars'
	// visibility, daylight.h), or they glow gray against the black
	uniforms.planet[1] = 1.0f - CLOUD_NIGHT_DARKENING * SDL_clamp(scene->fog_parameters[1], 0.0f, 1.0f);
	uniforms.planet[2] = 0.0f;
	uniforms.planet[3] = 0.0f;
	if (!update_flocks(clouds, settings, paint, scene->padding[2], uniforms.flock, uniforms.flock_wind))
	{
		return NULL;
	}

	// What the work aside marched, into the dome (not into one about to be
	// marched whole and fine: nothing of it would be left)
	if (job_finished && !(passes > 0 && uniforms.dome[1] == 1.0f))
	{
		gpu_timer_mark_begin(GPU_PASS_CLOUDS_DOME);
		apply_job(clouds, scene, uniforms);
		gpu_timer_mark_end(GPU_PASS_CLOUDS_DOME);
		dome_marked = true;
	}
	// This frame's share of the dome sent as work aside: the still dome's
	// passes or the coarse one. (The whole dome finely, at first or after
	// a jump, is the frame's own below: the picture cannot wait for it;
	// what is under way then was marched for the dome before)
	if (passes > 0 && uniforms.dome[1] == 1.0f)
	{
		clouds->job_discard = true;
	}
	if (aside && passes > 0 && uniforms.dome[1] != 1.0f)
	{
		if (clouds->job_fence == NULL)
		{
			start_job(clouds, scene, &uniforms, passes);
		}
		passes = 0;
	}
	// This frame's share of the dome (none, if the clock says nothing is due)
	if (passes > 0)
	{
		SDL_GPUStorageTextureReadWriteBinding dome;
		gpu_sampled_texture_t textures[4] =
		{
			{ clouds->shape_texture, gpu.linear_repeat },
			{ clouds->detail_texture, gpu.linear_repeat },
			{ clouds->weather.field_texture, gpu.linear_repeat },
			{ clouds->flock_texture, gpu.linear_repeat },
		};
		uint32_t cells = clouds->dome_size / (uint32_t)uniforms.dome[1];
		gpu_compute_pass_t *compute;

		SDL_zero(dome);
		dome.texture = clouds->dome_texture;
		// (once a frame: what the work aside marched was timed above)
		if (!dome_marked)
		{
			gpu_timer_mark_begin(GPU_PASS_CLOUDS_DOME);
		}
		compute = (gpu.command_buffer != NULL ? gpu_compute_begin_described(&dome, 1, NULL, 0) : NULL);
		if (compute == NULL)
		{
			return NULL;
		}
		gpu_compute_pipeline(compute, clouds->dome_pipeline);
		gpu_compute_textures(compute, 0, textures, 4);
		gpu_compute_push_block(0, scene, sizeof(*scene));
		frame_profile_count(uniforms.dome[1] == 4.0f ? FRAME_CLOUD_PASSES : FRAME_CLOUD_WHOLE_DOMES, passes);
		for (int32_t p = 0; p < passes; p++)
		{
			if (uniforms.dome[1] == 4.0f && clouds->whole_sixteenths)
			{
				// (a whole sixteenth a pass, as it was: the console's cloud_pieces 16)
				uniforms.dome[2] = (float)(clouds->pass_count & 15u);
				uniforms.refresh[1] = (float)((clouds->pass_count >> 4) & 1023u);
				uniforms.refresh[3] = 0.0f;
				clouds->pass_count++;
			}
			else if (uniforms.dome[1] == 4.0f)
			{
				// Still: the next of the sixteen texels of each block, and its
				// jitter (a new one each time round the sixteen)
				// (a sixteenth in four passes: a band of the blocks' rows
				// each, its first block and the one after its last)
				uint32_t quarter = clouds->pass_count & 3u;
				uint32_t first = quarter * cells / 4u * cells;
				uint32_t end = (quarter + 1u) * cells / 4u * cells;

				uniforms.refresh[2] = (float)first;
				uniforms.refresh[3] = (float)end;
				uniforms.dome[2] = (float)((clouds->pass_count >> 2) & 15u);
				uniforms.refresh[1] = (float)((clouds->pass_count >> 6) & 1023u);
				clouds->pass_count++;
				gpu_compute_push_block(1, &uniforms, sizeof(uniforms));
				gpu_compute_dispatch(compute, (end - first + 63) / 64, 1, 1);
				continue;
			}
			gpu_compute_push_block(1, &uniforms, sizeof(uniforms));
			gpu_compute_dispatch(compute, (cells * cells + 63) / 64, 1, 1);
		}
		gpu_compute_end(compute);
		if (!dome_marked)
		{
			gpu_timer_mark_end(GPU_PASS_CLOUDS_DOME);
		}
	}

	// The shadows on the land, now and then (their columns of the layer,
	// in the cloud map's frame; the land reads them from the next frame).
	// In parts, a few rows each of the clouds' frames, into the map in
	// use: the cloud map's frame stands still and its clouds change
	// slowly, so the rows made and those still to make differ by what the
	// clouds did in a part of a second
	if (shadows_due)
	{
		uint32_t rows = in_parts && clouds->shadow_ready ? (SHADOW_MAP_SIZE + SHADOW_MAP_PARTS - 1) / SHADOW_MAP_PARTS : SHADOW_MAP_SIZE;
		uint32_t first_row = clouds->shadow_ready ? SDL_min(clouds->shadow_rows_made, (uint32_t)SHADOW_MAP_SIZE) : 0u;

		rows = SDL_min(rows, (uint32_t)SHADOW_MAP_SIZE - first_row);
		uniforms.planet[2] = (float)first_row;
		uniforms.planet[3] = (float)rows;
		SDL_GPUStorageTextureReadWriteBinding shadow;
		gpu_sampled_texture_t textures[4] =
		{
			{ clouds->shape_texture, gpu.linear_repeat },
			{ clouds->detail_texture, gpu.linear_repeat },
			{ clouds->weather.field_texture, gpu.linear_repeat },
			{ clouds->flock_texture, gpu.linear_repeat },
		};
		gpu_compute_pass_t *compute;

		SDL_zero(shadow);
		shadow.texture = clouds->shadow_texture;
		compute = (gpu.command_buffer != NULL ? gpu_compute_begin_described(&shadow, 1, NULL, 0) : NULL);
		if (compute != NULL)
		{
			gpu_timer_mark_begin(GPU_PASS_CLOUDS_SHADOW);
			gpu_compute_pipeline(compute, clouds->shadow_pipeline);
			gpu_compute_textures(compute, 0, textures, 4);
			gpu_compute_push_block(0, scene, sizeof(*scene));
			gpu_compute_push_block(1, &uniforms, sizeof(uniforms));
			gpu_compute_dispatch(compute, (SHADOW_MAP_SIZE * rows + 63) / 64, 1, 1);
			gpu_compute_end(compute);
			gpu_timer_mark_end(GPU_PASS_CLOUDS_SHADOW);
			clouds->shadow_rows_made = first_row + rows;
			// (the last rows: the map is whole again)
			if (clouds->shadow_rows_made >= (uint32_t)SHADOW_MAP_SIZE)
			{
				clouds->shadow_rows_made = 0;
				clouds->shadow_ready = true;
				clouds->shadows_made++;
				clouds->shadow_ticks = SDL_GetTicksNS();
				frame_profile_count(FRAME_CLOUD_SHADOWS, 1);
				shadow_for_shading = clouds->shadow_texture;
				send_for_shadow(clouds);
			}
		}
		uniforms.planet[2] = 0.0f;
		uniforms.planet[3] = 0.0f;
	}

	// Onto the scene
	{
		SDL_GPUColorTargetInfo color;
		gpu_sampled_texture_t textures[2] =
		{
			{ clouds->dome_texture, gpu.linear_clamp },
			{ depth_texture, gpu.nearest_clamp },
		};

		SDL_zero(color);
		color.texture = color_texture;
		color.load_op = SDL_GPU_LOADOP_LOAD;
		color.store_op = SDL_GPU_STOREOP_STORE;
		// (ended by who ends the pass given back: world_render.c)
		gpu_timer_mark_begin(GPU_PASS_CLOUDS_DRAW);
		pass = (gpu.command_buffer != NULL ? gpu_pass_begin_described(&color, 1, NULL) : NULL);
		if (pass == NULL)
		{
			return NULL;
		}
		{
			SDL_GPUViewport viewport = { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };

			gpu_pass_viewport_of(pass, &viewport);
		}
		gpu_push_block(GPU_STAGE_FRAGMENT, 1, &uniforms, sizeof(uniforms));
		gpu_pass_pipeline(pass, clouds->composite_pipeline);
		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, textures, 2);
		gpu_draw(pass, 3, 1, 0, 0);
	}
	return pass;
}
