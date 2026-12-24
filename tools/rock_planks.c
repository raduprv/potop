// Boards cut from a sheet of boards: see rock_planks.h

#include <stdlib.h>
#include <string.h>

#include "rock_noise.h"
#include "rock_planks.h"
#include "rock_sheet.h"

#define DEGREES 0.017453293f

// A sheet: strips side by side, each a board's face, all its height long.
// Widths are in 2048ths of its own, which is so many meters whatever its
// height: along the grain the boards need fewer texels
#define SHEET_METERS 1.28f
#define EDGES 2                            // the boards' narrow sides
#define END_WIDTH 48                       // the last column: the sawn ends, one over the other
#define END_COUNT 12                       // (the last: iron)
#define INSET 1.5f                         // kept off a strip's sides (2048ths)
#define MOST_NAILS 3

typedef struct
{
	float tall;                            // the meters up it
	int fronts;                            // with nails
	int plains;                            // without: rails, backs; they go on where they end
	int wides;                             // posts
	float front_width, plain_width, wide_width, edge_width;
	int nail_count;
	float nail_marks[MOST_NAILS];          // where on a front its nails are, from its foot (meters)
} sheet_t;

static const sheet_t sheets[] =
{
	[PLANKS_LOW] = { 1.28f, 10, 3, 2, 120.0f, 120.0f, 188.0f, 32.0f, 2, { 0.27f, 0.80f } },
	[PLANKS_TALL] = { 2.10f, 7, 2, 1, 206.0f, 150.0f, 200.0f, 29.0f, 3, { 0.27f, 0.95f, 1.62f } },
};

typedef enum
{
	STRIP_FRONT,
	STRIP_PLAIN,
	STRIP_WIDE,
	STRIP_EDGE,
} strip_kind_t;

typedef struct
{
	strip_kind_t kind;
	float left;                            // 2048ths
	float width;
	uint32_t seed;
} strip_t;

static int strip_count(const sheet_t *sheet)
{
	return sheet->fronts + sheet->plains + sheet->wides + EDGES;
}

static strip_t strip_of(const sheet_t *sheet, int which)
{
	const int counts[4] = { sheet->fronts, sheet->plains, sheet->wides, EDGES };
	const float widths[4] = { sheet->front_width, sheet->plain_width, sheet->wide_width, sheet->edge_width };
	strip_t strip = { .seed = 700u + 13u * (uint32_t)which };
	int kind = 0;

	while (kind < 3 && which >= counts[kind])
	{
		strip.left += (float)counts[kind] * widths[kind];
		which -= counts[kind++];
	}
	strip.kind = (strip_kind_t)kind;
	strip.left += (float)which * widths[kind];
	strip.width = widths[kind];
	return strip;
}

// A front's nail, off its middle: by its half width
static float nail_across(uint32_t seed, int nail)
{
	return 0.26f * random_signed(seed, 900u + (uint32_t)nail);
}

// ---------------------------------------------------------------------------
// The sheet's picture

