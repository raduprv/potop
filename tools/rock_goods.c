// Things put together: see rock_goods.h

#include <math.h>
#include <string.h>

#include "rock_goods.h"
#include "rock_noise.h"
#include "rock_parts.h"
#include "rock_poles.h"
#include "rock_sheet.h"

#define TURN 6.2831853f

// ---------------------------------------------------------------------------
// The sheet: strips side by side, all its height long (2048ths of 1.28 m)

#define SHEET_METERS 1.28f
#define SHEET_TALL POLES_SHEET_TALL
#define BOARDS 5
#define BOARD_WIDTH 180
#define BOARD_ENDS_LEFT (BOARDS * BOARD_WIDTH)
#define BOARD_ENDS_WIDTH 48
#define IRON_LEFT (BOARD_ENDS_LEFT + BOARD_ENDS_WIDTH)
#define IRON_WIDTH 100
#define STONE_LEFT (IRON_LEFT + IRON_WIDTH)
#define STONE_WIDTH 190
#define ASH_LEFT (STONE_LEFT + STONE_WIDTH)
#define ASH_WIDTH 180
#define ROAST_LEFT (ASH_LEFT + ASH_WIDTH)  // its lower half; over it, burnt wood
#define ROAST_WIDTH 140
#define POLES_LEFT (ROAST_LEFT + ROAST_WIDTH)
#define ASH_RADIUS 0.47f
#define BURNT_FROM (0.5f * SHEET_TALL)
#define SOOTY_FROM (0.5f * SHEET_TALL)

// The boards' kinds
enum { GRAY, WARM, DARK, PALE, PAINTED };

static const poles_sheet_t goods_poles = { SHEET_METERS, POLES_LEFT, true, false, { 1, 1, 0 }, { 40.0f, 290.0f, 0.0f }, { 0.0095f, 1e9f, 1e9f }, { 0.0f, 0.30f }, 1.0f, { 0.0f, 0.004f, 0.010f, 0.022f } };

// x from its middle, s up it (meters)
static texel_t board_texel(int which, float x, float s)
{
	static const float tints[BOARDS][3] = { { 1.0f, 1.0f, 1.0f }, { 0.89f, 0.78f, 0.65f }, { 0.60f, 0.49f, 0.40f }, { 1.08f, 0.98f, 0.82f }, { 0.95f, 0.92f, 0.86f } };
	static const float paint[3] = { 0.215f, 0.370f, 0.430f }, faded[3] = { 0.390f, 0.500f, 0.520f };
	uint32_t seed = 9100u + 41u * (uint32_t)which;
	texel_t texel = plain_board_texel(seed, 0.5f * BOARD_WIDTH * SHEET_METERS / 2048.0f, x, s);

	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= tints[which][k];
	}
	if (which == PAINTED)
	{
		// (what is left of it)
		float worn = 0.55f * noise(x * 34.0f, s * 6.0f, 0.5f, seed + 1u) + 0.35f * noise(x * 150.0f, s * 28.0f, 0.5f, seed + 2u) + 0.20f * noise(x * 420.0f, s * 110.0f, 0.5f, seed + 3u);
		float on = smooth_step(-0.215f, -0.185f, worn - 160.0f * fminf(texel.height + 0.0004f, 0.0f) * -1.0f);
		float coat[3] = { paint[0], paint[1], paint[2] };

		mix(coat, faded, clamped(0.45f + 0.6f * noise(x * 11.0f, s * 3.0f, 0.5f, seed + 4u)));
		for (int k = 0; k < 3; k++)
		{
			coat[k] *= 0.94f + 0.22f * (texel.color[1] / 0.5f - 0.8f);
		}
		mix(texel.color, coat, on);
		texel.height += 0.00025f * on;
		texel.rough -= 0.18f * on;
	}
	return texel;
}

static texel_t iron_texel(float angle, float s)
{
	static const float black[3] = { 0.200f, 0.192f, 0.185f }, bright[3] = { 0.360f, 0.350f, 0.335f }, rust[3] = { 0.365f, 0.215f, 0.125f }, deep[3] = { 0.225f, 0.125f, 0.080f };
	texel_t texel = { .rough = 0.52f };
	float c = 0.0099f * cosf(angle), d = 0.0099f * sinf(angle);
	float dents = facet_noise(c * 85.0f, d * 85.0f, s * 85.0f, 9501u), fine = noise(c * 480.0f, d * 480.0f, s * 480.0f, 9502u);
	float blotch = noise(c * 26.0f, d * 26.0f, s * 20.0f, 9503u) + 0.45f * noise(c * 90.0f, d * 90.0f, s * 80.0f, 9504u) + 0.20f * fine;
	float rusty = smooth_step(0.16f, 0.60f, blotch);

	memcpy(texel.color, black, sizeof(black));
	mix(texel.color, bright, clamped(0.25f + 0.45f * dents));
	mix(texel.color, rust, 0.85f * rusty);
	mix(texel.color, deep, 0.60f * rusty * clamped(0.4f + fine));
	texel.height = 0.0007f * dents + 0.00025f * rusty * (0.5f + fine);
	texel.rough += 0.38f * rusty + 0.06f * fine;
	texel.metal = 0.75f * (1.0f - rusty);
	return texel;
}

// Unrolled as a pole's: the angle round it, s up it. The sheet's upper half is sooty
static texel_t stone_texel(float angle, float s)
{
	static const float gray[3] = { 0.390f, 0.375f, 0.350f }, light[3] = { 0.500f, 0.485f, 0.450f }, dark[3] = { 0.270f, 0.255f, 0.240f }, soot[3] = { 0.095f, 0.088f, 0.082f }, tan[3] = { 0.420f, 0.365f, 0.295f };
	texel_t texel = { .rough = 0.90f };
	float c = 0.060f * cosf(angle), d = 0.060f * sinf(angle);
	float broad = noise(c * 16.0f, d * 16.0f, s * 9.0f, 9601u), speck = noise(c * 260.0f, d * 260.0f, s * 190.0f, 9602u), fine = noise(c * 620.0f, d * 620.0f, s * 420.0f, 9603u);
	float crack = 1.0f - smooth_step(0.0f, 0.05f, fabsf(noise(c * 22.0f, d * 22.0f, s * 12.0f, 9604u) + 0.25f * noise(c * 90.0f, d * 90.0f, s * 50.0f, 9605u)));

	memcpy(texel.color, gray, sizeof(gray));
	mix(texel.color, light, clamped(0.25f + 0.55f * broad + 0.35f * speck));
	mix(texel.color, tan, 0.45f * smooth_step(0.0f, 0.6f, noise(c * 30.0f, d * 30.0f, s * 17.0f, 9606u)));
	mix(texel.color, dark, clamped(0.45f * smooth_step(0.25f, 0.7f, fine) + 0.55f * crack));
	texel.height = 0.0009f * noise(c * 80.0f, d * 80.0f, s * 60.0f, 9607u) + 0.0004f * speck + 0.0002f * fine - 0.0012f * crack;
	mix(texel.color, soot, smooth_step(SOOTY_FROM - 0.02f, SOOTY_FROM + 0.02f, s) * clamped(0.48f + 0.75f * noise(c * 26.0f, d * 26.0f, s * 16.0f, 9608u)));
	return texel;
}

// From the fire's middle (0) out (1), an angle
static texel_t ash_texel(float out, float angle)
{
	static const float ash[3] = { 0.560f, 0.545f, 0.520f }, coal[3] = { 0.060f, 0.055f, 0.052f }, burnt[3] = { 0.155f, 0.125f, 0.098f }, gray[3] = { 0.335f, 0.320f, 0.300f };
	texel_t texel = { .rough = 0.97f };
	float x = out * ASH_RADIUS * cosf(angle), y = out * ASH_RADIUS * sinf(angle);
	float broad = noise(x * 9.0f, y * 9.0f, 0.5f, 9701u) + 0.5f * noise(x * 26.0f, y * 26.0f, 0.5f, 9702u), fine = noise(x * 190.0f, y * 190.0f, 0.5f, 9703u);
	float lumps = noise(x * 52.0f, y * 52.0f, 0.5f, 9704u) + 0.4f * noise(x * 120.0f, y * 120.0f, 0.5f, 9705u);
	float coals = smooth_step(0.28f, 0.36f, lumps);

	memcpy(texel.color, gray, sizeof(gray));
	mix(texel.color, ash, clamped(0.55f + 0.6f * broad));
	mix(texel.color, burnt, smooth_step(0.55f, 0.95f, out + 0.16f * broad));
	mix(texel.color, coal, 0.92f * coals * (1.0f - 0.5f * smooth_step(0.8f, 1.0f, out)));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + 0.16f * fine;
	}
	texel.height = 0.0060f * coals * (0.6f + 0.4f * lumps) + 0.0009f * fine + 0.0020f * broad;
	return texel;
}

static texel_t roast_texel(float angle, float s)
{
	static const float brown[3] = { 0.350f, 0.190f, 0.105f }, gold[3] = { 0.505f, 0.320f, 0.175f }, char_color[3] = { 0.110f, 0.066f, 0.046f }, red[3] = { 0.280f, 0.125f, 0.080f };
	texel_t texel = { .rough = 0.52f };
	float c = 0.045f * cosf(angle), d = 0.045f * sinf(angle);
	float broad = noise(c * 28.0f, d * 28.0f, s * 11.0f, 9801u), grain = noise(c * 170.0f, d * 170.0f, s * 26.0f, 9802u), fine = noise(c * 460.0f, d * 460.0f, s * 200.0f, 9803u);
	float burnt = smooth_step(0.16f, 0.62f, noise(c * 40.0f, d * 40.0f, s * 17.0f, 9804u) + 0.35f * grain);
	float split = 1.0f - smooth_step(0.0f, 0.07f, fabsf(noise(c * 60.0f, d * 60.0f, s * 9.0f, 9805u)));

	memcpy(texel.color, brown, sizeof(brown));
	mix(texel.color, gold, clamped(0.35f + 0.7f * broad + 0.25f * grain));
	mix(texel.color, red, 0.50f * split);
	mix(texel.color, char_color, 0.85f * burnt);
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + 0.18f * fine + 0.12f * grain;
	}
	texel.height = 0.0012f * grain + 0.0005f * fine - 0.0022f * split + 0.0008f * burnt * fine;
	texel.rough += 0.35f * burnt + 0.10f * fine;
	return texel;
}

static texel_t burnt_texel(float angle, float s)
{
	static const float black[3] = { 0.070f, 0.063f, 0.058f }, gray[3] = { 0.400f, 0.385f, 0.365f }, brown[3] = { 0.185f, 0.130f, 0.090f };
	texel_t texel = { .rough = 0.88f };
	float c = 0.045f * cosf(angle), d = 0.045f * sinf(angle);
	float along = fabsf(noise(c * 95.0f, d * 95.0f, s * 9.0f, 9901u)), across = fabsf(noise(c * 38.0f, d * 38.0f, s * 48.0f, 9902u));
	float crack = 1.0f - smooth_step(0.0f, 0.13f, fminf(along, across)), fine = noise(c * 420.0f, d * 420.0f, s * 60.0f, 9903u);
	float white = smooth_step(0.10f, 0.55f, noise(c * 34.0f, d * 34.0f, s * 8.0f, 9904u) + 0.3f * fine);

	memcpy(texel.color, black, sizeof(black));
	mix(texel.color, brown, clamped(0.30f + 0.5f * noise(c * 20.0f, d * 20.0f, s * 3.0f, 9905u)));
	mix(texel.color, gray, 0.62f * white * (1.0f - crack));
	mix(texel.color, black, 0.85f * crack);
	texel.height = -0.0030f * crack + 0.0005f * fine;
	return texel;
}

