// A fin of layered stone, holes worn through it: see rock_fin.h

#include <stdlib.h>
#include <string.h>

#include "rock_fin.h"
#include "rock_noise.h"

#define CURVE_STEPS 12                     // of the curve between two points
#define PICTURE_CELL 0.1f                  // meters
#define PICTURE_MARGIN 4.0f

void rock_fin_defaults(rock_fin_t *plan)
{
	memset(plan, 0, sizeof(*plan));
	plan->bed_thickness = 1.2f;
	plan->bed_relief = 0.25f;
	plan->sheets = 0.6f;
	plan->spalls = 0.4f;
	plan->round = 1.2f;
	plan->rough = 0.35f;
	plan->seed = 1u;
}

// A closed curve through the points (each stride numbers), as short straight pieces
static int curve_through(const float *points, int count, int stride, float *out)
{
	int made = 0;

	for (int i = 0; i < count; i++)
	{
		const float *p[4];

		for (int k = 0; k < 4; k++)
		{
			p[k] = points + ((i + k - 1 + count) % count) * stride;
		}
		for (int s = 0; s < CURVE_STEPS; s++)
		{
			float t = (float)s / (float)CURVE_STEPS;

			for (int c = 0; c < stride; c++)
			{
				// (tighter than a Catmull-Rom's own, which would bulge past close points)
				float leave = (p[2][c] - p[0][c]) * 0.4f;
				float reach = (p[3][c] - p[1][c]) * 0.4f;
				float rise = p[2][c] - p[1][c];

				out[made * stride + c] = p[1][c] + t * (leave + t * (3.0f * rise - 2.0f * leave - reach + t * (leave + reach - 2.0f * rise)));
			}
			made++;
		}
	}
	return made;
}

// How far out of a closed curve a point is (under 0: in it), and which piece is nearest, how far along it
static float curve_distance(const float *curve, int count, int stride, float x, float y, int *nearest, float *along_out)
{
	float best = 1e18f;
	bool inside = false;

	for (int i = 0; i < count; i++)
	{
		const float *a = curve + i * stride;
		const float *b = curve + ((i + 1) % count) * stride;
		float dx = b[0] - a[0], dy = b[1] - a[1];
		float along = ((x - a[0]) * dx + (y - a[1]) * dy) / (dx * dx + dy * dy + 1e-12f);
		float ox, oy, square;

		along = fminf(fmaxf(along, 0.0f), 1.0f);
		ox = a[0] + dx * along - x;
		oy = a[1] + dy * along - y;
		square = ox * ox + oy * oy;
		if (square < best)
		{
			best = square;
			*nearest = i;
			*along_out = along;
		}
		if ((a[1] > y) != (b[1] > y) && x < a[0] + dx * (y - a[1]) / dy)
		{
			inside = !inside;
		}
	}
	return inside ? -sqrtf(best) : sqrtf(best);
}

