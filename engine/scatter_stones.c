// The trial of the small stones. See scatter_stones.h.

#include "scatter_stones.h"

#include <SDL3/SDL.h>

#include "file_io.h"
#include "lights.h"
#include "material_map.h"
#include "math3d.h"
#include "noise_lattice.h"
#include "scatter_ground.h"
#include "stb_image.h"
#include "texture_cache.h"

#define SHAPES_PER_SORT 8
#define SHAPE_COUNT (2 * SHAPES_PER_SORT)      // broken ones, then worn ones
#define LEVEL_COUNT 3
#define STONE_DRAWS (SHAPE_COUNT * LEVEL_COUNT)
// (the shade under them: the same lists again, another shape; none under
// the last level's)
#define DRAW_COUNT (2 * STONE_DRAWS)
#define DRAW_ARGUMENT_WORDS 5                  // index count, instances, first index, vertex offset, first instance

#define TILES_A_FRAME 1
#define TILES_AT_ONCE 32
#define MANY_TILES_MISSING 40
#define TILE_AGAIN_MILLISECONDS 4000
// The room for the stones shown, a shape's at each level (past it: not drawn)
#define SHOWN_ROOM_0 800u
#define SHOWN_ROOM_1 2500u
#define SHOWN_ROOM_2 8000u
#define SHOWN_WORDS 6
#define CULL_THREADS 64
#define MOST_GROUPS 20000
// A stone is seen out to its size times this (scatter_stones.comp has the same)
#define SEEN_SIZES 800.0f
// The biggest there can be (its size: about half its length, meters), and
// the smallest that keeps the grass off
#define MOST_SIZE 0.16f
#define LEAST_SIZE_OFF_GRASS 0.03f
#define MOST_RISE 2.0f
#define MOST_CUTS 24
#define PICTURE_KINDS 6

#define MODE_BEGIN 1
#define MODE_CULL 2
#define MODE_END 3

// A stone as placed: where; bytes: its size (a square root, over
// MOST_SIZE), its turn, its shape, 16 times its kind plus its tint; the
// ground's rise there along x and z, over MOST_RISE (signed 16 bits each)
typedef struct
{
	float x;
	float y;
	float z;
	uint32_t packed;
	int16_t rise[2];
} stone_t;

struct stone_tile_t
{
	int32_t x;                             // which: from x times its side on
	int32_t z;
	bool placed;
	bool laid;                             // laid at least once where it is now
	uint32_t ground_revision;              // its ground's when it was laid
	uint64_t again_ticks;                  // when it was last laid again as its ground had changed (0: never)
	float lowest;
	float highest;
	uint16_t from_size[257];               // how many of its stones have a size byte of this or over
};

typedef struct
{
	float position[3];                     // of a stone of size 1, y from the ground
	int8_t normal[4];                      // w: how light (0..1); the shade's: how dark
} stone_vertex_t;

typedef struct
{
	stone_vertex_t *vertices;
	uint32_t *indices;
	uint32_t vertex_count;
	uint32_t vertex_capacity;
	uint32_t index_count;
	uint32_t index_capacity;
	bool failed;
} stone_mesh_t;

typedef struct
{
	float tile_meters;
	int spots;                             // along a tile's side, a stone at most on each
	int capacity;                          // the stones a tile has room for
	int tiles_a_side;                      // round the eye
	int first_tile;                        // its tiles' first among all
	uint32_t first_stone;                  // its slots' first stone in the card's buffer
	float least_size;
	float most_size;
	float chance;                          // of one on a spot, for each on the ground there (ground_t's stones)
	bool crumbs;                           // and crumbs round the other layers' stones
} layer_t;

typedef enum
{
	GRAVEL_SPOTS = 40,
	GRAVEL_CAPACITY = 1536,
	GRAVEL_SIDE = 9,
	GRAVEL_TILES = GRAVEL_SIDE * GRAVEL_SIDE,
	PEBBLE_SPOTS = 32,
	PEBBLE_CAPACITY = PEBBLE_SPOTS * PEBBLE_SPOTS,
	PEBBLE_SIDE = 13,
	PEBBLE_TILES = PEBBLE_SIDE * PEBBLE_SIDE,
	STONE_SPOTS = 16,
	STONE_CAPACITY = STONE_SPOTS * STONE_SPOTS,
	STONE_SIDE = 17,
	STONE_TILES = STONE_SIDE * STONE_SIDE,
	TILE_COUNT = GRAVEL_TILES + PEBBLE_TILES + STONE_TILES,
	STONE_ROOM = GRAVEL_TILES * GRAVEL_CAPACITY + PEBBLE_TILES * PEBBLE_CAPACITY + STONE_TILES * STONE_CAPACITY,
	LAYER_GRAVEL = 0,
	LAYER_PEBBLES,
	LAYER_STONES,
	LAYER_COUNT
} layer_sizes_t;

// (each layer's biggest seen as far as its tiles go: SEEN_SIZES)
static const layer_t layers[LAYER_COUNT] =
{
	{ 4.0f, GRAVEL_SPOTS, GRAVEL_CAPACITY, GRAVEL_SIDE, 0, 0u, 0.006f, 0.02f, 0.70f, true },
	{ 8.0f, PEBBLE_SPOTS, PEBBLE_CAPACITY, PEBBLE_SIDE, GRAVEL_TILES, GRAVEL_TILES * GRAVEL_CAPACITY, 0.02f, 0.06f, 0.90f, false },
	{ 16.0f, STONE_SPOTS, STONE_CAPACITY, STONE_SIDE, GRAVEL_TILES + PEBBLE_TILES, GRAVEL_TILES * GRAVEL_CAPACITY + PEBBLE_TILES * PEBBLE_CAPACITY,
		0.06f, 0.15f, 0.70f, false },
};

SDL_COMPILE_TIME_ASSERT(gravel_reaches, (GRAVEL_SIDE / 2) * 4 >= 16);
SDL_COMPILE_TIME_ASSERT(pebbles_reach, (PEBBLE_SIDE / 2) * 8 >= 48);
SDL_COMPILE_TIME_ASSERT(stones_reach, (STONE_SIDE / 2) * 16 >= 120);

// The kinds of stone, the arrays' layers (tools/potop_texture's pebbles):
// how much of each lies where
static const struct
{
	const char *picture;
	uint8_t color[3];                      // where there is no picture of it
	float on_earth;
	float in_grass;
	float on_needles;
} kinds[PICTURE_KINDS] =
{
	{ "pebble_granite", { 102, 98, 92 }, 0.30f, 0.30f, 0.24f },
	{ "pebble_limestone", { 121, 111, 92 }, 0.27f, 0.25f, 0.10f },
	{ "pebble_sandstone", { 103, 84, 65 }, 0.21f, 0.17f, 0.08f },
	{ "pebble_basalt", { 69, 65, 61 }, 0.10f, 0.05f, 0.18f },
	{ "pebble_schist", { 89, 89, 84 }, 0.12f, 0.03f, 0.12f },
	{ "pebble_mossy", { 80, 80, 62 }, 0.0f, 0.20f, 0.28f },
};

// scatter_stones.comp's block (std140)
typedef struct
{
	float planes[24];
	float eye[4];                          // xyz; w: SEEN_SIZES
	float ground[4];                       // cells a side, a cell (m)
	float snow[4];                         // the snow line (of the highest ground), its shift with the sun, the highest ground (m), 1 the snow's map is there
	uint32_t room[4];                      // the shown a draw has room for, at each level
	int32_t control[4];                    // mode, the stones' draws, all draws, -
} cull_uniforms_t;

