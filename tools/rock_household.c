// Wicker, sackcloth, firewood: see rock_household.h

#include <math.h>
#include <string.h>

#include "rock_household.h"
#include "rock_noise.h"
#include "rock_parts.h"

#define TURN 6.2831853f

// ---------------------------------------------------------------------------
// The sheet: strips side by side, all its height long (2048ths of 1.28 m).
// The wicker's, the cloths', the twig's two sides meet

#define SHEET_METERS 1.28f
#define SHEET_TALL POLES_SHEET_TALL

typedef enum
{
	WICKER,
	SACKCLOTH,
	LINEN,
	PRINTED,                               // sackcloth, an ear of wheat on it every 0.64 m
	SPLIT,                                 // wood split along its grain
	FLOUR,
	TWIG,
	STRIP_COUNT,
} strip_t;

static const float strip_widths[STRIP_COUNT] = { 320.0f, 320.0f, 320.0f, 320.0f, 180.0f, 58.0f, 40.0f };
#define POLES_LEFT 1558.0f
#define PRINT_EVERY 0.64f

static const poles_sheet_t household_poles = { SHEET_METERS, POLES_LEFT, true, false, { 1, 1, 0 }, { 40.0f, 290.0f, 0.0f }, { 0.0065f, 1e9f, 1e9f }, { 0.0f, 0.55f }, 1.0f, { 0.0f, 0.004f, 0.010f, 0.022f } };

static float strip_left(strip_t which)
{
	float left = 0.0f;

	for (int k = 0; k < (int)which; k++)
	{
		left += strip_widths[k];
	}
	return left;
}

#define STAKES 8                           // across the strip: an even number, for it to meet itself
#define ROWS 366                           // up it: an even number too

// Rods woven in front of one stake, behind the next
static texel_t wicker_texel(float turned, float s)
{
	static const float honey[3] = { 0.490f, 0.365f, 0.215f }, brown[3] = { 0.325f, 0.220f, 0.130f }, gray[3] = { 0.440f, 0.390f, 0.310f }, dark[3] = { 0.080f, 0.055f, 0.035f };
	texel_t texel = { .rough = 0.72f };
	float row_at = s / SHEET_TALL * ROWS + 0.12f * sinf(TURN * turned * 2.0f), stake_at = turned * STAKES;
	int row = (int)floorf(row_at), kind = ((row % ROWS) + ROWS) % ROWS;
	float across = row_at - (float)row - 0.5f, wave = cosf(0.5f * TURN * stake_at) * (row % 2 == 0 ? 1.0f : -1.0f);
	float rod = sqrtf(fmaxf(1.0f - 4.3f * across * across, 0.0f)), stake_x = stake_at - floorf(stake_at + 0.5f), stake = sqrtf(fmaxf(1.0f - 26.0f * stake_x * stake_x, 0.0f));
	float over = rod > 0.0f ? 0.0024f * wave + 0.0030f * rod : -0.0060f, under = stake > 0.0f ? 0.0030f * stake - 0.0010f : -0.0060f;
	float grain = noise(cosf(TURN * turned) * 9.0f, sinf(TURN * turned) * 9.0f, s * 900.0f, 21001u), tone = random_of(21100u + (uint32_t)kind, 1u), broad = noise(cosf(TURN * turned) * 0.9f, sinf(TURN * turned) * 0.9f, s * 5.0f, 21002u);

	texel.height = fmaxf(over, under);
	memcpy(texel.color, honey, sizeof(honey));
	mix(texel.color, brown, over > under ? clamped(0.95f * tone * tone + 0.15f * grain) : 0.55f);
	mix(texel.color, gray, clamped(0.25f + 0.55f * broad));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + 0.16f * grain;
	}
	// (dark between them)
	mix(texel.color, dark, 0.92f * (1.0f - smooth_step(-0.0032f, 0.0016f, texel.height)));
	return texel;
}

