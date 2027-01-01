// The depth pyramid. See hiz.h.

#include "hiz.h"
#include "profile.h"

#include <SDL3/SDL.h>

// How many levels hiz_build.comp makes; hiz_rest.comp the others
// (TILE_LEVELS in both), and level 0's texels a work group of the first
// takes across (TILE)
#define HIZ_TILE_LEVELS 5
#define HIZ_TILE 16

// As both shaders have it (build_block)
typedef struct
{
	int32_t source[4];
	int32_t levels[HIZ_MAX_LEVELS][4];
} hiz_uniforms_t;

bool hiz_create(hiz_t *hiz)
{
	// The scene's depth sampled, the pyramid's buffer written; the later
	// levels from the buffer alone
	gpu_compute_layout_t build_layout = { 1, 0, 1, 1, HIZ_TILE, 0, 0 };
	gpu_compute_layout_t rest_layout = { 0, 0, 1, 1, 256, 0, 0 };

	SDL_zerop(hiz);
	if (gpu.device == NULL)
	{
		return false;
	}
	hiz->build_pipeline = gpu_load_compute("hiz_build.comp", &build_layout);
	hiz->rest_pipeline = gpu_load_compute("hiz_rest.comp", &rest_layout);
	// A small buffer from the start: the culling always has one to bind
	hiz->buffer_capacity = 256;
	hiz->buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE
			| SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ,
		hiz->buffer_capacity);
	return hiz->build_pipeline != NULL && hiz->rest_pipeline != NULL && hiz->buffer != NULL;
}

void hiz_destroy(hiz_t *hiz)
{
	SDL_free(hiz->read_depths);
	if (gpu.device != NULL)
	{
		for (int slot = 0; slot < HIZ_READ_SLOTS; slot++)
		{
			if (hiz->read_slots[slot].transfer != NULL)
			{
				gpu_readback_release(hiz->read_slots[slot].transfer);
			}
		}
		if (hiz->buffer != NULL)
		{
			gpu_release_buffer(hiz->buffer);
		}
		if (hiz->build_pipeline != NULL)
		{
			gpu_release_compute_pipeline(hiz->build_pipeline);
		}
		if (hiz->rest_pipeline != NULL)
		{
			gpu_release_compute_pipeline(hiz->rest_pipeline);
		}
	}
	SDL_zerop(hiz);
}

// Floats in all the levels of a pyramid whose level 0 is width x height
static uint32_t pyramid_texels(uint32_t width, uint32_t height, uint32_t level_count)
{
	uint32_t total = 0;

	for (uint32_t i = 0; i < level_count; i++)
	{
		total += SDL_max(width >> i, 1u) * SDL_max(height >> i, 1u);
	}
	return total;
}

static bool resize(hiz_t *hiz, uint32_t width, uint32_t height)
{
	uint32_t level_count = SDL_min(gpu_mip_count(width, height), (uint32_t)HIZ_MAX_LEVELS);
	uint32_t bytes = pyramid_texels(width, height, level_count) * (uint32_t)sizeof(float);

	if (bytes > hiz->buffer_capacity)
	{
		gpu_buffer_t *buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE
			| SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, bytes);

		if (buffer == NULL)
		{
			return false;
		}
		gpu_release_buffer(hiz->buffer);
		hiz->buffer = buffer;
		hiz->buffer_capacity = bytes;
	}
	hiz->width = width;
	hiz->height = height;
	hiz->level_count = level_count;
	return true;
}

// The widest level read back: the first no wider than this (a texel of it
// some sixteen of the screen's pixels at 2560 across; 58 KB a frame)
#define READ_WIDEST 192

// The level for the CPU sent for, in the frame's command buffer, after the
// passes that made the pyramid; into this frame's slot (the one taken
// HIZ_READ_FRAMES ago, read by now)
static void send_for_read(hiz_t *hiz, const float view_projection[16])
{
	hiz_read_slot_t *slot = &hiz->read_slots[hiz->read_frame % HIZ_READ_SLOTS];
	int32_t table[HIZ_MAX_LEVELS][4];
	uint32_t level = 0;
	uint32_t bytes;
	gpu_copy_pass_t *copy;
	SDL_GPUBufferRegion source;
	SDL_GPUTransferBufferLocation destination;

	slot->sent = false;
	hiz_level_table(hiz, table);
	while (level + 1 < hiz->level_count && (uint32_t)table[level][1] > READ_WIDEST)
	{
		level++;
	}
	bytes = (uint32_t)table[level][1] * (uint32_t)table[level][2] * (uint32_t)sizeof(float);
	if (bytes == 0)
	{
		return;
	}
	if (slot->transfer == NULL || slot->capacity < bytes)
	{
		SDL_GPUTransferBufferCreateInfo info;

		if (slot->transfer != NULL)
		{
			gpu_readback_release(slot->transfer);
		}
		SDL_zero(info);
		info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
		info.size = bytes;
		slot->transfer = gpu_readback_create(info.size);
		slot->capacity = slot->transfer != NULL ? bytes : 0;
		if (slot->transfer == NULL)
		{
			return;
		}
	}
	copy = (gpu.command_buffer != NULL ? gpu_copy_begin() : NULL);
	if (copy == NULL)
	{
		return;
	}
	SDL_zero(source);
	source.buffer = hiz->buffer;
	source.offset = (uint32_t)table[level][0] * (uint32_t)sizeof(float);
	source.size = bytes;
	SDL_zero(destination);
	destination.transfer_buffer = slot->transfer;
	gpu_copy_read_buffer(copy, &source, &destination);
	gpu_copy_end(copy);
	slot->sent = true;
	slot->frame = hiz->read_frame;
	slot->level = level;
	slot->width = (uint32_t)table[level][1];
	slot->height = (uint32_t)table[level][2];
	slot->base_width = hiz->width;
	slot->base_height = hiz->height;
	SDL_memcpy(slot->view_projection, view_projection, sizeof(slot->view_projection));
}

