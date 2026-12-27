// Old tires, a broken road: see rock_roadside.h

#include <math.h>
#include <string.h>

#include "rock_noise.h"
#include "rock_parts.h"
#include "rock_roadside.h"

#define TURN 6.2831853f
#define SHEET_TALL POLES_SHEET_TALL

static const float level_errors[PLANKS_LEVELS] = { 0.0f, 0.004f, 0.010f, 0.022f };

// A noise that meets itself where the sheet repeats (s), so many of its
// cells a meter
static float round_noise(float x, float s, float per_meter, uint32_t seed)
{
	float turn = TURN * s / SHEET_TALL, radius = SHEET_TALL / TURN * per_meter;

	return noise(x * per_meter, radius * cosf(turn), radius * sinf(turn), seed);
}

// Three of them, each twice as fine as the last and half as strong: clouds,
// no cells to be seen in them
static float clouds(float x, float s, float per_meter, uint32_t seed)
{
	return 0.62f * round_noise(x, s, per_meter, seed) + 0.36f * round_noise(x + 0.37f, s + 0.21f, 2.13f * per_meter, seed + 501u) + 0.20f * round_noise(x + 0.11f, s + 0.53f, 4.7f * per_meter, seed + 502u);
}

// Stones, or a crack's pieces: how far it is to the nearest of the places
// strewn one a cell (of its size), how much farther to the next, whose it
// is. It meets itself in s too
static float scattered(float x, float s, float size, uint32_t seed, float *farther, uint32_t *which)
{
	int tall = (int)(SHEET_TALL / size + 0.5f), column, row;
	float cell = SHEET_TALL / (float)tall, nearest = 1e9f, second = 1e9f;

	x /= cell;
	s /= cell;
	column = (int)floorf(x);
	row = (int)floorf(s);
	for (int j = -1; j <= 1; j++)
	{
		for (int i = -1; i <= 1; i++)
		{
			uint32_t id = hash((uint32_t)(column + i), (uint32_t)(((row + j) % tall + tall) % tall), seed, 11u);
			float away_x = (float)(column + i) + 0.08f + 0.84f * random_of(id, 1u) - x, away_s = (float)(row + j) + 0.08f + 0.84f * random_of(id, 2u) - s;
			float distance = sqrtf(away_x * away_x + away_s * away_s);

			if (distance < nearest)
			{
				second = nearest;
				nearest = distance;
				*which = id;
			}
			else if (distance < second)
			{
				second = distance;
			}
		}
	}
	*farther = (second - nearest) * cell;
	return nearest * cell;
}

// ---------------------------------------------------------------------------
// The tires' sheet: two kinds of rubber, from bead to bead over the tread,
// and the inside. Once round a tire is all its height

#define TIRES_METERS 1.28f
#define TIRE_WIDE 768.0f                   // a kind's strip (2048ths)
#define LINER_WIDE 512.0f
#define TIRE_MIDDLE 0.24f                  // the tread's middle, from the strip's left (meters)
#define TREAD_HALF 0.080f
#define WALL_END 0.198f                    // from the middle to where the wall turns in to the bead

// What is raised on the wall: letters of a few strokes each, in a box 4 wide, 6 tall
static float letter_distance(char letter, float x, float y)
{
	static const struct
	{
		char letter;
		int count;
		float strokes[5][4];
	} letters[] = {
		{ 'A', 3, { { 0, 0, 2, 6 }, { 2, 6, 4, 0 }, { 0.8f, 2.2f, 3.2f, 2.2f } } },
		{ 'D', 4, { { 0, 0, 0, 6 }, { 0, 6, 3.6f, 4.4f }, { 3.6f, 4.4f, 3.6f, 1.6f }, { 3.6f, 1.6f, 0, 0 } } },
		{ 'E', 4, { { 0, 0, 0, 6 }, { 0, 6, 3.6f, 6 }, { 0, 3, 3, 3 }, { 0, 0, 3.6f, 0 } } },
		{ 'I', 1, { { 2, 0, 2, 6 } } },
		{ 'L', 2, { { 0, 6, 0, 0 }, { 0, 0, 3.6f, 0 } } },
		{ 'R', 5, { { 0, 0, 0, 6 }, { 0, 6, 3.6f, 5 }, { 3.6f, 5, 3.6f, 3.6f }, { 3.6f, 3.6f, 0, 2.8f }, { 1.2f, 2.8f, 3.8f, 0 } } },
		{ 'S', 5, { { 3.8f, 6, 0, 5.4f }, { 0, 5.4f, 0, 3.4f }, { 0, 3.4f, 3.8f, 2.6f }, { 3.8f, 2.6f, 3.8f, 0.6f }, { 3.8f, 0.6f, 0, 0 } } },
		{ 'T', 2, { { 0, 6, 4, 6 }, { 2, 6, 2, 0 } } },
		{ 'U', 3, { { 0, 6, 0, 0.6f }, { 0, 0.6f, 3.8f, 0.6f }, { 3.8f, 0.6f, 3.8f, 6 } } },
		{ 'B', 5, { { 0, 0, 0, 6 }, { 0, 6, 3.4f, 4.6f }, { 3.4f, 4.6f, 0, 3.2f }, { 0, 3.2f, 3.8f, 1.6f }, { 3.8f, 1.6f, 0, 0 } } },
		{ '1', 2, { { 0.8f, 4.8f, 2.2f, 6 }, { 2.2f, 6, 2.2f, 0 } } },
		{ '5', 5, { { 3.6f, 6, 0.3f, 6 }, { 0.3f, 6, 0.1f, 3.4f }, { 0.1f, 3.4f, 3.6f, 3 }, { 3.6f, 3, 3.6f, 0.8f }, { 3.6f, 0.8f, 0, 0 } } },
		{ '6', 5, { { 3.4f, 6, 0.2f, 4 }, { 0.2f, 4, 0.2f, 0.3f }, { 0.2f, 0.3f, 3.6f, 0.3f }, { 3.6f, 0.3f, 3.6f, 3 }, { 3.6f, 3, 0.2f, 3 } } },
		{ '9', 5, { { 0.6f, 0, 3.8f, 2 }, { 3.8f, 2, 3.8f, 5.7f }, { 3.8f, 5.7f, 0.4f, 5.7f }, { 0.4f, 5.7f, 0.4f, 3 }, { 0.4f, 3, 3.8f, 3 } } },
		{ '/', 1, { { 0.4f, -0.4f, 3.4f, 6.4f } } },
	};
	float nearest = 1e9f;

	for (size_t k = 0; k < sizeof(letters) / sizeof(letters[0]); k++)
	{
		for (int i = 0; letters[k].letter == letter && i < letters[k].count; i++)
		{
			const float *stroke = letters[k].strokes[i];
			float way[2] = { stroke[2] - stroke[0], stroke[3] - stroke[1] }, from[2] = { x - stroke[0], y - stroke[1] };
			float along = clamped((from[0] * way[0] + from[1] * way[1]) / (way[0] * way[0] + way[1] * way[1]));

			nearest = fminf(nearest, hypotf(from[0] - along * way[0], from[1] - along * way[1]));
		}
	}
	return nearest;
}

// How much a line of text is there (0..1): at meters along it from its start, up it from its foot
static float lettering(const char *text, float along, float up, float tall)
{
	float unit_size = tall / 6.0f, x = along / unit_size - 0.8f, y = up / unit_size;

	if (y < -1.0f || y > 7.0f)
	{
		return 0.0f;
	}
	for (; *text != '\0'; text++)
	{
		// (narrow ones closer to those beside them)
		const bool narrow = *text == 'I' || *text == '1';
		const float wide = narrow ? 3.4f : 5.6f, in = x + (narrow ? 1.1f : 0.0f);

		if (x > -0.8f && x < wide - 0.8f)
		{
			return 1.0f - smooth_step(0.42f, 0.72f, letter_distance(*text, in, y));
		}
		x -= wide;
	}
	return 0.0f;
}

