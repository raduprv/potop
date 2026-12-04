// wreck_mesh.c - a breakable building's piece as it is drawn: see wreck_mesh.h

#include "wreck_mesh.h"

#include <SDL3/SDL.h>

const char *const WRECK_MESH_MATERIAL_NAMES[WRECK_MATERIAL_COUNT] = { "wood", "brick", "glass" };

static void cross_3(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

static float dot_3(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void add_vertex(wreck_mesh_t *mesh, const float position[3], const float normal[3], float u, float v, const float tangent[3])
{
	float *out = &mesh->vertices[mesh->vertex_count * 8];
	float *out_tangent = &mesh->tangents[mesh->vertex_count * 4];

	out[0] = position[0];
	out[1] = position[1];
	out[2] = position[2];
	out[3] = normal[0];
	out[4] = normal[1];
	out[5] = normal[2];
	out[6] = u;
	out[7] = v;
	out_tangent[0] = tangent[0];
	out_tangent[1] = tangent[1];
	out_tangent[2] = tangent[2];
	out_tangent[3] = 1.0f;
	mesh->vertex_count++;
}

// A quad, its corners counter clockwise seen from where its normal points;
// u along tangent, v along bitangent (or, grain_down, the other way round)
static void add_quad(wreck_mesh_t *mesh, const float corners[4][3], const float normal[3], const float tangent[3], const float bitangent[3],
	float texture_meters, bool grain_down)
{
	int first = mesh->vertex_count;

	for (int c = 0; c < 4; c++)
	{
		float along = dot_3(corners[c], tangent) / texture_meters;
		float across = dot_3(corners[c], bitangent) / texture_meters;

		if (grain_down)
		{
			// (u along the bitangent, v back along the tangent: the normal,
			// the bitangent and the way v runs keep their turn)
			add_vertex(mesh, corners[c], normal, across, -along, bitangent);
		}
		else
		{
			add_vertex(mesh, corners[c], normal, along, across, tangent);
		}
	}
	mesh->indices[mesh->index_count++] = (uint16_t)first;
	mesh->indices[mesh->index_count++] = (uint16_t)(first + 1);
	mesh->indices[mesh->index_count++] = (uint16_t)(first + 2);
	mesh->indices[mesh->index_count++] = (uint16_t)first;
	mesh->indices[mesh->index_count++] = (uint16_t)(first + 2);
	mesh->indices[mesh->index_count++] = (uint16_t)(first + 3);
}

// A box of these half sizes round its middle: each face's texture laid
// with its u along the face's longer side (a beam's grain, across its
// pictures, along the beam), or its v (down: a board's pictures, their
// grain down them)
static void make_box(wreck_mesh_t *mesh, const float half[3], float texture_meters, bool grain_down)
{
	for (int axis = 0; axis < 3; axis++)
	{
		for (int sign = -1; sign <= 1; sign += 2)
		{
			int first_other = (axis + 1) % 3;
			int second_other = (axis + 2) % 3;
			int along = half[first_other] >= half[second_other] ? first_other : second_other;
			float normal[3] = { 0.0f, 0.0f, 0.0f };
			float tangent[3] = { 0.0f, 0.0f, 0.0f };
			float bitangent[3];
			float corners[4][3];
			static const float signs[4][2] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
			int across;

			normal[axis] = (float)sign;
			tangent[along] = 1.0f;
			cross_3(normal, tangent, bitangent);
			across = SDL_fabsf(bitangent[0]) > 0.5f ? 0 : (SDL_fabsf(bitangent[1]) > 0.5f ? 1 : 2);
			for (int c = 0; c < 4; c++)
			{
				for (int k = 0; k < 3; k++)
				{
					corners[c][k] = normal[k] * half[k] + tangent[k] * signs[c][0] * half[along] + bitangent[k] * signs[c][1] * half[across];
				}
			}
			add_quad(mesh, corners, normal, tangent, bitangent, texture_meters, grain_down);
		}
	}
}

// A log: a prism of WRECK_MESH_LOG_SIDES sides along X, round its middle, smooth on
// its sides (the texture along it and round it), flat at its ends; its
// radius radius_start at -x, tapering evenly to radius_end at +x
static void make_log(wreck_mesh_t *mesh, float radius_start, float radius_end, float half_length, float texture_meters)
{
	float along[3] = { 1.0f, 0.0f, 0.0f };
	int first = mesh->vertex_count;
	// (a tapering side leans towards its thin end)
	float slope = (radius_start - radius_end) / (2.0f * half_length);

	// The sides: a ring of vertices at each end
	for (int s = 0; s <= WRECK_MESH_LOG_SIDES; s++)
	{
		float angle = 2.0f * SDL_PI_F * (float)s / (float)WRECK_MESH_LOG_SIDES;
		float normal[3] = { slope, SDL_cosf(angle), SDL_sinf(angle) };
		float normal_length = SDL_sqrtf(1.0f + slope * slope);
		float v = angle * 0.5f * (radius_start + radius_end) / texture_meters;

		for (int k = 0; k < 3; k++)
		{
			normal[k] /= normal_length;
		}
		for (int end = 0; end < 2; end++)
		{
			float radius = end == 0 ? radius_start : radius_end;
			float position[3] = { end == 0 ? -half_length : half_length, SDL_cosf(angle) * radius, SDL_sinf(angle) * radius };

			add_vertex(mesh, position, normal, position[0] / texture_meters, v, along);
		}
	}
	for (int s = 0; s < WRECK_MESH_LOG_SIDES; s++)
	{
		int a = first + s * 2;

		// (counter clockwise from outside: round from +Y towards +Z, seen
		// from outside, with X going one way)
		mesh->indices[mesh->index_count++] = (uint16_t)a;
		mesh->indices[mesh->index_count++] = (uint16_t)(a + 2);
		mesh->indices[mesh->index_count++] = (uint16_t)(a + 1);
		mesh->indices[mesh->index_count++] = (uint16_t)(a + 1);
		mesh->indices[mesh->index_count++] = (uint16_t)(a + 2);
		mesh->indices[mesh->index_count++] = (uint16_t)(a + 3);
	}
	// The ends: a fan each
	for (int end = 0; end < 2; end++)
	{
		float sign = end == 0 ? -1.0f : 1.0f;
		float normal[3] = { sign, 0.0f, 0.0f };
		float tangent[3] = { 0.0f, 0.0f, 1.0f };
		int middle = mesh->vertex_count;
		float center[3] = { sign * half_length, 0.0f, 0.0f };
		float radius = end == 0 ? radius_start : radius_end;

		add_vertex(mesh, center, normal, 0.5f, 0.5f, tangent);
		for (int s = 0; s < WRECK_MESH_LOG_SIDES; s++)
		{
			float angle = 2.0f * SDL_PI_F * (float)s / (float)WRECK_MESH_LOG_SIDES;
			float position[3] = { sign * half_length, SDL_cosf(angle) * radius, SDL_sinf(angle) * radius };

			add_vertex(mesh, position, normal, 0.5f + 0.5f * SDL_sinf(angle), 0.5f + 0.5f * SDL_cosf(angle), tangent);
		}
		for (int s = 0; s < WRECK_MESH_LOG_SIDES; s++)
		{
			int a = middle + 1 + s;
			int b = middle + 1 + (s + 1) % WRECK_MESH_LOG_SIDES;

			mesh->indices[mesh->index_count++] = (uint16_t)middle;
			mesh->indices[mesh->index_count++] = (uint16_t)(end == 0 ? b : a);
			mesh->indices[mesh->index_count++] = (uint16_t)(end == 0 ? a : b);
		}
	}
}

// A door's leaf, a window's glass: a box with a cell of the details atlas
// (u0 v0 u1 v1) over each broad face, seen from outside, its top up the
// box's own y (or its longer side, a box thinnest along y), a sliver of
// the cell's edge on the narrow faces (WreckingBall's plaster.vert)
static void make_detail_box(wreck_mesh_t *mesh, const float half[3], const float cell[4])
{
	int thinnest = half[0] < half[1] ? (half[0] < half[2] ? 0 : 2) : (half[1] < half[2] ? 1 : 2);
	int up = thinnest != 1 ? 1 : (half[0] >= half[2] ? 0 : 2);
	int across = 3 - thinnest - up;
	static const float signs[4][2] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };

	for (int axis = 0; axis < 3; axis++)
	{
		for (int sign = -1; sign <= 1; sign += 2)
		{
			int first_other = (axis + 1) % 3;
			int second_other = (axis + 2) % 3;
			float normal[3] = { 0.0f, 0.0f, 0.0f };
			float tangent[3] = { 0.0f, 0.0f, 0.0f };
			float bitangent[3];
			float across_axis[3] = { 0.0f, 0.0f, 0.0f };
			float corners[4][3];
			int first = mesh->vertex_count;

			normal[axis] = (float)sign;
			tangent[first_other] = 1.0f;
			cross_3(normal, tangent, bitangent);
			// (seen from outside a broad face, across runs to the right)
			across_axis[across] = 1.0f;
			if (axis == thinnest)
			{
				float up_axis[3] = { 0.0f, 0.0f, 0.0f };
				float turn[3];

				up_axis[up] = 1.0f;
				cross_3(across_axis, up_axis, turn);
				if (dot_3(turn, normal) < 0.0f)
				{
					across_axis[across] = -1.0f;
				}
			}
			for (int c = 0; c < 4; c++)
			{
				float side;
				float down;

				for (int k = 0; k < 3; k++)
				{
					corners[c][k] = normal[k] * half[k] + tangent[k] * signs[c][0] * half[first_other]
						+ bitangent[k] * signs[c][1] * half[second_other];
				}
				down = 0.5f - 0.5f * corners[c][up] / half[up];
				side = 0.5f + 0.5f * dot_3(corners[c], across_axis) / half[across];
				if (axis != thinnest)
				{
					side = 0.015f;
					down = axis == up ? 0.5f + 0.5f * corners[c][across] / half[across] : down;
				}
				add_vertex(mesh, corners[c], normal, cell[0] + side * (cell[2] - cell[0]), cell[1] + down * (cell[3] - cell[1]),
					axis == thinnest ? across_axis : tangent);
			}
			mesh->indices[mesh->index_count++] = (uint16_t)first;
			mesh->indices[mesh->index_count++] = (uint16_t)(first + 1);
			mesh->indices[mesh->index_count++] = (uint16_t)(first + 2);
			mesh->indices[mesh->index_count++] = (uint16_t)first;
			mesh->indices[mesh->index_count++] = (uint16_t)(first + 2);
			mesh->indices[mesh->index_count++] = (uint16_t)(first + 3);
		}
	}
}

// The name of the model a piece is drawn with: its shape, material and
// size as drawn (half, log_half_length), a door's or a window's cell
void wreck_mesh_key(const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell, char *key, size_t key_size)
{
	if (piece->shape == WRECK_PIECE_LOG)
	{
		SDL_snprintf(key, key_size, "wreck:log:%s:%.3f:%.3f:%.3f", WRECK_MESH_MATERIAL_NAMES[piece->material], (double)piece->radius_start,
			(double)piece->radius_end, (double)log_half_length);
	}
	else if (cell != NULL)
	{
		SDL_snprintf(key, key_size, "wreck:detail:%.3f:%.3f:%.3f:%.4f:%.4f", (double)half[0], (double)half[1], (double)half[2], (double)cell[0],
			(double)cell[1]);
	}
	else
	{
		SDL_snprintf(key, key_size, "wreck:box:%s:%.3f:%.3f:%.3f", WRECK_MESH_MATERIAL_NAMES[piece->material], (double)half[0], (double)half[1],
			(double)half[2]);
	}
}

bool wreck_mesh_timber(const wreck_piece_t *piece)
{
	return piece->material == WRECK_MATERIAL_WOOD && (piece->shape == WRECK_PIECE_LOG
		|| SDL_min(piece->half_extents.x, SDL_min(piece->half_extents.y, piece->half_extents.z)) >= WRECK_MESH_BEAM_HALF_THICKNESS);
}

void wreck_mesh_piece(wreck_mesh_t *mesh, const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell,
	float texture_meters, bool turned, float board_gap)
{
	bool timber = wreck_mesh_timber(piece);

	mesh->vertex_count = 0;
	mesh->index_count = 0;
	if (piece->shape == WRECK_PIECE_LOG)
	{
		make_log(mesh, piece->radius_start, piece->radius_end, log_half_length, texture_meters);
	}
	else if (cell != NULL)
	{
		make_detail_box(mesh, half, cell);
	}
	else
	{
		float drawn[3] = { half[0], half[1], half[2] };

		// (a board drawn a hair smaller than it is every way: a dark seam
		// between it and the next, not one smooth sheet like fibreboard)
		if (piece->material == WRECK_MATERIAL_WOOD && !timber)
		{
			for (int k = 0; k < 3; k++)
			{
				drawn[k] = SDL_max(half[k] - 0.5f * board_gap, 0.5f * half[k]);
			}
		}
		// (a look's pictures turned: their grain the other way)
		make_box(mesh, drawn, texture_meters, (piece->material == WRECK_MATERIAL_WOOD && !timber) != turned);
	}
	// (each shape its own place on the pictures, so like boards do not
	// all show the same knots)
	if (cell == NULL)
	{
		char key[WRECK_MESH_KEY_LENGTH];
		uint32_t hash = 2166136261u;
		float offset[2];

		wreck_mesh_key(piece, half, log_half_length, cell, key, sizeof(key));
		for (const char *c = key; *c != '\0'; c++)
		{
			hash = (hash ^ (uint8_t)*c) * 16777619u;
		}
		offset[0] = (float)(hash & 0xffffu) / 65536.0f;
		offset[1] = (float)(hash >> 16) / 65536.0f;
		for (int v = 0; v < mesh->vertex_count; v++)
		{
			mesh->vertices[v * 8 + 6] += offset[0];
			mesh->vertices[v * 8 + 7] += offset[1];
		}
	}
}
