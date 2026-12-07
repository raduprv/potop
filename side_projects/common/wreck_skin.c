// wreck_skin.c - a wreck's own mesh over its pieces (see wreck_skin.h)

#include "wreck_skin.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static float clampf(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

// Reading bytes in order; false once past the end
typedef struct
{
	const uint8_t *data;
	size_t size;
	size_t at;
} bytes_t;

static bool take(bytes_t *bytes, void *out, size_t size)
{
	if (bytes->at + size > bytes->size)
	{
		return false;
	}
	memcpy(out, bytes->data + bytes->at, size);
	bytes->at += size;
	return true;
}

// Where each vertex is bound again by (pieces cut): the foliage's by its
// card's middle (the corners its triangles share, joined), so a card goes
// whole with one piece; the rest by its own place
static void make_anchors(wreck_skin_t *skin, const uint32_t *foliage, uint32_t foliage_count)
{
	int *parents = malloc(sizeof(int) * (size_t)(skin->vertex_count > 0 ? skin->vertex_count : 1));
	float (*sums)[4] = calloc((size_t)(skin->vertex_count > 0 ? skin->vertex_count : 1), sizeof(float) * 4);

	for (int v = 0; v < skin->vertex_count; v++)
	{
		memcpy(skin->anchors[v], skin->vertices[v].position, sizeof(float) * 3);
	}
	if (parents != NULL && sums != NULL)
	{
		for (int v = 0; v < skin->vertex_count; v++)
		{
			parents[v] = v;
		}
		for (uint32_t i = 0; i + 2 < foliage_count; i += 3)
		{
			int roots[3];

			for (int c = 0; c < 3; c++)
			{
				int v = (int)foliage[i + (uint32_t)c];

				while (parents[v] != v)
				{
					v = parents[v] = parents[parents[v]];
				}
				roots[c] = v;
			}
			parents[roots[1]] = roots[0];
			parents[roots[2]] = roots[0];
		}
		for (int pass = 0; pass < 2; pass++)
		{
			for (uint32_t i = 0; i < foliage_count; i++)
			{
				int v = (int)foliage[i];
				int root = v;

				while (parents[root] != root)
				{
					root = parents[root];
				}
				for (int k = 0; k < 3 && pass == 0; k++)
				{
					sums[root][k] += skin->vertices[v].position[k];
				}
				if (pass == 0)
				{
					sums[root][3] += 1.0f;
				}
				for (int k = 0; k < 3 && pass == 1; k++)
				{
					skin->anchors[v][k] = sums[root][k] / sums[root][3];
				}
			}
		}
	}
	free(parents);
	free(sums);
}