// c, d: the place round the strip's roll; threads so wide
static texel_t cloth_texel(strip_t which, float turned, float s)
{
	static const float tones[3][3] = { { 0.500f, 0.400f, 0.270f }, { 0.620f, 0.580f, 0.490f }, { 0.515f, 0.415f, 0.285f } }, dark[3] = { 0.130f, 0.095f, 0.060f }, dirt[3] = { 0.275f, 0.215f, 0.150f }, flour[3] = { 0.700f, 0.680f, 0.630f }, ink[3] = { 0.120f, 0.170f, 0.255f };
	bool fine = which == LINEN;
	float threads = fine ? 116.0f : 80.0f, pitch = strip_widths[which] * SHEET_METERS / 2048.0f / threads, tall = floorf(SHEET_TALL / pitch * 0.5f) * 2.0f;
	uint32_t seed = 22000u + 100u * (uint32_t)(which - SACKCLOTH);
	float print = 0.0f;
	texel_t texel = { .rough = 0.96f };
	float c = 0.0318f * cosf(TURN * turned), d = 0.0318f * sinf(TURN * turned);
	float wander = 0.30f * noise(c * 40.0f, d * 40.0f, s * 40.0f, seed + 1u);
	float warp_at = turned * threads + wander, weft_at = s / SHEET_TALL * tall + wander;
	int warp_which = (int)floorf(warp_at), weft_which = (int)floorf(weft_at);
	float warp_x = warp_at - (float)warp_which - 0.5f, weft_x = weft_at - (float)weft_which - 0.5f;
	uint32_t warp_id = (uint32_t)(((warp_which % (int)threads) + (int)threads) % (int)threads), weft_id = (uint32_t)(((weft_which % (int)tall) + (int)tall) % (int)tall);
	float warp_thick = 0.75f + 0.45f * random_of(seed + 2u, warp_id), weft_thick = 0.75f + 0.45f * random_of(seed + 3u, weft_id);
	bool warp_over = ((warp_which + weft_which) & 1) == 0;
	float warp = 1.0f - 3.2f * warp_x * warp_x / warp_thick, weft = 1.0f - 3.2f * weft_x * weft_x / weft_thick;
	float high = fmaxf(warp + (warp_over ? 0.45f : -0.25f), weft + (warp_over ? -0.25f : 0.45f));
	float broad = noise(c * 22.0f, d * 22.0f, s * 9.0f, seed + 4u) + 0.45f * noise(c * 80.0f, d * 80.0f, s * 55.0f, seed + 5u), hair = noise(c * 500.0f, d * 500.0f, s * 500.0f, seed + 6u);
	float dusted = smooth_step(0.05f, 0.75f, noise(c * 17.0f, d * 17.0f, s * 7.0f, seed + 7u) + 0.35f * noise(c * 110.0f, d * 110.0f, s * 100.0f, seed + 8u));

	texel.height = (fine ? 0.00018f : 0.00036f) * high;
	memcpy(texel.color, tones[which - SACKCLOTH], sizeof(texel.color));
	if (which == PRINTED)
	{
		// (an ear of wheat, printed once, half of it left)
		float x = (0.5f - turned) * 0.20f, y = s - floorf(s / PRINT_EVERY) * PRINT_EVERY - 0.5f * PRINT_EVERY, printed = 0.0f;

		if (fabsf(x - 0.010f * sinf(9.0f * y)) < 0.0022f && y > -0.125f && y < 0.085f)
		{
			printed = 1.0f;
		}
		for (int grain = 0; grain < 13; grain++)
		{
			float side = grain == 12 ? 0.0f : (grain % 2 == 0 ? 1.0f : -1.0f), gy = y - (grain == 12 ? 0.112f : -0.015f + 0.0165f * (float)(grain / 2) + 0.004f * (float)(grain % 2)), gx = x - side * 0.0165f - 0.010f * sinf(9.0f * y);
			float a = side * 0.55f, u = gx * cosf(a) - gy * sinf(a), v = gy * cosf(a) + gx * sinf(a);

			if (u * u / (0.0066f * 0.0066f) + v * v / (0.0155f * 0.0155f) < 1.0f)
			{
				printed = 1.0f;
			}
		}
		if (fabsf(sqrtf(x * x + y * y * 0.40f) - 0.0880f) < 0.0024f)
		{
			printed = 1.0f;
		}
		print = 0.88f * printed * clamped(0.95f + 0.55f * broad + 0.25f * hair);
	}
	mix(texel.color, dirt, clamped(0.12f + 0.40f * broad));
	mix(texel.color, ink, print);
	mix(texel.color, flour, (fine ? 0.30f : 0.38f) * dusted * (1.0f - 0.6f * print));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= (0.94f + 0.12f * random_of(seed + (warp_over ? 2u : 3u), 500u + (warp_over ? warp_id : weft_id))) * (1.0f + 0.10f * hair);
	}
	mix(texel.color, dark, (fine ? 0.45f : 0.78f) * (1.0f - smooth_step(-0.15f, 0.65f, high)));
	return texel;
}

static texel_t split_texel(float x, float s)
{
	static const float pale[3] = { 0.590f, 0.445f, 0.285f }, red[3] = { 0.430f, 0.275f, 0.165f }, gray[3] = { 0.470f, 0.425f, 0.360f };
	texel_t texel = plain_board_texel(23001u, 0.5f * strip_widths[SPLIT] * SHEET_METERS / 2048.0f, x, s);
	float torn = noise(x * 85.0f, s * 5.0f, 0.5f, 23002u) + 0.5f * noise(x * 230.0f, s * 16.0f, 0.5f, 23003u);
	float shade = (texel.color[0] + texel.color[1] + texel.color[2]) / 3.0f / 0.40f, color[3] = { pale[0], pale[1], pale[2] };

	mix(color, red, clamped(0.30f + 0.7f * noise(x * 24.0f, s * 1.4f, 0.5f, 23004u)));
	mix(color, gray, clamped(0.35f + 0.5f * noise(x * 11.0f, s * 2.0f, 0.5f, 23005u)));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] = color[k] * (0.45f + 0.55f * fminf(shade, 1.3f));
	}
	texel.height += 0.0016f * torn;
	return texel;
}

static texel_t flour_texel(float turned, float s)
{
	static const float white[3] = { 0.740f, 0.720f, 0.670f }, shade[3] = { 0.600f, 0.565f, 0.500f };
	texel_t texel = { .rough = 0.98f };
	float c = 0.0058f * cosf(TURN * turned), d = 0.0058f * sinf(TURN * turned), lumps = noise(c * 160.0f, d * 160.0f, s * 90.0f, 23101u) + 0.5f * noise(c * 420.0f, d * 420.0f, s * 300.0f, 23102u);

	memcpy(texel.color, white, sizeof(white));
	mix(texel.color, shade, clamped(0.25f - 0.6f * lumps));
	texel.height = 0.0009f * lumps;
	return texel;
}

