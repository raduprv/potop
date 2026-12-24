// Painted metal put together: see rock_machines.h

#include <math.h>
#include <string.h>

#include "rock_machines.h"
#include "rock_net.h"
#include "rock_noise.h"
#include "rock_parts.h"

#define TURN 6.2831853f

// ---------------------------------------------------------------------------
// The sheet: strips side by side, all its height long (2048ths of 2.56 m).
// The paints', the rust's, the steel's two sides meet: they go on beside
// themselves

#define SHEET_METERS 2.56f
#define SHEET_TALL POLES_SHEET_TALL
#define METERS_TO_PLACE (2048.0f / SHEET_METERS)

typedef enum
{
	YELLOW,
	OLIVE,
	WHITE,
	RED,
	SLATE,
	RUST,
	STEEL,
	RUBBER,
	HAZARD,
	CELLS,
	SIGNS,
	STRIP_COUNT,
} strip_t;

#define PAINTS 5
static const float strip_widths[STRIP_COUNT] = { 220.0f, 220.0f, 220.0f, 220.0f, 220.0f, 180.0f, 120.0f, 90.0f, 100.0f, 128.0f, 330.0f };

static float strip_left(strip_t which)
{
	float left = 0.0f;

	for (int k = 0; k < (int)which; k++)
	{
		left += strip_widths[k];
	}
	return left;
}

// The signs, one over the other
typedef enum
{
	SIGN_GAUGES,
	SIGN_RADIATION,
	SIGN_LOUVERS,
	SIGN_VOLTAGE,
	SIGN_PLATE,
	SIGN_KEEP_OUT,
	SIGN_BLANK,
	SIGN_GLASS,                             // a lantern's, all the way round it
	SIGN_FAN,
	SIGN_COUNT,
} sign_t;

#define SIGN_HIGH (SHEET_TALL / (float)SIGN_COUNT)
#define GLASS_FOOT 0.080f                  // how far up its cell the glass begins (meters)

// How far in from a strip's two sides (0..1). Nothing is to be told at them:
// so any height of it can go beside any other. (Over them it is the margin's)
static float inner_of(float angle)
{
	angle = fminf(fmaxf(angle, 0.0f), TURN);
	return smooth_step(0.0f, 0.75f, fminf(angle, TURN - angle));
}

// c, d: the place round the strip's roll, s up it
static void rust_color(float c, float d, float s, float inner, uint32_t seed, float color[3], float *height)
{
	static const float orange[3] = { 0.440f, 0.250f, 0.130f }, brown[3] = { 0.275f, 0.150f, 0.090f }, dark[3] = { 0.150f, 0.095f, 0.070f };
	float broad = inner * noise(c * 24.0f, d * 24.0f, s * 14.0f, seed + 1u), mid = inner * noise(c * 90.0f, d * 90.0f, s * 70.0f, seed + 2u), fine = noise(c * 340.0f, d * 340.0f, s * 330.0f, seed + 3u);

	memcpy(color, brown, 3 * sizeof(float));
	mix(color, orange, clamped(0.38f + 0.55f * broad + 0.35f * mid + 0.20f * fine));
	mix(color, dark, clamped(0.18f - 0.55f * broad + 0.35f * fine));
	*height = 0.0004f * mid + 0.0003f * fine;
}

static texel_t paint_texel(int which, float angle, float s)
{
	static const float paints[PAINTS][3] = { { 0.640f, 0.455f, 0.120f }, { 0.290f, 0.305f, 0.190f }, { 0.640f, 0.640f, 0.610f }, { 0.480f, 0.130f, 0.095f }, { 0.215f, 0.250f, 0.280f } };
	static const float worn[PAINTS] = { -0.005f, 0.000f, -0.085f, 0.050f, 0.000f };
	static const float primer[3] = { 0.400f, 0.375f, 0.350f }, dirt[3] = { 0.235f, 0.200f, 0.160f }, run_color[3] = { 0.330f, 0.200f, 0.115f };
	float round = strip_widths[which] * SHEET_METERS / 2048.0f / TURN, c = round * cosf(angle), d = round * sinf(angle);
	uint32_t seed = 11000u + 100u * (uint32_t)which;
	texel_t texel = { .rough = 0.46f };
	// (nothing to tell at its two sides: any height of it goes beside any other)
	float inner = inner_of(angle);
	float broad = inner * noise(c * 11.0f, d * 11.0f, s * 5.0f, seed + 1u), fine = noise(c * 330.0f, d * 330.0f, s * 330.0f, seed + 2u);
	float field = 0.50f * noise(c * 21.0f, d * 21.0f, s * 15.0f, seed + 3u) + 0.32f * noise(c * 75.0f, d * 75.0f, s * 66.0f, seed + 4u) + 0.16f * noise(c * 230.0f, d * 230.0f, s * 220.0f, seed + 5u) - 0.30f * (1.0f - inner);
	float edge = 0.40f - worn[which] - 0.16f * inner * noise(c * 8.0f, d * 8.0f, s * 2.3f, seed + 10u), chipped = smooth_step(edge - 0.008f, edge + 0.008f, field), bared = smooth_step(edge + 0.030f, edge + 0.050f, field);
	float run = inner * smooth_step(0.22f, 0.70f, noise(c * 95.0f, d * 95.0f, s * 1.7f, seed + 6u)) * smooth_step(-0.1f, 0.5f, noise(c * 14.0f, d * 14.0f, s * 3.0f, seed + 7u));
	float scratch = 0.0f, rusty[3], bumps;

	memcpy(texel.color, paints[which], sizeof(texel.color));
	for (int k = 0; k < 3; k++)
	{
		// (faded, here more than there)
		float gray = (texel.color[0] + texel.color[1] + texel.color[2]) / 3.0f;

		texel.color[k] += (gray * 1.12f - texel.color[k]) * clamped(0.18f + 0.22f * broad);
		texel.color[k] *= 1.0f + 0.09f * broad + 0.05f * fine;
	}
	for (int k = 0; k < 9; k++)
	{
		uint32_t own = seed + 200u + 10u * (uint32_t)k;
		float length = 0.05f + 0.22f * random_of(own, 1u), t = (s - (SHEET_TALL - length) * random_of(own, 2u)) / length;

		if (t > 0.0f && t < 1.0f)
		{
			float off = angle - TURN * random_of(own, 3u) - 1.3f * random_signed(own, 4u) * t;

			off = fabsf(round * (off - TURN * floorf(off / TURN + 0.5f)));
			scratch = fmaxf(scratch, (1.0f - smooth_step(0.0004f, 0.0014f, off)) * smooth_step(0.0f, 0.1f, t) * (1.0f - smooth_step(0.8f, 1.0f, t)));
		}
	}
	mix(texel.color, dirt, clamped(0.10f + 0.22f * inner * noise(c * 30.0f, d * 30.0f, s * 6.0f, seed + 8u) + 0.06f * fine));
	mix(texel.color, run_color, 0.42f * run);
	mix(texel.color, primer, fmaxf(0.8f * inner * scratch, chipped));
	rust_color(c, d, s, inner, seed + 20u, rusty, &bumps);
	mix(texel.color, rusty, bared);
	// (rust creeping out from where it is bare)
	mix(texel.color, run_color, 0.45f * smooth_step(edge - 0.075f, edge, field) * (1.0f - chipped));
	texel.height = 0.00006f * fine + 0.0007f * inner * noise(c * 9.0f, d * 9.0f, s * 8.0f, seed + 9u) - 0.00035f * chipped - 0.0002f * inner * scratch + bumps * bared;
	texel.rough += 0.40f * bared + 0.12f * chipped + 0.12f * clamped(broad) + 0.15f * run;
	return texel;
}

static texel_t rust_texel(float angle, float s)
{
	static const float old[3] = { 0.235f, 0.300f, 0.330f };
	float round = strip_widths[RUST] * SHEET_METERS / 2048.0f / TURN, c = round * cosf(angle), d = round * sinf(angle);
	texel_t texel = { .rough = 0.88f };
	float inner = inner_of(angle);
	float left = inner * 0.55f * noise(c * 18.0f, d * 18.0f, s * 9.0f, 12001u) - 0.25f * (1.0f - inner) + 0.35f * noise(c * 70.0f, d * 70.0f, s * 50.0f, 12002u) + 0.15f * noise(c * 240.0f, d * 240.0f, s * 200.0f, 12003u);
	float on = smooth_step(0.20f, 0.23f, left);

	rust_color(c, d, s, inner, 12010u, texel.color, &texel.height);
	mix(texel.color, old, 0.85f * on);
	texel.height = texel.height * 1.4f + 0.0004f * on + 0.0008f * inner * noise(c * 10.0f, d * 10.0f, s * 9.0f, 12004u);
	texel.rough -= 0.28f * on;
	return texel;
}

static texel_t steel_texel(float angle, float s)
{
	static const float gray[3] = { 0.420f, 0.420f, 0.410f }, dark[3] = { 0.230f, 0.225f, 0.215f };
	float round = strip_widths[STEEL] * SHEET_METERS / 2048.0f / TURN, c = round * cosf(angle), d = round * sinf(angle);
	texel_t texel = { .rough = 0.48f };
	float inner = inner_of(angle), bent = 0.004f * noise(c * 120.0f, d * 120.0f, s * 120.0f, 12104u);
	float broad = inner * noise((c + bent) * 30.0f, (d - bent) * 30.0f, s * 17.0f, 12101u), fine = noise(c * 330.0f, d * 330.0f, s * 110.0f, 12102u);
	// (zinc's crystals)
	float spangle = facet_noise(c * 85.0f, d * 85.0f, s * 85.0f, 12105u);
	float eaten = broad - 0.45f * (1.0f - inner) + 0.30f * noise((c + bent) * 90.0f, (d + bent) * 90.0f, s * 85.0f, 12103u) + 0.22f * noise(c * 260.0f, d * 260.0f, s * 250.0f, 12106u);
	float rusty = smooth_step(0.34f, 0.42f, eaten), near = smooth_step(0.05f, 0.38f, eaten), color[3], bumps;

	memcpy(texel.color, gray, sizeof(gray));
	mix(texel.color, dark, clamped(0.32f - 0.35f * broad + 0.10f * fine + 0.16f * spangle));
	rust_color(c, d, s, inner, 12110u, color, &bumps);
	mix(texel.color, color, fmaxf(0.90f * rusty, 0.28f * near));
	texel.height = 0.00008f * fine + bumps * rusty;
	texel.rough += 0.38f * rusty + 0.10f * near + 0.06f * fine + 0.05f * spangle;
	texel.metal = 0.80f * (1.0f - rusty);
	return texel;
}

static texel_t rubber_texel(float angle, float s)
{
	static const float black[3] = { 0.095f, 0.095f, 0.098f }, dust[3] = { 0.290f, 0.260f, 0.220f };
	float round = strip_widths[RUBBER] * SHEET_METERS / 2048.0f / TURN, c = round * cosf(angle), d = round * sinf(angle);
	texel_t texel = { .rough = 0.78f };
	float broad = noise(c * 40.0f, d * 40.0f, s * 16.0f, 12201u), fine = noise(c * 330.0f, d * 330.0f, s * 330.0f, 12202u);

	memcpy(texel.color, black, sizeof(black));
	mix(texel.color, dust, clamped(0.14f + 0.40f * broad + 0.10f * fine));
	texel.height = 0.0001f * fine;
	return texel;
}

// Stripes aslant, as many whole ones as fit it
static texel_t hazard_texel(float angle, float s)
{
	static const float yellow[3] = { 0.660f, 0.490f, 0.105f }, black[3] = { 0.085f, 0.083f, 0.080f };
	texel_t texel = paint_texel(YELLOW, angle, s);
	float stripes = angle / TURN + 20.0f * s / SHEET_TALL;
	float t = fabsf(stripes - floorf(stripes) - 0.5f) * 2.0f, chipped = smooth_step(0.05f, 0.12f, fabsf(texel.color[0] - texel.color[1]) < 0.09f ? 0.12f : 0.0f);
	float color[3] = { yellow[0], yellow[1], yellow[2] };

	mix(color, black, smooth_step(0.48f, 0.52f, t));
	mix(texel.color, color, 0.80f * (1.0f - 0.8f * chipped));
	return texel;
}

// A solar cell, over and over up the strip: x from its middle
static texel_t cell_texel(float x, float s)
{
	static const float blue[3] = { 0.055f, 0.085f, 0.175f }, lines[3] = { 0.420f, 0.435f, 0.450f }, sheet[3] = { 0.520f, 0.530f, 0.530f }, dust[3] = { 0.400f, 0.360f, 0.295f };
	const float high = 0.16f, half = 0.080f;
	int row = (int)(s / high);
	float y = s - ((float)row + 0.5f) * high, side = 0.0775f - fmaxf(fabsf(x), fabsf(y)), corner = 0.139f - fabsf(x) - fabsf(y);
	float in = smooth_step(-0.0004f, 0.0008f, fminf(side, corner));
	uint32_t seed = 12301u + (uint32_t)row;
	texel_t texel = { .rough = 0.16f };
	float shade = 0.85f + 0.35f * random_of(seed, 1u), dirty;
	float bus = 1.0f - smooth_step(0.0008f, 0.0016f, fabsf(fabsf(x) - 0.026f)), finger = 1.0f - smooth_step(0.10f, 0.45f, fabsf(y / 0.0050f - floorf(y / 0.0050f) - 0.5f) * 2.0f);

	(void)half;
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] = blue[k] * shade * (1.0f + 0.10f * noise(x * 60.0f, y * 60.0f, 0.5f, seed));
	}
	mix(texel.color, lines, 0.16f * finger);
	mix(texel.color, lines, 0.75f * bus);
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] = sheet[k] + (texel.color[k] - sheet[k]) * in;
	}
	dirty = clamped(0.12f + 0.35f * noise(s * 9.0f, x * 9.0f, 0.5f, 12390u) + 0.20f * noise(s * 60.0f, x * 60.0f, 0.5f, 12391u));
	mix(texel.color, dust, 0.55f * dirty);
	texel.rough += 0.55f * dirty;
	return texel;
}

