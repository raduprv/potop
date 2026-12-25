// An animal's coat: its skin cut into pieces and laid out on a picture, each
// texel painted by where it is on the animal (the same formula for all of
// it, so nothing shows where the pieces meet), its eyes, and its tufts: the
// long hairs of the tail, the ruff, the cheeks, the belly, faces of their
// own cut out by the picture's alpha.

#include <stdio.h>
#include <stdlib.h>

#include "animal_kind.h"

#define PICTURE_SIDE 2048
#define STRIP_WIDTH (PICTURE_SIDE / STRIP_COLUMNS)
#define STRIP_HEIGHT 256
#define EYE_SIDE 128                       // and the eyes', under them at the left
#define MOUTH_SIDE 128                     // and its mouth's inside, under those
#define GAP 6                              // texels between pieces
#define SMOOTHINGS 10
#define EYE_ROUND 20
#define EYE_RINGS 10
#define PART_FINER 9                       // after part_of's

typedef struct
{
	uint32_t low;
	uint32_t high;
	uint32_t triangle;
} edge_t;

typedef struct
{
	float low[2];
	float high[2];
	int width;                             // texels, the gap in
	int height;
	int x;
	int y;
	uint32_t first;                        // of the triangles in its order
	uint32_t count;
	float finer;                           // so many times the others' texels
	int axis;                              // 0 to 5: which way it faces (+x -x +y -y +z -z)
} piece_t;

static uint32_t random_next(uint32_t *state)
{
	uint32_t x = *state;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*state = x;
	return x;
}

float random_share(uint32_t *state)
{
	return (float)(random_next(state) & 0xFFFFFFu) / 16777216.0f;
}