static texel_t sheet_texel(const void *of, float across, float s)
{
	float place = across * 2048.0f / SHEET_METERS;

	(void)of;
	if (place < BOARD_ENDS_LEFT)
	{
		int which = (int)(place / BOARD_WIDTH);

		return board_texel(which, (place - ((float)which + 0.5f) * BOARD_WIDTH) * SHEET_METERS / 2048.0f, s);
	}
	if (place < IRON_LEFT)
	{
		float high = SHEET_TALL / (float)BOARD_END_KINDS;
		int which = (int)(s / high);

		return board_end_texel(which, (place - BOARD_ENDS_LEFT - 0.5f * BOARD_ENDS_WIDTH) * SHEET_METERS / 2048.0f, s - ((float)which + 0.5f) * high);
	}
	if (place < STONE_LEFT)
	{
		float angle = TURN * (place - IRON_LEFT - part_inset(IRON_WIDTH)) / (IRON_WIDTH - 2.0f * part_inset(IRON_WIDTH));
		texel_t made = iron_texel(angle, s);

		return s > SHEET_TALL - 0.1f ? blended(made, iron_texel(angle, s - SHEET_TALL), smooth_step(SHEET_TALL - 0.1f, SHEET_TALL, s)) : made;
	}
	if (place < ASH_LEFT)
	{
		return stone_texel(TURN * (place - STONE_LEFT - part_inset(STONE_WIDTH)) / (STONE_WIDTH - 2.0f * part_inset(STONE_WIDTH)), s);
	}
	if (place < ROAST_LEFT)
	{
		return ash_texel((place - ASH_LEFT) / ASH_WIDTH, TURN * s / SHEET_TALL);
	}
	if (place < POLES_LEFT)
	{
		float angle = TURN * (place - ROAST_LEFT - part_inset(ROAST_WIDTH)) / (ROAST_WIDTH - 2.0f * part_inset(ROAST_WIDTH));

		return s < BURNT_FROM ? roast_texel(angle, s) : burnt_texel(angle, s);
	}
	return poles_texel(&goods_poles, place, s);
}

// ---------------------------------------------------------------------------
// What they are put together of. A thing is made anew for every level, the
// same each time

// A board from one end's middle to the other's, its wide face looking out,
// its edges worn round, never quite straight
static void board(assembly_t *goods, const float from[3], const float to[3], const float out_in[3], float width, float thick, int kind)
{
	uint32_t seed = hash(goods->seed, goods->drawn++, 11u, 5u);
	int sides = goods->level < 2 ? 8 : 4, rings = goods->level == 0 ? 4 : 2;
	float way[3], out[3], across[3], length, along;
	float bevel = goods->level < 2 ? fminf(0.0032f + 0.0020f * random_of(seed, 1u), 0.22f * thick) : 0.0f;
	float start = SHEET_TALL * random_of(seed, 2u), strip = BOARD_WIDTH * SHEET_METERS / 2048.0f - 0.003f;
	float scale = fminf(strip / width, 1.0f), window = (strip - width * scale) * 0.5f * random_signed(seed, 3u);
	float middle = ((float)kind + 0.5f) * BOARD_WIDTH;
	float ends[2][8][3];

	for (int k = 0; k < 3; k++)
	{
		way[k] = to[k] - from[k];
	}
	length = sqrtf(dot(way, way));
	unit(way);
	along = dot(out_in, way);
	for (int k = 0; k < 3; k++)
	{
		out[k] = out_in[k] - way[k] * along;
	}
	unit(out);
	cross(out, way, across);
	for (int side = 0; side < sides; side++)
	{
		// (round it: its face, a worn edge, its narrow side, a worn edge, its back..)
		float x[2], y[2], normal[3], tangent[3], n[2], place[2];
		uint32_t before[2] = { 0, 0 };
		float half_wide = 0.5f * width, half_thick = 0.5f * thick;
		int quarter = sides == 8 ? side / 2 : side;
		bool worn = sides == 8 && side % 2 == 1;
		static const float turns[4][2] = { { 1.0f, 0.0f }, { 0.0f, -1.0f }, { -1.0f, 0.0f }, { 0.0f, 1.0f } }; // (out, across)
		float next[2] = { turns[(quarter + 1) % 4][0], turns[(quarter + 1) % 4][1] }, now[2] = { turns[quarter][0], turns[quarter][1] };

		if (worn)
		{
			// (from the end of this face to the start of the next)
			y[0] = now[0] * half_thick + next[0] * (half_thick - bevel);
			x[0] = now[1] * half_wide + next[1] * (half_wide - bevel);
			y[1] = now[0] * (half_thick - bevel) + next[0] * half_thick;
			x[1] = now[1] * (half_wide - bevel) + next[1] * half_wide;
			n[0] = now[0] + next[0];
			n[1] = now[1] + next[1];
		}
		else
		{
			// (tangent: normal x way)
			y[0] = now[0] * half_thick - next[0] * (half_thick - bevel);
			x[0] = now[1] * half_wide - next[1] * (half_wide - bevel);
			y[1] = now[0] * half_thick + next[0] * (half_thick - bevel);
			x[1] = now[1] * half_wide + next[1] * (half_wide - bevel);
			n[0] = now[0];
			n[1] = now[1];
		}
		for (int k = 0; k < 3; k++)
		{
			normal[k] = out[k] * n[0] + across[k] * n[1];
		}
		unit(normal);
		cross(normal, way, tangent);
		for (int c = 0; c < 2; c++)
		{
			// (across the strip as across the board; a narrow side is the strip's own edge)
			float corner[3], off;

			for (int k = 0; k < 3; k++)
			{
				corner[k] = out[k] * y[c] + across[k] * x[c];
			}
			off = quarter % 2 == 0 && !worn ? dot(corner, tangent) : (dot(corner, tangent) + (quarter < 2 ? 1.0f : -1.0f) * (half_wide - half_thick) * 0.98f);
			place[c] = middle + (window + fminf(fmaxf(off, -half_wide), half_wide) * scale) * 2048.0f / SHEET_METERS;
		}
		if (fabsf(place[1] - place[0]) < 1.0f)
		{
			place[1] = place[0] + 2.0f;
		}
		for (int r = 0; r < rings; r++)
		{
			float t = (float)r / (float)(rings - 1);
			uint32_t made[2];

			for (int c = 0; c < 2; c++)
			{
				float at[3], s = length * t;
				// (its ends not sawn square, its middle a little out of line)
				float uneven = (r == 0 || r == rings - 1) ? 0.0035f * random_signed(seed, r == 0 ? 5u : 6u) * x[c] / half_wide : 0.0f;
				float bend = goods->level == 0 ? 0.0020f * sinf(0.5f * TURN * t) * random_signed(seed, 7u) + (r > 0 && r < rings - 1 ? 0.0007f * random_signed(seed, 20u + (uint32_t)r) : 0.0f) : 0.0f;
				float waist = goods->level == 0 && r > 0 && r < rings - 1 ? 1.0f + 0.012f * random_signed(seed, 30u + (uint32_t)r) : 1.0f;

				for (int k = 0; k < 3; k++)
				{
					at[k] = from[k] + way[k] * (s + uneven) + out[k] * (y[c] + bend) + across[k] * x[c] * waist;
				}
				if (r == 0 || r == rings - 1)
				{
					memcpy(ends[r == 0 ? 0 : 1][sides == 8 ? (worn ? side : side) : side], at, sizeof(at));
				}
				made[c] = part_vertex(goods, at, normal, tangent, place[c], start + s);
			}
			if (r > 0)
			{
				add_quad(goods->mesh, before[0], before[1], made[1], made[0]);
			}
			before[0] = made[0];
			before[1] = made[1];
		}
	}
	for (int end = 0; end < 2; end++)
	{
		float normal[3], high = SHEET_TALL / (float)BOARD_END_KINDS, tangent[3], lift[3];
		int which = (int)(hash(seed, (uint32_t)end, 1u, 2u) % BOARD_END_KINDS);
		uint32_t rim[8];
		float fit = fminf(1.0f, 0.026f / thick);

		for (int k = 0; k < 3; k++)
		{
			normal[k] = end == 0 ? -way[k] : way[k];
			// (the tile's across: the board's thickness)
			tangent[k] = out[k];
		}
		cross(tangent, normal, lift);
		for (int c = 0; c < sides; c++)
		{
			float off[3];

			for (int k = 0; k < 3; k++)
			{
				off[k] = ends[end][c][k] - (end == 0 ? from[k] : to[k]);
			}
			rim[c] = part_vertex(goods, ends[end][c], normal, tangent, BOARD_ENDS_LEFT + 0.5f * BOARD_ENDS_WIDTH + dot(off, tangent) * fit * 2048.0f / SHEET_METERS,
				((float)which + 0.5f) * high + fminf(fmaxf(dot(off, lift), -0.10f), 0.10f));
		}
		for (int c = 2; c < sides; c++)
		{
			add_triangle(goods->mesh, rim[0], rim[c - 1], rim[c]);
		}
	}
}

// A nail's or a rivet's head
static void rivet(assembly_t *goods, float x, float y, float z, const float out_in[3], float size)
{
	float out[3] = { out_in[0], out_in[1], out_in[2] }, side[3], up[3], at[3], normal[3], s = SHEET_TALL * part_chance(goods), middle = IRON_LEFT + 0.5f * IRON_WIDTH;
	uint32_t top, rim[7];

	if (goods->level > 1)
	{
		return;
	}
	unit(out);
	cross(fabsf(out[1]) > 0.8f ? (float[3]){ 1.0f, 0.0f, 0.0f } : (float[3]){ 0.0f, 1.0f, 0.0f }, out, side);
	unit(side);
	cross(out, side, up);
	at[0] = x + out[0] * size * 0.55f;
	at[1] = y + out[1] * size * 0.55f;
	at[2] = z + out[2] * size * 0.55f;
	top = part_vertex(goods, at, out, side, middle, s);
	for (int q = 0; q < 7; q++)
	{
		float turn = TURN * (float)q / 7.0f, away[3];

		for (int k = 0; k < 3; k++)
		{
			away[k] = cosf(turn) * side[k] + sinf(turn) * up[k];
			normal[k] = away[k] + 0.7f * out[k];
		}
		at[0] = x + away[0] * size - out[0] * 0.002f;
		at[1] = y + away[1] * size - out[1] * 0.002f;
		at[2] = z + away[2] * size - out[2] * 0.002f;
		rim[q] = part_vertex(goods, at, normal, side, middle + 8.0f * cosf(turn), s + 0.005f * sinf(turn));
	}
	for (int q = 0; q < 7; q++)
	{
		add_triangle(goods->mesh, top, rim[q], rim[(q + 1) % 7]);
	}
}

// Flat iron laid along a path: out: which way each place of it looks
static void strap(assembly_t *goods, const float (*path)[3], const float (*outs)[3], int count, float width, float thick)
{
	float s = SHEET_TALL * part_chance(goods), middle = IRON_LEFT + 0.5f * IRON_WIDTH, half = 0.5f * width, texels = 2048.0f / SHEET_METERS;

	for (int i = 0; i + 1 < count; i++)
	{
		float way[3], across[3], back[3], length;
		float corners[2][2][2][3];             // which end, which side, on top or under

		for (int k = 0; k < 3; k++)
		{
			way[k] = path[i + 1][k] - path[i][k];
		}
		length = sqrtf(dot(way, way));
		for (int e = 0; e < 2; e++)
		{
			cross(outs[i + e], way, across);
			unit(across);
			for (int k = 0; k < 3; k++)
			{
				for (int c = 0; c < 2; c++)
				{
					corners[e][c][0][k] = path[i + e][k] + across[k] * half * (c == 0 ? 1.0f : -1.0f) + outs[i + e][k] * thick;
					corners[e][c][1][k] = path[i + e][k] + across[k] * half * (c == 0 ? 1.0f : -1.0f) - outs[i + e][k] * 0.001f;
				}
				back[k] = -across[k];
			}
		}
		{
			uint32_t made[4];
			// (outs x way = across; its u grows along normal x way: across)
			made[0] = part_vertex(goods, corners[0][1][0], outs[i], across, middle - half * texels, s);
			made[1] = part_vertex(goods, corners[0][0][0], outs[i], across, middle + half * texels, s);
			made[2] = part_vertex(goods, corners[1][0][0], outs[i + 1], across, middle + half * texels, s + length);
			made[3] = part_vertex(goods, corners[1][1][0], outs[i + 1], across, middle - half * texels, s + length);
			add_quad(goods->mesh, made[0], made[1], made[2], made[3]);
		}
		for (int c = 0; c < 2 && goods->level < 2; c++)
		{
			const float faces[4][3] = {
				{ corners[0][c][0][0], corners[0][c][0][1], corners[0][c][0][2] }, { corners[0][c][1][0], corners[0][c][1][1], corners[0][c][1][2] },
				{ corners[1][c][1][0], corners[1][c][1][1], corners[1][c][1][2] }, { corners[1][c][0][0], corners[1][c][0][1], corners[1][c][0][2] } };
			float tangent[3];
			const float places[4][2] = { { middle, s }, { middle + 6.0f, s }, { middle + 6.0f, s + length }, { middle, s + length } };

			cross(c == 0 ? across : back, way, tangent);
			part_face(goods, faces, c == 0 ? across : back, tangent, places);
		}
		s += length;
	}
}

