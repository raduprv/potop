#include "sky_rays_pack.h"

#include <SDL3/SDL.h>

// Room for count more of size bytes each in a list (doubled as it fills)
static bool grow(void **list, size_t *capacity, size_t have, size_t count, size_t size)
{
	size_t wanted = have + count;
	size_t larger;
	void *moved;

	if (wanted <= *capacity)
	{
		return true;
	}
	larger = SDL_max(wanted, *capacity * 2);
	larger = SDL_max(larger, (size_t)1024);
	moved = SDL_realloc(*list, larger * size);
	if (moved == NULL)
	{
		return false;
	}
	*list = moved;
	*capacity = larger;
	return true;
}

bool sky_rays_geometry_add(sky_rays_geometry_t *geometry, const mesh_bvh_t *bvh, const float *positions, int vertex_count,
	const uint32_t *indices, sky_rays_tree_t *tree_out)
{
	if (bvh == NULL || bvh->nodes == NULL || bvh->node_count <= 0 || bvh->triangle_count <= 0 || positions == NULL || indices == NULL
		|| vertex_count <= 0)
	{
		return false;
	}
	if (!grow((void **)&geometry->node_words, &geometry->node_capacity, geometry->node_count, (size_t)bvh->node_count, sizeof(float) * 8)
		|| !grow((void **)&geometry->triangle_words, &geometry->triangle_capacity, geometry->triangle_count, (size_t)bvh->triangle_count,
			sizeof(uint32_t) * 4)
		|| !grow((void **)&geometry->positions, &geometry->vertex_capacity, geometry->vertex_count, (size_t)vertex_count, sizeof(float) * 3))
	{
		return false;
	}
	tree_out->node_first = (uint32_t)geometry->node_count;
	tree_out->triangle_first = (uint32_t)geometry->triangle_count;
	tree_out->vertex_first = (uint32_t)geometry->vertex_count;
	tree_out->node_count = (uint32_t)bvh->node_count;
	// (a node is 32 bytes, as the shader reads it: its box's least corner
	// and first_index, its greatest and triangle_count)
	SDL_memcpy(geometry->node_words + geometry->node_count * 8, bvh->nodes, sizeof(mesh_bvh_node_t) * (size_t)bvh->node_count);
	for (int k = 0; k < bvh->triangle_count; k++)
	{
		uint32_t triangle = bvh->triangle_order[k];
		uint32_t *words = geometry->triangle_words + (geometry->triangle_count + (size_t)k) * 4;

		words[0] = indices[(size_t)triangle * 3];
		words[1] = indices[(size_t)triangle * 3 + 1];
		words[2] = indices[(size_t)triangle * 3 + 2];
		words[3] = triangle;
	}
	SDL_memcpy(geometry->positions + geometry->vertex_count * 3, positions, sizeof(float) * 3 * (size_t)vertex_count);
	geometry->node_count += (size_t)bvh->node_count;
	geometry->triangle_count += (size_t)bvh->triangle_count;
	geometry->vertex_count += (size_t)vertex_count;
	return true;
}

void sky_rays_geometry_free(sky_rays_geometry_t *geometry)
{
	SDL_free(geometry->node_words);
	SDL_free(geometry->triangle_words);
	SDL_free(geometry->positions);
	SDL_zerop(geometry);
}

static uint32_t float_bits(float value)
{
	uint32_t bits;

	SDL_memcpy(&bits, &value, sizeof(bits));
	return bits;
}

// A word put where a float is (the shader reads it back as the word: never
// held in a float on the way, which may not keep every pattern of bits)
static void put_word(float *where, uint32_t word)
{
	SDL_memcpy(where, &word, sizeof(word));
}

void sky_rays_pack_model(uint32_t words[SKY_RAYS_MODEL_WORDS], const sky_rays_tree_t *tree, uint32_t solid_triangles, uint32_t range_first,
	uint32_t veil_count, uint32_t face_count, const float mean_colour[3])
{
	words[0] = tree->node_first;
	words[1] = tree->triangle_first;
	words[2] = tree->vertex_first;
	words[3] = tree->node_count;
	words[4] = solid_triangles;
	words[5] = range_first;
	words[6] = veil_count;
	words[7] = face_count;
	words[8] = float_bits(mean_colour[0]);
	words[9] = float_bits(mean_colour[1]);
	words[10] = float_bits(mean_colour[2]);
	words[11] = 0;
}

void sky_rays_pack_range(uint32_t words[SKY_RAYS_RANGE_WORDS], uint32_t first_triangle, uint32_t triangle_count, const float colour[3])
{
	words[0] = first_triangle;
	words[1] = triangle_count;
	words[2] = float_bits(colour[0]);
	words[3] = float_bits(colour[1]);
	words[4] = float_bits(colour[2]);
	words[5] = 0;
}

void sky_rays_pack_object(float words[SKY_RAYS_OBJECT_FLOATS], const float place[3], float inverse_scale, const float rotation[4],
	const float middle[3], float radius, uint32_t model, float grid_x, float grid_z, float grid_cell, int grid_columns, int grid_rows)
{
	int from_x = SDL_clamp((int)SDL_floorf((middle[0] - radius - grid_x) / grid_cell), 0, grid_columns - 1);
	int to_x = SDL_clamp((int)SDL_floorf((middle[0] + radius - grid_x) / grid_cell), 0, grid_columns - 1);
	int from_z = SDL_clamp((int)SDL_floorf((middle[2] - radius - grid_z) / grid_cell), 0, grid_rows - 1);
	int to_z = SDL_clamp((int)SDL_floorf((middle[2] + radius - grid_z) / grid_cell), 0, grid_rows - 1);

	words[0] = place[0];
	words[1] = place[1];
	words[2] = place[2];
	words[3] = inverse_scale;
	SDL_memcpy(&words[4], rotation, sizeof(float) * 4);
	words[8] = middle[0];
	words[9] = middle[1];
	words[10] = middle[2];
	words[11] = radius;
	put_word(&words[12], model);
	put_word(&words[13], (uint32_t)from_x | (uint32_t)from_z << 16);
	put_word(&words[14], (uint32_t)to_x | (uint32_t)to_z << 16);
	words[15] = 0.0f;
}

void sky_rays_pack_query(float words[SKY_RAYS_QUERY_FLOATS], const float origin[3], int32_t own, const float normal[3])
{
	words[0] = origin[0];
	words[1] = origin[1];
	words[2] = origin[2];
	put_word(&words[3], (uint32_t)own);
	words[4] = normal[0];
	words[5] = normal[1];
	words[6] = normal[2];
	words[7] = 0.0f;
}
