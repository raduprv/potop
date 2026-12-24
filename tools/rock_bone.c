// Bones, as in clay: see rock_bone.h

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "rock_bone.h"
#include "rock_noise.h"

#define RADIANS 0.017453293f
#define ROD_PARTS 4                        // of a curve, between two of its points
#define CELL 0.08f                         // the coarse cells (meters)
#define NEAR 0.15f                         // how far what is said to be near one may be from it
#define MOST_PLACES ((BONE_MAX_POINTS - 1) * ROD_PARTS + 1)

struct lump_t
{
	const rock_lump_t *plan;
	float axes[3][3];                      // its own x, y, z, in the shape's
	float middle[3];                       // a ball round it
	float reach;
	float flat_way[3];
	int place_count;
	float places[MOST_PLACES][4];
};

// Where on a lump's skin a place is, drawn out along it: what its grain and
// its cracks go by (the shape's units)
typedef struct
{
	float off[3];                          // from its axis; not of a rod: from the shape's middle, its length shrunk
	float along;                           // how far on it is
} skin_t;

struct bone_t
{
	const rock_bone_t *plan;
	const rock_shape_t *shape;
	float axes[3][3];                      // rows: its x, y, z in the world
	float at[3];
	float size;                            // meters to one of the shape's units
	float low[3];
	float high[3];
};

