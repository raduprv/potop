// Pylons and towers, old: see rock_masts.h

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "rock_masts.h"
#include "rock_net.h"
#include "rock_noise.h"
#include "rock_parts.h"

#define TURN 6.2831853f

// ---------------------------------------------------------------------------
// The sheet: strips side by side, all its height long (2048ths of 2.56 m).
// Each goes on beside itself

#define SHEET_METERS 2.56f
#define SHEET_TALL POLES_SHEET_TALL
#define METERS_TO_PLACE (2048.0f / SHEET_METERS)

typedef enum
{
	ZINC,                                  // old galvanized iron, dull, stained
	RUSTY,                                 // ...the zinc mostly gone
	RUST,                                  // ...all of it
	RED,                                   // paint, faded and flaking
	WHITE,
	PLATE,                                 // a joint's: rows of bolts
	WIRE,                                  // strands twisted
	CABLE,                                 // black
	DISCS,                                 // an insulator's glass
	CONCRETE,
	PLASTIC,                               // antennas, dishes' covers
	SIGN,
	STRIP_COUNT,
} strip_t;

static const float strip_widths[STRIP_COUNT] = { 240.0f, 240.0f, 160.0f, 200.0f, 200.0f, 240.0f, 60.0f, 50.0f, 70.0f, 240.0f, 200.0f, 148.0f };

#define BOLT_PITCH 0.080f                  // meters, both ways

static float strip_left(strip_t which)
{
	float left = 0.0f;

	for (int k = 0; k < (int)which; k++)
	{
		left += strip_widths[k];
	}
	return left;
}

static float strip_meters(strip_t which)
{
	return (strip_widths[which] - 2.0f * part_inset(strip_widths[which])) / METERS_TO_PLACE;
}

// c, d: the place round the strip's roll, s up it (meters)
static void rust_look(float c, float d, float s, uint32_t seed, float color[3], float *height)
{
	static const float orange[3] = { 0.400f, 0.225f, 0.120f }, brown[3] = { 0.265f, 0.150f, 0.095f }, dark[3] = { 0.155f, 0.100f, 0.075f };
	float broad = noise(c * 16.0f, d * 16.0f, s * 7.0f, seed + 1u), mid = noise(c * 80.0f, d * 80.0f, s * 60.0f, seed + 2u), fine = noise(c * 340.0f, d * 340.0f, s * 330.0f, seed + 3u);

	memcpy(color, brown, 3 * sizeof(float));
	mix(color, orange, clamped(0.30f + 0.55f * broad + 0.35f * mid + 0.20f * fine));
	mix(color, dark, clamped(0.20f - 0.50f * broad + 0.35f * fine));
	*height = 0.0004f * mid + 0.0003f * fine;
}

// eaten: how much of the zinc is gone (about 0: spots, 1: nearly all)
static texel_t zinc_texel(float angle, float round, float s, float eaten, uint32_t seed)
{
	static const float gray[3] = { 0.455f, 0.465f, 0.465f }, pale[3] = { 0.560f, 0.565f, 0.555f }, dark[3] = { 0.300f, 0.305f, 0.300f }, stain[3] = { 0.360f, 0.265f, 0.190f };
	float c = round * cosf(angle), d = round * sinf(angle), rusty[3], bumps;
	texel_t texel = { .rough = 0.66f };
	float broad = noise(c * 14.0f, d * 14.0f, s * 3.0f, seed + 1u), mid = noise(c * 60.0f, d * 60.0f, s * 35.0f, seed + 2u), fine = noise(c * 330.0f, d * 330.0f, s * 330.0f, seed + 3u);
	float spangle = facet_noise(c * 70.0f, d * 70.0f, s * 70.0f, seed + 4u);
	// (rain runs down it)
	float runs = noise(c * 130.0f, d * 130.0f, s * 1.6f, seed + 5u);
	float field = 0.45f * broad + 0.35f * mid + 0.20f * noise(c * 200.0f, d * 200.0f, s * 180.0f, seed + 6u) + 0.18f * runs;
	float edge = 0.40f - 0.62f * eaten, bared = smooth_step(edge, edge + 0.05f, field), near = smooth_step(edge - 0.30f, edge, field);

	memcpy(texel.color, gray, sizeof(gray));
	mix(texel.color, pale, clamped(0.25f + 0.5f * broad + 0.14f * spangle));
	mix(texel.color, dark, clamped(0.18f + 0.35f * runs + 0.12f * fine));
	mix(texel.color, stain, 0.55f * near + 0.25f * clamped(runs) * eaten);
	rust_look(c, d, s, seed + 20u, rusty, &bumps);
	mix(texel.color, rusty, bared);
	texel.height = 0.00007f * fine + bumps * bared - 0.0002f * bared;
	texel.rough += 0.22f * bared + 0.10f * near;
	texel.metal = 0.35f * (1.0f - bared) * (1.0f - 0.6f * near);
	return texel;
}

static texel_t paint_look(const float paint[3], float angle, float round, float s, uint32_t seed)
{
	static const float primer[3] = { 0.400f, 0.350f, 0.310f }, dirt[3] = { 0.250f, 0.215f, 0.175f }, run_color[3] = { 0.345f, 0.215f, 0.130f };
	float c = round * cosf(angle), d = round * sinf(angle), rusty[3], bumps, gray;
	texel_t texel = { .rough = 0.62f };
	float broad = noise(c * 12.0f, d * 12.0f, s * 3.0f, seed + 1u), fine = noise(c * 330.0f, d * 330.0f, s * 330.0f, seed + 2u);
	float field = 0.45f * noise(c * 22.0f, d * 22.0f, s * 11.0f, seed + 3u) + 0.32f * noise(c * 80.0f, d * 80.0f, s * 60.0f, seed + 4u) + 0.18f * noise(c * 230.0f, d * 230.0f, s * 210.0f, seed + 5u);
	float chipped = smooth_step(0.150f, 0.165f, field), bared = smooth_step(0.195f, 0.225f, field), run = smooth_step(0.10f, 0.65f, noise(c * 110.0f, d * 110.0f, s * 1.5f, seed + 6u));

	memcpy(texel.color, paint, sizeof(texel.color));
	gray = (texel.color[0] + texel.color[1] + texel.color[2]) / 3.0f;
	for (int k = 0; k < 3; k++)
	{
		// (bleached by the sun, here more than there)
		texel.color[k] += (gray * 1.35f + 0.05f - texel.color[k]) * clamped(0.28f + 0.30f * broad);
		texel.color[k] *= 1.0f + 0.08f * broad + 0.05f * fine;
	}
	mix(texel.color, dirt, clamped(0.12f + 0.25f * noise(c * 40.0f, d * 40.0f, s * 5.0f, seed + 8u)));
	mix(texel.color, run_color, 0.45f * run);
	mix(texel.color, primer, chipped);
	rust_look(c, d, s, seed + 20u, rusty, &bumps);
	mix(texel.color, rusty, bared);
	texel.height = 0.00006f * fine - 0.0004f * chipped + bumps * bared;
	texel.rough += 0.24f * bared;
	return texel;
}

static texel_t plate_texel(float angle, float across, float s)
{
	texel_t texel = zinc_texel(angle, strip_widths[PLATE] / METERS_TO_PLACE / TURN, s, 0.75f, 21600u);
	// (a hexagon's head on its washer, over and over)
	float x = across - BOLT_PITCH * floorf(across / BOLT_PITCH + 0.5f), y = s - BOLT_PITCH * floorf(s / BOLT_PITCH + 0.5f), off = sqrtf(x * x + y * y), turn = atan2f(y, x);
	float hexagon = off * cosf(turn - TURN / 6.0f * floorf(turn / (TURN / 6.0f) + 0.5f)), rusty[3], bumps;

	rust_look(x + 3.0f, y, s, 21700u, rusty, &bumps);
	mix(texel.color, rusty, 0.75f * (1.0f - smooth_step(0.014f, 0.027f, off)));
	texel.height += 0.0020f * (1.0f - smooth_step(0.0165f, 0.0175f, off)) + 0.0090f * (1.0f - smooth_step(0.0110f, 0.0122f, hexagon));
	return texel;
}

static texel_t wire_texel(float turned, float s)
{
	static const float gray[3] = { 0.330f, 0.330f, 0.325f }, black[3] = { 0.120f, 0.118f, 0.112f };
	float strand = turned * 8.0f + s / 0.16f, t = fabsf(strand - floorf(strand) - 0.5f) * 2.0f;
	texel_t texel = { .rough = 0.62f, .metal = 0.30f };

	memcpy(texel.color, gray, sizeof(gray));
	mix(texel.color, black, clamped(0.25f + 0.65f * smooth_step(0.55f, 1.0f, t) + 0.25f * noise(turned * 6.0f, 0.5f, s * 12.0f, 21801u)));
	texel.height = 0.0016f * sqrtf(fmaxf(1.0f - t * t, 0.0f));
	return texel;
}

static texel_t disc_texel(float angle, float s)
{
	static const float glass[3] = { 0.235f, 0.330f, 0.300f }, dirt[3] = { 0.230f, 0.200f, 0.160f };
	float c = 0.014f * cosf(angle), d = 0.014f * sinf(angle), dirty = noise(c * 60.0f, d * 60.0f, s * 25.0f, 21901u) + 0.5f * noise(c * 250.0f, d * 250.0f, s * 160.0f, 21902u);
	texel_t texel = { .rough = 0.20f };

	memcpy(texel.color, glass, sizeof(glass));
	mix(texel.color, dirt, clamped(0.30f + 0.45f * dirty));
	texel.rough += 0.45f * clamped(0.30f + 0.45f * dirty);
	return texel;
}

static texel_t concrete_texel(float angle, float s)
{
	static const float gray[3] = { 0.440f, 0.425f, 0.390f }, dark[3] = { 0.235f, 0.230f, 0.200f }, green[3] = { 0.215f, 0.235f, 0.140f };
	float round = strip_widths[CONCRETE] / METERS_TO_PLACE / TURN, c = round * cosf(angle), d = round * sinf(angle);
	texel_t texel = { .rough = 0.92f };
	float broad = noise(c * 9.0f, d * 9.0f, s * 9.0f, 22001u), mid = noise(c * 45.0f, d * 45.0f, s * 45.0f, 22002u), fine = noise(c * 260.0f, d * 260.0f, s * 260.0f, 22003u), pit = smooth_step(0.45f, 0.62f, noise(c * 120.0f, d * 120.0f, s * 120.0f, 22004u));

	memcpy(texel.color, gray, sizeof(gray));
	mix(texel.color, dark, clamped(0.25f + 0.40f * broad + 0.25f * mid + 0.18f * fine + 0.5f * pit));
	mix(texel.color, green, clamped(0.6f * noise(c * 14.0f, d * 14.0f, s * 14.0f, 22005u)));
	texel.height = 0.0010f * mid + 0.0005f * fine - 0.0030f * pit;
	return texel;
}

// Yellowed, smooth; what the rain left of the dust runs down it
static texel_t plastic_texel(float angle, float round, float s)
{
	static const float white[3] = { 0.590f, 0.585f, 0.545f }, yellowed[3] = { 0.560f, 0.525f, 0.430f }, grime[3] = { 0.330f, 0.320f, 0.270f };
	float c = round * cosf(angle), d = round * sinf(angle), broad = noise(c * 9.0f, d * 9.0f, s * 2.5f, 21501u), runs = noise(c * 55.0f, d * 55.0f, s * 1.3f, 21502u);
	float fine = noise(c * 300.0f, d * 300.0f, s * 300.0f, 21503u), blot = noise(c * 28.0f, d * 28.0f, s * 22.0f, 21504u);
	texel_t texel = { .rough = 0.52f };

	memcpy(texel.color, white, sizeof(white));
	mix(texel.color, yellowed, clamped(0.35f + 0.6f * broad));
	mix(texel.color, grime, clamped(0.13f + 0.20f * runs + 0.16f * blot + 0.05f * fine));
	texel.height = 0.00003f * fine;
	texel.rough += 0.12f * clamped(runs + blot);
	return texel;
}

