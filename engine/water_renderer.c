// Water rendering. See water_renderer.h.

#include "lights.h"
#include "water_renderer.h"
#include "profile.h"
#include "clouds.h"
#include "water_gpu.h"

#include <SDL3/SDL.h>

// water_block in data/shaders/water.vert and water.frag (std140)
typedef struct
{
	int32_t step[2];               // x: not used; y: the vertex shader's: cells between this draw's vertices
	int32_t map_size;
	float cell_size;
	float thin_highlight[4];
	float shallow_color[3];
	float clarity_meters;
	float deep_color[3];
	float opacity_per_meter;
	float mud_color[3];
	float foam_speed;
	int32_t tile_overlay;
	float step_blend;
	int32_t reflections;           // 1: the scene's copy is bound (screen space reflections)
	int32_t dome;                  // 0: no volumetric clouds to mirror, 1: their dome of the whole sky, 2: of its upper half
	// The scene's depth (0..1) back to the distance along the view:
	// distance = y / (depth - x); z, w: 1 / the copy's size
	float depth_to_distance[4];
	float ice[4];                  // x 1: the ice is bound (water_ice.h); y: the ripples' choppiness
	// The land and the trees mirrored out to x meters from the eye (the
	// scope's zoom farther), fading out over the last y; beyond, the sky
	// alone (no march: far water is a few pixels of shimmer)
	float reflection_range[4];
	// The big water's mirror (water_mirror.h): x, y 1 / the size of the
	// scene the water is drawn into, z its plane's height (m), w how far
	// from that height the surface still takes it whole (m; twice as far,
	// not at all; 0: no mirror bound)
	float mirror[4];
} water_uniforms_t;

// OpenGL's perspective (math3d.h), its depth taken to 0..1
// (gpu_clip_matrix): depth = x + y / distance; z, w: 1 / the copy's size
static void depth_to_distance(const water_renderer_t *renderer, const camera_t *camera, float out[4])
{
	out[0] = 0.5f - 0.5f * camera->projection.m[10];
	out[1] = 0.5f * camera->projection.m[14];
	out[2] = 1.0f / (float)SDL_max(renderer->scene_width, 1);
	out[3] = 1.0f / (float)SDL_max(renderer->scene_height, 1);
}

// The surface within this of the mirror's plane takes the mirror whole
// (its waves ride about it); by twice this, none of it
#define MIRROR_LEVEL_METERS 0.3f

static float srgb_to_linear(float value)
{
	return SDL_powf(value, 2.2f);
}

