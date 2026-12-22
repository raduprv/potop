// The fine window of the sky's light round the eye (sky_window.h).

#include "sky_window.h"

#include <SDL3/SDL.h>

#include "gpu_timer.h"
#include "sky_fill.h"

#define WINDOW_TILE_COUNT (SKY_WINDOW_TILES * SKY_WINDOW_TILES)
#define WINDOW_TILE_METERS ((float)SKY_WINDOW_TILE * SKY_WINDOW_TEXEL_METERS)
// The tiles round the eye's own that are laid down (what is read and two
// more: a texel read between two is never another place's), and those
// worked out by rays
#define WINDOW_LAID_TILES ((int)(SKY_WINDOW_SHOWN_METERS / WINDOW_TILE_METERS) + 2)
#define WINDOW_WORKED_TILES ((int)(SKY_WINDOW_WORKED_METERS / WINDOW_TILE_METERS))
#define WINDOW_ORDER_COUNT ((2 * WINDOW_LAID_TILES + 1) * (2 * WINDOW_LAID_TILES + 1))
// How far (in tiles) the eye goes from the window's middle before the
// window is moved round it: as far as the laid tiles stay inside it
#define WINDOW_MOVE_TILES (SKY_WINDOW_TILES / 2 - WINDOW_LAID_TILES - 2)
// The share of the read square's half side past which it melts into the
// coarse map
#define WINDOW_MELT_SHARE 0.75f
// Texels worked out by rays a frame where none is told. (512 never caught
// up with a walk on Radu's card, 1.5 ms in nearly every frame; at 4096
// what comes in is done as it comes, 0.29 ms a frame it works in)
#define WINDOW_TEXELS_A_FRAME 4096
// (sky_occlusion.glsl's SKY_LAYER_HEIGHTS: the coarse map's first layer)
#define WINDOW_FIRST_LAYER_METERS 2.0f

enum
{
	TILE_STALE = 0,
	TILE_LAID,
	TILE_WORKED
};

static int tile_slot(int tile_x, int tile_z)
{
	return (tile_z & (SKY_WINDOW_TILES - 1)) * SKY_WINDOW_TILES + (tile_x & (SKY_WINDOW_TILES - 1));
}

static int SDLCALL nearer_first(const void *a, const void *b)
{
	const int16_t *first = a;
	const int16_t *second = b;
	int first_far = (int)first[0] * first[0] + (int)first[1] * first[1];
	int second_far = (int)second[0] * second[0] + (int)second[1] * second[1];

	return first_far - second_far;
}

// What it needs on the card and beside it, made once
static bool make_ready(sky_window_t *window)
{
	gpu_compute_layout_t layout;

	if (window->failed || !gpu_rays_available() || !gpu_table_available())
	{
		return false;
	}
	if (window->pipeline != NULL)
	{
		return true;
	}
	SDL_zero(layout);
	layout.samplers = 3;
	layout.readonly_storage_buffers = 3;
	layout.readwrite_storage_textures = 1;
	layout.uniform_buffers = 1;
	layout.threads_x = 64;
	window->pipeline = gpu_load_compute("sky_window.comp", &layout);
	window->texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SKY_WINDOW_SIZE, SKY_WINDOW_SIZE, 1, 1,
		SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE);
	window->directions = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)sizeof(float) * 4 * SKY_OCCLUSION_MOST_DIRECTIONS);
	window->laid_tiles = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)sizeof(int32_t) * 2 * WINDOW_TILE_COUNT);
	window->worked_tiles = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)sizeof(int32_t) * 2 * WINDOW_TILE_COUNT);
	window->tile_list = SDL_malloc(sizeof(int32_t) * 2 * WINDOW_TILE_COUNT);
	window->tile_states = SDL_calloc(WINDOW_TILE_COUNT, 1);
	window->tile_order = SDL_malloc(sizeof(int16_t) * 2 * WINDOW_TILE_COUNT);
	if (window->pipeline == NULL || window->texture == NULL || window->directions == NULL || window->laid_tiles == NULL
		|| window->worked_tiles == NULL || window->tile_list == NULL || window->tile_states == NULL || window->tile_order == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky window: no sky_window.comp (shaders not built?) or no memory: none");
		sky_window_destroy(window);
		window->failed = true;
		return false;
	}
	gpu_vram_name(window->texture, "sky window: the light round the eye");
	gpu_vram_name(window->directions, "sky window: the sky's directions");
	gpu_vram_name(window->laid_tiles, "sky window: tiles to lay down");
	gpu_vram_name(window->worked_tiles, "sky window: tiles to work out");
	window->slot = gpu_table_add(window->texture, gpu.linear_repeat_plain);
	window->slot_taken = window->slot != GPU_TABLE_NONE;
	if (!window->slot_taken)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky window: no place for it in the texture table: none");
		sky_window_destroy(window);
		window->failed = true;
		return false;
	}
	// (the places of the tiles near the eye from the eye's, the nearest first)
	window->order_count = 0;
	for (int z = -WINDOW_LAID_TILES; z <= WINDOW_LAID_TILES; z++)
	{
		for (int x = -WINDOW_LAID_TILES; x <= WINDOW_LAID_TILES; x++)
		{
			window->tile_order[2 * window->order_count] = (int16_t)x;
			window->tile_order[2 * window->order_count + 1] = (int16_t)z;
			window->order_count++;
		}
	}
	SDL_qsort(window->tile_order, (size_t)window->order_count, sizeof(int16_t) * 2, nearer_first);
	window->worked_most = (2 * WINDOW_WORKED_TILES + 1) * (2 * WINDOW_WORKED_TILES + 1);
	window->placed = false;
	window->directions_asked = 0;
	return true;
}

