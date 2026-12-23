// Round wood wrapped in a sheet's skins: see rock_poles.h

#include <math.h>
#include <string.h>

#include "rock_noise.h"
#include "rock_poles.h"
#include "rock_sheet.h"

#define TURN 6.2831853f

// A sheet: the skins side by side, all its height long, going on where they
// end; then a column of sawn ends, one over the other. Widths are in 2048ths
// of its own, which is so many meters
#define SHEET_TALL POLES_SHEET_TALL
#define SHEET_METERS 1.28f
#define END_WIDTH POLES_END_WIDTH
#define END_COUNT POLES_END_COUNT                       // (the last: iron)
#define INSET 1.5f
#define OVERLAP 0.20f                      // up its end, over into its start
static const poles_sheet_t poles_sheet = { SHEET_METERS, 0.0f, false, false, { 0, 3, 1 }, { 0.0f, 440.0f, 568.0f }, { 0.0f, 0.083f, 1e9f }, { 0.10f, 0.34f, 0.0f, 0.26f }, 1.0f, { 0.0f, 0.004f, 0.010f, 0.022f } };
static const poles_sheet_t wattle_sheet = { SHEET_METERS, 0.0f, false, false, { 8, 2, 0 }, { 136.0f, 400.0f, 0.0f }, { 0.021f, 1e9f, 1e9f }, { [8] = 0.42f, [9] = 0.20f }, 0.85f, { 0.0f, 0.006f, 0.016f, 0.045f } };

typedef struct
{
	bool twig;
	bool rope;
	bool metal;
	float left, width;                     // 2048ths
	float radius;                          // of the pole it fits as it is (meters)
	float bark;                            // how much of it is left
	uint32_t seed;
} skin_t;

static int skin_count(const poles_sheet_t *sheet)
{
	return sheet->counts[0] + sheet->counts[1] + sheet->counts[2];
}

static skin_t skin_of(const poles_sheet_t *sheet, int which)
{
	skin_t skin = { .seed = 2300u + 31u * (uint32_t)which, .bark = sheet->bark[which], .left = sheet->left };
	int kind = 0;

	while (kind < POLES_KINDS - 1 && which >= sheet->counts[kind])
	{
		skin.left += (float)sheet->counts[kind] * sheet->widths[kind];
		which -= sheet->counts[kind++];
	}
	skin.twig = kind == 0;
	skin.rope = skin.twig && sheet->ropes;
	skin.metal = !skin.twig && sheet->metal;
	skin.left += (float)which * sheet->widths[kind];
	skin.width = sheet->widths[kind];
	skin.radius = skin.width * sheet->meters / 2048.0f / TURN;
	return skin;
}

// One of those for a pole so thick
static skin_t skin_for(const poles_sheet_t *sheet, float radius, uint32_t pick)
{
	int first = 0, kind = 0;

	while (kind < POLES_KINDS - 1 && radius > sheet->radii[kind])
	{
		first += sheet->counts[kind++];
	}
	return skin_of(sheet, first + (int)(pick % (uint32_t)sheet->counts[kind]));
}

// ---------------------------------------------------------------------------
// The sheet's picture

// The shorter way round (-half a turn .. half)
static float around(float angle)
{
	return angle - TURN * floorf(angle / TURN + 0.5f);
}

