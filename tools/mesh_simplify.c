#include "mesh_simplify.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

// How far a triangle may turn when one of its corners goes elsewhere (the
// cosine)
#define LEAST_FACING 0.35
// How much an open edge and a seam weigh, beside the faces
#define OPEN_EDGE_WEIGHT 10.0
#define SEAM_WEIGHT 2.0

typedef struct
{
	double x;
	double y;
	double z;
} point_t;

// The sum of the squares of a point's distances to planes, each by its
// weight: symmetric, by the point (xx xy xz x, yy yz y, zz z, 1)
typedef struct
{
	double terms[10];
	double weight;                  // the faces' area alone
} quadric_t;

typedef struct
{
	uint32_t from;                  // places
	uint32_t to;
	double error;                   // meters squared
} collapse_t;

typedef struct
{
	const object_file_vertex_t *vertices;
	uint32_t *indices;
	uint8_t *materials;
	size_t triangle_count;
	// Its vertices at one place are one place
	uint32_t *places;
	size_t place_count;
	point_t *points;
	quadric_t *quadrics;
	// The triangles round each place (first: where its begin; the next one's: where they end)
	uint32_t *first;
	uint32_t *around;
	uint8_t *open;                  // on an open edge
	uint8_t *fixed;                 // where more than two triangles share an edge
	double most_slip;               // most_texture_slip
	uint8_t *moved;                 // this pass: it or what is round it changed
} simplify_t;

static point_t subtract(point_t a, point_t b)
{
	return (point_t){ a.x - b.x, a.y - b.y, a.z - b.z };
}