// --- Chance ---------------------------------------------------------------

static float random_unit(uint32_t *state)
{
	*state ^= *state << 13;
	*state ^= *state >> 17;
	*state ^= *state << 5;
	return (float)(*state >> 8) / 16777216.0f;
}

static float random_between(uint32_t *state, float least, float most)
{
	return least + (most - least) * random_unit(state);
}

static float smooth(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

// --- The shapes -----------------------------------------------------------

// A stone's body: what is left inside so many planes, then stretched
typedef struct
{
	bool worn;
	vec3_t normals[MOST_CUTS];
	float distances[MOST_CUTS];
	int cuts;
	vec3_t stretch;
	float bumps;                           // where in the noise its own lie
} stone_body_t;

typedef struct
{
	vec3_t points[MOST_CUTS + 8];
	int count;
} stone_face_t;

static int8_t signed_byte(float value)
{
	return (int8_t)SDL_lroundf(SDL_clamp(value, -1.0f, 1.0f) * 127.0f);
}

static uint32_t add_vertex(stone_mesh_t *mesh, vec3_t position, vec3_t normal, float light)
{
	stone_vertex_t *vertex;

	if (mesh->vertex_count == mesh->vertex_capacity)
	{
		uint32_t capacity = SDL_max(mesh->vertex_capacity * 2u, 4096u);
		stone_vertex_t *grown = SDL_realloc(mesh->vertices, sizeof(stone_vertex_t) * capacity);

		if (grown == NULL)
		{
			mesh->failed = true;
			return 0u;
		}
		mesh->vertices = grown;
		mesh->vertex_capacity = capacity;
	}
	vertex = &mesh->vertices[mesh->vertex_count++];
	vertex->position[0] = position.x;
	vertex->position[1] = position.y;
	vertex->position[2] = position.z;
	vertex->normal[0] = signed_byte(normal.x);
	vertex->normal[1] = signed_byte(normal.y);
	vertex->normal[2] = signed_byte(normal.z);
	vertex->normal[3] = signed_byte(light);
	return mesh->vertex_count - 1u;
}

static void add_index(stone_mesh_t *mesh, uint32_t index)
{
	if (mesh->index_count == mesh->index_capacity)
	{
		uint32_t capacity = SDL_max(mesh->index_capacity * 2u, 8192u);
		uint32_t *grown = SDL_realloc(mesh->indices, sizeof(uint32_t) * capacity);

		if (grown == NULL)
		{
			mesh->failed = true;
			return;
		}
		mesh->indices = grown;
		mesh->index_capacity = capacity;
	}
	mesh->indices[mesh->index_count++] = index;
}

// A triangle, its corners put counterclockwise seen from outside
static void add_triangle(stone_mesh_t *mesh, const vec3_t points[3], const vec3_t normals[3], float light)
{
	vec3_t across = vec3_cross(vec3_subtract(points[1], points[0]), vec3_subtract(points[2], points[0]));
	vec3_t middle = vec3_scale(vec3_add(points[0], vec3_add(points[1], points[2])), 1.0f / 3.0f);
	bool turned = vec3_dot(across, middle) < 0.0f;

	for (int i = 0; i < 3; i++)
	{
		int corner = turned ? 2 - i : i;

		add_index(mesh, add_vertex(mesh, points[corner], normals[corner], light));
	}
}

static vec3_t stretched(const stone_body_t *body, vec3_t point)
{
	return vec3_make(point.x * body->stretch.x, point.y * body->stretch.y, point.z * body->stretch.z);
}

// Planes all round, none quite like another; a broken stone's edges
// chipped here and there (level 0 alone)
static void make_body(stone_body_t *body, bool worn, int number)
{
	uint32_t state = scatter_spot_hash(number * 13 + 7 + (worn ? 0 : 1), number * 7 + 3);
	int planes = worn ? 13 : 11;

	SDL_zerop(body);
	body->worn = worn;
	body->bumps = (float)number * 3.1f + 20.0f;
	body->stretch = worn ? vec3_make(1.0f, random_between(&state, 0.62f, 0.86f), random_between(&state, 0.72f, 0.98f))
		: vec3_make(1.0f, random_between(&state, 0.36f, 0.58f), random_between(&state, 0.62f, 0.95f));
	for (int i = 0; i < planes; i++)
	{
		float up = 1.0f - 2.0f * ((float)i + 0.5f) / (float)planes + random_between(&state, -0.12f, 0.12f);
		float around = (float)i * 2.39996f + random_between(&state, -0.5f, 0.5f);
		float level;

		up = SDL_clamp(up, -0.98f, 0.98f);
		level = SDL_sqrtf(1.0f - up * up);
		body->normals[i] = vec3_normalize(vec3_make(level * SDL_cosf(around), up, level * SDL_sinf(around)));
		body->distances[i] = worn ? random_between(&state, 0.72f, 0.98f) : random_between(&state, 0.58f, 0.98f);
	}
	body->cuts = planes;
	for (int tries = 0; tries < 60 && !worn && body->cuts < planes + 7; tries++)
	{
		int one = SDL_min((int)(random_unit(&state) * (float)planes), planes - 1);
		int other = SDL_min((int)(random_unit(&state) * (float)planes), planes - 1);
		float angle = vec3_dot(body->normals[one], body->normals[other]);
		float weight = random_between(&state, 0.6f, 1.4f);
		float deeper = random_between(&state, 0.90f, 0.97f);
		vec3_t between;
		vec3_t edge;
		float share_one;
		float share_other;
		bool real = true;

		if (one == other || angle < -0.1f || angle > 0.75f)
		{
			continue;
		}
		// (the point of the edge the two planes share nearest the middle)
		share_one = (body->distances[one] - body->distances[other] * angle) / (1.0f - angle * angle);
		share_other = (body->distances[other] - body->distances[one] * angle) / (1.0f - angle * angle);
		edge = vec3_add(vec3_scale(body->normals[one], share_one), vec3_scale(body->normals[other], share_other));
		for (int i = 0; i < planes && real; i++)
		{
			real = i == one || i == other || vec3_dot(edge, body->normals[i]) <= body->distances[i] + 0.05f;
		}
		if (real)
		{
			between = vec3_normalize(vec3_add(vec3_scale(body->normals[one], weight), body->normals[other]));
			body->normals[body->cuts] = between;
			body->distances[body->cuts++] = vec3_dot(edge, between) * deeper;
		}
	}
}

// What of a face lies behind a plane
static void clip_face(stone_face_t *face, vec3_t normal, float distance)
{
	stone_face_t left;

	left.count = 0;
	for (int i = 0; i < face->count; i++)
	{
		vec3_t here = face->points[i];
		vec3_t next = face->points[(i + 1) % face->count];
		float here_over = vec3_dot(here, normal) - distance;
		float next_over = vec3_dot(next, normal) - distance;

		if (here_over <= 0.0f && left.count < (int)SDL_arraysize(left.points))
		{
			left.points[left.count++] = here;
		}
		if ((here_over < 0.0f) != (next_over < 0.0f) && here_over != 0.0f && left.count < (int)SDL_arraysize(left.points))
		{
			left.points[left.count++] = vec3_add(here, vec3_scale(vec3_subtract(next, here), here_over / (here_over - next_over)));
		}
	}
	*face = left;
}

// A broken stone: each of its planes' faces, flat, a little lighter or
// darker than the next
static void add_broken(stone_mesh_t *mesh, const stone_body_t *body, int number, int cuts)
{
	uint32_t state = scatter_spot_hash(number + 71, 5);

	for (int i = 0; i < cuts; i++)
	{
		vec3_t along = vec3_normalize(vec3_cross(body->normals[i], SDL_fabsf(body->normals[i].y) < 0.9f ? vec3_make(0.0f, 1.0f, 0.0f) : vec3_make(1.0f, 0.0f, 0.0f)));
		vec3_t across = vec3_cross(body->normals[i], along);
		vec3_t middle = vec3_scale(body->normals[i], body->distances[i]);
		float light = random_between(&state, 0.0f, 1.0f);
		stone_face_t face;
		vec3_t flat;

		face.count = 4;
		for (int k = 0; k < 4; k++)
		{
			face.points[k] = vec3_add(middle, vec3_add(vec3_scale(along, k == 0 || k == 3 ? -3.0f : 3.0f), vec3_scale(across, k < 2 ? -3.0f : 3.0f)));
		}
		for (int k = 0; k < cuts && face.count >= 3; k++)
		{
			if (k != i)
			{
				clip_face(&face, body->normals[k], body->distances[k]);
			}
		}
		// (a stretched plane's normal: over the stretch)
		flat = vec3_normalize(vec3_make(body->normals[i].x / body->stretch.x, body->normals[i].y / body->stretch.y, body->normals[i].z / body->stretch.z));
		for (int k = 1; k + 1 < face.count; k++)
		{
			vec3_t points[3] = { stretched(body, face.points[0]), stretched(body, face.points[k]), stretched(body, face.points[k + 1]) };
			vec3_t normals[3];

			for (int corner = 0; corner < 3; corner++)
			{
				normals[corner] = vec3_normalize(vec3_add(flat, vec3_scale(vec3_normalize(points[corner]), 0.12f)));
			}
			add_triangle(mesh, points, normals, light);
		}
	}
}

// A worn stone's surface that way from its middle: its planes, their edges
// and corners rubbed off, and a few slow bumps
static vec3_t worn_point(const stone_body_t *body, vec3_t direction)
{
	float sum = 1e-6f;
	float reach;

	for (int i = 0; i < body->cuts; i++)
	{
		float towards = vec3_dot(direction, body->normals[i]);

		if (towards > 0.0f)
		{
			sum += SDL_powf(towards / body->distances[i], 11.0f);
		}
	}
	reach = SDL_min(SDL_powf(sum, -1.0f / 11.0f), 1.15f);
	reach *= 1.0f + 0.05f * (noise_lattice_value(direction.x * 2.3f + body->bumps, direction.y * 2.3f + direction.z * 1.7f + 20.0f) - 0.5f);
	return stretched(body, vec3_scale(direction, reach));
}

// A cube's side's point (along, across: -1..1), as a direction, spread evenly
static vec3_t cube_direction(int side, float along, float across)
{
	float a = SDL_tanf(along * 0.785398f);
	float b = SDL_tanf(across * 0.785398f);
	float sign = (side & 1) != 0 ? -1.0f : 1.0f;

	return vec3_normalize(side < 2 ? vec3_make(sign, a, b) : (side < 4 ? vec3_make(a, sign, b) : vec3_make(a, b, sign)));
}

// A worn stone: a cube's sides, each so many squares along, blown out to it
static void add_worn(stone_mesh_t *mesh, const stone_body_t *body, int squares)
{
	const float step = 2.0f / (float)squares;

	for (int side = 0; side < 6; side++)
	{
		for (int i = 0; i < squares * squares; i++)
		{
			vec3_t points[4];
			vec3_t normals[4];

			for (int corner = 0; corner < 4; corner++)
			{
				float along = -1.0f + step * (float)(i % squares + (corner & 1));
				float across = -1.0f + step * (float)(i / squares + (corner >> 1));
				vec3_t one = vec3_subtract(worn_point(body, cube_direction(side, along + 0.14f, across)), worn_point(body, cube_direction(side, along - 0.14f, across)));
				vec3_t other = vec3_subtract(worn_point(body, cube_direction(side, along, across + 0.14f)), worn_point(body, cube_direction(side, along, across - 0.14f)));

				points[corner] = worn_point(body, cube_direction(side, along, across));
				normals[corner] = vec3_normalize(vec3_cross(one, other));
				if (vec3_dot(normals[corner], points[corner]) < 0.0f)
				{
					normals[corner] = vec3_scale(normals[corner], -1.0f);
				}
			}
			{
				vec3_t first_points[3] = { points[0], points[1], points[2] };
				vec3_t first_normals[3] = { normals[0], normals[1], normals[2] };

				add_triangle(mesh, first_points, first_normals, 0.5f);
				add_triangle(mesh, &points[1], &normals[1], 0.5f);
			}
		}
	}
}

// A shape: tipped a little to one side, sunk into the ground (y = 0), what
// is well under it left out
static void add_shape(stone_mesh_t *mesh, int shape, int level)
{
	static const int squares[LEVEL_COUNT] = { 5, 3, 2 };
	bool worn = shape >= SHAPES_PER_SORT;
	uint32_t state = scatter_spot_hash(shape * 29 + 1, 77);
	float tilt = worn ? random_between(&state, -0.35f, 0.35f) : random_between(&state, -0.20f, 0.20f);
	float sunk = random_between(&state, 0.28f, 0.42f) + (worn ? 0.0f : 0.12f);
	float cosine = SDL_cosf(tilt);
	float sine = SDL_sinf(tilt);
	float lowest = 9.0f;
	float highest = -9.0f;
	float lift;
	uint32_t first_vertex = mesh->vertex_count;
	uint32_t first_index = mesh->index_count;
	uint32_t kept = first_index;
	stone_body_t body;

	make_body(&body, worn, shape);
	if (worn)
	{
		add_worn(mesh, &body, squares[level]);
	}
	else
	{
		// (the chips of level 0 alone: the first eleven planes are the stone)
		add_broken(mesh, &body, shape, level == 0 ? body.cuts : 11);
	}
	for (uint32_t i = first_vertex; i < mesh->vertex_count; i++)
	{
		stone_vertex_t *vertex = &mesh->vertices[i];
		float x = vertex->position[0];
		float y = vertex->position[1];
		float normal_x = (float)vertex->normal[0] / 127.0f;
		float normal_y = (float)vertex->normal[1] / 127.0f;

		vertex->position[0] = x * cosine - y * sine;
		vertex->position[1] = x * sine + y * cosine;
		vertex->normal[0] = signed_byte(normal_x * cosine - normal_y * sine);
		vertex->normal[1] = signed_byte(normal_x * sine + normal_y * cosine);
		lowest = SDL_min(lowest, vertex->position[1]);
		highest = SDL_max(highest, vertex->position[1]);
	}
	lift = -lowest - (highest - lowest) * sunk;
	for (uint32_t i = first_vertex; i < mesh->vertex_count; i++)
	{
		mesh->vertices[i].position[1] += lift;
	}
	for (uint32_t i = first_index; i + 2 < mesh->index_count; i += 3)
	{
		float top = -9.0f;

		for (int corner = 0; corner < 3; corner++)
		{
			top = SDL_max(top, mesh->vertices[mesh->indices[i + (uint32_t)corner]].position[1]);
		}
		if (top > -0.1f)
		{
			for (int corner = 0; corner < 3; corner++)
			{
				mesh->indices[kept++] = mesh->indices[i + (uint32_t)corner];
			}
		}
	}
	mesh->index_count = kept;
	// (the draw adds the shape's first vertex itself)
	for (uint32_t i = first_index; i < mesh->index_count; i++)
	{
		mesh->indices[i] -= first_vertex;
	}
}

// The shade: a round patch, dark in the middle, nothing at its side
static void add_shade(stone_mesh_t *mesh)
{
	enum
	{
		AROUND = 12
	};
	const vec3_t up = { 0.0f, 1.0f, 0.0f };
	uint32_t first = mesh->vertex_count;

	add_vertex(mesh, vec3_make(0.0f, 0.0f, 0.0f), up, 1.0f);
	for (int i = 0; i < AROUND; i++)
	{
		float turn = 2.0f * SDL_PI_F * (float)i / (float)AROUND;

		add_vertex(mesh, vec3_make(SDL_cosf(turn) * 0.75f, 0.0f, -SDL_sinf(turn) * 0.75f), up, 0.85f);
		add_vertex(mesh, vec3_make(SDL_cosf(turn) * 1.45f, 0.0f, -SDL_sinf(turn) * 1.45f), up, 0.0f);
	}
	SDL_assert(mesh->failed || mesh->vertex_count - first == 2u * AROUND + 1u);
	for (uint32_t i = 0; i < AROUND; i++)
	{
		uint32_t inner = 1u + 2u * i;
		uint32_t next = 1u + 2u * ((i + 1u) % AROUND);
		uint32_t corners[9] = { 0u, inner, next, inner, inner + 1u, next + 1u, inner, next + 1u, next };

		for (int k = 0; k < 9; k++)
		{
			add_index(mesh, corners[k]);
		}
	}
}

// --- The placing ----------------------------------------------------------

// The ground at a spot, as far as stones go
typedef enum
{
	GROUND_NONE = 0,                       // no stones on it
	GROUND_EARTH,
	GROUND_GRASS,
	GROUND_NEEDLES
} ground_kind_t;

// What the terrain shows nearest there (its cells moved as it moves them)
static ground_kind_t ground_at(const terrain_t *terrain, float x, float z)
{
	float grid_x = x / terrain->cell_size_meters;
	float grid_z = z / terrain->cell_size_meters;
	int32_t cell_x;
	int32_t cell_z;
	const uint8_t *cell;
	uint8_t shown;

	if (!terrain_world_to_cell(terrain, x, z, &cell_x, &cell_z))
	{
		return GROUND_NONE;
	}
	cell = &terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_z) * TERRAIN_MATERIAL_BYTES];
	if (cell[MATERIAL_MAP_SPARE] == MATERIAL_ROAD || (cell[MATERIAL_MAP_GROUND] & (MATERIAL_GROUND_NO_GRASS | MATERIAL_GROUND_HIDDEN)) != 0)
	{
		return GROUND_NONE;
	}
	scatter_ground_warp(&grid_x, &grid_z);
	cell_x = SDL_clamp((int32_t)SDL_lroundf(grid_x), 0, terrain->size - 1);
	cell_z = SDL_clamp((int32_t)SDL_lroundf(grid_z), 0, terrain->size - 1);
	cell = &terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_z) * TERRAIN_MATERIAL_BYTES];
	shown = cell[MATERIAL_MAP_COVER] != MATERIAL_NONE ? cell[MATERIAL_MAP_COVER] : cell[MATERIAL_MAP_BASE];
	switch (shown)
	{
	case MATERIAL_GRASS:
		return GROUND_GRASS;
	case MATERIAL_DIRT:
		return GROUND_EARTH;
	case MATERIAL_NEEDLES:
		return GROUND_NEEDLES;
	default:
		return GROUND_NONE;
	}
}