// Letters, five by seven
static float letter(char which, float x, float y)
{
	static const struct
	{
		char name;
		uint8_t rows[7];
	} letters[] =
	{
		{ 'A', { 14, 17, 17, 31, 17, 17, 17 } }, { 'C', { 14, 17, 16, 16, 16, 17, 14 } }, { 'D', { 30, 17, 17, 17, 17, 17, 30 } }, { 'E', { 31, 16, 16, 30, 16, 16, 31 } },
		{ 'G', { 14, 17, 16, 23, 17, 17, 15 } }, { 'H', { 17, 17, 17, 31, 17, 17, 17 } }, { 'I', { 14, 4, 4, 4, 4, 4, 14 } }, { 'K', { 17, 18, 20, 24, 20, 18, 17 } }, { 'L', { 16, 16, 16, 16, 16, 16, 31 } },
		{ 'M', { 17, 27, 21, 21, 17, 17, 17 } }, { 'N', { 17, 25, 21, 19, 17, 17, 17 } }, { 'O', { 14, 17, 17, 17, 17, 17, 14 } }, { 'P', { 30, 17, 17, 30, 16, 16, 16 } }, { 'R', { 30, 17, 17, 30, 20, 18, 17 } },
		{ 'S', { 15, 16, 16, 14, 1, 1, 30 } }, { 'T', { 31, 4, 4, 4, 4, 4, 4 } }, { 'U', { 17, 17, 17, 17, 17, 17, 14 } }, { 'V', { 17, 17, 17, 17, 17, 10, 4 } }, { 'W', { 17, 17, 17, 21, 21, 27, 17 } },
		{ '0', { 14, 17, 19, 21, 25, 17, 14 } }, { '4', { 2, 6, 10, 18, 31, 2, 2 } }, { '7', { 31, 1, 2, 4, 8, 8, 8 } },
	};
	int column = (int)floorf(x * 5.0f), row = (int)floorf((1.0f - y) * 7.0f);

	if (column < 0 || column > 4 || row < 0 || row > 6)
	{
		return 0.0f;
	}
	for (size_t k = 0; k < sizeof(letters) / sizeof(letters[0]); k++)
	{
		if (letters[k].name == which)
		{
			return (letters[k].rows[row] >> (4 - column)) & 1 ? 1.0f : 0.0f;
		}
	}
	return 0.0f;
}

// A line of them, its middle at x, y; high: a letter's
static float words(const char *line, float px, float py, float x, float y, float high)
{
	float wide = high * 0.62f, pitch = high * 0.76f, from = x - 0.5f * (pitch * (float)strlen(line) - (pitch - wide));
	int k = (int)floorf((px - from) / pitch);

	return k >= 0 && k < (int)strlen(line) ? letter(line[k], (px - from - pitch * (float)k) / wide, (py - y) / high + 0.5f) : 0.0f;
}

// x to the right, y up, from a sign's middle (-0.5..0.5 of its height)
static texel_t sign_texel(sign_t which, float x, float y)
{
	static const float yellow[3] = { 0.680f, 0.520f, 0.090f }, black[3] = { 0.070f, 0.068f, 0.066f }, white[3] = { 0.620f, 0.615f, 0.590f }, gray[3] = { 0.190f, 0.200f, 0.205f }, dirt[3] = { 0.250f, 0.215f, 0.170f };
	static const float needle_red[3] = { 0.560f, 0.110f, 0.070f }, green[3] = { 0.130f, 0.420f, 0.230f }, amber[3] = { 0.620f, 0.360f, 0.060f }, glass[3] = { 0.110f, 0.160f, 0.140f };
	uint32_t seed = 12500u + 20u * (uint32_t)which;
	texel_t texel = { .rough = 0.50f };
	float off = sqrtf(x * x + y * y), turn = atan2f(y, x), wear, rusty[3], bumps;

	switch (which)
	{
		case SIGN_GAUGES:
		{
			memcpy(texel.color, gray, sizeof(gray));
			for (int g = 0; g < 3; g++)
			{
				float gx = x - 0.29f * (float)(g - 1), gy = y - 0.22f, r = sqrtf(gx * gx + gy * gy), a = atan2f(gx, gy);
				float at = -1.9f + 1.4f * (float)g + 0.5f * random_of(seed, (uint32_t)g), mark = a / (TURN / 24.0f);

				if (r < 0.125f)
				{
					memcpy(texel.color, white, sizeof(white));
					mix(texel.color, black, (fabsf(mark - floorf(mark + 0.5f)) < 0.14f && r > 0.088f && r < 0.110f && fabsf(a) < 2.4f) ? 0.9f : 0.0f);
					mix(texel.color, needle_red, (a > 1.5f && a < 2.4f && r > 0.094f && r < 0.110f) ? 0.8f : 0.0f);
					mix(texel.color, black, fabsf(gx * cosf(at) - gy * sinf(at)) < 0.006f && gx * sinf(at) + gy * cosf(at) > -0.02f && r < 0.095f ? 1.0f : 0.0f);
					texel.rough = 0.18f;
				}
				else if (r < 0.140f)
				{
					memcpy(texel.color, black, sizeof(black));
					texel.height = 0.0025f;
				}
			}
			for (int b = 0; b < 6; b++)
			{
				float bx = x + 0.33f - 0.105f * (float)b, by = y + 0.09f, r = sqrtf(bx * bx + by * by);

				if (r < 0.033f)
				{
					memcpy(texel.color, b == 0 ? needle_red : (b == 1 ? green : (b == 2 ? amber : black)), sizeof(black));
					texel.height = 0.0030f * sqrtf(1.0f - r / 0.033f);
					texel.rough = 0.30f;
				}
			}
			if (fabsf(x + 0.13f) < 0.27f && fabsf(y + 0.30f) < 0.10f)
			{
				memcpy(texel.color, glass, sizeof(glass));
				mix(texel.color, green, 0.75f * words("40 KW", x, y, -0.13f, -0.30f, 0.085f));
				texel.rough = 0.15f;
				texel.height = -0.002f;
			}
			else if (sqrtf((x - 0.30f) * (x - 0.30f) + (y + 0.30f) * (y + 0.30f)) < 0.075f)
			{
				memcpy(texel.color, needle_red, sizeof(black));
				texel.height = 0.004f;
			}
			break;
		}
		case SIGN_RADIATION:
		{
			// (one of its blades down)
			float mark, blade, cy = y - 0.07f, r = sqrtf(x * x + cy * cy);

			turn = atan2f(cy, x);
			blade = fabsf(fmodf(turn + TURN * 2.25f + TURN / 6.0f, TURN / 3.0f) - TURN / 6.0f);
			mark = r < 0.055f || (r > 0.085f && r < 0.285f && blade < TURN / 12.0f) ? 1.0f : 0.0f;
			memcpy(texel.color, yellow, sizeof(yellow));
			mix(texel.color, black, mark);
			mix(texel.color, black, fmaxf(fabsf(x), fabsf(y)) > 0.445f && fmaxf(fabsf(x), fabsf(y)) < 0.470f ? 1.0f : 0.0f);
			mix(texel.color, black, words("RADIATION", x, y, 0.0f, -0.34f, 0.115f));
			break;
		}
		case SIGN_LOUVERS:
		{
			float slat = (y + 0.5f) * 11.0f, t = slat - floorf(slat), border = fmaxf(fabsf(x), fabsf(y));

			memcpy(texel.color, gray, sizeof(gray));
			if (border < 0.455f)
			{
				texel.height = 0.012f * t;
				mix(texel.color, black, 0.92f * (1.0f - smooth_step(0.02f, 0.40f, t)));
			}
			break;
		}
		case SIGN_VOLTAGE:
		{
			// (a triangle, a bolt in it)
			float ty = y - 0.06f, in = fminf(ty + 0.20f, 0.20f - ty * 0.5f - 0.866f * fabsf(x));
			// (two slanted strokes, the lower one set to the right, meeting in the middle)
			float upper = fminf(0.026f - fabsf(x - 0.38f * (ty - 0.09f) + 0.004f), fminf(0.155f - ty, ty + 0.010f)), lower = fminf(0.022f - fabsf(x - 0.38f * (ty + 0.09f) - 0.006f), fminf(0.022f - ty, ty + 0.165f));
			float bolt = fmaxf(upper, lower);

			memcpy(texel.color, white, sizeof(white));
			if (in > 0.0f)
			{
				memcpy(texel.color, in > 0.030f ? yellow : black, sizeof(yellow));
				mix(texel.color, black, bolt > 0.0f ? 1.0f : 0.0f);
			}
			mix(texel.color, black, words("400 V", x, y, 0.0f, -0.34f, 0.130f));
			break;
		}
		case SIGN_PLATE:
		{
			memcpy(texel.color, white, sizeof(white));
			mix(texel.color, black, fmaxf(fabsf(x), fabsf(y)) > 0.455f ? 0.8f : 0.0f);
			mix(texel.color, black, words("POWER", x, y, 0.0f, 0.30f, 0.17f));
			mix(texel.color, black, words("MODULE", x, y, 0.0f, 0.08f, 0.15f));
			mix(texel.color, needle_red, words("07", x, y, 0.0f, -0.17f, 0.22f));
			mix(texel.color, black, words("CAUTION HOT", x, y, 0.0f, -0.38f, 0.085f));
			break;
		}
		case SIGN_KEEP_OUT:
		{
			memcpy(texel.color, white, sizeof(white));
			mix(texel.color, needle_red, y > 0.17f && y < 0.43f && fabsf(x) < 0.44f ? 1.0f : 0.0f);
			mix(texel.color, white, words("DANGER", x, y, 0.0f, 0.30f, 0.160f));
			mix(texel.color, black, words("KEEP", x, y, 0.0f, 0.02f, 0.205f));
			mix(texel.color, black, words("OUT", x, y, 0.0f, -0.25f, 0.205f));
			mix(texel.color, black, fmaxf(fabsf(x), fabsf(y)) > 0.455f && fmaxf(fabsf(x), fabsf(y)) < 0.475f ? 1.0f : 0.0f);
			break;
		}
		case SIGN_GLASS:
		{
			// (nothing shows through a glass here: what one would see in it is
			// painted, lighter where the flame is, sooty at its top)
			static const float milk[3] = { 0.560f, 0.520f, 0.420f }, amber_glow[3] = { 0.690f, 0.520f, 0.260f }, soot[3] = { 0.085f, 0.070f, 0.058f }, shine[3] = { 0.780f, 0.770f, 0.720f };
			float up = (y + 0.5f) * SIGN_HIGH - GLASS_FOOT, c = cosf(TURN * x), d = sinf(TURN * x), t = up / 0.125f;
			float streaks = noise(c * 2.6f, d * 2.6f, up * 7.0f, seed), smoke = noise(c * 1.5f, d * 1.5f, up * 26.0f, seed + 1u) + 0.4f * noise(c * 6.0f, d * 6.0f, up * 90.0f, seed + 2u);
			float gleam = expf(-powf((x + 0.17f) / 0.018f, 2.0f)) + expf(-powf((x - 0.33f) / 0.018f, 2.0f)) + 0.5f * expf(-powf((x + 0.10f) / 0.008f, 2.0f));

			memcpy(texel.color, milk, sizeof(milk));
			mix(texel.color, amber_glow, 0.85f * expf(-powf((t - 0.36f) / 0.24f, 2.0f)));
			mix(texel.color, dirt, clamped(0.18f + 0.5f * streaks));
			mix(texel.color, soot, clamped(0.92f * smooth_step(0.50f, 1.02f, t + 0.16f * smoke)));
			mix(texel.color, soot, 0.75f * smooth_step(0.12f, -0.02f, t));
			mix(texel.color, shine, 0.65f * gleam * smooth_step(0.10f, 0.25f, t) * smooth_step(0.80f, 0.60f, t));
			texel.rough = 0.13f + 0.25f * clamped(0.5f + smoke);
			return texel;
		}
		case SIGN_BLANK:
		{
			// (one's back)
			memcpy(texel.color, white, sizeof(white));
			mix(texel.color, gray, 0.55f);
			break;
		}
		default:
		{
			// (a fan behind its guard)
			float ring = off / 0.052f, blade = fmodf(turn + TURN * 2.0f + 3.0f * off, TURN / 7.0f) / (TURN / 7.0f);

			memcpy(texel.color, gray, sizeof(gray));
			if (off < 0.44f)
			{
				mix(texel.color, black, off < 0.09f ? 0.4f : (blade < 0.62f ? 0.45f : 0.95f));
				texel.height = -0.008f + (off < 0.09f ? 0.004f : 0.004f * (1.0f - blade));
				if (fabsf(ring - floorf(ring + 0.5f)) < 0.10f || fabsf(sinf(2.0f * turn)) < 0.022f / fmaxf(off, 0.05f))
				{
					memcpy(texel.color, white, sizeof(white));
					mix(texel.color, gray, 0.5f);
					texel.height = 0.002f;
				}
			}
			break;
		}
	}
	// (the years over all of them)
	wear = 0.5f * noise(x * 7.0f, y * 7.0f, 0.5f, seed + 10u) + 0.3f * noise(x * 26.0f, y * 26.0f, 0.5f, seed + 11u) + 0.15f * noise(x * 90.0f, y * 90.0f, 0.5f, seed + 12u);
	mix(texel.color, dirt, clamped(0.14f + 0.35f * wear + 0.12f * noise(x * 22.0f, y * 2.0f, 0.5f, seed + 13u)));
	rust_color(x * 0.4f, y * 0.4f, 0.5f, 1.0f, seed + 14u, rusty, &bumps);
	mix(texel.color, rusty, 0.90f * smooth_step(0.45f, 0.48f, wear));
	texel.rough += 0.35f * smooth_step(0.40f, 0.48f, wear);
	return texel;
}