static texel_t twig_texel(float turned, float s)
{
	static const float honey[3] = { 0.455f, 0.330f, 0.190f }, brown[3] = { 0.290f, 0.190f, 0.110f };
	texel_t texel = { .rough = 0.72f };
	float c = 0.0040f * cosf(TURN * turned), d = 0.0040f * sinf(TURN * turned), along = noise(c * 600.0f, d * 600.0f, s * 22.0f, 23201u);

	memcpy(texel.color, honey, sizeof(honey));
	mix(texel.color, brown, clamped(0.35f + 0.6f * along + 0.4f * noise(c * 60.0f, d * 60.0f, s * 11.0f, 23202u)));
	texel.height = 0.0002f * along;
	return texel;
}

static texel_t strip_texel(int which, float place, float s)
{
	float turned = (place - part_inset(strip_widths[which])) / (strip_widths[which] - 2.0f * part_inset(strip_widths[which]));

	switch (which)
	{
		case WICKER: return wicker_texel(turned, s);
		case SPLIT: return split_texel((place - 0.5f * strip_widths[SPLIT]) * SHEET_METERS / 2048.0f, s);
		case FLOUR: return flour_texel(turned, s);
		case TWIG: return twig_texel(turned, s);
		default: return cloth_texel((strip_t)which, turned, s);
	}
}

static texel_t sheet_texel(const void *of, float across, float s)
{
	float place = across * 2048.0f / SHEET_METERS, from = place;

	(void)of;
	for (int which = 0; which < STRIP_COUNT; which++)
	{
		if (from < strip_widths[which])
		{
			return strip_texel(which, from, s);
		}
		from -= strip_widths[which];
	}
	return poles_texel(&household_poles, place, s);
}

// ---------------------------------------------------------------------------
// What they are made of

// A place on something soft or woven: turn round it (0..1: from its front to
// its left), up it (0..1)
typedef void (*form_t)(const void *of, float turn, float up, float out[3]);

// strips: how many times its strip goes round it; first: the strip of the
// one in front; from, to: its foot and its head on the sheet (meters)
static void skin(assembly_t *assembly, form_t form, const void *of, int around, int high, int strips, strip_t strip, strip_t first, float from, float to)
{
	static const float shares[PLANKS_LEVELS] = { 1.0f, 0.5f, 0.3f, 0.17f };
	int to_strip = (int)ceilf((float)around * shares[assembly->level] / (float)strips), rows = (int)ceilf((float)high * shares[assembly->level]);
	uint32_t under[33] = { 0 }, now[33];

	to_strip = to_strip < 1 ? 1 : (to_strip > 32 ? 32 : to_strip);
	rows = rows < 3 ? 3 : rows;
	for (int part = 0; part < strips; part++)
	{
		strip_t which = part == 0 ? first : strip;
		float left = strip_left(which) + part_inset(strip_widths[which]), width = strip_widths[which] - 2.0f * part_inset(strip_widths[which]);

		for (int j = 0; j <= rows; j++)
		{
			for (int i = 0; i <= to_strip; i++)
			{
				const float step = 0.004f;
				float turn = ((float)part + (float)i / (float)to_strip - 0.5f) / (float)strips, up = (float)j / (float)rows;
				float at[3], ahead[3], behind[3], over[3], below[3], round[3], along[3], normal[3];

				form(of, turn, up, at);
				form(of, turn + step, up, ahead);
				form(of, turn - step, up, behind);
				form(of, turn, fminf(up + step, 1.0f), over);
				form(of, turn, fmaxf(up - step, 0.0f), below);
				for (int k = 0; k < 3; k++)
				{
					round[k] = ahead[k] - behind[k];
					along[k] = over[k] - below[k];
				}
				if (dot(round, round) < 1e-10f)
				{
					// (all of it comes together: as a little farther along)
					form(of, turn + step, up < 0.5f ? up + 0.02f : up - 0.02f, ahead);
					form(of, turn - step, up < 0.5f ? up + 0.02f : up - 0.02f, behind);
					for (int k = 0; k < 3; k++)
					{
						round[k] = ahead[k] - behind[k];
					}
				}
				cross(along, round, normal);
				now[i] = part_vertex(assembly, at, normal, round, left + width * (float)i / (float)to_strip, from + (to - from) * up);
			}
			for (int i = 0; j > 0 && i < to_strip; i++)
			{
				add_quad(assembly->mesh, under[i], under[i + 1], now[i + 1], now[i]);
			}
			memcpy(under, now, sizeof(under));
		}
	}
}

static void twig(assembly_t *assembly, const float (*path)[4], int count, int sides)
{
	part_tube(assembly, path, count, sides, strip_left(TWIG), strip_widths[TWIG], 1.2f * part_chance(assembly), true);
}

static void twine(assembly_t *assembly, const float (*path)[4], int count)
{
	part_tube(assembly, path, count, 6, POLES_LEFT, 40.0f, 1.2f * part_chance(assembly), true);
}

// --- Baskets ---

typedef struct
{
	float half_x, half_z;                  // at its rim
	float high;
	float foot;                            // its foot's share of its rim
	float square;                          // 2: round; over: its corners fuller
	bool inside;
} basket_t;

static void basket_outline(const basket_t *basket, float turn, float share, float off, float out[2])
{
	float x = -sinf(TURN * turn), z = cosf(TURN * turn), power = 2.0f / basket->square;

	out[0] = ((basket->half_x * share) + off) * (x < 0.0f ? -1.0f : 1.0f) * powf(fabsf(x), power);
	out[1] = ((basket->half_z * share) + off) * (z < 0.0f ? -1.0f : 1.0f) * powf(fabsf(z), power);
}