void sky_window_destroy(sky_window_t *window)
{
	if (gpu.device != NULL)
	{
		if (window->slot_taken)
		{
			gpu_table_remove(window->slot);
		}
		if (window->pipeline != NULL)
		{
			gpu_release_compute_pipeline(window->pipeline);
		}
		if (window->texture != NULL)
		{
			gpu_release_texture(window->texture);
		}
		if (window->directions != NULL)
		{
			gpu_release_buffer(window->directions);
		}
		if (window->laid_tiles != NULL)
		{
			gpu_release_buffer(window->laid_tiles);
		}
		if (window->worked_tiles != NULL)
		{
			gpu_release_buffer(window->worked_tiles);
		}
	}
	SDL_free(window->tile_list);
	SDL_free(window->tile_states);
	SDL_free(window->tile_order);
	window->slot_taken = false;
	window->pipeline = NULL;
	window->texture = NULL;
	window->directions = NULL;
	window->laid_tiles = NULL;
	window->worked_tiles = NULL;
	window->tile_list = NULL;
	window->tile_states = NULL;
	window->tile_order = NULL;
	window->placed = false;
}

void sky_window_forget(sky_window_t *window)
{
	window->placed = false;
	window->highest_known = false;
	window->cursor = 0;
	window->worked_count = 0;
}

void sky_window_again(sky_window_t *window)
{
	// (what is there stays to be read until its turn comes again)
	for (int i = 0; window->tile_states != NULL && i < WINDOW_TILE_COUNT; i++)
	{
		if (window->tile_states[i] == TILE_WORKED)
		{
			window->tile_states[i] = TILE_LAID;
		}
	}
	window->cursor = 0;
	window->worked_count = 0;
}

bool sky_window_place(sky_window_t *window, const sky_occlusion_t *occlusion, const terrain_t *terrain, vec3_t eye)
{
	int eye_tile[2];
	int first[2];
	bool moved;

	(void)terrain;
	if (!window->on || !occlusion->ready || occlusion->texture == NULL || occlusion->layers_texture == NULL || !make_ready(window))
	{
		window->placed = false;
		return false;
	}
	eye_tile[0] = (int)SDL_floorf(eye.x / WINDOW_TILE_METERS);
	eye_tile[1] = (int)SDL_floorf(eye.z / WINDOW_TILE_METERS);
	// (the eye in another tile: the nearest to it are others)
	if (eye_tile[0] != window->eye_tile[0] || eye_tile[1] != window->eye_tile[1])
	{
		window->cursor = 0;
	}
	window->eye[0] = eye.x;
	window->eye[1] = eye.z;
	window->eye_tile[0] = eye_tile[0];
	window->eye_tile[1] = eye_tile[1];
	// (another coarse map than the tiles were laid down from: all again)
	if (window->occlusion_texture != (const void *)occlusion->texture)
	{
		window->occlusion_texture = occlusion->texture;
		window->placed = false;
	}
	moved = !window->placed || SDL_abs(eye_tile[0] - (window->first_tile[0] + SKY_WINDOW_TILES / 2)) > WINDOW_MOVE_TILES
		|| SDL_abs(eye_tile[1] - (window->first_tile[1] + SKY_WINDOW_TILES / 2)) > WINDOW_MOVE_TILES;
	if (!moved)
	{
		return true;
	}
	first[0] = eye_tile[0] - SKY_WINDOW_TILES / 2;
	first[1] = eye_tile[1] - SKY_WINDOW_TILES / 2;
	// What comes in holds what left on the other side: another place's
	// (told so alone: laid down when the eye comes near it)
	for (int z = first[1]; z < first[1] + SKY_WINDOW_TILES; z++)
	{
		for (int x = first[0]; x < first[0] + SKY_WINDOW_TILES; x++)
		{
			bool was_in = window->placed && x >= window->first_tile[0] && x < window->first_tile[0] + SKY_WINDOW_TILES
				&& z >= window->first_tile[1] && z < window->first_tile[1] + SKY_WINDOW_TILES;
			uint8_t *state = &window->tile_states[tile_slot(x, z)];

			if (!was_in)
			{
				*state = TILE_STALE;
			}
		}
	}
	window->first_tile[0] = first[0];
	window->first_tile[1] = first[1];
	window->cursor = 0;
	window->placed = true;
	return true;
}