static double dot_product(point_t a, point_t b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

static point_t cross_product(point_t a, point_t b)
{
	return (point_t){ a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x };
}

static void quadric_plane(quadric_t *quadric, point_t normal, point_t on_it, double weight)
{
	double d = -dot_product(normal, on_it);
	double plane[4] = { normal.x, normal.y, normal.z, d };
	int at = 0;

	for (int i = 0; i < 4; i++)
	{
		for (int j = i; j < 4; j++)
		{
			quadric->terms[at++] += weight * plane[i] * plane[j];
		}
	}
}

static double quadric_at(const quadric_t *a, const quadric_t *b, point_t p)
{
	double terms[10];
	double sum;

	for (int i = 0; i < 10; i++)
	{
		terms[i] = a->terms[i] + b->terms[i];
	}
	sum = p.x * (terms[0] * p.x + 2.0 * (terms[1] * p.y + terms[2] * p.z + terms[3])) + p.y * (terms[4] * p.y + 2.0 * (terms[5] * p.z + terms[6]))
		+ p.z * (terms[7] * p.z + 2.0 * terms[8]) + terms[9];
	return fabs(sum) / fmax(a->weight + b->weight, 1e-18);
}

// Vertices at the same place found: each one's place, the places' points
static uint64_t place_hash(const float *position)
{
	uint64_t hash = 1469598103934665603ull;

	for (int k = 0; k < 3; k++)
	{
		hash = (hash ^ (uint64_t)llround((double)position[k] * 1e6)) * 1099511628211ull;
		hash ^= hash >> 29;
	}
	return hash;
}

static bool find_places(simplify_t *mesh, size_t vertex_count)
{
	size_t slots = 64;
	uint32_t *table;

	while (slots < vertex_count * 2)
	{
		slots *= 2;
	}
	table = malloc(sizeof(uint32_t) * slots);
	if (table == NULL)
	{
		return false;
	}
	memset(table, 0xFF, sizeof(uint32_t) * slots);
	for (size_t v = 0; v < vertex_count; v++)
	{
		const float *position = mesh->vertices[v].position;
		size_t slot = (size_t)place_hash(position) & (slots - 1);

		while (table[slot] != UINT32_MAX)
		{
			point_t point = mesh->points[mesh->places[table[slot]]];

			if (fabs(point.x - (double)position[0]) < 1e-6 && fabs(point.y - (double)position[1]) < 1e-6 && fabs(point.z - (double)position[2]) < 1e-6)
			{
				break;
			}
			slot = (slot + 1) & (slots - 1);
		}
		if (table[slot] == UINT32_MAX)
		{
			table[slot] = (uint32_t)v;
			mesh->points[mesh->place_count] = (point_t){ position[0], position[1], position[2] };
			mesh->places[v] = (uint32_t)mesh->place_count++;
		}
		else
		{
			mesh->places[v] = mesh->places[table[slot]];
		}
	}
	free(table);
	return true;
}

static uint32_t place_of(const simplify_t *mesh, size_t triangle, int corner)
{
	return mesh->places[mesh->indices[triangle * 3 + (size_t)corner]];
}

// The triangles with two of a place's corners there gone, those round each
// place listed
static void list_around(simplify_t *mesh)
{
	size_t kept = 0;

	for (size_t t = 0; t < mesh->triangle_count; t++)
	{
		uint32_t a = place_of(mesh, t, 0);
		uint32_t b = place_of(mesh, t, 1);
		uint32_t c = place_of(mesh, t, 2);

		if (a == b || b == c || c == a)
		{
			continue;
		}
		memmove(&mesh->indices[kept * 3], &mesh->indices[t * 3], sizeof(uint32_t) * 3);
		mesh->materials[kept++] = mesh->materials[t];
	}
	mesh->triangle_count = kept;
	memset(mesh->first, 0, sizeof(uint32_t) * (mesh->place_count + 2));
	for (size_t i = 0; i < kept * 3; i++)
	{
		mesh->first[mesh->places[mesh->indices[i]] + 2]++;
	}
	for (size_t p = 0; p < mesh->place_count; p++)
	{
		mesh->first[p + 2] += mesh->first[p + 1];
	}
	for (size_t i = 0; i < kept * 3; i++)
	{
		mesh->around[mesh->first[mesh->places[mesh->indices[i]] + 1]++] = (uint32_t)(i / 3);
	}
}

// The corner of a triangle at a place (-1: none)
static int corner_at(const simplify_t *mesh, uint32_t triangle, uint32_t place)
{
	for (int k = 0; k < 3; k++)
	{
		if (place_of(mesh, triangle, k) == place)
		{
			return k;
		}
	}
	return -1;
}

// How many triangles share the edge from one place to another; seam_out:
// whether its two are not of one piece there (other vertices, materials)
static int edge_triangles(const simplify_t *mesh, uint32_t from, uint32_t to, bool *seam_out)
{
	uint32_t vertices[2] = { 0, 0 };
	uint8_t material = 0;
	int count = 0;

	*seam_out = false;
	for (uint32_t i = mesh->first[from]; i < mesh->first[from + 1]; i++)
	{
		uint32_t triangle = mesh->around[i];
		int own = corner_at(mesh, triangle, from);
		int other = corner_at(mesh, triangle, to);

		if (other < 0)
		{
			continue;
		}
		if (count == 0)
		{
			vertices[0] = mesh->indices[triangle * 3 + (uint32_t)own];
			vertices[1] = mesh->indices[triangle * 3 + (uint32_t)other];
			material = mesh->materials[triangle];
		}
		else
		{
			// (other vertices of the same texture place are no seam: a
			// corner's own normal alone)
			const float *uv_own = mesh->vertices[mesh->indices[triangle * 3 + (uint32_t)own]].uv;
			const float *uv_other = mesh->vertices[mesh->indices[triangle * 3 + (uint32_t)other]].uv;

			*seam_out = *seam_out || material != mesh->materials[triangle] || fabsf(uv_own[0] - mesh->vertices[vertices[0]].uv[0]) > 1e-5f
				|| fabsf(uv_own[1] - mesh->vertices[vertices[0]].uv[1]) > 1e-5f || fabsf(uv_other[0] - mesh->vertices[vertices[1]].uv[0]) > 1e-5f
				|| fabsf(uv_other[1] - mesh->vertices[vertices[1]].uv[1]) > 1e-5f;
		}
		count++;
	}
	return count;
}

static point_t triangle_normal(point_t a, point_t b, point_t c, double *twice_area_out)
{
	point_t normal = cross_product(subtract(b, a), subtract(c, a));
	double length = sqrt(dot_product(normal, normal));

	*twice_area_out = length;
	length = fmax(length, 1e-18);
	return (point_t){ normal.x / length, normal.y / length, normal.z / length };
}

// Every place's planes: its triangles', and one standing on each open edge
// and seam, that keeps it where it runs
static void find_quadrics(simplify_t *mesh)
{
	memset(mesh->quadrics, 0, sizeof(quadric_t) * mesh->place_count);
	memset(mesh->open, 0, mesh->place_count);
	memset(mesh->fixed, 0, mesh->place_count);
	for (size_t t = 0; t < mesh->triangle_count; t++)
	{
		uint32_t places[3] = { place_of(mesh, t, 0), place_of(mesh, t, 1), place_of(mesh, t, 2) };
		double twice_area;
		point_t normal = triangle_normal(mesh->points[places[0]], mesh->points[places[1]], mesh->points[places[2]], &twice_area);

		for (int k = 0; k < 3; k++)
		{
			uint32_t a = places[k];
			uint32_t b = places[(k + 1) % 3];
			point_t along = subtract(mesh->points[b], mesh->points[a]);
			double length = sqrt(dot_product(along, along));
			bool seam;
			int count = edge_triangles(mesh, a, b, &seam);

			quadric_plane(&mesh->quadrics[a], normal, mesh->points[a], twice_area);
			mesh->quadrics[a].weight += twice_area;
			if (count > 2)
			{
				mesh->fixed[a] = mesh->fixed[b] = 1;
			}
			if ((count == 1 || seam) && length > 1e-12)
			{
				point_t beside = cross_product(normal, (point_t){ along.x / length, along.y / length, along.z / length });
				double weight = length * length * (count == 1 ? OPEN_EDGE_WEIGHT : SEAM_WEIGHT);

				quadric_plane(&mesh->quadrics[a], beside, mesh->points[a], weight);
				quadric_plane(&mesh->quadrics[b], beside, mesh->points[a], weight);
				if (count == 1)
				{
					mesh->open[a] = mesh->open[b] = 1;
				}
			}
		}
	}
}

// The vertex at a place that a triangle takes for its corner coming there
// from another: of its material, the one whose texture place is nearest to
// what the triangle's own would be there; UINT32_MAX: none near enough
static uint32_t vertex_there(const simplify_t *mesh, uint32_t triangle, int corner, uint32_t to)
{
	const object_file_vertex_t *own[3];
	point_t points[3];
	point_t edges[2];
	point_t way;
	double aa;
	double ab;
	double bb;
	double determinant;
	double shares[2];
	double expected[2];
	double density = 0.0;
	double best = 1e30;
	double slip = 0.0;
	uint32_t found = UINT32_MAX;

	for (int k = 0; k < 3; k++)
	{
		own[k] = &mesh->vertices[mesh->indices[triangle * 3 + (uint32_t)((corner + k) % 3)]];
		points[k] = mesh->points[place_of(mesh, triangle, (corner + k) % 3)];
	}
	edges[0] = subtract(points[1], points[0]);
	edges[1] = subtract(points[2], points[0]);
	way = subtract(mesh->points[to], points[0]);
	aa = dot_product(edges[0], edges[0]);
	ab = dot_product(edges[0], edges[1]);
	bb = dot_product(edges[1], edges[1]);
	determinant = aa * bb - ab * ab;
	if (determinant < 1e-9 * aa * bb)
	{
		return UINT32_MAX;
	}
	shares[0] = (dot_product(way, edges[0]) * bb - dot_product(way, edges[1]) * ab) / determinant;
	shares[1] = (dot_product(way, edges[1]) * aa - dot_product(way, edges[0]) * ab) / determinant;
	for (int c = 0; c < 2; c++)
	{
		expected[c] = (double)own[0]->uv[c] + shares[0] * (double)(own[1]->uv[c] - own[0]->uv[c]) + shares[1] * (double)(own[2]->uv[c] - own[0]->uv[c]);
	}
	// (how much texture there is to a meter here)
	density = fmax(hypot(own[1]->uv[0] - own[0]->uv[0], own[1]->uv[1] - own[0]->uv[1]) / sqrt(fmax(aa, 1e-18)),
		hypot(own[2]->uv[0] - own[0]->uv[0], own[2]->uv[1] - own[0]->uv[1]) / sqrt(fmax(bb, 1e-18)));
	for (uint32_t i = mesh->first[to]; i < mesh->first[to + 1]; i++)
	{
		uint32_t other = mesh->around[i];
		int k = corner_at(mesh, other, to);
		const object_file_vertex_t *vertex;
		double off;
		double turned;

		if (k < 0 || mesh->materials[other] != mesh->materials[triangle])
		{
			continue;
		}
		vertex = &mesh->vertices[mesh->indices[other * 3 + (uint32_t)k]];
		off = hypot((double)vertex->uv[0] - expected[0], (double)vertex->uv[1] - expected[1]);
		turned = 1.0 - (double)(vertex->normal[0] * own[0]->normal[0] + vertex->normal[1] * own[0]->normal[1] + vertex->normal[2] * own[0]->normal[2]);
		if (off + turned * density * 0.02 < best)
		{
			best = off + turned * density * 0.02;
			slip = off;
			found = mesh->indices[other * 3 + (uint32_t)k];
		}
	}
	return slip <= mesh->most_slip * density * sqrt(dot_product(way, way)) + 1e-6 ? found : UINT32_MAX;
}

// One place's triangles taken to another, where none of them turns over and
// each has a vertex of its own there. False: nothing changed
static bool collapse_edge(simplify_t *mesh, uint32_t from, uint32_t to)
{
	uint32_t taken[64];
	uint32_t count = mesh->first[from + 1] - mesh->first[from];

	if (count > 64)
	{
		return false;
	}
	for (uint32_t i = 0; i < count; i++)
	{
		uint32_t triangle = mesh->around[mesh->first[from] + i];
		int corner = corner_at(mesh, triangle, from);
		point_t points[3];
		point_t before;
		point_t after;
		double area_before;
		double area_after;

		taken[i] = UINT32_MAX;
		if (corner < 0 || corner_at(mesh, triangle, to) >= 0)
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			points[k] = mesh->points[place_of(mesh, triangle, k)];
		}
		before = triangle_normal(points[0], points[1], points[2], &area_before);
		points[corner] = mesh->points[to];
		after = triangle_normal(points[0], points[1], points[2], &area_after);
		if (area_after < 1e-10 || (area_before > 1e-12 && dot_product(before, after) < LEAST_FACING))
		{
			return false;
		}
		taken[i] = vertex_there(mesh, triangle, corner, to);
		if (taken[i] == UINT32_MAX)
		{
			return false;
		}
	}
	// (what is round it left alone till the next pass: the lists are old)
	for (uint32_t i = 0; i < count; i++)
	{
		uint32_t triangle = mesh->around[mesh->first[from] + i];
		int corner = corner_at(mesh, triangle, from);

		for (int k = 0; k < 3; k++)
		{
			mesh->moved[place_of(mesh, triangle, k)] = 1;
		}
		if (corner < 0)
		{
			continue;
		}
		if (taken[i] != UINT32_MAX)
		{
			mesh->indices[triangle * 3 + (uint32_t)corner] = taken[i];
		}
		else
		{
			// (between the two: nothing left of it, list_around takes it out)
			mesh->indices[triangle * 3 + (uint32_t)corner] = mesh->indices[triangle * 3 + (uint32_t)corner_at(mesh, triangle, to)];
		}
	}
	for (int k = 0; k < 10; k++)
	{
		mesh->quadrics[to].terms[k] += mesh->quadrics[from].terms[k];
	}
	mesh->quadrics[to].weight += mesh->quadrics[from].weight;
	return true;
}