bool fin_create(fin_t *fin, const rock_fin_t *plan)
{
	float outline[FIN_MAX_POINTS * CURVE_STEPS * 3];
	float (*holes)[FIN_MAX_POINTS * CURVE_STEPS * 2] = malloc(sizeof(*holes) * FIN_MAX_HOLES);
	int hole_counts[FIN_MAX_HOLES] = { 0 };
	float high[2] = { -1e9f, -1e9f };
	int count;

	memset(fin, 0, sizeof(*fin));
	fin->plan = *plan;
	fin->cosine = cosf(plan->turn * 0.017453293f);
	fin->sine = sinf(plan->turn * 0.017453293f);
	fin->cell = PICTURE_CELL;
	fin->low[0] = fin->low[1] = 1e9f;
	count = curve_through(plan->outline[0], plan->outline_count, 3, outline);
	for (int i = 0; i < count; i++)
	{
		for (int k = 0; k < 2; k++)
		{
			fin->low[k] = fminf(fin->low[k], outline[i * 3 + k]);
			high[k] = fmaxf(high[k], outline[i * 3 + k]);
		}
	}
	fin->middle_x = (fin->low[0] + high[0]) * 0.5f;
	fin->half_x = (high[0] - fin->low[0]) * 0.5f;
	// Its beds, from under its foot to over its top
	{
		float top = fin->low[1] - 6.0f - fabsf(plan->dip) * 0.0175f * fin->half_x;

		while (fin->bed_count < FIN_MAX_BEDS)
		{
			uint32_t which = (uint32_t)fin->bed_count;
			float size = random_of(plan->seed, 700u + which);

			// (a few thick, many thin; two thin ones often together)
			top += plan->bed_thickness * (0.22f + 1.9f * size * size);
			fin->bed_tops[which] = top;
			fin->bed_outs[which] = random_signed(plan->seed, 900u + which) - (size < 0.25f ? 0.5f : -0.15f);
			fin->bed_tones[which] = random_signed(plan->seed, 1100u + which);
			fin->bed_slants[which] = size > 0.45f && random_of(plan->seed, 1300u + which) < 0.7f ? 0.45f * random_signed(plan->seed, 1500u + which) : 0.0f;
			fin->bed_count++;
		}
	}
	for (int k = 0; k < 2; k++)
	{
		fin->low[k] -= PICTURE_MARGIN;
		fin->counts[k] = (int)((high[k] + PICTURE_MARGIN - fin->low[k]) / fin->cell) + 2;
	}
	fin->cells = malloc((size_t)fin->counts[0] * (size_t)fin->counts[1] * 3 * sizeof(float));
	if (fin->cells == NULL || holes == NULL)
	{
		free(holes);
		return false;
	}
	for (int h = 0; h < plan->hole_count; h++)
	{
		hole_counts[h] = curve_through(plan->holes[h][0], plan->hole_counts[h], 2, holes[h]);
	}
	#pragma omp parallel for schedule(dynamic, 4)
	for (int j = 0; j < fin->counts[1]; j++)
	{
		for (int i = 0; i < fin->counts[0]; i++)
		{
			float *cell = fin->cells + ((size_t)i + (size_t)fin->counts[0] * (size_t)j) * 3;
			float x = fin->low[0] + (float)i * fin->cell, y = fin->low[1] + (float)j * fin->cell;
			int nearest = 0;
			float along = 0.0f;
			float weights = 0.0f, halves = 0.0f;

			cell[0] = curve_distance(outline, count, 3, x, y, &nearest, &along);
			cell[1] = 1e9f;
			for (int h = 0; h < plan->hole_count; h++)
			{
				cell[1] = fminf(cell[1], curve_distance(holes[h], hole_counts[h], 2, x, y, &nearest, &along));
			}
			// (how thick: what the points round about say, the nearer the more)
			for (int p = 0; p < count; p += 3)
			{
				float dx = outline[p * 3] - x, dy = outline[p * 3 + 1] - y;
				float weight = 1.0f / (dx * dx + dy * dy + 0.5f);

				weight *= weight;
				weights += weight;
				halves += weight * outline[p * 3 + 2];
			}
			cell[2] = halves / weights;
		}
	}
	free(holes);
	return true;
}

void fin_destroy(fin_t *fin)
{
	free(fin->cells);
	fin->cells = NULL;
}

static void picture_at(const fin_t *fin, float x, float y, float out[3])
{
	float u = fminf(fmaxf((x - fin->low[0]) / fin->cell, 0.0f), (float)fin->counts[0] - 1.001f);
	float v = fminf(fmaxf((y - fin->low[1]) / fin->cell, 0.0f), (float)fin->counts[1] - 1.001f);
	int i = (int)u, j = (int)v;
	const float *a = fin->cells + ((size_t)i + (size_t)fin->counts[0] * (size_t)j) * 3;
	const float *b = a + (size_t)fin->counts[0] * 3;

	u -= (float)i;
	v -= (float)j;
	for (int c = 0; c < 3; c++)
	{
		out[c] = (a[c] * (1.0f - u) + a[3 + c] * u) * (1.0f - v) + (b[c] * (1.0f - u) + b[3 + c] * u) * v;
	}
}