bool wreck_skin_read(wreck_skin_t *skin, const void *data, size_t size, const wreck_model_t *model, const float origin[3], const float turn[4],
	float scale)
{
	bytes_t bytes = { data, size, 0 };
	char magic[4];
	uint32_t header[2];
	uint32_t material_count = 2;
	size_t index_total = 0;
	bool read = false;
	b3Quat rotation = { { turn[0], turn[1], turn[2] }, turn[3] };

	memset(skin, 0, sizeof(*skin));
	// (versions 1 and 2: two materials, their counts then their pictures;
	// 3: how many, then each one's count and picture)
	if (take(&bytes, magic, 4) && memcmp(magic, "WMSH", 4) == 0 && take(&bytes, header, sizeof(header)) && header[0] >= 1 && header[0] <= 4)
	{
		if (header[0] < 3)
		{
			read = take(&bytes, skin->index_counts, sizeof(uint32_t) * 2) && take(&bytes, skin->pictures, WRECK_SKIN_PICTURE_NAME * 2);
		}
		else
		{
			read = take(&bytes, &material_count, sizeof(uint32_t)) && material_count >= 1 && material_count <= WRECK_SKIN_MATERIALS_MAX;
			for (uint32_t m = 0; m < material_count && read; m++)
			{
				read = take(&bytes, &skin->index_counts[m], sizeof(uint32_t)) && take(&bytes, skin->pictures[m], WRECK_SKIN_PICTURE_NAME);
			}
		}
	}
	if (read)
	{
		// (version 1's vertices had no partner; versions 1 to 3 nothing of
		// the plant)
		size_t plant_size = sizeof(float) * 12;
		size_t vertex_size = header[0] == 1 ? sizeof(wreck_skin_vertex_t) - plant_size - sizeof(uint32_t)
			: (header[0] < 4 ? sizeof(wreck_skin_vertex_t) - plant_size : sizeof(wreck_skin_vertex_t));

		for (uint32_t m = 0; m < material_count && m < WRECK_SKIN_MATERIALS_MAX; m++)
		{
			skin->pictures[m][WRECK_SKIN_PICTURE_NAME - 1] = '\0';
			index_total += skin->index_counts[m];
		}
		skin->vertices = malloc(sizeof(wreck_skin_vertex_t) * (header[1] > 0 ? header[1] : 1));
		skin->indices = malloc(sizeof(uint32_t) * (index_total > 0 ? index_total : 1));
		skin->anchors = malloc(sizeof(float) * 3 * (header[1] > 0 ? header[1] : 1));
		read = skin->vertices != NULL && skin->indices != NULL && skin->anchors != NULL;
		for (uint32_t v = 0; v < header[1] && read; v++)
		{
			memset(&skin->vertices[v], 0, sizeof(wreck_skin_vertex_t));
			skin->vertices[v].partner = WRECK_SKIN_NONE;
			read = take(&bytes, &skin->vertices[v], vertex_size);
			if (read && header[0] < 4)
			{
				// (a tangent across the normal)
				const float *normal = skin->vertices[v].normal;
				b3Vec3 across = fabsf(normal[1]) < 0.9f ? b3Cross((b3Vec3){ normal[0], normal[1], normal[2] }, (b3Vec3){ 0.0f, 1.0f, 0.0f })
					: b3Cross((b3Vec3){ normal[0], normal[1], normal[2] }, (b3Vec3){ 1.0f, 0.0f, 0.0f });

				across = b3Normalize(across);
				skin->vertices[v].tangent[0] = across.x;
				skin->vertices[v].tangent[1] = across.y;
				skin->vertices[v].tangent[2] = across.z;
				skin->vertices[v].tangent[3] = 1.0f;
			}
		}
		read = read && take(&bytes, skin->indices, sizeof(uint32_t) * index_total);
		for (size_t i = 0; i < index_total && read; i++)
		{
			read = skin->indices[i] < header[1];
		}
	}
	if (!read)
	{
		wreck_skin_free(skin);
		return false;
	}
	skin->vertex_count = (int)header[1];
	skin->vertex_capacity = (int)header[1];
	skin->material_count = (int)material_count;
	// (into the building's frame as put up: scaled, turned, moved, and kept
	// from the model's origin as its pieces are, but for one held by
	// nothing, which never moves: in the world's own; a vertex of a piece
	// the model does not have to the first)
	for (int v = 0; v < skin->vertex_count; v++)
	{
		wreck_skin_vertex_t *vertex = &skin->vertices[v];
		b3Vec3 place = b3RotateVector(rotation, (b3Vec3){ vertex->position[0] * scale, vertex->position[1] * scale, vertex->position[2] * scale });
		b3Vec3 normal = b3RotateVector(rotation, (b3Vec3){ vertex->normal[0], vertex->normal[1], vertex->normal[2] });
		b3Vec3 tangent = b3RotateVector(rotation, (b3Vec3){ vertex->tangent[0], vertex->tangent[1], vertex->tangent[2] });
		b3Vec3 from = vertex->piece == WRECK_SKIN_STILL ? (b3Vec3){ 0.0f, 0.0f, 0.0f } : model->origin;

		vertex->position[0] = place.x + (origin[0] - from.x);
		vertex->position[1] = place.y + (origin[1] - from.y);
		vertex->position[2] = place.z + (origin[2] - from.z);
		vertex->normal[0] = normal.x;
		vertex->normal[1] = normal.y;
		vertex->normal[2] = normal.z;
		vertex->tangent[0] = tangent.x;
		vertex->tangent[1] = tangent.y;
		vertex->tangent[2] = tangent.z;
		if (vertex->piece >= (uint32_t)model->piece_count && vertex->piece != WRECK_SKIN_STILL)
		{
			vertex->piece = 0;
		}
		if (vertex->partner != WRECK_SKIN_NONE && vertex->partner >= (uint32_t)model->piece_count)
		{
			vertex->partner = WRECK_SKIN_NONE;
		}
	}
	make_anchors(skin, skin->indices + skin->index_counts[0], header[0] < 3 ? skin->index_counts[1] : 0);
	skin->pieces_bound = model->piece_count;
	return true;
}