static float basket_share(const basket_t *basket, float t)
{
	return basket->foot + (1.0f - basket->foot) * (0.55f * sinf(0.25f * TURN * t) + 0.45f * t);
}

static void basket_form(const void *of, float turn, float up, float out[3])
{
	const basket_t *basket = of;
	float at[2], t = basket->inside ? 1.0f - up : up;

	if (basket->inside && up > 0.80f)
	{
		// (then its bottom, to the middle)
		basket_outline(basket, turn, basket_share(basket, 0.0f) * (1.0f - up) / 0.20f, 0.0f, at);
		out[1] = 0.022f + 0.012f * (up - 0.80f) / 0.20f;
	}
	else
	{
		t = basket->inside ? 1.0f - up / 0.80f : up;
		basket_outline(basket, turn, basket_share(basket, t), basket->inside ? -0.0085f : 0.0f, at);
		out[1] = 0.006f + (basket->high - 0.006f) * (basket->inside ? fmaxf(t, 0.07f) : t);
	}
	out[0] = at[0];
	out[2] = at[1];
}

static void make_basket(assembly_t *assembly, const basket_t *shape, bool handle_along_x)
{
	basket_t inside = *shape;
	const int around = assembly->level == 0 ? 60 : (assembly->level == 1 ? 32 : 16);
	float path[73][4];

	inside.inside = true;
	skin(assembly, basket_form, shape, 48, 8, 6, WICKER, WICKER, 0.0f, shape->high * 1.08f);
	skin(assembly, basket_form, &inside, 48, 12, 6, WICKER, WICKER, 0.5f, 0.5f + shape->high * 1.7f);
	// Its rim: three rods laid round each other; its foot: one
	for (int strand = 0; strand < (assembly->level < 2 ? 3 : 1); strand++)
	{
		for (int i = 0; i <= around; i++)
		{
			float t = (float)i / (float)around, twist = TURN * (17.0f * t + (float)strand / 3.0f), at[2], off = assembly->level < 2 ? 0.0075f : 0.0f;

			basket_outline(shape, t, 1.0f, -0.004f + off * cosf(twist), at);
			path[i][0] = at[0];
			path[i][1] = shape->high + 0.004f + off * sinf(twist);
			path[i][2] = at[1];
			path[i][3] = assembly->level < 2 ? 0.0066f : 0.0125f;
		}
		twig(assembly, (const float (*)[4])path, around + 1, 6);
	}
	for (int i = 0; i <= around; i++)
	{
		float at[2];

		basket_outline(shape, (float)i / (float)around, shape->foot, 0.002f, at);
		path[i][0] = at[0];
		path[i][1] = 0.008f;
		path[i][2] = at[1];
		path[i][3] = 0.0080f;
	}
	twig(assembly, (const float (*)[4])path, around + 1, 6);
	{
		// Its handle, over its middle
		const int steps = assembly->level == 0 ? 36 : (assembly->level == 1 ? 20 : 10);
		float reach = (handle_along_x ? shape->half_x : shape->half_z) - 0.004f;

		for (int strand = 0; strand < (assembly->level < 2 ? 3 : 1); strand++)
		{
			for (int i = 0; i <= steps; i++)
			{
				float t = (float)i / (float)steps, angle = 0.5f * TURN * t, twist = TURN * (6.0f * t + (float)strand / 3.0f), off = assembly->level < 2 ? 0.0070f : 0.0f;
				float along = -(reach + off * cosf(twist)) * cosf(angle), high = shape->high - 0.05f + (0.05f + 0.95f * shape->high + off * cosf(twist)) * sinf(angle), aside = off * sinf(twist);

				path[i][0] = handle_along_x ? along : aside;
				path[i][1] = high;
				path[i][2] = handle_along_x ? aside : along;
				path[i][3] = assembly->level < 2 ? 0.0064f : 0.0120f;
			}
			twig(assembly, (const float (*)[4])path, steps + 1, 6);
		}
	}
}

// --- Sacks ---

typedef struct
{
	uint32_t seed;
	float long_half, wide_half, high;      // lying
	float bend;                            // hanging down at its ends, by so much
	float base[3];
} sack_t;

// On its side: up it is along x; a seam at both ends, its corners left out
static void lying_form(const void *of, float turn, float up, float out[3])
{
	const sack_t *sack = of;
	float end = fabsf(2.0f * up - 1.0f), full = sqrtf(fmaxf(1.0f - powf(end, 3.2f), 0.0f)), c = cosf(TURN * turn), s = sinf(TURN * turn);
	float wide = sack->wide_half * (0.82f + 0.18f * full + 0.13f * smooth_step(0.80f, 1.0f, end)), high = 0.5f * sack->high * full + 0.005f;
	float lumps = noise(up * 4.2f, c * 1.1f, s * 1.1f, sack->seed) + 0.45f * noise(up * 10.0f, c * 2.4f, s * 2.4f, sack->seed + 1u);
	// (creases run from its corners in)
	float crease = smooth_step(0.45f, 0.95f, end) * noise(s * wide * 34.0f, c * 0.8f, (up > 0.5f ? 3.0f : 7.0f), sack->seed + 2u);
	float x = (2.0f * up - 1.0f) * sack->long_half * (1.0f + 0.035f * (fabsf(s) > 0.5f ? (fabsf(s) - 0.5f) * 2.0f : 0.0f) * smooth_step(0.7f, 1.0f, end));
	float y = high * (c < 0.0f ? -powf(-c, 0.62f) : powf(c, 0.80f)) * (1.0f + 0.13f * lumps), z = -wide * (s < 0.0f ? -1.0f : 1.0f) * powf(fabsf(s), 0.78f) * (1.0f + 0.05f * lumps);

	y += 0.011f * crease * (c < 0.0f ? -0.3f : 1.0f) * full;
	y += 0.5f * sack->high * (0.90f + 0.0f * full) - 0.5f * sack->high * (1.0f - full) * 0.62f;
	y -= sack->bend * end * end;
	out[0] = sack->base[0] + x;
	out[1] = sack->base[1] + fmaxf(y, 0.004f + 0.010f * (1.0f - full));
	out[2] = sack->base[2] + z;
}

