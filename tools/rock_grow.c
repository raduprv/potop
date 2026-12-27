// The rockator's core: see rock_grow.h

#include <errno.h>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "rock_grow.h"
#include "rock_noise.h"

#define BLOCK_MAX_PLANES 24
#define MAX_BLOCKS 1000
#define MAX_CHIPS 16
#define NEAR_STEP 0.4f                     // meters: the blocks that matter are listed by cells this big
#define NEAR_MOST 32
#define GRID_FOOT -1.5f                    // it goes on into the ground this far (its foot left open): what a slope lays bare
#define DEGREES 0.017453293f
#define THINNEST 0.045f                    // fins and flaps thinner than twice this are broken off (meters)
#define WOOD_LIGHT_STEP 1.5f               // the light's grid's, by the mesh's
#define BONE_LIGHT_STEP 2.5f
#define FAR_CLOSED 0.12f                   // the farthest level's cracks filled, up to twice this wide (meters)

static char last_error[256];

const char *rock_last_error(void)
{
	return last_error;
}

static bool rock_error(const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	vsnprintf(last_error, sizeof(last_error), format, arguments);
	va_end(arguments);
	return false;
}

typedef struct
{
	float center[3];
	float rotation[3][3];                  // rows: the local axes in the world
	float planes[BLOCK_MAX_PLANES][4];     // local: nx, ny (its lean), nz, distance
	int plane_count;
	float low;                             // its beds (local y)
	float high;
	float rooted;                          // under this (world y) it goes on straight down, as wide as it is there (-INFINITY: it does not)
	uint32_t low_seed;                     // the beds' waves: shared by the blocks either side
	uint32_t high_seed;
	float wave;                            // the beds' (meters)
	float lens;                            // thinner toward its edge (0..1)
	float reach;                           // from its middle to its edge, about
	float middle_x;
	float middle_z;
	float rounding;                        // of its edges (meters)
	float gap;                             // half the crack round it
	int partial_cracks;
	int chip_count;
	bool loose;                            // broken by planes, not struck
	float chips[MAX_CHIPS][4];             // struck off its edges: balls taken out (local), their radius
	uint32_t seed;
} block_t;

typedef struct
{
	uint16_t count;
	uint16_t blocks[NEAR_MOST];
} near_t;

// A formation being made
typedef struct
{
	block_t *blocks;
	int block_count;
	fin_t fins[ROCK_MAX_FINS];
	int fin_count;
	crag_t crag;
	bool with_crag;
	boulder_t boulders[ROCK_MAX_BOULDERS];
	int boulder_count;
	wood_t wood;
	bool with_wood;
	bones_t bones;
	bool with_bones;                       // (then with_wood too: they go its way)
	int wood_first, wood_end;              // of its pieces, those meshed
	float finest;                          // the fins' cracks narrower than about twice this left out: while it is meshed
	float scale;                           // the blocks are as the plan says them, the world so much bigger
	float low[3];                          // the grid
	float step;
	int counts[3];
	float *grid;
	near_t *nears;
	int near_counts[3];
} rock_t;

// The mesh as it is worked on: shared vertices, no levels yet
typedef struct
{
	float (*positions)[3];
	size_t vertex_count;
	size_t vertex_capacity;
	uint32_t *indices;
	size_t index_count;
	size_t index_capacity;
} work_mesh_t;

static float bed_wave(float x, float z, float wave, uint32_t seed)
{
	return wave * (0.32f * random_signed(seed, 1u) * x + 0.25f * random_signed(seed, 2u) * z + noise(x * 0.33f, 0.5f, z * 0.33f, seed) + 0.40f * facet_noise(x * 0.9f, 3.5f, z * 0.9f, seed));
}

static float block_distance(const block_t *block, float wx, float at_y, float wz)
{
	float wy = fmaxf(at_y, block->rooted);
	float under = wy - at_y;
	float dx = wx - block->center[0], dy = wy - block->center[1], dz = wz - block->center[2];
	float x = block->rotation[0][0] * dx + block->rotation[0][1] * dy + block->rotation[0][2] * dz;
	float y = block->rotation[1][0] * dx + block->rotation[1][1] * dy + block->rotation[1][2] * dz;
	float z = block->rotation[2][0] * dx + block->rotation[2][1] * dy + block->rotation[2][2] * dz;
	// bent, all of a stack's blocks alike: no joint is quite straight
	{
		float bend_x = 0.13f * noise(x * 0.55f, y * 0.7f, z * 0.55f, 701u) + 0.07f * facet_noise(x * 1.3f, y * 1.5f, z * 1.3f, 703u);
		float bend_z = 0.13f * noise(x * 0.55f, y * 0.7f, z * 0.55f, 702u) + 0.07f * facet_noise(x * 1.3f, y * 1.5f, z * 1.3f, 704u);

		x += bend_x;
		z += bend_z;
	}
	// its edges: worn more here, less there
	float worn = 0.5f + 0.5f * noise(wx * 0.55f, wy * 0.7f, wz * 0.55f, 909u) + 0.55f * facet_noise(wx * 2.4f, wy * 2.4f, wz * 2.4f, 910u);
	float worn_here = fminf(fmaxf(worn, 0.0f), 1.0f);
	float rounding = block->rounding * (0.12f + 1.9f * worn_here * worn_here);
	float rx = (x - block->middle_x) / block->reach, rz = (z - block->middle_z) / block->reach;
	float thin = block->lens * fminf(rx * rx + rz * rz, 1.5f) * (block->high - block->low) * 0.5f;
	float top = y - (block->high + bed_wave(x, z, block->wave, block->high_seed)) + thin + block->gap;
	float bottom = block->low + bed_wave(x, z, block->wave, block->low_seed) - y + thin + block->gap;
	float side = -1e9f;
	float distance;

	for (int p = 0; p < block->plane_count; p++)
	{
		const float *plane = block->planes[p];
		float d = plane[0] * x + plane[1] * y + plane[2] * z - plane[3];

		side = p == 0 ? d : chamfer_maximum(side, d, rounding * 0.55f);
	}
	distance = chamfer_maximum(side, fmaxf(top, bottom), rounding * 0.62f + 0.008f);
	// (wider and broken on the way down: as wide all the way, it stood on a
	// slope like a poured column)
	if (under > 0.0f)
	{
		distance -= 0.30f * under + fminf(under, 0.7f) * (0.30f * facet_noise(wx * 1.1f, at_y * 1.6f, wz * 1.1f, 911u) + 0.12f * facet_noise(wx * 3.1f, at_y * 3.7f, wz * 3.1f, 912u));
	}
	// cracks that die out part way across a face
	for (int c = 0; c < block->partial_cracks; c++)
	{
		float height = block->low + (block->high - block->low) * (0.25f + 0.5f * random_of(block->seed, 40u + (uint32_t)c));
		float off = y - height - random_signed(block->seed, 50u + (uint32_t)c) * 0.12f * x - 0.16f * noise(x * 0.7f, 1.0f, z * 0.7f, block->seed + 60u + (uint32_t)c)
			- 0.05f * facet_noise(x * 3.0f, 1.0f, z * 3.0f, block->seed + 61u);
		float present = smooth_step(-0.15f, 0.25f, noise(x * 0.45f + 7.0f, (float)c, z * 0.45f, block->seed + 70u));

		distance += present * fmaxf(0.13f - fabsf(off) * 3.2f, 0.0f);
	}
	if (block->chip_count > 0 && distance > -0.35f)
	{
		for (int c = 0; c < block->chip_count; c++)
		{
			const float *chip = block->chips[c];
			float cx = x - chip[0], cy = y - chip[1], cz = z - chip[2];
			float in = chip[3] - sqrtf(cx * cx + cy * cy + cz * cz);

			// (broken in facets as big as it is, or its rim is a plain arc)
			if (in + chip[3] * 0.34f > distance)
			{
				float often = 1.5f / chip[3];

				distance = fmaxf(distance, in - 0.04f * chip[3] + chip[3] * 0.30f * facet_noise(x * often, y * often, z * often, block->seed + 88u + (uint32_t)c));
			}
		}
	}
	return distance;
}

// Chips struck off the edges above and below, all round
static void chip_block(block_t *block)
{
	int wanted = (int)fminf(5.0f + block->reach * 5.0f, (float)MAX_CHIPS);
	int made = 0;

	for (int c = 0; c < wanted; c++)
	{
		float angle = 6.2831853f * random_of(block->seed, 300u + (uint32_t)c);
		float up = random_of(block->seed, 330u + (uint32_t)c) < 0.6f ? 1.0f : -1.0f;
		float y = up > 0.0f ? block->high - 0.09f : block->low + 0.09f;
		float dx = cosf(angle), dz = sinf(angle);
		float radius = 0.16f + 0.60f * random_of(block->seed, 360u + (uint32_t)c) * random_of(block->seed, 390u + (uint32_t)c);
		float depth = radius * (0.14f + 0.20f * random_of(block->seed, 420u + (uint32_t)c));
		float slope = 0.35f + 0.9f * random_of(block->seed, 450u + (uint32_t)c);
		float along = 0.0f, length = sqrtf(1.0f + slope * slope);

		for (along = 0.0f; along < block->reach * 1.6f; along += 0.03f)
		{
			float x = block->middle_x + dx * along, z = block->middle_z + dz * along;
			const float (*turn)[3] = block->rotation;

			if (block_distance(block, block->center[0] + turn[0][0] * x + turn[1][0] * y + turn[2][0] * z,
				block->center[1] + turn[0][1] * x + turn[1][1] * y + turn[2][1] * z,
				block->center[2] + turn[0][2] * x + turn[1][2] * y + turn[2][2] * z) > 0.0f)
			{
				break;
			}
		}
		if (along < 0.1f)
		{
			continue;
		}
		block->chips[made][0] = block->middle_x + dx * (along + (radius - depth) / length);
		block->chips[made][1] = y + up * (0.05f + (radius - depth) * slope / length);
		block->chips[made][2] = block->middle_z + dz * (along + (radius - depth) / length);
		block->chips[made][3] = radius;
		made++;
	}
	block->chip_count = made;
}

static void rotation_from(float rotation[3][3], float yaw, float pitch, float roll)
{
	float cy = cosf(yaw), sy = sinf(yaw), cp = cosf(pitch), sp = sinf(pitch), cr = cosf(roll), sr = sinf(roll);
	float turned[3][3] = { { cy, 0, -sy }, { 0, 1, 0 }, { sy, 0, cy } };
	float pitched[3][3] = { { 1, 0, 0 }, { 0, cp, sp }, { 0, -sp, cp } };
	float rolled[3][3] = { { cr, sr, 0 }, { -sr, cr, 0 }, { 0, 0, 1 } };
	float first[3][3];

	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			first[i][j] = pitched[i][0] * turned[0][j] + pitched[i][1] * turned[1][j] + pitched[i][2] * turned[2][j];
		}
	}
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			rotation[i][j] = rolled[i][0] * first[0][j] + rolled[i][1] * first[1][j] + rolled[i][2] * first[2][j];
		}
	}
}

static void add_plane(block_t *block, float nx, float lean, float nz, float distance)
{
	float length = sqrtf(nx * nx + lean * lean + nz * nz);
	float *plane = block->planes[block->plane_count++];

	plane[0] = nx / length;
	plane[1] = lean / length;
	plane[2] = nz / length;
	plane[3] = distance / length;
}

// A stack: beds one on the other over one outline, cut by upright joints
static void add_stack(rock_t *rock, const rock_stack_t *stack)
{
	const uint32_t seed = stack->seed;
	const int outline_count = stack->outline_count;
	float height = 0.0f;
	float full = 0.0f;

	for (int l = 0; l < stack->bed_count; l++)
	{
		full += stack->beds[l].thickness;
	}
	// (l == stack->bed_count: the core, so that no crack shows through)
	for (int l = 0; l <= stack->bed_count; l++)
	{
		bool core = l == stack->bed_count;
		rock_bed_t layer = core ? (rock_bed_t){ .thickness = full - 0.45f, .out = -0.6f, .rounding = 0.3f } : stack->beds[l];
		int across = layer.crossed ? 2 : 1;

		for (int j = 0; j < (layer.joint_count + 1) * across; j++)
		{
			block_t *block = &rock->blocks[rock->block_count];
			int u = j % (layer.joint_count + 1);
			int v = j / (layer.joint_count + 1);
			uint32_t block_seed = hash(seed, (uint32_t)l, (uint32_t)j, 3u);
			float low_x = 1e9f, high_x = -1e9f, low_z = 1e9f, high_z = -1e9f;

			if (rock->block_count >= MAX_BLOCKS)
			{
				return;
			}
			rock->block_count++;
			memset(block, 0, sizeof(*block));
			memcpy(block->center, stack->at, sizeof(block->center));
			rotation_from(block->rotation, stack->turn[0] * DEGREES, stack->turn[1] * DEGREES, stack->turn[2] * DEGREES);
			block->seed = block_seed;
			for (int e = 0; e < outline_count; e++)
			{
				const float *a = stack->outline[e];
				const float *b = stack->outline[(e + 1) % outline_count];
				float nx = a[1] - b[1], nz = b[0] - a[0];
				float length = sqrtf(nx * nx + nz * nz);
				float turn = core ? 0.0f : random_signed(block_seed, 10u + (uint32_t)e) * 0.07f;
				float out = layer.out + (core ? 0.0f : stack->jitter * (0.65f * random_signed(hash(seed, (uint32_t)l, 9u, 9u), (uint32_t)e) + 0.45f * random_signed(block_seed, (uint32_t)e)));
				float mx = (a[0] + b[0]) * 0.5f + layer.shift[0], mz = (a[1] + b[1]) * 0.5f + layer.shift[1];
				float lean = core ? 0.0f : random_signed(block_seed, 30u + (uint32_t)e) * 0.09f;

				nx /= length;
				nz /= length;
				nx += -nz * turn;
				nz += nx * turn;
				add_plane(block, nx, lean, nz, nx * mx + nz * mz + out + lean * (height + layer.thickness * 0.5f));
				low_x = fminf(low_x, a[0]);
				high_x = fmaxf(high_x, a[0]);
				low_z = fminf(low_z, a[1]);
				high_z = fmaxf(high_z, a[1]);
			}
			// corners broken off
			for (int c = 0; !core && c < 3; c++)
			{
				int e = (int)(random_of(block_seed, 120u + (uint32_t)c) * (float)outline_count) % outline_count;
				const float *first = block->planes[e];
				const float *second = block->planes[(e + 1) % outline_count];
				const float *corner = stack->outline[(e + 1) % outline_count];
				float up = (random_of(block_seed, 130u + (uint32_t)c) < 0.6f ? 1.0f : -1.0f) * (0.4f + 1.0f * random_of(block_seed, 140u + (uint32_t)c));
				float share = 0.25f + 0.5f * random_of(block_seed, 150u + (uint32_t)c);
				float nx = first[0] * share + second[0] * (1.0f - share), nz = first[2] * share + second[2] * (1.0f - share);
				float cut = 0.12f + 0.42f * random_of(block_seed, 160u + (uint32_t)c) * fminf(layer.thickness, 1.2f);
				float corner_y = up > 0.0f ? height + layer.thickness : height;

				add_plane(block, nx, up, nz, nx * (corner[0] + layer.shift[0]) + nz * (corner[1] + layer.shift[1]) + up * corner_y + layer.out - cut);
			}
			// the joints either side: the same plane for both blocks
			for (int s = 0; s < 2; s++)
			{
				int joint = u - 1 + s;

				if (joint >= 0 && joint < layer.joint_count)
				{
					float sign = s == 0 ? -1.0f : 1.0f;
					float slant = 0.24f * random_signed(seed + (uint32_t)joint, 91u);

					add_plane(block, sign, 0.15f * sign * random_signed(seed + (uint32_t)joint, 92u), sign * slant, sign * layer.joints[joint] - 0.012f);
					if (s == 0)
					{
						low_x = layer.joints[joint];
					}
					else
					{
						high_x = layer.joints[joint];
					}
				}
			}
			if (across == 2)
			{
				float sign = v == 0 ? 1.0f : -1.0f;

				add_plane(block, 0.08f * sign, 0.0f, sign, sign * layer.cross_joint - 0.012f);
			}
			block->low = core ? 0.0f : height;
			block->high = block->low + layer.thickness;
			block->rooted = stack->at[1] < 0.2f ? 0.0f : -INFINITY;
			block->low_seed = hash(seed, (uint32_t)l, 1u, 1u);
			block->high_seed = hash(seed, (uint32_t)l + 1u, 1u, 1u);
			block->wave = core ? 0.0f : stack->wave;
			block->middle_x = (low_x + high_x) * 0.5f;
			block->middle_z = (low_z + high_z) * 0.5f;
			block->reach = 0.5f * sqrtf((high_x - low_x) * (high_x - low_x) + (high_z - low_z) * (high_z - low_z));
			block->lens = core ? 0.0f : layer.lens;
			block->rounding = layer.rounding * 0.6f;
			block->gap = 0.012f;
			block->partial_cracks = core || layer.thickness < 0.6f ? 0 : (layer.thickness > 1.1f && random_of(block_seed, 171u) < 0.45f ? 2 : 1);
		}
		height += layer.thickness;
	}
}

// A block lying loose: a slab, a boulder
static void add_loose(rock_t *rock, const rock_loose_t *loose)
{
	const uint32_t seed = loose->seed;
	const float half_x = loose->size[0];
	const float half_y = loose->size[1];
	const float half_z = loose->size[2];
	block_t *block = &rock->blocks[rock->block_count];
	int sides = 5 + (int)(random_of(seed, 1u) * 2.99f);

	if (rock->block_count >= MAX_BLOCKS)
	{
		return;
	}
	rock->block_count++;
	memset(block, 0, sizeof(*block));
	memcpy(block->center, loose->at, sizeof(block->center));
	rotation_from(block->rotation, loose->turn[0] * DEGREES, loose->turn[1] * DEGREES, loose->turn[2] * DEGREES);
	block->seed = hash(seed, 4u, 4u, 4u);
	for (int s = 0; s < sides; s++)
	{
		float angle = ((float)s + 0.35f * random_signed(seed, 10u + (uint32_t)s)) * 6.2831853f / (float)sides;
		float nx = cosf(angle), nz = sinf(angle);
		float support = sqrtf(nx * nx * half_x * half_x + nz * nz * half_z * half_z) * (0.86f + 0.2f * random_of(seed, 20u + (uint32_t)s));

		add_plane(block, nx, 0.28f * random_signed(seed, 30u + (uint32_t)s), nz, support);
	}
	for (int c = 0; c < 9; c++)
	{
		float angle = 6.2831853f * random_of(seed, 60u + (uint32_t)c);
		float up = (c & 1 ? -1.0f : 1.0f) * (0.6f + 1.1f * random_of(seed, 70u + (uint32_t)c));
		float nx = cosf(angle), nz = sinf(angle);
		float support = sqrtf(nx * nx * half_x * half_x + nz * nz * half_z * half_z) + fabsf(up) * half_y;

		add_plane(block, nx, up, nz, support * ((c < 4 ? 0.62f : 0.74f) + 0.2f * random_of(seed, 80u + (uint32_t)c)));
	}
	block->loose = true;
	block->low = -half_y;
	block->high = half_y;
	block->low_seed = seed + 1u;
	block->high_seed = seed + 2u;
	block->wave = half_y * 0.25f;
	block->lens = loose->lens;
	block->reach = sqrtf(half_x * half_x + half_z * half_z);
	block->rounding = loose->rounding * 0.5f;
	block->partial_cracks = half_y > 0.45f ? 1 : 0;
	// Standing in the ground: no gap under it where the ground falls away
	{
		float upright = half_x * fabsf(block->rotation[0][1]) + half_y * fabsf(block->rotation[1][1]) + half_z * fabsf(block->rotation[2][1]);

		block->rooted = loose->at[1] - upright < 0.2f ? fminf(loose->at[1], 0.25f) : -INFINITY;
	}
}