// A board's face at a place: x from its middle, s from its foot (meters)
static texel_t board_texel(const sheet_t *sheet, const strip_t *strip, float half, float x, float s)
{
	static const float silver[3] = { 0.590f, 0.570f, 0.530f }, warm[3] = { 0.560f, 0.450f, 0.330f }, brown[3] = { 0.380f, 0.300f, 0.225f };
	static const float black[3] = { 0.090f, 0.075f, 0.065f }, knot[3] = { 0.270f, 0.180f, 0.115f }, stain[3] = { 0.250f, 0.225f, 0.205f };
	static const float rust[3] = { 0.360f, 0.215f, 0.130f }, iron[3] = { 0.235f, 0.180f, 0.155f }, green[3] = { 0.330f, 0.350f, 0.220f };
	uint32_t seed = strip->seed;
	texel_t texel = { 0 };
	bool wide = strip->kind == STRIP_WIDE;
	float bend = 0.0f;                     // the rings, bent round its knots
	float in_knot = 0.0f, knot_rings = 0.0f, knot_rim = 0.0f, knot_heart = 0.0f;
	float shift = 0.0f;                    // the grain aside, round them
	float ring, late, spacing, age, fiber, finer, streak, crack = 0.0f;
	float grain_x;
	int knots = strip->kind == STRIP_EDGE ? 0 : (int)(random_of(seed, 1u) * (wide ? 3.4f : 2.7f) * sqrtf(sheet->tall / SHEET_METERS));

	for (int k = 0; k < knots; k++)
	{
		uint32_t own = seed + 40u * (uint32_t)(k + 1);
		float size = 0.0045f + 0.0085f * random_of(own, 1u) * random_of(own, 1u) + (wide ? 0.004f : 0.0f);
		float dx = x - half * 0.75f * random_signed(own, 2u);
		float ds = s - sheet->tall * ((float)k + 0.15f + 0.7f * random_of(own, 3u)) / (float)knots;
		float off = sqrtf(dx * dx + ds * ds * 0.62f) * (1.0f + 0.30f * noise(dx * 110.0f, ds * 110.0f, 0.5f, own + 4u) + 0.10f * noise(dx * 400.0f, ds * 400.0f, 0.5f, own + 9u));
		float near = expf(-(dx * dx / (size * size * 7.0f) + ds * ds / (size * size * 40.0f)));

		bend += near * size * 1.5f;
		shift += (dx > 0.0f ? -1.0f : 1.0f) * near * size * 0.9f * smooth_step(0.0f, size, fabsf(dx));
		if (off < size * 1.35f)
		{
			in_knot = fmaxf(in_knot, 1.0f - smooth_step(size * 0.92f, size * 1.05f, off));
			knot_rim = fmaxf(knot_rim, 1.0f - smooth_step(0.0f, size * 0.28f, fabsf(off - size)));
			knot_rings = 0.5f + 0.5f * noise(off * 900.0f, 0.5f, 0.5f, own + 7u) + 0.30f * noise(dx * 420.0f, ds * 420.0f, 0.5f, own + 8u);
			knot_heart = 1.0f - smooth_step(0.0f, size * 0.8f, off);
			// (dried and split, from its heart out, this way more than that)
			{
				float turn = atan2f(ds, dx);
				float ray = fabsf(noise(cosf(turn) * 1.9f, sinf(turn) * 1.9f, off * 120.0f, own + 6u));

				crack = fmaxf(crack, 0.75f * (1.0f - smooth_step(0.02f, 0.02f + 0.0004f / fmaxf(off, 0.0008f), ray)) * (1.0f - smooth_step(size * 0.55f, size * 0.95f, off)) * smooth_step(0.004f, 0.008f, size));
			}
		}
	}
	grain_x = x + shift;
	// The rings, as a flat cut through the trunk shows them: arches where it
	// runs along one, close lines toward the sides
	{
		float heart = half * 0.9f * random_signed(seed, 2u);
		float deep = 0.020f + 0.050f * random_of(seed, 3u) + 0.022f * noise(s * 1.7f, 0.5f, 0.5f, seed + 4u) + 0.010f * noise(s * 5.0f, 0.5f, 0.5f, seed + 5u) + (wide ? 0.03f : 0.0f);
		float aside = grain_x - heart + 0.0025f * noise(grain_x * 30.0f, s * 4.0f, 0.5f, seed + 6u);

		spacing = 0.0026f + 0.0024f * random_of(seed, 7u);
		ring = (sqrtf(aside * aside + deep * deep) + bend) / spacing + 0.35f * noise(grain_x * 60.0f, s * 7.0f, 0.5f, seed + 8u);
		if (strip->kind == STRIP_EDGE)
		{
			ring = grain_x / spacing + 1.2f * noise(s * 3.0f, 0.5f, 0.5f, seed + 8u);
		}
		ring -= floorf(ring);
		late = smooth_step(0.35f, 0.86f, ring) * (1.0f - smooth_step(0.90f, 1.0f, ring));
	}
	fiber = noise(grain_x * 430.0f, s * 8.0f, 0.5f, seed + 9u);
	finer = noise(grain_x * 790.0f, s * 30.0f, 0.5f, seed + 10u);
	streak = noise(grain_x * 130.0f, s * 1.3f, 0.5f, seed + 11u) + 0.5f * noise(grain_x * 260.0f, s * 3.1f, 0.5f, seed + 12u);
	age = clamped(0.52f + 0.55f * random_of(seed, 13u) + 0.30f * noise(x * 14.0f, s * 1.9f, 0.5f, seed + 14u) + 0.12f * streak);
	// The cracks it dried with, along the grain; the hair-thin ones between
	{
		int cracks = strip->kind == STRIP_EDGE ? 2 : (wide ? 9 : 4 + (int)(4.0f * random_of(seed, 15u)));
		float hair = fabsf(noise(grain_x * 170.0f, s * 3.4f, 0.5f, seed + 16u));
		float where = smooth_step(0.0f, 0.5f, noise(x * 25.0f, s * 2.3f, 0.5f, seed + 17u));

		for (int c = 0; c < cracks; c++)
		{
			uint32_t own = seed + 300u + 20u * (uint32_t)c;
			float length = 0.07f + 0.42f * random_of(own, 1u) * random_of(own, 2u) + (wide ? 0.12f : 0.0f);
			float t = (s - (sheet->tall - length) * random_of(own, 3u)) / length;
			float width, off;

			if (t <= 0.0f || t >= 1.0f)
			{
				continue;
			}
			width = (0.0005f + 0.0013f * random_of(own, 4u) * random_of(own, 4u) + (wide ? 0.0010f : 0.0f)) * powf(4.0f * t * (1.0f - t), 0.6f) * (1.0f + 0.5f * noise(s * 70.0f, 0.5f, 0.5f, own + 5u));
			off = fabsf(grain_x - half * 0.88f * random_signed(own, 6u) - 0.0030f * noise(s * 6.0f, 0.5f, 0.5f, own + 7u) - 0.0006f * noise(s * 45.0f, 0.5f, 0.5f, own + 8u));
			crack = fmaxf(crack, 1.0f - smooth_step(width * 0.45f, width * 0.45f + 0.0009f, off));
		}
		crack = fmaxf(crack, 0.60f * where * (1.0f - smooth_step(0.0f, 0.10f, hair)));
	}
	// Its relief: the soft wood between the rings gone, the fibers standing out
	texel.height = 0.00055f * late * (0.5f + 0.5f * age) + 0.00026f * fiber + 0.00017f * finer + 0.00025f * streak - 0.0030f * crack;
	texel.height += in_knot * (0.0007f + 0.00015f * knot_rings - 0.00055f * late) - 0.0006f * knot_rim * (1.0f - in_knot);
	if (wide)
	{
		// (hewn: the ax's flats)
		texel.height += 0.0016f * facet_noise(x * 22.0f, s * 9.0f, 0.5f, seed + 18u);
	}
	// Its color: silver where the sun and the rain had it long, the dirt in
	// the soft wood; warm, its rings dark, where not
	memcpy(texel.color, warm, sizeof(texel.color));
	mix(texel.color, brown, 0.62f * late);
	{
		float old[3] = { silver[0], silver[1], silver[2] };

		mix(old, brown, 0.50f * (1.0f - late) * (0.65f + 0.35f * streak));
		mix(texel.color, old, age);
	}
	mix(texel.color, stain, 0.55f * smooth_step(0.15f, 0.75f, noise(grain_x * 55.0f, s * 1.0f, 0.5f, seed + 20u) + 0.35f * noise(x * 20.0f, s * 9.0f, 0.5f, seed + 21u)));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= (1.0f + 0.20f * fiber + 0.20f * finer + 0.10f * streak) * (1.0f + 0.10f * random_signed(seed, 22u));
	}
	{
		float knot_color[3] = { knot[0], knot[1], knot[2] };

		mix(knot_color, warm, 0.45f * (1.0f - knot_heart) * (1.0f - 0.4f * age));
		mix(knot_color, silver, 0.30f * age);
		mix(knot_color, black, clamped(0.30f * knot_rings + 0.35f * knot_heart));
		mix(texel.color, knot_color, 0.88f * in_knot);
		mix(texel.color, black, 0.55f * knot_rim * clamped(0.55f + 0.6f * noise(x * 260.0f, s * 260.0f, 0.5f, seed + 35u)));
	}
	texel.rough = 0.90f - 0.10f * late + 0.05f * fiber;
	// A worm's holes
	for (int w = 0; w < 5 && strip->kind != STRIP_EDGE; w++)
	{
		uint32_t own = seed + 600u + 10u * (uint32_t)w;
		float dx = x - half * 0.8f * random_signed(own, 1u);
		float ds = s - sheet->tall * (random_of(seed, 23u) * 0.7f + 0.25f * random_of(own, 2u));
		float hole = 1.0f - smooth_step(0.0007f, 0.0013f, sqrtf(dx * dx + ds * ds));

		if (random_of(seed, 24u) < 0.3f)
		{
			crack = fmaxf(crack, hole);
			texel.height -= 0.002f * hole;
		}
	}
	// Its edges: knocked about, grayer
	{
		float in = half - fabsf(x);
		float nicked = 1.0f - smooth_step(0.0f, 0.0022f + 0.0040f * fmaxf(noise(s * 38.0f, x > 0.0f ? 3.0f : 9.0f, 0.5f, seed + 25u), 0.0f), in);

		texel.height -= 0.0011f * nicked;
		mix(texel.color, silver, 0.30f * nicked * age);
		mix(texel.color, stain, 0.30f * (1.0f - smooth_step(0.0f, 0.004f, in)) * clamped(0.5f + noise(s * 21.0f, 1.5f, 0.5f, seed + 26u)));
	}
	// The ground's damp, up its foot; green in it
	if (strip->kind == STRIP_FRONT || wide)
	{
		float up = s + 0.05f * noise(x * 40.0f, s * 3.0f, 0.5f, seed + 27u) + 0.03f * streak;

		mix(texel.color, stain, 0.55f * (1.0f - smooth_step(0.03f, 0.22f, up)));
		mix(texel.color, green, 0.50f * (1.0f - smooth_step(0.05f, 0.34f, up)) * smooth_step(-0.2f, 0.5f, noise(x * 90.0f, s * 60.0f, 0.5f, seed + 28u) + 0.5f * noise(x * 300.0f, s * 220.0f, 0.5f, seed + 29u)));
	}
	mix(texel.color, black, 0.88f * crack);
	// Its nails: a dent, the head, rust that ran down the fibers
	for (int n = 0; n < sheet->nail_count && strip->kind == STRIP_FRONT; n++)
	{
		float dx = x - half * nail_across(seed, n), ds = s - sheet->nail_marks[n];
		float off = sqrtf(dx * dx + ds * ds);
		float run = 0.05f + 0.10f * random_of(seed, 30u + (uint32_t)n);
		float across = fabsf(dx + 0.0015f * noise(s * 30.0f, 0.5f, 0.5f, seed + 32u)) / (0.0045f + 0.030f * fmaxf(-ds, 0.0f));
		float ran = ds < 0.0f ? (1.0f - smooth_step(0.3f, 1.0f, across)) * (1.0f - smooth_step(0.0f, run, -ds)) : 0.0f;
		float round = 1.0f - smooth_step(0.004f, 0.013f, off + 0.0015f * fiber);
		float head = 1.0f - smooth_step(0.0041f, 0.0047f, off);

		mix(texel.color, stain, 0.55f * fmaxf(ran, round));
		mix(texel.color, rust, clamped(0.70f * ran * (0.75f + 0.5f * fiber) + 0.45f * round));
		texel.height -= 0.0009f * (1.0f - smooth_step(0.0045f, 0.0085f, off)) * (1.0f - head);
		if (head > 0.0f)
		{
			float speck = noise(dx * 900.0f, ds * 900.0f, 0.5f, seed + 34u);

			mix(texel.color, iron, head);
			mix(texel.color, rust, head * clamped(0.35f + 0.6f * speck));
			texel.height += (0.0009f - texel.height + 0.0001f * speck) * head;
			texel.rough += (0.62f - texel.rough) * head;
		}
	}
	return texel;
}

