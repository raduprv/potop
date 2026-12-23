// A crag of hard stone broken along its joints: see rock_crag.h

#include <stdlib.h>
#include <string.h>

#include "rock_crag.h"
#include "rock_noise.h"

#define DEGREES 0.017453293f
#define FAR_OFF 1e6f
#define MOST_BLOCKS 8192

void rock_crag_defaults(rock_crag_t *plan)
{
	memset(plan, 0, sizeof(*plan));
	plan->size[0] = plan->size[1] = plan->size[2] = 1.5f;
	plan->sink = 0.4f;
	plan->block[0] = plan->block[1] = plan->block[2] = 0.8f;
	plan->skew = 16.0f;
	plan->ragged = 0.3f;
	plan->cuts = 1;
	plan->cracks = 0.4f;
	plan->worn = 0.03f;
	plan->seed = 1u;
}

static void unit(float v[3])
{
	float length = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) + 1e-12f;

	for (int k = 0; k < 3; k++)
	{
		v[k] /= length;
	}
}

static float dot(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

// The families' normals: square to each other, turned together, each then a
// little its own way
static void find_families(crag_t *crag)
{
	const rock_crag_t *plan = &crag->plan;
	float yaw = plan->lean[0] * DEGREES, pitch = plan->lean[1] * DEGREES, roll = plan->lean[2] * DEGREES;

	for (int f = 0; f < 3; f++)
	{
		float v[3] = { f == 0 ? 1.0f : 0.0f, f == 1 ? 1.0f : 0.0f, f == 2 ? 1.0f : 0.0f };
		float turned[3];

		for (int k = 0; k < 3; k++)
		{
			v[k] += k == f ? 0.0f : tanf(plan->skew * DEGREES) * random_signed(plan->seed, 10u + (uint32_t)(f * 3 + k));
		}
		turned[0] = v[0] * cosf(roll) - v[1] * sinf(roll);
		turned[1] = v[0] * sinf(roll) + v[1] * cosf(roll);
		turned[2] = v[2];
		v[0] = turned[0];
		v[1] = turned[1] * cosf(pitch) - turned[2] * sinf(pitch);
		v[2] = turned[1] * sinf(pitch) + turned[2] * cosf(pitch);
		crag->normals[f][0] = v[0] * cosf(yaw) + v[2] * sinf(yaw);
		crag->normals[f][1] = v[1];
		crag->normals[f][2] = -v[0] * sinf(yaw) + v[2] * cosf(yaw);
		unit(crag->normals[f]);
	}
	// (its inverse: the cross products over the determinant)
	{
		float across[3][3];
		float whole;

		cross(crag->normals[1], crag->normals[2], across[0]);
		cross(crag->normals[2], crag->normals[0], across[1]);
		cross(crag->normals[0], crag->normals[1], across[2]);
		whole = dot(crag->normals[0], across[0]);
		for (int f = 0; f < 3; f++)
		{
			for (int k = 0; k < 3; k++)
			{
				crag->back[f][k] = across[f][k] / whole;
			}
		}
	}
}

// The cells from and to (each family's) are one block, or are split in two
static void split(crag_t *crag, const int from[3], const int to[3], uint16_t *number)
{
	const rock_crag_t *plan = &crag->plan;
	uint32_t which = hash((uint32_t)(from[0] + 64 * to[0]), (uint32_t)(from[1] + 64 * to[1]), (uint32_t)(from[2] + 64 * to[2]), plan->seed);
	int axis = -1;
	float most = 0.75f + 0.95f * random_of(which, 1u);

	for (int f = 0; f < 3; f++)
	{
		float size = (crag->planes[f][to[f]] - crag->planes[f][from[f]]) / plan->block[f];

		if (to[f] - from[f] > 1 && size > most)
		{
			most = size;
			axis = f;
		}
	}
	if (axis >= 0)
	{
		int cells = to[axis] - from[axis];
		int at = from[axis] + 1 + (int)(random_of(which, 2u) * 0.999f * (float)(cells - 1));
		int first_to[3] = { to[0], to[1], to[2] };
		int second_from[3] = { from[0], from[1], from[2] };

		first_to[axis] = at;
		second_from[axis] = at;
		split(crag, from, first_to, number);
		split(crag, second_from, to, number);
		return;
	}
	(*number)++;
	// Is it still there: its middle in the crag's shape, more or less
	{
		float along[3];
		float middle[3] = { 0.0f, 0.0f, 0.0f };
		float x, z, height, out;

		for (int f = 0; f < 3; f++)
		{
			along[f] = 0.5f * (crag->planes[f][from[f]] + crag->planes[f][to[f]]);
			for (int k = 0; k < 3; k++)
			{
				middle[k] += along[f] * crag->back[f][k];
			}
		}
		height = fmaxf(middle[1], 0.0f) / plan->size[1];
		x = (middle[0] - plan->peak[0] * height) / plan->size[0];
		z = (middle[2] - plan->peak[1] * height) / plan->size[2];
		out = powf(fabsf(x), 2.4f) + powf(fabsf(z), 2.4f) + powf(height, 1.7f) + plan->ragged * (random_signed(which, 3u) + 0.35f);
		if (out > 0.85f || middle[1] < -plan->sink)
		{
			return;
		}
	}
	// Corners of its own broken off, at a slant to every joint
	for (int c = 0; c < 2 && *number < MOST_BLOCKS; c++)
	{
		float *corner = crag->corners[*number][c];
		float reach = 0.0f;
		float middle = 0.0f;
		float length = 0.0f;

		if (random_of(which, 20u + (uint32_t)c) > (c == 0 ? 0.75f : 0.40f))
		{
			continue;
		}
		for (int f = 0; f < 3; f++)
		{
			float low = crag->planes[f][from[f]], high = crag->planes[f][to[f]];
			float share = 0.15f + random_of(which, 30u + (uint32_t)(c * 3 + f));

			// (sooner off its top than its foot)
			corner[f] = share * (random_of(which, 40u + (uint32_t)(c * 3 + f)) < (f == 1 ? 0.8f : 0.5f) ? 1.0f : -1.0f);
			length += corner[f] * corner[f];
			middle += corner[f] * 0.5f * (low + high);
			reach += fabsf(corner[f]) * 0.5f * (high - low);
		}
		length = sqrtf(length);
		corner[3] = (middle + reach * (0.42f + 0.40f * random_of(which, 50u + (uint32_t)c))) / length;
		for (int f = 0; f < 3; f++)
		{
			corner[f] /= length;
		}
	}
	for (int k = from[2]; k < to[2]; k++)
	{
		for (int j = from[1]; j < to[1]; j++)
		{
			for (int i = from[0]; i < to[0]; i++)
			{
				crag->blocks[i + CRAG_MAX_PLANES * (j + CRAG_MAX_PLANES * k)] = *number;
			}
		}
	}
}

static uint16_t block_at(const crag_t *crag, const int cell[3])
{
	for (int f = 0; f < 3; f++)
	{
		if (cell[f] < 0 || cell[f] >= crag->plane_counts[f] - 1)
		{
			return 0;
		}
	}
	return crag->blocks[cell[0] + CRAG_MAX_PLANES * (cell[1] + CRAG_MAX_PLANES * cell[2])];
}

// Whatever is not joined, face to face, to the most of it is gone too
static bool drop_loose(crag_t *crag)
{
	const int cells = CRAG_MAX_PLANES * CRAG_MAX_PLANES * CRAG_MAX_PLANES;
	int *piece_of = calloc((size_t)cells, sizeof(int));
	int *waiting = malloc((size_t)cells * sizeof(int));
	int pieces = 0;
	int best = 0;
	int best_size = 0;

	if (piece_of == NULL || waiting == NULL)
	{
		free(piece_of);
		free(waiting);
		return false;
	}
	for (int start = 0; start < cells; start++)
	{
		int count = 0;
		int done = 0;

		if (crag->blocks[start] == 0 || piece_of[start] != 0)
		{
			continue;
		}
		piece_of[start] = ++pieces;
		waiting[count++] = start;
		while (done < count)
		{
			int here = waiting[done++];
			int cell[3] = { here % CRAG_MAX_PLANES, here / CRAG_MAX_PLANES % CRAG_MAX_PLANES, here / (CRAG_MAX_PLANES * CRAG_MAX_PLANES) };

			for (int side = 0; side < 6; side++)
			{
				int next[3] = { cell[0], cell[1], cell[2] };
				int there;

				next[side / 2] += side % 2 == 0 ? -1 : 1;
				if (block_at(crag, next) == 0)
				{
					continue;
				}
				there = next[0] + CRAG_MAX_PLANES * (next[1] + CRAG_MAX_PLANES * next[2]);
				if (piece_of[there] == 0)
				{
					piece_of[there] = pieces;
					waiting[count++] = there;
				}
			}
		}
		if (count > best_size)
		{
			best_size = count;
			best = pieces;
		}
	}
	for (int i = 0; i < cells; i++)
	{
		crag->blocks[i] = piece_of[i] == best ? crag->blocks[i] : 0;
	}
	free(piece_of);
	free(waiting);
	return true;
}

// A block over the ground with nothing at all under it has fallen long ago;
// then whatever lay on it alone
static bool drop_hanging(crag_t *crag)
{
	uint8_t *held = calloc(65536, 1);
	bool changed = true;

	if (held == NULL)
	{
		return false;
	}
	while (changed)
	{
		changed = false;
		memset(held, 0, 65536);
		for (int pass = 0; pass < 2; pass++)
		{
			for (int k = 0; k < crag->plane_counts[2] - 1; k++)
			{
				for (int j = 0; j < crag->plane_counts[1] - 1; j++)
				{
					for (int i = 0; i < crag->plane_counts[0] - 1; i++)
					{
						uint16_t *block = &crag->blocks[i + CRAG_MAX_PLANES * (j + CRAG_MAX_PLANES * k)];
						int under[3] = { i, j - 1, k };
						uint16_t below = block_at(crag, under);
						// (its lower face's middle, how high)
						float height = 0.5f * (crag->planes[0][i] + crag->planes[0][i + 1]) * crag->back[0][1] + crag->planes[1][j] * crag->back[1][1]
							+ 0.5f * (crag->planes[2][k] + crag->planes[2][k + 1]) * crag->back[2][1];

						if (pass == 0)
						{
							held[*block] |= height < 0.05f || (below != 0 && below != *block) ? 1 : 0;
						}
						else if (*block != 0 && !held[*block])
						{
							*block = 0;
							changed = true;
						}
					}
				}
			}
		}
	}
	free(held);
	return true;
}

bool crag_create(crag_t *crag, const rock_crag_t *plan)
{
	int from[3] = { 0, 0, 0 };
	int to[3];
	uint16_t number = 0;
	float reach = sqrtf(plan->size[0] * plan->size[0] + plan->size[1] * plan->size[1] + plan->size[2] * plan->size[2]) * 1.1f + 0.3f;

	memset(crag, 0, sizeof(*crag));
	crag->plan = *plan;
	find_families(crag);
	for (int f = 0; f < 3; f++)
	{
		float at = -reach + plan->block[f] * random_of(plan->seed, 40u + (uint32_t)f);

		// (unevenly: two close together now and then)
		while (crag->plane_counts[f] < CRAG_MAX_PLANES && at < reach)
		{
			int p = crag->plane_counts[f]++;
			float share = random_of(plan->seed, 100u * (uint32_t)(f + 1) + (uint32_t)p);

			crag->planes[f][p] = at;
			crag->tilts[f][p][0] = 0.045f * random_signed(plan->seed, 500u * (uint32_t)(f + 1) + (uint32_t)p);
			crag->tilts[f][p][1] = 0.045f * random_signed(plan->seed, 550u * (uint32_t)(f + 1) + (uint32_t)p);
			at += fmaxf(plan->block[f] * (0.22f + 0.75f * share), 0.16f);
		}
		to[f] = crag->plane_counts[f] - 1;
	}
	crag->blocks = calloc((size_t)CRAG_MAX_PLANES * CRAG_MAX_PLANES * CRAG_MAX_PLANES, sizeof(uint16_t));
	crag->corners = calloc(MOST_BLOCKS, sizeof(*crag->corners));
	if (crag->blocks == NULL || crag->corners == NULL)
	{
		return false;
	}
	split(crag, from, to, &number);
	// Oblique breaks: each takes a corner off all of it, on its upper half
	for (int c = 0; c < plan->cuts; c++)
	{
		float yaw = 6.2831853f * (random_of(plan->seed, 70u) + (float)c / (float)plan->cuts + 0.15f * random_signed(plan->seed, 71u + (uint32_t)c));
		float up = 0.35f + 0.9f * random_of(plan->seed, 80u + (uint32_t)c);
		float *cut = crag->cuts[c];
		float support;

		cut[0] = cosf(yaw);
		cut[1] = up;
		cut[2] = sinf(yaw);
		unit(cut);
		support = sqrtf(cut[0] * cut[0] * plan->size[0] * plan->size[0] + cut[2] * cut[2] * plan->size[2] * plan->size[2]
			+ cut[1] * cut[1] * plan->size[1] * plan->size[1]);
		cut[3] = support * (0.66f + 0.18f * random_of(plan->seed, 90u + (uint32_t)c));
	}
	return drop_hanging(crag) && drop_loose(crag);
}

void crag_destroy(crag_t *crag)
{
	free(crag->blocks);
	free(crag->corners);
	crag->blocks = NULL;
	crag->corners = NULL;
}

// A point among the joints, and the face it is nearest
typedef struct
{
	float gap;                             // how far in the nearest opened joint (under 0: out of it, by so much)
	float distance;                        // from what is left of the blocks, their faces flat, their edges whole
	float along[3];
	int face;                              // the family that face is of; 3: a corner broken off
	int side;                              // 0: its lower one
	float next;                            // to the nearest face of another kind (FAR_OFF: none)
	uint16_t block;
	float crack;                           // to the nearest joint between two blocks that are both there
	uint32_t crack_seed;
	uint32_t plane_seed;                   // the face's joint's own
} among_t;

static float plane_place(const crag_t *crag, int family, int plane, const float along[3])
{
	const float *tilt = crag->tilts[family][plane];

	return crag->planes[family][plane] + tilt[0] * along[(family + 1) % 3] + tilt[1] * along[(family + 2) % 3];
}

// How far out over a block's own broken corners a point is (under 0: under
// both of them)
static float past_corners(const crag_t *crag, uint16_t block, const float along[3], const float uneven[2])
{
	float out = -FAR_OFF;

	for (int c = 0; c < 2 && block < MOST_BLOCKS; c++)
	{
		const float *corner = crag->corners[block][c];

		if (corner[0] != 0.0f)
		{
			out = fmaxf(out, corner[0] * along[0] + corner[1] * along[1] + corner[2] * along[2] - corner[3] + uneven[c]);
		}
	}
	return out;
}

// How far in a face of a block is, as a whole, from its joint: half of them
// not at all, else enough to be a step and not a row of teeth
static float worn_back(const crag_t *crag, uint16_t block, int face, int side)
{
	uint32_t seed = hash(block, (uint32_t)face, (uint32_t)side, crag->plan.seed);

	return face == 3 || random_of(seed, 1u) < 0.55f ? 0.0f : 0.025f + 0.030f * random_of(seed, 2u);
}

// How far in an opened joint: a gap between two blocks side by side, wide at
// the outside, closing further in. Every one round here counts, over its own
// blocks' faces and no farther: it ends at the next joint across it. The beds
// stay shut, what is over them lies on them
static float opened(const crag_t *crag, const float at[3], const uint16_t blocks[27], float gaps[3][3], float depth)
{
	static const int steps[3] = { 1, 3, 9 };
	const rock_crag_t *plan = &crag->plan;
	float uneven = 1.0f + 0.35f * noise(at[0] * 1.1f, at[1] * 1.1f, at[2] * 1.1f, plan->seed + 60u);
	// (its lips broken off)
	float lip = fmaxf(0.10f + 0.06f * noise(at[0] * 2.1f, at[1] * 2.1f, at[2] * 2.1f, plan->seed + 61u) - depth, 0.0f) * 0.55f;
	float most = -FAR_OFF;

	for (int f = 0; f < 3; f += 2)
	{
		int one = f == 0 ? 1 : 0, other = f == 2 ? 1 : 2;

		for (int s = 0; s < 3; s += 2)
		{
			if (gaps[f][s] > plan->gape * 2.0f + 0.3f)
			{
				continue;
			}
			for (int k = 0; k < 9; k++)
			{
				int here = 13 + (k % 3 - 1) * steps[one] + (k / 3 - 1) * steps[other];
				uint16_t a = blocks[here], b = blocks[here + (s - 1) * steps[f]];
				float beside = fmaxf(gaps[one][k % 3], gaps[other][k / 3]);
				uint32_t seed;
				float wide;

				if (a == 0 || b == 0 || a == b || -beside <= most)
				{
					continue;
				}
				seed = hash(a < b ? a : b, a < b ? b : a, (uint32_t)f, plan->seed + 62u);
				if (random_of(seed, 1u) > 0.72f)
				{
					continue;
				}
				wide = 0.5f * plan->gape * (0.45f + 1.1f * random_of(seed, 2u)) * uneven * (1.0f - depth / (0.30f + 0.55f * random_of(seed, 3u))) + lip;
				most = fmaxf(most, fminf(wide - gaps[f][s], -beside));
			}
		}
	}
	return most;
}

static void find_among(const crag_t *crag, const float at[3], among_t *among)
{
	int cell[3];
	float gaps[3][3];                      // into the cell before, here (0), after
	uint16_t blocks[27];
	float aways[27];                       // to each cell round here
	int faces[27];                         // the family across which
	float past[27];                        // over its block's broken corners
	float back[27];                        // over its faces, where they are worn back
	float uneven[2];
	float outside = 0.5f;
	float step_down = 0.5f;
	int nearest_cell = 13;

	for (int c = 0; c < 2; c++)
	{
		uneven[c] = 0.012f * facet_noise(at[0] * 2.3f, at[1] * 2.3f, at[2] * 2.3f, crag->plan.seed + 15u + (uint32_t)c);
	}
	for (int f = 0; f < 3; f++)
	{
		among->along[f] = dot(at, crag->normals[f]);
	}
	for (int f = 0; f < 3; f++)
	{
		int p = 0;

		while (p < crag->plane_counts[f] && plane_place(crag, f, p, among->along) < among->along[f])
		{
			p++;
		}
		cell[f] = p - 1;
		gaps[f][0] = p > 0 ? among->along[f] - plane_place(crag, f, p - 1, among->along) : FAR_OFF;
		gaps[f][1] = 0.0f;
		gaps[f][2] = p < crag->plane_counts[f] ? plane_place(crag, f, p, among->along) - among->along[f] : FAR_OFF;
	}
	for (int n = 0; n < 27; n++)
	{
		int offset[3] = { n % 3, n / 3 % 3, n / 9 };
		int next[3];

		aways[n] = 0.0f;
		faces[n] = 3;
		for (int f = 0; f < 3; f++)
		{
			next[f] = cell[f] + offset[f] - 1;
			if (gaps[f][offset[f]] > aways[n])
			{
				aways[n] = gaps[f][offset[f]];
				faces[n] = f;
			}
		}
		blocks[n] = block_at(crag, next);
		past[n] = blocks[n] != 0 ? past_corners(crag, blocks[n], among->along, uneven) : FAR_OFF;
	}
	for (int n = 0; n < 27; n++)
	{
		// (and over the faces of it that are worn back. Of every block round
		// here: with the point's own alone, the stone jumped at a joint where
		// one's face is farther back than the next one's)
		back[n] = -FAR_OFF;
		for (int f = 0; f < 3 && blocks[n] != 0; f++)
		{
			int step = f == 0 ? 1 : (f == 1 ? 3 : 9);

			for (int s = 0; s < 3 && n / step % 3 == 1; s += 2)
			{
				if (gaps[f][s] < 0.4f && blocks[n + (s - 1) * step] == 0)
				{
					float worn = worn_back(crag, blocks[n], f, s / 2);

					back[n] = fmaxf(back[n], worn - gaps[f][s]);
					// (a step down to it from a face here that is less so)
					if (n != 13 && worn > 0.0f && (blocks[13] == 0 || blocks[13 + (s - 1) * step] != 0 || worn > worn_back(crag, blocks[13], f, s / 2)))
					{
						step_down = fminf(step_down, fmaxf(aways[n], gaps[f][s] - worn));
					}
				}
			}
		}
		if (fmaxf(aways[n], fmaxf(past[n], back[n])) < outside)
		{
			outside = fmaxf(aways[n], fmaxf(past[n], back[n]));
			nearest_cell = n;
		}
	}
	among->next = FAR_OFF;
	among->crack = FAR_OFF;
	among->crack_seed = 0u;
	if (outside > 0.0f || blocks[13] == 0)
	{
		// In the open: the nearest of the blocks. (Right on a joint's plane, as
		// the mesh's corners are, it is at none from the next cell's)
		among->distance = outside;
		among->block = blocks[nearest_cell];
		among->face = past[nearest_cell] > aways[nearest_cell] ? 3 : faces[nearest_cell];
		// (it is the block's other side)
		among->side = among->face < 3 ? 1 - (nearest_cell / (among->face == 0 ? 1 : (among->face == 1 ? 3 : 9)) % 3) / 2 : 0;
	}
	else
	{
		// In a block: how far to where none is, whether a cell gone or a
		// broken corner's place
		float outs[4] = { FAR_OFF, FAR_OFF, FAR_OFF, FAR_OFF };
		int sides[4] = { 0, 0, 0, 0 };
		float notch = step_down;

		among->block = blocks[13];
		for (int n = 0; n < 27; n++)
		{
			int offset[3] = { n % 3 - 1, n / 3 % 3 - 1, n / 9 - 1 };
			int moved = abs(offset[0]) + abs(offset[1]) + abs(offset[2]);
			float out = blocks[n] == 0 ? aways[n] : fmaxf(aways[n], -past[n]);
			bool behind = false;

			if (n == 13)
			{
				// (its own: the corners here, its faces below)
				outs[3] = -past_corners(crag, blocks[n], among->along, uneven);
				continue;
			}

			// A cell across an edge or a corner: past one that is gone itself
			// it says nothing new (its face goes on over the joint, flat)
			for (int part = 1; part < 7 && moved > 1 && !behind; part++)
			{
				int through = 13 + (part & 1 ? offset[0] : 0) + (part & 2 ? 3 * offset[1] : 0) + (part & 4 ? 9 * offset[2] : 0);

				behind = through != 13 && through != n && blocks[through] == 0;
			}
			if (behind)
			{
				continue;
			}
			// (another's broken corner, or a notch between two others: no
			// face of this block's)
			if (moved > 1 || (moved == 1 && blocks[n] != 0))
			{
				notch = fminf(notch, out);
			}
			else if (out < outs[faces[n]])
			{
				outs[faces[n]] = out;
				sides[faces[n]] = faces[n] < 3 ? (offset[faces[n]] + 1) / 2 : 0;
			}
		}
		// (each face broken in its own way, then the edge between them: the
		// other way round there was a lip all along it)
		for (int f = 0; f < 4; f++)
		{
			if (outs[f] < 0.3f)
			{
				outs[f] -= worn_back(crag, among->block, f, sides[f]);
			}
		}
		among->face = 0;
		for (int f = 1; f < 4; f++)
		{
			among->face = outs[f] < outs[among->face] ? f : among->face;
		}
		among->side = sides[among->face];
		among->distance = -fminf(outs[among->face], notch);
		for (int f = 0; f < 4; f++)
		{
			among->next = f != among->face ? fminf(among->next, outs[f]) : among->next;
		}
		for (int f = 0; f < 3; f++)
		{
			for (int s = 0; s < 3; s += 2)
			{
				int n = 13 + (s - 1) * (f == 0 ? 1 : (f == 1 ? 3 : 9));

				if (blocks[n] != 0 && blocks[n] != among->block && past[n] < 0.0f && gaps[f][s] < among->crack)
				{
					among->crack = gaps[f][s];
					among->crack_seed = hash(blocks[n] < among->block ? blocks[n] : among->block, blocks[n] < among->block ? among->block : blocks[n], (uint32_t)f, crag->plan.seed);
				}
			}
		}
	}
	among->gap = crag->plan.gape > 0.0f && among->distance < 0.0f ? opened(crag, at, blocks, gaps, -among->distance) : -FAR_OFF;
	among->plane_seed = among->face == 3 ? hash(among->block, 77u, 5u, crag->plan.seed)
		: hash((uint32_t)among->face, (uint32_t)(cell[among->face] + (outside <= 0.0f && blocks[13] != 0 ? among->side : 1 - among->side)), 5u, crag->plan.seed);
}

// How deep a crack cuts, off from its middle
static float wedge(float off, float depth, float steep)
{
	return fmaxf(depth - off * steep, 0.0f);
}

// (finest over 0: for the mesh. Its blocks and their steps alone: cracks in it
// came out of the simplifying as rows of teeth. They are the textures')
static float carve(const crag_t *crag, const float at[3], float finest, among_t *among, float *fresh, float *cracked)
{
	const rock_crag_t *plan = &crag->plan;
	uint32_t seed = plan->seed;
	float distance;

	find_among(crag, at, among);
	distance = among->distance;
	*fresh = 0.0f;
	*cracked = 0.0f;
	// Its edges broken off, more here than there
	if (among->next < 0.4f && among->distance < 0.05f)
	{
		float where = 0.5f + 0.5f * noise(at[0] * 1.3f, at[1] * 1.3f, at[2] * 1.3f, seed + 7u);
		float off = plan->worn * (0.55f + 1.7f * where * where);

		distance = fmaxf(distance, (among->distance - among->next + off * 1.4142f) * 0.7071f);
	}
	for (int c = 0; c < plan->cuts; c++)
	{
		const float *cut = crag->cuts[c];
		float out = cut[0] * at[0] + cut[1] * at[1] + cut[2] * at[2] - cut[3]
			+ 0.030f * facet_noise(at[0] * 1.4f, at[1] * 1.4f, at[2] * 1.4f, seed + 20u + (uint32_t)c);

		if (out > distance)
		{
			distance = out;
			*fresh = 0.4f;
		}
	}
	if (among->gap > distance)
	{
		distance = among->gap;
		*fresh = 0.25f;
	}
	if (finest > 0.0f)
	{
		return distance;
	}
	// The joints left in it that gape, and one or two that run across a block
	// and die out
	{
		float gaping = 0.45f + 0.55f * smooth_step(-0.4f, 0.5f, noise(at[0] * 1.5f, at[1] * 1.5f, at[2] * 1.5f, seed + 5u));
		float off = fabsf(noise(at[0] * 0.55f, at[1] * 0.55f, at[2] * 0.55f, seed + 30u) + 0.08f * facet_noise(at[0] * 2.2f, at[1] * 2.2f, at[2] * 2.2f, seed + 31u)) * 1.4f;
		float open = smooth_step(0.10f, 0.40f, noise(at[0] * 0.8f, at[1] * 0.8f, at[2] * 0.8f, seed + 32u));

		if (among->crack < 0.3f && random_of(among->crack_seed, 1u) < plan->cracks)
		{
			*cracked = wedge(among->crack, 0.075f * gaping * (0.5f + 0.5f * random_of(among->crack_seed, 2u)), 4.5f);
		}
		*cracked = fmaxf(*cracked, wedge(off, 0.05f * open * gaping, 4.0f));
	}
	// Its faces: next to flat, and never out past their joint: beyond it is
	// another cell, that knows nothing of this one's cracks
	return distance + *cracked + 0.007f + 0.005f * facet_noise(at[0] * 3.1f, at[1] * 3.1f, at[2] * 3.1f, seed + 40u) + 0.002f * facet_noise(at[0] * 11.0f, at[1] * 11.0f, at[2] * 11.0f, seed + 41u);
}

float crag_distance(const crag_t *crag, const float at[3], float finest)
{
	among_t among;
	float fresh;
	float cracked;

	return carve(crag, at, finest, &among, &fresh, &cracked);
}

void crag_look(const crag_t *crag, const float at[3], rock_told_t *told)
{
	among_t among;
	float cracked;
	float layers;

	carve(crag, at, 0.0f, &among, &told->fresh, &cracked);
	told->fresh = fminf(told->fresh, 1.0f);
	told->crack = smooth_step(0.004f, 0.045f, cracked);
	// (sand once: its beds still show in it, faint)
	layers = noise(at[0] * 0.3f, among.along[1] * 19.0f, at[2] * 0.3f, crag->plan.seed + 50u);
	told->tone = 0.55f * random_signed(crag->plan.seed, 3000u + among.block) + 0.45f * layers;
	// Rust the water left on a joint before it was laid bare: on all of its
	// faces or on none, wherever they are
	told->stain = random_of(among.plane_seed, 9u) < 0.42f ? 0.45f + 0.55f * random_of(among.plane_seed, 10u) : 0.0f;
}

void crag_bounds(const crag_t *crag, float low[3], float high[3])
{
	const rock_crag_t *plan = &crag->plan;
	float block = fmaxf(fmaxf(plan->block[0], plan->block[1]), plan->block[2]);

	for (int k = 0; k < 3; k++)
	{
		low[k] = -(k == 1 ? plan->sink : plan->size[k]) - block * 1.2f;
		high[k] = plan->size[k] + block * 1.2f + (k == 1 ? 0.0f : fabsf(plan->peak[k / 2]));
	}
}