// Stones round about, on an ellipse
static void add_ring(rock_t *rock, const rock_ring_t *ring)
{
	for (int i = 0; i < ring->count; i++)
	{
		uint32_t seed = ring->seed + (uint32_t)i;
		float angle = 6.2831853f * ((float)i + 0.8f * random_of(seed, 201u)) / (float)ring->count;
		float away = 1.0f + ring->spread * random_signed(seed, 202u);
		float share = random_of(seed, 203u) * random_of(seed, 204u);
		float size = ring->size[0] + (ring->size[1] - ring->size[0]) * share;
		rock_loose_t stone = { .seed = seed, .lens = 0.15f, .rounding = ring->rounding };

		stone.size[0] = size * 1.3f;
		stone.size[1] = size * ring->flat;
		stone.size[2] = size * 0.9f;
		stone.at[0] = ring->center[0] + cosf(angle) * ring->reach[0] * away;
		stone.at[1] = -ring->sink;
		stone.at[2] = ring->center[1] + sinf(angle) * ring->reach[1] * away;
		stone.turn[0] = 360.0f * random_of(seed, 205u);
		stone.turn[1] = ring->tilt * random_signed(seed, 206u);
		stone.turn[2] = ring->tilt * random_signed(seed, 207u);
		add_loose(rock, &stone);
	}
}

// The granite's skin: how far in from its blocks' faces. Its big faces are
// flat and hard; only here and there is one broken in small facets
static float skin(float x, float y, float z)
{
	float flake = facet_noise(x * 0.75f, y * 1.0f, z * 0.75f, 504u) + 0.35f * facet_noise(x * 2.3f, y * 2.9f, z * 2.3f, 505u);
	float broken = smooth_step(0.05f, 0.35f, noise(x * 0.8f, y * 1.1f, z * 0.8f, 507u));

	return 0.060f * facet_noise(x * 0.8f, y * 1.1f, z * 0.8f, 501u) + (0.006f + 0.036f * broken) * facet_noise(x * 2.6f, y * 3.3f, z * 2.6f, 502u)
		// slabs of its skin gone: a sharp step, few
		+ 0.050f * fminf(fmaxf((flake - 0.22f) / 0.09f, 0.0f), 1.0f);
}

static size_t cell_of(const rock_t *rock, int x, int y, int z)
{
	return (size_t)x + (size_t)rock->counts[0] * ((size_t)y + (size_t)rock->counts[1] * (size_t)z);
}

static float grid_at(const rock_t *rock, const float at[3])
{
	int cell[3];

	for (int k = 0; k < 3; k++)
	{
		float along = (at[k] - rock->low[k]) / rock->step + 0.5f;

		if (along < 0.0f || along >= (float)rock->counts[k])
		{
			return 1.0f;
		}
		cell[k] = (int)along;
	}
	return rock->grid[cell_of(rock, cell[0], cell[1], cell[2])];
}

static float scaled_distance(const rock_t *rock, const block_t *block, float x, float y, float z)
{
	return block_distance(block, x / rock->scale, y / rock->scale, z / rock->scale) * rock->scale;
}

// A block's bounds in the world, generous
static void block_bounds(const block_t *block, float scale, float low[3], float high[3])
{
	float across = block->reach * 1.35f + 0.5f;
	float upright = (block->high - block->low) * 0.5f + block->wave * 1.8f + 0.2f;
	float local_y = (block->low + block->high) * 0.5f;

	for (int k = 0; k < 3; k++)
	{
		float middle = block->center[k] + block->rotation[0][k] * block->middle_x + block->rotation[1][k] * local_y + block->rotation[2][k] * block->middle_z;
		float half = across * sqrtf(fmaxf(1.0f - block->rotation[1][k] * block->rotation[1][k], 0.0f)) + upright * fabsf(block->rotation[1][k]) + 0.1f;

		low[k] = (middle - half) * scale;
		high[k] = (middle + half) * scale;
	}
	if (block->rooted > -1e6f)
	{
		low[1] = fminf(low[1], GRID_FOOT);
		// (it widens on its way down)
		for (int k = 0; k < 3; k += 2)
		{
			low[k] -= 0.8f;
			high[k] += 0.8f;
		}
	}
}

static bool grid_create(rock_t *rock, float step)
{
	float high[3] = { -1e9f, -1e9f, -1e9f };
	float near_size[3];
	size_t cells;

	rock->step = step;
	rock->low[0] = rock->low[1] = rock->low[2] = 1e9f;
	for (int i = 0; i < rock->block_count; i++)
	{
		float block_low[3];
		float block_high[3];

		block_bounds(&rock->blocks[i], rock->scale, block_low, block_high);
		for (int k = 0; k < 3; k++)
		{
			rock->low[k] = fminf(rock->low[k], block_low[k]);
			high[k] = fmaxf(high[k], block_high[k]);
		}
	}
	for (int i = 0; i < rock->fin_count; i++)
	{
		float fin_low[3];
		float fin_high[3];

		fin_bounds(&rock->fins[i], fin_low, fin_high);
		for (int k = 0; k < 3; k++)
		{
			rock->low[k] = fminf(rock->low[k], fin_low[k] * rock->scale);
			high[k] = fmaxf(high[k], fin_high[k] * rock->scale);
		}
	}
	if (rock->with_crag)
	{
		float crag_low[3];
		float crag_high[3];

		crag_bounds(&rock->crag, crag_low, crag_high);
		for (int k = 0; k < 3; k++)
		{
			rock->low[k] = fminf(rock->low[k], crag_low[k] * rock->scale);
			high[k] = fmaxf(high[k], crag_high[k] * rock->scale);
		}
	}
	for (int i = 0; i < rock->boulder_count; i++)
	{
		float boulder_low[3];
		float boulder_high[3];

		boulder_bounds(&rock->boulders[i], boulder_low, boulder_high);
		for (int k = 0; k < 3; k++)
		{
			rock->low[k] = fminf(rock->low[k], boulder_low[k] * rock->scale);
			high[k] = fmaxf(high[k], boulder_high[k] * rock->scale);
		}
	}
	if (rock->with_wood)
	{
		for (int k = 0; k < 3; k++)
		{
			rock->low[k] = fminf(rock->low[k], (rock->with_bones ? rock->bones.low : rock->wood.low)[k] * rock->scale);
			high[k] = fmaxf(high[k], (rock->with_bones ? rock->bones.high : rock->wood.high)[k] * rock->scale);
		}
	}
	// (a crag's foot is closed, over the grid's own; a boulder's too; wood has
	// none in the ground to speak of)
	rock->low[1] = rock->with_wood ? rock->low[1] : rock->with_crag || rock->boulder_count > 0 ? fminf(GRID_FOOT, rock->low[1]) : GRID_FOOT;
	cells = 1;
	for (int k = 0; k < 3; k++)
	{
		near_size[k] = high[k] - rock->low[k];
		rock->counts[k] = (int)(near_size[k] / step) + 2;
		rock->near_counts[k] = (int)(near_size[k] / NEAR_STEP) + 1;
		cells *= (size_t)rock->counts[k];
	}
	if (cells > 1200000000u)
	{
		return rock_error("The grid would be %d x %d x %d: too fine a step (%.3f m) for so big a rock", rock->counts[0], rock->counts[1], rock->counts[2], (double)step);
	}
	rock->grid = malloc(cells * sizeof(float));
	rock->nears = calloc((size_t)rock->near_counts[0] * (size_t)rock->near_counts[1] * (size_t)rock->near_counts[2], sizeof(near_t));
	if (rock->grid == NULL || rock->nears == NULL)
	{
		return rock_error("Out of memory for the grid (%zu MB)", cells * sizeof(float) / 1048576u);
	}
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		rock->grid[i] = 1.0f;
	}
	return true;
}

// The nearer of the block and what is there already; whole bricks far off
// its surface at once
static void draw_block(rock_t *rock, const block_t *block)
{
	float bounds_low[3];
	float bounds_high[3];
	int from[3];
	int to[3];
	const float step = rock->step;
	const float half = 3.5f * step;
	const float band = half * 1.7321f * 1.25f + 0.42f;

	block_bounds(block, rock->scale, bounds_low, bounds_high);
	for (int k = 0; k < 3; k++)
	{
		from[k] = (int)fmaxf((bounds_low[k] - rock->low[k]) / step, 0.0f);
		to[k] = (int)fminf((bounds_high[k] - rock->low[k]) / step + 1.0f, (float)(rock->counts[k] - 1));
	}
	#pragma omp parallel for schedule(dynamic, 1)
	for (int brick_z = from[2]; brick_z <= to[2]; brick_z += 8)
	{
		for (int brick_y = from[1]; brick_y <= to[1]; brick_y += 8)
		{
			for (int brick_x = from[0]; brick_x <= to[0]; brick_x += 8)
			{
				float brick = scaled_distance(rock, block, rock->low[0] + (float)brick_x * step + half, rock->low[1] + (float)brick_y * step + half,
					rock->low[2] + (float)brick_z * step + half);

				if (brick > band)
				{
					continue;
				}
				for (int z = brick_z; z < brick_z + 8 && z <= to[2]; z++)
				{
					for (int y = brick_y; y < brick_y + 8 && y <= to[1]; y++)
					{
						for (int x = brick_x; x < brick_x + 8 && x <= to[0]; x++)
						{
							float *value = &rock->grid[cell_of(rock, x, y, z)];

							if (brick < -band)
							{
								*value = -0.5f;
							}
							else if (*value > -0.5f)
							{
								*value = fminf(*value, scaled_distance(rock, block, rock->low[0] + (float)x * step, rock->low[1] + (float)y * step, rock->low[2] + (float)z * step));
							}
						}
					}
				}
			}
		}
	}
}

static float scaled_fin(const rock_t *rock, const fin_t *fin, float x, float y, float z)
{
	return fin_distance(fin, x / rock->scale, y / rock->scale, z / rock->scale, rock->finest / rock->scale) * rock->scale;
}

// The same for a fin. (Its distances are rougher than a block's: farther off
// before a brick is left alone)
static void draw_fin(rock_t *rock, const fin_t *fin)
{
	const float step = rock->step;
	const float half = 3.5f * step;
	const float band = half * 1.7321f * 2.0f + 1.1f * rock->scale;

	#pragma omp parallel for schedule(dynamic, 1)
	for (int brick_z = 0; brick_z < rock->counts[2]; brick_z += 8)
	{
		for (int brick_y = 0; brick_y < rock->counts[1]; brick_y += 8)
		{
			for (int brick_x = 0; brick_x < rock->counts[0]; brick_x += 8)
			{
				float brick = scaled_fin(rock, fin, rock->low[0] + (float)brick_x * step + half, rock->low[1] + (float)brick_y * step + half,
					rock->low[2] + (float)brick_z * step + half);

				if (brick > band)
				{
					continue;
				}
				for (int z = brick_z; z < brick_z + 8 && z < rock->counts[2]; z++)
				{
					for (int y = brick_y; y < brick_y + 8 && y < rock->counts[1]; y++)
					{
						for (int x = brick_x; x < brick_x + 8 && x < rock->counts[0]; x++)
						{
							float *value = &rock->grid[cell_of(rock, x, y, z)];

							if (brick < -band)
							{
								*value = -0.5f;
							}
							else if (*value > -0.5f)
							{
								*value = fminf(*value, scaled_fin(rock, fin, rock->low[0] + (float)x * step, rock->low[1] + (float)y * step, rock->low[2] + (float)z * step));
							}
						}
					}
				}
			}
		}
	}
}

static float scaled_crag(const rock_t *rock, const float at[3])
{
	float in_plan[3] = { at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale };

	return crag_distance(&rock->crag, in_plan, rock->finest / rock->scale) * rock->scale;
}

static void draw_crag(rock_t *rock)
{
	#pragma omp parallel for schedule(dynamic, 2)
	for (int z = 0; z < rock->counts[2]; z++)
	{
		for (int y = 0; y < rock->counts[1]; y++)
		{
			for (int x = 0; x < rock->counts[0]; x++)
			{
				float at[3] = { rock->low[0] + (float)x * rock->step, rock->low[1] + (float)y * rock->step, rock->low[2] + (float)z * rock->step };
				float *value = &rock->grid[cell_of(rock, x, y, z)];

				*value = fminf(*value, scaled_crag(rock, at));
			}
		}
	}
}

static float scaled_boulder(const rock_t *rock, const boulder_t *boulder, const float at[3])
{
	float in_plan[3] = { at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale };

	return boulder_distance(boulder, in_plan, rock->finest / rock->scale) * rock->scale;
}

static float scaled_wood(const rock_t *rock, const float at[3])
{
	float in_plan[3] = { at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale };

	if (rock->with_bones)
	{
		return bones_distance(&rock->bones, rock->wood_first, rock->wood_end, in_plan, rock->finest / rock->scale) * rock->scale;
	}
	return wood_group_distance(&rock->wood, rock->wood_first, rock->wood_end, in_plan, rock->finest / rock->scale) * rock->scale;
}

static float scaled_off(const rock_t *rock, const float at[3])
{
	float in_plan[3] = { at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale };

	return rock->with_bones ? fabsf(scaled_wood(rock, at)) : wood_off(&rock->wood, in_plan) * rock->scale;
}

static void draw_wood(rock_t *rock)
{
	// Brick by brick: most of them are air, or deep in a trunk
	const float half = 3.5f * rock->step;
	const float band = 1.7321f * half * 1.5f;

	#pragma omp parallel for schedule(dynamic, 1)
	for (int brick_z = 0; brick_z < rock->counts[2]; brick_z += 8)
	{
		for (int brick_y = 0; brick_y < rock->counts[1]; brick_y += 8)
		{
			for (int brick_x = 0; brick_x < rock->counts[0]; brick_x += 8)
			{
				float middle[3] = { rock->low[0] + (float)brick_x * rock->step + half, rock->low[1] + (float)brick_y * rock->step + half, rock->low[2] + (float)brick_z * rock->step + half };
				float brick = scaled_wood(rock, middle);

				for (int z = brick_z; z < brick_z + 8 && z < rock->counts[2]; z++)
				{
					for (int y = brick_y; y < brick_y + 8 && y < rock->counts[1]; y++)
					{
						for (int x = brick_x; x < brick_x + 8 && x < rock->counts[0]; x++)
						{
							float at[3] = { rock->low[0] + (float)x * rock->step, rock->low[1] + (float)y * rock->step, rock->low[2] + (float)z * rock->step };
							float *value = &rock->grid[cell_of(rock, x, y, z)];

							*value = fminf(*value, fabsf(brick) > band ? brick : scaled_wood(rock, at));
						}
					}
				}
			}
		}
	}
}

static void draw_boulder(rock_t *rock, const boulder_t *boulder)
{
	float low[3];
	float high[3];
	int from[3];
	int to[3];

	boulder_bounds(boulder, low, high);
	for (int k = 0; k < 3; k++)
	{
		from[k] = (int)fmaxf((low[k] * rock->scale - rock->low[k]) / rock->step, 0.0f);
		to[k] = (int)fminf((high[k] * rock->scale - rock->low[k]) / rock->step + 2.0f, (float)rock->counts[k]);
	}
	#pragma omp parallel for schedule(dynamic, 2)
	for (int z = from[2]; z < to[2]; z++)
	{
		for (int y = from[1]; y < to[1]; y++)
		{
			for (int x = from[0]; x < to[0]; x++)
			{
				float at[3] = { rock->low[0] + (float)x * rock->step, rock->low[1] + (float)y * rock->step, rock->low[2] + (float)z * rock->step };
				float *value = &rock->grid[cell_of(rock, x, y, z)];

				*value = fminf(*value, scaled_boulder(rock, boulder, at));
			}
		}
	}
}

static void roughen(rock_t *rock)
{
	#pragma omp parallel for schedule(dynamic, 4)
	for (int z = 0; z < rock->counts[2]; z++)
	{
		for (int y = 0; y < rock->counts[1]; y++)
		{
			for (int x = 0; x < rock->counts[0]; x++)
			{
				float *value = &rock->grid[cell_of(rock, x, y, z)];

				if (fabsf(*value) <= 0.3f)
				{
					*value += skin(rock->low[0] + (float)x * rock->step, rock->low[1] + (float)y * rock->step, rock->low[2] + (float)z * rock->step);
				}
			}
		}
	}
}

// Hollows closed in all round are filled: nobody ever sees their walls. The
// air is what can be reached from the grid's sides and top (swept back and
// forth until nothing more is)
static bool fill_hollows(rock_t *rock)
{
	size_t row = (size_t)rock->counts[0];
	size_t slice = row * (size_t)rock->counts[1];
	size_t cells = slice * (size_t)rock->counts[2];
	uint8_t *reached = calloc(cells, 1);
	bool changed = true;

	if (reached == NULL)
	{
		return rock_error("Out of memory for the hollows");
	}
	for (int pass = 0; changed && pass < 200; pass++)
	{
		bool forward = (pass & 1) == 0;

		changed = false;
		for (int k = 0; k < rock->counts[2]; k++)
		{
			int z = forward ? k : rock->counts[2] - 1 - k;

			for (int j = 0; j < rock->counts[1]; j++)
			{
				int y = forward ? j : rock->counts[1] - 1 - j;

				for (int i = 0; i < rock->counts[0]; i++)
				{
					int x = forward ? i : rock->counts[0] - 1 - i;
					size_t cell = cell_of(rock, x, y, z);

					if (reached[cell] || rock->grid[cell] < 0.0f)
					{
						continue;
					}
					if (x == 0 || z == 0 || x == rock->counts[0] - 1 || y == rock->counts[1] - 1 || z == rock->counts[2] - 1
						|| reached[cell - 1] || reached[cell + 1] || (y > 0 && reached[cell - row]) || reached[cell + row]
						|| reached[cell - slice] || reached[cell + slice])
					{
						reached[cell] = 1;
						changed = true;
					}
				}
			}
		}
	}
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		if (!reached[i] && rock->grid[i] >= 0.0f)
		{
			rock->grid[i] = -0.5f;
		}
	}
	free(reached);
	return true;
}

// Squared distances along a row, from each cell to the nearest, each with a
// start of its own (Felzenszwalb and Huttenlocher's lower envelope)
static void nearest_in_row(const float *starts, int count, float *out, int *hulls, float *ends)
{
	int k = 0;

	hulls[0] = 0;
	ends[0] = -1e20f;
	ends[1] = 1e20f;
	for (int q = 1; q < count; q++)
	{
		float meet;

		for (;;)
		{
			int v = hulls[k];

			meet = ((starts[q] + (float)q * (float)q) - (starts[v] + (float)v * (float)v)) / (2.0f * (float)(q - v));
			if (meet > ends[k] || k == 0)
			{
				break;
			}
			k--;
		}
		if (meet <= ends[k])
		{
			hulls[k] = q;
			ends[k + 1] = 1e20f;
			continue;
		}
		k++;
		hulls[k] = q;
		ends[k] = meet;
		ends[k + 1] = 1e20f;
	}
	k = 0;
	for (int q = 0; q < count; q++)
	{
		while (ends[k + 1] < (float)q)
		{
			k++;
		}
		out[q] = (float)(q - hulls[k]) * (float)(q - hulls[k]) + starts[hulls[k]];
	}
}