static void straight_strap(assembly_t *goods, float ax, float ay, float az, float bx, float by, float bz, const float out[3], float width, float thick)
{
	const float path[2][3] = { { ax, ay, az }, { bx, by, bz } }, outs[2][3] = { { out[0], out[1], out[2] }, { out[0], out[1], out[2] } };

	strap(goods, path, outs, 2, width, thick);
}

// A round pole of rock_poles.h's, in this place
static void pole(assembly_t *goods, const float (*path)[4], int count, wood_end_t first, wood_end_t last, float rough)
{
	rock_wood_t plan;

	rock_wood_defaults(&plan);
	plan.board = false;
	plan.point_count = count;
	plan.ends[0] = first;
	plan.ends[1] = last;
	plan.rough = rough;
	plan.seed = hash(goods->seed, goods->drawn++, 5u, 1u) % 100000u;
	for (int i = 0; i < count; i++)
	{
		part_placed(goods, path[i], plan.points[i]);
		plan.points[i][3] = path[i][3];
	}
	add_pole(goods->mesh, &goods_poles, &plan, goods->level);
}

static void rope(assembly_t *goods, const float (*path)[3], int count)
{
	float with[WOOD_MAX_POINTS][4];

	for (int i = 0; i < count; i++)
	{
		memcpy(with[i], path[i], sizeof(path[i]));
		with[i][3] = 0.0070f;
	}
	pole(goods, (const float (*)[4])with, count, WOOD_CUT, WOOD_CUT, 0.0f);
}

// Wound round something along way
static void lashing(assembly_t *goods, const float at[3], const float way_in[3], float radius)
{
	float path[15][3], way[3] = { way_in[0], way_in[1], way_in[2] }, side[3], up[3];

	unit(way);
	cross(way, fabsf(way[1]) > 0.8f ? (float[3]){ 1.0f, 0.0f, 0.0f } : (float[3]){ 0.0f, 1.0f, 0.0f }, side);
	unit(side);
	cross(way, side, up);
	for (int i = 0; i < 15; i++)
	{
		float angle = TURN * (float)i / 7.0f, along = 0.014f * ((float)i / 7.0f - 1.0f);

		for (int k = 0; k < 3; k++)
		{
			path[i][k] = at[k] + radius * (cosf(angle) * side[k] + sinf(angle) * up[k]) + way[k] * along;
		}
	}
	rope(goods, (const float (*)[3])path, 15);
}

// A stone: a ball knocked flat here and there
static void stone(assembly_t *goods, float x, float y, float z, float size, bool sooty)
{
	int across = goods->level == 0 ? 16 : (goods->level == 1 ? 10 : 6), high = across / 2;
	uint32_t seed = hash(goods->seed, goods->drawn++, 7u, 2u);
	float turn = TURN * random_of(seed, 1u), wide[3] = { 1.0f + 0.35f * random_of(seed, 2u), 0.72f + 0.25f * random_of(seed, 3u), 0.80f + 0.25f * random_of(seed, 4u) };
	float start = (sooty ? SOOTY_FROM + 0.05f : 0.05f) + 0.70f * random_of(seed, 5u);
	uint32_t rows[2][17];

	for (int j = 0; j <= high; j++)
	{
		for (int i = 0; i <= across; i++)
		{
			float spots[3][3], normal[3], one[3], other[3], tangent[3];

			// (the place itself, one beside it and one over it: its slope)
			for (int q = 0; q < 3; q++)
			{
				float angle = TURN * (float)(i % across) / (float)across + (q == 1 ? 0.15f : 0.0f), up = 0.5f * TURN * ((float)j / (float)high - 0.5f) + (q == 2 ? 0.15f : 0.0f);
				float way[3] = { cosf(up) * sinf(angle), sinf(up), cosf(up) * cosf(angle) }, away = 1.0f + 0.10f * noise(way[0] * 2.2f, way[1] * 2.2f, way[2] * 2.2f, seed + 1u), placed_x, placed_z;

				for (int cut = 0; cut < 7; cut++)
				{
					float flat[3] = { random_signed(seed, 40u + 3u * (uint32_t)cut), random_signed(seed, 41u + 3u * (uint32_t)cut), random_signed(seed, 42u + 3u * (uint32_t)cut) }, facing;

					unit(flat);
					facing = dot(flat, way);
					if (facing > 0.1f)
					{
						away = fminf(away, (0.72f + 0.16f * random_of(seed, 70u + (uint32_t)cut)) / facing + 0.02f);
					}
				}
				placed_x = way[0] * away * wide[0];
				placed_z = way[2] * away * wide[2];
				spots[q][0] = x + size * (placed_x * cosf(turn) + placed_z * sinf(turn));
				spots[q][1] = y + size * way[1] * away * wide[1];
				spots[q][2] = z + size * (placed_z * cosf(turn) - placed_x * sinf(turn));
			}
			for (int k = 0; k < 3; k++)
			{
				one[k] = spots[1][k] - spots[0][k];
				other[k] = spots[2][k] - spots[0][k];
			}
			cross(one, other, normal);
			memcpy(tangent, one, sizeof(one));
			if (j == 0 || j == high)
			{
				normal[0] = normal[2] = 0.0f;
				normal[1] = j == 0 ? -1.0f : 1.0f;
				tangent[0] = 1.0f;
				tangent[1] = tangent[2] = 0.0f;
			}
			rows[1][i] = part_vertex(goods, spots[0], normal, tangent, STONE_LEFT + part_inset(STONE_WIDTH) + (STONE_WIDTH - 2.0f * part_inset(STONE_WIDTH)) * (float)i / (float)across, start + 3.0f * size * (float)j / (float)high * 0.8f);
		}
		for (int i = 0; j > 0 && i < across; i++)
		{
			add_quad(goods->mesh, rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]);
		}
		memcpy(rows[0], rows[1], sizeof(rows[0]));
	}
}

// A board's piece with a hole through it, flat: right and up: its half sides, out: half as thick
typedef void (*hole_t)(float angle, float out[2]);

static void round_hole(float angle, float out[2])
{
	out[0] = 0.125f * cosf(angle);
	out[1] = 0.150f * sinf(angle);
}

static void heart_hole(float angle, float out[2])
{
	// (what it is cut by the angle, from a place inside it)
	float x = 16.0f * powf(sinf(angle), 3.0f), y = 13.0f * cosf(angle) - 5.0f * cosf(2.0f * angle) - 2.0f * cosf(3.0f * angle) - cosf(4.0f * angle);

	out[0] = 0.0043f * x;
	out[1] = 0.0043f * (y + 1.5f);
}

static void hole_plate(assembly_t *goods, const float at[3], const float right_in[3], const float up_in[3], float half_wide, float half_high, float thick, hole_t hole, int kind)
{
	const int count = goods->level == 0 ? 32 : (goods->level == 1 ? 16 : 8);
	float right[3] = { right_in[0], right_in[1], right_in[2] }, up[3] = { up_in[0], up_in[1], up_in[2] }, out[3];
	float middle = ((float)kind + 0.5f) * BOARD_WIDTH, texels = fminf(2048.0f / SHEET_METERS, 0.47f * BOARD_WIDTH / half_wide), start = SHEET_TALL * part_chance(goods);
	float holes[33][2], rims[33][2];

	cross(right, up, out);
	for (int i = 0; i <= count; i++)
	{
		float away;

		hole(TURN * (float)(i % count) / (float)count, holes[i]);
		// (out from there to the edge)
		away = fminf(half_wide / fmaxf(fabsf(holes[i][0]), 1e-5f), half_high / fmaxf(fabsf(holes[i][1]), 1e-5f));
		rims[i][0] = holes[i][0] * away;
		rims[i][1] = holes[i][1] * away;
	}
	for (int face = 0; face < 2; face++)
	{
		float side = face == 0 ? 1.0f : -1.0f, normal[3], tangent[3];

		for (int k = 0; k < 3; k++)
		{
			normal[k] = out[k] * side;
			tangent[k] = right[k] * side;
		}
		for (int i = 0; i < count; i++)
		{
			const float *spots[4] = { holes[i], rims[i], rims[i + 1], holes[i + 1] };
			float corners[4][3], places[4][2];

			for (int c = 0; c < 4; c++)
			{
				for (int k = 0; k < 3; k++)
				{
					corners[c][k] = at[k] + right[k] * spots[c][0] + up[k] * spots[c][1] + normal[k] * 0.5f * thick;
				}
				places[c][0] = middle + spots[c][0] * side * texels;
				places[c][1] = start + spots[c][1];
			}
			part_face(goods, (const float (*)[3])corners, normal, tangent, (const float (*)[2])places);
			// (the corners the ring of quads cuts off)
			if ((fabsf(fabsf(rims[i][0]) - half_wide) > 1e-4f) != (fabsf(fabsf(rims[i + 1][0]) - half_wide) > 1e-4f) || (fabsf(fabsf(rims[i][1]) - half_high) > 1e-4f) != (fabsf(fabsf(rims[i + 1][1]) - half_high) > 1e-4f))
			{
				float corner[2] = { (rims[i][0] + rims[i + 1][0]) > 0.0f ? half_wide : -half_wide, (rims[i][1] + rims[i + 1][1]) > 0.0f ? half_high : -half_high };
				const float *trio[3] = { rims[i], corner, rims[i + 1] };
				uint32_t made[3];

				for (int c = 0; c < 3; c++)
				{
					float spot[3];

					for (int k = 0; k < 3; k++)
					{
						spot[k] = at[k] + right[k] * trio[c][0] + up[k] * trio[c][1] + normal[k] * 0.5f * thick;
					}
					made[c] = part_vertex(goods, spot, normal, tangent, middle + trio[c][0] * side * texels, start + trio[c][1]);
				}
				add_triangle(goods->mesh, made[0], made[1], made[2]);
			}
		}
	}
	for (int i = 0; i < count; i++)
	{
		// (through it)
		float corners[4][3], normal[3], tangent[3], in[2] = { -(holes[i][0] + holes[i + 1][0]), -(holes[i][1] + holes[i + 1][1]) };
		const float places[4][2] = { { middle, start }, { middle + 20.0f, start }, { middle + 20.0f, start + 0.02f }, { middle, start + 0.02f } };

		for (int k = 0; k < 3; k++)
		{
			corners[0][k] = at[k] + right[k] * holes[i][0] + up[k] * holes[i][1] + out[k] * 0.5f * thick;
			corners[1][k] = corners[0][k] - out[k] * thick;
			corners[3][k] = at[k] + right[k] * holes[i + 1][0] + up[k] * holes[i + 1][1] + out[k] * 0.5f * thick;
			corners[2][k] = corners[3][k] - out[k] * thick;
			normal[k] = right[k] * in[0] + up[k] * in[1];
			tangent[k] = -out[k];
		}
		part_face(goods, (const float (*)[3])corners, normal, tangent, places);
	}
}

static const float RIGHT[3] = { 1.0f, 0.0f, 0.0f }, LEFT[3] = { -1.0f, 0.0f, 0.0f }, UP[3] = { 0.0f, 1.0f, 0.0f }, DOWN[3] = { 0.0f, -1.0f, 0.0f }, FRONT[3] = { 0.0f, 0.0f, 1.0f }, BACK[3] = { 0.0f, 0.0f, -1.0f };

static void plank(assembly_t *goods, float ax, float ay, float az, float bx, float by, float bz, const float out[3], float width, float thick, int kind)
{
	board(goods, (float[3]){ ax, ay, az }, (float[3]){ bx, by, bz }, out, width, thick, kind);
}