static texel_t strip_texel(int which, float turned, float s)
{
	float angle = TURN * turned;

	switch (which)
	{
		case RUST: return rust_texel(angle, s);
		case STEEL: return steel_texel(angle, s);
		case RUBBER: return rubber_texel(angle, s);
		case HAZARD: return hazard_texel(angle, s);
		default: return paint_texel(which, angle, s);
	}
}

static texel_t sheet_texel(const void *of, float across, float s)
{
	float place = across * METERS_TO_PLACE;
	int which = 0;

	(void)of;
	while (which < STRIP_COUNT - 1 && place >= strip_widths[which])
	{
		place -= strip_widths[which++];
	}
	if (which == CELLS)
	{
		return cell_texel((place - 0.5f * strip_widths[CELLS]) / METERS_TO_PLACE, s);
	}
	if (which == SIGNS)
	{
		int sign = (int)(s / SIGN_HIGH);

		sign = sign < SIGN_COUNT ? sign : SIGN_COUNT - 1;
		// (seen from its front, places grow to the left)
		return sign_texel((sign_t)sign, 0.5f - place / strip_widths[SIGNS], s / SIGN_HIGH - (float)sign - 0.5f);
	}
	{
		float turned = (place - part_inset(strip_widths[which])) / (strip_widths[which] - 2.0f * part_inset(strip_widths[which]));
		texel_t made = strip_texel(which, turned, s);

		return s > SHEET_TALL - 0.2f ? blended(made, strip_texel(which, turned, s - SHEET_TALL), smooth_step(SHEET_TALL - 0.2f, SHEET_TALL, s)) : made;
	}
}

// ---------------------------------------------------------------------------
// Parts of it

static const float RIGHT[3] = { 1.0f, 0.0f, 0.0f }, LEFT[3] = { -1.0f, 0.0f, 0.0f }, UP[3] = { 0.0f, 1.0f, 0.0f }, FRONT[3] = { 0.0f, 0.0f, 1.0f }, BACK[3] = { 0.0f, 0.0f, -1.0f };

// A flat piece, its middle at, looking along out, up: the way its paint's runs run
static void panel(assembly_t *assembly, const float at[3], const float out[3], const float up[3], float wide, float high, strip_t strip)
{
	float across[3], inset = part_inset(strip_widths[strip]), left = strip_left(strip) + inset, width = strip_widths[strip] - 2.0f * inset, meters = width / METERS_TO_PLACE;
	int columns = (int)ceilf(wide / meters - 1e-3f);
	float start = strip == CELLS ? 0.0f : SHEET_TALL * part_chance(assembly);

	if (strip == CELLS)
	{
		// (whole cells)
		left -= inset;
		width += 2.0f * inset;
		meters = width / METERS_TO_PLACE;
		columns = (int)(wide / meters + 0.5f);
	}
	cross(out, up, across);
	for (int c = 0; c < columns; c++)
	{
		float from = -0.5f * wide + meters * (float)c, to = fminf(from + meters, 0.5f * wide), corners[4][3], share = (to - from) / meters;
		// (paint: each from another height of the sheet, or its chips stand in rows)
		float low = (int)strip < PAINTS ? fmodf(start + 0.382f * SHEET_TALL * (float)c, SHEET_TALL) : start;
		const float places[4][2] = { { left, low }, { left + width * share, low }, { left + width * share, low + high }, { left, low + high } };

		for (int k = 0; k < 3; k++)
		{
			corners[0][k] = at[k] + across[k] * from - up[k] * 0.5f * high;
			corners[1][k] = at[k] + across[k] * to - up[k] * 0.5f * high;
			corners[2][k] = at[k] + across[k] * to + up[k] * 0.5f * high;
			corners[3][k] = at[k] + across[k] * from + up[k] * 0.5f * high;
		}
		part_face(assembly, (const float (*)[3])corners, out, across, places);
	}
}

static void sign(assembly_t *assembly, float x, float y, float z, const float out[3], const float up[3], float wide, float high, sign_t which)
{
	float across[3], corners[4][3], left = strip_left(SIGNS) + 2.0f, width = strip_widths[SIGNS] - 4.0f, low = SIGN_HIGH * (float)which + 0.003f, tall = SIGN_HIGH - 0.006f;
	const float places[4][2] = { { left, low }, { left + width, low }, { left + width, low + tall }, { left, low + tall } }, at[3] = { x, y, z };

	cross(out, up, across);
	for (int k = 0; k < 3; k++)
	{
		corners[0][k] = at[k] - across[k] * 0.5f * wide - up[k] * 0.5f * high;
		corners[1][k] = at[k] + across[k] * 0.5f * wide - up[k] * 0.5f * high;
		corners[2][k] = at[k] + across[k] * 0.5f * wide + up[k] * 0.5f * high;
		corners[3][k] = at[k] - across[k] * 0.5f * wide + up[k] * 0.5f * high;
	}
	part_face(assembly, (const float (*)[3])corners, out, across, places);
}

// A box, its edges cut: worn to the metal (edge: their strip)
static void box(assembly_t *assembly, float x, float y, float z, float wide, float high, float deep, float bevel, strip_t strip, strip_t edge)
{
	const float half[3] = { 0.5f * wide, 0.5f * high, 0.5f * deep };
	float cut = assembly->level < 2 ? bevel : 0.0f, start = SHEET_TALL * part_chance(assembly), middle = strip_left(edge) + 0.5f * strip_widths[edge];

	for (int axis = 0; axis < 3; axis++)
	{
		for (int side = -1; side <= 1; side += 2)
		{
			float out[3] = { 0.0f, 0.0f, 0.0f }, up[3] = { 0.0f, 0.0f, 0.0f }, at[3] = { x, y, z };
			int tall = axis == 1 ? 2 : 1, broad = 3 - axis - tall;

			out[axis] = (float)side;
			up[tall] = 1.0f;
			at[axis] += half[axis] * (float)side;
			panel(assembly, at, out, up, 2.0f * (half[broad] - cut), 2.0f * (half[tall] - cut), strip);
		}
	}
	if (cut <= 0.0f)
	{
		return;
	}
	for (int axis = 0; axis < 3; axis++)
	{
		int one = (axis + 1) % 3, other = (axis + 2) % 3;

		for (int corner = 0; corner < 4; corner++)
		{
			float a = corner % 2 == 0 ? 1.0f : -1.0f, b = corner < 2 ? 1.0f : -1.0f, normal[3] = { 0.0f, 0.0f, 0.0f }, way[3] = { 0.0f, 0.0f, 0.0f }, tangent[3], corners[4][3];
			float length = 2.0f * (half[axis] - cut), wide_place = 1.42f * cut * METERS_TO_PLACE;
			const float centre[3] = { x, y, z };
			float places[4][2] = { { middle - 0.5f * wide_place, start }, { middle + 0.5f * wide_place, start }, { middle + 0.5f * wide_place, start + length }, { middle - 0.5f * wide_place, start + length } };

			normal[one] = a;
			normal[other] = b;
			unit(normal);
			way[axis] = 1.0f;
			cross(normal, way, tangent);
			for (int q = 0; q < 4; q++)
			{
				// (which of its two long sides is the first along the tangent)
				bool on_one = (q == 0 || q == 3) == (tangent[one] * a > 0.0f ? false : true);

				corners[q][axis] = centre[axis] + (q < 2 ? -1.0f : 1.0f) * (half[axis] - cut);
				corners[q][one] = centre[one] + a * (half[one] - (on_one ? cut : 0.0f));
				corners[q][other] = centre[other] + b * (half[other] - (on_one ? 0.0f : cut));
			}
			part_face(assembly, (const float (*)[3])corners, normal, tangent, (const float (*)[2])places);
		}
	}
	for (int corner = 0; corner < 8; corner++)
	{
		float s[3] = { corner & 1 ? 1.0f : -1.0f, corner & 2 ? 1.0f : -1.0f, corner & 4 ? 1.0f : -1.0f }, normal[3] = { s[0], s[1], s[2] }, tangent[3] = { -s[1], s[0], 0.0f };
		const float centre[3] = { x, y, z };
		uint32_t made[3];

		unit(normal);
		for (int q = 0; q < 3; q++)
		{
			float at[3];

			for (int k = 0; k < 3; k++)
			{
				at[k] = centre[k] + s[k] * (half[k] - (k == q ? 0.0f : cut));
			}
			made[q] = part_vertex(assembly, at, normal, tangent, middle + 4.0f * (float)q, start + 0.005f * (float)(q % 2));
		}
		add_triangle(assembly->mesh, made[0], made[1], made[2]);
	}
}

static void turned_part(assembly_t *assembly, float x, float y, float z, const float way[3], const float (*outline)[2], int count, int sides, strip_t strip)
{
	assembly->lap = (int)strip < PAINTS || strip == RUST || strip == STEEL ? 0.382f * SHEET_TALL : 0.0f;
	part_lathe(assembly, (float[3]){ x, y, z }, way, outline, count, sides, strip_left(strip), strip_widths[strip], SHEET_METERS, SHEET_TALL * part_chance(assembly));
	assembly->lap = 0.0f;
}

// A flat round one, looking up or down: strip beside strip (turned on the
// lathe it would be all pinched in its middle)
static void round_plate(assembly_t *assembly, float x, float y, float z, bool up, float radius, strip_t strip)
{
	const float inset = part_inset(strip_widths[strip]), width = strip_widths[strip] - 2.0f * inset, wide = width / METERS_TO_PLACE, ways = up ? 1.0f : -1.0f;
	const float normal[3] = { 0.0f, ways, 0.0f }, tangent[3] = { ways, 0.0f, 0.0f };
	int columns = (int)ceilf(2.0f * radius / wide), parts = assembly->level < 2 ? 14 / columns + 1 : 6 / columns + 1;
	float start = SHEET_TALL * part_chance(assembly);

	for (int c = 0; c < columns; c++)
	{
		float left = -radius + 2.0f * radius * (float)c / (float)columns, share = 2.0f * radius / (float)columns;
		float low = fmodf(start + 0.382f * SHEET_TALL * (float)c, SHEET_TALL) + radius;

		for (int q = 0; q < parts; q++)
		{
			float corners[4][3], places[4][2];

			for (int k = 0; k < 4; k++)
			{
				float t = ((float)q + (k == 0 || k == 3 ? 0.0f : 1.0f)) / (float)parts, at = left + share * t, reach = sqrtf(fmaxf(radius * radius - at * at, 0.0f));

				corners[k][0] = x + at;
				corners[k][1] = y;
				corners[k][2] = z + (k < 2 ? -reach : reach);
				places[k][0] = strip_left(strip) + inset + width * (up ? t : 1.0f - t);
				places[k][1] = low + (k < 2 ? -reach : reach);
			}
			part_face(assembly, (const float (*)[3])corners, normal, tangent, (const float (*)[2])places);
		}
	}
}

// A plain one, both its ends shut
static void cylinder(assembly_t *assembly, float x, float y, float z, const float way[3], float length, float radius, int sides, strip_t strip)
{
	float cut = fminf(0.12f * radius, 0.008f);
	const float outline[6][2] = { { 0.0f, 0.0f }, { 0.0f, radius - cut }, { cut, radius }, { length - cut, radius }, { length, radius - cut }, { length, 0.0f } };

	turned_part(assembly, x, y, z, way, outline, 6, sides, strip);
}

// (through its places in a curve; stiff: straight from one to the next)
static void bent_pipe(assembly_t *assembly, const float (*path)[4], int count, int sides, strip_t strip)
{
	float smooth[64][4];
	int parts = assembly->level == 0 ? 5 : (assembly->level == 1 ? 3 : 1), made = 0;

	for (int i = 0; i + 1 < count; i++)
	{
		const float *a = path[i > 0 ? i - 1 : 0], *b = path[i], *c = path[i + 1], *d = path[i + 2 < count ? i + 2 : count - 1];

		for (int q = 0; q < parts && made < 63; q++)
		{
			float t = (float)q / (float)parts;

			for (int k = 0; k < 4; k++)
			{
				smooth[made][k] = b[k] + 0.5f * t * (c[k] - a[k] + t * (2.0f * a[k] - 5.0f * b[k] + 4.0f * c[k] - d[k] + t * (3.0f * (b[k] - c[k]) + d[k] - a[k])));
			}
			made++;
		}
	}
	memcpy(smooth[made++], path[count - 1], sizeof(smooth[0]));
	part_tube(assembly, (const float (*)[4])smooth, made, sides, strip_left(strip), strip_widths[strip], 0.9f * part_chance(assembly), true);
}

static void pipe(assembly_t *assembly, const float (*path)[4], int count, int sides, strip_t strip)
{
	part_tube(assembly, path, count, sides, strip_left(strip), strip_widths[strip], 1.6f * part_chance(assembly), true);
}

static void straight_pipe(assembly_t *assembly, float ax, float ay, float az, float bx, float by, float bz, float radius, int sides, strip_t strip)
{
	const float path[2][4] = { { ax, ay, az, radius }, { bx, by, bz, radius } };

	pipe(assembly, path, 2, sides, strip);
}

static void bolt(assembly_t *assembly, float x, float y, float z, const float way[3], float radius)
{
	if (assembly->level < 2)
	{
		const float outline[3][2] = { { 0.0f, radius }, { 0.9f * radius, radius * 0.94f }, { 0.95f * radius, 0.0f } };

		turned_part(assembly, x, y, z, way, outline, 3, 6, STEEL);
	}
}