static texel_t tire_texel(int kind, float x, float s)
{
	static const float rubber[2][3] = { { 0.185f, 0.180f, 0.175f }, { 0.255f, 0.245f, 0.232f } }, gray[3] = { 0.375f, 0.360f, 0.335f }, dust[3] = { 0.440f, 0.390f, 0.320f }, dark[3] = { 0.055f, 0.052f, 0.050f };
	const uint32_t seed = 31000u + 100u * (uint32_t)kind;
	float off = x - TIRE_MIDDLE, away = fabsf(off), side = off < 0.0f ? -1.0f : 1.0f, turn = s / SHEET_TALL;
	float broad = clouds(x, s, 4.0f, seed), patches = clouds(x, s, 17.0f, seed + 1u), fine = round_noise(x, s, 160.0f, seed + 2u), grit = round_noise(x, s, 700.0f, seed + 3u);
	float deep = 0.0f, dusty, wall = smooth_step(0.090f, 0.100f, away);
	texel_t texel = { .rough = 0.90f };

	memcpy(texel.color, rubber[kind], sizeof(texel.color));
	if (away < 0.100f)
	{
		// The tread: what is cut into it (0: not .. 1: to its bottom)
		const float pitches = kind == 0 ? 62.0f : 44.0f, slope = kind == 0 ? 7.0f : 0.0f;
		float cut = 0.0f, wear = clamped(0.80f + 0.55f * broad), step = SHEET_TALL / pitches;
		int which;
		float at;

		if (kind == 0)
		{
			// (a road tire's: ribs along it, slots slanting out of the outer ones, thin cuts in the inner)
			at = turn * pitches + slope * away * (side > 0.0f ? 1.0f : 0.94f) + (side > 0.0f ? 0.5f : 0.0f);
			which = (int)floorf(at);
			at = (at - (float)which - 0.5f) * step;
			if (away > 0.062f)
			{
				cut = 1.0f - smooth_step(0.0020f, 0.0034f, fabsf(at));
			}
			else if (away > 0.030f)
			{
				cut = (1.0f - smooth_step(0.0012f, 0.0024f, fabsf(at))) * smooth_step(0.036f, 0.041f, away);
			}
			cut = fmaxf(cut, 0.85f * (1.0f - smooth_step(0.0004f, 0.0012f, fabsf(fabsf(at) - 0.25f * step))) * (away > 0.030f ? 1.0f : 0.8f) * (away < 0.020f || away > 0.032f ? 1.0f : 0.0f));
		}
		else
		{
			// (one for mud: big blocks, staggered)
			at = turn * pitches + (away < 0.030f ? 0.0f : 0.5f) + (side > 0.0f ? 0.25f : 0.0f) + 0.22f * sinf(away * 90.0f);
			which = (int)floorf(at);
			at = (at - (float)which - 0.5f) * step;
			cut = 1.0f - smooth_step(0.0058f, 0.0080f, fabsf(at));
			cut = fmaxf(cut, 0.8f * (1.0f - smooth_step(0.0005f, 0.0014f, fabsf(fabsf(at) - 0.0185f + 0.0022f * sinf(away * 700.0f)))));
		}
		cut *= 1.0f - smooth_step(0.090f, 0.099f, away);
		deep = fmaxf(deep, cut * (0.45f + 0.55f * wear));
		// (the grooves run round: rock_roadside's mesh has them near by, the picture their dark)
		for (int groove = 0; groove < 2; groove++)
		{
			deep = fmaxf(deep, 1.0f - smooth_step(0.0036f, 0.0050f, fabsf(away - (groove == 0 ? 0.025f : 0.057f))));
		}
		texel.height = -0.0042f * deep;
		mix(texel.color, gray, clamped((0.35f + 0.5f * patches) * (1.0f - deep)));
		texel.rough = 0.86f;
	}
	if (wall > 0.0f)
	{
		// The wall: rings, fine ribs, the letters, each side's the right way up from outside
		float letters = 0.0f, up = WALL_END - away, along = side < 0.0f ? s : SHEET_TALL - s, height = 0.0f, crack;
		float scale = TURN * 0.262f / SHEET_TALL;                  // (the wall's own meters round it, of the sheet's)

		for (int k = 0; k < 2; k++)
		{
			float start = 0.12f + 0.5f * SHEET_TALL * (float)k + 0.11f * (float)kind;

			letters = fmaxf(letters, lettering(kind == 0 ? "RADIAL" : "TERRA", (along - start) * scale, up - 0.050f, 0.024f));
			letters = fmaxf(letters, lettering(kind == 0 ? "195/65R15" : "185/65R15", (along - start - 0.62f) * scale, up - 0.052f, 0.015f));
			letters = fmaxf(letters, lettering("TUBELESS", (along - start - 0.33f) * scale, up - 0.026f, 0.0075f));
		}
		height += 0.0009f * letters;
		height += 0.0010f * (1.0f - smooth_step(0.0008f, 0.0018f, fabsf(up - 0.040f)));
		height += 0.0008f * (1.0f - smooth_step(0.0006f, 0.0014f, fabsf(up - 0.082f)));
		height += 0.0020f * (1.0f - smooth_step(0.0025f, 0.0045f, fabsf(up - 0.014f)));
		// (ribs across, under the shoulder)
		if (up > 0.086f && up < 0.100f)
		{
			height += 0.0008f * smooth_step(-0.2f, 0.2f, sinf(TURN * turn * 360.0f)) * smooth_step(0.086f, 0.088f, up);
		}
		// Cracked by the sun: thin, round it mostly, where it has been bent
		{
			float bent = clamped(0.55f + 0.9f * round_noise(x, s, 7.0f, seed + 5u));
			float round = fabsf(round_noise(x * 6.0f, s, 30.0f, seed + 6u)), across = fabsf(round_noise(x * 0.8f, s, 60.0f, seed + 7u));

			crack = fmaxf(1.0f - smooth_step(0.010f, 0.045f, round), 0.7f * (1.0f - smooth_step(0.006f, 0.030f, across))) * bent * (1.0f - letters);
			crack *= kind == 0 ? 0.65f : 1.0f;
		}
		texel.height = texel.height * (1.0f - wall) + (height - 0.0007f * crack) * wall;
		deep = fmaxf(deep * (1.0f - wall), 0.85f * crack * wall);
		mix(texel.color, gray, wall * clamped(0.28f + 0.45f * broad + 0.35f * patches + 0.25f * letters));
		texel.rough = 0.93f;
	}
	// The dust: in patches, thick in what is cut into it
	dusty = clamped((kind == 0 ? 0.12f : 0.24f) + 0.55f * broad + 0.40f * patches + 0.20f * fine);
	mix(texel.color, dark, 0.80f * deep);
	mix(texel.color, dust, clamped(0.62f * dusty + (away < 0.100f ? 0.55f * deep * clamped(0.5f + broad + 0.6f * patches) : 0.0f)));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + 0.09f * fine + 0.10f * grit;
	}
	texel.height += 0.00008f * grit;
	return texel;
}

static texel_t liner_texel(float x, float s)
{
	static const float black[3] = { 0.150f, 0.145f, 0.140f }, dust[3] = { 0.400f, 0.340f, 0.265f };
	texel_t texel = { .rough = 0.88f };
	float broad = clouds(x, s, 4.5f, 32001u), fine = round_noise(x, s, 120.0f, 32002u), grit = round_noise(x, s, 700.0f, 32003u);
	// (the mark of the bladder it was pressed on: lines aslant)
	float lines = fabsf(sinf(TURN * (s / SHEET_TALL * 90.0f + x * 28.0f)));

	memcpy(texel.color, black, sizeof(black));
	mix(texel.color, dust, clamped(0.30f + 0.65f * broad + 0.25f * fine));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + 0.10f * grit;
	}
	texel.height = 0.0004f * smooth_step(0.90f, 1.0f, lines) + 0.00006f * grit;
	return texel;
}

static texel_t tires_texel(const void *of, float across, float s)
{
	const float strip = TIRE_WIDE * TIRES_METERS / 2048.0f;

	(void)of;
	return across < strip ? tire_texel(0, across, s) : (across < 2.0f * strip ? tire_texel(1, across - strip, s) : liner_texel(across - 2.0f * strip, s));
}

// ---------------------------------------------------------------------------
// A tire's mesh

typedef struct
{
	uint32_t seed;
	float scale;
} tire_t;

// Lying on its side, its axis up: a little out of round, its walls uneven
static void tire_place(const tire_t *tire, float angle, float along, float radius, float out[3])
{
	float c = cosf(angle), s = sinf(angle);
	float bent = noise(c * 1.1f, s * 1.1f, 0.5f, tire->seed), sagging = noise(c * 1.6f, s * 1.6f, along > 0.0f ? 2.5f : 7.5f, tire->seed + 1u);

	radius *= 1.0f + 0.012f * bent;
	along *= 1.0f + 0.045f * sagging;
	out[0] = tire->scale * radius * c;
	out[1] = tire->scale * along;
	out[2] = tire->scale * radius * s;
}