// ---------------------------------------------------------------------------
// The things

static void make_bench(assembly_t *goods)
{
	const float high = 0.47f, half = 0.86f;

	for (int k = 0; k < 3; k++)
	{
		float z = 0.116f * (float)(k - 1), a = half + 0.012f * part_any(goods), b = half + 0.012f * part_any(goods);

		plank(goods, -a, high - 0.02f + 0.002f * part_any(goods), z, b, high - 0.02f + 0.002f * part_any(goods), z, UP, 0.111f, 0.040f, k == 1 ? WARM : GRAY);
		for (int side = -1; side <= 1; side += 2)
		{
			rivet(goods, 0.62f * (float)side + 0.006f * part_any(goods), high, z - 0.024f, UP, 0.0058f);
			rivet(goods, 0.62f * (float)side + 0.006f * part_any(goods), high, z + 0.026f, UP, 0.0058f);
		}
	}
	for (int side = -1; side <= 1; side += 2)
	{
		float s = (float)side;

		plank(goods, 0.62f * s, high - 0.065f, -0.165f, 0.62f * s, high - 0.065f, 0.165f, RIGHT, 0.055f, 0.050f, GRAY);
		for (int leg = -1; leg <= 1; leg += 2)
		{
			plank(goods, 0.71f * s, 0.0f, 0.175f * (float)leg, 0.655f * s, high - 0.042f, 0.105f * (float)leg, RIGHT, 0.060f, 0.052f, GRAY);
		}
		plank(goods, 0.685f * s, 0.17f, -0.165f, 0.685f * s, 0.17f, 0.165f, RIGHT, 0.050f, 0.028f, WARM);
	}
	plank(goods, -0.70f, 0.185f, 0.0f, 0.70f, 0.185f, 0.0f, FRONT, 0.060f, 0.028f, GRAY);
}

// Half a trunk, its flat side up
static void half_log(assembly_t *goods, float half, float high, float radius)
{
	const int rings = goods->level == 0 ? 15 : (goods->level == 1 ? 6 : 3), sides = goods->level == 0 ? 12 : (goods->level == 1 ? 7 : 4);
	uint32_t seed = hash(goods->seed, goods->drawn++, 8u, 8u), under[13] = { 0 }, now[13], flat_under[4] = { 0 }, flat_now[4];
	float skin_left = POLES_LEFT + 40.0f, skin_width = 290.0f;

	for (int j = 0; j < rings; j++)
	{
		float t = (float)j / (float)(rings - 1), x = -half + 2.0f * half * t, rim[13][3];
		float thick = radius * (1.06f - 0.12f * t), top = high + 0.004f * noise(x * 3.0f, 0.5f, 0.5f, seed), bend = 0.018f * sinf(0.5f * TURN * t);

		for (int c = 0; c <= sides; c++)
		{
			float angle = 0.5f * TURN * (float)c / (float)sides, away = thick * (1.0f + 0.07f * noise(cosf(angle) * 1.3f, sinf(angle) * 1.3f, x * 2.6f, seed + 1u));
			float normal[3] = { 0.0f, -sinf(angle), -cosf(angle) }, tangent[3] = { 0.0f, -cosf(angle), sinf(angle) }, uneven = j == 0 || j == rings - 1 ? 0.012f * noise(cosf(angle), sinf(angle), (float)j, seed + 2u) : 0.0f;

			rim[c][0] = x + uneven;
			rim[c][1] = top - away * sinf(angle);
			rim[c][2] = -away * cosf(angle) + bend;
			now[c] = part_vertex(goods, rim[c], normal, tangent, skin_left + 1.5f + (skin_width - 3.0f) * (float)c / (float)sides, 0.3f + x + half);
		}
		for (int c = 0; c < 4; c++)
		{
			// (hewn, a little hollow; its u: up x way, back to front turned)
			float across = (float)c / 3.0f, spot[3] = { x, top - 0.006f * (c == 1 || c == 2 ? 1.0f : 0.0f) + 0.003f * noise(x * 7.0f, across * 3.0f, 0.5f, seed + 3u), rim[0][2] + (rim[sides][2] - rim[0][2]) * across };

			flat_now[c] = part_vertex(goods, spot, (float[3]){ 0.02f * noise(x * 7.0f, across * 3.0f, 0.5f, seed + 4u), 1.0f, 0.05f * (across - 0.5f) }, BACK, (GRAY + 0.5f) * BOARD_WIDTH + (0.5f - across) * (BOARD_WIDTH - 4.0f), 0.2f + x + half);
		}
		if (j > 0)
		{
			for (int c = 0; c < sides; c++)
			{
				add_quad(goods->mesh, under[c], under[c + 1], now[c + 1], now[c]);
			}
			for (int c = 0; c < 3; c++)
			{
				add_quad(goods->mesh, flat_under[c], flat_under[c + 1], flat_now[c + 1], flat_now[c]);
			}
		}
		if (j == 0 || j == rings - 1)
		{
			const float *normal = j == 0 ? LEFT : RIGHT;
			float v = ((float)(j == 0 ? 2 : 5) + 0.5f) / (float)POLES_END_COUNT * SHEET_TALL, across = j == 0 ? 1.0f : -1.0f;
			uint32_t made[13], heart = part_vertex(goods, (float[3]){ x, top, bend }, normal, (float[3]){ 0.0f, 0.0f, across }, 2048.0f - 0.5f * POLES_END_WIDTH, v);

			for (int c = 0; c <= sides; c++)
			{
				made[c] = part_vertex(goods, rim[c], normal, (float[3]){ 0.0f, 0.0f, across }, 2048.0f - 0.5f * POLES_END_WIDTH + across * (rim[c][2] - bend) / thick * 0.44f * POLES_END_WIDTH, v + (rim[c][1] - top) / thick * 0.44f * SHEET_TALL / (float)POLES_END_COUNT);
				if (c > 0)
				{
					add_triangle(goods->mesh, heart, made[c - 1], made[c]);
				}
			}
		}
		memcpy(under, now, sizeof(under));
		memcpy(flat_under, flat_now, sizeof(flat_under));
	}
}

static void make_log_bench(assembly_t *goods)
{
	half_log(goods, 0.92f, 0.45f, 0.185f);
	for (int side = -1; side <= 1; side += 2)
	{
		float x = 0.56f * (float)side + 0.02f * part_any(goods), r = 0.145f + 0.006f * part_any(goods);
		const float path[3][4] = { { x - 0.015f, r - 0.012f, -0.25f, r }, { x, r - 0.012f, 0.0f, r }, { x + 0.02f, r - 0.012f, 0.26f, r * 0.96f } };

		pole(goods, path, 3, WOOD_CUT, WOOD_CUT, 1.0f);
	}
}

