// Cloth on poles: see rock_tent.h

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "rock_noise.h"
#include "rock_poles.h"
#include "rock_sheet.h"
#include "rock_tent.h"

#define TURN 6.2831853f

// The sheet: three widths of cloth, hem at its bottom; a pole's skin, a
// rope's; the sawn ends. (2048ths of 2.56 m)
#define SHEET_METERS 2.56f
#define SHEET_TALL POLES_SHEET_TALL
#define CLOTHS 3
#define CLOTH_WIDTH 512
#define PANEL 0.64f                        // meters: a width of cloth

static const poles_sheet_t wooden_poles = { SHEET_METERS, CLOTHS * CLOTH_WIDTH, true, false, { 1, 1, 0 }, { 62.0f, 290.0f, 0.0f }, { 0.012f, 1e9f, 1e9f }, { 0.0f, 0.06f }, 1.0f, { 0.0f, 0.010f, 0.030f, 0.070f } };
static const poles_sheet_t metal_poles = { SHEET_METERS, CLOTHS * CLOTH_WIDTH, true, true, { 1, 1, 0 }, { 62.0f, 290.0f, 0.0f }, { 0.0056f, 1e9f, 1e9f }, { 0.0f, 0.0f }, 1.0f, { 0.0f, 0.010f, 0.030f, 0.070f } };

static bool modern(planks_t cloth)
{
	return cloth == PLANKS_OLIVE || cloth == PLANKS_NYLON;
}

static const poles_sheet_t *poles_of(planks_t cloth)
{
	return modern(cloth) ? &metal_poles : &wooden_poles;
}

// ---------------------------------------------------------------------------
// The sheet's picture

typedef struct
{
	planks_t cloth;
} tent_sheet_t;

// A line of stitches: how much of one is here. off: from the line, along it (meters)
static float stitch(float off, float along, float length, float thick)
{
	float t = along / length - floorf(along / length);

	return (1.0f - smooth_step(thick * 0.5f, thick, fabsf(off))) * smooth_step(0.05f, 0.18f, t) * (1.0f - smooth_step(0.62f, 0.75f, t));
}

// A width of cloth at a place: x from its middle, s from its hem (meters)
static texel_t cloth_texel(planks_t cloth, int which, float x, float s)
{
	static const float tones[PLANKS_COUNT - PLANKS_CANVAS][CLOTHS][3] =
	{
		{ { 0.560f, 0.500f, 0.395f }, { 0.515f, 0.465f, 0.375f }, { 0.480f, 0.455f, 0.360f } },
		{ { 0.290f, 0.370f, 0.405f }, { 0.325f, 0.395f, 0.415f }, { 0.265f, 0.345f, 0.380f } },
		{ { 0.640f, 0.580f, 0.465f }, { 0.455f, 0.190f, 0.150f }, { 0.600f, 0.535f, 0.415f } },
		{ { 0.630f, 0.585f, 0.485f }, { 0.185f, 0.265f, 0.365f }, { 0.590f, 0.540f, 0.435f } },
		{ { 0.310f, 0.315f, 0.205f }, { 0.285f, 0.285f, 0.195f }, { 0.335f, 0.330f, 0.225f } },
		{ { 0.555f, 0.335f, 0.175f }, { 0.455f, 0.465f, 0.455f }, { 0.285f, 0.345f, 0.265f } },
	};
	static const float mud[3] = { 0.270f, 0.215f, 0.155f }, tide[3] = { 0.335f, 0.265f, 0.175f }, thread[3] = { 0.640f, 0.590f, 0.480f }, dark[3] = { 0.105f, 0.090f, 0.075f };
	static const float worn[3] = { 0.660f, 0.620f, 0.540f }, algae[3] = { 0.235f, 0.250f, 0.150f }, tape[3] = { 0.430f, 0.435f, 0.430f }, steel[3] = { 0.480f, 0.470f, 0.450f };
	bool nylon = cloth == PLANKS_NYLON, plastic = cloth == PLANKS_TARP || nylon, dyed = (cloth == PLANKS_STRIPED || cloth == PLANKS_STRIPED_BLUE) && which == 1;
	uint32_t seed = 5000u + 200u * (uint32_t)cloth + 37u * (uint32_t)which;
	texel_t texel = { .rough = nylon ? 0.62f : (plastic ? 0.58f : 0.94f) };
	float half = 0.5f * PANEL;
	float warp = noise(x * 620.0f, s * 60.0f, 0.5f, seed + 1u), weft = noise(x * 60.0f, s * 620.0f, 0.5f, seed + 2u);
	float slub = smooth_step(0.45f, 0.75f, noise(x * 380.0f, s * 18.0f, 0.5f, seed + 3u)) + smooth_step(0.45f, 0.75f, noise(x * 18.0f, s * 380.0f, 0.5f, seed + 4u));
	float aside = 0.35f * noise(x * 7.0f, s * 7.0f, 0.5f, seed + 5u);
	float crease = 1.0f - smooth_step(0.0f, 0.20f, fabsf(noise(x * 6.5f + aside, s * 5.0f - aside, 0.5f, seed + 6u)));
	float fine_crease = 1.0f - smooth_step(0.0f, 0.24f, fabsf(noise(x * 17.0f - aside, s * 14.0f + aside, 0.5f, seed + 7u)));
	float broad = noise(x * 2.4f, s * 1.7f, 0.5f, seed + 8u) + 0.45f * noise(x * 8.0f, s * 6.0f, 0.5f, seed + 9u);
	float damp = noise(x * 3.4f, s * 2.6f, 0.5f, seed + 10u) + 0.30f * noise(x * 12.0f, s * 10.0f, 0.5f, seed + 11u) + 0.06f * noise(x * 60.0f, s * 60.0f, 0.5f, seed + 12u);
	float run = noise(x * 24.0f, s * 1.1f, 0.5f, seed + 13u);
	float low = s + 0.10f * noise(x * 7.0f, 0.5f, 0.5f, seed + 14u) + 0.05f * noise(x * 30.0f, s * 18.0f, 0.5f, seed + 15u);
	float muddy = 1.0f - smooth_step(0.0f, 0.42f, low);
	float side = half - fabsf(x), sewn, holes = 0.0f;

	memcpy(texel.color, tones[cloth - PLANKS_CANVAS][which], sizeof(texel.color));
	// Its threads
	texel.height = 0.00008f * (warp + weft) + 0.00010f * slub + 0.0011f * crease * (0.5f + 0.5f * broad) + 0.0005f * fine_crease;
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + (plastic ? 0.03f : 0.075f) * (warp + weft) + (plastic ? 0.0f : 0.05f) * slub + 0.12f * broad;
	}
	if (plastic)
	{
		// (a net under its skin; folded once, for years)
		float net_x = fabsf(x / 0.0125f - floorf(x / 0.0125f) - 0.5f), net_s = fabsf(s / 0.0125f - floorf(s / 0.0125f) - 0.5f);
		float net = fmaxf(1.0f - smooth_step(0.0f, 0.16f, net_x), 1.0f - smooth_step(0.0f, 0.16f, net_s));
		float fold = fmaxf(1.0f - smooth_step(0.0f, 0.007f, fabsf(x)), 1.0f - smooth_step(0.0f, 0.007f, fabsf(s / 0.42f - floorf(s / 0.42f + 0.5f)) * 0.42f));
		float scuffed = clamped(0.75f * fold * (0.5f + noise(x * 40.0f, s * 40.0f, 0.5f, seed + 16u)) + 0.40f * fine_crease * smooth_step(0.0f, 0.5f, noise(x * 11.0f, s * 11.0f, 0.5f, seed + 17u)));

		// (thin stuff, folded anyhow)
		fold *= nylon ? 0.0f : 1.0f;
		scuffed *= nylon ? 0.45f : 1.0f;
		texel.height += 0.00012f * net + 0.0009f * fold;
		mix(texel.color, worn, 0.06f * net + 0.55f * scuffed);
		mix(texel.color, algae, (nylon ? 0.16f : 0.28f) * clamped(smooth_step(0.1f, 0.7f, damp) + 0.4f * muddy));
		texel.rough += 0.25f * scuffed + 0.15f * clamped(damp);
	}
	else
	{
		// (dyed cloth shows it sooner)
		mix(texel.color, worn, (dyed || cloth == PLANKS_OLIVE ? 0.30f : 1.0f) * (0.16f * crease + 0.10f * fine_crease));
	}
	// The rain's: rings where it dried, streaks
	mix(texel.color, tide, (plastic ? 0.07f : 0.10f) * smooth_step(0.18f, 0.40f, damp) + (plastic ? 0.10f : 0.15f) * (1.0f - smooth_step(0.0f, 0.045f, fabsf(damp - 0.21f))));
	mix(texel.color, tide, 0.20f * smooth_step(0.15f, 0.65f, run));
	// The ground's: mud splashed up its foot, mold
	mix(texel.color, mud, 0.72f * muddy * muddy + 0.25f * muddy * smooth_step(0.1f, 0.5f, noise(x * 85.0f, s * 85.0f, 0.5f, seed + 18u)));
	mix(texel.color, dark, 0.26f * smooth_step(0.52f, 0.66f, noise(x * 210.0f, s * 210.0f, 0.5f, seed + 19u)) * clamped(0.15f + muddy + smooth_step(0.1f, 0.6f, damp)));
	// Mended: a piece sewn on, or a strip of tape
	for (int k = 0; k < (which == 1 ? 2 : 1); k++)
	{
		uint32_t own = seed + 60u + 10u * (uint32_t)k;
		float wide = plastic ? 0.10f + 0.07f * random_of(own, 1u) : 0.055f + 0.055f * random_of(own, 1u), high = plastic ? 0.025f : 0.055f + 0.075f * random_of(own, 2u);
		float turn = (plastic ? 0.6f : 0.16f) * random_signed(own, 3u);
		float dx = x - (half - 0.19f) * random_signed(own, 4u), ds = s - 0.35f - (which == 1 ? 0.95f : 1.60f) * ((float)k + 0.8f * random_of(own, 5u));
		float px = dx * cosf(turn) + ds * sinf(turn), ps = ds * cosf(turn) - dx * sinf(turn);
		float in = fminf(wide - fabsf(px), high - fabsf(ps)) + (plastic ? 0.002f : 0.004f) * noise(px * 45.0f, ps * 45.0f, 0.5f, own + 6u);
		float on;

		if (((cloth == PLANKS_STRIPED || cloth == PLANKS_STRIPED_BLUE) && which != 2))
		{
			continue;
		}
		on = smooth_step(-0.001f, 0.001f, in);
		if (on > 0.0f)
		{
			float other[3];

			for (int c = 0; c < 3; c++)
			{
				other[c] = plastic ? tape[c] : tones[cloth - PLANKS_CANVAS][(which + 1 + k) % CLOTHS][c] * (0.74f + 0.22f * random_of(own, 8u));
				other[c] *= 1.0f + 0.10f * warp + 0.10f * weft + 0.10f * broad;
			}
			mix(other, mud, 0.35f * muddy + 0.12f);
			mix(texel.color, other, on);
			texel.height += on * 0.0010f;
			mix(texel.color, dark, 0.35f * on * (1.0f - smooth_step(0.0f, 0.004f, in)));
		}
		if (!plastic && in > -0.012f && in < 0.014f)
		{
			// (over its edge, one by one)
			float along = wide - fabsf(px) < high - fabsf(ps) ? ps : px;
			float tick = 1.0f - smooth_step(0.0012f, 0.0024f, fabsf(along / 0.016f - floorf(along / 0.016f) - 0.5f) * 0.016f);

			tick *= smooth_step(-0.009f, -0.007f, in) * (1.0f - smooth_step(0.008f, 0.010f, in));
			mix(texel.color, thread, 0.75f * tick);
			texel.height += 0.0007f * tick;
		}
	}
	// Sewn to the next at its sides, one's edge over the other's
	sewn = 1.0f - smooth_step(0.0135f, 0.0155f, side);
	texel.height += 0.0011f * sewn;
	mix(texel.color, dark, 0.30f * (1.0f - smooth_step(0.0f, 0.0030f, fabsf(side - 0.0155f))));
	if (!plastic)
	{
		holes = fmaxf(stitch(side - 0.0115f, s, 0.0110f, 0.0016f), stitch(side - 0.0035f, s + 0.004f, 0.0110f, 0.0016f));
	}
	// Its hem
	{
		float hem = 1.0f - smooth_step(0.044f, 0.046f, s);

		texel.height += 0.0013f * hem;
		mix(texel.color, dark, 0.30f * (1.0f - smooth_step(0.0f, 0.0030f, fabsf(s - 0.046f))));
		holes = fmaxf(holes, stitch(s - 0.040f, x, 0.0110f, 0.0016f));
	}
	mix(texel.color, thread, 0.55f * holes);
	texel.height += 0.0004f * holes;
	if (cloth == PLANKS_TARP)
	{
		float ex = fabsf(x) - 0.5f * half, off = sqrtf(ex * ex + (s - 0.023f) * (s - 0.023f));

		if (off < 0.014f)
		{
			memcpy(texel.color, off < 0.0055f ? dark : steel, sizeof(steel));
			texel.height += off < 0.0055f ? -0.001f : 0.0012f;
			texel.rough = 0.45f;
		}
	}
	return texel;
}