// A kind of stone: mostly the place's own, some strayed there
static int kind_at(ground_kind_t ground, bool worn, float x, float z, uint32_t *state)
{
	float place = SDL_clamp((noise_lattice_value(x * 0.05f + 61.0f, z * 0.05f + 23.0f) - 0.2f) / 0.6f, 0.0f, 0.999f);
	float chance = random_unit(state);
	bool own = random_unit(state) < 0.6f;

	chance = own ? place : chance;
	for (int i = 0; i < PICTURE_KINDS; i++)
	{
		float share = ground == GROUND_NEEDLES ? kinds[i].on_needles : (worn ? kinds[i].in_grass : kinds[i].on_earth);

		if (chance < share)
		{
			return i;
		}
		chance -= share;
	}
	return 0;
}

static void make_stone(const terrain_t *terrain, ground_kind_t ground, bool worn, float x, float z, float size, uint32_t *state, stone_t *stone_out)
{
	int shape = SDL_min((int)(random_unit(state) * SHAPES_PER_SORT), SHAPES_PER_SORT - 1) + (worn ? SHAPES_PER_SORT : 0);
	uint32_t turn = (uint32_t)(random_unit(state) * 255.99f);
	uint32_t tint = (uint32_t)(random_unit(state) * 15.99f);
	uint32_t kind = (uint32_t)kind_at(ground, worn, x, z, state);
	uint32_t size_byte = (uint32_t)SDL_lroundf(SDL_sqrtf(SDL_min(size / MOST_SIZE, 1.0f)) * 255.0f);
	float rise[2];

	stone_out->x = x;
	stone_out->y = scatter_ground_height(terrain, x, z, rise);
	stone_out->z = z;
	stone_out->packed = size_byte | turn << 8 | (uint32_t)shape << 16 | (kind << 4 | tint) << 24;
	stone_out->rise[0] = (int16_t)SDL_lroundf(SDL_clamp(rise[0] / MOST_RISE, -1.0f, 1.0f) * 32767.0f);
	stone_out->rise[1] = (int16_t)SDL_lroundf(SDL_clamp(rise[1] / MOST_RISE, -1.0f, 1.0f) * 32767.0f);
}

