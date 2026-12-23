// One rough stone: see rock_boulder.h

#include <string.h>

#include "rock_boulder.h"
#include "rock_noise.h"

#define DEGREES 0.017453293f

void rock_boulder_defaults(rock_boulder_t *plan)
{
	memset(plan, 0, sizeof(*plan));
	plan->size[0] = plan->size[1] = plan->size[2] = 0.5f;
	plan->point = 0.1f;
	plan->knocked = 0.5f;
	plan->round = 0.05f;
	plan->rough = 1.0f;
	plan->pits = 0.4f;
	plan->cracks = 0;
	plan->seed = 1u;
}

static void unit(float v[3])
{
	float length = sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) + 1e-12f;

	for (int k = 0; k < 3; k++)
	{
		v[k] /= length;
	}
}

void boulder_create(boulder_t *boulder, const rock_boulder_t *plan)
{
	const float *size = plan->size;
	float yaw = plan->turn[0] * DEGREES, pitch = plan->turn[1] * DEGREES, roll = plan->turn[2] * DEGREES;

	memset(boulder, 0, sizeof(*boulder));
	boulder->plan = *plan;
	for (int f = 0; f < 3; f++)
	{
		float v[3] = { f == 0 ? 1.0f : 0.0f, f == 1 ? 1.0f : 0.0f, f == 2 ? 1.0f : 0.0f };
		float x = v[0] * cosf(roll) - v[1] * sinf(roll), y = v[0] * sinf(roll) + v[1] * cosf(roll);
		float z = y * sinf(pitch) + v[2] * cosf(pitch);

		y = y * cosf(pitch) - v[2] * sinf(pitch);
		boulder->axes[f][0] = x * cosf(yaw) + z * sinf(yaw);
		boulder->axes[f][1] = y;
		boulder->axes[f][2] = -x * sinf(yaw) + z * cosf(yaw);
	}
	boulder->reach = sqrtf(size[0] * size[0] + size[1] * size[1] + size[2] * size[2]) * (1.0f + 0.5f * fmaxf(fabsf(plan->peak[0]), fabsf(plan->peak[1]))) + 0.15f;
	for (int i = 0; i < BOULDER_PLANES; i++)
	{
		float *plane = boulder->planes[i];

		if (i < 6)
		{
			// Its six sides, none quite square to the next
			for (int k = 0; k < 3; k++)
			{
				plane[k] = 0.17f * random_signed(plan->seed, 100u + (uint32_t)(i * 3 + k));
			}
			plane[i / 2] = i % 2 == 0 ? 1.0f : -1.0f;
			unit(plane);
			plane[3] = size[i / 2] * (0.92f + 0.08f * random_of(plan->seed, 200u + (uint32_t)i));
		}
		else
		{
			// Corners and edges knocked off: spread round about, the angles by
			// its shape (a tall one's are steep)
			float up = 1.0f - 2.0f * ((float)(i - 6) + 0.5f) / (float)(BOULDER_PLANES - 6) + 0.12f * random_signed(plan->seed, 300u + (uint32_t)i);
			float turn = 2.399963f * (float)i + 6.2831853f * random_of(plan->seed, 1u) + 0.7f * random_signed(plan->seed, 330u + (uint32_t)i);
			float flat = sqrtf(fmaxf(1.0f - up * up, 0.0f));
			float box, ball;

			plane[0] = flat * cosf(turn) / size[0];
			plane[1] = up / size[1];
			plane[2] = flat * sinf(turn) / size[2];
			unit(plane);
			box = fabsf(plane[0]) * size[0] + fabsf(plane[1]) * size[1] + fabsf(plane[2]) * size[2];
			ball = sqrtf(plane[0] * plane[0] * size[0] * size[0] + plane[1] * plane[1] * size[1] * size[1] + plane[2] * plane[2] * size[2] * size[2]);
			plane[3] = box + (ball - box) * plan->knocked * (0.35f + 1.35f * random_of(plan->seed, 360u + (uint32_t)i));
		}
	}
	for (int c = 0; c < plan->cracks && c < BOULDER_MAX_CRACKS; c++)
	{
		float *crack = boulder->cracks[c];
		// (along it, more or less: the way it stands or lies)
		float turn = 6.2831853f * random_of(plan->seed, 400u + (uint32_t)c);
		int longest = size[0] > size[1] ? (size[0] > size[2] ? 0 : 2) : (size[1] > size[2] ? 1 : 2);

		crack[longest] = 0.30f * random_signed(plan->seed, 410u + (uint32_t)c);
		crack[(longest + 1) % 3] = cosf(turn);
		crack[(longest + 2) % 3] = sinf(turn);
		unit(crack);
		crack[3] = 0.4f * random_signed(plan->seed, 420u + (uint32_t)c) * (fabsf(crack[0]) * size[0] + fabsf(crack[1]) * size[1] + fabsf(crack[2]) * size[2]);
	}
}