static texel_t sheet_texel(const void *of, float across, float s)
{
	const tent_sheet_t *sheet = of;
	float place = across * 2048.0f / SHEET_METERS;
	int which = (int)(place / CLOTH_WIDTH);

	return which < CLOTHS ? cloth_texel(sheet->cloth, which, across - ((float)which + 0.5f) * PANEL, s) : poles_texel(poles_of(sheet->cloth), place, s);
}

// ---------------------------------------------------------------------------
// Cloth

#define CELLS 8                            // to a width of it, and its rows a multiple of it: every level halves them

typedef struct
{
	float from[3], to[3];
	float radius;
} rod_t;

typedef struct
{
	int columns, rows;                     // cells
	bool closed;                           // its last column is its first
	float (*at)[3];
	float (*before)[3];
	float (*flat)[3];                      // as it was cut
	bool *held;
	uint32_t seed;
} cloth_t;

// A place on it as it is hung, before its weight: a along, b up it (0..1)
typedef void (*cloth_shape_t)(const void *shape, float a, float b, float out[3]);

static size_t cell(const cloth_t *cloth, int column, int row)
{
	return (size_t)row * (size_t)(cloth->columns + 1) + (size_t)column;
}

static bool cloth_create(cloth_t *cloth, int panels, int rows, cloth_shape_t shape, const void *of, uint32_t seed)
{
	size_t count = (size_t)(panels * CELLS + 1) * (size_t)(rows + 1);

	memset(cloth, 0, sizeof(*cloth));
	cloth->columns = panels * CELLS;
	cloth->rows = rows;
	cloth->seed = seed;
	cloth->at = malloc(count * sizeof(*cloth->at));
	cloth->before = malloc(count * sizeof(*cloth->before));
	cloth->flat = malloc(count * sizeof(*cloth->flat));
	cloth->held = calloc(count, sizeof(*cloth->held));
	if (cloth->at == NULL || cloth->before == NULL || cloth->flat == NULL || cloth->held == NULL)
	{
		return false;
	}
	for (int row = 0; row <= rows; row++)
	{
		for (int column = 0; column <= cloth->columns; column++)
		{
			size_t i = cell(cloth, column, row);

			shape(of, (float)column / (float)cloth->columns, (float)row / (float)rows, cloth->at[i]);
			memcpy(cloth->flat[i], cloth->at[i], sizeof(cloth->flat[i]));
		}
	}
	return true;
}

static void cloth_destroy(cloth_t *cloth)
{
	free(cloth->at);
	free(cloth->before);
	free(cloth->flat);
	free(cloth->held);
	memset(cloth, 0, sizeof(*cloth));
}

// Two of its points no farther apart than they were cut, times loose
// (nearer: only if it is stiff there)
static void keep_apart(cloth_t *cloth, size_t a, size_t b, float loose, float nearest, float share)
{
	float rest = 0.0f, away = 0.0f, off[3], pull;
	float free_a = cloth->held[a] ? 0.0f : 1.0f, free_b = cloth->held[b] ? 0.0f : 1.0f;

	if (free_a + free_b == 0.0f)
	{
		return;
	}
	for (int k = 0; k < 3; k++)
	{
		float cut = cloth->flat[b][k] - cloth->flat[a][k];

		off[k] = cloth->at[b][k] - cloth->at[a][k];
		rest += cut * cut;
		away += off[k] * off[k];
	}
	rest = sqrtf(rest) * loose;
	away = sqrtf(away);
	if (away < 1e-5f || rest < 1e-4f || (away <= rest && away >= rest * nearest))
	{
		return;
	}
	pull = share * (away - (away > rest ? rest : rest * nearest)) / away / (free_a + free_b);
	for (int k = 0; k < 3; k++)
	{
		cloth->at[a][k] += off[k] * pull * free_a;
		cloth->at[b][k] -= off[k] * pull * free_b;
	}
}

// Off the poles and the ground
static void keep_out(cloth_t *cloth, size_t i, const rod_t *rods, int rod_count)
{
	float *at = cloth->at[i];

	if (cloth->held[i])
	{
		return;
	}
	at[1] = fmaxf(at[1], 0.015f);
	for (int r = 0; r < rod_count; r++)
	{
		float way[3], off[3], length = 0.0f, t = 0.0f, away;

		for (int k = 0; k < 3; k++)
		{
			way[k] = rods[r].to[k] - rods[r].from[k];
			length += way[k] * way[k];
			t += (at[k] - rods[r].from[k]) * way[k];
		}
		t = clamped(t / length);
		for (int k = 0; k < 3; k++)
		{
			off[k] = at[k] - rods[r].from[k] - way[k] * t;
		}
		away = sqrtf(dot(off, off));
		if (away < rods[r].radius && away > 1e-5f)
		{
			for (int k = 0; k < 3; k++)
			{
				at[k] += off[k] * (rods[r].radius / away - 1.0f);
			}
		}
	}
}

// Lets it hang until it is still. loose: how much more of it there is than
// its shape needs, along and up
static void cloth_hang(cloth_t *cloth, float loose_along, float loose_up, const rod_t *rods, int rod_count)
{
	size_t count = (size_t)(cloth->columns + 1) * (size_t)(cloth->rows + 1);

	for (size_t i = 0; i < count; i++)
	{
		for (int k = 0; k < 3 && !cloth->held[i]; k++)
		{
			cloth->at[i][k] += 0.012f * noise(cloth->flat[i][0] * 4.0f, cloth->flat[i][1] * 4.0f, cloth->flat[i][2] * 4.0f, cloth->seed + (uint32_t)k);
		}
		memcpy(cloth->before[i], cloth->at[i], sizeof(cloth->before[i]));
	}
	for (int step = 0; step < 420; step++)
	{
		for (size_t i = 0; i < count; i++)
		{
			for (int k = 0; k < 3 && !cloth->held[i]; k++)
			{
				float moved = (cloth->at[i][k] - cloth->before[i][k]) * 0.96f;

				cloth->before[i][k] = cloth->at[i][k];
				cloth->at[i][k] += moved - (k == 1 ? 0.00022f : 0.0f);
			}
		}
		for (int pass = 0; pass < 14; pass++)
		{
			for (int row = 0; row <= cloth->rows; row++)
			{
				for (int column = 0; column <= cloth->columns; column++)
				{
					size_t i = cell(cloth, column, row);
					bool right = column < cloth->columns, up = row < cloth->rows;

					if (right)
					{
						keep_apart(cloth, i, i + 1, loose_along, 0.90f, 1.0f);
					}
					if (up)
					{
						keep_apart(cloth, i, cell(cloth, column, row + 1), loose_up, 0.90f, 1.0f);
					}
					if (right && up)
					{
						float loose = 0.5f * (loose_along + loose_up) + 0.004f;

						keep_apart(cloth, i, cell(cloth, column + 1, row + 1), loose, 0.80f, 0.5f);
						keep_apart(cloth, i + 1, cell(cloth, column, row + 1), loose, 0.80f, 0.5f);
					}
					// (it does not like to bend)
					if (column + 2 <= cloth->columns)
					{
						keep_apart(cloth, i, i + 2, 1.05f, 0.93f, 0.25f);
					}
					if (row + 2 <= cloth->rows)
					{
						keep_apart(cloth, i, cell(cloth, column, row + 2), 1.05f, 0.93f, 0.25f);
					}
				}
				if (cloth->closed)
				{
					float *first = cloth->at[cell(cloth, 0, row)], *last = cloth->at[cell(cloth, cloth->columns, row)];

					for (int k = 0; k < 3; k++)
					{
						first[k] = last[k] = 0.5f * (first[k] + last[k]);
					}
				}
			}
			for (size_t i = 0; i < count; i++)
			{
				keep_out(cloth, i, rods, rod_count);
			}
		}
	}
}

// (as a level with so long a step has them: a pleat's own would be no face's there)
static void slopes(const cloth_t *cloth, int step, int column, int row, float along[3], float up[3])
{
	int left = column > 0 ? column - step : (cloth->closed ? cloth->columns - step : 0), right = column < cloth->columns ? column + step : (cloth->closed ? step : column);
	int under = row > 0 ? row - step : 0, over = row < cloth->rows ? row + step : row;

	for (int k = 0; k < 3; k++)
	{
		along[k] = cloth->at[cell(cloth, right, row)][k] - cloth->at[cell(cloth, left, row)][k];
		up[k] = cloth->at[cell(cloth, column, over)][k] - cloth->at[cell(cloth, column, under)][k];
	}
}

