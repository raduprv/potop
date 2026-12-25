// A building in the actors' stage: see actor_stage_farm.h

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "actor_stage_farm.h"
#include "module_file.h"

#define CELL_METERS 0.5f
#define CELLS 64                           // each way round its middle
#define RADIANS (3.14159265f / 180.0f)

static uint8_t *file_read(const char *path, size_t *size_out)
{
	FILE *file = fopen(path, "rb");
	uint8_t *data = NULL;
	long size;

	if (file == NULL)
	{
		fprintf(stderr, "Cannot read %s\n", path);
		return NULL;
	}
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	data = size > 0 ? malloc((size_t)size) : NULL;
	if (data != NULL && fread(data, 1, (size_t)size, file) != (size_t)size)
	{
		free(data);
		data = NULL;
	}
	fclose(file);
	*size_out = data != NULL ? (size_t)size : 0;
	return data;
}

static void color_of(const char *material, uint8_t color[3])
{
	static const struct
	{
		const char *name;
		uint8_t color[3];
	} colors[] = {
		{ "roof", { 150, 128, 86 } }, { "roof_timber", { 128, 112, 94 } }, { "base", { 140, 136, 126 } }, { "log", { 118, 100, 80 } }, { "iron", { 60, 58, 58 } },
		{ "floor", { 84, 66, 44 } }, { "ceiling", { 186, 162, 92 } }, { "glass", { 90, 110, 120 } }, { "details", { 122, 108, 90 } }
	};

	color[0] = color[1] = color[2] = 130;
	for (size_t k = 0; k < sizeof(colors) / sizeof(colors[0]); k++)
	{
		if (strcmp(material, colors[k].name) == 0)
		{
			memcpy(color, colors[k].color, 3);
		}
	}
}

// One of its parts' model, turned and put where it goes
static bool part_add(stage_farm_t *farm, const char *path, const float place[3], float yaw_radians, bool body)
{
	size_t size;
	uint8_t *data = file_read(path, &size);
	const object_file_header_t *header = (const object_file_header_t *)data;
	const object_file_vertex_t *vertices;
	const uint32_t *indices;
	const object_file_material_t *materials;
	const uint8_t *at;
	uint32_t most;
	float sine = sinf(yaw_radians);
	float cosine = cosf(yaw_radians);

	if (data == NULL || size < sizeof(*header) || memcmp(header->magic, OBJECT_FILE_MAGIC, 4) != 0 || (header->flags & (OBJECT_FILE_PLANT | OBJECT_FILE_SNOW)) != 0)
	{
		fprintf(stderr, "%s: not a building's .pobj\n", path);
		free(data);
		return false;
	}
	vertices = (const object_file_vertex_t *)(header + 1);
	at = (const uint8_t *)(vertices + header->vertex_count) + (header->flags & OBJECT_FILE_WEATHERING ? header->vertex_count * sizeof(object_file_weathering_vertex_t) : 0);
	indices = (const uint32_t *)at;
	materials = (const object_file_material_t *)(indices + header->index_count);
	most = farm->triangle_count + header->index_count / 3;
	farm->corners = realloc(farm->corners, (size_t)most * 3 * sizeof(*farm->corners));
	farm->colors = realloc(farm->colors, (size_t)most * sizeof(*farm->colors));
	farm->solid = realloc(farm->solid, (size_t)most * sizeof(*farm->solid));
	farm->shown = realloc(farm->shown, (size_t)most * sizeof(*farm->shown));
	for (uint32_t m = 0; m < header->material_count; m++)
	{
		const object_file_material_t *material = &materials[m];
		uint8_t color[3];

		color_of(material->name, color);
		for (uint32_t t = 0; t < material->index_count / 3; t++)
		{
			uint32_t triangle = farm->triangle_count++;

			for (int c = 0; c < 3; c++)
			{
				const float *p = vertices[indices[material->index_offset + t * 3 + (uint32_t)c]].position;
				float *out = farm->corners[triangle * 3 + (uint32_t)c];

				out[0] = farm->x + place[0] + p[0] * cosine + p[2] * sine;
				out[1] = farm->y + place[1] + p[1];
				out[2] = farm->z + place[2] - p[0] * sine + p[2] * cosine;
			}
			memcpy(farm->colors[triangle], color, 3);
			// (as the engine has it: what is cut out or passable stops no one)
			farm->solid[triangle] = (material->flags & OBJECT_MATERIAL_COLLISION_ONLY) != 0
				|| (material->flags & (OBJECT_MATERIAL_ALPHA_TESTED | OBJECT_MATERIAL_PASSABLE)) == 0;
			farm->shown[triangle] = (material->flags & OBJECT_MATERIAL_COLLISION_ONLY) == 0;
		}
	}
	at = (const uint8_t *)(materials + header->material_count);
	for (uint32_t t = 0; t < header->texture_count; t++)
	{
		at += sizeof(object_file_texture_t) + ((const object_file_texture_t *)at)->compressed_size;
	}
	if (header->flags & OBJECT_FILE_EMISSIVE_GROUPS)
	{
		at += 4 + *(const uint32_t *)at * sizeof(object_file_emissive_group_t);
	}
	if (header->flags & OBJECT_FILE_EFFECTS)
	{
		at += 4 + *(const uint32_t *)at * sizeof(object_file_effect_t);
	}
	if (header->flags & OBJECT_FILE_FOOTPRINT)
	{
		at += 4 + *(const uint32_t *)at * sizeof(object_file_footprint_t);
	}
	if (body && (header->flags & OBJECT_FILE_SPOTS))
	{
		farm->spot_count = (int)*(const uint32_t *)at;
		farm->spot_count = farm->spot_count < OBJECT_FILE_MAX_SPOTS ? farm->spot_count : OBJECT_FILE_MAX_SPOTS;
		memcpy(farm->spots, at + 4, (size_t)farm->spot_count * sizeof(object_file_spot_t));
	}
	free(data);
	return true;
}