static int by_error(const void *a, const void *b)
{
	double first = ((const collapse_t *)a)->error;
	double second = ((const collapse_t *)b)->error;

	return first < second ? -1 : (first > second ? 1 : 0);
}

size_t mesh_simplify(const object_file_vertex_t *vertices, size_t vertex_count, uint32_t *indices, uint8_t *materials, size_t triangle_count,
	float most_off_meters, float most_texture_slip)
{
	simplify_t mesh = { .vertices = vertices, .indices = indices, .materials = materials, .triangle_count = triangle_count,
		.most_slip = (double)most_texture_slip };
	size_t room = vertex_count + 2;
	collapse_t *collapses = malloc(sizeof(collapse_t) * (triangle_count * 6 + 1));
	double most_error = (double)most_off_meters * (double)most_off_meters;
	bool ok;

	mesh.places = malloc(sizeof(uint32_t) * room);
	mesh.points = malloc(sizeof(point_t) * room);
	mesh.quadrics = malloc(sizeof(quadric_t) * room);
	mesh.first = malloc(sizeof(uint32_t) * (room + 1));
	mesh.around = malloc(sizeof(uint32_t) * (triangle_count * 3 + 1));
	mesh.open = malloc(room);
	mesh.fixed = malloc(room);
	mesh.moved = malloc(room);
	ok = collapses != NULL && mesh.places != NULL && mesh.points != NULL && mesh.quadrics != NULL && mesh.first != NULL && mesh.around != NULL
		&& mesh.open != NULL && mesh.fixed != NULL && mesh.moved != NULL && find_places(&mesh, vertex_count);
	if (ok)
	{
		list_around(&mesh);
		find_quadrics(&mesh);
	}
	for (int pass = 0; ok && pass < 200; pass++)
	{
		size_t count = 0;
		size_t done = 0;

		// Each edge the cheaper way of the two it may go
		for (size_t t = 0; t < mesh.triangle_count; t++)
		{
			for (int k = 0; k < 3; k++)
			{
				uint32_t a = place_of(&mesh, t, k);
				uint32_t b = place_of(&mesh, t, (k + 1) % 3);

				for (int way = 0; way < 2; way++)
				{
					uint32_t from = way == 0 ? a : b;
					uint32_t to = way == 0 ? b : a;
					double error;
					bool seam;

					if (mesh.fixed[from])
					{
						continue;
					}
					error = quadric_at(&mesh.quadrics[from], &mesh.quadrics[to], mesh.points[to]);
					// (an open edge's end along it only)
					if (error > most_error || (mesh.open[from] && edge_triangles(&mesh, from, to, &seam) != 1))
					{
						continue;
					}
					collapses[count++] = (collapse_t){ from, to, error };
				}
			}
		}
		qsort(collapses, count, sizeof(collapse_t), by_error);
		memset(mesh.moved, 0, mesh.place_count);
		for (size_t c = 0; c < count; c++)
		{
			if (!mesh.moved[collapses[c].from] && !mesh.moved[collapses[c].to] && collapse_edge(&mesh, collapses[c].from, collapses[c].to))
			{
				done++;
			}
		}
		list_around(&mesh);
		if (done == 0)
		{
			break;
		}
	}
	free(collapses);
	free(mesh.places);
	free(mesh.points);
	free(mesh.quadrics);
	free(mesh.first);
	free(mesh.around);
	free(mesh.open);
	free(mesh.fixed);
	free(mesh.moved);
	return mesh.triangle_count;
}
