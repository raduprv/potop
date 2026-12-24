// See rock_sheet.h

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "rock_sheet.h"

void mix(float color[3], const float other[3], float share)
{
	for (int k = 0; k < 3; k++)
	{
		color[k] += (other[k] - color[k]) * share;
	}
}

float clamped(float value)
{
	return fminf(fmaxf(value, 0.0f), 1.0f);
}

static uint8_t to_byte(float value)
{
	return (uint8_t)(clamped(value) * 255.0f + 0.5f);
}

texel_t blended(texel_t a, texel_t b, float share)
{
	a.height += (b.height - a.height) * share;
	a.rough += (b.rough - a.rough) * share;
	a.metal += (b.metal - a.metal) * share;
	mix(a.color, b.color, share);
	return a;
}

bool sheet_paint(const void *sheet, sheet_texel_t made_at, float wide, float tall, int size, int charts, rock_textures_t *textures)
{
	size_t bytes = (size_t)size * (size_t)size * 4;
	float texel = wide / (float)size;
	float tall_texel = tall / (float)size;
	float *heights = malloc((size_t)size * (size_t)size * sizeof(float));
	uint8_t *rough = malloc((size_t)size * (size_t)size);
	uint8_t *metal = malloc((size_t)size * (size_t)size);

	memset(textures, 0, sizeof(*textures));
	textures->size = size;
	textures->slow_size = size;                                    // (the color's as fine as the rest: it is the grain)
	textures->stone = ROCK_WOOD;
	textures->color = malloc(bytes);
	textures->normal = malloc(bytes);
	textures->orm = malloc(bytes);
	textures->charts = charts;
	textures->texels_per_meter = 1.0f / texel;
	textures->used = 1.0f;
	if (heights == NULL || rough == NULL || metal == NULL || textures->color == NULL || textures->normal == NULL || textures->orm == NULL)
	{
		free(heights);
		free(rough);
		free(metal);
		rock_textures_free(textures);
		return false;
	}
	#pragma omp parallel for schedule(dynamic, 8)
	for (int row = 0; row < size; row++)
	{
		float s = ((float)row + 0.5f) * tall_texel;

		for (int column = 0; column < size; column++)
		{
			size_t at = (size_t)row * (size_t)size + (size_t)column;
			texel_t made = made_at(sheet, ((float)column + 0.5f) * texel, s);

			heights[at] = made.height;
			rough[at] = to_byte(made.rough);
			metal[at] = to_byte(made.metal);
			for (int k = 0; k < 3; k++)
			{
				textures->color[at * 4 + (size_t)k] = to_byte(made.color[k]);
			}
			textures->color[at * 4 + 3] = 255;
		}
	}
	#pragma omp parallel for schedule(static)
	for (int row = 0; row < size; row++)
	{
		for (int column = 0; column < size; column++)
		{
			size_t at = (size_t)row * (size_t)size + (size_t)column;
			int left = column > 0 ? column - 1 : 0, right = column < size - 1 ? column + 1 : column;
			size_t over = (size_t)((row + size - 1) % size) * (size_t)size + (size_t)column, under = (size_t)((row + 1) % size) * (size_t)size + (size_t)column;
			float across = (heights[(size_t)row * (size_t)size + (size_t)right] - heights[(size_t)row * (size_t)size + (size_t)left]) / (2.0f * texel);
			float along = (heights[under] - heights[over]) / (2.0f * tall_texel);
			// (the bitangent is toward its foot: the frame as prop_body.glsl
			// makes it from a face's normal and its tangent)
			float n[3] = { -across, along, 1.0f };
			float length = sqrtf(n[0] * n[0] + n[1] * n[1] + 1.0f);
			float round = 0.0f;
			int counted = 0;

			for (int j = -5; j <= 5; j += 2)
			{
				for (int i = -5; i <= 5; i += 2)
				{
					int x = column + i < 0 ? 0 : (column + i >= size ? size - 1 : column + i);

					round += heights[(size_t)((row + j + size) % size) * (size_t)size + (size_t)x];
					counted++;
				}
			}
			for (int k = 0; k < 3; k++)
			{
				textures->normal[at * 4 + (size_t)k] = to_byte(n[k] / length * 0.5f + 0.5f);
			}
			textures->normal[at * 4 + 3] = 255;
			textures->orm[at * 4] = to_byte(1.0f - 750.0f * fmaxf(round / (float)counted - heights[at] - 0.0001f, 0.0f));
			textures->orm[at * 4 + 1] = rough[at];
			textures->orm[at * 4 + 2] = metal[at];
			textures->orm[at * 4 + 3] = 255;
		}
	}
	free(heights);
	free(rough);
	free(metal);
	return true;
}