// A skin at a place: the angle round it, s along it (meters)
static texel_t skin_texel(const skin_t *skin, float angle, float s)
{
	static const float silver[3] = { 0.545f, 0.522f, 0.480f }, warm[3] = { 0.500f, 0.402f, 0.295f }, brown[3] = { 0.365f, 0.295f, 0.225f };
	static const float black[3] = { 0.085f, 0.072f, 0.062f }, stain[3] = { 0.265f, 0.240f, 0.215f }, knot[3] = { 0.250f, 0.180f, 0.125f };
	static const float bark_dark[3] = { 0.190f, 0.150f, 0.122f }, bark_gray[3] = { 0.430f, 0.392f, 0.345f }, bast[3] = { 0.420f, 0.275f, 0.170f };
	uint32_t seed = skin->seed;
	texel_t texel = { 0 };
	float radius = skin->radius;
	float spiral = 0.55f * random_signed(seed, 1u);                // the grain goes round so (radians a meter)
	float shift = 0.0f, in_knot = 0.0f, knot_rim = 0.0f, knot_heart = 0.0f, knot_rings = 0.0f, near_knot = 0.0f, crack = 0.0f;
	float turned, c, d, plain_c = radius * cosf(angle), plain_d = radius * sinf(angle);
	float fiber, finer, streak, broad, age, bare, plates, bark, gallery = 0.0f;
	int knots = 5 + (int)(4.0f * random_of(seed, 2u));

	// Where its branches were: cut off close, the grain flowing round them
	for (int k = 0; k < knots; k++)
	{
		uint32_t own = seed + 40u * (uint32_t)(k + 1);
		float size = (0.0060f + 0.0085f * random_of(own, 1u)) * (radius > 0.05f ? 1.35f : 1.0f);
		float dx = radius * around(angle - TURN * random_of(own, 2u));
		float ds = s - SHEET_TALL * ((float)k + 0.12f + 0.76f * random_of(own, 3u)) / (float)knots;
		float off = sqrtf(dx * dx + ds * ds * 0.60f) * (1.0f + 0.16f * noise(dx * 110.0f, ds * 110.0f, 0.5f, own + 4u) + 0.07f * noise(dx * 380.0f, ds * 380.0f, 0.5f, own + 9u));
		float near = expf(-(dx * dx / (size * size * 6.0f) + ds * ds / (size * size * 30.0f)));

		shift += (dx > 0.0f ? -1.0f : 1.0f) * near * size * 0.95f * smooth_step(0.0f, size, fabsf(dx));
		near_knot = fmaxf(near_knot, near);
		if (off < size * 1.4f)
		{
			float turn = atan2f(ds, dx);
			float ray = fabsf(noise(cosf(turn) * 2.1f, sinf(turn) * 2.1f, off * 90.0f, own + 6u));

			in_knot = fmaxf(in_knot, 1.0f - smooth_step(size * 0.93f, size * 1.04f, off));
			knot_rim = fmaxf(knot_rim, 1.0f - smooth_step(0.0f, size * 0.30f, fabsf(off - size)));
			knot_rings = 0.5f + 0.5f * noise(off * 800.0f, 0.5f, 0.5f, own + 7u) + 0.3f * noise(dx * 400.0f, ds * 400.0f, 0.5f, own + 8u);
			knot_heart = 1.0f - smooth_step(0.0f, size * 0.9f, off);
			crack = fmaxf(crack, 0.85f * (1.0f - smooth_step(0.02f, 0.02f + 0.0006f / fmaxf(off, 0.0010f), ray)) * (1.0f - smooth_step(size * 0.55f, size * 0.95f, off)));
		}
	}
	// (along the grain: round the pole, so that its two sides meet)
	turned = angle - spiral * s + shift / radius;
	c = radius * cosf(turned);
	d = radius * sinf(turned);
	fiber = noise(c * 420.0f, d * 420.0f, s * 9.0f, seed + 9u);
	finer = noise(c * 800.0f, d * 800.0f, s * 34.0f, seed + 10u);
	streak = noise(c * 130.0f, d * 130.0f, s * 1.5f, seed + 11u) + 0.5f * noise(c * 260.0f, d * 260.0f, s * 3.4f, seed + 12u);
	broad = noise(c * 45.0f, d * 45.0f, s * 1.3f, seed + 13u);
	age = clamped(0.66f + 0.30f * random_signed(seed, 14u) + 0.34f * broad + 0.14f * streak);
	// What it split with, drying: a few long ones, deep, and hairs
	for (int k = 0; k < 9; k++)
	{
		uint32_t own = seed + 500u + 20u * (uint32_t)k;
		float length = k < 3 ? 0.70f + 0.90f * random_of(own, 1u) : 0.12f + 0.40f * random_of(own, 1u);
		float t = (s - (SHEET_TALL - OVERLAP - length) * random_of(own, 2u)) / length;
		float width, off;

		if (t <= 0.0f || t >= 1.0f)
		{
			continue;
		}
		width = (k < 3 ? 0.0011f + 0.0016f * random_of(own, 3u) : 0.0004f + 0.0008f * random_of(own, 3u)) * powf(4.0f * t * (1.0f - t), 0.55f) * (1.0f + 0.45f * noise(s * 60.0f, 0.5f, 0.5f, own + 4u));
		off = fabsf(radius * around(turned - TURN * ((float)k * 0.381966f + 0.2f * random_of(own, 5u))) - 0.0045f * noise(s * 5.0f, 0.5f, 0.5f, own + 6u) - 0.0010f * noise(s * 38.0f, 0.5f, 0.5f, own + 7u));
		crack = fmaxf(crack, 1.0f - smooth_step(width * 0.5f, width * 0.5f + 0.0010f, off));
	}
	{
		float hair = fabsf(noise(c * 170.0f, d * 170.0f, s * 3.2f, seed + 16u));
		float where = smooth_step(-0.05f, 0.45f, noise(c * 28.0f, d * 28.0f, s * 2.1f, seed + 17u));

		crack = fmaxf(crack, 0.65f * where * (1.0f - smooth_step(0.0f, 0.11f, hair)));
	}
	// Its bark: what is left of it, in long scraps, ragged
	bare = 0.62f * noise(plain_c * 17.0f, plain_d * 17.0f, s * 2.6f, seed + 20u) + 0.26f * noise(c * 48.0f, d * 48.0f, s * 9.0f, seed + 21u) + 0.10f * noise(c * 150.0f, d * 150.0f, s * 45.0f, seed + 22u) + 0.05f * noise(c * 400.0f, d * 400.0f, s * 160.0f, seed + 23u);
	bare += 0.12f * near_knot;
	bare = (skin->bark > 0.0f ? 0.42f - 0.95f * skin->bark : 9.0f) - bare;
	bark = 1.0f - smooth_step(-0.010f, 0.012f, bare);
	{
		// (long ridges that part and meet, cracked across, flaking)
		float aside = 0.0045f * noise(plain_c * 60.0f, plain_d * 60.0f, s * 22.0f, seed + 31u);
		float ridge = fabsf(noise((c + aside) * 120.0f, (d + aside) * 120.0f, s * 10.0f, seed + 24u));
		float split = fabsf(noise(c * 85.0f, d * 85.0f, s * 62.0f, seed + 25u));
		float flake = 0.5f + 0.5f * facet_noise(c * 260.0f, d * 260.0f, s * 95.0f, seed + 32u);

		plates = smooth_step(0.0f, 0.30f, ridge) * (0.45f + 0.55f * smooth_step(0.0f, 0.22f, split)) * (0.62f + 0.38f * flake);
	}
	// What the beetles ate under it, where it is off
	for (int k = 0; k < 6; k++)
	{
		uint32_t own = seed + 800u + 20u * (uint32_t)k;
		float length = 0.05f + 0.10f * random_of(own, 1u);
		float t = (s - (SHEET_TALL - OVERLAP) * random_of(own, 2u)) / length;

		if (t > 0.0f && t < 1.0f)
		{
			float off = fabsf(radius * around(angle - TURN * random_of(own, 3u)) - 0.0090f * noise(s * 42.0f, 0.5f, 0.5f, own + 4u) - 0.0030f * noise(s * 120.0f, 0.5f, 0.5f, own + 5u));

			gallery = fmaxf(gallery, 1.0f - smooth_step(0.0010f, 0.0021f, off));
		}
	}
	gallery *= 1.0f - bark;
	// Its relief
	texel.height = 0.00034f * fiber + 0.00020f * finer + 0.00034f * streak + 0.0006f * broad - 0.0034f * crack * (1.0f - 0.7f * bark) - 0.0009f * gallery;
	texel.height += in_knot * (0.0011f + 0.00020f * knot_rings - 0.0004f * knot_heart) - 0.0007f * knot_rim * (1.0f - in_knot);
	texel.height += bark * (0.0014f + 0.0022f * plates + 0.0003f * finer);
	// Its color: silver where the weather had it long, warm where the bark
	// came off last, dirt along the fibers
	memcpy(texel.color, warm, sizeof(texel.color));
	mix(texel.color, brown, clamped(0.22f + 0.30f * streak + 0.18f * fiber));
	{
		float old[3] = { silver[0], silver[1], silver[2] };

		mix(old, brown, clamped(0.20f - 0.34f * streak - 0.16f * fiber));
		mix(texel.color, old, age);
	}
	mix(texel.color, bast, (skin->bark > 0.0f ? 0.60f : 0.0f) * (1.0f - bark) * (1.0f - smooth_step(0.0f, 0.13f, bare)));
	mix(texel.color, stain, 0.50f * smooth_step(0.20f, 0.80f, noise(c * 55.0f, d * 55.0f, s * 1.1f, seed + 26u) + 0.35f * noise(c * 20.0f, d * 20.0f, s * 8.0f, seed + 27u)));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= (1.0f + 0.17f * fiber + 0.17f * finer + 0.09f * streak) * (1.0f + 0.07f * random_signed(seed, 28u));
	}
	mix(texel.color, brown, 0.60f * gallery);
	{
		float scrap[3] = { bark_dark[0], bark_dark[1], bark_dark[2] };

		mix(scrap, bark_gray, clamped(1.05f * plates + 0.16f * finer + 0.12f * broad));
		mix(scrap, bast, 0.22f * clamped(0.4f + 0.8f * noise(c * 60.0f, d * 60.0f, s * 12.0f, seed + 29u)));
		mix(texel.color, scrap, bark);
	}
	{
		float knot_color[3] = { knot[0], knot[1], knot[2] };

		mix(knot_color, silver, 0.45f * age * (1.0f - knot_heart));
		mix(knot_color, black, clamped(0.25f * knot_rings + 0.30f * knot_heart));
		mix(texel.color, knot_color, 0.88f * in_knot);
		mix(texel.color, black, 0.55f * knot_rim * clamped(0.55f + 0.6f * noise(plain_c * 260.0f, plain_d * 260.0f, s * 260.0f, seed + 30u)));
	}
	mix(texel.color, black, 0.88f * crack * (1.0f - 0.5f * bark));
	texel.rough = 0.90f + 0.05f * fiber + 0.05f * bark;
	return texel;
}