// Its rows from first to last (either way), its foot at from on the sheet
// (meters), its head at to; both its sides. widths: which width of cloth
// each panel is, over and over
static void cloth_add(prop_mesh_t *mesh, const cloth_t *cloth, int level, int first, int last, float from, float to, const int *widths, int width_count, bool by_height, const float at[2])
{
	int step = 1 << level, direction = last > first ? 1 : -1, high = (last - first) * direction;

	for (int face = 0; face < 2; face++)
	{
		for (int panel = 0; panel * CELLS < cloth->columns; panel++)
		{
			uint32_t under[CELLS + 1] = { 0 }, row_now[CELLS + 1];
			int width = widths[panel % width_count];

			for (int j = 0; j <= high; j += step)
			{
				for (int i = 0; i <= CELLS; i += step)
				{
					int column = panel * CELLS + i, row = first + j * direction;
					bool rim = (!cloth->closed && (column == 0 || column == cloth->columns)) || row == 0 || row == cloth->rows;
					float along[3], up[3], normal[3], tangent[3], position[3], turned[3];
					float share = (float)i / CELLS;
					float mirrored;

					slopes(cloth, step, column, row, along, up);
					if (row > 0 && row < cloth->rows && row == last)
					{
						// (cut in two there: over a ridge)
						for (int k = 0; k < 3; k++)
						{
							up[k] = (float)direction * (cloth->at[cell(cloth, column, row)][k] - cloth->at[cell(cloth, column, row - direction * step)][k]);
						}
					}
					cross(along, up, normal);
					if (dot(normal, normal) < 1e-14f)
					{
						// (where all of it comes together)
						slopes(cloth, step, column, row > cloth->rows / 2 ? row - step : row + step, along, up);
						cross(along, up, normal);
					}
					unit(normal);
					for (int k = 0; k < 3; k++)
					{
						normal[k] *= face == 0 ? 1.0f : -1.0f;
						up[k] *= (float)direction;
						position[k] = cloth->at[cell(cloth, column, row)][k] + (rim ? 0.0f : 0.0015f * normal[k]);
					}
					// (mirrored if it must be, for its foot to be its foot)
					cross(along, normal, turned);
					mirrored = dot(turned, up) < 0.0f ? -1.0f : 1.0f;
					for (int k = 0; k < 3; k++)
					{
						tangent[k] = along[k] * mirrored;
					}
					share = mirrored > 0.0f ? share : 1.0f - share;
					position[0] += at[0];
					position[2] += at[1];
					row_now[i] = add_vertex(mesh, position, normal, tangent, ((float)width * CLOTH_WIDTH + 1.5f + (CLOTH_WIDTH - 3.0f) * share) / 2048.0f, (by_height ? cloth->flat[cell(cloth, column, row)][1] : from + (to - from) * (float)j / (float)high) / SHEET_TALL);
				}
				for (int i = 0; j > 0 && i < CELLS; i += step)
				{
					add_triangle(mesh, under[i], under[i + step], row_now[i + step]);
					add_triangle(mesh, under[i], row_now[i + step], row_now[i]);
				}
				memcpy(under, row_now, sizeof(under));
			}
		}
	}
}

// ---------------------------------------------------------------------------
// The tents: what holds them, then their cloths

#define MOST_CLOTHS 24
#define MOST_POLES 260

typedef struct
{
	cloth_t cloth;
	int first, last;
	float from, to;
	int widths[4];
	int width_count;
	bool by_height;                        // its places on the sheet are as high as it was cut
	bool borrowed;                         // the cloth is another piece's: its other half
} piece_t;

typedef struct
{
	const rock_tent_t *plan;
	piece_t pieces[MOST_CLOTHS];
	int piece_count;
	rock_wood_t poles[MOST_POLES];
	int pole_count;
	float cord;                            // its ropes' radius, its pegs'
	float peg;
	bool ok;
} tent_t;

static float any(tent_t *tent, uint32_t what)
{
	return random_signed(tent->plan->seed * 977u + 5u, what);
}

static rock_wood_t *new_pole(tent_t *tent, int points)
{
	rock_wood_t *pole = &tent->poles[tent->pole_count < MOST_POLES ? tent->pole_count++ : MOST_POLES - 1];

	rock_wood_defaults(pole);
	pole->board = false;
	pole->point_count = points;
	pole->seed = tent->plan->seed * 1000u + (uint32_t)tent->pole_count;
	return pole;
}

static void put_point(rock_wood_t *pole, int which, float x, float y, float z, float radius)
{
	pole->points[which][0] = x;
	pole->points[which][1] = y;
	pole->points[which][2] = z;
	pole->points[which][3] = radius;
}

// A pole, a little crooked
static void pole_between(tent_t *tent, float ax, float ay, float az, float bx, float by, float bz, float radius, float bend)
{
	rock_wood_t *pole = new_pole(tent, 5);

	for (int i = 0; i < 5; i++)
	{
		float t = (float)i / 4.0f, off = bend * sinf(0.5f * TURN * t);
		float x = random_signed(pole->seed, 70u + (uint32_t)i), z = random_signed(pole->seed, 80u + (uint32_t)i);

		put_point(pole, i, ax + (bx - ax) * t + off * x, ay + (by - ay) * t + off * z, az + (bz - az) * t + off * (x - z), radius * (1.06f - 0.16f * t));
	}
}

static void rope_between(tent_t *tent, float ax, float ay, float az, float bx, float by, float bz, float sag)
{
	rock_wood_t *rope = new_pole(tent, 5);

	rope->rough = 0.0f;
	for (int i = 0; i < 5; i++)
	{
		float t = (float)i / 4.0f;

		put_point(rope, i, ax + (bx - ax) * t, ay + (by - ay) * t - sag * 4.0f * t * (1.0f - t), az + (bz - az) * t, tent->cord);
	}
}

// Rope wound round a pole there, that runs so
static void lash(tent_t *tent, float x, float y, float z, const float way_in[3], float radius, int turns)
{
	rock_wood_t *rope = new_pole(tent, 7 * turns + 1);             // (3 turns at most: WOOD_MAX_POINTS)
	float way[3] = { way_in[0], way_in[1], way_in[2] }, side[3], up[3];

	unit(way);
	cross(way, fabsf(way[1]) > 0.8f ? (float[3]){ 1.0f, 0.0f, 0.0f } : (float[3]){ 0.0f, 1.0f, 0.0f }, side);
	unit(side);
	cross(way, side, up);
	rope->rough = 0.0f;
	for (int i = 0; i < rope->point_count; i++)
	{
		float angle = TURN * (float)i / 7.0f, along = 0.015f * ((float)i / 7.0f - 0.5f * (float)turns);

		put_point(rope, i, x + radius * (cosf(angle) * side[0] + sinf(angle) * up[0]) + way[0] * along, y + radius * (cosf(angle) * side[1] + sinf(angle) * up[1]) + way[1] * along,
			z + radius * (cosf(angle) * side[2] + sinf(angle) * up[2]) + way[2] * along, tent->cord);
	}
}

// A peg, driven in leaning away from what pulls at it (from there)
static void peg(tent_t *tent, float x, float z, float from_x, float from_z)
{
	float away[2] = { x - from_x, z - from_z }, length = sqrtf(away[0] * away[0] + away[1] * away[1]) + 1e-5f;
	rock_wood_t *pole = new_pole(tent, 3);

	away[0] /= length;
	away[1] /= length;
	pole->ends[0] = WOOD_CUT;
	for (int i = 0; i < 3; i++)
	{
		float y = -0.16f + 0.15f * (float)i;

		put_point(pole, i, x + away[0] * y * 0.45f, y, z + away[1] * y * 0.45f, tent->peg);
	}
}

static void rope_to_peg(tent_t *tent, float ax, float ay, float az, float x, float z)
{
	float sag = 0.018f * sqrtf((x - ax) * (x - ax) + ay * ay + (z - az) * (z - az));

	peg(tent, x, z, ax, az);
	rope_between(tent, ax, ay, az, x, 0.085f, z, sag);
	lash(tent, x + 0.0f, 0.085f, z, (float[3]){ 0.0f, 1.0f, 0.0f }, tent->peg + 0.0055f, 1);
}

static piece_t *new_piece(tent_t *tent, int panels, int rows, cloth_shape_t shape, const void *of, float from, float to)
{
	piece_t *piece = &tent->pieces[tent->piece_count++];

	memset(piece, 0, sizeof(*piece));
	piece->last = rows;
	piece->from = from;
	piece->to = to;
	{
		// (each of the three once, in some order)
		uint32_t pick = hash(tent->plan->seed, (uint32_t)tent->piece_count, 5u, 7u);
		int turn = (pick & 1u) != 0 ? 1 : 2;

		for (int i = 0; i < 3; i++)
		{
			piece->widths[i] = ((int)((pick >> 3) % CLOTHS) + i * turn) % CLOTHS;
		}
	}
	piece->width_count = 3;
	if (!cloth_create(&piece->cloth, panels, rows, shape, of, tent->plan->seed * 31u + (uint32_t)tent->piece_count * 7u))
	{
		tent->ok = false;
	}
	return piece;
}

// --- Over a ridge ---

typedef struct
{
	int panels;                            // how long it is
	float high;
	float half;                            // half as wide as it is
	float eave;                            // how far its cloth ends over the ground
	float doors[2];                        // each flap's: how far it is open (radians)
} ridge_t;

static const ridge_t ridge_tall = { 5, 2.05f, 1.30f, 0.0f, { 1.95f, 1.95f } };
static const ridge_t ridge_low = { 4, 1.55f, 1.10f, 0.0f, { 0.16f, 2.10f } };
static const ridge_t ridge_fly = { 5, 2.00f, 1.42f, 0.85f, { 0.0f, 0.0f } };

static float ridge_long(const ridge_t *ridge)
{
	return PANEL * (float)ridge->panels;
}

static void ridge_roof_shape(const void *shape, float a, float b, float out[3])
{
	const ridge_t *ridge = shape;
	float t = 2.0f * b - 1.0f;

	out[0] = ridge->half * t;
	out[1] = 0.03f + ridge->eave + (ridge->high - ridge->eave) * (1.0f - fabsf(t));
	out[2] = (0.5f - a) * ridge_long(ridge);
}

static void ridge_back_shape(const void *shape, float a, float b, float out[3])
{
	const ridge_t *ridge = shape;

	out[0] = (1.0f - 2.0f * a) * ridge->half * (1.0f - 0.985f * b);
	out[1] = 0.03f + (ridge->high - 0.02f) * b;
	out[2] = -0.5f * ridge_long(ridge) + 0.03f;
}

typedef struct
{
	const ridge_t *ridge;
	float side;                            // -1, 1
	float open;                            // radians
} flap_t;

static void ridge_flap_shape(const void *shape, float a, float b, float out[3])
{
	const flap_t *flap = shape;
	const ridge_t *ridge = flap->ridge;
	float hinge[3] = { -flap->side * ridge->half, ridge->high, 0.0f };
	float place[3] = { flap->side * ridge->half * (1.0f - 0.985f * b) * (1.0f - a), 0.03f + (ridge->high - 0.02f) * b, 0.0f };
	float off[3] = { place[0] - flap->side * ridge->half, place[1], 0.0f }, turned[3];
	float along;

	// (turned about the edge it is sewn on by)
	unit(hinge);
	along = dot(off, hinge);
	cross(hinge, off, turned);
	for (int k = 0; k < 3; k++)
	{
		float across = off[k] - hinge[k] * along;

		out[k] = hinge[k] * along + across * cosf(flap->open) + (turned[k] * (turned[2] > 0.0f ? 1.0f : -1.0f)) * sinf(flap->open);
	}
	out[0] += flap->side * ridge->half;
	out[1] = fmaxf(out[1], 0.03f);
	out[2] += 0.5f * ridge_long(ridge) + 0.01f;
}