// The stone of a layer's spot (counted from the map's corner), if one lies
// there: in heaps with little between them, many where the ground is bare,
// few in the grass, most of them small. what_out: the ground under it
static bool stone_at_spot(const terrain_t *terrain, scatter_look_t look, const layer_t *layer, int32_t spot_x, int32_t spot_z, stone_t *stone_out,
	float *size_out, ground_kind_t *ground_out, bool *worn_out)
{
	const float spot_meters = layer->tile_meters / (float)layer->spots;
	const float less = SDL_powf(layer->least_size / layer->most_size, 1.39f);
	uint32_t state = scatter_spot_hash(spot_x + 7919 * layer->spots, spot_z);
	float x = ((float)spot_x + random_unit(&state)) * spot_meters;
	float z = ((float)spot_z + random_unit(&state)) * spot_meters;
	float drawn = random_unit(&state);
	float heap;
	float chance;
	float turf = 0.0f;
	float size;
	ground_kind_t ground;

	if (drawn > 0.78f * layer->chance)
	{
		return false;
	}
	heap = smooth(0.42f, 0.72f, noise_lattice_value(x * 0.9f + 17.0f, z * 0.9f + 40.0f) * 0.65f + noise_lattice_value(x * 2.7f, z * 2.7f + 8.0f) * 0.35f);
	chance = (0.03f + 0.75f * heap) * layer->chance;
	if (drawn > chance)
	{
		return false;
	}
	ground = ground_at(terrain, x, z);
	if (ground == GROUND_NONE)
	{
		return false;
	}
	if (ground == GROUND_GRASS)
	{
		turf = scatter_test_turf(look, x, z);
	}
	// (gravel in thick grass is not seen: none)
	if (drawn > chance * (ground == GROUND_NEEDLES ? 0.5f : 1.0f - 0.86f * turf) || (layer->crumbs && turf > 0.6f))
	{
		return false;
	}
	size = layer->least_size / SDL_powf(1.0f - random_unit(&state) * (1.0f - less), 0.72f);
	size = SDL_clamp(size * (0.75f + 0.45f * heap) * (turf > 0.6f ? 1.4f : 1.0f), layer->least_size, layer->most_size);
	*worn_out = ground == GROUND_GRASS && turf >= 0.45f;
	*size_out = size;
	*ground_out = ground;
	make_stone(terrain, ground, *worn_out, x, z, size, &state, stone_out);
	return true;
}

