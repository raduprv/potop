// A house as a destructible wreck for WreckingBall (house_grow.h:
// house_write_wreck): its parts as made (house_part_t) become the pieces,
// those that touch are linked, and its own mesh rides them (.wmesh).
//
// Pieces: a wall's logs (logs), the boxes of wood that are big enough to
// bear anything (beams, boards, frames) and the roof's slopes (slabs of
// wood), only those the house is drawn with (not its levels of detail's
// stand-ins). The walls of stone (the footing's, the chimney's: their parts)
// in bricks about 50 x 30 cm, as deep as the wall; none where wood goes
// into the stone, none not standing on the ground brick on brick (a stack
// above the roof: its stone stays where it is, held by nothing). Under the
// lowest logs that do not lie on the footing's stone, blocks of stone up to
// them. The chimney is linked to nothing but itself and the ground.
//
// Links, as WreckingBall's builder finds them (wb_build.c): two pieces whose
// boxes come within a centimeter and a half of each other, at the middle
// of where they meet (two long ones lying along each other: every meter of
// it); logs notched, wood nailed, stone in mortar; a piece whose foot is on
// the ground set in it.
//
// The mesh: every vertex a part made goes with that part's piece (the
// smallest part that made it, where parts were made inside others); the
// rest go, a connected bit at a time, with the piece nearest to the bit's
// middle; the stone stays. A triangle whose corners went with different
// pieces gets corners of its own for each, so the pieces part cleanly.
//
// The .wmesh (version 3, all little endian; WreckingBall's wb_world.c):
//   "WMSH", u32 3, u32 vertex count, u32 material count, then for each
//   material u32 its index count and char[128] its picture (a file beside
//   it); then the vertices (f32 position[3], normal[3], uv[2], u32 piece,
//   u32 partner: here always none), then each material's indices
// A piece 0xfffffffe: held by nothing (it never moves).

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "house_grow.h"
#include "stb_image_write.h"

#define WRECK_PIECES_MAX_WRITTEN 2048
#define TOUCH_METERS 0.015f
#define GROUND_METERS 0.03f
#define PICTURE_NAME 128
#define PIECE_NONE 0xffffffffu
#define PIECE_STILL 0xfffffffeu
#define MATERIALS_MAX 16

typedef struct
{
	bool log;
	int material;                      // 0 wood, 1 brick (stone), 2 glass: the .wreck's
	float center[3];
	float axes[3][3];
	float half[3];                     // a log: half its length, its radius, its radius
	int structure;                     // stone: which thing of stone it is in (the footing 0, a chimney 1): no links between two
} piece_t;

typedef struct
{
	float position[3];
	float normal[3];
	float uv[2];
	uint32_t piece;
	uint32_t partner;
} wmesh_vertex_t;

static const char *const material_names[3] = { "wood", "brick", "glass" };

static float dot3(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross3(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

// How far a box reaches along a direction from its middle
static float reach_along(const piece_t *piece, const float axis[3])
{
	return fabsf(dot3(piece->axes[0], axis)) * piece->half[0] + fabsf(dot3(piece->axes[1], axis)) * piece->half[1]
		+ fabsf(dot3(piece->axes[2], axis)) * piece->half[2];
}

// Whether two boxes come within margin of each other (the separating axis
// test over their 15 axes)
static bool boxes_touch(const piece_t *first, const piece_t *second, float margin)
{
	float between[3] = { second->center[0] - first->center[0], second->center[1] - first->center[1], second->center[2] - first->center[2] };
	float candidates[15][3];
	int count = 0;

	for (int k = 0; k < 3; k++)
	{
		memcpy(candidates[count++], first->axes[k], sizeof(float) * 3);
		memcpy(candidates[count++], second->axes[k], sizeof(float) * 3);
	}
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			cross3(first->axes[i], second->axes[j], candidates[count++]);
		}
	}
	for (int c = 0; c < count; c++)
	{
		float *axis = candidates[c];
		float length = sqrtf(dot3(axis, axis));

		if (length < 1e-4f)
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			axis[k] /= length;
		}
		if (fabsf(dot3(between, axis)) > reach_along(first, axis) + reach_along(second, axis) + margin)
		{
			return false;
		}
	}
	return true;
}

// The point of a box nearest another point
static void nearest_on_piece(const piece_t *piece, const float point[3], float out[3])
{
	float offset[3] = { point[0] - piece->center[0], point[1] - piece->center[1], point[2] - piece->center[2] };

	memcpy(out, piece->center, sizeof(float) * 3);
	for (int k = 0; k < 3; k++)
	{
		float along = dot3(offset, piece->axes[k]);

		along = along < -piece->half[k] ? -piece->half[k] : (along > piece->half[k] ? piece->half[k] : along);
		for (int c = 0; c < 3; c++)
		{
			out[c] += piece->axes[k][c] * along;
		}
	}
}

static float distance_to_piece(const piece_t *piece, const float point[3])
{
	float on[3];
	float apart[3];

	nearest_on_piece(piece, point, on);
	apart[0] = point[0] - on[0];
	apart[1] = point[1] - on[1];
	apart[2] = point[2] - on[2];
	return sqrtf(dot3(apart, apart));
}

// A turn (x y z w) from a box's axes
static void turn_of(const float axes[3][3], float turn[4])
{
	// (the rotation matrix's columns are the axes)
	float m00 = axes[0][0], m11 = axes[1][1], m22 = axes[2][2];
	float trace = m00 + m11 + m22;

	if (trace > 0.0f)
	{
		float s = sqrtf(trace + 1.0f) * 2.0f;

		turn[3] = 0.25f * s;
		turn[0] = (axes[1][2] - axes[2][1]) / s;
		turn[1] = (axes[2][0] - axes[0][2]) / s;
		turn[2] = (axes[0][1] - axes[1][0]) / s;
	}
	else if (m00 > m11 && m00 > m22)
	{
		float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f;

		turn[3] = (axes[1][2] - axes[2][1]) / s;
		turn[0] = 0.25f * s;
		turn[1] = (axes[1][0] + axes[0][1]) / s;
		turn[2] = (axes[2][0] + axes[0][2]) / s;
	}
	else if (m11 > m22)
	{
		float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f;

		turn[3] = (axes[2][0] - axes[0][2]) / s;
		turn[0] = (axes[1][0] + axes[0][1]) / s;
		turn[1] = 0.25f * s;
		turn[2] = (axes[2][1] + axes[1][2]) / s;
	}
	else
	{
		float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f;

		turn[3] = (axes[0][1] - axes[1][0]) / s;
		turn[0] = (axes[2][0] + axes[0][2]) / s;
		turn[1] = (axes[2][1] + axes[1][2]) / s;
		turn[2] = 0.25f * s;
	}
}