// A twig's, thin and with its bark on: willow and hazel, cut some years ago
static texel_t twig_texel(const skin_t *skin, float angle, float s)
{
	static const float barks[6][3] =
	{
		{ 0.400f, 0.345f, 0.285f }, { 0.385f, 0.298f, 0.230f }, { 0.365f, 0.340f, 0.235f }, { 0.290f, 0.240f, 0.200f }, { 0.470f, 0.440f, 0.395f }, { 0.345f, 0.265f, 0.200f },
	};
	static const float wood[3] = { 0.530f, 0.435f, 0.320f }, gray[3] = { 0.490f, 0.465f, 0.425f }, dark[3] = { 0.130f, 0.105f, 0.088f }, pale[3] = { 0.560f, 0.515f, 0.440f };
	uint32_t seed = skin->seed;
	texel_t texel = { 0 };
	float radius = skin->radius;
	float c = radius * cosf(angle + 0.8f * s), d = radius * sinf(angle + 0.8f * s);
	float fiber = noise(c * 430.0f, d * 430.0f, s * 13.0f, seed + 1u), finer = noise(c * 800.0f, d * 800.0f, s * 70.0f, seed + 2u);
	float broad = noise(c * 60.0f, d * 60.0f, s * 3.0f, seed + 3u), blotch = noise(c * 130.0f, d * 130.0f, s * 22.0f, seed + 4u);
	float wrinkle = 1.0f - smooth_step(0.0f, 0.16f, fabsf(noise(c * 210.0f, d * 210.0f, s * 8.0f, seed + 5u)));
	float speck = smooth_step(0.50f, 0.68f, noise(c * 190.0f, d * 190.0f, s * 430.0f, seed + 6u));
	float gone = 0.60f * noise(c * 70.0f, d * 70.0f, s * 5.0f, seed + 7u) + 0.25f * noise(c * 190.0f, d * 190.0f, s * 30.0f, seed + 8u) + 0.08f * noise(c * 500.0f, d * 500.0f, s * 200.0f, seed + 9u);
	float bare = 0.36f - 0.22f * random_of(seed, 10u) - gone, peeled, knot = 0.0f, rim = 0.0f, swell = 0.0f, crack = 0.0f;

	// (bare wood where it peeled)
	peeled = 1.0f - smooth_step(-0.012f, 0.012f, bare);
	// Where its leaves and shoots were
	for (int k = 0; k < 15; k++)
	{
		uint32_t own = seed + 100u + 10u * (uint32_t)k;
		float size = 0.0024f + 0.0028f * random_of(own, 1u);
		float dx = radius * around(angle - TURN * ((float)k * 0.381966f + 0.1f * random_of(own, 2u)));
		float ds = s - SHEET_TALL * ((float)k + 0.15f + 0.70f * random_of(own, 3u)) / 15.0f;
		float off = sqrtf(dx * dx + ds * ds * 0.65f) * (1.0f + 0.18f * noise(dx * 300.0f, ds * 300.0f, 0.5f, own + 4u));

		swell = fmaxf(swell, expf(-ds * ds / 0.00012f));
		knot = fmaxf(knot, 1.0f - smooth_step(size * 0.7f, size, off));
		rim = fmaxf(rim, 1.0f - smooth_step(0.0f, size * 0.5f, fabsf(off - size * 1.1f)));
	}
	for (int k = 0; k < 5; k++)
	{
		uint32_t own = seed + 400u + 10u * (uint32_t)k;
		float length = 0.10f + 0.35f * random_of(own, 1u), t = (s - (SHEET_TALL - OVERLAP - length) * random_of(own, 2u)) / length;

		if (t > 0.0f && t < 1.0f)
		{
			float off = fabsf(radius * around(angle + 0.8f * s - TURN * random_of(own, 3u)) - 0.0020f * noise(s * 14.0f, 0.5f, 0.5f, own + 4u));

			crack = fmaxf(crack, 1.0f - smooth_step(0.0004f * sqrtf(4.0f * t * (1.0f - t)), 0.0014f, off));
		}
	}
	texel.height = 0.00022f * fiber + 0.00012f * finer - 0.00050f * wrinkle * (1.0f - peeled) + 0.00025f * speck * (1.0f - peeled) - 0.0008f * peeled + 0.0004f * swell;
	texel.height += 0.0010f * knot + 0.0005f * rim - 0.0014f * crack;
	memcpy(texel.color, barks[(skin->left / skin->width) < 6.0f ? (int)(skin->left / skin->width) : (int)(skin->left / skin->width) - 6], sizeof(texel.color));
	mix(texel.color, gray, clamped(0.20f + 0.55f * broad + 0.25f * blotch));
	mix(texel.color, dark, clamped(0.38f * wrinkle + 0.12f - 0.25f * blotch));
	mix(texel.color, pale, 0.42f * speck);
	{
		float inside[3] = { wood[0], wood[1], wood[2] };

		mix(inside, gray, clamped(0.45f + 0.5f * broad));
		mix(inside, dark, clamped(0.10f - 0.22f * fiber));
		mix(texel.color, inside, peeled);
		mix(texel.color, dark, 0.35f * (1.0f - smooth_step(0.0f, 0.035f, fabsf(bare))));
	}
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + 0.15f * fiber + 0.13f * finer;
	}
	mix(texel.color, dark, clamped(0.55f * knot + 0.25f * rim + 0.80f * crack));
	texel.rough = 0.88f + 0.05f * fiber;
	return texel;
}

