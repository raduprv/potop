// The rockator's textures: see rock_bake.h

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "rock_bake.h"

#define NONE UINT32_MAX
#define SIDES 6
#define GUTTER 3                           // empty texels round a chart
#define BURIED -0.05f                      // what is under this (y, meters) is baked coarse: only a slope ever shows it
#define HIDDEN 0.62f                       // so shut in (its vertices' crevice, rock_grow.c's weather): a crack's walls, coarse too
#define COARSE_SCALE 0.3f
#define LEVELS 4
#define PACK_CELLS 1024                    // the atlas' cells each way, as it is packed

// Each level's scale on the atlas (about its error's: the game goes to a
// level once that is a pixel or so), and how many looks a texel takes each way
static const float level_scales[LEVELS] = { 1.0f, 0.5f, 0.3f, 0.2f };
static const int level_looks[LEVELS] = { 1, 1, 2, 3 };

// Which way a side is seen from, and which ways its picture goes (across,
// then up): never mirrored
static const float side_out[SIDES][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
static const float side_across[SIDES][3] = { { 0, 0, -1 }, { 0, 0, 1 }, { 1, 0, 0 }, { 1, 0, 0 }, { 1, 0, 0 }, { -1, 0, 0 } };
static const float side_up[SIDES][3] = { { 0, 1, 0 }, { 0, 1, 0 }, { 0, 0, -1 }, { 0, 0, 1 }, { 0, 1, 0 }, { 0, 1, 0 } };

typedef struct
{
	uint32_t first;                        // among the triangles' list
	uint32_t count;
	uint8_t side;
	uint8_t level;
	bool coarse;
	float low[2];                          // its bounds, across and up (meters)
	float high[2];
	int width;                             // on the atlas, its gutter in it
	int height;
	int x;
	int y;
} chart_t;

typedef struct
{
	chart_t *charts;
	int count;
	int capacity;
	uint32_t *members;                     // the charts' triangles, one chart after the other
	size_t member_count;
	uint32_t *chart_of;                    // each triangle's
} atlas_t;

static float dot(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void unit(float v[3])
{
	float length = sqrtf(dot(v, v)) + 1e-20f;

	v[0] /= length;
	v[1] /= length;
	v[2] /= length;
}

static void cross(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

static uint32_t scramble(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
	uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du ^ d * 0x27D4EB2Fu;

	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	return h ^ (h >> 15);
}

static float chance(uint32_t h)
{
	return (float)(h & 0xFFFFFFu) / 16777215.0f;
}

static float clamp01(float value)
{
	return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

static float ramp(float from, float to, float value)
{
	float t = clamp01((value - from) / (to - from));

	return t * t * (3.0f - 2.0f * t);
}

// Smooth noise, -1 to 1
static float noise(float x, float y, float z, uint32_t seed)
{
	float whole[3] = { floorf(x), floorf(y), floorf(z) };
	float f[3] = { x - whole[0], y - whole[1], z - whole[2] };
	float total = 0.0f;

	for (int k = 0; k < 3; k++)
	{
		f[k] = f[k] * f[k] * (3.0f - 2.0f * f[k]);
	}
	for (int k = 0; k < 8; k++)
	{
		float weight = ((k & 1) ? f[0] : 1.0f - f[0]) * ((k & 2) ? f[1] : 1.0f - f[1]) * ((k & 4) ? f[2] : 1.0f - f[2]);

		total += weight * chance(scramble((uint32_t)((int)whole[0] + (k & 1)), (uint32_t)((int)whole[1] + (k >> 1 & 1)), (uint32_t)((int)whole[2] + (k >> 2)), seed));
	}
	return total * 2.0f - 1.0f;
}

// ---------------------------------------------------------------------------
// Charts

typedef struct
{
	uint64_t edge;
	uint32_t triangle;
} edge_t;

static int compare_edges(const void *a, const void *b)
{
	const edge_t *p = a;
	const edge_t *q = b;

	return p->edge != q->edge ? (p->edge < q->edge ? -1 : 1) : (p->triangle < q->triangle ? -1 : (p->triangle > q->triangle ? 1 : 0));
}

static uint32_t position_hash(const float position[3])
{
	uint32_t bits[3];

	memcpy(bits, position, sizeof(bits));
	return scramble(bits[0], bits[1], bits[2], 1u);
}

// Vertices at one place (their normals apart) as one: the lowest's number
static uint32_t *weld(const prop_mesh_t *mesh)
{
	size_t slots = 1;
	uint32_t *table;
	uint32_t *same = malloc(mesh->vertex_count * sizeof(uint32_t));

	while (slots < mesh->vertex_count * 2)
	{
		slots *= 2;
	}
	table = malloc(slots * sizeof(uint32_t));
	if (table == NULL || same == NULL)
	{
		free(table);
		free(same);
		return NULL;
	}
	memset(table, 0xFF, slots * sizeof(uint32_t));
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		size_t slot = position_hash(mesh->vertices[v].position) & (slots - 1);

		while (table[slot] != NONE && memcmp(mesh->vertices[table[slot]].position, mesh->vertices[v].position, 3 * sizeof(float)) != 0)
		{
			slot = (slot + 1) & (slots - 1);
		}
		if (table[slot] == NONE)
		{
			table[slot] = (uint32_t)v;
		}
		same[v] = table[slot];
	}
	free(table);
	return same;
}

// The three next to each triangle (NONE: none)
static bool find_neighbors(const prop_mesh_t *mesh, const uint32_t *same, size_t first, size_t count, uint32_t *neighbors)
{
	edge_t *edges = malloc(count * 3 * sizeof(edge_t));

	if (edges == NULL)
	{
		return false;
	}
	for (size_t t = 0; t < count; t++)
	{
		for (size_t k = 0; k < 3; k++)
		{
			uint64_t a = same[mesh->indices[(first + t) * 3 + k]];
			uint64_t b = same[mesh->indices[(first + t) * 3 + (k + 1) % 3]];

			edges[t * 3 + k].edge = a < b ? a << 32 | b : b << 32 | a;
			edges[t * 3 + k].triangle = (uint32_t)((first + t) * 3 + k);
			neighbors[(first + t) * 3 + k] = NONE;
		}
	}
	qsort(edges, count * 3, sizeof(edge_t), compare_edges);
	for (size_t i = 0; i + 1 < count * 3; i++)
	{
		if (edges[i].edge == edges[i + 1].edge)
		{
			neighbors[edges[i].triangle] = edges[i + 1].triangle / 3;
			neighbors[edges[i + 1].triangle] = edges[i].triangle / 3;
			i++;
		}
	}
	free(edges);
	return true;
}

static void on_side(const float position[3], int side, float out[2])
{
	out[0] = dot(position, side_across[side]);
	out[1] = dot(position, side_up[side]);
}

// A picture of what a chart has covered so far: a triangle that would lie on
// another of its chart's starts one of its own
typedef struct
{
	uint32_t *stamps;
	int width;
	int height;
	float low;                             // the whole mesh's, both ways
	float scale;
} cover_t;

static bool cover_triangle(cover_t *cover, const float corners[3][2], uint32_t stamp, bool put)
{
	float x[3];
	float y[3];
	float area;
	int from_x;
	int to_x;
	int from_y;
	int to_y;

	for (int k = 0; k < 3; k++)
	{
		x[k] = (corners[k][0] - cover->low) * cover->scale;
		y[k] = (corners[k][1] - cover->low) * cover->scale;
	}
	area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
	if (fabsf(area) < 1e-6f)
	{
		return true;
	}
	from_x = (int)ceilf(fminf(fminf(x[0], x[1]), x[2]) - 0.5f);
	to_x = (int)floorf(fmaxf(fmaxf(x[0], x[1]), x[2]) - 0.5f);
	from_y = (int)ceilf(fminf(fminf(y[0], y[1]), y[2]) - 0.5f);
	to_y = (int)floorf(fmaxf(fmaxf(y[0], y[1]), y[2]) - 0.5f);
	from_x = from_x < 0 ? 0 : from_x;
	from_y = from_y < 0 ? 0 : from_y;
	to_x = to_x >= cover->width ? cover->width - 1 : to_x;
	to_y = to_y >= cover->height ? cover->height - 1 : to_y;
	for (int j = from_y; j <= to_y; j++)
	{
		for (int i = from_x; i <= to_x; i++)
		{
			float px = (float)i + 0.5f;
			float py = (float)j + 0.5f;
			bool inside = true;

			for (int k = 0; k < 3 && inside; k++)
			{
				int n = (k + 1) % 3;

				inside = ((x[n] - x[k]) * (py - y[k]) - (px - x[k]) * (y[n] - y[k])) / area > 1e-4f;
			}
			if (inside)
			{
				uint32_t *at = &cover->stamps[(size_t)j * (size_t)cover->width + (size_t)i];

				if (put)
				{
					*at = stamp;
				}
				else if (*at == stamp)
				{
					return false;
				}
			}
		}
	}
	return true;
}

static bool add_chart(atlas_t *atlas)
{
	if (atlas->count == atlas->capacity)
	{
		int capacity = atlas->capacity * 2 + 1024;
		chart_t *grown = realloc(atlas->charts, (size_t)capacity * sizeof(chart_t));

		if (grown == NULL)
		{
			return false;
		}
		atlas->charts = grown;
		atlas->capacity = capacity;
	}
	memset(&atlas->charts[atlas->count], 0, sizeof(chart_t));
	atlas->count++;
	return true;
}

// A level cut into charts
static bool cut_level(const prop_mesh_t *mesh, const uint32_t *neighbors, size_t first, size_t count, int level, cover_t *cover, atlas_t *atlas)
{
	uint8_t *sides = malloc(count);
	uint8_t *changed = malloc(count);
	float (*normals)[3] = malloc(count * sizeof(*normals));
	uint32_t *queue = malloc(count * sizeof(uint32_t));
	bool ok = sides != NULL && changed != NULL && normals != NULL && queue != NULL;

	for (size_t t = 0; ok && t < count; t++)
	{
		const uint32_t *corners = &mesh->indices[(first + t) * 3];
		const float *p = mesh->vertices[corners[0]].position;
		const float *q = mesh->vertices[corners[1]].position;
		const float *r = mesh->vertices[corners[2]].position;
		float a[3] = { q[0] - p[0], q[1] - p[1], q[2] - p[2] };
		float b[3] = { r[0] - p[0], r[1] - p[1], r[2] - p[2] };
		float best = -2.0f;

		cross(a, b, normals[t]);
		unit(normals[t]);
		for (int side = 0; side < SIDES; side++)
		{
			float facing = dot(normals[t], side_out[side]);

			if (facing > best)
			{
				best = facing;
				sides[t] = (uint8_t)side;
			}
		}
		// (what is in the ground or deep in a crack apart: a smaller scale)
		if ((p[1] < BURIED && q[1] < BURIED && r[1] < BURIED)
			|| fminf(fminf(mesh->vertices[corners[0]].tangent[0], mesh->vertices[corners[1]].tangent[0]), mesh->vertices[corners[2]].tangent[0]) > HIDDEN)
		{
			sides[t] |= 8;
		}
	}
	// One that two of its neighbors outvote goes with them, if it faces
	// their way at all: fewer, bigger charts
	for (int pass = 0; ok && pass < 14; pass++)
	{
		memcpy(changed, sides, count);
		for (size_t t = 0; t < count; t++)
		{
			for (int k = 0; k < 3; k++)
			{
				uint32_t n = neighbors[(first + t) * 3 + (size_t)k];
				uint32_t m = neighbors[(first + t) * 3 + (size_t)(k + 1) % 3];

				if (n != NONE && m != NONE && sides[n - first] == sides[m - first] && sides[n - first] != sides[t]
					&& (pass >= 4 || (sides[n - first] & 8) == (sides[t] & 8)) && dot(normals[t], side_out[sides[n - first] & 7]) > (pass < 4 ? 0.45f : 0.3f))
				{
					changed[t] = sides[n - first];
				}
			}
		}
		memcpy(sides, changed, count);
	}
	for (size_t t = 0; ok && t < count; t++)
	{
		size_t head = 0;
		size_t tail = 0;
		uint32_t number = (uint32_t)atlas->count;
		chart_t *chart;

		if (atlas->chart_of[first + t] != NONE)
		{
			continue;
		}
		ok = add_chart(atlas);
		if (!ok)
		{
			break;
		}
		chart = &atlas->charts[number];
		chart->side = sides[t] & 7;
		chart->coarse = (sides[t] & 8) != 0;
		chart->level = (uint8_t)level;
		chart->first = (uint32_t)atlas->member_count;
		chart->low[0] = chart->low[1] = INFINITY;
		chart->high[0] = chart->high[1] = -INFINITY;
		queue[tail++] = (uint32_t)t;
		atlas->chart_of[first + t] = number;
		while (head < tail)
		{
			uint32_t here = queue[head++];
			float corners[3][2];

			for (int k = 0; k < 3; k++)
			{
				on_side(mesh->vertices[mesh->indices[(first + here) * 3 + (size_t)k]].position, chart->side, corners[k]);
			}
			// (its first has the picture to itself)
			if (head > 1 && !cover_triangle(cover, (const float (*)[2])corners, number + 1u, false))
			{
				atlas->chart_of[first + here] = NONE;
				continue;
			}
			cover_triangle(cover, (const float (*)[2])corners, number + 1u, true);
			for (int k = 0; k < 3; k++)
			{
				for (int c = 0; c < 2; c++)
				{
					chart->low[c] = fminf(chart->low[c], corners[k][c]);
					chart->high[c] = fmaxf(chart->high[c], corners[k][c]);
				}
			}
			atlas->members[atlas->member_count++] = (uint32_t)(first + here);
			chart->count++;
			for (int k = 0; k < 3; k++)
			{
				uint32_t n = neighbors[(first + here) * 3 + (size_t)k];

				if (n != NONE && atlas->chart_of[n] == NONE && sides[n - first] == sides[t] && tail < count)
				{
					atlas->chart_of[n] = number;
					queue[tail++] = n - (uint32_t)first;
				}
			}
		}
	}
	free(sides);
	free(changed);
	free(normals);
	free(queue);
	return ok;
}

// ---------------------------------------------------------------------------
// Packing: the biggest first, each in the first place its own shape fits,
// in the holes of others too (by a picture of the atlas in cells)

static float chart_scale(const chart_t *chart, float texels_per_meter)
{
	return texels_per_meter * level_scales[chart->level] * (chart->coarse ? COARSE_SCALE : 1.0f);
}

static int compare_sizes(const void *a, const void *b)
{
	const chart_t *p = *(const chart_t *const *)a;
	const chart_t *q = *(const chart_t *const *)b;
	int of_p = p->height > p->width ? p->height : p->width;
	int of_q = q->height > q->width ? q->height : q->width;

	return of_p != of_q ? (of_p > of_q ? -1 : 1) : (p->height != q->height ? (p->height > q->height ? -1 : 1) : (p < q ? -1 : 1));
}

// The cells it needs, its gutter with them: a row of bits each
static void chart_cells(const prop_mesh_t *mesh, const atlas_t *atlas, const chart_t *chart, float scale, int cell, int across, uint64_t *rows, int words)
{
	memset(rows, 0, (size_t)words * (size_t)((chart->height + cell - 1) / cell) * sizeof(uint64_t));
	for (uint32_t m = 0; m < chart->count; m++)
	{
		uint32_t t = atlas->members[chart->first + m];
		float x[3];
		float y[3];
		float area;
		int from_x;
		int to_x;
		int from_y;
		int to_y;

		for (int k = 0; k < 3; k++)
		{
			float at[2];

			on_side(mesh->vertices[mesh->indices[(size_t)t * 3 + (size_t)k]].position, chart->side, at);
			x[k] = ((at[0] - chart->low[0]) * scale + (float)GUTTER) / (float)cell;
			y[k] = ((at[1] - chart->low[1]) * scale + (float)GUTTER) / (float)cell;
		}
		area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
		{
			// (grown by the gutter: half of one a side is each chart's own)
			float grown = (float)GUTTER * 0.5f / (float)cell;
			int down = (chart->height + cell - 1) / cell;

			from_x = (int)fmaxf(fminf(fminf(x[0], x[1]), x[2]) - grown, 0.0f);
			to_x = (int)fminf(fmaxf(fmaxf(x[0], x[1]), x[2]) + grown, (float)(across - 1));
			from_y = (int)fmaxf(fminf(fminf(y[0], y[1]), y[2]) - grown, 0.0f);
			to_y = (int)fminf(fmaxf(fmaxf(y[0], y[1]), y[2]) + grown, (float)(down - 1));
			for (int j = from_y; j <= to_y; j++)
			{
				for (int i = from_x; i <= to_x; i++)
				{
					bool touches = true;

					for (int k = 0; k < 3 && touches && fabsf(area) > 1e-9f; k++)
					{
						int n = (k + 1) % 3;
						float along_x = x[n] - x[k];
						float along_y = y[n] - y[k];
						float off = (along_x * ((float)j + 0.5f - y[k]) - ((float)i + 0.5f - x[k]) * along_y) * (area > 0.0f ? 1.0f : -1.0f);

						touches = off > -(0.5f * (fabsf(along_x) + fabsf(along_y)) + grown * sqrtf(along_x * along_x + along_y * along_y));
					}
					if (touches)
					{
						rows[(size_t)j * (size_t)words + (size_t)(i / 64)] |= (uint64_t)1 << (i % 64);
					}
				}
			}
		}
	}
}

// Whether they all go in at that scale
static bool pack(const prop_mesh_t *mesh, atlas_t *atlas, float texels_per_meter, int size)
{
	int cells = size < PACK_CELLS ? size : PACK_CELLS;
	int cell = size / cells;
	int words = (cells + 63) / 64;
	chart_t **order = malloc((size_t)atlas->count * sizeof(chart_t *));
	uint64_t *taken = calloc((size_t)(words + 1) * (size_t)cells, sizeof(uint64_t));
	uint64_t *rows = malloc((size_t)words * (size_t)cells * sizeof(uint64_t));
	int hints[16][16] = { { 0 } };
	bool fits = order != NULL && taken != NULL && rows != NULL;

	for (int c = 0; fits && c < atlas->count; c++)
	{
		chart_t *chart = &atlas->charts[c];
		float scale = chart_scale(chart, texels_per_meter);

		chart->width = (int)((chart->high[0] - chart->low[0]) * scale) + 1 + 2 * GUTTER;
		chart->height = (int)((chart->high[1] - chart->low[1]) * scale) + 1 + 2 * GUTTER;
		order[c] = chart;
		fits = chart->width <= size && chart->height <= size;
	}
	if (fits)
	{
		qsort(order, (size_t)atlas->count, sizeof(chart_t *), compare_sizes);
	}
	for (int c = 0; fits && c < atlas->count; c++)
	{
		chart_t *chart = order[c];
		int across = (chart->width + cell - 1) / cell;
		int down = (chart->height + cell - 1) / cell;
		int chart_words = (across + 63) / 64;
		int class_x = 0;
		int class_y = 0;
		int found_x = -1;
		int found_y = 0;

		while (1 << class_x < across)
		{
			class_x++;
		}
		while (1 << class_y < down)
		{
			class_y++;
		}
		chart_cells(mesh, atlas, chart, chart_scale(chart, texels_per_meter), cell, across, rows, chart_words);
		for (int y = hints[class_x][class_y]; y <= cells - down && found_x < 0; y++)
		{
			for (int x = 0; x <= cells - across && found_x < 0; x++)
			{
				int shift = x % 64;
				bool free_here = true;

				for (int j = 0; j < down && free_here; j++)
				{
					// (every other row first would do as well; its first is as good a guess)
					const uint64_t *under = &taken[(size_t)(y + j) * (size_t)(words + 1) + (size_t)(x / 64)];
					const uint64_t *row = &rows[(size_t)j * (size_t)chart_words];

					for (int w = 0; w < chart_words && free_here; w++)
					{
						uint64_t there = under[w] >> shift | (shift > 0 ? under[w + 1] << (64 - shift) : 0u);

						free_here = (there & row[w]) == 0;
					}
				}
				if (free_here)
				{
					found_x = x;
					found_y = y;
				}
			}
		}
		if (found_x < 0)
		{
			fits = false;
			break;
		}
		// (the next of its size starts there: what is higher has no room
		// for one like it)
		hints[class_x][class_y] = found_y;
		chart->x = found_x * cell;
		chart->y = found_y * cell;
		for (int j = 0; j < down; j++)
		{
			uint64_t *under = &taken[(size_t)(found_y + j) * (size_t)(words + 1) + (size_t)(found_x / 64)];

			for (int w = 0; w < chart_words; w++)
			{
				uint64_t row = rows[(size_t)j * (size_t)chart_words + (size_t)w];

				under[w] |= row << (found_x % 64);
				if (found_x % 64 > 0)
				{
					under[w + 1] |= row >> (64 - found_x % 64);
				}
			}
		}
	}
	free(order);
	free(taken);
	free(rows);
	return fits;
}

// ---------------------------------------------------------------------------
// The texture coordinates

static void chart_place(const chart_t *chart, float texels_per_meter, int size, const float position[3], float uv[2])
{
	float scale = chart_scale(chart, texels_per_meter);
	float at[2];

	on_side(position, chart->side, at);
	uv[0] = ((at[0] - chart->low[0]) * scale + (float)(GUTTER + chart->x)) / (float)size;
	// (the picture's first row is its top)
	uv[1] = 1.0f - ((at[1] - chart->low[1]) * scale + (float)(GUTTER + chart->y)) / (float)size;
}

// A vertex for each chart it is on
static bool split_vertices(prop_mesh_t *mesh, const atlas_t *atlas, float texels_per_meter, int size)
{
	uint32_t *newest = malloc(mesh->vertex_count * sizeof(uint32_t));      // the last made of each old one
	uint32_t *before = malloc(mesh->index_count * sizeof(uint32_t));       // and the one before that
	uint32_t *made_for = malloc(mesh->index_count * sizeof(uint32_t));
	object_file_vertex_t *vertices = malloc(mesh->index_count * sizeof(object_file_vertex_t));
	size_t count = 0;

	if (newest == NULL || before == NULL || made_for == NULL || vertices == NULL)
	{
		free(newest);
		free(before);
		free(made_for);
		free(vertices);
		return false;
	}
	memset(newest, 0xFF, mesh->vertex_count * sizeof(uint32_t));
	for (size_t i = 0; i < mesh->index_count; i++)
	{
		uint32_t old = mesh->indices[i];
		uint32_t number = atlas->chart_of[i / 3];
		uint32_t v = newest[old];

		while (v != NONE && made_for[v] != number)
		{
			v = before[v];
		}
		if (v == NONE)
		{
			const chart_t *chart = &atlas->charts[number];

			v = (uint32_t)count++;
			before[v] = newest[old];
			newest[old] = v;
			made_for[v] = number;
			vertices[v] = mesh->vertices[old];
			chart_place(chart, texels_per_meter, size, vertices[v].position, vertices[v].uv);
			// (as it is, not squared to the normal: the shader does that at
			// each pixel, as the bake does)
			memcpy(vertices[v].tangent, side_across[chart->side], 3 * sizeof(float));
			vertices[v].tangent[3] = 1.0f;
		}
		mesh->indices[i] = v;
	}
	free(mesh->vertices);
	mesh->vertices = vertices;
	mesh->vertex_count = count;
	mesh->vertex_capacity = mesh->index_count;
	free(newest);
	free(before);
	free(made_for);
	return true;
}

// ---------------------------------------------------------------------------
// The bake

// The rock's finest relief, too fine for any mesh: its grain, its pits
static float fine_distance(const rock_surface_t *surface, const float at[3])
{
	if (surface->stone == ROCK_WOOD)
	{
		// (its own has it all)
		return surface->distance(surface->context, at);
	}
	float x = at[0];
	float y = at[1];
	float z = at[2];
	float rough = 0.65f + 0.35f * noise(x * 1.3f, y * 1.3f, z * 1.3f, 41u);
	float turned_x = 0.8f * x - 0.6f * z;
	float turned_z = 0.6f * x + 0.8f * z;
	float pits = noise(turned_x * 17.0f, y * 17.0f, turned_z * 17.0f, 42u);

	// (quartzite: hard and tight, hardly pitted)
	rough *= surface->stone == ROCK_QUARTZITE ? 0.35f : (surface->stone == ROCK_RIVER ? 0.22f : 1.0f);
	return surface->distance(surface->context, at) + rough * (0.0035f * noise(turned_x * 31.0f, y * 31.0f, turned_z * 31.0f, 43u) + 0.010f * ramp(0.25f, 0.8f, pits)
		+ 0.005f * noise(turned_x * 9.0f, y * 9.0f, turned_z * 9.0f, 44u));
}

static void crystal(float kind, float out[3])
{
	float own = kind * 41.0f - floorf(kind * 41.0f);

	out[0] = kind < 0.17f ? 0.50f + 0.25f * own : (kind < 0.5f ? 0.84f + 0.16f * own : 1.06f + 0.20f * own);
	out[1] = kind < 0.5f ? 0.0f : 0.5f + 0.5f * own;
	out[2] = kind < 0.17f ? 1.0f : (kind < 0.5f ? 0.6f : 0.0f);
}

// As data/shaders/prop_body.glsl has it, number for number
void rock_crystals(const float at[3], float *light, float *warmth, float *smooth)
{
	float place[3];
	int base[3];
	float nearest = 1e9f;
	float second = 1e9f;
	float kind = 0.0f;
	float beside = 0.0f;
	float own[3];
	float other[3];
	float share_own;

	for (int k = 0; k < 3; k++)
	{
		place[k] = at[k] * ROCK_CRYSTALS_A_METER;
		base[k] = (int)floorf(place[k] - 0.5f);
	}
	for (int corner = 0; corner < 8; corner++)
	{
		int cell[3] = { base[0] + (corner & 1), base[1] + ((corner >> 1) & 1), base[2] + (corner >> 2) };
		uint32_t number = (uint32_t)cell[0] * 0x8da6b343u ^ (uint32_t)cell[1] * 0xd8163841u ^ (uint32_t)cell[2] * 0xcb1ab31fu;
		float share;
		float distance = 0.0f;

		number = (number ^ (number >> 15)) * 0x2c1b3c6du;
		number = (number ^ (number >> 12)) * 0x297a2d39u;
		number ^= number >> 15;
		for (int k = 0; k < 3; k++)
		{
			float away = (float)cell[k] + 0.15f + 0.7f * (float)((number >> (8 * k)) & 255u) / 255.0f - place[k];

			distance += away * away;
		}
		share = (float)(number >> 24) / 255.0f;
		distance -= 0.3f * (share * 23.0f - floorf(share * 23.0f));
		if (distance < nearest)
		{
			second = nearest;
			beside = kind;
			nearest = distance;
			kind = share;
		}
		else if (distance < second)
		{
			second = distance;
			beside = share;
		}
	}
	crystal(kind, own);
	crystal(beside, other);
	share_own = clamp01((second - nearest) / 0.35f);
	share_own = 0.5f + 0.5f * share_own * share_own * (3.0f - 2.0f * share_own);
	*light = other[0] + (own[0] - other[0]) * share_own;
	*warmth = other[1] + (own[1] - other[1]) * share_own;
	*smooth = other[2] + (own[2] - other[2]) * share_own;
}

static uint8_t to_byte(float value)
{
	return (uint8_t)(clamp01(value) * 255.0f + 0.5f);
}

typedef struct
{
	float position[3];                     // on the formula's surface
	float normal[3];
	float mesh_normal[3];
} spot_t;

static float distance_along(const rock_surface_t *surface, const float from[3], const float along[3], float t)
{
	float at[3] = { from[0] + along[0] * t, from[1] + along[1] * t, from[2] + along[2] * t };

	return fine_distance(surface, at);
}

// The surface over (or under) a point of the mesh, along its normal: where
// that goes into the stone, the nearest such place either way. (Not the first
// one on the way in from far out: between two blocks close together far out
// is in the other one, and what was found there was the dark inside of it)
static void find_spot(const rock_surface_t *surface, const float from[3], const float along[3], float reach, spot_t *spot)
{
	const float fine = surface->fine > 0.0f ? surface->fine : 1.0f;
	const float nudge = (surface->stone == ROCK_WOOD ? 0.0018f : 0.004f) * fine;
	const float stride = 0.007f * fine;
	const float deepest = fmaxf(reach, 0.22f * fine);
	float here = distance_along(surface, from, along, 0.0f);
	float up = here, down = here;          // the last looked at, over it and under it
	float t = 0.0f;
	float open = 0.0f, solid = 0.0f;
	bool found = false;

	memcpy(spot->mesh_normal, along, sizeof(spot->mesh_normal));
	for (float far = stride; far <= deepest && !found; far += stride)
	{
		float value;

		if (far <= reach)
		{
			value = distance_along(surface, from, along, far);
			if (up < 0.0f && value >= 0.0f)
			{
				open = far;
				solid = far - stride;
				found = true;
				break;
			}
			up = value;
		}
		// (a crack this level has no room for: to its bottom)
		value = distance_along(surface, from, along, -far);
		if (down >= 0.0f && value < 0.0f)
		{
			open = -far + stride;
			solid = -far;
			found = true;
		}
		down = value;
	}
	if (!found)
	{
		memcpy(spot->position, from, sizeof(spot->position));
		memcpy(spot->normal, along, sizeof(spot->normal));
		return;
	}
	for (int i = 0; i < 5; i++)
	{
		t = 0.5f * (open + solid);
		if (distance_along(surface, from, along, t) < 0.0f)
		{
			solid = t;
		}
		else
		{
			open = t;
		}
	}
	t = open;
	for (int k = 0; k < 3; k++)
	{
		spot->position[k] = from[k] + along[k] * t;
	}
	here = fine_distance(surface, spot->position);
	for (int k = 0; k < 3; k++)
	{
		float at[3];

		memcpy(at, spot->position, sizeof(at));
		if (surface->stone == ROCK_QUARTZITE)
		{
			// (flat faces with sharp edges: from both sides and wider, or the
			// row of texels at an edge took after one face or the other, a
			// zipper all along it)
			at[k] += 0.008f;
			spot->normal[k] = fine_distance(surface, at);
			at[k] -= 0.016f;
			spot->normal[k] -= fine_distance(surface, at);
			continue;
		}
		at[k] += nudge;
		spot->normal[k] = fine_distance(surface, at) - here;
	}
	unit(spot->normal);
	// (never turned away from the mesh: it could not be lit)
	here = dot(spot->normal, along);
	if (here < 0.12f)
	{
		for (int k = 0; k < 3; k++)
		{
			spot->normal[k] += along[k] * (0.12f - here);
		}
		unit(spot->normal);
	}
}

// How open it is, near and far (0..1), and to the sky
static void find_light(const rock_surface_t *surface, const float position[3], const float normal[3], float *open, float *near_open, float *sky)
{
	float total = 0.0f;
	float seen = 0.0f;
	float seen_near = 0.0f;
	float sky_total = 0.0f;
	float sky_seen = 0.0f;
	// (the ground: lower where the point itself is under its level. It is seen
	// only where a slope has laid it bare, in the open then)
	float ground = fminf(0.0f, position[1] - 0.25f);

	// (from over the grid's stone, which is not the formula's to the last
	// centimeter: from in it, all was dark)
	float farthest = surface->reach > 0.0f ? surface->reach : 3.5f;
	float lift = surface->step * 1.3f;
	float near = 0.35f * (surface->fine > 0.0f ? surface->fine : 1.0f);

	for (int i = 0; i < 6; i++)
	{
		float at[3] = { position[0] + normal[0] * lift, position[1] + normal[1] * lift, position[2] + normal[2] * lift };

		if (!surface->solid(surface->context, at))
		{
			break;
		}
		lift += surface->step * 0.7f;
	}
	for (int r = 0; r < 40; r++)
	{
		float up = 1.0f - 2.0f * ((float)r + 0.5f) / 40.0f;
		float turn = 2.399963f * (float)r;
		float flat = sqrtf(1.0f - up * up);
		float ray[3] = { flat * cosf(turn), up, flat * sinf(turn) };
		float facing = dot(ray, normal);
		float reached = 1e9f;

		if (facing <= 0.05f)
		{
			continue;
		}
		for (float t = surface->step * 1.2f; t < farthest; t *= 1.4f)
		{
			float at[3];

			for (int k = 0; k < 3; k++)
			{
				at[k] = position[k] + normal[k] * lift + ray[k] * t;
			}
			if (at[1] < ground || surface->solid(surface->context, at))
			{
				reached = t;
				break;
			}
		}
		total += facing;
		seen += facing * clamp01(reached / 2.5f);
		seen_near += facing * clamp01(reached / near);
		if (up > 0.0f)
		{
			sky_total += up;
			sky_seen += reached > farthest ? up : 0.0f;
		}
	}
	*open = total > 0.0f ? seen / total : 1.0f;
	*near_open = total > 0.0f ? seen_near / total : 1.0f;
	*sky = sky_total > 0.0f ? sky_seen / sky_total : 0.0f;
}

// How ripe the stone is there for crusts of lichen (0: never): slow noises,
// thickest where the light and the rain come, none in the cracks, less on
// what broke off lately. The shader has the bar it must reach, and breaks up
// its edge finer than the texels
static float find_ripe(const rock_surface_t *surface, const spot_t *spot, float crevice, float edge, float sky)
{
	const float *p = spot->position;
	float open = sky * (1.0f - crevice);
	float wide = 0.6f * noise(p[0] * 0.45f, p[1] * 0.45f, p[2] * 0.45f, 71u) + 0.4f * noise(p[0] * 1.9f, p[1] * 1.9f, p[2] * 1.9f, 72u);
	float ragged = 0.52f * noise(p[0] * 6.0f, p[1] * 6.0f, p[2] * 6.0f, 73u) + 0.48f * noise(p[0] * 17.0f, p[1] * 17.0f, p[2] * 17.0f, 74u);
	rock_told_t told;

	surface->look(surface->context, p, &told);
	// (0.35: a face of no age in particular)
	return (0.675f + 0.34f * wide + 0.34f * ragged + 0.25f * open + 0.12f * fmaxf(spot->mesh_normal[1], 0.0f) - 0.12f * edge
		- 0.45f * fmaxf(told.fresh - 0.35f, 0.0f)) * ramp(0.05f, 0.25f, open) * (1.0f - told.crack);
}

// Its round patches (yellow, gray, white, a few orange), a few big ones,
// among the crusts' colonies: into the color (encoded), as much of it as is
// covered given back. The small ones are finer than the texels: none
static float add_patches(const float p[3], float ripe, float lichen, float color[3])
{
	// (as the shader has a crust's: linear)
	static const float kinds[4][3] = { { 0.55f, 0.45f, 0.12f }, { 0.42f, 0.47f, 0.36f }, { 0.62f, 0.62f, 0.56f }, { 0.62f, 0.30f, 0.06f } };
	const float scale = 5.0f;
	float least = 1.32f - 0.75f * lichen;
	float share = 0.30f * lichen * ramp(least - 0.30f, least, ripe);
	float best = 0.0f;
	float across = 1.0f;
	float pick = 0.0f;
	int base[3];

	if (share <= 0.0f)
	{
		return 0.0f;
	}
	for (int k = 0; k < 3; k++)
	{
		base[k] = (int)floorf(p[k] * scale - 0.5f);
	}
	for (int corner = 0; corner < 8; corner++)
	{
		int cell[3] = { base[0] + (corner & 1), base[1] + ((corner >> 1) & 1), base[2] + (corner >> 2) };
		float at[4];
		float away = 0.0f;
		float radius;
		float covered;

		for (int k = 0; k < 4; k++)
		{
			at[k] = chance(scramble((uint32_t)cell[0], (uint32_t)cell[1], (uint32_t)cell[2], 81u + (uint32_t)k));
		}
		if (at[3] >= share)
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			float off = (float)cell[k] + at[k] - p[k] * scale;

			away += off * off;
		}
		radius = (0.24f + 0.24f * (chance(scramble((uint32_t)cell[0], (uint32_t)cell[1], (uint32_t)cell[2], 86u))))
			* (0.85f + 0.25f * noise(p[0] * 31.0f, p[1] * 31.0f, p[2] * 31.0f, 87u));
		covered = 1.0f - ramp(radius * 0.7f, radius, sqrtf(away));
		if (covered > best)
		{
			best = covered;
			across = sqrtf(away) / radius;
			pick = chance(scramble((uint32_t)cell[0], (uint32_t)cell[1], (uint32_t)cell[2], 88u));
		}
	}
	if (best > 0.0f)
	{
		const float *kind = kinds[pick < 0.35f ? 0 : (pick < 0.7f ? 1 : (pick < 0.92f ? 2 : 3))];

		for (int k = 0; k < 3; k++)
		{
			// (lighter at its rim, where it grows)
			color[k] += (powf(kind[k] * (0.8f + 0.3f * ramp(0.3f, 0.9f, across)), 1.0f / 2.2f) - color[k]) * best * 0.85f;
		}
	}
	return best;
}

// The stone's color and roughness there, and whether it is an edge (its
// crystals are not in it: the game's shader puts them on, near the eye)
static void find_color(const rock_surface_t *surface, const spot_t *spot, float near_open, float sky, float color[3], float *rough, float *edge_out)
{
	const float *p = spot->position;
	const float *n = spot->mesh_normal;
	float beside[3];
	float edge;
	float shade = 1.0f;
	// (the crystals', over many)
	float warm = 0.375f * 0.25f;
	float patches = noise(p[0] * 0.7f, p[1] * 0.9f, p[2] * 0.7f, 51u) * 0.6f + noise(p[0] * 2.3f, p[1] * 2.7f, p[2] * 2.3f, 52u) * 0.4f;
	float stains = noise(p[0] * 1.6f, p[1] * 1.6f, p[2] * 1.6f, 53u) * 0.6f + noise(p[0] * 6.0f, p[1] * 6.0f, p[2] * 6.0f, 54u) * 0.4f;
	float runs = noise(p[0] * 5.0f, p[1] * 0.45f, p[2] * 5.0f, 55u) * 0.6f + noise(p[0] * 13.0f, p[1] * 0.9f, p[2] * 13.0f, 56u) * 0.4f;
	float upright = 1.0f - fabsf(n[1]);
	float crevice;
	rock_told_t told;
	float tone;
	float fresh;
	float crack;

	surface->look(surface->context, p, &told);
	if (surface->stone == ROCK_WOOD)
	{
		shade = (1.0f - 0.42f * ramp(0.15f, 0.85f, 1.0f - near_open)) * (1.0f + 0.08f * patches);
		if (surface->fine > 0.0f && surface->fine < 1.0f)
		{
			// (hollows in small things: earth in them)
			static const float earth[3] = { 0.150f, 0.115f, 0.080f };
			float in = 0.85f * ramp(0.42f, 0.92f, 1.0f - near_open);

			for (int k = 0; k < 3; k++)
			{
				told.color[k] += (earth[k] - told.color[k]) * in;
			}
		}
		for (int k = 0; k < 3; k++)
		{
			color[k] = told.color[k] * shade;
		}
		*rough = told.rough;
		*edge_out = 0.0f;
		return;
	}
	tone = told.tone;
	fresh = told.fresh;
	crack = told.crack;
	crevice = fmaxf(1.0f - near_open, 0.9f * crack);

	// An edge: a little way in from it, still near the outside
	for (int k = 0; k < 3; k++)
	{
		beside[k] = p[k] - spot->normal[k] * 0.05f;
	}
	edge = clamp01((surface->distance(surface->context, beside) + 0.044f) / 0.025f);
	shade += 0.16f * patches;
	// Rain washes its open faces pale; where it runs down them, black
	// algae follow it
	shade += 0.10f * ramp(0.3f, 0.9f, sky);
	shade -= 0.30f * ramp(0.05f, 0.55f, runs) * ramp(0.35f, 0.8f, upright) * ramp(0.15f, 0.5f, sky);
	// Dirt and damp in the crevices, and under what hangs over
	shade -= 0.38f * ramp(0.15f, 0.75f, crevice);
	shade -= 0.14f * clamp01(-n[1]);
	warm += 0.55f * ramp(0.1f, 0.6f, crevice) + 0.45f * clamp01(-n[1]);
	// Iron out of the stone, here and there
	warm += 0.55f * ramp(0.28f, 0.65f, stains);
	// Its edges knocked: fresh stone
	shade += 0.20f * edge * (1.0f - crevice);
	*edge_out = edge * (1.0f - crevice);
	shade *= 1.0f - 0.45f * crack;
	if (surface->stone == ROCK_SANDSTONE)
	{
		// Dark varnish the rain left, in long runs down its old faces
		float run = noise(p[0] * 1.3f, p[1] * 0.07f, p[2] * 1.3f, 57u) * 0.6f + noise(p[0] * 4.1f, p[1] * 0.16f, p[2] * 4.1f, 58u) * 0.4f;
		float varnish;
		float pale;

		varnish = ramp(0.02f, 0.42f, run + 0.18f * patches) * ramp(0.25f, 0.75f, upright) * (1.0f - 0.85f * fresh) * (1.0f - 0.7f * edge);
		// Washed and bleached on top
		pale = ramp(0.35f, 0.85f, n[1]) * (0.55f + 0.45f * ramp(-0.4f, 0.4f, patches)) * (1.0f - 0.5f * fresh);
		shade = 1.0f + 0.10f * patches + 0.13f * tone + 0.14f * edge * (1.0f - crevice) - 0.34f * ramp(0.15f, 0.75f, crevice) + 0.06f * fresh;
		shade = fmaxf(shade * (1.0f - 0.52f * varnish) * (1.0f - 0.45f * crack), 0.2f);
		// (iron: redder in one bed, yellower in the next)
		warm = 0.5f * tone + 0.6f * ramp(0.2f, 0.6f, stains) - 0.35f * fresh;
		color[0] = shade * (0.700f + 0.09f * pale - 0.05f * varnish);
		color[1] = shade * (0.450f + 0.19f * pale - 0.035f * warm + 0.03f * varnish);
		color[2] = shade * (0.325f + 0.21f * pale - 0.055f * warm + 0.06f * varnish);
		*rough = 0.88f + 0.06f * crevice - 0.22f * varnish + 0.04f * patches;
		return;
	}
	if (surface->stone == ROCK_QUARTZITE)
	{
		// Pink gray, a block paler than the next; the rust on its joints'
		// faces uneven, gathered along the edges and the cracks
		float rust = told.stain * ramp(-0.35f, 0.45f, patches + 0.5f * stains + 0.5f * crevice) * (1.0f - 0.8f * fresh);
		float weathered = ramp(0.2f, 0.8f, sky) * (1.0f - 0.8f * fresh);

		shade = 1.0f + 0.14f * patches + 0.13f * tone + 0.08f * edge * (1.0f - crevice) - 0.36f * ramp(0.15f, 0.75f, crevice) + 0.05f * fresh;
		shade -= 0.20f * ramp(0.10f, 0.55f, runs) * ramp(0.35f, 0.8f, upright) * ramp(0.15f, 0.5f, sky) * (1.0f - fresh);
		shade = fmaxf(shade * (1.0f - 0.45f * crack), 0.2f);
		color[0] = shade * (0.600f - 0.045f * weathered + 0.050f * rust);
		color[1] = shade * (0.500f + 0.010f * weathered - 0.055f * rust - 0.012f * tone);
		color[2] = shade * (0.480f + 0.012f * weathered - 0.150f * rust - 0.012f * tone);
		*rough = 0.70f + 0.14f * crevice + 0.10f * rust + 0.05f * patches;
		return;
	}
	if (surface->stone == ROCK_RIVER)
	{
		// Gray, green, rust brown, pale; darker where the water comes to
		static const float kinds[5][3] = { { 0.440f, 0.440f, 0.435f }, { 0.375f, 0.390f, 0.375f }, { 0.460f, 0.410f, 0.370f }, { 0.550f, 0.535f, 0.500f }, { 0.340f, 0.335f, 0.335f } };
		int kind = told.stain < 0.36f ? 0 : (told.stain < 0.56f ? 1 : (told.stain < 0.74f ? 2 : (told.stain < 0.88f ? 3 : 4)));
		float mottled = noise(p[0] * 14.0f, p[1] * 14.0f, p[2] * 14.0f, 61u) * 0.6f + noise(p[0] * 37.0f, p[1] * 37.0f, p[2] * 37.0f, 62u) * 0.4f;
		float damp = 1.0f - ramp(0.02f, 0.22f, p[1] + 0.05f * stains);

		shade = 1.0f + 0.10f * tone + 0.09f * mottled + 0.05f * patches - 0.30f * ramp(0.2f, 0.8f, crevice) - 0.22f * damp;
		shade = fmaxf(shade, 0.2f);
		for (int k = 0; k < 3; k++)
		{
			color[k] = shade * (kinds[kind][k] + (0.68f - kinds[kind][k]) * 0.75f * fresh);
		}
		color[1] += 0.012f * damp;
		color[2] -= 0.020f * damp;
		*rough = 0.62f + 0.06f * mottled + 0.14f * crevice - 0.10f * damp;
		return;
	}
	if (surface->stone == ROCK_LIMESTONE)
	{
		// Pale gray, bleached on top; black crusts in patches on its sides,
		// darker still in its pits; a little ocher where water stood
		float mottled = noise(p[0] * 11.0f, p[1] * 11.0f, p[2] * 11.0f, 61u) * 0.6f + noise(p[0] * 27.0f, p[1] * 27.0f, p[2] * 27.0f, 62u) * 0.4f;
		float crust = ramp(0.05f, 0.55f, patches + 0.45f * mottled - 0.25f * n[1]);
		float bleached = ramp(0.1f, 0.8f, spot->normal[1]) * ramp(0.2f, 0.8f, sky);
		float ocher = ramp(0.15f, 0.6f, stains + 0.25f * mottled);

		shade = 1.0f + 0.08f * tone + 0.11f * mottled + 0.10f * bleached + 0.10f * edge * (1.0f - crevice) - 0.27f * crust - 0.34f * ramp(0.15f, 0.75f, crevice);
		shade -= 0.22f * ramp(0.05f, 0.55f, runs) * ramp(0.35f, 0.8f, upright);
		shade = fmaxf(shade * (1.0f - 0.35f * crack), 0.2f);
		color[0] = shade * (0.490f + 0.022f * ocher);
		color[1] = shade * (0.478f - 0.004f * ocher);
		color[2] = shade * (0.446f + 0.016f * bleached - 0.060f * ocher + 0.016f * crust);
		*rough = 0.90f + 0.05f * crevice + 0.03f * mottled;
		return;
	}
	shade = fmaxf(shade, 0.2f);
	color[0] = shade * (0.458f + 0.050f * warm);
	color[1] = shade * (0.466f + 0.006f * warm);
	color[2] = shade * (0.476f - 0.058f * warm);
	*rough = 0.80f + 0.12f * crevice - 0.07f * ramp(0.4f, 1.0f, sky) + 0.05f * patches;
}

// Every texel with those next to it on its chart: a flat face's edges and
// cracks came in steps of a texel. Those beside a triangle count for nothing,
// they were looked up at its very edge, on one face or the other
static bool soften(rock_textures_t *textures, const atlas_t *atlas, const uint32_t *owners, const uint8_t *filled)
{
	int size = textures->size;
	size_t bytes = (size_t)size * (size_t)size * 4;
	uint8_t *pictures[3] = { textures->color, textures->normal, textures->orm };
	uint8_t *before = malloc(bytes);

	if (before == NULL)
	{
		return false;
	}
	for (int p = 0; p < 3; p++)
	{
		memcpy(before, pictures[p], bytes);
		#pragma omp parallel for schedule(static)
		for (int y = 0; y < size; y++)
		{
			for (int x = 0; x < size; x++)
			{
				size_t at = (size_t)y * (size_t)size + (size_t)x;
				int sums[4] = { 0, 0, 0, 0 };
				int weights = 0;

				if (filled[at] == 0)
				{
					continue;
				}
				for (int k = 0; k < 9; k++)
				{
					int i = x + k % 3 - 1, j = y + k / 3 - 1;
					size_t from = (size_t)j * (size_t)size + (size_t)i;
					int weight = (k % 3 == 1 ? 2 : 1) * (k / 3 == 1 ? 2 : 1);

					if (i < 0 || j < 0 || i >= size || j >= size || filled[from] != 2 || atlas->chart_of[owners[from]] != atlas->chart_of[owners[at]])
					{
						continue;
					}
					weights += weight;
					for (int c = 0; c < 4; c++)
					{
						sums[c] += weight * before[from * 4 + (size_t)c];
					}
				}
				for (int c = 0; c < 4 && weights > 0; c++)
				{
					pictures[p][at * 4 + (size_t)c] = (uint8_t)((sums[c] + weights / 2) / weights);
				}
			}
		}
	}
	free(before);
	return true;
}

// Empty texels take their neighbors': the pictures' edges, for the
// filtering and the smaller levels
static bool spread_edges(rock_textures_t *textures, uint8_t *filled)
{
	int size = textures->size;
	uint8_t *pictures[3] = { textures->color, textures->normal, textures->orm };
	uint8_t *next = malloc((size_t)size * (size_t)size);

	if (next == NULL)
	{
		return false;
	}
	for (int pass = 0; pass < 24; pass++)
	{
		memcpy(next, filled, (size_t)size * (size_t)size);
		#pragma omp parallel for
		for (int y = 0; y < size; y++)
		{
			for (int x = 0; x < size; x++)
			{
				size_t at = (size_t)y * (size_t)size + (size_t)x;
				unsigned sums[3][4] = { { 0 } };
				unsigned count = 0;

				if (filled[at])
				{
					continue;
				}
				for (int k = 0; k < 9; k++)
				{
					int i = x + k % 3 - 1;
					int j = y + k / 3 - 1;
					size_t from = (size_t)j * (size_t)size + (size_t)i;

					if (i < 0 || j < 0 || i >= size || j >= size || !filled[from])
					{
						continue;
					}
					for (int m = 0; m < 12; m++)
					{
						sums[m / 4][m % 4] += pictures[m / 4][from * 4 + (size_t)(m % 4)];
					}
					count++;
				}
				if (count > 0)
				{
					for (int m = 0; m < 12; m++)
					{
						pictures[m / 4][at * 4 + (size_t)(m % 4)] = (uint8_t)((sums[m / 4][m % 4] + count / 2) / count);
					}
					next[at] = 1;
				}
			}
		}
		memcpy(filled, next, (size_t)size * (size_t)size);
	}
	free(next);
	return true;
}

// A picture half as big, in its place (what changes slowly over the stone
// needs no more; a quarter of the memory)
static void halve(uint8_t *picture, int size)
{
	int half = size / 2;

	for (int y = 0; y < half; y++)
	{
		for (int x = 0; x < half; x++)
		{
			const uint8_t *corner = picture + ((size_t)(y * 2) * (size_t)size + (size_t)(x * 2)) * 4;
			size_t down = (size_t)size * 4;
			uint8_t *to = picture + ((size_t)y * (size_t)half + (size_t)x) * 4;

			for (int k = 0; k < 4; k++)
			{
				to[k] = (uint8_t)((corner[k] + corner[k + 4] + corner[down + (size_t)k] + corner[down + (size_t)k + 4] + 2) / 4);
			}
		}
	}
}

static bool bake(const prop_mesh_t *mesh, const atlas_t *atlas, const float *errors, const rock_surface_t *surface, rock_textures_t *textures)
{
	int size = textures->size;
	size_t texels = (size_t)size * (size_t)size;
	uint32_t *owners = malloc(texels * sizeof(uint32_t));
	uint8_t *filled = calloc(texels, 1);
	size_t covered = 0;
	bool ok;

	textures->color = malloc(texels * 4);
	textures->normal = malloc(texels * 4);
	textures->orm = malloc(texels * 4);
	ok = owners != NULL && filled != NULL && textures->color != NULL && textures->normal != NULL && textures->orm != NULL;
	if (!ok)
	{
		free(owners);
		free(filled);
		return false;
	}
	memset(owners, 0xFF, texels * sizeof(uint32_t));
	for (size_t i = 0; i < texels; i++)
	{
		static const uint8_t empty[3][4] = { { 112, 110, 108, 255 }, { 128, 128, 255, 255 }, { 255, 215, 0, 255 } };

		memcpy(textures->color + i * 4, empty[0], 4);
		memcpy(textures->normal + i * 4, empty[1], 4);
		memcpy(textures->orm + i * 4, empty[2], 4);
	}
	// Whose each texel is: the triangle its middle is on, or that comes
	// nearest it (within a texel and a half: what the filtering reads)
	for (size_t t = 0; t < mesh->index_count / 3; t++)
	{
		float x[3];
		float y[3];
		float area;

		for (int k = 0; k < 3; k++)
		{
			const float *uv = mesh->vertices[mesh->indices[t * 3 + (size_t)k]].uv;

			x[k] = uv[0] * (float)size;
			y[k] = uv[1] * (float)size;
		}
		area = (x[1] - x[0]) * (y[2] - y[0]) - (x[2] - x[0]) * (y[1] - y[0]);
		if (fabsf(area) < 1e-9f)
		{
			continue;
		}
		for (int j = (int)fmaxf(fminf(fminf(y[0], y[1]), y[2]) - 1.0f, 0.0f); j <= (int)fminf(fmaxf(fmaxf(y[0], y[1]), y[2]) + 1.0f, (float)(size - 1)); j++)
		{
			for (int i = (int)fmaxf(fminf(fminf(x[0], x[1]), x[2]) - 1.0f, 0.0f); i <= (int)fminf(fmaxf(fmaxf(x[0], x[1]), x[2]) + 1.0f, (float)(size - 1)); i++)
			{
				size_t at = (size_t)j * (size_t)size + (size_t)i;
				float outside = 0.0f;

				for (int k = 0; k < 3; k++)
				{
					int n = (k + 1) % 3;
					float along_x = x[n] - x[k];
					float along_y = y[n] - y[k];
					float off = (along_x * ((float)j + 0.5f - y[k]) - ((float)i + 0.5f - x[k]) * along_y) / sqrtf(along_x * along_x + along_y * along_y + 1e-12f);

					outside = fmaxf(outside, area > 0.0f ? -off : off);
				}
				// (2: on one; 1: beside one)
				if (outside <= 0.0f || (outside < 1.0f && filled[at] == 0))
				{
					owners[at] = (uint32_t)t;
					filled[at] = outside <= 0.0f ? 2 : 1;
				}
			}
		}
	}
	#pragma omp parallel for schedule(dynamic, 4) reduction(+ : covered)
	for (int row = 0; row < size; row += 2)
	{
		for (int column = 0; column < size; column += 2)
		{
			float open = 1.0f;
			float near_open = 1.0f;
			float sky = 1.0f;
			bool lit = false;

			// (the light once for four texels)
			for (int k = 0; k < 4; k++)
			{
				int i = column + (k & 1);
				int j = row + (k >> 1);
				size_t at = (size_t)j * (size_t)size + (size_t)i;
				const uint32_t *corners;
				const float *uvs[3];
				const chart_t *chart;
				float area;
				float bumps[3] = { 0.0f, 0.0f, 0.0f };
				float colors[3] = { 0.0f, 0.0f, 0.0f };
				float ripes = 0.0f;
				float opens = 0.0f;
				float roughs = 0.0f;
				float edges = 0.0f;
				float skies = 0.0f;
				int looks;

				if (j >= size || i >= size || filled[at] == 0)
				{
					continue;
				}
				covered++;
				chart = &atlas->charts[atlas->chart_of[owners[at]]];
				looks = level_looks[chart->level];
				corners = &mesh->indices[(size_t)owners[at] * 3];
				for (int c = 0; c < 3; c++)
				{
					uvs[c] = mesh->vertices[corners[c]].uv;
				}
				area = (uvs[1][0] - uvs[0][0]) * (uvs[2][1] - uvs[0][1]) - (uvs[2][0] - uvs[0][0]) * (uvs[1][1] - uvs[0][1]);
				for (int look = 0; look < looks * looks; look++)
				{
					float px = ((float)i + ((float)(look % looks) + 0.5f) / (float)looks) / (float)size;
					float py = ((float)j + ((float)(look / looks) + 0.5f) / (float)looks) / (float)size;
					float weights[3];
					float position[3] = { 0.0f, 0.0f, 0.0f };
					float normal[3] = { 0.0f, 0.0f, 0.0f };
					float tangent[3];
					float bitangent[3];
					float along;
					float color[3];
					float rough;
					float edge;
					float spot_lit[3];
					spot_t spot;

					weights[1] = ((px - uvs[0][0]) * (uvs[2][1] - uvs[0][1]) - (uvs[2][0] - uvs[0][0]) * (py - uvs[0][1])) / area;
					weights[2] = ((uvs[1][0] - uvs[0][0]) * (py - uvs[0][1]) - (px - uvs[0][0]) * (uvs[1][1] - uvs[0][1])) / area;
					// (beside it: its nearest, not far off a sliver's plane)
					weights[1] = clamp01(weights[1]);
					weights[2] = clamp01(weights[2]);
					if (weights[1] + weights[2] > 1.0f)
					{
						float sum = weights[1] + weights[2];

						weights[1] /= sum;
						weights[2] /= sum;
					}
					weights[0] = 1.0f - weights[1] - weights[2];
					for (int c = 0; c < 3; c++)
					{
						const object_file_vertex_t *vertex = &mesh->vertices[corners[c]];

						for (int m = 0; m < 3; m++)
						{
							position[m] += vertex->position[m] * weights[c];
							normal[m] += vertex->normal[m] * weights[c];
						}
					}
					unit(normal);
					find_spot(surface, position, normal, 0.05f + errors[chart->level] * 1.6f, &spot);
					if (!lit || looks > 1)
					{
						// (a crack that is only in the textures is not in the
						// grid either: lit from in it, it was dark by steps of
						// the grid's. What the rock tells of it darkens it)
						float under = 0.0f;

						for (int m = 0; m < 3; m++)
						{
							under += (position[m] - spot.position[m]) * normal[m];
						}
						if (surface->stone == ROCK_QUARTZITE && under > 0.0f && under < 0.10f)
						{
							memcpy(spot_lit, position, sizeof(spot_lit));
						}
						else
						{
							memcpy(spot_lit, spot.position, sizeof(spot_lit));
						}
						find_light(surface, spot_lit, normal, &open, &near_open, &sky);
						lit = true;
					}
					find_color(surface, &spot, near_open, sky, color, &rough, &edge);
					{
						float ripe = surface->stone == ROCK_WOOD ? 0.0f : find_ripe(surface, &spot, 1.0f - near_open, edge, sky);

						// (no crust over a patch)
						ripe -= 0.6f * add_patches(spot.position, ripe, surface->lichen, color);
						ripes += clamp01((ripe - ROCK_RIPE_LEAST) / ROCK_RIPE_RANGE) / (float)(looks * looks);
					}
					// The frame as prop_body.glsl makes it
					memcpy(tangent, side_across[chart->side], sizeof(tangent));
					along = dot(tangent, normal);
					for (int m = 0; m < 3; m++)
					{
						tangent[m] -= normal[m] * along;
					}
					unit(tangent);
					cross(normal, tangent, bitangent);
					bumps[0] += dot(spot.normal, tangent);
					bumps[1] += dot(spot.normal, bitangent);
					bumps[2] += dot(spot.normal, normal);
					for (int m = 0; m < 3; m++)
					{
						colors[m] += color[m] / (float)(looks * looks);
					}
					opens += open / (float)(looks * looks);
					roughs += rough / (float)(looks * looks);
					edges += edge / (float)(looks * looks);
					skies += sky / (float)(looks * looks);
				}
				unit(bumps);
				for (int m = 0; m < 3; m++)
				{
					textures->normal[at * 4 + (size_t)m] = to_byte(bumps[m] * 0.5f + 0.5f);
					textures->color[at * 4 + (size_t)m] = to_byte(colors[m]);
				}
				textures->orm[at * 4] = to_byte(0.12f + 0.88f * opens);
				textures->color[at * 4 + 3] = (uint8_t)(255.5f - 127.0f * ripes);
				textures->orm[at * 4 + 1] = to_byte(roughs);
				textures->orm[at * 4 + 2] = to_byte(edges);
				textures->orm[at * 4 + 3] = surface->stone == ROCK_WOOD ? 255 : to_byte(skies);
			}
		}
	}
	ok = surface->stone != ROCK_QUARTZITE || soften(textures, atlas, owners, filled);
	for (size_t i = 0; i < texels; i++)
	{
		filled[i] = filled[i] != 0 ? 1 : 0;
	}
	ok = ok && spread_edges(textures, filled);
	halve(textures->color, size);
	halve(textures->orm, size);
	textures->stone = surface->stone;
	textures->slow_size = size / 2;
	textures->used = (float)covered / (float)texels;
	free(owners);
	free(filled);
	return ok;
}

bool rock_bake(prop_mesh_t *mesh, int levels, const float *errors, const rock_surface_t *surface, int size, rock_textures_t *textures)
{
	const prop_material_t *material = &mesh->materials[0];
	size_t triangles = mesh->index_count / 3;
	uint32_t *same = weld(mesh);
	uint32_t *neighbors = malloc(mesh->index_count * sizeof(uint32_t));
	atlas_t atlas = { 0 };
	cover_t cover = { 0 };
	size_t first = 0;
	double area = 0.0;
	float texels_per_meter = 0.0f;
	bool ok;

	memset(textures, 0, sizeof(*textures));
	textures->size = size;
	atlas.members = malloc(triangles * sizeof(uint32_t));
	atlas.chart_of = malloc(triangles * sizeof(uint32_t));
	ok = same != NULL && neighbors != NULL && atlas.members != NULL && atlas.chart_of != NULL;
	if (ok)
	{
		float low = fminf(fminf(mesh->minimum[0], mesh->minimum[1]), mesh->minimum[2]);
		float high = fmaxf(fmaxf(mesh->maximum[0], mesh->maximum[1]), mesh->maximum[2]);
		float reach = fmaxf(-low, high) + 0.1f;

		memset(atlas.chart_of, 0xFF, triangles * sizeof(uint32_t));
		// (a centimeter a cell, or as near as 4096 of them go)
		cover.low = -reach;
		cover.scale = fminf(100.0f, 4096.0f / (reach * 2.0f));
		cover.width = cover.height = (int)(reach * 2.0f * cover.scale) + 1;
		cover.stamps = calloc((size_t)cover.width * (size_t)cover.height, sizeof(uint32_t));
		ok = cover.stamps != NULL;
	}
	for (int level = 0; ok && level < levels; level++)
	{
		size_t count = (level == 0 ? material->own_index_count : material->lod_index_count[level - 1]) / 3;

		ok = find_neighbors(mesh, same, first, count, neighbors) && cut_level(mesh, neighbors, first, count, level, &cover, &atlas);
		first += count;
	}
	for (int c = 0; ok && c < atlas.count; c++)
	{
		const chart_t *chart = &atlas.charts[c];
		double scale = (double)chart_scale(chart, 1.0f);

		for (uint32_t m = 0; m < chart->count; m++)
		{
			const uint32_t *corners = &mesh->indices[(size_t)atlas.members[chart->first + m] * 3];
			float p[3][2];

			for (int k = 0; k < 3; k++)
			{
				on_side(mesh->vertices[corners[k]].position, chart->side, p[k]);
			}
			area += fabs((double)((p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]))) * 0.5 * scale * scale;
		}
	}
	// As big as they go and still fit
	if (ok)
	{
		float fits = 0.0f;
		float over = sqrtf(0.95f * (float)size * (float)size / (float)area);
		float scale = over * 0.86f;

		for (int attempt = 0; attempt < 12 && (fits <= 0.0f || over / fits > 1.015f); attempt++)
		{
			if (pack(mesh, &atlas, scale, size))
			{
				fits = scale;
			}
			else
			{
				over = scale;
			}
			scale = fits > 0.0f ? 0.5f * (fits + over) : over * 0.85f;
		}
		ok = fits > 0.0f && pack(mesh, &atlas, fits, size);
		texels_per_meter = fits;
	}
	textures->texels_per_meter = texels_per_meter;
	ok = ok && split_vertices(mesh, &atlas, texels_per_meter, size) && bake(mesh, &atlas, errors, surface, textures);
	textures->charts = atlas.count;
	textures->texels_per_meter = texels_per_meter;
	if (!ok)
	{
		rock_textures_free(textures);
	}
	free(same);
	free(neighbors);
	free(atlas.charts);
	free(atlas.members);
	free(atlas.chart_of);
	free(cover.stamps);
	return ok;
}

void rock_textures_free(rock_textures_t *textures)
{
	free(textures->color);
	free(textures->normal);
	free(textures->orm);
	for (int k = 0; k < ROCK_NETS; k++)
	{
		free(textures->nets[k].color);
		free(textures->nets[k].normal);
		free(textures->nets[k].orm);
	}
	memset(textures, 0, sizeof(*textures));
}
