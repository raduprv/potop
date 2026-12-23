// Wood: see rock_wood.h

#include <stdlib.h>
#include <string.h>

#include "rock_noise.h"
#include "rock_wood.h"

#define DEGREES 0.017453293f
#define FAR_OFF 0.09f                      // farther than this from every piece: it does not say how far
#define CELL 0.125f                        // the coarse cells
#define SEGMENTS_A_SPAN 6
#define MOST_SEGMENTS ((WOOD_MAX_POINTS - 1) * SEGMENTS_A_SPAN)

typedef struct
{
	float at[3];
	float radius;
	float far;                             // along it, from its first end (meters)
	float right[3];                        // square to it, carried along without turning round it
	float up[3];
} wood_knot_t;

struct wood_piece_t
{
	rock_wood_t plan;
	int segment_count;
	wood_knot_t *knots;                    // segment_count + 1
	float length;
	float thickest;
};

// What is found out of a piece at a point
typedef struct
{
	float along;                           // meters from its first end
	float across[2];                       // from its middle: in its own directions
	float radius;                          // a limb's there
	float beyond;                          // past its nearer end (under 0: short of it)
	bool face;                             // on an end
	float bare;                            // without its bark there (0..1)
	float furrow;                          // how deep in the bark's (0..1)
	float check;                           // in one of the cracks along the grain (0..1)
} spot_t;