// A rope's: three strands laid round each other
static texel_t rope_texel(const skin_t *skin, float angle, float s)
{
	static const float hemp[3] = { 0.520f, 0.430f, 0.300f }, dark[3] = { 0.190f, 0.145f, 0.095f }, gray[3] = { 0.470f, 0.440f, 0.385f };
	texel_t texel = { .rough = 0.95f };
	float c = skin->radius * cosf(angle), d = skin->radius * sinf(angle);
	// (whole turns up the sheet, or it would not go on)
	float lay = (3.0f * angle / TURN + s * 90.0f / SHEET_TALL);
	float strand = fabsf(sinf(0.5f * TURN * lay));
	float hair = noise(c * 500.0f + lay * 3.0f, d * 500.0f, s * 300.0f, skin->seed + 1u);

	texel.height = 0.0022f * sqrtf(strand) + 0.0002f * hair;
	memcpy(texel.color, hemp, sizeof(hemp));
	mix(texel.color, gray, clamped(0.45f + 0.6f * noise(c * 60.0f, d * 60.0f, s * 4.0f, skin->seed + 2u)));
	mix(texel.color, dark, clamped(0.85f * (1.0f - smooth_step(0.0f, 0.55f, strand)) + 0.18f * hair));
	return texel;
}

// A tube's: gray, scratched, in lengths put into each other, rust where it chafed
static texel_t tube_texel(const skin_t *skin, float angle, float s)
{
	static const float gray[3] = { 0.330f, 0.335f, 0.335f }, dark[3] = { 0.120f, 0.115f, 0.110f }, bright[3] = { 0.560f, 0.555f, 0.540f }, rust[3] = { 0.330f, 0.190f, 0.110f };
	texel_t texel = { .rough = 0.50f };
	float c = skin->radius * cosf(angle), d = skin->radius * sinf(angle);
	float length = SHEET_TALL / 6.0f, off = fabsf(s / length - floorf(s / length + 0.5f)) * length;
	float scratch = smooth_step(0.42f, 0.62f, noise(c * 300.0f, d * 300.0f, s * 9.0f, skin->seed + 1u)), blotch = noise(c * 40.0f, d * 40.0f, s * 7.0f, skin->seed + 2u) + 0.4f * noise(c * 160.0f, d * 160.0f, s * 50.0f, skin->seed + 3u);
	float joint = 1.0f - smooth_step(0.0f, 0.004f, off), rusty = smooth_step(0.35f, 0.75f, blotch + 0.35f * (1.0f - smooth_step(0.0f, 0.03f, off)));

	memcpy(texel.color, gray, sizeof(gray));
	mix(texel.color, bright, 0.35f * scratch);
	mix(texel.color, rust, 0.75f * rusty);
	mix(texel.color, dark, 0.80f * joint + 0.12f * clamped(-blotch));
	texel.height = 0.0002f * rusty - 0.0006f * joint - 0.0001f * scratch;
	texel.rough += 0.35f * rusty;
	return texel;
}