// A sawn end: x across the board (its longer way), y through it
static texel_t end_texel(int which, float x, float y)
{
	static const float gray[3] = { 0.430f, 0.400f, 0.355f }, dark[3] = { 0.215f, 0.180f, 0.150f }, iron[3] = { 0.250f, 0.185f, 0.150f }, rust[3] = { 0.360f, 0.215f, 0.130f };
	uint32_t seed = 1500u + 17u * (uint32_t)which;
	texel_t texel = { .rough = 0.92f };

	if (which == END_COUNT - 1)
	{
		float speck = noise(x * 700.0f, y * 700.0f, 0.5f, seed);

		memcpy(texel.color, iron, sizeof(iron));
		mix(texel.color, rust, clamped(0.35f + 0.6f * speck));
		texel.height = 0.0001f * speck;
		texel.rough = 0.62f;
	}
	else
	{
		float dx = x - 0.045f * random_signed(seed, 1u), dy = y + 0.018f + 0.05f * random_of(seed, 2u);
		float off = sqrtf(dx * dx + dy * dy) + 0.0012f * noise(x * 90.0f, y * 90.0f, 0.5f, seed + 3u);
		float ring = off / 0.0034f - floorf(off / 0.0034f);
		float late = smooth_step(0.3f, 0.85f, ring) * (1.0f - smooth_step(0.9f, 1.0f, ring));
		float ray = 1.0f - smooth_step(0.0f, 0.10f, fabsf(noise(atan2f(dy, dx) * 9.0f, off * 14.0f, 0.5f, seed + 4u)));
		float speck = noise(x * 750.0f, y * 750.0f, 0.5f, seed + 5u);

		memcpy(texel.color, gray, sizeof(gray));
		mix(texel.color, dark, clamped(0.50f * (1.0f - late) + 0.25f * speck + 0.75f * ray));
		texel.height = 0.0004f * late + 0.0002f * speck - 0.0016f * ray;
	}
	return texel;
}

