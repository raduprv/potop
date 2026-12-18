// The sky's light on the ground by the card's own rays (sky_fill.h).

#include "sky_fill.h"

#include <SDL3/SDL.h>

#include "gpu_timer.h"

// sky_fill.comp's fill_block
typedef struct
{
	int32_t first_point;
	int32_t point_count;
	int32_t direction_count;
	int32_t map_size;
	int32_t rect_x;
	int32_t rect_y;
	int32_t rect_width;
	int32_t ground_size;
	float cell_size;
	float highest;
	float terrain_step_cells;
	float terrain_step_growth;
	float ray_meters;
	float leaf_light;
	float reflected;
	float least_light;
	float plain_colour[4];
} fill_uniforms_t;

#define FILL_POINTS_A_FRAME 4096
#define FILL_RAY_METERS 500.0f
#define FILL_LEAST_LIGHT 0.08f
// (as the sky's occlusion's own rays: sky_occlusion_refresh.c)
#define FILL_TERRAIN_STEP_CELLS 0.5f
#define FILL_TERRAIN_STEP_GROWTH 0.04f
static const float FILL_PLAIN_COLOUR[3] = { 0.34f, 0.30f, 0.24f };

static bool load_pipeline(sky_fill_t *fill)
{
	gpu_compute_layout_t layout;

	if (fill->pipeline != NULL)
	{
		return true;
	}
	if (fill->failed || !gpu_rays_available())
	{
		return false;
	}
	SDL_zero(layout);
	layout.samplers = 1;
	layout.readonly_storage_buffers = 2;
	layout.readwrite_storage_buffers = 1;
	layout.uniform_buffers = 1;
	layout.threads_x = 64;
	fill->pipeline = gpu_load_compute("sky_fill.comp", &layout);
	if (fill->pipeline == NULL)
	{
		fill->failed = true;
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky fill: no sky_fill.comp (shaders not built?)");
		return false;
	}
	return true;
}

static void release_work(sky_fill_t *fill)
{
	if (gpu.device == NULL)
	{
		return;
	}
	if (fill->fence != NULL)
	{
		gpu_fence_wait(fill->fence);
		gpu_fence_release(fill->fence);
		fill->fence = NULL;
	}
	if (fill->download != NULL)
	{
		gpu_readback_release(fill->download);
		fill->download = NULL;
	}
	if (fill->results != NULL)
	{
		gpu_release_buffer(fill->results);
		fill->results = NULL;
	}
	if (fill->directions != NULL)
	{
		gpu_release_buffer(fill->directions);
		fill->directions = NULL;
	}
	fill->working = false;
}

void sky_fill_stop(sky_fill_t *fill)
{
	if (fill->working && gpu.device != NULL)
	{
		// (what was recorded and not sent yet may still use the buffers)
		gpu_submit_work(NULL);
	}
	release_work(fill);
}

void sky_fill_destroy(sky_fill_t *fill)
{
	sky_fill_stop(fill);
	if (fill->pipeline != NULL && gpu.device != NULL)
	{
		gpu_release_compute_pipeline(fill->pipeline);
	}
	fill->pipeline = NULL;
}

