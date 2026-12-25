// The ground of the actors' stage: see actor_stage_ground.h

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "actor_stage_ground.h"

#define STAGE_CELLS 64                     // of a meter
#define STAGE_WILD_CELLS 128
#define GROUND_STEP_METERS 0.5f
#define THING_ROUND 28
#define THING_RINGS 8
#define PI_NUMBER 3.14159265f

static float slope_height(float x, float z)
{
	// Level at the start, then up at fifteen degrees or so
	float along = z - (STAGE_START_Z + 0.5f);
	float ease = along <= 0.0f ? 0.0f : (along < 2.0f ? along * along * 0.25f : along - 1.0f);

	(void)x;
	return 0.27f * ease;
}

static stage_thing_t *thing_add(stage_ground_t *ground, stage_thing_kind_t kind, float x, float z, float reach_x, float reach_z, float height, float turn)
{
	stage_thing_t *thing = &ground->things[ground->thing_count < STAGE_THINGS_MOST ? ground->thing_count++ : STAGE_THINGS_MOST - 1];

	thing->kind = kind;
	thing->x = x;
	thing->z = z;
	thing->reach_x = reach_x;
	thing->reach_z = reach_z;
	thing->height = height;
	thing->turn = turn;
	return thing;
}

static float hashed(int seed)
{
	uint32_t h = (uint32_t)seed * 2654435761u;

	h = (h ^ (h >> 15)) * 2246822519u;
	return (float)((h ^ (h >> 13)) & 0xFFFFu) / 65535.0f;
}

// Its height over the ground there (below 0: not on it)
static float thing_top(const stage_thing_t *thing, float x, float z)
{
	float dx = x - thing->x;
	float dz = z - thing->z;
	float u = (dx * cosf(thing->turn) - dz * sinf(thing->turn)) / thing->reach_x;
	float v = (dx * sinf(thing->turn) + dz * cosf(thing->turn)) / thing->reach_z;

	if (thing->kind == STAGE_BLOCK)
	{
		return fabsf(u) <= 1.0f && fabsf(v) <= 1.0f ? thing->height : -1.0f;
	}
	if (thing->kind == STAGE_LOG)
	{
		// (round, its middle half its height up)
		return fabsf(u) <= 1.0f && fabsf(v) < 1.0f ? 0.5f * thing->height * (1.0f + sqrtf(1.0f - v * v)) : -1.0f;
	}
	return u * u + v * v < 1.0f ? thing->height * sqrtf(1.0f - u * u - v * v) : -1.0f;
}

float stage_ground_top(const stage_ground_t *ground, float x, float z, float ground_height)
{
	float top = ground_height;

	for (int k = 0; k < ground->thing_count; k++)
	{
		const stage_thing_t *thing = &ground->things[k];
		float over = thing_top(thing, x, z);

		if (over > 0.0f)
		{
			top = fmaxf(top, terrain_sample_height_meters(ground->terrain, thing->x, thing->z) + over);
		}
	}
	return top;
}

bool stage_ground_obstacle(const stage_ground_t *ground, float x, float z, float yaw, float *ahead_out, float *height_out)
{
	float nearest = 10.0f;
	bool found = false;

	for (int k = 0; k < ground->thing_count; k++)
	{
		const stage_thing_t *thing = &ground->things[k];
		float ahead = (thing->x - x) * sinf(yaw) + (thing->z - z) * cosf(yaw);

		if (thing->kind == STAGE_LOG && ahead > 0.2f && ahead < nearest)
		{
			nearest = ahead;
			*ahead_out = ahead;
			*height_out = thing->height;
			found = true;
		}
	}
	return found;
}

static uint32_t corner_add(stage_ground_t *ground, float x, float y, float z, float nx, float ny, float nz, const uint8_t color[3])
{
	uint32_t at = ground->vertex_count++;
	float length = fmaxf(sqrtf(nx * nx + ny * ny + nz * nz), 1e-6f);

	ground->places[at][0] = x;
	ground->places[at][1] = y;
	ground->places[at][2] = z;
	ground->normals[at][0] = nx / length;
	ground->normals[at][1] = ny / length;
	ground->normals[at][2] = nz / length;
	memcpy(ground->colors[at], color, 3);
	return at;
}