static void make_ridge(tent_t *tent, const ridge_t *ridge)
{
	const int panels = ridge->panels, rows = 56;
	const bool fly = ridge->eave > 0.0f;
	const float pole_z = 0.5f * ridge_long(ridge) + 0.046f;
	rod_t bar = { { 0.0f, ridge->high - 0.02f, -2.0f }, { 0.0f, ridge->high - 0.02f, 2.0f }, 0.044f };
	piece_t *roof, *other, *back;

	pole_between(tent, 0.0f, ridge->high - 0.022f, -pole_z - 0.24f, 0.0f, ridge->high - 0.022f, pole_z + 0.22f, 0.037f, 0.004f);
	for (int end = -1; end <= 1 && fly; end += 2)
	{
		// (two uprights: it is open all round)
		float z = (float)end * (pole_z + 0.06f), lean = 0.05f * any(tent, 24u + (uint32_t)(end + 1));

		pole_between(tent, lean, -0.35f, z, 0.075f, ridge->high + 0.14f, z, 0.041f, 0.016f);
		lash(tent, 0.037f, ridge->high - 0.02f, z, (float[3]){ 0.0f, 0.7f, 0.7f }, 0.083f, 3);
	}
	for (int end = -1; end <= 1 && !fly; end += 2)
	{
		for (int side = -1; side <= 1; side += 2)
		{
			// (crossed under the ridge, one before the other)
			float z = (float)end * pole_z, s = (float)side, parted = side > 0 ? 0.078f * (float)end : 0.0f;
			float way[3] = { -s * (ridge->half + 0.02f), ridge->high - 0.09f, parted };
			float past = 1.14f + 0.04f * any(tent, 20u + (uint32_t)(side + 2 * end + 3));

			pole_between(tent, s * (ridge->half + 0.02f) - way[0] * 0.15f, -0.15f * way[1], z - 0.15f * parted, s * (ridge->half + 0.02f) + way[0] * past, way[1] * past, z + parted * past, 0.036f, 0.010f);
			for (int k = 0; k < 4; k++)
			{
				float t = 0.10f + 0.23f * (float)k;

				lash(tent, s * (ridge->half + 0.015f) + way[0] * t, way[1] * t + 0.01f, z + 0.5f * parted * t - 0.008f * (float)end, way, 0.047f + 0.5f * fabsf(parted) * t, 1);
			}
		}
		lash(tent, 0.0f, ridge->high - 0.075f, (float)end * (pole_z + 0.037f), (float[3]){ 0.25f, 0.1f, 1.0f }, 0.074f, 3);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		// (a fly's behind it as before it)
		if (fly || side > 0)
		{
			rope_to_peg(tent, 0.0f, ridge->high + 0.015f, -pole_z - 0.17f, fly ? 0.95f * (float)side : 0.1f * any(tent, 1u), -pole_z - (fly ? 1.55f : 1.90f));
		}
	}
	rope_to_peg(tent, 0.0f, ridge->high + 0.015f, pole_z + 0.16f, fly ? 0.95f : 1.75f, pole_z + 1.6f);
	rope_to_peg(tent, 0.0f, ridge->high + 0.015f, pole_z + 0.16f, fly ? -0.95f : -1.75f, pole_z + 1.6f);
	// Its roof: down to the ground on both sides
	roof = new_piece(tent, panels, rows * 2, ridge_roof_shape, ridge, 0.0f, fminf(1.03f * sqrtf(ridge->half * ridge->half + (ridge->high - ridge->eave) * (ridge->high - ridge->eave)), 2.52f));
	back = fly ? NULL : new_piece(tent, 4, rows, ridge_back_shape, ridge, 0.0f, ridge->high);
	if (!tent->ok)
	{
		return;
	}
	for (int panel = 0; panel <= panels; panel++)
	{
		for (int side = 0; side < 2; side++)
		{
			size_t i = cell(&roof->cloth, panel * CELLS, side * rows * 2);
			const float *at = roof->cloth.at[i];
			float x = at[0] * 1.075f + 0.02f * any(tent, 40u + (uint32_t)(panel * 2 + side)), z = at[2] + 0.04f * any(tent, 60u + (uint32_t)(panel * 2 + side));

			if (fly && (panel == 1 || panel == panels - 1))
			{
				continue;
			}
			roof->cloth.held[i] = true;
			if (fly)
			{
				rope_to_peg(tent, at[0], at[1] + 0.01f, at[2], at[0] * 1.55f, at[2] * 1.18f + 0.06f * any(tent, 60u + (uint32_t)(panel * 2 + side)));
				continue;
			}
			peg(tent, x, z, 0.0f, z);
			rope_between(tent, at[0], at[1] + 0.02f, at[2], x, 0.06f, z, 0.0f);
		}
	}
	for (int row = 0; row <= rows * 2; row++)
	{
		if ((!fly && row % 14 == 0) || row == rows)
		{
			roof->cloth.held[cell(&roof->cloth, 0, row)] = true;
			roof->cloth.held[cell(&roof->cloth, panels * CELLS, row)] = true;
		}
	}
	cloth_hang(&roof->cloth, fly ? 1.014f : 1.008f, fly ? 1.012f : 1.007f, &bar, 1);
	roof->first = 0;
	roof->last = rows;
	for (int row = 0; row <= rows && !fly; row++)
	{
		// (sewn to the roof's edges)
		for (int side = 0; side < 2; side++)
		{
			size_t i = cell(&back->cloth, side * back->cloth.columns, row);

			back->cloth.held[i] = true;
			memcpy(back->cloth.at[i], roof->cloth.at[cell(&roof->cloth, panels * CELLS, side == 0 ? rows * 2 - row : row)], 3 * sizeof(float));
			back->cloth.at[i][2] += 0.012f;
		}
	}
	for (int column = 0; !fly && column <= back->cloth.columns; column++)
	{
		back->cloth.held[cell(&back->cloth, column, rows)] = true;
		if (column % CELLS == 0)
		{
			back->cloth.held[cell(&back->cloth, column, 0)] = true;
		}
	}
	if (!fly)
	{
		cloth_hang(&back->cloth, 1.012f, 1.012f, NULL, 0);
	}
	for (int side = -1; side <= 1 && !fly; side += 2)
	{
		float open = ridge->doors[side < 0 ? 0 : 1];
		flap_t flap = { ridge, (float)side, open + (open > 1.0f ? 0.22f : 0.03f) * any(tent, 5u + (uint32_t)side) };
		piece_t *piece = new_piece(tent, 2, rows, ridge_flap_shape, &flap, 0.0f, ridge->high);
		const float *corner;

		if (!tent->ok)
		{
			return;
		}
		for (int row = 0; row <= rows; row++)
		{
			size_t i = cell(&piece->cloth, 0, row);

			piece->cloth.held[i] = true;
			memcpy(piece->cloth.at[i], roof->cloth.at[cell(&roof->cloth, 0, side < 0 ? row : rows * 2 - row)], 3 * sizeof(float));
			piece->cloth.at[i][2] += 0.008f;
		}
		for (int column = 0; column <= piece->cloth.columns; column++)
		{
			piece->cloth.held[cell(&piece->cloth, column, rows)] = true;
		}
		piece->cloth.held[cell(&piece->cloth, piece->cloth.columns, 0)] = true;
		cloth_hang(&piece->cloth, 1.02f, 1.02f, NULL, 0);
		corner = piece->cloth.at[cell(&piece->cloth, piece->cloth.columns, 0)];
		rope_to_peg(tent, corner[0], corner[1], corner[2], corner[0] + (open > 1.0f ? 0.55f * (float)side : 0.0f), corner[2] + 0.25f);
	}
	other = &tent->pieces[tent->piece_count++];
	*other = *roof;
	other->borrowed = true;
	other->first = rows * 2;
	other->last = rows;
	other->widths[0] = roof->widths[1];
	other->widths[1] = roof->widths[2];
	other->widths[2] = roof->widths[0];
}

static void make_tall_ridge(tent_t *tent)
{
	make_ridge(tent, &ridge_tall);
}

static void make_low_ridge(tent_t *tent)
{
	make_ridge(tent, &ridge_low);
}

static void make_fly(tent_t *tent)
{
	make_ridge(tent, &ridge_fly);
}

// --- On a bar ---

#define LEAN_HALF 1.60f
#define LEAN_HIGH 2.00f

static void lean_shape(const void *shape, float a, float b, float out[3])
{
	(void)shape;
	out[0] = (2.0f * a - 1.0f) * LEAN_HALF;
	out[1] = 0.30f + (LEAN_HIGH - 0.30f) * b;
	out[2] = -1.20f + 1.90f * b;
}

static void make_lean_to(tent_t *tent)
{
	const int panels = 5, rows = 56;
	const float bar_z = 0.76f, bar_y = LEAN_HIGH + 0.015f;
	piece_t *roof = new_piece(tent, panels, rows, lean_shape, NULL, 0.0f, 2.52f);
	float drop = 0.06f * any(tent, 1u);

	if (!tent->ok)
	{
		return;
	}
	pole_between(tent, -1.86f, bar_y + drop, bar_z, 1.84f, bar_y - drop, bar_z, 0.036f, 0.016f);
	for (int side = -1; side <= 1; side += 2)
	{
		float x = (float)side * 1.70f, lean = 0.05f * any(tent, 3u + (uint32_t)side), top = bar_y - drop * (float)side;

		pole_between(tent, x + lean, -0.35f, bar_z + 0.075f, x, top + 0.14f, bar_z + 0.075f, 0.041f, 0.016f);
		lash(tent, x, top, bar_z + 0.037f, (float[3]){ 0.7f, 0.7f, 0.0f }, 0.083f, 3);
		rope_to_peg(tent, x, top + 0.05f, bar_z + 0.08f, x + 0.55f * (float)side, 2.45f + 0.15f * any(tent, 8u + (uint32_t)side));
	}
	for (int panel = 0; panel <= panels; panel++)
	{
		size_t head = cell(&roof->cloth, panel * CELLS, rows), foot = cell(&roof->cloth, panel * CELLS, 0);
		float *at = roof->cloth.at[head];

		at[1] += -drop * at[0] / 1.8f - 0.02f;
		roof->cloth.held[head] = true;
		lash(tent, at[0], bar_y - drop * at[0] / 1.8f - 0.008f, bar_z - 0.004f, (float[3]){ 1.0f, 0.0f, 0.0f }, 0.058f, 1);
		if (panel != 1 && panel != 4)
		{
			at = roof->cloth.at[foot];
			at[1] += 0.05f * any(tent, 20u + (uint32_t)panel);
			roof->cloth.held[foot] = true;
			rope_to_peg(tent, at[0], at[1] + 0.01f, at[2] + 0.015f, at[0] * 1.08f, at[2] - 0.42f);
		}
	}
	cloth_hang(&roof->cloth, 1.012f, 1.010f, NULL, 0);
}

// --- Pavilions: walls, a roof, round some outline ---

// Its outline at the eaves: a rectangle grown by a radius all round (none of
// it but the radius: a circle), walked from the middle of its front, as
// seen from above against the clock
typedef struct
{
	int panels;                            // round it; its posts are at the odd borders, its door between the first and the last
	float core_x, core_z;                  // half the rectangle
	float radius;
	float ridge;                           // half as long as its top is
	float wall, high;
	int roof[4], fringe[4], walls[4];      // which widths of cloth, over and over
} hall_t;

static const hall_t round_hall = { 20, 0.0f, 0.0f, 2.08f, 0.0f, 1.92f, 3.40f, { 0, 1, 2, 1 }, { 1, 2, 1, 0 }, { 0, 2, 0, 0 } };
static const hall_t long_hall = { 30, 1.82f, 0.0f, 1.90f, 1.82f, 2.00f, 3.45f, { 0, 1, 2, 1 }, { 1, 0, 1, 2 }, { 0, 0, 2, 0 } };
static const hall_t square_hall = { 24, 1.80f, 1.80f, 0.15f, 0.0f, 1.95f, 3.35f, { 1, 1, 1, 1 }, { 0, 1, 2, 1 }, { 0, 2, 0, 0 } };

#define HALL_POST -0.28f                   // its posts, from its eaves