// An outline (along the axis, radius) turned about y, its outside to the
// left of the way it goes; its places on the sheet run on from left (2048ths)
static void revolve(assembly_t *assembly, const tire_t *tire, const float (*outline)[2], int count, int around, float left, float shift)
{
	struct
	{
		float at[2], normal[2], tangent[2], place;
		bool on;                           // from the one before it
	} ring[96];
	uint32_t under[96], now[96];
	int rings = 0;
	float length = 0.0f;

	for (int i = 0; i < count; i++)
	{
		float before[2] = { 0.0f, 0.0f }, after[2] = { 0.0f, 0.0f }, step_before = 0.0f, step_after = 0.0f;

		if (i > 0)
		{
			before[0] = outline[i][0] - outline[i - 1][0];
			before[1] = outline[i][1] - outline[i - 1][1];
			step_before = hypotf(before[0], before[1]);
			before[0] /= step_before;
			before[1] /= step_before;
			// (down into a groove: no way across the sheet, the picture has it as wide as it is)
			length += fabsf(before[0]) < 0.02f && step_before < 0.0075f ? 0.0f : step_before;
		}
		if (i + 1 < count)
		{
			after[0] = outline[i + 1][0] - outline[i][0];
			after[1] = outline[i + 1][1] - outline[i][1];
			step_after = hypotf(after[0], after[1]);
			after[0] /= step_after;
			after[1] /= step_after;
		}
		{
			bool smooth = i == 0 || i + 1 == count || before[0] * after[0] + before[1] * after[1] > 0.55f;

			for (int piece = 0; piece < (smooth ? 1 : 2); piece++)
			{
				float way[2];

				if (smooth)
				{
					way[0] = before[0] + after[0];
					way[1] = before[1] + after[1];
				}
				else
				{
					memcpy(way, piece == 0 ? before : after, sizeof(way));
				}
				{
					float size = hypotf(way[0], way[1]);

					ring[rings].tangent[0] = way[0] / size;
					ring[rings].tangent[1] = way[1] / size;
				}
				ring[rings].normal[0] = -ring[rings].tangent[1];
				ring[rings].normal[1] = ring[rings].tangent[0];
				ring[rings].at[0] = outline[i][0];
				ring[rings].at[1] = outline[i][1];
				ring[rings].place = left + length * 2048.0f / TIRES_METERS;
				ring[rings].on = i > 0 && piece == 0;
				rings++;
			}
		}
	}
	for (int j = 0; j <= around; j++)
	{
		float turn = (float)j / (float)around, angle = TURN * (float)(j % around) / (float)around, c = cosf(angle), s = sinf(angle);

		for (int i = 0; i < rings; i++)
		{
			const float normal[3] = { ring[i].normal[1] * c, ring[i].normal[0], ring[i].normal[1] * s }, tangent[3] = { ring[i].tangent[1] * c, ring[i].tangent[0], ring[i].tangent[1] * s };
			float at[3];

			tire_place(tire, angle, ring[i].at[0], ring[i].at[1], at);
			now[i] = part_vertex(assembly, at, normal, tangent, ring[i].place, SHEET_TALL * (1.0f - turn + shift));
			if (j > 0 && ring[i].on)
			{
				add_quad(assembly->mesh, under[i - 1], under[i], now[i], now[i - 1]);
			}
		}
		memcpy(under, now, sizeof(under));
	}
}

// How low its crown is, so far from its middle
static float crown_at(float along)
{
	return 0.3195f - 1.1f * along * along;
}

// at: its middle; turned about y, then tilted
static void make_tire(assembly_t *assembly, const float at[6])
{
	static const float wall[10][2] = { { 0.062f, 0.1925f }, { 0.080f, 0.1905f }, { 0.088f, 0.2000f }, { 0.0935f, 0.2150f }, { 0.0980f, 0.2230f }, { 0.1020f, 0.2450f }, { 0.1040f, 0.2620f }, { 0.1020f, 0.2800f }, { 0.0965f, 0.2960f }, { 0.0890f, 0.3060f } };
	static const uint8_t kept[PLANKS_LEVELS][10] = { { 1, 1, 1, 1, 1, 1, 1, 1, 1, 1 }, { 1, 1, 1, 0, 1, 0, 1, 1, 0, 1 }, { 1, 0, 1, 0, 0, 1, 0, 0, 1, 0 }, { 0, 1, 0, 0, 0, 0, 1, 0, 0, 1 } };
	static const int arounds[PLANKS_LEVELS] = { 72, 44, 26, 14 };
	static const float inside[9][2] = { { 0.062f, 0.1925f }, { 0.068f, 0.2080f }, { 0.080f, 0.2300f }, { 0.0900f, 0.2600f }, { 0.0860f, 0.2850f }, { 0.0740f, 0.2980f }, { 0.0500f, 0.3040f }, { 0.0250f, 0.3060f }, { 0.0f, 0.3065f } };
	static const uint8_t inside_kept[PLANKS_LEVELS][9] = { { 1, 1, 1, 1, 1, 1, 1, 1, 1 }, { 1, 0, 1, 1, 1, 0, 1, 0, 1 }, { 1, 0, 0, 1, 0, 1, 0, 0, 1 }, { 1, 0, 0, 1, 0, 0, 1, 0, 0 } };
	tire_t tire = { hash(assembly->seed, assembly->drawn++, 8u, 1u), at[5] };
	const int level = assembly->level, kind = (int)(tire.seed >> 7) & 1;
	float origin[3], axes[3][3], outline[64][2], shift = random_of(tire.seed, 4u), skipped = 0.0f;
	int count = 0;

	memcpy(origin, assembly->origin, sizeof(origin));
	memcpy(axes, assembly->axes, sizeof(axes));
	part_stand(assembly, origin, at[0], at[1], at[2], at[3], at[4]);
	// From one bead over the tread to the other
	for (int k = 0; k < 10; k++)
	{
		if (kept[level][k] != 0)
		{
			outline[count][0] = -wall[k][0];
			outline[count++][1] = wall[k][1];
		}
	}
	if (level == 0)
	{
		static const float stops[9] = { -0.080f, -0.0610f, -0.0530f, -0.0290f, -0.0210f, 0.0210f, 0.0290f, 0.0530f, 0.0610f };

		for (int k = 0; k < 9; k++)
		{
			float high = crown_at(stops[k]), low = high - 0.0062f;
			bool down = k % 2 == 1, up = k > 0 && k % 2 == 0;

			outline[count][0] = stops[k];
			outline[count++][1] = up ? low : high;
			if (down || up)
			{
				outline[count][0] = stops[k];
				outline[count++][1] = up ? high : low;
			}
		}
		outline[count][0] = 0.080f;
		outline[count++][1] = crown_at(0.080f);
	}
	else
	{
		const int steps = level == 1 ? 4 : 2;

		for (int k = 0; k <= steps; k++)
		{
			outline[count][0] = 0.080f * (2.0f * (float)k / (float)steps - 1.0f);
			outline[count][1] = crown_at(outline[count][0]);
			count++;
		}
	}
	for (int k = 9; k >= 0; k--)
	{
		if (kept[level][k] != 0)
		{
			outline[count][0] = wall[k][0];
			outline[count++][1] = wall[k][1];
		}
	}
	// (the tread's middle where the sheet has it)
	for (int i = 1; i < count && outline[i][0] < 0.001f; i++)
	{
		float across = outline[i][0] - outline[i - 1][0], out = outline[i][1] - outline[i - 1][1];

		skipped += fabsf(across) < 0.0002f && fabsf(out) < 0.0075f ? 0.0f : hypotf(across, out) * (outline[i][0] > -0.001f ? 1.0f : 1.0f);
	}
	if (level == 0)
	{
		skipped += 0.021f;
	}
	revolve(assembly, &tire, (const float (*)[2])outline, count, arounds[level], TIRE_WIDE * (float)kind + (TIRE_MIDDLE - skipped) * 2048.0f / TIRES_METERS, shift);
	count = 0;
	for (int side = 1; side >= -1; side -= 2)
	{
		for (int i = 0; i < 9; i++)
		{
			int k = side > 0 ? i : 8 - i;

			if (inside_kept[level][k] != 0 && (side > 0 || k < 8))
			{
				outline[count][0] = inside[k][0] * (float)side;
				outline[count++][1] = inside[k][1];
			}
		}
	}
	revolve(assembly, &tire, (const float (*)[2])outline, count, arounds[level], 2.0f * TIRE_WIDE + 12.0f, shift);
	memcpy(assembly->origin, origin, sizeof(origin));
	memcpy(assembly->axes, axes, sizeof(axes));
}

// Where each lies on the ones under it: settled out of the game (each let
// down, or slid in leaning, till it touched)
static void make_tires(assembly_t *assembly, int count)
{
	static const float one[1][6] = { { 0.0f, 0.100f, 0.0f, 0.3f, 0.0f, 1.0f } };
	static const float three[3][6] = { { 0.0f, 0.100f, 0.0f, 0.3f, 0.0f, 1.0f }, { 0.055f, 0.306f, -0.040f, 1.9f, 0.020f, 0.97f }, { 0.226f, 0.305f, 0.368f, 0.55f, 1.10f, 1.0f } };
	static const float five[5][6] = { { -0.335f, 0.100f, 0.0f, 0.2f, 0.0f, 1.0f }, { 0.325f, 0.097f, 0.060f, 1.2f, 0.0f, 0.97f }, { -0.030f, 0.306f, -0.020f, 2.2f, 0.0f, 1.0f }, { -0.130f, 0.506f, 0.050f, 0.6f, 0.015f, 0.95f }, { 0.178f, 0.292f, 0.488f, 0.35f, 1.05f, 0.97f } };
	const float (*places)[6] = count == 1 ? one : (count == 3 ? three : five);

	for (int k = 0; k < count; k++)
	{
		// (a little into the ground, all of them: no light under one lying unevenly)
		const float at[6] = { places[k][0], places[k][1] - 0.007f, places[k][2], places[k][3], places[k][4], places[k][5] };

		make_tire(assembly, at);
	}
}

// ---------------------------------------------------------------------------
// The road's sheet: its top, a painted line near one side; its broken edge,
// from the top down; its underside

#define ROAD_METERS 2.56f
#define TOP_WIDE 1.70f                     // meters
#define EDGE_WIDE 0.24f
#define UNDER_WIDE 0.60f
#define LINE_AT 1.22f                      // the line's middle, from the top's left
#define LINE_HALF 0.060f
#define PLAIN_WIDE 1.13f                   // from the left, without the line
#define ASPHALT_DEEP 0.090f                // then what it was laid on