static float hashed(int x, int y, int z)
{
	uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)z * 2147483647u;

	h = (h ^ (h >> 13)) * 1274126177u;
	return (float)((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
}

// 0 to 1, a feature a unit
float noise_at(vector_t p, float scale)
{
	float x = p.x * scale + 100.0f;
	float y = p.y * scale + 100.0f;
	float z = p.z * scale + 100.0f;
	int i = (int)floorf(x);
	int j = (int)floorf(y);
	int k = (int)floorf(z);
	float u = number_ease(x - (float)i);
	float v = number_ease(y - (float)j);
	float w = number_ease(z - (float)k);
	float sum = 0.0f;

	for (int c = 0; c < 8; c++)
	{
		sum += hashed(i + (c & 1), j + ((c >> 1) & 1), k + (c >> 2)) * ((c & 1) ? u : 1.0f - u) * (((c >> 1) & 1) ? v : 1.0f - v) * ((c >> 2) ? w : 1.0f - w);
	}
	return sum;
}

void toward(vector_t *color, float r, float g, float b, float amount)
{
	*color = vector_mix(*color, vector_of(r, g, b), number_clamp(amount, 0.0f, 1.0f));
}

float above(float value, float edge, float soft)
{
	return number_ease((value - edge) / soft + 0.5f);
}

bool is_leg(int bone, bool *front_out)
{
	int leg = (bone - BONE_LEGS) / LEG_BONES;

	*front_out = leg == LEG_FRONT_LEFT || leg == LEG_FRONT_RIGHT;
	return bone >= BONE_LEGS;
}

// The color of the coat at a point (sRGB, 0 to 255): red above, white
// under, black socks and ears, a white tail's tip
vector_t fox_color(const animal_t *animal, vector_t p, vector_t n, int bone)
{
	vector_t color = vector_of(176.0f, 95.0f, 48.0f);
	float ragged = (noise_at(p, 90.0f) - 0.5f) + 0.6f * (noise_at(p, 230.0f) - 0.5f);
	float broad = noise_at(p, 22.0f) - 0.5f;
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	bool of_tail = bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6;
	bool of_head = bone == BONE_HEAD || bone == BONE_JAW;
	bool of_ear = bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT;
	float side = fabsf(p.x);

	// Darker along the back, over the shoulders; paler down the flanks
	if (!of_head && !of_ear)
	{
		toward(&color, 128.0f, 62.0f, 32.0f, 0.85f * above(n.y + 0.35f * ragged, 0.55f, 0.7f) * (p.y > 0.30f ? 1.0f : 0.0f));
		toward(&color, 194.0f, 128.0f, 78.0f, 0.60f * above(0.345f - p.y + 0.02f * ragged, 0.0f, 0.06f) * (of_tail ? 0.0f : 1.0f));
	}
	color = vector_scale(color, 1.0f + 0.16f * broad + 0.10f * ragged);
	if (of_tail)
	{
		// Rust, its long hairs tipped with black, the end white
		toward(&color, 132.0f, 74.0f, 44.0f, 0.35f + 0.5f * above(n.y, 0.1f, 1.0f));
		toward(&color, 78.0f, 50.0f, 36.0f, 0.40f * above(ragged + 0.5f * broad, 0.10f, 0.6f) + 0.45f * above(-0.445f - p.z + 0.02f * ragged, 0.0f, 0.08f));
		toward(&color, 238.0f, 231.0f, 218.0f, above(-0.490f - p.z + 0.022f * ragged, 0.0f, 0.014f));
		return color;
	}
	if (!of_leg && !of_head && !of_ear)
	{
		// The belly, the chest, the throat
		float under = above(-n.y + 0.30f * ragged, p.z > 0.15f ? 0.30f : 0.48f, 0.30f);
		float chest = above(n.z + 0.20f * ragged, 0.42f, 0.35f) * above(p.z, 0.15f, 0.05f) * above(0.435f - p.y, 0.0f, 0.04f)
			* above(0.050f - side + 0.012f * ragged, 0.0f, 0.010f);

		toward(&color, 236.0f, 228.0f, 212.0f, fmaxf(under, chest));
	}
	if (of_leg)
	{
		// Its socks: black, higher up the front of it
		float top = front ? 0.150f + 0.075f * number_clamp(n.z, 0.0f, 1.0f) : 0.118f + 0.050f * number_clamp(n.z, 0.0f, 1.0f);
		// (white hairs inside the thighs)
		float inside = -n.x * (p.x > 0.0f ? 1.0f : -1.0f);

		toward(&color, 226.0f, 206.0f, 178.0f, 0.75f * above(inside + 0.2f * ragged, 0.55f, 0.4f) * above(p.y, 0.19f, 0.05f));
		toward(&color, 36.0f, 28.0f, 25.0f, above(top - p.y + 0.030f * ragged, 0.0f, 0.035f));
		toward(&color, 22.0f, 19.0f, 18.0f, above(-n.y, 0.75f, 0.2f) * above(0.012f - p.y, 0.0f, 0.006f));
		return vector_scale(color, 0.96f + 0.10f * ragged);
	}
	if (of_ear)
	{
		vector_t root = animal->bones[bone].place;
		float out = root.x > 0.0f ? 1.0f : -1.0f;
		float opening = vector_dot(n, vector_unit(vector_of(out * 0.50f, 0.0f, 0.87f)));
		float up = (p.y - root.y) / 0.070f;

		// Black behind, pale fur inside, dark deep in it
		toward(&color, 30.0f, 24.0f, 22.0f, above(up + 0.15f * ragged, 0.30f, 0.30f) * above(-opening, 0.20f, 0.35f));
		toward(&color, 214.0f, 194.0f, 170.0f, 0.90f * above(opening, 0.25f, 0.3f));
		toward(&color, 120.0f, 84.0f, 70.0f, 0.60f * above(opening, 0.80f, 0.2f) * above(0.45f - up, 0.0f, 0.4f));
		toward(&color, 40.0f, 30.0f, 26.0f, 0.8f * above(up, 0.92f, 0.12f));
		return color;
	}
	if (of_head)
	{
		float muzzle = above(p.z, 0.345f, 0.03f);
		float line = 0.4835f - 0.085f * fmaxf(p.z - 0.350f, 0.0f) - 0.10f * fmaxf(0.335f - p.z, 0.0f);
		float eye = 1e9f;
		float tear;

		toward(&color, 188.0f, 106.0f, 56.0f, 0.7f);
		toward(&color, 150.0f, 80.0f, 42.0f, 0.6f * above(n.y, 0.75f, 0.4f) * (1.0f - muzzle));
		// White lips, cheeks, chin
		toward(&color, 240.0f, 234.0f, 222.0f, above(line - p.y + 0.006f * ragged, 0.0f, 0.006f));
		toward(&color, 240.0f, 234.0f, 222.0f, bone == BONE_JAW ? 1.0f : 0.0f);
		// Dark from the eye down the side of the nose
		{
			vector_t from = vector_of(0.0f, 0.4930f, 0.363f);
			vector_t to = vector_of(0.0f, 0.4830f, 0.393f);
			vector_t at = vector_of(0.0f, p.y, p.z);
			vector_t along = vector_subtract(to, from);
			float t = number_clamp(vector_dot(vector_subtract(at, from), along) / vector_dot(along, along), 0.0f, 1.0f);

			tear = vector_size(vector_subtract(at, vector_add(from, vector_scale(along, t))));
		}
		toward(&color, 74.0f, 42.0f, 28.0f, 0.75f * above(0.0042f - tear + 0.003f * ragged, 0.0f, 0.004f) * above(side, 0.004f, 0.003f));
		// The mouth's line
		if (p.z > 0.352f)
		{
			float mouth = fabsf(p.y - (0.4660f - 0.055f * (p.z - 0.352f)));

			toward(&color, 34.0f, 24.0f, 22.0f, 0.9f * above(0.0012f - mouth, 0.0f, 0.0010f) * above(side, 0.002f, 0.002f));
		}
		// Black lids, a pale brow
		for (int k = 0; k < 2; k++)
		{
			eye = fminf(eye, vector_size(vector_subtract(p, animal->eyes[k])));
		}
		toward(&color, 206.0f, 150.0f, 104.0f, 0.35f * above(0.0190f - eye, 0.0f, 0.007f) * above(n.y, 0.3f, 0.4f));
		toward(&color, 24.0f, 18.0f, 17.0f, 0.35f * above(0.0108f - eye, 0.0f, 0.0016f));
		// Its nose
		toward(&color, 40.0f, 33.0f, 33.0f, above(p.z, 0.4155f, 0.0016f) * above(p.y, 0.4620f, 0.003f));
		{
			// (its nostrils, and the line between them)
			float hole = vector_size(vector_of((side - 0.0040f) * 1.0f, (p.y - 0.4775f) * 1.4f, 0.0f));

			toward(&color, 6.0f, 5.0f, 5.0f, above(p.z, 0.4190f, 0.002f) * fmaxf(above(0.0022f - hole, 0.0f, 0.0010f),
				0.7f * above(0.0004f - side, 0.0f, 0.0006f) * above(0.4775f - p.y, 0.0f, 0.001f)));
		}
	}
	return color;
}

static int dominant_bone(const actor_file_vertex_t *vertex)
{
	int most = 0;

	for (int k = 1; k < ACTOR_FILE_INFLUENCES; k++)
	{
		most = vertex->weights[k] > vertex->weights[most] ? k : most;
	}
	return vertex->bones[most];
}

// The parts laid out apart: the trunk, the head, each ear, the tail, each leg
static int part_of(int bone)
{
	if (bone >= BONE_LEGS)
	{
		return 5 + (bone - BONE_LEGS) / LEG_BONES;
	}
	return bone >= BONE_TAIL_1 ? 4 : (bone == BONE_EAR_LEFT ? 2 : (bone == BONE_EAR_RIGHT ? 3 : (bone == BONE_HEAD || bone == BONE_JAW ? 1 : 0)));
}

static vector_t place_of(const actor_file_vertex_t *vertex)
{
	return vector_of(vertex->position[0], vertex->position[1], vertex->position[2]);
}

static void flat_of(int axis, vector_t p, float out[2])
{
	out[0] = axis < 2 ? p.z : p.x;
	out[1] = axis < 2 || axis > 3 ? -p.y : p.z;
}

static int compare_edges(const void *left, const void *right)
{
	const edge_t *a = left;
	const edge_t *b = right;

	return a->low != b->low ? (a->low < b->low ? -1 : 1) : (a->high != b->high ? (a->high < b->high ? -1 : 1) : 0);
}

static uint32_t root_of(uint32_t *roots, uint32_t at)
{
	while (roots[at] != at)
	{
		roots[at] = roots[roots[at]];
		at = roots[at];
	}
	return at;
}

static const piece_t *sorted_pieces;

static int compare_pieces(const void *left, const void *right)
{
	return sorted_pieces[*(const uint32_t *)right].height - sorted_pieces[*(const uint32_t *)left].height;
}

// On shelves under the strips, at so many texels a meter; false: no room
static bool lay_out(piece_t *pieces, uint32_t count, uint32_t *order, float texels_a_meter, bool for_mouth)
{
	int x = EYE_SIDE + GAP;
	int kept = STRIP_HEIGHT + EYE_SIDE + (for_mouth ? MOUTH_SIDE : 0);
	int y = STRIP_HEIGHT;
	int shelf = 0;

	for (uint32_t k = 0; k < count; k++)
	{
		order[k] = k;
		pieces[k].width = (int)ceilf((pieces[k].high[0] - pieces[k].low[0]) * texels_a_meter * pieces[k].finer) + 2 * GAP;
		pieces[k].height = (int)ceilf((pieces[k].high[1] - pieces[k].low[1]) * texels_a_meter * pieces[k].finer) + 2 * GAP;
	}
	sorted_pieces = pieces;
	qsort(order, count, sizeof(uint32_t), compare_pieces);
	for (uint32_t k = 0; k < count; k++)
	{
		piece_t *piece = &pieces[order[k]];

		if (piece->width > PICTURE_SIDE)
		{
			return false;
		}
		if (x + piece->width > PICTURE_SIDE)
		{
			y += shelf;
			x = y < kept ? EYE_SIDE + GAP : 0;
			shelf = 0;
		}
		if (y + piece->height > PICTURE_SIDE)
		{
			return false;
		}
		piece->x = x;
		piece->y = y;
		x += piece->width;
		shelf = piece->height > shelf ? piece->height : shelf;
	}
	return true;
}

// The skin cut into pieces that each face one way, each vertex on a cut
// there once for each side of it
static bool cut_skin(animal_t *animal, float *texels_out)
{
	uint32_t triangle_count = animal->skin_index_count / 3;
	uint8_t *axes = malloc(triangle_count);
	uint8_t *parts = malloc(triangle_count);
	uint32_t *neighbors = malloc((size_t)triangle_count * 3 * sizeof(uint32_t));
	uint32_t *roots = malloc(triangle_count * sizeof(uint32_t));
	uint32_t *numbers = malloc(triangle_count * sizeof(uint32_t));
	edge_t *edges = malloc((size_t)triangle_count * 3 * sizeof(edge_t));
	piece_t *pieces = calloc(triangle_count, sizeof(piece_t));
	uint32_t *order = malloc(triangle_count * sizeof(uint32_t));
	uint32_t *copies = malloc((size_t)triangle_count * 3 * sizeof(uint32_t));
	actor_file_vertex_t *vertices = malloc((size_t)triangle_count * 3 * sizeof(actor_file_vertex_t));
	float (*fur)[4] = malloc((size_t)triangle_count * 3 * sizeof(*fur));
	uint32_t piece_count = 0;
	uint32_t vertex_count = 0;
	float texels = 2600.0f;
	bool ok = axes != NULL && parts != NULL && neighbors != NULL && roots != NULL && numbers != NULL && edges != NULL && pieces != NULL && order != NULL && copies != NULL
		&& vertices != NULL && fur != NULL;

	for (uint32_t t = 0; ok && t < triangle_count; t++)
	{
		const uint32_t *corner = &animal->indices[t * 3];
		vector_t normal = { 0.0f, 0.0f, 0.0f };
		float across[3];
		int axis;

		for (int k = 0; k < 3; k++)
		{
			const actor_file_vertex_t *vertex = &animal->vertices[corner[k]];
			uint32_t next = corner[(k + 1) % 3];

			normal = vector_add(normal, vector_of(vertex->normal[0], vertex->normal[1], vertex->normal[2]));
			edges[t * 3 + (uint32_t)k].low = corner[k] < next ? corner[k] : next;
			edges[t * 3 + (uint32_t)k].high = corner[k] < next ? next : corner[k];
			edges[t * 3 + (uint32_t)k].triangle = t * 3 + (uint32_t)k;
			neighbors[t * 3 + (uint32_t)k] = UINT32_MAX;
		}
		across[0] = fabsf(normal.x) * 1.15f;
		across[1] = fabsf(normal.y);
		across[2] = fabsf(normal.z) * 0.95f;
		axis = across[0] >= across[1] && across[0] >= across[2] ? (normal.x > 0.0f ? 0 : 1) : (across[1] >= across[2] ? (normal.y > 0.0f ? 2 : 3)
			: (normal.z > 0.0f ? 4 : 5));
		axes[t] = (uint8_t)axis;
		parts[t] = (uint8_t)part_of(dominant_bone(&animal->vertices[corner[0]]));
		if (animal->kind->finer != NULL && animal->kind->finer(animal, place_of(&animal->vertices[corner[0]])))
		{
			parts[t] = PART_FINER;
		}
		roots[t] = t;
		numbers[t] = UINT32_MAX;
	}
	if (ok)
	{
		qsort(edges, (size_t)triangle_count * 3, sizeof(edge_t), compare_edges);
		for (uint32_t e = 0; e + 1 < triangle_count * 3; e++)
		{
			if (edges[e].low == edges[e + 1].low && edges[e].high == edges[e + 1].high)
			{
				neighbors[edges[e].triangle] = edges[e + 1].triangle / 3;
				neighbors[edges[e + 1].triangle] = edges[e].triangle / 3;
			}
		}
		// Lone triangles go with those round them, a few times over
		for (int pass = 0; pass < SMOOTHINGS * 2; pass++)
		{
			for (uint32_t t = 0; t < triangle_count; t++)
			{
				const uint32_t *round = &neighbors[t * 3];
				uint8_t *of = pass % 2 == 0 ? axes : parts;

				for (int k = 0; k < 3; k++)
				{
					uint32_t a = round[k];
					uint32_t b = round[(k + 1) % 3];

					if (a != UINT32_MAX && b != UINT32_MAX && of[a] == of[b])
					{
						of[t] = of[a];
					}
				}
			}
		}
		for (uint32_t t = 0; t < triangle_count; t++)
		{
			for (int k = 0; k < 3; k++)
			{
				uint32_t other = neighbors[t * 3 + (uint32_t)k];

				if (other != UINT32_MAX && axes[other] == axes[t] && parts[other] == parts[t])
				{
					roots[root_of(roots, other)] = root_of(roots, t);
				}
			}
		}
		for (uint32_t t = 0; t < triangle_count; t++)
		{
			uint32_t root = root_of(roots, t);
			piece_t *piece;

			if (numbers[root] == UINT32_MAX)
			{
				numbers[root] = piece_count;
				pieces[piece_count].axis = axes[t];
				pieces[piece_count].finer = parts[t] == PART_FINER ? animal->kind->finer_times : 1.0f;
				pieces[piece_count].low[0] = pieces[piece_count].low[1] = 1e9f;
				pieces[piece_count].high[0] = pieces[piece_count].high[1] = -1e9f;
				piece_count++;
			}
			piece = &pieces[numbers[root]];
			for (int k = 0; k < 3; k++)
			{
				float flat[2];

				flat_of(piece->axis, place_of(&animal->vertices[animal->indices[t * 3 + (uint32_t)k]]), flat);
				for (int c = 0; c < 2; c++)
				{
					piece->low[c] = fminf(piece->low[c], flat[c]);
					piece->high[c] = fmaxf(piece->high[c], flat[c]);
				}
			}
		}
		while (texels > 200.0f && !lay_out(pieces, piece_count, order, texels, animal->kind->mouth_z > 0.0f))
		{
			texels *= 0.98f;
		}
		ok = texels > 200.0f;
	}
	if (ok)
	{
		// (a corner's copy for its piece: found again by a table of both)
		uint32_t slots = 1;
		uint32_t *table;

		while (slots < triangle_count * 4)
		{
			slots *= 2;
		}
		table = malloc((size_t)slots * 3 * sizeof(uint32_t));
		ok = table != NULL;
		if (ok)
		{
			memset(table, 0xff, (size_t)slots * 3 * sizeof(uint32_t));
		}
		for (uint32_t t = 0; ok && t < triangle_count; t++)
		{
			uint32_t number = numbers[root_of(roots, t)];
			const piece_t *piece = &pieces[number];

			for (int k = 0; k < 3; k++)
			{
				uint32_t old = animal->indices[t * 3 + (uint32_t)k];
				uint32_t slot = (old * 2654435761u ^ number * 40503u) & (slots - 1);

				while (table[slot * 3] != UINT32_MAX && (table[slot * 3] != old || table[slot * 3 + 1] != number))
				{
					slot = (slot + 1) & (slots - 1);
				}
				if (table[slot * 3] == UINT32_MAX)
				{
					float flat[2];

					table[slot * 3] = old;
					table[slot * 3 + 1] = number;
					table[slot * 3 + 2] = vertex_count;
					vertices[vertex_count] = animal->vertices[old];
					memcpy(fur[vertex_count], animal->fur[old], sizeof(fur[0]));
					flat_of(piece->axis, place_of(&animal->vertices[old]), flat);
					for (int c = 0; c < 2; c++)
					{
						vertices[vertex_count].uv[c] = ((float)(c == 0 ? piece->x : piece->y) + (float)GAP + (flat[c] - piece->low[c]) * texels * piece->finer) / (float)PICTURE_SIDE;
					}
					vertex_count++;
				}
				copies[t * 3 + (uint32_t)k] = table[slot * 3 + 2];
			}
		}
		free(table);
	}
	if (ok)
	{
		free(animal->vertices);
		free(animal->fur);
		free(animal->indices);
		animal->vertices = vertices;
		animal->fur = fur;
		animal->indices = copies;
		animal->vertex_count = vertex_count;
		*texels_out = texels;
	}
	else
	{
		free(vertices);
		free(fur);
		free(copies);
	}
	free(axes);
	free(parts);
	free(neighbors);
	free(roots);
	free(numbers);
	free(edges);
	free(pieces);
	free(order);
	return ok;
}

static void texel_set(animal_t *animal, int x, int y, vector_t color, uint8_t alpha)
{
	uint8_t *out = &animal->picture[((size_t)y * PICTURE_SIDE + (size_t)x) * 4];

	out[0] = (uint8_t)number_clamp(color.x, 0.0f, 255.0f);
	out[1] = (uint8_t)number_clamp(color.y, 0.0f, 255.0f);
	out[2] = (uint8_t)number_clamp(color.z, 0.0f, 255.0f);
	out[3] = alpha;
}

static void paint_skin(animal_t *animal)
{
	#pragma omp parallel for schedule(dynamic, 256)
	for (uint32_t t = 0; t < animal->skin_index_count / 3; t++)
	{
		const actor_file_vertex_t *v[3];
		float p[3][2];
		float area;

		for (int k = 0; k < 3; k++)
		{
			v[k] = &animal->vertices[animal->indices[t * 3 + (uint32_t)k]];
			p[k][0] = v[k]->uv[0] * (float)PICTURE_SIDE;
			p[k][1] = v[k]->uv[1] * (float)PICTURE_SIDE;
		}
		area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
		if (fabsf(area) < 1e-6f)
		{
			continue;
		}
		for (int y = (int)floorf(fminf(fminf(p[0][1], p[1][1]), p[2][1]) - 1.0f); y <= (int)ceilf(fmaxf(fmaxf(p[0][1], p[1][1]), p[2][1]) + 1.0f); y++)
		{
			for (int x = (int)floorf(fminf(fminf(p[0][0], p[1][0]), p[2][0]) - 1.0f); x <= (int)ceilf(fmaxf(fmaxf(p[0][0], p[1][0]), p[2][0]) + 1.0f); x++)
			{
				float at[2] = { (float)x + 0.5f, (float)y + 0.5f };
				float w[3];
				vector_t place = { 0.0f, 0.0f, 0.0f };
				vector_t normal = { 0.0f, 0.0f, 0.0f };
				int nearest = 0;

				if (x < 0 || y < 0 || x >= PICTURE_SIDE || y >= PICTURE_SIDE)
				{
					continue;
				}
				w[0] = ((p[2][0] - p[1][0]) * (at[1] - p[1][1]) - (at[0] - p[1][0]) * (p[2][1] - p[1][1])) / area;
				w[1] = ((p[0][0] - p[2][0]) * (at[1] - p[2][1]) - (at[0] - p[2][0]) * (p[0][1] - p[2][1])) / area;
				w[2] = 1.0f - w[0] - w[1];
				// (a little past its edges: the rest is spread after)
				if (w[0] < -0.02f || w[1] < -0.02f || w[2] < -0.02f)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					place = vector_add(place, vector_scale(place_of(v[k]), w[k]));
					normal = vector_add(normal, vector_scale(vector_of(v[k]->normal[0], v[k]->normal[1], v[k]->normal[2]), w[k]));
					nearest = w[k] > w[nearest] ? k : nearest;
				}
				texel_set(animal, x, y, animal->kind->color(animal, place, vector_unit(normal), dominant_bone(v[nearest])), 255);
			}
		}
	}
}