// So far round it (0..1), so far out from its eaves; which way is out there
static void hall_outline(const hall_t *hall, float a, float off, float out[2], float outward[2])
{
	float quarter = 0.25f * TURN * hall->radius;
	const float lengths[9] = { hall->core_x, quarter, 2.0f * hall->core_z, quarter, 2.0f * hall->core_x, quarter, 2.0f * hall->core_z, quarter, hall->core_x };
	static const float corner_x[4] = { 1.0f, 1.0f, -1.0f, -1.0f }, corner_z[4] = { 1.0f, -1.0f, -1.0f, 1.0f };
	float along = (a - floorf(a)) * 4.0f * (hall->core_x + hall->core_z + quarter);
	float core[2] = { 0.0f, hall->core_z }, angle = 0.0f;
	int leg = 0;

	while (leg < 8 && along > lengths[leg])
	{
		along -= lengths[leg++];
	}
	if (leg % 2 == 1)
	{
		int corner = leg / 2;

		angle = 0.25f * TURN * ((float)corner + along / fmaxf(quarter, 1e-6f));
		core[0] = corner_x[corner] * hall->core_x;
		core[1] = corner_z[corner] * hall->core_z;
	}
	else
	{
		angle = 0.25f * TURN * (float)(leg / 2);
		switch (leg)
		{
			case 0: core[0] = along; core[1] = hall->core_z; break;
			case 2: core[0] = hall->core_x; core[1] = hall->core_z - along; break;
			case 4: core[0] = hall->core_x - along; core[1] = -hall->core_z; break;
			case 6: core[0] = -hall->core_x; core[1] = along - hall->core_z; break;
			default: core[0] = along - hall->core_x; core[1] = hall->core_z; break;
		}
	}
	outward[0] = sinf(angle);
	outward[1] = cosf(angle);
	out[0] = core[0] + (hall->radius + off) * outward[0];
	out[1] = core[1] + (hall->radius + off) * outward[1];
}

// On the straight poles from post to post, and so far out from them
static void hall_poles(const hall_t *hall, float a, float off, float out[2])
{
	float border = (a - floorf(a)) * (float)hall->panels, from = 2.0f * floorf(0.5f * (border - 1.0f)) + 1.0f;
	float one[2], other[2], unused[2], outward[2], share = 0.5f * (border - from);

	hall_outline(hall, a, 0.0f, unused, outward);
	hall_outline(hall, from / (float)hall->panels, HALL_POST, one, unused);
	hall_outline(hall, (from + 2.0f) / (float)hall->panels, HALL_POST, other, unused);
	for (int k = 0; k < 2; k++)
	{
		out[k] = one[k] + (other[k] - one[k]) * share + outward[k] * off;
	}
}

static void hall_roof_shape(const void *shape, float a, float b, float out[3])
{
	const hall_t *hall = shape;
	float eave[2], outward[2], top;

	hall_outline(hall, a, 0.0f, eave, outward);
	top = fminf(fmaxf(eave[0], -hall->ridge), hall->ridge);
	out[0] = eave[0] + (top + 0.062f * outward[0] - eave[0]) * b;
	out[1] = hall->wall + (hall->high - hall->wall) * b;
	out[2] = eave[1] + (0.062f * outward[1] - eave[1]) * b;
}

static void hall_fringe_shape(const void *shape, float a, float b, float out[3])
{
	const hall_t *hall = shape;
	float scallop = fabsf(sinf(0.5f * TURN * a * (float)hall->panels)), at[2], outward[2];

	hall_outline(hall, a, 0.012f, at, outward);
	out[0] = at[0];
	out[1] = hall->wall - (0.17f + 0.09f * sqrtf(scallop)) * (1.0f - b);
	out[2] = at[1];
}

static void hall_wall_shape(const void *shape, float a, float b, float out[3])
{
	const hall_t *hall = shape;
	float share = (1.0f + a * (float)(hall->panels - 2)) / (float)hall->panels, foot[2], head[2], outward[2];

	hall_outline(hall, share, -0.05f, foot, outward);
	hall_poles(hall, share, 0.055f, head);
	out[0] = foot[0] + (head[0] - foot[0]) * b;
	out[1] = 0.02f + (hall->wall - 0.11f) * b;
	out[2] = foot[1] + (head[1] - foot[1]) * b;
}

typedef struct
{
	const hall_t *hall;
	float side;
} curtain_t;

// Drawn to the door's side, tied there at half its height
static void hall_curtain_shape(const void *shape, float a, float b, float out[3])
{
	const curtain_t *curtain = shape;
	float round = 4.0f * (curtain->hall->core_x + curtain->hall->core_z) + TURN * curtain->hall->radius;
	float tied = expf(-(b - 0.52f) * (b - 0.52f) / 0.020f);
	float wide = (0.17f + 0.07f * b * b) * (1.0f - 0.50f * tied);
	float pleat = sinf(TURN * 3.5f * a) * (0.040f + 0.010f * sinf(3.0f * b)) * (1.0f - 0.45f * tied);
	float at[2];

	hall_poles(curtain->hall, curtain->side * (1.0f / (float)curtain->hall->panels - (0.022f + 1.1f * a * wide) / round), 0.075f + 0.08f * (1.0f - b) + pleat, at);
	out[0] = at[0];
	out[1] = 0.035f + (curtain->hall->wall - 0.13f) * b;
	out[2] = at[1];
}

static void make_hall(tent_t *tent, const hall_t *hall)
{
	const int rows = 40, panels = hall->panels;
	piece_t *roof = new_piece(tent, panels, rows, hall_roof_shape, hall, 0.42f, 2.52f);
	piece_t *fringe = new_piece(tent, panels, 8, hall_fringe_shape, hall, 0.45f, 0.71f);
	piece_t *wall = new_piece(tent, panels - 2, rows, hall_wall_shape, hall, 0.0f, hall->wall - 0.02f);
	rod_t rods[24];

	for (int c = 0; c < 2; c++)
	{
		curtain_t curtain = { hall, c == 0 ? -1.0f : 1.0f };
		piece_t *piece = new_piece(tent, 4, rows, hall_curtain_shape, &curtain, 0.0f, hall->wall - 0.04f);
		float at[2];

		piece->widths[0] = piece->widths[1] = piece->widths[2] = 1;
		hall_poles(hall, curtain.side * (1.0f / (float)panels - 0.0065f), 0.10f, at);
		lash(tent, at[0], 0.035f + 0.52f * (hall->wall - 0.13f), at[1], (float[3]){ 0.0f, 1.0f, 0.0f }, 0.068f, 2);
	}
	if (!tent->ok)
	{
		return;
	}
	roof->width_count = fringe->width_count = wall->width_count = 4;
	memcpy(roof->widths, hall->roof, sizeof(roof->widths));
	memcpy(fringe->widths, hall->fringe, sizeof(fringe->widths));
	memcpy(wall->widths, hall->walls, sizeof(wall->widths));
	roof->cloth.closed = fringe->cloth.closed = true;
	for (int side = hall->ridge > 0.0f ? -1 : 1; side <= 1; side += 2)
	{
		float x = hall->ridge * (float)side;

		pole_between(tent, x, -0.3f, 0.0f, x, hall->high + 0.24f, 0.0f, 0.052f, 0.010f);
		lash(tent, x, hall->high + 0.012f, 0.0f, (float[3]){ 0.0f, 1.0f, 0.0f }, 0.060f, 3);
	}
	if (hall->ridge > 0.0f)
	{
		pole_between(tent, -hall->ridge, hall->high - 0.03f, 0.0f, hall->ridge, hall->high - 0.03f, 0.0f, 0.045f, 0.006f);
	}
	for (int border = 1; border < panels; border += 2)
	{
		float a = (float)border / (float)panels, eave[2], post[2], next[2], stake[2], outward[2];

		hall_outline(hall, a, 0.0f, eave, outward);
		hall_outline(hall, a, HALL_POST, post, outward);
		hall_outline(hall, (float)(border + 2) / (float)panels, HALL_POST, next, stake);
		hall_outline(hall, a, 1.37f + 0.12f * any(tent, 30u + (uint32_t)border), stake, outward);
		pole_between(tent, post[0], -0.3f, post[1], post[0], hall->wall - 0.02f, post[1], 0.027f, 0.010f);
		pole_between(tent, post[0], hall->wall - 0.08f, post[1], next[0], hall->wall - 0.08f, next[1], 0.021f, 0.004f);
		rods[border / 2] = (rod_t){ { post[0], hall->wall - 0.08f, post[1] }, { next[0], hall->wall - 0.08f, next[1] }, 0.034f };
		lash(tent, post[0], hall->wall - 0.08f, post[1], (float[3]){ 0.0f, 1.0f, 0.0f }, 0.040f, 2);
		roof->cloth.held[cell(&roof->cloth, border * CELLS, 0)] = true;
		rope_to_peg(tent, eave[0], hall->wall, eave[1], stake[0], stake[1]);
	}
	for (int column = 0; column <= roof->cloth.columns; column++)
	{
		roof->cloth.held[cell(&roof->cloth, column, rows)] = true;
	}
	cloth_hang(&roof->cloth, 1.004f, 1.006f, rods, panels / 2);
	for (int column = 0; column <= fringe->cloth.columns; column++)
	{
		size_t i = cell(&fringe->cloth, column, 8);

		fringe->cloth.held[i] = true;
		memcpy(fringe->cloth.at[i], roof->cloth.at[cell(&roof->cloth, column, 0)], 3 * sizeof(float));
	}
	cloth_hang(&fringe->cloth, 1.03f, 1.0f, NULL, 0);
	for (int column = 0; column <= wall->cloth.columns; column++)
	{
		wall->cloth.held[cell(&wall->cloth, column, rows)] = true;
		if (column % CELLS == 0)
		{
			const float *at = wall->cloth.at[cell(&wall->cloth, column, 0)];
			float foot[2], outward[2];

			hall_outline(hall, (1.0f + (float)(column / CELLS)) / (float)panels, 0.0f, foot, outward);
			wall->cloth.held[cell(&wall->cloth, column, 0)] = true;
			peg(tent, at[0] + 0.04f * outward[0], at[2] + 0.04f * outward[1], at[0] - outward[0], at[2] - outward[1]);
		}
	}
	for (int row = 0; row <= rows; row += 8)
	{
		wall->cloth.held[cell(&wall->cloth, 0, row)] = true;
		wall->cloth.held[cell(&wall->cloth, wall->cloth.columns, row)] = true;
	}
	cloth_hang(&wall->cloth, 1.035f, 1.012f, NULL, 0);
}

static void make_round(tent_t *tent)
{
	make_hall(tent, &round_hall);
}

static void make_long(tent_t *tent)
{
	make_hall(tent, &long_hall);
}

static void make_square(tent_t *tent)
{
	make_hall(tent, &square_hall);
}

// --- A bell ---

#define BELL_PANELS 20
#define BELL_DOOR 2                        // panels, to each side of its front's middle
#define BELL_RADIUS 2.10f
#define BELL_HIGH 2.95f
#define BELL_SEAM 40                       // the row its lower cloths end at, the upper begin

// A place turned about a line, by an angle, the way that takes it outward
static void turn_about(float at[3], const float from[3], const float to[3], float angle, const float outward[3])
{
	float way[3], off[3], turned[3], along;

	for (int k = 0; k < 3; k++)
	{
		way[k] = to[k] - from[k];
		off[k] = at[k] - from[k];
	}
	unit(way);
	along = dot(off, way);
	cross(way, off, turned);
	for (int k = 0; k < 3; k++)
	{
		at[k] = from[k] + way[k] * along + (off[k] - way[k] * along) * cosf(angle);
	}
	for (int k = 0; k < 3; k++)
	{
		at[k] += turned[k] * (dot(turned, outward) >= 0.0f ? 1.0f : -1.0f) * sinf(angle);
	}
}

static void bell_place(float border, float b, float out[3])
{
	float angle = TURN * border / BELL_PANELS, radius = BELL_RADIUS + (0.055f - BELL_RADIUS) * b;

	out[0] = radius * sinf(angle);
	out[1] = 0.03f + BELL_HIGH * b;
	out[2] = radius * cosf(angle);
}

static void bell_shape(const void *shape, float a, float b, float out[3])
{
	(void)shape;
	bell_place((float)BELL_DOOR + a * (float)(BELL_PANELS - 2 * BELL_DOOR), b, out);
}