// Stones in what holds them together, one a cell of that size at most, none
// touching: how much one is here, its middle more than its rim
static float stones(float x, float s, float size, float share, uint32_t seed, float *tone, float *warm)
{
	float farther, nearest, radius;
	uint32_t which = 0;

	nearest = scattered(x, s, size, seed, &farther, &which);
	*tone = random_of(which, 5u);
	*warm = random_of(which, 6u);
	if (random_of(which, 7u) > share)
	{
		return 0.0f;
	}
	radius = size * (0.24f + 0.26f * random_of(which, 8u));
	// (no two alike, none round; cut off where the next one is)
	nearest *= 1.0f + 0.55f * round_noise(x, s, 1.1f / size, seed + 9u) + 0.25f * round_noise(x, s, 2.7f / size, seed + 10u);
	return (1.0f - smooth_step(0.66f * radius, radius, nearest)) * smooth_step(0.02f * size, 0.14f * size, farther);
}

static texel_t gravel_texel(float x, float s, uint32_t seed)
{
	static const float earth[3] = { 0.400f, 0.325f, 0.240f }, stone[3] = { 0.510f, 0.485f, 0.445f }, brown[3] = { 0.445f, 0.375f, 0.300f };
	texel_t texel = { .rough = 0.95f };
	float tone, warm, small_tone, small_warm, big = stones(x, s, 0.029f, 0.70f, seed, &tone, &warm), little = stones(x, s, 0.0125f, 0.8f, seed + 20u, &small_tone, &small_warm);
	float fine = round_noise(x, s, 260.0f, seed + 1u), lumps = clouds(x, s, 24.0f, seed + 2u), color[3];

	memcpy(texel.color, earth, sizeof(earth));
	memcpy(color, stone, sizeof(color));
	mix(color, brown, small_warm);
	mix(texel.color, color, 0.60f * little);
	memcpy(color, stone, sizeof(color));
	mix(color, brown, warm);
	for (int k = 0; k < 3; k++)
	{
		color[k] *= 0.78f + 0.40f * tone;
	}
	mix(texel.color, color, 0.90f * smooth_step(0.25f, 0.60f, big));
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= (1.0f + 0.12f * fine) * (0.84f + 0.16f * fmaxf(big, 0.8f * little) + 0.12f * lumps);
	}
	texel.height = 0.0048f * big + 0.0016f * little + 0.0026f * lumps + 0.0005f * fine;
	return texel;
}

static texel_t asphalt_texel(float x, float s, bool broken, uint32_t seed)
{
	static const float binder[3] = { 0.245f, 0.240f, 0.235f }, fresh[3] = { 0.205f, 0.198f, 0.190f }, dust[3] = { 0.430f, 0.370f, 0.290f }, stone[3] = { 0.440f, 0.430f, 0.410f }, brown[3] = { 0.430f, 0.375f, 0.315f };
	texel_t texel = { .rough = 0.90f };
	float tone, warm, small_tone, small_warm, big = stones(x, s, broken ? 0.0135f : 0.0120f, broken ? 0.66f : 0.80f, seed, &tone, &warm), little = stones(x, s, 0.0072f, 0.75f, seed + 20u, &small_tone, &small_warm);
	float fine = round_noise(x, s, 330.0f, seed + 1u), broad = clouds(x, s, 4.0f, seed + 2u), lumps = clouds(x, s, 30.0f, seed + 3u), color[3];

	memcpy(texel.color, broken ? fresh : binder, sizeof(texel.color));
	memcpy(color, stone, sizeof(color));
	mix(color, brown, 0.6f * small_warm);
	mix(texel.color, color, little * (broken ? 0.34f : 0.40f) * (0.5f + 0.5f * small_tone));
	memcpy(color, stone, sizeof(color));
	mix(color, brown, 0.8f * warm * warm);
	for (int k = 0; k < 3; k++)
	{
		color[k] *= 0.72f + 0.48f * tone;
	}
	mix(texel.color, color, smooth_step(0.2f, 0.6f, big) * (broken ? 0.58f : clamped(0.42f + 0.6f * broad)));
	if (broken)
	{
		// (dust on it: broken long ago)
		mix(texel.color, dust, clamped(0.22f + 0.5f * broad + 0.4f * lumps));
	}
	for (int k = 0; k < 3; k++)
	{
		texel.color[k] *= 1.0f + 0.13f * fine;
	}
	texel.height = (broken ? 0.0019f : 0.0008f) * big + (broken ? 0.0010f : 0.0005f) * little + (broken ? 0.0034f * lumps + 0.0004f * fine : 0.00025f * fine);
	return texel;
}

static texel_t top_texel(float x, float s)
{
	static const float dust[3] = { 0.500f, 0.430f, 0.335f }, paint[3] = { 0.745f, 0.725f, 0.665f }, dark[3] = { 0.085f, 0.080f, 0.075f };
	texel_t texel = asphalt_texel(x, s, false, 33000u);
	float wear = clouds(x, s, 26.0f, 33109u);
	float broad = clouds(x, s, 2.2f, 33101u), patches = clouds(x, s, 9.0f, 33102u), fine = round_noise(x, s, 60.0f, 33103u);
	float wander = 0.020f * round_noise(x, s, 9.0f, 33104u), wander_s = 0.020f * round_noise(x, s, 9.0f, 33105u), farther, crack;
	uint32_t which = 0;

	// The paint, worn off the stones that stand out, and in patches
	{
		float edge = fabsf(x - LINE_AT) + 0.003f * fine, there = 1.0f - smooth_step(LINE_HALF - 0.004f, LINE_HALF + 0.003f, edge);
		float left = smooth_step(-0.10f, 0.22f, 0.13f + broad * 0.45f + patches * 0.55f + 0.55f * wear + 0.25f * round_noise(x, s, 210.0f, 33110u) - 170.0f * (texel.height - 0.0005f));

		mix(texel.color, paint, 0.90f * there * left);
		texel.height += 0.0005f * there * left;
	}
	// Cracks, a net of them where it was the weakest
	scattered(x + wander, s + wander_s, 0.17f, 33106u, &farther, &which);
	crack = (1.0f - smooth_step(0.0015f, 0.0055f, farther)) * smooth_step(-0.15f, 0.20f, broad + 0.4f * patches);
	scattered(x + wander, s + wander_s, 0.064f, 33107u, &farther, &which);
	crack = fmaxf(crack, 0.75f * (1.0f - smooth_step(0.0008f, 0.0038f, farther)) * smooth_step(0.16f, 0.38f, broad + 0.35f * patches));
	texel.height -= 0.0052f * crack;
	mix(texel.color, dark, 0.80f * crack);
	// Sand blown over it, into its cracks
	mix(texel.color, dust, clamped(0.20f + 0.65f * clouds(x, s, 2.9f, 33108u) + 0.30f * patches + 0.22f * fine - 190.0f * (texel.height - 0.0005f)) * 0.75f * (1.0f - 0.45f * crack));
	return texel;
}

static texel_t road_texel(const void *of, float across, float s)
{
	(void)of;
	if (across < TOP_WIDE)
	{
		return top_texel(across, s);
	}
	across -= TOP_WIDE;
	if (across < EDGE_WIDE)
	{
		float border = ASPHALT_DEEP + 0.012f * round_noise(0.5f, s, 9.0f, 33201u) + 0.006f * round_noise(across, s, 45.0f, 33202u);

		return blended(asphalt_texel(across, s, true, 33300u), gravel_texel(across, s, 33400u), smooth_step(border - 0.004f, border + 0.004f, across));
	}
	return gravel_texel(across, s, 33500u);
}

// ---------------------------------------------------------------------------
// Its pieces

#define SLAB_MOST_CORNERS 32
#define SLAB_MOST_AROUND 128
#define STRETCH_PIECES 17

typedef struct
{
	uint32_t seed;
	int corners;
	float outline[SLAB_MOST_CORNERS][2];   // x, z, in order round it; convex, its middle inside
	float middle[2];
	float thick;
	float high;                            // its top, at its middle
	float slope[2];                        // a meter along x, z
	float ragged;                          // how far its edge strays (1: a big slab's)
	float gap;                             // how wide the cracks round it are (1: a stretch's)
	uint32_t cracks;                       // whose edges are bent the same way: those of one road fit each other still
	float slants;                          // how far its sides are from upright (0..1)
	float place, along;                    // of its middle on the sheet (meters)
	bool flipped;                          // half a turn on it
	bool lined;                            // the painted line runs over it: its place on the sheet is given
	bool way;                              // a way's: its cracks go on into the next one
} slab_t;

// Its edge that way: how far from its middle
static float slab_reach(const slab_t *slab, float angle)
{
	float way[2] = { cosf(angle), sinf(angle) }, nearest = 1e9f, at[2];

	for (int i = 0; i < slab->corners; i++)
	{
		const float *a = slab->outline[i], *b = slab->outline[(i + 1) % slab->corners];
		float side[2] = { b[0] - a[0], b[1] - a[1] }, from[2] = { a[0] - slab->middle[0], a[1] - slab->middle[1] };
		float bottom = way[0] * side[1] - way[1] * side[0], reach;

		if (fabsf(bottom) < 1e-7f)
		{
			continue;
		}
		reach = (from[0] * side[1] - from[1] * side[0]) / bottom;
		nearest = reach > 0.0f && reach < nearest ? reach : nearest;
	}
	at[0] = way[0] * nearest;
	at[1] = way[1] * nearest;
	// (inward alone: it must not reach into the piece beside it)
	nearest -= slab->gap * slab->ragged * (0.009f * (0.8f + noise(at[0] * 9.0f, at[1] * 9.0f, 0.5f, slab->seed)) + 0.006f * (0.8f + noise(at[0] * 60.0f, at[1] * 60.0f, 0.5f, slab->seed + 2u)));
	return fmaxf(nearest, 0.02f);
}