static void triangle_add(stage_ground_t *ground, uint32_t a, uint32_t b, uint32_t c)
{
	ground->indices[ground->index_count++] = a;
	ground->indices[ground->index_count++] = b;
	ground->indices[ground->index_count++] = c;
}

static void draw_stone(stage_ground_t *ground, const stage_thing_t *thing, float base)
{
	static const uint8_t gray[3] = { 128, 124, 116 };
	uint32_t first = ground->vertex_count;

	for (int ring = 0; ring <= THING_RINGS; ring++)
	{
		float up = 0.5f * PI_NUMBER * (float)ring / (float)THING_RINGS;

		for (int k = 0; k < THING_ROUND; k++)
		{
			float round = 2.0f * PI_NUMBER * (float)k / (float)THING_ROUND;
			float u = cosf(up) * cosf(round);
			float v = cosf(up) * sinf(round);
			float x = u * thing->reach_x;
			float z = v * thing->reach_z;
			float nx = u / thing->reach_x;
			float nz = v / thing->reach_z;
			float c = cosf(thing->turn);
			float s = sinf(thing->turn);

			corner_add(ground, thing->x + x * c + z * s, base + sinf(up) * thing->height, thing->z - x * s + z * c, nx * c + nz * s, sinf(up) / thing->height,
				-nx * s + nz * c, gray);
		}
	}
	for (int ring = 0; ring < THING_RINGS; ring++)
	{
		for (int k = 0; k < THING_ROUND; k++)
		{
			uint32_t a = first + (uint32_t)(ring * THING_ROUND + k);
			uint32_t b = first + (uint32_t)(ring * THING_ROUND + (k + 1) % THING_ROUND);

			triangle_add(ground, a, a + THING_ROUND, b);
			triangle_add(ground, b, a + THING_ROUND, b + THING_ROUND);
		}
	}
}

static void draw_log(stage_ground_t *ground, const stage_thing_t *thing, float base)
{
	static const uint8_t bark[3] = { 104, 82, 60 };
	static const uint8_t wood[3] = { 184, 150, 104 };
	float radius = 0.5f * thing->height;

	for (int end = 0; end < 2; end++)
	{
		float side = end == 0 ? 1.0f : -1.0f;
		uint32_t middle = corner_add(ground, thing->x + side * thing->reach_x, base + radius, thing->z, side, 0.0f, 0.0f, wood);

		for (int k = 0; k <= THING_ROUND; k++)
		{
			float round = 2.0f * PI_NUMBER * (float)k / (float)THING_ROUND;

			corner_add(ground, thing->x + side * thing->reach_x, base + radius + radius * sinf(round), thing->z + thing->reach_z * cosf(round), side, 0.0f, 0.0f, wood);
		}
		for (int k = 0; k < THING_ROUND; k++)
		{
			triangle_add(ground, middle, middle + 1 + (uint32_t)k, middle + 2 + (uint32_t)k);
		}
	}
	for (int k = 0; k < THING_ROUND; k++)
	{
		uint32_t corners[4];

		for (int c = 0; c < 4; c++)
		{
			float round = 2.0f * PI_NUMBER * (float)(k + (c & 1)) / (float)THING_ROUND;

			corners[c] = corner_add(ground, thing->x + (c < 2 ? 1.0f : -1.0f) * thing->reach_x, base + radius + radius * sinf(round),
				thing->z + thing->reach_z * cosf(round), 0.0f, sinf(round), cosf(round), bark);
		}
		triangle_add(ground, corners[0], corners[1], corners[2]);
		triangle_add(ground, corners[1], corners[3], corners[2]);
	}
}