// How far each cell is from where values are under 0 (0 there), into values
// themselves; true near the surface to less than a cell, by the values there
static bool spread_distances(float *values, const int counts[3], float step)
{
	size_t strides[3] = { 1, (size_t)counts[0], (size_t)counts[0] * (size_t)counts[1] };
	size_t cells = strides[2] * (size_t)counts[2];
	int longest = counts[0] > counts[1] ? counts[0] : counts[1];
	bool ok = true;

	longest = counts[2] > longest ? counts[2] : longest;
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		float in_cells = values[i] / step;

		values[i] = in_cells <= 0.0f ? 0.0f : (in_cells < 1.5f ? in_cells * in_cells : 1e8f);
	}
	for (int axis = 0; axis < 3; axis++)
	{
		int b = (axis + 1) % 3;
		int c = (axis + 2) % 3;

		#pragma omp parallel
		{
			float *row = malloc((size_t)longest * sizeof(float));
			float *out = malloc((size_t)longest * sizeof(float));
			int *hulls = malloc((size_t)longest * sizeof(int));
			float *ends = malloc(((size_t)longest + 1) * sizeof(float));
			bool here = row != NULL && out != NULL && hulls != NULL && ends != NULL;

			#pragma omp for
			for (int j = 0; j < counts[c]; j++)
			{
				for (int i = 0; here && i < counts[b]; i++)
				{
					float *first = values + (size_t)j * strides[c] + (size_t)i * strides[b];

					for (int k = 0; k < counts[axis]; k++)
					{
						row[k] = first[(size_t)k * strides[axis]];
					}
					nearest_in_row(row, counts[axis], out, hulls, ends);
					for (int k = 0; k < counts[axis]; k++)
					{
						first[(size_t)k * strides[axis]] = out[k];
					}
				}
			}
			if (!here)
			{
				#pragma omp critical
				ok = false;
			}
			free(row);
			free(out);
			free(hulls);
			free(ends);
		}
	}
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		values[i] = sqrtf(values[i]) * step;
	}
	return ok ? true : rock_error("Out of memory for the distances");
}

// Fins and flaps broken off: whatever sticks out of what is left of the rock
// when all that is thin has gone (shrunk by the radius, then grown by it: an
// opening), by more than an edge's own corner does
static bool break_fins(rock_t *rock, float radius)
{
	size_t cells = (size_t)rock->counts[0] * (size_t)rock->counts[1] * (size_t)rock->counts[2];
	float *deep = malloc(cells * sizeof(float));
	bool ok = deep != NULL;

	if (!ok)
	{
		return rock_error("Out of memory for the fins");
	}
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		deep[i] = -rock->grid[i];
	}
	ok = spread_distances(deep, rock->counts, rock->step);
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		deep[i] = radius - deep[i];
	}
	ok = ok && spread_distances(deep, rock->counts, rock->step);
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		float out = deep[i] - radius * 1.8f;

		// (not at the grid's foot, where the rock ends for no reason of its own)
		if (ok && out > -rock->step && i / (size_t)rock->counts[0] % (size_t)rock->counts[1] > 6)
		{
			rock->grid[i] = fmaxf(rock->grid[i], out);
		}
	}
	free(deep);
	return ok;
}

// The rock with its cracks stopped up, for the far levels: whatever is
// narrower than twice the radius is filled (grown by it, then shrunk by it).
// Else its cracks are tunnels no simplifying can close. On every other cell
static bool close_cracks(const rock_t *rock, float radius, rock_t *closed)
{
	size_t cells = 1;
	float *grown;
	bool ok;

	memset(closed, 0, sizeof(*closed));
	closed->step = rock->step * 2.0f;
	for (int k = 0; k < 3; k++)
	{
		closed->low[k] = rock->low[k];
		closed->counts[k] = (rock->counts[k] + 1) / 2;
		cells *= (size_t)closed->counts[k];
	}
	closed->grid = malloc(cells * sizeof(float));
	grown = malloc(cells * sizeof(float));
	if (closed->grid == NULL || grown == NULL)
	{
		free(grown);
		return rock_error("Out of memory for the far levels");
	}
	#pragma omp parallel for
	for (int z = 0; z < closed->counts[2]; z++)
	{
		for (int y = 0; y < closed->counts[1]; y++)
		{
			for (int x = 0; x < closed->counts[0]; x++)
			{
				closed->grid[cell_of(closed, x, y, z)] = rock->grid[cell_of(rock, x * 2, y * 2, z * 2)];
			}
		}
	}
	memcpy(grown, closed->grid, cells * sizeof(float));
	ok = spread_distances(grown, closed->counts, closed->step);
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		grown[i] = radius - grown[i];
	}
	ok = ok && spread_distances(grown, closed->counts, closed->step);
	#pragma omp parallel for
	for (size_t i = 0; i < cells; i++)
	{
		closed->grid[i] = fminf(closed->grid[i], radius - grown[i]);
	}
	free(grown);
	return ok && fill_hollows(closed);
}

// Which blocks matter where: for the formula itself, off the grid
static void find_nears(rock_t *rock)
{
	#pragma omp parallel for schedule(dynamic, 1)
	for (int z = 0; z < rock->near_counts[2]; z++)
	{
		for (int y = 0; y < rock->near_counts[1]; y++)
		{
			for (int x = 0; x < rock->near_counts[0]; x++)
			{
				near_t *near = &rock->nears[x + rock->near_counts[0] * (y + rock->near_counts[1] * z)];

				for (int i = 0; i < rock->block_count && near->count < NEAR_MOST; i++)
				{
					if (scaled_distance(rock, &rock->blocks[i], rock->low[0] + ((float)x + 0.5f) * NEAR_STEP, rock->low[1] + ((float)y + 0.5f) * NEAR_STEP,
						rock->low[2] + ((float)z + 0.5f) * NEAR_STEP) < NEAR_STEP * 0.8661f * 1.25f + 0.2f)
					{
						near->blocks[near->count++] = (uint16_t)i;
					}
				}
			}
		}
	}
}

// How far a point is from the rock's surface, by the formula (under 0: in it)
static float field(const rock_t *rock, const float at[3])
{
	const near_t *near;
	int cell[3];
	float best = 1.0f;

	for (int k = 0; k < 3; k++)
	{
		int along = (int)((at[k] - rock->low[k]) / NEAR_STEP);

		cell[k] = along < 0 ? 0 : (along >= rock->near_counts[k] ? rock->near_counts[k] - 1 : along);
	}
	near = &rock->nears[cell[0] + rock->near_counts[0] * (cell[1] + rock->near_counts[1] * cell[2])];
	for (int i = 0; i < near->count; i++)
	{
		best = fminf(best, scaled_distance(rock, &rock->blocks[near->blocks[i]], at[0], at[1], at[2]));
	}
	for (int i = 0; i < rock->fin_count; i++)
	{
		best = fminf(best, scaled_fin(rock, &rock->fins[i], at[0], at[1], at[2]));
	}
	best += skin(at[0], at[1], at[2]);
	// (theirs are their own: the granite's skin is not for them)
	if (rock->with_crag)
	{
		best = fminf(best, scaled_crag(rock, at));
	}
	if (rock->with_wood)
	{
		best = fminf(best, scaled_wood(rock, at));
	}
	for (int i = 0; i < rock->boulder_count; i++)
	{
		best = fminf(best, scaled_boulder(rock, &rock->boulders[i], at));
	}
	return best;
}

// ---------------------------------------------------------------------------
// Meshing: dual contouring

static void triangle_normal(const work_mesh_t *mesh, const uint32_t corners[3], float normal[3])
{
	const float *p = mesh->positions[corners[0]];
	const float *q = mesh->positions[corners[1]];
	const float *r = mesh->positions[corners[2]];
	float a[3] = { q[0] - p[0], q[1] - p[1], q[2] - p[2] };
	float b[3] = { r[0] - p[0], r[1] - p[1], r[2] - p[2] };

	normal[0] = a[1] * b[2] - a[2] * b[1];
	normal[1] = a[2] * b[0] - a[0] * b[2];
	normal[2] = a[0] * b[1] - a[1] * b[0];
}

static bool work_reserve(work_mesh_t *mesh, size_t vertices, size_t indices)
{
	if (vertices > mesh->vertex_capacity)
	{
		size_t capacity = mesh->vertex_capacity * 3 / 2 > vertices ? mesh->vertex_capacity * 3 / 2 : vertices + 65536;
		void *grown = realloc(mesh->positions, capacity * sizeof(*mesh->positions));

		if (grown == NULL)
		{
			return rock_error("Out of memory for the mesh");
		}
		mesh->positions = grown;
		mesh->vertex_capacity = capacity;
	}
	if (indices > mesh->index_capacity)
	{
		size_t capacity = mesh->index_capacity * 3 / 2 > indices ? mesh->index_capacity * 3 / 2 : indices + 262144;
		void *grown = realloc(mesh->indices, capacity * sizeof(*mesh->indices));

		if (grown == NULL)
		{
			return rock_error("Out of memory for the mesh");
		}
		mesh->indices = grown;
		mesh->index_capacity = capacity;
	}
	return true;
}

static void work_free(work_mesh_t *mesh)
{
	free(mesh->positions);
	free(mesh->indices);
	memset(mesh, 0, sizeof(*mesh));
}

// The surface can go through a cell in more than one sheet (the two sides of
// a thin crack): each gets a vertex of its own, or they would be tied to one
// another there. A cell by which of its corners are in the rock (a bit
// each): how many sheets, and which one each of its twelve edges is on
typedef struct
{
	uint8_t count;
	int8_t sheets[12];                     // -1: the surface does not cross it
} cell_sheets_t;

// An edge by its axis and where it is across it (the next axis' bit, the one after's)
static int edge_of(int axis, int bit_b, int bit_c)
{
	return axis * 4 + bit_b + 2 * bit_c;
}

static void sheets_create(cell_sheets_t sheets[256])
{
	for (int inside = 0; inside < 256; inside++)
	{
		cell_sheets_t *cell = &sheets[inside];
		int parents[12];

		for (int e = 0; e < 12; e++)
		{
			parents[e] = e;
			cell->sheets[e] = -1;
		}
		cell->count = 0;
		for (int axis = 0; axis < 3; axis++)
		{
			int b = (axis + 1) % 3;
			int c = (axis + 2) % 3;

			// The face at either end of the axis, its corners in a ring
			for (int end = 0; end < 2; end++)
			{
				static const int ring[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } };
				int edges[4];                      // from each corner of the ring to the next
				bool in[4];
				int crossed = 0;

				for (int k = 0; k < 4; k++)
				{
					in[k] = (inside >> ((end << axis) | (ring[k][0] << b) | (ring[k][1] << c)) & 1) != 0;
				}
				// (along b: across it are c, then the axis; along c: the axis, then b)
				edges[0] = edge_of(b, 0, end);
				edges[1] = edge_of(c, end, 1);
				edges[2] = edge_of(b, 1, end);
				edges[3] = edge_of(c, end, 0);
				for (int k = 0; k < 4; k++)
				{
					crossed += in[k] != in[(k + 1) % 4] ? 1 : 0;
				}
				for (int k = 0; k < 4; k++)
				{
					int first = edges[k];
					int second = -1;

					if (in[k] == in[(k + 1) % 4])
					{
						continue;
					}
					if (crossed == 2)
					{
						for (int m = k + 1; m < 4; m++)
						{
							second = in[m] != in[(m + 1) % 4] ? edges[m] : second;
						}
					}
					else if (in[(k + 1) % 4])
					{
						// (all four: round each corner in the rock, as the
						// cell on the face's other side has it too)
						second = edges[(k + 1) % 4];
					}
					if (second >= 0)
					{
						while (parents[first] != first)
						{
							first = parents[first];
						}
						while (parents[second] != second)
						{
							second = parents[second];
						}
						parents[first] = second;
					}
				}
			}
		}
		for (int k = 0; k < 8; k++)
		{
			for (int axis = 0; axis < 3; axis++)
			{
				if ((k >> axis & 1) == 0 && (inside >> k & 1) != (inside >> (k | 1 << axis) & 1))
				{
					int edge = edge_of(axis, k >> ((axis + 1) % 3) & 1, k >> ((axis + 2) % 3) & 1);
					int root = edge;

					while (parents[root] != root)
					{
						root = parents[root];
					}
					if (cell->sheets[root] < 0)
					{
						cell->sheets[root] = (int8_t)cell->count++;
					}
					cell->sheets[edge] = cell->sheets[root];
				}
			}
		}
	}
}

// A vertex in each cell the surface goes through (one a sheet), a quad for
// each edge of the grid it crosses. cells_out: each vertex's cell and its
// sheet there, for sharpen
static bool mesh_grid(const rock_t *rock, const cell_sheets_t sheets[256], work_mesh_t *mesh, int32_t (**cells_out)[4])
{
	size_t slice = (size_t)rock->counts[0] * (size_t)rock->counts[1];
	uint32_t *numbers[2] = { malloc(slice * sizeof(uint32_t)), malloc(slice * sizeof(uint32_t)) };
	uint8_t *insides[2] = { calloc(slice, 1), calloc(slice, 1) };
	int32_t (*cells)[4] = NULL;
	size_t cell_capacity = 0;
	bool ok = numbers[0] != NULL && numbers[1] != NULL && insides[0] != NULL && insides[1] != NULL;

	// (a slice's vertices, then the quads whose cells are in it and the one before)
	for (int z = 0; ok && z < rock->counts[2] - 1; z++)
	{
		uint32_t *here = numbers[z & 1];
		uint32_t *before = numbers[(z + 1) & 1];

		for (int y = 0; ok && y < rock->counts[1] - 1; y++)
		{
			for (int x = 0; x < rock->counts[0] - 1; x++)
			{
				size_t place = (size_t)x + (size_t)rock->counts[0] * (size_t)y;
				float corners[8];
				int inside = 0;
				const cell_sheets_t *cell;
				float sums[4][3] = { { 0.0f } };
				int crossings[4] = { 0 };

				for (int k = 0; k < 8; k++)
				{
					corners[k] = rock->grid[cell_of(rock, x + (k & 1), y + ((k >> 1) & 1), z + (k >> 2))];
					inside |= corners[k] < 0.0f ? 1 << k : 0;
				}
				insides[z & 1][place] = (uint8_t)inside;
				if (inside == 0 || inside == 255)
				{
					continue;
				}
				cell = &sheets[inside];
				for (int k = 0; k < 8; k++)
				{
					for (int axis = 0; axis < 3; axis++)
					{
						int other = k | (1 << axis);

						if (other != k && (corners[k] < 0.0f) != (corners[other] < 0.0f))
						{
							int sheet = cell->sheets[edge_of(axis, k >> ((axis + 1) % 3) & 1, k >> ((axis + 2) % 3) & 1)];
							float t = corners[k] / (corners[k] - corners[other]);

							for (int c = 0; c < 3; c++)
							{
								sums[sheet][c] += (float)((k >> c) & 1) + (c == axis ? t : 0.0f);
							}
							crossings[sheet]++;
						}
					}
				}
				if (!work_reserve(mesh, mesh->vertex_count + 4, 0))
				{
					ok = false;
					break;
				}
				if (mesh->vertex_capacity > cell_capacity)
				{
					void *grown;

					cell_capacity = mesh->vertex_capacity;
					grown = realloc(cells, cell_capacity * sizeof(*cells));
					if (grown == NULL)
					{
						ok = rock_error("Out of memory for the mesh");
						break;
					}
					cells = grown;
				}
				here[place] = (uint32_t)mesh->vertex_count;
				for (int sheet = 0; sheet < cell->count; sheet++)
				{
					const int at[3] = { x, y, z };

					for (int c = 0; c < 3; c++)
					{
						mesh->positions[mesh->vertex_count][c] = rock->low[c] + ((float)at[c] + sums[sheet][c] / (float)crossings[sheet]) * rock->step;
						cells[mesh->vertex_count][c] = at[c];
					}
					cells[mesh->vertex_count][3] = sheet;
					mesh->vertex_count++;
				}
			}
		}
		for (int y = 1; ok && y < rock->counts[1] - 1; y++)
		{
			for (int x = 1; x < rock->counts[0] - 1; x++)
			{
				bool solid = rock->grid[cell_of(rock, x, y, z)] < 0.0f;

				if (!work_reserve(mesh, 0, mesh->index_count + 18))
				{
					ok = false;
					break;
				}
				for (int axis = 0; axis < 3; axis++)
				{
					int next[3] = { x, y, z };
					int b = (axis + 1) % 3;
					int c = (axis + 2) % 3;
					uint32_t quad[4];

					next[axis]++;
					if ((z == 0 && axis != 2) || solid == (rock->grid[cell_of(rock, next[0], next[1], next[2])] < 0.0f))
					{
						continue;
					}
					for (int k = 0; k < 4; k++)
					{
						int cell[3] = { x, y, z };

						cell[b] -= (k == 0 || k == 3) ? 1 : 0;
						cell[c] -= (k == 0 || k == 1) ? 1 : 0;
						{
							size_t place = (size_t)cell[0] + (size_t)rock->counts[0] * (size_t)cell[1];
							int layer = cell[2] == z ? z & 1 : (z + 1) & 1;
							int edge = edge_of(axis, k == 0 || k == 3 ? 1 : 0, k == 0 || k == 1 ? 1 : 0);

							quad[k] = (cell[2] == z ? here : before)[place] + (uint32_t)sheets[insides[layer][place]].sheets[edge];
						}
					}
					for (int k = 0; k < 6; k++)
					{
						static const int order[6] = { 0, 1, 2, 0, 2, 3 };

						mesh->indices[mesh->index_count++] = quad[order[solid ? k : 5 - k]];
					}
				}
			}
		}
	}
	free(numbers[0]);
	free(numbers[1]);
	free(insides[0]);
	free(insides[1]);
	if (!ok)
	{
		free(cells);
		cells = NULL;
	}
	*cells_out = cells;
	return ok;
}

// x of matrix * x = right (symmetric, 3 x 3)
static bool solve3(const double m[3][3], const double right[3], double x[3])
{
	double c00 = m[1][1] * m[2][2] - m[1][2] * m[2][1];
	double c01 = m[1][2] * m[2][0] - m[1][0] * m[2][2];
	double c02 = m[1][0] * m[2][1] - m[1][1] * m[2][0];
	double determinant = m[0][0] * c00 + m[0][1] * c01 + m[0][2] * c02;

	if (fabs(determinant) < 1e-60)
	{
		return false;
	}
	x[0] = (right[0] * c00 + right[1] * (m[0][2] * m[2][1] - m[0][1] * m[2][2]) + right[2] * (m[0][1] * m[1][2] - m[0][2] * m[1][1])) / determinant;
	x[1] = (right[0] * c01 + right[1] * (m[0][0] * m[2][2] - m[0][2] * m[2][0]) + right[2] * (m[0][2] * m[1][0] - m[0][0] * m[1][2])) / determinant;
	x[2] = (right[0] * c02 + right[1] * (m[0][1] * m[2][0] - m[0][0] * m[2][1]) + right[2] * (m[0][0] * m[1][1] - m[0][1] * m[1][0])) / determinant;
	return true;
}