// Its hollows: scattered by cells, some deep, in patches of them
static float pitted(const float q[3], float cells, uint32_t seed, float share)
{
	float x = q[0] * cells, y = q[1] * cells, z = q[2] * cells;
	int cell[3] = { (int)floorf(x), (int)floorf(y), (int)floorf(z) };
	float most = 0.0f;

	for (int n = 0; n < 27; n++)
	{
		int i = cell[0] + n % 3 - 1, j = cell[1] + n / 3 % 3 - 1, k = cell[2] + n / 9 - 1;
		uint32_t which = hash((uint32_t)i, (uint32_t)j, (uint32_t)k, seed);
		float off[3];
		float wide, far;

		if (random_of(which, 1u) > share)
		{
			continue;
		}
		off[0] = x - ((float)i + random_of(which, 2u));
		off[1] = (y - ((float)j + random_of(which, 3u))) * 0.75f;
		off[2] = z - ((float)k + random_of(which, 4u));
		wide = 0.16f + 0.34f * random_of(which, 5u) * random_of(which, 6u);
		far = sqrtf(off[0] * off[0] + off[1] * off[1] + off[2] * off[2]) / wide;
		if (far < 1.0f)
		{
			most = fmaxf(most, wide * (1.0f - far * far));
		}
	}
	return most / cells;
}

typedef struct
{
	float hollow;                          // how deep in a pit or a crack (meters)
	float edge;                            // how near an edge of it (0..1)
} worn_t;

