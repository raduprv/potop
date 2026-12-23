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

static const poles_sheet_t tent_poles = { SHEET_METERS, CLOTHS * CLOTH_WIDTH, true, { 1, 1, 0 }, { 62.0f, 290.0f, 0.0f }, { 0.012f, 1e9f, 1e9f }, { 0.0f, 0.06f }, 1.0f, { 0.0f, 0.010f, 0.030f, 0.070f } };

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
	static const float tones[3][CLOTHS][3] =
	{
		{ { 0.560f, 0.500f, 0.395f }, { 0.515f, 0.465f, 0.375f }, { 0.480f, 0.455f, 0.360f } },
		{ { 0.290f, 0.370f, 0.405f }, { 0.325f, 0.395f, 0.415f }, { 0.265f, 0.345f, 0.380f } },
		{ { 0.640f, 0.580f, 0.465f }, { 0.455f, 0.190f, 0.150f }, { 0.600f, 0.535f, 0.415f } },
	};
	static const float mud[3] = { 0.270f, 0.215f, 0.155f }, tide[3] = { 0.335f, 0.265f, 0.175f }, thread[3] = { 0.640f, 0.590f, 0.480f }, dark[3] = { 0.105f, 0.090f, 0.075f };
	static const float worn[3] = { 0.660f, 0.620f, 0.540f }, algae[3] = { 0.235f, 0.250f, 0.150f }, tape[3] = { 0.430f, 0.435f, 0.430f }, steel[3] = { 0.480f, 0.470f, 0.450f };
	bool plastic = cloth == PLANKS_TARP;
	uint32_t seed = 5000u + 200u * (uint32_t)cloth + 37u * (uint32_t)which;
	texel_t texel = { .rough = plastic ? 0.58f : 0.94f };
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

		texel.height += 0.00012f * net + 0.0009f * fold;
		mix(texel.color, worn, 0.06f * net + 0.55f * scuffed);
		mix(texel.color, algae, 0.28f * clamped(smooth_step(0.1f, 0.7f, damp) + 0.4f * muddy));
		texel.rough += 0.25f * scuffed + 0.15f * clamped(damp);
	}
	else
	{
		// (dyed cloth shows it sooner)
		mix(texel.color, worn, (cloth == PLANKS_STRIPED && which == 1 ? 0.35f : 1.0f) * (0.16f * crease + 0.10f * fine_crease));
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

		if ((cloth == PLANKS_STRIPED && which != 2))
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
	if (plastic)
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

	return which < CLOTHS ? cloth_texel(sheet->cloth, which, across - ((float)which + 0.5f) * PANEL, s) : poles_texel(&tent_poles, place, s);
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
static void cloth_add(prop_mesh_t *mesh, const cloth_t *cloth, int level, int first, int last, float from, float to, const int *widths, int width_count, const float at[2])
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
					row_now[i] = add_vertex(mesh, position, normal, tangent, ((float)width * CLOTH_WIDTH + 1.5f + (CLOTH_WIDTH - 3.0f) * share) / 2048.0f, (from + (to - from) * (float)j / (float)high) / SHEET_TALL);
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

#define MOST_CLOTHS 6
#define MOST_POLES 160

typedef struct
{
	cloth_t cloth;
	int first, last;
	float from, to;
	int widths[4];
	int width_count;
	bool borrowed;                         // the cloth is another piece's: its other half
} piece_t;

typedef struct
{
	const rock_tent_t *plan;
	piece_t pieces[MOST_CLOTHS];
	int piece_count;
	rock_wood_t poles[MOST_POLES];
	int pole_count;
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

		put_point(rope, i, ax + (bx - ax) * t, ay + (by - ay) * t - sag * 4.0f * t * (1.0f - t), az + (bz - az) * t, 0.0075f);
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
			z + radius * (cosf(angle) * side[2] + sinf(angle) * up[2]) + way[2] * along, 0.0075f);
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

		put_point(pole, i, x + away[0] * y * 0.45f, y, z + away[1] * y * 0.45f, 0.0165f);
	}
}

