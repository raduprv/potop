// The moon's map for the sky (data/textures/moon.png; data/shaders/moon.glsl
// reads it), made from nothing: longitude across, latitude down, the near
// side in the middle; its color in rgb, its height in alpha (0 to 1: 18 km,
// from the lowest to the highest). A desktop tool, not part of the game.
//
//   tools/potop_moon [--width N] [--seed N] OUT.png
//
// --width: pixels across (512; half as many down).
//
// The seas and the craters one knows by eye are where they are on the real
// one (the tables below, from their longitudes, latitudes and sizes); the
// rest, thousands of craters, falls at random. In the order it happened:
// the old rough highlands and their craters; the basins' ring mountains;
// the lava that filled them, smooth and dark, over the craters that were
// there; the young craters over it all, and the bright rays they threw.

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image_write.h"

#define PI_F 3.14159265358979f
#define MOON_RADIUS 1737.0f                // km
#define HEIGHT_RANGE 18.0f                 // km, what alpha's 0 to 1 is (moon.glsl's MOON_RELIEF)
#define SAMPLES 3                          // worked out so many times finer, each way
#define OLD_CRATERS 6500
#define YOUNG_CRATERS 900

typedef struct
{
	float x, y, z;
} vec_t;

// A sea: a patch of lava, its middle (degrees, east and north), its half
// sizes (km, before the turn), turned (degrees, from east to north); how
// dark, how warm (brown over 0, blue under)
typedef struct
{
	float longitude, latitude;
	float half_across, half_up;
	float turn;
	float dark;
	float warm;
} sea_t;

static const sea_t seas[] =
{
	{ -16.0f, 34.0f, 540.0f, 520.0f, 0.0f, 0.90f, 0.5f },      // Imbrium
	{ 18.0f, 27.5f, 335.0f, 300.0f, 0.0f, 0.92f, 0.6f },       // Serenitatis
	{ 30.0f, 9.0f, 420.0f, 320.0f, 15.0f, 1.10f, -1.0f },      // Tranquillitatis
	{ 38.0f, 0.0f, 210.0f, 190.0f, 0.0f, 1.00f, -0.8f },
	{ 59.0f, 17.0f, 270.0f, 210.0f, 0.0f, 1.00f, 0.0f },       // Crisium
	{ 51.0f, -4.0f, 240.0f, 330.0f, 10.0f, 0.85f, 0.0f },      // Fecunditatis
	{ 53.0f, -15.0f, 150.0f, 170.0f, 0.0f, 0.70f, 0.0f },
	{ 34.5f, -15.5f, 165.0f, 165.0f, 0.0f, 0.75f, 0.0f },      // Nectaris
	{ -52.0f, 32.0f, 420.0f, 430.0f, 25.0f, 0.95f, 0.2f },     // Procellarum
	{ -58.0f, 14.0f, 400.0f, 480.0f, 0.0f, 1.05f, -0.2f },
	{ -47.0f, -2.0f, 420.0f, 260.0f, 20.0f, 0.95f, 0.0f },
	{ -31.0f, 7.0f, 290.0f, 230.0f, 0.0f, 0.80f, 0.0f },       // Insularum
	{ -23.0f, -10.0f, 230.0f, 180.0f, 0.0f, 0.90f, 0.0f },     // Cognitum
	{ -16.5f, -21.0f, 330.0f, 290.0f, 30.0f, 0.82f, 0.0f },    // Nubium
	{ -38.5f, -24.0f, 205.0f, 205.0f, 0.0f, 1.00f, 0.0f },     // Humorum
	{ -25.0f, 56.5f, 480.0f, 105.0f, 8.0f, 0.70f, 0.4f },      // Frigoris, bent round Imbrium
	{ 13.0f, 56.5f, 430.0f, 90.0f, -10.0f, 0.62f, 0.4f },
	{ 4.0f, 13.5f, 130.0f, 110.0f, 0.0f, 0.85f, 0.0f },        // Vaporum
	{ -8.5f, 11.0f, 145.0f, 130.0f, 0.0f, 0.80f, 0.0f },       // Aestuum
	{ 1.5f, 1.5f, 150.0f, 110.0f, 0.0f, 0.80f, 0.0f },         // Medii
	{ -32.0f, 45.5f, 125.0f, 120.0f, 0.0f, 0.85f, 0.4f },      // Iridum
	{ 84.0f, 13.0f, 210.0f, 170.0f, 0.0f, 0.60f, 0.0f },       // Marginis
	{ 87.0f, -1.5f, 185.0f, 185.0f, 0.0f, 0.70f, 0.0f },       // Smythii
	{ 81.0f, 57.0f, 110.0f, 110.0f, 0.0f, 0.70f, 0.0f },       // Humboldtianum
	{ 92.0f, -39.0f, 260.0f, 260.0f, 0.0f, 0.45f, 0.0f },      // Australe
	{ 70.0f, 7.0f, 110.0f, 70.0f, 0.0f, 0.60f, 0.0f },         // Undarum
	{ -93.0f, -19.0f, 150.0f, 150.0f, 0.0f, 0.75f, 0.0f },     // Orientale
	{ 148.0f, 27.0f, 140.0f, 130.0f, 0.0f, 0.90f, 0.0f }       // Moscoviense, never seen from here
};