// A grip to pull something open by, along way, standing off along out
static void grip(assembly_t *assembly, float x, float y, float z, const float way[3], const float out[3], float length, strip_t strip)
{
	float path[4][4];

	if (assembly->level > 1)
	{
		return;
	}
	for (int i = 0; i < 4; i++)
	{
		float along = (i < 2 ? -0.5f : 0.5f) * length, off = i == 0 || i == 3 ? 0.0f : 0.035f;

		for (int k = 0; k < 3; k++)
		{
			path[i][k] = (k == 0 ? x : (k == 1 ? y : z)) + way[k] * along + out[k] * off;
		}
		path[i][3] = 0.0075f;
	}
	pipe(assembly, (const float (*)[4])path, 4, 7, strip);
}

// ---------------------------------------------------------------------------
// The machines

static void make_drum(assembly_t *assembly, strip_t strip)
{
	// (its rims rolled, two ribs)
	static const float outline[27][2] =
	{
		{ 0.012f, 0.276f }, { 0.002f, 0.281f }, { 0.000f, 0.287f }, { 0.003f, 0.293f }, { 0.012f, 0.294f }, { 0.024f, 0.286f },
		{ 0.268f, 0.286f }, { 0.278f, 0.290f }, { 0.287f, 0.2955f }, { 0.295f, 0.297f }, { 0.303f, 0.2955f }, { 0.312f, 0.290f }, { 0.322f, 0.286f },
		{ 0.558f, 0.286f }, { 0.568f, 0.290f }, { 0.577f, 0.2955f }, { 0.585f, 0.297f }, { 0.593f, 0.2955f }, { 0.602f, 0.290f }, { 0.612f, 0.286f },
		{ 0.856f, 0.286f }, { 0.868f, 0.294f }, { 0.877f, 0.293f }, { 0.880f, 0.287f }, { 0.878f, 0.281f }, { 0.868f, 0.277f }, { 0.866f, 0.274f },
	};

	turned_part(assembly, 0.0f, 0.0f, 0.0f, UP, outline, 27, 36, strip);
	round_plate(assembly, 0.0f, 0.866f, 0.0f, true, 0.276f, strip);
	round_plate(assembly, 0.0f, 0.012f, 0.0f, false, 0.278f, strip);
	cylinder(assembly, 0.185f, 0.862f, 0.05f, UP, 0.018f, 0.032f, 12, STEEL);
	cylinder(assembly, -0.170f, 0.862f, -0.09f, UP, 0.014f, 0.017f, 10, STEEL);
}

static void make_jerrycan(assembly_t *assembly, strip_t strip)
{
	box(assembly, 0.0f, 0.205f, 0.0f, 0.345f, 0.410f, 0.158f, 0.028f, strip, strip);
	// (the seam round it, a cross pressed into each side)
	box(assembly, 0.0f, 0.205f, 0.0f, 0.357f, 0.422f, 0.010f, 0.004f, strip, strip);
	for (int side = -1; side <= 1; side += 2)
	{
		for (int k = -1; k <= 1 && assembly->level < 2; k += 2)
		{
			float z = 0.079f * (float)side;
			const float path[2][4] = { { -0.110f * (float)k, 0.075f, z - 0.004f * (float)side, 0.0115f }, { 0.110f * (float)k, 0.325f, z - 0.004f * (float)side, 0.0115f } };

			pipe(assembly, path, 2, 8, strip);
		}
	}
	// (three grips: one can is carried by two, two by one)
	for (int k = -1; k <= 1; k++)
	{
		float z = 0.046f * (float)k;
		const float path[4][4] = { { -0.120f, 0.402f, z, 0.0085f }, { -0.100f, 0.445f, z, 0.0085f }, { 0.040f, 0.445f, z, 0.0085f }, { 0.062f, 0.402f, z, 0.0085f } };

		pipe(assembly, path, 4, 8, strip);
	}
	{
		const float way[3] = { 0.42f, 0.91f, 0.0f };

		cylinder(assembly, 0.110f, 0.395f, 0.0f, way, 0.050f, 0.030f, 14, strip);
		cylinder(assembly, 0.129f, 0.436f, 0.0f, way, 0.016f, 0.036f, 14, STEEL);
		straight_pipe(assembly, 0.108f, 0.462f, 0.0f, 0.172f, 0.430f, 0.0f, 0.0060f, 6, STEEL);
	}
}

#define PANEL_WIDE 0.96f                   // six cells
#define PANEL_HIGH 1.60f                   // ten

static void make_solar_panel(assembly_t *assembly, const float base[3])
{
	const float tilt = 0.66f;              // from lying flat (radians)
	const float low = 0.42f, front = 0.62f;
	const float rise = PANEL_HIGH * sinf(tilt), run = PANEL_HIGH * cosf(tilt);

	// Its stand: rails, legs, braces
	for (int side = -1; side <= 1; side += 2)
	{
		float x = 0.78f * (float)side;

		straight_pipe(assembly, x, -0.12f, front - 0.10f * run, x, low + 0.10f * rise - 0.03f, front - 0.10f * run, 0.021f, 10, STEEL);
		straight_pipe(assembly, x, -0.12f, front - 0.90f * run, x, low + 0.90f * rise - 0.03f, front - 0.90f * run, 0.021f, 10, STEEL);
		straight_pipe(assembly, x, low - 0.030f, front + 0.02f, x, low + rise + 0.002f, front - run - 0.02f, 0.021f, 10, STEEL);
		straight_pipe(assembly, x, 0.16f, front - 0.10f * run, x, low + 0.62f * rise, front - 0.90f * run, 0.014f, 8, STEEL);
		box(assembly, x, 0.006f, front - 0.10f * run, 0.16f, 0.012f, 0.16f, 0.002f, RUST, RUST);
		box(assembly, x, 0.006f, front - 0.90f * run, 0.16f, 0.012f, 0.16f, 0.002f, RUST, RUST);
	}
	straight_pipe(assembly, -0.78f, 0.25f, front - 0.90f * run, 0.78f, low + 0.75f * rise, front - 0.90f * run, 0.014f, 8, STEEL);
	straight_pipe(assembly, -1.02f, low + 0.22f * rise - 0.012f, front - 0.22f * run - 0.008f, 1.02f, low + 0.22f * rise - 0.012f, front - 0.22f * run - 0.008f, 0.019f, 10, STEEL);
	straight_pipe(assembly, -1.02f, low + 0.78f * rise - 0.012f, front - 0.78f * run - 0.008f, 1.02f, low + 0.78f * rise - 0.012f, front - 0.78f * run - 0.008f, 0.019f, 10, STEEL);
	// Two panels side by side (lying in x, z, their heads away, then tilted)
	for (int side = -1; side <= 1; side += 2)
	{
		float x = 0.505f * (float)side;

		part_stand(assembly, base, x, low + 0.030f, front, 0.0f, tilt);
		box(assembly, 0.0f, -0.004f, -0.5f * PANEL_HIGH, PANEL_WIDE, 0.012f, PANEL_HIGH, 0.0f, WHITE, WHITE);
		panel(assembly, (float[3]){ 0.0f, 0.0075f, -0.5f * PANEL_HIGH }, UP, BACK, PANEL_WIDE, PANEL_HIGH, CELLS);
		for (int k = -1; k <= 1; k += 2)
		{
			box(assembly, (0.5f * PANEL_WIDE + 0.012f) * (float)k, -0.006f, -0.5f * PANEL_HIGH, 0.026f, 0.038f, PANEL_HIGH + 0.050f, 0.003f, STEEL, STEEL);
			box(assembly, 0.0f, -0.006f, -0.5f * PANEL_HIGH + (0.5f * PANEL_HIGH + 0.012f) * (float)k, PANEL_WIDE, 0.038f, 0.026f, 0.003f, STEEL, STEEL);
		}
		box(assembly, 0.0f, -0.030f, -0.82f * PANEL_HIGH, 0.13f, 0.030f, 0.10f, 0.004f, RUBBER, RUBBER);
	}
	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	{
		// The box its batteries are in, the cables to it
		float x = 0.30f, z = front - 1.02f * run + 0.10f;
		const float one[6][4] = { { -0.505f, low + 0.82f * rise - 0.03f, front - 0.80f * run, 0.0065f }, { -0.40f, low + 0.62f * rise, front - 0.84f * run, 0.0065f }, { -0.15f, 0.40f, z + 0.10f, 0.0065f }, { 0.05f, 0.18f, z + 0.12f, 0.0065f }, { 0.13f, 0.20f, z + 0.05f, 0.0065f }, { 0.16f, 0.24f, z, 0.0065f } };
		const float two[5][4] = { { 0.505f, low + 0.82f * rise - 0.03f, front - 0.80f * run, 0.0065f }, { 0.50f, low + 0.55f * rise, front - 0.88f * run, 0.0065f }, { 0.47f, 0.55f, z + 0.03f, 0.0065f }, { 0.42f, 0.46f, z + 0.02f, 0.0065f }, { 0.38f, 0.40f, z, 0.0065f } };

		box(assembly, x, 0.210f, z, 0.46f, 0.36f, 0.30f, 0.010f, SLATE, STEEL);
		box(assembly, x, 0.400f, z, 0.49f, 0.035f, 0.33f, 0.008f, SLATE, STEEL);
		box(assembly, x, 0.015f, z, 0.40f, 0.030f, 0.26f, 0.004f, RUST, RUST);
		sign(assembly, x - 0.10f, 0.225f, z - 0.1520f, BACK, UP, 0.15f, 0.15f, SIGN_VOLTAGE);
		grip(assembly, x + 0.12f, 0.27f, z - 0.150f, RIGHT, BACK, 0.12f, STEEL);
		bent_pipe(assembly, one, 6, 7, RUBBER);
		bent_pipe(assembly, two, 5, 7, RUBBER);
	}
}

static void make_engine(assembly_t *assembly)
{
	// (its crank along x, its pulleys on the left)
	box(assembly, -0.50f, 0.640f, -0.02f, 0.66f, 0.30f, 0.30f, 0.015f, SLATE, STEEL);
	box(assembly, -0.50f, 0.445f, -0.02f, 0.58f, 0.11f, 0.24f, 0.020f, SLATE, STEEL);
	box(assembly, -0.50f, 0.830f, -0.03f, 0.64f, 0.09f, 0.24f, 0.010f, RUST, STEEL);
	box(assembly, -0.50f, 0.905f, -0.03f, 0.60f, 0.07f, 0.18f, 0.018f, RED, STEEL);
	for (int k = 0; k < 4; k++)
	{
		float x = -0.725f + 0.150f * (float)k;
		const float feed[4][4] = { { x, 0.90f, 0.07f, 0.0045f }, { x + 0.02f, 0.93f, 0.115f, 0.0045f }, { x + 0.03f, 0.84f, 0.155f, 0.0045f }, { -0.60f + 0.03f * (float)k, 0.70f, 0.170f, 0.0045f } };

		cylinder(assembly, x, 0.865f, 0.080f, UP, 0.055f, 0.014f, 8, STEEL);
		if (assembly->level < 2)
		{
			bent_pipe(assembly, feed, 4, 5, STEEL);
		}
		bolt(assembly, x + 0.07f, 0.940f, -0.03f, UP, 0.011f);
	}
	box(assembly, -0.55f, 0.660f, 0.175f, 0.24f, 0.11f, 0.075f, 0.008f, STEEL, STEEL);
	cylinder(assembly, -0.30f, 0.560f, 0.165f, UP, 0.150f, 0.045f, 16, WHITE);
	cylinder(assembly, -0.92f, 0.560f, -0.02f, RIGHT, 0.055f, 0.085f, 20, STEEL);
	cylinder(assembly, -0.92f, 0.800f, 0.09f, RIGHT, 0.050f, 0.048f, 16, STEEL);
	cylinder(assembly, -0.90f, 0.700f, 0.16f, RIGHT, 0.180f, 0.058f, 16, STEEL);
	{
		// (its belt)
		const float belt[8][4] = { { -0.905f, 0.475f, -0.02f, 0.0085f }, { -0.905f, 0.530f, 0.072f, 0.0085f }, { -0.905f, 0.680f, 0.200f, 0.0085f }, { -0.905f, 0.740f, 0.205f, 0.0085f }, { -0.905f, 0.835f, 0.130f, 0.0085f }, { -0.905f, 0.850f, 0.080f, 0.0085f }, { -0.905f, 0.600f, -0.098f, 0.0085f }, { -0.905f, 0.475f, -0.02f, 0.0085f } };
		const float hose[5][4] = { { -0.80f, 0.92f, 0.03f, 0.024f }, { -0.88f, 0.97f, 0.03f, 0.024f }, { -0.95f, 1.00f, 0.01f, 0.024f }, { -1.00f, 1.02f, 0.0f, 0.024f }, { -1.04f, 1.02f, 0.0f, 0.024f } };
		const float exhaust[6][4] = { { -0.72f, 0.82f, -0.17f, 0.032f }, { -0.45f, 0.82f, -0.19f, 0.036f }, { -0.20f, 0.83f, -0.19f, 0.038f }, { -0.12f, 0.90f, -0.17f, 0.038f }, { -0.11f, 1.10f, -0.12f, 0.038f }, { -0.11f, 1.44f, -0.10f, 0.038f } };

		pipe(assembly, belt, 8, 6, RUBBER);
		bent_pipe(assembly, hose, 5, 10, RUBBER);
		bent_pipe(assembly, exhaust, 6, 12, RUST);
	}
	cylinder(assembly, -0.62f, 1.060f, 0.06f, RIGHT, 0.34f, 0.075f, 20, OLIVE);
}