float dot(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

void cross(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

void unit(float v[3])
{
	float length = sqrtf(dot(v, v)) + 1e-12f;

	for (int k = 0; k < 3; k++)
	{
		v[k] /= length;
	}
}

uint32_t add_vertex(prop_mesh_t *mesh, const float position[3], const float normal[3], const float tangent[3], float u, float v)
{
	object_file_vertex_t *vertex = &mesh->vertices[mesh->vertex_count];

	memcpy(vertex->position, position, sizeof(vertex->position));
	memcpy(vertex->normal, normal, sizeof(vertex->normal));
	unit(vertex->normal);
	memcpy(vertex->tangent, tangent, 3 * sizeof(float));
	{
		float along = dot(vertex->tangent, vertex->normal);

		for (int k = 0; k < 3; k++)
		{
			vertex->tangent[k] -= vertex->normal[k] * along;
			mesh->minimum[k] = fminf(mesh->minimum[k], position[k]);
			mesh->maximum[k] = fmaxf(mesh->maximum[k], position[k]);
		}
		unit(vertex->tangent);
	}
	vertex->tangent[3] = 1.0f;
	vertex->uv[0] = u;
	vertex->uv[1] = v;
	return (uint32_t)mesh->vertex_count++;
}

void add_triangle(prop_mesh_t *mesh, uint32_t a, uint32_t b, uint32_t c)
{
	const object_file_vertex_t *v[3] = { &mesh->vertices[a], &mesh->vertices[b], &mesh->vertices[c] };
	float one[3], other[3], facing[3], normal[3];

	for (int k = 0; k < 3; k++)
	{
		one[k] = v[1]->position[k] - v[0]->position[k];
		other[k] = v[2]->position[k] - v[0]->position[k];
		normal[k] = v[0]->normal[k] + v[1]->normal[k] + v[2]->normal[k];
	}
	cross(one, other, facing);
	if (dot(facing, facing) < 1e-16f)
	{
		return;
	}
	mesh->indices[mesh->index_count++] = a;
	mesh->indices[mesh->index_count++] = dot(facing, normal) >= 0.0f ? b : c;
	mesh->indices[mesh->index_count++] = dot(facing, normal) >= 0.0f ? c : b;
}

void add_quad(prop_mesh_t *mesh, uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
	add_triangle(mesh, a, b, c);
	add_triangle(mesh, a, c, d);
}

bool sheet_mesh_start(prop_mesh_t *mesh, size_t most_triangles, float wide)
{
	prop_material_t *material = &mesh->materials[0];

	memset(mesh, 0, sizeof(*mesh));
	mesh->vertices = malloc(most_triangles * sizeof(*mesh->vertices));
	mesh->indices = malloc(most_triangles * 3 * sizeof(*mesh->indices));
	if (mesh->vertices == NULL || mesh->indices == NULL)
	{
		prop_mesh_free(mesh);
		return false;
	}
	mesh->vertex_capacity = most_triangles;
	mesh->index_capacity = most_triangles * 3;
	for (int k = 0; k < 3; k++)
	{
		mesh->minimum[k] = 1e9f;
		mesh->maximum[k] = -1e9f;
		material->base_color[k] = 1.0f;
	}
	mesh->material_count = 1;
	strcpy(material->name, "wood");
	material->weathered = true;
	material->texture_meters = wide;
	material->metallic = 1.0f;
	material->roughness = 1.0f;
	return true;
}

size_t sheet_mesh_level(prop_mesh_t *mesh, int level, size_t before, float error)
{
	if (level == 0)
	{
		mesh->materials[0].own_index_count = mesh->index_count;
	}
	else
	{
		mesh->materials[0].lod_index_count[level - 1] = mesh->index_count - before;
		mesh->lod_errors[level - 1] = error;
	}
	return (mesh->index_count - before) / 3;
}