texel_t plain_board_texel(uint32_t seed, float half, float x, float s)
{
	static const sheet_t any = { .tall = PLAIN_BOARD_TALL };
	const strip_t strip = { .kind = STRIP_PLAIN, .seed = seed };
	texel_t made = board_texel(&any, &strip, half, x, s);

	if (s > PLAIN_BOARD_TALL - 0.16f)
	{
		made = blended(made, board_texel(&any, &strip, half, x, s - PLAIN_BOARD_TALL), smooth_step(PLAIN_BOARD_TALL - 0.16f, PLAIN_BOARD_TALL, s));
	}
	return made;
}

texel_t board_end_texel(int which, float x, float y)
{
	return end_texel(which % BOARD_END_KINDS, x, y);
}

// The whole of it
static texel_t sheet_texel(const void *of, float across, float s)
{
	const sheet_t *sheet = of;
	float place = across * 2048.0f / SHEET_METERS;
	texel_t made = { 0 };
	bool found = false;

	for (int which = 0; which < strip_count(sheet) && !found; which++)
	{
		strip_t strip = strip_of(sheet, which);

		if (place >= strip.left && place < strip.left + strip.width)
		{
			float half = 0.5f * strip.width * SHEET_METERS / 2048.0f;
			float x = (place - strip.left) * SHEET_METERS / 2048.0f - half;

			made = board_texel(sheet, &strip, half, x, s);
			if (strip.kind != STRIP_FRONT && s > sheet->tall - 0.16f && strip.kind != STRIP_WIDE)
			{
				// (it goes on where it ends: over into what is before its start)
				made = blended(made, board_texel(sheet, &strip, half, x, s - sheet->tall), smooth_step(sheet->tall - 0.16f, sheet->tall, s));
			}
			found = true;
		}
	}
	if (!found)
	{
		float high = sheet->tall / (float)END_COUNT;
		int which = (int)(s / high);

		which = which < END_COUNT ? which : END_COUNT - 1;
		made = end_texel(which, s - ((float)which + 0.5f) * high, (place - (2048.0f - END_WIDTH)) * SHEET_METERS / 2048.0f);
	}
	return made;
}