// Slabs come off: how much of their thickness is gone here (0, then some
// 0.45, then all of it), a sharp step between. Their edges go straight from
// corner to corner, and a slab is thick at one side, running out at another:
// winding and as thick all along, they read as squeezed out of a tube
static float gone(float x, float y, float z, uint32_t seed)
{
	float where = 0.35f * noise(x, y, z, seed) + 0.75f * facet_noise(x * 1.1f, y * 1.1f, z * 1.1f, seed + 1u) + 0.13f * facet_noise(x * 4.0f, y * 4.0f, z * 4.0f, seed + 2u);
	float thick = 0.25f + 0.75f * smooth_step(-0.5f, 0.5f, facet_noise(x * 1.3f + 5.0f, y * 1.3f, z * 1.3f, seed + 3u));

	return thick * (0.45f * fminf(fmaxf((where - 0.04f) / 0.035f, 0.0f), 1.0f) + 0.55f * fminf(fmaxf((where - 0.30f) / 0.035f, 0.0f), 1.0f));
}

// How deep a crack cuts there: a wedge, off from its middle. Those narrower
// than finest are left out: on a grid they came out as rows of holes (their
// place is in the textures)
static float wedge(float off, float depth, float steep, float finest)
{
	float shown = finest > 0.0f ? smooth_step(1.9f, 2.9f, 2.0f * depth / (steep * finest)) : 1.0f;

	return fmaxf(depth * shown - fabsf(off) * steep, 0.0f);
}

typedef struct
{
	float x;                               // its own, bent
	float y;
	float z;
	int bed;
	float in_bed;                          // from its nearer contact (meters)
	float bed_size;
	float layer;                           // across its inner layers (meters)
	float sheet;                           // how much came off round the hole (0..1), off its faces
	float spall;
	float picture[3];
} place_t;

static void find_place(const fin_t *fin, float wx, float wy, float wz, place_t *place)
{
	const rock_fin_t *plan = &fin->plan;
	uint32_t seed = plan->seed;
	float dx = wx - plan->at[0], dz = wz - plan->at[2];
	float x = fin->cosine * dx - fin->sine * dz;
	float y = wy - plan->at[1];
	float z = fin->sine * dx + fin->cosine * dz;
	float across = (x - fin->middle_x) / fin->half_x;
	float bedded;
	int low = 0, high = fin->bed_count - 1;

	z -= plan->bow * (1.0f - across * across) + plan->sway * noise(x * 0.09f, y * 0.05f, 3.0f, seed + 11u);
	bedded = y + x * tanf(plan->dip * 0.017453293f) + 0.22f * noise(x * 0.12f, 0.0f, z * 0.12f, seed + 12u) + 0.05f * facet_noise(x * 0.6f, 0.5f, z * 0.6f, seed + 13u);
	while (low < high)
	{
		int middle = (low + high) / 2;

		if (fin->bed_tops[middle] < bedded)
		{
			low = middle + 1;
		}
		else
		{
			high = middle;
		}
	}
	place->bed = low;
	{
		float top = fin->bed_tops[low];
		float bottom = low > 0 ? fin->bed_tops[low - 1] : top - 1.0f;

		place->bed_size = top - bottom;
		place->in_bed = fminf(top - bedded, bedded - bottom);
	}
	place->layer = bedded + fin->bed_slants[low] * (x + 0.4f * z);
	// Broken, not drawn: its outline goes from facet to facet
	x += plan->rough * (0.9f * facet_noise(x * 0.22f, y * 0.22f, z * 0.22f, seed + 21u) + 0.35f * facet_noise(x * 0.75f, y * 0.75f, z * 0.75f, seed + 22u));
	y += plan->rough * (0.9f * facet_noise(x * 0.22f, y * 0.22f, z * 0.22f, seed + 23u) + 0.35f * facet_noise(x * 0.75f, y * 0.75f, z * 0.75f, seed + 24u));
	place->x = x;
	place->y = y;
	place->z = z;
	picture_at(fin, x, y, place->picture);
	// (the sheets are longer along the hole's edge than across the fin)
	place->sheet = gone(x * 0.17f, y * 0.17f, z * 0.30f, seed + 31u);
	place->spall = gone(x * 0.20f, y * 0.15f, z > 0.0f ? 4.0f : -4.0f, seed + 41u);
}