// Where the surface bends, the vertex goes where the planes through its
// cell's crossings meet: on the edge, not beside it
static bool sharpen(const rock_t *rock, const cell_sheets_t sheets[256], work_mesh_t *mesh, const int32_t (*cells)[4])
{
	float *lengths = calloc(mesh->vertex_count, sizeof(float));
	float (*sums)[3] = calloc(mesh->vertex_count, sizeof(*sums));

	if (lengths == NULL || sums == NULL)
	{
		free(lengths);
		free(sums);
		return rock_error("Out of memory for the edges");
	}
	for (size_t i = 0; i < mesh->index_count; i += 3)
	{
		float normal[3];
		float length;

		triangle_normal(mesh, &mesh->indices[i], normal);
		length = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
		for (int k = 0; k < 3; k++)
		{
			uint32_t v = mesh->indices[i + (size_t)k];

			lengths[v] += length;
			for (int c = 0; c < 3; c++)
			{
				sums[v][c] += normal[c];
			}
		}
	}
	#pragma omp parallel for schedule(dynamic, 512)
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		const int32_t *cell = cells[i];
		float *position = mesh->positions[i];
		double matrix[3][3] = { { 0.03, 0.0, 0.0 }, { 0.0, 0.03, 0.0 }, { 0.0, 0.0, 0.03 } };
		double right[3] = { 0.0, 0.0, 0.0 };
		double move[3];
		int inside = 0;

		if (sqrtf(sums[i][0] * sums[i][0] + sums[i][1] * sums[i][1] + sums[i][2] * sums[i][2]) > 0.992f * lengths[i])
		{
			continue;
		}
		for (int k = 0; k < 8; k++)
		{
			inside |= rock->grid[cell_of(rock, cell[0] + (k & 1), cell[1] + ((k >> 1) & 1), cell[2] + (k >> 2))] < 0.0f ? 1 << k : 0;
		}
		for (int k = 0; k < 8; k++)
		{
			for (int axis = 0; axis < 3; axis++)
			{
				const float nudge = 0.0015f;
				int other = k | (1 << axis);
				float from;
				float to;
				float t;
				float along[3];
				float normal[3];
				float here;
				float length = 1e-12f;
				float off = 0.0f;

				if (other == k || sheets[inside].sheets[edge_of(axis, k >> ((axis + 1) % 3) & 1, k >> ((axis + 2) % 3) & 1)] != cell[3])
				{
					continue;
				}
				from = rock->grid[cell_of(rock, cell[0] + (k & 1), cell[1] + ((k >> 1) & 1), cell[2] + (k >> 2))];
				to = rock->grid[cell_of(rock, cell[0] + (other & 1), cell[1] + ((other >> 1) & 1), cell[2] + (other >> 2))];
				if ((from < 0.0f) == (to < 0.0f))
				{
					continue;
				}
				t = from / (from - to);
				for (int c = 0; c < 3; c++)
				{
					along[c] = rock->low[c] + ((float)cell[c] + (float)((k >> c) & 1) + (c == axis ? t : 0.0f)) * rock->step;
				}
				// (nearer the real crossing, by the formula)
				for (int again = 0; again < 2; again++)
				{
					float value = field(rock, along);
					bool past = (value < 0.0f) != (from < 0.0f);
					float low_t = past ? 0.0f : t;
					float high_t = past ? t : 1.0f;
					float low_value = past ? from : value;
					float high_value = past ? value : to;

					if (low_value != high_value)
					{
						t = fminf(fmaxf(low_t + (high_t - low_t) * low_value / (low_value - high_value), 0.0f), 1.0f);
					}
					along[axis] = rock->low[axis] + ((float)cell[axis] + t) * rock->step;
				}
				here = field(rock, along);
				// (a fin was broken off here: the grid alone knows)
				if (fabsf(here) > rock->step * 0.6f)
				{
					continue;
				}
				for (int c = 0; c < 3; c++)
				{
					float beside[3] = { along[0], along[1], along[2] };

					beside[c] += nudge;
					normal[c] = field(rock, beside) - here;
					length += normal[c] * normal[c];
				}
				length = sqrtf(length);
				for (int c = 0; c < 3; c++)
				{
					normal[c] /= length;
					off += normal[c] * (along[c] - position[c]);
				}
				for (int c = 0; c < 3; c++)
				{
					for (int d = 0; d < 3; d++)
					{
						matrix[c][d] += (double)(normal[c] * normal[d]);
					}
					right[c] += (double)(normal[c] * off);
				}
			}
		}
		if (!solve3((const double (*)[3])matrix, right, move))
		{
			continue;
		}
		for (int c = 0; c < 3; c++)
		{
			float low = rock->low[c] + (float)cell[c] * rock->step;

			position[c] = fminf(fmaxf(position[c] + (float)move[c], low), low + rock->step);
		}
	}
	free(lengths);
	free(sums);
	return true;
}

static uint32_t root_of(uint32_t *parents, uint32_t v)
{
	while (parents[v] != v)
	{
		parents[v] = parents[parents[v]];
		v = parents[v];
	}
	return v;
}

// Its largest piece alone: a twig's end thinner than the grid came out in crumbs
static bool keep_largest(work_mesh_t *mesh)
{
	uint32_t *parents = malloc((mesh->vertex_count + 1) * sizeof(uint32_t));
	uint32_t *sizes = calloc(mesh->vertex_count + 1, sizeof(uint32_t));
	uint32_t best = 0;
	size_t kept = 0;

	if (parents == NULL || sizes == NULL)
	{
		free(parents);
		free(sizes);
		return rock_error("Out of memory for the pieces");
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		parents[i] = (uint32_t)i;
	}
	for (size_t i = 0; i < mesh->index_count; i += 3)
	{
		uint32_t root = root_of(parents, mesh->indices[i]);

		parents[root_of(parents, mesh->indices[i + 1])] = root;
		parents[root_of(parents, mesh->indices[i + 2])] = root;
	}
	for (size_t i = 0; i < mesh->index_count; i += 3)
	{
		uint32_t root = root_of(parents, mesh->indices[i]);

		sizes[root]++;
		best = sizes[root] > sizes[best] ? root : best;
	}
	for (size_t i = 0; i < mesh->index_count; i += 3)
	{
		if (sizes[root_of(parents, mesh->indices[i])] == sizes[best])
		{
			memmove(&mesh->indices[kept], &mesh->indices[i], 3 * sizeof(uint32_t));
			kept += 3;
		}
	}
	mesh->index_count = kept;
	free(parents);
	free(sizes);
	return true;
}

// Wood piece by piece, what is grown together at once: a fence's rods and
// boards touch, and in one mesh they were one lump, that no simplifying took
// apart again
static bool mesh_wood(const rock_t *rock, const cell_sheets_t sheets[256], work_mesh_t *mesh, rock_report_t *report)
{
	bool ok = true;

	memset(mesh, 0, sizeof(*mesh));
	report->pieces = 0;
	for (int first = 0; ok && first < rock->wood_end;)
	{
		rock_t one = *rock;
		work_mesh_t own = { 0 };
		int32_t (*cells)[4] = NULL;
		float high[3];
		size_t count = 1;

		one.step = rock->finest;
		one.wood_first = first;
		one.wood_end = rock->with_bones ? first + 1 : wood_group_end(&rock->wood, first);
		if (rock->with_bones)
		{
			bone_bounds(&rock->bones, first, one.low, high);
		}
		else
		{
			wood_group_bounds(&rock->wood, one.wood_first, one.wood_end, one.low, high);
		}
		for (int k = 0; k < 3; k++)
		{
			one.low[k] *= rock->scale;
			one.counts[k] = (int)((high[k] * rock->scale - one.low[k]) / one.step) + 3;
			count *= (size_t)one.counts[k];
		}
		one.grid = malloc(count * sizeof(float));
		if (one.grid == NULL)
		{
			return rock_error("Out of memory for a piece of wood");
		}
		for (size_t i = 0; i < count; i++)
		{
			one.grid[i] = 1.0f;
		}
		draw_wood(&one);
		ok = mesh_grid(&one, sheets, &own, &cells) && sharpen(&one, sheets, &own, (const int32_t (*)[4])cells)
			&& keep_largest(&own) && work_reserve(mesh, mesh->vertex_count + own.vertex_count, mesh->index_count + own.index_count);
		if (ok)
		{
			memcpy(&mesh->positions[mesh->vertex_count], own.positions, own.vertex_count * sizeof(*own.positions));
			for (size_t i = 0; i < own.index_count; i++)
			{
				mesh->indices[mesh->index_count + i] = (uint32_t)mesh->vertex_count + own.indices[i];
			}
			mesh->vertex_count += own.vertex_count;
			mesh->index_count += own.index_count;
			report->pieces++;
		}
		free(cells);
		free(one.grid);
		work_free(&own);
		first = one.wood_end;
	}
	return ok;
}

// Whether a piece is kept, by its bounds (lowest y, highest y, lowest x,
// highest x) and whether it lies on something
static bool piece_stays(const float of[4], bool rests, float least_size)
{
	float size = fmaxf(of[1] - of[0], of[3] - of[2]);

	return size >= least_size && of[1] > 0.12f && (rests || of[0] <= 0.0f || size > 2.0f);
}

// The mesh's pieces: the crumbs hanging about are dropped, the rest counted
static bool sort_pieces(const rock_t *rock, work_mesh_t *mesh, float least_size, rock_report_t *report)
{
	uint32_t *parents = malloc(mesh->vertex_count * sizeof(uint32_t));
	uint8_t *rests = calloc(mesh->vertex_count, 1);
	float (*bounds)[4] = malloc(mesh->vertex_count * sizeof(*bounds));   // lowest y, highest y, lowest x, highest x
	size_t kept = 0;

	if (parents == NULL || bounds == NULL || rests == NULL)
	{
		free(parents);
		free(bounds);
		free(rests);
		return rock_error("Out of memory for the pieces");
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		parents[i] = (uint32_t)i;
		bounds[i][0] = bounds[i][2] = 1e9f;
		bounds[i][1] = bounds[i][3] = -1e9f;
	}
	for (size_t i = 0; i < mesh->index_count; i += 3)
	{
		uint32_t root = root_of(parents, mesh->indices[i]);

		parents[root_of(parents, mesh->indices[i + 1])] = root;
		parents[root_of(parents, mesh->indices[i + 2])] = root;
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		float *of = bounds[root_of(parents, (uint32_t)i)];

		of[0] = fminf(of[0], mesh->positions[i][1]);
		of[1] = fmaxf(of[1], mesh->positions[i][1]);
		of[2] = fminf(of[2], mesh->positions[i][0]);
		of[3] = fmaxf(of[3], mesh->positions[i][0]);
		// Air right under it, then rock: it lies on something, a crack between
		if (!rests[root_of(parents, (uint32_t)i)])
		{
			float at[3] = { mesh->positions[i][0], mesh->positions[i][1] - rock->step, mesh->positions[i][2] };

			if (grid_at(rock, at) >= 0.0f)
			{
				for (int k = 0; k < 4 && !rests[root_of(parents, (uint32_t)i)]; k++)
				{
					at[1] -= rock->step;
					rests[root_of(parents, (uint32_t)i)] = grid_at(rock, at) < 0.0f ? 1 : 0;
				}
			}
		}
	}
	for (size_t i = 0; i < mesh->index_count; i += 3)
	{
		const float *of = bounds[root_of(parents, mesh->indices[i])];

		// (nor what never comes out of the ground, nor a chip left in the air)
		if (piece_stays(of, rests[root_of(parents, mesh->indices[i])], least_size))
		{
			memmove(&mesh->indices[kept], &mesh->indices[i], 3 * sizeof(uint32_t));
			kept += 3;
		}
	}
	mesh->index_count = kept;
	report->pieces = 0;
	report->floating = 0;
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		const float *of = bounds[i];

		if (parents[i] == (uint32_t)i && piece_stays(of, rests[i], least_size))
		{
			report->pieces++;
			report->floating += of[0] > 0.0f && !rests[i] ? 1 : 0;
		}
	}
	free(parents);
	free(bounds);
	free(rests);
	return true;
}

// ---------------------------------------------------------------------------
// Simplifying: the cheapest edge collapsed, by quadrics, over and over

typedef struct
{
	double a[6];                           // xx xy xz yy yz zz
	double b[3];
	double c;
	double weight;                         // the area it stands for
} quadric_t;

typedef struct
{
	float (*positions)[3];
	quadric_t *quadrics;
	uint32_t *corners;                     // three a triangle; the first ROCK_GONE: gone
	uint32_t *next;                        // a corner's next at the same vertex
	uint32_t *first;                       // a vertex's corners
	uint32_t *last;
	uint8_t *border;                       // on the open foot
	uint32_t *best;                        // the neighbor it goes into cheapest
	double *costs;
	uint32_t *heap;
	uint32_t *places;                      // a vertex's in the heap (ROCK_GONE: not in it)
	size_t heap_count;
	size_t triangle_count;                 // all there were
	size_t alive;
	uint32_t *marks;
	uint32_t mark;
	// A plan's parts: none is simplified away for the others' sake
	uint8_t *parts;                        // each vertex's (NULL: no parts)
	uint8_t *parked;                       // its part has no more to give, at this level
	size_t vertex_count;
	size_t part_alive[ROCK_MAX_PARTS];
	size_t part_first[ROCK_MAX_PARTS];     // what it began with
} collapse_t;

#define ROCK_GONE UINT32_MAX

static void quadric_plane(quadric_t *q, const double n[3], double d, double weight)
{
	q->a[0] += weight * n[0] * n[0];
	q->a[1] += weight * n[0] * n[1];
	q->a[2] += weight * n[0] * n[2];
	q->a[3] += weight * n[1] * n[1];
	q->a[4] += weight * n[1] * n[2];
	q->a[5] += weight * n[2] * n[2];
	q->b[0] += weight * n[0] * d;
	q->b[1] += weight * n[1] * d;
	q->b[2] += weight * n[2] * d;
	q->c += weight * d * d;
}

static void quadric_sum(const quadric_t *p, const quadric_t *q, quadric_t *sum)
{
	for (int k = 0; k < 6; k++)
	{
		sum->a[k] = p->a[k] + q->a[k];
	}
	for (int k = 0; k < 3; k++)
	{
		sum->b[k] = p->b[k] + q->b[k];
	}
	sum->c = p->c + q->c;
	sum->weight = p->weight + q->weight;
}

static double quadric_at(const quadric_t *q, const double x[3])
{
	return q->a[0] * x[0] * x[0] + 2.0 * q->a[1] * x[0] * x[1] + 2.0 * q->a[2] * x[0] * x[2] + q->a[3] * x[1] * x[1] + 2.0 * q->a[4] * x[1] * x[2]
		+ q->a[5] * x[2] * x[2] + 2.0 * (q->b[0] * x[0] + q->b[1] * x[1] + q->b[2] * x[2]) + q->c;
}

// What it costs to make a and b one, and where that one goes
static double pair_cost(const collapse_t *collapse, uint32_t a, uint32_t b, float place[3])
{
	const float *p = collapse->positions[a];
	const float *q = collapse->positions[b];
	double middle[3] = { 0.5 * ((double)p[0] + (double)q[0]), 0.5 * ((double)p[1] + (double)q[1]), 0.5 * ((double)p[2] + (double)q[2]) };
	double length = ((double)p[0] - (double)q[0]) * ((double)p[0] - (double)q[0]) + ((double)p[1] - (double)q[1]) * ((double)p[1] - (double)q[1])
		+ ((double)p[2] - (double)q[2]) * ((double)p[2] - (double)q[2]);
	double at[3] = { middle[0], middle[1], middle[2] };
	quadric_t sum;
	double cost;

	quadric_sum(&collapse->quadrics[a], &collapse->quadrics[b], &sum);
	if (collapse->border[a] != collapse->border[b])
	{
		const float *kept = collapse->border[a] ? p : q;

		at[0] = (double)kept[0];
		at[1] = (double)kept[1];
		at[2] = (double)kept[2];
	}
	else
	{
		// (pulled a little to the middle, or on a flat it could go anywhere)
		double pull = sum.weight * 2e-3 + 1e-14;
		double matrix[3][3] = { { sum.a[0] + pull, sum.a[1], sum.a[2] }, { sum.a[1], sum.a[3] + pull, sum.a[4] }, { sum.a[2], sum.a[4], sum.a[5] + pull } };
		double right[3] = { pull * middle[0] - sum.b[0], pull * middle[1] - sum.b[1], pull * middle[2] - sum.b[2] };
		double solved[3];

		if (solve3((const double (*)[3])matrix, right, solved))
		{
			double off = (solved[0] - middle[0]) * (solved[0] - middle[0]) + (solved[1] - middle[1]) * (solved[1] - middle[1])
				+ (solved[2] - middle[2]) * (solved[2] - middle[2]);

			if (off < length * 2.25)
			{
				memcpy(at, solved, sizeof(at));
			}
		}
	}
	cost = fmax(quadric_at(&sum, at), 0.0);
	for (int k = 0; k < 3; k++)
	{
		place[k] = (float)at[k];
	}
	// (on a flat, the short ones first)
	return cost + 3e-4 * length * length;
}

static void heap_swap(collapse_t *collapse, size_t i, size_t j)
{
	uint32_t held = collapse->heap[i];

	collapse->heap[i] = collapse->heap[j];
	collapse->heap[j] = held;
	collapse->places[collapse->heap[i]] = (uint32_t)i;
	collapse->places[collapse->heap[j]] = (uint32_t)j;
}

static void heap_settle(collapse_t *collapse, size_t i)
{
	while (i > 0 && collapse->costs[collapse->heap[i]] < collapse->costs[collapse->heap[(i - 1) / 2]])
	{
		heap_swap(collapse, i, (i - 1) / 2);
		i = (i - 1) / 2;
	}
	for (;;)
	{
		size_t least = i;

		for (size_t child = 2 * i + 1; child <= 2 * i + 2 && child < collapse->heap_count; child++)
		{
			if (collapse->costs[collapse->heap[child]] < collapse->costs[collapse->heap[least]])
			{
				least = child;
			}
		}
		if (least == i)
		{
			return;
		}
		heap_swap(collapse, i, least);
		i = least;
	}
}

static void heap_remove(collapse_t *collapse, uint32_t v)
{
	size_t i = collapse->places[v];

	if (i == ROCK_GONE)
	{
		return;
	}
	heap_swap(collapse, i, collapse->heap_count - 1);
	collapse->heap_count--;
	collapse->places[v] = ROCK_GONE;
	if (i < collapse->heap_count)
	{
		heap_settle(collapse, i);
	}
}

