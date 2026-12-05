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

// Where a mesh's vertices and indices go (a piece's or a slab's)
typedef struct
{
	float *vertices;
	float *tangents;
	uint16_t *indices;
	int *vertex_count;
	int *index_count;
	int vertex_max;
	int index_max;
} mesh_out_t;

// A shape's place on its column: how far across what room its faces leave
// (0..1) and how far down (meters)
typedef struct
{
	int column;
	float across_share;
	float down_meters;
} placing_t;

static void add_vertex(mesh_out_t *out, const float position[3], const float normal[3], float u, float v, const float tangent[3])
{
	float *vertex;
	float *vertex_tangent;

	if (*out->vertex_count >= out->vertex_max)
	{
		return;
	}
	vertex = &out->vertices[*out->vertex_count * 8];
	vertex_tangent = &out->tangents[*out->vertex_count * 4];
	vertex[0] = position[0];
	vertex[1] = position[1];
	vertex[2] = position[2];
	vertex[3] = normal[0];
	vertex[4] = normal[1];
	vertex[5] = normal[2];
	vertex[6] = u;
	vertex[7] = v;
	vertex_tangent[0] = tangent[0];
	vertex_tangent[1] = tangent[1];
	vertex_tangent[2] = tangent[2];
	vertex_tangent[3] = 1.0f;
	(*out->vertex_count)++;
}

static void add_triangle(mesh_out_t *out, int a, int b, int c)
{
	if (*out->index_count + 3 > out->index_max || a >= out->vertex_max || b >= out->vertex_max || c >= out->vertex_max)
	{
		return;
	}
	out->indices[(*out->index_count)++] = (uint16_t)a;
	out->indices[(*out->index_count)++] = (uint16_t)b;
	out->indices[(*out->index_count)++] = (uint16_t)c;
}

void wreck_mesh_atlas_uv(int column, float across_meters, float down_meters, float uv[2])
{
	uv[0] = ((float)column * WRECK_MESH_ATLAS_COLUMN_METERS + across_meters) / ((float)WRECK_MESH_ATLAS_COLUMNS * WRECK_MESH_ATLAS_COLUMN_METERS);
	uv[1] = down_meters / WRECK_MESH_ATLAS_METERS;
}

// A quad, its corners counter clockwise seen from where its normal points,
// its longer side along: down its column (v back along it, u along
// across, so the normal, u and v keep their turn), at its shape's place
// across the room the face leaves in the column (or squeezed into it, a
// face wider than the column). Column -1: plain, a meter a repeat
static void add_quad(mesh_out_t *out, const float corners[4][3], const float normal[3], const float along[3], const float across[3],
	const placing_t *placing)
{
	int first = *out->vertex_count;
	float across_low = 1e30f;
	float across_high = -1e30f;
	float room = WRECK_MESH_ATLAS_COLUMN_METERS - 2.0f * WRECK_MESH_ATLAS_MARGIN_METERS;
	float width;

	for (int c = 0; c < 4; c++)
	{
		float a = dot_3(corners[c], across);

		across_low = SDL_min(across_low, a);
		across_high = SDL_max(across_high, a);
	}
	width = across_high - across_low;
	for (int c = 0; c < 4; c++)
	{
		float a = dot_3(corners[c], across);
		float down = placing->down_meters - dot_3(corners[c], along);
		float uv[2];

		if (placing->column < 0)
		{
			uv[0] = a;
			uv[1] = down;
		}
		else
		{
			float in_column = width <= room ? WRECK_MESH_ATLAS_MARGIN_METERS + placing->across_share * (room - width) + (a - across_low)
				: WRECK_MESH_ATLAS_MARGIN_METERS + (a - across_low) * room / SDL_max(width, 1e-6f);

			wreck_mesh_atlas_uv(placing->column, in_column, down, uv);
		}
		add_vertex(out, corners[c], normal, uv[0], uv[1], across);
	}
	add_triangle(out, first, first + 1, first + 2);
	add_triangle(out, first, first + 2, first + 3);
}