static void make_diesel(assembly_t *assembly, const float base[3])
{
	const float half = 1.10f, deep = 0.44f, floor = 0.30f, roof = 1.42f, thick = 0.030f;

	// Its base, the tank in it
	for (int side = -1; side <= 1; side += 2)
	{
		float s = (float)side;

		box(assembly, 0.0f, 0.045f, 0.36f * s, 2.36f, 0.090f, 0.11f, 0.006f, RUST, STEEL);
		panel(assembly, (float[3]){ 0.0f, 0.190f, (deep + 0.0215f) * s }, side < 0 ? BACK : FRONT, RIGHT, 0.105f, 2.24f, HAZARD);
	}
	box(assembly, 0.0f, 0.190f, 0.0f, 2.28f, 0.200f, 2.0f * deep + 0.040f, 0.010f, SLATE, STEEL);
	// The right half of its hood: shut
	box(assembly, 0.56f, 0.5f * (floor + roof), 0.0f, 1.08f, roof - floor, 2.0f * deep, 0.012f, YELLOW, STEEL);
	box(assembly, 0.27f, 0.86f, deep + 0.006f, 0.44f, 0.96f, 0.022f, 0.006f, YELLOW, STEEL);
	box(assembly, 0.80f, 0.61f, deep + 0.006f, 0.50f, 0.46f, 0.022f, 0.006f, YELLOW, STEEL);
	grip(assembly, 0.44f, 0.86f, deep + 0.016f, UP, FRONT, 0.13f, STEEL);
	sign(assembly, 0.27f, 0.55f, deep + 0.0185f, FRONT, UP, 0.36f, 0.28f, SIGN_LOUVERS);
	sign(assembly, 0.80f, 0.61f, deep + 0.0185f, FRONT, UP, 0.42f, 0.38f, SIGN_LOUVERS);
	sign(assembly, 0.27f, 1.15f, deep + 0.0185f, FRONT, UP, 0.16f, 0.16f, SIGN_VOLTAGE);
	// (its panel, in a frame)
	box(assembly, 0.80f, 1.115f, deep + 0.004f, 0.50f, 0.46f, 0.034f, 0.008f, SLATE, STEEL);
	sign(assembly, 0.80f, 1.115f, deep + 0.0220f, FRONT, UP, 0.43f, 0.40f, SIGN_GAUGES);
	// Its left half: open, its engine in it
	box(assembly, -0.54f, 0.5f * (floor + roof), -deep + 0.5f * thick, 1.10f, roof - floor, thick, 0.006f, YELLOW, STEEL);
	box(assembly, -0.54f, roof - 0.5f * thick, 0.0f, 1.10f, thick, 2.0f * deep, 0.006f, YELLOW, STEEL);
	box(assembly, -half + 0.5f * thick, 0.5f * (floor + roof), 0.0f, thick, roof - floor, 2.0f * deep, 0.006f, YELLOW, STEEL);
	box(assembly, -0.54f, floor + 0.040f, deep - 0.5f * thick, 1.04f, 0.080f, thick, 0.005f, YELLOW, STEEL);
	box(assembly, -0.54f, roof - 0.070f, deep - 0.5f * thick, 1.04f, 0.080f, thick, 0.005f, YELLOW, STEEL);
	box(assembly, -half + 0.060f, 0.5f * (floor + roof), deep - 0.5f * thick, 0.070f, roof - floor - 0.03f, thick, 0.005f, YELLOW, STEEL);
	box(assembly, -1.030f, 0.86f, 0.0f, 0.070f, 0.90f, 0.70f, 0.008f, STEEL, STEEL);
	sign(assembly, -half - 0.0015f, 0.86f, 0.0f, LEFT, UP, 0.74f, 0.90f, SIGN_FAN);
	sign(assembly, -0.54f, 0.86f, -deep - 0.0015f, BACK, UP, 0.72f, 0.60f, SIGN_LOUVERS);
	sign(assembly, 0.60f, 0.78f, -deep - 0.0015f, BACK, UP, 0.62f, 0.50f, SIGN_LOUVERS);
	sign(assembly, 0.60f, 1.24f, -deep - 0.0015f, BACK, UP, 0.24f, 0.20f, SIGN_VOLTAGE);
	make_engine(assembly);
	// Its door, thrown open on the left
	part_stand(assembly, base, -half + 0.03f, 0.0f, deep + 0.012f, -1.95f, 0.0f);
	box(assembly, 0.50f, 0.5f * (floor + roof) - 0.01f, 0.0f, 0.97f, roof - floor - 0.18f, 0.024f, 0.006f, YELLOW, STEEL);
	sign(assembly, 0.50f, 0.70f, 0.0135f, FRONT, UP, 0.60f, 0.34f, SIGN_LOUVERS);
	grip(assembly, 0.92f, 0.95f, 0.012f, UP, FRONT, 0.13f, STEEL);
	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	// On its roof
	cylinder(assembly, -0.26f, roof + 0.115f, -0.10f, RIGHT, 0.66f, 0.085f, 24, RUST);
	{
		const float stack[5][4] = { { 0.38f, roof + 0.115f, -0.10f, 0.032f }, { 0.47f, roof + 0.125f, -0.10f, 0.032f }, { 0.53f, roof + 0.17f, -0.10f, 0.032f }, { 0.55f, roof + 0.25f, -0.10f, 0.032f }, { 0.555f, roof + 0.40f, -0.10f, 0.034f } };

		bent_pipe(assembly, stack, 5, 12, RUST);
	}
	for (int k = 0; k < 2; k++)
	{
		box(assembly, -0.10f + 0.36f * (float)k, roof + 0.022f, -0.10f, 0.035f, 0.050f, 0.15f, 0.004f, STEEL, STEEL);
		grip(assembly, 0.0f, roof, k == 0 ? 0.33f : -0.33f, RIGHT, UP, 0.26f, STEEL);
	}
	cylinder(assembly, 0.90f, roof - 0.004f, 0.24f, UP, 0.042f, 0.052f, 16, RED);
	// Its sockets, a cable out of one
	for (int k = 0; k < 3; k++)
	{
		cylinder(assembly, half - 0.004f, 0.62f, -0.20f + 0.20f * (float)k, RIGHT, 0.046f, 0.048f, 16, k == 1 ? RED : SLATE);
	}
	sign(assembly, half + 0.0015f, 0.98f, 0.0f, RIGHT, UP, 0.34f, 0.34f, SIGN_PLATE);
	{
		const float cable[8][4] = { { half + 0.03f, 0.62f, 0.20f, 0.019f }, { half + 0.13f, 0.61f, 0.20f, 0.019f }, { half + 0.20f, 0.50f, 0.21f, 0.019f }, { half + 0.23f, 0.22f, 0.24f, 0.019f }, { half + 0.27f, 0.05f, 0.30f, 0.019f }, { half + 0.36f, 0.018f, 0.42f, 0.019f }, { half + 0.36f, 0.018f, 0.62f, 0.019f }, { half + 0.24f, 0.018f, 0.82f, 0.019f } };

		bent_pipe(assembly, cable, 8, 9, RUBBER);
	}
}

static void make_reactor(assembly_t *assembly)
{
	const float half = 2.45f, deep = 1.10f, top = 2.50f, beam = 0.115f;
	const float axis = 1.24f, wide = 0.84f;

	// Its frame: a container's, without walls
	for (int side = -1; side <= 1; side += 2)
	{
		float z = (deep - 0.5f * beam) * (float)side;

		box(assembly, 0.0f, 0.5f * beam + 0.03f, z, 2.0f * half - 0.2f, beam, beam, 0.008f, SLATE, STEEL);
		box(assembly, 0.0f, top - 0.5f * beam, z, 2.0f * half - 0.2f, beam, beam, 0.008f, SLATE, STEEL);
		panel(assembly, (float[3]){ 0.0f, 0.5f * beam + 0.03f, (deep + 0.0012f) * (float)side }, side < 0 ? BACK : FRONT, RIGHT, beam - 0.022f, 2.0f * half - 0.42f, HAZARD);
		for (int end = -1; end <= 1; end += 2)
		{
			float x = (half - 0.5f * beam) * (float)end;

			box(assembly, x, 0.5f * top, z, beam, top - 0.24f, beam, 0.008f, SLATE, STEEL);
			box(assembly, x, 0.075f, z, 0.165f, 0.150f, 0.165f, 0.010f, RUST, STEEL);
			box(assembly, x, top - 0.060f, z, 0.165f, 0.150f, 0.165f, 0.010f, RUST, STEEL);
		}
	}
	for (int k = 0; k < 7; k++)
	{
		box(assembly, -half + 0.0575f + (2.0f * half - beam) * (float)k / 6.0f, 0.075f, 0.0f, 0.085f, 0.085f, 2.0f * deep - 0.22f, 0.005f, SLATE, STEEL);
	}
	for (int end = -1; end <= 1; end += 2)
	{
		box(assembly, (half - 0.5f * beam) * (float)end, top - 0.5f * beam, 0.0f, beam, beam, 2.0f * deep - 0.24f, 0.008f, SLATE, STEEL);
	}
	// The vessel in its shield, ribbed to give off heat
	{
		float outline[64][2];
		int count = 0;

		#define OUT(along, radius) (outline[count][0] = (along), outline[count++][1] = (radius))
		OUT(0.000f, 0.000f);
		OUT(0.000f, 0.220f);
		OUT(0.030f, 0.420f);
		OUT(0.085f, 0.590f);
		OUT(0.165f, 0.715f);
		OUT(0.260f, 0.780f);
		OUT(0.340f, 0.795f);
		OUT(0.560f, 0.795f);
		for (int k = 0; k < 9; k++)
		{
			float at = 0.600f + 0.125f * (float)k;

			OUT(at, 0.795f);
			OUT(at + 0.004f, wide);
			OUT(at + 0.036f, wide);
			OUT(at + 0.040f, 0.795f);
		}
		OUT(1.900f, 0.795f);
		OUT(2.480f, 0.795f);
		OUT(2.560f, 0.770f);
		OUT(2.640f, 0.690f);
		OUT(2.690f, 0.540f);
		OUT(2.700f, 0.000f);
		#undef OUT
		turned_part(assembly, -2.27f, axis, 0.0f, RIGHT, (const float (*)[2])outline, count, 40, WHITE);
	}
	for (int k = 0; k < 2; k++)
	{
		// (its two flanges, bolted)
		float x = k == 0 ? -1.86f : -0.10f;

		static const float ring[6][2] = { { 0.000f, 0.780f }, { 0.000f, 0.880f }, { 0.006f, 0.886f }, { 0.084f, 0.886f }, { 0.090f, 0.880f }, { 0.090f, 0.780f } };

		turned_part(assembly, x, axis, 0.0f, RIGHT, ring, 6, 40, STEEL);
		for (int n = 0; n < 20; n++)
		{
			float angle = TURN * (float)n / 20.0f;

			bolt(assembly, x + 0.086f, axis + 0.842f * cosf(angle), 0.842f * sinf(angle), RIGHT, 0.021f);
			bolt(assembly, x + 0.004f, axis + 0.842f * cosf(angle), 0.842f * sinf(angle), LEFT, 0.021f);
		}
		// (the cradle under it)
		for (int side = -1; side <= 1; side += 2)
		{
			box(assembly, x + 0.045f, 0.30f, 0.50f * (float)side, 0.20f, 0.42f, 0.16f, 0.008f, SLATE, STEEL);
			box(assembly, x + 0.045f, 0.56f, 0.655f * (float)side, 0.16f, 0.22f, 0.12f, 0.008f, SLATE, STEEL);
		}
		box(assembly, x + 0.045f, 0.21f, 0.0f, 0.18f, 0.24f, 0.90f, 0.008f, SLATE, STEEL);
	}
	// (its head: a hatch, rods into it)
	cylinder(assembly, -2.32f, axis, 0.0f, RIGHT, 0.09f, 0.300f, 28, STEEL);
	for (int n = 0; n < 7; n++)
	{
		float angle = TURN * (float)n / 6.0f, away = n < 6 ? 0.175f : 0.0f;

		cylinder(assembly, -2.40f, axis + away * cosf(angle), away * sinf(angle), RIGHT, 0.12f, 0.036f, 12, n < 6 ? SLATE : RED);
	}
	// The other half: turbine, exchanger, all in a cabinet
	box(assembly, 1.42f, 1.19f, 0.0f, 1.62f, 2.04f, 1.84f, 0.018f, OLIVE, STEEL);
	box(assembly, 1.42f, 2.235f, 0.0f, 1.50f, 0.050f, 1.72f, 0.008f, SLATE, STEEL);
	for (int k = 0; k < 2; k++)
	{
		// (fans on its top)
		static const float shroud[7][2] = { { 0.000f, 0.350f }, { 0.150f, 0.345f }, { 0.165f, 0.335f }, { 0.165f, 0.315f }, { 0.150f, 0.312f }, { 0.060f, 0.312f }, { 0.055f, 0.000f } };
		float x = 1.05f + 0.74f * (float)k;

		turned_part(assembly, x, 2.255f, 0.0f, UP, shroud, 7, 28, SLATE);
		sign(assembly, x, 2.255f + 0.095f, 0.0f, UP, BACK, 0.66f, 0.66f, SIGN_FAN);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		// (its doors)
		const float *out = side < 0 ? BACK : FRONT;
		float s = (float)side, face = 0.92f;

		for (int k = 0; k < 2; k++)
		{
			float x = 1.03f + 0.78f * (float)k;

			box(assembly, x, 1.17f, (face + 0.006f) * s, 0.72f, 1.86f, 0.026f, 0.008f, OLIVE, STEEL);
			grip(assembly, x + (k == 0 ? 0.30f : -0.30f), 1.10f, (face + 0.018f) * s, UP, out, 0.22f, STEEL);
			sign(assembly, x, 0.52f, (face + 0.0205f) * s, out, UP, 0.54f, 0.40f, SIGN_LOUVERS);
			for (int n = 0; n < 3; n++)
			{
				cylinder(assembly, x + (k == 0 ? -0.36f : 0.36f), 0.42f + 0.72f * (float)n, (face + 0.018f) * s, UP, 0.11f, 0.014f, 8, STEEL);
			}
		}
		sign(assembly, side > 0 ? 1.03f : 1.81f, 1.66f, (face + 0.0205f) * s, out, UP, 0.42f, 0.42f, SIGN_RADIATION);
		if (side > 0)
		{
			box(assembly, 1.81f, 1.58f, face + 0.020f, 0.50f, 0.48f, 0.060f, 0.008f, SLATE, STEEL);
			sign(assembly, 1.81f, 1.58f, face + 0.0520f, out, UP, 0.42f, 0.41f, SIGN_GAUGES);
		}
		else
		{
			sign(assembly, 1.03f, 1.60f, -(face + 0.0205f), out, UP, 0.30f, 0.30f, SIGN_VOLTAGE);
		}
		// (a sign on its frame, before the vessel)
		box(assembly, -0.98f, 0.46f, (deep - 0.03f) * s, 0.58f, 0.58f, 0.018f, 0.004f, STEEL, STEEL);
		sign(assembly, -0.98f, 0.46f, (deep - 0.0195f) * s, out, UP, 0.54f, 0.54f, side > 0 ? SIGN_RADIATION : SIGN_PLATE);
		for (int k = -1; k <= 1; k += 2)
		{
			bolt(assembly, -0.98f + 0.265f * (float)k, 0.725f, (deep - 0.0205f) * s, out, 0.009f);
		}
	}
	sign(assembly, 2.2315f, 1.45f, 0.0f, RIGHT, UP, 1.10f, 1.10f, SIGN_LOUVERS);
	sign(assembly, 2.2315f, 0.62f, 0.45f, RIGHT, UP, 0.34f, 0.34f, SIGN_PLATE);
	for (int k = 0; k < 3; k++)
	{
		cylinder(assembly, 2.225f, 0.58f, -0.58f + 0.26f * (float)k, RIGHT, 0.060f, 0.070f, 18, k == 0 ? RED : SLATE);
	}
	// What runs between them: hot out, cold in, and the rest
	for (int side = -1; side <= 1; side += 2)
	{
		float s = (float)side;
		const float hot[7][4] = { { -0.30f, axis + 0.62f, 0.40f * s, 0.082f }, { -0.27f, axis + 0.86f, 0.52f * s, 0.082f }, { -0.18f, axis + 0.955f, 0.60f * s, 0.082f }, { 0.05f, axis + 0.965f, 0.62f * s, 0.082f }, { 0.35f, axis + 0.93f, 0.62f * s, 0.082f }, { 0.52f, axis + 0.80f, 0.60f * s, 0.082f }, { 0.70f, axis + 0.72f, 0.58f * s, 0.082f } };
		const float cold[6][4] = { { 0.20f, axis - 0.62f, 0.32f * s, 0.060f }, { 0.35f, axis - 0.70f, 0.40f * s, 0.060f }, { 0.44f, axis - 0.72f, 0.46f * s, 0.060f }, { 0.52f, axis - 0.70f, 0.50f * s, 0.060f }, { 0.60f, axis - 0.66f, 0.52f * s, 0.060f }, { 0.70f, axis - 0.64f, 0.52f * s, 0.060f } };

		bent_pipe(assembly, hot, 7, 16, side > 0 ? STEEL : RUST);
		bent_pipe(assembly, cold, 6, 14, SLATE);
		cylinder(assembly, 0.055f, axis + 0.965f, 0.62f * s, RIGHT, 0.050f, 0.118f, 18, STEEL);
	}
	cylinder(assembly, 0.38f, axis, 0.0f, RIGHT, 0.26f, 0.300f, 26, STEEL);
	for (int n = 0; n < 10; n++)
	{
		float angle = TURN * (float)n / 10.0f;

		bolt(assembly, 0.600f, axis + 0.33f * cosf(angle), 0.33f * sinf(angle), LEFT, 0.018f);
	}
	cylinder(assembly, 0.585f, axis, 0.0f, RIGHT, 0.045f, 0.380f, 26, SLATE);
	{
		// (a lamp on its corner; cables off to whoever has the light bill)
		const float cable[7][4] = { { 2.26f, 0.58f, -0.06f, 0.034f }, { 2.40f, 0.565f, -0.05f, 0.034f }, { 2.50f, 0.44f, -0.02f, 0.034f }, { 2.56f, 0.20f, 0.06f, 0.034f }, { 2.62f, 0.045f, 0.22f, 0.034f }, { 2.70f, 0.032f, 0.55f, 0.034f }, { 2.66f, 0.032f, 0.95f, 0.034f } };
		const float other[7][4] = { { 2.26f, 0.58f, -0.32f, 0.034f }, { 2.42f, 0.560f, -0.32f, 0.034f }, { 2.54f, 0.42f, -0.30f, 0.034f }, { 2.62f, 0.18f, -0.22f, 0.034f }, { 2.70f, 0.045f, -0.05f, 0.034f }, { 2.80f, 0.032f, 0.30f, 0.034f }, { 2.78f, 0.032f, 0.85f, 0.034f } };

		bent_pipe(assembly, cable, 7, 10, RUBBER);
		bent_pipe(assembly, other, 7, 10, RUBBER);
	}
	cylinder(assembly, half - 0.06f, top + 0.010f, deep - 0.06f, UP, 0.040f, 0.055f, 14, STEEL);
	cylinder(assembly, half - 0.06f, top + 0.050f, deep - 0.06f, UP, 0.100f, 0.045f, 14, RED);
}