static float carve(const boulder_t *boulder, const float at[3], float finest, worn_t *worn)
{
	const rock_boulder_t *plan = &boulder->plan;
	uint32_t seed = plan->seed;
	float from[3] = { at[0] - plan->at[0], at[1] - plan->at[1], at[2] - plan->at[2] };
	float far = sqrtf(from[0] * from[0] + from[1] * from[1] + from[2] * from[2]);
	float q[3];
	float own[3];
	float high, narrow, rounding;
	float most = -1e6f, second = -1e6f;
	float distance;
	float sum = 0.0f;
	float level = 0.0f;                    // how much the face there lies as its beds do (0..1)
	float offs[BOULDER_PLANES];

	worn->hollow = 0.0f;
	worn->edge = 0.0f;
	if (far > boulder->reach + 0.1f)
	{
		return far - boulder->reach;
	}
	for (int f = 0; f < 3; f++)
	{
		own[f] = from[0] * boulder->axes[f][0] + from[1] * boulder->axes[f][1] + from[2] * boulder->axes[f][2];
	}
	high = fminf(fmaxf(0.5f + 0.5f * own[1] / plan->size[1], 0.0f), 1.1f);
	// (straight up most of the way, then in to its top)
	narrow = 1.0f - plan->point * high * high * high;
	q[0] = (own[0] - plan->peak[0] * plan->size[0] * high * high * high) / narrow;
	q[1] = own[1];
	q[2] = (own[2] - plan->peak[1] * plan->size[2] * high * high * high) / narrow;
	// (each plane a little bent: none of its faces is a table)
	{
		float bend = 0.05f * plan->rough * fminf(plan->size[0] + plan->size[2], 1.6f);
		float bent[3];

		for (int k = 0; k < 3; k++)
		{
			bent[k] = q[k] + bend * noise(own[0] * 1.3f, own[1] * 1.3f, own[2] * 1.3f, seed + 10u + (uint32_t)k);
		}
		for (int i = 0; i < BOULDER_PLANES; i++)
		{
			const float *plane = boulder->planes[i];
			float off = plane[0] * bent[0] + plane[1] * bent[1] + plane[2] * bent[2] - plane[3];

			offs[i] = off;
			if (off > most)
			{
				second = most;
				most = off;
			}
			else if (off > second)
			{
				second = off;
			}
		}
	}
	if (fabsf(most) > 0.35f)
	{
		return most * narrow;
	}
	rounding = fmaxf(plan->round * (0.75f + 0.75f * noise(own[0] * 1.7f, own[1] * 1.7f, own[2] * 1.7f, seed + 14u)), 0.012f);
	for (int i = 0; i < BOULDER_PLANES; i++)
	{
		float weight = offs[i] > most - rounding * 7.0f ? expf((offs[i] - most) / rounding) : 0.0f;

		sum += weight;
		level += weight * fabsf(boulder->planes[i][1]);
	}
	distance = most + rounding * logf(sum);
	level /= sum;
	if (plan->worn > 0.0f)
	{
		// (toward the egg in it)
		float in[3] = { q[0] / plan->size[0], q[1] / plan->size[1], q[2] / plan->size[2] };
		float steep[3] = { in[0] / plan->size[0], in[1] / plan->size[1], in[2] / plan->size[2] };
		float across = sqrtf(in[0] * in[0] + in[1] * in[1] + in[2] * in[2]);
		float egg = across * (across - 1.0f) / (sqrtf(steep[0] * steep[0] + steep[1] * steep[1] + steep[2] * steep[2]) + 1e-6f);

		distance += (egg - distance) * plan->worn;
	}
	distance *= narrow;
	worn->edge = 1.0f - smooth_step(0.0f, 0.16f, most - second);
	// The weather. (Broken more along its edges)
	{
		// (in patches: smoother here, rougher there)
		float amount = plan->rough * (0.75f + 0.45f * worn->edge) * (1.0f + 0.45f * noise(own[0] * 1.2f, own[1] * 1.2f, own[2] * 1.2f, seed + 19u));
		float breaks = facet_noise(own[0] * 1.9f, own[1] * 1.9f, own[2] * 1.9f, seed + 20u);
		// (what stands out between its hollows is blunt, they are deep)
		float knobs = noise(own[0] * 4.7f, own[1] * 4.7f, own[2] * 4.7f, seed + 21u);

		// (a big one has bigger breaks too)
		float big = fminf(fminf(plan->size[0], plan->size[1]), plan->size[2]) - 0.7f;

		distance += big > 0.0f ? amount * fminf(big, 1.2f) * 0.13f * facet_noise(own[0] * 0.75f, own[1] * 0.75f, own[2] * 0.75f, seed + 18u) : 0.0f;
		distance += amount * (0.050f * breaks + 0.018f * facet_noise(own[0] * 4.3f, own[1] * 4.3f, own[2] * 4.3f, seed + 22u) + 0.012f * knobs);
		if (finest < 0.028f)
		{
			distance += amount * 0.0105f * noise(own[0] * 10.3f, own[1] * 10.3f, own[2] * 10.3f, seed + 23u);
		}
		if (finest <= 0.0f)
		{
			distance += amount * (0.0085f * noise(own[0] * 21.0f, own[1] * 21.0f, own[2] * 21.0f, seed + 24u)
				+ 0.0055f * noise(own[0] * 43.0f, own[1] * 43.0f, own[2] * 43.0f, seed + 25u));
		}
	}
	if (fabsf(distance) > 0.16f)
	{
		return distance;
	}
	if (plan->pits > 0.0f)
	{
		float ragged[3];
		float where = plan->pits * smooth_step(-0.35f, 0.5f, noise(own[0] * 1.5f, own[1] * 1.5f, own[2] * 1.5f, seed + 30u));

		// (none of them round)
		for (int k = 0; k < 3; k++)
		{
			ragged[k] = own[k] + 0.030f * noise(own[0] * 9.0f, own[1] * 9.0f, own[2] * 9.0f, seed + 33u + (uint32_t)k) + 0.05f * noise(own[0] * 3.1f, own[1] * 3.1f, own[2] * 3.1f, seed + 36u + (uint32_t)k);
		}
		worn->hollow = pitted(ragged, 4.5f, seed + 31u, where * 0.6f) * 0.55f;
		if (finest <= 0.0f)
		{
			worn->hollow = fmaxf(worn->hollow, pitted(ragged, 14.0f, seed + 32u, where * 0.7f) * 0.8f);
		}
	}
	if (plan->beds > 0.0f)
	{
		// Each worn back its own way, and a seam between two. By the world's
		// place, not the stone's: blocks laid the same way have the same beds
		float up = (at[0] * boulder->axes[1][0] + at[1] * boulder->axes[1][1] + at[2] * boulder->axes[1][2]
			+ 0.05f * noise(at[0] * 0.8f, at[1] * 0.8f, at[2] * 0.8f, 71u) + plan->beds * 0.9f * noise(at[0] * 0.10f, at[1] * 1.7f, at[2] * 0.10f, 76u) + 0.012f * noise(at[0] * 4.0f, at[1] * 4.0f, at[2] * 4.0f, 72u)) / plan->beds;
		float bed = floorf(up);
		float within = up - bed;
		// (uneven: its own share of two beds' room)
		float seam = 0.5f * (within < 0.5f ? within : 1.0f - within) * plan->beds * 2.0f;
		float next = within < 0.5f ? bed - 1.0f : bed + 1.0f;
		float back = random_of((uint32_t)(int)(bed + 1000.0f), 73u) * (0.75f + 0.5f * noise(at[0] * 0.9f, bed * 3.7f, at[2] * 0.9f, 74u));
		float beside = random_of((uint32_t)(int)(next + 1000.0f), 73u) * (0.75f + 0.5f * noise(at[0] * 0.9f, next * 3.7f, at[2] * 0.9f, 74u));
		float both = within < 0.5f ? bed : bed + 1.0f;
		float open = smooth_step(-0.15f, 0.6f, noise(at[0] * 0.8f, both * 5.3f, at[2] * 0.8f, 75u));
		// (a face that lies as they do is in one of them: worn there, it came
		// off in shreds)
		float steep = 1.0f - smooth_step(0.45f, 0.8f, level);
		float share = 0.5f + 0.5f * smooth_step(0.0f, 0.03f, seam);

		distance += steep * fminf(plan->beds * 0.45f, 0.13f) * (back * share + beside * (1.0f - share));
		worn->hollow = fmaxf(worn->hollow, steep * (0.012f + 0.055f * open) - seam * 2.0f);
	}
	for (int c = 0; c < plan->cracks && c < BOULDER_MAX_CRACKS; c++)
	{
		const float *crack = boulder->cracks[c];
		float off = fabsf(own[0] * crack[0] + own[1] * crack[1] + own[2] * crack[2] - crack[3]
			+ 0.09f * facet_noise(own[0] * 1.6f, own[1] * 1.6f, own[2] * 1.6f, seed + 40u + (uint32_t)c)
			+ 0.03f * noise(own[0] * 5.0f, own[1] * 6.0f, own[2] * 6.0f, seed + 44u + (uint32_t)c));
		float open = smooth_step(-0.15f, 0.5f, noise(own[0] * 1.1f, own[1] * 1.1f, own[2] * 1.1f, seed + 50u + (uint32_t)c));

		worn->hollow = fmaxf(worn->hollow, 0.085f * open - off * 3.4f);
	}
	return distance + worn->hollow;
}