void sky_window_scene(const sky_window_t *window, scene_uniforms_t *scene)
{
	// (the texture goes round by the map's own meters: read anywhere, a
	// place's texel is its own; what is read is the square round the eye)
	float side = (float)SKY_WINDOW_SIZE * SKY_WINDOW_TEXEL_METERS;

	SDL_zero(scene->sky_window);
	SDL_zero(scene->sky_window_more);
	if (!window->on || !window->placed || !window->slot_taken)
	{
		return;
	}
	scene->sky_window[0] = window->eye[0];
	scene->sky_window[1] = window->eye[1];
	scene->sky_window[2] = SKY_WINDOW_SHOWN_METERS;
	scene->sky_window[3] = (float)window->slot;
	scene->sky_window_more[0] = 1.0f / side;
	scene->sky_window_more[1] = WINDOW_MELT_SHARE;
	scene->sky_window_more[2] = SKY_WINDOW_OVER_METERS;
}

// One dispatch: the listed tiles laid down from the coarse map, or worked
// out by rays (parts: the objects' parts' records)
static void run_tiles(sky_window_t *window, const sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings,
	gpu_texture_t *height_texture, gpu_buffer_t *parts, gpu_buffer_t *tiles, int count, bool lay)
{
	gpu_written_texture_t written = { window->texture, 0, 0 };
	gpu_sampled_texture_t samplers[3];
	gpu_buffer_t *read_buffers[3];
	gpu_compute_pass_t *pass;
	sky_fill_uniforms_t uniforms;

	gpu_upload_buffer(tiles, 0, window->tile_list, (uint32_t)sizeof(int32_t) * 2 * (uint32_t)count);
	gpu_flush_uploads();
	pass = gpu_compute_begin(&written, 1, NULL, 0);
	if (pass == NULL)
	{
		return;
	}
	SDL_zeroa(samplers);
	samplers[0].texture = height_texture;
	samplers[0].sampler = gpu.nearest_clamp;
	samplers[1].texture = occlusion->texture;
	samplers[1].sampler = gpu.linear_clamp;
	samplers[2].texture = occlusion->layers_texture;
	samplers[2].sampler = gpu.linear_clamp;
	SDL_zero(uniforms);
	uniforms.point_count = count;
	uniforms.direction_count = window->direction_count;
	uniforms.map_size = terrain->size;
	uniforms.ground_size = SKY_WINDOW_SIZE;
	uniforms.cell_size = terrain->cell_size_meters;
	uniforms.highest = window->highest;
	uniforms.terrain_step_cells = SKY_FILL_TERRAIN_STEP_CELLS;
	uniforms.terrain_step_growth = SKY_FILL_TERRAIN_STEP_GROWTH;
	uniforms.ray_meters = window->ray_meters;
	uniforms.leaf_light = SDL_clamp(settings->sky_occlusion_leaf_light, 0.0f, 1.0f);
	uniforms.reflected = SDL_clamp(settings->sky_occlusion_reflected, 0.0f, 1.0f);
	uniforms.least_light = SDL_clamp(window->least_light, 0.0f, 1.0f);
	SDL_memcpy(uniforms.plain_colour, SKY_FILL_PLAIN_COLOUR, sizeof(SKY_FILL_PLAIN_COLOUR));
	uniforms.window[0] = SKY_WINDOW_TEXEL_METERS;
	uniforms.window[1] = SKY_WINDOW_OVER_METERS;
	uniforms.window[2] = lay ? 1.0f : 0.0f;
	uniforms.window[3] = WINDOW_FIRST_LAYER_METERS;
	read_buffers[0] = window->directions;
	// (laying down sends no ray: the records are not read, any buffer does)
	read_buffers[1] = parts != NULL ? parts : window->directions;
	read_buffers[2] = tiles;
	gpu_compute_pipeline(pass, window->pipeline);
	gpu_compute_textures(pass, 0, samplers, 3);
	gpu_compute_read_buffers(pass, 0, read_buffers, 3);
	gpu_compute_push_block(0, &uniforms, sizeof(uniforms));
	gpu_compute_dispatch(pass, (uint32_t)count, 1, 1);
	gpu_compute_end(pass);
}