typedef struct
{
	float side, open;
} bell_flap_t;

static void bell_flap_shape(const void *shape, float a, float b, float out[3])
{
	const bell_flap_t *flap = shape;
	float from[3], to[3], outward[3];

	bell_place(flap->side * BELL_DOOR * (1.0f - a), b, out);
	bell_place(flap->side * BELL_DOOR, 0.0f, from);
	bell_place(flap->side * BELL_DOOR, 1.0f, to);
	bell_place(0.0f, 0.0f, outward);
	turn_about(out, from, to, flap->open, outward);
	out[1] = fmaxf(out[1], 0.03f);
}

// Its rows over the seam, from the same cloth
static void sew_upper(tent_t *tent, piece_t *piece)
{
	piece_t *upper = &tent->pieces[tent->piece_count++];

	*upper = *piece;
	upper->borrowed = true;
	piece->last = BELL_SEAM;
	piece->to = 2.25f;
	upper->first = BELL_SEAM;
	upper->from = 0.55f;
	upper->to = 1.95f;
	upper->widths[0] = piece->widths[1];
	upper->widths[1] = piece->widths[2];
	upper->widths[2] = piece->widths[0];
}

static void make_bell(tent_t *tent)
{
	const int rows = 64;
	piece_t *roof = new_piece(tent, BELL_PANELS - 2 * BELL_DOOR, rows, bell_shape, NULL, 0.0f, 2.25f);

	if (!tent->ok)
	{
		return;
	}
	pole_between(tent, 0.0f, -0.3f, 0.0f, 0.0f, BELL_HIGH + 0.24f, 0.0f, 0.050f, 0.012f);
	lash(tent, 0.0f, BELL_HIGH + 0.045f, 0.0f, (float[3]){ 0.0f, 1.0f, 0.0f }, 0.057f, 3);
	for (int column = 0; column <= roof->cloth.columns; column++)
	{
		roof->cloth.held[cell(&roof->cloth, column, rows)] = true;
		if (column % CELLS == 0)
		{
			size_t i = cell(&roof->cloth, column, 0);
			const float *at = roof->cloth.at[i];
			float x = at[0] * 1.065f, z = at[2] * 1.065f;

			roof->cloth.held[i] = true;
			peg(tent, x, z, 0.0f, 0.0f);
			rope_between(tent, at[0], at[1] + 0.02f, at[2], x, 0.06f, z, 0.0f);
		}
	}
	for (int row = 0; row <= rows; row += 8)
	{
		roof->cloth.held[cell(&roof->cloth, 0, row)] = true;
		roof->cloth.held[cell(&roof->cloth, roof->cloth.columns, row)] = true;
	}
	for (int k = 0; k < 5; k++)
	{
		// (stayed from half its height, on its seams)
		static const int borders[5] = { 3, 6, 10, 14, 17 };
		size_t i = cell(&roof->cloth, (borders[k] - BELL_DOOR) * CELLS, 32);
		const float *at = roof->cloth.at[i];
		float away = (3.05f + 0.12f * any(tent, 11u + (uint32_t)k)) / sqrtf(at[0] * at[0] + at[2] * at[2]);

		roof->cloth.held[i] = true;
		rope_to_peg(tent, at[0], at[1], at[2], at[0] * away, at[2] * away);
	}
	cloth_hang(&roof->cloth, 1.008f, 1.010f, NULL, 0);
	for (int side = -1; side <= 1; side += 2)
	{
		bell_flap_t flap = { (float)side, 2.35f + 0.20f * any(tent, 3u + (uint32_t)side) };
		piece_t *piece = new_piece(tent, BELL_DOOR, rows, bell_flap_shape, &flap, 0.0f, 2.25f);
		const float *corner;

		if (!tent->ok)
		{
			return;
		}
		for (int row = 0; row <= rows; row++)
		{
			size_t i = cell(&piece->cloth, 0, row);

			piece->cloth.held[i] = true;
			memcpy(piece->cloth.at[i], roof->cloth.at[cell(&roof->cloth, side > 0 ? 0 : roof->cloth.columns, row)], 3 * sizeof(float));
		}
		for (int column = 0; column <= piece->cloth.columns; column++)
		{
			piece->cloth.held[cell(&piece->cloth, column, rows)] = true;
		}
		piece->cloth.held[cell(&piece->cloth, piece->cloth.columns, 0)] = true;
		cloth_hang(&piece->cloth, 1.02f, 1.02f, NULL, 0);
		corner = piece->cloth.at[cell(&piece->cloth, piece->cloth.columns, 0)];
		rope_to_peg(tent, corner[0], corner[1], corner[2], corner[0] + 0.45f * (float)side, corner[2] + 0.35f);
		sew_upper(tent, piece);
	}
	sew_upper(tent, roof);
}

// --- A market's stall ---

#define STALL_HALF 1.60f

static void stall_roof_shape(const void *shape, float a, float b, float out[3])
{
	(void)shape;
	out[0] = (2.0f * a - 1.0f) * STALL_HALF;
	out[1] = 2.06f + 0.52f * b;
	out[2] = 1.42f - 2.38f * b;
}

static void stall_fringe_shape(const void *shape, float a, float b, float out[3])
{
	float scallop = fabsf(sinf(0.5f * TURN * a * 5.0f));

	stall_roof_shape(shape, a, 0.0f, out);
	out[1] -= (0.16f + 0.09f * sqrtf(scallop)) * (1.0f - b);
	out[2] += 0.006f;
}

static void stall_cover_shape(const void *shape, float a, float b, float out[3])
{
	float up = b * 1.36f, front = 1.0f - smooth_step(0.55f, 0.80f, up);
	float fold = noise(a * 9.0f, up * 0.8f, 0.5f, 77u) + 0.5f * noise(a * 21.0f, up * 1.2f, 0.5f, 78u);

	(void)shape;
	out[0] = (2.0f * a - 1.0f) * 1.42f;
	out[1] = up < 0.76f ? 0.20f + up : 0.96f + 0.004f * fold;
	out[2] = (up < 0.76f ? 1.03f : 1.03f - (up - 0.76f)) + front * (0.012f + 0.030f * fold);
}

static void make_stall(tent_t *tent)
{
	const int rows = 40;
	piece_t *roof = new_piece(tent, 5, rows, stall_roof_shape, NULL, 0.42f, 2.52f);
	piece_t *fringe = new_piece(tent, 5, 8, stall_fringe_shape, NULL, 0.45f, 0.71f);
	piece_t *cover = new_piece(tent, 4, 24, stall_cover_shape, NULL, 0.0f, 1.36f);
	const int front_row = 8;                                       // (a row every level has)
	rod_t bars[2];

	if (!tent->ok)
	{
		return;
	}
	roof->width_count = fringe->width_count = cover->width_count = 2;
	memcpy(roof->widths, (int[4]){ 1, 0, 1, 0 }, sizeof(roof->widths));
	memcpy(fringe->widths, (int[4]){ 0, 1, 0, 1 }, sizeof(fringe->widths));
	memcpy(cover->widths, (int[4]){ 2, 2, 2, 2 }, sizeof(cover->widths));
	for (int end = 0; end < 2; end++)
	{
		float z = end == 0 ? 1.42f - 2.38f * (float)front_row / (float)rows : -0.96f, high = end == 0 ? 2.06f + 0.52f * (float)front_row / (float)rows : 2.58f;

		pole_between(tent, -1.78f, high - 0.036f, z, 1.78f, high - 0.036f, z, 0.031f, 0.010f);
		bars[end] = (rod_t){ { -1.78f, high - 0.036f, z }, { 1.78f, high - 0.036f, z }, 0.038f };
		for (int side = -1; side <= 1; side += 2)
		{
			float x = 1.68f * (float)side, lean = 0.04f * any(tent, 2u + (uint32_t)(side + end * 4 + 1));

			pole_between(tent, x + lean, -0.35f, z - 0.066f, x, high + 0.10f, z - 0.066f, 0.036f, 0.012f);
			lash(tent, x, high - 0.036f, z - 0.033f, (float[3]){ 0.7f, 0.7f, 0.0f }, 0.074f, 3);
			rope_to_peg(tent, x, high - 0.01f, z, x + 0.75f * (float)side, end == 0 ? 2.05f : -2.10f);
			// (a brace from each to the counter's height)
			pole_between(tent, x, end == 0 ? 1.55f : 1.95f, z - 0.066f, x - 0.46f * (float)side, high - 0.04f, z - 0.055f, 0.019f, 0.004f);
		}
	}
	for (int panel = 0; panel <= 5; panel++)
	{
		roof->cloth.held[cell(&roof->cloth, panel * CELLS, front_row)] = true;
		roof->cloth.held[cell(&roof->cloth, panel * CELLS, rows)] = true;
	}
	cloth_hang(&roof->cloth, 1.012f, 1.010f, bars, 2);
	for (int column = 0; column <= fringe->cloth.columns; column++)
	{
		size_t i = cell(&fringe->cloth, column, 8);

		fringe->cloth.held[i] = true;
		memcpy(fringe->cloth.at[i], roof->cloth.at[cell(&roof->cloth, column, 0)], 3 * sizeof(float));
	}
	cloth_hang(&fringe->cloth, 1.03f, 1.0f, NULL, 0);
	// Its counter: poles on two trestles
	for (int k = 0; k < 7; k++)
	{
		pole_between(tent, -1.48f - 0.02f * any(tent, 40u + (uint32_t)k), 0.915f, 0.46f + 0.085f * (float)k, 1.48f + 0.02f * any(tent, 50u + (uint32_t)k), 0.915f, 0.46f + 0.085f * (float)k, 0.040f, 0.004f);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		float x = 1.12f * (float)side;

		pole_between(tent, x, 0.835f, 0.38f, x, 0.835f, 1.00f, 0.038f, 0.004f);
		for (int leg = -1; leg <= 1; leg += 2)
		{
			pole_between(tent, x + 0.05f * (float)leg, -0.2f, 0.70f + 0.24f * (float)leg, x, 0.83f, 0.70f + 0.17f * (float)leg, 0.034f, 0.006f);
		}
	}
}

// --- Of today ---

// Cloth rolled up and tied: what a door is, open
typedef struct
{
	float from[3], to[3];
	float radius;
} roll_t;

static void roll_shape(const void *shape, float a, float b, float out[3])
{
	const roll_t *roll = shape;
	float way[3], side[3], up[3], radius = roll->radius * (1.0f + 0.24f * noise(cosf(TURN * a) * 1.5f, sinf(TURN * a) * 1.5f, b * 5.0f, 91u) - 0.22f * (expf(-(b - 0.2f) * (b - 0.2f) / 0.003f) + expf(-(b - 0.8f) * (b - 0.8f) / 0.003f)));

	for (int k = 0; k < 3; k++)
	{
		way[k] = roll->to[k] - roll->from[k];
	}
	unit(way);
	cross((float[3]){ 0.0f, 1.0f, 0.0f }, way, side);
	unit(side);
	cross(way, side, up);
	for (int k = 0; k < 3; k++)
	{
		out[k] = roll->from[k] + (roll->to[k] - roll->from[k]) * b + radius * (cosf(TURN * a) * side[k] + sinf(TURN * a) * up[k]);
	}
}