// How long a level taken stands in for the frames after it, none taken
// since (the pyramid not built: the scene not drawn)
#define READ_OLDEST_FRAMES 8

void hiz_read_update(hiz_t *hiz)
{
	hiz_read_slot_t *slot;
	uint32_t texels;
	const float *mapped;

	hiz->read_frame++;
	hiz->read_age++;
	if (hiz->read_age > READ_OLDEST_FRAMES)
	{
		hiz->read_ready = false;
	}
	if (hiz->read_frame < HIZ_READ_FRAMES)
	{
		return;
	}
	slot = &hiz->read_slots[(hiz->read_frame - HIZ_READ_FRAMES) % HIZ_READ_SLOTS];
	if (!slot->sent || slot->frame != hiz->read_frame - HIZ_READ_FRAMES || slot->transfer == NULL)
	{
		return;
	}
	slot->sent = false;
	texels = slot->width * slot->height;
	if (hiz->read_depths == NULL || hiz->read_capacity < texels)
	{
		float *depths = SDL_realloc(hiz->read_depths, sizeof(float) * texels);

		if (depths == NULL)
		{
			return;
		}
		hiz->read_depths = depths;
		hiz->read_capacity = texels;
	}
	mapped = gpu_readback_map(slot->transfer);
	if (mapped == NULL)
	{
		return;
	}
	SDL_memcpy(hiz->read_depths, mapped, sizeof(float) * texels);
	gpu_readback_unmap(slot->transfer);
	hiz->read_level = slot->level;
	hiz->read_width = slot->width;
	hiz->read_height = slot->height;
	hiz->read_base_width = slot->base_width;
	hiz->read_base_height = slot->base_height;
	gpu_clip_matrix(slot->view_projection, hiz->read_clip.m);
	hiz->read_ready = true;
	hiz->read_age = 0;
}

bool hiz_read_hidden(const hiz_t *hiz, vec3_t minimum, vec3_t maximum)
{
	float least_u = 1e30f;
	float least_v = 1e30f;
	float most_u = -1e30f;
	float most_v = -1e30f;
	float nearest = 1.0f;
	float farthest = 0.0f;
	int32_t first_x;
	int32_t first_y;
	int32_t last_x;
	int32_t last_y;

	if (!hiz->read_ready || hiz->read_depths == NULL)
	{
		return false;
	}
	// (as objects_cull.comp's hidden_by_terrain, but every texel over the
	// outline read, at the one level there is)
	for (int corner = 0; corner < 8; corner++)
	{
		vec4_t clip = mat4_transform(hiz->read_clip, (vec4_t){ (corner & 1) != 0 ? maximum.x : minimum.x,
			(corner & 2) != 0 ? maximum.y : minimum.y, (corner & 4) != 0 ? maximum.z : minimum.z, 1.0f });
		float u;
		float v;

		// Reaching behind that frame's eye: no outline to speak of
		if (clip.w <= 0.01f)
		{
			return false;
		}
		// (texture space: y down)
		u = 0.5f * clip.x / clip.w + 0.5f;
		v = 0.5f - 0.5f * clip.y / clip.w;
		least_u = SDL_min(least_u, u);
		least_v = SDL_min(least_v, v);
		most_u = SDL_max(most_u, u);
		most_v = SDL_max(most_v, v);
		nearest = SDL_min(nearest, clip.z / clip.w);
	}
	// Out of that frame's view, all of it: what was drawn there is not known.
	// Some of it: told by the part that was in view (the rest was off the
	// screen, and is still but for what the camera turned in a few frames: a
	// lake behind a cliff at the screen's edge was taken for seen, for good)
	if (nearest <= 0.0f || most_u <= 0.0f || most_v <= 0.0f || least_u >= 1.0f || least_v >= 1.0f)
	{
		return false;
	}
	least_u = SDL_max(least_u, 0.0f);
	least_v = SDL_max(least_v, 0.0f);
	most_u = SDL_min(most_u, 1.0f);
	most_v = SDL_min(most_v, 1.0f);
	// The texels over the outline: by level 0's, halved level by level (a
	// level's texel covers 2^level of level 0's, the last of a row or
	// column the rest besides)
	first_x = SDL_clamp((int32_t)(least_u * (float)hiz->read_base_width), 0, (int32_t)hiz->read_base_width - 1) >> hiz->read_level;
	first_y = SDL_clamp((int32_t)(least_v * (float)hiz->read_base_height), 0, (int32_t)hiz->read_base_height - 1) >> hiz->read_level;
	last_x = SDL_clamp((int32_t)(most_u * (float)hiz->read_base_width), 0, (int32_t)hiz->read_base_width - 1) >> hiz->read_level;
	last_y = SDL_clamp((int32_t)(most_v * (float)hiz->read_base_height), 0, (int32_t)hiz->read_base_height - 1) >> hiz->read_level;
	first_x = SDL_min(first_x, (int32_t)hiz->read_width - 1);
	first_y = SDL_min(first_y, (int32_t)hiz->read_height - 1);
	last_x = SDL_min(last_x, (int32_t)hiz->read_width - 1);
	last_y = SDL_min(last_y, (int32_t)hiz->read_height - 1);
	for (int32_t y = first_y; y <= last_y; y++)
	{
		const float *row = &hiz->read_depths[(uint32_t)y * hiz->read_width];

		for (int32_t x = first_x; x <= last_x; x++)
		{
			farthest = SDL_max(farthest, row[x]);
		}
		// (seen through already: no need of the rest)
		if (farthest >= nearest)
		{
			return false;
		}
	}
	return nearest > farthest;
}