bool sky_fill_start(sky_fill_t *fill, const sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings, float x, float z,
	float half_side_meters, int points_a_frame, float ray_meters)
{
	float directions[SKY_OCCLUSION_MOST_DIRECTIONS][4];
	float texel_meters;
	float highest = -1e30f;
	int first_x;
	int first_y;
	int last_x;
	int last_y;

	if (fill->working || !occlusion->ready || occlusion->ground_size <= 0 || occlusion->map_size <= 0 || sky_occlusion_refresh_busy(occlusion)
		|| !load_pipeline(fill))
	{
		return false;
	}
	// The ground's texels the square covers, out to whole blocks of four
	texel_meters = (float)occlusion->map_size * terrain->cell_size_meters / (float)occlusion->ground_size;
	first_x = (int)SDL_floorf((x - half_side_meters) / texel_meters) & ~3;
	first_y = (int)SDL_floorf((z - half_side_meters) / texel_meters) & ~3;
	last_x = ((int)SDL_ceilf((x + half_side_meters) / texel_meters) + 3) & ~3;
	last_y = ((int)SDL_ceilf((z + half_side_meters) / texel_meters) + 3) & ~3;
	first_x = SDL_clamp(first_x, 0, occlusion->ground_size - 4);
	first_y = SDL_clamp(first_y, 0, occlusion->ground_size - 4);
	last_x = SDL_clamp(last_x, first_x + 4, occlusion->ground_size);
	last_y = SDL_clamp(last_y, first_y + 4, occlusion->ground_size);
	fill->rect_x = first_x;
	fill->rect_y = first_y;
	fill->rect_width = last_x - first_x;
	fill->rect_height = last_y - first_y;
	fill->point_count = fill->rect_width * fill->rect_height;
	fill->next_point = 0;
	fill->points_a_frame = points_a_frame > 0 ? SDL_clamp(points_a_frame, 64, 1 << 20) : FILL_POINTS_A_FRAME;
	fill->ray_meters = ray_meters > 0.0f ? ray_meters : FILL_RAY_METERS;
	if (fill->least_light <= 0.0f)
	{
		fill->least_light = FILL_LEAST_LIGHT;
	}
	fill->frames = 0;
	// (the land's highest point: a ray above it has got away)
	for (int row = 0; row < terrain->size; row++)
	{
		for (int column = 0; column < terrain->size; column++)
		{
			highest = SDL_max(highest, terrain_height_meters_clamped(terrain, column, row));
		}
	}
	fill->highest = highest;
	fill->direction_count = sky_occlusion_make_directions(directions, settings->sky_occlusion_directions, settings->sky_occlusion_lowest_degrees);
	fill->directions = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)sizeof(directions));
	fill->results = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, (uint32_t)((size_t)fill->point_count * sizeof(float) * 4));
	if (fill->directions == NULL || fill->results == NULL)
	{
		release_work(fill);
		return false;
	}
	gpu_vram_name(fill->directions, "sky fill: the sky's directions");
	gpu_vram_name(fill->results, "sky fill: what comes of the texels");
	gpu_upload_buffer(fill->directions, 0, directions, (uint32_t)sizeof(directions));
	fill->start_counter = SDL_GetPerformanceCounter();
	fill->card_milliseconds = 0.0;
	fill->told_in_frames = 0;
	fill->told_texel_meters = texel_meters;
	fill->working = true;
	SDL_Log("Sky fill: %d x %d texels of the ground (%.2f m each, %.0f x %.0f m), %d a frame, %d rays each of %.0f m through the objects; "
		"gpu_times' sky: fill is what %d texels cost",
		fill->rect_width, fill->rect_height, (double)texel_meters, (double)((float)fill->rect_width * texel_meters),
		(double)((float)fill->rect_height * texel_meters), fill->points_a_frame, fill->direction_count, (double)fill->ray_meters,
		fill->points_a_frame);
	return true;
}

void sky_fill_step(sky_fill_t *fill, const sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings,
	gpu_texture_t *height_texture, gpu_buffer_t *parts)
{
	SDL_GPUStorageBufferReadWriteBinding target;
	gpu_sampled_texture_t sampler;
	gpu_compute_pass_t *pass;
	gpu_buffer_t *read_buffers[2];
	fill_uniforms_t uniforms;
	int count;

	if (!fill->working || fill->next_point >= fill->point_count || height_texture == NULL || parts == NULL || fill->pipeline == NULL)
	{
		return;
	}
	count = SDL_min(fill->points_a_frame, fill->point_count - fill->next_point);
	// (the directions put up at the start go first)
	gpu_flush_uploads();
	SDL_zero(target);
	target.buffer = fill->results;
	gpu_timer_mark_begin(GPU_PASS_SKY_FILL);
	pass = gpu_compute_begin_described(NULL, 0, &target, 1);
	if (pass == NULL)
	{
		gpu_timer_mark_end(GPU_PASS_SKY_FILL);
		return;
	}
	SDL_zero(sampler);
	sampler.texture = height_texture;
	sampler.sampler = gpu.nearest_clamp;
	SDL_zero(uniforms);
	uniforms.first_point = fill->next_point;
	uniforms.point_count = count;
	uniforms.direction_count = fill->direction_count;
	uniforms.map_size = terrain->size;
	uniforms.rect_x = fill->rect_x;
	uniforms.rect_y = fill->rect_y;
	uniforms.rect_width = fill->rect_width;
	uniforms.ground_size = occlusion->ground_size;
	uniforms.cell_size = terrain->cell_size_meters;
	uniforms.highest = fill->highest;
	uniforms.terrain_step_cells = FILL_TERRAIN_STEP_CELLS;
	uniforms.terrain_step_growth = FILL_TERRAIN_STEP_GROWTH;
	uniforms.ray_meters = fill->ray_meters;
	uniforms.leaf_light = SDL_clamp(settings->sky_occlusion_leaf_light, 0.0f, 1.0f);
	uniforms.reflected = SDL_clamp(settings->sky_occlusion_reflected, 0.0f, 1.0f);
	uniforms.least_light = SDL_clamp(fill->least_light, 0.0f, 1.0f);
	SDL_memcpy(uniforms.plain_colour, FILL_PLAIN_COLOUR, sizeof(FILL_PLAIN_COLOUR));
	read_buffers[0] = fill->directions;
	read_buffers[1] = parts;
	gpu_compute_pipeline(pass, fill->pipeline);
	gpu_compute_textures(pass, 0, &sampler, 1);
	gpu_compute_read_buffers(pass, 0, read_buffers, 2);
	gpu_compute_push_block(0, &uniforms, sizeof(uniforms));
	gpu_compute_dispatch(pass, (uint32_t)((count + 63) / 64), 1, 1);
	gpu_compute_end(pass);
	gpu_timer_mark_end(GPU_PASS_SKY_FILL);
	fill->next_point += count;
	fill->frames++;
}