// --- Chain link fences: rock_net.h's nets in frames of tube ---

#define CHAIN_HALF 1.2f                    // of a piece's length
#define CHAIN_HIGH 1.86f                   // its rail
#define CHAIN_FOOT -0.24f                  // the net goes on into the ground: no gap under it where that is uneven
#define CHAIN_BEHIND -0.024f               // the rail's middle, behind the net
#define ARM_STRANDS 3
#define GATE_HALF 1.5f

// Where a strand of barbed wire lies on the posts' arms (y, z)
static void strand_place(int which, float out[2])
{
	float along = 0.13f + 0.135f * (float)which;

	out[0] = CHAIN_HIGH + 0.075f + 0.707f * along;
	out[1] = -0.036f + 0.707f * along + 0.014f;
}

static bool chain_kind(machine_kind_t kind)
{
	return kind >= MACHINE_CHAIN_PLAIN && kind <= MACHINE_CHAIN_GATE;
}

static bool chain_post_kind(machine_kind_t kind)
{
	return kind == MACHINE_CHAIN_POST || kind == MACHINE_CHAIN_OLD_POST || kind == MACHINE_BARBED_POST;
}

static void strand(assembly_t *assembly, int which, bool broken)
{
	static const float radii[PLANKS_LEVELS] = { 0.0026f, 0.0032f, 0.0055f, 0.0110f };
	float place[2], sag = 0.012f + 0.022f * part_chance(assembly), path[13][4], radius = radii[assembly->level];
	int count = assembly->level == 0 ? 13 : (assembly->level == 1 ? 7 : 3);

	strand_place(which, place);
	if (broken)
	{
		// (snapped: what is left of it hangs from the next post)
		static const float hung[7][3] = { { 1.200f, 0.000f, 0.000f }, { 1.100f, -0.160f, 0.030f }, { 0.960f, -0.420f, 0.090f }, { 0.850f, -0.720f, 0.130f }, { 0.800f, -1.020f, 0.100f }, { 0.700f, -1.230f, 0.160f }, { 0.560f, -1.220f, 0.230f } };

		count = 7;
		for (int i = 0; i < count; i++)
		{
			path[i][0] = hung[i][0];
			path[i][1] = place[0] + hung[i][1];
			path[i][2] = place[1] + hung[i][2];
			path[i][3] = radius;
		}
	}
	else
	{
		for (int i = 0; i < count; i++)
		{
			float t = (float)i / (float)(count - 1);

			path[i][0] = CHAIN_HALF * (2.0f * t - 1.0f);
			path[i][1] = place[0] - sag * 4.0f * t * (1.0f - t);
			path[i][2] = place[1];
			path[i][3] = radius;
		}
	}
	pipe(assembly, (const float (*)[4])path, count, 5, STEEL);
	for (int b = 0; b < (broken ? 14 : 22) && assembly->level < 2; b++)
	{
		// (two short ends round it, each its own way)
		float t = ((float)b + 0.5f) / (broken ? 14.0f : 22.0f) * (float)(count - 1), turn = TURN * part_chance(assembly), at[3], way[3], one[3], other[3];
		int i = (int)t;

		for (int k = 0; k < 3; k++)
		{
			at[k] = path[i][k] + (path[i + 1][k] - path[i][k]) * (t - (float)i);
			way[k] = path[i + 1][k] - path[i][k];
		}
		unit(way);
		cross(way, fabsf(way[1]) > 0.8f ? RIGHT : UP, one);
		unit(one);
		cross(way, one, other);
		for (int q = 0; q < 2; q++)
		{
			float a = turn + 1.3f * (float)q, lean = q == 0 ? 0.006f : -0.006f, ends[2][4];

			for (int k = 0; k < 3; k++)
			{
				float out = cosf(a) * one[k] + sinf(a) * other[k];

				ends[0][k] = at[k] - 0.017f * out - way[k] * (lean + 0.003f);
				ends[1][k] = at[k] + 0.017f * out + way[k] * (lean - 0.003f);
			}
			ends[0][3] = ends[1][3] = 0.0015f;
			pipe(assembly, (const float (*)[4])ends, 2, 3, STEEL);
		}
	}
}

// A wire tied round the rail, its ends twisted behind
static void tie(assembly_t *assembly, float x, float y)
{
	if (assembly->level == 0)
	{
		const float path[6][4] = { { x - 0.004f, y - 0.028f, CHAIN_BEHIND - 0.012f, 0.0016f }, { x - 0.002f, y - 0.026f, 0.004f, 0.0016f }, { x, y, 0.0055f, 0.0016f }, { x + 0.002f, y + 0.0235f, CHAIN_BEHIND + 0.004f, 0.0016f }, { x + 0.003f, y + 0.012f, CHAIN_BEHIND - 0.0235f, 0.0016f }, { x + 0.006f, y - 0.020f, CHAIN_BEHIND - 0.020f, 0.0016f } };

		pipe(assembly, path, 6, 4, STEEL);
	}
}

static void make_chain_piece(assembly_t *assembly, machine_kind_t kind)
{
	bool barbed = kind >= MACHINE_BARBED_PLAIN && kind <= MACHINE_BARBED_BROKEN, bent = kind == MACHINE_CHAIN_SLACK;
	float dip = bent ? 0.075f : (kind == MACHINE_CHAIN_TORN ? 0.030f : 0.0f), rail[7][4];
	int count = dip <= 0.0f ? 2 : (assembly->level < 2 ? 7 : 3);

	for (int i = 0; i < count; i++)
	{
		float t = (float)i / (float)(count - 1), low = expf(-powf((t - 0.5f) / 0.20f, 2.0f));

		rail[i][0] = CHAIN_HALF * (2.0f * t - 1.0f);
		rail[i][1] = CHAIN_HIGH - dip * low;
		rail[i][2] = CHAIN_BEHIND - 0.3f * dip * low;
		rail[i][3] = 0.021f;
	}
	pipe(assembly, (const float (*)[4])rail, count, 10, STEEL);
	if (dip <= 0.0f)
	{
		// (its two halves joined in a sleeve)
		cylinder(assembly, 0.42f, CHAIN_HIGH, CHAIN_BEHIND, RIGHT, 0.14f, 0.0245f, 10, STEEL);
	}
	for (int k = 0; k < 6; k++)
	{
		float x = -1.0f + 0.4f * (float)k;

		if ((kind != MACHINE_CHAIN_TORN || x < 0.3f) && (!bent || fabsf(x) > 0.4f))
		{
			tie(assembly, x, CHAIN_HIGH);
		}
	}
	for (int side = -1; side <= 1; side += 2)
	{
		// (the bars the net's ends are threaded on)
		if (kind != MACHINE_CHAIN_TORN || side < 0)
		{
			box(assembly, (CHAIN_HALF - 0.045f) * (float)side, 0.90f, 0.004f, 0.018f, 1.84f, 0.006f, 0.0015f, STEEL, STEEL);
		}
	}
	for (int w = 0; w < 2 && assembly->level < 3; w++)
	{
		float y = w == 0 ? 0.045f : 0.93f, from = -CHAIN_HALF, to = kind == MACHINE_CHAIN_CUT && w == 0 ? -0.45f : CHAIN_HALF, thick = assembly->level < 2 ? 0.0021f : 0.0040f;

		straight_pipe(assembly, from, y, -0.004f, to, y, -0.004f, thick, 4, STEEL);
	}
	if (kind == MACHINE_CHAIN_SIGN || kind == MACHINE_BARBED_SIGN)
	{
		float x = kind == MACHINE_CHAIN_SIGN ? 0.15f : -0.10f, lean = kind == MACHINE_CHAIN_SIGN ? -0.07f : 0.03f;
		const float up[3] = { sinf(lean), cosf(lean), 0.0f };

		sign(assembly, x, 1.28f, 0.013f, FRONT, up, 0.50f, 0.50f, SIGN_KEEP_OUT);
		sign(assembly, x, 1.28f, 0.010f, BACK, up, 0.50f, 0.50f, SIGN_BLANK);
		for (int c = 0; c < 4; c++)
		{
			float u = c & 1 ? 0.215f : -0.215f, v = c & 2 ? 0.215f : -0.215f;

			bolt(assembly, x + u * up[1] + v * up[0], 1.28f - u * up[0] + v * up[1], 0.013f, FRONT, 0.008f);
		}
	}
	for (int s = 0; s < ARM_STRANDS && barbed; s++)
	{
		strand(assembly, s, kind == MACHINE_BARBED_BROKEN && s == 1);
	}
}