// Whether a material is stone that stays where it is (the footing, the
// base, the chimney)
static bool still_material(int material)
{
	return material == HOUSE_MATERIAL_BASE || material == HOUSE_MATERIAL_CHIMNEY || material == HOUSE_MATERIAL_FOOTING
		|| material == HOUSE_MATERIAL_STONE || material == HOUSE_MATERIAL_MILLSTONE;
}

// The pieces from the parts: logs, the roof's slopes, the wooden boxes big
// enough to bear anything; part_pieces: each part's piece (-1: none)
// A roof's slope (a slab of the roof's material, wide both ways) in
// panels about ROOF_PANEL_METERS square, each a piece: thin (ROOF_PANEL_THICK,
// as heavy as boards and shingles are, not a slab of solid wood) at the
// slab's underside, where it lies on the rafters; its share of the slab's
// mesh cut out along the panels' edges
#define ROOF_PANEL_METERS 1.0f
#define ROOF_PANEL_THICK 0.025f

static bool tiled_roof(const house_part_t *part)
{
	return part->material == HOUSE_MATERIAL_ROOF && part->shape == HOUSE_PART_BOX && part->half[0] > 0.75f * ROOF_PANEL_METERS
		&& part->half[1] > 0.75f * ROOF_PANEL_METERS;
}

// A long thin board (the ridge's, a roof's batten: a few cm thick, metres
// long) in lengths of about BOARD_LENGTH, each a piece, its mesh cut at
// their ends: one board of 10 m nailed all along bends under its own weight
// between the nails and is cut by the physics before anything hits it
#define BOARD_LENGTH 1.5f

static bool long_board(const house_part_t *part)
{
	bool wood = part->material == HOUSE_MATERIAL_TIMBER || part->material == HOUSE_MATERIAL_ROOF_TIMBER || part->material == HOUSE_MATERIAL_FLOOR;

	return wood && part->shape == HOUSE_PART_BOX && part->half[0] > BOARD_LENGTH && part->half[0] >= part->half[1] && part->half[0] >= part->half[2]
		&& fminf(part->half[1], part->half[2]) < 0.025f;
}

static int make_pieces(const house_mesh_t *mesh, const bool *drawn, piece_t *pieces, int *part_pieces, int (*part_tiles)[2])
{
	int count = 0;

	for (size_t p = 0; p < mesh->part_count; p++)
	{
		const house_part_t *part = &mesh->parts[p];
		bool wood = part->material == HOUSE_MATERIAL_LOG || part->material == HOUSE_MATERIAL_TIMBER || part->material == HOUSE_MATERIAL_ROOF_TIMBER
			|| part->material == HOUSE_MATERIAL_ROOF || part->material == HOUSE_MATERIAL_FLOOR;
		float smallest = fminf(part->half[0], fminf(part->half[1], part->half[2]));
		float volume = 8.0f * part->half[0] * part->half[1] * part->half[2];
		bool seen = false;
		piece_t *piece;

		part_pieces[p] = -1;
		part_tiles[p][0] = 0;
		part_tiles[p][1] = 0;
		// (only what the house is drawn with: not the boxes its levels of
		// detail stand in with)
		for (uint32_t v = part->first_vertex; v < part->vertex_end && v < mesh->vertex_count && !seen; v++)
		{
			seen = drawn[v];
		}
		if (!wood || !seen || smallest < 0.008f || volume < 0.0005f || count == WRECK_PIECES_MAX_WRITTEN)
		{
			continue;
		}
		if (tiled_roof(part))
		{
			int tiles_u = (int)fmaxf(1.0f, roundf(2.0f * part->half[0] / ROOF_PANEL_METERS));
			int tiles_v = (int)fmaxf(1.0f, roundf(2.0f * part->half[1] / ROOF_PANEL_METERS));

			if (count + tiles_u * tiles_v > WRECK_PIECES_MAX_WRITTEN)
			{
				continue;
			}
			part_pieces[p] = count;
			part_tiles[p][0] = tiles_u;
			part_tiles[p][1] = tiles_v;
			for (int j = 0; j < tiles_v; j++)
			{
				for (int i = 0; i < tiles_u; i++)
				{
					float u = -part->half[0] + part->half[0] / (float)tiles_u * (float)(2 * i + 1);
					float v = -part->half[1] + part->half[1] / (float)tiles_v * (float)(2 * j + 1);
					float w = -part->half[2] + 0.5f * ROOF_PANEL_THICK;

					piece = &pieces[count++];
					piece->structure = 0;
					piece->log = false;
					piece->material = 0;
					memcpy(piece->axes, part->axes, sizeof(piece->axes));
					piece->half[0] = part->half[0] / (float)tiles_u - 0.003f;
					piece->half[1] = part->half[1] / (float)tiles_v - 0.003f;
					piece->half[2] = 0.5f * ROOF_PANEL_THICK;
					for (int c = 0; c < 3; c++)
					{
						piece->center[c] = part->center[c] + part->axes[0][c] * u + part->axes[1][c] * v + part->axes[2][c] * w;
					}
				}
			}
			continue;
		}
		if (long_board(part))
		{
			int lengths = (int)ceilf(2.0f * part->half[0] / BOARD_LENGTH);

			if (count + lengths > WRECK_PIECES_MAX_WRITTEN)
			{
				continue;
			}
			part_pieces[p] = count;
			part_tiles[p][0] = lengths;
			part_tiles[p][1] = 1;
			for (int i = 0; i < lengths; i++)
			{
				float u = -part->half[0] + part->half[0] / (float)lengths * (float)(2 * i + 1);

				piece = &pieces[count++];
				piece->structure = 0;
				piece->log = false;
				piece->material = 0;
				memcpy(piece->axes, part->axes, sizeof(piece->axes));
				piece->half[0] = part->half[0] / (float)lengths - 0.003f;
				piece->half[1] = part->half[1];
				piece->half[2] = part->half[2];
				for (int c = 0; c < 3; c++)
				{
					piece->center[c] = part->center[c] + part->axes[0][c] * u;
				}
			}
			continue;
		}
		piece = &pieces[count];
		piece->structure = 0;
		piece->log = part->shape == HOUSE_PART_LOG;
		piece->material = 0;
		memcpy(piece->center, part->center, sizeof(piece->center));
		memcpy(piece->axes, part->axes, sizeof(piece->axes));
		memcpy(piece->half, part->half, sizeof(piece->half));
		part_pieces[p] = count++;
	}
	return count;
}