// Bits: 1 depth test, 2 depth write, 4 cull back faces, 8 wireframe, 16
// the reflections apart (two more color targets)
static gpu_pipeline_t *water_pipeline(water_renderer_t *renderer, int bits)
{
	// The chunk grid's vertices, and each drawn chunk's origin (per instance)
	static const SDL_GPUVertexBufferDescription chunk_buffers[2] =
	{
		{ 0, sizeof(float) * 2, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
		{ 1, sizeof(int32_t) * 2, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	};
	static const SDL_GPUVertexAttribute chunk_attributes[2] =
	{
		{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0 },
		{ 1, 1, SDL_GPU_VERTEXELEMENTFORMAT_INT2, 0 },
	};
	gpu_shader_t *vertex;
	gpu_shader_t *fragment;
	gpu_pipeline_info_t info;

	if (renderer->pipelines[bits] != NULL || renderer->pipeline_failed[bits])
	{
		return renderer->pipelines[bits];
	}
	vertex = gpu_load_shader("water.vert", 3, 0, 2);
	fragment = gpu_load_shader((bits & 16) != 0 ? "water_split.frag" : "water.frag", 13, LIGHTS_STORAGE_BUFFERS, 2);
	if (vertex != NULL && fragment != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = chunk_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = chunk_attributes;
		info.vertex_attribute_count = 2;
		info.depth_test = (bits & 1) != 0;
		info.depth_write = (bits & 2) != 0;
		info.cull = (bits & 4) != 0 ? SDL_GPU_CULLMODE_BACK : SDL_GPU_CULLMODE_NONE;
		info.fill = (bits & 8) != 0 ? SDL_GPU_FILLMODE_LINE : SDL_GPU_FILLMODE_FILL;
		info.blend = GPU_BLEND_ALPHA;
		if ((bits & 16) != 0)
		{
			info.extra_color_target_count = 2;
			info.extra_color_format = SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT;
		}
		renderer->pipelines[bits] = gpu_make_pipeline(&info, (bits & 16) != 0 ? "water, reflections apart" : "water");
	}
	gpu_release_shader(vertex);
	gpu_release_shader(fragment);
	renderer->pipeline_failed[bits] = renderer->pipelines[bits] == NULL;
	return renderer->pipelines[bits];
}

// The reflections at half size: their shaders (once)
static bool make_split_shaders(water_renderer_t *renderer)
{
	if (renderer->split_failed)
	{
		return false;
	}
	if (renderer->march_pipeline == NULL)
	{
		gpu_compute_layout_t layout;
		gpu_pipeline_info_t info;

		SDL_zero(layout);
		layout.samplers = 4;
		layout.readwrite_storage_textures = 2;
		layout.uniform_buffers = 2;
		layout.threads_x = 64;
		renderer->march_pipeline = gpu_load_compute("water_reflection.comp", &layout);
		SDL_zero(info);
		// (the clouds' full screen triangle)
		info.vertex_shader = gpu_load_shader("clouds.vert", 0, 0, 1);
		info.fragment_shader = gpu_load_shader("water_reflection_apply.frag", 4, 0, 1);
		info.cull = SDL_GPU_CULLMODE_NONE;
		info.no_depth = true;
		info.blend = GPU_BLEND_ADD;
		if (info.vertex_shader != NULL && info.fragment_shader != NULL)
		{
			renderer->apply_pipeline = gpu_make_pipeline(&info, "water reflections");
		}
		if (info.vertex_shader != NULL)
		{
			gpu_release_shader(info.vertex_shader);
		}
		if (info.fragment_shader != NULL)
		{
			gpu_release_shader(info.fragment_shader);
		}
		if (renderer->march_pipeline == NULL || renderer->apply_pipeline == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Water: no reflections at half size (their shaders did not load); every pixel marches");
			renderer->split_failed = true;
			return false;
		}
	}
	return true;
}

// The ripples' tile: this many texels a side, and the slopes' range stored
// (in units of their spread: SNORM 1 is this many)
#define RIPPLE_SIZE 256
#define RIPPLE_SLOPE_RANGE 4.0f

static uint32_t ripple_hash(uint32_t index, uint32_t seed)
{
	uint32_t mixed = index * 1597334673u ^ seed * 2654435761u;

	mixed ^= mixed >> 15;
	mixed *= 2246822519u;
	mixed ^= mixed >> 13;
	return mixed;
}

static float ripple_random(uint32_t index, uint32_t seed)
{
	return (float)(ripple_hash(index, seed) >> 8) / 16777216.0f;
}
// The small ripples: a height of many waves, each its own way, length and
// phase (whole numbers of them across the tile, so it repeats), from 6 to
// 32 a tile (fewer than 6: rounded to a whole number, their ways were few,
// the diagonals among them, and the tile got a grain), turned by the golden
// angle one from the next (every way about as much), the shorter lower
// and less steep; each a little sharpened at its crest
// (exp(0.6 (sin - 1)): narrower crests, wider troughs, as choppy water;
// sharper, every crest caught the glint as a hairline). Value noise showed its
// lattice (diamonds); waves have none. Its slopes (in heights a tile)
// scaled so their spread is 1, with the levels of detail averaged here
// (SNORM cannot be blitted everywhere)
static gpu_texture_t *make_ripple_texture(void)
{
	enum { WAVE_COUNT = 96 };
	float wave_x[WAVE_COUNT];
	float wave_y[WAVE_COUNT];
	float wave_phase[WAVE_COUNT];
	float wave_height[WAVE_COUNT];
	uint32_t levels = gpu_mip_count(RIPPLE_SIZE, RIPPLE_SIZE);
	float *height = SDL_malloc(sizeof(float) * RIPPLE_SIZE * RIPPLE_SIZE);
	float *slope = SDL_malloc(sizeof(float) * 4 * RIPPLE_SIZE * RIPPLE_SIZE);
	int16_t *texels = SDL_malloc(sizeof(int16_t) * 4 * RIPPLE_SIZE * RIPPLE_SIZE);
	gpu_texture_t *texture = NULL;
	double squared_sum = 0.0;
	float scale;

	if (height == NULL || slope == NULL || texels == NULL)
	{
		goto done;
	}
	texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM, RIPPLE_SIZE, RIPPLE_SIZE, 1, levels,
		SDL_GPU_TEXTUREUSAGE_SAMPLER);
	if (texture == NULL)
	{
		goto done;
	}
	for (int i = 0; i < WAVE_COUNT; i++)
	{
		float waves = 6.0f * SDL_powf(5.333f, (float)i / (WAVE_COUNT - 1));
		float angle = 2.39996323f * (float)i + 0.6f * ripple_random((uint32_t)i, 1u);
		float across_x = SDL_roundf(waves * SDL_cosf(angle));
		float across_y = SDL_roundf(waves * SDL_sinf(angle));

		if (across_x == 0.0f && across_y == 0.0f)
		{
			across_x = 1.0f;
		}
		wave_x[i] = 6.2831853f * across_x;
		wave_y[i] = 6.2831853f * across_y;
		wave_phase[i] = 6.2831853f * ripple_random((uint32_t)i, 2u);
		wave_height[i] = SDL_powf(SDL_sqrtf(across_x * across_x + across_y * across_y), -1.6f);
	}
	for (int y = 0; y < RIPPLE_SIZE; y++)
	{
		for (int x = 0; x < RIPPLE_SIZE; x++)
		{
			float u = (float)x / RIPPLE_SIZE;
			float v = (float)y / RIPPLE_SIZE;
			float sum = 0.0f;

			for (int i = 0; i < WAVE_COUNT; i++)
			{
				sum += wave_height[i] * SDL_expf(0.6f * (SDL_sinf(wave_x[i] * u + wave_y[i] * v + wave_phase[i]) - 1.0f));
			}
			height[y * RIPPLE_SIZE + x] = sum;
		}
	}
	for (int y = 0; y < RIPPLE_SIZE; y++)
	{
		for (int x = 0; x < RIPPLE_SIZE; x++)
		{
			int left = (x + RIPPLE_SIZE - 1) % RIPPLE_SIZE;
			int right = (x + 1) % RIPPLE_SIZE;
			int back = (y + RIPPLE_SIZE - 1) % RIPPLE_SIZE;
			int front = (y + 1) % RIPPLE_SIZE;
			float slope_x = (height[y * RIPPLE_SIZE + right] - height[y * RIPPLE_SIZE + left]) * 0.5f * RIPPLE_SIZE;
			float slope_y = (height[front * RIPPLE_SIZE + x] - height[back * RIPPLE_SIZE + x]) * 0.5f * RIPPLE_SIZE;

			slope[(y * RIPPLE_SIZE + x) * 4] = slope_x;
			slope[(y * RIPPLE_SIZE + x) * 4 + 1] = slope_y;
			squared_sum += (double)(slope_x * slope_x + slope_y * slope_y);
		}
	}
	scale = 1.0f / (float)SDL_sqrt(squared_sum / (RIPPLE_SIZE * RIPPLE_SIZE) + 1e-12);
	// Next to each slope its square: averaged down the levels, how much
	// the slopes under a texel of a far level differ (the glint widened by
	// it in the shader, instead of glittering)
	for (int i = 0; i < RIPPLE_SIZE * RIPPLE_SIZE; i++)
	{
		slope[i * 4] *= scale;
		slope[i * 4 + 1] *= scale;
		slope[i * 4 + 2] = slope[i * 4] * slope[i * 4] / RIPPLE_SLOPE_RANGE;
		slope[i * 4 + 3] = slope[i * 4 + 1] * slope[i * 4 + 1] / RIPPLE_SLOPE_RANGE;
	}
	// Each level from the one above, two by two averaged, in place
	for (uint32_t level = 0, size = RIPPLE_SIZE; level < levels; level++, size = SDL_max(size / 2, 1u))
	{
		if (level > 0)
		{
			uint32_t above = size * 2;

			for (uint32_t y = 0; y < size; y++)
			{
				for (uint32_t x = 0; x < size; x++)
				{
					for (int channel = 0; channel < 4; channel++)
					{
						slope[(y * size + x) * 4 + channel] = 0.25f * (slope[((2 * y) * above + 2 * x) * 4 + channel]
							+ slope[((2 * y) * above + 2 * x + 1) * 4 + channel] + slope[((2 * y + 1) * above + 2 * x) * 4 + channel]
							+ slope[((2 * y + 1) * above + 2 * x + 1) * 4 + channel]);
					}
				}
			}
		}
		for (uint32_t i = 0; i < 4 * size * size; i++)
		{
			texels[i] = (int16_t)SDL_lroundf(SDL_clamp(slope[i] / RIPPLE_SLOPE_RANGE, -1.0f, 1.0f) * 32767.0f);
		}
		gpu_upload_texture(texture, level, 0, 0, 0, size, size, texels, sizeof(int16_t) * 4 * size * size);
	}

done:
	SDL_free(height);
	SDL_free(slope);
	SDL_free(texels);
	return texture;
}

bool water_renderer_create(water_renderer_t *renderer)
{
	SDL_zerop(renderer);
	renderer->ripple_texture = make_ripple_texture();
	if (renderer->ripple_texture == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Cannot make the water's ripples: %s", SDL_GetError());
		return false;
	}
	// All that the game draws it with now (water_renderer_draw's bits: from
	// above and from under water, each with its reflections in it and apart;
	// not the wireframe): made as first wanted, the driver's compiler held
	// up the frame. And a broken shader shows at the start
	if (make_split_shaders(renderer))
	{
		(void)water_pipeline(renderer, 1 | 2 | 4 | 16);
		(void)water_pipeline(renderer, 1 | 2 | 16);
	}
	return water_pipeline(renderer, 1 | 2 | 4) != NULL && water_pipeline(renderer, 1 | 2) != NULL;
}

static void release_capture(water_renderer_t *renderer)
{
	if (renderer->scene_color != NULL)
	{
		gpu_release_texture(renderer->scene_color);
	}
	if (renderer->scene_depth != NULL)
	{
		gpu_release_texture(renderer->scene_depth);
	}
	renderer->scene_color = NULL;
	renderer->scene_depth = NULL;
	renderer->scene_width = 0;
	renderer->scene_height = 0;
}

static void release_split_textures(water_renderer_t *renderer)
{
	gpu_texture_t **textures[4] = { &renderer->ray_texture, &renderer->sky_texture, &renderer->seen_texture, &renderer->distance_texture };

	for (int i = 0; i < 4; i++)
	{
		if (*textures[i] != NULL)
		{
			gpu_release_texture(*textures[i]);
		}
		*textures[i] = NULL;
	}
	renderer->split_width = 0;
	renderer->split_height = 0;
}

void water_renderer_destroy(water_renderer_t *renderer)
{
	if (renderer->instance_buffer != NULL)
	{
		gpu_release_buffer(renderer->instance_buffer);
	}
	SDL_free(renderer->instance_staging);
	SDL_free(renderer->instance_levels);
	renderer->instance_levels = NULL;
	renderer->instance_buffer = NULL;
	renderer->instance_staging = NULL;
	renderer->instance_capacity = 0;
	release_capture(renderer);
	release_split_textures(renderer);
	for (int i = 0; i < 32; i++)
	{
		if (renderer->pipelines[i] != NULL)
		{
			gpu_release_pipeline(renderer->pipelines[i]);
		}
	}
	if (renderer->ripple_texture != NULL)
	{
		gpu_release_texture(renderer->ripple_texture);
	}
	if (renderer->march_pipeline != NULL)
	{
		gpu_release_compute_pipeline(renderer->march_pipeline);
	}
	if (renderer->apply_pipeline != NULL)
	{
		gpu_release_pipeline(renderer->apply_pipeline);
	}
	SDL_zerop(renderer);
}

// A chunk's mesh reaches one cell into the next chunk to the right and to
// the front, so it must be drawn if any of those tiles hold water
static bool chunk_has_water(const water_t *water, int chunk_x, int chunk_y)
{
	int last = water->tiles_per_side - 1;
	int next_x = SDL_min(chunk_x + 1, last);
	int next_y = SDL_min(chunk_y + 1, last);

	return water->tile_state[chunk_y * water->tiles_per_side + chunk_x] != WATER_TILE_DRY
		|| water->tile_state[chunk_y * water->tiles_per_side + next_x] != WATER_TILE_DRY
		|| water->tile_state[next_y * water->tiles_per_side + chunk_x] != WATER_TILE_DRY
		|| water->tile_state[next_y * water->tiles_per_side + next_x] != WATER_TILE_DRY;
}

// The box a chunk's water fills: false if it holds none, is out of view or
// past the view distance
static bool chunk_seen(const water_t *water, const terrain_t *terrain, const camera_t *camera, const frustum_t *frustum, int chunk_x,
	int chunk_y)
{
	const terrain_chunk_t *chunk = &terrain->chunks[chunk_y * terrain->chunks_per_side + chunk_x];
	float chunk_extent = (float)TERRAIN_CHUNK_SIZE * terrain->cell_size_meters;
	int32_t tile = chunk_y * water->tiles_per_side + chunk_x;
	vec3_t box_minimum;
	vec3_t box_maximum;

	if (!chunk_has_water(water, chunk_x, chunk_y))
	{
		return false;
	}
	box_minimum = vec3_make((float)chunk_x * chunk_extent, chunk->minimum_height_meters, (float)chunk_y * chunk_extent);
	box_maximum = vec3_make(box_minimum.x + chunk_extent + terrain->cell_size_meters,
		chunk->maximum_height_meters + (float)water->tile_max_depth[tile] * TERRAIN_METERS_PER_HEIGHT_UNIT + 1.0f,
		box_minimum.z + chunk_extent + terrain->cell_size_meters);
	return camera_box_within_view_distance(camera, box_minimum, box_maximum) && frustum_contains_box(frustum, box_minimum, box_maximum);
}

// The water's cells are gone over by blocks of this many a side
#define SEEN_BLOCK_CELLS 8
// ...every one of them, or one in so many each way (see below)
#define SEEN_SPARSE_STEP 4
// Water thinner than this (m) is not seen: the surface fades out below it
static const float SEEN_LEAST_METERS = 0.002f;
// The most deep blocks whose level is kept
#define SEEN_DEEP_MOST 4096
// The deep water at about the nearest's height (within this) gives the
// level: their average
static const float SEEN_SAME_LEVEL_METERS = 0.2f;

void water_renderer_seen(const water_t *water, const terrain_t *terrain, const camera_t *camera, float near_meters, float deep_meters,
	float deep_reach_meters, const hiz_t *occlusion, water_seen_t *seen_out)
{
	// (each deep block's level, kept: found once, gone over again for the average)
	static float deep_levels[SEEN_DEEP_MOST];
	frustum_t frustum = frustum_from_matrix(camera->view_projection);
	float cell = terrain->cell_size_meters;
	float chunk_extent = (float)TERRAIN_CHUNK_SIZE * cell;
	float block_extent = (float)SEEN_BLOCK_CELLS * cell;
	float eye_x = camera->eye_position.x;
	float eye_z = camera->eye_position.z;
	int32_t deep_units = (int32_t)SDL_ceilf(deep_meters * (float)TERRAIN_HEIGHT_UNITS_PER_METER);
	// (thinner, the surface is not drawn: its alpha, water_surface.glsl)
	int32_t least_units = (int32_t)SDL_ceilf(SEEN_LEAST_METERS * (float)TERRAIN_HEIGHT_UNITS_PER_METER);
	int deep_count = 0;
	float nearest_squared = 1e30f;
	float nearest_level = 0.0f;
	double sum = 0.0;
	int count = 0;
	uint64_t start = SDL_GetPerformanceCounter();

	SDL_zerop(seen_out);
	if (water_gpu_depth_texture(water) == NULL)
	{
		return;
	}
	for (int chunk_y = 0; chunk_y < terrain->chunks_per_side; chunk_y++)
	{
		for (int chunk_x = 0; chunk_x < terrain->chunks_per_side; chunk_x++)
		{
			const terrain_chunk_t *chunk;
			float chunk_first_x = (float)chunk_x * chunk_extent;
			float chunk_first_z = (float)chunk_y * chunk_extent;
			float outside_x = SDL_max(SDL_max(chunk_first_x - eye_x, eye_x - (chunk_first_x + chunk_extent)), 0.0f);
			float outside_z = SDL_max(SDL_max(chunk_first_z - eye_z, eye_z - (chunk_first_z + chunk_extent)), 0.0f);
			float outside_squared = outside_x * outside_x + outside_z * outside_z;
			float low;
			float high;
			// Every cell of its blocks is read only while that can still
			// tell something new: no water found yet, or none near yet and
			// the chunk is near. After that only a chunk that may hold deep
			// water within its reach is looked at, a few cells a block (the
			// deep water's level is all that is still wanted of it: reading
			// every cell of every chunk of a lake in view was a millisecond)
			bool all_cells = !seen_out->any || (!seen_out->near && outside_squared <= near_meters * near_meters);
			int32_t step = all_cells ? 1 : SEEN_SPARSE_STEP;

			if (!all_cells && (outside_squared > deep_reach_meters * deep_reach_meters
				|| water->tile_max_depth[chunk_y * water->tiles_per_side + chunk_x] < deep_units))
			{
				continue;
			}
			if (!chunk_seen(water, terrain, camera, &frustum, chunk_x, chunk_y))
			{
				continue;
			}
			chunk = &terrain->chunks[chunk_y * terrain->chunks_per_side + chunk_x];
			low = chunk->minimum_height_meters - 1.0f;
			high = chunk->maximum_height_meters + (float)water->tile_max_depth[chunk_y * water->tiles_per_side + chunk_x] * TERRAIN_METERS_PER_HEIGHT_UNIT
				+ 1.0f;
			// (all the water the chunk can hold hidden: a lake behind a
			// hill, told without reading a cell of it)
			if (occlusion != NULL && hiz_read_hidden(occlusion, vec3_make(chunk_first_x - cell, low, chunk_first_z - cell),
				vec3_make(chunk_first_x + chunk_extent + cell, high, chunk_first_z + chunk_extent + cell)))
			{
				seen_out->hidden++;
				continue;
			}
			for (int block_y = 0; block_y < TERRAIN_CHUNK_SIZE / SEEN_BLOCK_CELLS; block_y++)
			{
				for (int block_x = 0; block_x < TERRAIN_CHUNK_SIZE / SEEN_BLOCK_CELLS; block_x++)
				{
					int32_t first_x = chunk_x * TERRAIN_CHUNK_SIZE + block_x * SEEN_BLOCK_CELLS;
					int32_t first_y = chunk_y * TERRAIN_CHUNK_SIZE + block_y * SEEN_BLOCK_CELLS;
					// (a cell lies round its sample, and the water's mesh
					// reaches a cell past the block's last)
					vec3_t box_minimum = vec3_make(((float)first_x - 1.0f) * cell, low, ((float)first_y - 1.0f) * cell);
					vec3_t box_maximum = vec3_make(box_minimum.x + block_extent + 2.0f * cell, high, box_minimum.z + block_extent + 2.0f * cell);
					int32_t deepest = 0;
					int32_t deepest_surface = 0;
					int32_t lowest_surface = INT32_MAX;
					int32_t highest_surface = INT32_MIN;
					int32_t wet_first_x = INT32_MAX;
					int32_t wet_last_x = INT32_MIN;
					int32_t wet_first_y = INT32_MAX;
					int32_t wet_last_y = INT32_MIN;
					float center_x;
					float center_z;
					float distance_squared;

					// (the block's column in view at all, by the chunk's heights)
					if (!frustum_contains_box(&frustum, box_minimum, box_maximum))
					{
						continue;
					}
					for (int32_t y = first_y + step / 2; y < first_y + SEEN_BLOCK_CELLS && y < water->size; y += step)
					{
						const int32_t *depths = &water->depth[y * water->size];
						const int32_t *heights = &terrain->heights[y * water->size];

						for (int32_t x = first_x + step / 2; x < first_x + SEEN_BLOCK_CELLS && x < water->size; x += step)
						{
							if (depths[x] >= least_units)
							{
								int32_t surface = heights[x] + depths[x];

								wet_first_x = SDL_min(wet_first_x, x);
								wet_last_x = SDL_max(wet_last_x, x);
								wet_first_y = SDL_min(wet_first_y, y);
								wet_last_y = SDL_max(wet_last_y, y);

								lowest_surface = SDL_min(lowest_surface, surface);
								highest_surface = SDL_max(highest_surface, surface);
								if (depths[x] > deepest)
								{
									deepest = depths[x];
									deepest_surface = surface;
								}
							}
						}
					}
					if (deepest <= 0)
					{
						continue;
					}
					// (its water itself in view: a slab from its lowest
					// surface to its highest, over its wet cells alone and
					// what the surface's mesh reaches round them: a cell,
					// or as far as the cells not read go. The block's whole
					// square, with water in a corner of it, was in view
					// where no water was)
					box_minimum = vec3_make((float)(wet_first_x - step) * cell, (float)lowest_surface * TERRAIN_METERS_PER_HEIGHT_UNIT - 0.1f,
						(float)(wet_first_y - step) * cell);
					box_maximum = vec3_make((float)(wet_last_x + step) * cell, (float)highest_surface * TERRAIN_METERS_PER_HEIGHT_UNIT + 0.1f,
						(float)(wet_last_y + step) * cell);
					if (!frustum_contains_box(&frustum, box_minimum, box_maximum))
					{
						continue;
					}
					// (behind a hill, a wood, a house: not water in view)
					if (occlusion != NULL && hiz_read_hidden(occlusion, box_minimum, box_maximum))
					{
						seen_out->hidden++;
						continue;
					}
					center_x = 0.5f * (float)(wet_first_x + wet_last_x) * cell;
					center_z = 0.5f * (float)(wet_first_y + wet_last_y) * cell;
					distance_squared = (center_x - eye_x) * (center_x - eye_x) + (center_z - eye_z) * (center_z - eye_z);
					// (the nearest block of those looked at, for the debug lines)
					if (!seen_out->any || distance_squared < seen_out->block_distance * seen_out->block_distance)
					{
						seen_out->block_x = center_x;
						seen_out->block_z = center_z;
						seen_out->block_distance = SDL_sqrtf(distance_squared);
						seen_out->block_depth = (float)deepest * TERRAIN_METERS_PER_HEIGHT_UNIT;
						seen_out->block_box[0] = box_minimum.x;
						seen_out->block_box[1] = box_minimum.y;
						seen_out->block_box[2] = box_minimum.z;
						seen_out->block_box[3] = box_maximum.x;
						seen_out->block_box[4] = box_maximum.y;
						seen_out->block_box[5] = box_maximum.z;
					}
					seen_out->any = true;
					seen_out->blocks++;
					if (distance_squared <= (near_meters + block_extent) * (near_meters + block_extent))
					{
						seen_out->near = true;
					}
					if (deepest >= deep_units && distance_squared <= (deep_reach_meters + block_extent) * (deep_reach_meters + block_extent))
					{
						float level = (float)deepest_surface * TERRAIN_METERS_PER_HEIGHT_UNIT;

						if (deep_count < SEEN_DEEP_MOST)
						{
							deep_levels[deep_count++] = level;
						}
						if (distance_squared < nearest_squared)
						{
							nearest_squared = distance_squared;
							nearest_level = level;
						}
					}
				}
			}
		}
	}
	seen_out->microseconds = 1e6f * (float)(SDL_GetPerformanceCounter() - start) / (float)SDL_GetPerformanceFrequency();
	if (deep_count == 0)
	{
		return;
	}
	for (int k = 0; k < deep_count; k++)
	{
		if (SDL_fabsf(deep_levels[k] - nearest_level) <= SEEN_SAME_LEVEL_METERS)
		{
			sum += (double)deep_levels[k];
			count++;
		}
	}
	seen_out->deep = true;
	seen_out->deep_level = count > 0 ? (float)(sum / (double)count) : nearest_level;
}

bool water_renderer_capture(water_renderer_t *renderer, gpu_texture_t *color_texture, gpu_texture_t *depth_texture, int width, int height)
{
	gpu_copy_pass_t *copy;
	SDL_GPUTextureLocation source;
	SDL_GPUTextureLocation destination;

	renderer->captured = false;
	if (gpu.command_buffer == NULL || color_texture == NULL || depth_texture == NULL || width <= 0 || height <= 0)
	{
		return false;
	}
	if (renderer->scene_width != width || renderer->scene_height != height || renderer->scene_color == NULL)
	{
		release_capture(renderer);
		renderer->scene_color = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, GPU_SCENE_COLOR_FORMAT, (uint32_t)width, (uint32_t)height, 1, 1,
			SDL_GPU_TEXTUREUSAGE_SAMPLER);
		renderer->scene_depth = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.depth_format, (uint32_t)width, (uint32_t)height, 1, 1,
			SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (renderer->scene_color == NULL || renderer->scene_depth == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Cannot make the water's %d x %d copy of the scene: %s", width, height, SDL_GetError());
			release_capture(renderer);
			return false;
		}
		renderer->scene_width = width;
		renderer->scene_height = height;
	}
	copy = (gpu.command_buffer != NULL ? gpu_copy_begin() : NULL);
	if (copy == NULL)
	{
		return false;
	}
	SDL_zero(source);
	SDL_zero(destination);
	source.texture = color_texture;
	destination.texture = renderer->scene_color;
	gpu_copy_texture_at(copy, &source, &destination, (uint32_t)width, (uint32_t)height);
	source.texture = depth_texture;
	destination.texture = renderer->scene_depth;
	gpu_copy_texture_at(copy, &source, &destination, (uint32_t)width, (uint32_t)height);
	gpu_copy_end(copy);
	renderer->captured = true;
	return true;
}