// Whether a's triangles (but those with b, that go) keep their side when a
// is moved
static bool move_keeps(const collapse_t *collapse, uint32_t a, uint32_t b, const float place[3])
{
	for (uint32_t corner = collapse->first[a]; corner != ROCK_GONE; corner = collapse->next[corner])
	{
		const uint32_t *triangle = &collapse->corners[corner / 3 * 3];
		const float *q;
		const float *r;
		const float *p = collapse->positions[a];
		uint32_t second;
		uint32_t third;
		float edge[3];
		float old_side[3];
		float new_side[3];
		float old_normal[3];
		float new_normal[3];
		float along;
		float old_length;
		float new_length;

		if (triangle[0] == ROCK_GONE)
		{
			continue;
		}
		second = triangle[(corner % 3 + 1) % 3];
		third = triangle[(corner % 3 + 2) % 3];
		if (second == b || third == b)
		{
			continue;
		}
		q = collapse->positions[second];
		r = collapse->positions[third];
		for (int k = 0; k < 3; k++)
		{
			edge[k] = r[k] - q[k];
			old_side[k] = p[k] - q[k];
			new_side[k] = place[k] - q[k];
		}
		for (int k = 0; k < 3; k++)
		{
			int m = (k + 1) % 3;
			int n = (k + 2) % 3;

			old_normal[k] = edge[m] * old_side[n] - edge[n] * old_side[m];
			new_normal[k] = edge[m] * new_side[n] - edge[n] * new_side[m];
		}
		along = old_normal[0] * new_normal[0] + old_normal[1] * new_normal[1] + old_normal[2] * new_normal[2];
		old_length = sqrtf(old_normal[0] * old_normal[0] + old_normal[1] * old_normal[1] + old_normal[2] * old_normal[2]);
		new_length = sqrtf(new_normal[0] * new_normal[0] + new_normal[1] * new_normal[1] + new_normal[2] * new_normal[2]);
		// (nor may one become a sliver)
		if (along < 0.25f * old_length * new_length || new_length < 1e-10f
			|| (new_length < 0.03f * (edge[0] * edge[0] + edge[1] * edge[1] + edge[2] * edge[2]) && new_length < 0.5f * old_length))
		{
			return false;
		}
	}
	return true;
}

// Whether a and b can be made one and the surface stay a surface
static bool pair_fits(collapse_t *collapse, uint32_t a, uint32_t b, const float place[3])
{
	int shared_triangles = 0;
	int shared_neighbors = 0;

	collapse->mark += 2;
	for (uint32_t corner = collapse->first[a]; corner != ROCK_GONE; corner = collapse->next[corner])
	{
		const uint32_t *triangle = &collapse->corners[corner / 3 * 3];

		if (triangle[0] != ROCK_GONE)
		{
			uint32_t second = triangle[(corner % 3 + 1) % 3];
			uint32_t third = triangle[(corner % 3 + 2) % 3];

			shared_triangles += second == b || third == b ? 1 : 0;
			collapse->marks[second] = collapse->mark;
			collapse->marks[third] = collapse->mark;
		}
	}
	for (uint32_t corner = collapse->first[b]; corner != ROCK_GONE; corner = collapse->next[corner])
	{
		const uint32_t *triangle = &collapse->corners[corner / 3 * 3];

		if (triangle[0] == ROCK_GONE)
		{
			continue;
		}
		for (uint32_t k = 1; k < 3; k++)
		{
			uint32_t neighbor = triangle[(corner % 3 + k) % 3];

			if (collapse->marks[neighbor] == collapse->mark)
			{
				collapse->marks[neighbor] = collapse->mark + 1;
				shared_neighbors++;
			}
		}
	}
	if (shared_triangles == 0 || shared_triangles > 2 || shared_neighbors != shared_triangles
		|| (collapse->border[a] && collapse->border[b] && shared_triangles != 1))
	{
		return false;
	}
	return move_keeps(collapse, a, b, place) && move_keeps(collapse, b, a, place);
}

// The neighbor v goes into cheapest (with fits: of those it can go into)
static void find_best(collapse_t *collapse, uint32_t v, bool fits)
{
	double best_cost = INFINITY;
	uint32_t best = ROCK_GONE;

	for (uint32_t corner = collapse->first[v]; corner != ROCK_GONE; corner = collapse->next[corner])
	{
		const uint32_t *triangle = &collapse->corners[corner / 3 * 3];
		uint32_t neighbor;
		float place[3];
		double cost;

		if (triangle[0] == ROCK_GONE)
		{
			continue;
		}
		// (the next corner's alone: the one before is some other triangle's next, or finds v itself)
		neighbor = triangle[(corner % 3 + 1) % 3];
		cost = pair_cost(collapse, v, neighbor, place);
		if (cost < best_cost && (!fits || pair_fits(collapse, v, neighbor, place)))
		{
			best_cost = cost;
			best = neighbor;
		}
	}
	collapse->best[v] = best;
	collapse->costs[v] = best_cost;
}

static void collapse_destroy(collapse_t *collapse)
{
	free(collapse->positions);
	free(collapse->quadrics);
	free(collapse->corners);
	free(collapse->next);
	free(collapse->first);
	free(collapse->last);
	free(collapse->border);
	free(collapse->best);
	free(collapse->costs);
	free(collapse->heap);
	free(collapse->places);
	free(collapse->marks);
	free(collapse->parts);
	free(collapse->parked);
	memset(collapse, 0, sizeof(*collapse));
}

// Takes the mesh's positions and indices over
static bool collapse_create(collapse_t *collapse, work_mesh_t *mesh, rock_report_t *report)
{
	size_t vertices = mesh->vertex_count;

	memset(collapse, 0, sizeof(*collapse));
	collapse->positions = mesh->positions;
	collapse->corners = mesh->indices;
	collapse->triangle_count = mesh->index_count / 3;
	collapse->alive = collapse->triangle_count;
	collapse->quadrics = calloc(vertices, sizeof(quadric_t));
	collapse->next = malloc(mesh->index_count * sizeof(uint32_t));
	collapse->first = malloc(vertices * sizeof(uint32_t));
	collapse->last = malloc(vertices * sizeof(uint32_t));
	collapse->border = calloc(vertices, 1);
	collapse->best = malloc(vertices * sizeof(uint32_t));
	collapse->costs = malloc(vertices * sizeof(double));
	collapse->heap = malloc(vertices * sizeof(uint32_t));
	collapse->places = malloc(vertices * sizeof(uint32_t));
	collapse->marks = calloc(vertices, sizeof(uint32_t));
	memset(mesh, 0, sizeof(*mesh));
	if (collapse->quadrics == NULL || collapse->next == NULL || collapse->first == NULL || collapse->last == NULL || collapse->border == NULL
		|| collapse->best == NULL || collapse->costs == NULL || collapse->heap == NULL || collapse->places == NULL || collapse->marks == NULL)
	{
		collapse_destroy(collapse);
		return rock_error("Out of memory for simplifying");
	}
	for (size_t v = 0; v < vertices; v++)
	{
		collapse->first[v] = ROCK_GONE;
		collapse->last[v] = ROCK_GONE;
		collapse->places[v] = ROCK_GONE;
	}
	for (size_t i = 0; i < collapse->triangle_count * 3; i++)
	{
		uint32_t v = collapse->corners[i];

		collapse->next[i] = ROCK_GONE;
		if (collapse->first[v] == ROCK_GONE)
		{
			collapse->first[v] = (uint32_t)i;
		}
		else
		{
			collapse->next[collapse->last[v]] = (uint32_t)i;
		}
		collapse->last[v] = (uint32_t)i;
	}
	for (size_t t = 0; t < collapse->triangle_count; t++)
	{
		const uint32_t *triangle = &collapse->corners[t * 3];
		work_mesh_t view = { .positions = collapse->positions };
		float normal[3];
		double unit[3];
		double length;
		double d;

		triangle_normal(&view, triangle, normal);
		length = sqrt((double)normal[0] * (double)normal[0] + (double)normal[1] * (double)normal[1] + (double)normal[2] * (double)normal[2]);
		if (length > 1e-14)
		{
			const float *p = collapse->positions[triangle[0]];

			for (int k = 0; k < 3; k++)
			{
				unit[k] = (double)normal[k] / length;
			}
			d = -(unit[0] * (double)p[0] + unit[1] * (double)p[1] + unit[2] * (double)p[2]);
			for (int k = 0; k < 3; k++)
			{
				quadric_plane(&collapse->quadrics[triangle[k]], unit, d, length / 6.0);
				collapse->quadrics[triangle[k]].weight += length / 6.0;
			}
		}
		// Its edges that are no other's: the foot's, held where they are by
		// a plane upright on them (any other is a hole)
		for (int k = 0; k < 3; k++)
		{
			uint32_t a = triangle[k];
			uint32_t b = triangle[(k + 1) % 3];
			int sides = 0;

			for (uint32_t corner = collapse->first[a]; corner != ROCK_GONE; corner = collapse->next[corner])
			{
				const uint32_t *other = &collapse->corners[corner / 3 * 3];

				sides += other[(corner % 3 + 1) % 3] == b || other[(corner % 3 + 2) % 3] == b ? 1 : 0;
			}
			if (sides > 2)
			{
				report->tangled_edges++;
			}
			if (sides == 1)
			{
				const float *p = collapse->positions[a];
				const float *q = collapse->positions[b];
				double along[3] = { (double)q[0] - (double)p[0], (double)q[1] - (double)p[1], (double)q[2] - (double)p[2] };
				double wall[3];
				double wall_length;

				report->open_edges += p[1] > GRID_FOOT + 0.2f ? 1 : 0;
				collapse->border[a] = 1;
				collapse->border[b] = 1;
				if (length <= 1e-14)
				{
					continue;
				}
				wall[0] = along[1] * unit[2] - along[2] * unit[1];
				wall[1] = along[2] * unit[0] - along[0] * unit[2];
				wall[2] = along[0] * unit[1] - along[1] * unit[0];
				wall_length = sqrt(wall[0] * wall[0] + wall[1] * wall[1] + wall[2] * wall[2]);
				if (wall_length > 1e-12)
				{
					for (int c = 0; c < 3; c++)
					{
						wall[c] /= wall_length;
					}
					d = -(wall[0] * (double)p[0] + wall[1] * (double)p[1] + wall[2] * (double)p[2]);
					// (loosely: it is under the ground)
					quadric_plane(&collapse->quadrics[a], wall, d, wall_length * wall_length * 0.2);
					quadric_plane(&collapse->quadrics[b], wall, d, wall_length * wall_length * 0.2);
				}
			}
		}
	}
	report->tangled_edges /= 2;
	#pragma omp parallel for schedule(dynamic, 1024)
	for (size_t v = 0; v < vertices; v++)
	{
		find_best(collapse, (uint32_t)v, false);
	}
	for (size_t v = 0; v < vertices; v++)
	{
		if (collapse->first[v] != ROCK_GONE)
		{
			collapse->places[v] = (uint32_t)collapse->heap_count;
			collapse->heap[collapse->heap_count++] = (uint32_t)v;
		}
	}
	for (size_t i = collapse->heap_count / 2 + 1; i-- > 0;)
	{
		if (i < collapse->heap_count)
		{
			heap_settle(collapse, i);
		}
	}
	return true;
}

// On down to so many triangles
// Whose each vertex is, of a plan's parts
static bool collapse_share(collapse_t *collapse, const rock_plan_t *plan, size_t vertices)
{
	if (plan->part_count == 0)
	{
		return true;
	}
	collapse->vertex_count = vertices;
	collapse->parts = calloc(vertices, 1);
	collapse->parked = calloc(vertices, 1);
	if (collapse->parts == NULL || collapse->parked == NULL)
	{
		return rock_error("Out of memory for the parts");
	}
	for (size_t v = 0; v < vertices; v++)
	{
		collapse->parts[v] = (uint8_t)rock_part_at(plan, collapse->positions[v][0], collapse->positions[v][2]);
	}
	for (size_t t = 0; t < collapse->triangle_count; t++)
	{
		collapse->part_first[collapse->parts[collapse->corners[t * 3]]]++;
	}
	memcpy(collapse->part_alive, collapse->part_first, sizeof(collapse->part_alive));
	return true;
}

int rock_part_at(const rock_plan_t *plan, float x, float z)
{
	float nearest = INFINITY;
	int of = 0;

	for (int p = 0; p < plan->part_count; p++)
	{
		const float *bounds = plan->parts[p].bounds;
		float off_x = fmaxf(fmaxf(bounds[0] * plan->scale - x, x - bounds[1] * plan->scale), 0.0f);
		float off_z = fmaxf(fmaxf(bounds[2] * plan->scale - z, z - bounds[3] * plan->scale), 0.0f);

		if (off_x * off_x + off_z * off_z < nearest)
		{
			nearest = off_x * off_x + off_z * off_z;
			of = p;
		}
	}
	return of;
}