static int cell_of(float value, float middle)
{
	int cell = (int)floorf((value - middle) / CELL_METERS) + CELLS / 2;

	return cell < 0 ? 0 : (cell >= CELLS ? CELLS - 1 : cell);
}

static void triangle_cells(const stage_farm_t *farm, uint32_t triangle, int out[4])
{
	const float (*p)[3] = (const float (*)[3])&farm->corners[triangle * 3];

	out[0] = cell_of(fminf(p[0][0], fminf(p[1][0], p[2][0])), farm->x);
	out[1] = cell_of(fmaxf(p[0][0], fmaxf(p[1][0], p[2][0])), farm->x);
	out[2] = cell_of(fminf(p[0][2], fminf(p[1][2], p[2][2])), farm->z);
	out[3] = cell_of(fmaxf(p[0][2], fmaxf(p[1][2], p[2][2])), farm->z);
}

static bool cells_make(stage_farm_t *farm)
{
	uint32_t *filled = calloc(CELLS * CELLS, sizeof(uint32_t));

	farm->cell_first = calloc(CELLS * CELLS + 1, sizeof(uint32_t));
	if (filled == NULL || farm->cell_first == NULL)
	{
		free(filled);
		return false;
	}
	for (int pass = 0; pass < 2; pass++)
	{
		for (uint32_t t = 0; t < farm->triangle_count; t++)
		{
			int cells[4];

			if (!farm->solid[t])
			{
				continue;
			}
			triangle_cells(farm, t, cells);
			for (int j = cells[2]; j <= cells[3]; j++)
			{
				for (int i = cells[0]; i <= cells[1]; i++)
				{
					int cell = j * CELLS + i;

					if (pass == 0)
					{
						farm->cell_first[cell + 1]++;
					}
					else
					{
						farm->cell_triangles[farm->cell_first[cell] + filled[cell]++] = t;
					}
				}
			}
		}
		if (pass == 0)
		{
			for (int cell = 0; cell < CELLS * CELLS; cell++)
			{
				farm->cell_first[cell + 1] += farm->cell_first[cell];
			}
			farm->cell_triangles = malloc((size_t)(farm->cell_first[CELLS * CELLS] + 1) * sizeof(uint32_t));
			if (farm->cell_triangles == NULL)
			{
				free(filled);
				return false;
			}
		}
	}
	free(filled);
	return true;
}