static void make_chain_post(assembly_t *assembly, machine_kind_t kind)
{
	bool old = kind == MACHINE_CHAIN_OLD_POST;
	const float z = -0.036f, top = CHAIN_HIGH + (kind == MACHINE_BARBED_POST ? 0.10f : 0.07f), lean = old ? 0.030f : 0.0f;
	strip_t skin = old ? RUST : STEEL;

	straight_pipe(assembly, 0.0f, -0.45f, z, lean, top, z - lean, 0.030f, 12, skin);
	if (!old)
	{
		// (its cap)
		const float outline[5][2] = { { -0.030f, 0.0325f }, { 0.004f, 0.0325f }, { 0.020f, 0.026f }, { 0.030f, 0.012f }, { 0.032f, 0.0f } };

		turned_part(assembly, 0.0f, top, z, UP, outline, 5, 12, STEEL);
	}
	for (int b = 0; b < 4 && assembly->level < 3; b++)
	{
		// (the bands that hold the nets' bars)
		float y = 0.20f + 0.50f * (float)b, along = lean * y / top;

		cylinder(assembly, along, y - 0.011f, z - along, UP, 0.022f, 0.0325f, 12, STEEL);
		if (assembly->level < 2)
		{
			box(assembly, along, y, z - along + 0.042f, 0.085f, 0.022f, 0.004f, 0.0f, STEEL, STEEL);
			bolt(assembly, along + 0.026f, y, z - along + 0.044f, FRONT, 0.007f);
			bolt(assembly, along - 0.026f, y, z - along + 0.044f, FRONT, 0.007f);
		}
	}
	// (the concrete it stands in would be under the ground)
	if (kind == MACHINE_BARBED_POST)
	{
		float end[2];

		straight_pipe(assembly, 0.0f, CHAIN_HIGH + 0.075f, z, 0.0f, CHAIN_HIGH + 0.075f + 0.32f, z + 0.32f, 0.0125f, 8, STEEL);
		for (int s = 0; s < ARM_STRANDS && assembly->level < 2; s++)
		{
			strand_place(s, end);
			cylinder(assembly, -0.010f, end[0], end[1], RIGHT, 0.020f, 0.0075f, 6, STEEL);
		}
	}
}

// One leaf of the gate: its hinges at x 0, reaching so far along x
static void gate_leaf(assembly_t *assembly, float wide)
{
	const float side = wide < 0.0f ? -1.0f : 1.0f, r = 0.019f, low = 0.10f, high = CHAIN_HIGH - 0.02f, z = -0.021f;
	const float a = 0.055f * side, b = wide - 0.012f * side;

	straight_pipe(assembly, a, low, z, a, high, z, r, 10, STEEL);
	straight_pipe(assembly, b, low, z, b, high, z, r, 10, STEEL);
	straight_pipe(assembly, a, low, z, b, low, z, r, 10, STEEL);
	straight_pipe(assembly, a, high, z, b, high, z, r, 10, STEEL);
	straight_pipe(assembly, a, 0.98f, z, b, 0.98f, z, 0.015f, 8, STEEL);
	straight_pipe(assembly, a, low, z, b, 0.98f, z - 0.004f, 0.012f, 6, STEEL);
	for (int h = 0; h < 2; h++)
	{
		cylinder(assembly, a, h == 0 ? 0.33f : 1.50f, z, UP, 0.075f, 0.026f, 10, RUST);
		box(assembly, 0.5f * a, h == 0 ? 0.367f : 1.537f, z, fabsf(a), 0.03f, 0.010f, 0.0f, RUST, STEEL);
	}
}

static const float gate_turns[2] = { 0.0f, 0.62f };

static void make_chain_gate(assembly_t *assembly, const float base[3])
{
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? -GATE_HALF : GATE_HALF, sign_of = side == 0 ? 1.0f : -1.0f;

		part_stand(assembly, base, x, 0.0f, 0.0f, 0.0f, 0.0f);
		straight_pipe(assembly, 0.0f, -0.55f, -0.036f, 0.0f, CHAIN_HIGH + 0.12f, -0.036f, 0.042f, 14, STEEL);
		{
			const float outline[5][2] = { { -0.030f, 0.0450f }, { 0.004f, 0.0450f }, { 0.024f, 0.036f }, { 0.038f, 0.016f }, { 0.041f, 0.0f } };

			turned_part(assembly, 0.0f, CHAIN_HIGH + 0.12f, -0.036f, UP, outline, 5, 14, STEEL);
		}
		part_stand(assembly, base, x, 0.0f, 0.0f, gate_turns[side], 0.0f);
		gate_leaf(assembly, sign_of * (GATE_HALF - 0.012f));
		if (side == 1)
		{
			// (its chain left hanging)
			const float path[6][4] = { { -1.476f, 1.04f, 0.004f, 0.0060f }, { -1.500f, 0.99f, 0.014f, 0.0060f }, { -1.492f, 0.88f, 0.022f, 0.0060f }, { -1.485f, 0.76f, 0.018f, 0.0060f }, { -1.482f, 0.66f, 0.014f, 0.0060f }, { -1.480f, 0.58f, 0.012f, 0.0060f } };

			bent_pipe(assembly, path, 6, 5, RUST);
		}
	}
	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
}

// Its nets (walls false), or what is in the way in their place
static void make_chain_nets(assembly_t *assembly, machine_kind_t kind, const float base[3], bool walls)
{
	net_t net = { { -CHAIN_HALF, CHAIN_FOOT }, { CHAIN_HALF, CHAIN_HIGH }, 0.010f, 0.030f, { 0.0f, 0.0f }, { 0.0f, 0.0f }, 0.0f, 8, 6 };

	if (kind == MACHINE_CHAIN_GATE)
	{
		for (int side = 0; side < 2; side++)
		{
			float x = side == 0 ? -GATE_HALF : GATE_HALF, near = 0.055f, far = GATE_HALF - 0.024f;

			part_stand(assembly, base, x, 0.0f, 0.0f, gate_turns[side], 0.0f);
			net.from[0] = side == 0 ? near : -far;
			net.to[0] = side == 0 ? far : -near;
			net.from[1] = 0.10f;
			net.to[1] = CHAIN_HIGH - 0.02f;
			net.bulge = 0.006f;
			net.hollow = 0.015f;
			if (walls)
			{
				net_wall(assembly, net.from[0], net.from[1], net.to[0], net.to[1]);
			}
			else
			{
				net_piece(assembly, &net);
			}
		}
		part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
		return;
	}
	if (kind == MACHINE_CHAIN_CUT)
	{
		// (cut from the ground up, both sides of the cut bent away: a way in for who crawls)
		const float cut = -0.05f, high = 1.02f;

		if (walls)
		{
			net_wall(assembly, -CHAIN_HALF, CHAIN_FOOT, cut - 0.26f, CHAIN_HIGH);
			net_wall(assembly, cut + 0.46f, CHAIN_FOOT, CHAIN_HALF, CHAIN_HIGH);
			net_wall(assembly, cut - 0.26f, 0.74f, cut + 0.46f, CHAIN_HIGH);
			return;
		}
		net.columns = 14;
		net.rows = 20;
		net.bulge = 0.0f;
		net.hollow = 0.0f;
		net.to[0] = cut;
		net.corner[0] = cut;
		net.corner[1] = CHAIN_FOOT;
		net.torn[0] = -0.52f;
		net.torn[1] = high - CHAIN_FOOT;
		net.roll = -0.26f;
		net_piece(assembly, &net);
		net.from[0] = cut;
		net.to[0] = CHAIN_HALF;
		net.torn[0] = 0.85f;
		net.roll = 0.27f;
		net_piece(assembly, &net);
		return;
	}
	if (walls)
	{
		net_wall(assembly, -CHAIN_HALF, CHAIN_FOOT, CHAIN_HALF, kind == MACHINE_CHAIN_SLACK ? CHAIN_HIGH - 0.08f : CHAIN_HIGH);
		return;
	}
	if (kind == MACHINE_CHAIN_SLACK)
	{
		net.bulge = 0.13f;
		net.hollow = 0.10f;
		net.columns = 12;
		net.rows = 10;
		net.to[1] = CHAIN_HIGH - 0.035f;
	}
	if (kind == MACHINE_CHAIN_TORN)
	{
		// (off the rail and the post at one corner, hanging over)
		net.corner[0] = CHAIN_HALF;
		net.corner[1] = CHAIN_HIGH;
		net.torn[0] = -1.35f;
		net.torn[1] = -1.05f;
		net.roll = 0.25f;
		net.columns = 24;
		net.rows = 20;
		net.bulge = 0.0f;
		net.hollow = 0.0f;
	}
	net_piece(assembly, &net);
}

// --- Buckets and lanterns ---

static void make_tin_bucket(assembly_t *assembly, strip_t strip)
{
	static const float outline[17][2] =
	{
		{ 0.012f, 0.094f }, { 0.002f, 0.097f }, { 0.000f, 0.100f }, { 0.004f, 0.1025f }, { 0.018f, 0.1045f }, { 0.148f, 0.1262f }, { 0.153f, 0.1286f }, { 0.158f, 0.1294f }, { 0.163f, 0.1290f },
		{ 0.264f, 0.1450f }, { 0.269f, 0.1490f }, { 0.274f, 0.1505f }, { 0.279f, 0.1495f }, { 0.281f, 0.1465f }, { 0.278f, 0.1440f }, { 0.262f, 0.1425f }, { 0.018f, 0.1015f },
	};
	const float ear = 0.250f, r = 0.1445f, down = 1.25f;
	float bail[13][4];

	turned_part(assembly, 0.0f, 0.0f, 0.0f, UP, outline, 17, 32, strip);
	round_plate(assembly, 0.0f, 0.018f, 0.0f, true, 0.1025f, strip);
	round_plate(assembly, 0.0f, 0.012f, 0.0f, false, 0.0950f, strip);
	for (int side = -1; side <= 1; side += 2)
	{
		const float out[3] = { (float)side, -0.16f, 0.0f };

		// (riveted on: what the bail hooks into)
		box(assembly, (float)side * r, ear - 0.004f, 0.0f, 0.006f, 0.050f, 0.036f, 0.0015f, strip, STEEL);
		cylinder(assembly, (float)side * (r - 0.002f), ear + 0.004f, 0.0f, side > 0 ? RIGHT : LEFT, 0.010f, 0.009f, 8, STEEL);
		bolt(assembly, (float)side * (r + 0.003f), ear - 0.020f, 0.010f, out, 0.0035f);
		bolt(assembly, (float)side * (r + 0.003f), ear - 0.020f, -0.010f, out, 0.0035f);
	}
	for (int i = 0; i < 13; i++)
	{
		float angle = 0.5f * TURN * (float)i / 12.0f, rise = 0.180f * powf(fmaxf(sinf(angle), 0.0f), 0.8f);

		bail[i][0] = -(r + 0.010f) * cosf(angle);
		bail[i][1] = ear + 0.004f + rise * cosf(down);
		bail[i][2] = rise * sinf(down);
		bail[i][3] = 0.0028f;
	}
	pipe(assembly, (const float (*)[4])bail, 13, 6, STEEL);
	{
		float y = ear + 0.004f + 0.180f * cosf(down), z = 0.180f * sinf(down);

		straight_pipe(assembly, -0.046f, y, z, 0.046f, y, z, 0.0095f, 10, RUBBER);
	}
}

// A storm lantern standing at base: its tank, a globe between two tubes, a
// hood; its bail up, or let down behind it
static void storm_lantern(assembly_t *assembly, strip_t strip, bool up)
{
	static const float tank[10][2] = { { 0.000f, 0.000f }, { 0.000f, 0.062f }, { 0.004f, 0.066f }, { 0.010f, 0.066f }, { 0.014f, 0.069f }, { 0.036f, 0.069f }, { 0.046f, 0.060f }, { 0.052f, 0.040f }, { 0.056f, 0.026f }, { 0.057f, 0.000f } };
	static const float burner[8][2] = { { 0.050f, 0.021f }, { 0.066f, 0.021f }, { 0.068f, 0.036f }, { 0.074f, 0.037f }, { 0.076f, 0.030f }, { 0.084f, 0.026f }, { 0.090f, 0.012f }, { 0.091f, 0.000f } };
	static const float globe[10][2] = { { 0.074f, 0.0300f }, { 0.084f, 0.0375f }, { 0.096f, 0.0440f }, { 0.110f, 0.0475f }, { 0.124f, 0.0475f }, { 0.140f, 0.0435f }, { 0.156f, 0.0365f }, { 0.170f, 0.0315f }, { 0.184f, 0.0295f }, { 0.192f, 0.0290f } };
	static const float hood[13][2] = { { 0.188f, 0.000f }, { 0.188f, 0.034f }, { 0.194f, 0.036f }, { 0.200f, 0.033f }, { 0.216f, 0.029f }, { 0.232f, 0.028f }, { 0.234f, 0.043f }, { 0.238f, 0.045f }, { 0.248f, 0.036f }, { 0.260f, 0.026f }, { 0.276f, 0.022f }, { 0.280f, 0.019f }, { 0.282f, 0.000f } };

	turned_part(assembly, 0.0f, 0.0f, 0.0f, UP, tank, 10, 28, strip);
	turned_part(assembly, 0.0f, 0.0f, 0.0f, UP, burner, 8, 20, STEEL);
	part_lathe(assembly, (float[3]){ 0.0f, 0.0f, 0.0f }, UP, globe, 10, 24, strip_left(SIGNS), strip_widths[SIGNS], 100.0f, SIGN_HIGH * (float)SIGN_GLASS + GLASS_FOOT);
	turned_part(assembly, 0.0f, 0.0f, 0.0f, UP, hood, 13, 24, strip);
	// (where it is filled; what turns the wick)
	cylinder(assembly, 0.028f, 0.044f, 0.036f, (const float[3]){ 0.25f, 0.92f, 0.32f }, 0.016f, 0.011f, 10, STEEL);
	straight_pipe(assembly, 0.012f, 0.060f, 0.014f, 0.040f, 0.060f, 0.047f, 0.0018f, 5, STEEL);
	cylinder(assembly, 0.040f, 0.060f, 0.047f, (const float[3]){ 0.65f, 0.0f, 0.76f }, 0.004f, 0.0075f, 10, STEEL);
	for (int side = -1; side <= 1; side += 2)
	{
		float x = (float)side;
		const float tube[6][4] = { { 0.050f * x, 0.036f, 0.0f, 0.0085f }, { 0.074f * x, 0.052f, 0.0f, 0.0085f }, { 0.0785f * x, 0.085f, 0.0f, 0.0080f }, { 0.0785f * x, 0.190f, 0.0f, 0.0080f }, { 0.066f * x, 0.232f, 0.0f, 0.0080f }, { 0.018f * x, 0.258f, 0.0f, 0.0085f } };

		bent_pipe(assembly, tube, 6, 9, strip);
		cylinder(assembly, 0.080f * x, 0.196f, 0.0f, side > 0 ? RIGHT : LEFT, 0.009f, 0.0065f, 8, STEEL);
	}
	{
		// (wires round the globe)
		float ring[17][4], bail[11][4], lean = up ? 0.0f : -1.95f;

		for (int i = 0; i < 17; i++)
		{
			float angle = TURN * (float)i / 16.0f;

			ring[i][0] = 0.0505f * sinf(angle) * (1.0f + 0.50f * powf(fabsf(sinf(angle)), 12.0f));
			ring[i][1] = 0.117f;
			ring[i][2] = 0.0505f * cosf(angle);
			ring[i][3] = 0.0014f;
		}
		pipe(assembly, (const float (*)[4])ring, 17, 5, STEEL);
		for (int side = -1; side <= 1; side += 2)
		{
			float z = (float)side;
			const float wire[6][4] = { { 0.0f, 0.070f, 0.036f * z, 0.0014f }, { 0.0f, 0.090f, 0.046f * z, 0.0014f }, { 0.0f, 0.117f, 0.0515f * z, 0.0014f }, { 0.0f, 0.142f, 0.0465f * z, 0.0014f }, { 0.0f, 0.170f, 0.036f * z, 0.0014f }, { 0.0f, 0.196f, 0.035f * z, 0.0014f } };

			pipe(assembly, wire, 6, 5, STEEL);
		}
		for (int i = 0; i < 11; i++)
		{
			float angle = 0.5f * TURN * (float)i / 10.0f, rise = 0.150f * powf(fmaxf(sinf(angle), 0.0f), 0.85f);

			bail[i][0] = -0.088f * cosf(angle);
			bail[i][1] = 0.196f + rise * cosf(lean);
			bail[i][2] = rise * sinf(lean);
			bail[i][3] = 0.0021f;
		}
		pipe(assembly, (const float (*)[4])bail, 11, 6, STEEL);
	}
}