// ---------------------------------------------------------------------------
// The boards

typedef struct
{
	const rock_wood_t *plan;
	float way[3], right[3], up[3];
	float length;
	float bow, side_bow;
} board_t;

// Lies as rock_wood.c's: the same line gives the same board
static board_t make_board(const rock_wood_t *plan)
{
	board_t board = { .plan = plan };
	float by[3] = { 0.0f, 1.0f, 0.0f };

	for (int k = 0; k < 3; k++)
	{
		board.way[k] = plan->points[1][k] - plan->points[0][k];
	}
	board.length = sqrtf(dot(board.way, board.way));
	unit(board.way);
	if (fabsf(board.way[1]) > 0.8f)
	{
		by[1] = 0.0f;
		by[2] = 1.0f;
	}
	cross(by, board.way, board.right);
	unit(board.right);
	cross(board.way, board.right, board.up);
	board.bow = plan->bow >= 0.0f ? plan->bow : 0.012f * board.length * random_signed(plan->seed, 40u);
	board.side_bow = 0.010f * board.length * random_signed(plan->seed, 41u);
	return board;
}

// From a board's own directions, turned as it is there, to the world's
static void turned(const board_t *board, float s, float x, float y, float out[3])
{
	float share = clamped(s / board->length);
	float turn = (board->plan->roll + board->plan->twist * (share - 0.5f)) * DEGREES;
	float side = x * cosf(turn) - y * sinf(turn), over = x * sinf(turn) + y * cosf(turn);

	for (int k = 0; k < 3; k++)
	{
		out[k] = board->right[k] * side + board->up[k] * over;
	}
}

static void put_board(const board_t *board, float s, float x, float y, float out[3])
{
	const rock_wood_t *plan = board->plan;
	float share = clamped(s / board->length);

	y += board->bow * 4.0f * share * (1.0f - share);
	x += board->side_bow * 4.0f * share * (1.0f - share) + 0.04f * plan->width * plan->rough * noise(s * 2.1f, 0.5f, 0.5f, plan->seed + 42u);
	turned(board, s, x, y, out);
	for (int k = 0; k < 3; k++)
	{
		out[k] += plan->points[0][k] + board->way[k] * s;
	}
}