bool stage_farm_load(stage_farm_t *farm, const char *module_path, const char *directory, float x, float y, float z, bool open)
{
	module_file_t *module = malloc(sizeof(*module));
	char text[256];
	int opened;
	bool ok;

	memset(farm, 0, sizeof(*farm));
	farm->x = x;
	farm->y = y;
	farm->z = z;
	ok = module != NULL && module_file_read(module_path, module, text, sizeof(text));
	if (!ok)
	{
		fprintf(stderr, "%s: %s\n", module_path, module != NULL ? text : "no memory");
	}
	opened = ok ? module_file_find_state(module, "open") : -1;
	for (int k = 0; ok && k < module->part_count; k++)
	{
		const module_file_part_t *part = &module->parts[k];
		// (what is out in front of it is its yard's gate)
		bool gate = part->position[2] > 5.0f;
		float yaw = part->yaw_degrees + (open && opened >= 0 && !gate ? module->poses[opened][k].angle_degrees : 0.0f);
		char path[600];

		snprintf(path, sizeof(path), "%s/objects/%s.pobj", directory, part->model);
		ok = part_add(farm, path, part->position, yaw * RADIANS, k == 0);
	}
	free(module);
	return ok && cells_make(farm);
}

void stage_farm_destroy(stage_farm_t *farm)
{
	free(farm->corners);
	free(farm->colors);
	free(farm->solid);
	free(farm->shown);
	free(farm->cell_first);
	free(farm->cell_triangles);
	memset(farm, 0, sizeof(*farm));
}

// How far along from a point a triangle is met (either side of it), below
// 0: it is not
static float triangle_cast(const float (*p)[3], const float from[3], const float along[3])
{
	float e[2][3];
	float h[3];
	float s[3];
	float q[3];
	float a;
	float u;
	float v;
	float t;

	for (int k = 0; k < 3; k++)
	{
		e[0][k] = p[1][k] - p[0][k];
		e[1][k] = p[2][k] - p[0][k];
		s[k] = from[k] - p[0][k];
	}
	h[0] = along[1] * e[1][2] - along[2] * e[1][1];
	h[1] = along[2] * e[1][0] - along[0] * e[1][2];
	h[2] = along[0] * e[1][1] - along[1] * e[1][0];
	a = e[0][0] * h[0] + e[0][1] * h[1] + e[0][2] * h[2];
	if (fabsf(a) < 1e-9f)
	{
		return -1.0f;
	}
	u = (s[0] * h[0] + s[1] * h[1] + s[2] * h[2]) / a;
	q[0] = s[1] * e[0][2] - s[2] * e[0][1];
	q[1] = s[2] * e[0][0] - s[0] * e[0][2];
	q[2] = s[0] * e[0][1] - s[1] * e[0][0];
	v = (along[0] * q[0] + along[1] * q[1] + along[2] * q[2]) / a;
	t = (e[1][0] * q[0] + e[1][1] * q[1] + e[1][2] * q[2]) / a;
	return u < 0.0f || v < 0.0f || u + v > 1.0f || t < 0.0f || t > 1.0f ? -1.0f : t;
}

float stage_farm_cast(const stage_farm_t *farm, const float from[3], const float to[3])
{
	float along[3] = { to[0] - from[0], to[1] - from[1], to[2] - from[2] };
	int steps = (int)(sqrtf(along[0] * along[0] + along[2] * along[2]) / (0.5f * CELL_METERS)) + 1;
	int before = -1;
	float nearest = 2.0f;

	// (the cells under it, half a cell at a time, each with those round it)
	for (int k = 0; k <= steps; k++)
	{
		float share = (float)k / (float)steps;
		int i = cell_of(from[0] + along[0] * share, farm->x);
		int j = cell_of(from[2] + along[2] * share, farm->z);

		if (j * CELLS + i == before)
		{
			continue;
		}
		before = j * CELLS + i;
		for (int n = 0; n < 9; n++)
		{
			int cell_i = i + n % 3 - 1;
			int cell_j = j + n / 3 - 1;

			if (cell_i < 0 || cell_j < 0 || cell_i >= CELLS || cell_j >= CELLS)
			{
				continue;
			}
			for (uint32_t t = farm->cell_first[cell_j * CELLS + cell_i]; t < farm->cell_first[cell_j * CELLS + cell_i + 1]; t++)
			{
				float hit = triangle_cast((const float (*)[3])&farm->corners[farm->cell_triangles[t] * 3], from, along);

				nearest = hit >= 0.0f && hit < nearest ? hit : nearest;
			}
		}
		if (nearest <= share)
		{
			break;
		}
	}
	return nearest <= 1.0f ? nearest : -1.0f;
}