static void rope_to_peg(tent_t *tent, float ax, float ay, float az, float x, float z)
{
	float sag = 0.018f * sqrtf((x - ax) * (x - ax) + ay * ay + (z - az) * (z - az));

	peg(tent, x, z, ax, az);
	rope_between(tent, ax, ay, az, x, 0.085f, z, sag);
	lash(tent, x + 0.0f, 0.085f, z, (float[3]){ 0.0f, 1.0f, 0.0f }, 0.022f, 1);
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

// --- Round ---

#define ROUND_PANELS 20
#define ROUND_RADIUS 2.08f
#define ROUND_POST 1.80f
#define ROUND_WALL 1.92f
#define ROUND_HIGH 3.40f

// How far out the poles from post to post are, by the angle, of what is so far out at the posts
static float straight(float angle, float radius)
{
	const float half = TURN / ROUND_PANELS;
	float t = angle / (2.0f * half) + 0.5f;

	// (the posts are at the odd borders)
	t = (t - floorf(t) - 0.5f) * 2.0f * half;
	return radius * cosf(half) / cosf(t);
}

static void round_roof_shape(const void *shape, float a, float b, float out[3])
{
	float angle = TURN * a, radius = ROUND_RADIUS + (0.062f - ROUND_RADIUS) * b;

	(void)shape;
	out[0] = radius * sinf(angle);
	out[1] = ROUND_WALL + (ROUND_HIGH - ROUND_WALL) * b;
	out[2] = radius * cosf(angle);
}

static void round_fringe_shape(const void *shape, float a, float b, float out[3])
{
	float angle = TURN * a, scallop = fabsf(sinf(0.5f * TURN * a * ROUND_PANELS));

	(void)shape;
	out[0] = (ROUND_RADIUS + 0.012f) * sinf(angle);
	out[1] = ROUND_WALL - (0.17f + 0.09f * sqrtf(scallop)) * (1.0f - b);
	out[2] = (ROUND_RADIUS + 0.012f) * cosf(angle);
}

static void round_wall_shape(const void *shape, float a, float b, float out[3])
{
	float angle = TURN * (1.0f + a * (ROUND_PANELS - 2)) / ROUND_PANELS, radius = 2.03f + (straight(angle, ROUND_POST + 0.055f) - 2.03f) * b;

	(void)shape;
	out[0] = radius * sinf(angle);
	out[1] = 0.02f + (ROUND_WALL - 0.11f) * b;
	out[2] = radius * cosf(angle);
}

// Drawn to the door's side, tied there at half its height
static void round_curtain_shape(const void *shape, float a, float b, float out[3])
{
	float side = *(const float *)shape;
	float tied = expf(-(b - 0.52f) * (b - 0.52f) / 0.020f);
	float wide = (0.17f + 0.07f * b * b) * (1.0f - 0.50f * tied);
	float pleat = sinf(TURN * 3.5f * a) * (0.040f + 0.010f * sinf(3.0f * b)) * (1.0f - 0.45f * tied);
	float angle = side * (TURN / ROUND_PANELS - (0.02f + a * wide) / 1.90f), radius = straight(angle, ROUND_POST + 0.075f) + 0.08f * (1.0f - b) + pleat;

	out[0] = radius * sinf(angle);
	out[1] = 0.035f + (ROUND_WALL - 0.13f) * b;
	out[2] = radius * cosf(angle);
}

static void make_pavilion(tent_t *tent)
{
	static const float sides[2] = { -1.0f, 1.0f };
	const int rows = 40;
	piece_t *roof = new_piece(tent, ROUND_PANELS, rows, round_roof_shape, NULL, 0.42f, 2.52f);
	piece_t *fringe = new_piece(tent, ROUND_PANELS, 8, round_fringe_shape, NULL, 0.45f, 0.71f);
	piece_t *wall = new_piece(tent, ROUND_PANELS - 2, rows, round_wall_shape, NULL, 0.0f, 1.90f);
	piece_t *curtains[2];
	rod_t rods[ROUND_PANELS / 2];

	for (int c = 0; c < 2; c++)
	{
		curtains[c] = new_piece(tent, 4, rows, round_curtain_shape, &sides[c], 0.0f, 1.88f);
		curtains[c]->widths[0] = curtains[c]->widths[1] = curtains[c]->widths[2] = 1;
	}
	if (!tent->ok)
	{
		return;
	}
	// (red and cream in turn, the fringe the other way about)
	roof->width_count = fringe->width_count = wall->width_count = 4;
	memcpy(roof->widths, (int[4]){ 0, 1, 2, 1 }, sizeof(roof->widths));
	memcpy(fringe->widths, (int[4]){ 1, 2, 1, 0 }, sizeof(fringe->widths));
	memcpy(wall->widths, (int[4]){ 0, 2, 0, 0 }, sizeof(wall->widths));
	roof->cloth.closed = fringe->cloth.closed = true;
	pole_between(tent, 0.0f, -0.3f, 0.0f, 0.0f, ROUND_HIGH + 0.24f, 0.0f, 0.052f, 0.010f);
	lash(tent, 0.0f, ROUND_HIGH + 0.012f, 0.0f, (float[3]){ 0.0f, 1.0f, 0.0f }, 0.060f, 3);
	for (int border = 1; border < ROUND_PANELS; border += 2)
	{
		float angle = TURN * (float)border / ROUND_PANELS, next = TURN * (float)(border + 2) / ROUND_PANELS;
		float x = sinf(angle), z = cosf(angle), far = 3.45f + 0.12f * any(tent, 30u + (uint32_t)border);

		pole_between(tent, ROUND_POST * x, -0.3f, ROUND_POST * z, ROUND_POST * x, ROUND_WALL - 0.02f, ROUND_POST * z, 0.027f, 0.010f);
		pole_between(tent, ROUND_POST * x, ROUND_WALL - 0.08f, ROUND_POST * z, ROUND_POST * sinf(next), ROUND_WALL - 0.08f, ROUND_POST * cosf(next), 0.021f, 0.004f);
		rods[border / 2] = (rod_t){ { ROUND_POST * x, ROUND_WALL - 0.08f, ROUND_POST * z }, { ROUND_POST * sinf(next), ROUND_WALL - 0.08f, ROUND_POST * cosf(next) }, 0.034f };
		lash(tent, ROUND_POST * x, ROUND_WALL - 0.08f, ROUND_POST * z, (float[3]){ 0.0f, 1.0f, 0.0f }, 0.040f, 2);
		roof->cloth.held[cell(&roof->cloth, border * CELLS, 0)] = true;
		rope_to_peg(tent, ROUND_RADIUS * x, ROUND_WALL, ROUND_RADIUS * z, far * x, far * z);
	}
	for (int column = 0; column <= roof->cloth.columns; column++)
	{
		roof->cloth.held[cell(&roof->cloth, column, rows)] = true;
	}
	cloth_hang(&roof->cloth, 1.004f, 1.006f, rods, ROUND_PANELS / 2);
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

			wall->cloth.held[cell(&wall->cloth, column, 0)] = true;
			peg(tent, at[0] * 1.02f, at[2] * 1.02f, 0.0f, 0.0f);
		}
	}
	for (int row = 0; row <= rows; row += 8)
	{
		wall->cloth.held[cell(&wall->cloth, 0, row)] = true;
		wall->cloth.held[cell(&wall->cloth, wall->cloth.columns, row)] = true;
	}
	cloth_hang(&wall->cloth, 1.035f, 1.012f, NULL, 0);
	for (int c = 0; c < 2; c++)
	{
		float angle = sides[c] * (TURN / ROUND_PANELS - 0.045f);

		lash(tent, 1.90f * sinf(angle), 0.035f + 0.52f * (ROUND_WALL - 0.13f), 1.90f * cosf(angle), (float[3]){ 0.0f, 1.0f, 0.0f }, 0.068f, 2);
	}
}

static void make_tent(const rock_tent_t *plan, tent_t *tent)
{
	static void (*const makers[TENT_KIND_COUNT])(tent_t *) = { make_tall_ridge, make_low_ridge, make_fly, make_lean_to, make_pavilion };

	memset(tent, 0, sizeof(*tent));
	tent->plan = plan;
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

	if (!ok || !sheet_mesh_start(mesh, (size_t)count * 160000, SHEET_METERS))
	{
		free(made);
		return false;
	}
	for (int t = 0; t < count; t++)
	{
		make_tent(&tents[t], &made[t]);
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

				cloth_add(mesh, &piece->cloth, level, piece->first, piece->last, piece->from, piece->to, piece->widths, piece->width_count, tents[t].at);
			}
			for (int p = 0; p < made[t].pole_count; p++)
			{
				add_pole(mesh, &tent_poles, &made[t].poles[p], level);
			}
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, tent_poles.errors[level]);
		errors[level] = tent_poles.errors[level];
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