void sky_window_step(sky_window_t *window, const sky_occlusion_t *occlusion, const terrain_t *terrain, const render_settings_t *settings,
	gpu_texture_t *height_texture, gpu_buffer_t *parts)
{
	int count = 0;
	int budget;
	int worked = 0;

	if (!window->on || !window->placed || height_texture == NULL)
	{
		return;
	}
	if (window->ray_meters <= 0.0f)
	{
		window->ray_meters = SKY_FILL_RAY_METERS;
	}
	if (window->least_light <= 0.0f)
	{
		window->least_light = SKY_FILL_LEAST_LIGHT;
	}
	if (window->texels_a_frame <= 0)
	{
		window->texels_a_frame = WINDOW_TEXELS_A_FRAME;
	}
	if (!window->highest_known)
	{
		float highest = -1e30f;

		for (int row = 0; row < terrain->size; row++)
		{
			for (int column = 0; column < terrain->size; column++)
			{
				highest = SDL_max(highest, terrain_height_meters_clamped(terrain, column, row));
			}
		}
		window->highest = highest;
		window->highest_known = true;
	}
	if (window->directions_asked != settings->sky_occlusion_directions || window->directions_lowest != settings->sky_occlusion_lowest_degrees)
	{
		float directions[SKY_OCCLUSION_MOST_DIRECTIONS][4];

		SDL_zeroa(directions);
		window->direction_count = sky_occlusion_make_directions(directions, settings->sky_occlusion_directions,
			settings->sky_occlusion_lowest_degrees);
		window->directions_asked = settings->sky_occlusion_directions;
		window->directions_lowest = settings->sky_occlusion_lowest_degrees;
		gpu_upload_buffer(window->directions, 0, directions, (uint32_t)sizeof(directions));
		// (other rays: what was worked out, again)
		sky_window_again(window);
	}
	gpu_timer_mark_begin(GPU_PASS_SKY_FILL);
	// What came near the eye: laid down from the coarse map, all of it
	// at once (and those worked out counted, of those to be)
	for (int rank = 0; rank < window->order_count; rank++)
	{
		int x = window->eye_tile[0] + window->tile_order[2 * rank];
		int z = window->eye_tile[1] + window->tile_order[2 * rank + 1];
		uint8_t *state = &window->tile_states[tile_slot(x, z)];

		if (*state == TILE_STALE)
		{
			window->tile_list[2 * count] = x;
			window->tile_list[2 * count + 1] = z;
			count++;
			*state = TILE_LAID;
		}
		else if (*state == TILE_WORKED && SDL_abs(window->tile_order[2 * rank]) <= WINDOW_WORKED_TILES
			&& SDL_abs(window->tile_order[2 * rank + 1]) <= WINDOW_WORKED_TILES)
		{
			worked++;
		}
	}
	if (count > 0)
	{
		run_tiles(window, occlusion, terrain, settings, height_texture, parts, window->laid_tiles, count, true);
	}
	// Some more of the nearer ones worked out by rays, the nearest to the
	// eye first
	budget = SDL_clamp(window->texels_a_frame / (SKY_WINDOW_TILE * SKY_WINDOW_TILE), 1, window->order_count);
	count = 0;
	for (int rank = window->cursor; parts != NULL && rank < window->order_count && count < budget; rank++)
	{
		int x = window->eye_tile[0] + window->tile_order[2 * rank];
		int z = window->eye_tile[1] + window->tile_order[2 * rank + 1];
		uint8_t *state = &window->tile_states[tile_slot(x, z)];

		if (SDL_abs(window->tile_order[2 * rank]) <= WINDOW_WORKED_TILES && SDL_abs(window->tile_order[2 * rank + 1]) <= WINDOW_WORKED_TILES
			&& *state != TILE_WORKED)
		{
			window->tile_list[2 * count] = x;
			window->tile_list[2 * count + 1] = z;
			count++;
			*state = TILE_WORKED;
			worked++;
		}
		// (every tile up to here is seen to, while the eye is in its tile)
		window->cursor = rank + 1;
	}
	window->worked_count = worked;
	if (count > 0)
	{
		run_tiles(window, occlusion, terrain, settings, height_texture, parts, window->worked_tiles, count, false);
	}
	gpu_timer_mark_end(GPU_PASS_SKY_FILL);
}