int scatter_stones_lying(const terrain_t *terrain, scatter_look_t look, float x, float z, float side_meters, float (*places_out)[3], int most)
{
	int count = 0;

	for (int which = LAYER_PEBBLES; which < LAYER_COUNT; which++)
	{
		const layer_t *layer = &layers[which];
		float spot_meters = layer->tile_meters / (float)layer->spots;
		// (those just outside reach into it)
		int32_t first_x = (int32_t)SDL_floorf((x - layer->most_size) / spot_meters);
		int32_t first_z = (int32_t)SDL_floorf((z - layer->most_size) / spot_meters);
		int32_t last_x = (int32_t)SDL_floorf((x + side_meters + layer->most_size) / spot_meters);
		int32_t last_z = (int32_t)SDL_floorf((z + side_meters + layer->most_size) / spot_meters);

		for (int32_t j = first_z; j <= last_z; j++)
		{
			for (int32_t i = first_x; i <= last_x && count < most; i++)
			{
				stone_t stone;
				float size;
				ground_kind_t ground;
				bool worn;

				if (stone_at_spot(terrain, look, layer, i, j, &stone, &size, &ground, &worn) && size >= LEAST_SIZE_OFF_GRASS)
				{
					places_out[count][0] = stone.x;
					places_out[count][1] = stone.z;
					places_out[count][2] = size;
					count++;
				}
			}
		}
	}
	return count;
}

// The stones of a tile, the biggest first: of a far one the first part
// alone is looked at
static void place_tile(const terrain_t *terrain, scatter_look_t look, const layer_t *layer, stone_tile_t *tile, stone_t *stones_out)
{
	static _Thread_local stone_t placed[GRAVEL_CAPACITY];
	const float low_x = (float)tile->x * layer->tile_meters;
	const float low_z = (float)tile->z * layer->tile_meters;
	int count = 0;
	uint32_t next[256];

	for (int32_t i = 0; i < layer->spots * layer->spots && count < layer->capacity; i++)
	{
		float size;
		ground_kind_t ground;
		bool worn;

		if (stone_at_spot(terrain, look, layer, tile->x * layer->spots + i % layer->spots, tile->z * layer->spots + i / layer->spots, &placed[count],
			&size, &ground, &worn))
		{
			count++;
		}
	}
	// Crumbs round the bigger ones whose middle is in this tile
	for (int which = LAYER_PEBBLES; which < LAYER_COUNT && layer->crumbs; which++)
	{
		const layer_t *bigger = &layers[which];
		int32_t side = (int32_t)SDL_lroundf(layer->tile_meters * (float)bigger->spots / bigger->tile_meters);

		for (int32_t i = 0; i < side * side; i++)
		{
			stone_t stone;
			float size;
			ground_kind_t ground;
			bool worn;
			uint32_t state = scatter_spot_hash(tile->x * side + i % side, tile->z * side + i / side + 4001 * which);

			if (!stone_at_spot(terrain, look, bigger, tile->x * side + i % side, tile->z * side + i / side, &stone, &size, &ground, &worn) || size < 0.045f)
			{
				continue;
			}
			for (int k = 0; k < 7 && count < layer->capacity; k++)
			{
				float around = random_between(&state, 0.0f, 2.0f * SDL_PI_F);
				float away = size * random_between(&state, 1.0f, 2.4f);
				float crumb = random_between(&state, 0.006f, 0.018f);

				make_stone(terrain, ground, worn, stone.x + SDL_cosf(around) * away, stone.z + SDL_sinf(around) * away, crumb, &state, &placed[count++]);
			}
		}
	}
	SDL_zeroa(tile->from_size);
	tile->lowest = scatter_ground_height(terrain, low_x, low_z, (float[2]){ 0.0f, 0.0f });
	tile->highest = tile->lowest;
	for (int i = 0; i < count; i++)
	{
		tile->from_size[placed[i].packed & 255u]++;
		tile->lowest = SDL_min(tile->lowest, placed[i].y);
		tile->highest = SDL_max(tile->highest, placed[i].y);
	}
	for (int size = 255; size >= 0; size--)
	{
		// (those over it go before)
		next[size] = tile->from_size[size + 1];
		tile->from_size[size] = (uint16_t)(tile->from_size[size] + tile->from_size[size + 1]);
	}
	for (int i = 0; i < count; i++)
	{
		stones_out[next[placed[i].packed & 255u]++] = placed[i];
	}
}

static uint32_t tile_revision(const terrain_t *terrain, const layer_t *layer, const stone_tile_t *tile)
{
	return scatter_ground_revision(terrain, (float)tile->x * layer->tile_meters, (float)tile->z * layer->tile_meters, layer->tile_meters,
		3.0f * terrain->cell_size_meters);
}

// --- The pictures ---------------------------------------------------------

// A picture of data/textures (RGBA; stbi_image_free it), of the arrays'
// size: the first one's (0: none yet). NULL: none, or another size
static uint8_t *load_picture(const char *name, const char *suffix, int *size)
{
	char path[128];
	size_t bytes = 0;
	void *file;
	uint8_t *pixels;
	int width = 0;
	int height = 0;
	int channels = 0;

	SDL_snprintf(path, sizeof(path), "textures/%s%s.png", name, suffix);
	if (!file_io_data_file_exists(path))
	{
		return NULL;
	}
	file = file_io_load_data_file(path, &bytes);
	pixels = file != NULL ? stbi_load_from_memory(file, (int)bytes, &width, &height, &channels, 4) : NULL;
	SDL_free(file);
	if (pixels != NULL && (width != height || width < 4 || (*size != 0 && width != *size)))
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "%s is %d x %d: the stones' pictures have to be square and all of one size", path, width, height);
		stbi_image_free(pixels);
		return NULL;
	}
	if (pixels != NULL)
	{
		*size = width;
	}
	return pixels;
}

// A picture's levels, compressed, into an array's layer; NULL: one color all over
static bool upload_picture(gpu_texture_t *array, int layer, int size, texture_cache_kind_t kind, const uint8_t *pixels, const uint8_t plain[3])
{
	uint32_t side = (uint32_t)size;
	uint32_t levels = texture_cache_level_count(side, side);
	uint8_t *blocks = SDL_malloc(texture_cache_layer_bytes(side, side, levels));
	uint8_t *filled = pixels == NULL ? SDL_malloc((size_t)side * side * 4) : NULL;
	bool made = blocks != NULL && (pixels != NULL || filled != NULL);

	for (size_t i = 0; filled != NULL && i < (size_t)side * side; i++)
	{
		SDL_memcpy(&filled[i * 4], plain, 3);
		filled[i * 4 + 3] = 255;
	}
	if (made)
	{
		texture_cache_encode_layer(pixels != NULL ? pixels : filled, side, side, levels, kind, blocks);
		texture_cache_upload_layer(array, (uint32_t)layer, side, side, levels, blocks);
	}
	SDL_free(blocks);
	SDL_free(filled);
	return made;
}