// An end sawn or chopped off: x, y from its middle, by its radius
static texel_t end_texel(int which, float x, float y)
{
	static const float gray[3] = { 0.500f, 0.470f, 0.420f }, dark[3] = { 0.235f, 0.195f, 0.160f }, iron[3] = { 0.235f, 0.180f, 0.155f }, rust[3] = { 0.360f, 0.215f, 0.130f };
	uint32_t seed = 3100u + 17u * (uint32_t)which;
	texel_t texel = { .rough = 0.92f };

	if (which == END_COUNT - 1)
	{
		float speck = noise(x * 30.0f, y * 30.0f, 0.5f, seed);

		memcpy(texel.color, iron, sizeof(iron));
		mix(texel.color, rust, clamped(0.35f + 0.6f * speck));
		texel.height = 0.0001f * speck;
		texel.rough = 0.62f;
	}
	else
	{
		float dx = x - 0.16f * random_signed(seed, 1u), dy = y - 0.16f * random_signed(seed, 2u);
		float off = sqrtf(dx * dx + dy * dy), turn = atan2f(dy, dx);
		float rings = (off + 0.05f * noise(x * 3.0f, y * 3.0f, 0.5f, seed + 3u)) * (11.0f + 5.0f * random_of(seed, 4u));
		float ring = rings - floorf(rings);
		float late = smooth_step(0.3f, 0.85f, ring) * (1.0f - smooth_step(0.9f, 1.0f, ring));
		float ray = 1.0f - smooth_step(0.0f, 0.06f + 0.05f * off, fabsf(noise(cosf(turn) * 3.6f, sinf(turn) * 3.6f, off * 0.7f, seed + 5u)) * (0.35f + off));
		float split = 1.0f - smooth_step(0.012f + 0.050f * off, 0.030f + 0.075f * off, fabsf(around(turn - TURN * random_of(seed, 6u) - 0.10f * noise(off * 7.0f, 0.5f, 0.5f, seed + 7u))) * off);
		float speck = noise(x * 34.0f, y * 34.0f, 0.5f, seed + 8u);
		float outer = smooth_step(0.86f, 0.98f, sqrtf(x * x + y * y) + 0.03f * noise(cosf(turn) * 8.0f, sinf(turn) * 8.0f, 0.5f, seed + 9u));

		memcpy(texel.color, gray, sizeof(gray));
		mix(texel.color, dark, clamped(0.42f * (1.0f - late) + 0.22f * speck + 0.45f * ray + 0.55f * outer + 0.25f * (1.0f - smooth_step(0.0f, 0.12f, off))));
		mix(texel.color, dark, 0.95f * split);
		texel.height = 0.0004f * late + 0.0002f * speck - 0.0010f * ray - 0.0030f * split;
	}
	return texel;
}

texel_t poles_texel(const poles_sheet_t *sheet, float place, float s)
{
	for (int which = 0; which < skin_count(sheet); which++)
	{
		skin_t skin = skin_of(sheet, which);
		texel_t (*made_at)(const skin_t *, float, float) = skin.rope ? rope_texel : (skin.metal ? tube_texel : (skin.twig ? twig_texel : skin_texel));

		if (place < skin.left + skin.width)
		{
			float angle = TURN * (place - skin.left - INSET) / (skin.width - 2.0f * INSET);
			texel_t made = made_at(&skin, angle, s);

			if (s > SHEET_TALL - OVERLAP)
			{
				made = blended(made, made_at(&skin, angle, s - SHEET_TALL), smooth_step(SHEET_TALL - OVERLAP, SHEET_TALL, s));
			}
			return made;
		}
	}
	{
		float high = SHEET_TALL / (float)END_COUNT;
		int which = (int)(s / high);

		which = which < END_COUNT ? which : END_COUNT - 1;
		return end_texel(which, (place - 2048.0f + 0.5f * END_WIDTH) / (0.47f * END_WIDTH), (s / high - (float)which - 0.5f) / 0.47f);
	}
}