void water_renderer_prepare(water_renderer_t *renderer, const water_t *water, const terrain_t *terrain, const camera_t *camera,
	const render_settings_t *settings)
{
	float chunk_extent = (float)TERRAIN_CHUNK_SIZE * terrain->cell_size_meters;
	float lod_base = terrain_renderer_lod_base(terrain, settings);
	float eye_height = terrain_renderer_lod_eye_height(terrain, camera);
	int at[TERRAIN_LOD_LEVEL_COUNT];
	frustum_t frustum = frustum_from_matrix(camera->view_projection);
	int chunk_count = terrain->chunks_per_side * terrain->chunks_per_side;

	renderer->instance_count = 0;
	SDL_zeroa(renderer->level_first);
	SDL_zeroa(renderer->level_count);
	if (water_gpu_depth_texture(water) == NULL)
	{
		return;
	}
	if (renderer->instance_capacity < chunk_count)
	{
		uint32_t bytes = (uint32_t)(sizeof(int32_t) * 2 * (size_t)chunk_count);
		int32_t *staging = SDL_realloc(renderer->instance_staging, bytes);

		if (staging == NULL)
		{
			return;
		}
		renderer->instance_staging = staging;
		if (renderer->instance_buffer != NULL)
		{
			gpu_release_buffer(renderer->instance_buffer);
		}
		renderer->instance_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, bytes);
		renderer->instance_capacity = renderer->instance_buffer != NULL ? chunk_count : 0;
		if (renderer->instance_buffer == NULL)
		{
			return;
		}
		SDL_free(renderer->instance_levels);
		renderer->instance_levels = SDL_malloc((size_t)chunk_count * (2 * sizeof(int32_t) + 1));
		if (renderer->instance_levels == NULL)
		{
			renderer->instance_capacity = 0;
			return;
		}
	}
	// The water's own culling: the terrain's visible chunks are boxed by the
	// ground alone, and water stands above it (looking up from under a
	// lake, the ground is out of view while its surface is not)
	for (int chunk_y = 0; chunk_y < terrain->chunks_per_side; chunk_y++)
	{
		for (int chunk_x = 0; chunk_x < terrain->chunks_per_side; chunk_x++)
		{
			if (!chunk_seen(water, terrain, camera, &frustum, chunk_x, chunk_y))
			{
				continue;
			}
			// Its level of detail as the terrain's would be (its nearest
			// point, the eye at a fixed height): far water drawn at every
			// vertex was thousands of triangles to a few pixels, and the
			// surface's vertices are dear (water.vert reads a dozen cells
			// round each)
			int level = 0;

			if (lod_base > 0.0f)
			{
				float minimum_x = (float)chunk_x * chunk_extent;
				float minimum_z = (float)chunk_y * chunk_extent;
				float outside_x = SDL_max(SDL_max(minimum_x - camera->eye_position.x, camera->eye_position.x - (minimum_x + chunk_extent)), 0.0f);
				float outside_z = SDL_max(SDL_max(minimum_z - camera->eye_position.z, camera->eye_position.z - (minimum_z + chunk_extent)), 0.0f);
				float nearest = SDL_sqrtf(outside_x * outside_x + outside_z * outside_z + eye_height * eye_height);
				float threshold = lod_base;

				while (level < TERRAIN_LOD_LEVEL_COUNT - 1 && nearest >= threshold)
				{
					level++;
					threshold *= 2.0f;
				}
			}
			renderer->instance_staging[2 * renderer->instance_count] = chunk_x * TERRAIN_CHUNK_SIZE;
			renderer->instance_staging[2 * renderer->instance_count + 1] = chunk_y * TERRAIN_CHUNK_SIZE;
			renderer->instance_levels[sizeof(int32_t) * 2 * (size_t)renderer->instance_capacity + (size_t)renderer->instance_count] = (uint8_t)level;
			renderer->level_count[level]++;
			renderer->instance_count++;
		}
	}
	if (renderer->instance_count > 0)
	{
		// In runs by level (the origins sorted into the space after the
		// levels, then back)
		int32_t *sorted = (int32_t *)renderer->instance_levels;
		uint8_t *levels = renderer->instance_levels + sizeof(int32_t) * 2 * (size_t)renderer->instance_capacity;

		for (int level = 0, first = 0; level < TERRAIN_LOD_LEVEL_COUNT; level++)
		{
			renderer->level_first[level] = first;
			at[level] = first;
			first += renderer->level_count[level];
		}
		for (int i = 0; i < renderer->instance_count; i++)
		{
			int place = at[levels[i]]++;

			sorted[2 * place] = renderer->instance_staging[2 * i];
			sorted[2 * place + 1] = renderer->instance_staging[2 * i + 1];
		}
		SDL_memcpy(renderer->instance_staging, sorted, sizeof(int32_t) * 2 * (size_t)renderer->instance_count);
		gpu_upload_buffer(renderer->instance_buffer, 0, renderer->instance_staging, sizeof(int32_t) * 2 * (size_t)renderer->instance_count);
	}
}