static void draw_block(stage_ground_t *ground, const stage_thing_t *thing, float base)
{
	static const uint8_t gray[3] = { 138, 132, 120 };
	static const float faces[5][3] = { { 0.0f, 1.0f, 0.0f }, { 1.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, -1.0f } };

	for (int f = 0; f < 5; f++)
	{
		uint32_t corners[4];

		for (int c = 0; c < 4; c++)
		{
			float a = (c & 1) ? 1.0f : -1.0f;
			float b = (c & 2) ? 1.0f : -1.0f;
			float x = faces[f][0] != 0.0f ? faces[f][0] : a;
			float z = faces[f][2] != 0.0f ? faces[f][2] : (faces[f][0] != 0.0f ? a : b);
			float y = faces[f][1] != 0.0f ? 1.0f : (b > 0.0f ? 1.0f : 0.0f);

			corners[c] = corner_add(ground, thing->x + x * thing->reach_x, base + y * thing->height, thing->z + z * thing->reach_z, faces[f][0], faces[f][1], faces[f][2],
				gray);
		}
		triangle_add(ground, corners[0], corners[1], corners[2]);
		triangle_add(ground, corners[1], corners[3], corners[2]);
	}
}

static bool ground_mesh(stage_ground_t *ground)
{
	static const uint8_t own[3] = { 0, 0, 0 };
	const int side = (int)((float)(ground->terrain->size - 1) / GROUND_STEP_METERS);
	size_t most = (size_t)(side + 1) * (size_t)(side + 1) + (size_t)ground->thing_count * THING_ROUND * (THING_RINGS + 6)
		+ (ground->farm != NULL ? 3 * (size_t)ground->farm->triangle_count : 0);

	ground->places = malloc(most * sizeof(*ground->places));
	ground->normals = malloc(most * sizeof(*ground->normals));
	ground->colors = malloc(most * sizeof(*ground->colors));
	ground->indices = malloc(most * 6 * sizeof(uint32_t));
	if (ground->places == NULL || ground->normals == NULL || ground->colors == NULL || ground->indices == NULL)
	{
		return false;
	}
	for (int j = 0; j <= side; j++)
	{
		for (int i = 0; i <= side; i++)
		{
			float x = (float)i * GROUND_STEP_METERS;
			float z = (float)j * GROUND_STEP_METERS;
			float h = terrain_sample_height_meters(ground->terrain, x, z);

			corner_add(ground, x, h, z, h - terrain_sample_height_meters(ground->terrain, x + 0.5f, z), 0.5f, h - terrain_sample_height_meters(ground->terrain, x, z + 0.5f), own);
		}
	}
	for (int j = 0; j < side; j++)
	{
		for (int i = 0; i < side; i++)
		{
			uint32_t a = (uint32_t)(j * (side + 1) + i);
			uint32_t below = a + (uint32_t)side + 1;

			triangle_add(ground, a, below, a + 1);
			triangle_add(ground, a + 1, below, below + 1);
		}
	}
	for (int k = 0; k < ground->thing_count; k++)
	{
		const stage_thing_t *thing = &ground->things[k];
		float base = terrain_sample_height_meters(ground->terrain, thing->x, thing->z);

		if (thing->kind == STAGE_STONE)
		{
			draw_stone(ground, thing, base);
		}
		else if (thing->kind == STAGE_LOG)
		{
			draw_log(ground, thing, base);
		}
		else
		{
			draw_block(ground, thing, base);
		}
	}
	for (uint32_t t = 0; ground->farm != NULL && t < ground->farm->triangle_count; t++)
	{
		const float (*p)[3] = (const float (*)[3])&ground->farm->corners[t * 3];
		uint32_t corners[3];
		float a[3];
		float b[3];

		if (!ground->farm->shown[t])
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			a[k] = p[1][k] - p[0][k];
			b[k] = p[2][k] - p[0][k];
		}
		for (int c = 0; c < 3; c++)
		{
			corners[c] = corner_add(ground, p[c][0], p[c][1], p[c][2], a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0], ground->farm->colors[t]);
		}
		triangle_add(ground, corners[0], corners[1], corners[2]);
	}
	return true;
}