void wreck_skin_free(wreck_skin_t *skin)
{
	free(skin->vertices);
	free(skin->indices);
	free(skin->anchors);
	free(skin->split_indices);
	memset(skin, 0, sizeof(*skin));
}

uint32_t wreck_skin_index_total(const wreck_skin_t *skin)
{
	uint32_t total = 0;

	for (int m = 0; m < skin->material_count; m++)
	{
		total += skin->index_counts[m];
	}
	return total;
}

// How far a point is from a piece's long axis (its middle if it is not
// long), in the building's frame
static float distance_to_piece(const wreck_piece_t *piece, const float point[3])
{
	b3Vec3 local = b3InvTransformPoint(piece->local, (b3Vec3){ point[0], point[1], point[2] });
	b3Vec3 nearest;

	// (a log: to its line, end to end; a box: to the box itself, so that a
	// board cut off-middle, as a burnt slice cuts it, gives each part what
	// lies in it, not what lies nearer its middle)
	if (piece->shape == WRECK_PIECE_LOG)
	{
		nearest = (b3Vec3){ clampf(local.x, -piece->half_length, piece->half_length), 0.0f, 0.0f };
	}
	else
	{
		nearest.x = clampf(local.x, -piece->half_extents.x, piece->half_extents.x);
		nearest.y = clampf(local.y, -piece->half_extents.y, piece->half_extents.y);
		nearest.z = clampf(local.z, -piece->half_extents.z, piece->half_extents.z);
	}
	return b3Length(b3Sub(local, nearest));
}

// Whether piece cut is a part cut off piece whole: lying along the same
// line (a piece is cut across its length)
static bool cut_from(const wreck_piece_t *whole, const wreck_piece_t *cut)
{
	b3Vec3 whole_axis = b3RotateVector(whole->local.q, (b3Vec3){ 1.0f, 0.0f, 0.0f });
	b3Vec3 cut_axis = b3RotateVector(cut->local.q, (b3Vec3){ 1.0f, 0.0f, 0.0f });
	b3Vec3 apart = b3Sub(cut->local.p, whole->local.p);
	b3Vec3 off_line = b3Sub(apart, b3MulSV(b3Dot(apart, whole_axis), whole_axis));
	float radius = whole->shape == WRECK_PIECE_LOG ? whole->radius
		: (whole->half_extents.y < whole->half_extents.z ? whole->half_extents.y : whole->half_extents.z);
	float near_line = 0.5f * radius > 0.02f ? 0.5f * radius : 0.02f;

	return whole->shape == cut->shape && whole->material == cut->material && fabsf(b3Dot(whole_axis, cut_axis)) > 0.98f
		&& b3Length(off_line) < near_line;
}