// Under each of the lowest logs of each way the walls run (a log cabin's
// walls along X start half a log lower than those along Z), blocks of
// stone a meter long or less, up from the footing's stone under them (or
// the ground) to the log, where the log does not lie on stone already: what
// the footing does, for the physics. The pieces before logs are the wood,
// those from logs on the footing's bricks
static int add_footing(piece_t *pieces, int count, int logs)
{
	float lowest[2] = { 1e30f, 1e30f };
	const float up[3] = { 0.0f, 1.0f, 0.0f };
	int bricks = count;

	for (int p = 0; p < logs; p++)
	{
		if (pieces[p].log)
		{
			int way = fabsf(pieces[p].axes[0][0]) >= fabsf(pieces[p].axes[0][2]) ? 0 : 1;

			lowest[way] = fminf(lowest[way], pieces[p].center[1] - pieces[p].half[1]);
		}
	}
	for (int p = 0; p < logs && count < WRECK_PIECES_MAX_WRITTEN; p++)
	{
		const piece_t *log = &pieces[p];
		float level_axis[3] = { log->axes[0][0], 0.0f, log->axes[0][2] };
		float length = sqrtf(dot3(level_axis, level_axis));
		int way = fabsf(log->axes[0][0]) >= fabsf(log->axes[0][2]) ? 0 : 1;
		float bottom = log->center[1] - log->half[1];
		int blocks;
		float block_half;

		if (!log->log || bottom > lowest[way] + 0.05f || bottom < GROUND_METERS || length < 0.5f)
		{
			continue;
		}
		// (a meter or less each: one long block on the ground bends over its
		// one link to it)
		blocks = (int)ceilf(2.0f * log->half[0] * length / 1.0f);
		block_half = log->half[0] * length / (float)blocks;
		for (int k = 0; k < blocks && count < WRECK_PIECES_MAX_WRITTEN; k++)
		{
			float offset = -log->half[0] * length + block_half * (float)(2 * k + 1);
			piece_t probe;
			float floor_height = 0.0f;

			probe.log = false;
			probe.material = 1;
			probe.structure = 0;
			for (int c = 0; c < 3; c++)
			{
				probe.axes[0][c] = level_axis[c] / length;
			}
			probe.axes[1][0] = 0.0f;
			probe.axes[1][1] = 1.0f;
			probe.axes[1][2] = 0.0f;
			cross3(probe.axes[0], probe.axes[1], probe.axes[2]);
			probe.half[0] = block_half - 0.002f;
			probe.half[2] = log->half[1];
			probe.center[0] = log->center[0] + probe.axes[0][0] * offset;
			probe.center[2] = log->center[2] + probe.axes[0][2] * offset;
			// (the top of the footing's stone under it: what reaches up to
			// no higher than the log's bottom)
			probe.half[1] = 0.5f * (bottom + 0.06f + 1.0f);
			probe.center[1] = bottom + 0.06f - probe.half[1];
			for (int b = logs; b < bricks; b++)
			{
				float top = pieces[b].center[1] + reach_along(&pieces[b], up);

				if (pieces[b].structure == 0 && top <= bottom + 0.06f && boxes_touch(&probe, &pieces[b], 0.0f))
				{
					floor_height = fmaxf(floor_height, top);
				}
			}
			if (floor_height >= bottom - 0.03f)
			{
				continue;
			}
			probe.half[1] = 0.5f * (bottom - floor_height);
			probe.center[1] = floor_height + probe.half[1] - 0.002f;
			pieces[count++] = probe;
		}
	}
	return count;
}

// The stone parts (the footing's walls, the chimney's) in blocks as bricks
// are: about BRICK_LENGTH along, BRICK_HEIGHT high, as deep as the wall
// (two if it is deep); how many pieces there are now
#define BRICK_LENGTH 0.5f
#define BRICK_HEIGHT 0.3f

static int add_bricks(const house_mesh_t *mesh, const bool *drawn, piece_t *pieces, int count)
{
	int wooden = count;

	for (size_t p = 0; p < mesh->part_count; p++)
	{
		const house_part_t *part = &mesh->parts[p];
		int counts[3];
		bool seen = false;

		for (uint32_t v = part->first_vertex; v < part->vertex_end && v < mesh->vertex_count && !seen; v++)
		{
			seen = drawn[v];
		}
		if (!still_material(part->material) || !seen || part->shape != HOUSE_PART_BOX)
		{
			continue;
		}

		counts[0] = (int)fmaxf(1.0f, roundf(2.0f * part->half[0] / BRICK_LENGTH));
		counts[1] = (int)fmaxf(1.0f, roundf(2.0f * part->half[1] / BRICK_HEIGHT));
		counts[2] = part->half[2] > BRICK_LENGTH * 0.75f ? 2 : 1;
		for (int i = 0; i < counts[0]; i++)
		{
			for (int j = 0; j < counts[1]; j++)
			{
				for (int k = 0; k < counts[2] && count < WRECK_PIECES_MAX_WRITTEN; k++)
				{
					piece_t *brick = &pieces[count++];
					const int index[3] = { i, j, k };
					bool in_wood = false;

					brick->log = false;
					brick->material = 1;
					// (a part reaching higher than a footing does is a chimney's)
					brick->structure = part->center[1] + part->half[1] > 1.0f ? 1 : 0;
					memcpy(brick->axes, part->axes, sizeof(brick->axes));
					memcpy(brick->center, part->center, sizeof(brick->center));
					for (int a = 0; a < 3; a++)
					{
						float size = part->half[a] / (float)counts[a];
						float offset = -part->half[a] + size * (float)(2 * index[a] + 1);

						// (a hair apart, so neighbours touch without
						// overlapping)
						brick->half[a] = size - 0.003f;
						for (int c = 0; c < 3; c++)
						{
							brick->center[c] += part->axes[a][c] * offset;
						}
					}
					// (a brick in the wood, a chimney's where a log or the roof
					// goes into it, is left out: two pieces in one place push
					// each other apart hard once they are not held together)
					for (int w = 0; w < wooden && !in_wood; w++)
					{
						in_wood = boxes_touch(brick, &pieces[w], -0.01f);
					}
					if (in_wood)
					{
						count--;
					}
				}
			}
		}
	}
	// (only the bricks that stand on the ground, brick on brick: a stack
	// above the roof, cut off by the bricks left out in it, would fall on
	// it; its stone stays where it is instead)
	{
		static bool standing[WRECK_PIECES_MAX_WRITTEN];
		const float up[3] = { 0.0f, 1.0f, 0.0f };
		bool grew = true;
		int kept = wooden;

		for (int p = wooden; p < count; p++)
		{
			standing[p] = pieces[p].center[1] - reach_along(&pieces[p], up) <= GROUND_METERS;
		}
		while (grew)
		{
			grew = false;
			for (int p = wooden; p < count; p++)
			{
				for (int q = wooden; q < count && !standing[p]; q++)
				{
					if (standing[q] && boxes_touch(&pieces[p], &pieces[q], TOUCH_METERS))
					{
						standing[p] = true;
						grew = true;
					}
				}
			}
		}
		for (int p = wooden; p < count; p++)
		{
			if (standing[p])
			{
				pieces[kept++] = pieces[p];
			}
		}
		count = kept;
	}
	return count;
}