// Where a place of the straight cut outline is once the cracks wander
static void bend_crack(const slab_t *slab, float *x, float *z)
{
	const float scales[3] = { 2.4f, 7.5f, 22.0f }, sizes[3] = { 0.085f, 0.036f, 0.013f }, was[2] = { *x, *z };

	if (slab->way)
	{
		// (the same again every WAY_METERS: the next piece's go on from it)
		float turn = TURN * was[1] / WAY_METERS, c = cosf(turn) * WAY_METERS / TURN, s = sinf(turn) * WAY_METERS / TURN;

		for (int k = 0; k < 3; k++)
		{
			*x += slab->ragged * sizes[k] * noise(was[0] * scales[k], c * scales[k], s * scales[k], slab->cracks + 2u * (uint32_t)k);
			*z += slab->ragged * sizes[k] * noise(was[0] * scales[k], c * scales[k], s * scales[k], slab->cracks + 2u * (uint32_t)k + 1u);
		}
		return;
	}

	for (int k = 0; k < 3; k++)
	{
		*x += slab->ragged * sizes[k] * noise(was[0] * scales[k], was[1] * scales[k], 0.5f, slab->cracks + 2u * (uint32_t)k);
		*z += slab->ragged * sizes[k] * noise(was[0] * scales[k], was[1] * scales[k], 0.5f, slab->cracks + 2u * (uint32_t)k + 1u);
	}
}

// Rows of places, each once round: their normals from those about them
static void grid_normal(const float (*places)[3], int rows, int around, int row, int column, float way, float out[3])
{
	int over = row + 1 < rows ? row + 1 : row, under = row > 0 ? row - 1 : row;
	const float *a = places[row * around + (column + 1) % around], *b = places[row * around + (column + around - 1) % around], *c = places[over * around + column], *d = places[under * around + column];
	const float round[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] }, on[3] = { c[0] - d[0], c[1] - d[1], c[2] - d[2] };

	cross(on, round, out);
	unit(out);
	for (int k = 0; k < 3; k++)
	{
		out[k] *= way;
	}
}

// Where its middle's x is on the sheet's top, and how many meters of the
// sheet to one of its own: less than one where it is wider than there is
// room for it (past the sheet's side the last texels were drawn out into
// stripes). The same for every level
static float slab_on_sheet(const slab_t *slab, float *place)
{
	const float left = 0.008f, right = TOP_WIDE - 0.010f, plain_right = LINE_AT - LINE_HALF - 0.012f;
	float sign = slab->flipped ? -1.0f : 1.0f, least = 0.0f, most = 0.0f, scale = 1.0f;

	for (int i = 0; i < SLAB_MOST_AROUND; i++)
	{
		float angle = TURN * (float)i / (float)SLAB_MOST_AROUND, reach = slab_reach(slab, angle);
		float x = slab->middle[0] + cosf(angle) * reach, z = slab->middle[1] + sinf(angle) * reach;

		bend_crack(slab, &x, &z);
		x = sign * (x - slab->middle[0]);
		least = fminf(least, x);
		most = fmaxf(most, x);
	}
	if (slab->lined)
	{
		// (drawn together about the line)
		float line = LINE_AT - slab->place;

		scale = fminf(scale, (right - LINE_AT) / fmaxf(most - line, 1e-3f));
		scale = fminf(scale, (LINE_AT - left) / fmaxf(line - least, 1e-3f));
		*place = LINE_AT - scale * line;
		return scale;
	}
	scale = fminf(scale, (plain_right - left) / (most - least));
	*place = fminf(fmaxf(slab->place, left - scale * least), plain_right - scale * most);
	return scale;
}

static void make_slab(assembly_t *assembly, const slab_t *slab)
{
	static const float shares[PLANKS_LEVELS] = { 1.0f, 0.5f, 0.32f, 0.22f };
	static const float insets[PLANKS_LEVELS][6] = { { 1.0f, 0.62f, 0.30f, 0.060f, 0.014f, 0.0f }, { 1.0f, 0.55f, 0.022f, 0.0f }, { 1.0f, 0.030f, 0.0f }, { 1.0f, 0.0f } };
	static const int top_rows[PLANKS_LEVELS] = { 6, 4, 3, 2 }, wall_rows[PLANKS_LEVELS] = { 7, 4, 3, 2 };
	static float places[8 * SLAB_MOST_AROUND][3];
	const int level = assembly->level, tops = top_rows[level], walls = wall_rows[level];
	uint32_t under[SLAB_MOST_AROUND + 1] = { 0 }, now[SLAB_MOST_AROUND + 1];
	float reaches[SLAB_MOST_AROUND], round = 0.0f, widest = 0.0f, sign = slab->flipped ? -1.0f : 1.0f, start, sheet_place, sheet_scale = slab_on_sheet(slab, &sheet_place);
	int around;

	for (int i = 0; i < 32; i++)
	{
		float reach = slab_reach(slab, TURN * (float)i / 32.0f);

		round += TURN * reach / 32.0f;
		widest = fmaxf(widest, reach);
	}
	// (a corner of its edge every 3 cm and a half)
	around = (int)(round / 0.035f * shares[level]);
	around = around < 7 ? 7 : (around > SLAB_MOST_AROUND ? SLAB_MOST_AROUND : around);
	for (int i = 0; i < around; i++)
	{
		reaches[i] = slab_reach(slab, TURN * (float)i / (float)around);
	}
	// Its top: from its middle out, crumbled at its rim
	for (int j = 0; j < tops; j++)
	{
		for (int i = 0; i < around; i++)
		{
			float angle = TURN * (float)i / (float)around, c = cosf(angle), s = sinf(angle), inset = insets[level][j], reach = inset >= 1.0f ? 0.0f : (inset > 0.1f ? reaches[i] * (1.0f - inset) : fmaxf(reaches[i] - inset * fminf(widest / 0.4f, 1.0f), 0.5f * reaches[i]));
			float *at = places[j * around + i], x = slab->middle[0] + c * reach, z = slab->middle[1] + s * reach, bent[2] = { x, z }, share = 1.0f - fminf(inset, 1.0f);

			// (its rim bent whole, less and less toward its middle)
			bend_crack(slab, &bent[0], &bent[1]);
			share = inset > 0.1f ? share * share : 1.0f;
			at[0] = x + share * (bent[0] - x);
			at[2] = z + share * (bent[1] - z);
			x = at[0] - slab->middle[0];
			z = at[2] - slab->middle[1];
			at[1] = slab->high + slab->slope[0] * x + slab->slope[1] * z + 0.007f * noise(at[0] * 3.1f, at[2] * 3.1f, 0.5f, slab->seed + 3u);
			if (j == tops - 1)
			{
				at[1] -= (0.0065f + 0.0065f * noise(at[0] * 26.0f, at[2] * 26.0f, 0.5f, slab->seed + 4u)) * fminf(slab->thick / 0.10f, 1.0f);
			}
		}
	}
	for (int j = 0; j < tops; j++)
	{
		for (int i = 0; i <= around; i++)
		{
			const float *at = places[j * around + i % around], tangent[3] = { sign, 0.0f, 0.0f };
			float normal[3] = { -slab->slope[0], 1.0f, -slab->slope[1] }, place, x = at[0] - slab->middle[0];

			if (j > 0)
			{
				grid_normal((const float (*)[3])places, tops, around, j, i % around, 1.0f, normal);
				if (normal[1] < 0.0f)
				{
					for (int k = 0; k < 3; k++)
					{
						normal[k] = -normal[k];
					}
				}
			}
			unit(normal);
			place = fminf(fmaxf(sheet_place + sheet_scale * sign * x, 0.004f), TOP_WIDE - 0.006f);
			now[i] = part_vertex(assembly, at, normal, tangent, place * 2048.0f / ROAD_METERS, slab->along + sheet_scale * sign * (at[2] - slab->middle[1]));
		}
		for (int i = 0; j > 0 && i < around; i++)
		{
			if (j == 1)
			{
				add_triangle(assembly->mesh, under[i], now[i], now[i + 1]);
			}
			else
			{
				add_quad(assembly->mesh, under[i], under[i + 1], now[i + 1], now[i]);
			}
		}
		memcpy(under, now, sizeof(under));
	}
	// Its broken edge, down: what it was laid on has fallen from under it
	{
		static float rim[SLAB_MOST_AROUND][3];

		memcpy(rim, places[(tops - 1) * around], (size_t)around * sizeof(rim[0]));
		for (int j = 0; j < walls; j++)
		{
			for (int i = 0; i < around; i++)
			{
				float angle = TURN * (float)i / (float)around, c = cosf(angle), s = sinf(angle), deep = slab->thick * (float)j / (float)(walls - 1);
				float *at = places[j * around + i], back = 0.0f, fits = fminf(widest / 0.35f, 1.0f);

				if (j > 0)
				{
					back = 0.010f * noise(rim[i][0] * 24.0f, rim[i][2] * 24.0f, deep * 30.0f, slab->seed + 5u) + 0.004f;
					back += (0.030f + 0.022f * noise(rim[i][0] * 9.0f, rim[i][2] * 9.0f, 0.5f, slab->seed + 6u)) * smooth_step(ASPHALT_DEEP - 0.01f, ASPHALT_DEEP + 0.045f, deep);
				}
				// (broken aslant: here under its rim, there out past it)
				back += slab->slants * deep * (0.12f + 0.62f * cosf(angle - TURN * random_of(slab->seed, 10u)) + 0.22f * noise(c * 1.5f, s * 1.5f, 0.5f, slab->seed + 8u)) / fmaxf(fits, 0.05f);
				at[0] = rim[i][0] - c * back * fits;
				at[1] = rim[i][1] - deep;
				at[2] = rim[i][2] - s * back * fits;
			}
		}
	}
	start = SHEET_TALL * random_of(slab->seed, 7u);
	for (int j = 0; j < walls; j++)
	{
		float s = start;

		for (int i = 0; i <= around; i++)
		{
			const float *at = places[j * around + i % around], tangent[3] = { 0.0f, -1.0f, 0.0f };
			float normal[3], deep = slab->thick * (float)j / (float)(walls - 1), angle = TURN * (float)i / (float)around;

			grid_normal((const float (*)[3])places, walls, around, j, i % around, 1.0f, normal);
			if (normal[0] * cosf(angle) + normal[2] * sinf(angle) < 0.0f)
			{
				for (int k = 0; k < 3; k++)
				{
					normal[k] = -normal[k];
				}
			}
			now[i] = part_vertex(assembly, at, normal, tangent, (TOP_WIDE + 0.006f + fminf(deep, EDGE_WIDE - 0.014f)) * 2048.0f / ROAD_METERS, s);
			if (i < around)
			{
				const float *next = places[(i + 1) % around], *here = places[i];

				s += hypotf(next[0] - here[0], next[2] - here[2]);
			}
		}
		for (int i = 0; j > 0 && i < around; i++)
		{
			add_quad(assembly->mesh, under[i], under[i + 1], now[i + 1], now[i]);
		}
		memcpy(under, now, sizeof(under));
	}
	// Its underside
	{
		const float down[3] = { 0.0f, -1.0f, 0.0f }, tangent[3] = { 1.0f, 0.0f, 0.0f }, fit = fminf((0.5f * UNDER_WIDE - 0.01f) / widest, 1.0f);
		float middle[3] = { slab->middle[0], slab->high - slab->thick, slab->middle[1] };
		uint32_t heart = part_vertex(assembly, middle, down, tangent, (TOP_WIDE + EDGE_WIDE + 0.5f * UNDER_WIDE) * 2048.0f / ROAD_METERS, start);

		for (int i = 0; i <= around; i++)
		{
			const float *at = places[(walls - 1) * around + i % around];

			now[i] = part_vertex(assembly, at, down, tangent, (TOP_WIDE + EDGE_WIDE + 0.5f * UNDER_WIDE + fit * (at[0] - middle[0])) * 2048.0f / ROAD_METERS, start - fit * (at[2] - middle[2]));
			if (i > 0)
			{
				add_triangle(assembly->mesh, heart, now[i - 1], now[i]);
			}
		}
	}
}