static texel_t sheet_texel(const void *of, float across, float s)
{
	const poles_sheet_t *sheet = of;

	return poles_texel(sheet, across * 2048.0f / sheet->meters, s);
}

// ---------------------------------------------------------------------------
// The poles

#define STATIONS 65
#define MOST_SIDES 18
#define MOST_RINGS 40

typedef struct
{
	const rock_wood_t *plan;
	float middles[STATIONS][3];            // along it, all as far from each other by the plan's points
	float radii[STATIONS];
	float reached[STATIONS];               // how far along (meters)
	float length;
	float seam[3];                         // where its skin's two sides meet
} pole_t;

static float curved(float a, float b, float c, float d, float t)
{
	return b + 0.5f * t * (c - a + t * (2.0f * a - 5.0f * b + 4.0f * c - d + t * (3.0f * (b - c) + d - a)));
}

static void make_pole(const rock_wood_t *plan, pole_t *pole)
{
	int last = plan->point_count - 1;
	float way[3];

	pole->plan = plan;
	for (int i = 0; i < STATIONS; i++)
	{
		float at = (float)last * (float)i / (float)(STATIONS - 1);
		int k = (int)at < last ? (int)at : last - 1;
		const float *a = plan->points[k > 0 ? k - 1 : 0], *b = plan->points[k], *c = plan->points[k + 1], *d = plan->points[k + 2 <= last ? k + 2 : last];
		float step = 0.0f;

		for (int j = 0; j < 3; j++)
		{
			pole->middles[i][j] = curved(a[j], b[j], c[j], d[j], at - (float)k);
			step += i > 0 ? (pole->middles[i][j] - pole->middles[i - 1][j]) * (pole->middles[i][j] - pole->middles[i - 1][j]) : 0.0f;
		}
		pole->radii[i] = curved(a[3], b[3], c[3], d[3], at - (float)k);
		pole->reached[i] = i > 0 ? pole->reached[i - 1] + sqrtf(step) : 0.0f;
	}
	pole->length = pole->reached[STATIONS - 1];
	for (int j = 0; j < 3; j++)
	{
		way[j] = plan->points[last][j] - plan->points[0][j];
	}
	unit(way);
	// (under a rail; behind a post, a little to one side)
	memset(pole->seam, 0, sizeof(pole->seam));
	if (fabsf(way[1]) > 0.7f)
	{
		pole->seam[0] = 0.5f * random_signed(plan->seed, 60u);
		pole->seam[2] = -1.0f;
	}
	else
	{
		pole->seam[1] = -1.0f;
		pole->seam[2] = 0.4f * random_signed(plan->seed, 60u);
	}
}

// Its skin's place in the world: s along it, the angle from its seam
static void put_pole(const pole_t *pole, float s, float angle, float inward, float out[3])
{
	const rock_wood_t *plan = pole->plan;
	float rough = plan->rough * (0.060f * noise(cosf(angle) * 1.2f, sinf(angle) * 1.2f, s * 2.3f, plan->seed + 61u) + 0.030f * noise(cosf(angle) * 2.3f, sinf(angle) * 2.3f, s * 7.0f, plan->seed + 62u));
	float way[3], side[3], up[3], share, radius, along;
	int k = 0;

	while (k < STATIONS - 2 && pole->reached[k + 1] < s)
	{
		k++;
	}
	share = (s - pole->reached[k]) / (pole->reached[k + 1] - pole->reached[k]);
	for (int j = 0; j < 3; j++)
	{
		// (its way here from the stations about it, or it would turn in steps)
		float before = pole->middles[k + 1][j] - pole->middles[k > 0 ? k - 1 : 0][j], after = pole->middles[k + 2 < STATIONS ? k + 2 : k + 1][j] - pole->middles[k][j];

		way[j] = before + (after - before) * clamped(share);
	}
	unit(way);
	along = dot(pole->seam, way);
	for (int j = 0; j < 3; j++)
	{
		side[j] = pole->seam[j] - way[j] * along;
	}
	unit(side);
	cross(side, way, up);
	radius = (pole->radii[k] + (pole->radii[k + 1] - pole->radii[k]) * clamped(share)) * (1.0f + rough) * (1.0f - inward);
	for (int j = 0; j < 3; j++)
	{
		out[j] = pole->middles[k][j] + (pole->middles[k + 1][j] - pole->middles[k][j]) * share + radius * (cosf(angle) * side[j] + sinf(angle) * up[j]);
	}
}