static bool load_pictures(scatter_stones_t *stones)
{
	static const uint8_t level_normal[3] = { 128, 128, 255 };
	uint8_t *colors[PICTURE_KINDS];
	uint8_t *normals[PICTURE_KINDS];
	int size = 0;
	int missing = 0;
	bool made = true;

	for (int i = 0; i < PICTURE_KINDS; i++)
	{
		colors[i] = load_picture(kinds[i].picture, "", &size);
		normals[i] = load_picture(kinds[i].picture, "_normal", &size);
		missing += colors[i] == NULL ? 1 : 0;
	}
	if (missing > 0)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "The scattered stones: %d of their %d pictures are not there, plain colors instead "
			"(tools/potop_texture --seed 1 pebbles pebble makes them)", missing, PICTURE_KINDS);
	}
	size = size == 0 ? 64 : size;
	{
		uint32_t side = (uint32_t)size;
		uint32_t levels = texture_cache_level_count(side, side);

		stones->color_array = texture_cache_create_array(side, side, PICTURE_KINDS, levels);
		stones->normal_array = texture_cache_create_array(side, side, PICTURE_KINDS, levels);
		made = stones->color_array != NULL && stones->normal_array != NULL;
	}
	for (int i = 0; i < PICTURE_KINDS; i++)
	{
		if (made)
		{
			made = upload_picture(stones->color_array, i, size, TEXTURE_CACHE_COLOR, colors[i], kinds[i].color)
				&& upload_picture(stones->normal_array, i, size, TEXTURE_CACHE_NORMAL, normals[i], level_normal);
		}
		if (colors[i] != NULL)
		{
			stbi_image_free(colors[i]);
		}
		if (normals[i] != NULL)
		{
			stbi_image_free(normals[i]);
		}
	}
	return made;
}

// --- The trial ------------------------------------------------------------

static bool make_pipelines(scatter_stones_t *stones)
{
	static const SDL_GPUVertexBufferDescription buffers[2] =
	{
		{ 0, sizeof(stone_vertex_t), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
		{ 1, sizeof(uint32_t) * SHOWN_WORDS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	};
	static const SDL_GPUVertexAttribute attributes[4] =
	{
		{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
		{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 12 },
		{ 2, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT4, 0 },
		{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT2, 16 },
	};
	gpu_compute_layout_t layout;
	gpu_pipeline_info_t info;

	SDL_zero(layout);
	layout.samplers = 6;
	layout.readonly_storage_buffers = 2;
	layout.readwrite_storage_buffers = 2;
	layout.uniform_buffers = 2;
	layout.threads_x = CULL_THREADS;
	stones->cull_pipeline = gpu_load_compute("scatter_stones.comp", &layout);
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("scatter_stones.vert", 0, 0, 1);
	// (as the blades': grass.c)
	info.fragment_shader = gpu_table_available() && gpu_rays_available() ? gpu_load_shader("scatter_stones.frag.shadows", 5, LIGHTS_STORAGE_BUFFERS, 1) : NULL;
	if (info.fragment_shader == NULL)
	{
		info.fragment_shader = gpu_load_shader("scatter_stones.frag", 5, LIGHTS_STORAGE_BUFFERS, 1);
	}
	info.vertex_buffers = buffers;
	info.vertex_buffer_count = 2;
	info.vertex_attributes = attributes;
	info.vertex_attribute_count = 4;
	info.primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
	info.cull = SDL_GPU_CULLMODE_BACK;
	info.depth_test = true;
	info.depth_write = true;
	info.multisampled = true;
	if (info.vertex_shader != NULL && info.fragment_shader != NULL)
	{
		stones->pipeline = gpu_make_pipeline(&info, "scattered stones");
	}
	if (info.vertex_shader != NULL)
	{
		gpu_release_shader(info.vertex_shader);
	}
	if (info.fragment_shader != NULL)
	{
		gpu_release_shader(info.fragment_shader);
	}
	info.vertex_shader = gpu_load_shader("scatter_stones_shade.vert", 0, 0, 1);
	info.fragment_shader = gpu_load_shader("scatter_stones_shade.frag", 0, 0, 1);
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.depth_write = false;
	// (it lies on the terrain's own triangles: a little towards the eye)
	info.depth_bias_constant = -4.0f;
	info.depth_bias_slope = -2.0f;
	info.blend = GPU_BLEND_MULTIPLY;
	info.color_only = true;
	if (info.vertex_shader != NULL && info.fragment_shader != NULL)
	{
		stones->shade_pipeline = gpu_make_pipeline(&info, "scattered stones: shade");
	}
	if (info.vertex_shader != NULL)
	{
		gpu_release_shader(info.vertex_shader);
	}
	if (info.fragment_shader != NULL)
	{
		gpu_release_shader(info.fragment_shader);
	}
	return stones->cull_pipeline != NULL && stones->pipeline != NULL && stones->shade_pipeline != NULL;
}

void scatter_stones_stop(scatter_stones_t *stones)
{
	gpu_buffer_t *buffers[7] = { stones->vertex_buffer, stones->index_buffer, stones->stone_buffer, stones->group_buffer, stones->shown_buffer,
		stones->count_buffer, stones->argument_buffer };

	for (int i = 0; i < 7; i++)
	{
		if (buffers[i] != NULL)
		{
			gpu_release_buffer(buffers[i]);
		}
	}
	if (stones->color_array != NULL)
	{
		gpu_release_texture(stones->color_array);
	}
	if (stones->normal_array != NULL)
	{
		gpu_release_texture(stones->normal_array);
	}
	if (stones->cull_pipeline != NULL)
	{
		gpu_release_compute_pipeline(stones->cull_pipeline);
	}
	if (stones->pipeline != NULL)
	{
		gpu_release_pipeline(stones->pipeline);
	}
	if (stones->shade_pipeline != NULL)
	{
		gpu_release_pipeline(stones->shade_pipeline);
	}
	SDL_free(stones->tiles);
	SDL_free(stones->laid);
	SDL_free(stones->groups);
	SDL_zerop(stones);
}

void scatter_stones_forget(scatter_stones_t *stones)
{
	for (int i = 0; stones->tiles != NULL && i < TILE_COUNT; i++)
	{
		stones->tiles[i].placed = false;
	}
}

bool scatter_stones_start(scatter_stones_t *stones)
{
	const uint32_t room[LEVEL_COUNT] = { SHOWN_ROOM_0, SHOWN_ROOM_1, SHOWN_ROOM_2 };
	uint32_t arguments[DRAW_COUNT][DRAW_ARGUMENT_WORDS];
	uint32_t shown_first = 0;
	stone_mesh_t mesh;
	bool made;

	scatter_stones_stop(stones);
	SDL_zero(mesh);
	SDL_zeroa(arguments);
	for (int draw = 0; draw < STONE_DRAWS; draw++)
	{
		uint32_t *words = arguments[draw];

		words[2] = mesh.index_count;
		words[3] = mesh.vertex_count;
		add_shape(&mesh, draw / LEVEL_COUNT, draw % LEVEL_COUNT);
		words[0] = mesh.index_count - words[2];
		words[4] = shown_first;
		shown_first += room[draw % LEVEL_COUNT];
	}
	{
		uint32_t shade_index = mesh.index_count;
		uint32_t shade_vertex = mesh.vertex_count;

		add_shade(&mesh);
		for (int draw = 0; draw < STONE_DRAWS; draw++)
		{
			uint32_t *words = arguments[STONE_DRAWS + draw];

			words[0] = mesh.index_count - shade_index;
			words[2] = shade_index;
			words[3] = shade_vertex;
			words[4] = arguments[draw][4];
		}
	}
	stones->tiles = SDL_calloc(TILE_COUNT, sizeof(stone_tile_t));
	stones->laid = SDL_malloc(sizeof(stone_t) * GRAVEL_CAPACITY * TILES_AT_ONCE);
	stones->groups = SDL_malloc(sizeof(uint32_t) * 2 * MOST_GROUPS);
	made = !mesh.failed && stones->tiles != NULL && stones->laid != NULL && stones->groups != NULL && make_pipelines(stones) && load_pictures(stones);
	if (made)
	{
		stones->vertex_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, mesh.vertex_count * (uint32_t)sizeof(stone_vertex_t));
		stones->index_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, mesh.index_count * (uint32_t)sizeof(uint32_t));
		stones->stone_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)STONE_ROOM * (uint32_t)sizeof(stone_t));
		stones->group_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, sizeof(uint32_t) * 2 * MOST_GROUPS);
		stones->shown_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			shown_first * SHOWN_WORDS * (uint32_t)sizeof(uint32_t));
		stones->count_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, sizeof(arguments));
		stones->argument_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDIRECT, sizeof(arguments));
		made = stones->vertex_buffer != NULL && stones->index_buffer != NULL && stones->stone_buffer != NULL && stones->group_buffer != NULL
			&& stones->shown_buffer != NULL && stones->count_buffer != NULL && stones->argument_buffer != NULL;
	}
	if (made)
	{
		gpu_vram_name(stones->stone_buffer, "scattered stones");
		gpu_vram_name(stones->shown_buffer, "scattered stones");
		gpu_vram_name(stones->color_array, "scattered stones");
		gpu_vram_name(stones->normal_array, "scattered stones");
		gpu_upload_buffer(stones->vertex_buffer, 0, mesh.vertices, sizeof(stone_vertex_t) * mesh.vertex_count);
		gpu_upload_buffer(stones->index_buffer, 0, mesh.indices, sizeof(uint32_t) * mesh.index_count);
		gpu_upload_buffer(stones->count_buffer, 0, arguments, sizeof(arguments));
		stones->on = true;
	}
	SDL_free(mesh.vertices);
	SDL_free(mesh.indices);
	if (!made)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "The scattered stones: their shaders or buffers are not there; none");
		scatter_stones_stop(stones);
	}
	return made;
}