static uint32_t find_root(uint32_t *parents, uint32_t v)
{
	while (parents[v] != v)
	{
		parents[v] = parents[parents[v]];
		v = parents[v];
	}
	return v;
}

// path with what comes after its last dot made another ending
static void beside(const char *path, const char *ending, char *out, size_t out_size)
{
	const char *dot = strrchr(path, '.');
	const char *slash = strrchr(path, '/');
	int stem = (dot != NULL && (slash == NULL || dot > slash)) ? (int)(dot - path) : (int)strlen(path);

	snprintf(out, out_size, "%.*s%s", stem, path, ending);
}

static bool copy_file(const char *from, const char *to)
{
	FILE *source = fopen(from, "rb");
	FILE *target = source != NULL ? fopen(to, "wb") : NULL;
	char buffer[65536];
	size_t got;
	bool copied = target != NULL;

	while (copied && (got = fread(buffer, 1, sizeof(buffer), source)) > 0)
	{
		copied = fwrite(buffer, 1, got, target) == got;
	}
	if (source != NULL)
	{
		fclose(source);
	}
	if (target != NULL)
	{
		fclose(target);
	}
	return copied;
}

static void write_to_file(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, context);
}

// A material's picture beside the wreck: its color texture copied, or a
// small picture of its color where it has none; its file name into name
static bool material_picture(const house_material_t *material, const char *data_directory, const char *wreck_path, char name[PICTURE_NAME])
{
	char target[1024];
	char source[1024];
	char ending[64];
	const char *slash;

	snprintf(ending, sizeof(ending), "_%s.png", material->name);
	beside(wreck_path, ending, target, sizeof(target));
	slash = strrchr(target, '/');
	snprintf(name, PICTURE_NAME, "%s", slash != NULL ? slash + 1 : target);
	snprintf(source, sizeof(source), "%s/%s", data_directory, material->textures[0]);
	if (material->textures[0][0] != '\0' && copy_file(source, target))
	{
		return true;
	}
	{
		uint8_t pixels[4 * 4 * 4];
		FILE *file = fopen(target, "wb");
		bool written;

		for (int i = 0; i < 16; i++)
		{
			for (int c = 0; c < 3; c++)
			{
				float linear = fminf(fmaxf(material->base_color[c], 0.0f), 1.0f);

				pixels[i * 4 + c] = (uint8_t)(powf(linear, 1.0f / 2.2f) * 255.0f + 0.5f);
			}
			pixels[i * 4 + 3] = 255;
		}
		written = file != NULL && stbi_write_png_to_func(write_to_file, file, 4, 4, 4, pixels, 16) != 0;
		if (file != NULL)
		{
			fclose(file);
		}
		return written;
	}
}

// A polygon of the mesh being cut (corners as vertices)
#define POLYGON_MOST 24
typedef struct
{
	wmesh_vertex_t corners[POLYGON_MOST];
	int count;
} polygon_t;

static wmesh_vertex_t between(const wmesh_vertex_t *from, const wmesh_vertex_t *to, float t)
{
	wmesh_vertex_t made = *from;
	float length;

	for (int k = 0; k < 3; k++)
	{
		made.position[k] = from->position[k] + (to->position[k] - from->position[k]) * t;
		made.normal[k] = from->normal[k] + (to->normal[k] - from->normal[k]) * t;
	}
	length = sqrtf(dot3(made.normal, made.normal));
	for (int k = 0; k < 3 && length > 1e-6f; k++)
	{
		made.normal[k] /= length;
	}
	made.uv[0] = from->uv[0] + (to->uv[0] - from->uv[0]) * t;
	made.uv[1] = from->uv[1] + (to->uv[1] - from->uv[1]) * t;
	return made;
}

// A polygon cut by a plane (the points whose distance along axis from
// origin is place) into the part below and the part above
static void split_polygon(const polygon_t *polygon, const float origin[3], const float axis[3], float place, polygon_t *below, polygon_t *above)
{
	below->count = 0;
	above->count = 0;
	for (int k = 0; k < polygon->count; k++)
	{
		const wmesh_vertex_t *here = &polygon->corners[k];
		const wmesh_vertex_t *next = &polygon->corners[(k + 1) % polygon->count];
		float offset_here[3] = { here->position[0] - origin[0], here->position[1] - origin[1], here->position[2] - origin[2] };
		float offset_next[3] = { next->position[0] - origin[0], next->position[1] - origin[1], next->position[2] - origin[2] };
		float side_here = dot3(offset_here, axis) - place;
		float side_next = dot3(offset_next, axis) - place;

		if (side_here <= 0.0f && below->count < POLYGON_MOST)
		{
			below->corners[below->count++] = *here;
		}
		if (side_here >= 0.0f && above->count < POLYGON_MOST)
		{
			above->corners[above->count++] = *here;
		}
		if ((side_here < 0.0f && side_next > 0.0f) || (side_here > 0.0f && side_next < 0.0f))
		{
			wmesh_vertex_t cut = between(here, next, side_here / (side_here - side_next));

			if (below->count < POLYGON_MOST)
			{
				below->corners[below->count++] = cut;
			}
			if (above->count < POLYGON_MOST)
			{
				above->corners[above->count++] = cut;
			}
		}
	}
}