static void lying_sack(assembly_t *assembly, float x, float y, float z, float turned, float bend, bool linen, bool printed)
{
	sack_t sack = { hash(assembly->seed, assembly->drawn++, 4u, 4u), 0.37f, 0.215f, 0.215f, bend, { 0.0f, 0.0f, 0.0f } };
	float origin[3], axes[3][3];

	memcpy(origin, assembly->origin, sizeof(origin));
	memcpy(axes, assembly->axes, sizeof(axes));
	part_stand(assembly, origin, x, y, z, turned, 0.0f);
	// (the ear printed on it in its middle)
	skin(assembly, lying_form, &sack, 40, 30, 4, linen ? LINEN : SACKCLOTH, printed ? PRINTED : (linen ? LINEN : SACKCLOTH), PRINT_EVERY - 0.05f, 2.0f * PRINT_EVERY + 0.05f);
	for (int side = 0; side < 2 && assembly->level < 2; side++)
	{
		// (sewn shut with twine, over and over)
		float path[30][4];

		for (int i = 0; i < 30; i++)
		{
			float t = (float)i / 29.0f, spot[3];

			// (from one corner to the other, over its seam)
			lying_form(&sack, -0.25f + 0.5f * t, side == 0 ? 0.985f : 0.015f, spot);
			path[i][0] = spot[0] + (side == 0 ? -0.004f : 0.004f) + 0.0035f * (i % 2 == 0 ? 1.0f : -1.0f);
			path[i][1] = spot[1] + 0.0012f + 0.0010f * (float)(i % 2);
			path[i][2] = spot[2];
			path[i][3] = 0.0021f;
		}
		twine(assembly, (const float (*)[4])path, 30);
	}
	memcpy(assembly->origin, origin, sizeof(origin));
	memcpy(assembly->axes, axes, sizeof(axes));
}

// Standing: its outline (its height, its radius), smooth between its places
static float outline_at(const float (*outline)[2], int count, float up, int which)
{
	float at = up * (float)(count - 1);
	int k = (int)at < count - 1 ? (int)at : count - 2;
	float t = at - (float)k, a = outline[k > 0 ? k - 1 : 0][which], b = outline[k][which], c = outline[k + 1][which], d = outline[k + 2 < count ? k + 2 : count - 1][which];

	return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
}

static void standing(const sack_t *sack, const float (*outline)[2], int count, float gathered, float turn, float up, float out[3])
{
	float high = outline_at(outline, count, up, 0), radius = outline_at(outline, count, up, 1), c = cosf(TURN * turn), s = sinf(TURN * turn);
	float lumps = noise(c * 1.2f, s * 1.2f, high * 5.5f, sack->seed) + 0.5f * noise(c * 2.6f, s * 2.6f, high * 13.0f, sack->seed + 1u);
	// (pleats where it is drawn together)
	float pleats = gathered * (sinf(TURN * 11.0f * turn + 1.4f * noise(c * 2.0f, s * 2.0f, 0.5f, sack->seed + 2u)) + 0.5f * noise(c * 6.0f, s * 6.0f, 0.5f, sack->seed + 3u));

	radius = fmaxf(radius, 0.0f) * (1.0f + 0.085f * lumps * smooth_step(0.0f, 0.10f, high) + pleats);
	out[0] = -s * radius * 1.10f + 0.10f * high * high * random_signed(sack->seed, 5u);
	out[1] = fmaxf(high + 0.008f * lumps * smooth_step(0.10f, 0.20f, high), 0.003f);
	out[2] = c * radius * 0.92f + 0.10f * high * high * random_signed(sack->seed, 6u);
}

static void tied_form(const void *of, float turn, float up, float out[3])
{
	static const float outline[15][2] = { { 0.004f, 0.000f }, { 0.004f, 0.110f }, { 0.012f, 0.178f }, { 0.060f, 0.205f }, { 0.140f, 0.214f }, { 0.230f, 0.211f }, { 0.320f, 0.196f }, { 0.400f, 0.166f }, { 0.465f, 0.115f }, { 0.505f, 0.062f }, { 0.528f, 0.038f }, { 0.560f, 0.056f }, { 0.610f, 0.090f }, { 0.612f, 0.082f }, { 0.545f, 0.020f } };
	float high = outline_at(outline, 15, up, 0);

	standing(of, outline, 15, 0.16f * smooth_step(0.36f, 0.50f, high) + (up > 0.75f ? 0.10f : 0.0f), turn, up, out);
	if (up > 0.72f)
	{
		// (its mouth over the twine, uneven)
		out[1] += 0.020f * noise(cosf(TURN * turn) * 1.8f, sinf(TURN * turn) * 1.8f, 0.5f, ((const sack_t *)of)->seed + 9u) * smooth_step(0.72f, 0.85f, up);
	}
}