float boulder_distance(const boulder_t *boulder, const float at[3], float finest)
{
	worn_t worn;

	return carve(boulder, at, finest, &worn);
}

void boulder_look(const boulder_t *boulder, const float at[3], rock_told_t *told)
{
	worn_t worn;

	carve(boulder, at, 0.0f, &worn);
	told->tone = random_signed(boulder->plan.seed, 500u);
	told->fresh = 0.0f;
	told->crack = smooth_step(0.004f, 0.055f, worn.hollow);
	told->stain = 0.0f;
	if (boulder->plan.worn > 0.0f)
	{
		// Each from its own hill: its color (stain, looked up by the bake),
		// bands through some, a pale vein or two through others
		uint32_t seed = boulder->plan.seed;
		float way[3] = { random_signed(seed, 510u), random_signed(seed, 511u), random_signed(seed, 512u) };
		float bent = 0.06f * noise(at[0] * 2.3f, at[1] * 2.3f, at[2] * 2.3f, seed + 80u);
		float along;

		unit(way);
		along = (at[0] - boulder->plan.at[0]) * way[0] + (at[1] - boulder->plan.at[1]) * way[1] + (at[2] - boulder->plan.at[2]) * way[2] + bent;
		told->stain = random_of(seed, 501u);
		told->tone = 0.6f * told->tone;
		if (random_of(seed, 502u) < 0.5f)
		{
			told->tone += 0.9f * noise(along * 26.0f, 0.5f, 0.5f, seed + 81u) + 0.4f * noise(along * 70.0f, 0.5f, 0.5f, seed + 82u);
		}
		if (random_of(seed, 503u) < 0.45f)
		{
			float off = fabsf(noise(at[0] * 1.9f, at[1] * 1.9f, at[2] * 1.9f, seed + 83u) + 0.12f * noise(at[0] * 9.0f, at[1] * 9.0f, at[2] * 9.0f, seed + 84u));

			told->fresh = 1.0f - smooth_step(0.008f, 0.030f, off);
		}
	}
}

void boulder_bounds(const boulder_t *boulder, float low[3], float high[3])
{
	const rock_boulder_t *plan = &boulder->plan;

	for (int k = 0; k < 3; k++)
	{
		float reach = 0.16f;

		for (int f = 0; f < 3; f++)
		{
			float peak = f == 0 ? fabsf(plan->peak[0]) : (f == 2 ? fabsf(plan->peak[1]) : 0.0f);

			reach += fabsf(boulder->axes[f][k]) * plan->size[f] * (1.0f + peak);
		}
		low[k] = plan->at[k] - reach;
		high[k] = plan->at[k] + reach;
	}
}