static float half_width(const board_t *board, float s, float side)
{
	const rock_wood_t *plan = board->plan;
	float share = clamped(s / board->length);

	return 0.5f * plan->width * (1.0f + plan->rough * (0.05f * noise(s * 1.7f, 1.5f, 0.5f, plan->seed + 43u) + 0.035f * noise(s * 9.0f, side * 5.0f, 0.5f, plan->seed + 46u)
		+ 0.05f * (1.0f - 2.0f * share) * random_signed(plan->seed, 44u)));
}

static float half_thick(const board_t *board, float s)
{
	return 0.5f * board->plan->thick * (1.0f + 0.14f * board->plan->rough * noise(s * 2.7f, 0.5f, 0.5f, board->plan->seed + 45u));
}

// How much of an end is gone, by where across it (-1..1)
static float end_short(const board_t *board, int end, float across, bool back)
{
	const rock_wood_t *plan = board->plan;
	uint32_t seed = plan->seed + 100u * (uint32_t)(end + 1);
	float x = across * 0.5f * plan->width;

	if (plan->ends[end] == WOOD_POINT)
	{
		return fabsf(x - 0.10f * plan->width * random_signed(seed, 4u)) * (1.0f + 0.35f * random_signed(seed, 5u));
	}
	if (plan->ends[end] == WOOD_BROKEN)
	{
		return plan->width * (0.35f + 0.35f * across * (random_of(seed, 6u) > 0.5f ? 1.0f : -1.0f) + 0.75f * random_of(seed, 20u + (uint32_t)(int)((across + 1.0f) * 20.0f)) + (back ? 0.15f : 0.0f));
	}
	if (plan->nails[0] <= 0.0f && plan->thick <= 0.05f)
	{
		return 0.0f; // (a rail: it meets the next piece's)
	}
	return 0.12f * random_signed(seed, 7u) * x + 0.05f * plan->thick;
}

// Along a board, where on its strip (0..1, or on past 1)
static float strip_along(const sheet_t *sheet, const rock_wood_t *plan, const strip_t *strip, float s, float start)
{
	if (strip->kind == STRIP_FRONT)
	{
		// (its nails at the strip's: stretched a little between them)
		float before = 0.0f, mark = 0.0f;

		for (int n = 0; n < sheet->nail_count && plan->nails[n] > 0.0f; n++)
		{
			if (s <= plan->nails[n])
			{
				return fmaxf((mark + (s - before) * (sheet->nail_marks[n] - mark) / (plan->nails[n] - before)) / sheet->tall, 0.001f);
			}
			before = plan->nails[n];
			mark = sheet->nail_marks[n];
		}
		return fminf((mark + s - before) / sheet->tall, 0.999f);
	}
	return strip->kind == STRIP_WIDE ? fminf(fmaxf(s / sheet->tall, 0.001f), 0.999f) : s / sheet->tall + start;
}

#define MOST_COLUMNS 11
#define MOST_RINGS 16