static void collapse_to(collapse_t *collapse, size_t triangles)
{
	// (a lower target: they have some to give again)
	for (size_t v = 0; collapse->parts != NULL && v < collapse->vertex_count; v++)
	{
		if (collapse->parked[v] != 0 && collapse->places[v] != ROCK_GONE)
		{
			find_best(collapse, (uint32_t)v, false);
			heap_settle(collapse, collapse->places[v]);
		}
		collapse->parked[v] = 0;
	}
	while (collapse->alive > triangles && collapse->heap_count > 0)
	{
		uint32_t a = collapse->heap[0];
		uint32_t b = collapse->best[a];
		float place[3];
		quadric_t sum;

		if (b == ROCK_GONE || collapse->costs[a] == INFINITY)
		{
			return;
		}
		if (collapse->parts != NULL)
		{
			// (by how much of the surface is its)
			int part = collapse->parts[a];

			if ((double)collapse->part_alive[part] < 0.6 * (double)triangles * (double)collapse->part_first[part] / (double)collapse->triangle_count)
			{
				collapse->parked[a] = 1;
				collapse->costs[a] = INFINITY;
				heap_settle(collapse, collapse->places[a]);
				continue;
			}
		}
		pair_cost(collapse, a, b, place);
		if (!pair_fits(collapse, a, b, place))
		{
			// The next best it can really go into (none: until its
			// neighbors change)
			find_best(collapse, a, true);
			heap_settle(collapse, collapse->places[a]);
			continue;
		}
		quadric_sum(&collapse->quadrics[a], &collapse->quadrics[b], &sum);
		collapse->quadrics[a] = sum;
		memcpy(collapse->positions[a], place, sizeof(place));
		collapse->border[a] |= collapse->border[b];
		// b's corners are a's now, the triangles with both gone
		for (uint32_t corner = collapse->first[b]; corner != ROCK_GONE; corner = collapse->next[corner])
		{
			uint32_t *triangle = &collapse->corners[corner / 3 * 3];

			if (triangle[0] == ROCK_GONE)
			{
				continue;
			}
			if (triangle[0] == a || triangle[1] == a || triangle[2] == a)
			{
				triangle[0] = ROCK_GONE;
				collapse->alive--;
				collapse->part_alive[collapse->parts != NULL ? collapse->parts[a] : 0]--;
				continue;
			}
			triangle[corner % 3] = a;
		}
		collapse->next[collapse->last[a]] = collapse->first[b];
		collapse->last[a] = collapse->last[b];
		collapse->first[b] = ROCK_GONE;
		heap_remove(collapse, b);
		// (the gone corners out of its list: walked again and again)
		{
			uint32_t *link = &collapse->first[a];
			uint32_t kept = ROCK_GONE;

			while (*link != ROCK_GONE)
			{
				if (collapse->corners[*link / 3 * 3] == ROCK_GONE)
				{
					*link = collapse->next[*link];
				}
				else
				{
					kept = *link;
					link = &collapse->next[*link];
				}
			}
			collapse->last[a] = kept;
		}
		if (collapse->first[a] == ROCK_GONE)
		{
			heap_remove(collapse, a);
			continue;
		}
		find_best(collapse, a, false);
		heap_settle(collapse, collapse->places[a]);
		for (uint32_t corner = collapse->first[a]; corner != ROCK_GONE; corner = collapse->next[corner])
		{
			const uint32_t *triangle = &collapse->corners[corner / 3 * 3];

			for (uint32_t k = 1; k < 3; k++)
			{
				uint32_t neighbor = triangle[(corner % 3 + k) % 3];

				if (collapse->places[neighbor] == ROCK_GONE)
				{
					continue;
				}
				if (collapse->best[neighbor] == a || collapse->best[neighbor] == b || collapse->best[neighbor] == ROCK_GONE)
				{
					find_best(collapse, neighbor, false);
				}
				else
				{
					double cost = pair_cost(collapse, neighbor, a, place);

					if (cost >= collapse->costs[neighbor])
					{
						continue;
					}
					collapse->costs[neighbor] = cost;
					collapse->best[neighbor] = a;
				}
				heap_settle(collapse, collapse->places[neighbor]);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// The levels, as the game's vertices

// How open a point is to the sky, and how much in a crevice: rays through
// the grid
static void weather(const rock_t *rock, object_file_vertex_t *vertex)
{
	const float *normal = vertex->normal;
	float open = 0.0f;
	float total = 0.0f;
	float crevice = 0.0f;
	// (the ground: lower where the point itself is under its level, a slope having laid it bare)
	float ground = fminf(0.0f, vertex->position[1] - 0.25f);

	for (int r = 0; r < 32; r++)
	{
		float up = 1.0f - 2.0f * ((float)r + 0.5f) / 32.0f;
		float turn = 2.399963f * (float)r;
		float flat = sqrtf(1.0f - up * up);
		float ray[3] = { flat * cosf(turn), up, flat * sinf(turn) };
		float facing = ray[0] * normal[0] + ray[1] * normal[1] + ray[2] * normal[2];
		bool blocked = false;

		if (facing <= 0.05f)
		{
			continue;
		}
		for (float t = 0.09f; t < 5.0f && !blocked; t *= 1.35f)
		{
			float at[3];

			for (int k = 0; k < 3; k++)
			{
				at[k] = vertex->position[k] + normal[k] * rock->step * 1.5f + ray[k] * t;
			}
			blocked = at[1] < ground || grid_at(rock, at) < 0.0f;
			if (blocked && t < 0.35f)
			{
				crevice += facing;
			}
		}
		total += facing;
		open += blocked ? 0.0f : facing;
	}
	vertex->tangent[0] = total > 0.0f ? crevice / total : 0.0f;
	vertex->tangent[2] = total > 0.0f ? open / total : 1.0f;
	vertex->tangent[3] = 1.0f;
}

static int compare_floats(const void *a, const void *b)
{
	float x = *(const float *)a;
	float y = *(const float *)b;

	return x < y ? -1 : (x > y ? 1 : 0);
}

// Adds what is left of the collapse to the mesh as one more level: a vertex
// for each way the surface faces there (its edges stay sharp)
static bool add_level(const rock_t *rock, const collapse_t *collapse, prop_mesh_t *mesh, int level, float *error_out)
{
	size_t corners = collapse->alive * 3;
	uint32_t *indices = realloc(mesh->indices, (mesh->index_count + corners) * sizeof(uint32_t));
	object_file_vertex_t *vertices;
	float (*faces)[3] = malloc(collapse->triangle_count * sizeof(*faces));
	uint32_t *made = malloc(collapse->triangle_count * 3 * sizeof(uint32_t));
	float *errors = malloc(collapse->alive * sizeof(float));
	work_mesh_t view = { .positions = collapse->positions };
	size_t first_vertex = mesh->vertex_count;
	size_t count = 0;

	if (indices != NULL)
	{
		mesh->indices = indices;
		mesh->index_capacity = mesh->index_count + corners;
	}
	vertices = realloc(mesh->vertices, (mesh->vertex_count + corners) * sizeof(*vertices));
	if (vertices != NULL)
	{
		mesh->vertices = vertices;
		mesh->vertex_capacity = mesh->vertex_count + corners;
	}
	if (indices == NULL || vertices == NULL || faces == NULL || made == NULL || errors == NULL)
	{
		free(faces);
		free(made);
		free(errors);
		return rock_error("Out of memory for level %d", level);
	}
	for (size_t t = 0; t < collapse->triangle_count; t++)
	{
		if (collapse->corners[t * 3] != ROCK_GONE)
		{
			triangle_normal(&view, &collapse->corners[t * 3], faces[t]);
			made[t * 3] = made[t * 3 + 1] = made[t * 3 + 2] = ROCK_GONE;
		}
	}
	for (size_t t = 0; t < collapse->triangle_count; t++)
	{
		if (collapse->corners[t * 3] == ROCK_GONE)
		{
			continue;
		}
		for (size_t k = 0; k < 3; k++)
		{
			uint32_t v = collapse->corners[t * 3 + k];
			const float *own = faces[t];
			float own_length = sqrtf(own[0] * own[0] + own[1] * own[1] + own[2] * own[2]) + 1e-20f;
			float sum[3] = { 0.0f, 0.0f, 0.0f };
			float length;
			uint32_t same = ROCK_GONE;

			for (uint32_t corner = collapse->first[v]; corner != ROCK_GONE; corner = collapse->next[corner])
			{
				const float *other = faces[corner / 3];
				float other_length;

				if (collapse->corners[corner / 3 * 3] == ROCK_GONE)
				{
					continue;
				}
				other_length = sqrtf(other[0] * other[0] + other[1] * other[1] + other[2] * other[2]) + 1e-20f;
				// (within some 37 degrees)
				if (own[0] * other[0] + own[1] * other[1] + own[2] * other[2] > 0.8f * own_length * other_length)
				{
					for (int c = 0; c < 3; c++)
					{
						sum[c] += other[c];
					}
				}
			}
			length = sqrtf(sum[0] * sum[0] + sum[1] * sum[1] + sum[2] * sum[2]) + 1e-20f;
			// (one of its made vertices facing the same way does)
			for (uint32_t corner = collapse->first[v]; corner != ROCK_GONE && same == ROCK_GONE; corner = collapse->next[corner])
			{
				if (collapse->corners[corner / 3 * 3] != ROCK_GONE && made[corner] != ROCK_GONE)
				{
					const float *normal = mesh->vertices[made[corner]].normal;

					if (normal[0] * sum[0] + normal[1] * sum[1] + normal[2] * sum[2] > 0.985f * length)
					{
						same = made[corner];
					}
				}
			}
			if (same == ROCK_GONE)
			{
				object_file_vertex_t *vertex = &mesh->vertices[mesh->vertex_count];

				memset(vertex, 0, sizeof(*vertex));
				memcpy(vertex->position, collapse->positions[v], sizeof(vertex->position));
				for (int c = 0; c < 3; c++)
				{
					vertex->normal[c] = sum[c] / length;
				}
				same = (uint32_t)mesh->vertex_count++;
			}
			made[t * 3 + k] = same;
			mesh->indices[mesh->index_count++] = same;
		}
		// How far its middle is off the real surface
		{
			float middle[3];

			for (int c = 0; c < 3; c++)
			{
				middle[c] = (collapse->positions[collapse->corners[t * 3]][c] + collapse->positions[collapse->corners[t * 3 + 1]][c]
					+ collapse->positions[collapse->corners[t * 3 + 2]][c]) / 3.0f;
			}
			// (wood's sides go on into each other)
			errors[count++] = rock->with_wood ? fminf(scaled_off(rock, middle), fabsf(field(rock, middle))) : fabsf(field(rock, middle));
		}
	}
	// An edge: its neighbors all lie behind it
	{
		float *behind = calloc(mesh->vertex_count - first_vertex, sizeof(float));
		float *around = calloc(mesh->vertex_count - first_vertex, sizeof(float));

		if (behind != NULL && around != NULL)
		{
			for (size_t i = mesh->index_count - corners; i < mesh->index_count; i++)
			{
				size_t of = i - (mesh->index_count - corners);
				uint32_t v = mesh->indices[i];
				const object_file_vertex_t *from = &mesh->vertices[v];
				const object_file_vertex_t *to = &mesh->vertices[mesh->indices[i - of % 3 + (of + 1) % 3]];
				float along[3] = { to->position[0] - from->position[0], to->position[1] - from->position[1], to->position[2] - from->position[2] };
				float length = sqrtf(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]) + 1e-12f;

				behind[v - first_vertex] -= (along[0] * from->normal[0] + along[1] * from->normal[1] + along[2] * from->normal[2]) / length;
				around[v - first_vertex] += 1.0f;
			}
			for (size_t v = first_vertex; v < mesh->vertex_count; v++)
			{
				mesh->vertices[v].tangent[1] = fminf(fmaxf(behind[v - first_vertex] / fmaxf(around[v - first_vertex], 1.0f) * 2.5f - 0.1f, 0.0f), 1.0f);
			}
		}
		free(behind);
		free(around);
	}
	#pragma omp parallel for schedule(dynamic, 1024)
	for (size_t v = first_vertex; v < mesh->vertex_count; v++)
	{
		weather(rock, &mesh->vertices[v]);
	}
	qsort(errors, count, sizeof(float), compare_floats);
	*error_out = count > 0 ? errors[count * 99 / 100] : 0.0f;
	free(faces);
	free(made);
	free(errors);
	return true;
}

static float surface_distance(const void *context, const float at[3])
{
	return field(context, at);
}

// (a fin's; a block is one bed, its own tone)
static void surface_look(const void *context, const float at[3], rock_told_t *told)
{
	const rock_t *rock = context;
	float nearest = 0.6f;

	*told = (rock_told_t){ .fresh = 0.35f };
	if (rock->with_wood)
	{
		float in_plan[3] = { at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale };

		if (rock->with_bones)
		{
			bones_look(&rock->bones, in_plan, told);
			return;
		}
		wood_look(&rock->wood, in_plan, told);
		return;
	}
	if (rock->with_crag && fabsf(scaled_crag(rock, at)) < 0.08f)
	{
		float in_plan[3] = { at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale };

		crag_look(&rock->crag, in_plan, told);
		return;
	}
	for (int i = 0; i < rock->boulder_count; i++)
	{
		float distance = fabsf(scaled_boulder(rock, &rock->boulders[i], at));

		if (distance < nearest)
		{
			float in_plan[3] = { at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale };

			nearest = distance;
			boulder_look(&rock->boulders[i], in_plan, told);
		}
	}
	for (int i = 0; i < rock->fin_count; i++)
	{
		float distance = fabsf(scaled_fin(rock, &rock->fins[i], at[0], at[1], at[2]));

		if (distance < nearest)
		{
			nearest = distance;
			fin_look(&rock->fins[i], at[0] / rock->scale, at[1] / rock->scale, at[2] / rock->scale, &told->tone, &told->fresh, &told->crack);
		}
	}
}

static bool surface_solid(const void *context, const float at[3])
{
	return grid_at(context, at) < 0.0f;
}

// ---------------------------------------------------------------------------

static double seconds_now(void)
{
	struct timespec now;

	timespec_get(&now, TIME_UTC);
	return (double)now.tv_sec + (double)now.tv_nsec * 1e-9;
}

static void say(const rock_settings_t *settings, double *since, const char *what)
{
	double now = seconds_now();

	if (settings->verbose)
	{
		fprintf(stderr, "  %-12s %6.2f s\n", what, now - *since);
	}
	*since = now;
}

void rock_settings_defaults(rock_settings_t *settings)
{
	memset(settings, 0, sizeof(*settings));
	settings->step = 0.03f;
	settings->triangles[0] = 300000;
	settings->triangles[1] = 100000;
	settings->triangles[2] = 30000;
	settings->triangles[3] = 10000;
}

bool rock_grow(const rock_plan_t *plan, const rock_settings_t *settings, prop_mesh_t *mesh_out, rock_textures_t *textures_out, rock_report_t *report_out)
{
	rock_t rock = { 0 };
	work_mesh_t work = { 0 };
	collapse_t collapse = { 0 };
	rock_report_t report = { 0 };
	int32_t (*cells)[4] = NULL;
	cell_sheets_t sheets[256];
	double since = seconds_now();
	bool fins_ok = true;
	bool ok;

	memset(mesh_out, 0, sizeof(*mesh_out));
	memset(textures_out, 0, sizeof(*textures_out));
	if (plan->planks && plan->planks_sheet == PLANKS_HOUSEHOLD)
	{
		if (plan->item_count == 0 || plan->wood_count > 0 || plan->tent_count > 0 || plan->thing_count > 0 || plan->machine_count > 0)
		{
			return rock_error("A sheet of household things is for its items alone, one at least");
		}
		if (!household_grow(plan->items, plan->item_count, settings->texture_size > 0 ? settings->texture_size : 2048, mesh_out, textures_out, report_out->triangles, report_out->errors))
		{
			return rock_error("Out of memory for the household things");
		}
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		report_out->pieces = plan->item_count;
		report_out->meshed_triangles = report_out->triangles[0];
		return true;
	}
	if (plan->planks && (plan->planks_sheet == PLANKS_TIRES || plan->planks_sheet == PLANKS_ROAD))
	{
		bool road = plan->planks_sheet == PLANKS_ROAD;

		if (plan->litter_count == 0 || plan->wood_count > 0 || plan->tent_count > 0 || plan->thing_count > 0 || plan->machine_count > 0 || plan->item_count > 0)
		{
			return rock_error("A sheet of tires, or of road, is for its litter alone, one at least");
		}
		for (int k = 0; k < plan->litter_count; k++)
		{
			if (litter_of_road(plan->litter[k].kind) != road)
			{
				return rock_error("A tire on the road's sheet, or a piece of road on the tires'");
			}
		}
		if (!roadside_grow(road, plan->litter, plan->litter_count, settings->texture_size > 0 ? settings->texture_size : 2048, mesh_out, textures_out, report_out->triangles, report_out->errors))
		{
			return rock_error("Out of memory for what lies along the road");
		}
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		report_out->pieces = plan->litter_count;
		report_out->meshed_triangles = report_out->triangles[0];
		return true;
	}
	if (plan->planks && plan->planks_sheet == PLANKS_MASTS)
	{
		if (plan->mast_count == 0 || plan->wood_count > 0 || plan->tent_count > 0 || plan->thing_count > 0 || plan->machine_count > 0 || plan->item_count > 0 || plan->litter_count > 0)
		{
			return rock_error("A sheet of masts is for them alone, one at least");
		}
		if (!masts_grow(plan->masts, plan->mast_count, settings->texture_size > 0 ? settings->texture_size : 2048, mesh_out, textures_out, report_out->triangles, report_out->errors))
		{
			return rock_error("Out of memory for the masts");
		}
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		report_out->pieces = plan->mast_count;
		report_out->meshed_triangles = report_out->triangles[0];
		return true;
	}
	if (plan->planks && plan->planks_sheet == PLANKS_MACHINES)
	{
		if (plan->machine_count == 0 || plan->wood_count > 0 || plan->tent_count > 0 || plan->thing_count > 0)
		{
			return rock_error("A sheet of machines is for them alone, one at least");
		}
		if (!machines_grow(plan->machines, plan->machine_count, settings->texture_size > 0 ? settings->texture_size : 2048, mesh_out, textures_out, report_out->triangles, report_out->errors))
		{
			return rock_error("Out of memory for the machines");
		}
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		report_out->pieces = plan->machine_count;
		report_out->meshed_triangles = report_out->triangles[0];
		return true;
	}
	if (plan->planks && plan->planks_sheet == PLANKS_GOODS)
	{
		if (plan->thing_count == 0 || plan->wood_count > 0 || plan->tent_count > 0)
		{
			return rock_error("A sheet of goods is for things alone, one at least");
		}
		if (!goods_grow(plan->things, plan->thing_count, settings->texture_size > 0 ? settings->texture_size : 2048, mesh_out, textures_out, report_out->triangles, report_out->errors))
		{
			return rock_error("Out of memory for the things");
		}
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		report_out->pieces = plan->thing_count;
		report_out->meshed_triangles = report_out->triangles[0];
		return true;
	}
	if (plan->planks && plan->planks_sheet >= PLANKS_CANVAS)
	{
		if (plan->tent_count == 0 || plan->wood_count > 0)
		{
			return rock_error("A sheet of cloth is for tents alone, one at least");
		}
		if (!tents_grow(plan->planks_sheet, plan->tents, plan->tent_count, settings->texture_size > 0 ? settings->texture_size : 2048, mesh_out, textures_out, report_out->triangles, report_out->errors))
		{
			return rock_error("Out of memory for the tents");
		}
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		report_out->pieces = plan->tent_count;
		report_out->meshed_triangles = report_out->triangles[0];
		return true;
	}
	if (plan->planks)
	{
		int size = settings->texture_size > 0 ? settings->texture_size : 2048;
		bool round = plan->planks_sheet == PLANKS_POLES || plan->planks_sheet == PLANKS_WATTLE;

		for (int i = 0; i < plan->wood_count; i++)
		{
			if (plan->wood[i].board == round)
			{
				return rock_error(round ? "A sheet of poles is for limbs alone: the plan has boards" : "A sheet of planks is for boards alone: the plan has limbs");
			}
		}
		if (plan->wood_count == 0)
		{
			return rock_error("The plan has no wood for its sheet");
		}
		if (round ? !poles_grow(plan->planks_sheet, plan->wood, plan->wood_count, plan->nails, plan->nail_count, size, mesh_out, textures_out, report_out->triangles, report_out->errors)
			: !planks_grow(plan->planks_sheet, plan->wood, plan->wood_count, size, mesh_out, textures_out, report_out->triangles, report_out->errors))
		{
			return rock_error("Out of memory for the wood");
		}
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		report_out->pieces = plan->wood_count;
		report_out->meshed_triangles = report_out->triangles[0];
		return true;
	}
	sheets_create(sheets);
	rock.scale = plan->scale;
	rock.blocks = calloc(MAX_BLOCKS, sizeof(block_t));
	if (rock.blocks == NULL)
	{
		return rock_error("Out of memory");
	}
	for (int i = 0; i < plan->fin_count; i++)
	{
		if (!fin_create(&rock.fins[rock.fin_count++], &plan->fins[i]))
		{
			rock_error("Out of memory for fin '%s'", plan->fins[i].name);
			fins_ok = false;
		}
	}
	for (int i = 0; i < plan->stack_count; i++)
	{
		add_stack(&rock, &plan->stacks[i]);
	}
	for (int i = 0; i < plan->loose_count; i++)
	{
		add_loose(&rock, &plan->loose[i]);
	}
	for (int i = 0; i < plan->ring_count; i++)
	{
		add_ring(&rock, &plan->rings[i]);
	}
	if (plan->with_crag)
	{
		rock.with_crag = true;
		if (!crag_create(&rock.crag, &plan->crag))
		{
			rock_error("Out of memory for crag '%s'", plan->crag.name);
			fins_ok = false;
		}
	}
	if (plan->wood_count > 0)
	{
		rock.with_wood = true;
		if (!wood_create(&rock.wood, plan->wood, plan->wood_count, plan->nails, plan->nail_count))
		{
			rock_error("Out of memory for the wood");
			fins_ok = false;
		}
		rock.wood_end = rock.wood.piece_count;
	}
	if (plan->bones.bone_count > 0)
	{
		rock.with_wood = rock.with_bones = true;
		if (plan->wood_count > 0 || plan->stone != ROCK_WOOD)
		{
			rock_error("Bones are for a plan of their own, its stone wood");
			fins_ok = false;
		}
		else if (!bones_create(&rock.bones, &plan->bones))
		{
			rock_error("Out of memory for the bones");
			fins_ok = false;
		}
		rock.wood_end = rock.bones.bone_count;
	}
	for (int i = 0; i < plan->boulder_count; i++)
	{
		boulder_create(&rock.boulders[rock.boulder_count++], &plan->boulders[i]);
	}
	ok = fins_ok && (rock.block_count + rock.fin_count + rock.boulder_count > 0 || rock.with_wood || rock.with_crag || rock_error("The plan has nothing in it"));
	if (ok && rock.block_count >= MAX_BLOCKS)
	{
		ok = rock_error("Over %d blocks", MAX_BLOCKS);
	}
	rock.finest = settings->step;
	// (wood is meshed on grids of its own: this one is for the light alone)
	ok = ok && grid_create(&rock, settings->step * (rock.with_bones ? BONE_LIGHT_STEP : rock.with_wood ? WOOD_LIGHT_STEP : 1.0f));
	if (ok)
	{
		report.blocks = rock.block_count;
		for (int i = 0; i < rock.block_count; i++)
		{
			if (!rock.blocks[i].loose)
			{
				chip_block(&rock.blocks[i]);
			}
			draw_block(&rock, &rock.blocks[i]);
		}
		for (int i = 0; i < rock.fin_count; i++)
		{
			draw_fin(&rock, &rock.fins[i]);
		}
		roughen(&rock);
		if (rock.with_crag)
		{
			draw_crag(&rock);
		}
		if (rock.with_wood)
		{
			draw_wood(&rock);
		}
		for (int i = 0; i < rock.boulder_count; i++)
		{
			draw_boulder(&rock, &rock.boulders[i]);
		}
		say(settings, &since, "blocks");
		// (a crag's thin wedges are flat faces meeting: broken off cell by cell
		// they had ragged ends)
		ok = (rock.with_crag || rock.with_wood || rock.boulder_count > 0 || break_fins(&rock, THINNEST)) && fill_hollows(&rock);
		say(settings, &since, "hollows");
	}
	find_nears(&rock);
	ok = ok && (rock.with_wood ? mesh_wood(&rock, sheets, &work, &report) : mesh_grid(&rock, sheets, &work, &cells));
	if (ok)
	{
		ok = rock.with_wood || sharpen(&rock, sheets, &work, (const int32_t (*)[4])cells);
		ok = ok && (rock.with_wood || sort_pieces(&rock, &work, 0.25f, &report));
		report.meshed_triangles = work.index_count / 3;
		say(settings, &since, "mesh");
	}
	free(cells);
	ok = ok && (work.index_count > 0 || rock_error("Nothing of it is over the ground"));
	{
		size_t vertices = work.vertex_count;

		ok = ok && collapse_create(&collapse, &work, &report) && collapse_share(&collapse, plan, vertices);
	}
	if (ok)
	{
		prop_material_t *material = &mesh_out->materials[0];

		mesh_out->material_count = 1;
		snprintf(material->name, sizeof(material->name), "granite");
		material->triplanar = true;
		material->weathered = true;
		material->texture_meters = plan->texture_meters;
		material->base_color[0] = material->base_color[1] = material->base_color[2] = 1.0f;
		material->metallic = 1.0f;
		material->roughness = 1.0f;
		mesh_out->moss = plan->moss;
		mesh_out->lichen = plan->lichen;
		for (int level = 0; ok && level < ROCK_LEVELS; level++)
		{
			if (level > 0 && settings->triangles[level] == 0)
			{
				break;
			}
			// The last starts again, from the rock with its cracks stopped up
			// (not wood: a fence is all gaps)
			if (level == ROCK_LEVELS - 1 && !rock.with_wood)
			{
				rock_t closed;
				rock_report_t ignored = { 0 };
				size_t vertices;

				cells = NULL;
				collapse_destroy(&collapse);
				ok = close_cracks(&rock, FAR_CLOSED, &closed) && mesh_grid(&closed, sheets, &work, &cells) && sort_pieces(&closed, &work, 0.25f, &ignored);
				vertices = work.vertex_count;
				ok = ok && collapse_create(&collapse, &work, &ignored) && collapse_share(&collapse, plan, vertices);
				free(cells);
				free(closed.grid);
				if (!ok)
				{
					break;
				}
			}
			if (settings->triangles[level] > 0)
			{
				collapse_to(&collapse, settings->triangles[level]);
			}
			say(settings, &since, "simplify");
			ok = add_level(&rock, &collapse, mesh_out, level, &report.errors[level]);
			report.triangles[level] = collapse.alive;
			if (level == 0)
			{
				material->own_index_count = collapse.alive * 3;
			}
			else
			{
				material->lod_index_count[level - 1] = collapse.alive * 3;
				// (a farther level is never the nearer to it)
				mesh_out->lod_errors[level - 1] = fmaxf(report.errors[level], level > 1 ? mesh_out->lod_errors[level - 2] : 0.0f);
			}
			say(settings, &since, "level");
			if (settings->triangles[0] == 0)
			{
				break;
			}
		}
	}
	collapse_destroy(&collapse);
	if (ok)
	{
		for (int k = 0; k < 3; k++)
		{
			mesh_out->minimum[k] = INFINITY;
			mesh_out->maximum[k] = -INFINITY;
		}
		for (size_t v = 0; v < mesh_out->vertex_count; v++)
		{
			for (int k = 0; k < 3; k++)
			{
				mesh_out->minimum[k] = fminf(mesh_out->minimum[k], mesh_out->vertices[v].position[k]);
				mesh_out->maximum[k] = fmaxf(mesh_out->maximum[k], mesh_out->vertices[v].position[k]);
			}
		}
	}
	if (ok && settings->texture_size > 0)
	{
		rock_surface_t surface = { .context = &rock, .distance = surface_distance, .solid = surface_solid, .look = surface_look, .step = rock.step, .stone = plan->stone, .lichen = plan->lichen, .reach = rock.with_wood ? 0.6f : 0.0f, .fine = rock.with_bones ? 0.25f : 1.0f };
		int levels = 0;

		while (levels < ROCK_LEVELS && report.triangles[levels] > 0)
		{
			levels++;
		}
		rock.finest = 0.0f;
		mesh_out->materials[0].triplanar = false;
		// (not a repeat now: rock.frag's grain, 1 the granite's)
		mesh_out->materials[0].texture_meters = rock_grain_of(plan->stone);
		snprintf(mesh_out->materials[0].name, sizeof(mesh_out->materials[0].name), "%s", plan->stone == ROCK_WOOD ? "wood" : OBJECT_FILE_ROCK_MATERIAL);
		ok = rock_bake(mesh_out, levels, report.errors, &surface, settings->texture_size, textures_out);
		if (!ok)
		{
			rock_error("Cannot bake its textures (out of memory, or they do not fit in %d)", settings->texture_size);
		}
		say(settings, &since, "textures");
	}
	if (!ok)
	{
		prop_mesh_free(mesh_out);
	}
	if (report_out != NULL)
	{
		*report_out = report;
	}
	collapse_destroy(&collapse);
	work_free(&work);
	for (int i = 0; i < rock.fin_count; i++)
	{
		fin_destroy(&rock.fins[i]);
	}
	crag_destroy(&rock.crag);
	wood_destroy(&rock.wood);
	bones_destroy(&rock.bones);
	free(rock.blocks);
	free(rock.grid);
	free(rock.nears);
	return ok;
}

// ---------------------------------------------------------------------------
// The plan's file

typedef struct
{
	char *words[128];
	int count;
	int at;
} line_t;

static bool next_number(line_t *line, float *out)
{
	char *end;
	float value;

	if (line->at >= line->count)
	{
		return false;
	}
	value = strtof(line->words[line->at], &end);
	if (end == line->words[line->at] || *end != '\0')
	{
		return false;
	}
	line->at++;
	*out = value;
	return true;
}

static bool next_numbers(line_t *line, float *out, int count)
{
	for (int i = 0; i < count; i++)
	{
		if (!next_number(line, &out[i]))
		{
			return false;
		}
	}
	return true;
}

static bool next_seed(line_t *line, uint32_t *out)
{
	float value;

	if (!next_number(line, &value) || value < 0.0f)
	{
		return false;
	}
	*out = (uint32_t)strtoul(line->words[line->at - 1], NULL, 10);
	return true;
}

static bool read_bed(line_t *line, rock_bed_t *bed)
{
	bed->rounding = 0.28f;
	bed->lens = 0.05f;
	if (!next_number(line, &bed->thickness) || bed->thickness <= 0.02f)
	{
		return false;
	}
	while (line->at < line->count)
	{
		const char *key = line->words[line->at++];
		bool ok;

		if (strcmp(key, "out") == 0)
		{
			ok = next_number(line, &bed->out);
		}
		else if (strcmp(key, "shift") == 0)
		{
			ok = next_numbers(line, bed->shift, 2);
		}
		else if (strcmp(key, "round") == 0)
		{
			ok = next_number(line, &bed->rounding);
		}
		else if (strcmp(key, "lens") == 0)
		{
			ok = next_number(line, &bed->lens);
		}
		else if (strcmp(key, "cross") == 0)
		{
			ok = next_number(line, &bed->cross_joint);
			bed->crossed = ok;
		}
		else if (strcmp(key, "joints") == 0)
		{
			while (bed->joint_count < ROCK_MAX_JOINTS && next_number(line, &bed->joints[bed->joint_count]))
			{
				bed->joint_count++;
			}
			ok = bed->joint_count > 0;
			for (int j = 1; j < bed->joint_count; j++)
			{
				ok = ok && bed->joints[j] > bed->joints[j - 1];
			}
		}
		else
		{
			ok = false;
		}
		if (!ok)
		{
			return false;
		}
	}
	return true;
}

static bool read_loose(line_t *line, rock_loose_t *loose)
{
	loose->size[0] = loose->size[1] = loose->size[2] = 0.5f;
	loose->lens = 0.1f;
	loose->rounding = 0.26f;
	loose->seed = 1u;
	if (!next_numbers(line, loose->at, 3))
	{
		return false;
	}
	while (line->at < line->count)
	{
		const char *key = line->words[line->at++];
		bool ok = strcmp(key, "turn") == 0 ? next_numbers(line, loose->turn, 3)
			: strcmp(key, "size") == 0 ? next_numbers(line, loose->size, 3)
			: strcmp(key, "lens") == 0 ? next_number(line, &loose->lens)
			: strcmp(key, "round") == 0 ? next_number(line, &loose->rounding)
			: strcmp(key, "seed") == 0 ? next_seed(line, &loose->seed)
			: false;

		if (!ok)
		{
			return false;
		}
	}
	return loose->size[0] > 0.0f && loose->size[1] > 0.0f && loose->size[2] > 0.0f;
}

static bool read_boulder(line_t *line, rock_boulder_t *boulder)
{
	rock_boulder_defaults(boulder);
	if (!next_numbers(line, boulder->at, 3))
	{
		return false;
	}
	while (line->at < line->count)
	{
		const char *key = line->words[line->at++];
		float cracks = (float)boulder->cracks;
		bool ok = strcmp(key, "size") == 0 ? next_numbers(line, boulder->size, 3)
			: strcmp(key, "turn") == 0 ? next_numbers(line, boulder->turn, 3)
			: strcmp(key, "point") == 0 ? next_number(line, &boulder->point) && boulder->point >= 0.0f && boulder->point <= 0.8f
			: strcmp(key, "peak") == 0 ? next_numbers(line, boulder->peak, 2)
			: strcmp(key, "knocked") == 0 ? next_number(line, &boulder->knocked)
			: strcmp(key, "round") == 0 ? next_number(line, &boulder->round)
			: strcmp(key, "rough") == 0 ? next_number(line, &boulder->rough)
			: strcmp(key, "worn") == 0 ? next_number(line, &boulder->worn) && boulder->worn >= 0.0f && boulder->worn <= 1.0f
			: strcmp(key, "pits") == 0 ? next_number(line, &boulder->pits)
			: strcmp(key, "beds") == 0 ? next_number(line, &boulder->beds) && (boulder->beds == 0.0f || boulder->beds >= 0.05f)
			: strcmp(key, "cracks") == 0 ? next_number(line, &cracks) && cracks >= 0.0f && cracks <= (float)BOULDER_MAX_CRACKS
			: strcmp(key, "seed") == 0 ? next_seed(line, &boulder->seed)
			: false;

		if (!ok)
		{
			return false;
		}
		boulder->cracks = (int)cracks;
	}
	return boulder->size[0] > 0.0f && boulder->size[1] > 0.0f && boulder->size[2] > 0.0f;
}

// Numbers with commas between, as one word
static bool next_place(line_t *line, float *out, int count)
{
	const char *text = line->at < line->count ? line->words[line->at] : "";

	for (int i = 0; i < count; i++)
	{
		char *end;

		out[i] = strtof(text, &end);
		if (end == text || *end != (i < count - 1 ? ',' : '\0'))
		{
			return false;
		}
		text = end + 1;
	}
	line->at++;
	return true;
}

static bool read_lump(line_t *line, const char *key, rock_lump_t *lump)
{
	static const char *const stuffs[] = { "bone", "antler", "horn", "tooth" };
	bool ok;

	memset(lump, 0, sizeof(*lump));
	lump->kind = strcmp(key, "ball") == 0 ? LUMP_BALL : (strcmp(key, "slab") == 0 ? LUMP_SLAB : (strcmp(key, "ring") == 0 ? LUMP_RING : LUMP_ROD));
	if (lump->kind == LUMP_ROD)
	{
		while (lump->point_count < BONE_MAX_POINTS && line->at < line->count && strchr(line->words[line->at], ',') != NULL)
		{
			if (!next_place(line, lump->points[lump->point_count++], 4))
			{
				return false;
			}
		}
		ok = lump->point_count >= 2;
	}
	else
	{
		ok = next_place(line, lump->at, 3) && next_place(line, lump->size, lump->kind == LUMP_RING ? 2 : 3);
	}
	while (ok && line->at < line->count)
	{
		const char *word = line->words[line->at++];

		if (strcmp(word, "both") == 0)
		{
			lump->both = true;
		}
		else if (strcmp(word, "cut") == 0)
		{
			lump->cut = true;
		}
		else if (strcmp(word, "straight") == 0)
		{
			lump->straight = true;
		}
		else if (strcmp(word, "as") == 0 && line->at < line->count)
		{
			ok = false;
			for (int s = 0; s < 4; s++)
			{
				if (strcmp(line->words[line->at], stuffs[s]) == 0)
				{
					lump->of = (bone_stuff_t)s;
					ok = true;
				}
			}
			line->at++;
		}
		else
		{
			ok = strcmp(word, "blend") == 0 ? next_number(line, &lump->blend)
				: strcmp(word, "round") == 0 ? next_number(line, &lump->round)
				: strcmp(word, "turn") == 0 ? next_numbers(line, lump->turn, 3)
				: strcmp(word, "flat") == 0 ? next_number(line, &lump->flat) && next_place(line, lump->flat_way, 3)
				: false;
		}
	}
	return ok;
}

static bool read_bone(line_t *line, const rock_bones_t *bones, rock_bone_t *bone)
{
	bool ok = false;

	*bone = (rock_bone_t){ .size = 1.0f, .age = 0.6f, .seed = 1u + (uint32_t)bones->bone_count };
	for (int s = 0; s < bones->shape_count && line->count > 1; s++)
	{
		if (strcmp(line->words[1], bones->shapes[s].name) == 0)
		{
			bone->shape = s;
			ok = bones->shapes[s].end > bones->shapes[s].first;
		}
	}
	line->at = 2;
	ok = ok && next_numbers(line, bone->at, 3);
	while (ok && line->at < line->count)
	{
		const char *word = line->words[line->at++];

		if (strcmp(word, "mirror") == 0)
		{
			bone->mirrored = true;
			continue;
		}
		if (strcmp(word, "joined") == 0)
		{
			bone->joined = true;
			continue;
		}
		if (strcmp(word, "rest") == 0)
		{
			bone->rests = true;
		}
		ok = strcmp(word, "turn") == 0 ? next_numbers(line, bone->turn, 3)
			: strcmp(word, "size") == 0 ? next_number(line, &bone->size) && bone->size > 0.0f
			: strcmp(word, "rest") == 0 ? next_number(line, &bone->sink)
			: strcmp(word, "age") == 0 ? next_number(line, &bone->age)
			: strcmp(word, "seed") == 0 ? next_seed(line, &bone->seed)
			: false;
	}
	return ok;
}

// A part reaches to there
static void grow_part(rock_part_t *part, float x, float z)
{
	part->bounds[0] = fminf(part->bounds[0], x);
	part->bounds[1] = fmaxf(part->bounds[1], x);
	part->bounds[2] = fminf(part->bounds[2], z);
	part->bounds[3] = fmaxf(part->bounds[3], z);
}

static bool next_end(line_t *line, wood_end_t *out)
{
	static const char *const names[] = { "cut", "broken", "round", "point" };

	for (int i = 0; i < 4 && line->at < line->count; i++)
	{
		if (strcmp(line->words[line->at], names[i]) == 0)
		{
			*out = (wood_end_t)i;
			line->at++;
			return true;
		}
	}
	return false;
}

// One to three, farther and farther along
static bool read_nails(line_t *line, float nails[3])
{
	int count = 0;

	while (count < 3 && line->at < line->count && strchr("0123456789.", line->words[line->at][0]) != NULL)
	{
		if (!next_number(line, &nails[count]) || nails[count] <= (count > 0 ? nails[count - 1] : 0.0f))
		{
			return false;
		}
		count++;
	}
	return count > 0;
}

static bool read_wood(line_t *line, bool board, uint32_t seed, rock_wood_t *wood)
{
	rock_wood_defaults(wood);
	wood->board = board;
	wood->seed = seed;
	if (board)
	{
		wood->point_count = 2;
		if (!next_place(line, wood->points[0], 3) || !next_place(line, wood->points[1], 3) || !next_number(line, &wood->width) || !next_number(line, &wood->thick)
			|| wood->width <= 0.0f || wood->thick <= 0.0f)
		{
			return false;
		}
	}
	else
	{
		while (wood->point_count < WOOD_MAX_POINTS && next_place(line, wood->points[wood->point_count], 4))
		{
			wood->point_count++;
		}
		if (wood->point_count < 2)
		{
			return false;
		}
	}
	while (line->at < line->count)
	{
		const char *key = line->words[line->at++];
		bool ok = strcmp(key, "ends") == 0 ? next_end(line, &wood->ends[0]) && next_end(line, &wood->ends[1])
			: strcmp(key, "age") == 0 ? next_number(line, &wood->age)
			: strcmp(key, "rough") == 0 ? next_number(line, &wood->rough)
			: strcmp(key, "seed") == 0 ? next_seed(line, &wood->seed)
			: board && strcmp(key, "roll") == 0 ? next_number(line, &wood->roll)
			: board && strcmp(key, "twist") == 0 ? next_number(line, &wood->twist)
			: board && strcmp(key, "nails") == 0 ? read_nails(line, wood->nails)
			: board && strcmp(key, "bow") == 0 ? next_number(line, &wood->bow)
			: !board && strcmp(key, "bark") == 0 ? next_number(line, &wood->bark)
			: !board && strcmp(key, "flare") == 0 ? next_number(line, &wood->flare) && wood->flare >= 0.0f
			: !board && strcmp(key, "hollow") == 0 ? next_number(line, &wood->hollow) && wood->hollow <= 0.95f
			: !board && strcmp(key, "join") == 0 ? next_number(line, &wood->join) && wood->join >= 0.0f
			: false;

		if (!ok)
		{
			return false;
		}
	}
	return true;
}

static bool read_ring(line_t *line, rock_ring_t *ring)
{
	float count;

	*ring = (rock_ring_t){ .reach = { 5.0f, 5.0f }, .spread = 0.1f, .size = { 0.3f, 0.6f }, .flat = 0.6f, .tilt = 15.0f, .rounding = 0.1f, .seed = 1u };
	if (!next_number(line, &count) || count < 1.0f || count > 400.0f)
	{
		return false;
	}
	ring->count = (int)count;
	while (line->at < line->count)
	{
		const char *key = line->words[line->at++];
		bool ok = strcmp(key, "center") == 0 ? next_numbers(line, ring->center, 2)
			: strcmp(key, "reach") == 0 ? next_numbers(line, ring->reach, 2)
			: strcmp(key, "spread") == 0 ? next_number(line, &ring->spread)
			: strcmp(key, "size") == 0 ? next_numbers(line, ring->size, 2)
			: strcmp(key, "flat") == 0 ? next_number(line, &ring->flat)
			: strcmp(key, "sink") == 0 ? next_number(line, &ring->sink)
			: strcmp(key, "tilt") == 0 ? next_number(line, &ring->tilt)
			: strcmp(key, "round") == 0 ? next_number(line, &ring->rounding)
			: strcmp(key, "seed") == 0 ? next_seed(line, &ring->seed)
			: false;

		if (!ok)
		{
			return false;
		}
	}
	return true;
}

static bool read_stack_line(line_t *line, const char *key, rock_stack_t *stack)
{
	if (strcmp(key, "outline") == 0)
	{
		float area = 0.0f;

		stack->outline_count = 0;
		for (int i = line->at; i < line->count; i++)
		{
			if (stack->outline_count >= ROCK_MAX_OUTLINE
				|| sscanf(line->words[i], "%f,%f", &stack->outline[stack->outline_count][0], &stack->outline[stack->outline_count][1]) != 2)
			{
				return false;
			}
			stack->outline_count++;
		}
		for (int i = 0; i < stack->outline_count; i++)
		{
			const float *a = stack->outline[i];
			const float *b = stack->outline[(i + 1) % stack->outline_count];

			area += a[0] * b[1] - a[1] * b[0];
		}
		// (the other way round would be a hole)
		for (int i = 0; area > 0.0f && i < stack->outline_count / 2; i++)
		{
			float held[2] = { stack->outline[i][0], stack->outline[i][1] };

			memcpy(stack->outline[i], stack->outline[stack->outline_count - 1 - i], sizeof(held));
			memcpy(stack->outline[stack->outline_count - 1 - i], held, sizeof(held));
		}
		return stack->outline_count >= 3;
	}
	if (strcmp(key, "bed") == 0)
	{
		return stack->bed_count < ROCK_MAX_BEDS && read_bed(line, &stack->beds[stack->bed_count++]);
	}
	return strcmp(key, "at") == 0 ? next_numbers(line, stack->at, 3)
		: strcmp(key, "turn") == 0 ? next_numbers(line, stack->turn, 3)
		: strcmp(key, "wave") == 0 ? next_number(line, &stack->wave)
		: strcmp(key, "jitter") == 0 ? next_number(line, &stack->jitter)
		: strcmp(key, "seed") == 0 ? next_seed(line, &stack->seed)
		: false;
}

static bool read_curve(line_t *line, float *out, int stride, int *count_out)
{
	int count = 0;

	while (line->at < line->count && count < FIN_MAX_POINTS)
	{
		char *text = line->words[line->at++];

		for (int c = 0; c < stride; c++)
		{
			char *end;

			out[count * stride + c] = strtof(text, &end);
			if (end == text || *end != (c + 1 < stride ? ',' : '\0'))
			{
				return false;
			}
			text = end + 1;
		}
		count++;
	}
	*count_out = count;
	return line->at == line->count && count >= 3;
}

static bool read_fin_line(line_t *line, const char *key, rock_fin_t *fin)
{
	if (strcmp(key, "outline") == 0)
	{
		return read_curve(line, fin->outline[0], 3, &fin->outline_count);
	}
	if (strcmp(key, "hole") == 0)
	{
		if (fin->hole_count >= FIN_MAX_HOLES || !read_curve(line, fin->holes[fin->hole_count][0], 2, &fin->hole_counts[fin->hole_count]))
		{
			return false;
		}
		fin->hole_count++;
		return true;
	}
	if (strcmp(key, "joints") == 0)
	{
		while (fin->joint_count < FIN_MAX_JOINTS && next_number(line, &fin->joints[fin->joint_count]))
		{
			fin->joint_count++;
		}
		return line->at == line->count;
	}
	if (strcmp(key, "beds") == 0)
	{
		return next_number(line, &fin->bed_thickness) && next_number(line, &fin->bed_relief) && fin->bed_thickness > 0.05f;
	}
	return strcmp(key, "at") == 0 ? next_numbers(line, fin->at, 3)
		: strcmp(key, "turn") == 0 ? next_number(line, &fin->turn)
		: strcmp(key, "dip") == 0 ? next_number(line, &fin->dip)
		: strcmp(key, "bow") == 0 ? next_number(line, &fin->bow)
		: strcmp(key, "sway") == 0 ? next_number(line, &fin->sway)
		: strcmp(key, "sheets") == 0 ? next_number(line, &fin->sheets)
		: strcmp(key, "spalls") == 0 ? next_number(line, &fin->spalls)
		: strcmp(key, "round") == 0 ? next_number(line, &fin->round)
		: strcmp(key, "rough") == 0 ? next_number(line, &fin->rough)
		: strcmp(key, "seed") == 0 ? next_seed(line, &fin->seed)
		: false;
}

static bool read_crag_line(line_t *line, const char *key, rock_crag_t *crag)
{
	float count;

	if (strcmp(key, "cuts") == 0)
	{
		if (!next_number(line, &count) || count < 0.0f || count > (float)CRAG_MAX_CUTS)
		{
			return false;
		}
		crag->cuts = (int)count;
		return true;
	}
	if (strcmp(key, "block") == 0)
	{
		return next_numbers(line, crag->block, 3) && crag->block[0] >= 0.1f && crag->block[1] >= 0.1f && crag->block[2] >= 0.1f;
	}
	return strcmp(key, "size") == 0 ? next_numbers(line, crag->size, 3) && crag->size[0] > 0.0f && crag->size[1] > 0.0f && crag->size[2] > 0.0f
		: strcmp(key, "sink") == 0 ? next_number(line, &crag->sink)
		: strcmp(key, "lean") == 0 ? next_numbers(line, crag->lean, 3)
		: strcmp(key, "skew") == 0 ? next_number(line, &crag->skew)
		: strcmp(key, "ragged") == 0 ? next_number(line, &crag->ragged)
		: strcmp(key, "peak") == 0 ? next_numbers(line, crag->peak, 2)
		: strcmp(key, "cracks") == 0 ? next_number(line, &crag->cracks)
		: strcmp(key, "gape") == 0 ? next_number(line, &crag->gape) && crag->gape >= 0.0f && crag->gape <= 0.5f
		: strcmp(key, "worn") == 0 ? next_number(line, &crag->worn)
		: strcmp(key, "seed") == 0 ? next_seed(line, &crag->seed)
		: false;
}

bool rock_plan_load(rock_plan_t *plan, const char *path)
{
	FILE *file = fopen(path, "r");
	char text[4096];
	rock_stack_t *stack = NULL;
	rock_fin_t *fin = NULL;
	rock_crag_t *crag = NULL;
	int number = 0;
	bool ok = true;

	memset(plan, 0, sizeof(*plan));
	plan->texture_meters = 2.0f;
	plan->scale = 1.0f;
	if (file == NULL)
	{
		return rock_error("Cannot read '%s': %s", path, strerror(errno));
	}
	while (ok && fgets(text, sizeof(text), file) != NULL)
	{
		line_t line = { .count = 0, .at = 1 };
		const char *key;

		number++;
		text[strcspn(text, "#\r\n")] = '\0';
		for (char *word = strtok(text, " \t"); word != NULL && line.count < 128; word = strtok(NULL, " \t"))
		{
			line.words[line.count++] = word;
		}
		if (line.count == 0)
		{
			continue;
		}
		key = line.words[0];
		if (strcmp(key, "stack") == 0)
		{
			ok = plan->stack_count < ROCK_MAX_STACKS;
			fin = NULL;
			crag = NULL;
			if (ok)
			{
				stack = &plan->stacks[plan->stack_count++];
				stack->wave = 0.12f;
				stack->jitter = 0.1f;
				stack->seed = (uint32_t)plan->stack_count;
				snprintf(stack->name, sizeof(stack->name), "%.31s", line.count > 1 ? line.words[1] : "stack");
			}
		}
		else if (strcmp(key, "crag") == 0)
		{
			stack = NULL;
			fin = NULL;
			ok = !plan->with_crag;
			plan->with_crag = true;
			crag = &plan->crag;
			rock_crag_defaults(crag);
			snprintf(crag->name, sizeof(crag->name), "%.31s", line.count > 1 ? line.words[1] : "crag");
		}
		else if (strcmp(key, "fin") == 0)
		{
			stack = NULL;
			crag = NULL;
			ok = plan->fin_count < ROCK_MAX_FINS;
			if (ok)
			{
				fin = &plan->fins[plan->fin_count++];
				rock_fin_defaults(fin);
				snprintf(fin->name, sizeof(fin->name), "%.31s", line.count > 1 ? line.words[1] : "fin");
			}
		}
		else if (strcmp(key, "loose") == 0)
		{
			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->loose_count < ROCK_MAX_LOOSE && read_loose(&line, &plan->loose[plan->loose_count++]);
		}
		else if (strcmp(key, "boulder") == 0)
		{
			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->boulder_count < ROCK_MAX_BOULDERS && read_boulder(&line, &plan->boulders[plan->boulder_count++]);
			if (ok && plan->part_count > 0)
			{
				plan->boulders[plan->boulder_count - 1].at[0] += plan->parts[plan->part_count - 1].at[0];
				plan->boulders[plan->boulder_count - 1].at[2] += plan->parts[plan->part_count - 1].at[1];
				grow_part(&plan->parts[plan->part_count - 1], plan->boulders[plan->boulder_count - 1].at[0], plan->boulders[plan->boulder_count - 1].at[2]);
			}
		}
		else if (strcmp(key, "sheet") == 0)
		{
			static const char *const names[PLANKS_COUNT] = { "planks", "tall_planks", "poles", "wattle", "canvas", "tarp", "striped", "striped_blue", "olive", "nylon", "goods", "machines", "household", "tires", "road", "masts" };

			ok = false;
			for (int s = 0; s < PLANKS_COUNT && line.count == 2; s++)
			{
				if (strcmp(line.words[1], names[s]) == 0)
				{
					plan->planks_sheet = (planks_t)s;
					ok = plan->planks = true;
				}
			}
		}
		else if (strcmp(key, "limb") == 0 || strcmp(key, "board") == 0 || strcmp(key, "nail") == 0)
		{
			rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;

			stack = NULL;
			fin = NULL;
			crag = NULL;
			if (key[0] == 'n')
			{
				ok = plan->nail_count < WOOD_MAX_NAILS && line.count == 2 && next_place(&line, plan->nails[plan->nail_count], 3);
				if (ok)
				{
					plan->nails[plan->nail_count][0] += part != NULL ? part->at[0] : 0.0f;
					plan->nails[plan->nail_count++][2] += part != NULL ? part->at[1] : 0.0f;
				}
			}
			else
			{
				rock_wood_t *wood = &plan->wood[plan->wood_count < ROCK_MAX_WOOD ? plan->wood_count : 0];

				ok = plan->wood_count < ROCK_MAX_WOOD && read_wood(&line, key[0] == 'b', 1000u + (uint32_t)plan->wood_count, wood);
				for (int i = 0; ok && part != NULL && i < wood->point_count; i++)
				{
					wood->points[i][0] += part->at[0];
					wood->points[i][2] += part->at[1];
					grow_part(part, wood->points[i][0], wood->points[i][2]);
				}
				plan->wood_count += ok ? 1 : 0;
			}
		}
		else if (strcmp(key, "thing") == 0)
		{
			rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;
			rock_thing_t *thing = &plan->things[plan->thing_count < ROCK_MAX_THINGS ? plan->thing_count : 0];
			float seed = 1.0f + (float)plan->thing_count;

			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->thing_count < ROCK_MAX_THINGS && line.count >= 2 && goods_kind(line.words[1], &thing->kind);
			line.at = 3;
			if (ok && line.count > 2)
			{
				ok = line.count == 4 && strcmp(line.words[2], "seed") == 0 && next_number(&line, &seed);
			}
			if (ok)
			{
				thing->seed = (uint32_t)seed;
				thing->at[0] = part != NULL ? part->at[0] : 0.0f;
				thing->at[1] = part != NULL ? part->at[1] : 0.0f;
				if (part != NULL)
				{
					grow_part(part, thing->at[0] - THING_REACH, thing->at[1] - THING_REACH);
					grow_part(part, thing->at[0] + THING_REACH, thing->at[1] + THING_REACH);
				}
				plan->thing_count++;
			}
		}
		else if (strcmp(key, "item") == 0)
		{
			rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;
			rock_item_t *item = &plan->items[plan->item_count < ROCK_MAX_ITEMS ? plan->item_count : 0];
			float seed = 1.0f + (float)plan->item_count;

			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->item_count < ROCK_MAX_ITEMS && line.count >= 2 && item_kind(line.words[1], &item->kind);
			line.at = 3;
			if (ok && line.count > 2)
			{
				ok = line.count == 4 && strcmp(line.words[2], "seed") == 0 && next_number(&line, &seed);
			}
			if (ok)
			{
				item->seed = (uint32_t)seed;
				item->at[0] = part != NULL ? part->at[0] : 0.0f;
				item->at[1] = part != NULL ? part->at[1] : 0.0f;
				if (part != NULL)
				{
					grow_part(part, item->at[0] - ITEM_REACH, item->at[1] - ITEM_REACH);
					grow_part(part, item->at[0] + ITEM_REACH, item->at[1] + ITEM_REACH);
				}
				plan->item_count++;
			}
		}
		else if (strcmp(key, "litter") == 0)
		{
			rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;
			rock_litter_t *litter = &plan->litter[plan->litter_count < ROCK_MAX_LITTER ? plan->litter_count : 0];
			float seed = 1.0f + (float)plan->litter_count;

			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->litter_count < ROCK_MAX_LITTER && line.count >= 2 && litter_kind(line.words[1], &litter->kind);
			line.at = 3;
			if (ok && line.count > 2)
			{
				ok = line.count == 4 && strcmp(line.words[2], "seed") == 0 && next_number(&line, &seed);
			}
			if (ok)
			{
				litter->seed = (uint32_t)seed;
				litter->at[0] = part != NULL ? part->at[0] : 0.0f;
				litter->at[1] = part != NULL ? part->at[1] : 0.0f;
				if (part != NULL)
				{
					grow_part(part, litter->at[0] - LITTER_REACH, litter->at[1] - LITTER_REACH);
					grow_part(part, litter->at[0] + LITTER_REACH, litter->at[1] + LITTER_REACH);
				}
				plan->litter_count++;
			}
		}
		else if (strcmp(key, "mast") == 0)
		{
			rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;
			rock_mast_t *mast = &plan->masts[plan->mast_count < ROCK_MAX_MASTS ? plan->mast_count : 0];
			float seed = 1.0f + (float)plan->mast_count;

			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->mast_count < ROCK_MAX_MASTS && line.count >= 2 && mast_kind(line.words[1], &mast->kind);
			line.at = 3;
			if (ok && line.count > 2)
			{
				ok = line.count == 4 && strcmp(line.words[2], "seed") == 0 && next_number(&line, &seed);
			}
			if (ok)
			{
				mast->seed = (uint32_t)seed;
				mast->at[0] = part != NULL ? part->at[0] : 0.0f;
				mast->at[1] = part != NULL ? part->at[1] : 0.0f;
				if (part != NULL)
				{
					grow_part(part, mast->at[0] - MAST_REACH, mast->at[1] - MAST_REACH);
					grow_part(part, mast->at[0] + MAST_REACH, mast->at[1] + MAST_REACH);
				}
				plan->mast_count++;
			}
		}
		else if (strcmp(key, "machine") == 0)
		{
			rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;
			rock_machine_t *machine = &plan->machines[plan->machine_count < ROCK_MAX_MACHINES ? plan->machine_count : 0];
			float seed = 1.0f + (float)plan->machine_count;

			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->machine_count < ROCK_MAX_MACHINES && line.count >= 2 && machine_kind(line.words[1], &machine->kind);
			line.at = 3;
			if (ok && line.count > 2)
			{
				ok = line.count == 4 && strcmp(line.words[2], "seed") == 0 && next_number(&line, &seed);
			}
			if (ok)
			{
				machine->seed = (uint32_t)seed;
				machine->at[0] = part != NULL ? part->at[0] : 0.0f;
				machine->at[1] = part != NULL ? part->at[1] : 0.0f;
				if (part != NULL)
				{
					grow_part(part, machine->at[0] - MACHINE_REACH, machine->at[1] - MACHINE_REACH);
					grow_part(part, machine->at[0] + MACHINE_REACH, machine->at[1] + MACHINE_REACH);
				}
				plan->machine_count++;
			}
		}
		else if (strcmp(key, "shape") == 0)
		{
			rock_shape_t *shape = &plan->bones.shapes[plan->bones.shape_count < BONE_MAX_SHAPES ? plan->bones.shape_count : 0];

			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->bones.shape_count < BONE_MAX_SHAPES && (line.count == 2 || (line.count == 4 && strcmp(line.words[2], "unit") == 0));
			if (ok)
			{
				snprintf(shape->name, sizeof(shape->name), "%.31s", line.words[1]);
				shape->unit = 1.0f;
				shape->first = shape->end = plan->bones.lump_count;
				line.at = 3;
				ok = line.count == 2 || next_number(&line, &shape->unit);
				plan->bones.shape_count++;
			}
		}
		else if (strcmp(key, "ball") == 0 || strcmp(key, "slab") == 0 || strcmp(key, "rod") == 0 || (strcmp(key, "ring") == 0 && line.count > 1 && strchr(line.words[1], ',') != NULL))
		{
			ok = plan->bones.shape_count > 0 && plan->bones.lump_count < BONE_MAX_LUMPS && read_lump(&line, key, &plan->bones.lumps[plan->bones.lump_count]);
			if (ok)
			{
				plan->bones.shapes[plan->bones.shape_count - 1].end = ++plan->bones.lump_count;
			}
		}
		else if (strcmp(key, "bone") == 0)
		{
			rock_bone_t *bone = &plan->bones.bones[plan->bones.bone_count < BONE_MAX_BONES ? plan->bones.bone_count : 0];

			ok = plan->bones.bone_count < BONE_MAX_BONES && read_bone(&line, &plan->bones, bone);
			if (ok)
			{
				rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;

				if (part != NULL)
				{
					bone->at[0] += part->at[0];
					bone->at[2] += part->at[1];
					grow_part(part, bone->at[0], bone->at[2]);
				}
				plan->bones.bone_count++;
			}
		}
		else if (strcmp(key, "tent") == 0)
		{
			static const char *const names[TENT_KIND_COUNT] = { "ridge", "low_ridge", "fly", "lean_to", "pavilion", "long", "square", "bell", "stall", "dome", "tunnel", "army" };
			rock_part_t *part = plan->part_count > 0 ? &plan->parts[plan->part_count - 1] : NULL;
			rock_tent_t *tent = &plan->tents[plan->tent_count < ROCK_MAX_TENTS ? plan->tent_count : 0];
			float seed = 1.0f + (float)plan->tent_count;

			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = false;
			for (int k = 0; k < TENT_KIND_COUNT && line.count >= 2 && plan->tent_count < ROCK_MAX_TENTS; k++)
			{
				if (strcmp(line.words[1], names[k]) == 0)
				{
					tent->kind = (tent_kind_t)k;
					ok = true;
				}
			}
			line.at = 3;
			if (ok && line.count > 2)
			{
				ok = line.count == 4 && strcmp(line.words[2], "seed") == 0 && next_number(&line, &seed);
			}
			if (ok)
			{
				tent->seed = (uint32_t)seed;
				tent->at[0] = part != NULL ? part->at[0] : 0.0f;
				tent->at[1] = part != NULL ? part->at[1] : 0.0f;
				if (part != NULL)
				{
					grow_part(part, tent->at[0] - TENT_REACH, tent->at[1] - TENT_REACH);
					grow_part(part, tent->at[0] + TENT_REACH, tent->at[1] + TENT_REACH);
				}
				plan->tent_count++;
			}
		}
		else if (strcmp(key, "part") == 0)
		{
			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->part_count < ROCK_MAX_PARTS && line.count == 4;
			if (ok)
			{
				rock_part_t *part = &plan->parts[plan->part_count++];

				snprintf(part->name, sizeof(part->name), "%.63s", line.words[1]);
				line.at = 2;
				ok = next_numbers(&line, part->at, 2);
				part->bounds[0] = part->bounds[1] = part->at[0];
				part->bounds[2] = part->bounds[3] = part->at[1];
			}
		}
		else if (strcmp(key, "ring") == 0)
		{
			stack = NULL;
			fin = NULL;
			crag = NULL;
			ok = plan->ring_count < ROCK_MAX_RINGS && read_ring(&line, &plan->rings[plan->ring_count++]);
		}
		else if (stack != NULL)
		{
			ok = read_stack_line(&line, key, stack);
		}
		else if (fin != NULL)
		{
			ok = read_fin_line(&line, key, fin);
		}
		else if (crag != NULL)
		{
			ok = read_crag_line(&line, key, crag);
		}
		else if (strcmp(key, "triangles") == 0)
		{
			ok = next_numbers(&line, plan->triangles, ROCK_LEVELS) && plan->triangles[ROCK_LEVELS - 1] >= 100.0f;
		}
		else if (strcmp(key, "stone") == 0)
		{
			static const char *const names[] = { "granite", "sandstone", "quartzite", "limestone", "river", "wood" };

			ok = false;
			for (int s = 0; s < 6 && line.count == 2; s++)
			{
				if (strcmp(line.words[1], names[s]) == 0)
				{
					plan->stone = (rock_stone_t)s;
					ok = true;
				}
			}
		}
		else
		{
			ok = strcmp(key, "moss") == 0 ? next_number(&line, &plan->moss)
				: strcmp(key, "lichen") == 0 ? next_number(&line, &plan->lichen)
				: strcmp(key, "scale") == 0 ? next_number(&line, &plan->scale) && plan->scale >= 0.1f && plan->scale <= 20.0f
				: strcmp(key, "step") == 0 ? next_number(&line, &plan->step) && plan->step >= 0.001f && plan->step <= 0.5f
				: strcmp(key, "texture_meters") == 0 ? next_number(&line, &plan->texture_meters)
				: false;
		}
		if (!ok)
		{
			rock_error("%s:%d: cannot make sense of this '%s' line (or one too many of them)", path, number, key);
		}
	}
	fclose(file);
	for (int i = 0; ok && i < plan->fin_count; i++)
	{
		if (plan->fins[i].outline_count < 3)
		{
			ok = rock_error("%s: fin '%s' has no outline", path, plan->fins[i].name);
		}
	}
	for (int i = 0; ok && i < plan->stack_count; i++)
	{
		if (plan->stacks[i].outline_count < 3 || plan->stacks[i].bed_count == 0)
		{
			ok = rock_error("%s: stack '%s' has no outline or no beds", path, plan->stacks[i].name);
		}
	}
	return ok;
}