// A piece of no one shape: some corners round it, so wide each way
static void slab_shape(slab_t *slab, uint32_t seed, float half_x, float half_z, int corners)
{
	memset(slab, 0, sizeof(*slab));
	slab->seed = seed;
	slab->corners = corners;
	for (int i = 0; i < corners; i++)
	{
		// (on one ellipse, wherever round it: convex, no two sides alike)
		float angle = TURN * ((float)i + 0.44f * random_signed(seed, 20u + (uint32_t)i)) / (float)corners + TURN * random_of(seed, 19u), far = 1.0f;

		slab->outline[i][0] = half_x * far * cosf(angle);
		slab->outline[i][1] = half_z * far * sinf(angle);
	}
	slab->ragged = fminf(fminf(half_x, half_z) / 0.45f, 1.0f);
	slab->gap = 1.0f;
	slab->cracks = seed + 11u;
	slab->slants = 0.35f;
	slab->thick = 0.17f;
	slab->flipped = random_of(seed, 8u) > 0.5f;
	slab->place = 0.5f * PLAIN_WIDE;
	slab->along = SHEET_TALL * random_of(seed, 9u);
}

static uint32_t next_seed(assembly_t *assembly)
{
	return hash(assembly->seed, assembly->drawn++, 9u, 2u);
}

// A piece lying where it fell: its middle, how it is turned and tilted
static void lay_slab(assembly_t *assembly, const slab_t *slab, float x, float y, float z, float turned, float tilted)
{
	float origin[3], axes[3][3];

	memcpy(origin, assembly->origin, sizeof(origin));
	memcpy(axes, assembly->axes, sizeof(axes));
	part_stand(assembly, origin, x, y, z, turned, tilted);
	make_slab(assembly, slab);
	memcpy(assembly->origin, origin, sizeof(origin));
	memcpy(assembly->axes, axes, sizeof(axes));
}

static void chunk(assembly_t *assembly, float x, float z, float half, float over, float tilt_most)
{
	slab_t slab;
	uint32_t seed = next_seed(assembly);

	slab_shape(&slab, seed, half, half * (0.55f + 0.33f * random_of(seed, 1u)), 4 + (int)(2.6f * random_of(seed, 2u)));
	slab.thick = fminf(0.045f + 0.35f * half * (0.6f + 0.8f * random_of(seed, 3u)), 0.115f);
	slab.high = 0.5f * slab.thick;
	slab.ragged = fminf(half / 0.26f, 1.0f);
	slab.slants = 0.85f;
	lay_slab(assembly, &slab, x, over + 0.40f * slab.thick, z, TURN * random_of(seed, 4u), tilt_most * random_signed(seed, 5u) + (random_of(seed, 6u) < 0.2f ? 0.5f * TURN : 0.0f));
}

static void make_road_slab(assembly_t *assembly, bool line)
{
	slab_t slab;

	slab_shape(&slab, next_seed(assembly), line ? 0.46f : 0.56f, line ? 0.86f : 0.74f, 7);
	if (line)
	{
		// (more of it to the line's one side than to the other: as the sheet has it)
		slab.lined = true;
		slab.flipped = false;
		slab.place = LINE_AT - 0.10f;
	}
	lay_slab(assembly, &slab, 0.0f, 0.095f, 0.0f, 0.0f, -0.085f);
	if (assembly->level < 3)
	{
		chunk(assembly, 0.74f, 0.45f, 0.095f, 0.0f, 0.25f);
		chunk(assembly, 0.66f, 0.70f, 0.060f, 0.0f, 0.30f);
		chunk(assembly, -0.72f, -0.38f, 0.075f, 0.0f, 0.25f);
	}
}

// Two of them pushed up against each other, by a root or the frost, one broken
static void make_heaved(assembly_t *assembly)
{
	slab_t slab;

	slab_shape(&slab, next_seed(assembly), 0.62f, 0.55f, 6);
	lay_slab(assembly, &slab, -0.04f, 0.155f, 0.50f, 0.05f, 0.40f);
	slab_shape(&slab, next_seed(assembly), 0.60f, 0.58f, 7);
	lay_slab(assembly, &slab, 0.05f, 0.110f, -0.47f, -0.08f, -0.27f);
	slab_shape(&slab, next_seed(assembly), 0.36f, 0.29f, 5);
	lay_slab(assembly, &slab, 0.88f, 0.060f, 0.10f, 0.7f, 0.14f);
	chunk(assembly, -0.74f, 0.02f, 0.150f, 0.01f, 0.35f);
	chunk(assembly, -0.86f, 0.32f, 0.085f, 0.0f, 0.30f);
	chunk(assembly, 0.62f, -0.30f, 0.100f, 0.0f, 0.30f);
	if (assembly->level < 3)
	{
		chunk(assembly, -0.64f, -0.26f, 0.070f, 0.0f, 0.30f);
		chunk(assembly, 0.98f, 0.52f, 0.065f, 0.0f, 0.30f);
		chunk(assembly, 0.26f, 1.05f, 0.055f, 0.0f, 0.30f);
	}
}