// The pieces' edges spread out over the gaps between them
static void spread_edges(animal_t *animal)
{
	size_t size = (size_t)PICTURE_SIDE * PICTURE_SIDE;
	uint8_t *painted = malloc(size);
	uint8_t *next = malloc(size);

	for (size_t i = 0; painted != NULL && next != NULL && i < size; i++)
	{
		painted[i] = animal->picture[i * 4 + 3] > 0 ? 1 : 0;
	}
	for (int pass = 0; painted != NULL && next != NULL && pass < 24; pass++)
	{
		uint8_t *was = painted;

		memcpy(next, painted, size);
		for (int y = STRIP_HEIGHT; y < PICTURE_SIDE; y++)
		{
			for (int x = 0; x < PICTURE_SIDE; x++)
			{
				size_t at = (size_t)y * PICTURE_SIDE + (size_t)x;
				int sum[3] = { 0, 0, 0 };
				int count = 0;

				if (painted[at])
				{
					continue;
				}
				for (int k = 0; k < 4; k++)
				{
					int i = x + (k == 0 ? 1 : (k == 1 ? -1 : 0));
					int j = y + (k == 2 ? 1 : (k == 3 ? -1 : 0));
					size_t from = (size_t)j * PICTURE_SIDE + (size_t)i;

					if (i >= 0 && j >= STRIP_HEIGHT && i < PICTURE_SIDE && j < PICTURE_SIDE && painted[from])
					{
						for (int c = 0; c < 3; c++)
						{
							sum[c] += animal->picture[from * 4 + (size_t)c];
						}
						count++;
					}
				}
				if (count > 0)
				{
					for (int c = 0; c < 3; c++)
					{
						animal->picture[at * 4 + (size_t)c] = (uint8_t)(sum[c] / count);
					}
					animal->picture[at * 4 + 3] = 255;
					next[at] = 1;
				}
			}
		}
		painted = next;
		next = was;
	}
	free(painted);
	free(next);
	// (nothing cut out of the skin, wherever its small levels reach)
	for (size_t i = (size_t)STRIP_HEIGHT * PICTURE_SIDE; i < size; i++)
	{
		if (animal->picture[i * 4 + 3] == 0)
		{
			texel_set(animal, (int)(i % PICTURE_SIDE), (int)(i / PICTURE_SIDE), vector_of(140.0f, 78.0f, 40.0f), 255);
		}
	}
}

