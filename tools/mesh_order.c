// The order of a mesh's triangles and vertices: see mesh_order.h

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "mesh_order.h"

#define NONE 0xFFFFFFFFu

// Forsyth's numbers
#define CACHE_SIZE 32                      // last used first, while ordering
#define CACHE_DECAY 1.5f
#define LAST_TRIANGLE_SCORE 0.75f
#define VALENCE_SCALE 2.0f
#define VALENCE_POWER 0.5f
#define MOST_VALENCE 64                    // counted apart; above it all score the same

bool mesh_order_range(const prop_mesh_t *mesh, int material, int level, size_t *first_out, size_t *count_out)
{
	const prop_material_t *of = &mesh->materials[material];

	*first_out = of->first_index;
	*count_out = of->own_index_count;
	for (int k = 0; k < level; k++)
	{
		*first_out += *count_out;
		*count_out = of->lod_index_count[k];
	}
	return *count_out >= 3 && *first_out + *count_out <= mesh->index_count;
}

static uint32_t hash_position(const float position[3])
{
	uint32_t bits[3];
	uint32_t hash;

	memcpy(bits, position, sizeof(bits));
	hash = bits[0] * 0x9E3779B1u ^ bits[1] * 0x85EBCA77u ^ bits[2] * 0xC2B2AE3Du;
	hash ^= hash >> 15;
	hash *= 0x2C1B3C6Du;
	return hash ^ (hash >> 13);
}

bool mesh_order_measure(const prop_mesh_t *mesh, int material, int level, mesh_order_measure_t *measure_out)
{
	uint32_t *entered = NULL;              // each vertex's number among the misses (0: not worked out yet)
	uint32_t *table = NULL;                // the positions met
	size_t table_size = 1024;
	size_t first;
	size_t count;

	memset(measure_out, 0, sizeof(*measure_out));
	if (!mesh_order_range(mesh, material, level, &first, &count))
	{
		return false;
	}
	while (table_size < count * 2)
	{
		table_size *= 2;
	}
	entered = calloc(mesh->vertex_count, sizeof(*entered));
	table = malloc(table_size * sizeof(*table));
	if (entered == NULL || table == NULL)
	{
		free(entered);
		free(table);
		return false;
	}
	memset(table, 0xFF, table_size * sizeof(*table));
	for (size_t i = first; i < first + count; i++)
	{
		uint32_t vertex = mesh->indices[i];

		if (entered[vertex] == 0)
		{
			const float *position = mesh->vertices[vertex].position;
			size_t slot = hash_position(position) & (table_size - 1);

			measure_out->vertices++;
			while (table[slot] != NONE && memcmp(mesh->vertices[table[slot]].position, position, sizeof(float) * 3) != 0)
			{
				slot = (slot + 1) & (table_size - 1);
			}
			measure_out->places += table[slot] == NONE ? 1 : 0;
			table[slot] = vertex;
		}
		// (still kept: fewer than the cache's size came in since it did)
		if (entered[vertex] == 0 || measure_out->misses - entered[vertex] >= MESH_ORDER_MEASURED_CACHE)
		{
			measure_out->misses++;
			entered[vertex] = (uint32_t)measure_out->misses;
		}
	}
	measure_out->triangles = count / 3;
	free(entered);
	free(table);
	return true;
}

// ---------------------------------------------------------------------------

typedef struct
{
	uint32_t first_triangle;               // in the list of all vertices' triangles
	uint32_t triangles_left;               // not yet drawn: they are first in its part of the list
	int place;                             // in the cache (-1: not in it)
	float score;
} order_vertex_t;

typedef struct
{
	float by_place[CACHE_SIZE];
	float by_valence[MOST_VALENCE + 1];
} order_scores_t;