static void make_chunks(assembly_t *assembly)
{
	// (big ones about the middle, some on them, small ones farther out)
	static const float places[17][5] = {
		{ -0.20f, 0.05f, 0.270f, 0.000f, 0.12f }, { 0.31f, -0.10f, 0.230f, 0.000f, 0.15f }, { 0.08f, 0.40f, 0.200f, 0.000f, 0.15f }, { 0.05f, -0.42f, 0.190f, 0.000f, 0.15f },
		{ 0.05f, 0.06f, 0.200f, 0.105f, 0.30f }, { -0.36f, -0.24f, 0.145f, 0.040f, 0.45f }, { -0.18f, 0.36f, 0.120f, 0.055f, 0.50f }, { 0.10f, -0.14f, 0.120f, 0.190f, 0.35f },
		{ -0.58f, 0.24f, 0.130f, 0.000f, 0.20f }, { 0.62f, 0.22f, 0.115f, 0.000f, 0.20f }, { 0.43f, -0.50f, 0.100f, 0.000f, 0.25f }, { -0.42f, -0.60f, 0.080f, 0.000f, 0.30f },
		{ 0.40f, 0.62f, 0.075f, 0.000f, 0.30f }, { -0.80f, -0.08f, 0.060f, 0.000f, 0.30f }, { 0.84f, -0.22f, 0.055f, 0.000f, 0.30f }, { -0.22f, 0.76f, 0.060f, 0.000f, 0.30f }, { 0.12f, -0.82f, 0.050f, 0.000f, 0.30f } };

	for (int k = 0; k < (assembly->level < 3 ? 17 : 11); k++)
	{
		chunk(assembly, places[k][0], places[k][1], places[k][2], places[k][3], places[k][4]);
	}
}

// What is left of an outline on a line's one side (its normal, how far out)
static int cut_outline(float (*outline)[2], int count, const float normal[2], float far)
{
	float kept[SLAB_MOST_CORNERS + 2][2];
	int made = 0;

	for (int i = 0; i < count; i++)
	{
		const float *a = outline[i], *b = outline[(i + 1) % count];
		float over_a = a[0] * normal[0] + a[1] * normal[1] - far, over_b = b[0] * normal[0] + b[1] * normal[1] - far;

		if (over_a <= 0.0f && made < SLAB_MOST_CORNERS)
		{
			kept[made][0] = a[0];
			kept[made++][1] = a[1];
		}
		if ((over_a < 0.0f) != (over_b < 0.0f) && made < SLAB_MOST_CORNERS)
		{
			float t = over_a / (over_a - over_b);

			kept[made][0] = a[0] + t * (b[0] - a[0]);
			kept[made++][1] = a[1] + t * (b[1] - a[1]);
		}
	}
	memcpy(outline, kept, (size_t)made * sizeof(kept[0]));
	return made;
}

// Some meters of it as it lies, cracked through, its pieces no longer level
static void make_stretch(assembly_t *assembly, bool line)
{
	// (four along the line, big ones about them, small ones where it gave way the most)
	static const float sites[STRETCH_PIECES][2] = { { -0.10f, -1.38f }, { -0.06f, -0.36f }, { -0.14f, 0.34f }, { -0.08f, 1.38f }, { 0.92f, -1.05f }, { 0.80f, -0.22f }, { 1.05f, 0.95f }, { -1.10f, -1.02f }, { -1.02f, 0.62f }, { 1.50f, 0.05f }, { -1.55f, -0.25f }, { 0.62f, 0.30f }, { 0.70f, 0.62f }, { 0.48f, 0.86f }, { -0.86f, -0.18f }, { -0.72f, 1.40f }, { 0.95f, 0.36f } };
	float places[STRETCH_PIECES][2], border[14][2];
	uint32_t seed = next_seed(assembly);

	for (int k = 0; k < STRETCH_PIECES; k++)
	{
		float stray = k < 4 ? 0.04f : 0.09f;

		places[k][0] = sites[k][0] + stray * random_signed(seed, 60u + (uint32_t)k);
		places[k][1] = sites[k][1] + 0.08f * random_signed(seed, 80u + (uint32_t)k);
	}
	for (int i = 0; i < 14; i++)
	{
		float angle = TURN * (float)i / 14.0f, far = 1.0f + 0.20f * random_signed(seed, 100u + (uint32_t)i);

		border[i][0] = 1.62f * far * cosf(angle);
		border[i][1] = 1.86f * far * sinf(angle);
	}
	for (int k = 0; k < STRETCH_PIECES; k++)
	{
		slab_t slab;
		uint32_t own = hash(seed, (uint32_t)k, 3u, 3u);
		float outline[SLAB_MOST_CORNERS][2], middle[2] = { 0.0f, 0.0f }, away;
		int count = 14;

		memcpy(outline, border, sizeof(border));
		for (int other = 0; other < STRETCH_PIECES && count > 2; other++)
		{
			float way[2] = { places[other][0] - places[k][0], places[other][1] - places[k][1] }, size = hypotf(way[0], way[1]);

			if (other == k)
			{
				continue;
			}
			way[0] /= size;
			way[1] /= size;
			count = cut_outline(outline, count, way, 0.5f * (way[0] * (places[k][0] + places[other][0]) + way[1] * (places[k][1] + places[other][1])));
		}
		// (one of the small ones gone)
		if (count < 3 || k == 12)
		{
			continue;
		}
		for (int i = 0; i < count; i++)
		{
			middle[0] += outline[i][0] / (float)count;
			middle[1] += outline[i][1] / (float)count;
		}
		slab_shape(&slab, own, 0.4f, 0.4f, 6);
		slab.corners = count;
		memcpy(slab.outline, outline, sizeof(outline));
		memcpy(slab.middle, middle, sizeof(middle));
		slab.ragged = 1.0f;
		slab.cracks = seed;
		slab.slants = 0.10f;
		away = hypotf(middle[0], middle[1]);
		// (the outer ones sunk, leaning out)
		slab.high = 0.075f + 0.024f * random_signed(own, 30u) - (k > 10 && k < 17 && k != 15 ? 0.022f : 0.0f) - 0.030f * smooth_step(0.7f, 1.6f, away);
		slab.slope[0] = 0.040f * random_signed(own, 31u) - 0.030f * middle[0] / 1.6f;
		slab.slope[1] = 0.040f * random_signed(own, 32u) - 0.030f * middle[1] / 1.6f;
		if (line && k < 4)
		{
			// (one line through the four of them)
			// (the sheet has more on its one side: turned round where the piece has more on the other)
			float least = 0.0f, most = 0.0f;

			for (int i = 0; i < count; i++)
			{
				least = fminf(least, outline[i][0]);
				most = fmaxf(most, outline[i][0]);
			}
			slab.lined = true;
			slab.flipped = most > -least;
			slab.place = LINE_AT + (slab.flipped ? -1.0f : 1.0f) * middle[0];
			slab.along = 0.5f * SHEET_TALL + (slab.flipped ? -1.0f : 1.0f) * middle[1];
		}
		make_slab(assembly, &slab);
	}
	// (crumbs in the hole, and about it all)
	chunk(assembly, 0.66f, 0.60f, 0.105f, -0.03f, 0.25f);
	chunk(assembly, 0.80f, 0.68f, 0.070f, -0.03f, 0.35f);
	for (int k = 0; k < 7 && assembly->level < 3; k++)
	{
		float angle = TURN * ((float)k + 0.5f * part_any(assembly)) / 7.0f;

		chunk(assembly, 1.86f * cosf(angle), 2.06f * sinf(angle), 0.045f + 0.055f * part_chance(assembly), 0.0f, 0.3f);
	}
}

// ---------------------------------------------------------------------------
// A whole road's piece, from side to side

#define WAY_ENDS 10
#define WAY_INSIDE 10
#define WAY_MOST_SITES 64

typedef enum
{
	WAY_WHOLE,                             // cracked through, all of it there
	WAY_HOLED,                             // a hole on one side of the line
	WAY_WORN                               // one side of it gone to pieces
} way_look_t;

typedef struct
{
	float at[2];                           // x, z from its first end
	bool own;                              // not the piece's before it or after it
	bool gone;
	float sunk;
} way_site_t;

static void way_site(way_site_t *sites, int *count, float x, float z, bool own, bool gone, float sunk)
{
	if (*count < WAY_MOST_SITES)
	{
		sites[(*count)++] = (way_site_t){ { x, z }, own, gone, sunk };
	}
}