// A ring of mountains round a basin: its middle, its radius (km), its
// height (km)
typedef struct
{
	float longitude, latitude;
	float radius;
	float height;
} ring_t;

static const ring_t rings[] =
{
	{ -16.0f, 34.0f, 600.0f, 3.4f },       // the Apennines, the Carpathians, the Alps
	{ 18.0f, 27.5f, 365.0f, 1.6f },
	{ 59.0f, 17.0f, 295.0f, 2.6f },
	{ 34.5f, -15.5f, 210.0f, 1.0f },
	{ 34.5f, -15.5f, 430.0f, 2.2f },       // the Altai scarp
	{ -38.5f, -24.0f, 235.0f, 1.6f },
	{ -93.0f, -19.0f, 240.0f, 1.8f },
	{ -93.0f, -19.0f, 465.0f, 3.0f },      // the Cordillera
	{ 81.0f, 57.0f, 300.0f, 1.8f }
};

// A crater of one's own: its middle, its radius (km), how bright it and
// what it threw is (0: as the ground), how far its rays go (km; 0: none),
// how much lava is on its floor (0..1)
typedef struct
{
	float longitude, latitude;
	float radius;
	float bright;
	float rays;
	float lava;
} crater_t;

static const crater_t known_craters[] =
{
	{ -11.2f, -43.3f, 43.0f, 1.0f, 1750.0f, 0.0f },   // Tycho
	{ -20.1f, 9.6f, 47.0f, 0.8f, 620.0f, 0.0f },      // Copernicus
	{ -38.0f, 8.1f, 17.0f, 0.8f, 370.0f, 0.0f },      // Kepler
	{ -47.5f, 23.7f, 21.0f, 1.3f, 260.0f, 0.0f },     // Aristarchus
	{ 46.8f, 16.1f, 15.0f, 0.9f, 330.0f, 0.0f },      // Proclus
	{ 61.0f, -8.9f, 66.0f, 0.35f, 380.0f, 0.0f },     // Langrenus
	{ 64.0f, -32.5f, 38.0f, 0.7f, 640.0f, 0.0f },     // Stevinus and Furnerius A
	{ -78.0f, 62.0f, 30.0f, 0.6f, 500.0f, 0.0f },
	{ -68.8f, -3.0f, 25.0f, 0.7f, 420.0f, 0.0f },     // near Grimaldi, Glushko's side
	{ 30.0f, 62.0f, 25.0f, 0.55f, 480.0f, 0.0f },     // Thales' side
	{ 16.0f, -1.5f, 12.0f, 0.7f, 120.0f, 0.0f },
	{ 9.3f, 14.5f, 19.0f, 0.5f, 90.0f, 0.0f },        // Manilius
	{ 16.0f, 16.5f, 19.0f, 0.55f, 110.0f, 0.0f },     // Menelaus
	{ -9.4f, 51.6f, 50.0f, 0.0f, 0.0f, 1.0f },        // Plato
	{ -68.6f, -5.4f, 85.0f, 0.0f, 0.0f, 1.0f },       // Grimaldi
	{ -4.0f, 29.7f, 41.0f, 0.0f, 0.0f, 0.9f },        // Archimedes
	{ -55.0f, -44.5f, 105.0f, 0.0f, 0.0f, 0.5f },     // Schickard
	{ -14.1f, -58.6f, 112.0f, 0.0f, 0.0f, 0.0f },     // Clavius
	{ -1.9f, -9.3f, 77.0f, 0.0f, 0.0f, 0.2f },        // Ptolemaeus
	{ -2.8f, -13.4f, 55.0f, 0.0f, 0.0f, 0.1f },       // Alphonsus
	{ -1.9f, -18.2f, 48.0f, 0.1f, 0.0f, 0.0f },       // Arzachel
	{ 26.4f, -11.4f, 50.0f, 0.15f, 0.0f, 0.0f },      // Theophilus
	{ 24.0f, -13.3f, 49.0f, 0.0f, 0.0f, 0.0f },       // Cyrillus
	{ 23.4f, -18.0f, 50.0f, 0.0f, 0.0f, 0.0f },       // Catharina
	{ 60.4f, -25.1f, 88.0f, 0.0f, 0.0f, 0.1f },       // Petavius
	{ -39.9f, -17.6f, 55.0f, 0.0f, 0.0f, 0.4f },      // Gassendi's place
	{ -11.3f, 14.5f, 29.0f, 0.1f, 0.0f, 0.0f },       // Eratosthenes
	{ 16.5f, 50.2f, 43.0f, 0.05f, 0.0f, 0.0f },       // Aristoteles
	{ 17.4f, 44.3f, 33.0f, 0.05f, 0.0f, 0.0f },       // Eudoxus
	{ 30.0f, 31.8f, 47.0f, 0.0f, 0.0f, 0.4f },        // Posidonius
	{ 5.8f, -41.1f, 60.0f, 0.0f, 0.0f, 0.0f },        // Stofler's side
	{ 14.0f, -41.6f, 57.0f, 0.0f, 0.0f, 0.0f },       // Maurolycus
	{ -21.0f, -49.5f, 72.0f, 0.0f, 0.0f, 0.0f },      // Longomontanus
	{ 56.5f, 46.7f, 62.0f, 0.0f, 0.0f, 0.7f }         // Endymion
};