float stage_farm_floor(const stage_farm_t *farm, float x, float z, float most, float base)
{
	float from[3] = { x, most, z };
	float to[3] = { x, base, z };
	float hit = most > base ? stage_farm_cast(farm, from, to) : -1.0f;

	return hit >= 0.0f ? most + (base - most) * hit : base;
}

bool stage_farm_blocked(const stage_farm_t *farm, float x, float z, float radius, float low, float high)
{
	// (rays across it both ways, at some heights, and down its middle)
	for (int h = 0; h < 4; h++)
	{
		float y = low + (high - low) * (float)h / 3.0f;

		for (int k = 0; k < 4; k++)
		{
			float round = 0.7853982f * (float)k;
			float dx = radius * sinf(round);
			float dz = radius * cosf(round);

			if (stage_farm_cast(farm, (float[3]){ x - dx, y, z - dz }, (float[3]){ x + dx, y, z + dz }) >= 0.0f)
			{
				return true;
			}
		}
	}
	return stage_farm_cast(farm, (float[3]){ x, high, z }, (float[3]){ x, low, z }) >= 0.0f;
}

// How far a point is from a triangle, squared (Ericson's regions)
static float triangle_distance(const float (*t)[3], const float p[3])
{
	float ab[3];
	float ac[3];
	float ap[3];
	float at[3];
	float d1 = 0.0f;
	float d2 = 0.0f;
	float bb = 0.0f;
	float bc = 0.0f;
	float cc = 0.0f;
	float v;
	float w;
	float whole;
	float distance = 0.0f;

	for (int k = 0; k < 3; k++)
	{
		ab[k] = t[1][k] - t[0][k];
		ac[k] = t[2][k] - t[0][k];
		ap[k] = p[k] - t[0][k];
		d1 += ab[k] * ap[k];
		d2 += ac[k] * ap[k];
		bb += ab[k] * ab[k];
		bc += ab[k] * ac[k];
		cc += ac[k] * ac[k];
	}
	whole = bb * cc - bc * bc;
	v = whole > 1e-12f ? (cc * d1 - bc * d2) / whole : -1.0f;
	w = whole > 1e-12f ? (bb * d2 - bc * d1) / whole : -1.0f;
	if (v >= 0.0f && w >= 0.0f && v + w <= 1.0f)
	{
		for (int k = 0; k < 3; k++)
		{
			at[k] = ap[k] - ab[k] * v - ac[k] * w;
			distance += at[k] * at[k];
		}
		return distance;
	}
	distance = 1e9f;
	for (int edge = 0; edge < 3; edge++)
	{
		const float *a = t[edge];
		const float *b = t[(edge + 1) % 3];
		float along = 0.0f;
		float size = 0.0f;
		float off = 0.0f;

		for (int k = 0; k < 3; k++)
		{
			along += (b[k] - a[k]) * (p[k] - a[k]);
			size += (b[k] - a[k]) * (b[k] - a[k]);
		}
		along = size > 1e-12f ? fminf(fmaxf(along / size, 0.0f), 1.0f) : 0.0f;
		for (int k = 0; k < 3; k++)
		{
			float d = p[k] - a[k] - (b[k] - a[k]) * along;

			off += d * d;
		}
		distance = fminf(distance, off);
	}
	return distance;
}

bool stage_farm_touches(const stage_farm_t *farm, const float from[3], const float to[3], float radius)
{
	float length = sqrtf((to[0] - from[0]) * (to[0] - from[0]) + (to[1] - from[1]) * (to[1] - from[1]) + (to[2] - from[2]) * (to[2] - from[2]));
	int steps = (int)(length / (0.5f * radius)) + 1;

	for (int k = 0; k <= steps; k++)
	{
		float share = (float)k / (float)steps;
		float p[3] = { from[0] + (to[0] - from[0]) * share, from[1] + (to[1] - from[1]) * share, from[2] + (to[2] - from[2]) * share };

		for (int j = cell_of(p[2] - radius, farm->z); j <= cell_of(p[2] + radius, farm->z); j++)
		{
			for (int i = cell_of(p[0] - radius, farm->x); i <= cell_of(p[0] + radius, farm->x); i++)
			{
				for (uint32_t n = farm->cell_first[j * CELLS + i]; n < farm->cell_first[j * CELLS + i + 1]; n++)
				{
					if (triangle_distance((const float (*)[3])&farm->corners[farm->cell_triangles[n] * 3], p) < radius * radius)
					{
						return true;
					}
				}
			}
		}
	}
	return false;
}