static float carve(const fin_t *fin, float wx, float wy, float wz, float finest, float *crack)
{
	const rock_fin_t *plan = &fin->plan;
	uint32_t seed = plan->seed;
	place_t place;
	float x, y, z, up;
	float out, face, hole, worn, distance, deepest, gaping;

	find_place(fin, wx, wy, wz, &place);
	// (a crack gapes here, is a hairline there)
	gaping = 0.30f + 0.95f * smooth_step(-0.35f, 0.55f, noise(wx * 0.75f, wy * 0.75f, wz * 0.75f, seed + 55u) + 0.4f * facet_noise(wx * 1.9f, wy * 1.9f, wz * 1.9f, seed + 56u));
	x = place.x;
	y = place.y;
	z = place.z;
	// Its beds: out or back, their contacts worn into a notch
	{
		float weak = fmaxf(-fin->bed_outs[place.bed], 0.0f);
		float corner = fmaxf(0.10f + 0.10f * weak - place.in_bed, 0.0f);

		out = plan->bed_relief * fin->bed_outs[place.bed] * smooth_step(0.0f, 0.12f, place.in_bed) - corner * (0.5f + 2.0f * plan->bed_relief);
		// (a bed's face weathers round, unless it broke off lately)
		{
			float in = fminf(place.in_bed / fminf(place.bed_size * 0.5f + 0.001f, 0.7f), 1.0f);

			out -= 0.75f * plan->bed_relief * (1.0f - in) * (1.0f - in) * (1.0f - 0.7f * place.spall);
		}
		// (and more here than there)
		out *= 0.45f + 0.75f * smooth_step(-0.4f, 0.5f, noise(x * 0.16f, y * 0.1f, z * 0.16f, seed + 51u));
	}
	// Its joints: a crack, the stone on one side standing out from the other's
	deepest = 0.0f;
	for (int j = 0; j < plan->joint_count; j++)
	{
		uint32_t which = (uint32_t)j * 7u;
		float off = x - plan->joints[j] - 0.12f * random_signed(seed, 60u + which) * y - 0.35f * noise(y * 0.25f, z * 0.25f, (float)j, seed + 61u)
			- 0.16f * facet_noise(y * 0.9f, z * 0.9f, (float)j * 3.0f, seed + 62u);
		float open = smooth_step(-0.15f, 0.55f, noise(y * 0.27f, z * 0.2f, (float)j * 5.0f, seed + 63u));

		deepest = fmaxf(deepest, wedge(off, 0.44f * open * gaping, 6.0f, finest));
		if (off > 0.0f)
		{
			out += 0.12f * random_signed(seed, 64u + which) * fmaxf(1.0f - off / 5.0f, 0.0f);
		}
	}
	// The outline, its faces, the hole
	{
		float step = fin->cell * 2.0f;
		float above[3];

		picture_at(fin, x, y + step, above);
		up = fminf(fmaxf((above[0] - place.picture[0]) / step, 0.0f), 1.0f);
	}
	face = fabsf(z) - place.picture[2] - out + plan->spalls * place.spall + plan->rough * 0.5f * facet_noise(x * 0.35f, y * 0.35f, z > 0.0f ? 1.5f : 8.5f, seed + 71u);
	worn = plan->round * (0.25f + 0.75f * up);
	{
		// (round the crest, an even curve; the noise and the beds are on it after)
		float a = place.picture[0] - 0.7f * out + worn, b = face + worn;

		distance = a > 0.0f && b > 0.0f ? sqrtf(a * a + b * b) - worn : fmaxf(a, b) - worn;
	}
	if (plan->hole_count > 0)
	{
		hole = -place.picture[1] + plan->sheets * place.sheet - 0.25f * out;
		distance = chamfer_maximum(distance, hole, 0.05f + 0.10f * smooth_step(-0.2f, 0.5f, noise(x * 0.5f, y * 0.5f, z * 0.5f, seed + 72u)));
		// The next sheets: cracks along the hole, one beyond the other
		for (int s = 0; s < 3; s++)
		{
			float off = place.picture[1] - plan->sheets * (1.5f + 1.7f * (float)s) - 0.30f * noise(x * 0.25f, y * 0.25f, z * 0.3f + 9.0f * (float)s, seed + 81u)
				- 0.09f * facet_noise(x * 1.1f, y * 1.1f, z * 1.1f, seed + 82u);
			float open = smooth_step(0.0f, 0.3f, noise(x * 0.13f + 5.0f * (float)s, y * 0.13f, z * 0.1f, seed + 83u));

			deepest = fmaxf(deepest, wedge(off, 0.32f * open * gaping, 4.0f, finest));
		}
	}
	// Some of the contacts are open cracks
	{
		float open = smooth_step(0.05f, 0.3f, noise(x * 0.15f, (float)place.bed, z * 0.15f, seed + 91u));

		deepest = fmaxf(deepest, wedge(place.in_bed, 0.24f * open * gaping, 4.0f, finest));
	}
	// Broken across any which way, now and then
	{
		float off = noise(x * 0.16f, y * 0.16f, z * 0.16f, seed + 93u) + 0.10f * facet_noise(x * 0.8f, y * 0.8f, z * 0.8f, seed + 94u);
		float open = smooth_step(0.0f, 0.25f, noise(x * 0.2f, y * 0.2f, z * 0.2f + 20.0f, seed + 95u));

		deepest = fmaxf(deepest, wedge(off * 4.0f, 0.26f * open * gaping, 4.0f, finest));
	}
	distance += deepest;
	*crack = deepest;
	// Its inner layers, thin, where the weather has picked them out; none on what broke off lately
	{
		float fresh = fmaxf(place.spall, place.picture[1] < plan->sheets * 1.2f ? 0.8f : 0.0f);
		float picked = smooth_step(-0.1f, 0.4f, noise(x * 0.3f, y * 0.2f, z * 0.3f, seed + 96u)) * (1.0f - 0.75f * fresh);
		float layers = 0.65f * noise(x * 0.12f, place.layer * 6.0f, z * 0.12f, seed + 97u) + 0.35f * noise(x * 0.3f, place.layer * 17.0f, z * 0.3f, seed + 98u);

		distance -= (0.012f + 0.050f * picked) * fminf(plan->bed_relief * 4.0f, 1.0f) * layers;
	}
	return distance;
}