static int width;                          // of the fine grid
static int height;
static float *heights;                     // km
static float *lava;                        // how much of a sea a place is, 0..1
static float *tones;                       // its brightness (as the picture has it, 0..1)
static float *warmths;
static uint32_t seed = 1;

static float clamp_float(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

static float mix_float(float from, float to, float share)
{
	return from + (to - from) * share;
}

static float smooth_step(float low, float high, float value)
{
	float t = clamp_float((value - low) / (high - low), 0.0f, 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

static uint32_t hash_value(uint32_t value)
{
	value ^= value >> 16;
	value *= 0x7feb352du;
	value ^= value >> 15;
	value *= 0x846ca68bu;
	return value ^ (value >> 16);
}

static float hash_unit(uint32_t value)
{
	return (float)(hash_value(value) >> 8) / 16777216.0f;
}

static float corner_value(int x, int y, int z, uint32_t salt)
{
	return hash_unit((uint32_t)x * 73856093u ^ (uint32_t)y * 19349663u ^ (uint32_t)z * 83492791u ^ (salt * 2654435761u + seed));
}

// Noise in space, -1..1: on the ball it has no seam and no poles
static float noise(vec_t at, float frequency, uint32_t salt)
{
	float x = at.x * frequency + 37.0f;
	float y = at.y * frequency + 71.0f;
	float z = at.z * frequency + 113.0f;
	int cell_x = (int)floorf(x);
	int cell_y = (int)floorf(y);
	int cell_z = (int)floorf(z);
	float u = smooth_step(0.0f, 1.0f, x - (float)cell_x);
	float v = smooth_step(0.0f, 1.0f, y - (float)cell_y);
	float w = smooth_step(0.0f, 1.0f, z - (float)cell_z);
	float layers[2];

	for (int k = 0; k < 2; k++)
	{
		float low = mix_float(corner_value(cell_x, cell_y, cell_z + k, salt), corner_value(cell_x + 1, cell_y, cell_z + k, salt), u);
		float high = mix_float(corner_value(cell_x, cell_y + 1, cell_z + k, salt), corner_value(cell_x + 1, cell_y + 1, cell_z + k, salt), u);

		layers[k] = mix_float(low, high, v);
	}
	return mix_float(layers[0], layers[1], w) * 2.0f - 1.0f;
}

static float fractal(vec_t at, float frequency, int octaves, uint32_t salt)
{
	float sum = 0.0f;
	float weight = 0.0f;
	float share = 1.0f;

	for (int k = 0; k < octaves; k++)
	{
		sum += noise(at, frequency, salt + (uint32_t)k * 17u) * share;
		weight += share;
		share *= 0.55f;
		frequency *= 2.03f;
	}
	return sum / weight;
}

static vec_t point_at(float longitude, float latitude)
{
	float around = longitude * PI_F / 180.0f;
	float up = latitude * PI_F / 180.0f;
	vec_t point = { cosf(up) * sinf(around), sinf(up), cosf(up) * cosf(around) };

	return point;
}

static vec_t grid_point(int x, int y)
{
	return point_at(((float)x + 0.5f) / (float)width * 360.0f - 180.0f, 90.0f - ((float)y + 0.5f) / (float)height * 180.0f);
}

static float dot(vec_t a, vec_t b)
{
	return a.x * b.x + a.y * b.y + a.z * b.z;
}

// Where a point is from a middle: km east and north of it, over the ground
static float offset_from(vec_t middle, vec_t point, float *east, float *north)
{
	float flat = sqrtf(fmaxf(middle.x * middle.x + middle.z * middle.z, 1e-8f));
	vec_t east_way = { middle.z / flat, 0.0f, -middle.x / flat };
	vec_t north_way = { -middle.y * middle.x / flat, flat, -middle.y * middle.z / flat };
	float distance = acosf(clamp_float(dot(middle, point), -1.0f, 1.0f)) * MOON_RADIUS;
	float e = dot(point, east_way);
	float n = dot(point, north_way);
	float across = sqrtf(fmaxf(e * e + n * n, 1e-12f));

	*east = e / across * distance;
	*north = n / across * distance;
	return distance;
}

// The part of the grid within so many km of a middle: its rows, and in a
// row how many texels each side (all of them near a pole)
static void reach_rows(vec_t middle, float reach, int *first, int *last)
{
	float latitude = asinf(clamp_float(middle.y, -1.0f, 1.0f));
	float half = reach / MOON_RADIUS;

	*first = (int)clamp_float((0.5f - (latitude + half) / PI_F) * (float)height - 1.0f, 0.0f, (float)(height - 1));
	*last = (int)clamp_float((0.5f - (latitude - half) / PI_F) * (float)height + 1.0f, 0.0f, (float)(height - 1));
}

static int reach_columns(int y, vec_t middle, float reach)
{
	float latitude = (0.5f - ((float)y + 0.5f) / (float)height) * PI_F;
	float half = reach / MOON_RADIUS;
	float own = asinf(clamp_float(middle.y, -1.0f, 1.0f));
	float narrow = fmaxf(cosf(latitude) * cosf(own), 1e-6f);
	float across = clamp_float((cosf(half) - sinf(latitude) * sinf(own)) / narrow, -1.0f, 1.0f);

	return (int)(acosf(across) / (2.0f * PI_F) * (float)width) + 1;
}

// A crater into the ground: a bowl, flat floored if it is large, its rim,
// what it threw round it. fresh: 1 sharp and deep, less worn down
static void dig(const crater_t *crater, float fresh, uint32_t salt)
{
	vec_t middle = point_at(crater->longitude, crater->latitude);
	float across = crater->radius * 2.0f;
	// (how deep and how high of rim: Pike's measures of the real ones)
	float depth = (across < 15.0f ? 0.2f * across : 1.044f * powf(across, 0.301f)) * fresh;
	float rim = (across < 15.0f ? 0.036f * across : 0.236f * powf(across, 0.399f)) * fresh;
	float floor_part = clamp_float((across - 15.0f) / 120.0f, 0.0f, 0.62f);
	float reach = crater->radius * 2.6f;
	int middle_column = (int)((crater->longitude + 180.0f) / 360.0f * (float)width);
	int first;
	int last;

	reach_rows(middle, reach, &first, &last);
	for (int y = first; y <= last; y++)
	{
		int columns = reach_columns(y, middle, reach);

		for (int dx = -columns; dx <= columns && dx + columns < width; dx++)
		{
			int x = ((middle_column + dx) % width + width) % width;
			size_t i = (size_t)y * (size_t)width + (size_t)x;
			vec_t point = grid_point(x, y);
			float ragged = 1.0f + 0.10f * noise(point, 1800.0f / crater->radius * 0.6f, salt) + 0.05f * noise(point, 1800.0f / crater->radius * 1.7f, salt + 5u);
			float r = acosf(clamp_float(dot(middle, point), -1.0f, 1.0f)) * MOON_RADIUS / crater->radius * ragged;

			if (r < 1.0f)
			{
				float wall = smooth_step(floor_part, 1.0f, r);
				float inside = -(depth - rim) + depth * wall;

				// (its peak, in the middling ones)
				if (across > 35.0f && across < 180.0f && crater->lava < 0.5f)
				{
					inside += 0.35f * depth * (1.0f - smooth_step(0.0f, 0.22f, r)) * fresh;
				}
				// The ground it was dug in goes, the more the deeper
				heights[i] = mix_float(heights[i], heights[i] * 0.4f, 1.0f - wall) + inside;
				if (crater->lava > 0.0f)
				{
					lava[i] = fmaxf(lava[i], crater->lava * (1.0f - smooth_step(floor_part + 0.12f, floor_part + 0.34f, r)));
				}
				tones[i] += crater->bright * 0.10f * (0.6f + 0.4f * wall);
			}
			else
			{
				float thrown = powf(r, -3.0f) * (1.0f - smooth_step(1.8f, 2.6f, r));

				heights[i] += rim * thrown;
				tones[i] += crater->bright * 0.16f * thrown;
			}
		}
	}
}

// The bright rays a young crater threw: streaks from its middle, each of its
// own length and breadth, broken into patches further out
static void throw_rays(const crater_t *crater, uint32_t salt)
{
	vec_t middle = point_at(crater->longitude, crater->latitude);

	#pragma omp parallel for schedule(static)
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			vec_t point = grid_point(x, y);
			float east;
			float north;
			float distance = offset_from(middle, point, &east, &north);
			float far = distance / crater->rays;
			float bearing;
			float streaks = 0.0f;
			float halo;
			float patches;

			if (far >= 1.0f)
			{
				continue;
			}
			bearing = atan2f(east, north);
			for (int k = 0; k < 13; k++)
			{
				uint32_t own = salt * 131u + (uint32_t)k * 7u + seed * 1013u;
				float way = ((float)k + 0.75f * hash_unit(own)) / 13.0f * 2.0f * PI_F - PI_F;
				float length = 0.30f + 0.70f * powf(hash_unit(own + 1u), 1.6f);
				float breadth = crater->radius * (0.35f + 0.5f * hash_unit(own + 2u)) + 0.022f * distance;
				float turned = bearing - way;
				float aside;

				// (not quite through its middle, as the real ones)
				turned -= 2.0f * PI_F * roundf(turned / (2.0f * PI_F));
				if (fabsf(turned) > 1.0f)
				{
					continue;
				}
				aside = distance * sinf(turned) + crater->radius * 0.7f * (hash_unit(own + 3u) - 0.5f) + 0.012f * crater->rays * noise(point, 9.0f, own);
				streaks += (0.5f + 0.5f * hash_unit(own + 4u)) * expf(-aside * aside / (breadth * breadth)) * (1.0f - smooth_step(0.25f * length, length, far));
			}
			patches = clamp_float(0.75f + 0.9f * fractal(point, 26.0f, 3, salt + 40u), 0.15f, 1.3f);
			halo = expf(-distance / (crater->radius * 2.2f)) * (1.0f + 0.4f * noise(point, 30.0f, salt + 60u));
			// (dark just outside the rim, where the melt lies)
			tones[(size_t)y * (size_t)width + (size_t)x] += crater->bright * (0.150f * fminf(streaks, 1.4f) * mix_float(1.0f, patches, smooth_step(0.05f, 0.3f, far))
				* (1.0f - 0.55f * far) + 0.09f * halo);
		}
	}
}

// Craters by the thousand: the smaller the more (their number as the
// square of their size falls), the young ones also on the seas
static void scatter(int count, float smallest, float largest, bool young, uint32_t salt)
{
	for (int k = 0; k < count; k++)
	{
		// (the big ones first: the small ones lie in them)
		float order = ((float)k + 0.5f) / (float)count;
		uint32_t own = salt * 7919u + (uint32_t)k * 5u + seed * 104729u;
		float few = powf(smallest / largest, 1.9f);
		crater_t crater = { 0 };
		vec_t point;

		crater.radius = largest * powf(few, 0.0f) / powf(1.0f + order * (1.0f / few - 1.0f), 1.0f / 1.9f);
		crater.longitude = hash_unit(own) * 360.0f - 180.0f;
		crater.latitude = asinf(hash_unit(own + 1u) * 2.0f - 1.0f) * 180.0f / PI_F;
		point = point_at(crater.longitude, crater.latitude);
		if (young)
		{
			crater.bright = hash_unit(own + 2u) < 0.35f ? 0.25f + 0.75f * hash_unit(own + 3u) : 0.0f;
			dig(&crater, 0.75f + 0.25f * hash_unit(own + 4u), own);
		}
		else if (noise(point, 2.2f, 301u) + 0.9f > hash_unit(own + 2u) * 1.5f)
		{
			dig(&crater, 0.35f + 0.60f * hash_unit(own + 4u), own);
		}
	}
}

// Steep ground is bright (its dust slides off, fresh rock shows), hollows a
// little dark: what one sees of the craters at full moon, with no shadows
static void light_slopes(void)
{
	float *slopes = malloc((size_t)width * (size_t)height * sizeof(float));

	if (slopes == NULL)
	{
		return;
	}
	#pragma omp parallel for schedule(static)
	for (int y = 0; y < height; y++)
	{
		float narrow = fmaxf(sinf(((float)y + 0.5f) / (float)height * PI_F), 0.08f);
		float step = 2.0f * PI_F * MOON_RADIUS / (float)width;
		int up = y > 1 ? y - 2 : 0;
		int down = y + 2 < height ? y + 2 : height - 1;

		for (int x = 0; x < width; x++)
		{
			const float *row = &heights[(size_t)y * (size_t)width];
			float left = row[(x + width - 2) % width];
			float right = row[(x + 2) % width];
			float above = heights[(size_t)up * (size_t)width + (size_t)x];
			float below = heights[(size_t)down * (size_t)width + (size_t)x];
			float east = (right - left) / (4.0f * step * narrow);
			float north = (above - below) / (4.0f * step);
			float hollow = 0.25f * (left + right + above + below) - row[x];

			slopes[(size_t)y * (size_t)width + (size_t)x] = 0.055f * smooth_step(0.04f, 0.30f, sqrtf(east * east + north * north))
				- 0.10f * clamp_float(hollow, -0.4f, 0.4f);
		}
	}
	for (size_t i = 0; i < (size_t)width * (size_t)height; i++)
	{
		tones[i] += slopes[i] * (1.0f - 0.45f * lava[i]) - 0.02f * (1.0f - lava[i]);
	}
	free(slopes);
}

static void write_bytes(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, (FILE *)context);
}