static void make_scores(order_scores_t *scores)
{
	for (int i = 0; i < CACHE_SIZE; i++)
	{
		// (the last triangle's corners all the same: or it would go on in a
		// strip, round and round)
		scores->by_place[i] = i < 3 ? LAST_TRIANGLE_SCORE : powf(1.0f - (float)(i - 3) / (float)(CACHE_SIZE - 3), CACHE_DECAY);
	}
	scores->by_valence[0] = 0.0f;
	for (int i = 1; i <= MOST_VALENCE; i++)
	{
		// (few triangles left: finish with it, no lone ones left behind)
		scores->by_valence[i] = VALENCE_SCALE * powf((float)i, -VALENCE_POWER);
	}
}

static float score_of(const order_scores_t *scores, const order_vertex_t *vertex)
{
	if (vertex->triangles_left == 0)
	{
		return -1.0f;
	}
	return (vertex->place >= 0 ? scores->by_place[vertex->place] : 0.0f)
		+ scores->by_valence[vertex->triangles_left < MOST_VALENCE ? vertex->triangles_left : MOST_VALENCE];
}

// One range's triangles; corners: its indices, renumbered from 0
static bool order_range(uint32_t *indices, size_t index_count, uint32_t *numbers, const order_scores_t *scores)
{
	size_t triangle_count = index_count / 3;
	size_t vertex_count = 0;
	uint32_t *corners = malloc(index_count * sizeof(*corners));
	uint32_t *before = malloc(index_count * sizeof(*before));
	order_vertex_t *vertices = calloc(index_count, sizeof(*vertices));
	uint32_t *lists = malloc(index_count * sizeof(*lists));
	float *triangle_scores = malloc(triangle_count * sizeof(*triangle_scores));
	uint8_t *drawn = calloc(triangle_count, 1);
	uint32_t cache[CACHE_SIZE + 3];
	int cached = 0;
	size_t next_undrawn = 0;
	uint32_t best = NONE;
	bool ok = corners != NULL && before != NULL && vertices != NULL && lists != NULL && triangle_scores != NULL && drawn != NULL;

	if (ok)
	{
		uint32_t at = 0;

		memcpy(before, indices, index_count * sizeof(*before));
		for (size_t i = 0; i < index_count; i++)
		{
			if (numbers[indices[i]] == NONE)
			{
				numbers[indices[i]] = (uint32_t)vertex_count++;
			}
			corners[i] = numbers[indices[i]];
			vertices[corners[i]].triangles_left++;
		}
		// (for the next range)
		for (size_t i = 0; i < index_count; i++)
		{
			numbers[indices[i]] = NONE;
		}
		for (size_t v = 0; v < vertex_count; v++)
		{
			vertices[v].first_triangle = at;
			at += vertices[v].triangles_left;
			vertices[v].triangles_left = 0;
			vertices[v].place = -1;
		}
		for (size_t i = 0; i < index_count; i++)
		{
			order_vertex_t *vertex = &vertices[corners[i]];

			lists[vertex->first_triangle + vertex->triangles_left++] = (uint32_t)(i / 3);
		}
		for (size_t v = 0; v < vertex_count; v++)
		{
			vertices[v].score = score_of(scores, &vertices[v]);
		}
		for (size_t t = 0; t < triangle_count; t++)
		{
			triangle_scores[t] = vertices[corners[t * 3]].score + vertices[corners[t * 3 + 1]].score + vertices[corners[t * 3 + 2]].score;
			best = best == NONE || triangle_scores[t] > triangle_scores[best] ? (uint32_t)t : best;
		}
	}
	for (size_t done = 0; ok && done < triangle_count; done++)
	{
		uint32_t moved[CACHE_SIZE + 3];
		int count = 0;
		float best_score = -1.0f;

		if (best == NONE)
		{
			// Nothing left round what is in the cache: the next one, as they were
			while (drawn[next_undrawn])
			{
				next_undrawn++;
			}
			best = (uint32_t)next_undrawn;
		}
		// (its corners from the same one on, as they were)
		memcpy(&indices[done * 3], &before[(size_t)best * 3], sizeof(*indices) * 3);
		drawn[best] = 1;
		for (int k = 0; k < 3; k++)
		{
			uint32_t corner = corners[(size_t)best * 3 + (size_t)k];
			order_vertex_t *vertex = &vertices[corner];
			uint32_t *list = &lists[vertex->first_triangle];
			uint32_t at = 0;

			while (list[at] != best)
			{
				at++;
			}
			list[at] = list[--vertex->triangles_left];
			list[vertex->triangles_left] = best;
			if (vertex->place != -2)
			{
				moved[count++] = corner;
				vertex->place = -2;
			}
		}
		for (int i = 0; i < cached; i++)
		{
			if (vertices[cache[i]].place != -2)
			{
				moved[count++] = cache[i];
			}
		}
		for (int i = 0; i < count; i++)
		{
			order_vertex_t *vertex = &vertices[moved[i]];
			float score;
			float change;

			vertex->place = i < CACHE_SIZE ? i : -1;
			score = score_of(scores, vertex);
			change = score - vertex->score;
			vertex->score = score;
			for (uint32_t t = 0; t < vertex->triangles_left; t++)
			{
				triangle_scores[lists[vertex->first_triangle + t]] += change;
			}
		}
		cached = count < CACHE_SIZE ? count : CACHE_SIZE;
		memcpy(cache, moved, (size_t)cached * sizeof(*cache));
		best = NONE;
		for (int i = 0; i < cached; i++)
		{
			const order_vertex_t *vertex = &vertices[cache[i]];

			for (uint32_t t = 0; t < vertex->triangles_left; t++)
			{
				uint32_t triangle = lists[vertex->first_triangle + t];

				if (triangle_scores[triangle] > best_score)
				{
					best_score = triangle_scores[triangle];
					best = triangle;
				}
			}
		}
	}
	free(corners);
	free(before);
	free(vertices);
	free(lists);
	free(triangle_scores);
	free(drawn);
	return ok;
}