// Lays the tiles round the eye that are not there yet, or whose ground
// changed, the nearest first, a few a frame
static void lay_tiles(scatter_stones_t *stones, const terrain_t *terrain, const layer_t *layer, vec3_t eye)
{
	int32_t eye_x = (int32_t)SDL_floorf(eye.x / layer->tile_meters);
	int32_t eye_z = (int32_t)SDL_floorf(eye.z / layer->tile_meters);
	uint64_t now = SDL_GetTicks();
	stone_t *laid = stones->laid;
	int chosen[TILES_AT_ONCE];
	float distances[TILES_AT_ONCE];
	int chosen_count = 0;
	int missing = 0;

	for (int slot = 0; slot < layer->tiles_a_side * layer->tiles_a_side; slot++)
	{
		stone_tile_t *tile = &stones->tiles[layer->first_tile + slot];
		int32_t x = scatter_tile_of_slot(layer->tiles_a_side, slot % layer->tiles_a_side, eye_x);
		int32_t z = scatter_tile_of_slot(layer->tiles_a_side, slot / layer->tiles_a_side, eye_z);
		float distance;
		int at;

		if (tile->x != x || tile->z != z)
		{
			tile->x = x;
			tile->z = z;
			tile->placed = false;
			tile->laid = false;
			tile->again_ticks = 0;
		}
		if (tile->placed && (tile->ground_revision == tile_revision(terrain, layer, tile)
			|| (tile->again_ticks != 0 && now < tile->again_ticks + TILE_AGAIN_MILLISECONDS)))
		{
			continue;
		}
		missing++;
		// (kept in order, the nearest first)
		distance = scatter_square_distance((float)x * layer->tile_meters, (float)z * layer->tile_meters, layer->tile_meters, eye);
		if (chosen_count == TILES_AT_ONCE && distance >= distances[chosen_count - 1])
		{
			continue;
		}
		at = chosen_count < TILES_AT_ONCE ? chosen_count++ : chosen_count - 1;
		for (; at > 0 && distances[at - 1] > distance; at--)
		{
			distances[at] = distances[at - 1];
			chosen[at] = chosen[at - 1];
		}
		distances[at] = distance;
		chosen[at] = slot;
	}
	if (missing >= MANY_TILES_MISSING)
	{
#pragma omp parallel for schedule(dynamic)
		for (int i = 0; i < chosen_count; i++)
		{
			place_tile(terrain, stones->look, layer, &stones->tiles[layer->first_tile + chosen[i]], &laid[i * layer->capacity]);
		}
	}
	else
	{
		chosen_count = SDL_min(chosen_count, TILES_A_FRAME);
		for (int i = 0; i < chosen_count; i++)
		{
			place_tile(terrain, stones->look, layer, &stones->tiles[layer->first_tile + chosen[i]], &laid[i * layer->capacity]);
		}
	}
	for (int i = 0; i < chosen_count; i++)
	{
		stone_tile_t *tile = &stones->tiles[layer->first_tile + chosen[i]];

		// (laid once already: again)
		tile->again_ticks = tile->laid ? now : 0;
		tile->laid = true;
		tile->placed = true;
		tile->ground_revision = tile_revision(terrain, layer, tile);
		if (tile->from_size[0] > 0)
		{
			gpu_upload_buffer(stones->stone_buffer, (layer->first_stone + (uint32_t)(chosen[i] * layer->capacity)) * (uint32_t)sizeof(stone_t),
				&laid[i * layer->capacity], sizeof(stone_t) * tile->from_size[0]);
		}
	}
}

// The tiles in view, each cut into groups of CULL_THREADS stones, those big
// enough to be seen from its nearest: uploaded. How many groups
static uint32_t gather_groups(scatter_stones_t *stones, const frustum_t *frustum, vec3_t eye)
{
	uint32_t group_count = 0;

	for (int which = 0; which < LAYER_COUNT; which++)
	{
		const layer_t *layer = &layers[which];

		for (int slot = 0; slot < layer->tiles_a_side * layer->tiles_a_side; slot++)
		{
			const stone_tile_t *tile = &stones->tiles[layer->first_tile + slot];
			uint32_t first_stone = layer->first_stone + (uint32_t)(slot * layer->capacity);
			float low[3] = { (float)tile->x * layer->tile_meters - 0.4f, tile->lowest - 0.2f, (float)tile->z * layer->tile_meters - 0.4f };
			float high[3] = { low[0] + layer->tile_meters + 0.8f, tile->highest + 0.3f, low[2] + layer->tile_meters + 0.8f };
			float distance;
			uint32_t count;

			if (!tile->placed || tile->from_size[0] == 0)
			{
				continue;
			}
			distance = scatter_square_distance((float)tile->x * layer->tile_meters, (float)tile->z * layer->tile_meters, layer->tile_meters, eye);
			if (distance >= layer->most_size * SEEN_SIZES || !scatter_box_seen(frustum, low, high))
			{
				continue;
			}
			// (the smallest seen from there; one less, for the rounding)
			count = tile->from_size[SDL_clamp((int)(SDL_sqrtf(distance / SEEN_SIZES / MOST_SIZE) * 255.0f) - 1, 0, 255)];
			for (uint32_t first = 0; first < count && group_count < MOST_GROUPS; first += CULL_THREADS)
			{
				stones->groups[group_count * 2] = first_stone + first;
				stones->groups[group_count * 2 + 1] = SDL_min(count - first, (uint32_t)CULL_THREADS);
				group_count++;
			}
		}
	}
	if (group_count > 0)
	{
		gpu_upload_buffer(stones->group_buffer, 0, stones->groups, sizeof(uint32_t) * 2 * group_count);
	}
	return group_count;
}