float fin_distance(const fin_t *fin, float x, float y, float z, float finest)
{
	float crack;

	return carve(fin, x, y, z, finest, &crack);
}

void fin_look(const fin_t *fin, float x, float y, float z, float *tone, float *fresh, float *crack)
{
	place_t place;
	float near_hole;

	carve(fin, x, y, z, 0.0f, crack);
	*crack = smooth_step(0.02f, 0.14f, *crack);

	find_place(fin, x, y, z, &place);
	near_hole = fin->plan.hole_count > 0 ? 1.0f - smooth_step(0.2f, 0.8f, place.picture[1] - fin->plan.sheets * place.sheet) : 0.0f;
	*fresh = fmaxf(near_hole * (0.45f + 0.55f * place.sheet), 0.8f * place.spall);
	*tone = 0.75f * fin->bed_tones[place.bed] + 0.5f * noise(place.x * 0.1f, place.layer * 5.0f, place.z * 0.1f, fin->plan.seed + 97u);
}

void fin_bounds(const fin_t *fin, float low[3], float high[3])
{
	const rock_fin_t *plan = &fin->plan;
	float thick = 0.0f;
	float reach = fin->half_x + 1.5f;
	float deep;

	for (int i = 0; i < plan->outline_count; i++)
	{
		thick = fmaxf(thick, plan->outline[i][2]);
	}
	deep = thick + fabsf(plan->bow) + plan->sway + plan->bed_relief + 1.0f;
	{
		float middle[2] = { plan->at[0] + fin->cosine * fin->middle_x, plan->at[2] - fin->sine * fin->middle_x };
		float half[2] = { fabsf(fin->cosine) * reach + fabsf(fin->sine) * deep, fabsf(fin->sine) * reach + fabsf(fin->cosine) * deep };

		low[0] = middle[0] - half[0];
		high[0] = middle[0] + half[0];
		low[2] = middle[1] - half[1];
		high[2] = middle[1] + half[1];
	}
	low[1] = plan->at[1] + fin->low[1] + PICTURE_MARGIN - 1.0f;
	high[1] = plan->at[1] + fin->low[1] + (float)fin->counts[1] * fin->cell - PICTURE_MARGIN + 1.2f;
}