static uint8_t to_byte(float value)
{
	return (uint8_t)(clamp_float(value, 0.0f, 1.0f) * 255.0f + 0.5f);
}

static bool write_map(const char *path)
{
	int out_width = width / SAMPLES;
	int out_height = height / SAMPLES;
	uint8_t *pixels = malloc((size_t)out_width * (size_t)out_height * 4);
	FILE *file = fopen(path, "wb");
	bool ok = false;

	if (pixels != NULL && file != NULL)
	{
		for (int y = 0; y < out_height; y++)
		{
			for (int x = 0; x < out_width; x++)
			{
				uint8_t *pixel = &pixels[((size_t)y * (size_t)out_width + (size_t)x) * 4];
				float tone = 0.0f;
				float warmth = 0.0f;
				float high = 0.0f;

				for (int s = 0; s < SAMPLES * SAMPLES; s++)
				{
					size_t i = (size_t)(y * SAMPLES + s / SAMPLES) * (size_t)width + (size_t)(x * SAMPLES + s % SAMPLES);

					tone += tones[i] / (float)(SAMPLES * SAMPLES);
					warmth += warmths[i] / (float)(SAMPLES * SAMPLES);
					high += heights[i] / (float)(SAMPLES * SAMPLES);
				}
				// (barely a color: the highlands a trace of cream, the seas
				// brown or blue)
				pixel[0] = to_byte(tone * (1.012f + 0.012f * warmth));
				pixel[1] = to_byte(tone * (1.000f + 0.002f * warmth));
				pixel[2] = to_byte(tone * (0.975f - 0.018f * warmth));
				pixel[3] = to_byte(0.5f + high / HEIGHT_RANGE);
			}
		}
		ok = stbi_write_png_to_func(write_bytes, file, out_width, out_height, 4, pixels, out_width * 4) != 0;
	}
	ok = file != NULL && fclose(file) == 0 && ok;
	free(pixels);
	return ok;
}