static void make_outhouse(assembly_t *goods, const float base[3])
{
	const float half_x = 0.60f, half_z = 0.66f, front = 2.36f, back = 2.06f, wall = 0.022f;
	const float door_half = 0.335f, door_high = 1.90f;
	const float levels[3] = { 0.32f, 1.10f, 1.86f };

	// Its frame
	for (int x = -1; x <= 1; x += 2)
	{
		plank(goods, (half_x - 0.04f) * (float)x, -0.10f, half_z - 0.04f, (half_x - 0.04f) * (float)x, front - 0.03f, half_z - 0.04f, FRONT, 0.080f, 0.078f, GRAY);
		plank(goods, (half_x - 0.04f) * (float)x, -0.10f, -half_z + 0.04f, (half_x - 0.04f) * (float)x, back - 0.03f, -half_z + 0.04f, FRONT, 0.080f, 0.078f, GRAY);
		plank(goods, (door_half + 0.03f) * (float)x, 0.0f, half_z - 0.045f, (door_half + 0.03f) * (float)x, front - 0.05f, half_z - 0.045f, FRONT, 0.060f, 0.055f, GRAY);
		for (int k = 0; k < 3; k++)
		{
			plank(goods, (half_x - 0.035f) * (float)x, levels[k], -half_z + 0.08f, (half_x - 0.035f) * (float)x, levels[k], half_z - 0.08f, x < 0 ? LEFT : RIGHT, 0.070f, 0.045f, GRAY);
		}
	}
	for (int k = 0; k < 3; k++)
	{
		plank(goods, -half_x + 0.08f, levels[k], -half_z + 0.035f, half_x - 0.08f, levels[k], -half_z + 0.035f, BACK, 0.070f, 0.045f, GRAY);
	}
	plank(goods, -half_x + 0.08f, front - 0.07f, half_z - 0.04f, half_x - 0.08f, front - 0.07f, half_z - 0.04f, FRONT, 0.080f, 0.050f, GRAY);
	plank(goods, -door_half, door_high + 0.045f, half_z - 0.04f, door_half, door_high + 0.045f, half_z - 0.04f, FRONT, 0.070f, 0.050f, GRAY);
	// Its walls: boards on end, up to the roof
	for (int x = -1; x <= 1; x += 2)
	{
		for (int k = 0; k < 11; k++)
		{
			float z = -half_z + 0.06f + 0.120f * (float)k, high = back + (front - back) * (z + half_z) / (2.0f * half_z) - 0.004f;
			float at = (half_x + 0.5f * wall) * (float)x, lean = 0.004f * part_any(goods);
			int kind = part_chance(goods) < 0.25f ? WARM : (part_chance(goods) < 0.2f ? DARK : GRAY);

			plank(goods, at, 0.03f + 0.025f * part_chance(goods), z + lean, at, high, z - lean, x < 0 ? LEFT : RIGHT, 0.1125f + 0.003f * part_any(goods), wall, kind);
			for (int n = 0; n < 3; n++)
			{
				rivet(goods, at + 0.5f * wall * (float)x, levels[n] + 0.012f * part_any(goods), z + 0.018f * part_any(goods), x < 0 ? LEFT : RIGHT, 0.0055f);
			}
		}
	}
	for (int k = 0; k < 10; k++)
	{
		float x = -half_x + 0.06f + 0.120f * (float)k, lean = 0.004f * part_any(goods);

		plank(goods, x + lean, 0.03f + 0.025f * part_chance(goods), -half_z - 0.5f * wall, x - lean, back - 0.006f, -half_z - 0.5f * wall, BACK, 0.1125f + 0.003f * part_any(goods), wall, part_chance(goods) < 0.3f ? WARM : GRAY);
		for (int n = 0; n < 3; n++)
		{
			rivet(goods, x + 0.018f * part_any(goods), levels[n] + 0.012f * part_any(goods), -half_z - wall, BACK, 0.0055f);
		}
	}
	for (int side = -1; side <= 1; side += 2)
	{
		for (int k = 0; k < 2; k++)
		{
			plank(goods, (door_half + 0.067f + 0.128f * (float)k) * (float)side, 0.04f, half_z + 0.5f * wall, (door_half + 0.067f + 0.128f * (float)k) * (float)side, front - 0.004f, half_z + 0.5f * wall, FRONT, 0.122f, wall, k == 0 ? GRAY : WARM);
		}
	}
	for (int k = 0; k < 3; k++)
	{
		plank(goods, -door_half - 0.004f, door_high + 0.075f + 0.122f * (float)k, half_z + 0.5f * wall, door_half + 0.004f, door_high + 0.075f + 0.122f * (float)k, half_z + 0.5f * wall, FRONT, 0.118f, wall, GRAY);
	}
	// Its roof: boards down the slope, others over where they meet
	for (int k = 0; k < 13; k++)
	{
		bool over = k >= 7;
		float x = over ? -0.60f + 0.24f * (float)(k - 7) : -0.72f + 0.24f * (float)k, slope = (front - back) / (2.0f * half_z), lift = over ? 0.040f : 0.014f;
		float from = -half_z - 0.17f - 0.02f * part_chance(goods), to = half_z + 0.23f + 0.02f * part_chance(goods);

		plank(goods, x, back + slope * (from + half_z) + lift, from, x, back + slope * (to + half_z) + lift, to, (float[3]){ 0.0f, 1.0f, -slope }, 0.165f, 0.024f, part_chance(goods) < 0.35f ? DARK : GRAY);
	}
	// Its floor, its seat
	for (int k = 0; k < 9; k++)
	{
		plank(goods, -half_x + 0.02f, 0.035f, half_z - 0.09f - 0.120f * (float)k, half_x - 0.02f, 0.035f, half_z - 0.09f - 0.120f * (float)k, UP, 0.116f, 0.026f, GRAY);
	}
	for (int k = 0; k < 4; k++)
	{
		plank(goods, -half_x + 0.02f, 0.105f + 0.108f * (float)k, -0.10f, half_x - 0.02f, 0.105f + 0.108f * (float)k, -0.10f, FRONT, 0.104f, 0.022f, WARM);
	}
	hole_plate(goods, (float[3]){ 0.0f, 0.535f, -0.345f }, RIGHT, BACK, 0.21f, 0.27f, 0.030f, round_hole, WARM);
	for (int side = -1; side <= 1; side += 2)
	{
		for (int k = 0; k < 3; k++)
		{
			plank(goods, (0.272f + 0.118f * (float)k) * (float)side, 0.535f, -0.615f, (0.272f + 0.118f * (float)k) * (float)side, 0.535f, -0.075f, UP, 0.114f, 0.030f, WARM);
		}
	}
	// Its door, ajar, on its left side's hinges
	part_stand(goods, (float[3]){ base[0], base[1], base[2] }, -door_half + 0.006f, 0.0f, half_z + 0.5f * wall + 0.004f, -0.42f, 0.0f);
	for (int k = 0; k < 6; k++)
	{
		float x = 0.055f + 0.1105f * (float)k, low = 0.055f + 0.006f * part_chance(goods);

		if (k == 2 || k == 3)
		{
			plank(goods, x, low, 0.0f, x, 1.44f, 0.0f, FRONT, 0.1085f, wall, PAINTED);
			plank(goods, x, 1.66f, 0.0f, x, door_high - 0.01f, 0.0f, FRONT, 0.1085f, wall, PAINTED);
		}
		else
		{
			plank(goods, x, low, 0.0f, x, door_high - 0.01f, 0.0f, FRONT, 0.1085f, wall, PAINTED);
		}
	}
	hole_plate(goods, (float[3]){ 0.33125f, 1.55f, 0.0f }, RIGHT, UP, 0.1095f, 0.1095f, wall, heart_hole, PAINTED);
	for (int k = 0; k < 2; k++)
	{
		float y = k == 0 ? 0.36f : 1.36f;

		plank(goods, 0.03f, y, -0.024f, 0.64f, y, -0.024f, BACK, 0.105f, 0.024f, GRAY);
		straight_strap(goods, -0.02f, y, 0.5f * wall, 0.40f, y, 0.5f * wall, FRONT, 0.034f, 0.005f);
		for (int n = 0; n < 4; n++)
		{
			rivet(goods, 0.05f + 0.11f * (float)n, y, 0.5f * wall + 0.005f, FRONT, 0.0065f);
		}
	}
	plank(goods, 0.07f, 0.42f, -0.024f, 0.60f, 1.30f, -0.024f, BACK, 0.095f, 0.024f, GRAY);
	{
		const float handle[6][4] = { { 0.605f, 0.92f, 0.008f, 0.006f }, { 0.605f, 0.925f, 0.035f, 0.007f }, { 0.605f, 0.96f, 0.048f, 0.007f }, { 0.605f, 1.02f, 0.048f, 0.007f }, { 0.605f, 1.055f, 0.035f, 0.007f }, { 0.605f, 1.06f, 0.008f, 0.006f } };

		part_tube(goods, handle, 6, 8, IRON_LEFT, IRON_WIDTH, 0.4f, false);
	}
	part_stand(goods, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
}

// Stones in a ring, ash, what is left of the wood
static void make_fire_pit(assembly_t *goods)
{
	const int count = 13, spokes = goods->level < 2 ? 24 : 10, rings = goods->level < 2 ? 5 : 2;
	uint32_t under[25] = { 0 }, now[25], seed = hash(goods->seed, goods->drawn++, 1u, 1u);

	for (int k = 0; k < count; k++)
	{
		float angle = TURN * ((float)k + 0.18f * part_any(goods)) / (float)count, size = 0.094f + 0.026f * part_chance(goods), away = 0.50f + 0.025f * part_any(goods);

		stone(goods, away * sinf(angle), size * 0.42f, away * cosf(angle), size, part_chance(goods) < 0.55f);
	}
	for (int j = 0; j <= rings; j++)
	{
		float out = (float)j / (float)rings;

		for (int i = 0; i <= spokes; i++)
		{
			// (its angle against the clock from above, for s to grow along u x up)
			float angle = TURN * (float)i / (float)spokes, x = out * ASH_RADIUS * cosf(angle), z = out * ASH_RADIUS * sinf(angle);
			float y = 0.055f * (1.0f - out * out) + 0.012f + 0.012f * noise(x * 9.0f, z * 9.0f, 0.5f, seed) * (1.0f - out);

			now[i] = part_vertex(goods, (float[3]){ x, y, z }, (float[3]){ 0.20f * out * cosf(angle), 1.0f, 0.20f * out * sinf(angle) }, (float[3]){ cosf(angle), 0.0f, sinf(angle) }, ASH_LEFT + 1.0f + (ASH_WIDTH - 2.0f) * out, SHEET_TALL * (1.0f - (float)i / (float)spokes));
		}
		for (int i = 0; j > 0 && i < spokes; i++)
		{
			add_quad(goods->mesh, under[i], under[i + 1], now[i + 1], now[i]);
		}
		memcpy(under, now, sizeof(under));
	}
	for (int k = 0; k < 6; k++)
	{
		// (leaned on each other, burnt from the middle out)
		float angle = TURN * ((float)k + 0.25f * part_any(goods)) / 6.0f, r = 0.030f + 0.010f * part_chance(goods), far = 0.38f + 0.05f * part_any(goods), high = 0.20f + 0.05f * part_chance(goods);
		float path[6][4];

		for (int i = 0; i < 6; i++)
		{
			float t = (float)i / 5.0f, away = far * (1.0f - 1.12f * t);

			path[i][0] = away * sinf(angle) + 0.03f * cosf(angle);
			path[i][1] = 0.045f + r * 0.6f + high * t;
			path[i][2] = away * cosf(angle) - 0.03f * sinf(angle);
			path[i][3] = r * (1.05f - 0.42f * t * t) * (1.0f + 0.06f * part_any(goods));
		}
		part_tube(goods, (const float (*)[4])path, 6, 10, ROAST_LEFT, ROAST_WIDTH, BURNT_FROM + 0.05f + 0.7f * part_chance(goods), true);
	}
}

static void make_fire_spit(assembly_t *goods)
{
	const float high = 0.92f, axis = 0.0f;

	make_fire_pit(goods);
	for (int side = -1; side <= 1; side += 2)
	{
		// (forked branches, driven in)
		float x = 0.84f * (float)side, lean = 0.03f * part_any(goods), r = 0.031f;
		const float stem[5][4] = { { x + lean, -0.30f, axis + 0.01f, r * 1.15f }, { x + lean * 0.6f, 0.10f, axis - 0.008f, r * 1.08f }, { x + lean * 0.3f, 0.52f, axis + 0.010f, r }, { x, high - 0.10f, axis - 0.004f, r * 0.96f }, { x - 0.004f, high + 0.11f, axis - 0.082f, r * 0.72f } };
		const float branch[4][4] = { { x, high - 0.17f, axis + 0.002f, r * 0.80f }, { x + 0.003f, high - 0.075f, axis + 0.026f, r * 0.78f }, { x + 0.006f, high + 0.01f, axis + 0.060f, r * 0.72f }, { x + 0.004f, high + 0.10f, axis + 0.086f, r * 0.62f } };

		pole(goods, stem, 5, WOOD_CUT, WOOD_CUT, 1.0f);
		pole(goods, branch, 4, WOOD_CUT, WOOD_CUT, 1.0f);
	}
	{
		// (the spit, turned by hand)
		const float spit[5][4] = { { -1.12f, high + 0.008f, axis, 0.0135f }, { -0.5f, high, axis + 0.004f, 0.0135f }, { 0.0f, high - 0.008f, axis, 0.0135f }, { 0.5f, high, axis - 0.004f, 0.0135f }, { 1.08f, high + 0.006f, axis, 0.0135f } };
		const float crank[5][4] = { { 1.075f, high + 0.006f, axis, 0.0125f }, { 1.10f, high - 0.004f, axis + 0.012f, 0.0125f }, { 1.105f, high - 0.09f, axis + 0.10f, 0.0125f }, { 1.115f, high - 0.155f, axis + 0.165f, 0.0125f }, { 1.27f, high - 0.160f, axis + 0.170f, 0.0125f } };

		part_tube(goods, spit, 5, 8, IRON_LEFT, IRON_WIDTH, 0.2f, true);
		part_tube(goods, crank, 5, 8, IRON_LEFT, IRON_WIDTH, 1.0f, true);
	}
	{
		// The roast: a lamb's, without its head
		float body[11][4];
		static const float thick[11] = { 0.030f, 0.062f, 0.088f, 0.118f, 0.128f, 0.120f, 0.112f, 0.118f, 0.128f, 0.098f, 0.036f };

		for (int i = 0; i < 11; i++)
		{
			float t = (float)i / 10.0f;

			body[i][0] = -0.40f + 0.74f * t;
			body[i][1] = high - 0.016f - 0.014f * sinf(0.5f * TURN * t);
			body[i][2] = axis + 0.006f * sinf(9.0f * t);
			body[i][3] = thick[i];
		}
		part_tube(goods, (const float (*)[4])body, 11, 18, ROAST_LEFT, ROAST_WIDTH, 0.10f, true);
		for (int side = -1; side <= 1; side += 2)
		{
			float s = (float)side;
			const float hind[6][4] = { { 0.17f, high - 0.03f, axis + 0.055f * s, 0.050f }, { 0.27f, high - 0.050f, axis + 0.088f * s, 0.064f }, { 0.37f, high - 0.052f, axis + 0.075f * s, 0.046f }, { 0.46f, high - 0.036f, axis + 0.048f * s, 0.026f }, { 0.55f, high - 0.024f, axis + 0.030f * s, 0.018f }, { 0.62f, high - 0.020f, axis + 0.026f * s, 0.020f } };
			const float fore[6][4] = { { -0.17f, high - 0.05f, axis + 0.060f * s, 0.040f }, { -0.26f, high - 0.082f, axis + 0.085f * s, 0.046f }, { -0.35f, high - 0.080f, axis + 0.072f * s, 0.034f }, { -0.44f, high - 0.052f, axis + 0.046f * s, 0.021f }, { -0.52f, high - 0.030f, axis + 0.029f * s, 0.016f }, { -0.58f, high - 0.024f, axis + 0.025f * s, 0.018f } };

			part_tube(goods, hind, 6, 12, ROAST_LEFT, ROAST_WIDTH, 0.35f + 0.1f * s, true);
			part_tube(goods, fore, 6, 12, ROAST_LEFT, ROAST_WIDTH, 0.62f + 0.1f * s, true);
		}
		lashing(goods, (float[3]){ 0.555f, high - 0.018f, axis }, RIGHT, 0.054f);
		lashing(goods, (float[3]){ -0.525f, high - 0.022f, axis }, RIGHT, 0.052f);
		lashing(goods, (float[3]){ 0.0f, high - 0.028f, axis }, RIGHT, 0.120f);
	}
}

#define CHEST_HALF 0.44f
#define CHEST_DEEP 0.245f                  // half
#define CHEST_HIGH 0.36f
#define CHEST_LID 0.17f

// Over its lid from front to back: 0..1
static void lid_place(float t, float off, float out[3], float normal[3])
{
	float angle = 0.5f * TURN * t;

	normal[0] = 0.0f;
	normal[1] = sinf(angle) / CHEST_LID;
	normal[2] = cosf(angle) / CHEST_DEEP;
	unit(normal);
	out[0] = 0.0f;
	out[1] = CHEST_LID * sinf(angle) + normal[1] * off;
	out[2] = CHEST_DEEP * cosf(angle) + normal[2] * off;
}

// Its end: a board cut to its curve, seen from both sides
static void lid_end(assembly_t *goods, float x, int side)
{
	const int count = goods->level < 2 ? 12 : 8;
	float middle = ((float)DARK + 0.5f) * BOARD_WIDTH, start = SHEET_TALL * part_chance(goods), fit = 0.47f * BOARD_WIDTH / (0.5f * CHEST_LID + 0.01f);

	for (int face = 0; face < 2; face++)
	{
		// (its grain level: s along z, u up it)
		float way = (float)side * (face == 0 ? 1.0f : -1.0f), at = x - (face == 0 ? 0.0f : 0.018f * (float)side);
		const float normal[3] = { way, 0.0f, 0.0f }, tangent[3] = { 0.0f, 1.0f, 0.0f };
		uint32_t heart = 0, rim[13];

		for (int i = -1; i <= count; i++)
		{
			float spot[3] = { at, 0.0f, CHEST_DEEP }, unused[3];
			uint32_t made;

			if (i >= 0)
			{
				lid_place((float)i / (float)count, -0.012f, spot, unused);
				spot[0] = at;
				spot[2] += CHEST_DEEP;
			}
			// (up x normal: -z for +x)
			made = part_vertex(goods, spot, normal, tangent, middle + (spot[1] - 0.5f * CHEST_LID) * fit, start - way * spot[2]);
			if (i < 0)
			{
				heart = made;
				continue;
			}
			rim[i] = made;
			if (i > 0)
			{
				add_triangle(goods->mesh, heart, rim[i - 1], rim[i]);
			}
		}
	}
}

static void make_chest_of(assembly_t *goods, const float base[3], float open)
{
	static const float bands[3] = { -0.30f, 0.0f, 0.30f };
	const float wall = 0.024f;
	const int staves = 8;

	for (int k = 0; k < 3; k++)
	{
		float y = 0.030f + 0.0555f + 0.1105f * (float)k;

		plank(goods, -CHEST_HALF, y, CHEST_DEEP - 0.5f * wall, CHEST_HALF, y, CHEST_DEEP - 0.5f * wall, FRONT, 0.1100f, wall, k == 1 ? DARK : WARM);
		plank(goods, -CHEST_HALF, y, -CHEST_DEEP + 0.5f * wall, CHEST_HALF, y, -CHEST_DEEP + 0.5f * wall, BACK, 0.1100f, wall, DARK);
		for (int side = -1; side <= 1; side += 2)
		{
			plank(goods, (CHEST_HALF - 0.5f * wall) * (float)side, y, -CHEST_DEEP + wall, (CHEST_HALF - 0.5f * wall) * (float)side, y, CHEST_DEEP - wall, side < 0 ? LEFT : RIGHT, 0.1100f, wall, k == 0 ? DARK : WARM);
		}
	}
	for (int k = 0; k < 4; k++)
	{
		plank(goods, -CHEST_HALF + wall, 0.042f, -0.165f + 0.110f * (float)k, CHEST_HALF - wall, 0.042f, -0.165f + 0.110f * (float)k, UP, 0.109f, 0.022f, DARK);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		plank(goods, (CHEST_HALF - 0.10f) * (float)side, 0.015f, -CHEST_DEEP - 0.004f, (CHEST_HALF - 0.10f) * (float)side, 0.015f, CHEST_DEEP + 0.004f, UP, 0.070f, 0.030f, DARK);
		// (iron on its corners, a handle on its side)
		for (int end = -1; end <= 1; end += 2)
		{
			float x = CHEST_HALF * (float)side, z = CHEST_DEEP * (float)end;

			straight_strap(goods, x - 0.022f * (float)side, 0.03f, z, x - 0.022f * (float)side, CHEST_HIGH, z, end < 0 ? BACK : FRONT, 0.044f, 0.0035f);
			straight_strap(goods, x, 0.03f, z - 0.022f * (float)end, x, CHEST_HIGH, z - 0.022f * (float)end, side < 0 ? LEFT : RIGHT, 0.044f, 0.0035f);
			for (int n = 0; n < 3; n++)
			{
				rivet(goods, x - 0.022f * (float)side, 0.07f + 0.125f * (float)n, z + 0.0035f * (float)end, end < 0 ? BACK : FRONT, 0.0062f);
				rivet(goods, x + 0.0035f * (float)side, 0.07f + 0.125f * (float)n, z - 0.022f * (float)end, side < 0 ? LEFT : RIGHT, 0.0062f);
			}
		}
		{
			float x = CHEST_HALF * (float)side, s = (float)side;
			const float ring[7][4] = { { x + 0.010f * s, 0.245f, -0.062f, 0.0065f }, { x + 0.020f * s, 0.225f, -0.064f, 0.0068f }, { x + 0.024f * s, 0.190f, -0.045f, 0.0072f }, { x + 0.025f * s, 0.182f, 0.0f, 0.0076f }, { x + 0.024f * s, 0.190f, 0.045f, 0.0072f }, { x + 0.020f * s, 0.225f, 0.064f, 0.0068f }, { x + 0.010f * s, 0.245f, 0.062f, 0.0065f } };

			part_tube(goods, ring, 7, 8, IRON_LEFT, IRON_WIDTH, 0.5f, false);
			straight_strap(goods, x, 0.247f, -0.095f, x, 0.247f, 0.095f, side < 0 ? LEFT : RIGHT, 0.036f, 0.0040f);
			rivet(goods, x + 0.004f * s, 0.247f, -0.084f, side < 0 ? LEFT : RIGHT, 0.0065f);
			rivet(goods, x + 0.004f * s, 0.247f, 0.084f, side < 0 ? LEFT : RIGHT, 0.0065f);
		}
	}
	for (int b = 0; b < 3; b++)
	{
		// (bands down its front and its back)
		for (int end = -1; end <= 1; end += 2)
		{
			straight_strap(goods, bands[b], 0.03f, CHEST_DEEP * (float)end, bands[b], CHEST_HIGH, CHEST_DEEP * (float)end, end < 0 ? BACK : FRONT, 0.042f, 0.0035f);
			for (int n = 0; n < 3; n++)
			{
				rivet(goods, bands[b], 0.07f + 0.125f * (float)n, (CHEST_DEEP + 0.0035f) * (float)end, end < 0 ? BACK : FRONT, 0.0070f);
			}
		}
	}
	// Its lock
	straight_strap(goods, 0.0f, 0.225f, CHEST_DEEP + 0.0035f, 0.0f, 0.335f, CHEST_DEEP + 0.0035f, FRONT, 0.060f, 0.0050f);
	for (int n = 0; n < 4; n++)
	{
		rivet(goods, n % 2 == 0 ? -0.023f : 0.023f, n < 2 ? 0.236f : 0.324f, CHEST_DEEP + 0.0085f, FRONT, 0.0052f);
	}
	// Its lid, on its back edge
	part_stand(goods, base, 0.0f, CHEST_HIGH + 0.004f, -CHEST_DEEP, 0.0f, -open);
	goods->origin[0] += 0.0f;
	for (int k = 0; k < staves; k++)
	{
		float at[3], normal[3], one[3], other[3], unused[3], width;

		lid_place(((float)k + 0.5f) / (float)staves, -0.011f, at, normal);
		lid_place((float)k / (float)staves, 0.0f, one, unused);
		lid_place((float)(k + 1) / (float)staves, 0.0f, other, unused);
		width = sqrtf((one[1] - other[1]) * (one[1] - other[1]) + (one[2] - other[2]) * (one[2] - other[2])) + 0.001f;
		plank(goods, -CHEST_HALF - 0.004f, at[1], at[2] + CHEST_DEEP, CHEST_HALF + 0.004f, at[1], at[2] + CHEST_DEEP, normal, width, 0.022f, k % 3 == 1 ? DARK : WARM);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		lid_end(goods, (CHEST_HALF - 0.010f) * (float)side, side);
		{
			float path[13][3], outs[13][3];

			// (an iron edge over them)
			for (int i = 0; i < 13; i++)
			{
				lid_place((float)i / 12.0f, 0.0f, path[i], outs[i]);
				path[i][0] = (CHEST_HALF - 0.018f) * (float)side;
				path[i][2] += CHEST_DEEP;
			}
			strap(goods, (const float (*)[3])path, (const float (*)[3])outs, 13, 0.044f, 0.0035f);
		}
	}
	for (int b = 0; b < 3; b++)
	{
		float path[13][3], outs[13][3];

		for (int i = 0; i < 13; i++)
		{
			lid_place((float)i / 12.0f, 0.0f, path[i], outs[i]);
			path[i][0] = bands[b];
			path[i][2] += CHEST_DEEP;
		}
		strap(goods, (const float (*)[3])path, (const float (*)[3])outs, 13, 0.042f, 0.0035f);
		for (int i = 1; i < 12; i += 2)
		{
			lid_place((float)i / 12.0f, 0.0035f, path[i], outs[i]);
			rivet(goods, bands[b], path[i][1], path[i][2] + CHEST_DEEP, outs[i], 0.0070f);
		}
	}
	// (its hasp)
	straight_strap(goods, 0.0f, -0.065f, 2.0f * CHEST_DEEP + 0.010f, 0.0f, 0.030f, 2.0f * CHEST_DEEP + 0.004f, FRONT, 0.034f, 0.0045f);
	rivet(goods, 0.0f, 0.018f, 2.0f * CHEST_DEEP + 0.0085f, FRONT, 0.0060f);
	part_stand(goods, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
}

// Its walls of boards laid along, between posts in its corners; what is over them is the caller's
typedef struct
{
	float half_x, half_z, high;
	int rows;                              // boards up a side
	float gap;                             // between them
	float thick;
	int kinds[3];
} box_t;

static void box_sides(assembly_t *goods, const box_t *box)
{
	float width = (box->high - box->gap * (float)(box->rows - 1)) / (float)box->rows;

	for (int k = 0; k < box->rows; k++)
	{
		float y = 0.5f * width + (width + box->gap) * (float)k;

		for (int side = -1; side <= 1; side += 2)
		{
			float s = (float)side;
			int kind = box->kinds[(int)(part_chance(goods) * 2.999f)], other = box->kinds[(int)(part_chance(goods) * 2.999f)];

			plank(goods, -box->half_x, y, (box->half_z - 0.5f * box->thick) * s, box->half_x, y, (box->half_z - 0.5f * box->thick) * s, side < 0 ? BACK : FRONT, width - 0.002f, box->thick, kind);
			plank(goods, (box->half_x - 0.5f * box->thick) * s, y, -box->half_z + box->thick, (box->half_x - 0.5f * box->thick) * s, y, box->half_z - box->thick, side < 0 ? LEFT : RIGHT, width - 0.002f, box->thick, other);
			for (int end = -1; end <= 1; end += 2)
			{
				rivet(goods, (box->half_x - 0.028f) * (float)end, y + 0.2f * width * part_any(goods), box->half_z * s, side < 0 ? BACK : FRONT, 0.0048f);
			}
		}
	}
}

// Boards over it, or under it, along z
static void box_cover(assembly_t *goods, const box_t *box, float y, int count, bool up)
{
	float width = 2.0f * box->half_x / (float)count;

	for (int k = 0; k < count; k++)
	{
		float x = -box->half_x + width * ((float)k + 0.5f);

		plank(goods, x, y, -box->half_z - 0.001f, x, y, box->half_z + 0.001f, up ? UP : DOWN, width - 0.003f, box->thick, box->kinds[(int)(part_chance(goods) * 2.999f)]);
		for (int end = -1; end <= 1 && up; end += 2)
		{
			rivet(goods, x + 0.2f * width * part_any(goods), y + 0.5f * box->thick, (box->half_z - 0.014f) * (float)end, UP, 0.0048f);
		}
	}
}

static void make_crate(assembly_t *goods)
{
	const box_t box = { 0.38f, 0.38f, 0.74f, 6, 0.003f, 0.020f, { GRAY, WARM, GRAY } };
	const float wide = 0.090f, thick = 0.022f;

	box_sides(goods, &box);
	box_cover(goods, &box, 0.012f, 6, false);
	box_cover(goods, &box, box.high + 0.010f, 6, true);
	for (int face = 0; face < 4; face++)
	{
		// Its frame, one side after another: up, across, aslant
		float half = 0.38f, z = half + 0.5f * thick, reach = half + (face % 2 == 0 ? thick : 0.0f), low = 0.0f, high = box.high + 0.020f;
		static const float turns[4][2] = { { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, -1.0f }, { -1.0f, 0.0f } };
		const float *turn = turns[face];
		const float out[3] = { turn[0], 0.0f, turn[1] }, right[3] = { turn[1], 0.0f, -turn[0] };

		#define AT(along, up) (float[3]){ right[0] * (along) + out[0] * z, (up), right[2] * (along) + out[2] * z }
		for (int side = -1; side <= 1; side += 2)
		{
			float s = (float)side;

			board(goods, AT((reach - 0.5f * wide) * s, low), AT((reach - 0.5f * wide) * s, high), out, wide, thick, GRAY);
			for (int n = 0; n < 4; n++)
			{
				float *at = AT((reach - 0.5f * wide + 0.02f * part_any(goods)) * s, 0.05f + 0.22f * (float)n);

				rivet(goods, at[0] + out[0] * 0.5f * thick, at[1], at[2] + out[2] * 0.5f * thick, out, 0.0062f);
			}
		}
		board(goods, AT(-reach + wide, low + 0.5f * wide), AT(reach - wide, low + 0.5f * wide), out, wide, thick, WARM);
		board(goods, AT(-reach + wide, high - 0.5f * wide), AT(reach - wide, high - 0.5f * wide), out, wide, thick, GRAY);
		{
			float aside = face % 2 == 0 ? 1.0f : -1.0f;

			board(goods, AT((-reach + wide + 0.035f) * aside, low + wide + 0.030f), AT((reach - wide - 0.035f) * aside, high - wide - 0.030f), out, wide, thick * 0.92f, GRAY);
		}
		#undef AT
	}
}

static void make_long_crate(assembly_t *goods)
{
	const box_t box = { 0.66f, 0.21f, 0.345f, 3, 0.002f, 0.020f, { DARK, DARK, WARM } };

	part_stand(goods, goods->origin, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	for (int side = -1; side <= 1; side += 2)
	{
		plank(goods, 0.42f * (float)side, 0.020f, -0.215f, 0.42f * (float)side, 0.020f, 0.215f, UP, 0.070f, 0.040f, GRAY);
	}
	goods->origin[1] += 0.040f;
	box_sides(goods, &box);
	for (int k = 0; k < 4; k++)
	{
		plank(goods, -0.662f, 0.355f, -0.158f + 0.1053f * (float)k, 0.662f, 0.355f, -0.158f + 0.1053f * (float)k, UP, 0.1035f, 0.020f, k == 2 ? WARM : DARK);
		plank(goods, -0.65f, 0.010f, -0.142f + 0.0945f * (float)k, 0.65f, 0.010f, -0.142f + 0.0945f * (float)k, UP, 0.093f, 0.018f, DARK);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		// (iron all round it, battens over its lid, rope to carry it by)
		float x = 0.36f * (float)side, s = (float)side;
		const float over = 0.3655f, half = 0.211f;

		straight_strap(goods, x, 0.0f, half, x, over, half, FRONT, 0.038f, 0.003f);
		straight_strap(goods, x, over, half, x, over, -half, UP, 0.038f, 0.003f);
		straight_strap(goods, x, over, -half, x, 0.0f, -half, BACK, 0.038f, 0.003f);
		for (int n = 0; n < 3; n++)
		{
			rivet(goods, x, 0.06f + 0.12f * (float)n, half + 0.003f, FRONT, 0.0062f);
			rivet(goods, x, 0.06f + 0.12f * (float)n, -half - 0.003f, BACK, 0.0062f);
			rivet(goods, x, over + 0.003f, -0.15f + 0.15f * (float)n, UP, 0.0062f);
		}
		plank(goods, 0.672f * s, 0.215f, -0.205f, 0.672f * s, 0.215f, 0.205f, side < 0 ? LEFT : RIGHT, 0.060f, 0.024f, GRAY);
		{
			const float path[7][3] = { { 0.672f * s, 0.222f, -0.105f }, { 0.700f * s, 0.215f, -0.108f }, { 0.716f * s, 0.170f, -0.085f }, { 0.722f * s, 0.135f, 0.0f }, { 0.716f * s, 0.170f, 0.085f }, { 0.700f * s, 0.215f, 0.108f }, { 0.672f * s, 0.222f, 0.105f } };

			rope(goods, path, 7);
		}
	}
	goods->origin[1] -= 0.040f;
}

static void make_slatted_crate(assembly_t *goods)
{
	const box_t box = { 0.27f, 0.19f, 0.275f, 3, 0.022f, 0.010f, { PALE, PALE, WARM } };

	box_sides(goods, &box);
	for (int k = 0; k < 5; k++)
	{
		plank(goods, -0.216f + 0.108f * (float)k, 0.006f, -0.188f, -0.216f + 0.108f * (float)k, 0.006f, 0.188f, UP, 0.092f, 0.009f, PALE);
	}
	for (int x = -1; x <= 1; x += 2)
	{
		for (int z = -1; z <= 1; z += 2)
		{
			plank(goods, 0.244f * (float)x, 0.0f, 0.164f * (float)z, 0.244f * (float)x, 0.300f, 0.164f * (float)z, FRONT, 0.030f, 0.030f, PALE);
		}
	}
}

static void make_open_crate(assembly_t *goods, const float base[3])
{
	const box_t box = { 0.36f, 0.27f, 0.46f, 4, 0.003f, 0.018f, { WARM, GRAY, PALE } };

	box_sides(goods, &box);
	box_cover(goods, &box, 0.012f, 6, false);
	for (int x = -1; x <= 1; x += 2)
	{
		for (int z = -1; z <= 1; z += 2)
		{
			plank(goods, 0.322f * (float)x, 0.02f, 0.232f * (float)z, 0.322f * (float)x, box.high - 0.004f, 0.232f * (float)z, FRONT, 0.040f, 0.040f, GRAY);
		}
		plank(goods, 0.371f * (float)x, 0.36f, -0.268f, 0.371f * (float)x, 0.36f, 0.268f, x < 0 ? LEFT : RIGHT, 0.055f, 0.022f, GRAY);
		plank(goods, 0.371f * (float)x, 0.08f, -0.268f, 0.371f * (float)x, 0.08f, 0.268f, x < 0 ? LEFT : RIGHT, 0.055f, 0.022f, GRAY);
	}
	// Its lid, pushed aside
	part_stand(goods, base, 0.10f, box.high + 0.012f, -0.115f, 0.20f, 0.0f);
	for (int k = 0; k < 5; k++)
	{
		plank(goods, -0.37f, 0.0f, -0.224f + 0.112f * (float)k, 0.37f, 0.0f, -0.224f + 0.112f * (float)k, UP, 0.108f, 0.018f, k % 2 == 0 ? GRAY : WARM);
	}
	for (int x = -1; x <= 1; x += 2)
	{
		plank(goods, 0.24f * (float)x, 0.020f, -0.27f, 0.24f * (float)x, 0.020f, 0.27f, UP, 0.060f, 0.020f, GRAY);
		for (int n = 0; n < 5; n++)
		{
			rivet(goods, 0.24f * (float)x, 0.030f, -0.224f + 0.112f * (float)n, UP, 0.0052f);
		}
	}
	part_stand(goods, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
}

static void make_table(assembly_t *goods)
{
	const float high = 0.76f, half = 0.95f;

	for (int k = 0; k < 7; k++)
	{
		float z = 0.114f * (float)(k - 3), y = high - 0.016f + 0.0015f * part_any(goods);

		plank(goods, -half + 0.012f * part_any(goods), y, z, half + 0.012f * part_any(goods), y, z, UP, 0.111f, 0.032f, part_chance(goods) < 0.35f ? WARM : GRAY);
		for (int side = -1; side <= 1; side += 2)
		{
			rivet(goods, 0.66f * (float)side + 0.008f * part_any(goods), high, z + 0.02f * part_any(goods), UP, 0.0058f);
		}
	}
	for (int side = -1; side <= 1; side += 2)
	{
		// (legs crossed as an X, at each end)
		float x = 0.66f * (float)side;

		plank(goods, x, high - 0.060f, -0.37f, x, high - 0.060f, 0.37f, side < 0 ? LEFT : RIGHT, 0.055f, 0.045f, GRAY);
		plank(goods, x + 0.022f, 0.0f, -0.36f, x + 0.022f, high - 0.055f, 0.27f, RIGHT, 0.085f, 0.040f, GRAY);
		plank(goods, x - 0.022f, 0.0f, 0.36f, x - 0.022f, high - 0.055f, -0.27f, RIGHT, 0.085f, 0.040f, WARM);
		rivet(goods, x + 0.042f * (float)side, 0.375f, -0.02f, side < 0 ? LEFT : RIGHT, 0.0085f);
	}
	plank(goods, -0.68f, 0.375f, 0.0f, 0.68f, 0.375f, 0.0f, UP, 0.075f, 0.036f, GRAY);
}

// 1.2 m by 0.8, as every truck's
static void make_pallet(assembly_t *goods)
{
	for (int z = -1; z <= 1; z++)
	{
		plank(goods, -0.60f, 0.011f, 0.35f * (float)z, 0.60f, 0.011f, 0.35f * (float)z, UP, 0.100f, 0.022f, GRAY);
		for (int x = -1; x <= 1; x++)
		{
			plank(goods, 0.5275f * (float)x - 0.0725f, 0.061f, 0.35f * (float)z, 0.5275f * (float)x + 0.0725f, 0.061f, 0.35f * (float)z, UP, 0.100f, 0.078f, part_chance(goods) < 0.3f ? WARM : GRAY);
		}
	}
	for (int x = -1; x <= 1; x++)
	{
		plank(goods, 0.5275f * (float)x, 0.111f, -0.40f, 0.5275f * (float)x, 0.111f, 0.40f, UP, 0.145f, 0.022f, GRAY);
	}
	for (int k = 0; k < 5; k++)
	{
		// (one has lost its end)
		float z = -0.34f + 0.17f * (float)k, to = k == 3 ? 0.60f - 0.35f * part_chance(goods) : 0.60f;

		plank(goods, -0.60f, 0.133f, z, to, 0.133f, z, UP, k % 2 == 0 ? 0.125f : 0.100f, 0.022f, k == 1 ? DARK : (part_chance(goods) < 0.4f ? WARM : GRAY));
		for (int x = -1; x <= 1; x++)
		{
			if (0.5275f * (float)x < to)
			{
				rivet(goods, 0.5275f * (float)x + 0.03f, 0.144f, z - 0.02f, UP, 0.0050f);
				rivet(goods, 0.5275f * (float)x - 0.03f, 0.144f, z + 0.02f, UP, 0.0050f);
			}
		}
	}
}

// A pot over the fire, on a chain from three poles
static void make_fire_cauldron(assembly_t *goods)
{
	const float top = 1.62f, hang = 0.40f;

	make_fire_pit(goods);
	for (int k = 0; k < 3; k++)
	{
		float angle = TURN * ((float)k + 0.5f) / 3.0f, x = sinf(angle), z = cosf(angle), over = 0.13f, aside = 0.022f;
		const float path[4][4] = { { 0.86f * x, -0.12f, 0.86f * z, 0.030f }, { 0.55f * x + 0.012f * z, 0.52f, 0.55f * z - 0.012f * x, 0.028f }, { 0.25f * x + aside * z, 1.12f, 0.25f * z - aside * x, 0.026f }, { -over * x + 2.0f * aside * z, top + 0.24f, -over * z - 2.0f * aside * x, 0.022f } };

		pole(goods, path, 4, WOOD_CUT, WOOD_CUT, 1.0f);
	}
	lashing(goods, (float[3]){ 0.0f, top - 0.015f, 0.0f }, UP, 0.066f);
	lashing(goods, (float[3]){ 0.0f, top + 0.020f, 0.0f }, UP, 0.064f);
	{
		// (links, each a quarter turned from the one before)
		const float from = hang + 0.40f;
		const int links = goods->level < 2 ? 15 : 0;
		const float whole[2][4] = { { 0.0f, from, 0.0f, 0.006f }, { 0.0f, top, 0.0f, 0.006f } };

		for (int k = 0; k < links; k++)
		{
			float y = from + (top - 0.02f - from) * ((float)k + 0.5f) / (float)links, half = 0.62f * (top - from) / (float)links;
			float path[9][4];

			for (int i = 0; i < 9; i++)
			{
				float angle = TURN * (float)i / 8.0f, wide = 0.0145f * sinf(angle);

				path[i][0] = k % 2 == 0 ? wide : 0.0f;
				path[i][1] = y + half * cosf(angle);
				path[i][2] = k % 2 == 0 ? 0.0f : wide;
				path[i][3] = 0.0046f;
			}
			part_tube(goods, (const float (*)[4])path, 9, 5, IRON_LEFT, IRON_WIDTH, 0.3f, false);
		}
		if (links == 0)
		{
			part_tube(goods, whole, 2, 4, IRON_LEFT, IRON_WIDTH, 0.3f, false);
		}
	}
	{
		static const float outline[13][2] = { { 0.000f, 0.000f }, { 0.006f, 0.080f }, { 0.030f, 0.142f }, { 0.075f, 0.188f }, { 0.130f, 0.208f }, { 0.185f, 0.202f }, { 0.225f, 0.184f }, { 0.244f, 0.190f }, { 0.256f, 0.204f }, { 0.262f, 0.200f }, { 0.258f, 0.182f }, { 0.226f, 0.172f }, { 0.150f, 0.192f } };
		static const float stew[4][2] = { { 0.196f, 0.186f }, { 0.200f, 0.120f }, { 0.203f, 0.060f }, { 0.202f, 0.000f } };
		const float base[3] = { 0.0f, hang, 0.0f };
		float bail[9][4];

		part_lathe(goods, base, UP, outline, 13, 28, IRON_LEFT, IRON_WIDTH, SHEET_METERS, 0.4f);
		part_lathe(goods, base, UP, stew, 4, 24, ROAST_LEFT, ROAST_WIDTH, SHEET_METERS, 0.2f);
		for (int i = 0; i < 9; i++)
		{
			float angle = 0.5f * TURN * (float)i / 8.0f;

			bail[i][0] = -0.198f * cosf(angle);
			bail[i][1] = hang + 0.225f + 0.180f * sinf(angle);
			bail[i][2] = 0.0f;
			bail[i][3] = 0.0062f;
		}
		part_tube(goods, (const float (*)[4])bail, 9, 7, IRON_LEFT, IRON_WIDTH, 0.8f, false);
		for (int k = 0; k < 3; k++)
		{
			float angle = TURN * (float)k / 3.0f;
			const float foot[2][4] = { { 0.125f * sinf(angle), hang + 0.040f, 0.125f * cosf(angle), 0.016f }, { 0.150f * sinf(angle), hang - 0.045f, 0.150f * cosf(angle), 0.010f } };

			part_tube(goods, foot, 2, 7, IRON_LEFT, IRON_WIDTH, 0.1f, true);
		}
		{
			// (a spoon left in it)
			const float spoon[3][4] = { { 0.06f, hang + 0.15f, 0.05f, 0.013f }, { 0.13f, hang + 0.27f, 0.10f, 0.011f }, { 0.24f, hang + 0.46f, 0.17f, 0.012f } };

			pole(goods, spoon, 3, WOOD_CUT, WOOD_CUT, 0.5f);
		}
	}
}

// A round floor of boards, looking up or down
static void round_floor(assembly_t *goods, float y, float radius, int boards, bool up, int kind)
{
	const float texels = 2048.0f / SHEET_METERS, wide = 2.0f * radius / (float)boards, ways = up ? 1.0f : -1.0f;
	const float normal[3] = { 0.0f, ways, 0.0f }, tangent[3] = { ways, 0.0f, 0.0f };

	for (int b = 0; b < boards; b++)
	{
		const int parts = goods->level < 2 ? 4 : 2;
		float s = 0.4f + SHEET_TALL * 0.5f * part_chance(goods), middle = ((float)kind + 0.5f) * BOARD_WIDTH, heart = -radius + wide * ((float)b + 0.5f);

		for (int q = 0; q < parts; q++)
		{
			float x[2], z[2], corners[4][3], places[4][2];

			for (int e = 0; e < 2; e++)
			{
				x[e] = heart + wide * (((float)q + (float)e) / (float)parts - 0.5f);
				z[e] = sqrtf(fmaxf(radius * radius - x[e] * x[e], 0.0f));
			}
			for (int c = 0; c < 4; c++)
			{
				int e = c == 0 || c == 3 ? 0 : 1;

				corners[c][0] = x[e];
				corners[c][1] = y;
				corners[c][2] = c < 2 ? -z[e] : z[e];
				places[c][0] = middle + ways * (x[e] - heart) * texels;
				places[c][1] = s + corners[c][2];
			}
			part_face(goods, (const float (*)[3])corners, normal, tangent, (const float (*)[2])places);
		}
	}
}

// Of staves, hooped with iron. A pail: two staves stand up, a stick through
// them to carry it by
static void make_bucket(assembly_t *goods, bool pail)
{
	const int staves = 14, turns = goods->level == 0 ? 28 : 14;
	const float low = pail ? 0.128f : 0.112f, high = pail ? 0.146f : 0.148f, tall = pail ? 0.245f : 0.270f, thick = 0.015f, floor = 0.030f;
	const float half = 0.5f * TURN / (float)staves, handle = tall + 0.115f;
	const int kind = pail ? PALE : WARM;

	for (int k = 0; k < staves; k++)
	{
		float angle = TURN * (float)k / (float)staves, x = sinf(angle), z = cosf(angle), top = tall + 0.0025f * part_any(goods), off = 0.0008f * part_any(goods);
		// (its own middle's: half its thickness in)
		float a = low - 0.5f * thick + off, b = high - 0.5f * thick + off;
		const float slope = (high - low) / tall, out[3] = { x, -slope, z };

		if (pail && k % 7 == 0 && k != 0)
		{
			top = tall + 0.155f;
		}
		if (pail && k == 0)
		{
			top = tall + 0.155f;
		}
		b = a + slope * top;
		plank(goods, a * x, 0.0f, a * z, b * x, top, b * z, out, 2.0f * tanf(half) * (high + 0.001f), thick, kind);
	}
	round_floor(goods, floor, low - 0.004f, 3, true, kind);
	round_floor(goods, floor - 0.014f, low - 0.004f, 3, false, kind);
	for (int h = 0; h < 2; h++)
	{
		float y = h == 0 ? 0.050f : tall - (pail ? 0.055f : 0.045f), path[29][3], outs[29][3];
		// (over the staves' corners)
		float r = (low + (high - low) * y / tall) / cosf(half) + 0.0004f;

		for (int i = 0; i <= turns; i++)
		{
			float angle = TURN * ((float)i / (float)turns) + (turns == 14 ? half : 0.0f), x = sinf(angle), z = cosf(angle);
			float at = turns == 14 || i % 2 == 1 ? r : r * cosf(half) + 0.0012f;

			outs[i][0] = x;
			outs[i][1] = -(high - low) / tall;
			outs[i][2] = z;
			path[i][0] = at * x;
			path[i][1] = y;
			path[i][2] = at * z;
		}
		strap(goods, (const float (*)[3])path, (const float (*)[3])outs, turns + 1, 0.022f, 0.0018f);
		if (goods->level < 2)
		{
			rivet(goods, 0.30f * r, y, 0.965f * r, (const float[3]){ 0.30f, 0.0f, 0.954f }, 0.0045f);
			rivet(goods, 0.38f * r, y, 0.935f * r, (const float[3]){ 0.38f, 0.0f, 0.925f }, 0.0045f);
		}
	}
	if (pail)
	{
		float r = low + (high - low) * handle / tall + 0.022f;
		const float path[3][4] = { { 0.0f, handle, -r, 0.0115f }, { 0.002f, handle + 0.003f, 0.0f, 0.0125f }, { 0.0f, handle, r, 0.0115f } };

		pole(goods, path, 3, WOOD_CUT, WOOD_CUT, 0.3f);
		return;
	}
	{
		// (its bail, let down on one side; a grip of wood on it)
		const float ear = tall - 0.012f, r = high - 0.002f, down = 1.22f;
		float bail[13][4];

		for (int side = -1; side <= 1; side += 2)
		{
			const float out[3] = { (float)side, 0.0f, 0.0f };

			straight_strap(goods, (float)side * (r - 0.010f), tall - 0.085f, 0.0f, (float)side * (r + 0.004f), tall + 0.012f, 0.0f, out, 0.026f, 0.0024f);
		}
		for (int i = 0; i < 13; i++)
		{
			float angle = 0.5f * TURN * (float)i / 12.0f, rise = 0.185f * powf(fmaxf(sinf(angle), 0.0f), 0.8f);

			bail[i][0] = -(r + 0.010f) * (i == 0 || i == 12 ? 1.0f : 1.02f) * cosf(angle);
			bail[i][1] = ear + rise * cosf(down);
			bail[i][2] = rise * sinf(down);
			bail[i][3] = 0.0034f;
		}
		part_tube(goods, (const float (*)[4])bail, 13, 6, IRON_LEFT, IRON_WIDTH, 0.7f, true);
		{
			float y = ear + 0.185f * cosf(down), z = 0.185f * sinf(down);
			const float held[3][4] = { { -0.048f, y, z, 0.0100f }, { 0.0f, y + 0.0005f, z, 0.0125f }, { 0.048f, y, z, 0.0100f } };

			pole(goods, held, 3, WOOD_CUT, WOOD_CUT, 0.2f);
		}
	}
}

bool goods_kind(const char *name, thing_kind_t *kind)
{
	static const char *const names[THING_KIND_COUNT] = { "bench", "log_bench", "outhouse", "fire_spit", "fire_pit", "chest", "open_chest", "crate", "long_crate", "slatted_crate", "open_crate", "table", "pallet", "fire_cauldron", "bucket", "pail" };

	for (int k = 0; k < THING_KIND_COUNT; k++)
	{
		if (strcmp(name, names[k]) == 0)
		{
			*kind = (thing_kind_t)k;
			return true;
		}
	}
	return false;
}

static void make_thing(assembly_t *goods, const rock_thing_t *thing)
{
	const float base[3] = { thing->at[0], 0.0f, thing->at[1] };

	part_stand(goods, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	switch (thing->kind)
	{
		case THING_BENCH: make_bench(goods); break;
		case THING_LOG_BENCH: make_log_bench(goods); break;
		case THING_OUTHOUSE: make_outhouse(goods, base); break;
		case THING_FIRE_SPIT: make_fire_spit(goods); break;
		case THING_FIRE_PIT: make_fire_pit(goods); break;
		case THING_CHEST: make_chest_of(goods, base, 0.0f); break;
		case THING_OPEN_CHEST: make_chest_of(goods, base, 1.75f); break;
		case THING_CRATE: make_crate(goods); break;
		case THING_LONG_CRATE: make_long_crate(goods); break;
		case THING_SLATTED_CRATE: make_slatted_crate(goods); break;
		case THING_OPEN_CRATE: make_open_crate(goods, base); break;
		case THING_TABLE: make_table(goods); break;
		case THING_PALLET: make_pallet(goods); break;
		case THING_FIRE_CAULDRON: make_fire_cauldron(goods); break;
		case THING_BUCKET: make_bucket(goods, false); break;
		case THING_PAIL: make_bucket(goods, true); break;
		default: break;
	}
}

bool goods_grow(const rock_thing_t *things, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	if (!sheet_mesh_start(mesh, (size_t)count * 80000, SHEET_METERS))
	{
		return false;
	}
	if (!sheet_paint(NULL, sheet_texel, SHEET_METERS, SHEET_TALL, size, BOARDS + 7 + BOARD_END_KINDS + POLES_END_COUNT, textures))
	{
		prop_mesh_free(mesh);
		return false;
	}
	for (int level = 0; level < PLANKS_LEVELS; level++)
	{
		size_t before = mesh->index_count;

		for (int t = 0; t < count; t++)
		{
			assembly_t goods = { .mesh = mesh, .level = level, .seed = things[t].seed };

			make_thing(&goods, &things[t]);
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, goods_poles.errors[level]);
		errors[level] = goods_poles.errors[level];
	}
	return true;
}