bool stage_ground_create(stage_ground_t *ground, terrain_t *terrain, stage_scene_t scene, const stage_farm_t *farm)
{
	memset(ground, 0, sizeof(*ground));
	if (!terrain_create(terrain, scene == STAGE_WILD ? STAGE_WILD_CELLS : STAGE_CELLS, 1.0f))
	{
		return false;
	}
	ground->scene = scene;
	ground->farm = farm;
	ground->terrain = terrain;
	for (int32_t j = 0; j < terrain->size; j++)
	{
		for (int32_t i = 0; i < terrain->size; i++)
		{
			float height = STAGE_GROUND_METERS + (scene == STAGE_SLOPE ? slope_height((float)i, (float)j) : 0.0f);

			terrain->heights[terrain_index(terrain, i, j)] = (int32_t)(height / TERRAIN_METERS_PER_HEIGHT_UNIT + 0.5f);
		}
	}
	if (scene == STAGE_STONES)
	{
		for (int k = 0; k < 44; k++)
		{
			float size = 0.09f + 0.13f * hashed(k * 7 + 1);

			thing_add(ground, STAGE_STONE, STAGE_START_X + (hashed(k * 7 + 2) - 0.5f) * 0.8f, STAGE_START_Z + 0.9f + 0.10f * (float)k, size, size * (0.7f + 0.5f * hashed(k * 7 + 3)),
				0.03f + 0.07f * hashed(k * 7 + 4), 6.28f * hashed(k * 7 + 5));
		}
	}
	else if (scene == STAGE_CURBS)
	{
		for (int k = 0; k < 4; k++)
		{
			thing_add(ground, STAGE_BLOCK, STAGE_START_X + (k % 2 == 0 ? 0.27f : -0.27f), STAGE_START_Z + 1.8f + 1.6f * (float)k, 0.27f, k < 2 ? 0.25f : 0.6f, 0.22f, 0.0f);
		}
	}
	else if (scene == STAGE_LOGS)
	{
		thing_add(ground, STAGE_LOG, STAGE_START_X, STAGE_START_Z + 6.5f, 1.1f, 0.15f, 0.30f, 0.0f);
		thing_add(ground, STAGE_LOG, STAGE_START_X, STAGE_START_Z + 14.5f, 1.3f, 0.22f, 0.44f, 0.0f);
	}
	else if (scene == STAGE_LEDGE)
	{
		thing_add(ground, STAGE_BLOCK, STAGE_START_X, STAGE_LEDGE_Z + 5.0f, 1.0f, 5.0f, STAGE_LEDGE_METERS, 0.0f);
	}
	else if (scene == STAGE_WILD)
	{
		// (a yard's fence, open to the start's side)
		thing_add(ground, STAGE_BLOCK, 64.0f, 60.0f, 7.0f, 0.1f, 1.2f, 0.0f);
		thing_add(ground, STAGE_BLOCK, 57.0f, 55.0f, 0.1f, 5.0f, 1.2f, 0.0f);
		thing_add(ground, STAGE_BLOCK, 71.0f, 55.0f, 0.1f, 5.0f, 1.2f, 0.0f);
		for (int k = 0; k < 130; k++)
		{
			float x = 6.0f + 116.0f * hashed(k * 5 + 1);
			float z = 6.0f + 116.0f * hashed(k * 5 + 2);
			float size = hashed(k * 5 + 3);

			if (x > 52.0f && x < 76.0f && z > 44.0f && z < 64.0f)
			{
				continue;
			}
			if (k % 3 == 0)
			{
				thing_add(ground, STAGE_LOG, x, z, 1.0f + 1.5f * size, 0.12f + 0.1f * size, 0.24f + 0.2f * size, 3.0f * hashed(k * 5 + 4));
			}
			else if (k % 3 == 1)
			{
				thing_add(ground, STAGE_BLOCK, x, z, 0.15f + 0.2f * size, 0.15f + 0.2f * size, 3.0f, 0.0f);
			}
			else
			{
				thing_add(ground, STAGE_STONE, x, z, 0.4f + 1.2f * size, 0.4f + size, 0.3f + size, 3.0f * hashed(k * 5 + 4));
			}
		}
	}
	return ground_mesh(ground);
}

void stage_ground_destroy(stage_ground_t *ground, terrain_t *terrain)
{
	free(ground->places);
	free(ground->normals);
	free(ground->colors);
	free(ground->indices);
	memset(ground, 0, sizeof(*ground));
	terrain_destroy(terrain);
}