// A vertex more (its anchor its own place); its index, -1 out of memory
static int add_vertex(wreck_skin_t *skin, const wreck_skin_vertex_t *vertex)
{
	if (skin->vertex_count == skin->vertex_capacity)
	{
		int capacity = skin->vertex_capacity * 2 > 1024 ? skin->vertex_capacity * 2 : 1024;
		wreck_skin_vertex_t *vertices = realloc(skin->vertices, sizeof(wreck_skin_vertex_t) * (size_t)capacity);
		float (*anchors)[3] = vertices != NULL ? realloc(skin->anchors, sizeof(float) * 3 * (size_t)capacity) : NULL;

		if (vertices != NULL)
		{
			skin->vertices = vertices;
		}
		if (anchors == NULL)
		{
			return -1;
		}
		skin->anchors = anchors;
		skin->vertex_capacity = capacity;
	}
	skin->vertices[skin->vertex_count] = *vertex;
	memcpy(skin->anchors[skin->vertex_count], vertex->position, sizeof(float) * 3);
	return skin->vertex_count++;
}

// A vertex as held by a piece: itself if it is, else a copy that is
static int vertex_held_by(wreck_skin_t *skin, int vertex, uint32_t piece)
{
	wreck_skin_vertex_t copy;

	if (skin->vertices[vertex].piece == piece)
	{
		return vertex;
	}
	copy = skin->vertices[vertex];
	copy.piece = piece;
	return add_vertex(skin, &copy);
}

// Where a cut between two parts of one piece is: along the line both lie
// on (axis, in the building's frame), the middle between their facing ends;
// whether first lies on the lower side of it
static void cut_between(const wreck_piece_t *first, const wreck_piece_t *second, b3Vec3 *axis, float *place, bool *first_lower)
{
	float first_middle;
	float second_middle;
	float first_half = first->shape == WRECK_PIECE_LOG ? first->half_length : first->half_extents.x;
	float second_half = second->shape == WRECK_PIECE_LOG ? second->half_length : second->half_extents.x;

	*axis = b3RotateVector(first->local.q, (b3Vec3){ 1.0f, 0.0f, 0.0f });
	first_middle = b3Dot(first->local.p, *axis);
	second_middle = b3Dot(second->local.p, *axis);
	*first_lower = first_middle < second_middle;
	*place = *first_lower ? 0.5f * ((first_middle + first_half) + (second_middle - second_half))
		: 0.5f * ((first_middle - first_half) + (second_middle + second_half));
}