void water_renderer_draw(water_renderer_t *renderer, gpu_render_pass_t *pass, const water_t *water, const terrain_t *terrain,
	const terrain_renderer_t *terrain_renderer, const camera_t *camera, const render_settings_t *settings,
	const shadow_map_t *shadow, const shadow_map_t *near_shadow, const clouds_t *clouds)
{
	water_uniforms_t uniforms;
	gpu_pipeline_t *pipeline;
	gpu_buffer_binding_t vertex_binding = { terrain_renderer->vertex_buffer, 0 };
	gpu_buffer_binding_t index_binding = { terrain_renderer->index_buffer, 0 };
	gpu_sampled_texture_t vertex_textures[3] =
	{
		{ terrain_renderer->height_texture, gpu.nearest_clamp },
		{ water_gpu_depth_texture(water), gpu.nearest_clamp },
		{ water_gpu_flow_texture(water), gpu.nearest_clamp },
	};
	gpu_texture_t *cloud_shadows = clouds_shadow_texture();
	gpu_sampled_texture_t fragment_textures[3] =
	{
		{ terrain_renderer->materials.variation_texture, gpu.linear_repeat },
		{ terrain_renderer->tile_texture != NULL ? terrain_renderer->tile_texture : terrain_renderer->empty_integer_texture, gpu.nearest_clamp },
		{ cloud_shadows != NULL ? cloud_shadows : terrain_renderer->materials.variation_texture, gpu.linear_repeat },
	};
	bool reflections = renderer->captured && settings->water_reflections;
	gpu_sampled_texture_t reflection_textures[3] =
	{
		{ reflections ? renderer->scene_color : terrain_renderer->materials.variation_texture, gpu.linear_clamp },
		{ reflections ? renderer->scene_depth : terrain_renderer->materials.variation_texture, gpu.nearest_clamp },
		{ clouds != NULL && clouds->dome_texture != NULL ? clouds->dome_texture : terrain_renderer->materials.variation_texture,
			gpu.linear_clamp },
	};
	int bits = 0;

	renderer->captured = false;
	renderer->drawn_chunk_count = 0;
	if (water_gpu_depth_texture(water) == NULL || terrain_renderer->height_texture == NULL)
	{
		return;
	}
	// The surface over the already drawn terrain: its depth tested, so
	// hills hide the water behind them, and written. From under water the
	// surface above is seen from its back.
	bits |= 1 | 2;
	bits |= !camera->underwater ? 4 : 0;
	bits |= terrain_renderer->wireframe ? 8 : 0;
	bits |= renderer->drawing_split ? 16 : 0;
	pipeline = water_pipeline(renderer, bits);
	if (pipeline == NULL)
	{
		pipeline = water_pipeline(renderer, bits & ~8);
	}
	if (pipeline == NULL)
	{
		return;
	}

	SDL_zero(uniforms);
	uniforms.map_size = terrain->size;
	uniforms.cell_size = terrain->cell_size_meters;
	uniforms.thin_highlight[0] = renderer->highlight_thin ? 1.0f : 0.0f;
	uniforms.thin_highlight[1] = renderer->film_meters;
	uniforms.thin_highlight[2] = renderer->thin_meters;
	uniforms.thin_highlight[3] = renderer->moving_speed;
	for (int i = 0; i < 3; i++)
	{
		uniforms.shallow_color[i] = srgb_to_linear(settings->water_shallow_color[i]);
		uniforms.deep_color[i] = srgb_to_linear(settings->water_deep_color[i]);
	}
	uniforms.clarity_meters = SDL_max(settings->water_clarity_meters, 0.01f);
	uniforms.opacity_per_meter = settings->water_opacity_per_meter;
	uniforms.foam_speed = SDL_max(settings->foam_speed_meters_per_second, 0.01f);
	// Muddy water: a fixed brown, deliberately not a setting yet
	uniforms.mud_color[0] = srgb_to_linear(0.42f);
	uniforms.mud_color[1] = srgb_to_linear(0.32f);
	uniforms.mud_color[2] = srgb_to_linear(0.20f);
	uniforms.tile_overlay = terrain_renderer->tile_overlay ? 1 : 0;
	uniforms.step_blend = SDL_clamp(renderer->step_blend, 0.0f, 1.0f);
	uniforms.reflections = reflections ? 1 : 0;
	{
		float reach = settings->water_reflection_meters > 0.0f ? settings->water_reflection_meters * SDL_max(camera->zoom, 1.0f) : 1e9f;

		uniforms.reflection_range[0] = reach;
		uniforms.reflection_range[1] = 0.2f * reach;
		// (the sky alone: the scene's reflections reach nowhere)
		if (renderer->sky_alone)
		{
			uniforms.reflection_range[0] = 0.0f;
			uniforms.reflection_range[1] = 1e-3f;
		}
	}
	uniforms.reflection_range[2] = reflections ? SDL_clamp(settings->water_refraction, 0.0f, 3.0f) : 0.0f;
	uniforms.dome = settings->water_reflections && clouds != NULL && clouds->dome_texture != NULL ? (clouds->dome_half ? 2 : 1) : 0;
	// OpenGL's perspective (math3d.h), its depth taken to 0..1
	// (gpu_clip_matrix): depth = x + y / distance
	depth_to_distance(renderer, camera, uniforms.depth_to_distance);

	gpu_pass_pipeline(pass, pipeline);
	lights_bind(pass);
	gpu_pass_vertex_bindings(pass, 0, &vertex_binding, 1);
	gpu_pass_index_binding(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
	gpu_pass_textures(pass, GPU_STAGE_VERTEX, 0, vertex_textures, 3);
	shadow_map_bind_for_shading(pass, shadow, near_shadow);
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 2, fragment_textures, 3);
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 5, reflection_textures, 3);
	{
		// (none: anything stands in, not read)
		gpu_sampled_texture_t ice = { renderer->ice_texture != NULL ? renderer->ice_texture : terrain_renderer->materials.variation_texture,
			gpu.linear_clamp };

		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 8, &ice, 1);
		uniforms.ice[0] = renderer->ice_texture != NULL ? 1.0f : 0.0f;
	}
	{
		// The sky's occlusion (none: anything stands in, not read: scene
		// sky_occlusion.y 0)
		gpu_sampled_texture_t sky[2] =
		{
			{ terrain_renderer->sky_occlusion_texture != NULL ? terrain_renderer->sky_occlusion_texture : terrain_renderer->materials.variation_texture,
				gpu.linear_clamp },
			{ terrain_renderer->sky_layers_texture != NULL ? terrain_renderer->sky_layers_texture : terrain_renderer->materials.variation_texture,
				gpu.linear_clamp },
		};

		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 9, sky, 2);
	}
	{
		gpu_sampled_texture_t ripples = { renderer->ripple_texture, gpu.linear_repeat };

		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 11, &ripples, 1);
		uniforms.ice[1] = SDL_clamp(settings->water_choppiness, 0.0f, 4.0f);
	}
	{
		// (no mirror: the scene's copy or a stand in, never read)
		gpu_sampled_texture_t mirror = { renderer->mirror_texture != NULL ? renderer->mirror_texture
			: terrain_renderer->materials.variation_texture, gpu.linear_clamp };

		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 12, &mirror, 1);
		uniforms.mirror[0] = 1.0f / (float)SDL_max(renderer->mirror_scene_width, 1);
		uniforms.mirror[1] = 1.0f / (float)SDL_max(renderer->mirror_scene_height, 1);
		uniforms.mirror[2] = renderer->mirror_level;
		uniforms.mirror[3] = renderer->mirror_texture != NULL ? MIRROR_LEVEL_METERS : 0.0f;
	}
	gpu_push_block(GPU_STAGE_FRAGMENT, 1, &uniforms, sizeof(uniforms));

	// The chunks with water in view (water_renderer_prepare), all in one draw
	if (renderer->instance_count > 0 && renderer->instance_buffer != NULL)
	{
		gpu_buffer_binding_t instance_binding = { renderer->instance_buffer, 0 };

		for (int level = 0; level < TERRAIN_LOD_LEVEL_COUNT; level++)
		{
			if (renderer->level_count[level] == 0)
			{
				continue;
			}
			// (its vertices' spacing: a bank vertex looks that far for the
			// water its triangles reach)
			uniforms.step[1] = 1 << level;
			gpu_push_block(GPU_STAGE_VERTEX, 1, &uniforms, sizeof(uniforms));
			instance_binding.offset = (uint32_t)(sizeof(int32_t) * 2 * (size_t)renderer->level_first[level]);
			gpu_pass_vertex_bindings(pass, 1, &instance_binding, 1);
			gpu_draw_indexed(pass, (uint32_t)terrain_renderer->lod_index_count[level], (uint32_t)renderer->level_count[level],
				(uint32_t)terrain_renderer->lod_index_offset[level], 0, 0);
		}
		renderer->drawn_chunk_count += renderer->instance_count;
		frame_profile_count(FRAME_WATER_CHUNKS_DRAWN, renderer->instance_count);
	}
}