void hiz_build(hiz_t *hiz, gpu_texture_t *depth_texture, uint32_t width, uint32_t height, const float view_projection[16])
{
	uint32_t base_width = SDL_max((width + 1) / 2, 1u);
	uint32_t base_height = SDL_max((height + 1) / 2, 1u);
	hiz_uniforms_t uniforms;
	SDL_GPUStorageBufferReadWriteBinding destination;
	gpu_compute_pass_t *pass;

	hiz->ready = false;
	if (hiz->build_pipeline == NULL || hiz->rest_pipeline == NULL || depth_texture == NULL || gpu.command_buffer == NULL)
	{
		return;
	}
	if ((hiz->width != base_width || hiz->height != base_height) && !resize(hiz, base_width, base_height))
	{
		return;
	}
	SDL_zero(uniforms);
	uniforms.source[0] = (int32_t)width;
	uniforms.source[1] = (int32_t)height;
	uniforms.source[2] = (int32_t)hiz->level_count;
	hiz_level_table(hiz, uniforms.levels);
	SDL_zero(destination);
	destination.buffer = hiz->buffer;
	// The first levels from the scene's depth, a work group a square of
	// level 0 (what is past the whole squares goes to the last ones)
	pass = gpu_compute_begin_described(NULL, 0, &destination, 1);
	if (pass == NULL)
	{
		return;
	}
	{
		gpu_sampled_texture_t depth = { depth_texture, gpu.nearest_clamp };

		gpu_compute_pipeline(pass, hiz->build_pipeline);
		gpu_compute_textures(pass, 0, &depth, 1);
		gpu_compute_push_block(0, &uniforms, sizeof(uniforms));
		gpu_compute_dispatch(pass, SDL_max(base_width / HIZ_TILE, 1u), SDL_max(base_height / HIZ_TILE, 1u), 1);
		gpu_compute_end(pass);
	}
	// The others, all by one work group
	if (hiz->level_count > HIZ_TILE_LEVELS)
	{
		pass = gpu_compute_begin_described(NULL, 0, &destination, 1);
		if (pass == NULL)
		{
			return;
		}
		gpu_compute_pipeline(pass, hiz->rest_pipeline);
		gpu_compute_push_block(0, &uniforms, sizeof(uniforms));
		gpu_compute_dispatch(pass, 1, 1, 1);
		gpu_compute_end(pass);
	}
	SDL_memcpy(hiz->view_projection, view_projection, sizeof(hiz->view_projection));
	send_for_read(hiz, view_projection);
	hiz->ready = true;
}

void hiz_level_table(const hiz_t *hiz, int32_t table[HIZ_MAX_LEVELS][4])
{
	uint32_t offset = 0;

	SDL_memset(table, 0, sizeof(int32_t) * HIZ_MAX_LEVELS * 4);
	for (uint32_t i = 0; i < hiz->level_count && i < HIZ_MAX_LEVELS; i++)
	{
		uint32_t level_width = SDL_max(hiz->width >> i, 1u);
		uint32_t level_height = SDL_max(hiz->height >> i, 1u);

		table[i][0] = (int32_t)offset;
		table[i][1] = (int32_t)level_width;
		table[i][2] = (int32_t)level_height;
		offset += level_width * level_height;
	}
}

gpu_buffer_t *hiz_buffer(const hiz_t *hiz)
{
	return hiz->buffer;
}