// The triangles whose corners went to two parts of a cut piece, cut in two
// along the cut (each side's corners, and new ones on the cut, with their
// part); a triangle across anything else is left out
static void clip_at_cuts(wreck_skin_t *skin, const wreck_model_t *model)
{
	uint32_t total = wreck_skin_index_total(skin);
	uint32_t capacity = total * 3 + 3;
	uint32_t *indices = malloc(sizeof(uint32_t) * (size_t)capacity);
	uint32_t count = 0;
	uint32_t first = 0;

	if (indices == NULL)
	{
		return;
	}
	for (int m = 0; m < skin->material_count; m++)
	{
		uint32_t material_start = count;

		for (uint32_t i = first; i + 2 < first + skin->index_counts[m]; i += 3)
		{
			int corner[3] = { (int)skin->indices[i], (int)skin->indices[i + 1], (int)skin->indices[i + 2] };
			uint32_t piece_a = skin->vertices[corner[0]].piece;
			uint32_t piece_b = piece_a;
			int polygons[2][5];
			int sizes[2] = { 0, 0 };
			float sides[3];
			b3Vec3 axis;
			float place;
			bool a_lower;
			bool across = true;

			for (int k = 1; k < 3; k++)
			{
				uint32_t piece = skin->vertices[corner[k]].piece;

				if (piece != piece_a && piece_b == piece_a)
				{
					piece_b = piece;
				}
				else if (piece != piece_a && piece != piece_b)
				{
					across = false;
				}
			}
			if (count + 12 > capacity)
			{
				uint32_t *grown = realloc(indices, sizeof(uint32_t) * (size_t)(capacity * 2));

				if (grown == NULL)
				{
					free(indices);
					return;
				}
				indices = grown;
				capacity *= 2;
			}
			if (piece_a == piece_b)
			{
				indices[count++] = (uint32_t)corner[0];
				indices[count++] = (uint32_t)corner[1];
				indices[count++] = (uint32_t)corner[2];
				continue;
			}
			if (!across || piece_a == WRECK_SKIN_STILL || piece_b == WRECK_SKIN_STILL || !cut_from(&model->pieces[piece_a], &model->pieces[piece_b]))
			{
				// (not two parts of one piece: left out)
				continue;
			}
			cut_between(&model->pieces[piece_a], &model->pieces[piece_b], &axis, &place, &a_lower);
			for (int k = 0; k < 3; k++)
			{
				const float *at = skin->vertices[corner[k]].position;

				sides[k] = (at[0] * axis.x + at[1] * axis.y + at[2] * axis.z - place) * (a_lower ? 1.0f : -1.0f);
			}
			// (round its corners: each into the polygon of its side, the A
			// side's part a's, the other b's; where an edge crosses, the point
			// there into both)
			for (int k = 0; k < 3; k++)
			{
				int next = (k + 1) % 3;
				int side = sides[k] <= 0.0f ? 0 : 1;
				int held = vertex_held_by(skin, corner[k], side == 0 ? piece_a : piece_b);

				if (held < 0)
				{
					free(indices);
					return;
				}
				polygons[side][sizes[side]++] = held;
				if ((sides[k] <= 0.0f) != (sides[next] <= 0.0f))
				{
					float t = sides[k] / (sides[k] - sides[next]);
					wreck_skin_vertex_t from = skin->vertices[corner[k]];
					wreck_skin_vertex_t to = skin->vertices[corner[next]];
					wreck_skin_vertex_t middle = from;
					float length;

					for (int c = 0; c < 3; c++)
					{
						middle.position[c] = from.position[c] + (to.position[c] - from.position[c]) * t;
						middle.normal[c] = from.normal[c] + (to.normal[c] - from.normal[c]) * t;
					}
					length = sqrtf(middle.normal[0] * middle.normal[0] + middle.normal[1] * middle.normal[1] + middle.normal[2] * middle.normal[2]);
					for (int c = 0; c < 3 && length > 1e-6f; c++)
					{
						middle.normal[c] /= length;
					}
					middle.uv[0] = from.uv[0] + (to.uv[0] - from.uv[0]) * t;
					middle.uv[1] = from.uv[1] + (to.uv[1] - from.uv[1]) * t;
					middle.piece = piece_a;
					polygons[0][sizes[0]++] = add_vertex(skin, &middle);
					middle.piece = piece_b;
					polygons[1][sizes[1]++] = add_vertex(skin, &middle);
					if (polygons[0][sizes[0] - 1] < 0 || polygons[1][sizes[1] - 1] < 0)
					{
						free(indices);
						return;
					}
				}
			}
			// (each side's polygon as a fan: the same way round)
			for (int side = 0; side < 2; side++)
			{
				for (int k = 1; k + 1 < sizes[side]; k++)
				{
					indices[count++] = (uint32_t)polygons[side][0];
					indices[count++] = (uint32_t)polygons[side][k];
					indices[count++] = (uint32_t)polygons[side][k + 1];
				}
			}
		}
		first += skin->index_counts[m];
		skin->index_counts[m] = count - material_start;
	}
	free(skin->indices);
	skin->indices = indices;
}

bool wreck_skin_rebind(wreck_skin_t *skin, const wreck_model_t *model)
{
	bool changed = false;

	if (skin->vertex_count == 0 || skin->anchors == NULL || model->piece_count <= skin->pieces_bound)
	{
		return false;
	}
	for (int v = 0; v < skin->vertex_count; v++)
	{
		wreck_skin_vertex_t *vertex = &skin->vertices[v];
		const wreck_piece_t *holder;
		float nearest;

		if (vertex->piece == WRECK_SKIN_STILL)
		{
			continue;
		}
		holder = &model->pieces[vertex->piece];
		nearest = distance_to_piece(holder, skin->anchors[v]);
		for (int p = skin->pieces_bound; p < model->piece_count; p++)
		{
			float apart;

			// (only to a part cut off the piece holding it: a thin piece cut
			// nearby is not nearer to the bark of a thick one than its own)
			if (!cut_from(holder, &model->pieces[p]))
			{
				continue;
			}
			apart = distance_to_piece(&model->pieces[p], skin->anchors[v]);
			if (apart < nearest)
			{
				nearest = apart;
				vertex->piece = (uint32_t)p;
				changed = true;
			}
		}
	}
	// (a triangle now across the cut, its corners on both sides: cut in two
	// at the cut, each side with its piece)
	if (changed)
	{
		clip_at_cuts(skin, model);
	}
	skin->pieces_bound = model->piece_count;
	return changed;
}