// The split's textures at this size
static bool make_split(water_renderer_t *renderer, int width, int height)
{
	if (renderer->split_failed)
	{
		return false;
	}
	if (!make_split_shaders(renderer))
	{
		return false;
	}
	if (renderer->split_width != width || renderer->split_height != height || renderer->ray_texture == NULL)
	{
		uint32_t half_width = (uint32_t)SDL_max((width + 1) / 2, 1);
		uint32_t half_height = (uint32_t)SDL_max((height + 1) / 2, 1);

		release_split_textures(renderer);
		renderer->ray_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, (uint32_t)width,
			(uint32_t)height, 1, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		renderer->sky_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, (uint32_t)width,
			(uint32_t)height, 1, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		renderer->seen_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_FLOAT, half_width, half_height,
			1, 1, SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		renderer->distance_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, half_width, half_height,
			1, 1, SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (renderer->ray_texture == NULL || renderer->sky_texture == NULL || renderer->seen_texture == NULL || renderer->distance_texture == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Water: cannot make the reflections' %d x %d textures: %s", width, height, SDL_GetError());
			release_split_textures(renderer);
			return false;
		}
		renderer->split_width = width;
		renderer->split_height = height;
	}
	return true;
}

bool water_renderer_draw_split(water_renderer_t *renderer, gpu_texture_t *color_texture, gpu_texture_t *depth_texture, int width,
	int height, const scene_uniforms_t *scene, const water_t *water, const terrain_t *terrain,
	const terrain_renderer_t *terrain_renderer, const camera_t *camera, const render_settings_t *settings,
	const shadow_map_t *shadow, const shadow_map_t *near_shadow, const clouds_t *clouds)
{
	SDL_GPUColorTargetInfo colors[3];
	SDL_GPUDepthStencilTargetInfo depth;
	gpu_render_pass_t *pass;
	float uniforms[4];

	if (gpu.command_buffer == NULL || !renderer->captured || !settings->water_reflections || !make_split(renderer, width, height))
	{
		return false;
	}
	// The water, its rays and its skies beside its color
	SDL_zeroa(colors);
	colors[0].texture = color_texture;
	colors[0].load_op = SDL_GPU_LOADOP_LOAD;
	colors[0].store_op = SDL_GPU_STOREOP_STORE;
	colors[1].texture = renderer->ray_texture;
	colors[1].load_op = SDL_GPU_LOADOP_CLEAR;
	colors[1].store_op = SDL_GPU_STOREOP_STORE;
	colors[2].texture = renderer->sky_texture;
	colors[2].load_op = SDL_GPU_LOADOP_CLEAR;
	colors[2].store_op = SDL_GPU_STOREOP_STORE;
	SDL_zero(depth);
	depth.texture = depth_texture;
	depth.load_op = SDL_GPU_LOADOP_LOAD;
	depth.store_op = SDL_GPU_STOREOP_STORE;
	depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
	depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
	pass = (gpu.command_buffer != NULL ? gpu_pass_begin_described(colors, 3, &depth) : NULL);
	if (pass == NULL)
	{
		return false;
	}
	if (renderer->shading_block > 1)
	{
		gpu_pass_shading_rate(pass, (uint32_t)renderer->shading_block, (uint32_t)renderer->shading_block);
	}
	{
		SDL_GPUViewport viewport = { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };

		gpu_pass_viewport_of(pass, &viewport);
	}
	scene_uniforms_push(scene);
	depth_to_distance(renderer, camera, uniforms);
	renderer->drawing_split = true;
	water_renderer_draw(renderer, pass, water, terrain, terrain_renderer, camera, settings, shadow, near_shadow, clouds);
	renderer->drawing_split = false;
	gpu_pass_end(pass);

	// The march, at half size
	{
		SDL_GPUStorageTextureReadWriteBinding targets[2];
		gpu_sampled_texture_t samplers[4] =
		{
			{ renderer->ray_texture, gpu.nearest_clamp },
			{ renderer->sky_texture, gpu.nearest_clamp },
			{ renderer->scene_color, gpu.linear_clamp },
			{ renderer->scene_depth, gpu.nearest_clamp },
		};
		uint32_t texels = (uint32_t)(((width + 1) / 2) * ((height + 1) / 2));
		gpu_compute_pass_t *compute;

		SDL_zeroa(targets);
		targets[0].texture = renderer->seen_texture;
		targets[1].texture = renderer->distance_texture;
		compute = (gpu.command_buffer != NULL ? gpu_compute_begin_described(targets, 2, NULL, 0) : NULL);
		if (compute == NULL)
		{
			return true;
		}
		gpu_compute_pipeline(compute, renderer->march_pipeline);
		gpu_compute_textures(compute, 0, samplers, 4);
		gpu_compute_push_block(0, scene, sizeof(*scene));
		gpu_compute_push_block(1, uniforms, sizeof(uniforms));
		gpu_compute_dispatch(compute, (texels + 63) / 64, 1, 1);
		gpu_compute_end(compute);
	}

	// What it found, in the sky's place
	{
		SDL_GPUColorTargetInfo color;
		gpu_sampled_texture_t samplers[4] =
		{
			{ renderer->ray_texture, gpu.nearest_clamp },
			{ renderer->sky_texture, gpu.nearest_clamp },
			{ renderer->seen_texture, gpu.nearest_clamp },
			{ renderer->distance_texture, gpu.nearest_clamp },
		};

		SDL_zero(color);
		color.texture = color_texture;
		color.load_op = SDL_GPU_LOADOP_LOAD;
		color.store_op = SDL_GPU_STOREOP_STORE;
		pass = (gpu.command_buffer != NULL ? gpu_pass_begin_described(&color, 1, NULL) : NULL);
		if (pass == NULL)
		{
			return true;
		}
		scene_uniforms_push(scene);
		gpu_pass_pipeline(pass, renderer->apply_pipeline);
		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, samplers, 4);
		gpu_draw(pass, 3, 1, 0, 0);
		gpu_pass_end(pass);
	}
	return true;
}