static void open_form(const void *of, float turn, float up, float out[3])
{
	static const float outline[16][2] = { { 0.004f, 0.000f }, { 0.004f, 0.110f }, { 0.012f, 0.180f }, { 0.060f, 0.207f }, { 0.140f, 0.216f }, { 0.230f, 0.213f }, { 0.310f, 0.204f }, { 0.365f, 0.200f }, { 0.372f, 0.219f }, { 0.395f, 0.234f }, { 0.428f, 0.232f }, { 0.446f, 0.212f }, { 0.440f, 0.192f }, { 0.410f, 0.184f }, { 0.370f, 0.180f }, { 0.330f, 0.176f } };

	standing(of, outline, 16, 0.018f, turn, up, out);
}

static void flour_form(const void *of, float turn, float up, float out[3])
{
	static const float outline[5][2] = { { 0.372f, 0.196f }, { 0.384f, 0.150f }, { 0.398f, 0.100f }, { 0.408f, 0.050f }, { 0.411f, 0.000f } };

	standing(of, outline, 5, 0.0f, turn, up, out);
}

static void make_tied_sack(assembly_t *assembly)
{
	sack_t sack = { .seed = assembly->seed * 131u + 7u };
	float path[25][4];

	skin(assembly, tied_form, &sack, 48, 44, 6, SACKCLOTH, PRINTED, -0.045f, -0.045f + 0.96f);
	for (int i = 0; i < 25; i++)
	{
		// (twice round its neck, an end left hanging)
		float turn = 2.0f * (float)i / 21.0f, spot[3];

		tied_form(&sack, turn, 0.712f, spot);
		if (i < 22)
		{
			path[i][0] = spot[0] * 0.98f - 0.0050f * sinf(TURN * turn);
			path[i][1] = spot[1] - 0.004f + 0.008f * turn * 0.5f;
			path[i][2] = spot[2] * 0.98f + 0.0050f * cosf(TURN * turn);
		}
		else
		{
			path[i][0] = path[i - 1][0] - 0.014f;
			path[i][1] = path[i - 1][1] - 0.022f * (float)(i - 21);
			path[i][2] = path[i - 1][2] + 0.010f;
		}
		path[i][3] = 0.0042f;
	}
	twine(assembly, (const float (*)[4])path, 25);
}

static void make_open_sack(assembly_t *assembly)
{
	sack_t sack = { .seed = assembly->seed * 131u + 7u };

	skin(assembly, open_form, &sack, 48, 40, 6, LINEN, LINEN, 0.10f, 1.05f);
	skin(assembly, flour_form, &sack, 48, 8, 12, FLOUR, FLOUR, 0.30f, 0.50f);
	{
		// (a wooden spoon stood in it)
		const float path[5][4] = { { 0.02f, 0.36f, 0.015f, 0.022f }, { 0.040f, 0.405f, 0.025f, 0.020f }, { 0.055f, 0.435f, 0.032f, 0.0095f }, { 0.095f, 0.520f, 0.050f, 0.0085f }, { 0.140f, 0.615f, 0.070f, 0.0105f } };

		twig(assembly, path, 5, 9);
	}
}

static void make_sack_pile(assembly_t *assembly)
{
	lying_sack(assembly, -0.02f, 0.0f, -0.235f, 0.05f, 0.0f, false, false);
	lying_sack(assembly, 0.03f, 0.0f, 0.235f, -0.07f, 0.0f, true, false);
	lying_sack(assembly, 0.02f, 0.180f, 0.01f, 1.50f, 0.030f, false, true);
	lying_sack(assembly, 0.05f, 0.360f, -0.02f, 0.30f, 0.035f, false, true);
	{
		// (one leaned on the rest)
		float origin[3], axes[3][3];

		memcpy(origin, assembly->origin, sizeof(origin));
		memcpy(axes, assembly->axes, sizeof(axes));
		part_stand(assembly, origin, 0.62f, 0.0f, 0.06f, 0.35f, 0.0f);
		lying_sack(assembly, 0.0f, 0.0f, 0.0f, 1.25f, 0.0f, true, false);
		memcpy(assembly->origin, origin, sizeof(origin));
		memcpy(assembly->axes, axes, sizeof(axes));
	}
}

// --- Wood for the fire ---