static void add_roll(tent_t *tent, float ax, float ay, float az, float bx, float by, float bz, float radius, int width)
{
	roll_t roll = { { ax, ay, az }, { bx, by, bz }, radius };
	piece_t *piece = new_piece(tent, 2, 24, roll_shape, &roll, 0.5f, 1.6f);
	float way[3] = { bx - ax, by - ay, bz - az };

	piece->cloth.closed = true;
	piece->widths[0] = piece->widths[1] = piece->widths[2] = width;
	for (int k = 0; k < 2; k++)
	{
		float t = k == 0 ? 0.2f : 0.8f;

		lash(tent, ax + way[0] * t, ay + way[1] * t, az + way[2] * t, way, radius * 0.86f, 2);
	}
}

static void all_widths(piece_t *piece, int width)
{
	piece->width_count = 1;
	piece->widths[0] = width;
}

// A bent pole, through its places
static void bent_pole(tent_t *tent, void (*place)(const void *of, float t, float out[3]), const void *of, float radius)
{
	rock_wood_t *pole = new_pole(tent, 21);

	pole->rough = 0.0f;
	for (int i = 0; i < 21; i++)
	{
		float at[3];

		place(of, (float)i / 20.0f, at);
		put_point(pole, i, at[0], at[1], at[2], radius);
	}
}

#define DOME_HALF 1.02f
#define DOME_HIGH 1.28f

// Up one of its four bent legs: 0 at the ground, 1 at the top. off: from the cloth
static void dome_leg(int leg, float t, float off, float out[3])
{
	float angle = 0.25f * TURN * t, away = (DOME_HALF + off) * powf(cosf(angle), 0.72f);
	float turn = TURN * (0.125f + 0.25f * (float)leg);

	out[0] = 1.41421f * away * sinf(turn);
	out[1] = 0.03f + (DOME_HIGH + off) * powf(sinf(angle), 0.92f);
	out[2] = 1.41421f * away * cosf(turn);
}

static void dome_pole(const void *of, float t, float out[3])
{
	int leg = *(const int *)of;

	dome_leg(t < 0.5f ? leg : leg + 2, t < 0.5f ? 2.0f * t : 2.0f - 2.0f * t, 0.014f + (leg == 0 ? 0.016f * smooth_step(0.4f, 0.5f, 0.5f - fabsf(t - 0.5f)) : 0.0f), out);
	out[1] -= (t == 0.0f || t == 1.0f) ? 0.06f : 0.0f;
}

typedef struct
{
	int leg;                               // the face from this one to the next
	float from, to;                        // of it, across
	float low, high;                       // and up it
	float off;
} dome_face_t;

static void dome_face_shape(const void *shape, float a, float b, float out[3])
{
	const dome_face_t *face = shape;
	float across = face->from + (face->to - face->from) * a, up = fminf(face->low + (face->high - face->low) * b, 0.995f);
	float one[3], other[3], turn = TURN * 0.25f * (float)(face->leg + 1), swell = 0.10f * sinf(0.5f * TURN * across) * sinf(0.5f * TURN * fminf(up * 1.05f, 1.0f));

	dome_leg(face->leg, up, face->off, one);
	dome_leg(face->leg + 1, up, face->off, other);
	for (int k = 0; k < 3; k++)
	{
		out[k] = one[k] + (other[k] - one[k]) * across;
	}
	out[0] += swell * sinf(turn);
	out[2] += swell * cosf(turn);
}

static void hold_edges(cloth_t *cloth, bool foot, bool head)
{
	for (int row = 0; row <= cloth->rows; row++)
	{
		cloth->held[cell(cloth, 0, row)] = true;
		cloth->held[cell(cloth, cloth->columns, row)] = true;
	}
	for (int column = 0; column <= cloth->columns; column++)
	{
		cloth->held[cell(cloth, column, 0)] |= foot && column % CELLS == 0;
		cloth->held[cell(cloth, column, cloth->rows)] |= head;
	}
}

static void floor_shape(const void *shape, float a, float b, float out[3])
{
	const float *size = shape;             // half as wide, front, back

	out[0] = (1.0f - 2.0f * a) * size[0];
	out[1] = 0.022f + 0.006f * noise(a * 7.0f, b * 7.0f, 0.5f, 33u);
	out[2] = size[2] + (size[1] - size[2]) * b;
}

static void make_dome(tent_t *tent)
{
	static const int legs[2] = { 0, 1 };
	static const float ground[3] = { 0.98f, 0.98f, -0.98f };
	float a[3], b[3];

	for (int k = 0; k < 2; k++)
	{
		bent_pole(tent, dome_pole, &legs[k], 0.0068f);
	}
	// Its faces; the front one (from the last leg to the first) with its door open
	for (int leg = 0; leg < 4; leg++)
	{
		bool front = leg == 3;

		for (int part = 0; part < (front ? 3 : 1); part++)
		{
			dome_face_t face = { leg, 0.0f, 1.0f, 0.0f, 1.0f, 0.0f };
			piece_t *piece;

			if (front)
			{
				face.from = part == 0 ? 0.0f : (part == 1 ? 0.24f : 0.76f);
				face.to = part == 0 ? 0.24f : (part == 1 ? 0.76f : 1.0f);
				face.low = part == 1 ? 0.60f : 0.0f;
			}
			piece = new_piece(tent, front ? (part == 1 ? 2 : 1) : 3, front && part == 1 ? 24 : 40, dome_face_shape, &face, front && part == 1 ? 1.10f : 0.0f, 1.80f);
			if (!tent->ok)
			{
				return;
			}
			all_widths(piece, 0);
			hold_edges(&piece->cloth, true, true);
			cloth_hang(&piece->cloth, 1.0f, 1.0f, NULL, 0);
		}
		// (the second roof, over its top)
		{
			dome_face_t fly = { leg, 0.0f, 1.0f, 0.64f, 1.0f, front ? 0.085f : 0.065f };
			piece_t *piece = new_piece(tent, 2, 16, dome_face_shape, &fly, 0.55f, 1.15f);

			if (!tent->ok)
			{
				return;
			}
			all_widths(piece, 1);
			hold_edges(&piece->cloth, true, true);
			cloth_hang(&piece->cloth, 1.0f, 1.0f, NULL, 0);
		}
	}
	dome_face_shape(&(dome_face_t){ 3, 0.24f, 0.76f, 0.60f, 1.0f, 0.03f }, 0.02f, 0.0f, a);
	dome_face_shape(&(dome_face_t){ 3, 0.24f, 0.76f, 0.60f, 1.0f, 0.03f }, 0.98f, 0.0f, b);
	add_roll(tent, a[0], a[1], a[2], b[0], b[1], b[2], 0.042f, 0);
	all_widths(new_piece(tent, 3, 24, floor_shape, ground, 0.5f, 2.4f), 1);
	for (int leg = 0; leg < 4; leg++)
	{
		float at[3], turn = TURN * (0.125f + 0.25f * (float)leg);

		dome_leg(leg, 0.0f, 0.05f, at);
		peg(tent, at[0] * 1.03f, at[2] * 1.03f, 0.0f, 0.0f);
		dome_leg(leg, 0.42f, 0.02f, at);
		rope_to_peg(tent, at[0], at[1], at[2], 2.35f * sinf(turn), 2.35f * cosf(turn));
		for (int k = 1; k < 5; k++)
		{
			// (clipped to its poles)
			float near[3];

			dome_leg(leg, 0.14f * (float)k, 0.012f, at);
			dome_leg(leg, 0.14f * (float)k + 0.02f, 0.012f, near);
			lash(tent, at[0], at[1], at[2], (float[3]){ near[0] - at[0], near[1] - at[1], near[2] - at[2] }, 0.013f, 2);
		}
	}
}

typedef struct
{
	float z, half, high;
} hoop_t;

static const hoop_t hoops[3] = { { 1.25f, 1.02f, 1.55f }, { 0.05f, 1.12f, 1.66f }, { -1.15f, 1.00f, 1.42f } };

// Over a hoop from its left (seen from the front): 0..1. off: from the cloth
static void hoop_place(const hoop_t *hoop, float t, float off, float out[3])
{
	float angle = 0.5f * TURN * t, x = cosf(angle);

	out[0] = -(hoop->half + off) * (x < 0.0f ? -1.0f : 1.0f) * powf(fabsf(x), 0.80f);
	out[1] = 0.03f + (hoop->high + off) * powf(fmaxf(sinf(angle), 0.0f), 0.80f);
	out[2] = hoop->z;
}

static void hoop_pole(const void *of, float t, float out[3])
{
	hoop_place(of, t, 0.013f, out);
	out[1] -= (t == 0.0f || t == 1.0f) ? 0.06f : 0.0f;
}

static void tunnel_shape(const void *shape, float a, float b, float out[3])
{
	int which = a < 0.5f ? 0 : 1;
	float share = 2.0f * a - (float)which, one[3], other[3];

	(void)shape;
	hoop_place(&hoops[which], b, 0.0f, one);
	hoop_place(&hoops[which + 1], b, 0.0f, other);
	for (int k = 0; k < 3; k++)
	{
		out[k] = one[k] + (other[k] - one[k]) * share;
	}
}

typedef struct
{
	const hoop_t *hoop;
	float z;                               // where it meets the ground
	float half;
	float from, to;                        // of the hoop
} tunnel_end_t;

static void tunnel_end_shape(const void *shape, float a, float b, float out[3])
{
	const tunnel_end_t *end = shape;
	float t = end->from + (end->to - end->from) * a, head[3], foot[3];
	float bulge = sinf(0.25f * TURN * b);

	hoop_place(end->hoop, t, 0.0f, head);
	foot[0] = -end->half * cosf(0.5f * TURN * t);
	foot[1] = 0.03f;
	foot[2] = end->hoop->z + (end->z - end->hoop->z) * sinf(0.5f * TURN * t);
	out[0] = foot[0] + (head[0] - foot[0]) * b;
	out[1] = foot[1] + (head[1] - foot[1]) * (0.45f * bulge + 0.55f * b);
	out[2] = foot[2] + (head[2] - foot[2]) * b;
}

static void make_tunnel(tent_t *tent)
{
	const int rows = 80;
	static const float ground[3] = { 0.90f, 1.25f, -1.25f };
	piece_t *roof = new_piece(tent, 4, rows, tunnel_shape, NULL, 0.0f, 2.05f), *other;
	float a[3], b[3];

	if (!tent->ok)
	{
		return;
	}
	for (int h = 0; h < 3; h++)
	{
		bent_pole(tent, hoop_pole, &hoops[h], 0.0070f);
		for (int row = 0; row <= rows; row++)
		{
			roof->cloth.held[cell(&roof->cloth, h * 2 * CELLS, row)] = true;
		}
	}
	for (int panel = 0; panel <= 4; panel++)
	{
		for (int side = 0; side < 2; side++)
		{
			size_t i = cell(&roof->cloth, panel * CELLS, side * rows);

			roof->cloth.held[i] = true;
			peg(tent, roof->cloth.at[i][0] * 1.05f, roof->cloth.at[i][2], 0.0f, roof->cloth.at[i][2]);
		}
	}
	cloth_hang(&roof->cloth, 1.004f, 1.004f, NULL, 0);
	roof->width_count = 1;
	roof->widths[0] = 2;
	roof->last = rows / 2;
	for (int end = 0; end < 3; end++)
	{
		// (behind; in front, to both sides of its door)
		tunnel_end_t shape = { end == 0 ? &hoops[2] : &hoops[0], end == 0 ? -2.10f : 2.00f, end == 0 ? 0.92f : 0.95f, end == 2 ? 0.64f : 0.0f, end == 1 ? 0.36f : 1.0f };
		piece_t *piece = new_piece(tent, end == 0 ? 6 : 2, 40, tunnel_end_shape, &shape, 0.0f, 1.75f);

		if (!tent->ok)
		{
			return;
		}
		all_widths(piece, end == 0 ? 2 : 1);
		for (int column = 0; column <= piece->cloth.columns; column++)
		{
			piece->cloth.held[cell(&piece->cloth, column, 40)] = true;
			piece->cloth.held[cell(&piece->cloth, column, 0)] |= column % CELLS == 0;
			if (column % CELLS == 0)
			{
				const float *at = piece->cloth.at[cell(&piece->cloth, column, 0)];

				peg(tent, at[0] * 1.02f, at[2] + (end == 0 ? -0.04f : 0.04f), 0.0f, shape.hoop->z);
			}
		}
		for (int row = 0; row <= 40; row += 4)
		{
			piece->cloth.held[cell(&piece->cloth, 0, row)] = true;
			piece->cloth.held[cell(&piece->cloth, piece->cloth.columns, row)] = true;
		}
		cloth_hang(&piece->cloth, 1.006f, 1.006f, NULL, 0);
	}
	hoop_place(&hoops[0], 0.375f, -0.055f, a);
	hoop_place(&hoops[0], 0.625f, -0.055f, b);
	add_roll(tent, a[0], a[1], a[2] + 0.05f, b[0], b[1], b[2] + 0.05f, 0.050f, 1);
	all_widths(new_piece(tent, 3, 32, floor_shape, ground, 0.0f, 2.5f), 1);
	for (int h = 0; h < 3; h += 1)
	{
		for (int side = 0; side < 2; side++)
		{
			hoop_place(&hoops[h], side == 0 ? 0.30f : 0.70f, 0.015f, a);
			rope_to_peg(tent, a[0], a[1], a[2], (side == 0 ? -1.0f : 1.0f) * 2.05f, hoops[h].z + 0.45f * (float)(1 - h));
		}
	}
	other = &tent->pieces[tent->piece_count++];
	*other = *roof;
	other->borrowed = true;
	other->first = rows;
	other->last = rows / 2;
}