static void add_board(prop_mesh_t *mesh, const sheet_t *sheet, const rock_wood_t *plan, int level)
{
	static const int ring_counts[PLANKS_LEVELS] = { 9, 5, 3, 2 };
	board_t board = make_board(plan);
	bool nailed = plan->nails[0] > 0.0f, post = !nailed && plan->thick > 0.05f;
	bool broken = plan->ends[1] == WOOD_BROKEN || plan->ends[0] == WOOD_BROKEN, pointed = plan->ends[1] == WOOD_POINT;
	bool beveled = level == 0;
	int rings = ring_counts[level] + (level < 2 && board.length > 1.6f ? ring_counts[level] / 2 : 0);
	int inner = broken ? (level == 0 ? 7 : (level == 1 ? 3 : 1)) : (pointed || level == 0 ? 1 : 0);
	int columns = inner + 2 + (beveled ? 2 : 0);
	uint32_t edge_rows[2][2][MOST_RINGS];  // side, front or back
	float at[2][MOST_COLUMNS];             // -1..1 across
	float ends[2][2][MOST_COLUMNS][3];     // which end, front or back
	uint32_t pick = hash(plan->seed, 77u, 0u, 0u);

	for (int c = 0; c < columns; c++)
	{
		float bevel = fminf(0.0035f / (0.5f * plan->width), 0.25f);

		if (beveled)
		{
			at[0][c] = c == 0 ? -1.0f : (c == columns - 1 ? 1.0f : -1.0f + bevel + (2.0f - 2.0f * bevel) * (float)(c - 1) / (float)(columns - 3));
		}
		else
		{
			at[0][c] = -1.0f + 2.0f * (float)c / (float)(columns - 1);
		}
		if (pointed && inner == 1 && c == columns / 2)
		{
			// (a picket's tip is a corner of it)
			at[0][c] = 0.20f * random_signed(plan->seed + 200u, 4u);
		}
		at[1][c] = at[0][c];
	}
	// Its two faces: from the front, and from the back
	for (int back = 0; back < 2; back++)
	{
		strip_t strip = strip_of(sheet, back == 0 && nailed ? (int)(pick % (uint32_t)sheet->fronts) : (post ? sheet->fronts + sheet->plains + (int)((pick >> 5) + (uint32_t)back) % sheet->wides : sheet->fronts + (int)((pick >> 8) + (uint32_t)back) % sheet->plains));
		float start = random_of(plan->seed, 78u + (uint32_t)back);
		float facing = back == 0 ? 1.0f : -1.0f;
		uint32_t rows[MOST_RINGS][MOST_COLUMNS];

		for (int j = 0; j < rings; j++)
		{
			for (int c = 0; c < columns; c++)
			{
				float across = at[back][c];
				float from = end_short(&board, 0, across, back != 0), to = board.length - end_short(&board, 1, across, back != 0);
				float s = from + (to - from) * (float)j / (float)(rings - 1);
				float half = half_width(&board, s, across < 0.0f ? -1.0f : 1.0f), thick = half_thick(&board, s);
				bool outer = beveled && (c == 0 || c == columns - 1);
				float bevel = fminf(0.0035f, 0.35f * thick);
				float cup = post ? 0.0f : 0.0016f * random_signed(plan->seed, 79u) * (1.0f - across * across) * facing;
				float position[3], normal[3], tangent[3];

				put_board(&board, s, across * half, facing * (thick - (outer ? bevel : 0.0f)) + cup * facing, position);
				turned(&board, s, outer ? across * 0.75f : (beveled ? 0.12f * across : 0.0f), facing, normal);
				{
					// (bent as the board is)
					float lean = -board.bow * 4.0f * (1.0f - 2.0f * clamped(s / board.length)) / board.length * facing;

					for (int k = 0; k < 3; k++)
					{
						normal[k] += board.way[k] * lean;
					}
				}
				turned(&board, s, facing, 0.0f, tangent);
				rows[j][c] = add_vertex(mesh, position, normal, tangent,
					(strip.left + INSET + (strip.width - 2.0f * INSET) * (0.5f + 0.5f * across * facing)) / 2048.0f, strip_along(sheet, plan, &strip, s, start));
				if (j == 0 || j == rings - 1)
				{
					memcpy(ends[j == 0 ? 0 : 1][back][c], position, sizeof(position));
				}
			}
			edge_rows[0][back][j] = rows[j][0];
			edge_rows[1][back][j] = rows[j][columns - 1];
		}
		for (int j = 0; j + 1 < rings; j++)
		{
			for (int c = 0; c + 1 < columns; c++)
			{
				add_quad(mesh, rows[j][c], rows[j][c + 1], rows[j + 1][c + 1], rows[j + 1][c]);
			}
		}
	}
	// Its two sides
	for (int side = 0; side < 2; side++)
	{
		strip_t strip = strip_of(sheet, post ? sheet->fronts + sheet->plains + (int)((pick >> 11) + (uint32_t)side) % sheet->wides : sheet->fronts + sheet->plains + sheet->wides + (int)((pick >> 14) + (uint32_t)side) % EDGES);
		float out = side == 0 ? -1.0f : 1.0f;
		float start = random_of(plan->seed, 82u + (uint32_t)side);
		uint32_t before[2] = { 0, 0 };

		for (int j = 0; j < rings; j++)
		{
			uint32_t now[2];

			for (int back = 0; back < 2; back++)
			{
				const object_file_vertex_t *face = &mesh->vertices[edge_rows[side][back][j]];
				float position[3], normal[3], tangent[3];
				float s;

				memcpy(position, face->position, sizeof(position));
				s = clamped(((position[0] - plan->points[0][0]) * board.way[0] + (position[1] - plan->points[0][1]) * board.way[1] + (position[2] - plan->points[0][2]) * board.way[2]) / board.length) * board.length;
				turned(&board, s, out, beveled ? (back == 0 ? 0.25f : -0.25f) : 0.0f, normal);
				turned(&board, s, 0.0f, -out, tangent);
				// (across it: from the front to the back on its right side, the other way on its left)
				now[back] = add_vertex(mesh, position, normal, tangent, (strip.left + INSET + (strip.width - 2.0f * INSET) * ((back == 0) == (side == 1) ? 0.0f : 1.0f)) / 2048.0f, strip_along(sheet, plan, &strip, s, start));
			}
			if (j > 0)
			{
				add_quad(mesh, before[0], now[0], now[1], before[1]);
			}
			before[0] = now[0];
			before[1] = now[1];
		}
	}
	// Its ends (the foot is in the grass: up close alone)
	for (int end = level == 0 || !nailed ? 0 : 1; end < 2; end++)
	{
		int patch = (int)((pick >> 17) + (uint32_t)end * 5u) % (END_COUNT - 1);
		float middle = ((float)patch + 0.5f) / (float)END_COUNT;

		for (int c = 0; c + 1 < columns; c++)
		{
			uint32_t corners[4];
			float one[3], other[3], normal[3], tangent[3];

			for (int k = 0; k < 3; k++)
			{
				one[k] = ends[end][0][c + 1][k] - ends[end][0][c][k];
				other[k] = ends[end][1][c][k] - ends[end][0][c][k];
			}
			cross(one, other, normal);
			if (dot(normal, board.way) * (end == 0 ? -1.0f : 1.0f) < 0.0f)
			{
				for (int k = 0; k < 3; k++)
				{
					normal[k] = -normal[k];
				}
			}
			for (int k = 0; k < 3; k++)
			{
				tangent[k] = other[k];
			}
			for (int q = 0; q < 4; q++)
			{
				int back = q >= 2 ? 1 : 0, column = q == 0 || q == 3 ? c : c + 1;

				corners[q] = add_vertex(mesh, ends[end][back][column], normal, tangent, (2048.0f - END_WIDTH + 3.0f + (END_WIDTH - 6.0f) * (float)back) / 2048.0f,
					middle + at[back][column] * fminf(0.5f * plan->width / sheet->tall, 0.44f / (float)END_COUNT));
			}
			add_quad(mesh, corners[0], corners[1], corners[2], corners[3]);
		}
	}
	// Its nails' heads
	for (int n = 0; n < sheet->nail_count && level == 0 && nailed && plan->nails[n] > 0.0f; n++)
	{
		strip_t strip = strip_of(sheet, (int)(pick % (uint32_t)sheet->fronts));
		float x = nail_across(strip.seed, n), s = plan->nails[n];
		float thick = half_thick(&board, s);
		float cup = 0.0016f * random_signed(plan->seed, 79u) * (1.0f - x * x);
		float v = ((float)END_COUNT - 0.5f) / (float)END_COUNT, u = (2048.0f - 0.5f * END_WIDTH) / 2048.0f;
		uint32_t first = 0;
		float position[3], normal[3], tangent[3];

		x *= half_width(&board, s, x < 0.0f ? -1.0f : 1.0f);
		put_board(&board, s, x, thick + cup + 0.0024f, position);
		turned(&board, s, 0.0f, 1.0f, normal);
		turned(&board, s, 1.0f, 0.0f, tangent);
		first = add_vertex(mesh, position, normal, tangent, u, v);
		for (int q = 0; q < 6; q++)
		{
			float turn = 1.0471976f * (float)q, dx = cosf(turn), ds = sinf(turn);

			put_board(&board, s + 0.0048f * ds, x + 0.0048f * dx, thick + cup - 0.0004f, position);
			turned(&board, s, dx, 0.8f, normal);
			for (int k = 0; k < 3; k++)
			{
				normal[k] += board.way[k] * ds;
			}
			add_vertex(mesh, position, normal, tangent, u + 0.006f * dx, v + 0.006f * ds);
		}
		for (uint32_t q = 0; q < 6; q++)
		{
			add_triangle(mesh, first, first + 1 + q, first + 1 + (q + 1) % 6);
		}
	}
}

bool planks_grow(planks_t which, const rock_wood_t *boards, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	// (a board at the third is as flat as its bow lets it be)
	static const float off[PLANKS_LEVELS] = { 0.0f, 0.004f, 0.008f, 0.014f };

	if (!sheet_mesh_start(mesh, (size_t)count * 1600, SHEET_METERS))
	{
		return false;
	}
	if (!sheet_paint(&sheets[which], sheet_texel, SHEET_METERS, sheets[which].tall, size, strip_count(&sheets[which]) + END_COUNT, textures))
	{
		prop_mesh_free(mesh);
		return false;
	}
	for (int level = 0; level < PLANKS_LEVELS; level++)
	{
		size_t before = mesh->index_count;

		for (int b = 0; b < count; b++)
		{
			add_board(mesh, &sheets[which], &boards[b], level);
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, off[level]);
		errors[level] = off[level];
	}
	return true;
}