// How much of an end is gone, by the angle
static float end_short(const pole_t *pole, int end, float angle)
{
	const rock_wood_t *plan = pole->plan;
	uint32_t seed = plan->seed + 100u * (uint32_t)(end + 1);
	float radius = pole->radii[end == 0 ? 0 : STATIONS - 1];
	bool post = fabsf(pole->seam[2]) > 0.9f;
	float slant = radius * (post && end == 1 ? 0.30f + 0.35f * random_of(seed, 1u) : 0.05f + 0.22f * random_of(seed, 1u)) * (1.0f + cosf(angle - TURN * random_of(seed, 2u)));

	if (plan->ends[end] == WOOD_BROKEN)
	{
		// (torn: more of it gone on one side, splinters standing)
		return radius * (1.6f + 1.5f * cosf(angle - TURN * random_of(seed, 3u)) + 2.4f * random_of(seed, 10u + (uint32_t)(angle / TURN * (float)MOST_SIDES + 0.5f) % MOST_SIDES));
	}
	return slant;
}

void add_pole(prop_mesh_t *mesh, const poles_sheet_t *sheet, const rock_wood_t *plan, int level)
{
	static const int side_counts[PLANKS_LEVELS] = { 18, 10, 6, 4 };
	static const int twig_side_counts[PLANKS_LEVELS] = { 7, 5, 3, 3 };
	static const float ring_steps[PLANKS_LEVELS] = { 0.10f, 0.26f, 0.60f, 1.50f };
	pole_t pole;
	uint32_t rows[MOST_RINGS][MOST_SIDES + 1];
	float ends[2][MOST_SIDES + 1][3];
	uint32_t pick = hash(plan->seed, 78u, 0u, 0u);
	int sides, rings;
	skin_t skin;
	float start = random_of(plan->seed, 63u);

	make_pole(plan, &pole);
	skin = skin_for(sheet, pole.radii[STATIONS / 2], pick);
	sides = skin.twig ? twig_side_counts[level] : side_counts[level];
	rings = 2 + (int)(pole.length / (ring_steps[level] * sheet->ring_scale));
	rings = rings < MOST_RINGS ? rings : MOST_RINGS;
	for (int j = 0; j < rings; j++)
	{
		for (int c = 0; c <= sides; c++)
		{
			float angle = TURN * (float)c / (float)sides, turn = c == sides ? 0.0f : angle;
			float from = end_short(&pole, 0, turn), to = pole.length - end_short(&pole, 1, turn);
			float s = from + (to - from) * (float)j / (float)(rings - 1);
			float position[3], one[3], other[3], round[3], along[3], normal[3];
			float ahead = fminf(s + 0.01f, pole.length), behind = fmaxf(ahead - 0.02f, 0.0f);

			put_pole(&pole, s, turn, 0.0f, position);
			put_pole(&pole, s, turn + 0.12f, 0.0f, one);
			put_pole(&pole, s, turn - 0.12f, 0.0f, other);
			for (int k = 0; k < 3; k++)
			{
				round[k] = one[k] - other[k];
			}
			put_pole(&pole, ahead, turn, 0.0f, one);
			put_pole(&pole, behind, turn, 0.0f, other);
			for (int k = 0; k < 3; k++)
			{
				along[k] = one[k] - other[k];
			}
			cross(along, round, normal);
			rows[j][c] = add_vertex(mesh, position, normal, round, (skin.left + INSET + (skin.width - 2.0f * INSET) * (float)c / (float)sides) / 2048.0f, start + s / SHEET_TALL);
			if (j == 0 || j == rings - 1)
			{
				memcpy(ends[j == 0 ? 0 : 1][c], position, sizeof(position));
			}
		}
		for (int c = 0; j > 0 && c < sides; c++)
		{
			add_quad(mesh, rows[j - 1][c], rows[j - 1][c + 1], rows[j][c + 1], rows[j][c]);
		}
	}
	// (a twig's ends are not seen from afar)
	for (int end = 0; end < 2 && !(skin.twig && level > 1); end++)
	{
		int patch = (int)((pick >> 9) + (uint32_t)end * 5u) % (END_COUNT - 1);
		float middle[3] = { 0.0f, 0.0f, 0.0f }, way[3], tangent[3], normal[3];
		float v = ((float)patch + 0.5f) / (float)END_COUNT, u = (2048.0f - 0.5f * END_WIDTH) / 2048.0f;
		bool torn = plan->ends[end] == WOOD_BROKEN;
		uint32_t heart, rim[MOST_SIDES + 1];

		for (int c = 0; c < sides; c++)
		{
			for (int k = 0; k < 3; k++)
			{
				middle[k] += ends[end][c][k] / (float)sides;
			}
		}
		for (int k = 0; k < 3; k++)
		{
			way[k] = pole.middles[end == 0 ? 0 : STATIONS - 1][k] - pole.middles[end == 0 ? 2 : STATIONS - 3][k];
			tangent[k] = ends[end][0][k] - middle[k];
		}
		unit(way);
		cross(tangent, (float[3]){ ends[end][sides / 4 + 1][0] - middle[0], ends[end][sides / 4 + 1][1] - middle[1], ends[end][sides / 4 + 1][2] - middle[2] }, normal);
		if (torn)
		{
			// (hollow behind its splinters)
			memcpy(normal, way, sizeof(way));
			for (int k = 0; k < 3; k++)
			{
				middle[k] -= way[k] * 1.4f * pole.radii[end == 0 ? 0 : STATIONS - 1];
			}
		}
		else if (dot(normal, way) < 0.0f)
		{
			for (int k = 0; k < 3; k++)
			{
				normal[k] = -normal[k];
			}
		}
		heart = add_vertex(mesh, middle, normal, tangent, torn ? (skin.left + 0.5f * skin.width) / 2048.0f : u, torn ? start : v);
		for (int c = 0; c <= sides; c++)
		{
			float angle = TURN * (float)(c % sides) / (float)sides * (end == 0 ? -1.0f : 1.0f);

			if (torn)
			{
				// (its inside, along the fibers)
				float inside[3] = { middle[0] - ends[end][c % sides][0], middle[1] - ends[end][c % sides][1], middle[2] - ends[end][c % sides][2] };
				float deep = dot(inside, way);

				for (int k = 0; k < 3; k++)
				{
					inside[k] = inside[k] - way[k] * deep + 0.03f * way[k];
				}
				rim[c] = add_vertex(mesh, ends[end][c % sides], inside, tangent, (skin.left + skin.width * (0.3f + 0.4f * (float)c / (float)sides)) / 2048.0f, start - deep / SHEET_TALL);
			}
			else
			{
				rim[c] = add_vertex(mesh, ends[end][c % sides], normal, tangent, u + 0.45f * END_WIDTH / 2048.0f * cosf(angle), v + 0.45f / (float)END_COUNT * sinf(angle));
			}
			if (c > 0 && torn)
			{
				// (hollow: which way it faces is known by its order alone)
				mesh->indices[mesh->index_count++] = heart;
				mesh->indices[mesh->index_count++] = end == 0 ? rim[c - 1] : rim[c];
				mesh->indices[mesh->index_count++] = end == 0 ? rim[c] : rim[c - 1];
			}
			else if (c > 0)
			{
				add_triangle(mesh, heart, rim[c - 1], rim[c]);
			}
		}
	}
}