#define ARMY_HALF 1.75f
#define ARMY_LONG 4.48f
#define ARMY_WALL 1.50f
#define ARMY_HIGH 2.55f
#define ARMY_DOOR 1.98f                    // how high

static void army_roof_shape(const void *shape, float a, float b, float out[3])
{
	float t = 2.0f * b - 1.0f;

	(void)shape;
	out[0] = (ARMY_HALF + 0.14f) * t;
	out[1] = ARMY_WALL - 0.010f + (ARMY_HIGH + 0.115f - ARMY_WALL) * (1.0f - fabsf(t));
	out[2] = (0.5f - a) * (ARMY_LONG + 0.16f);
}

static void army_wall_shape(const void *shape, float a, float b, float out[3])
{
	float side = *(const float *)shape;

	out[0] = side * (ARMY_HALF + 0.045f + 0.03f * (1.0f - b) * sinf(0.5f * TURN * a));
	out[1] = 0.03f + (ARMY_WALL - 0.02f) * b;
	out[2] = (0.5f - a) * side * (ARMY_LONG + 0.07f);
}

typedef struct
{
	float side;                            // front: 1
	float from, to;                        // across (meters)
	float low;
} army_end_t;

static void army_end_shape(const void *shape, float a, float b, float out[3])
{
	const army_end_t *end = shape;
	float x = end->from + (end->to - end->from) * a, high = ARMY_WALL + (ARMY_HIGH - ARMY_WALL) * (1.0f - fabsf(x) / ARMY_HALF);

	out[0] = x * end->side;
	out[1] = end->low + (high - end->low) * b;
	out[2] = end->side * (0.5f * ARMY_LONG + 0.035f);
}

static void make_army(tent_t *tent)
{
	const int rows = 32;
	static const float sides[2] = { -1.0f, 1.0f };
	static const army_end_t ends[4] = { { -1.0f, -ARMY_HALF - 0.05f, ARMY_HALF + 0.05f, 0.03f }, { 1.0f, -ARMY_HALF - 0.05f, -0.55f, 0.03f }, { 1.0f, 0.55f, ARMY_HALF + 0.05f, 0.03f }, { 1.0f, -0.55f, 0.55f, ARMY_DOOR } };
	const float slope = sqrtf((ARMY_HALF + 0.14f) * (ARMY_HALF + 0.14f) + (ARMY_HIGH - ARMY_WALL) * (ARMY_HIGH - ARMY_WALL));
	piece_t *roof = new_piece(tent, 7, rows * 2, army_roof_shape, NULL, 0.0f, slope), *other;
	rod_t bars[11];

	if (!tent->ok)
	{
		return;
	}
	// Its frame
	for (int k = 0; k < 3; k++)
	{
		float x = ARMY_HALF * (float)(k - 1), high = k == 1 ? ARMY_HIGH : ARMY_WALL;

		pole_between(tent, x, high, -0.5f * ARMY_LONG, x, high, 0.5f * ARMY_LONG, 0.021f, 0.0f);
		bars[k] = (rod_t){ { x, high, -3.0f }, { x, high, 3.0f }, 0.026f };
	}
	for (int k = 0; k < 4; k++)
	{
		float z = ARMY_LONG * ((float)k / 3.0f - 0.5f);

		for (int side = -1; side <= 1; side += 2)
		{
			float s = (float)side;

			pole_between(tent, s * ARMY_HALF, -0.06f, z, s * ARMY_HALF, ARMY_WALL, z, 0.021f, 0.0f);
			pole_between(tent, s * ARMY_HALF, ARMY_WALL - 0.02f, z, 0.0f, ARMY_HIGH - 0.02f, z, 0.019f, 0.0f);
			bars[3 + 2 * k + (side > 0 ? 1 : 0)] = (rod_t){ { s * ARMY_HALF, ARMY_WALL, z }, { 0.0f, ARMY_HIGH, z }, 0.024f };
			rope_to_peg(tent, s * (ARMY_HALF + 0.14f), ARMY_WALL, z * 1.015f, s * 3.05f, z * 1.08f);
		}
	}
	for (int side = -1; side <= 1; side += 2)
	{
		pole_between(tent, 0.57f * (float)side, -0.06f, 0.5f * ARMY_LONG, 0.57f * (float)side, ARMY_HIGH - (ARMY_HIGH - ARMY_WALL) * 0.57f / ARMY_HALF, 0.5f * ARMY_LONG, 0.019f, 0.0f);
	}
	for (int panel = 0; panel <= 7; panel++)
	{
		roof->cloth.held[cell(&roof->cloth, panel * CELLS, 0)] = true;
		roof->cloth.held[cell(&roof->cloth, panel * CELLS, rows * 2)] = true;
		roof->cloth.held[cell(&roof->cloth, panel * CELLS, rows)] = true;
	}
	for (int row = 0; row <= rows * 2; row += 8)
	{
		roof->cloth.held[cell(&roof->cloth, 0, row)] = true;
		roof->cloth.held[cell(&roof->cloth, roof->cloth.columns, row)] = true;
	}
	cloth_hang(&roof->cloth, 1.006f, 1.006f, bars, 11);
	roof->last = rows;
	for (int side = 0; side < 2; side++)
	{
		piece_t *wall = new_piece(tent, 7, rows, army_wall_shape, &sides[side], 0.0f, ARMY_WALL - 0.02f);

		if (!tent->ok)
		{
			return;
		}
		for (int column = 0; column <= wall->cloth.columns; column++)
		{
			wall->cloth.held[cell(&wall->cloth, column, rows)] = column % 4 == 0;
			if (column % CELLS == 0)
			{
				const float *at = wall->cloth.at[cell(&wall->cloth, column, 0)];

				wall->cloth.held[cell(&wall->cloth, column, 0)] = true;
				peg(tent, at[0] + 0.05f * sides[side], at[2], 0.0f, at[2]);
			}
		}
		for (int row = 0; row <= rows; row += 2)
		{
			wall->cloth.held[cell(&wall->cloth, 0, row)] = true;
			wall->cloth.held[cell(&wall->cloth, wall->cloth.columns, row)] = true;
		}
		cloth_hang(&wall->cloth, 1.022f, 1.010f, NULL, 0);
	}
	for (int e = 0; e < 4; e++)
	{
		piece_t *end = new_piece(tent, e == 0 ? 6 : 2, e == 3 ? 16 : 40, army_end_shape, &ends[e], 0.0f, 2.5f);

		if (!tent->ok)
		{
			return;
		}
		end->by_height = true;
		hold_edges(&end->cloth, e != 3, true);
		cloth_hang(&end->cloth, 1.010f, 1.008f, NULL, 0);
	}
	add_roll(tent, -0.53f, ARMY_DOOR - 0.03f, 0.5f * ARMY_LONG + 0.075f, 0.53f, ARMY_DOOR - 0.03f, 0.5f * ARMY_LONG + 0.075f, 0.062f, 1);
	other = &tent->pieces[tent->piece_count++];
	*other = *roof;
	other->borrowed = true;
	other->first = rows * 2;
	other->last = rows;
	other->widths[0] = roof->widths[1];
	other->widths[1] = roof->widths[2];
	other->widths[2] = roof->widths[0];
}

static void make_tent(const rock_tent_t *plan, planks_t cloth, tent_t *tent)
{
	static void (*const makers[TENT_KIND_COUNT])(tent_t *) = 
	{
		make_tall_ridge, make_low_ridge, make_fly, make_lean_to, make_round, make_long, make_square, make_bell, make_stall, make_dome, make_tunnel, make_army,
	};

	memset(tent, 0, sizeof(*tent));
	tent->plan = plan;
	tent->cord = modern(cloth) ? 0.0042f : 0.0075f;
	tent->peg = modern(cloth) ? 0.0085f : 0.0165f;
	tent->ok = true;
	makers[plan->kind](tent);
	for (int p = 0; p < tent->pole_count; p++)
	{
		for (int i = 0; i < tent->poles[p].point_count; i++)
		{
			tent->poles[p].points[i][0] += plan->at[0];
			tent->poles[p].points[i][2] += plan->at[1];
		}
	}
}

bool tents_grow(planks_t cloth, const rock_tent_t *tents, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	tent_sheet_t sheet = { cloth };
	tent_t *made = calloc((size_t)count, sizeof(*made));
	bool ok = made != NULL;

	if (!ok || !sheet_mesh_start(mesh, (size_t)count * 240000, SHEET_METERS))
	{
		free(made);
		return false;
	}
	for (int t = 0; t < count; t++)
	{
		make_tent(&tents[t], cloth, &made[t]);
		ok = ok && made[t].ok;
	}
	ok = ok && sheet_paint(&sheet, sheet_texel, SHEET_METERS, SHEET_TALL, size, CLOTHS + 2 + POLES_END_COUNT, textures);
	for (int level = 0; level < PLANKS_LEVELS && ok; level++)
	{
		size_t before = mesh->index_count;

		for (int t = 0; t < count; t++)
		{
			for (int p = 0; p < made[t].piece_count; p++)
			{
				const piece_t *piece = &made[t].pieces[p];

				cloth_add(mesh, &piece->cloth, level, piece->first, piece->last, piece->from, piece->to, piece->widths, piece->width_count, piece->by_height, tents[t].at);
			}
			for (int p = 0; p < made[t].pole_count; p++)
			{
				add_pole(mesh, poles_of(cloth), &made[t].poles[p], level);
			}
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, wooden_poles.errors[level]);
		errors[level] = wooden_poles.errors[level];
	}
	for (int t = 0; t < count; t++)
	{
		for (int p = 0; p < made[t].piece_count; p++)
		{
			if (!made[t].pieces[p].borrowed)
			{
				cloth_destroy(&made[t].pieces[p].cloth);
			}
		}
	}
	free(made);
	if (!ok)
	{
		prop_mesh_free(mesh);
	}
	return ok;
}