// The vertices as the indices first come to them, level after level; those
// that none uses last
static bool order_vertices(prop_mesh_t *mesh, uint32_t *numbers)
{
	object_file_vertex_t *vertices = malloc(mesh->vertex_count * sizeof(*vertices));
	uint32_t next = 0;

	if (vertices == NULL)
	{
		return false;
	}
	for (int level = 0; level < 4; level++)
	{
		for (int m = 0; m < mesh->material_count; m++)
		{
			size_t first;
			size_t count;

			if (!mesh_order_range(mesh, m, level, &first, &count))
			{
				continue;
			}
			for (size_t i = first; i < first + count; i++)
			{
				if (numbers[mesh->indices[i]] == NONE)
				{
					numbers[mesh->indices[i]] = next++;
				}
			}
		}
	}
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		if (numbers[v] == NONE)
		{
			numbers[v] = next++;
		}
		vertices[numbers[v]] = mesh->vertices[v];
	}
	for (size_t i = 0; i < mesh->index_count; i++)
	{
		mesh->indices[i] = numbers[mesh->indices[i]];
	}
	memcpy(mesh->vertices, vertices, mesh->vertex_count * sizeof(*vertices));
	free(vertices);
	return true;
}

bool mesh_order(prop_mesh_t *mesh)
{
	uint32_t *numbers = malloc(mesh->vertex_count * sizeof(*numbers) + 1);
	order_scores_t scores;
	bool ok = numbers != NULL;

	if (!ok)
	{
		return false;
	}
	make_scores(&scores);
	memset(numbers, 0xFF, mesh->vertex_count * sizeof(*numbers));
	for (int m = 0; m < mesh->material_count; m++)
	{
		for (int level = 0; ok && level < 4; level++)
		{
			size_t first;
			size_t count;

			ok = !mesh_order_range(mesh, m, level, &first, &count) || order_range(&mesh->indices[first], count - count % 3, numbers, &scores);
		}
	}
	ok = ok && order_vertices(mesh, numbers);
	free(numbers);
	return ok;
}