// A piece of a log from here to there: round, or the wedge of it from one
// angle to another (0..1 of a turn), bark on its back
static void billet(assembly_t *assembly, const float from[3], const float to[3], float radius, float turned, float share)
{
	const bool whole = share > 0.99f;
	const int sides = whole ? (assembly->level == 0 ? 12 : (assembly->level == 1 ? 8 : 5)) : (assembly->level == 0 ? 6 : (assembly->level == 1 ? 3 : 2)), rings = assembly->level == 0 ? 3 : 2;
	uint32_t seed = hash(assembly->seed, assembly->drawn++, 6u, 3u), under[13] = { 0 }, now[13], flat_under[2][2] = { { 0 } }, flat_now[2][2];
	float way[3], side[3], up[3], length, start = 0.05f + 1.9f * random_of(seed, 1u), skin_left = POLES_LEFT + 40.0f, skin_width = 290.0f;

	for (int k = 0; k < 3; k++)
	{
		way[k] = to[k] - from[k];
	}
	length = sqrtf(dot(way, way));
	unit(way);
	cross(way, fabsf(way[1]) > 0.8f ? (float[3]){ 1.0f, 0.0f, 0.0f } : (float[3]){ 0.0f, 1.0f, 0.0f }, side);
	unit(side);
	cross(side, way, up);
	for (int j = 0; j < rings; j++)
	{
		float t = (float)j / (float)(rings - 1), bend = 0.05f * radius * sinf(0.5f * TURN * t) * random_signed(seed, 2u);
		float heart[3], rim[13][3];

		for (int k = 0; k < 3; k++)
		{
			heart[k] = from[k] + way[k] * length * t + side[k] * bend;
		}
		for (int c = 0; c <= sides; c++)
		{
			float angle = TURN * (turned + share * (float)(whole ? c % sides : c) / (float)sides), away = radius * (1.0f + 0.10f * noise(cosf(angle) * 1.5f, sinf(angle) * 1.5f, t * 1.5f, seed)), normal[3], tangent[3];

			for (int k = 0; k < 3; k++)
			{
				normal[k] = cosf(angle) * side[k] + sinf(angle) * up[k];
				tangent[k] = -sinf(angle) * side[k] + cosf(angle) * up[k];
				rim[c][k] = heart[k] + away * normal[k];
			}
			now[c] = part_vertex(assembly, rim[c], normal, tangent, skin_left + 1.5f + (skin_width - 3.0f) * share * (float)c / (float)sides, start + length * t);
		}
		for (int face = 0; face < 2 && !whole; face++)
		{
			// (its two split sides, heart to bark; u along normal x way)
			const float *edge = rim[face == 0 ? 0 : sides];
			float out[3], tangent[3], normal[3], middle = strip_left(SPLIT) + 0.5f * strip_widths[SPLIT], sign = face == 0 ? -1.0f : 1.0f;

			for (int k = 0; k < 3; k++)
			{
				out[k] = edge[k] - heart[k];
			}
			cross(out, way, normal);
			for (int k = 0; k < 3; k++)
			{
				normal[k] *= -sign;
			}
			cross(normal, way, tangent);
			{
				float grows = dot(tangent, out) > 0.0f ? 1.0f : -1.0f, reach = 0.5f * radius * 2048.0f / SHEET_METERS;

				flat_now[face][0] = part_vertex(assembly, heart, normal, tangent, middle - grows * reach, start * 0.7f + length * t);
				flat_now[face][1] = part_vertex(assembly, edge, normal, tangent, middle + grows * reach, start * 0.7f + length * t);
			}
			if (j > 0)
			{
				add_quad(assembly->mesh, flat_under[face][0], flat_under[face][1], flat_now[face][1], flat_now[face][0]);
			}
		}
		for (int c = 0; j > 0 && c < sides; c++)
		{
			add_quad(assembly->mesh, under[c], under[c + 1], now[c + 1], now[c]);
		}
		if (j == 0 || j == rings - 1)
		{
			float normal[3], v = ((float)(hash(seed, (uint32_t)j, 1u, 1u) % (POLES_END_COUNT - 1)) + 0.5f) / (float)POLES_END_COUNT * SHEET_TALL, u = 2048.0f - 0.5f * POLES_END_WIDTH, ways = j == 0 ? -1.0f : 1.0f, tangent[3];
			uint32_t middle, made[13];

			for (int k = 0; k < 3; k++)
			{
				normal[k] = way[k] * ways;
				tangent[k] = side[k] * ways;
			}
			middle = part_vertex(assembly, heart, normal, tangent, u, v);
			for (int c = 0; c <= sides; c++)
			{
				float angle = TURN * (turned + share * (float)c / (float)sides);

				made[c] = part_vertex(assembly, rim[c], normal, tangent, u + ways * 0.45f * POLES_END_WIDTH * cosf(angle), v - 0.45f * SHEET_TALL / (float)POLES_END_COUNT * sinf(angle));
				if (c > 0)
				{
					add_triangle(assembly->mesh, middle, made[c - 1], made[c]);
				}
			}
		}
		memcpy(under, now, sizeof(under));
		memcpy(flat_under, flat_now, sizeof(flat_under));
	}
}

// Leaned on each other, ready to be lit
static void make_fire_logs(assembly_t *assembly)
{
	for (int k = 0; k < 7; k++)
	{
		float angle = TURN * ((float)k + 0.22f * part_any(assembly)) / 7.0f, r = 0.050f + 0.014f * part_chance(assembly), far = 0.47f + 0.06f * part_any(assembly), high = 0.36f + 0.05f * part_any(assembly);
		float x = sinf(angle), z = cosf(angle), aside = 0.035f;
		const float from[3] = { far * x + aside * z, r * 0.85f, far * z - aside * x }, to[3] = { -0.045f * x + aside * z, high, -0.045f * z - aside * x };

		billet(assembly, from, to, k % 3 == 1 ? r * 1.35f : r, part_chance(assembly), k % 3 == 1 ? 0.42f : 1.0f);
	}
	for (int k = 0; k < 9; k++)
	{
		// (kindling under them)
		float angle = TURN * ((float)k + 0.6f * part_any(assembly)) / 9.0f, far = 0.20f + 0.10f * part_chance(assembly);
		const float path[3][4] = { { far * sinf(angle), 0.012f, far * cosf(angle), 0.0080f }, { 0.45f * far * sinf(angle), 0.07f, 0.45f * far * cosf(angle), 0.0070f }, { -0.03f * sinf(angle), 0.16f + 0.05f * part_chance(assembly), -0.03f * cosf(angle), 0.0050f } };

		if (assembly->level < 2)
		{
			twig(assembly, path, 3, 5);
		}
	}
}