// A box of these half sizes round its middle, each face down its column
// with its longer side along it (a board's or a beam's grain along the
// piece); a slab's (strips: true) faces wider than a column cut in strips
// as wide as one, each its own place on it, its bottom left out
static void make_box(mesh_out_t *out, const float half[3], const placing_t *placing, bool strips)
{
	float room = WRECK_MESH_ATLAS_COLUMN_METERS - 2.0f * WRECK_MESH_ATLAS_MARGIN_METERS;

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
			static const float signs[4][2] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
			int across;
			int strip_count = 1;

			if (strips && axis == 1 && sign < 0)
			{
				continue;
			}
			normal[axis] = (float)sign;
			tangent[along] = 1.0f;
			cross_3(normal, tangent, bitangent);
			across = SDL_fabsf(bitangent[0]) > 0.5f ? 0 : (SDL_fabsf(bitangent[1]) > 0.5f ? 1 : 2);
			if (strips)
			{
				strip_count = SDL_max((int)SDL_ceilf(2.0f * half[across] / room - 0.001f), 1);
			}
			for (int strip = 0; strip < strip_count; strip++)
			{
				// (each strip its own place: the same stone not side by side)
				float low = -1.0f + 2.0f * (float)strip / (float)strip_count;
				float high = -1.0f + 2.0f * (float)(strip + 1) / (float)strip_count;
				placing_t strip_placing = *placing;
				float corners[4][3];

				if (strip_count > 1)
				{
					uint32_t hash = (uint32_t)(strip * 2654435761u) ^ (uint32_t)(axis * 40503 + sign * 977);

					hash = (hash ^ (hash >> 15)) * 2246822519u;
					strip_placing.down_meters += (float)(hash & 0xffffu) / 65536.0f * WRECK_MESH_ATLAS_METERS;
					strip_placing.across_share = (float)(hash >> 16) / 65536.0f;
				}
				for (int c = 0; c < 4; c++)
				{
					float across_sign = signs[c][1] < 0.0f ? low : high;

					for (int k = 0; k < 3; k++)
					{
						corners[c][k] = normal[k] * half[k] + tangent[k] * signs[c][0] * half[along] + bitangent[k] * across_sign * half[across];
					}
				}
				add_quad(out, corners, normal, tangent, bitangent, &strip_placing);
			}
		}
	}
}

// A log: a prism of WRECK_MESH_LOG_SIDES sides along X, round its middle, smooth on
// its sides (down its column along it, round it squeezed across the
// column), flat at its ends; its radius radius_start at -x, tapering
// evenly to radius_end at +x
static void make_log(mesh_out_t *out, float radius_start, float radius_end, float half_length, const placing_t *placing)
{
	int first = *out->vertex_count;
	// (a tapering side leans towards its thin end)
	float slope = (radius_start - radius_end) / (2.0f * half_length);
	float room = WRECK_MESH_ATLAS_COLUMN_METERS - 2.0f * WRECK_MESH_ATLAS_MARGIN_METERS;
	float round_meters = 2.0f * SDL_PI_F * 0.5f * (radius_start + radius_end);

	// The sides: a ring of vertices at each end
	for (int s = 0; s <= WRECK_MESH_LOG_SIDES; s++)
	{
		float angle = 2.0f * SDL_PI_F * (float)s / (float)WRECK_MESH_LOG_SIDES;
		float normal[3] = { slope, SDL_cosf(angle), SDL_sinf(angle) };
		float round_tangent[3] = { 0.0f, -SDL_sinf(angle), SDL_cosf(angle) };
		float normal_length = SDL_sqrtf(1.0f + slope * slope);
		float share = (float)s / (float)WRECK_MESH_LOG_SIDES;

		for (int k = 0; k < 3; k++)
		{
			normal[k] /= normal_length;
		}
		for (int end = 0; end < 2; end++)
		{
			float radius = end == 0 ? radius_start : radius_end;
			float position[3] = { end == 0 ? -half_length : half_length, SDL_cosf(angle) * radius, SDL_sinf(angle) * radius };
			float down = placing->down_meters + position[0];
			float uv[2];

			if (placing->column < 0)
			{
				uv[0] = share * round_meters;
				uv[1] = down;
			}
			else
			{
				wreck_mesh_atlas_uv(placing->column, WRECK_MESH_ATLAS_MARGIN_METERS + share * SDL_min(room, round_meters), down, uv);
			}
			add_vertex(out, position, normal, uv[0], uv[1], round_tangent);
		}
	}
	for (int s = 0; s < WRECK_MESH_LOG_SIDES; s++)
	{
		int a = first + s * 2;

		// (counter clockwise from outside: round from +Y towards +Z, seen
		// from outside, with X going one way)
		add_triangle(out, a, a + 2, a + 1);
		add_triangle(out, a + 1, a + 2, a + 3);
	}
	// The ends: a fan each
	for (int end = 0; end < 2; end++)
	{
		float sign = end == 0 ? -1.0f : 1.0f;
		float normal[3] = { sign, 0.0f, 0.0f };
		float tangent[3] = { 0.0f, 0.0f, 1.0f };
		int middle = *out->vertex_count;
		float radius = end == 0 ? radius_start : radius_end;
		float cap = SDL_min(room, 2.0f * radius);

		for (int s = -1; s < WRECK_MESH_LOG_SIDES; s++)
		{
			float angle = 2.0f * SDL_PI_F * (float)s / (float)WRECK_MESH_LOG_SIDES;
			float out_share = s < 0 ? 0.0f : 1.0f;
			float position[3] = { sign * half_length, out_share * SDL_cosf(angle) * radius, out_share * SDL_sinf(angle) * radius };
			float across = 0.5f * cap + 0.5f * cap * out_share * SDL_sinf(angle);
			float down = placing->down_meters - sign * 0.5f * cap * out_share * SDL_cosf(angle);
			float uv[2];

			if (placing->column < 0)
			{
				uv[0] = across;
				uv[1] = down;
			}
			else
			{
				wreck_mesh_atlas_uv(placing->column, WRECK_MESH_ATLAS_MARGIN_METERS + across, down, uv);
			}
			add_vertex(out, position, normal, uv[0], uv[1], tangent);
		}
		for (int s = 0; s < WRECK_MESH_LOG_SIDES; s++)
		{
			int a = middle + 1 + s;
			int b = middle + 1 + (s + 1) % WRECK_MESH_LOG_SIDES;

			add_triangle(out, middle, end == 0 ? b : a, end == 0 ? a : b);
		}
	}
}