// A tuft's picture: hairs from its foot (the strip's low side) up, spread a
// little, thinner to their tips
static void paint_strips(animal_t *animal)
{
	const float (*colors)[2][3] = animal->kind->strips;
	uint32_t state = 0x2F6E1Bu;

	for (int strip = 0; strip < STRIP_COLUMNS; strip++)
	{
		int hairs = strip == STRIP_WHISKERS ? 5 : 120;

		for (int y = 0; y < STRIP_HEIGHT; y++)
		{
			for (int x = 0; x < STRIP_WIDTH; x++)
			{
				texel_set(animal, strip * STRIP_WIDTH + x, y, vector_of(0.5f * (colors[strip][0][0] + colors[strip][1][0]),
					0.5f * (colors[strip][0][1] + colors[strip][1][1]), 0.5f * (colors[strip][0][2] + colors[strip][1][2])), 0);
			}
		}
		for (int h = 0; h < hairs; h++)
		{
			float foot = strip == STRIP_WHISKERS ? 0.3f + 0.4f * ((float)h + 0.5f) / (float)hairs : 0.16f + 0.68f * random_share(&state);
			float tip = 0.5f + (foot - 0.5f) * (strip == STRIP_WHISKERS ? 2.0f : 1.35f) + 0.10f * (random_share(&state) - 0.5f);
			float high = (0.55f + 0.42f * random_share(&state)) * (1.0f - 0.9f * (foot - 0.5f) * (foot - 0.5f) * 4.0f * 0.45f);
			float bow = 0.09f * (random_share(&state) - 0.5f);
			float wide = strip == STRIP_WHISKERS ? 1.4f : 3.0f + 2.2f * random_share(&state);
			float shade = random_share(&state);
			vector_t color = vector_mix(vector_of(colors[strip][0][0], colors[strip][0][1], colors[strip][0][2]),
				vector_of(colors[strip][1][0], colors[strip][1][1], colors[strip][1][2]), shade);

			high = strip == STRIP_WHISKERS ? 0.96f : high;
			for (int y = 0; y < (int)(high * (float)STRIP_HEIGHT); y++)
			{
				float t = (float)y / (high * (float)STRIP_HEIGHT);
				float middle = (foot + (tip - foot) * t + bow * sinf(ANIMAL_PI * t)) * (float)STRIP_WIDTH;
				float half = wide * powf(1.0f - t, 0.55f) + 0.35f;

				for (int x = (int)floorf(middle - half); x <= (int)ceilf(middle + half); x++)
				{
					float inside = half + 0.5f - fabsf((float)x + 0.5f - middle);

					if (x > 1 && x < STRIP_WIDTH - 2 && inside > 0.0f)
					{
						int column = strip * STRIP_WIDTH + x;
						int row = STRIP_HEIGHT - 1 - y;
						uint8_t was = animal->picture[((size_t)row * PICTURE_SIDE + (size_t)column) * 4 + 3];
						uint8_t alpha = (uint8_t)(fminf(inside, 1.0f) * 255.0f);

						if (alpha >= was || inside > 0.8f)
						{
							// (darker at its foot, in the fur)
							texel_set(animal, column, row, vector_scale(color, 0.62f + 0.42f * number_ease(t * 1.6f)), alpha > was ? alpha : was);
						}
					}
				}
			}
		}
	}
}