static float dot3(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static float length3(const float a[3])
{
	return sqrtf(dot3(a, a));
}

// (turned about z, then x, then y)
static void turn_axes(const float turn[3], float axes[3][3])
{
	float cy = cosf(turn[0] * RADIANS), sy = sinf(turn[0] * RADIANS), cp = cosf(turn[1] * RADIANS), sp = sinf(turn[1] * RADIANS), cr = cosf(turn[2] * RADIANS), sr = sinf(turn[2] * RADIANS);
	const float x[3] = { cy * cr + sy * sp * sr, cp * sr, -sy * cr + cy * sp * sr };
	const float y[3] = { -cy * sr + sy * sp * cr, cp * cr, sy * sr + cy * sp * cr };
	const float z[3] = { sy * cp, -sp, cy * cp };

	memcpy(axes[0], x, sizeof(x));
	memcpy(axes[1], y, sizeof(y));
	memcpy(axes[2], z, sizeof(z));
}

static float ball_distance(const float p[3], const float size[3])
{
	float a[3] = { p[0] / size[0], p[1] / size[1], p[2] / size[2] }, b[3] = { a[0] / size[0], a[1] / size[1], a[2] / size[2] };
	float whole = length3(a), slope = length3(b);

	return slope < 1e-6f ? -fminf(size[0], fminf(size[1], size[2])) : whole * (whole - 1.0f) / slope;
}

static float slab_distance(const float p[3], const float size[3], float round)
{
	float q[3], out[3], in = -1e9f;

	for (int k = 0; k < 3; k++)
	{
		q[k] = fabsf(p[k]) - (size[k] - round);
		out[k] = fmaxf(q[k], 0.0f);
		in = fmaxf(in, q[k]);
	}
	return length3(out) + fminf(in, 0.0f) - round;
}

static float rod_distance(const lump_t *lump, const float p[3], skin_t *skin)
{
	float best = 1e9f, done = 0.0f;

	for (int i = 0; i + 1 < lump->place_count; i++)
	{
		const float *a = lump->places[i], *b = lump->places[i + 1];
		float way[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, off[3] = { p[0] - a[0], p[1] - a[1], p[2] - a[2] };
		float length = length3(way), t = fminf(fmaxf(dot3(off, way) / (length * length + 1e-12f), 0.0f), 1.0f), radius = a[3] + (b[3] - a[3]) * t, distance, from_axis[3];

		for (int k = 0; k < 3; k++)
		{
			off[k] -= way[k] * t;
		}
		memcpy(from_axis, off, sizeof(off));
		if (lump->plan->flat > 0.0f)
		{
			// (as an egg's: measured in its own squeezed space, then by how fast that grows. Squeezed across
			// it only: less, the more that way is its own)
			float across[3], own = dot3(lump->flat_way, way) / (length * length + 1e-12f), much, more, side, whole, slope;

			for (int k = 0; k < 3; k++)
			{
				across[k] = lump->flat_way[k] - way[k] * own;
			}
			much = dot3(across, across);
			more = (1.0f / lump->plan->flat - 1.0f) * much;
			much = sqrtf(much) + 1e-6f;
			for (int k = 0; k < 3; k++)
			{
				across[k] /= much;
			}
			side = dot3(off, across);
			for (int k = 0; k < 3; k++)
			{
				off[k] += across[k] * side * more;
			}
			whole = length3(off);
			side = dot3(off, across);
			for (int k = 0; k < 3; k++)
			{
				off[k] += across[k] * side * more;
			}
			slope = whole > 1e-6f ? length3(off) / whole : 1.0f + more;
			distance = (whole - radius) / slope;
		}
		else
		{
			distance = length3(off) - radius;
		}
		if (distance < best)
		{
			best = distance;
			memcpy(skin->off, from_axis, sizeof(from_axis));
			skin->along = done + length * t;
		}
		done += length;
	}
	return best;
}

static float lump_distance(const lump_t *lump, const float p[3], skin_t *skin)
{
	const rock_lump_t *plan = lump->plan;
	float off[3], own[3];

	if (plan->kind == LUMP_ROD)
	{
		return rod_distance(lump, p, skin);
	}
	for (int k = 0; k < 3; k++)
	{
		off[k] = p[k] - plan->at[k];
	}
	for (int k = 0; k < 3; k++)
	{
		own[k] = dot3(off, lump->axes[k]);
	}
	skin->along = own[2];
	for (int k = 0; k < 3; k++)
	{
		skin->off[k] = p[k] - lump->axes[2][k] * own[2];
	}
	if (plan->kind == LUMP_BALL)
	{
		return ball_distance(own, plan->size);
	}
	if (plan->kind == LUMP_SLAB)
	{
		return slab_distance(own, plan->size, plan->round);
	}
	{
		float round = sqrtf(own[0] * own[0] + own[1] * own[1]) - plan->size[0];

		return sqrtf(round * round + own[2] * own[2]) - plan->size[1];
	}
}

// In the shape's own units. of, skin: of what it is there, where on that
static float shape_distance(const bones_t *bones, const rock_shape_t *shape, const float at[3], bone_stuff_t *of, skin_t *skin)
{
	float best = 1e6f, nearest = 1e6f;
	const float other[3] = { fabsf(at[0]), at[1], at[2] };

	for (int i = shape->first; i < shape->end; i++)
	{
		const lump_t *lump = &bones->lumps[i];
		const rock_lump_t *plan = lump->plan;
		const float *p = plan->both ? other : at;
		float off[3] = { p[0] - lump->middle[0], p[1] - lump->middle[1], p[2] - lump->middle[2] };
		float least = length3(off) - lump->reach, blend = fmaxf(plan->blend, 1e-5f), distance, between;
		skin_t here;

		if (least > (plan->cut ? blend - best : best + blend))
		{
			continue;
		}
		distance = lump_distance(lump, p, &here);
		if (plan->cut)
		{
			between = fmaxf(blend - fabsf(best + distance), 0.0f) / blend;
			best = fmaxf(best, -distance) + between * between * blend * 0.25f;
			continue;
		}
		if (distance < nearest)
		{
			nearest = distance;
			if (of != NULL)
			{
				*of = plan->of;
				*skin = here;
			}
		}
		between = fmaxf(blend - fabsf(best - distance), 0.0f) / blend;
		best = fminf(best, distance) - between * between * blend * 0.25f;
	}
	return best;
}

// The world's into the shape's units
static void into_shape(const bone_t *bone, const float at[3], float out[3])
{
	float off[3] = { at[0] - bone->at[0], at[1] - bone->at[1], at[2] - bone->at[2] };

	for (int k = 0; k < 3; k++)
	{
		out[k] = dot3(off, bone->axes[k]) / bone->size;
	}
	out[0] *= bone->plan->mirrored ? -1.0f : 1.0f;
}

// Its skin's relief (meters, out), from a place in the shape (in meters now),
// told what it is of and where on that. crack: how much in one
static float relief(const bone_t *bone, const float at[3], bone_stuff_t of, const skin_t *skin, float *crack)
{
	uint32_t seed = bone->plan->seed * 31u;
	static const float drift[3] = { 0.62f, 0.53f, 0.58f };
	float far = skin->along * bone->size, q[3], fine[3], out;
	float age = bone->plan->age;

	// (drawn out along it)
	for (int k = 0; k < 3; k++)
	{
		q[k] = skin->off[k] * bone->size + drift[k] * far * 0.10f;
		fine[k] = skin->off[k] * bone->size + drift[k] * far * 0.14f;
	}
	*crack = 0.0f;
	if (of == OF_ANTLER)
	{
		out = 0.0013f * noise(q[0] * 150.0f, q[1] * 150.0f, q[2] * 150.0f, seed + 1u) + 0.0005f * noise(at[0] * 260.0f, at[1] * 260.0f, at[2] * 260.0f, seed + 2u);
		*crack = 0.55f * smooth_step(0.05f, 0.55f, -out / 0.0013f);
		return out;
	}
	if (of == OF_HORN)
	{
		// (rings round it, one a year, and finer ones)
		float bend = 0.05f * noise(at[0] * 30.0f, at[1] * 30.0f, at[2] * 30.0f, seed + 3u);

		out = 0.0010f * noise((far + 0.1f * bend) * 85.0f, 3.5f, at[1] * 9.0f, seed + 4u) + 0.0005f * noise(q[0] * 200.0f, q[1] * 200.0f, q[2] * 200.0f, seed + 5u);
		*crack = 0.4f * smooth_step(0.1f, 0.7f, -out / 0.0012f);
		return out;
	}
	if (of == OF_TOOTH)
	{
		out = 0.0004f * noise(at[0] * 330.0f, at[1] * 60.0f, at[2] * 330.0f, seed + 6u);
		*crack = 0.5f * smooth_step(0.2f, 0.7f, -out / 0.0004f);
		return out;
	}
	{
		float line = fabsf(noise(q[0] * 95.0f, q[1] * 95.0f, q[2] * 95.0f, seed + 7u) + 0.25f * noise(at[0] * 210.0f, at[1] * 210.0f, at[2] * 210.0f, seed + 8u));
		float where = noise(at[0] * 14.0f, at[1] * 14.0f, at[2] * 14.0f, seed + 9u), thin = 0.035f + 0.050f * age;
		float pores = noise(fine[0] * 420.0f, fine[1] * 420.0f, fine[2] * 420.0f, seed + 10u);

		*crack = (1.0f - smooth_step(0.35f * thin, thin, line)) * smooth_step(0.50f - 0.75f * age, 0.85f - 0.55f * age, where);
		out = 0.0007f * noise(at[0] * 48.0f, at[1] * 48.0f, at[2] * 48.0f, seed + 11u) + 0.00022f * pores;
		return out - 0.0011f * *crack;
	}
}

static float bone_distance(const bones_t *bones, const bone_t *bone, const float at[3], float finest, bone_stuff_t *of, float *crack)
{
	float in[3], distance;
	skin_t on = { { 0.0f, 0.0f, 0.0f }, 0.0f };
	bone_stuff_t stuff = OF_BONE;

	into_shape(bone, at, in);
	distance = shape_distance(bones, bone->shape, in, &stuff, &on) * bone->size;
	if (of != NULL)
	{
		*of = stuff;
	}
	if (finest <= 0.0f && fabsf(distance) < 0.02f)
	{
		const float place[3] = { in[0] * bone->size, in[1] * bone->size, in[2] * bone->size };
		float ignored;

		distance -= relief(bone, place, stuff, &on, crack != NULL ? crack : &ignored);
	}
	return distance;
}

static float box_off(const bone_t *bone, const float low[3], const float high[3])
{
	float off[3];

	for (int k = 0; k < 3; k++)
	{
		off[k] = fmaxf(fmaxf(bone->low[k] - high[k], low[k] - bone->high[k]), 0.0f);
	}
	return length3(off);
}

static int cell_at(const bones_t *bones, const float at[3])
{
	int cell[3];

	for (int k = 0; k < 3; k++)
	{
		cell[k] = (int)floorf((at[k] - bones->low[k]) / CELL);
		if (cell[k] < 0 || cell[k] >= bones->counts[k])
		{
			return -1;
		}
	}
	return cell[0] + bones->counts[0] * (cell[1] + bones->counts[1] * cell[2]);
}

// Which bones are near each cell
static bool make_cells(bones_t *bones)
{
	size_t cells = 1, total = 0;

	for (int k = 0; k < 3; k++)
	{
		bones->counts[k] = (int)((bones->high[k] - bones->low[k]) / CELL) + 1;
		cells *= (size_t)bones->counts[k];
	}
	bones->starts = calloc(cells + 1, sizeof(*bones->starts));
	if (bones->starts == NULL)
	{
		return false;
	}
	for (int pass = 0; pass < 2; pass++)
	{
		total = 0;
		for (size_t c = 0; c < cells; c++)
		{
			int x = (int)(c % (size_t)bones->counts[0]), y = (int)(c / (size_t)bones->counts[0] % (size_t)bones->counts[1]), z = (int)(c / ((size_t)bones->counts[0] * (size_t)bones->counts[1]));
			const float low[3] = { bones->low[0] + CELL * (float)x, bones->low[1] + CELL * (float)y, bones->low[2] + CELL * (float)z }, high[3] = { low[0] + CELL, low[1] + CELL, low[2] + CELL };

			bones->starts[c] = (uint32_t)total;
			for (int b = 0; b < bones->bone_count; b++)
			{
				if (box_off(&bones->bones[b], low, high) < NEAR)
				{
					if (pass == 1)
					{
						bones->lists[total] = (uint16_t)b;
					}
					total++;
				}
			}
		}
		bones->starts[cells] = (uint32_t)total;
		if (pass == 0)
		{
			bones->lists = malloc((total + 1) * sizeof(*bones->lists));
			if (bones->lists == NULL)
			{
				return false;
			}
		}
	}
	return true;
}

float bones_distance(const bones_t *bones, int first, int end, const float at[3], float finest)
{
	float best = 1.0f;
	int cell = end - first > 4 ? cell_at(bones, at) : -1;

	if (cell >= 0)
	{
		// (what is not near is farther than that: enough to know)
		best = NEAR;
		first = (int)bones->starts[cell];
		end = (int)bones->starts[cell + 1];
	}
	for (int i = first; i < end; i++)
	{
		const bone_t *bone = &bones->bones[cell >= 0 ? bones->lists[i] : i];

		if (box_off(bone, at, at) < best)
		{
			best = fminf(best, bone_distance(bones, bone, at, finest, NULL, NULL));
		}
	}
	return best;
}

static void toward(float color[3], const float other[3], float share)
{
	share = fminf(fmaxf(share, 0.0f), 1.0f);
	for (int k = 0; k < 3; k++)
	{
		color[k] += (other[k] - color[k]) * share;
	}
}

void bones_look(const bones_t *bones, const float at[3], rock_told_t *told)
{
	static const float bleached[3] = { 0.735f, 0.705f, 0.630f }, ivory[3] = { 0.665f, 0.585f, 0.440f }, stained[3] = { 0.430f, 0.330f, 0.215f }, earth[3] = { 0.215f, 0.165f, 0.115f }, green[3] = { 0.330f, 0.345f, 0.215f };
	static const float antler[3] = { 0.440f, 0.335f, 0.235f }, tip[3] = { 0.700f, 0.640f, 0.530f }, horn[3] = { 0.270f, 0.225f, 0.180f }, pale_horn[3] = { 0.520f, 0.460f, 0.360f }, tooth[3] = { 0.720f, 0.680f, 0.580f }, tartar[3] = { 0.360f, 0.265f, 0.170f };
	const bone_t *bone = NULL;
	bone_stuff_t of = OF_BONE;
	float best = 1e9f, crack = 0.0f, broad, spots, in[3], low;
	uint32_t seed;
	int cell = cell_at(bones, at);

	for (int i = cell >= 0 ? (int)bones->starts[cell] : 0; i < (cell >= 0 ? (int)bones->starts[cell + 1] : bones->bone_count); i++)
	{
		const bone_t *one = &bones->bones[cell >= 0 ? bones->lists[i] : i];
		float here, cracked = 0.0f;
		bone_stuff_t is;

		if (box_off(one, at, at) > 0.02f)
		{
			continue;
		}
		here = fabsf(bone_distance(bones, one, at, 0.0f, &is, &cracked));
		if (here < best)
		{
			best = here;
			bone = one;
			of = is;
			crack = cracked;
		}
	}
	*told = (rock_told_t){ .rough = 0.75f };
	memcpy(told->color, ivory, sizeof(ivory));
	if (bone == NULL)
	{
		return;
	}
	seed = bone->plan->seed * 31u + 500u;
	into_shape(bone, at, in);
	for (int k = 0; k < 3; k++)
	{
		in[k] *= bone->size;
	}
	broad = 0.65f * noise(in[0] * 11.0f, in[1] * 11.0f, in[2] * 11.0f, seed) + 0.35f * noise(in[0] * 34.0f, in[1] * 34.0f, in[2] * 34.0f, seed + 1u);
	spots = 0.6f * noise(in[0] * 75.0f, in[1] * 75.0f, in[2] * 75.0f, seed + 2u) + 0.4f * noise(in[0] * 240.0f, in[1] * 240.0f, in[2] * 240.0f, seed + 3u);
	// (the ground's brown, soaked up from under it)
	low = 1.0f - smooth_step(-0.012f, 0.045f, at[1] + 0.030f * broad);
	switch (of)
	{
		case OF_ANTLER:
		{
			memcpy(told->color, antler, sizeof(antler));
			toward(told->color, tip, 0.30f + 0.55f * bone->plan->age * (0.5f + broad) + 0.35f * spots);
			toward(told->color, earth, 0.75f * crack);
			told->rough = 0.62f;
			break;
		}
		case OF_HORN:
		{
			memcpy(told->color, horn, sizeof(horn));
			toward(told->color, pale_horn, 0.25f + 0.8f * broad + 0.3f * spots);
			toward(told->color, earth, 0.7f * crack);
			told->rough = 0.50f;
			break;
		}
		case OF_TOOTH:
		{
			memcpy(told->color, tooth, sizeof(tooth));
			toward(told->color, tartar, 0.10f + 0.55f * spots + 0.6f * crack);
			told->rough = 0.35f;
			break;
		}
		default:
		{
			memcpy(told->color, ivory, sizeof(ivory));
			toward(told->color, bleached, bone->plan->age * 0.95f + 0.45f * broad);
			toward(told->color, stained, 0.55f * smooth_step(0.05f, 0.85f, -broad + 0.35f * spots) + 0.10f + 0.18f * spots);
			toward(told->color, green, 0.30f * smooth_step(0.25f, 0.8f, broad * -0.6f + 0.6f * spots) * bone->plan->age);
			toward(told->color, earth, 0.80f * crack);
			told->rough = 0.72f + 0.10f * bone->plan->age;
			break;
		}
	}
	low *= of == OF_TOOTH ? 0.30f : 1.0f;
	toward(told->color, stained, 0.55f * low);
	toward(told->color, earth, 0.30f * low * low);
	told->rough = fminf(told->rough + 0.15f * low, 0.95f);
}

// ---------------------------------------------------------------------------

static void make_lump(lump_t *lump, const rock_lump_t *plan)
{
	float low[3] = { 1e9f, 1e9f, 1e9f }, high[3] = { -1e9f, -1e9f, -1e9f };

	lump->plan = plan;
	turn_axes(plan->turn, lump->axes);
	if (plan->kind != LUMP_ROD)
	{
		memcpy(lump->middle, plan->at, sizeof(lump->middle));
		lump->reach = plan->kind == LUMP_BALL ? fmaxf(plan->size[0], fmaxf(plan->size[1], plan->size[2])) : (plan->kind == LUMP_SLAB ? length3(plan->size) : plan->size[0] + plan->size[1]);
		return;
	}
	{
		float length = length3(plan->flat_way) + 1e-9f;

		for (int k = 0; k < 3; k++)
		{
			lump->flat_way[k] = plan->flat_way[k] / length;
		}
	}
	for (int i = 0; i + 1 < plan->point_count; i++)
	{
		const float *a = plan->points[i > 0 ? i - 1 : 0], *b = plan->points[i], *c = plan->points[i + 1], *d = plan->points[i + 2 < plan->point_count ? i + 2 : plan->point_count - 1];
		int parts = plan->straight || plan->point_count < 3 ? 1 : ROD_PARTS;

		for (int q = 0; q < parts; q++)
		{
			float t = (float)q / (float)parts;

			for (int k = 0; k < 4; k++)
			{
				lump->places[lump->place_count][k] = b[k] + 0.5f * t * (c[k] - a[k] + t * (2.0f * a[k] - 5.0f * b[k] + 4.0f * c[k] - d[k] + t * (3.0f * (b[k] - c[k]) + d[k] - a[k])));
			}
			lump->place_count++;
		}
	}
	memcpy(lump->places[lump->place_count++], plan->points[plan->point_count - 1], sizeof(lump->places[0]));
	for (int i = 0; i < lump->place_count; i++)
	{
		lump->places[i][3] = fmaxf(lump->places[i][3], 1e-4f);
		for (int k = 0; k < 3; k++)
		{
			low[k] = fminf(low[k], lump->places[i][k] - lump->places[i][3]);
			high[k] = fmaxf(high[k], lump->places[i][k] + lump->places[i][3]);
		}
	}
	for (int k = 0; k < 3; k++)
	{
		lump->middle[k] = 0.5f * (low[k] + high[k]);
	}
	for (int i = 0; i < lump->place_count; i++)
	{
		float off[3] = { lump->places[i][0] - lump->middle[0], lump->places[i][1] - lump->middle[1], lump->places[i][2] - lump->middle[2] };

		lump->reach = fmaxf(lump->reach, length3(off) + lump->places[i][3]);
	}
}

static void find_bounds(const bones_t *bones, bone_t *bone)
{
	for (int k = 0; k < 3; k++)
	{
		bone->low[k] = 1e9f;
		bone->high[k] = -1e9f;
	}
	for (int i = bone->shape->first; i < bone->shape->end; i++)
	{
		const lump_t *lump = &bones->lumps[i];

		for (int side = 0; side < (lump->plan->both ? 2 : 1) && !lump->plan->cut; side++)
		{
			int balls = lump->plan->kind == LUMP_ROD ? lump->place_count : 1;

			for (int b = 0; b < balls; b++)
			{
				const float *place = lump->plan->kind == LUMP_ROD ? lump->places[b] : lump->middle;
				float reach = (lump->plan->kind == LUMP_ROD ? place[3] : lump->reach) + 0.25f * lump->plan->blend;
				float x = place[0] * (side == 1 ? -1.0f : 1.0f) * (bone->plan->mirrored ? -1.0f : 1.0f);

				for (int k = 0; k < 3; k++)
				{
					float at = bone->at[k] + bone->size * (bone->axes[0][k] * x + bone->axes[1][k] * place[1] + bone->axes[2][k] * place[2]);

					bone->low[k] = fminf(bone->low[k], at - reach * bone->size - 0.004f);
					bone->high[k] = fmaxf(bone->high[k], at + reach * bone->size + 0.004f);
				}
			}
		}
	}
}

// Its lowest place
static float find_foot(const bones_t *bones, const bone_t *bone)
{
	const int cells = 90;
	float step = fmaxf(bone->high[0] - bone->low[0], fmaxf(bone->high[1] - bone->low[1], bone->high[2] - bone->low[2])) / (float)cells, foot = 1e9f;

	for (float y = bone->low[1]; y < bone->high[1] && foot > 1e8f; y += 0.25f * step)
	{
		#pragma omp parallel for schedule(dynamic, 4)
		for (int i = 0; i <= cells; i++)
		{
			for (int j = 0; j <= cells; j++)
			{
				float at[3] = { bone->low[0] + step * (float)i, y, bone->low[2] + step * (float)j };

				if (at[0] <= bone->high[0] && at[2] <= bone->high[2] && bone_distance(bones, bone, at, 1.0f, NULL, NULL) < 0.15f * step)
				{
					#pragma omp critical
					foot = fminf(foot, y);
				}
			}
		}
	}
	return foot;
}

bool bones_create(bones_t *bones, const rock_bones_t *plan)
{
	memset(bones, 0, sizeof(*bones));
	bones->plan = plan;
	bones->lumps = calloc((size_t)plan->lump_count + 1, sizeof(*bones->lumps));
	bones->bones = calloc((size_t)plan->bone_count + 1, sizeof(*bones->bones));
	if (bones->lumps == NULL || bones->bones == NULL)
	{
		return false;
	}
	bones->bone_count = plan->bone_count;
	for (int i = 0; i < plan->lump_count; i++)
	{
		make_lump(&bones->lumps[i], &plan->lumps[i]);
	}
	for (int k = 0; k < 3; k++)
	{
		bones->low[k] = 1e9f;
		bones->high[k] = -1e9f;
	}
	for (int b = 0; b < plan->bone_count; b++)
	{
		bone_t *bone = &bones->bones[b];

		bone->plan = &plan->bones[b];
		bone->shape = &plan->shapes[bone->plan->shape];
		bone->size = bone->plan->size * bone->shape->unit;
		turn_axes(bone->plan->turn, bone->axes);
		memcpy(bone->at, bone->plan->at, sizeof(bone->at));
		find_bounds(bones, bone);
	}
	for (int b = 0; b < plan->bone_count;)
	{
		int end = b + 1;
		float moved = 0.0f;

		while (end < plan->bone_count && plan->bones[end].joined)
		{
			end++;
		}
		if (plan->bones[b].rests)
		{
			float foot = 1e9f;

			for (int i = b; i < end; i++)
			{
				foot = fminf(foot, find_foot(bones, &bones->bones[i]));
			}
			moved = -plan->bones[b].sink - foot;
		}
		for (; b < end; b++)
		{
			bone_t *bone = &bones->bones[b];

			bone->at[1] += moved;
			bone->low[1] += moved;
			bone->high[1] += moved;
			for (int k = 0; k < 3; k++)
			{
				bones->low[k] = fminf(bones->low[k], bone->low[k]);
				bones->high[k] = fmaxf(bones->high[k], bone->high[k]);
			}
		}
	}
	return make_cells(bones);
}

void bones_destroy(bones_t *bones)
{
	free(bones->lumps);
	free(bones->bones);
	free(bones->starts);
	free(bones->lists);
	memset(bones, 0, sizeof(*bones));
}

void bone_bounds(const bones_t *bones, int bone, float low[3], float high[3])
{
	memcpy(low, bones->bones[bone].low, sizeof(float) * 3);
	memcpy(high, bones->bones[bone].high, sizeof(float) * 3);
}