// Split and stacked between stakes
static void make_firewood(assembly_t *assembly)
{
	const int rows = 7;
	const float half = 0.72f, deep = 0.19f, step = 0.108f;

	for (int side = -1; side <= 1; side += 2)
	{
		for (int end = -1; end <= 1; end += 2)
		{
			float x = (half + 0.055f) * (float)side;
			const float from[3] = { x, -0.30f, 0.105f * (float)end }, to[3] = { x + 0.03f * (float)side, 0.86f + 0.05f * part_any(assembly), 0.110f * (float)end };

			billet(assembly, from, to, 0.030f, 0.0f, 1.0f);
		}
	}
	for (int end = -1; end <= 1; end += 2)
	{
		// (off the ground, on two poles)
		const float from[3] = { -half - 0.12f, 0.035f, 0.11f * (float)end }, to[3] = { half + 0.12f, 0.035f, 0.11f * (float)end };

		billet(assembly, from, to, 0.036f, 0.3f, 1.0f);
	}
	for (int row = 0; row < rows; row++)
	{
		int count = 13 - (row % 2) - (row == rows - 1 ? 5 : 0);

		for (int k = 0; k < count; k++)
		{
			float x = -half + 0.055f + (row % 2 == 0 ? 0.0f : 0.5f * step) + step * (float)k + 0.010f * part_any(assembly) + (row == rows - 1 ? 0.18f : 0.0f), y = 0.128f + 0.094f * (float)row + 0.008f * part_any(assembly);
			float kind = part_chance(assembly), out = 0.028f * part_any(assembly), lean = 0.010f * part_any(assembly);
			float share = kind < 0.28f ? 1.0f : (kind < 0.62f ? 0.5f : 0.27f), radius = (share > 0.9f ? 0.058f : (share > 0.4f ? 0.079f : 0.112f)) * (assembly->level < 2 ? 1.0f : 1.08f), turned = part_chance(assembly);
			// (a wedge about its own middle, not the trunk's)
			float shift = share > 0.9f ? 0.0f : (share > 0.4f ? 0.42f : 0.60f) * radius, middle = TURN * (turned + 0.5f * share);
			// (side, up of a piece along z: -x, y)
			const float from[3] = { x + shift * cosf(middle) + lean, y - shift * sinf(middle), -deep + out }, to[3] = { x + shift * cosf(middle) - lean, y - shift * sinf(middle), deep + out };

			billet(assembly, from, to, radius, turned, share);
			if (k + 1 < count && row + 1 < rows)
			{
				// (thin ones where three meet: no daylight through it)
				const float thin_from[3] = { x + 0.5f * step, y + 0.034f, -deep + 0.035f }, thin_to[3] = { x + 0.5f * step, y + 0.034f, deep - 0.035f };

				billet(assembly, thin_from, thin_to, 0.036f, 0.0f, 1.0f);
			}
		}
	}
}

bool item_kind(const char *name, item_kind_t *kind)
{
	static const char *const names[ITEM_KIND_COUNT] = { "round_basket", "long_basket", "sack", "tied_sack", "open_sack", "sack_pile", "fire_logs", "firewood" };

	for (int k = 0; k < ITEM_KIND_COUNT; k++)
	{
		if (strcmp(name, names[k]) == 0)
		{
			*kind = (item_kind_t)k;
			return true;
		}
	}
	return false;
}

static void make_item(assembly_t *assembly, const rock_item_t *item)
{
	static const basket_t round = { 0.205f, 0.205f, 0.200f, 0.70f, 2.0f, false }, long_one = { 0.265f, 0.180f, 0.190f, 0.80f, 3.4f, false };
	const float base[3] = { item->at[0], 0.0f, item->at[1] };

	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	switch (item->kind)
	{
		case ITEM_ROUND_BASKET: make_basket(assembly, &round, true); break;
		case ITEM_LONG_BASKET: make_basket(assembly, &long_one, false); break;
		case ITEM_SACK: lying_sack(assembly, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, false, true); break;
		case ITEM_TIED_SACK: make_tied_sack(assembly); break;
		case ITEM_OPEN_SACK: make_open_sack(assembly); break;
		case ITEM_SACK_PILE: make_sack_pile(assembly); break;
		case ITEM_FIRE_LOGS: make_fire_logs(assembly); break;
		case ITEM_FIREWOOD: make_firewood(assembly); break;
		default: break;
	}
}

bool household_grow(const rock_item_t *items, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	if (!sheet_mesh_start(mesh, (size_t)count * 80000, SHEET_METERS))
	{
		return false;
	}
	if (!sheet_paint(NULL, sheet_texel, SHEET_METERS, SHEET_TALL, size, STRIP_COUNT + 2 + POLES_END_COUNT, textures))
	{
		prop_mesh_free(mesh);
		return false;
	}
	for (int level = 0; level < PLANKS_LEVELS; level++)
	{
		size_t before = mesh->index_count;

		for (int i = 0; i < count; i++)
		{
			assembly_t assembly = { .mesh = mesh, .level = level, .seed = items[i].seed };

			make_item(&assembly, &items[i]);
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, household_poles.errors[level]);
		errors[level] = household_poles.errors[level];
	}
	return true;
}