// A door's leaf, a window's glass: a box with a cell of the details atlas
// (u0 v0 u1 v1) over each broad face, seen from outside, its top up the
// box's own y (or its longer side, a box thinnest along y), a sliver of
// the cell's edge on the narrow faces (WreckingBall's plaster.vert)
static void make_detail_box(mesh_out_t *out, const float half[3], const float cell[4], int outside)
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
			int first = *out->vertex_count;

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
				// (the face looking in, or a narrow one: no glow at night,
				// WRECK_MESH_UNLIT across)
				add_vertex(out, corners[c], normal,
					cell[0] + side * (cell[2] - cell[0]) + (outside != 0 && (axis != thinnest || sign != outside) ? WRECK_MESH_UNLIT : 0.0f),
					cell[1] + down * (cell[3] - cell[1]), axis == thinnest ? across_axis : tangent);
			}
			add_triangle(out, first, first + 1, first + 2);
			add_triangle(out, first, first + 2, first + 3);
		}
	}
}

// The name of the model a piece is drawn with: its shape, material and
// size as drawn (half, log_half_length), a door's or a window's cell, its
// column
void wreck_mesh_key(const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell, int outside, int column, char *key,
	size_t key_size)
{
	if (piece->shape == WRECK_PIECE_LOG)
	{
		SDL_snprintf(key, key_size, "wreck:log:%s:%.3f:%.3f:%.3f:c%d", WRECK_MESH_MATERIAL_NAMES[piece->material], (double)piece->radius_start,
			(double)piece->radius_end, (double)log_half_length, column);
	}
	else if (cell != NULL)
	{
		SDL_snprintf(key, key_size, "wreck:detail:%s:%.3f:%.3f:%.3f:%.4f:%.4f:o%d", WRECK_MESH_MATERIAL_NAMES[piece->material], (double)half[0],
			(double)half[1], (double)half[2], (double)cell[0], (double)cell[1], outside);
	}
	else
	{
		SDL_snprintf(key, key_size, "wreck:box:%s:%.3f:%.3f:%.3f:c%d", WRECK_MESH_MATERIAL_NAMES[piece->material], (double)half[0], (double)half[1],
			(double)half[2], column);
	}
}

int wreck_mesh_outside(const wreck_piece_t *piece, const float center[3])
{
	b3Vec3 axis = { 0.0f, 0.0f, 0.0f };
	b3Vec3 away;
	b3Vec3 turned;
	const float half[3] = { piece->half_extents.x, piece->half_extents.y, piece->half_extents.z };
	int thinnest = half[0] < half[1] ? (half[0] < half[2] ? 0 : 2) : (half[1] < half[2] ? 1 : 2);

	if (piece->shape == WRECK_PIECE_LOG)
	{
		return 0;
	}
	(&axis.x)[thinnest] = 1.0f;
	turned = b3RotateVector(piece->local.q, axis);
	away.x = piece->local.p.x - center[0];
	away.y = 0.0f;
	away.z = piece->local.p.z - center[2];
	return turned.x * away.x + turned.z * away.z >= 0.0f ? 1 : -1;
}

void wreck_mesh_center(const wreck_piece_t *pieces, int count, float center[3])
{
	float low[3] = { 0.0f, 0.0f, 0.0f };
	float high[3] = { 0.0f, 0.0f, 0.0f };

	for (int p = 0; p < count; p++)
	{
		const float at[3] = { pieces[p].local.p.x, pieces[p].local.p.y, pieces[p].local.p.z };

		for (int k = 0; k < 3; k++)
		{
			low[k] = p == 0 ? at[k] : SDL_min(low[k], at[k]);
			high[k] = p == 0 ? at[k] : SDL_max(high[k], at[k]);
		}
	}
	for (int k = 0; k < 3; k++)
	{
		center[k] = 0.5f * (low[k] + high[k]);
	}
}