// An eye: amber, its pupil a slit, dark at its rim
static void paint_eye(animal_t *animal)
{
	const animal_kind_t *kind = animal->kind;

	for (int y = 0; y < EYE_SIDE; y++)
	{
		for (int x = 0; x < EYE_SIDE; x++)
		{
			float u = ((float)x + 0.5f) / (float)EYE_SIDE * 2.0f - 1.0f;
			float v = ((float)y + 0.5f) / (float)EYE_SIDE * 2.0f - 1.0f;
			float out = sqrtf(u * u + v * v);
			float round = atan2f(v, u);
			float rays = 0.5f + 0.5f * sinf(round * 31.0f + 3.0f * sinf(round * 7.0f));
			vector_t color = vector_mix(vector_of(kind->iris[0][0], kind->iris[0][1], kind->iris[0][2]),
				vector_of(kind->iris[1][0], kind->iris[1][1], kind->iris[1][2]), 0.55f * rays + 0.45f * number_ease(out / 0.45f));

			toward(&color, 0.47f * kind->iris[0][0], 0.43f * kind->iris[0][1], 0.70f * kind->iris[0][2], 0.8f * above(out, 0.50f, 0.12f));
			toward(&color, 8.0f, 6.0f, 6.0f, above(1.0f - (u * u) / (kind->pupil[0] * kind->pupil[0]) - (v * v) / (kind->pupil[1] * kind->pupil[1]), 0.0f, 0.5f));
			// The lids over it: an almond, the upper one lower
			{
				float along = u / 0.66f;
				float open = (v < 0.0f ? 0.38f : 0.46f) * (kind->eye_open > 0.0f ? kind->eye_open : 1.0f);

				toward(&color, 34.0f, 23.0f, 19.0f, above(fabsf(v) / open + along * along, 1.0f, 0.16f));
				toward(&color, kind->lids[0], kind->lids[1], kind->lids[2], above(fabsf(v) / open + along * along, 1.75f, 0.45f));
				// (the upper one's shade)
				color = vector_scale(color, 1.0f - 0.45f * above(-v, 0.14f, 0.28f));
				// (its rim and its back: what shows of it closed)
				toward(&color, 1.2f * kind->lids[0], 1.2f * kind->lids[1], 1.2f * kind->lids[2], animal->kind->mouth_z > 0.0f ? above(out, 0.88f, 0.07f) * above(-v, -0.30f, 0.20f) : 0.0f);
			}
			texel_set(animal, x, STRIP_HEIGHT + y, color, 255);
		}
	}
}

// Room for so many more vertices and indices
static bool grow(animal_t *animal, uint32_t vertices, uint32_t indices)
{
	actor_file_vertex_t *more_vertices = realloc(animal->vertices, (size_t)(animal->vertex_count + vertices) * sizeof(actor_file_vertex_t));
	float (*more_fur)[4];
	uint32_t *more_indices;

	if (more_vertices == NULL)
	{
		return false;
	}
	animal->vertices = more_vertices;
	more_fur = realloc(animal->fur, (size_t)(animal->vertex_count + vertices) * sizeof(*more_fur));
	if (more_fur == NULL)
	{
		return false;
	}
	animal->fur = more_fur;
	more_indices = realloc(animal->indices, (size_t)(animal->index_count + indices) * sizeof(uint32_t));
	if (more_indices == NULL)
	{
		return false;
	}
	animal->indices = more_indices;
	return true;
}

static uint32_t add_vertex(animal_t *animal, vector_t place, vector_t normal, float u, float v, const actor_file_vertex_t *with, float gloss)
{
	uint32_t at = animal->vertex_count++;
	actor_file_vertex_t *vertex = &animal->vertices[at];

	memset(vertex, 0, sizeof(*vertex));
	if (with != NULL)
	{
		memcpy(vertex->bones, with->bones, sizeof(vertex->bones));
		memcpy(vertex->weights, with->weights, sizeof(vertex->weights));
	}
	else
	{
		vertex->bones[0] = BONE_HEAD;
		vertex->weights[0] = 255;
	}
	vertex->position[0] = place.x;
	vertex->position[1] = place.y;
	vertex->position[2] = place.z;
	vertex->normal[0] = normal.x;
	vertex->normal[1] = normal.y;
	vertex->normal[2] = normal.z;
	vertex->uv[0] = u;
	vertex->uv[1] = v;
	memset(animal->fur[at], 0, sizeof(animal->fur[at]));
	animal->fur[at][3] = -gloss;
	return at;
}