bool house_write_wreck(const char *path, const house_mesh_t *mesh, const char *data_directory)
{
	static piece_t pieces[WRECK_PIECES_MAX_WRITTEN];
	int *part_pieces = calloc(mesh->part_count + 1, sizeof(int));
	uint32_t *vertex_pieces = malloc(mesh->vertex_count * sizeof(uint32_t));
	uint32_t *vertex_part_sizes = malloc(mesh->vertex_count * sizeof(uint32_t));
	uint32_t *parents = malloc(mesh->vertex_count * sizeof(uint32_t));
	float (*sums)[4] = calloc(mesh->vertex_count, sizeof(float) * 4);
	uint32_t *root_pieces = malloc(mesh->vertex_count * sizeof(uint32_t));
	int *first_copy = malloc(mesh->vertex_count * sizeof(int));
	wmesh_vertex_t *vertices = NULL;
	bool *drawn = NULL;
	int (*part_tiles)[2] = NULL;
	int *vertex_tile_parts = NULL;
	size_t vertex_capacity = 0;
	size_t index_capacity = 0;
	int first_brick = 0;
	int *next_copy = NULL;
	uint32_t *indices = NULL;
	size_t index_total = 0;
	size_t vertex_count = 0;
	size_t written_indices = 0;
	int material_list[MATERIALS_MAX];
	uint32_t material_index_counts[MATERIALS_MAX];
	char material_pictures[MATERIALS_MAX][PICTURE_NAME] = { { 0 } };
	int material_count = 0;
	int piece_count;
	int link_count = 0;
	char mesh_path[1024];
	FILE *file;
	bool written = part_pieces != NULL && vertex_pieces != NULL && vertex_part_sizes != NULL && parents != NULL && sums != NULL
		&& root_pieces != NULL && first_copy != NULL;

	if (!written)
	{
		goto done;
	}
	drawn = calloc(mesh->vertex_count, sizeof(bool));
	if (drawn == NULL)
	{
		written = false;
		goto done;
	}
	for (int m = 0; m < mesh->material_count; m++)
	{
		const house_material_t *material = &mesh->materials[m];

		for (size_t i = material->first_index; i < material->first_index + material->own_index_count && (material->flags & 512u) == 0; i++)
		{
			drawn[mesh->indices[i]] = true;
		}
	}
	part_tiles = calloc(mesh->part_count + 1, sizeof(int) * 2);
	vertex_tile_parts = malloc(mesh->vertex_count * sizeof(int));
	if (part_tiles == NULL || vertex_tile_parts == NULL)
	{
		written = false;
		goto done;
	}
	piece_count = make_pieces(mesh, drawn, pieces, part_pieces, part_tiles);
	if (piece_count == 0)
	{
		fprintf(stderr, "house_write_wreck: no parts to make pieces of\n");
		written = false;
		goto done;
	}
	{
		int wooden = piece_count;

		piece_count = add_bricks(mesh, drawn, pieces, piece_count);
		first_brick = wooden;
		piece_count = add_footing(pieces, piece_count, wooden);
	}

	// The .wreck: the pieces, the links between those that touch
	file = fopen(path, "w");
	if (file == NULL)
	{
		fprintf(stderr, "house_write_wreck: cannot write %s\n", path);
		written = false;
		goto done;
	}
	fprintf(file, "; A house as a wreck (tools/potop_house --wreck): its logs, beams, boards and roof\n"
		"; slopes, blocks of stone under its lowest logs; the links where they touch\n\n[pieces]\n");
	for (int p = 0; p < piece_count; p++)
	{
		const piece_t *piece = &pieces[p];
		float turn[4];

		turn_of(piece->axes, turn);
		if (piece->log)
		{
			fprintf(file, "log = %s, %.4f %.4f %.4f, %.5f %.5f %.5f %.5f, %.4f %.4f\n", material_names[piece->material], (double)piece->center[0],
				(double)piece->center[1], (double)piece->center[2], (double)turn[0], (double)turn[1], (double)turn[2], (double)turn[3],
				(double)piece->half[1], (double)piece->half[0]);
		}
		else
		{
			fprintf(file, "box = %s, %.4f %.4f %.4f, %.5f %.5f %.5f %.5f, %.4f %.4f %.4f\n", material_names[piece->material], (double)piece->center[0],
				(double)piece->center[1], (double)piece->center[2], (double)turn[0], (double)turn[1], (double)turn[2], (double)turn[3],
				(double)piece->half[0], (double)piece->half[1], (double)piece->half[2]);
		}
	}
	fprintf(file, "\n[links]\n");
	for (int a = 0; a < piece_count; a++)
	{
		const piece_t *first = &pieces[a];
		const float up[3] = { 0.0f, 1.0f, 0.0f };
		float foot = first->center[1] - reach_along(first, up);

		for (int b = a + 1; b < piece_count; b++)
		{
			const piece_t *second = &pieces[b];
			float on_first[3];
			float on_second[3];
			const char *type;

			if (!boxes_touch(first, second, TOUCH_METERS))
			{
				continue;
			}
			if (first->material == 1 && second->material == 1 && first->structure != second->structure)
			{
				continue;
			}
			// (stone and wood only where the wood lies on the stone of the
			// footing: it carries the logs; the chimney stands on its own)
			if (first->material != second->material)
			{
				const piece_t *stone = first->material == 1 ? first : second;
				const piece_t *wood = first->material == 1 ? second : first;

				if (stone->structure != 0 || wood->center[1] - reach_along(wood, up) < stone->center[1] + reach_along(stone, up) - 0.06f)
				{
					continue;
				}
			}
			type = first->material == 1 || second->material == 1 ? "mortar" : (first->log && second->log ? "notch" : "nails");
			// Two long pieces lying along each other (a log on the log under
			// it, a block under a log): a link every meter of where they
			// meet, not one in the middle (one would leave the rest of
			// their lengths to bend over it); else one where they meet
			if (fabsf(dot3(first->axes[0], second->axes[0])) > 0.95f && fminf(first->half[0], second->half[0]) > 0.6f)
			{
				float offset[3] = { second->center[0] - first->center[0], second->center[1] - first->center[1], second->center[2] - first->center[2] };
				float shift = dot3(offset, first->axes[0]);
				float low = fmaxf(-first->half[0], shift - second->half[0]);
				float high = fminf(first->half[0], shift + second->half[0]);
				int points = (int)fmaxf(1.0f, ceilf((high - low) / 1.0f));

				for (int k = 0; k < points; k++)
				{
					float along = low + (high - low) * ((float)k + 0.5f) / (float)points;
					float point[3];

					for (int c = 0; c < 3; c++)
					{
						point[c] = first->center[c] + first->axes[0][c] * along;
					}
					nearest_on_piece(second, point, on_second);
					nearest_on_piece(first, on_second, on_first);
					fprintf(file, "link = %d, %d, %s, %.4f %.4f %.4f\n", a, b, type, (double)(0.5f * (on_first[0] + on_second[0])),
						(double)(0.5f * (on_first[1] + on_second[1])), (double)(0.5f * (on_first[2] + on_second[2])));
					link_count++;
				}
				continue;
			}
			nearest_on_piece(first, second->center, on_first);
			nearest_on_piece(second, on_first, on_second);
			fprintf(file, "link = %d, %d, %s, %.4f %.4f %.4f\n", a, b, type, (double)(0.5f * (on_first[0] + on_second[0])),
				(double)(0.5f * (on_first[1] + on_second[1])), (double)(0.5f * (on_first[2] + on_second[2])));
			link_count++;
		}
		if (foot <= GROUND_METERS)
		{
			fprintf(file, "link = %d, -1, foundation, %.4f %.4f %.4f\n", a, (double)first->center[0], (double)foot, (double)first->center[2]);
			link_count++;
		}
	}
	fclose(file);
	printf("Wrote %s: %d pieces, %d links\n", path, piece_count, link_count);

	// Each vertex's piece: that of the smallest part that made it and is a
	// piece (a little part inside a log's, its ring of iron, goes with the
	// log)
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		vertex_pieces[v] = PIECE_NONE;
		vertex_part_sizes[v] = 0xffffffffu;
		parents[v] = (uint32_t)v;
		root_pieces[v] = PIECE_NONE;
		first_copy[v] = -1;
		vertex_tile_parts[v] = -1;
	}
	for (size_t p = 0; p < mesh->part_count; p++)
	{
		const house_part_t *part = &mesh->parts[p];
		uint32_t size = part->vertex_end - part->first_vertex;

		if (part_pieces[p] < 0)
		{
			continue;
		}
		for (uint32_t v = part->first_vertex; v < part->vertex_end && v < mesh->vertex_count; v++)
		{
			if (size < vertex_part_sizes[v])
			{
				vertex_part_sizes[v] = size;
				vertex_pieces[v] = (uint32_t)part_pieces[p];
				vertex_tile_parts[v] = part_tiles[p][0] > 0 ? (int)p : -1;
			}
		}
	}
	// The materials drawn (not the collision shell), their own triangles;
	// the stone's vertices stay; the rest by their connected bits
	for (int m = 0; m < mesh->material_count && material_count < MATERIALS_MAX; m++)
	{
		const house_material_t *material = &mesh->materials[m];

		if (material->own_index_count == 0 || (material->flags & 512u) != 0)
		{
			continue;
		}
		material_list[material_count++] = m;
		index_total += material->own_index_count;
		for (size_t i = material->first_index; i + 2 < material->first_index + material->own_index_count; i += 3)
		{
			uint32_t a = find_root(parents, mesh->indices[i]);

			for (int c = 1; c < 3; c++)
			{
				uint32_t other = find_root(parents, mesh->indices[i + (size_t)c]);

				if (other != a)
				{
					parents[other] = a;
				}
			}
			if (still_material(m))
			{
				for (int c = 0; c < 3; c++)
				{
					vertex_pieces[mesh->indices[i + (size_t)c]] = PIECE_STILL;
				}
			}
		}
	}
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		float *sum = sums[find_root(parents, (uint32_t)v)];

		sum[0] += mesh->vertices[v].position[0];
		sum[1] += mesh->vertices[v].position[1];
		sum[2] += mesh->vertices[v].position[2];
		sum[3] += 1.0f;
	}
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		uint32_t root;

		if (vertex_pieces[v] != PIECE_NONE)
		{
			continue;
		}
		root = find_root(parents, (uint32_t)v);
		if (root_pieces[root] == PIECE_NONE)
		{
			float middle[3] = { sums[root][0] / sums[root][3], sums[root][1] / sums[root][3], sums[root][2] / sums[root][3] };
			float nearest = 1e30f;

			for (int p = 0; p < piece_count; p++)
			{
				float apart = distance_to_piece(&pieces[p], middle);

				if (apart < nearest)
				{
					nearest = apart;
					root_pieces[root] = (uint32_t)p;
				}
			}
		}
		vertex_pieces[v] = root_pieces[root];
	}

	// The stone's vertices with the brick they are in (nearest, within a
	// little); those far from any stay
	for (size_t v = 0; v < mesh->vertex_count && first_brick < piece_count; v++)
	{
		float nearest = 0.25f;

		if (vertex_pieces[v] != PIECE_STILL)
		{
			continue;
		}
		for (int p = first_brick; p < piece_count; p++)
		{
			float apart = distance_to_piece(&pieces[p], mesh->vertices[v].position);

			if (apart < nearest)
			{
				nearest = apart;
				vertex_pieces[v] = (uint32_t)p;
			}
		}
	}
	// The triangles, each with corners of its own piece
	vertex_capacity = mesh->vertex_count + index_total;
	index_capacity = index_total;
	vertices = calloc(vertex_capacity, sizeof(wmesh_vertex_t));
	next_copy = malloc(vertex_capacity * sizeof(int));
	indices = malloc(index_capacity * sizeof(uint32_t));
	if (vertices == NULL || next_copy == NULL || indices == NULL)
	{
		written = false;
		goto done;
	}
	for (int k = 0; k < material_count; k++)
	{
		const house_material_t *material = &mesh->materials[material_list[k]];

		material_index_counts[k] = 0;
		for (size_t i = material->first_index; i + 2 < material->first_index + material->own_index_count; i += 3)
		{
			const uint32_t *corner = &mesh->indices[i];
			uint32_t piece = vertex_pieces[corner[0]];

			// A roof's slope in panels: the triangle cut along their edges,
			// each bit with the panel it is on
			if (vertex_tile_parts[corner[0]] >= 0)
			{
				int tiled = vertex_tile_parts[corner[0]];
				const house_part_t *part = &mesh->parts[tiled];
				static polygon_t bits[512];
				static polygon_t cut[512];
				int bit_count = 1;

				bits[0].count = 3;
				for (int c = 0; c < 3; c++)
				{
					wmesh_vertex_t *corner_vertex = &bits[0].corners[c];

					memcpy(corner_vertex->position, mesh->vertices[corner[c]].position, sizeof(float) * 3);
					memcpy(corner_vertex->normal, mesh->vertices[corner[c]].normal, sizeof(float) * 3);
					memcpy(corner_vertex->uv, mesh->vertices[corner[c]].uv, sizeof(float) * 2);
					corner_vertex->partner = PIECE_NONE;
				}
				for (int a = 0; a < 2; a++)
				{
					for (int line = 1; line < part_tiles[tiled][a]; line++)
					{
						float place = -part->half[a] + 2.0f * part->half[a] * (float)line / (float)part_tiles[tiled][a];
						int cut_count = 0;

						for (int b = 0; b < bit_count && cut_count + 2 <= 512; b++)
						{
							polygon_t below;
							polygon_t above;

							split_polygon(&bits[b], part->center, part->axes[a], place, &below, &above);
							if (below.count >= 3)
							{
								cut[cut_count++] = below;
							}
							if (above.count >= 3)
							{
								cut[cut_count++] = above;
							}
						}
						memcpy(bits, cut, sizeof(polygon_t) * (size_t)cut_count);
						bit_count = cut_count;
					}
				}
				for (int b = 0; b < bit_count; b++)
				{
					float middle[3] = { 0.0f, 0.0f, 0.0f };
					int tile[2];
					uint32_t first = (uint32_t)vertex_count;

					for (int c = 0; c < bits[b].count; c++)
					{
						for (int a = 0; a < 3; a++)
						{
							middle[a] += (bits[b].corners[c].position[a] - part->center[a]) / (float)bits[b].count;
						}
					}
					for (int a = 0; a < 2; a++)
					{
						float along = (dot3(middle, part->axes[a]) + part->half[a]) / (2.0f * part->half[a]);

						tile[a] = (int)fminf(fmaxf(along * (float)part_tiles[tiled][a], 0.0f), (float)(part_tiles[tiled][a] - 1));
					}
					if (vertex_count + (size_t)bits[b].count > vertex_capacity || written_indices + 3 * (size_t)bits[b].count > index_capacity)
					{
						size_t grown_vertices = vertex_capacity * 2 + 64;
						size_t grown_indices = index_capacity * 2 + 64;
						wmesh_vertex_t *more_vertices = realloc(vertices, grown_vertices * sizeof(wmesh_vertex_t));
						int *more_copies = more_vertices != NULL ? realloc(next_copy, grown_vertices * sizeof(int)) : NULL;
						uint32_t *more_indices = more_copies != NULL ? realloc(indices, grown_indices * sizeof(uint32_t)) : NULL;

						vertices = more_vertices != NULL ? more_vertices : vertices;
						next_copy = more_copies != NULL ? more_copies : next_copy;
						indices = more_indices != NULL ? more_indices : indices;
						if (more_indices == NULL)
						{
							written = false;
							goto done;
						}
						vertex_capacity = grown_vertices;
						index_capacity = grown_indices;
					}
					for (int c = 0; c < bits[b].count; c++)
					{
						vertices[vertex_count] = bits[b].corners[c];
						vertices[vertex_count].piece = (uint32_t)(part_pieces[tiled] + tile[1] * part_tiles[tiled][0] + tile[0]);
						vertex_count++;
					}
					for (int c = 1; c + 1 < bits[b].count; c++)
					{
						indices[written_indices++] = first;
						indices[written_indices++] = first + (uint32_t)c;
						indices[written_indices++] = first + (uint32_t)c + 1;
						material_index_counts[k] += 3;
					}
				}
				continue;
			}
			if (vertex_count + 3 > vertex_capacity || written_indices + 3 > index_capacity)
			{
				size_t grown_vertices = vertex_capacity * 2 + 64;
				size_t grown_indices = index_capacity * 2 + 64;
				wmesh_vertex_t *more_vertices = realloc(vertices, grown_vertices * sizeof(wmesh_vertex_t));
				int *more_copies = more_vertices != NULL ? realloc(next_copy, grown_vertices * sizeof(int)) : NULL;
				uint32_t *more_indices = more_copies != NULL ? realloc(indices, grown_indices * sizeof(uint32_t)) : NULL;

				vertices = more_vertices != NULL ? more_vertices : vertices;
				next_copy = more_copies != NULL ? more_copies : next_copy;
				indices = more_indices != NULL ? more_indices : indices;
				if (more_indices == NULL)
				{
					written = false;
					goto done;
				}
				vertex_capacity = grown_vertices;
				index_capacity = grown_indices;
			}
			for (int c = 0; c < 3; c++)
			{
				uint32_t v = corner[c];
				int copy = first_copy[v];

				while (copy >= 0 && vertices[copy].piece != piece)
				{
					copy = next_copy[copy];
				}
				if (copy < 0)
				{
					copy = (int)vertex_count++;
					memcpy(vertices[copy].position, mesh->vertices[v].position, sizeof(float) * 3);
					memcpy(vertices[copy].normal, mesh->vertices[v].normal, sizeof(float) * 3);
					memcpy(vertices[copy].uv, mesh->vertices[v].uv, sizeof(float) * 2);
					vertices[copy].piece = piece;
					vertices[copy].partner = PIECE_NONE;
					next_copy[copy] = first_copy[v];
					first_copy[v] = copy;
				}
				indices[written_indices++] = (uint32_t)copy;
			}
			material_index_counts[k] += 3;
		}
		if (!material_picture(material, data_directory, path, material_pictures[k]))
		{
			fprintf(stderr, "house_write_wreck: no picture for %s\n", material->name);
			written = false;
			goto done;
		}
	}

	// Each block of stone drawn whole too (its six sides, a little inside the
	// stone's own faces, of the footing's picture), each side only once the
	// block has parted from the one on that side (if any): a brick that
	// falls out is a brick, not a shell of the wall's face
	{
		int stone_material = -1;

		for (int k = 0; k < material_count; k++)
		{
			if (material_list[k] == HOUSE_MATERIAL_FOOTING || (stone_material < 0 && still_material(material_list[k])))
			{
				stone_material = k;
			}
		}
		if (stone_material >= 0 && first_brick < piece_count)
		{
			size_t extra_vertices = (size_t)(piece_count - first_brick) * 24;
			size_t extra_indices = (size_t)(piece_count - first_brick) * 36;
			wmesh_vertex_t *grown = realloc(vertices, (vertex_count + extra_vertices) * sizeof(wmesh_vertex_t));
			uint32_t *grown_indices = realloc(indices, (written_indices + extra_indices) * sizeof(uint32_t));
			size_t insert_at = 0;
			size_t added = 0;

			if (grown != NULL)
			{
				vertices = grown;
			}
			if (grown_indices != NULL)
			{
				indices = grown_indices;
			}
			if (grown == NULL || grown_indices == NULL)
			{
				written = false;
				goto done;
			}
			for (int k = 0; k <= stone_material; k++)
			{
				insert_at += material_index_counts[k];
			}
			memmove(indices + insert_at + extra_indices, indices + insert_at, sizeof(uint32_t) * (written_indices - insert_at));
			for (int b = first_brick; b < piece_count; b++)
			{
				const piece_t *brick = &pieces[b];

				for (int axis = 0; axis < 3; axis++)
				{
					for (int sign = -1; sign <= 1; sign += 2)
					{
						// (the neighbour on this side: a block touching it,
						// its middle that way)
						uint32_t partner = PIECE_NONE;
						int u_axis = (axis + 1) % 3;
						int v_axis = (axis + 2) % 3;
						uint32_t first = (uint32_t)vertex_count;

						for (int o = first_brick; o < piece_count && partner == PIECE_NONE; o++)
						{
							float apart[3] = { pieces[o].center[0] - brick->center[0], pieces[o].center[1] - brick->center[1],
								pieces[o].center[2] - brick->center[2] };

							if (o != b && dot3(apart, brick->axes[axis]) * (float)sign > brick->half[axis] * 0.5f
								&& boxes_touch(brick, &pieces[o], TOUCH_METERS))
							{
								partner = (uint32_t)o;
							}
						}
						for (int corner = 0; corner < 4; corner++)
						{
							wmesh_vertex_t *vertex = &vertices[vertex_count++];
							float u = (corner == 1 || corner == 2) ? 1.0f : -1.0f;
							float v = corner >= 2 ? 1.0f : -1.0f;
							float inset[3];

							// (u, v the right way round to face outwards)
							if (sign < 0)
							{
								u = -u;
							}
							for (int a = 0; a < 3; a++)
							{
								inset[a] = fmaxf(brick->half[a] - 0.03f, 0.01f);
							}
							for (int c = 0; c < 3; c++)
							{
								vertex->position[c] = brick->center[c] + brick->axes[axis][c] * inset[axis] * (float)sign
									+ brick->axes[u_axis][c] * inset[u_axis] * u + brick->axes[v_axis][c] * inset[v_axis] * v;
								vertex->normal[c] = brick->axes[axis][c] * (float)sign;
							}
							vertex->uv[0] = dot3(vertex->position, brick->axes[u_axis]);
							vertex->uv[1] = dot3(vertex->position, brick->axes[v_axis]);
							vertex->piece = (uint32_t)b;
							vertex->partner = partner;
						}
						indices[insert_at + added++] = first;
						indices[insert_at + added++] = first + 1;
						indices[insert_at + added++] = first + 2;
						indices[insert_at + added++] = first;
						indices[insert_at + added++] = first + 2;
						indices[insert_at + added++] = first + 3;
					}
				}
			}
			material_index_counts[stone_material] += (uint32_t)extra_indices;
			written_indices += extra_indices;
		}
	}
	// A roof's panels' edges (as thick as the slope, of the roof's boards'
	// picture), each drawn only once the panel has parted from the one on
	// that side: a panel torn off has a thickness. (The slope's own edges
	// are the slab's.)
	{
		int edge_material = -1;
		size_t edges = 0;

		for (int k = 0; k < material_count; k++)
		{
			if (material_list[k] == HOUSE_MATERIAL_ROOF_TIMBER || (edge_material < 0 && material_list[k] == HOUSE_MATERIAL_ROOF))
			{
				edge_material = k;
			}
		}
		for (size_t p = 0; p < mesh->part_count; p++)
		{
			edges += (size_t)(part_tiles[p][0] * part_tiles[p][1] * 4);
		}
		if (edge_material >= 0 && edges > 0)
		{
			wmesh_vertex_t *grown = realloc(vertices, (vertex_count + edges * 4) * sizeof(wmesh_vertex_t));
			uint32_t *grown_indices = realloc(indices, (written_indices + edges * 6) * sizeof(uint32_t));
			size_t insert_at = 0;
			size_t added = 0;

			if (grown != NULL)
			{
				vertices = grown;
			}
			if (grown_indices != NULL)
			{
				indices = grown_indices;
			}
			if (grown == NULL || grown_indices == NULL)
			{
				written = false;
				goto done;
			}
			for (int k = 0; k <= edge_material; k++)
			{
				insert_at += material_index_counts[k];
			}
			memmove(indices + insert_at + edges * 6, indices + insert_at, sizeof(uint32_t) * (written_indices - insert_at));
			for (size_t p = 0; p < mesh->part_count; p++)
			{
				const house_part_t *part = &mesh->parts[p];
				int tiles[2] = { part_tiles[p][0], part_tiles[p][1] };

				for (int j = 0; j < tiles[1]; j++)
				{
					for (int i = 0; i < tiles[0]; i++)
					{
						uint32_t panel = (uint32_t)(part_pieces[p] + j * tiles[0] + i);
						float half[2] = { part->half[0] / (float)tiles[0], part->half[1] / (float)tiles[1] };
						float middle[3];

						for (int c = 0; c < 3; c++)
						{
							middle[c] = part->center[c] + part->axes[0][c] * (-part->half[0] + half[0] * (float)(2 * i + 1))
								+ part->axes[1][c] * (-part->half[1] + half[1] * (float)(2 * j + 1));
						}
						for (int a = 0; a < 2; a++)
						{
							for (int sign = -1; sign <= 1; sign += 2)
							{
								int other = 1 - a;
								int neighbour_i = i + (a == 0 ? sign : 0);
								int neighbour_j = j + (a == 1 ? sign : 0);
								uint32_t first = (uint32_t)vertex_count;
								uint32_t partner;

								// (no edge where the slope ends: the slab has its own)
								if (neighbour_i < 0 || neighbour_i >= tiles[0] || neighbour_j < 0 || neighbour_j >= tiles[1])
								{
									for (int c = 0; c < 6; c++)
									{
										indices[insert_at + added++] = 0;
									}
									continue;
								}
								partner = (uint32_t)(part_pieces[p] + neighbour_j * tiles[0] + neighbour_i);
								for (int corner = 0; corner < 4; corner++)
								{
									wmesh_vertex_t *vertex = &vertices[vertex_count++];
									float along = (corner == 1 || corner == 2) ? 1.0f : -1.0f;
									float up = corner >= 2 ? 1.0f : -1.0f;

									// (round the edge's outward normal: the same
									// way round both signs)
									if ((sign < 0) != (a == 1))
									{
										along = -along;
									}
									for (int c = 0; c < 3; c++)
									{
										vertex->position[c] = middle[c] + part->axes[a][c] * half[a] * (float)sign + part->axes[other][c] * half[other] * along
											+ part->axes[2][c] * part->half[2] * up;
										vertex->normal[c] = part->axes[a][c] * (float)sign;
									}
									vertex->uv[0] = dot3(vertex->position, part->axes[other]);
									vertex->uv[1] = dot3(vertex->position, part->axes[2]) * 4.0f;
									vertex->piece = panel;
									vertex->partner = partner;
								}
								indices[insert_at + added++] = first;
								indices[insert_at + added++] = first + 1;
								indices[insert_at + added++] = first + 2;
								indices[insert_at + added++] = first;
								indices[insert_at + added++] = first + 2;
								indices[insert_at + added++] = first + 3;
							}
						}
					}
				}
			}
			material_index_counts[edge_material] += (uint32_t)(edges * 6);
			written_indices += edges * 6;
		}
	}
	// The .wmesh
	beside(path, ".wmesh", mesh_path, sizeof(mesh_path));
	file = fopen(mesh_path, "wb");
	if (file == NULL)
	{
		fprintf(stderr, "house_write_wreck: cannot write %s\n", mesh_path);
		written = false;
		goto done;
	}
	{
		uint32_t header[3] = { 3, (uint32_t)vertex_count, (uint32_t)material_count };

		written = fwrite("WMSH", 1, 4, file) == 4 && fwrite(header, sizeof(uint32_t), 3, file) == 3;
		for (int k = 0; k < material_count && written; k++)
		{
			written = fwrite(&material_index_counts[k], sizeof(uint32_t), 1, file) == 1 && fwrite(material_pictures[k], 1, PICTURE_NAME, file) == PICTURE_NAME;
		}
		written = written && fwrite(vertices, sizeof(wmesh_vertex_t), vertex_count, file) == vertex_count
			&& fwrite(indices, sizeof(uint32_t), written_indices, file) == written_indices;
	}
	fclose(file);
	if (written)
	{
		printf("Wrote %s: %zu vertices, %zu triangles in %d materials (and their pictures)\n", mesh_path, vertex_count, written_indices / 3, material_count);
	}
done:
	free(part_tiles);
	free(vertex_tile_parts);
	free(drawn);
	free(part_pieces);
	free(vertex_pieces);
	free(vertex_part_sizes);
	free(parents);
	free(sums);
	free(root_pieces);
	free(first_copy);
	free(vertices);
	free(next_copy);
	free(indices);
	return written;
}