// What came of the texels put into the sky's occlusion: how much comes
// (the most of red, green and blue) and its colour, as the occlusion's own
// rays leave them (sky_occlusion_refresh.c's put_ground)
static void put_results(sky_fill_t *fill, sky_occlusion_t *occlusion, const float *results)
{
	size_t texels = (size_t)fill->point_count;
	uint8_t *ground = SDL_malloc(texels);
	uint8_t *hue = SDL_malloc(texels * 3);
	int risen = 0;
	int shut = 0;
	double sum = 0.0;

	if (ground == NULL || hue == NULL)
	{
		SDL_free(ground);
		SDL_free(hue);
		return;
	}
	for (size_t i = 0; i < texels; i++)
	{
		const float *light = &results[i * 4];
		float most = SDL_max(light[0], SDL_max(light[1], light[2]));

		ground[i] = (uint8_t)(SDL_clamp(most, 0.0f, 1.0f) * 255.0f + 0.5f);
		for (int k = 0; k < 3; k++)
		{
			hue[i * 3 + (size_t)k] = (uint8_t)(SDL_clamp(most > 1e-6f ? light[k] / most : 1.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
		}
		risen += light[3] > 1.5f ? 1 : 0;
		shut += light[3] < 0.5f ? 1 : 0;
		sum += (double)most;
	}
	sky_occlusion_patch(occlusion, fill->rect_x, fill->rect_y, fill->rect_width, fill->rect_height, ground, hue, 0, 0, 0, 0, NULL, NULL);
	SDL_Log("Sky fill: done, %d texels in %d frames (%.2f s by the clock, the frames' own time in it); on average %.2f of the sky's light; "
		"%d texels taken up out of a thing, %d that could not be",
		fill->point_count, fill->frames, (double)(SDL_GetPerformanceCounter() - fill->start_counter) / (double)SDL_GetPerformanceFrequency(),
		sum / (double)SDL_max(texels, (size_t)1), risen, shut);
	SDL_free(ground);
	SDL_free(hue);
	// (the card's clock tells of a frame some frames after it: its cost
	// is told once those have come)
	fill->told_texels = fill->point_count;
	fill->told_frames = fill->frames;
	fill->told_in_frames = 2 * GPU_TIMER_LATENCY + 2;
}

void sky_fill_between_frames(sky_fill_t *fill, sky_occlusion_t *occlusion, double card_sum)
{
	// What the card's clock added for it since last frame (the sum falls
	// back to nothing when the console's gpu_times is asked)
	if (fill->working || fill->told_in_frames > 0)
	{
		fill->card_milliseconds += card_sum >= fill->timer_seen ? card_sum - fill->timer_seen : card_sum;
	}
	fill->timer_seen = card_sum;
	if (fill->told_in_frames > 0 && --fill->told_in_frames == 0 && fill->told_texels > 0)
	{
		double texel_microseconds = fill->card_milliseconds * 1000.0 / (double)fill->told_texels;
		double texels_a_meter = 1.0 / (double)(fill->told_texel_meters * fill->told_texel_meters);

		SDL_Log("Sky fill: the card's %.3f ms for the %d texels, %.3f ms a frame of the %d: %.3f microseconds a texel, %.2f a square meter "
			"at these %.2f m texels (%.2f at 0.25 m)",
			fill->card_milliseconds, fill->told_texels, fill->card_milliseconds / (double)SDL_max(fill->told_frames, 1), fill->told_frames,
			texel_microseconds, texel_microseconds * texels_a_meter, (double)fill->told_texel_meters, texel_microseconds * 16.0);
	}
	if (!fill->working || gpu.device == NULL || fill->next_point < fill->point_count)
	{
		return;
	}
	// On their way back: there yet?
	if (fill->fence != NULL)
	{
		const void *mapped;

		if (!gpu_fence_done(fill->fence))
		{
			return;
		}
		gpu_fence_release(fill->fence);
		fill->fence = NULL;
		mapped = gpu_readback_map(fill->download);
		if (mapped != NULL)
		{
			put_results(fill, occlusion, mapped);
			gpu_readback_unmap(fill->download);
		}
		else
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky fill: what came of the texels could not be read");
		}
		release_work(fill);
		return;
	}
	// Every texel asked: sent for
	{
		gpu_copy_pass_t *copy;
		SDL_GPUBufferRegion source;
		SDL_GPUTransferBufferLocation destination;
		uint32_t size = (uint32_t)((size_t)fill->point_count * sizeof(float) * 4);

		fill->download = gpu_readback_create(size);
		if (fill->download == NULL)
		{
			release_work(fill);
			return;
		}
		copy = gpu_copy_begin();
		SDL_zero(source);
		source.buffer = fill->results;
		source.size = size;
		SDL_zero(destination);
		destination.transfer_buffer = fill->download;
		gpu_copy_read_buffer(copy, &source, &destination);
		gpu_copy_end(copy);
		gpu_submit_work(&fill->fence);
		if (fill->fence == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky fill: the texels could not be sent for");
			release_work(fill);
		}
	}
}