static void add_triangle(animal_t *animal, uint32_t a, uint32_t b, uint32_t c)
{
	animal->indices[animal->index_count++] = a;
	animal->indices[animal->index_count++] = b;
	animal->indices[animal->index_count++] = c;
}

// Its eyeballs: part of the skin, bare and shiny
static bool add_eyes(animal_t *animal)
{
	if (!grow(animal, 2 * (EYE_RINGS + 1) * EYE_ROUND, 2 * EYE_RINGS * EYE_ROUND * 6))
	{
		return false;
	}
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		vector_t out = animal->eyes_out[side];
		vector_t right = vector_unit(vector_cross(vector_of(0.0f, 1.0f, 0.0f), out));
		vector_t up = vector_cross(out, right);
		// (its inner corner low, by the nose)
		float tilt = x * animal->kind->eye_tilt;
		vector_t level = right;
		uint32_t first = animal->vertex_count;

		right = vector_add(vector_scale(level, cosf(tilt)), vector_scale(up, sinf(tilt)));
		up = vector_cross(out, right);
		for (int ring = 0; ring <= EYE_RINGS; ring++)
		{
			float away = 0.78f * ANIMAL_PI * (float)ring / (float)EYE_RINGS;

			for (int k = 0; k < EYE_ROUND; k++)
			{
				float round = 2.0f * ANIMAL_PI * (float)k / (float)EYE_ROUND;
				vector_t n = vector_add(vector_scale(out, cosf(away)), vector_scale(vector_add(vector_scale(right, cosf(round)), vector_scale(up, sinf(round))), sinf(away)));
				float spread = fminf(sinf(fminf(away, 0.5f * ANIMAL_PI)), 0.97f);

				add_vertex(animal, vector_add(animal->eyes[side], vector_scale(n, animal->kind->eye_meters)), n,
					(0.5f + 0.5f * spread * cosf(round)) * (float)EYE_SIDE / (float)PICTURE_SIDE,
					((float)STRIP_HEIGHT + (0.5f - 0.5f * spread * sinf(round)) * (float)EYE_SIDE) / (float)PICTURE_SIDE, NULL,
					ring <= (animal->kind->eye_open > 0.0f && animal->kind->eye_open < 0.9f ? 2 : 4) ? (animal->kind->eye_open < 0.9f && animal->kind->eye_open > 0.0f ? 0.55f : 1.0f) : 0.12f);
				animal->vertices[animal->vertex_count - 1].bones[0] = (uint8_t)(BONE_EYE_LEFT + side);
			}
		}
		for (int ring = 0; ring < EYE_RINGS; ring++)
		{
			for (int k = 0; k < EYE_ROUND; k++)
			{
				uint32_t a = first + (uint32_t)(ring * EYE_ROUND + k);
				uint32_t b = first + (uint32_t)(ring * EYE_ROUND + (k + 1) % EYE_ROUND);

				add_triangle(animal, a, a + EYE_ROUND, b);
				add_triangle(animal, b, a + EYE_ROUND, b + EYE_ROUND);
			}
		}
	}
	animal->skin_index_count = animal->index_count;
	return true;
}

// Its mouth's inside: the palate and the gums, dark at the back; the
// tongue; the teeth, brown at their roots
enum
{
	INSIDE_PALATE,
	INSIDE_TONGUE,
	INSIDE_TEETH,
	INSIDE_COUNT
};

static void paint_mouth(animal_t *animal)
{
	for (int y = 0; y < MOUTH_SIDE; y++)
	{
		for (int x = 0; x < MOUTH_SIDE; x++)
		{
			int part = x * INSIDE_COUNT / MOUTH_SIDE;
			float back = 1.0f - ((float)y + 0.5f) / (float)MOUTH_SIDE;
			float grain = noise_at(vector_of((float)x, (float)y, 0.0f), 0.35f) - 0.5f;
			vector_t color = vector_of(150.0f, 84.0f, 78.0f);

			if (part == INSIDE_PALATE)
			{
				color = vector_scale(color, 0.92f + 0.10f * sinf((float)y * 0.8f) + 0.2f * grain);
				toward(&color, 18.0f, 7.0f, 7.0f, number_ease(back * 1.5f));
			}
			else if (part == INSIDE_TONGUE)
			{
				color = vector_scale(vector_of(186.0f, 104.0f, 102.0f), 1.0f + 0.25f * grain);
				toward(&color, 40.0f, 14.0f, 14.0f, number_ease(back * 1.2f));
			}
			else
			{
				color = vector_scale(vector_of(226.0f, 212.0f, 178.0f), 1.0f + 0.10f * grain);
				toward(&color, 150.0f, 112.0f, 72.0f, 0.8f * number_ease(back * 1.3f - 0.3f));
			}
			texel_set(animal, x, STRIP_HEIGHT + EYE_SIDE + y, color, 255);
		}
	}
}

// (across: 0 to 1 over the part's own column; ahead: 0 at the back or the
// root, 1 at the front or the tip)
static uint32_t inside_vertex(animal_t *animal, vector_t place, vector_t normal, int part, float across, float ahead, float jaw)
{
	float column = (float)MOUTH_SIDE / (float)INSIDE_COUNT;
	uint32_t at = add_vertex(animal, place, normal, ((float)part * column + 3.0f + across * (column - 6.0f)) / (float)PICTURE_SIDE,
		((float)(STRIP_HEIGHT + EYE_SIDE) + 3.0f + ahead * (float)(MOUTH_SIDE - 6)) / (float)PICTURE_SIDE, NULL, part == INSIDE_TEETH ? 0.45f : 0.10f);
	actor_file_vertex_t *vertex = &animal->vertices[at];

	vertex->bones[1] = BONE_JAW;
	vertex->weights[1] = (uint8_t)(number_clamp(jaw, 0.0f, 1.0f) * 255.0f + 0.5f);
	vertex->weights[0] = (uint8_t)(255 - vertex->weights[1]);
	return at;
}

#define MOUTH_ACROSS 8
#define TOOTH_ROUND 6
#define TEETH_MOST 48

// A tooth from its root to its point
static void add_tooth(animal_t *animal, vector_t root, vector_t point, float radius, float jaw)
{
	uint32_t first = animal->vertex_count;
	vector_t along = vector_unit(vector_subtract(point, root));
	vector_t across = vector_unit(vector_cross(along, vector_of(0.0f, 0.0f, 1.0f)));
	vector_t ahead = vector_cross(along, across);

	for (int ring = 0; ring < 3; ring++)
	{
		float up = 0.5f * (float)ring;

		for (int k = 0; k < TOOTH_ROUND; k++)
		{
			float round = 2.0f * ANIMAL_PI * (float)k / (float)TOOTH_ROUND;
			vector_t n = vector_add(vector_scale(across, cosf(round)), vector_scale(ahead, sinf(round)));

			inside_vertex(animal, vector_add(vector_mix(root, point, up), vector_scale(n, radius * (ring == 0 ? 1.0f : (ring == 1 ? 0.72f : 0.10f)))), n, INSIDE_TEETH,
				(float)k / (float)TOOTH_ROUND, up, jaw);
		}
	}
	for (uint32_t ring = 0; ring < 2; ring++)
	{
		for (uint32_t k = 0; k < TOOTH_ROUND; k++)
		{
			uint32_t a = first + ring * TOOTH_ROUND + k;
			uint32_t b = first + ring * TOOTH_ROUND + (k + 1) % TOOTH_ROUND;

			add_triangle(animal, a, b, a + TOOTH_ROUND);
			add_triangle(animal, b, b + TOOTH_ROUND, a + TOOTH_ROUND);
		}
	}
}