// A lantern of sheet iron with four panes, for a candle
static void box_lantern(assembly_t *assembly, strip_t strip)
{
	const float half = 0.066f, low = 0.026f, high = 0.186f, roof = 0.246f;
	const float left = strip_left(SIGNS), texels = strip_widths[SIGNS], foot = SIGN_HIGH * (float)SIGN_GLASS + GLASS_FOOT;

	box(assembly, 0.0f, 0.013f, 0.0f, 0.156f, 0.018f, 0.156f, 0.003f, strip, STEEL);
	box(assembly, 0.0f, high + 0.004f, 0.0f, 0.156f, 0.010f, 0.156f, 0.002f, strip, STEEL);
	for (int c = 0; c < 4; c++)
	{
		float x = c & 1 ? 1.0f : -1.0f, z = c & 2 ? 1.0f : -1.0f, angle = 0.25f * TURN * (float)c;
		const float out[3] = { sinf(angle), 0.0f, cosf(angle) }, across[3] = { cosf(angle), 0.0f, -sinf(angle) }, back[3] = { -across[0], 0.0f, -across[2] };
		float corners[4][3], places[4][2], slant[3] = { out[0] * (roof - high), 0.052f, out[2] * (roof - high) };

		box(assembly, x * half, 0.5f * (low + high), z * half, 0.013f, high - low, 0.013f, 0.0015f, strip, STEEL);
		box(assembly, x * 0.062f, 0.003f, z * 0.062f, 0.018f, 0.008f, 0.018f, 0.0f, strip, strip);
		// (a pane: a quarter of the glass that goes round; places grow to the left)
		for (int k = 0; k < 4; k++)
		{
			float u = k == 0 || k == 3 ? 1.0f : -1.0f, v = k < 2 ? low - 0.006f : high;

			corners[k][0] = out[0] * (half - 0.001f) + across[0] * u * half;
			corners[k][1] = v;
			corners[k][2] = out[2] * (half - 0.001f) + across[2] * u * half;
			places[k][0] = left + texels * (0.25f * (float)c + 0.125f - 0.11f * u);
			places[k][1] = foot + (v - low + 0.006f) / (high - low + 0.006f) * 0.124f;
		}
		part_face(assembly, (const float (*)[3])corners, out, back, (const float (*)[2])places);
		// (a bar up its middle, one across)
		box(assembly, out[0] * (half + 0.002f), 0.5f * (low + high), out[2] * (half + 0.002f), fabsf(across[0]) * 0.005f + fabsf(out[0]) * 0.004f, high - low, fabsf(across[2]) * 0.005f + fabsf(out[2]) * 0.004f, 0.0f, strip, strip);
		// Its roof, one of four sides
		unit(slant);
		for (int k = 0; k < 4; k++)
		{
			float u = k == 0 || k == 3 ? 1.0f : -1.0f, reach = k < 2 ? 0.082f : 0.026f;

			for (int q = 0; q < 3; q++)
			{
				corners[k][q] = (out[q] + across[q] * u) * reach + (q == 1 ? (k < 2 ? high + 0.008f : roof) : 0.0f);
			}
			places[k][0] = strip_left(strip) + strip_widths[strip] * 0.5f - u * reach * METERS_TO_PLACE;
			places[k][1] = 0.3f + 0.35f * (float)c + (k < 2 ? 0.0f : 0.077f);
		}
		part_face(assembly, (const float (*)[3])corners, slant, back, (const float (*)[2])places);
	}
	{
		static const float cap[8][2] = { { 0.000f, 0.026f }, { 0.018f, 0.024f }, { 0.019f, 0.036f }, { 0.023f, 0.037f }, { 0.034f, 0.024f }, { 0.040f, 0.010f }, { 0.041f, 0.004f }, { 0.041f, 0.000f } };
		float ring[13][4];

		turned_part(assembly, 0.0f, roof - 0.002f, 0.0f, UP, cap, 8, 16, strip);
		for (int i = 0; i < 13; i++)
		{
			float angle = TURN * (float)i / 12.0f;

			ring[i][0] = 0.036f * sinf(angle);
			ring[i][1] = roof + 0.072f - 0.036f * cosf(angle);
			ring[i][2] = 0.006f * cosf(angle);
			ring[i][3] = 0.0032f;
		}
		pipe(assembly, (const float (*)[4])ring, 13, 6, STEEL);
	}
}

// On an iron rod stuck in the ground, bent to a hook
static void make_lantern_hook(assembly_t *assembly, const float base[3])
{
	const float reach = 0.26f, hang = 1.565f;
	const float rod[10][4] = { { 0.0f, -0.45f, 0.0f, 0.0095f }, { 0.004f, 0.60f, 0.004f, 0.0095f }, { -0.004f, 1.30f, 0.0f, 0.0092f }, { 0.0f, 1.86f, 0.0f, 0.0090f }, { 0.045f, 2.03f, 0.0f, 0.0088f }, { 0.150f, 2.09f, 0.0f, 0.0085f },
		{ 0.235f, 2.02f, 0.0f, 0.0082f }, { 0.250f, 1.935f, 0.0f, 0.0080f }, { 0.285f, 1.915f, 0.0f, 0.0078f }, { 0.315f, 1.955f, 0.0f, 0.0070f } };
	const float step[3][4] = { { 0.0f, 0.16f, 0.0f, 0.0075f }, { 0.090f, 0.155f, 0.0f, 0.0075f }, { 0.100f, -0.12f, 0.0f, 0.0060f } };
	float curl[12][4];

	// (the lantern over the middle: the game puts a thing's light there)
	part_stand(assembly, base, -reach - 0.024f, 0.0f, 0.0f, 0.0f, 0.0f);
	bent_pipe(assembly, rod, 10, 8, RUST);
	pipe(assembly, step, 3, 7, RUST);
	for (int i = 0; i < 12; i++)
	{
		// (a scroll under the bend, for the smith's own pleasure)
		float t = (float)i / 11.0f, angle = -1.2f + 5.2f * t, r = 0.060f * (1.0f - 0.62f * t);

		curl[i][0] = 0.066f - r * cosf(angle);
		curl[i][1] = 1.885f + r * sinf(angle);
		curl[i][2] = 0.0f;
		curl[i][3] = 0.0058f;
	}
	pipe(assembly, (const float (*)[4])curl, 12, 6, RUST);
	part_stand(assembly, base, 0.0f, hang + 0.008f, 0.0f, 0.35f, 0.0f);
	storm_lantern(assembly, RUST, true);
	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
}

bool machine_kind(const char *name, machine_kind_t *kind)
{
	static const char *const names[MACHINE_KIND_COUNT] = { "drum", "red_drum", "jerrycan", "red_jerrycan", "solar_panel", "diesel_generator", "reactor", "chain_plain", "chain_slack", "chain_sign", "chain_torn", "chain_cut",
		"chain_post", "chain_old_post", "barbed_plain", "barbed_sign", "barbed_broken", "barbed_post", "chain_gate", "tin_bucket", "old_bucket", "white_bucket", "storm_lantern", "old_lantern", "box_lantern", "lantern_hook" };

	for (int k = 0; k < MACHINE_KIND_COUNT; k++)
	{
		if (strcmp(name, names[k]) == 0)
		{
			*kind = (machine_kind_t)k;
			return true;
		}
	}
	return false;
}

static void make_machine(assembly_t *assembly, const rock_machine_t *machine)
{
	const float base[3] = { machine->at[0], 0.0f, machine->at[1] };

	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	switch (machine->kind)
	{
		case MACHINE_DRUM: make_drum(assembly, RUST); break;
		case MACHINE_RED_DRUM: make_drum(assembly, RED); break;
		case MACHINE_JERRYCAN: make_jerrycan(assembly, OLIVE); break;
		case MACHINE_RED_JERRYCAN: make_jerrycan(assembly, RED); break;
		case MACHINE_SOLAR_PANEL: make_solar_panel(assembly, base); break;
		case MACHINE_DIESEL_GENERATOR: make_diesel(assembly, base); break;
		case MACHINE_REACTOR: make_reactor(assembly); break;
		case MACHINE_CHAIN_POST:
		case MACHINE_CHAIN_OLD_POST:
		case MACHINE_BARBED_POST: make_chain_post(assembly, machine->kind); break;
		case MACHINE_CHAIN_GATE: make_chain_gate(assembly, base); break;
		case MACHINE_TIN_BUCKET: make_tin_bucket(assembly, STEEL); break;
		case MACHINE_OLD_BUCKET: make_tin_bucket(assembly, RUST); break;
		case MACHINE_WHITE_BUCKET: make_tin_bucket(assembly, WHITE); break;
		case MACHINE_STORM_LANTERN: storm_lantern(assembly, RED, false); break;
		case MACHINE_OLD_LANTERN: storm_lantern(assembly, STEEL, true); break;
		case MACHINE_BOX_LANTERN: box_lantern(assembly, SLATE); break;
		case MACHINE_LANTERN_HOOK: make_lantern_hook(assembly, base); break;
		default: make_chain_piece(assembly, machine->kind); break;
	}
}

bool machines_grow(const rock_machine_t *machines, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	static const float off[PLANKS_LEVELS] = { 0.0f, 0.004f, 0.012f, 0.030f };
	bool nets = false;

	if (!sheet_mesh_start(mesh, (size_t)count * 160000, SHEET_METERS))
	{
		return false;
	}
	if (!sheet_paint(NULL, sheet_texel, SHEET_METERS, SHEET_TALL, size, STRIP_COUNT + SIGN_COUNT - 1, textures))
	{
		prop_mesh_free(mesh);
		return false;
	}
	for (int level = 0; level < PLANKS_LEVELS; level++)
	{
		size_t before = mesh->index_count;

		for (int m = 0; m < count; m++)
		{
			assembly_t assembly = { .mesh = mesh, .level = level, .seed = machines[m].seed };

			make_machine(&assembly, &machines[m]);
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, off[level]);
		errors[level] = off[level];
	}
	for (int m = 0; m < count; m++)
	{
		nets = nets || chain_kind(machines[m].kind);
	}
	if (!nets)
	{
		return true;
	}
	if (!net_paint(textures, size >= 2048 ? 512 : size / 4))
	{
		prop_mesh_free(mesh);
		rock_textures_free(textures);
		return false;
	}
	// The near net, the far one, what is in the way
	for (int pass = 0; pass < 3; pass++)
	{
		bool walls = pass == 2;

		if (walls)
		{
			wall_begin(mesh);
		}
		else
		{
			net_begin(mesh, pass == 1);
		}
		for (int level = 0; level < (walls ? 1 : PLANKS_LEVELS); level++)
		{
			size_t before = mesh->index_count;

			for (int m = 0; m < count; m++)
			{
				assembly_t assembly = { .mesh = mesh, .level = level, .seed = machines[m].seed };
				const float base[3] = { machines[m].at[0], 0.0f, machines[m].at[1] };

				if (chain_kind(machines[m].kind) && !chain_post_kind(machines[m].kind))
				{
					part_stand(&assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
					if (walls || (level >= NET_FAR_LEVEL) == (pass == 1))
					{
						make_chain_nets(&assembly, machines[m].kind, base, walls);
					}
					else
					{
						net_crumb(&assembly);
					}
				}
			}
			net_level(mesh, level, before);
			triangles[level] += walls ? 0 : (mesh->index_count - before) / 3;
		}
	}
	return true;
}