static void dispatch(const scatter_stones_t *stones, const grass_world_t *world, cull_uniforms_t *uniforms, int mode, uint32_t groups)
{
	// (what is not there: anything stands in, not read)
	gpu_sampled_texture_t samplers[6] =
	{
		{ world->variation_texture, gpu.linear_repeat },
		{ world->sky_occlusion_texture != NULL ? world->sky_occlusion_texture : world->variation_texture, gpu.linear_clamp },
		{ world->sky_layers_texture != NULL ? world->sky_layers_texture : world->variation_texture, gpu.linear_clamp },
		{ world->cloud_shadow_texture != NULL ? world->cloud_shadow_texture : world->variation_texture, gpu.linear_repeat },
		{ world->overlay_texture != NULL ? world->overlay_texture : world->variation_texture, gpu.nearest_clamp },
		{ world->water_texture, gpu.nearest_clamp },
	};
	SDL_GPUStorageBufferReadWriteBinding read_write[2];
	gpu_buffer_t *read_only[2] = { stones->stone_buffer, stones->group_buffer };
	gpu_compute_pass_t *compute;

	SDL_zeroa(read_write);
	read_write[0].buffer = stones->shown_buffer;
	read_write[1].buffer = stones->count_buffer;
	compute = gpu_compute_begin_described(NULL, 0, read_write, 2);
	if (compute == NULL)
	{
		return;
	}
	gpu_compute_pipeline(compute, stones->cull_pipeline);
	gpu_compute_textures(compute, 0, samplers, 6);
	gpu_compute_read_buffers(compute, 0, read_only, 2);
	uniforms->control[0] = mode;
	gpu_compute_push_block(0, world->scene, sizeof(*world->scene));
	gpu_compute_push_block(1, uniforms, sizeof(*uniforms));
	gpu_compute_dispatch(compute, groups, 1, 1);
	gpu_compute_end(compute);
}

void scatter_stones_prepare(scatter_stones_t *stones, const camera_t *camera, const terrain_t *terrain, const render_settings_t *render,
	const grass_world_t *world, scatter_look_t look)
{
	cull_uniforms_t uniforms;
	frustum_t frustum = frustum_from_matrix(camera->view_projection);
	uint32_t group_count;
	gpu_copy_pass_t *copy;

	stones->prepared = false;
	if (!stones->on || terrain->materials == NULL || gpu_commands() == NULL || world->scene == NULL || world->variation_texture == NULL
		|| world->water_texture == NULL || world->far_shadow_texture == NULL || world->near_shadow_texture == NULL)
	{
		return;
	}
	if (stones->look != look)
	{
		scatter_stones_forget(stones);
		stones->look = look;
	}
	for (int i = 0; i < LAYER_COUNT; i++)
	{
		lay_tiles(stones, terrain, &layers[i], camera->eye_position);
	}
	group_count = gather_groups(stones, &frustum, camera->eye_position);
	if (group_count == 0)
	{
		return;
	}
	SDL_zero(uniforms);
	for (int i = 0; i < 6; i++)
	{
		uniforms.planes[4 * i] = frustum.planes[i].a;
		uniforms.planes[4 * i + 1] = frustum.planes[i].b;
		uniforms.planes[4 * i + 2] = frustum.planes[i].c;
		uniforms.planes[4 * i + 3] = frustum.planes[i].d;
	}
	uniforms.eye[0] = camera->eye_position.x;
	uniforms.eye[1] = camera->eye_position.y;
	uniforms.eye[2] = camera->eye_position.z;
	uniforms.eye[3] = SEEN_SIZES;
	uniforms.ground[0] = (float)world->map_size;
	uniforms.ground[1] = world->cell_size_meters;
	uniforms.snow[0] = render->snow_height_fraction;
	uniforms.snow[1] = render->snow_aspect_shift;
	uniforms.snow[2] = world->max_height_meters;
	uniforms.snow[3] = world->overlay_texture != NULL ? 1.0f : 0.0f;
	uniforms.room[0] = SHOWN_ROOM_0;
	uniforms.room[1] = SHOWN_ROOM_1;
	uniforms.room[2] = SHOWN_ROOM_2;
	uniforms.control[1] = STONE_DRAWS;
	uniforms.control[2] = DRAW_COUNT;
	// (the frame's uploads go up only after this: the tiles laid, the
	// groups have to be there before the shader reads them)
	gpu_flush_uploads();
	dispatch(stones, world, &uniforms, MODE_BEGIN, (DRAW_COUNT + CULL_THREADS - 1) / CULL_THREADS);
	dispatch(stones, world, &uniforms, MODE_CULL, group_count);
	dispatch(stones, world, &uniforms, MODE_END, (DRAW_COUNT + CULL_THREADS - 1) / CULL_THREADS);
	copy = gpu_copy_begin();
	if (copy == NULL)
	{
		return;
	}
	{
		SDL_GPUBufferLocation source = { stones->count_buffer, 0 };
		SDL_GPUBufferLocation destination = { stones->argument_buffer, 0 };

		gpu_copy_buffer_at(copy, &source, &destination, sizeof(uint32_t) * DRAW_COUNT * DRAW_ARGUMENT_WORDS);
	}
	gpu_copy_end(copy);
	stones->prepared = true;
}

static void bind_shapes(const scatter_stones_t *stones, gpu_render_pass_t *pass)
{
	gpu_buffer_binding_t vertices[2] = { { stones->vertex_buffer, 0 }, { stones->shown_buffer, 0 } };

	gpu_pass_vertex_bindings(pass, 0, vertices, 2);
	gpu_pass_index_buffer(pass, stones->index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
}

void scatter_stones_draw(scatter_stones_t *stones, gpu_render_pass_t *pass, const grass_world_t *world)
{
	gpu_sampled_texture_t fragment_samplers[5] =
	{
		{ world->far_shadow_texture, gpu.shadow_compare },
		{ world->near_shadow_texture, gpu.shadow_compare },
		{ world->variation_texture, gpu.linear_repeat },
		{ stones->color_array, gpu.linear_repeat },
		{ stones->normal_array, gpu.linear_repeat },
	};

	if (!stones->prepared || pass == NULL)
	{
		return;
	}
	gpu_pass_pipeline(pass, stones->pipeline);
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, fragment_samplers, 5);
	lights_bind(pass);
	bind_shapes(stones, pass);
	gpu_draw_indexed_indirect(pass, stones->argument_buffer, 0, STONE_DRAWS);
}

void scatter_stones_draw_shade(scatter_stones_t *stones, gpu_render_pass_t *pass)
{
	if (!stones->prepared || pass == NULL)
	{
		return;
	}
	gpu_pass_pipeline(pass, stones->shade_pipeline);
	bind_shapes(stones, pass);
	gpu_draw_indexed_indirect(pass, stones->argument_buffer, sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * STONE_DRAWS, STONE_DRAWS);
}