// A head as they were forged: a low dome, a little askew
static void add_nail(prop_mesh_t *mesh, const rock_wood_t *poles, int count, const float at[3], uint32_t seed)
{
	const float size = 0.0085f;
	float nearest = 1e9f, out[3] = { 0.0f, 0.0f, 1.0f }, base[3], side[3], up[3], position[3], normal[3];
	float v = ((float)END_COUNT - 0.5f) / (float)END_COUNT, u = (2048.0f - 0.5f * END_WIDTH) / 2048.0f;
	uint32_t first, rim[7];

	memcpy(base, at, sizeof(base));
	for (int p = 0; p < count; p++)
	{
		pole_t pole;

		make_pole(&poles[p], &pole);
		for (int i = 0; i < STATIONS; i++)
		{
			float away[3] = { at[0] - pole.middles[i][0], at[1] - pole.middles[i][1], at[2] - pole.middles[i][2] };
			float far = fabsf(sqrtf(dot(away, away)) - pole.radii[i]);

			if (far < nearest)
			{
				nearest = far;
				unit(away);
				memcpy(out, away, sizeof(away));
				for (int k = 0; k < 3; k++)
				{
					base[k] = pole.middles[i][k] + away[k] * pole.radii[i] * 0.985f;
				}
			}
		}
	}
	for (int k = 0; k < 3; k++)
	{
		out[k] += 0.18f * random_signed(seed, (uint32_t)k);
	}
	unit(out);
	cross((float[3]){ 0.0f, 1.0f, 0.0f }, out, side);
	unit(side);
	cross(out, side, up);
	for (int k = 0; k < 3; k++)
	{
		position[k] = base[k] + out[k] * 0.0065f;
	}
	first = add_vertex(mesh, position, out, side, u, v);
	for (int q = 0; q < 7; q++)
	{
		float turn = TURN * (float)q / 7.0f;

		for (int k = 0; k < 3; k++)
		{
			float away = cosf(turn) * side[k] + sinf(turn) * up[k];

			position[k] = base[k] + size * (1.0f + 0.12f * random_signed(seed, 10u + (uint32_t)q)) * away - out[k] * 0.003f;
			normal[k] = away + 0.8f * out[k];
		}
		rim[q] = add_vertex(mesh, position, normal, side, u + 0.02f * cosf(turn), v + 0.02f * sinf(turn));
	}
	for (int q = 0; q < 7; q++)
	{
		add_triangle(mesh, first, rim[q], rim[(q + 1) % 7]);
	}
}

bool poles_grow(planks_t which, const rock_wood_t *poles, int count, const float (*nails)[3], int nail_count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	const poles_sheet_t *sheet = which == PLANKS_WATTLE ? &wattle_sheet : &poles_sheet;

	if (!sheet_mesh_start(mesh, (size_t)count * 3000 + (size_t)nail_count * 16, SHEET_METERS))
	{
		return false;
	}
	if (!sheet_paint(sheet, sheet_texel, SHEET_METERS, SHEET_TALL, size, skin_count(sheet) + END_COUNT, textures))
	{
		prop_mesh_free(mesh);
		return false;
	}
	for (int level = 0; level < PLANKS_LEVELS; level++)
	{
		size_t before = mesh->index_count;

		for (int p = 0; p < count; p++)
		{
			add_pole(mesh, sheet, &poles[p], level);
		}
		for (int n = 0; n < nail_count && level == 0; n++)
		{
			add_nail(mesh, poles, count, nails[n], 4000u + (uint32_t)n);
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, sheet->errors[level]);
		errors[level] = sheet->errors[level];
	}
	return true;
}