static void make_way(assembly_t *assembly, way_look_t look)
{
	// (about where two meet, z from there: the same for them all; then those between)
	static const float ends[WAY_ENDS][2] = { { -2.02f, -0.55f }, { -1.90f, 0.28f }, { -1.16f, -0.17f }, { -1.00f, 0.70f }, { -0.36f, -0.47f }, { 0.34f, 0.38f }, { 0.93f, -0.72f }, { 1.12f, 0.08f }, { 1.88f, -0.32f }, { 2.02f, 0.56f } };
	static const float inside[WAY_INSIDE][2] = { { -1.98f, 1.12f }, { -1.88f, 1.90f }, { -1.10f, 1.48f }, { -1.02f, 2.28f }, { -0.36f, 1.20f }, { 0.36f, 1.98f }, { 1.06f, 0.92f }, { 1.14f, 1.72f }, { 1.90f, 1.36f }, { 1.98f, 2.12f } };
	const uint32_t cracks = 7701u, seed = next_seed(assembly);
	const float hole[2] = { 1.08f, 1.55f };
	way_site_t sites[WAY_MOST_SITES];
	int count = 0;

	for (int k = 0; k < WAY_ENDS; k++)
	{
		way_site(sites, &count, ends[k][0], ends[k][1], ends[k][1] >= 0.0f, false, 0.0f);
		way_site(sites, &count, ends[k][0], ends[k][1] + WAY_METERS, ends[k][1] < 0.0f, false, 0.0f);
	}
	for (int k = 0; k < WAY_INSIDE; k++)
	{
		float stray = fabsf(inside[k][0]) < 0.7f ? 0.03f : 0.15f, x = inside[k][0] + stray * random_signed(seed, 10u + (uint32_t)k), z = inside[k][1] + 0.13f * random_signed(seed, 30u + (uint32_t)k);

		if (look == WAY_HOLED && hypotf(x - hole[0], z - hole[1]) < 0.55f)
		{
			continue;
		}
		if (look == WAY_WORN && x > 1.6f)
		{
			continue;
		}
		way_site(sites, &count, x, z, true, false, 0.0f);
	}
	if (look == WAY_HOLED)
	{
		// (small ones round it, sunk toward it; its middle empty)
		way_site(sites, &count, hole[0], hole[1], true, true, 0.0f);
		for (int k = 0; k < 7; k++)
		{
			float angle = TURN * ((float)k + 0.35f * random_signed(seed, 50u + (uint32_t)k)) / 7.0f, far = 0.44f + 0.07f * random_signed(seed, 60u + (uint32_t)k);

			way_site(sites, &count, hole[0] + far * cosf(angle), hole[1] + 1.15f * far * sinf(angle), true, k == 2, 0.026f);
		}
	}
	else if (look == WAY_WORN)
	{
		for (int k = 0; k < 15; k++)
		{
			float x = 1.66f + 0.30f * (float)(k % 3) + 0.10f * random_signed(seed, 50u + (uint32_t)k), z = 0.98f + 0.32f * (float)(k / 3) + 0.10f * random_signed(seed, 70u + (uint32_t)k);

			way_site(sites, &count, x, z, true, random_of(seed, 90u + (uint32_t)k) < 0.16f + 0.26f * (float)(k % 3), 0.012f + 0.014f * (float)(k % 3));
		}
	}
	for (int k = 0; k < count; k++)
	{
		const way_site_t *site = &sites[k];
		// (an end's own chances: the same in every piece, so that its edge and its neighbors' go together)
		uint32_t own = hash((uint32_t)(int)lroundf(site->at[0] * 100.0f), (uint32_t)(int)lroundf(site->at[1] * 100.0f), 5u, seed);
		float side = site->at[0] < 0.0f ? -1.0f : 1.0f, edge = WAY_HALF_WIDE + 0.14f * random_signed(own, 40u);
		float outline[SLAB_MOST_CORNERS][2] = { { -edge, -1.2f }, { edge, -1.2f }, { edge, WAY_METERS + 1.2f }, { -edge, WAY_METERS + 1.2f } }, middle[2] = { 0.0f, 0.0f }, least = 0.0f, most = 0.0f;
		slab_t slab;
		int corners = 4;

		if (!site->own || site->gone)
		{
			continue;
		}
		for (int other = 0; other < count && corners > 2; other++)
		{
			float way[2] = { sites[other].at[0] - site->at[0], sites[other].at[1] - site->at[1] }, size = hypotf(way[0], way[1]);

			if (other == k)
			{
				continue;
			}
			way[0] /= size;
			way[1] /= size;
			corners = cut_outline(outline, corners, way, 0.5f * (way[0] * (site->at[0] + sites[other].at[0]) + way[1] * (site->at[1] + sites[other].at[1])));
		}
		if (corners < 3)
		{
			continue;
		}
		// (its outer edge not one line)
		if (fabsf(site->at[0]) > 1.6f)
		{
			float slant = 0.35f * random_signed(own, 41u), normal[2] = { side * cosf(slant), sinf(slant) };

			corners = cut_outline(outline, corners, normal, normal[0] * side * (edge - 0.05f) + normal[1] * site->at[1]);
			if (corners < 3)
			{
				continue;
			}
		}
		for (int i = 0; i < corners; i++)
		{
			middle[0] += outline[i][0] / (float)corners;
			middle[1] += outline[i][1] / (float)corners;
		}
		slab_shape(&slab, own, 0.4f, 0.4f, 6);
		slab.corners = corners;
		memcpy(slab.outline, outline, sizeof(outline));
		memcpy(slab.middle, middle, sizeof(middle));
		slab.ragged = 1.0f;
		slab.gap = 0.30f + 0.55f * random_of(own, 42u);
		slab.cracks = cracks;
		slab.way = true;
		slab.slants = 0.05f;
		slab.high = 0.075f + 0.007f * random_signed(own, 30u) - site->sunk - 0.022f * smooth_step(1.5f, 2.3f, fabsf(middle[0]));
		slab.slope[0] = 0.014f * random_signed(own, 31u) - 0.020f * middle[0] / WAY_HALF_WIDE;
		slab.slope[1] = 0.014f * random_signed(own, 32u);
		if (site->sunk > 0.0f)
		{
			slab.slope[0] += 0.06f * random_signed(own, 33u);
			slab.slope[1] += 0.06f * random_signed(own, 34u);
		}
		for (int i = 0; i < corners; i++)
		{
			least = fminf(least, outline[i][0]);
			most = fmaxf(most, outline[i][0]);
		}
		if (fabsf(site->at[0]) < 0.7f)
		{
			// (the line, as in make_stretch: the picture goes on with the road)
			slab.lined = true;
			slab.flipped = most > -least;
			slab.place = LINE_AT + (slab.flipped ? -1.0f : 1.0f) * middle[0];
			slab.along = (slab.flipped ? -1.0f : 1.0f) * middle[1];
		}
		// (its middle the object's)
		slab.middle[1] -= 0.5f * WAY_METERS;
		for (int i = 0; i < corners; i++)
		{
			slab.outline[i][1] -= 0.5f * WAY_METERS;
		}
		make_slab(assembly, &slab);
	}
	if (look == WAY_HOLED)
	{
		for (int k = 0; k < 6; k++)
		{
			chunk(assembly, hole[0] + 0.30f * part_any(assembly), hole[1] - 0.5f * WAY_METERS + 0.34f * part_any(assembly), 0.035f + 0.055f * part_chance(assembly), -0.03f, 0.35f);
		}
	}
	else if (look == WAY_WORN)
	{
		for (int k = 0; k < 14; k++)
		{
			chunk(assembly, 1.75f + 0.80f * part_chance(assembly), 1.05f * part_any(assembly), 0.030f + 0.065f * part_chance(assembly), -0.01f, 0.35f);
		}
	}
}

// ---------------------------------------------------------------------------

bool litter_kind(const char *name, litter_kind_t *kind)
{
	static const char *const names[LITTER_KIND_COUNT] = { "tire", "tire_pile_3", "tire_pile_5", "road_slab", "road_slab_line", "road_slabs_heaved", "road_chunks", "road_stretch", "road_stretch_line", "road_way", "road_way_holed", "road_way_worn" };

	for (int k = 0; k < LITTER_KIND_COUNT; k++)
	{
		if (strcmp(name, names[k]) == 0)
		{
			*kind = (litter_kind_t)k;
			return true;
		}
	}
	return false;
}

bool litter_of_road(litter_kind_t kind)
{
	return kind >= LITTER_ROAD_SLAB;
}

static void make_litter(assembly_t *assembly, const rock_litter_t *litter)
{
	const float base[3] = { litter->at[0], 0.0f, litter->at[1] };

	part_stand(assembly, base, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
	switch (litter->kind)
	{
		case LITTER_TIRE: make_tires(assembly, 1); break;
		case LITTER_TIRE_PILE_3: make_tires(assembly, 3); break;
		case LITTER_TIRE_PILE_5: make_tires(assembly, 5); break;
		case LITTER_ROAD_SLAB: make_road_slab(assembly, false); break;
		case LITTER_ROAD_SLAB_LINE: make_road_slab(assembly, true); break;
		case LITTER_ROAD_SLABS_HEAVED: make_heaved(assembly); break;
		case LITTER_ROAD_CHUNKS: make_chunks(assembly); break;
		case LITTER_ROAD_STRETCH: make_stretch(assembly, false); break;
		case LITTER_ROAD_STRETCH_LINE: make_stretch(assembly, true); break;
		case LITTER_ROAD_WAY: make_way(assembly, WAY_WHOLE); break;
		case LITTER_ROAD_WAY_HOLED: make_way(assembly, WAY_HOLED); break;
		case LITTER_ROAD_WAY_WORN: make_way(assembly, WAY_WORN); break;
		default: break;
	}
}

bool roadside_grow(bool road, const rock_litter_t *litter, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS])
{
	const float wide = road ? ROAD_METERS : TIRES_METERS;

	if (!sheet_mesh_start(mesh, (size_t)count * 90000, wide))
	{
		return false;
	}
	if (!sheet_paint(NULL, road ? road_texel : tires_texel, wide, SHEET_TALL, size, 3, textures))
	{
		prop_mesh_free(mesh);
		return false;
	}
	for (int level = 0; level < PLANKS_LEVELS; level++)
	{
		size_t before = mesh->index_count;

		for (int i = 0; i < count; i++)
		{
			assembly_t assembly = { .mesh = mesh, .level = level, .seed = litter[i].seed };

			make_litter(&assembly, &litter[i]);
		}
		triangles[level] = sheet_mesh_level(mesh, level, before, level_errors[level]);
		errors[level] = level_errors[level];
	}
	return true;
}