bool wreck_mesh_timber(const wreck_piece_t *piece)
{
	return piece->material == WRECK_MATERIAL_WOOD && (piece->shape == WRECK_PIECE_LOG
		|| SDL_min(piece->half_extents.x, SDL_min(piece->half_extents.y, piece->half_extents.z)) >= WRECK_MESH_BEAM_HALF_THICKNESS);
}

// A shape's place on its column, from its key (so like boards do not all
// show the same knots, and the same shape always the same ones)
static placing_t key_placing(const char *key, int column)
{
	uint32_t hash = 2166136261u;
	placing_t placing;

	for (const char *c = key; *c != '\0'; c++)
	{
		hash = (hash ^ (uint8_t)*c) * 16777619u;
	}
	placing.column = column;
	placing.across_share = (float)(hash & 0xffffu) / 65536.0f;
	placing.down_meters = (float)(hash >> 16) / 65536.0f * WRECK_MESH_ATLAS_METERS;
	return placing;
}

uint32_t wreck_mesh_piece_shift(const wreck_piece_t *piece, const float half[3], int column, uint32_t number)
{
	float room = WRECK_MESH_ATLAS_COLUMN_METERS - 2.0f * WRECK_MESH_ATLAS_MARGIN_METERS;
	uint32_t hash = number * 2654435761u;
	float smallest = SDL_min(half[0], SDL_min(half[1], half[2]));
	float largest = SDL_max(half[0], SDL_max(half[1], half[2]));
	// (a face's across is its shorter side: the widest of them, the box's
	// middle size)
	float widest = 2.0f * (half[0] + half[1] + half[2] - smallest - largest);
	float across_share = 0.0f;
	uint32_t across;
	uint32_t down;

	if (column < 0)
	{
		return 0u;
	}
	hash = (hash ^ (hash >> 16)) * 2246822519u;
	hash ^= hash >> 13;
	if (piece->shape != WRECK_PIECE_LOG && widest < room)
	{
		across_share = (room - widest) / room * (float)(hash & 0xffffu) / 65536.0f;
	}
	across = (uint32_t)SDL_lroundf(across_share * 4095.0f);
	down = (hash >> 20) & 0xfffu;
	return SDL_min(across, 4095u) | (down << 12);
}

void wreck_mesh_unpack_shift(uint32_t shift, float uv[2])
{
	float room = WRECK_MESH_ATLAS_COLUMN_METERS - 2.0f * WRECK_MESH_ATLAS_MARGIN_METERS;

	uv[0] = (float)(shift & 0xfffu) / 4095.0f * room / ((float)WRECK_MESH_ATLAS_COLUMNS * WRECK_MESH_ATLAS_COLUMN_METERS);
	uv[1] = (float)((shift >> 12) & 0xfffu) / 4096.0f;
}

void wreck_mesh_piece(wreck_mesh_t *mesh, const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell, int outside,
	int column, float board_gap)
{
	bool timber = wreck_mesh_timber(piece);
	mesh_out_t out = { mesh->vertices, mesh->tangents, mesh->indices, &mesh->vertex_count, &mesh->index_count, WRECK_MESH_VERTICES_MAX,
		WRECK_MESH_INDICES_MAX };
	char key[WRECK_MESH_KEY_LENGTH];
	placing_t placing;

	mesh->vertex_count = 0;
	mesh->index_count = 0;
	wreck_mesh_key(piece, half, log_half_length, cell, outside, column, key, sizeof(key));
	placing = key_placing(key, column);
	// (at the left of the room: each piece moved across it by its own
	// shift, wreck_mesh_piece_shift)
	placing.across_share = 0.0f;
	if (piece->shape == WRECK_PIECE_LOG)
	{
		make_log(&out, piece->radius_start, piece->radius_end, log_half_length, &placing);
	}
	else if (cell != NULL)
	{
		make_detail_box(&out, half, cell, outside);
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
		make_box(&out, drawn, &placing, false);
	}
}

void wreck_mesh_slab(wreck_mesh_slab_t *mesh, const float half[3], int column)
{
	mesh_out_t out = { mesh->vertices, mesh->tangents, mesh->indices, &mesh->vertex_count, &mesh->index_count, WRECK_MESH_SLAB_VERTICES_MAX,
		WRECK_MESH_SLAB_INDICES_MAX };
	char key[WRECK_MESH_KEY_LENGTH];

	mesh->vertex_count = 0;
	mesh->index_count = 0;
	SDL_snprintf(key, sizeof(key), "wreck:slab:%.3f:%.3f:%.3f:c%d", (double)half[0], (double)half[1], (double)half[2], column);
	{
		placing_t placing = key_placing(key, column);

		make_box(&out, half, &placing, true);
	}
}