// How far the lining lies from the cut: up (the palate), down (the floor)
static float lining_depth(const animal_t *animal, int part, float row, float across)
{
	float size = animal->kind->teeth_meters;
	float along = row / (float)(MOUTH_ROWS - 1);
	float deep = number_ease(along * 4.0f) * powf(fmaxf(1.0f - across * across, 0.0f), 0.6f);

	return part == 0 ? 0.80f * size * deep : -0.62f * size * deep;
}

// What shows when it opens: the lining from lip to lip, the tongue, teeth
static bool add_mouth(animal_t *animal)
{
	const float size = animal->kind->teeth_meters;
	const uint32_t sheet = MOUTH_ROWS * (MOUTH_ACROSS + 1);

	if (animal->kind->mouth_z <= 0.0f)
	{
		return true;
	}
	if (!grow(animal, 3 * sheet + TEETH_MOST * 3 * TOOTH_ROUND, 3 * sheet * 6 + TEETH_MOST * 12 * TOOTH_ROUND))
	{
		return false;
	}
	paint_mouth(animal);
	for (int part = 0; part < 3; part++)
	{
		uint32_t first = animal->vertex_count;

		for (int row = 0; row < MOUTH_ROWS; row++)
		{
			float along = (float)row / (float)(MOUTH_ROWS - 1);

			for (int k = 0; k <= MOUTH_ACROSS; k++)
			{
				float across = 2.0f * (float)k / (float)MOUTH_ACROSS - 1.0f;
				vector_t place = animal->mouth[row];
				vector_t normal = vector_unit(vector_of(-0.5f * across, 1.0f, 0.0f));

				if (part == 2)
				{
					// (the tongue: down the middle, rounded off before the teeth)
					float wide = 0.60f * sqrtf(fmaxf(1.0f - powf(along / 0.80f, 6.0f), 0.0f));

					place = animal->mouth[(int)fminf((float)row, 0.80f * (float)(MOUTH_ROWS - 1))];
					place.x += across * wide * animal->mouth_half[row];
					place.y += size * (-0.75f + 0.62f * number_ease(along * 3.0f) * (1.0f - across * across)) * number_ease(along * 4.0f);
					normal = vector_unit(vector_of(0.8f * across, 1.0f, 0.0f));
				}
				else
				{
					place.x += across * animal->mouth_half[row];
					place.y += lining_depth(animal, part, (float)row, across);
					normal = part == 0 ? vector_scale(normal, -1.0f) : normal;
				}
				inside_vertex(animal, place, normal, part == 2 ? INSIDE_TONGUE : INSIDE_PALATE, (float)k / (float)MOUTH_ACROSS, along, animal->mouth_jaw[row][part == 0 ? 0 : 1]);
			}
		}
		for (uint32_t row = 0; row + 1 < MOUTH_ROWS; row++)
		{
			for (uint32_t k = 0; k < MOUTH_ACROSS; k++)
			{
				uint32_t a = first + row * (MOUTH_ACROSS + 1) + k;
				uint32_t c = a + MOUTH_ACROSS + 1;

				if (part == 0)
				{
					add_triangle(animal, a, a + 1, c);
					add_triangle(animal, a + 1, c + 1, c);
				}
				else
				{
					add_triangle(animal, a, c, a + 1);
					add_triangle(animal, a + 1, c, c + 1);
				}
			}
		}
	}
	// Each side, above and below: the long tooth, those before it, those behind
	for (int part = 0; part < 2; part++)
	{
		for (int side = 0; side < 2; side++)
		{
			for (int k = 0; k < 8; k++)
			{
				float x = side == 0 ? 1.0f : -1.0f;
				bool is_long = k == 0;
				bool is_before = k > 0 && k < 4;
				// (the lower long ones close in front of the upper)
				float row = (float)(MOUTH_ROWS - 1) * (is_long ? (part == 0 ? 0.57f : 0.63f) : (is_before ? 0.72f - 0.030f * (float)(k - 1) : 0.46f - 0.070f * (float)(k - 4)));
				float across = is_long ? 0.70f : (is_before ? 0.10f + 0.19f * (float)(k - 1) : 0.74f);
				int at = (int)row;
				float past = row - (float)at;
				vector_t root = vector_mix(animal->mouth[at], animal->mouth[at + 1], past);
				float half = animal->mouth_half[at] + (animal->mouth_half[at + 1] - animal->mouth_half[at]) * past;
				float down = part == 0 ? -1.0f : 1.0f;
				float length = size * (is_long ? 1.0f : (is_before ? 0.20f : 0.32f));
				vector_t point;

				root.x += x * across * half;
				root.y += lining_depth(animal, part, row, across) * 0.9f;
				point = moved(root, is_long ? x * 0.10f * size : 0.0f, down * (length + 0.35f * size), is_long ? (part == 0 ? 0.10f : 0.05f) * size : 0.0f);
				add_tooth(animal, root, point, size * (is_long ? 0.25f : (is_before ? 0.15f : 0.22f)), animal->mouth_jaw[at][part]);
			}
		}
	}
	animal->skin_index_count = animal->index_count;
	return true;
}

// What tufts grow on a fox
bool fox_tuft(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft)
{
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	float bright = 0.30f * color.x + 0.59f * color.y + 0.11f * color.z;

	// (the nearest of the pictures' colors, now one now the next where it is
	// between two: no patches with an edge)
	float red = color.x + 34.0f * (random_share(state) - 0.5f);

	tuft->strip = bright > 185.0f ? STRIP_WHITE : (bright < 55.0f ? STRIP_DARK : (red > 184.0f ? STRIP_ORANGE : (red < 142.0f ? STRIP_RUST : STRIP_RED)));
	tuft->rise = 0.42f;
	if (bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6)
	{
		bool tip = p.z < -0.495f;

		tuft->thick = bone == BONE_TAIL_1 ? 20000.0f : 36000.0f;
		tuft->size[0] = 0.010f;
		tuft->size[1] = fur_length * (tip ? 1.35f : 1.55f);
		tuft->rise = 0.38f;
		tuft->strip = tip ? STRIP_TIP : (random_share(state) < 0.06f ? STRIP_DARK : (random_share(state) < 0.6f ? STRIP_RUST : STRIP_RED));
		return true;
	}
	if (of_leg)
	{
		// The backs of the thighs, the elbows
		bool feathers = n.z < -0.25f && p.y > 0.19f;

		tuft->thick = feathers ? 20000.0f : 10000.0f;
		tuft->size[0] = 0.009f;
		tuft->size[1] = fur_length * 1.45f;
		return p.y > 0.20f;
	}
	if (bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT)
	{
		// The pale hairs in them, from their inner edge
		float out = bone == BONE_EAR_LEFT ? 1.0f : -1.0f;

		tuft->thick = 30000.0f;
		tuft->size[0] = 0.008f;
		tuft->size[1] = 0.019f;
		tuft->rise = 0.5f;
		tuft->strip = STRIP_CREAM;
		return vector_dot(n, vector_of(out * 0.50f, 0.0f, 0.87f)) > 0.45f && p.y < 0.560f && p.x * out < 0.032f;
	}
	if (bone == BONE_HEAD || bone == BONE_JAW)
	{
		// The cheeks' ruff
		tuft->thick = 42000.0f;
		tuft->size[0] = 0.013f;
		tuft->size[1] = 0.026f;
		tuft->rise = 0.45f;
		return p.z < 0.302f && p.y < 0.500f && fabsf(p.x) > 0.020f;
	}
	if (bone == BONE_NECK_1 || bone == BONE_NECK_2 || p.z > 0.12f)
	{
		tuft->thick = 26000.0f;
		tuft->size[0] = 0.010f;
		tuft->size[1] = fur_length * 1.45f;
		return true;
	}
	tuft->thick = n.y < -0.4f ? 20000.0f : 14000.0f;
	tuft->size[0] = 0.010f;
	tuft->size[1] = fur_length * 1.45f;
	return true;
}