// The electricity's warning, over and over: x from its middle, up y (of its width)
static texel_t sign_texel(float x, float y)
{
	static const float yellow[3] = { 0.560f, 0.440f, 0.110f }, black[3] = { 0.080f, 0.076f, 0.070f };
	float inside = fminf(y + 0.30f, 0.32f - y * 0.5f - 0.866f * fabsf(x) - 0.03f), rusty[3], bumps, wear;
	float upper = fminf(0.045f - fabsf(x - 0.38f * (y - 0.06f) + 0.005f), fminf(0.21f - y, y + 0.015f)), lower = fminf(0.038f - fabsf(x - 0.38f * (y + 0.14f) - 0.010f), fminf(0.030f - y, y + 0.24f));
	texel_t texel = { .rough = 0.60f };

	memcpy(texel.color, yellow, sizeof(yellow));
	if (inside > 0.0f && (inside < 0.035f || fmaxf(upper, lower) > 0.0f))
	{
		memcpy(texel.color, black, sizeof(black));
	}
	wear = noise(x * 5.0f, y * 5.0f, 0.5f, 22101u) + 0.5f * noise(x * 22.0f, y * 22.0f, 0.5f, 22102u) + 0.8f * fmaxf(fabsf(x), fabsf(y)) - 0.35f;
	rust_look(x * 0.2f, 0.0f, y * 0.2f, 22110u, rusty, &bumps);
	mix(texel.color, rusty, smooth_step(0.30f, 0.38f, wear));
	texel.rough += 0.28f * smooth_step(0.30f, 0.38f, wear);
	return texel;
}

static texel_t strip_texel(strip_t which, float turned, float s)
{
	static const float red[3] = { 0.560f, 0.165f, 0.095f }, white[3] = { 0.640f, 0.630f, 0.590f };
	float angle = TURN * turned, round = strip_widths[which] / METERS_TO_PLACE / TURN;

	switch (which)
	{
		case ZINC: return zinc_texel(angle, round, s, 0.10f, 21000u);
		case RUSTY: return zinc_texel(angle, round, s, 0.70f, 21100u);
		case RUST:
		{
			texel_t texel = { .rough = 0.90f };

			rust_look(round * cosf(angle), round * sinf(angle), s, 21200u, texel.color, &texel.height);
			return texel;
		}
		case RED: return paint_look(red, angle, round, s, 21300u);
		case WHITE: return paint_look(white, angle, round, s, 21400u);
		case PLATE: return plate_texel(angle, turned * strip_meters(PLATE), s);
		case WIRE: return wire_texel(turned, s);
		case CABLE:
		{
			texel_t texel = { .color = { 0.085f, 0.085f, 0.088f }, .rough = 0.72f };

			mix(texel.color, (const float[3]){ 0.250f, 0.225f, 0.190f }, clamped(0.15f + 0.4f * noise(cosf(angle), sinf(angle), s * 9.0f, 21950u)));
			return texel;
		}
		case DISCS: return disc_texel(angle, s);
		case CONCRETE: return concrete_texel(angle, s);
		case PLASTIC: return plastic_texel(angle, round, s);
		default: return (texel_t){ .rough = 0.8f };
	}
}

static texel_t sheet_texel(const void *of, float across, float s)
{
	float place = across * METERS_TO_PLACE, turned;
	int which = 0;
	texel_t made;

	(void)of;
	while (which < STRIP_COUNT - 1 && place >= strip_widths[which])
	{
		place -= strip_widths[which++];
	}
	if (which == SIGN)
	{
		float high = SHEET_TALL / 10.0f, up = s / high;

		// (seen from its front, places grow to the left)
		return sign_texel(0.5f - place / strip_widths[SIGN], up - floorf(up) - 0.5f);
	}
	turned = (place - part_inset(strip_widths[which])) / (strip_widths[which] - 2.0f * part_inset(strip_widths[which]));
	made = strip_texel((strip_t)which, turned, s);
	return s > SHEET_TALL - 0.2f ? blended(made, strip_texel((strip_t)which, turned, s - SHEET_TALL), smooth_step(SHEET_TALL - 0.2f, SHEET_TALL, s)) : made;
}

// ---------------------------------------------------------------------------
// Parts of it

// How a mast has given way: where a place of it as it was built is now
typedef struct
{
	float bend_from;                       // over this height its top is bent over (0: it is not)
	float bend_over;                       // ...within so much of it
	float bend;                            // so far (radians)
	float bend_way[2];                     // to there (x, z)
	float lean[2];                         // its whole, so much a meter up
	float bow;                             // a thin one's middle stands off so far
	float bow_high;                        // ...of this height
} warp_t;

typedef struct
{
	assembly_t *assembly;
	warp_t warp;
	bool wall;                             // what is in the way is made: the iron alone, coarse
	bool painted;                          // red and white by its height
	float band;                            // how high a band is
	float missing;                         // how many of its small bars are gone (0..1)
	float bent;                            // how many are bent
	int bars;                              // counted: a bar's own chances
	int things;                            // ...and what has chances of its own (fresh)
} mast_t;

// What comes now has its own chances: the same at every level, however many
// were drawn before it
static void fresh(mast_t *mast)
{
	mast->assembly->drawn = 100000u + 1000u * (uint32_t)mast->things++;
}

static float between(float a, float b, float share)
{
	return a + (b - a) * share;
}

static void between3(const float a[3], const float b[3], float share, float out[3])
{
	for (int k = 0; k < 3; k++)
	{
		out[k] = between(a[k], b[k], share);
	}
}

static void warped(const mast_t *mast, const float in[3], float out[3])
{
	const warp_t *warp = &mast->warp;
	float up = in[1];

	memcpy(out, in, 3 * sizeof(float));
	if (warp->bend != 0.0f && up > warp->bend_from)
	{
		// (round an arc, then straight on)
		float over = fminf(up - warp->bend_from, warp->bend_over), turn = warp->bend * over / warp->bend_over, radius = warp->bend_over / warp->bend, rest = up - warp->bend_from - over;
		float along = in[0] * warp->bend_way[0] + in[2] * warp->bend_way[1], aside[2] = { in[0] - along * warp->bend_way[0], in[2] - along * warp->bend_way[1] };
		float forth = radius * (1.0f - cosf(turn)) + rest * sinf(turn) + along * cosf(turn);

		out[1] = warp->bend_from + radius * sinf(turn) + rest * cosf(turn) - along * sinf(turn);
		out[0] = aside[0] + forth * warp->bend_way[0];
		out[2] = aside[1] + forth * warp->bend_way[1];
	}
	out[0] += warp->lean[0] * up;
	out[2] += warp->lean[1] * up;
	if (warp->bow != 0.0f)
	{
		out[0] += warp->bow * sinf(0.5f * TURN * clamped(up / warp->bow_high) * 1.15f);
	}
}

// A direction there, turned with it
static void warped_way(const mast_t *mast, const float at[3], const float way[3], float out[3])
{
	float there[3] = { at[0] + 0.05f * way[0], at[1] + 0.05f * way[1], at[2] + 0.05f * way[2] }, from[3], to[3];

	warped(mast, at, from);
	warped(mast, there, to);
	for (int k = 0; k < 3; k++)
	{
		out[k] = to[k] - from[k];
	}
	unit(out);
}

static float own_chance(const mast_t *mast, int bar, uint32_t which)
{
	return random_of(hash(mast->assembly->seed, (uint32_t)bar, 41u, 3u), which);
}

// A flat piece of a strip, s along t; wider than the strip: several beside
// each other. normal: the way it looks
static void flat(assembly_t *assembly, const float corners[4][3], const float normal[3], const float t[3], strip_t strip, float from_place, float from_s)
{
	float way[3], least = 1e9f, most = -1e9f, places[4], along[4], room = strip_meters(strip);
	int columns;

	// (places grow so that s grows along t)
	cross(normal, t, way);
	unit(way);
	for (int c = 0; c < 4; c++)
	{
		float from[3] = { corners[c][0] - corners[0][0], corners[c][1] - corners[0][1], corners[c][2] - corners[0][2] };

		places[c] = dot(from, way);
		along[c] = dot(from, t);
		least = fminf(least, places[c]);
		most = fmaxf(most, places[c]);
	}
	columns = (int)ceilf((most - least) / room - 0.001f);
	columns = columns < 1 || assembly->level >= 2 ? 1 : columns;
	if (columns == 1)
	{
		float wide = fmaxf(most - least, 1e-6f), scale = wide > room ? room / wide : 1.0f, start = fmaxf(room - wide, 0.0f) * from_place, made[4][2];

		for (int c = 0; c < 4; c++)
		{
			made[c][0] = strip_left(strip) + part_inset(strip_widths[strip]) + (start + (places[c] - least) * scale) * METERS_TO_PLACE;
			made[c][1] = from_s + along[c];
		}
		part_face(assembly, corners, normal, way, (const float (*)[2])made);
		return;
	}
	// (corners 0 to 1 is across it, 0 to 3 along it, or the other way: cut
	// along the side that is across)
	for (int k = 0; k < columns; k++)
	{
		float a = (float)k / (float)columns, b = (float)(k + 1) / (float)columns, piece[4][3], made[4][2];
		bool first = fabsf(places[1] - places[0]) >= fabsf(places[3] - places[0]);

		if (first)
		{
			between3(corners[0], corners[1], a, piece[0]);
			between3(corners[0], corners[1], b, piece[1]);
			between3(corners[3], corners[2], b, piece[2]);
			between3(corners[3], corners[2], a, piece[3]);
		}
		else
		{
			between3(corners[0], corners[3], a, piece[0]);
			between3(corners[1], corners[2], a, piece[1]);
			between3(corners[1], corners[2], b, piece[2]);
			between3(corners[0], corners[3], b, piece[3]);
		}
		{
			float low = 1e9f, high = -1e9f, own[4];

			for (int c = 0; c < 4; c++)
			{
				float from[3] = { piece[c][0] - corners[0][0], piece[c][1] - corners[0][1], piece[c][2] - corners[0][2] };

				own[c] = dot(from, way);
				made[c][1] = from_s + dot(from, t) + 0.37f * (float)k;
				low = fminf(low, own[c]);
				high = fmaxf(high, own[c]);
			}
			for (int c = 0; c < 4; c++)
			{
				made[c][0] = strip_left(strip) + part_inset(strip_widths[strip]) + room * (own[c] - low) / fmaxf(high - low, 1e-6f) * METERS_TO_PLACE;
			}
		}
		part_face(assembly, (const float (*)[3])piece, normal, way, (const float (*)[2])made);
	}
}

// A block, its middle at, its axes (y: up its paint), half as big as it is
static void block(assembly_t *assembly, const float at[3], const float axes[3][3], const float half[3], strip_t strip)
{
	float from = part_chance(assembly) * SHEET_TALL;

	for (int axis = 0; axis < 3; axis++)
	{
		int one = (axis + 1) % 3, other = (axis + 2) % 3;

		for (int side = -1; side <= 1; side += 2)
		{
			float corners[4][3], normal[3];

			for (int k = 0; k < 3; k++)
			{
				normal[k] = axes[axis][k] * (float)side;
				for (int c = 0; c < 4; c++)
				{
					corners[c][k] = at[k] + normal[k] * half[axis] + axes[one][k] * half[one] * (c == 0 || c == 3 ? -1.0f : 1.0f) + axes[other][k] * half[other] * (c < 2 ? -1.0f : 1.0f);
				}
			}
			flat(assembly, (const float (*)[3])corners, normal, axes[axis == 1 ? 2 : 1], strip, 0.0f, from);
		}
	}
}

static void upright_block(assembly_t *assembly, float x, float y, float z, float wide, float high, float deep, float about_y, strip_t strip)
{
	const float at[3] = { x, y, z }, half[3] = { 0.5f * wide, 0.5f * high, 0.5f * deep };
	const float axes[3][3] = { { cosf(about_y), 0.0f, -sinf(about_y) }, { 0.0f, 1.0f, 0.0f }, { sinf(about_y), 0.0f, cosf(about_y) } };

	block(assembly, at, axes, half, strip);
}