void rock_wood_defaults(rock_wood_t *plan)
{
	memset(plan, 0, sizeof(*plan));
	plan->bark = 1.0f;
	plan->age = 0.8f;
	plan->rough = 1.0f;
	plan->bow = -1.0f;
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

static void unit(float v[3])
{
	float length = sqrtf(dot(v, v)) + 1e-12f;

	for (int k = 0; k < 3; k++)
	{
		v[k] /= length;
	}
}

static bool make_piece(wood_piece_t *piece, const rock_wood_t *plan)
{
	int spans = plan->point_count - 1;
	float way[3] = { 0.0f, 0.0f, 0.0f };

	piece->plan = *plan;
	piece->segment_count = spans * (plan->board ? 1 : SEGMENTS_A_SPAN);
	piece->knots = calloc((size_t)piece->segment_count + 1, sizeof(*piece->knots));
	if (piece->knots == NULL)
	{
		return false;
	}
	for (int s = 0; s <= piece->segment_count; s++)
	{
		wood_knot_t *knot = &piece->knots[s];
		int per = piece->segment_count / spans;
		int span = s / per < spans ? s / per : spans - 1;
		float t = (float)(s - span * per) / (float)per;
		const float *p[4];

		for (int i = 0; i < 4; i++)
		{
			int which = span + i - 1;

			p[i] = plan->points[which < 0 ? 0 : (which > spans ? spans : which)];
		}
		for (int k = 0; k < 4; k++)
		{
			float value = 0.5f * (2.0f * p[1][k] + (p[2][k] - p[0][k]) * t + (2.0f * p[0][k] - 5.0f * p[1][k] + 4.0f * p[2][k] - p[3][k]) * t * t
				+ (3.0f * p[1][k] - p[0][k] - 3.0f * p[2][k] + p[3][k]) * t * t * t);

			if (spans == 1)
			{
				value = p[1][k] + (p[2][k] - p[1][k]) * t;
			}
			if (k < 3)
			{
				knot->at[k] = value;
			}
			else
			{
				knot->radius = fmaxf(value, 0.002f);
			}
		}
		piece->thickest = fmaxf(piece->thickest, knot->radius);
	}
	for (int s = 0; s <= piece->segment_count; s++)
	{
		wood_knot_t *knot = &piece->knots[s];

		if (s < piece->segment_count)
		{
			for (int k = 0; k < 3; k++)
			{
				way[k] = piece->knots[s + 1].at[k] - knot->at[k];
			}
			piece->knots[s + 1].far = knot->far + sqrtf(dot(way, way));
			unit(way);
		}
		if (s == 0)
		{
			// (a flat board's width lies flat, an upright one's along x)
			float by[3] = { 0.0f, 1.0f, 0.0f };

			if (fabsf(way[1]) > 0.8f)
			{
				by[1] = 0.0f;
				by[2] = 1.0f;
			}
			cross(by, way, knot->right);
		}
		else
		{
			memcpy(knot->right, piece->knots[s - 1].right, sizeof(knot->right));
		}
		{
			float off = dot(knot->right, way);

			for (int k = 0; k < 3; k++)
			{
				knot->right[k] -= way[k] * off;
			}
		}
		unit(knot->right);
		cross(way, knot->right, knot->up);
	}
	piece->length = piece->knots[piece->segment_count].far;
	return true;
}

// How much of a limb's end is gone at a place on it (meters, along it)
static float end_gone(const wood_piece_t *piece, int end, const float across[2], float radius)
{
	const rock_wood_t *plan = &piece->plan;
	uint32_t seed = plan->seed + 100u * (uint32_t)(end + 1);
	float size = plan->board ? 0.5f * plan->width : radius;
	float x = across[0], y = across[1];

	if (plan->ends[end] == WOOD_BROKEN)
	{
		// Splinters along the grain, longer on one side
		float turn = 6.2831853f * random_of(seed, 1u);
		float slant = 0.5f + 0.42f * (cosf(turn) * x + sinf(turn) * y) / size;
		float fiber = plan->board ? 60.0f : fminf(2.6f / size, 60.0f);
		float shreds = 0.5f + 0.5f * noise(x * fiber, y * fiber, 3.1f, seed + 2u);
		float fine = 0.5f + 0.5f * noise(x * fiber * 2.7f, y * fiber * 2.7f, 7.7f, seed + 3u);

		return fminf(size * (plan->board ? 1.9f : 1.5f), 0.45f) * (0.50f * slant + 0.36f * shreds + 0.14f * fine);
	}
	if (plan->ends[end] == WOOD_POINT && plan->board)
	{
		// (a picket's, its tip a little off its middle)
		return fabsf(x - 0.12f * size * random_signed(seed, 4u)) * (1.0f + 0.35f * random_signed(seed, 5u));
	}
	// Sawn or hewn, not quite square
	return (0.10f * random_signed(seed, 6u) * x + 0.10f * random_signed(seed, 7u) * y) + size * 0.03f * (1.0f + noise(x * 9.0f / size, y * 2.0f / size, 0.5f, seed + 8u));
}

// Plates with gaps between: how far a place is from the nearest gap, by the
// plates' size (0: in its middle)
static float plates(const float q[3], uint32_t seed)
{
	int cell[3] = { (int)floorf(q[0]), (int)floorf(q[1]), (int)floorf(q[2]) };
	float first = 1e9f, second = 1e9f;

	for (int n = 0; n < 27; n++)
	{
		int i = cell[0] + n % 3 - 1, j = cell[1] + n / 3 % 3 - 1, k = cell[2] + n / 9 - 1;
		uint32_t which = hash((uint32_t)i, (uint32_t)j, (uint32_t)k, seed);
		float x = q[0] - ((float)i + random_of(which, 1u));
		float y = q[1] - ((float)j + random_of(which, 2u));
		float z = q[2] - ((float)k + random_of(which, 3u));
		float off = x * x + y * y + z * z;

		if (off < first)
		{
			second = first;
			first = off;
		}
		else if (off < second)
		{
			second = off;
		}
	}
	return sqrtf(second) - sqrtf(first);
}

static float limb_distance(const wood_piece_t *piece, int first, int last, const float at[3], float finest, spot_t *spot)
{
	const rock_wood_t *plan = &piece->plan;
	uint32_t seed = plan->seed;
	float best = 1e9f;
	float nearest = 1e9f;
	float distance;
	float around[2];
	float away;

	for (int s = first; s <= last; s++)
	{
		const wood_knot_t *a = &piece->knots[s], *b = &piece->knots[s + 1];
		float way[3], from[3], off[3];
		float length2, t, held, radius, side, beyond, off_it;

		for (int k = 0; k < 3; k++)
		{
			way[k] = b->at[k] - a->at[k];
			from[k] = at[k] - a->at[k];
		}
		length2 = dot(way, way) + 1e-12f;
		t = dot(from, way) / length2;
		held = fminf(fmaxf(t, 0.0f), 1.0f);
		// (its ends are flat: past them it goes on as it was)
		t = (t < 0.0f && s > 0) || (t > 1.0f && s < piece->segment_count - 1) ? held : t;
		for (int k = 0; k < 3; k++)
		{
			off[k] = from[k] - way[k] * t;
		}
		radius = a->radius + (b->radius - a->radius) * held;
		side = sqrtf(dot(off, off));
		beyond = fabsf(t - held) * sqrtf(length2);
		// (by how far its middle is, not its side: of one that thins, the
		// thicker next one would win, with only its end)
		off_it = side * side + beyond * beyond;
		if (off_it < nearest)
		{
			float right[3], up[3];

			nearest = off_it;
			best = fmaxf(side - radius, beyond);
			spot->along = a->far + (b->far - a->far) * t;
			spot->radius = radius;
			for (int k = 0; k < 3; k++)
			{
				right[k] = a->right[k] + (b->right[k] - a->right[k]) * held;
				up[k] = a->up[k] + (b->up[k] - a->up[k]) * held;
			}
			spot->across[0] = dot(off, right);
			spot->across[1] = dot(off, up);
		}
	}
	// (it may be so much wider than its plan says)
	if (best > FAR_OFF + spot->radius * (0.15f + 1.4f * plan->flare))
	{
		return best - spot->radius * (0.15f + 1.4f * plan->flare);
	}
	away = sqrtf(spot->across[0] * spot->across[0] + spot->across[1] * spot->across[1]);
	around[0] = spot->across[0] / fmaxf(away, 1e-5f);
	around[1] = spot->across[1] / fmaxf(away, 1e-5f);
	{
		float radius = spot->radius;
		float lumps = noise(around[0] * 1.1f + 5.0f, around[1] * 1.1f, spot->along * 0.45f / fmaxf(piece->thickest, 0.02f), seed + 10u);

		if (plan->flare > 0.0f)
		{
			float lobes = 0.5f + 0.5f * noise(around[0] * 2.1f, around[1] * 2.1f, 0.3f, seed + 11u);

			radius *= 1.0f + plan->flare * expf(-fmaxf(spot->along, 0.0f) / (1.1f * piece->knots[0].radius)) * (0.30f + 1.1f * lobes);
		}
		radius *= 1.0f + 0.10f * plan->rough * lumps;
		if (plan->ends[0] == WOOD_POINT)
		{
			radius *= fminf(1.0f, 0.10f + fmaxf(spot->along, 0.0f) / (6.0f * spot->radius));
		}
		if (plan->ends[1] == WOOD_POINT)
		{
			radius *= fminf(1.0f, 0.10f + fmaxf(piece->length - spot->along, 0.0f) / (6.0f * spot->radius));
		}
		distance = away - radius;
		spot->radius = radius;
	}
	// The bark, what is left of it, and the bare wood under it
	{
		float thick = fminf(0.09f * spot->radius, 0.020f);
		float left = noise(around[0] * 1.3f, around[1] * 1.3f, spot->along * 1.4f, seed + 12u) + 0.35f * noise(around[0] * 5.0f, around[1] * 5.0f, spot->along * 5.0f, seed + 13u);

		spot->bare = plan->bark >= 1.0f ? 0.0f : (plan->bark <= 0.0f ? 1.0f : smooth_step(-0.035f, 0.035f, left + 0.95f - 1.9f * plan->bark));
		spot->furrow = 0.0f;
		spot->check = 0.0f;
		if (finest <= 0.0f && fabsf(distance) < 0.08f)
		{
			float around_meters[2] = { around[0] * spot->radius, around[1] * spot->radius };

			if (spot->bare < 1.0f)
			{
				// Plates long along it, deep furrows between; the plates
				// themselves flaky
				float wide = fminf(fmaxf(0.21f * spot->radius, 0.011f), 0.046f);
				float bend[2] = { noise(around[0] * 2.4f, around[1] * 2.4f, spot->along * 5.0f, seed + 14u), noise(around[0] * 6.5f, around[1] * 6.5f, spot->along * 14.0f, seed + 15u) };
				float q[3] = { around_meters[0] / wide + 0.55f * bend[0] + 0.22f * bend[1], around_meters[1] / wide + 0.55f * bend[0] - 0.22f * bend[1], spot->along / (wide * 5.0f) + 0.25f * bend[1] };
				float gap = plates(q, seed + 16u);
				float deep = 0.70f + 0.45f * noise(around[0] * 2.0f, around[1] * 2.0f, spot->along * 2.5f, seed + 17u);
				float flakes = noise(around_meters[0] * 105.0f, around_meters[1] * 105.0f, spot->along * 24.0f, seed + 22u) + 0.7f * noise(around_meters[0] * 230.0f, around_meters[1] * 230.0f, spot->along * 60.0f, seed + 23u);

				spot->furrow = deep * (1.0f - smooth_step(0.03f, 0.50f, gap));
				distance += (1.0f - spot->bare) * (thick * spot->furrow + 0.0016f * flakes + 0.15f * thick);
				spot->furrow = fminf(fmaxf(spot->furrow + 0.13f * flakes, 0.0f), 1.0f);
			}
			if (spot->bare > 0.0f)
			{
				// The grain, and the cracks it dried with, turning slowly round it
				float turn = 0.25f * spot->along * random_signed(seed, 18u) / fmaxf(piece->thickest, 0.05f) * 0.4f;
				float turned[2] = { around_meters[0] * cosf(turn) - around_meters[1] * sinf(turn), around_meters[0] * sinf(turn) + around_meters[1] * cosf(turn) };
				float grain = noise(turned[0] * 95.0f, turned[1] * 95.0f, spot->along * 3.0f, seed + 19u);
				float split = fabsf(noise(turned[0] * 24.0f, turned[1] * 24.0f, spot->along * 1.1f, seed + 20u));
				float where = smooth_step(-0.1f, 0.5f, noise(around[0] * 1.7f, around[1] * 1.7f, spot->along * 1.3f, seed + 21u));

				spot->check = where * (1.0f - smooth_step(0.0f, 0.13f, split));
				distance += spot->bare * (thick * 0.95f + 0.0017f * grain + fminf(0.10f * spot->radius, 0.016f) * spot->check);
			}
		}
		else if (finest > 0.0f)
		{
			distance += thick * 0.5f;
		}
	}
	// Its ends
	spot->face = false;
	spot->beyond = fmaxf(-spot->along, spot->along - piece->length);
	{
		int end = spot->along > 0.5f * piece->length ? 1 : 0;

		if (plan->ends[end] == WOOD_ROUND)
		{
			if (spot->beyond > -spot->radius)
			{
				float in = spot->beyond + spot->radius;

				distance = fmaxf(distance, sqrtf(away * away + in * in) - spot->radius);
			}
		}
		else
		{
			float off = spot->beyond + end_gone(piece, end, spot->across, spot->radius);
			float slope = plan->ends[end] == WOOD_BROKEN ? 0.45f : 1.0f;

			if (finest <= 0.0f && off * slope > -0.02f && plan->ends[end] == WOOD_CUT)
			{
				// The saw's marks; the cracks out from the heart
				float rays = fabsf(noise(around[0] * 4.5f, around[1] * 4.5f, 0.7f, seed + 30u + (uint32_t)end)) + 0.10f * (1.0f - away / fmaxf(spot->radius, 1e-4f));

				spot->check = 1.0f - smooth_step(0.0f, 0.055f, rays);
				off += 0.0008f * noise(spot->across[0] * 160.0f, spot->across[1] * 12.0f, 0.5f, seed + 31u) + fminf(0.06f * spot->radius, 0.012f) * spot->check;
			}
			off *= slope;
			if (off > distance)
			{
				distance = off;
				spot->face = true;
			}
		}
		if (plan->hollow > 0.0f && plan->ends[end] != WOOD_ROUND && plan->ends[end] != WOOD_POINT)
		{
			float rotten = plan->hollow * spot->radius * (1.0f + 0.30f * noise(around[0] * 1.8f, around[1] * 1.8f, spot->along * 3.0f, seed + 33u));
			float deep = 2.6f * spot->radius + spot->beyond;
			float gone = fminf(rotten - away, deep);

			if (gone > distance)
			{
				distance = gone;
				spot->face = true;
				spot->check = 0.6f;
			}
		}
	}
	return distance;
}

static float board_distance(const wood_piece_t *piece, const float at[3], float finest, spot_t *spot)
{
	const rock_wood_t *plan = &piece->plan;
	const wood_knot_t *a = &piece->knots[0], *b = &piece->knots[1];
	uint32_t seed = plan->seed;
	float way[3], from[3];
	float x, y, share, turn, wide, thick, bow, distance, ended;

	for (int k = 0; k < 3; k++)
	{
		way[k] = b->at[k] - a->at[k];
		from[k] = at[k] - a->at[k];
	}
	unit(way);
	spot->along = dot(from, way);
	share = fminf(fmaxf(spot->along / piece->length, 0.0f), 1.0f);
	turn = (plan->roll + plan->twist * (share - 0.5f)) * DEGREES;
	{
		float side = dot(from, a->right), up = dot(from, a->up);

		x = side * cosf(turn) + up * sinf(turn);
		y = -side * sinf(turn) + up * cosf(turn);
	}
	bow = plan->bow >= 0.0f ? plan->bow : 0.012f * piece->length * random_signed(seed, 40u);
	y -= bow * 4.0f * share * (1.0f - share);
	x -= 0.010f * piece->length * random_signed(seed, 41u) * 4.0f * share * (1.0f - share) + 0.05f * plan->width * plan->rough * noise(spot->along * 2.1f, 0.5f, 0.5f, seed + 42u);
	wide = 0.5f * plan->width * (1.0f + plan->rough * (0.06f * noise(spot->along * 1.7f, 1.5f, 0.5f, seed + 43u) + 0.05f * (1.0f - 2.0f * share) * random_signed(seed, 44u)));
	thick = 0.5f * plan->thick * (1.0f + 0.16f * plan->rough * noise(spot->along * 2.7f, x * 9.0f, 0.5f, seed + 45u));
	spot->across[0] = x;
	spot->across[1] = y;
	spot->radius = wide;
	spot->bare = 1.0f;
	spot->furrow = 0.0f;
	spot->check = 0.0f;
	{
		// (its edges worn round)
		float rounding = fminf(0.35f * thick, 0.012f);
		float off_x = fabsf(x) - wide + rounding + 0.10f * plan->rough * fminf(plan->width, 0.08f) * fmaxf(noise(spot->along * 6.0f, x > 0.0f ? 0.0f : 7.0f, 0.5f, seed + 46u) - 0.25f, 0.0f);
		float off_y = fabsf(y) - thick + rounding;
		float out_x = fmaxf(off_x, 0.0f), out_y = fmaxf(off_y, 0.0f);

		distance = sqrtf(out_x * out_x + out_y * out_y) + fminf(fmaxf(off_x, off_y), 0.0f) - rounding;
	}
	if (finest <= 0.0f && fabsf(distance) < 0.05f)
	{
		// As it was cut out of the trunk: the rings seen along it, wide where
		// they lie flat; it weathers out between them
		float heart = 0.10f * random_signed(seed, 47u), deep = 0.05f + 0.12f * random_of(seed, 48u);
		float ring = sqrtf((x - heart) * (x - heart) + (y + deep) * (y + deep)) + 0.010f * noise(x * 7.0f, y * 7.0f, spot->along * 1.3f, seed + 49u) + 0.02f * spot->along * random_signed(seed, 50u);
		float grain = noise(ring * 260.0f, spot->along * 1.2f, 0.5f, seed + 51u) + 0.6f * noise(x * 210.0f, y * 210.0f, spot->along * 5.0f, seed + 52u);
		float split = fabsf(noise(x * 30.0f + 2.0f, y * 6.0f, spot->along * 0.45f, seed + 53u));
		float near_end = fmaxf(1.0f - 5.0f * share, 5.0f * share - 4.0f);
		float where = smooth_step(0.05f, 0.6f, noise(spot->along * 1.6f, x * 6.0f, 0.5f, seed + 54u) + 0.8f * fmaxf(near_end, 0.0f));

		spot->furrow = 0.5f + 0.35f * grain;
		spot->check = where * (1.0f - smooth_step(0.0f, 0.07f, split));
		distance += 0.0009f * plan->rough * grain + fminf(0.30f * plan->thick, 0.008f) * spot->check;
	}
	spot->beyond = fmaxf(-spot->along, spot->along - piece->length);
	{
		int end = spot->along > 0.5f * piece->length ? 1 : 0;
		float slope = plan->ends[end] == WOOD_BROKEN ? 0.40f : (plan->ends[end] == WOOD_POINT ? 0.707f : 1.0f);

		ended = (spot->beyond + end_gone(piece, end, spot->across, wide)) * slope;
	}
	spot->face = ended > distance;
	return fmaxf(distance, ended);
}

static float piece_distance(const wood_piece_t *piece, int first, int last, const float at[3], float finest, spot_t *spot)
{
	return piece->plan.board ? board_distance(piece, at, finest, spot) : limb_distance(piece, first, last, at, finest, spot);
}

// The two grown together
static float joined(float a, float b, float over)
{
	float share;

	if (over <= 0.0f || fabsf(a - b) >= over)
	{
		return fminf(a, b);
	}
	share = 0.5f + 0.5f * (b - a) / over;
	return b + (a - b) * share - over * share * (1.0f - share);
}

static int cell_at(const wood_t *wood, const float at[3])
{
	int cell[3];

	for (int k = 0; k < 3; k++)
	{
		float in = (at[k] - wood->low[k]) / CELL;

		if (in < 0.0f || in >= (float)wood->counts[k])
		{
			return -1;
		}
		cell[k] = (int)in;
	}
	return cell[0] + wood->counts[0] * (cell[1] + wood->counts[1] * cell[2]);
}

float wood_group_distance(const wood_t *wood, int first, int end, const float at[3], float finest)
{
	int cell = cell_at(wood, at);
	float best = 1e9f;

	if (cell < 0)
	{
		return FAR_OFF;
	}
	for (uint32_t i = wood->starts[cell]; i < wood->starts[cell + 1]; i++)
	{
		const uint32_t *near = &wood->lists[i * 3];
		const wood_piece_t *piece = &wood->pieces[near[0]];
		spot_t spot;

		if ((int)near[0] >= first && (int)near[0] < end)
		{
			best = joined(best, piece_distance(piece, (int)near[1], (int)near[2], at, finest, &spot), piece->plan.join);
		}
	}
	return fminf(best, FAR_OFF);
}

float wood_distance(const wood_t *wood, const float at[3], float finest)
{
	return wood_group_distance(wood, 0, wood->piece_count, at, finest);
}

int wood_group_end(const wood_t *wood, int first)
{
	int end = first + 1;

	while (end < wood->piece_count && wood->pieces[end].plan.join > 0.0f)
	{
		end++;
	}
	return end;
}

// How far from its middle line a piece may reach, at one of its knots
static float reach_of(const wood_piece_t *piece, float radius)
{
	return 0.5f * piece->plan.join + (piece->plan.board ? 0.5f * piece->plan.width + 0.03f + fmaxf(piece->plan.bow, 0.025f * piece->length)
		: 1.15f * radius * (1.0f + 1.4f * piece->plan.flare));
}

void wood_group_bounds(const wood_t *wood, int first, int end, float low[3], float high[3])
{
	for (int k = 0; k < 3; k++)
	{
		low[k] = 1e9f;
		high[k] = -1e9f;
	}
	for (int p = first; p < end; p++)
	{
		const wood_piece_t *piece = &wood->pieces[p];

		for (int s = 0; s <= piece->segment_count; s++)
		{
			float reach = 0.04f + reach_of(piece, piece->knots[s].radius);

			for (int k = 0; k < 3; k++)
			{
				low[k] = fminf(low[k], piece->knots[s].at[k] - reach);
				high[k] = fmaxf(high[k], piece->knots[s].at[k] + reach);
			}
		}
	}
}

float wood_off(const wood_t *wood, const float at[3])
{
	int cell = cell_at(wood, at);
	float best = FAR_OFF;

	for (uint32_t i = cell < 0 ? 0u : wood->starts[cell]; cell >= 0 && i < wood->starts[cell + 1]; i++)
	{
		const uint32_t *near = &wood->lists[i * 3];
		spot_t spot;

		best = fminf(best, fabsf(piece_distance(&wood->pieces[near[0]], (int)near[1], (int)near[2], at, 0.001f, &spot)));
	}
	return best;
}

static void mix(float color[3], const float other[3], float share)
{
	for (int k = 0; k < 3; k++)
	{
		color[k] += (other[k] - color[k]) * share;
	}
}

void wood_look(const wood_t *wood, const float at[3], rock_told_t *told)
{
	static const float bark_ridge[3] = { 0.415f, 0.375f, 0.325f }, bark_deep[3] = { 0.190f, 0.155f, 0.125f }, bark_gray[3] = { 0.475f, 0.465f, 0.430f };
	static const float wood_new[3] = { 0.600f, 0.490f, 0.360f }, wood_old[3] = { 0.485f, 0.462f, 0.425f };
	static const float dark_new[3] = { 0.440f, 0.300f, 0.185f }, dark_old[3] = { 0.310f, 0.285f, 0.255f };
	static const float crack[3] = { 0.150f, 0.125f, 0.105f }, rotten[3] = { 0.270f, 0.190f, 0.130f }, green[3] = { 0.330f, 0.360f, 0.210f };
	const wood_piece_t *piece = NULL;
	spot_t spot = { 0 };
	int cell = cell_at(wood, at);
	float best = 1e9f;
	float color[3];
	float tone;
	uint32_t seed;

	told->tone = 0.0f;
	told->fresh = 0.0f;
	told->crack = 0.0f;
	told->stain = 0.0f;
	for (int k = 0; k < 3; k++)
	{
		told->color[k] = wood_old[k];
	}
	told->rough = 0.85f;
	for (uint32_t i = cell < 0 ? 0u : wood->starts[cell]; cell >= 0 && i < wood->starts[cell + 1]; i++)
	{
		const uint32_t *near = &wood->lists[i * 3];
		spot_t here = { 0 };
		float distance = fabsf(piece_distance(&wood->pieces[near[0]], (int)near[1], (int)near[2], at, 0.0f, &here));

		if (distance < best)
		{
			best = distance;
			piece = &wood->pieces[near[0]];
			spot = here;
		}
	}
	if (piece == NULL)
	{
		return;
	}
	seed = piece->plan.seed;
	tone = random_signed(seed, 60u);
	{
		float age = fminf(fmaxf(piece->plan.age + 0.18f * noise(at[0] * 2.2f, at[1] * 2.2f, at[2] * 2.2f, seed + 61u), 0.0f), 1.0f);
		float bare[3], dark[3];
		float streaks;

		for (int k = 0; k < 3; k++)
		{
			bare[k] = wood_new[k];
			dark[k] = dark_new[k];
		}
		mix(bare, wood_old, age);
		mix(dark, dark_old, age);
		if (spot.face)
		{
			// The rings
			float away = piece->plan.board ? sqrtf((spot.across[0] - 0.05f) * (spot.across[0] - 0.05f) + (spot.across[1] + 0.09f) * (spot.across[1] + 0.09f))
				: sqrtf(spot.across[0] * spot.across[0] + spot.across[1] * spot.across[1]);
			float uneven = away * (1.0f + 0.05f * noise(at[0] * 9.0f, at[1] * 9.0f, at[2] * 9.0f, seed + 62u));

			streaks = 0.5f + 0.5f * noise(uneven * 190.0f, 0.5f, 0.5f, seed + 63u) + 0.25f * noise(uneven * 60.0f, 0.5f, 0.5f, seed + 64u);
			memcpy(color, bare, sizeof(color));
			mix(color, dark, fminf(fmaxf(0.75f * streaks, 0.0f), 0.85f));
			// (the heart dark, and rot working out from it)
			mix(color, rotten, 0.55f * smooth_step(0.15f, 0.8f, noise(at[0] * 6.0f, at[1] * 6.0f, at[2] * 6.0f, seed + 65u) + 0.5f - away / fmaxf(spot.radius, 1e-3f)));
			mix(color, crack, 0.8f * spot.check);
		}
		else
		{
			float grained[3];
			float wide = piece->plan.board ? spot.furrow : 0.5f + 0.55f * noise(spot.across[0] * 62.0f, spot.across[1] * 62.0f, spot.along * 1.6f, seed + 66u) + 0.40f * noise(spot.across[0] * 170.0f, spot.across[1] * 170.0f, spot.along * 5.0f, seed + 71u);
			float blotches = noise(at[0] * 3.1f, at[1] * 3.1f, at[2] * 3.1f, seed + 67u);

			memcpy(grained, bare, sizeof(grained));
			mix(grained, dark, fminf(fmaxf(0.72f * wide + 0.22f * blotches, 0.0f), 1.0f));
			mix(grained, rotten, 0.45f * smooth_step(0.25f, 0.75f, noise(at[0] * 1.7f, at[1] * 1.7f, at[2] * 1.7f, seed + 68u)));
			mix(grained, crack, 0.85f * spot.check);
			memcpy(color, bark_ridge, sizeof(color));
			mix(color, bark_gray, 0.65f * smooth_step(-0.3f, 0.6f, blotches + 0.4f * noise(at[0] * 19.0f, at[1] * 19.0f, at[2] * 19.0f, seed + 69u)));
			mix(color, bark_deep, 0.92f * spot.furrow);
			mix(color, grained, spot.bare);
		}
	}
	// Green where it lies on the ground
	mix(color, green, 0.40f * (1.0f - smooth_step(0.02f, 0.30f, at[1] + 0.10f * noise(at[0] * 5.0f, at[1] * 5.0f, at[2] * 5.0f, 70u))));
	for (int k = 0; k < 3; k++)
	{
		told->color[k] = color[k] * (1.0f + 0.10f * tone);
	}
	told->crack = fmaxf(spot.check, (1.0f - spot.bare) * spot.furrow) * 0.6f;
	told->rough = 0.88f - 0.06f * spot.bare;
	for (int i = 0; i < wood->nail_count; i++)
	{
		float x = at[0] - wood->nails[i][0], y = at[1] - wood->nails[i][1], z = at[2] - wood->nails[i][2];
		float away = sqrtf(x * x + y * y);

		if (fabsf(z) > 0.03f || fabsf(x) > 0.03f || y > 0.03f || y < -0.14f)
		{
			continue;
		}
		if (away < 0.0065f)
		{
			told->color[0] = 0.27f;
			told->color[1] = 0.19f;
			told->color[2] = 0.15f;
			told->rough = 0.7f;
		}
		else if (y < 0.0f)
		{
			static const float rust[3] = { 0.330f, 0.215f, 0.150f };

			mix(told->color, rust, 0.65f * (1.0f - smooth_step(0.002f, 0.010f, fabsf(x))) * (1.0f - smooth_step(0.0f, 0.13f, -y)));
		}
	}
}

// Which pieces are near each coarse cell, and which of their segments: once
// to count them, once to write them down
static bool list_pieces(wood_t *wood)
{
	size_t cells = (size_t)wood->counts[0] * (size_t)wood->counts[1] * (size_t)wood->counts[2];
	uint32_t *last = malloc(cells * sizeof(*last));
	uint32_t *entry = calloc(cells, sizeof(*entry));
	float most_join = 0.0f;

	wood->starts = calloc(cells + 1, sizeof(*wood->starts));
	if (last == NULL || entry == NULL || wood->starts == NULL)
	{
		free(last);
		free(entry);
		return false;
	}
	// (what a piece grows out of has to be near wherever the two are blended)
	for (int p = 0; p < wood->piece_count; p++)
	{
		most_join = fmaxf(most_join, wood->pieces[p].plan.join);
	}
	for (int pass = 0; pass < 2; pass++)
	{
		memset(last, 0xFF, cells * sizeof(*last));
		for (int p = 0; p < wood->piece_count; p++)
		{
			const wood_piece_t *piece = &wood->pieces[p];

			for (int s = 0; s < piece->segment_count; s++)
			{
				const wood_knot_t *a = &piece->knots[s], *b = &piece->knots[s + 1];
				float reach = FAR_OFF + most_join + reach_of(piece, fmaxf(a->radius, b->radius));
				int from[3], to[3];

				for (int k = 0; k < 3; k++)
				{
					from[k] = (int)fmaxf((fminf(a->at[k], b->at[k]) - reach - wood->low[k]) / CELL, 0.0f);
					to[k] = (int)fminf((fmaxf(a->at[k], b->at[k]) + reach - wood->low[k]) / CELL, (float)(wood->counts[k] - 1));
				}
				for (int z = from[2]; z <= to[2]; z++)
				{
					for (int y = from[1]; y <= to[1]; y++)
					{
						for (int x = from[0]; x <= to[0]; x++)
						{
							size_t cell = (size_t)x + (size_t)wood->counts[0] * ((size_t)y + (size_t)wood->counts[1] * (size_t)z);

							if (last[cell] != (uint32_t)p)
							{
								last[cell] = (uint32_t)p;
								if (pass == 0)
								{
									wood->starts[cell + 1]++;
								}
								else
								{
									uint32_t *near = &wood->lists[(wood->starts[cell] + entry[cell]++) * 3];

									near[0] = (uint32_t)p;
									near[1] = near[2] = (uint32_t)s;
								}
							}
							else if (pass == 1)
							{
								wood->lists[(wood->starts[cell] + entry[cell] - 1) * 3 + 2] = (uint32_t)s;
							}
						}
					}
				}
			}
		}
		if (pass == 0)
		{
			for (size_t c = 0; c < cells; c++)
			{
				wood->starts[c + 1] += wood->starts[c];
			}
			wood->lists = malloc(((size_t)wood->starts[cells] + 1) * 3 * sizeof(*wood->lists));
			if (wood->lists == NULL)
			{
				free(last);
				free(entry);
				return false;
			}
		}
	}
	free(last);
	free(entry);
	return true;
}

bool wood_create(wood_t *wood, const rock_wood_t *plans, int count, const float (*nails)[3], int nail_count)
{
	memset(wood, 0, sizeof(*wood));
	wood->pieces = calloc((size_t)count, sizeof(*wood->pieces));
	if (wood->pieces == NULL)
	{
		return false;
	}
	wood->nail_count = nail_count;
	memcpy(wood->nails, nails, (size_t)nail_count * sizeof(*nails));
	for (int i = 0; i < count; i++)
	{
		wood_piece_t *piece = &wood->pieces[i];

		wood->piece_count = i + 1;
		if (!make_piece(piece, &plans[i]))
		{
			return false;
		}
	}
	wood_group_bounds(wood, 0, count, wood->low, wood->high);
	for (int k = 0; k < 3; k++)
	{
		wood->counts[k] = (int)((wood->high[k] - wood->low[k]) / CELL) + 1;
	}
	return list_pieces(wood);
}

void wood_destroy(wood_t *wood)
{
	for (int i = 0; i < wood->piece_count; i++)
	{
		free(wood->pieces[i].knots);
	}
	free(wood->pieces);
	free(wood->starts);
	free(wood->lists);
	memset(wood, 0, sizeof(*wood));
}