static bool add_tufts(animal_t *animal)
{
	const uint32_t most = 14000;
	uint32_t skin_triangles = animal->skin_index_count / 3;
	uint32_t state = 0x77A31Du;
	uint32_t added = 0;

	if (!grow(animal, most * 6, most * 12))
	{
		return false;
	}
	for (uint32_t t = 0; t < skin_triangles && added < most; t++)
	{
		const actor_file_vertex_t *corner = &animal->vertices[animal->indices[t * 3]];
		vector_t a = place_of(corner);
		vector_t b = place_of(&animal->vertices[animal->indices[t * 3 + 1]]);
		vector_t c = place_of(&animal->vertices[animal->indices[t * 3 + 2]]);
		const float *fur = animal->fur[animal->indices[t * 3]];
		vector_t n = vector_of(corner->normal[0], corner->normal[1], corner->normal[2]);
		float area = 0.5f * vector_size(vector_cross(vector_subtract(b, a), vector_subtract(c, a)));
		int bone = dominant_bone(corner);
		tuft_t tuft = { 0 };
		vector_t color = animal->kind->color(animal, a, n, bone);

		if (fur[3] <= 0.002f || !animal->kind->tuft(a, n, bone, color, fur[3], &state, &tuft) || random_share(&state) >= area * tuft.thick)
		{
			continue;
		}
		{
			actor_file_vertex_t with = *corner;
			vector_t place = vector_add(a, vector_scale(vector_add(vector_subtract(b, a), vector_subtract(c, a)), 0.33f));
			vector_t along = vector_of(fur[0], fur[1], fur[2]);
			vector_t aside;
			vector_t rows[3];
			uint32_t first = animal->vertex_count;
			float turned = 0.7f * (random_share(&state) - 0.5f);
			float length = tuft.size[1] * (0.8f + 0.4f * random_share(&state));
			float half = 0.5f * tuft.size[0] * (0.8f + 0.4f * random_share(&state));

			along = vector_size(along) > 0.05f ? vector_unit(along) : vector_unit(vector_cross(n, vector_of(1.0f, 0.2f, 0.1f)));
			aside = vector_unit(vector_cross(n, along));
			along = vector_unit(vector_add(vector_scale(along, cosf(turned)), vector_scale(aside, sinf(turned))));
			aside = vector_unit(vector_cross(n, along));
			// (edge on to the skin a little, so that it shows from the side)
			aside = vector_unit(vector_add(aside, vector_scale(n, 0.8f * (random_share(&state) - 0.5f))));
			rows[0] = vector_add(place, vector_scale(n, -0.002f));
			rows[1] = vector_add(rows[0], vector_scale(vector_unit(vector_add(along, vector_scale(n, tuft.rise * 1.6f))), 0.5f * length));
			rows[2] = vector_add(rows[1], vector_scale(vector_unit(vector_add(along, vector_scale(n, tuft.rise * 0.55f))), 0.5f * length));
			for (int row = 0; row < 3; row++)
			{
				float up = 0.5f * (float)row;

				for (int side = 0; side < 2; side++)
				{
					float x = side == 0 ? -1.0f : 1.0f;

					add_vertex(animal, vector_add(rows[row], vector_scale(aside, x * half)), n,
						((float)(tuft.strip * STRIP_WIDTH) + (side == 0 ? 2.0f : (float)STRIP_WIDTH - 2.0f)) / (float)PICTURE_SIDE,
						((float)STRIP_HEIGHT - 1.5f - up * ((float)STRIP_HEIGHT - 3.0f)) / (float)PICTURE_SIDE, &with, 0.0f);
				}
			}
			for (uint32_t row = 0; row < 2; row++)
			{
				uint32_t at = first + row * 2;

				add_triangle(animal, at, at + 1, at + 2);
				add_triangle(animal, at + 1, at + 3, at + 2);
			}
			added++;
		}
	}
	// Its whiskers
	for (int side = 0; side < 2 && added + 3 < most; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;

		for (int k = 0; k < 3; k++)
		{
			vector_t foot = vector_of(x * animal->kind->whiskers.x, animal->kind->whiskers.y - 0.002f * (float)k, animal->kind->whiskers.z - 0.004f * (float)k);
			vector_t along = vector_unit(vector_of(x * 1.0f, 0.18f - 0.30f * (float)k, -0.35f - 0.10f * (float)k));
			vector_t aside = vector_unit(vector_cross(along, vector_of(0.0f, 0.3f, 1.0f)));
			vector_t n = vector_of(0.0f, 1.0f, 0.0f);
			uint32_t first = animal->vertex_count;

			for (int corner = 0; corner < 4; corner++)
			{
				float out = (corner >> 1) ? animal->kind->whiskers_meters : 0.0f;
				float over = ((corner & 1) ? 1.0f : -1.0f) * 0.010f;

				add_vertex(animal, vector_add(foot, vector_add(vector_scale(along, out), vector_scale(aside, over))), n,
					((float)(STRIP_WHISKERS * STRIP_WIDTH) + ((corner & 1) ? (float)STRIP_WIDTH - 2.0f : 2.0f)) / (float)PICTURE_SIDE,
					((corner >> 1) ? 1.5f : (float)STRIP_HEIGHT - 1.5f) / (float)PICTURE_SIDE, NULL, 0.0f);
			}
			add_triangle(animal, first, first + 1, first + 2);
			add_triangle(animal, first + 1, first + 3, first + 2);
		}
	}
	return true;
}

bool animal_coat(animal_t *animal)
{
	float texels = 0.0f;

	animal->picture_width = PICTURE_SIDE;
	animal->picture_height = PICTURE_SIDE;
	animal->picture = calloc((size_t)PICTURE_SIDE * PICTURE_SIDE, 4);
	if (animal->picture == NULL || !cut_skin(animal, &texels))
	{
		return false;
	}
	paint_skin(animal);
	spread_edges(animal);
	paint_eye(animal);
	paint_strips(animal);
	return add_eyes(animal) && add_mouth(animal) && add_tufts(animal);
}