// One straight length of angle iron: its corner along a to b, one flange
// looking along out, spread to the side (u: 1 or -1) of out x its way
static void angle_length(assembly_t *assembly, const float a[3], const float b[3], const float out_in[3], float u, float width, strip_t strip, float place, float from, bool capped)
{
	float t[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, out[3] = { out_in[0], out_in[1], out_in[2] }, side[3], thick = fmaxf(0.10f * width, 0.006f), along, points[6][2];
	int sides, level = assembly->level;

	unit(t);
	along = dot(out, t);
	for (int k = 0; k < 3; k++)
	{
		out[k] -= along * t[k];
	}
	unit(out);
	cross(t, out, side);
	for (int k = 0; k < 3; k++)
	{
		side[k] *= u;
	}
	if (level == 0)
	{
		const float all[6][2] = { { 0.0f, 0.0f }, { width, 0.0f }, { width, thick }, { thick, thick }, { thick, width }, { 0.0f, width } };

		memcpy(points, all, sizeof(all));
		sides = 6;
	}
	else if (level == 1)
	{
		const float all[4][2] = { { 0.0f, 0.0f }, { width, 0.0f }, { thick, thick }, { 0.0f, width } };

		memcpy(points, all, sizeof(all));
		sides = 4;
	}
	else
	{
		const float all[3][2] = { { 0.0f, 0.0f }, { width, 0.0f }, { 0.0f, width } };

		memcpy(points, all, sizeof(all));
		sides = 3;
	}
	for (int k = 0; k < sides; k++)
	{
		const float *p = points[k], *q = points[(k + 1) % sides];
		float step[2] = { q[0] - p[0], q[1] - p[1] }, normal[3], corners[4][3];

		// (across the section, side by depth, round it: outward is to the
		// one side of the step)
		for (int c = 0; c < 3; c++)
		{
			normal[c] = side[c] * step[1] + out[c] * step[0];
			corners[0][c] = a[c] + side[c] * p[0] - out[c] * p[1];
			corners[1][c] = a[c] + side[c] * q[0] - out[c] * q[1];
			corners[2][c] = b[c] + side[c] * q[0] - out[c] * q[1];
			corners[3][c] = b[c] + side[c] * p[0] - out[c] * p[1];
		}
		unit(normal);
		flat(assembly, (const float (*)[3])corners, normal, t, strip, fmodf(place + 0.31f * (float)k, 1.0f), from);
	}
	if (capped && level == 0)
	{
		for (int end = 0; end < 2; end++)
		{
			const float *at = end == 0 ? a : b;
			float normal[3] = { end == 0 ? -t[0] : t[0], end == 0 ? -t[1] : t[1], end == 0 ? -t[2] : t[2] };

			for (int half = 0; half < 2; half++)
			{
				static const int which[2][4] = { { 0, 1, 2, 3 }, { 0, 3, 4, 5 } };
				float corners[4][3];

				for (int c = 0; c < 4; c++)
				{
					for (int k = 0; k < 3; k++)
					{
						corners[c][k] = at[k] + side[k] * points[which[half][c]][0] - out[k] * points[which[half][c]][1];
					}
				}
				flat(assembly, (const float (*)[3])corners, normal, side, strip, 0.0f, from);
			}
		}
	}
}

// How coarse each level draws what is thin
static const float level_wider[PLANKS_LEVELS] = { 1.0f, 1.0f, 1.1f, 1.45f };

static strip_t strip_at(const mast_t *mast, float high, float chance)
{
	if (mast->painted)
	{
		return ((int)floorf(high / mast->band) & 1) == 0 ? RED : WHITE;
	}
	return chance < 0.55f ? ZINC : (chance < 0.93f ? RUSTY : RUST);
}

typedef enum
{
	LEG,                                   // never gone, never bent; at every level
	BRACE,                                 // at every level
	SMALL,                                 // near ones alone
} weight_t;

// A bar from place to place (as built). A round one if out is NULL
static void bar(mast_t *mast, const float a_in[3], const float b_in[3], const float *out_in, float u, float width, weight_t weight)
{
	assembly_t *assembly = mast->assembly;
	int number = mast->bars++, level = assembly->level;
	float chance = own_chance(mast, number, 1u), high = 0.5f * (a_in[1] + b_in[1]), a[3], b[3], out[3] = { 0.0f, 0.0f, 0.0f };
	strip_t strip = strip_at(mast, high, own_chance(mast, number, 2u));
	float place = own_chance(mast, number, 3u), from = own_chance(mast, number, 4u) * SHEET_TALL;
	bool gone = weight != LEG && chance < mast->missing, bent = weight != LEG && !gone && chance > 1.0f - mast->bent;

	// (what is gone leaves a stump here and there)
	if (mast->wall ? weight == SMALL : (weight == SMALL && level >= 2))
	{
		return;
	}
	warped(mast, a_in, a);
	warped(mast, b_in, b);
	if (gone)
	{
		float left = own_chance(mast, number, 5u);

		if (left > 0.45f || level >= 2 || mast->wall)
		{
			return;
		}
		between3(a, b, 0.08f + 0.5f * left, b);
	}
	if (out_in != NULL)
	{
		float middle[3];

		between3(a_in, b_in, 0.5f, middle);
		warped_way(mast, middle, out_in, out);
	}
	width *= mast->wall ? 1.0f : level_wider[level];
	if (out_in == NULL)
	{
		const float path[2][4] = { { a[0], a[1], a[2], 0.5f * width }, { b[0], b[1], b[2], 0.5f * width } };

		part_tube(assembly, path, 2, width > 0.15f ? 12 : 8, strip_left(strip), strip_widths[strip], from, false);
		return;
	}
	if (bent && level < 2)
	{
		float off = (0.04f + 0.07f * own_chance(mast, number, 6u)) * (own_chance(mast, number, 7u) < 0.5f ? -1.0f : 1.0f), aside = 0.05f * (own_chance(mast, number, 8u) - 0.5f), t[3], length;
		int pieces = level == 0 ? 6 : 3;
		float before[3] = { a[0], a[1], a[2] };

		for (int k = 0; k < 3; k++)
		{
			t[k] = b[k] - a[k];
		}
		length = sqrtf(dot(t, t));
		for (int p = 1; p <= pieces; p++)
		{
			float share = (float)p / (float)pieces, at[3];

			between3(a, b, share, at);
			for (int k = 0; k < 3; k++)
			{
				at[k] += length * sinf(0.5f * TURN * share) * (off * out[k] + (k == 1 ? aside : 0.0f));
			}
			angle_length(assembly, before, at, out, u, width, strip, place, from, p == 1 || p == pieces);
			memcpy(before, at, sizeof(before));
		}
		return;
	}
	angle_length(assembly, a, b, out, u, width, strip, place, from, weight != LEG);
}

// A joint's plate, against a face there
static void plate(mast_t *mast, const float at_in[3], const float out_in[3], float wide, float high)
{
	assembly_t *assembly = mast->assembly;
	float at[3], axes[3][3], half[3] = { 0.5f * wide, 0.5f * high, 0.006f };
	const float up[3] = { 0.0f, 1.0f, 0.0f };
	if (assembly->level >= 2 || mast->wall)
	{
		return;
	}
	warped(mast, at_in, at);
	warped_way(mast, at_in, out_in, axes[2]);
	warped_way(mast, at_in, up, axes[1]);
	cross(axes[1], axes[2], axes[0]);
	unit(axes[0]);
	cross(axes[2], axes[0], axes[1]);
	for (int k = 0; k < 3; k++)
	{
		at[k] += 0.004f * axes[2][k];
	}
	if (assembly->level == 1)
	{
		float corners[4][3];

		for (int c = 0; c < 4; c++)
		{
			for (int k = 0; k < 3; k++)
			{
				corners[c][k] = at[k] + axes[0][k] * half[0] * (c == 0 || c == 3 ? -1.0f : 1.0f) + axes[1][k] * half[1] * (c < 2 ? -1.0f : 1.0f) + axes[2][k] * half[2];
			}
		}
		flat(assembly, (const float (*)[3])corners, axes[2], axes[1], PLATE, 0.0f, 0.0f);
		return;
	}
	{
		// (whole bolts: from a place their pitch divides)
		float corners[4][3];

		for (int side = -1; side <= 1; side += 2)
		{
			float normal[3] = { axes[2][0] * (float)side, axes[2][1] * (float)side, axes[2][2] * (float)side };

			for (int c = 0; c < 4; c++)
			{
				for (int k = 0; k < 3; k++)
				{
					corners[c][k] = at[k] + axes[0][k] * half[0] * (c == 0 || c == 3 ? -1.0f : 1.0f) + axes[1][k] * half[1] * (c < 2 ? -1.0f : 1.0f) + normal[k] * half[2];
				}
			}
			flat(assembly, (const float (*)[3])corners, normal, axes[1], PLATE, 0.0f, 0.04f);
		}
	}
	for (int side = 0; side < 4; side++)
	{
		int across = side < 2 ? 0 : 1, along = 1 - across;
		float sign = (side & 1) == 0 ? -1.0f : 1.0f, normal[3], corners[4][3];

		for (int k = 0; k < 3; k++)
		{
			normal[k] = axes[across][k] * sign;
			for (int c = 0; c < 4; c++)
			{
				corners[c][k] = at[k] + normal[k] * half[across] + axes[along][k] * half[along] * (c < 2 ? -1.0f : 1.0f) + axes[2][k] * half[2] * (c == 0 || c == 3 ? -1.0f : 1.0f);
			}
		}
		flat(assembly, (const float (*)[3])corners, normal, axes[along], RUSTY, 0.3f, 0.0f);
	}
}

typedef enum
{
	LACE_X,                                // two crossing
	LACE_ZIGZAG,                           // one, the other way in the next
	LACE_FULL,                             // two crossing, their halves held by small ones
} lace_t;

typedef struct
{
	int corners;                           // 3 or 4
	lace_t lace;
	bool tube;                             // its chords round
	bool level_bars;                       // a bar across at its far end
	float chord;
	float brace;
	float small;
	float plate;                           // its joints' (0: none)
} truss_t;

// A box of bars from one outline to another (their corners in order round
// it), so many panels long
static void truss(mast_t *mast, const truss_t *how, const float from[4][3], const float to[4][3], int panels, int first)
{
	int corners = how->corners;

	for (int p = 0; p < panels; p++)
	{
		float low = (float)p / (float)panels, high = (float)(p + 1) / (float)panels, near[4][3], far[4][3], heart[3] = { 0.0f, 0.0f, 0.0f };

		for (int c = 0; c < corners; c++)
		{
			between3(from[c], to[c], low, near[c]);
			between3(from[c], to[c], high, far[c]);
			for (int k = 0; k < 3; k++)
			{
				heart[k] += (near[c][k] + far[c][k]) / (2.0f * (float)corners);
			}
		}
		for (int f = 0; f < corners; f++)
		{
			int g = (f + 1) % corners;
			const float *a = near[f], *b = near[g], *c = far[g], *d = far[f];
			float one[3], other[3], out[3], away[3], in[3], t[3], u, wide, apart;

			for (int k = 0; k < 3; k++)
			{
				one[k] = c[k] - a[k];
				other[k] = d[k] - b[k];
				away[k] = 0.25f * (a[k] + b[k] + c[k] + d[k]) - heart[k];
				t[k] = d[k] - a[k];
			}
			cross(one, other, out);
			unit(out);
			if (dot(out, away) < 0.0f)
			{
				out[0] = -out[0];
				out[1] = -out[1];
				out[2] = -out[2];
			}
			for (int k = 0; k < 3; k++)
			{
				in[k] = -out[k];
				one[k] = b[k] - a[k];
				other[k] = c[k] - d[k];
			}
			wide = sqrtf(dot(one, one));
			apart = sqrtf(dot(other, other));
			// The chord: its corner outward, a flange in this face, one in
			// the face before
			cross(t, out, away);
			u = dot(away, one) + dot(away, other) >= 0.0f ? 1.0f : -1.0f;
			bar(mast, a, d, how->tube ? NULL : out, u, how->chord, LEG);
			if (wide + apart < 0.10f)
			{
				continue;
			}
			// (the braces a little in from the chords' outer sides: one on
			// the flanges, one under them)
			{
				float inside = how->tube ? 0.0f : 0.12f * how->chord, under = how->tube ? 0.03f : inside + 0.5f * how->brace, p1[3], p2[3], q1[3], q2[3];
				bool forth = ((p + first + f) & 1) == 0;

				for (int k = 0; k < 3; k++)
				{
					p1[k] = a[k] + in[k] * inside;
					p2[k] = c[k] + in[k] * inside;
					q1[k] = b[k] + in[k] * under;
					q2[k] = d[k] + in[k] * under;
				}
				if (how->lace == LACE_ZIGZAG)
				{
					const float *near_end = forth ? a : b, *far_end = forth ? c : d;

					for (int k = 0; k < 3; k++)
					{
						p1[k] = near_end[k] + in[k] * inside;
						p2[k] = far_end[k] + in[k] * inside;
					}
					bar(mast, p1, p2, out, 1.0f, how->brace, BRACE);
				}
				else
				{
					bar(mast, p1, p2, out, 1.0f, how->brace, BRACE);
					bar(mast, q1, q2, in, 1.0f, how->brace, BRACE);
				}
				if (how->level_bars)
				{
					for (int k = 0; k < 3; k++)
					{
						q1[k] = d[k] + in[k] * inside;
						q2[k] = c[k] + in[k] * inside;
					}
					if (apart > 0.25f)
					{
						bar(mast, q1, q2, out, -1.0f, how->brace, BRACE);
					}
				}
				if (how->lace == LACE_FULL)
				{
					// (where they cross: as far up as the widths say)
					float cross_at = wide / (wide + apart), left[3], right[3], middle[3], quarter[3], mid[3];

					between3(a, c, cross_at, middle);
					between3(a, d, cross_at, left);
					between3(b, c, cross_at, right);
					for (int side = 0; side < 2; side++)
					{
						const float *foot = side == 0 ? a : b, *head = side == 0 ? d : c, *level_at = side == 0 ? left : right;

						between3(foot, middle, 0.5f, quarter);
						between3(foot, level_at, 0.5f, mid);
						bar(mast, mid, quarter, in, 1.0f, how->small, SMALL);
						bar(mast, level_at, quarter, in, 1.0f, how->small, SMALL);
						between3(head, middle, 0.5f, quarter);
						between3(head, level_at, 0.5f, mid);
						bar(mast, level_at, quarter, in, 1.0f, how->small, SMALL);
						bar(mast, mid, quarter, in, 1.0f, how->small, SMALL);
					}
					plate(mast, middle, out, 1.6f * how->plate, 1.6f * how->plate);
				}
			}
			if (how->plate > 0.0f && apart > 2.2f * how->plate)
			{
				float at[3], share = 0.5f * how->plate / apart;

				between3(d, c, share, at);
				plate(mast, at, out, how->plate, 1.5f * how->plate);
				between3(c, d, share, at);
				plate(mast, at, out, how->plate, 1.5f * how->plate);
			}
		}
	}
}

// An outline level at a height: a square's or a triangle's corners, so far
// from the middle of a side to the other's (half)
static void outline(int corners, float x, float high, float z, float half, float out[4][3])
{
	for (int c = 0; c < corners; c++)
	{
		float angle = TURN * ((float)c + 0.5f) / (float)corners, radius = half / cosf(0.5f * TURN / (float)corners);

		out[c][0] = x + radius * cosf(angle);
		out[c][1] = high;
		out[c][2] = z + radius * sinf(angle);
	}
}

// Going up, panel after panel, by heights and half widths
static void body(mast_t *mast, const truss_t *how, const float (*profile)[2], int count, float tallness, float least, float most)
{
	int number = 0;

	for (int i = 0; i + 1 < count; i++)
	{
		float up = profile[i][0], whole = profile[i + 1][0] - up;

		while (up < profile[i + 1][0] - 0.05f)
		{
			float half = between(profile[i][1], profile[i + 1][1], (up - profile[i][0]) / whole), rest = profile[i + 1][0] - up, step = fminf(fmaxf(2.0f * half * tallness, least), most);
			float from[4][3], to[4][3];
			truss_t own = *how;
			int left = (int)(rest / step + 0.5f);

			step = rest / (float)(left < 1 ? 1 : left);
			outline(how->corners, 0.0f, up, 0.0f, half, from);
			outline(how->corners, 0.0f, up + step, 0.0f, between(profile[i][1], profile[i + 1][1], (up + step - profile[i][0]) / whole), to);
			if (own.lace == LACE_FULL && step < 3.0f)
			{
				own.lace = LACE_X;
			}
			truss(mast, &own, from, to, 1, number++);
			up += step;
		}
	}
}

// A leg's foot: a block of concrete, wider down in the ground
static void footing(mast_t *mast, float x, float z, float wide, float over, float under)
{
	assembly_t *assembly = mast->assembly;
	float top = 0.5f * wide, foot = 0.72f * wide, from = part_chance(assembly) * SHEET_TALL;

	for (int side = 0; side < 5; side++)
	{
		float corners[4][3], normal[3], t[3] = { 0.0f, 1.0f, 0.0f };

		if (side == 4)
		{
			for (int c = 0; c < 4; c++)
			{
				corners[c][0] = x + top * (c == 0 || c == 3 ? -1.0f : 1.0f);
				corners[c][1] = over;
				corners[c][2] = z + top * (c < 2 ? -1.0f : 1.0f);
			}
			t[1] = 0.0f;
			t[2] = 1.0f;
			flat(assembly, (const float (*)[3])corners, (const float[3]){ 0.0f, 1.0f, 0.0f }, t, CONCRETE, 0.0f, from);
			continue;
		}
		{
			float angle = 0.25f * TURN * (float)side, way[2] = { cosf(angle), sinf(angle) }, beside[2] = { -way[1], way[0] };

			for (int c = 0; c < 4; c++)
			{
				float half = c < 2 ? foot : top, aside = c == 0 || c == 3 ? -half : half;

				corners[c][0] = x + way[0] * half + beside[0] * aside;
				corners[c][1] = c < 2 ? -under : over;
				corners[c][2] = z + way[1] * half + beside[1] * aside;
			}
			normal[0] = way[0];
			normal[1] = (foot - top) / (over + under);
			normal[2] = way[1];
			unit(normal);
			flat(assembly, (const float (*)[3])corners, normal, t, CONCRETE, 0.0f, from);
		}
	}
}

static void footings(mast_t *mast, int corners, float half, float wide)
{
	float at[4][3];

	outline(corners, 0.0f, 0.0f, 0.0f, half, at);
	for (int c = 0; c < corners; c++)
	{
		footing(mast, at[c][0], at[c][2], wide, 0.35f, 1.6f);
	}
}

// ---------------------------------------------------------------------------
// Wires

// (they stay to be seen farther than they are thick)
static float wire_radius(const assembly_t *assembly, float radius)
{
	static const float least[PLANKS_LEVELS] = { 0.0f, 0.012f, 0.026f, 0.050f };

	return fmaxf(radius, least[assembly->level]);
}

static void wire(mast_t *mast, const float (*path)[3], int count, float radius, strip_t strip)
{
	assembly_t *assembly = mast->assembly;
	float made[96][4];
	int step = assembly->level < 2 ? 1 : 2, kept = 0;

	if (mast->wall || count < 2)
	{
		return;
	}
	for (int i = 0; i < count && kept < 96; i = i + step < count || i == count - 1 ? i + step : count - 1)
	{
		memcpy(made[kept], path[i], 3 * sizeof(float));
		made[kept++][3] = wire_radius(assembly, radius);
	}
	part_tube(assembly, (const float (*)[4])made, kept, 7, strip_left(strip), strip_widths[strip], part_chance(assembly) * SHEET_TALL, true);
}

// A snapped conductor from its clamp: stiff at first (it springs out so far
// before it hangs), down, along the ground if it gets there. way: the
// line's (x, z)
static void snapped(mast_t *mast, const float from[3], const float way_in[2], float length, float spring, float radius)
{
	assembly_t *assembly = mast->assembly;

	fresh(mast);

	float path[90][3], at[3] = { from[0], from[1], from[2] }, along = 0.0f, turn = 0.35f * part_any(assembly), way[2], curl = 0.5f * part_any(assembly), droop = 0.14f + 0.10f * part_chance(assembly);
	int count = 0;
	float step = fmaxf(length / 80.0f, 0.12f);
	uint32_t seed = hash(assembly->seed, assembly->drawn++, 21u, 7u);

	while (along <= length && count < 90)
	{
		float down = 0.25f * TURN * (1.0f - (1.0f - droop) * expf(-along / spring)), heading;

		// (its last meters remember the drum it came on)
		down -= (along > length - 1.5f ? 0.9f : 0.0f) * curl * (along - length + 1.5f) / 1.5f;
		heading = atan2f(way_in[1], way_in[0]) + turn * along / fmaxf(length, 1.0f) + 0.25f * noise(along * 0.35f, 0.5f, 0.5f, seed);
		memcpy(path[count++], at, sizeof(at));
		if (at[1] <= 0.03f)
		{
			heading += 1.3f * noise(along * 0.45f, 3.5f, 0.5f, seed + 1u);
			down = 0.0f;
		}
		way[0] = cosf(heading);
		way[1] = sinf(heading);
		at[0] += way[0] * cosf(down) * step;
		at[1] = fmaxf(at[1] - sinf(down) * step, 0.02f);
		at[2] += way[1] * cosf(down) * step;
		along += step;
	}
	wire(mast, (const float (*)[3])path, count, radius, WIRE);
	// Its strands apart where it broke
	if (assembly->level < 2 && !mast->wall)
	{
		float ending[3] = { path[count - 1][0] - path[count - 2][0], path[count - 1][1] - path[count - 2][1], path[count - 1][2] - path[count - 2][2] };

		unit(ending);
		for (int k = 0; k < 6; k++)
		{
			float strand[5][3], off[3] = { part_any(assembly), part_any(assembly), part_any(assembly) }, reach = 0.12f + 0.25f * part_chance(assembly);

			for (int p = 0; p < 5; p++)
			{
				float share = (float)p / 4.0f;

				for (int c = 0; c < 3; c++)
				{
					strand[p][c] = path[count - 1][c] + ending[c] * reach * share + off[c] * 0.75f * reach * share * share;
				}
				strand[p][1] = fmaxf(strand[p][1], 0.01f);
			}
			{
				float made[5][4];

				for (int p = 0; p < 5; p++)
				{
					memcpy(made[p], strand[p], sizeof(strand[p]));
					made[p][3] = 0.0035f;
				}
				part_tube(assembly, (const float (*)[4])made, 5, 4, strip_left(WIRE), strip_widths[WIRE], 0.0f, false);
			}
		}
	}
}

// A string of insulators from a place along a way; how many of its discs
// are left (0..1: broken ones are smaller). Where it ends into end_out
static void insulators(mast_t *mast, const float from[3], const float way_in[3], int discs, float broken, float end_out[3])
{
	assembly_t *assembly = mast->assembly;
	const float pitch = 0.146f, radius = 0.135f;
	float way[3] = { way_in[0], way_in[1], way_in[2] }, length = pitch * (float)discs + 0.20f;
	int level = assembly->level;

	unit(way);
	for (int k = 0; k < 3; k++)
	{
		end_out[k] = from[k] + way[k] * (length + 0.12f);
	}
	if (mast->wall)
	{
		return;
	}
	if (level >= 2)
	{
		const float path[2][4] = { { from[0], from[1], from[2], 0.6f * radius }, { end_out[0], end_out[1], end_out[2], 0.6f * radius } };

		part_tube(assembly, path, 2, 5, strip_left(DISCS), strip_widths[DISCS], 0.0f, false);
		return;
	}
	{
		const float path[2][4] = { { from[0], from[1], from[2], 0.016f }, { end_out[0], end_out[1], end_out[2], 0.016f } };

		part_tube(assembly, path, 2, 6, strip_left(RUSTY), strip_widths[RUSTY], 0.0f, true);
	}
	for (int d = 0; d < discs; d++)
	{
		float chance = part_chance(assembly), at[3], own = chance < broken ? 0.38f : 1.0f;
		const float cap[4][2] = { { 0.0f, 0.020f }, { 0.004f, 0.045f }, { 0.060f, 0.048f }, { 0.066f, 0.030f } };
		const float shed[6][2] = { { 0.052f, 0.040f }, { 0.070f, 0.75f * radius * own }, { 0.090f, radius * own }, { 0.100f, 0.98f * radius * own }, { 0.094f, 0.70f * radius * own }, { 0.110f, 0.028f } };
		const float shed_far[3][2] = { { 0.050f, 0.040f }, { 0.092f, radius * own }, { 0.110f, 0.028f } };

		for (int k = 0; k < 3; k++)
		{
			at[k] = from[k] + way[k] * (0.12f + pitch * (float)d);
		}
		if (level == 0)
		{
			part_lathe(assembly, at, way, cap, 4, 9, strip_left(RUSTY), strip_widths[RUSTY], SHEET_METERS, chance);
			part_lathe(assembly, at, way, shed, 6, 14, strip_left(DISCS), strip_widths[DISCS], SHEET_METERS, 2.0f * chance);
		}
		else
		{
			part_lathe(assembly, at, way, shed_far, 3, 12, strip_left(DISCS), strip_widths[DISCS], SHEET_METERS, 2.0f * chance);
		}
	}
}

// What is left at the end of an arm
typedef enum
{
	STRING_WHOLE,                          // both ends of the wire hang from it
	STRING_LONG,                           // ...one down to the ground
	STRING_ALONE,                          // no wire
	STRING_BROKEN,                         // half of it
	STRING_GONE,
} string_t;

static void arm_string(mast_t *mast, const float at_in[3], string_t what, int discs, float radius, int bundle)
{
	assembly_t *assembly = mast->assembly;

	fresh(mast);

	float at[3], end[3], swing = what == STRING_LONG ? 0.22f : 0.05f, way[3] = { swing * part_any(assembly), -1.0f, (what == STRING_LONG ? 0.30f : 0.0f) + swing * part_any(assembly) };

	warped(mast, at_in, at);
	if (what == STRING_GONE)
	{
		return;
	}
	insulators(mast, at, way, what == STRING_BROKEN ? discs * 2 / 5 : discs, what == STRING_BROKEN ? 0.5f : 0.10f, end);
	if (what == STRING_ALONE || what == STRING_BROKEN)
	{
		return;
	}
	for (int w = 0; w < bundle; w++)
	{
		fresh(mast);

		float from[3] = { end[0] + (bundle > 1 ? 0.20f * (w == 0 ? -1.0f : 1.0f) : 0.0f), end[1], end[2] }, forth[2] = { 0.0f, 1.0f }, back[2] = { 0.0f, -1.0f };
		float reach = what == STRING_LONG ? end[1] + 2.0f + 3.0f * part_chance(assembly) : 1.5f + 5.0f * part_chance(assembly), spring = 1.0f + 1.4f * part_chance(assembly);
		float back_reach = 1.0f + 3.5f * part_chance(assembly), back_spring = 0.8f + 1.0f * part_chance(assembly);

		if (assembly->level < 2 && !mast->wall)
		{
			// (its clamp)
			upright_block(assembly, from[0], from[1] + 0.02f, from[2], 0.07f, 0.10f, 0.30f, 0.0f, RUSTY);
		}
		snapped(mast, from, forth, reach, spring, radius);
		snapped(mast, from, back, back_reach, back_spring, radius);
	}
	if (bundle > 1 && assembly->level < 2 && !mast->wall)
	{
		upright_block(assembly, end[0], end[1] + 0.06f, end[2], 0.50f, 0.08f, 0.03f, 0.0f, RUSTY);
	}
}

// ---------------------------------------------------------------------------
// Pylons

// How an arm hangs: over some place out along it, turned down
typedef struct
{
	float from;                            // so far out
	float turn;                            // radians
	float twist;                           // and along the line, so much a meter past it
} hung_t;

static void hung_place(const hung_t *hung, float side, float hinge_y, float at[3])
{
	float out = side * at[0] - hung->from;

	if (hung->turn == 0.0f || out <= 0.0f)
	{
		return;
	}
	{
		float turn = hung->turn * smooth_step(0.0f, 1.2f, out), up = at[1] - hinge_y;

		at[0] = side * (hung->from + out * cosf(turn) - up * sinf(turn) * -1.0f);
		at[1] = hinge_y - out * sinf(turn) + up * cosf(turn);
		at[2] += hung->twist * out;
	}
}

// From the body's side out to a tip: level under, falling over (up: the
// other way about). half: the body's there; high: how tall its root is
static void arm(mast_t *mast, float side, float at_y, float half_low, float half_high, float high, float length, int panels, const hung_t *hung)
{
	const truss_t how = { .corners = 4, .lace = LACE_ZIGZAG, .chord = 0.085f, .brace = 0.055f };
	float before[4][3] = { { side * half_low, at_y, half_low }, { side * half_low, at_y, -half_low }, { side * half_high, at_y + high, -half_high }, { side * half_high, at_y + high, half_high } };
	float root[4][3], tip[4][3] = { { side * length, at_y, 0.10f }, { side * length, at_y, -0.10f }, { side * length, at_y + 0.12f, -0.08f }, { side * length, at_y + 0.12f, 0.08f } };

	memcpy(root, before, sizeof(root));
	for (int p = 1; p <= panels; p++)
	{
		float now[4][3];

		for (int c = 0; c < 4; c++)
		{
			between3(root[c], tip[c], (float)p / (float)panels, now[c]);
			hung_place(hung, side, at_y, now[c]);
		}
		truss(mast, &how, (const float (*)[3])before, (const float (*)[3])now, 1, p);
		memcpy(before, now, sizeof(before));
	}
	// (the plate its string hangs from)
	{
		float at[3] = { side * (length - 0.05f), at_y - 0.02f, 0.0f };

		hung_place(hung, side, at_y, at);
		plate(mast, at, (const float[3]){ 0.0f, 0.0f, 1.0f }, 0.24f, 0.32f);
	}
}

static void sign_on(mast_t *mast, float half, float high, float turned)
{
	assembly_t *assembly = mast->assembly;
	const float at[3] = { 0.12f, high, half + 0.05f };

	if (assembly->level >= 2 || mast->wall)
	{
		return;
	}
	for (int side = -1; side <= 1; side += 2)
	{
		float corners[4][3], normal[3] = { 0.0f, 0.0f, (float)side }, up[3] = { -sinf(turned), cosf(turned), 0.0f }, across[3] = { cosf(turned), sinf(turned), 0.0f };

		for (int c = 0; c < 4; c++)
		{
			for (int k = 0; k < 3; k++)
			{
				corners[c][k] = at[k] + across[k] * 0.21f * (c == 0 || c == 3 ? -1.0f : 1.0f) + up[k] * 0.29f * (c < 2 ? -1.0f : 1.0f) + normal[k] * 0.003f;
			}
		}
		if (side < 0)
		{
			flat(assembly, (const float (*)[3])corners, normal, up, RUSTY, 0.0f, 0.0f);
		}
		else
		{
			// (one of the sheet's ten, whole)
			float places[4][2];
			const float tangent[3] = { -across[0], -across[1], 0.0f };

			for (int c = 0; c < 4; c++)
			{
				places[c][0] = strip_left(SIGN) + strip_widths[SIGN] * (c == 0 || c == 3 ? 0.98f : 0.02f);
				places[c][1] = SHEET_TALL * (c < 2 ? 0.301f : 0.399f);
			}
			part_face(assembly, (const float (*)[3])corners, normal, tangent, (const float (*)[2])places);
		}
	}
}

static const truss_t pylon_body = { .corners = 4, .lace = LACE_FULL, .level_bars = true, .chord = 0.17f, .brace = 0.095f, .small = 0.055f, .plate = 0.24f };
static const truss_t pylon_top = { .corners = 4, .lace = LACE_X, .level_bars = true, .chord = 0.12f, .brace = 0.065f, .small = 0.045f, .plate = 0.16f };
static const hung_t hangs_right = { 0.0f, 0.0f, 0.0f };

// The peak the lightning's wire was on, a rest of it down the side
static void peak(mast_t *mast, float from, float half, float to)
{
	assembly_t *assembly = mast->assembly;
	float low[4][3], high[4][3], at[3] = { 0.0f, to, 0.0f }, there[3];

	outline(4, 0.0f, from, 0.0f, half, low);
	outline(4, 0.0f, to, 0.0f, 0.06f, high);
	truss(mast, &pylon_top, (const float (*)[3])low, (const float (*)[3])high, 3, 0);
	fresh(mast);
	warped(mast, at, there);
	snapped(mast, there, (const float[2]){ 0.45f, 0.9f }, 6.0f + 6.0f * part_chance(assembly), 0.7f, 0.0065f);
}

static void make_danube(mast_t *mast)
{
	static const float legs[2][2] = { { 0.0f, 3.1f }, { 26.5f, 0.86f } }, top[3][2] = { { 26.5f, 0.86f }, { 34.0f, 0.70f }, { 38.8f, 0.55f } };
	const hung_t fallen = { 2.4f, 0.95f, 0.10f };

	mast->missing = 0.055f;
	mast->bent = 0.06f;
	mast->warp.lean[0] = 0.006f;
	mast->warp.lean[1] = -0.004f;
	body(mast, &pylon_body, legs, 2, 0.95f, 2.0f, 6.5f);
	body(mast, &pylon_top, top, 3, 0.95f, 1.2f, 2.4f);
	arm(mast, 1.0f, 26.6f, 0.86f, 0.82f, 1.55f, 9.6f, 7, &hangs_right);
	arm(mast, -1.0f, 26.6f, 0.86f, 0.82f, 1.55f, 9.6f, 7, &hangs_right);
	arm(mast, 1.0f, 34.0f, 0.70f, 0.66f, 1.25f, 6.0f, 5, &fallen);
	arm(mast, -1.0f, 34.0f, 0.70f, 0.66f, 1.25f, 6.0f, 5, &hangs_right);
	peak(mast, 38.8f, 0.55f, 43.8f);
	footings(mast, 4, 3.1f, 0.95f);
	sign_on(mast, 2.72f, 3.3f, 0.35f);
	arm_string(mast, (const float[3]){ 9.5f, 26.45f, 0.0f }, STRING_WHOLE, 14, 0.0145f, 1);
	arm_string(mast, (const float[3]){ 5.4f, 26.5f, 0.0f }, STRING_GONE, 14, 0.0145f, 1);
	arm_string(mast, (const float[3]){ -9.5f, 26.45f, 0.0f }, STRING_LONG, 14, 0.0145f, 1);
	arm_string(mast, (const float[3]){ -5.4f, 26.5f, 0.0f }, STRING_WHOLE, 14, 0.0145f, 1);
	arm_string(mast, (const float[3]){ -5.9f, 33.85f, 0.0f }, STRING_BROKEN, 14, 0.0145f, 1);
	{
		float at[3] = { 5.9f, 33.95f, 0.0f };

		hung_place(&fallen, 1.0f, 34.0f, at);
		arm_string(mast, at, STRING_ALONE, 14, 0.0145f, 1);
	}
}

static void make_bent(mast_t *mast)
{
	static const float legs[2][2] = { { 0.0f, 2.6f }, { 20.0f, 0.95f } }, top[2][2] = { { 20.0f, 0.95f }, { 36.0f, 0.52f } };

	mast->missing = 0.07f;
	mast->bent = 0.10f;
	mast->warp = (warp_t){ .bend_from = 25.6f, .bend_over = 2.6f, .bend = 0.98f, .bend_way = { 0.42f, 0.9075f }, .lean = { 0.004f, 0.010f } };
	body(mast, &pylon_body, legs, 2, 0.95f, 2.0f, 6.0f);
	body(mast, &pylon_top, top, 2, 0.95f, 1.1f, 2.4f);
	arm(mast, 1.0f, 20.0f, 0.95f, 0.91f, 1.35f, 5.4f, 5, &hangs_right);
	arm(mast, -1.0f, 20.0f, 0.95f, 0.91f, 1.35f, 5.4f, 5, &hangs_right);
	arm(mast, 1.0f, 28.4f, 0.72f, 0.69f, 1.25f, 6.6f, 6, &hangs_right);
	arm(mast, -1.0f, 28.4f, 0.72f, 0.69f, 1.25f, 6.6f, 6, &(const hung_t){ 3.0f, 0.70f, -0.08f });
	arm(mast, 1.0f, 33.6f, 0.58f, 0.55f, 1.10f, 4.6f, 4, &hangs_right);
	arm(mast, -1.0f, 33.6f, 0.58f, 0.55f, 1.10f, 4.6f, 4, &hangs_right);
	peak(mast, 36.0f, 0.52f, 39.6f);
	footings(mast, 4, 2.6f, 0.90f);
	sign_on(mast, 2.31f, 3.4f, -0.12f);
	arm_string(mast, (const float[3]){ 5.3f, 19.85f, 0.0f }, STRING_LONG, 9, 0.011f, 1);
	arm_string(mast, (const float[3]){ -5.3f, 19.85f, 0.0f }, STRING_WHOLE, 9, 0.011f, 1);
	arm_string(mast, (const float[3]){ 6.5f, 28.25f, 0.0f }, STRING_WHOLE, 9, 0.011f, 1);
	arm_string(mast, (const float[3]){ 4.5f, 33.45f, 0.0f }, STRING_BROKEN, 9, 0.011f, 1);
	arm_string(mast, (const float[3]){ -4.5f, 33.45f, 0.0f }, STRING_LONG, 9, 0.011f, 1);
}

static void make_portal(mast_t *mast)
{
	static const float legs[2][2] = { { 0.0f, 2.7f }, { 17.0f, 1.0f } };
	const truss_t side_how = { .corners = 4, .lace = LACE_X, .level_bars = true, .chord = 0.13f, .brace = 0.070f, .small = 0.050f, .plate = 0.17f };
	const truss_t bridge_how = { .corners = 4, .lace = LACE_X, .level_bars = true, .chord = 0.11f, .brace = 0.060f, .small = 0.045f, .plate = 0.15f };
	const truss_t end_how = { .corners = 4, .lace = LACE_ZIGZAG, .chord = 0.095f, .brace = 0.055f };

	mast->missing = 0.065f;
	mast->bent = 0.07f;
	mast->warp.lean[1] = 0.008f;
	body(mast, &pylon_body, legs, 2, 0.95f, 2.0f, 6.0f);
	for (int s = -1; s <= 1; s += 2)
	{
		float side = (float)s;
		const float foot[4][3] = { { side * 1.0f, 17.0f, 1.0f }, { side * 1.0f, 17.0f, -1.0f }, { 0.0f, 17.0f, -1.0f }, { 0.0f, 17.0f, 1.0f } };
		const float knee[4][3] = { { side * 5.9f, 24.5f, 0.80f }, { side * 5.9f, 24.5f, -0.80f }, { side * 4.7f, 25.1f, -0.80f }, { side * 4.7f, 25.1f, 0.80f } };
		const float shoulder[4][3] = { { side * 6.3f, 29.6f, 0.75f }, { side * 6.3f, 29.6f, -0.75f }, { side * 5.0f, 29.6f, -0.75f }, { side * 5.0f, 29.6f, 0.75f } };
		const float root[4][3] = { { side * 6.3f, 29.6f, 0.75f }, { side * 6.3f, 29.6f, -0.75f }, { side * 6.3f, 31.2f, -0.75f }, { side * 6.3f, 31.2f, 0.75f } };
		const float tip[4][3] = { { side * 12.2f, 30.6f, 0.12f }, { side * 12.2f, 30.6f, -0.12f }, { side * 12.2f, 30.75f, -0.10f }, { side * 12.2f, 30.75f, 0.10f } };
		const float horn_foot[4][3] = { { side * 7.1f, 31.0f, 0.60f }, { side * 7.1f, 31.0f, -0.60f }, { side * 5.7f, 31.2f, -0.70f }, { side * 5.7f, 31.2f, 0.70f } };
		const float horn_tip[4][3] = { { side * 8.1f, 36.6f, 0.05f }, { side * 8.1f, 36.6f, -0.05f }, { side * 8.0f, 36.6f, -0.05f }, { side * 8.0f, 36.6f, 0.05f } };
		float at[3] = { side * 8.05f, 36.6f, 0.0f }, there[3];

		truss(mast, &side_how, foot, knee, 5, 0);
		truss(mast, &side_how, knee, shoulder, 3, 0);
		truss(mast, &end_how, root, tip, 5, 0);
		// (one of the two horns is gone but for its foot)
		if (s > 0)
		{
			truss(mast, &end_how, horn_foot, horn_tip, 5, 0);
			warped(mast, at, there);
			snapped(mast, there, (const float[2]){ 0.3f, -0.95f }, 9.0f, 0.8f, 0.0065f);
		}
		else
		{
			float half_way[4][3];

			for (int c = 0; c < 4; c++)
			{
				between3(horn_foot[c], horn_tip[c], 0.4f, half_way[c]);
			}
			truss(mast, &end_how, horn_foot, (const float (*)[3])half_way, 2, 0);
		}
	}
	{
		const float left[4][3] = { { -6.3f, 29.6f, 0.75f }, { -6.3f, 29.6f, -0.75f }, { -6.3f, 31.2f, -0.75f }, { -6.3f, 31.2f, 0.75f } };
		const float right[4][3] = { { 6.3f, 29.6f, 0.75f }, { 6.3f, 29.6f, -0.75f }, { 6.3f, 31.2f, -0.75f }, { 6.3f, 31.2f, 0.75f } };

		truss(mast, &bridge_how, left, right, 8, 0);
	}
	footings(mast, 4, 2.7f, 1.0f);
	sign_on(mast, 2.36f, 3.4f, 0.05f);
	arm_string(mast, (const float[3]){ 0.0f, 29.5f, 0.0f }, STRING_LONG, 21, 0.0145f, 2);
	arm_string(mast, (const float[3]){ 12.0f, 30.5f, 0.0f }, STRING_WHOLE, 21, 0.0145f, 2);
	arm_string(mast, (const float[3]){ -12.0f, 30.5f, 0.0f }, STRING_BROKEN, 21, 0.0145f, 2);
}

// ---------------------------------------------------------------------------
// Towers

static void pipe(mast_t *mast, float ax, float ay, float az, float bx, float by, float bz, float radius, int sides, strip_t strip)
{
	float a[3], b[3], path[2][4];

	warped(mast, (const float[3]){ ax, ay, az }, a);
	warped(mast, (const float[3]){ bx, by, bz }, b);
	for (int k = 0; k < 3; k++)
	{
		path[0][k] = a[k];
		path[1][k] = b[k];
	}
	path[0][3] = path[1][3] = mast->wall ? radius : fmaxf(radius, 0.6f * wire_radius(mast->assembly, 0.0f));
	part_tube(mast->assembly, (const float (*)[4])path, 2, sides, strip_left(strip), strip_widths[strip], part_chance(mast->assembly) * SHEET_TALL, true);
}

// A cable hanging between two places, or from one alone (sag 0: straight)
static void slack(mast_t *mast, const float a[3], const float b[3], float sag, float radius)
{
	float path[17][3];

	for (int i = 0; i < 17; i++)
	{
		float share = (float)i / 16.0f;

		between3(a, b, share, path[i]);
		path[i][1] -= 4.0f * sag * share * (1.0f - share);
	}
	wire(mast, (const float (*)[3])path, 17, radius, CABLE);
}

typedef enum
{
	PANEL_UP,
	PANEL_TILTED,                          // one of its clamps has let go
	PANEL_HANGING,                         // by its cable
	PANEL_GONE,
} panel_t;

// A sector antenna on its pipe, looking along angle (0: +z), off the middle
static void sector(mast_t *mast, float angle, float off, float aside, float high, float tall, panel_t what)
{
	assembly_t *assembly = mast->assembly;

	fresh(mast);

	float way[2] = { sinf(angle), cosf(angle) }, beside[2] = { way[1], -way[0] }, x = way[0] * off + beside[0] * aside, z = way[1] * off + beside[1] * aside;
	float at[3], axes[3][3], half[3] = { 0.15f, 0.5f * tall, 0.055f }, lean = 0.05f, roll = 0.0f, place[3] = { x + 0.16f * way[0], high, z + 0.16f * way[1] };

	pipe(mast, x, high - 0.55f * tall, z, x, high + 0.62f * tall, z, 0.034f, 7, RUSTY);
	if (what == PANEL_GONE)
	{
		return;
	}
	if (what == PANEL_TILTED)
	{
		roll = 0.42f * (part_chance(assembly) < 0.5f ? -1.0f : 1.0f);
		place[1] -= 0.10f;
	}
	if (what == PANEL_HANGING)
	{
		lean = 2.75f;
		roll = 0.25f;
		place[0] += 0.22f * way[0];
		place[1] -= 0.95f * tall;
		place[2] += 0.22f * way[1];
	}
	warped(mast, place, at);
	{
		const float out[3] = { way[0], 0.0f, way[1] }, across[3] = { beside[0], 0.0f, beside[1] }, up[3] = { 0.0f, 1.0f, 0.0f };

		for (int k = 0; k < 3; k++)
		{
			float leaned = up[k] * cosf(lean) + out[k] * sinf(lean);

			axes[2][k] = out[k] * cosf(lean) - up[k] * sinf(lean);
			axes[1][k] = leaned * cosf(roll) + across[k] * sinf(roll);
			axes[0][k] = across[k] * cosf(roll) - leaned * sinf(roll);
		}
	}
	block(assembly, at, (const float (*)[3])axes, half, PLASTIC);
	if (assembly->level < 2 && !mast->wall)
	{
		float foot[3], back[3] = { x, high - 0.7f * tall, z }, there[3];

		for (int k = 0; k < 3; k++)
		{
			foot[k] = at[k] - axes[1][k] * half[1];
		}
		if (what != PANEL_HANGING)
		{
			for (int end = -1; end <= 1; end += 2)
			{
				upright_block(assembly, x + 0.07f * way[0], high + 0.38f * tall * (float)end, z + 0.07f * way[1], 0.12f, 0.06f, 0.14f, angle, RUSTY);
			}
		}
		else
		{
			back[1] = high + 0.2f * tall;
		}
		warped(mast, back, there);
		slack(mast, foot, there, what == PANEL_HANGING ? 0.05f : 0.22f, 0.011f);
	}
}

typedef enum
{
	DISH_COVERED,                          // a drum with its cover
	DISH_OPEN,                             // the cover gone: its bowl and horn
	DISH_FALLEN,                           // turned down on its last bolt
} dish_t;

static void dish(mast_t *mast, float angle, float off, float high, float radius, dish_t what)
{
	assembly_t *assembly = mast->assembly;
	float down = what == DISH_FALLEN ? 1.05f : 0.03f, way[3] = { sinf(angle) * cosf(down), -sinf(down), cosf(angle) * cosf(down) }, at[3];
	const float place[3] = { sinf(angle) * off, high - (what == DISH_FALLEN ? 0.35f * radius : 0.0f), cosf(angle) * off };
	const float covered[7][2] = { { -0.42f * radius, 0.002f }, { -0.40f * radius, 0.30f * radius }, { -0.12f * radius, 0.97f * radius }, { -0.10f * radius, radius }, { 0.42f * radius, radius }, { 0.43f * radius, 0.97f * radius }, { 0.47f * radius, 0.002f } };
	const float open[9][2] = { { -0.42f * radius, 0.002f }, { -0.40f * radius, 0.30f * radius }, { -0.12f * radius, 0.97f * radius }, { -0.02f * radius, radius }, { 0.02f * radius, 0.98f * radius }, { -0.10f * radius, 0.80f * radius }, { -0.25f * radius, 0.50f * radius }, { -0.33f * radius, 0.22f * radius }, { -0.35f * radius, 0.002f } };

	warped(mast, place, at);
	if (what == DISH_COVERED)
	{
		part_lathe(assembly, at, way, covered, 7, 26, strip_left(PLASTIC), strip_widths[PLASTIC], SHEET_METERS, 0.3f * high);
	}
	else
	{
		part_lathe(assembly, at, way, open, 9, 26, strip_left(PLASTIC), strip_widths[PLASTIC], SHEET_METERS, 0.3f * high);
		if (assembly->level < 2)
		{
			float from[3], to[3];

			for (int k = 0; k < 3; k++)
			{
				from[k] = at[k] - 0.34f * radius * way[k];
				to[k] = at[k] + 0.25f * radius * way[k];
			}
			{
				const float path[2][4] = { { from[0], from[1], from[2], 0.03f }, { to[0], to[1], to[2], 0.045f } };

				part_tube(assembly, path, 2, 8, strip_left(RUSTY), strip_widths[RUSTY], 0.0f, true);
			}
		}
	}
	// Its mount
	pipe(mast, sinf(angle) * (off - 0.62f * radius), high - 0.8f * radius, cosf(angle) * (off - 0.62f * radius), sinf(angle) * (off - 0.62f * radius), high + 0.8f * radius, cosf(angle) * (off - 0.62f * radius), 0.045f, 8, RUSTY);
	if (assembly->level < 3)
	{
		for (int end = -1; end <= 1; end += 2)
		{
			float y = high + 0.55f * radius * (float)end;

			pipe(mast, sinf(angle) * (off - 0.62f * radius), y, cosf(angle) * (off - 0.62f * radius), 0.35f * sinf(angle) * off, y, 0.35f * cosf(angle) * off, 0.030f, 7, RUSTY);
		}
	}
}

// A floor of grating round the mast, its rail, some of it gone or bent
static void platform(mast_t *mast, int corners, float high, float inner, float outer)
{
	assembly_t *assembly = mast->assembly;
	float in[4][3], out[4][3];
	int number = 0;

	outline(corners, 0.0f, high, 0.0f, inner, in);
	outline(corners, 0.0f, high, 0.0f, outer, out);
	for (int f = 0; f < corners; f++)
	{
		int g = (f + 1) % corners, boards = 3;

		for (int b = 0; b < boards; b++)
		{
			float a = (float)b / (float)boards, c = (float)(b + 1) / (float)boards - 0.012f, corner[4][3], top[4][3];
			bool gone = random_of(assembly->seed + 400u, (uint32_t)(number * 7 + (int)high)) < 0.10f;

			number++;
			if (gone)
			{
				continue;
			}
			between3(in[f], in[g], a, corner[0]);
			between3(in[f], in[g], c, corner[1]);
			between3(out[f], out[g], c, corner[2]);
			between3(out[f], out[g], a, corner[3]);
			for (int side = 0; side < 2; side++)
			{
				float normal[3] = { 0.0f, side == 0 ? 1.0f : -1.0f, 0.0f }, along[3] = { out[g][0] - out[f][0], 0.0f, out[g][2] - out[f][2] };

				unit(along);
				for (int q = 0; q < 4; q++)
				{
					float place[3] = { corner[q][0], corner[q][1] - (side == 0 ? 0.0f : 0.04f), corner[q][2] };

					warped(mast, place, top[q]);
				}
				flat(assembly, (const float (*)[3])top, normal, along, RUSTY, 0.0f, 0.4f * (float)number);
			}
		}
		// Its frame, its posts, its rails
		{
			float outward[3] = { 0.5f * (out[f][0] + out[g][0]), 0.0f, 0.5f * (out[f][2] + out[g][2]) }, sag = random_of(assembly->seed + 401u, (uint32_t)(f + (int)high)) < 0.35f ? 0.45f : 0.0f;

			unit(outward);
			bar(mast, out[f], out[g], outward, 1.0f, 0.09f, LEG);
			for (int r = 0; r < 2 && assembly->level < 3; r++)
			{
				float y = high + 0.55f * (float)(r + 1), middle[3];

				between3(out[f], out[g], 0.5f, middle);
				pipe(mast, out[f][0], y, out[f][2], middle[0] + outward[0] * sag, y - 0.8f * sag, middle[2] + outward[2] * sag, 0.021f, 6, RUSTY);
				pipe(mast, middle[0] + outward[0] * sag, y - 0.8f * sag, middle[2] + outward[2] * sag, out[g][0], y, out[g][2], 0.021f, 6, RUSTY);
			}
			pipe(mast, out[f][0], high - 0.05f, out[f][2], out[f][0], high + 1.12f, out[f][2], 0.025f, 6, RUSTY);
			// (held from under)
			bar(mast, out[f], (const float[3]){ in[f][0], high - (outer - inner), in[f][2] }, outward, 1.0f, 0.06f, BRACE);
			bar(mast, out[f], in[f], outward, 1.0f, 0.06f, BRACE);
		}
	}
}

// Up one side, inside: its rungs near ones alone
static void ladder(mast_t *mast, float from, float to, float (*half_at)(float))
{
	assembly_t *assembly = mast->assembly;
	float step = 3.0f;

	if (mast->wall)
	{
		return;
	}
	for (float y = from; y < to - 0.1f; y += step)
	{
		float next = fminf(y + step, to), z = -half_at(y) + 0.20f, z_next = -half_at(next) + 0.20f;

		for (int side = -1; side <= 1 && assembly->level < 3; side += 2)
		{
			pipe(mast, 0.21f * (float)side, y, z, 0.21f * (float)side, next, z_next, 0.022f, 6, RUSTY);
		}
		for (int r = 0; r < 10 && assembly->level < 2; r++)
		{
			float share = ((float)r + 0.5f) / 10.0f, chance = random_of(assembly->seed + 500u, (uint32_t)(y * 10.0f) + (uint32_t)r), at_y = between(y, next, share), at_z = between(z, z_next, share);

			if (at_y < to && chance > 0.05f)
			{
				pipe(mast, -0.21f, at_y, at_z, 0.21f, at_y - (chance < 0.10f ? 0.10f : 0.0f), at_z, 0.012f, assembly->level == 0 ? 6 : 4, RUSTY);
			}
		}
	}
}

// The antennas' cables beside the ladder, down to somewhere; some let go of
// it and hang in a bow
static void feeders(mast_t *mast, int count, float from, float to, float (*half_at)(float))
{
	assembly_t *assembly = mast->assembly;

	fresh(mast);
	for (int c = 0; c < count; c++)
	{
		float path[60][3], x = 0.32f + 0.055f * (float)c, foot = from + (part_chance(assembly) < 0.4f ? (to - from) * 0.5f * part_chance(assembly) : 0.0f), loose = from + (to - from) * (0.15f + 0.6f * part_chance(assembly)), much = part_chance(assembly) < 0.45f ? 0.4f + 0.7f * part_chance(assembly) : 0.0f, aside = part_any(assembly);
		int points = 60;

		for (int i = 0; i < points; i++)
		{
			float y = between(foot, to, (float)i / (float)(points - 1)), bow = much * expf(-powf((y - loose) / 3.0f, 2.0f)), place[3] = { x + bow * aside, y, -half_at(y) + 0.16f + bow };

			if (i == 0 && foot > from + 0.5f)
			{
				place[0] += 0.25f * aside;
				place[2] += 0.30f;
			}
			warped(mast, place, path[i]);
		}
		wire(mast, (const float (*)[3])path, points, 0.021f, CABLE);
	}
}

static void lamp(mast_t *mast, float x, float high, float z)
{
	assembly_t *assembly = mast->assembly;
	const float place[3] = { x, high, z }, up[3] = { 0.0f, 1.0f, 0.0f };
	const float profile[5][2] = { { 0.0f, 0.07f }, { 0.05f, 0.09f }, { 0.20f, 0.09f }, { 0.27f, 0.06f }, { 0.30f, 0.002f } };
	float at[3];

	if (assembly->level >= 3 || mast->wall)
	{
		return;
	}
	warped(mast, place, at);
	part_lathe(assembly, at, up, profile, 5, 12, strip_left(RED), strip_widths[RED], SHEET_METERS, 0.4f);
}

// What is left of the hut's cabinets at the foot, one door open
static void cabinet(mast_t *mast, float x, float z, float about, bool open)
{
	assembly_t *assembly = mast->assembly;
	float way[2] = { sinf(about), cosf(about) }, beside[2] = { way[1], -way[0] };

	upright_block(assembly, x, -0.55f, z, 1.25f, 1.36f, 1.05f, about, CONCRETE);
	if (!open)
	{
		upright_block(assembly, x, 0.98f, z, 0.85f, 1.70f, 0.70f, about, PLASTIC);
	}
	else
	{
		// (a shell: back, sides, top and foot, shelves; its door swung wide)
		upright_block(assembly, x - 0.33f * way[0], 0.98f, z - 0.33f * way[1], 0.85f, 1.70f, 0.03f, about, PLASTIC);
		upright_block(assembly, x + 0.41f * beside[0], 0.98f, z + 0.41f * beside[1], 0.03f, 1.70f, 0.70f, about, PLASTIC);
		upright_block(assembly, x - 0.41f * beside[0], 0.98f, z - 0.41f * beside[1], 0.03f, 1.70f, 0.70f, about, PLASTIC);
		upright_block(assembly, x, 1.815f, z, 0.88f, 0.03f, 0.73f, about, PLASTIC);
		upright_block(assembly, x, 0.145f, z, 0.85f, 0.03f, 0.70f, about, PLASTIC);
		if (assembly->level < 2)
		{
			upright_block(assembly, x - 0.06f * way[0], 0.75f, z - 0.06f * way[1], 0.78f, 0.24f, 0.45f, about, RUSTY);
			upright_block(assembly, x, 1.22f, z, 0.78f, 0.02f, 0.55f, about, RUSTY);
		}
		upright_block(assembly, x + 0.62f * way[0] + 0.55f * beside[0], 0.96f, z + 0.62f * way[1] + 0.55f * beside[1], 0.03f, 1.66f, 0.78f, about + 0.55f, PLASTIC);
	}
	if (assembly->level < 2)
	{
		upright_block(assembly, x, 1.86f, z, 0.95f, 0.05f, 0.80f, about, RUSTY);
	}
}

static float lattice_half(float y)
{
	return y < 46.0f ? between(3.3f, 0.85f, y / 46.0f) : between(0.85f, 0.75f, (y - 46.0f) / 13.0f);
}

static void make_lattice_tower(mast_t *mast)
{
	static const float legs[2][2] = { { 0.0f, 3.3f }, { 46.0f, 0.85f } }, top[2][2] = { { 46.0f, 0.85f }, { 59.0f, 0.75f } };

	mast->painted = true;
	mast->band = 59.0f / 7.0f;
	mast->missing = 0.03f;
	mast->bent = 0.04f;
	mast->warp.lean[0] = -0.005f;
	body(mast, &(const truss_t){ .corners = 4, .lace = LACE_FULL, .level_bars = true, .chord = 0.18f, .brace = 0.095f, .small = 0.055f, .plate = 0.24f }, legs, 2, 0.95f, 1.9f, 6.2f);
	body(mast, &pylon_top, top, 2, 1.0f, 1.2f, 2.0f);
	mast->painted = false;
	footings(mast, 4, 3.3f, 1.05f);
	platform(mast, 4, 33.0f, lattice_half(33.0f) + 0.04f, 2.55f);
	platform(mast, 4, 46.0f, 0.89f, 1.95f);
	platform(mast, 4, 58.9f, 0.30f, 1.75f);
	ladder(mast, 0.4f, 58.8f, lattice_half);
	feeders(mast, 6, 1.0f, 57.5f, lattice_half);
	{
		static const panel_t left[9] = { PANEL_UP, PANEL_GONE, PANEL_TILTED, PANEL_UP, PANEL_UP, PANEL_HANGING, PANEL_GONE, PANEL_UP, PANEL_GONE };

		for (int k = 0; k < 9; k++)
		{
			sector(mast, TURN * (float)(k / 3) / 3.0f + 0.35f, 1.70f, 0.75f * (float)(k % 3 - 1), 60.35f, k % 3 == 1 ? 2.5f : 1.9f, left[k]);
		}
		for (int k = 0; k < 3; k++)
		{
			sector(mast, TURN * (float)k / 3.0f + 1.0f, 1.95f, 0.0f, 47.4f, 1.6f, k == 1 ? PANEL_TILTED : (k == 2 ? PANEL_GONE : PANEL_UP));
		}
	}
	dish(mast, 0.2f, 1.75f, 51.5f, 0.62f, DISH_COVERED);
	dish(mast, 2.0f, 1.60f, 54.5f, 0.45f, DISH_COVERED);
	dish(mast, 3.6f, 1.95f, 49.3f, 0.92f, DISH_OPEN);
	dish(mast, 5.0f, 1.85f, 44.0f, 0.62f, DISH_FALLEN);
	dish(mast, 1.3f, 2.70f, 35.0f, 1.25f, DISH_OPEN);
	pipe(mast, 0.0f, 58.5f, 0.0f, 0.10f, 64.6f, 0.05f, 0.030f, 7, RUSTY);
	lamp(mast, 1.65f, 60.05f, 1.65f);
	cabinet(mast, 1.2f, 0.4f, 0.0f, true);
	cabinet(mast, -0.7f, 0.5f, 0.0f, false);
}

static float guyed_half(float y)
{
	(void)y;
	return 0.36f;
}

static void make_guyed_tower(mast_t *mast)
{
	static const float all[2][2] = { { 0.55f, 0.36f }, { 88.0f, 0.36f } };
	const truss_t how = { .corners = 3, .lace = LACE_ZIGZAG, .tube = true, .level_bars = true, .chord = 0.085f, .brace = 0.040f };
	static const float held[4] = { 20.0f, 41.0f, 62.0f, 82.0f };
	assembly_t *assembly = mast->assembly;

	mast->painted = true;
	mast->band = 88.6f / 9.0f;
	mast->missing = 0.02f;
	mast->bent = 0.03f;
	mast->warp.bow = 0.42f;
	mast->warp.bow_high = 88.0f;
	body(mast, &how, all, 2, 1.55f, 1.1f, 1.2f);
	mast->painted = false;
	footing(mast, 0.0f, 0.0f, 1.5f, 0.55f, 1.6f);
	for (int d = 0; d < 3; d++)
	{
		float angle = TURN * ((float)d + 0.5f) / 3.0f, way[2] = { cosf(angle), sinf(angle) };

		for (int a = 0; a < 2; a++)
		{
			float off = a == 0 ? 22.0f : 37.0f;

			footing(mast, way[0] * off, way[1] * off, 1.3f, 0.55f, 3.2f);
			for (int g = 0; g < 2; g++)
			{
				int which = a * 2 + g;
				float place[3] = { way[0] * 0.40f, held[which], way[1] * 0.40f }, from[3], to[3] = { way[0] * off, 0.50f, way[1] * off };

				warped(mast, place, from);
				if (d == 1 && which == 2)
				{
					// (snapped: down the mast's side, and a coil by its anchor)
					float path[60][3], at[3] = { from[0], from[1], from[2] };

					snapped(mast, from, way, 33.0f, 1.0f, 0.011f);
					for (int i = 0; i < 60; i++)
					{
						float along = (float)i * 0.16f, turn = 0.55f * along + angle + 1.0f, wide = 1.0f * expf(-along * 0.06f);

						memcpy(path[i], i == 0 ? to : at, sizeof(at));
						at[0] = to[0] - way[0] * fminf(along, 1.8f) + wide * (cosf(turn) - cosf(angle + 1.0f));
						at[1] = fmaxf(0.50f - 0.55f * along, 0.02f + 0.02f * (float)(i % 7));
						at[2] = to[2] - way[1] * fminf(along, 1.8f) + wide * (sinf(turn) - sinf(angle + 1.0f));
					}
					wire(mast, (const float (*)[3])path, 60, 0.011f, WIRE);
					continue;
				}
				{
					float path[17][3], sag = 0.012f * sqrtf(off * off + held[which] * held[which]) * (d == 2 && which == 1 ? 6.0f : 1.0f);

					for (int i = 0; i < 17; i++)
					{
						float share = (float)i / 16.0f;

						between3(from, to, share, path[i]);
						path[i][1] -= 4.0f * sag * share * (1.0f - share);
					}
					wire(mast, (const float (*)[3])path, 17, 0.011f, WIRE);
				}
				if (assembly->level < 2 && !mast->wall)
				{
					// (its tightener)
					float turnbuckle[2][4];

					for (int e = 0; e < 2; e++)
					{
						between3(to, from, e == 0 ? 0.002f : 0.022f, turnbuckle[e]);
						turnbuckle[e][3] = 0.035f;
					}
					part_tube(assembly, (const float (*)[4])turnbuckle, 2, 7, strip_left(RUSTY), strip_widths[RUSTY], 0.0f, true);
				}
			}
		}
	}
	for (int g = 0; g < 4; g++)
	{
		platform(mast, 3, held[g] - 0.15f, 0.38f, 0.46f + (g == 3 ? 0.75f : 0.06f));
	}
	ladder(mast, 0.7f, 87.5f, guyed_half);
	feeders(mast, 4, 1.2f, 85.5f, guyed_half);
	for (int k = 0; k < 6; k++)
	{
		static const panel_t left[6] = { PANEL_UP, PANEL_HANGING, PANEL_UP, PANEL_GONE, PANEL_TILTED, PANEL_GONE };

		float angle = TURN * (float)(k / 2) / 3.0f + 0.6f, aside = 0.40f * (k % 2 == 0 ? -1.0f : 1.0f);

		sector(mast, angle, 1.05f, aside, 84.6f, 2.0f, left[k]);
		// (the arms that hold its pipe)
		for (int end = -1; end <= 1; end += 2)
		{
			float y = 84.6f + 0.75f * (float)end;

			pipe(mast, 1.05f * sinf(angle) + aside * cosf(angle), y, 1.05f * cosf(angle) - aside * sinf(angle), 0.30f * sinf(angle) + 0.4f * aside * cosf(angle), y, 0.30f * cosf(angle) - 0.4f * aside * sinf(angle), 0.028f, 7, RUSTY);
		}
	}
	dish(mast, 0.9f, 1.05f, 72.0f, 0.62f, DISH_COVERED);
	dish(mast, 3.4f, 0.95f, 68.5f, 0.45f, DISH_FALLEN);
	dish(mast, 5.2f, 1.25f, 55.0f, 0.92f, DISH_OPEN);
	pipe(mast, 0.0f, 87.6f, 0.0f, 0.0f, 92.2f, 0.0f, 0.036f, 7, RUSTY);
	lamp(mast, 0.0f, 88.05f, 0.30f);
	cabinet(mast, 3.0f, 1.4f, 1.2f, true);
}

static float pole_radius(float y)
{
	return between(0.78f, 0.30f, y / 46.0f);
}

static void make_pole_tower(mast_t *mast)
{
	assembly_t *assembly = mast->assembly;
	float outline_of[48][2];
	int count = 0;

	mast->warp.lean[0] = 0.0f;
	// Its lengths, each a sleeve over the one below; a flange at its foot
	outline_of[count][0] = 0.30f;
	outline_of[count++][1] = 1.12f;
	outline_of[count][0] = 0.36f;
	outline_of[count++][1] = 1.12f;
	outline_of[count][0] = 0.361f;
	outline_of[count++][1] = 0.80f;
	for (int length = 0; length < 4; length++)
	{
		float from = length == 0 ? 0.36f : 11.6f * (float)length, to = length == 3 ? 46.0f : 11.6f * (float)(length + 1);

		if (length > 0)
		{
			outline_of[count][0] = from + 0.001f;
			outline_of[count++][1] = pole_radius(from) - 0.015f;
		}
		for (int k = 1; k <= 4; k++)
		{
			float y = between(from, to, (float)k / 4.0f);

			outline_of[count][0] = y;
			outline_of[count++][1] = pole_radius(y);
		}
		if (length < 3)
		{
			outline_of[count][0] = to + 0.0005f;
			outline_of[count++][1] = pole_radius(to) - 0.014f;
		}
	}
	outline_of[count][0] = 46.02f;
	outline_of[count++][1] = 0.002f;
	{
		const float base[3] = { 0.0f, 0.0f, 0.0f }, up[3] = { 0.0f, 1.0f, 0.0f };

		assembly->lap = 0.61f;
		part_lathe(assembly, base, up, (const float (*)[2])outline_of, count, 28, strip_left(ZINC), strip_widths[ZINC], SHEET_METERS, 0.0f);
		assembly->lap = 0.0f;
	}
	footing(mast, 0.0f, 0.0f, 2.9f, 0.30f, 1.8f);
	for (int b = 0; b < 16 && assembly->level < 2 && !mast->wall; b++)
	{
		float angle = TURN * (float)b / 16.0f;
		const float base[3] = { 0.97f * cosf(angle), 0.36f, 0.97f * sinf(angle) }, up[3] = { 0.0f, 1.0f, 0.0f }, nut[3][2] = { { 0.0f, 0.045f }, { 0.05f, 0.045f }, { 0.051f, 0.022f } };

		part_lathe(assembly, base, up, nut, 3, 6, strip_left(RUST), strip_widths[RUST], SHEET_METERS, 0.1f * (float)b);
		pipe(mast, base[0], 0.38f, base[2], base[0], 0.50f, base[2], 0.020f, 6, RUST);
	}
	// Pegs to climb by, two rows; some gone
	for (int k = 0; k < 108 && assembly->level < 2 && !mast->wall; k++)
	{
		float y = 3.2f + 0.38f * (float)k, angle = (k & 1) == 0 ? 0.35f : -0.35f, radius = pole_radius(y);

		if (random_of(assembly->seed + 600u, (uint32_t)k) > 0.08f && y < 43.5f)
		{
			pipe(mast, (radius - 0.02f) * sinf(angle), y, (radius - 0.02f) * cosf(angle), (radius + 0.17f) * sinf(angle), y + 0.015f, (radius + 0.17f) * cosf(angle), 0.010f, 5, RUSTY);
		}
	}
	// Its hatch, open; the cables in it
	if (!mast->wall)
	{
		upright_block(assembly, 0.0f, 1.55f, 0.765f, 0.42f, 0.95f, 0.02f, 0.0f, CABLE);
		upright_block(assembly, 0.40f, 1.52f, 0.92f, 0.46f, 1.00f, 0.02f, -1.05f, RUSTY);
		if (assembly->level < 2)
		{
			for (int c = 0; c < 4; c++)
			{
				const float a[3] = { -0.12f + 0.08f * (float)c, 1.85f, 0.77f }, b[3] = { -0.20f + 0.14f * (float)c, 1.0f - 0.18f * (float)(c % 3), 0.95f + 0.06f * (float)c };

				slack(mast, a, b, 0.12f, 0.016f);
			}
		}
	}
	// Up there: two floors, the antennas round them
	platform(mast, 3, 38.0f, pole_radius(38.0f) * 0.9f, 1.30f);
	platform(mast, 3, 45.2f, 0.27f, 1.45f);
	{
		static const panel_t upper[9] = { PANEL_UP, PANEL_UP, PANEL_GONE, PANEL_GONE, PANEL_TILTED, PANEL_UP, PANEL_HANGING, PANEL_UP, PANEL_UP }, lower[6] = { PANEL_UP, PANEL_GONE, PANEL_GONE, PANEL_UP, PANEL_HANGING, PANEL_UP };

		// (the floor's sides look at 60, 180, 300 degrees)
		for (int k = 0; k < 9; k++)
		{
			sector(mast, 0.25f * TURN - TURN * (float)(1 + k / 3) / 3.0f, 1.52f, 0.85f * (float)(k % 3 - 1), 46.4f, k % 3 == 1 ? 2.4f : 1.9f, upper[k]);
		}
		for (int k = 0; k < 6; k++)
		{
			sector(mast, 0.25f * TURN - TURN * (float)(1 + k / 2) / 3.0f, 1.36f, 0.8f * (k % 2 == 0 ? -1.0f : 1.0f), 39.1f, 1.6f, lower[k]);
		}
	}
	dish(mast, 1.9f, 1.15f, 34.0f, 0.62f, DISH_COVERED);
	dish(mast, 4.4f, 1.05f, 31.5f, 0.45f, DISH_FALLEN);
	pipe(mast, 0.0f, 45.9f, 0.0f, -0.12f, 49.6f, 0.06f, 0.025f, 7, RUSTY);
	lamp(mast, 0.12f, 46.0f, 0.0f);
	// (two cables come down outside, one let go)
	for (int c = 0; c < 2; c++)
	{
		float path[60][3];

		for (int i = 0; i < 60; i++)
		{
			float y = between(c == 0 ? 2.0f : 13.0f, 37.6f, (float)i / 59.0f), angle = 3.0f + 0.2f * (float)c, off = pole_radius(y) + 0.03f + (c == 1 ? 0.55f * expf(-powf((y - 16.0f) / 5.0f, 2.0f)) : 0.0f);

			path[i][0] = off * sinf(angle);
			path[i][1] = y;
			path[i][2] = off * cosf(angle);
		}
		wire(mast, (const float (*)[3])path, 60, 0.021f, CABLE);
	}
	cabinet(mast, 1.9f, -1.6f, 0.3f, false);
	cabinet(mast, 0.6f, -2.0f, 0.3f, true);
}

// ---------------------------------------------------------------------------

bool mast_kind(const char *name, mast_kind_t *kind)
{
	static const char *const names[MAST_KIND_COUNT] = { "pylon_danube", "pylon_bent", "pylon_portal", "tower_lattice", "tower_guyed", "tower_pole" };

	for (int k = 0; k < MAST_KIND_COUNT; k++)
	{
		if (strcmp(name, names[k]) == 0)
		{
			*kind = (mast_kind_t)k;
			return true;
		}
	}
	return false;
}

static void make_mast(assembly_t *assembly, const rock_mast_t *plan, bool wall)
{
	const float base[3] = { plan->at[0], 0.0f, plan->at[1] };
	mast_t mast = { .assembly = assembly, .wall = wall, .band = 1.0f };

	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	switch (plan->kind)
	{
		case MAST_PYLON_DANUBE: make_danube(&mast); break;
		case MAST_PYLON_BENT: make_bent(&mast); break;
		case MAST_PYLON_PORTAL: make_portal(&mast); break;
		case MAST_TOWER_LATTICE: make_lattice_tower(&mast); break;
		case MAST_TOWER_GUYED: make_guyed_tower(&mast); break;
		default: make_pole_tower(&mast); break;
	}
}

bool masts_grow(const rock_mast_t *masts, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	// (the game takes a level where its error is half a pixel: at some 40,
	// 130, 360 m on a screen a thousand lines high)
	static const float off[PLANKS_LEVELS] = { 0.0f, 0.021f, 0.070f, 0.190f };

	if (!sheet_mesh_start(mesh, (size_t)count * 260000, SHEET_METERS))
	{
		return false;
	}
	mesh->materials[0].passable = true;
	if (!sheet_paint(NULL, sheet_texel, SHEET_METERS, SHEET_TALL, size, STRIP_COUNT, textures))
	{
		prop_mesh_free(mesh);
		return false;
	}
	for (int level = 0; level < PLANKS_LEVELS; level++)
	{
		size_t before = mesh->index_count;

		for (int m = 0; m < count; m++)
		{
			assembly_t assembly = { .mesh = mesh, .level = level, .seed = masts[m].seed };

			make_mast(&assembly, &masts[m], false);
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, off[level]);
		errors[level] = off[level];
	}
	// What is in the way: the iron, coarse
	wall_begin(mesh);
	{
		size_t before = mesh->index_count;

		for (int m = 0; m < count; m++)
		{
			assembly_t assembly = { .mesh = mesh, .level = 3, .seed = masts[m].seed };

			make_mast(&assembly, &masts[m], true);
		}
		net_level(mesh, 0, before);
	}
	return true;
}