// Whether a piece stands: its group anchored (or held by nothing)
static bool piece_standing(const wreck_model_t *model, uint32_t piece)
{
	int group;

	if (piece == WRECK_SKIN_STILL)
	{
		return true;
	}
	if (piece >= (uint32_t)model->piece_count || model->pieces[piece].crushed)
	{
		return false;
	}
	group = model->pieces[piece].group;
	return group != WRECK_GONE && model->groups[group].anchored;
}

bool wreck_skin_split(wreck_skin_t *skin, const wreck_model_t *model, bool rebound)
{
	uint32_t total = wreck_skin_index_total(skin);
	uint32_t first = 0;
	uint32_t standing_at = 0;
	uint32_t loose_at = 0;
	bool changed = rebound || !skin->split_once;

	for (int p = 0; p < model->piece_count && p < WRECK_PIECES_MAX; p++)
	{
		uint8_t now = piece_standing(model, (uint32_t)p) ? 1 : 0;

		changed = changed || skin->standing[p] != now;
		skin->standing[p] = now;
	}
	if (!changed)
	{
		return false;
	}
	free(skin->split_indices);
	skin->split_indices = malloc(sizeof(uint32_t) * (total > 0 ? total : 1));
	if (skin->split_indices == NULL)
	{
		return false;
	}
	// (how many of each first: the standing ones' place, then the loose
	// ones' after all of those)
	for (int m = 0; m < skin->material_count; m++)
	{
		skin->standing_counts[m] = 0;
		skin->loose_counts[m] = 0;
		for (uint32_t i = first; i + 2 < first + skin->index_counts[m]; i += 3)
		{
			if (piece_standing(model, skin->vertices[skin->indices[i]].piece))
			{
				skin->standing_counts[m] += 3;
			}
			else
			{
				skin->loose_counts[m] += 3;
			}
		}
		first += skin->index_counts[m];
		loose_at += skin->standing_counts[m];
	}
	first = 0;
	for (int m = 0; m < skin->material_count; m++)
	{
		for (uint32_t i = first; i + 2 < first + skin->index_counts[m]; i += 3)
		{
			if (piece_standing(model, skin->vertices[skin->indices[i]].piece))
			{
				memcpy(&skin->split_indices[standing_at], &skin->indices[i], sizeof(uint32_t) * 3);
				standing_at += 3;
			}
			else
			{
				memcpy(&skin->split_indices[loose_at], &skin->indices[i], sizeof(uint32_t) * 3);
				loose_at += 3;
			}
		}
		first += skin->index_counts[m];
	}
	skin->split_once = true;
	return true;
}

void wreck_skin_poses(const wreck_model_t *model, float (*poses)[8])
{
	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		b3Transform frame;

		if (piece->crushed || piece->group == WRECK_GONE)
		{
			poses[p][3] = 0.0f;
			continue;
		}
		frame = b3Body_GetTransform(model->groups[piece->group].body);
		poses[p][0] = frame.p.x;
		poses[p][1] = frame.p.y;
		poses[p][2] = frame.p.z;
		// (there: 1 standing, 2 come loose, no wind on it as the plant it was)
		poses[p][3] = model->groups[piece->group].anchored ? 1.0f : 2.0f;
		poses[p][4] = frame.q.v.x;
		poses[p][5] = frame.q.v.y;
		poses[p][6] = frame.q.v.z;
		poses[p][7] = frame.q.s;
	}
}