int main(int argument_count, char **arguments)
{
	const char *path = NULL;
	int across = 512;
	size_t count;

	for (int i = 1; i < argument_count; i++)
	{
		if (strcmp(arguments[i], "--width") == 0 && i + 1 < argument_count)
		{
			across = atoi(arguments[++i]);
		}
		else if (strcmp(arguments[i], "--seed") == 0 && i + 1 < argument_count)
		{
			seed = (uint32_t)strtoul(arguments[++i], NULL, 10);
		}
		else if (arguments[i][0] != '-')
		{
			path = arguments[i];
		}
	}
	if (path == NULL || across < 64 || across > 4096 || across % 2 != 0)
	{
		fprintf(stderr, "Usage: potop_moon [--width N] [--seed N] OUT.png\n");
		return 1;
	}
	width = across * SAMPLES;
	height = width / 2;
	count = (size_t)width * (size_t)height;
	heights = calloc(count, sizeof(float));
	lava = calloc(count, sizeof(float));
	tones = calloc(count, sizeof(float));
	warmths = calloc(count, sizeof(float));
	if (heights == NULL || lava == NULL || tones == NULL || warmths == NULL)
	{
		fprintf(stderr, "potop_moon: out of memory\n");
		return 1;
	}

	// The highlands, and the old craters all over them
	#pragma omp parallel for schedule(static)
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			vec_t point = grid_point(x, y);

			heights[(size_t)y * (size_t)width + (size_t)x] = 1.3f + 1.3f * fractal(point, 2.5f, 3, 11u) + 0.9f * fractal(point, 14.0f, 4, 23u);
		}
	}
	scatter(OLD_CRATERS, 13.0f, 130.0f, false, 3u);
	for (int k = 0; k < (int)(sizeof(known_craters) / sizeof(known_craters[0])); k++)
	{
		if (known_craters[k].bright < 0.1f)
		{
			dig(&known_craters[k], 0.85f, 500u + (uint32_t)k);
		}
	}

	// The rings, the lava over it all
	#pragma omp parallel for schedule(static)
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			size_t i = (size_t)y * (size_t)width + (size_t)x;
			vec_t point = grid_point(x, y);
			float edge = 0.90f * fractal(point, 5.0f, 6, 71u) + 0.45f * fractal(point, 22.0f, 4, 83u);
			float field = 0.0f;
			float soft;
			float under = lava[i];
			float dark = 0.9f * under;
			float dark_weight = under;
			float warm = 0.0f;
			float highland;
			float sea_tone;
			float east;
			float north;

			for (int k = 0; k < (int)(sizeof(rings) / sizeof(rings[0])); k++)
			{
				float r = offset_from(point_at(rings[k].longitude, rings[k].latitude), point, &east, &north) / rings[k].radius;
				float broken = clamp_float(0.55f + 1.1f * fractal(point, 5.0f, 2, 90u + (uint32_t)k), 0.0f, 1.0f);
				float rough = 0.65f + 0.7f * fractal(point, 30.0f, 3, 95u);

				// (steep to the basin, gentle away from it)
				if (r > 0.94f && r < 1.4f)
				{
					heights[i] += rings[k].height * broken * rough * smooth_step(0.94f, 1.02f, r) * (1.0f - smooth_step(1.02f, 1.4f, r));
				}
			}
			for (int k = 0; k < (int)(sizeof(seas) / sizeof(seas[0])); k++)
			{
				const sea_t *sea = &seas[k];
				float turn = sea->turn * PI_F / 180.0f;
				float along;
				float aside;
				float r;
				float there;

				if (offset_from(point_at(sea->longitude, sea->latitude), point, &east, &north) > 1.8f * fmaxf(sea->half_across, sea->half_up))
				{
					continue;
				}
				along = (east * cosf(turn) + north * sinf(turn)) / sea->half_across;
				aside = (north * cosf(turn) - east * sinf(turn)) / sea->half_up;
				// (each a hump, flat topped: where two are near, they run together)
				r = along * along + aside * aside;
				there = expf(-r * r);
				field += there;
				dark += sea->dark * there;
				warm += sea->warm * there;
				dark_weight += there;
			}
			dark = dark_weight > 0.0f ? dark / dark_weight : 0.0f;
			warm = dark_weight > 0.0f ? warm / dark_weight : 0.0f;
			// Its shore ragged at every size, sharp here and there thin lava
			// that lets the ground under it through
			soft = 0.05f + 0.16f * smooth_step(-0.1f, 0.5f, fractal(point, 9.0f, 3, 101u));
			under = fmaxf(under, smooth_step(-soft, soft, field - 0.40f + edge));
			under = fmaxf(under, 0.45f * smooth_step(0.04f, 0.45f, field + 0.8f * edge));
			// (the highest of what was there still stands out of it: islands)
			under *= 1.0f - 0.8f * smooth_step(3.2f, 4.6f, heights[i]);
			lava[i] = under;

			highland = 0.60f + 0.10f * fractal(point, 4.0f, 4, 31u) + 0.09f * fractal(point, 30.0f, 4, 37u);
			// Flows over one another: broad patches, lighter and darker
			sea_tone = 0.355f - 0.075f * (dark - 0.85f) / 0.25f * 0.6f + 0.20f * fractal(point, 5.0f, 5, 41u) + 0.09f * fractal(point, 40.0f, 3, 43u);
			// (tones: what the old bright craters left, as a trace)
			tones[i] = mix_float(highland, sea_tone, under) + 0.4f * tones[i];
			warmths[i] = warm * under;
			heights[i] = mix_float(heights[i], -2.2f + 0.12f * heights[i] + 0.12f * fractal(point, 18.0f, 3, 47u), under);
		}
	}

	// The young craters, and their rays
	scatter(YOUNG_CRATERS, 6.0f, 32.0f, true, 5u);
	for (int k = 0; k < (int)(sizeof(known_craters) / sizeof(known_craters[0])); k++)
	{
		if (known_craters[k].bright >= 0.1f)
		{
			dig(&known_craters[k], 1.0f, 700u + (uint32_t)k);
		}
		if (known_craters[k].rays > 0.0f)
		{
			throw_rays(&known_craters[k], 800u + (uint32_t)k);
		}
	}

	light_slopes();
	if (!write_map(path))
	{
		fprintf(stderr, "potop_moon: cannot write '%s'\n", path);
		return 1;
	}
	printf("%s\n", path);
	return 0;
}
