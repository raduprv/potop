// Making props: see prop_grow.h.
//
// Rocks and walls are carved: each stone is a shape told by its distance
// (a signed distance: below 0 inside it), a lump between an ellipsoid and a
// rounded block, made lumpy with noise, cut flat where it split (facets) and
// at its foot, grooved between its layers, holed through. A wall is many
// such stones laid in courses, a heap of pebbles a few. The distances on a
// grid of cells, the surface is found where they change sign (surface
// nets: a vertex in each cell the surface passes through, a quad across
// each edge it crosses), and what the moss, the lichen and the snow need is
// asked of the same distances: how hidden each vertex is (its crevices),
// how sharp the surface is there (its edges) and how much sky it sees.
//
// A fence is built of pieces of wood, each a prism (a board, a post, a
// picket with its pointed top), every face its own, with texture
// coordinates along its grain from a random place of the wood's texture.

// (mkdir, strtok_r: POSIX)
#define _DEFAULT_SOURCE
#include "prop_grow.h"

#include <math.h>
#include <time.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image_write.h"
#include "tool_files.h"

#define PROP_PI 3.14159265358979f
#define MAX_FACETS 16
#define MAX_HOLES 4
#define MAX_STONES 1024
#define SKY_DIRECTIONS 24
#define TEXTURE_SIZE 1024
// The wood's texture: the side grain above this (of its height), the ends below
#define WOOD_SIDE_PART 0.75f

static char last_error[1024];

static void prop_error(const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	vsnprintf(last_error, sizeof(last_error), format, arguments);
	va_end(arguments);
}

const char *prop_last_error(void)
{
	return last_error;
}

// ---------------------------------------------------------------------------
// Small helpers

typedef struct
{
	float x;
	float y;
	float z;
} vec_t;

static vec_t vec(float x, float y, float z)
{
	vec_t v = { x, y, z };

	return v;
}

static vec_t add(vec_t a, vec_t b) { return vec(a.x + b.x, a.y + b.y, a.z + b.z); }
static vec_t sub(vec_t a, vec_t b) { return vec(a.x - b.x, a.y - b.y, a.z - b.z); }
static vec_t scale(vec_t a, float s) { return vec(a.x * s, a.y * s, a.z * s); }
static float dot(vec_t a, vec_t b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float length_of(vec_t a) { return sqrtf(dot(a, a)); }

static vec_t cross(vec_t a, vec_t b)
{
	return vec(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x);
}

static vec_t normalized(vec_t a)
{
	float length = length_of(a);

	return length > 1e-12f ? scale(a, 1.0f / length) : vec(0.0f, 1.0f, 0.0f);
}

static float clamp_float(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

static float smooth_step(float low, float high, float value)
{
	float t = clamp_float((value - low) / (high - low), 0.0f, 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

static float minimum_of(float a, float b) { return a < b ? a : b; }
static float maximum_of(float a, float b) { return a > b ? a : b; }

// A random number generator of its own (a seed gives the same prop on any
// machine)
typedef struct
{
	uint64_t state;
} random_t;

static uint32_t random_next(random_t *random)
{
	uint64_t old = random->state;
	uint32_t shifted;
	uint32_t rotation;

	random->state = old * 6364136223846793005ull + 1442695040888963407ull;
	shifted = (uint32_t)(((old >> 18u) ^ old) >> 27u);
	rotation = (uint32_t)(old >> 59u);
	return (shifted >> rotation) | (shifted << ((-rotation) & 31u));
}

static void random_seed(random_t *random, uint32_t seed)
{
	random->state = 0x853c49e6748fea9bull ^ ((uint64_t)seed * 0x9E3779B97F4A7C15ull);
	random_next(random);
	random_next(random);
}

// 0..1
static float random_unit(random_t *random)
{
	return (float)(random_next(random) >> 8) / 16777216.0f;
}

static float random_between(random_t *random, float low, float high)
{
	return low + (high - low) * random_unit(random);
}

// ---------------------------------------------------------------------------
// Noise

static uint32_t hash_cell(int x, int y, int z, uint32_t seed)
{
	uint32_t h = seed * 0x9E3779B1u ^ (uint32_t)x * 0x85EBCA77u ^ (uint32_t)y * 0xC2B2AE3Du ^ (uint32_t)z * 0x27D4EB2Fu;

	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	h ^= h >> 15;
	return h;
}

static float gradient_dot(uint32_t hash, float x, float y, float z)
{
	switch (hash % 12u)
	{
		case 0: return x + y;
		case 1: return -x + y;
		case 2: return x - y;
		case 3: return -x - y;
		case 4: return x + z;
		case 5: return -x + z;
		case 6: return x - z;
		case 7: return -x - z;
		case 8: return y + z;
		case 9: return -y + z;
		case 10: return y - z;
		default: return -y - z;
	}
}

static float fade_curve(float t)
{
	return t * t * t * (t * (t * 6.0f - 15.0f) + 10.0f);
}

static float lerp(float a, float b, float t)
{
	return a + (b - a) * t;
}

// Gradient noise in 3D, about -1..1
static float noise3(vec_t p, uint32_t seed)
{
	float fx = floorf(p.x);
	float fy = floorf(p.y);
	float fz = floorf(p.z);
	int x = (int)fx;
	int y = (int)fy;
	int z = (int)fz;
	float dx = p.x - fx;
	float dy = p.y - fy;
	float dz = p.z - fz;
	float u = fade_curve(dx);
	float v = fade_curve(dy);
	float w = fade_curve(dz);
	float corners[8];

	for (int c = 0; c < 8; c++)
	{
		int ox = c & 1;
		int oy = (c >> 1) & 1;
		int oz = (c >> 2) & 1;

		corners[c] = gradient_dot(hash_cell(x + ox, y + oy, z + oz, seed), dx - (float)ox, dy - (float)oy, dz - (float)oz);
	}
	return lerp(lerp(lerp(corners[0], corners[1], u), lerp(corners[2], corners[3], u), v),
		lerp(lerp(corners[4], corners[5], u), lerp(corners[6], corners[7], u), v), w);
}

static float fractal3(vec_t p, int octaves, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 0.5f;

	for (int o = 0; o < octaves; o++)
	{
		sum += amplitude * noise3(p, seed + (uint32_t)o * 101u);
		p = scale(p, 2.03f);
		amplitude *= 0.5f;
	}
	return sum * 1.6f;
}

// ---------------------------------------------------------------------------
// Stones

typedef struct
{
	vec_t center;
	vec_t axes[3];                       // its own x, y, z in the model's
	vec_t half;                          // its half sizes
	float boxiness;
	float lumps;                         // meters
	float lump_size;
	float grain;                         // meters
	float bottom;                        // its foot cut flat here (its own y)
	int facet_count;
	vec_t facet_normals[MAX_FACETS];
	float facet_offsets[MAX_FACETS];
	float layers;                        // meters deep, the grooves
	float layer_spacing;
	vec_t layer_direction;
	int hole_count;
	vec_t hole_starts[MAX_HOLES];
	vec_t hole_ends[MAX_HOLES];
	float hole_radii[MAX_HOLES];
	uint32_t seed;
	float bound;                         // all of it within this of its center
} stone_t;

typedef struct ledge ledge_t;
typedef struct tor tor_t;

typedef struct
{
	stone_t *stones;
	int count;
	const ledge_t *ledge;                // a ledge's mass of layered rock besides (NULL: none)
	const tor_t *tor;                    // a tor's slabs besides (NULL: none)
} scene_t;

static float ledge_distance(const ledge_t *ledge, vec_t p);
static void ledge_bounds(const ledge_t *ledge, vec_t *low, vec_t *high);
static float tor_distance(const tor_t *tor, vec_t p, float give_up);
static void tor_bounds(const tor_t *tor, vec_t *low, vec_t *high);
static bool tor_sculpt(const tor_t *tor, prop_mesh_t *mesh);

static float segment_distance(vec_t p, vec_t a, vec_t b)
{
	vec_t along = sub(b, a);
	float t = clamp_float(dot(sub(p, a), along) / maximum_of(dot(along, along), 1e-9f), 0.0f, 1.0f);

	return length_of(sub(p, add(a, scale(along, t))));
}

static float stone_distance(const stone_t *stone, vec_t p)
{
	vec_t from = sub(p, stone->center);
	vec_t q = vec(dot(from, stone->axes[0]), dot(from, stone->axes[1]), dot(from, stone->axes[2]));
	float smallest = minimum_of(stone->half.x, minimum_of(stone->half.y, stone->half.z));
	float distance;

	// Between an ellipsoid and a rounded block
	{
		vec_t k = vec(q.x / stone->half.x, q.y / stone->half.y, q.z / stone->half.z);
		float ellipsoid = (length_of(k) - 1.0f) * smallest;
		float rounding = smallest * 0.3f;
		vec_t outside = vec(fabsf(q.x) - (stone->half.x - rounding), fabsf(q.y) - (stone->half.y - rounding),
			fabsf(q.z) - (stone->half.z - rounding));
		vec_t positive = vec(maximum_of(outside.x, 0.0f), maximum_of(outside.y, 0.0f), maximum_of(outside.z, 0.0f));
		float block = length_of(positive) + minimum_of(maximum_of(outside.x, maximum_of(outside.y, outside.z)), 0.0f) - rounding;

		distance = lerp(ellipsoid, block, stone->boxiness);
	}
	if (stone->lumps > 0.0f)
	{
		distance += stone->lumps * fractal3(scale(q, 1.0f / stone->lump_size), 4, stone->seed);
	}
	for (int f = 0; f < stone->facet_count; f++)
	{
		distance = maximum_of(distance, dot(q, stone->facet_normals[f]) - stone->facet_offsets[f]);
	}
	distance = maximum_of(distance, stone->bottom - q.y);
	if (stone->layers > 0.0f)
	{
		float s = dot(q, stone->layer_direction) / stone->layer_spacing + 0.25f * noise3(scale(q, 1.5f / stone->layer_spacing), stone->seed + 7u);
		float across = fabsf(s - floorf(s) - 0.5f) * 2.0f;
		float groove = across * across;

		groove *= groove;
		distance += stone->layers * groove * groove;
	}
	for (int h = 0; h < stone->hole_count; h++)
	{
		float radius = stone->hole_radii[h] * (1.0f + 0.25f * noise3(scale(q, 3.0f / stone->lump_size), stone->seed + 13u));

		distance = maximum_of(distance, radius - segment_distance(q, stone->hole_starts[h], stone->hole_ends[h]));
	}
	if (stone->grain > 0.0f)
	{
		distance += stone->grain * fractal3(scale(q, 1.0f / maximum_of(stone->lump_size * 0.12f, 0.01f)), 3, stone->seed + 29u);
	}
	return distance;
}

// The nearest stone's distance; beyond give_up only roughly (the stones'
// bounds), which is enough there
static float scene_distance(const scene_t *scene, vec_t p, float give_up)
{
	float best = scene->ledge != NULL ? ledge_distance(scene->ledge, p) : 1e9f;

	if (scene->tor != NULL)
	{
		best = minimum_of(best, tor_distance(scene->tor, p, give_up));
	}

	for (int s = 0; s < scene->count; s++)
	{
		const stone_t *stone = &scene->stones[s];
		float bound = length_of(sub(p, stone->center)) - stone->bound;

		if (bound >= best)
		{
			continue;
		}
		if (bound > give_up)
		{
			best = bound;
			continue;
		}
		best = minimum_of(best, stone_distance(stone, p));
	}
	return best;
}

// How far it reaches along a direction (its own axes), roughly
static float stone_support(const stone_t *stone, vec_t direction)
{
	float round = sqrtf(powf(stone->half.x * direction.x, 2.0f) + powf(stone->half.y * direction.y, 2.0f)
		+ powf(stone->half.z * direction.z, 2.0f));
	float block = fabsf(stone->half.x * direction.x) + fabsf(stone->half.y * direction.y) + fabsf(stone->half.z * direction.z);

	return lerp(round, block, stone->boxiness * 0.6f);
}

static vec_t direction_of(float yaw, float elevation)
{
	return vec(cosf(elevation) * cosf(yaw), sinf(elevation), cosf(elevation) * sinf(yaw));
}

// Its own axes: turned round the vertical, leaning a little
static void stone_turn(stone_t *stone, float yaw, float tilt_x, float tilt_z)
{
	vec_t x = vec(cosf(yaw), 0.0f, -sinf(yaw));
	vec_t z = vec(sinf(yaw), 0.0f, cosf(yaw));
	vec_t y = vec(0.0f, 1.0f, 0.0f);

	// (small leans: turned about its own x, then its z)
	y = normalized(add(y, add(scale(z, tilt_x), scale(x, -tilt_z))));
	z = normalized(cross(x, y));
	x = normalized(cross(y, z));
	stone->axes[0] = x;
	stone->axes[1] = y;
	stone->axes[2] = z;
}

// A stone of the recipe's shape, its half sizes given
static void stone_make(stone_t *stone, const prop_recipe_t *recipe, vec_t half, random_t *random, float detail)
{
	float smallest = minimum_of(half.x, minimum_of(half.y, half.z));
	float largest = maximum_of(half.x, maximum_of(half.y, half.z));

	memset(stone, 0, sizeof(*stone));
	stone->half = half;
	stone->axes[0] = vec(1.0f, 0.0f, 0.0f);
	stone->axes[1] = vec(0.0f, 1.0f, 0.0f);
	stone->axes[2] = vec(0.0f, 0.0f, 1.0f);
	stone->boxiness = clamp_float(recipe->boxiness, 0.0f, 1.0f);
	stone->lump_size = maximum_of(minimum_of(recipe->lump_size, largest * 2.0f), 0.02f);
	stone->lumps = clamp_float(recipe->lumps, 0.0f, 1.0f) * smallest;
	stone->grain = clamp_float(recipe->grain, 0.0f, 1.0f) * minimum_of(smallest * 0.05f, 0.03f) * detail;
	stone->seed = random_next(random);
	stone->bottom = recipe->flat_bottom > 0.0f ? -half.y * (1.0f - clamp_float(recipe->flat_bottom, 0.0f, 1.0f)) : -1e9f;
	stone->facet_count = recipe->facets < 0 ? 0 : (recipe->facets > MAX_FACETS ? MAX_FACETS : recipe->facets);
	for (int f = 0; f < stone->facet_count; f++)
	{
		vec_t normal = direction_of(random_between(random, 0.0f, 2.0f * PROP_PI), random_between(random, -0.35f, 1.2f));

		stone->facet_normals[f] = normal;
		stone->facet_offsets[f] = stone_support(stone, normal) * (1.0f - clamp_float(recipe->facet_depth, 0.0f, 0.9f)
			* random_between(random, 0.3f, 1.0f));
	}
	if (recipe->layers > 0.0f && recipe->layer_spacing > 0.005f)
	{
		float tilt = recipe->layer_tilt * PROP_PI / 180.0f;
		float toward = random_between(random, 0.0f, 2.0f * PROP_PI);

		stone->layer_spacing = recipe->layer_spacing;
		stone->layers = clamp_float(recipe->layers, 0.0f, 1.0f) * recipe->layer_spacing * 0.45f;
		stone->layer_direction = normalized(vec(sinf(tilt) * cosf(toward), cosf(tilt), sinf(tilt) * sinf(toward)));
	}
	stone->hole_count = recipe->holes < 0 ? 0 : (recipe->holes > MAX_HOLES ? MAX_HOLES : recipe->holes);
	for (int h = 0; h < stone->hole_count; h++)
	{
		vec_t direction = direction_of(random_between(random, 0.0f, 2.0f * PROP_PI), random_between(random, -0.4f, 0.4f));
		vec_t middle = vec(random_between(random, -0.3f, 0.3f) * half.x, random_between(random, -0.15f, 0.35f) * half.y,
			random_between(random, -0.3f, 0.3f) * half.z);
		// One in three a pit, not through
		bool through = random_unit(random) > 0.33f;

		stone->hole_starts[h] = through ? sub(middle, scale(direction, largest * 2.5f)) : middle;
		stone->hole_ends[h] = add(middle, scale(direction, largest * 2.5f));
		stone->hole_radii[h] = clamp_float(recipe->hole_size, 0.05f, 0.8f) * smallest * random_between(random, 0.7f, 1.15f);
	}
	stone->bound = length_of(half) + stone->lumps * 1.2f + stone->grain * 2.0f + smallest * 0.05f;
}

// ---------------------------------------------------------------------------
// The mesh

static bool mesh_vertex(prop_mesh_t *mesh, vec_t position, vec_t normal, float u, float v, const float tangent[4])
{
	object_file_vertex_t *vertex;

	if (mesh->vertex_count == mesh->vertex_capacity)
	{
		size_t capacity = mesh->vertex_capacity > 0 ? mesh->vertex_capacity * 2 : 4096;
		object_file_vertex_t *grown = realloc(mesh->vertices, sizeof(object_file_vertex_t) * capacity);

		if (grown == NULL)
		{
			return false;
		}
		mesh->vertices = grown;
		mesh->vertex_capacity = capacity;
	}
	vertex = &mesh->vertices[mesh->vertex_count++];
	vertex->position[0] = position.x;
	vertex->position[1] = position.y;
	vertex->position[2] = position.z;
	vertex->normal[0] = normal.x;
	vertex->normal[1] = normal.y;
	vertex->normal[2] = normal.z;
	vertex->uv[0] = u;
	vertex->uv[1] = v;
	memcpy(vertex->tangent, tangent, sizeof(float) * 4);
	return true;
}

static bool mesh_triangle(prop_mesh_t *mesh, uint32_t a, uint32_t b, uint32_t c)
{
	if (mesh->index_count + 3 > mesh->index_capacity)
	{
		size_t capacity = mesh->index_capacity > 0 ? mesh->index_capacity * 2 : 8192;
		uint32_t *grown = realloc(mesh->indices, sizeof(uint32_t) * capacity);

		if (grown == NULL)
		{
			return false;
		}
		mesh->indices = grown;
		mesh->index_capacity = capacity;
	}
	mesh->indices[mesh->index_count++] = a;
	mesh->indices[mesh->index_count++] = b;
	mesh->indices[mesh->index_count++] = c;
	return true;
}

static vec_t vertex_position(const prop_mesh_t *mesh, uint32_t index)
{
	const float *p = mesh->vertices[index].position;

	return vec(p[0], p[1], p[2]);
}

static void mesh_bounds(prop_mesh_t *mesh)
{
	for (int k = 0; k < 3; k++)
	{
		mesh->minimum[k] = mesh->vertex_count > 0 ? 1e9f : 0.0f;
		mesh->maximum[k] = mesh->vertex_count > 0 ? -1e9f : 0.0f;
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			mesh->minimum[k] = minimum_of(mesh->minimum[k], mesh->vertices[i].position[k]);
			mesh->maximum[k] = maximum_of(mesh->maximum[k], mesh->vertices[i].position[k]);
		}
	}
}

// The next material: its indices start here
static prop_material_t *material_begin(prop_mesh_t *mesh, const char *name)
{
	prop_material_t *material = &mesh->materials[mesh->material_count < PROP_MAX_MATERIALS ? mesh->material_count++ : PROP_MAX_MATERIALS - 1];

	memset(material, 0, sizeof(*material));
	snprintf(material->name, sizeof(material->name), "%s", name);
	material->first_index = mesh->index_count;
	material->texture_meters = 1.0f;
	for (int k = 0; k < 3; k++)
	{
		material->base_color[k] = 1.0f;
	}
	material->metallic = 1.0f;
	material->roughness = 1.0f;
	return material;
}

// What the material's indices so far are: its own (level 0), or a level's
// (from the end of the level before)
static void material_level_done(const prop_mesh_t *mesh, prop_material_t *material, int level)
{
	size_t done = material->first_index + material->own_index_count;

	if (level == 0)
	{
		material->own_index_count = mesh->index_count - material->first_index;
		return;
	}
	for (int k = 0; k < level - 1; k++)
	{
		done += material->lod_index_count[k];
	}
	material->lod_index_count[level - 1] = mesh->index_count - done;
}

size_t prop_mesh_triangles(const prop_mesh_t *mesh, int level)
{
	size_t total = 0;

	for (int m = 0; m < mesh->material_count; m++)
	{
		const prop_material_t *material = &mesh->materials[m];

		total += (level > 0 && level <= 3 && material->lod_index_count[0] > 0 ? material->lod_index_count[level - 1] : material->own_index_count) / 3;
	}
	return total;
}

bool prop_mesh_has_levels(const prop_mesh_t *mesh)
{
	for (int m = 0; m < mesh->material_count; m++)
	{
		if (mesh->materials[m].lod_index_count[0] > 0)
		{
			return true;
		}
	}
	return false;
}

void prop_mesh_free(prop_mesh_t *mesh)
{
	free(mesh->vertices);
	free(mesh->indices);
	memset(mesh, 0, sizeof(*mesh));
}

// ---------------------------------------------------------------------------
// The distances on a grid, and the surface through them

typedef struct
{
	int counts[3];                       // nodes along x, y, z
	vec_t origin;                        // the first node
	float cell;                          // meters between nodes
	float *values;
} grid_t;

static float grid_at(const grid_t *grid, int x, int y, int z)
{
	return grid->values[((size_t)z * (size_t)grid->counts[1] + (size_t)y) * (size_t)grid->counts[0] + (size_t)x];
}

static vec_t grid_point(const grid_t *grid, int x, int y, int z)
{
	return add(grid->origin, vec((float)x * grid->cell, (float)y * grid->cell, (float)z * grid->cell));
}

// The distance anywhere, from the grid's (outside it: far, open)
static float grid_sample(const grid_t *grid, vec_t p)
{
	float coordinates[3] =
	{
		(p.x - grid->origin.x) / grid->cell, (p.y - grid->origin.y) / grid->cell, (p.z - grid->origin.z) / grid->cell,
	};
	int base[3];
	float within[3];

	for (int k = 0; k < 3; k++)
	{
		float limit = (float)(grid->counts[k] - 1);

		if (coordinates[k] < 0.0f || coordinates[k] >= limit)
		{
			float beyond = coordinates[k] < 0.0f ? -coordinates[k] : coordinates[k] - limit;

			return (beyond + 1.0f) * grid->cell;
		}
		base[k] = (int)coordinates[k];
		within[k] = coordinates[k] - (float)base[k];
	}
	{
		float c[8];

		for (int i = 0; i < 8; i++)
		{
			c[i] = grid_at(grid, base[0] + (i & 1), base[1] + ((i >> 1) & 1), base[2] + ((i >> 2) & 1));
		}
		return lerp(lerp(lerp(c[0], c[1], within[0]), lerp(c[2], c[3], within[0]), within[1]),
			lerp(lerp(c[4], c[5], within[0]), lerp(c[6], c[7], within[0]), within[1]), within[2]);
	}
}

// resolution: cells along its longest side; or, a wall's, along a stone
// (stone_size: its size)
#define GRID_BLOCK 16

static void grid_fill_block(grid_t *grid, const scene_t *scene, int bx, int by, int bz, int block)
{
	int ex = bx + block < grid->counts[0] ? bx + block : grid->counts[0];
	int ey = by + block < grid->counts[1] ? by + block : grid->counts[1];
	int ez = bz + block < grid->counts[2] ? bz + block : grid->counts[2];
	vec_t middle = scale(add(grid_point(grid, bx, by, bz), grid_point(grid, ex - 1, ey - 1, ez - 1)), 0.5f);
	float reach = (float)block * 0.5f * 1.7320508f * grid->cell;
	// (a ledge's distances jump where its top's blocks meet: no block
	// smaller than 8 is taken as a whole for it, or one the surface passes
	// through could be taken for a far one)
	int smallest = scene->ledge != NULL ? 8 : 4;
	float distance = 0.0f;
	bool node_by_node = block < smallest;

	if (bx >= grid->counts[0] || by >= grid->counts[1] || bz >= grid->counts[2])
	{
		return;
	}
	if (!node_by_node)
	{
		bool near;

		distance = scene_distance(scene, middle, reach * 6.0f);
		near = fabsf(distance) <= reach * 3.0f + grid->cell * 2.0f;
		node_by_node = near && block / 2 < smallest;
		if (near && block / 2 >= smallest)
		{
			int half = block / 2;

			for (int k = 0; k < 8; k++)
			{
				grid_fill_block(grid, scene, bx + (k & 1) * half, by + ((k >> 1) & 1) * half, bz + ((k >> 2) & 1) * half, half);
			}
			return;
		}
	}
	for (int z = bz; z < ez; z++)
	{
		for (int y = by; y < ey; y++)
		{
			for (int x = bx; x < ex; x++)
			{
				vec_t p = grid_point(grid, x, y, z);
				float value;

				if (!node_by_node)
				{
					float apart = length_of(sub(p, middle)) * 2.0f;

					value = distance > 0.0f ? maximum_of(distance - apart, grid->cell * 2.0f) : minimum_of(distance + apart, -grid->cell * 2.0f);
				}
				else
				{
					value = scene_distance(scene, p, grid->cell * 3.0f);
				}
				grid->values[((size_t)z * (size_t)grid->counts[1] + (size_t)y) * (size_t)grid->counts[0] + (size_t)x] = value;
			}
		}
	}
}

static bool grid_fill(grid_t *grid, const scene_t *scene, int resolution, float stone_size)
{
	vec_t low = vec(1e9f, 1e9f, 1e9f);
	vec_t high = vec(-1e9f, -1e9f, -1e9f);
	float longest;

	if (scene->ledge != NULL)
	{
		ledge_bounds(scene->ledge, &low, &high);
	}
	if (scene->tor != NULL)
	{
		tor_bounds(scene->tor, &low, &high);
	}
	for (int s = 0; s < scene->count; s++)
	{
		const stone_t *stone = &scene->stones[s];

		low = vec(minimum_of(low.x, stone->center.x - stone->bound), minimum_of(low.y, stone->center.y - stone->bound),
			minimum_of(low.z, stone->center.z - stone->bound));
		high = vec(maximum_of(high.x, stone->center.x + stone->bound), maximum_of(high.y, stone->center.y + stone->bound),
			maximum_of(high.z, stone->center.z + stone->bound));
	}
	longest = maximum_of(high.x - low.x, maximum_of(high.y - low.y, high.z - low.z));
	if (stone_size > 0.0f)
	{
		grid->cell = stone_size / (float)(resolution < 3 ? 3 : (resolution > 40 ? 40 : resolution));
		grid->cell = maximum_of(grid->cell, longest / 600.0f);
	}
	else
	{
		grid->cell = longest / (float)(resolution < 8 ? 8 : (resolution > 500 ? 500 : resolution));
	}
	grid->origin = sub(low, vec(grid->cell * 2.0f, grid->cell * 2.0f, grid->cell * 2.0f));
	grid->counts[0] = (int)ceilf((high.x - low.x) / grid->cell) + 5;
	grid->counts[1] = (int)ceilf((high.y - low.y) / grid->cell) + 5;
	grid->counts[2] = (int)ceilf((high.z - low.z) / grid->cell) + 5;
	grid->values = malloc(sizeof(float) * (size_t)grid->counts[0] * (size_t)grid->counts[1] * (size_t)grid->counts[2]);
	if (grid->values == NULL)
	{
		prop_error("No memory for the grid (%d x %d x %d)", grid->counts[0], grid->counts[1], grid->counts[2]);
		return false;
	}
	// In blocks: a block far from the surface (its middle's distance more
	// than its reach, three times over: the distances are not all exact)
	// gets its middle's distance less (or more, inside) how far each node
	// is from it, every node on the right side, no nearer to the surface
	// than it is; a block the surface may pass through, in eight smaller
	// ones; the smallest node by node (most of the grid's nodes are far
	// from the surface)
	for (int bz = 0; bz < grid->counts[2]; bz += GRID_BLOCK)
	{
		for (int by = 0; by < grid->counts[1]; by += GRID_BLOCK)
		{
			for (int bx = 0; bx < grid->counts[0]; bx += GRID_BLOCK)
			{
				grid_fill_block(grid, scene, bx, by, bz, GRID_BLOCK);
			}
		}
	}
	return true;
}

static const float no_tangent[4] = { 1.0f, 0.0f, 0.0f, 1.0f };

// The surface (surface nets): a vertex in each cell it passes through, two
// triangles across each edge it crosses, facing out
// The surface's normal at a point near it, from the scene's distances
// (not the grid's: those blur an edge's two faces into one)
static vec_t scene_normal(const scene_t *scene, vec_t p, float step)
{
	float here = scene_distance(scene, p, step * 4.0f);
	vec_t gradient = vec(scene_distance(scene, add(p, vec(step, 0.0f, 0.0f)), step * 4.0f) - here,
		scene_distance(scene, add(p, vec(0.0f, step, 0.0f)), step * 4.0f) - here,
		scene_distance(scene, add(p, vec(0.0f, 0.0f, step)), step * 4.0f) - here);

	return normalized(gradient);
}

// Dual contouring's vertex in a cell: where the planes through its
// crossings (each crossing's point and the surface's normal there) meet
// best, a little drawn to the crossings' middle (a flat face's planes
// all alike leave it free along them); where that falls outside the cell
// (nearly parallel planes), the middle. Points in the cell's units.
static vec_t cell_feature(const vec_t *points, const vec_t *normals, int count, vec_t middle)
{
	double a[3][3] = { { 0.0 } };
	double b[3] = { 0.0 };
	double pull = 0.05;
	double inverse[3][3];
	double determinant;
	vec_t found;

	for (int i = 0; i < count; i++)
	{
		double n[3] = { normals[i].x, normals[i].y, normals[i].z };
		double d = (double)dot(normals[i], points[i]);

		for (int r = 0; r < 3; r++)
		{
			for (int c = 0; c < 3; c++)
			{
				a[r][c] += n[r] * n[c];
			}
			b[r] += n[r] * d;
		}
	}
	for (int r = 0; r < 3; r++)
	{
		a[r][r] += pull;
	}
	b[0] += pull * middle.x;
	b[1] += pull * middle.y;
	b[2] += pull * middle.z;
	determinant = a[0][0] * (a[1][1] * a[2][2] - a[1][2] * a[2][1]) - a[0][1] * (a[1][0] * a[2][2] - a[1][2] * a[2][0])
		+ a[0][2] * (a[1][0] * a[2][1] - a[1][1] * a[2][0]);
	if (fabs(determinant) < 1e-12)
	{
		return middle;
	}
	inverse[0][0] = (a[1][1] * a[2][2] - a[1][2] * a[2][1]) / determinant;
	inverse[0][1] = (a[0][2] * a[2][1] - a[0][1] * a[2][2]) / determinant;
	inverse[0][2] = (a[0][1] * a[1][2] - a[0][2] * a[1][1]) / determinant;
	inverse[1][0] = (a[1][2] * a[2][0] - a[1][0] * a[2][2]) / determinant;
	inverse[1][1] = (a[0][0] * a[2][2] - a[0][2] * a[2][0]) / determinant;
	inverse[1][2] = (a[0][2] * a[1][0] - a[0][0] * a[1][2]) / determinant;
	inverse[2][0] = (a[1][0] * a[2][1] - a[1][1] * a[2][0]) / determinant;
	inverse[2][1] = (a[0][1] * a[2][0] - a[0][0] * a[2][1]) / determinant;
	inverse[2][2] = (a[0][0] * a[1][1] - a[0][1] * a[1][0]) / determinant;
	found = vec((float)(inverse[0][0] * b[0] + inverse[0][1] * b[1] + inverse[0][2] * b[2]),
		(float)(inverse[1][0] * b[0] + inverse[1][1] * b[1] + inverse[1][2] * b[2]),
		(float)(inverse[2][0] * b[0] + inverse[2][1] * b[1] + inverse[2][2] * b[2]));
	// (outside its cell it would make spikes: kept in it)
	return vec(clamp_float(found.x, 0.0f, 1.0f), clamp_float(found.y, 0.0f, 1.0f), clamp_float(found.z, 0.0f, 1.0f));
}

// The surface through the grid: a vertex in each cell it passes through,
// four cells' round each edge it crosses made a quad. With a scene, each
// vertex where its crossings' planes meet (dual contouring: flat faces
// flat, edges and corners sharp); without, at their middle (surface nets:
// all rounded a cell's worth)
static bool surface_nets(const grid_t *grid, const scene_t *scene, prop_mesh_t *mesh)
{
	int cells[3] = { grid->counts[0] - 1, grid->counts[1] - 1, grid->counts[2] - 1 };
	size_t cell_total = (size_t)cells[0] * (size_t)cells[1] * (size_t)cells[2];
	int32_t *cell_vertex = malloc(sizeof(int32_t) * cell_total);

	if (cell_vertex == NULL)
	{
		prop_error("No memory for the surface");
		return false;
	}
	for (int z = 0; z < cells[2]; z++)
	{
		for (int y = 0; y < cells[1]; y++)
		{
			for (int x = 0; x < cells[0]; x++)
			{
				float corner[8];
				int inside = 0;
				vec_t sum = vec(0.0f, 0.0f, 0.0f);
				int crossings = 0;
				vec_t points[12];
				vec_t normals[12];
				size_t index = ((size_t)z * (size_t)cells[1] + (size_t)y) * (size_t)cells[0] + (size_t)x;

				cell_vertex[index] = -1;
				for (int c = 0; c < 8; c++)
				{
					corner[c] = grid_at(grid, x + (c & 1), y + ((c >> 1) & 1), z + ((c >> 2) & 1));
					inside += corner[c] < 0.0f ? 1 : 0;
				}
				if (inside == 0 || inside == 8)
				{
					continue;
				}
				for (int c = 0; c < 8; c++)
				{
					for (int bit = 1; bit <= 4; bit <<= 1)
					{
						int other = c | bit;

						if ((c & bit) != 0 || (corner[c] < 0.0f) == (corner[other] < 0.0f))
						{
							continue;
						}
						{
							float t = corner[c] / (corner[c] - corner[other]);
							vec_t a = vec((float)(c & 1), (float)((c >> 1) & 1), (float)((c >> 2) & 1));
							vec_t b = vec((float)(other & 1), (float)((other >> 1) & 1), (float)((other >> 2) & 1));

							points[crossings] = add(a, scale(sub(b, a), t));
							sum = add(sum, points[crossings]);
							crossings++;
						}
					}
				}
				sum = scale(sum, 1.0f / (float)crossings);
				if (scene != NULL)
				{
					vec_t origin = grid_point(grid, x, y, z);

					for (int i = 0; i < crossings; i++)
					{
						normals[i] = scene_normal(scene, add(origin, scale(points[i], grid->cell)), grid->cell * 0.05f);
					}
					sum = cell_feature(points, normals, crossings, sum);
				}
				if (!mesh_vertex(mesh, add(grid_point(grid, x, y, z), scale(sum, grid->cell)), vec(0.0f, 1.0f, 0.0f), 0.0f, 0.0f, no_tangent))
				{
					free(cell_vertex);
					prop_error("No memory for the surface");
					return false;
				}
				cell_vertex[index] = (int32_t)(mesh->vertex_count - 1);
			}
		}
	}
	for (int z = 0; z < grid->counts[2]; z++)
	{
		for (int y = 0; y < grid->counts[1]; y++)
		{
			for (int x = 0; x < grid->counts[0]; x++)
			{
				int node[3] = { x, y, z };
				float here = grid_at(grid, x, y, z);

				for (int axis = 0; axis < 3; axis++)
				{
					int b = (axis + 1) % 3;
					int c = (axis + 2) % 3;
					int next[3] = { x, y, z };
					int32_t quad[4];
					bool ok = true;
					vec_t outward = vec(0.0f, 0.0f, 0.0f);

					next[axis]++;
					if (next[axis] >= grid->counts[axis] || node[b] < 1 || node[c] < 1 || node[b] > cells[b] - 1 || node[c] > cells[c] - 1)
					{
						continue;
					}
					if ((here < 0.0f) == (grid_at(grid, next[0], next[1], next[2]) < 0.0f))
					{
						continue;
					}
					for (int q = 0; q < 4; q++)
					{
						int cell[3] = { x, y, z };
						size_t index;

						cell[b] -= (q == 1 || q == 2) ? 1 : 0;
						cell[c] -= (q == 2 || q == 3) ? 1 : 0;
						index = ((size_t)cell[2] * (size_t)cells[1] + (size_t)cell[1]) * (size_t)cells[0] + (size_t)cell[0];
						quad[q] = cell_vertex[index];
						ok = ok && quad[q] >= 0;
					}
					if (!ok)
					{
						continue;
					}
					// Out is from inside to outside along the edge
					if (axis == 0)
					{
						outward.x = here < 0.0f ? 1.0f : -1.0f;
					}
					else if (axis == 1)
					{
						outward.y = here < 0.0f ? 1.0f : -1.0f;
					}
					else
					{
						outward.z = here < 0.0f ? 1.0f : -1.0f;
					}
					{
						// Split along the shorter diagonal
						vec_t p[4];
						int order[2][3];

						for (int q = 0; q < 4; q++)
						{
							p[q] = vertex_position(mesh, (uint32_t)quad[q]);
						}
						if (length_of(sub(p[0], p[2])) <= length_of(sub(p[1], p[3])))
						{
							int split[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

							memcpy(order, split, sizeof(order));
						}
						else
						{
							int split[2][3] = { { 0, 1, 3 }, { 1, 2, 3 } };

							memcpy(order, split, sizeof(order));
						}
						for (int t = 0; t < 2; t++)
						{
							int i0 = order[t][0];
							int i1 = order[t][1];
							int i2 = order[t][2];
							vec_t normal = cross(sub(p[i1], p[i0]), sub(p[i2], p[i0]));

							if (dot(normal, normal) < 1e-14f)
							{
								continue;
							}
							if (dot(normal, outward) < 0.0f)
							{
								int swap = i1;

								i1 = i2;
								i2 = swap;
							}
							if (!mesh_triangle(mesh, (uint32_t)quad[i0], (uint32_t)quad[i1], (uint32_t)quad[i2]))
							{
								free(cell_vertex);
								prop_error("No memory for the surface");
								return false;
							}
						}
					}
				}
			}
		}
	}
	free(cell_vertex);
	return true;
}

static uint32_t find_root(uint32_t *parents, uint32_t i)
{
	while (parents[i] != i)
	{
		parents[i] = parents[parents[i]];
		i = parents[i];
	}
	return i;
}

// Crumbs (bits of noise floating free) go: pieces of fewer triangles than
// a small share of the whole; then the vertices no triangle uses
static void drop_crumbs(prop_mesh_t *mesh)
{
	uint32_t *parents = malloc(sizeof(uint32_t) * (mesh->vertex_count + 1));
	uint32_t *counts = calloc(mesh->vertex_count + 1, sizeof(uint32_t));
	int32_t *renumber = malloc(sizeof(int32_t) * (mesh->vertex_count + 1));
	size_t triangle_count = mesh->index_count / 3;
	size_t kept = 0;
	size_t vertices_kept = 0;
	uint32_t smallest_kept = (uint32_t)maximum_of(24.0f, (float)triangle_count * 0.004f);

	if (parents == NULL || counts == NULL || renumber == NULL)
	{
		free(parents);
		free(counts);
		free(renumber);
		return;
	}
	for (uint32_t i = 0; i < (uint32_t)mesh->vertex_count; i++)
	{
		parents[i] = i;
		renumber[i] = -1;
	}
	for (size_t t = 0; t < triangle_count; t++)
	{
		uint32_t a = find_root(parents, mesh->indices[t * 3]);

		for (int k = 1; k < 3; k++)
		{
			uint32_t b = find_root(parents, mesh->indices[t * 3 + (size_t)k]);

			if (a != b)
			{
				parents[b] = a;
			}
		}
	}
	for (size_t t = 0; t < triangle_count; t++)
	{
		counts[find_root(parents, mesh->indices[t * 3])]++;
	}
	for (size_t t = 0; t < triangle_count; t++)
	{
		if (counts[find_root(parents, mesh->indices[t * 3])] < smallest_kept)
		{
			continue;
		}
		memmove(&mesh->indices[kept * 3], &mesh->indices[t * 3], sizeof(uint32_t) * 3);
		kept++;
	}
	mesh->index_count = kept * 3;
	// (in order: a vertex moves only down, onto one already moved)
	for (size_t i = 0; i < mesh->index_count; i++)
	{
		renumber[mesh->indices[i]] = 0;
	}
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		if (renumber[v] >= 0)
		{
			renumber[v] = (int32_t)vertices_kept;
			mesh->vertices[vertices_kept++] = mesh->vertices[v];
		}
	}
	for (size_t i = 0; i < mesh->index_count; i++)
	{
		mesh->indices[i] = (uint32_t)renumber[mesh->indices[i]];
	}
	mesh->vertex_count = vertices_kept;
	free(parents);
	free(counts);
	free(renumber);
}

// A little smoother (the cells' steps): each vertex a part of the way to
// its neighbours' middle, then a part back (Taubin: it does not shrink)
static void smooth_surface(prop_mesh_t *mesh, int rounds)
{
	vec_t *sums = malloc(sizeof(vec_t) * (mesh->vertex_count + 1));
	float *counts = malloc(sizeof(float) * (mesh->vertex_count + 1));

	if (sums == NULL || counts == NULL)
	{
		free(sums);
		free(counts);
		return;
	}
	for (int r = 0; r < rounds * 2; r++)
	{
		float factor = (r & 1) == 0 ? 0.5f : -0.53f;

		memset(sums, 0, sizeof(vec_t) * mesh->vertex_count);
		memset(counts, 0, sizeof(float) * mesh->vertex_count);
		for (size_t t = 0; t < mesh->index_count; t += 3)
		{
			for (int k = 0; k < 3; k++)
			{
				uint32_t a = mesh->indices[t + (size_t)k];
				uint32_t b = mesh->indices[t + (size_t)((k + 1) % 3)];

				sums[a] = add(sums[a], vertex_position(mesh, b));
				counts[a] += 1.0f;
				sums[b] = add(sums[b], vertex_position(mesh, a));
				counts[b] += 1.0f;
			}
		}
		for (size_t i = 0; i < mesh->vertex_count; i++)
		{
			if (counts[i] > 0.0f)
			{
				vec_t p = vertex_position(mesh, (uint32_t)i);
				vec_t moved = add(p, scale(sub(scale(sums[i], 1.0f / counts[i]), p), factor));

				mesh->vertices[i].position[0] = moved.x;
				mesh->vertices[i].position[1] = moved.y;
				mesh->vertices[i].position[2] = moved.z;
			}
		}
	}
	free(sums);
	free(counts);
}

// The vertices' normals: their triangles', by their areas
static void surface_normals(prop_mesh_t *mesh)
{
	vec_t *sums = calloc(mesh->vertex_count + 1, sizeof(vec_t));

	if (sums == NULL)
	{
		return;
	}
	for (size_t t = 0; t < mesh->index_count; t += 3)
	{
		uint32_t a = mesh->indices[t];
		uint32_t b = mesh->indices[t + 1];
		uint32_t c = mesh->indices[t + 2];
		vec_t pa = vertex_position(mesh, a);
		vec_t normal = cross(sub(vertex_position(mesh, b), pa), sub(vertex_position(mesh, c), pa));

		sums[a] = add(sums[a], normal);
		sums[b] = add(sums[b], normal);
		sums[c] = add(sums[c], normal);
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		vec_t normal = normalized(sums[i]);

		mesh->vertices[i].normal[0] = normal.x;
		mesh->vertices[i].normal[1] = normal.y;
		mesh->vertices[i].normal[2] = normal.z;
	}
	free(sums);
}

// Sharp edges kept sharp in the light: where a vertex's faces turn more
// than crease_degrees from one another, it is split, one for each group
// of faces facing alike (each then gets its own normal); the triangles
// stay as they were
static bool split_creases(prop_mesh_t *mesh, float crease_degrees)
{
	size_t triangle_count = mesh->index_count / 3;
	size_t vertex_count = mesh->vertex_count;
	float limit = cosf(crease_degrees * PROP_PI / 180.0f);
	vec_t *faces = malloc(sizeof(vec_t) * (triangle_count + 1));
	uint32_t *starts = calloc(vertex_count + 1, sizeof(uint32_t));
	uint32_t *corners = malloc(sizeof(uint32_t) * (mesh->index_count + 1));
	uint32_t *filled = calloc(vertex_count + 1, sizeof(uint32_t));
	int32_t *group = malloc(sizeof(int32_t) * (mesh->index_count + 1));
	// (each group's first corner: the face it is measured against)
	uint32_t *leaders = malloc(sizeof(uint32_t) * (mesh->index_count + 1));
	bool ok = faces != NULL && starts != NULL && corners != NULL && filled != NULL && group != NULL && leaders != NULL;

	// Each face's normal; each vertex's corners (index positions)
	for (size_t t = 0; ok && t < triangle_count; t++)
	{
		vec_t pa = vertex_position(mesh, mesh->indices[t * 3]);

		faces[t] = normalized(cross(sub(vertex_position(mesh, mesh->indices[t * 3 + 1]), pa), sub(vertex_position(mesh, mesh->indices[t * 3 + 2]), pa)));
	}
	for (size_t i = 0; ok && i < mesh->index_count; i++)
	{
		starts[mesh->indices[i] + 1]++;
	}
	for (size_t v = 0; ok && v < vertex_count; v++)
	{
		starts[v + 1] += starts[v];
	}
	for (size_t i = 0; ok && i < mesh->index_count; i++)
	{
		uint32_t v = mesh->indices[i];

		corners[starts[v] + filled[v]++] = (uint32_t)i;
	}
	// Each vertex's corners in groups: a corner joins the first group whose
	// first face faces within the limit of its own, else starts one; every
	// group but the first a new vertex
	for (size_t v = 0; ok && v < vertex_count; v++)
	{
		uint32_t first = starts[v];
		uint32_t end = starts[v + 1];
		int groups = 0;

		for (uint32_t a = first; a < end; a++)
		{
			vec_t normal = faces[corners[a] / 3];

			group[a] = -1;
			for (int k = 0; k < groups; k++)
			{
				if (dot(faces[corners[leaders[first + (uint32_t)k]] / 3], normal) >= limit)
				{
					group[a] = k;
					break;
				}
			}
			if (group[a] < 0)
			{
				leaders[first + (uint32_t)groups] = a;
				group[a] = groups++;
			}
		}
		for (int k = 1; ok && k < groups; k++)
		{
			object_file_vertex_t original = mesh->vertices[v];
			uint32_t made = (uint32_t)mesh->vertex_count;

			ok = mesh_vertex(mesh, vec(original.position[0], original.position[1], original.position[2]),
				vec(original.normal[0], original.normal[1], original.normal[2]), original.uv[0], original.uv[1], original.tangent);
			for (uint32_t a = first; ok && a < end; a++)
			{
				if (group[a] == k)
				{
					mesh->indices[corners[a]] = made;
				}
			}
		}
	}
	free(faces);
	free(starts);
	free(corners);
	free(filled);
	free(group);
	free(leaders);
	return ok;
}

// The distance with the ground (y = ground) as a solid too
static float with_ground(const grid_t *grid, vec_t p, float ground)
{
	return minimum_of(grid_sample(grid, p), p.y - ground);
}

// What the weather finds at each vertex, into its tangent (object_format.h):
// x how hidden (in a crevice, or close by the ground), y how sharp an edge
// it is on, z how much of the sky it sees (1: all of it, as a flat top)
static void weathering(const grid_t *grid, prop_mesh_t *mesh, float ground)
{
	vec_t directions[SKY_DIRECTIONS];
	float step = maximum_of(grid->cell * 1.5f, 0.012f);
	float spacing = grid->cell * 1.5f;

	// Over the sky: spread evenly (a spiral), more of them up high
	for (int d = 0; d < SKY_DIRECTIONS; d++)
	{
		float height = 1.0f - ((float)d + 0.5f) / (float)SKY_DIRECTIONS;
		float round = sqrtf(maximum_of(1.0f - height * height, 0.0f));
		float turn = (float)d * 2.39996323f;

		directions[d] = vec(round * cosf(turn), height, round * sinf(turn));
	}
	for (size_t i = 0; i < mesh->vertex_count; i++)
	{
		object_file_vertex_t *vertex = &mesh->vertices[i];
		vec_t p = vec(vertex->position[0], vertex->position[1], vertex->position[2]);
		vec_t n = vec(vertex->normal[0], vertex->normal[1], vertex->normal[2]);
		float hidden = 0.0f;
		float weights = 0.0f;
		float weight = 1.0f;
		float curvature;
		float open = 0.0f;

		// Hidden: how much nearer than it should be the solid is, out along
		// the normal
		for (int k = 1; k <= 5; k++)
		{
			float h = step * (float)k;
			float found = with_ground(grid, add(p, scale(n, h)), ground);

			hidden += weight * clamp_float((h - found) / h, 0.0f, 1.0f);
			weights += weight;
			weight *= 0.8f;
		}
		hidden /= weights;
		// Sharp: the distances' curvature (a sphere of radius r: 2 / r)
		{
			float centre = grid_sample(grid, p);
			float sum = grid_sample(grid, add(p, vec(spacing, 0.0f, 0.0f))) + grid_sample(grid, sub(p, vec(spacing, 0.0f, 0.0f)))
				+ grid_sample(grid, add(p, vec(0.0f, spacing, 0.0f))) + grid_sample(grid, sub(p, vec(0.0f, spacing, 0.0f)))
				+ grid_sample(grid, add(p, vec(0.0f, 0.0f, spacing))) + grid_sample(grid, sub(p, vec(0.0f, 0.0f, spacing)));

			curvature = (sum - 6.0f * centre) / spacing;
		}
		// The sky: which of the directions over it are open
		for (int d = 0; d < SKY_DIRECTIONS; d++)
		{
			vec_t direction = directions[d];
			vec_t from = add(p, scale(n, grid->cell * 1.2f));
			float travelled = 0.0f;
			bool blocked = dot(direction, n) <= 0.02f;

			for (int s = 0; s < 64 && !blocked && travelled < 6.0f; s++)
			{
				float found = with_ground(grid, add(from, scale(direction, travelled)), ground);

				if (found < grid->cell * 0.25f)
				{
					blocked = true;
				}
				travelled += maximum_of(found * 0.9f, grid->cell * 0.5f);
			}
			open += blocked ? 0.0f : 1.0f;
		}
		vertex->tangent[0] = clamp_float(maximum_of(smooth_step(0.18f, 0.6f, hidden), smooth_step(0.15f, 0.8f, -curvature)), 0.0f, 1.0f);
		vertex->tangent[1] = smooth_step(0.2f, 0.9f, curvature);
		vertex->tangent[2] = open / (float)SKY_DIRECTIONS * 1.0f;
		vertex->tangent[3] = 1.0f;
	}
}

// ---------------------------------------------------------------------------
// Fewer triangles: edges collapsed where that changes the shape least
// (quadric error metrics, Garland and Heckbert; the passes with a rising
// threshold as in Sven Forstmann's Fast Quadric Mesh Simplification)

typedef struct
{
	double m[10];
} quadric_t;

typedef struct
{
	uint32_t v[3];
	double error[4];
	bool deleted;
	bool dirty;
	vec_t normal;
} collapse_triangle_t;

typedef struct
{
	vec_t p;
	quadric_t q;
	uint32_t first;                      // its references
	uint32_t count;
	bool border;
} collapse_vertex_t;

typedef struct
{
	uint32_t triangle;
	uint32_t corner;
} collapse_reference_t;

typedef struct
{
	collapse_triangle_t *triangles;
	size_t triangle_count;
	collapse_vertex_t *vertices;
	size_t vertex_count;
	collapse_reference_t *references;
	size_t reference_count;
	size_t reference_capacity;
} collapse_t;

static void quadric_add(quadric_t *to, const quadric_t *from)
{
	for (int k = 0; k < 10; k++)
	{
		to->m[k] += from->m[k];
	}
}

static double quadric_determinant(const quadric_t *q, int a11, int a12, int a13, int a21, int a22, int a23, int a31, int a32, int a33)
{
	const double *m = q->m;

	return m[a11] * m[a22] * m[a33] + m[a13] * m[a21] * m[a32] + m[a12] * m[a23] * m[a31] - m[a13] * m[a22] * m[a31]
		- m[a11] * m[a23] * m[a32] - m[a12] * m[a21] * m[a33];
}

static double quadric_error(const quadric_t *q, double x, double y, double z)
{
	const double *m = q->m;

	return m[0] * x * x + 2.0 * m[1] * x * y + 2.0 * m[2] * x * z + 2.0 * m[3] * x + m[4] * y * y + 2.0 * m[5] * y * z + 2.0 * m[6] * y
		+ m[7] * z * z + 2.0 * m[8] * z + m[9];
}

// The error of collapsing the edge, and where the vertex would go
static double collapse_error(const collapse_t *collapse, uint32_t a, uint32_t b, vec_t *place_out)
{
	quadric_t q = collapse->vertices[a].q;
	bool border = collapse->vertices[a].border && collapse->vertices[b].border;
	double determinant;

	quadric_add(&q, &collapse->vertices[b].q);
	determinant = quadric_determinant(&q, 0, 1, 2, 1, 4, 5, 2, 5, 7);
	if (fabs(determinant) > 1e-15 && !border)
	{
		double x = -1.0 / determinant * quadric_determinant(&q, 1, 2, 3, 4, 5, 6, 5, 7, 8);
		double y = 1.0 / determinant * quadric_determinant(&q, 0, 2, 3, 1, 5, 6, 2, 7, 8);
		double z = -1.0 / determinant * quadric_determinant(&q, 0, 1, 3, 1, 4, 6, 2, 5, 8);
		vec_t pa = collapse->vertices[a].p;
		vec_t pb = collapse->vertices[b].p;
		vec_t place = vec((float)x, (float)y, (float)z);

		// (not far off the edge: a nearly flat place has its best point
		// anywhere)
		if (length_of(sub(place, scale(add(pa, pb), 0.5f))) < length_of(sub(pa, pb)) * 2.0f)
		{
			*place_out = place;
			return quadric_error(&q, x, y, z);
		}
	}
	{
		vec_t pa = collapse->vertices[a].p;
		vec_t pb = collapse->vertices[b].p;
		vec_t middle = scale(add(pa, pb), 0.5f);
		double error_a = quadric_error(&q, pa.x, pa.y, pa.z);
		double error_b = quadric_error(&q, pb.x, pb.y, pb.z);
		double error_middle = quadric_error(&q, middle.x, middle.y, middle.z);
		double best = error_a < error_b ? (error_a < error_middle ? error_a : error_middle) : (error_b < error_middle ? error_b : error_middle);

		*place_out = best == error_a ? pa : (best == error_b ? pb : middle);
		return best;
	}
}

static void triangle_errors(collapse_t *collapse, collapse_triangle_t *triangle)
{
	vec_t unused;

	for (int j = 0; j < 3; j++)
	{
		triangle->error[j] = collapse_error(collapse, triangle->v[j], triangle->v[(j + 1) % 3], &unused);
	}
	triangle->error[3] = triangle->error[0] < triangle->error[1] ? triangle->error[0] : triangle->error[1];
	triangle->error[3] = triangle->error[3] < triangle->error[2] ? triangle->error[3] : triangle->error[2];
}

// Whether moving vertex a (its edge to b collapsing) to place folds one of
// its other triangles over (or makes it a sliver); which go away with the
// edge into gone
static bool collapse_flips(const collapse_t *collapse, vec_t place, uint32_t a, uint32_t b, bool *gone)
{
	const collapse_vertex_t *vertex = &collapse->vertices[a];

	for (uint32_t k = 0; k < vertex->count; k++)
	{
		const collapse_reference_t *reference = &collapse->references[vertex->first + k];
		const collapse_triangle_t *triangle = &collapse->triangles[reference->triangle];
		uint32_t id1;
		uint32_t id2;
		vec_t d1;
		vec_t d2;

		if (triangle->deleted)
		{
			continue;
		}
		id1 = triangle->v[(reference->corner + 1) % 3];
		id2 = triangle->v[(reference->corner + 2) % 3];
		if (id1 == b || id2 == b)
		{
			gone[k] = true;
			continue;
		}
		gone[k] = false;
		d1 = normalized(sub(collapse->vertices[id1].p, place));
		d2 = normalized(sub(collapse->vertices[id2].p, place));
		if (fabsf(dot(d1, d2)) > 0.999f)
		{
			return true;
		}
		if (dot(normalized(cross(d1, d2)), triangle->normal) < 0.2f)
		{
			return true;
		}
	}
	return false;
}

static bool reference_add(collapse_t *collapse, collapse_reference_t reference)
{
	if (collapse->reference_count == collapse->reference_capacity)
	{
		size_t capacity = collapse->reference_capacity * 2 + 64;
		collapse_reference_t *grown = realloc(collapse->references, sizeof(collapse_reference_t) * capacity);

		if (grown == NULL)
		{
			return false;
		}
		collapse->references = grown;
		collapse->reference_capacity = capacity;
	}
	collapse->references[collapse->reference_count++] = reference;
	return true;
}

// The vertex's triangles after the collapse: to the kept one, or gone
static bool collapse_update(collapse_t *collapse, uint32_t kept, const collapse_vertex_t *vertex, const bool *gone, size_t *deleted_count)
{
	for (uint32_t k = 0; k < vertex->count; k++)
	{
		collapse_reference_t reference = collapse->references[vertex->first + k];
		collapse_triangle_t *triangle = &collapse->triangles[reference.triangle];

		if (triangle->deleted)
		{
			continue;
		}
		if (gone[k])
		{
			triangle->deleted = true;
			(*deleted_count)++;
			continue;
		}
		triangle->v[reference.corner] = kept;
		triangle->dirty = true;
		triangle_errors(collapse, triangle);
		if (!reference_add(collapse, reference))
		{
			return false;
		}
	}
	return true;
}

// The references again (each vertex's triangles), the deleted triangles
// dropped; the first time the quadrics, the errors and the borders too
static bool collapse_refresh(collapse_t *collapse, int iteration)
{
	if (iteration > 0)
	{
		size_t kept = 0;

		for (size_t t = 0; t < collapse->triangle_count; t++)
		{
			if (!collapse->triangles[t].deleted)
			{
				collapse->triangles[kept++] = collapse->triangles[t];
			}
		}
		collapse->triangle_count = kept;
	}
	for (size_t v = 0; v < collapse->vertex_count; v++)
	{
		collapse->vertices[v].first = 0;
		collapse->vertices[v].count = 0;
	}
	for (size_t t = 0; t < collapse->triangle_count; t++)
	{
		for (int j = 0; j < 3; j++)
		{
			collapse->vertices[collapse->triangles[t].v[j]].count++;
		}
	}
	{
		uint32_t first = 0;

		for (size_t v = 0; v < collapse->vertex_count; v++)
		{
			collapse->vertices[v].first = first;
			first += collapse->vertices[v].count;
			collapse->vertices[v].count = 0;
		}
	}
	if (collapse->reference_capacity < collapse->triangle_count * 3)
	{
		collapse_reference_t *grown = realloc(collapse->references, sizeof(collapse_reference_t) * (collapse->triangle_count * 3 + 64));

		if (grown == NULL)
		{
			return false;
		}
		collapse->references = grown;
		collapse->reference_capacity = collapse->triangle_count * 3 + 64;
	}
	collapse->reference_count = collapse->triangle_count * 3;
	for (size_t t = 0; t < collapse->triangle_count; t++)
	{
		for (int j = 0; j < 3; j++)
		{
			collapse_vertex_t *vertex = &collapse->vertices[collapse->triangles[t].v[j]];
			collapse_reference_t *reference = &collapse->references[vertex->first + vertex->count++];

			reference->triangle = (uint32_t)t;
			reference->corner = (uint32_t)j;
		}
	}
	if (iteration == 0)
	{
		// The borders: edges only one triangle has (the surface is closed,
		// mostly; where it is not, its edge stays)
		for (size_t v = 0; v < collapse->vertex_count; v++)
		{
			const collapse_vertex_t *vertex = &collapse->vertices[v];
			uint32_t neighbours[64];
			uint32_t counts[64];
			int neighbour_count = 0;

			for (uint32_t k = 0; k < vertex->count; k++)
			{
				const collapse_triangle_t *triangle = &collapse->triangles[collapse->references[vertex->first + k].triangle];

				for (int j = 0; j < 3; j++)
				{
					uint32_t id = triangle->v[j];
					int found = -1;

					if (id == v)
					{
						continue;
					}
					for (int n = 0; n < neighbour_count; n++)
					{
						if (neighbours[n] == id)
						{
							found = n;
							break;
						}
					}
					if (found >= 0)
					{
						counts[found]++;
					}
					else if (neighbour_count < 64)
					{
						neighbours[neighbour_count] = id;
						counts[neighbour_count++] = 1;
					}
				}
			}
			for (int n = 0; n < neighbour_count; n++)
			{
				if (counts[n] == 1)
				{
					collapse->vertices[v].border = true;
					collapse->vertices[neighbours[n]].border = true;
				}
			}
		}
		for (size_t v = 0; v < collapse->vertex_count; v++)
		{
			memset(&collapse->vertices[v].q, 0, sizeof(quadric_t));
		}
		for (size_t t = 0; t < collapse->triangle_count; t++)
		{
			collapse_triangle_t *triangle = &collapse->triangles[t];
			vec_t p0 = collapse->vertices[triangle->v[0]].p;
			vec_t normal = normalized(cross(sub(collapse->vertices[triangle->v[1]].p, p0), sub(collapse->vertices[triangle->v[2]].p, p0)));
			double d = -(double)dot(normal, p0);
			quadric_t plane =
			{
				{
					(double)normal.x * normal.x, (double)normal.x * normal.y, (double)normal.x * normal.z, (double)normal.x * d,
					(double)normal.y * normal.y, (double)normal.y * normal.z, (double)normal.y * d,
					(double)normal.z * normal.z, (double)normal.z * d, d * d,
				}
			};

			triangle->normal = normal;
			for (int j = 0; j < 3; j++)
			{
				quadric_add(&collapse->vertices[triangle->v[j]].q, &plane);
			}
		}
		for (size_t t = 0; t < collapse->triangle_count; t++)
		{
			triangle_errors(collapse, &collapse->triangles[t]);
		}
	}
	return true;
}

// Down to about target triangles (or as near as it goes without spoiling
// the shape)
// To target triangles at most, and (most_error over 0) no collapse that
// would move the surface by more than about most_error (meters): the
// quadrics' error is the squared distances to a vertex's planes, summed
// (about four of them, counted roughly)
static void simplify(prop_mesh_t *mesh, size_t target, float most_error)
{
	double limit = most_error > 0.0f ? 4.0 * (double)most_error * (double)most_error : 1e30;
	collapse_t collapse;
	size_t deleted_count = 0;
	bool *gone_a = NULL;
	bool *gone_b = NULL;
	size_t gone_capacity = 0;
	bool ok = true;

	if (mesh->index_count / 3 <= target)
	{
		return;
	}
	memset(&collapse, 0, sizeof(collapse));
	collapse.triangle_count = mesh->index_count / 3;
	collapse.vertex_count = mesh->vertex_count;
	collapse.triangles = calloc(collapse.triangle_count, sizeof(collapse_triangle_t));
	collapse.vertices = calloc(collapse.vertex_count, sizeof(collapse_vertex_t));
	if (collapse.triangles == NULL || collapse.vertices == NULL)
	{
		free(collapse.triangles);
		free(collapse.vertices);
		return;
	}
	for (size_t v = 0; v < collapse.vertex_count; v++)
	{
		collapse.vertices[v].p = vertex_position(mesh, (uint32_t)v);
	}
	for (size_t t = 0; t < collapse.triangle_count; t++)
	{
		memcpy(collapse.triangles[t].v, &mesh->indices[t * 3], sizeof(uint32_t) * 3);
	}
	for (int iteration = 0; iteration < 100 && ok; iteration++)
	{
		double threshold;
		size_t triangles_now;

		if (collapse.triangle_count - deleted_count <= target)
		{
			break;
		}
		if (iteration % 5 == 0)
		{
			ok = collapse_refresh(&collapse, iteration);
			deleted_count = 0;
			if (!ok)
			{
				break;
			}
		}
		for (size_t t = 0; t < collapse.triangle_count; t++)
		{
			collapse.triangles[t].dirty = false;
		}
		threshold = 1e-9 * pow((double)iteration + 3.0, 7.0);
		// (as far as the limit lets it, a few rounds more there, then done)
		if (threshold > limit)
		{
			if (threshold > limit * 1e3)
			{
				break;
			}
			threshold = limit;
		}
		triangles_now = collapse.triangle_count;
		for (size_t t = 0; t < triangles_now && ok; t++)
		{
			collapse_triangle_t *triangle = &collapse.triangles[t];

			if (triangle->error[3] > threshold || triangle->deleted || triangle->dirty)
			{
				continue;
			}
			for (int j = 0; j < 3; j++)
			{
				uint32_t a = triangle->v[j];
				uint32_t b = triangle->v[(j + 1) % 3];
				collapse_vertex_t *va = &collapse.vertices[a];
				collapse_vertex_t *vb = &collapse.vertices[b];
				vec_t place;
				size_t first;
				size_t count;
				size_t needed;

				if (triangle->error[j] >= threshold || va->border != vb->border)
				{
					continue;
				}
				collapse_error(&collapse, a, b, &place);
				needed = va->count > vb->count ? va->count : vb->count;
				if (needed > gone_capacity)
				{
					bool *grown_a = realloc(gone_a, needed * 2);
					bool *grown_b = grown_a != NULL ? realloc(gone_b, needed * 2) : NULL;

					if (grown_a == NULL || grown_b == NULL)
					{
						gone_a = grown_a != NULL ? grown_a : gone_a;
						ok = false;
						break;
					}
					gone_a = grown_a;
					gone_b = grown_b;
					gone_capacity = needed * 2;
				}
				if (collapse_flips(&collapse, place, a, b, gone_a) || collapse_flips(&collapse, place, b, a, gone_b))
				{
					continue;
				}
				va->p = place;
				quadric_add(&va->q, &vb->q);
				first = collapse.reference_count;
				{
					// (vb's own copy: the references may move as they grow)
					collapse_vertex_t old_a = *va;
					collapse_vertex_t old_b = *vb;

					ok = collapse_update(&collapse, a, &old_a, gone_a, &deleted_count)
						&& collapse_update(&collapse, a, &old_b, gone_b, &deleted_count);
				}
				va = &collapse.vertices[a];
				count = collapse.reference_count - first;
				if (count <= va->count)
				{
					// Fits where its old ones were
					if (count > 0)
					{
						memmove(&collapse.references[va->first], &collapse.references[first], sizeof(collapse_reference_t) * count);
					}
					collapse.reference_count = first;
				}
				else
				{
					va->first = (uint32_t)first;
				}
				va->count = (uint32_t)count;
				break;
			}
			if (collapse.triangle_count - deleted_count <= target)
			{
				break;
			}
		}
	}
	// Back into the mesh: the triangles left, the vertices they use
	{
		int32_t *renumber = malloc(sizeof(int32_t) * collapse.vertex_count);
		size_t vertex_count = 0;
		size_t index_count = 0;

		if (renumber != NULL)
		{
			for (size_t v = 0; v < collapse.vertex_count; v++)
			{
				renumber[v] = -1;
			}
			for (size_t t = 0; t < collapse.triangle_count; t++)
			{
				const collapse_triangle_t *triangle = &collapse.triangles[t];

				if (triangle->deleted)
				{
					continue;
				}
				for (int j = 0; j < 3; j++)
				{
					uint32_t v = triangle->v[j];

					if (renumber[v] < 0)
					{
						object_file_vertex_t *vertex = &mesh->vertices[vertex_count];

						renumber[v] = (int32_t)vertex_count++;
						vertex->position[0] = collapse.vertices[v].p.x;
						vertex->position[1] = collapse.vertices[v].p.y;
						vertex->position[2] = collapse.vertices[v].p.z;
					}
					mesh->indices[index_count++] = (uint32_t)renumber[v];
				}
			}
			mesh->vertex_count = vertex_count;
			mesh->index_count = index_count;
			free(renumber);
		}
	}
	free(gone_a);
	free(gone_b);
	free(collapse.triangles);
	free(collapse.vertices);
	free(collapse.references);
}

// A level of detail's weathering from its own surface's (the full one's,
// level): each full vertex's marks to the level's vertex nearest it,
// averaged (the area it stands for), so the moss stays where it was as the
// levels change; a vertex none came to takes its nearest full one's
// A mesh's vertices in cells, for finding the nearest fast
typedef struct
{
	vec_t origin;
	float cell;
	int counts[3];
	uint32_t *starts;                    // each cell's first in items; one more at the end
	uint32_t *items;
} point_grid_t;

static int point_cell(const point_grid_t *grid, vec_t p, int axis)
{
	float along = axis == 0 ? p.x - grid->origin.x : (axis == 1 ? p.y - grid->origin.y : p.z - grid->origin.z);
	int cell = (int)floorf(along / grid->cell);

	return cell < 0 ? 0 : (cell >= grid->counts[axis] ? grid->counts[axis] - 1 : cell);
}

static bool point_grid_make(point_grid_t *grid, const prop_mesh_t *mesh)
{
	vec_t low = vec(1e30f, 1e30f, 1e30f);
	vec_t high = vec(-1e30f, -1e30f, -1e30f);
	size_t cells;
	float volume;

	memset(grid, 0, sizeof(*grid));
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		vec_t p = vertex_position(mesh, (uint32_t)v);

		low = vec(minimum_of(low.x, p.x), minimum_of(low.y, p.y), minimum_of(low.z, p.z));
		high = vec(maximum_of(high.x, p.x), maximum_of(high.y, p.y), maximum_of(high.z, p.z));
	}
	if (mesh->vertex_count == 0)
	{
		return false;
	}
	// (about two vertices a cell, if they filled the box: a surface's fill
	// fewer, so a little bigger)
	volume = maximum_of((high.x - low.x) * (high.y - low.y) * (high.z - low.z), 1e-9f);
	grid->cell = maximum_of(cbrtf(volume / (float)mesh->vertex_count * 2.0f) * 0.5f, 1e-4f);
	grid->origin = low;
	grid->counts[0] = (int)((high.x - low.x) / grid->cell) + 1;
	grid->counts[1] = (int)((high.y - low.y) / grid->cell) + 1;
	grid->counts[2] = (int)((high.z - low.z) / grid->cell) + 1;
	cells = (size_t)grid->counts[0] * (size_t)grid->counts[1] * (size_t)grid->counts[2];
	grid->starts = calloc(cells + 1, sizeof(uint32_t));
	grid->items = malloc(mesh->vertex_count * sizeof(uint32_t));
	if (grid->starts == NULL || grid->items == NULL)
	{
		free(grid->starts);
		free(grid->items);
		return false;
	}
	for (size_t v = 0; v < mesh->vertex_count; v++)
	{
		vec_t p = vertex_position(mesh, (uint32_t)v);
		size_t cell = ((size_t)point_cell(grid, p, 2) * (size_t)grid->counts[1] + (size_t)point_cell(grid, p, 1)) * (size_t)grid->counts[0]
			+ (size_t)point_cell(grid, p, 0);

		grid->starts[cell + 1]++;
	}
	for (size_t c = 0; c < cells; c++)
	{
		grid->starts[c + 1] += grid->starts[c];
	}
	{
		uint32_t *filled = calloc(cells, sizeof(uint32_t));

		if (filled == NULL)
		{
			free(grid->starts);
			free(grid->items);
			return false;
		}
		for (size_t v = 0; v < mesh->vertex_count; v++)
		{
			vec_t p = vertex_position(mesh, (uint32_t)v);
			size_t cell = ((size_t)point_cell(grid, p, 2) * (size_t)grid->counts[1] + (size_t)point_cell(grid, p, 1)) * (size_t)grid->counts[0]
				+ (size_t)point_cell(grid, p, 0);

			grid->items[grid->starts[cell] + filled[cell]++] = (uint32_t)v;
		}
		free(filled);
	}
	return true;
}

static void point_grid_free(point_grid_t *grid)
{
	free(grid->starts);
	free(grid->items);
	memset(grid, 0, sizeof(*grid));
}

// The mesh's vertex nearest a point; with a normal, one facing away counts
// as four times as far (not across a thin wall: the other side's)
static size_t point_nearest(const point_grid_t *grid, const prop_mesh_t *mesh, vec_t p, const vec_t *normal)
{
	int center[3] = { point_cell(grid, p, 0), point_cell(grid, p, 1), point_cell(grid, p, 2) };
	int largest = grid->counts[0] > grid->counts[1] ? grid->counts[0] : grid->counts[1];
	size_t nearest = 0;
	float best = 1e30f;

	largest = largest > grid->counts[2] ? largest : grid->counts[2];
	// Rings of cells outward, till none nearer can be in the next
	for (int ring = 0; ring <= largest; ring++)
	{
		float reach;

		for (int z = center[2] - ring; z <= center[2] + ring; z++)
		{
			for (int y = center[1] - ring; y <= center[1] + ring; y++)
			{
				for (int x = center[0] - ring; x <= center[0] + ring; x++)
				{
					size_t cell;

					// (its shell only, the inside done)
					if (x < 0 || y < 0 || z < 0 || x >= grid->counts[0] || y >= grid->counts[1] || z >= grid->counts[2]
						|| (abs(x - center[0]) != ring && abs(y - center[1]) != ring && abs(z - center[2]) != ring))
					{
						continue;
					}
					cell = ((size_t)z * (size_t)grid->counts[1] + (size_t)y) * (size_t)grid->counts[0] + (size_t)x;
					for (uint32_t i = grid->starts[cell]; i < grid->starts[cell + 1]; i++)
					{
						uint32_t m = grid->items[i];
						vec_t to = sub(vertex_position(mesh, m), p);
						float distance = dot(to, to);

						if (normal != NULL)
						{
							vec_t other = vec(mesh->vertices[m].normal[0], mesh->vertices[m].normal[1], mesh->vertices[m].normal[2]);

							distance *= dot(other, *normal) > 0.0f ? 1.0f : 16.0f;
						}
						if (distance < best)
						{
							best = distance;
							nearest = m;
						}
					}
				}
			}
		}
		// (the next ring's nearest possible: this ring's width away)
		reach = (float)ring * grid->cell;
		if (best < reach * reach)
		{
			break;
		}
	}
	return nearest;
}

static void weathering_from(prop_mesh_t *made, const prop_mesh_t *full)
{
	float *sums = calloc(made->vertex_count * 4 + 4, sizeof(float));
	// (the crevices' most too: an average of a crevice and the stone round
	// it is no crevice, and the moss would go)
	float *most = calloc(made->vertex_count + 1, sizeof(float));
	point_grid_t made_grid;
	point_grid_t full_grid;

	if (sums == NULL || most == NULL || !point_grid_make(&made_grid, made))
	{
		free(sums);
		free(most);
		return;
	}
	if (!point_grid_make(&full_grid, full))
	{
		point_grid_free(&made_grid);
		free(sums);
		free(most);
		return;
	}
	for (size_t f = 0; f < full->vertex_count; f++)
	{
		vec_t p = vertex_position(full, (uint32_t)f);
		vec_t n = vec(full->vertices[f].normal[0], full->vertices[f].normal[1], full->vertices[f].normal[2]);
		size_t nearest = point_nearest(&made_grid, made, p, &n);

		for (int k = 0; k < 3; k++)
		{
			sums[nearest * 4 + (size_t)k] += full->vertices[f].tangent[k];
		}
		sums[nearest * 4 + 3] += 1.0f;
		most[nearest] = maximum_of(most[nearest], full->vertices[f].tangent[0]);
	}
	for (size_t m = 0; m < made->vertex_count; m++)
	{
		if (sums[m * 4 + 3] > 0.0f)
		{
			for (int k = 0; k < 3; k++)
			{
				made->vertices[m].tangent[k] = sums[m * 4 + (size_t)k] / sums[m * 4 + 3];
			}
			made->vertices[m].tangent[0] = lerp(made->vertices[m].tangent[0], most[m], 0.6f);
			made->vertices[m].tangent[3] = 1.0f;
			continue;
		}
		memcpy(made->vertices[m].tangent, full->vertices[point_nearest(&full_grid, full, vertex_position(made, (uint32_t)m), NULL)].tangent,
			sizeof(float) * 4);
	}
	point_grid_free(&made_grid);
	point_grid_free(&full_grid);
	free(sums);
	free(most);
}

static int compare_floats(const void *a, const void *b)
{
	float x = *(const float *)a;
	float y = *(const float *)b;

	return x < y ? -1 : (x > y ? 1 : 0);
}

// How far off a mesh is from the surface (meters): at its corners, edges'
// middles and faces' middles, how far the real surface is, and how far its
// normals lean from the real ones (that much over its triangle: the light
// on it is off by as much as a bump that big). Not the worst one (a crumb
// would decide it), one in a hundred
static float surface_error(const grid_t *grid, const prop_mesh_t *mesh)
{
	size_t triangle_count = mesh->index_count / 3;
	float *errors = malloc(sizeof(float) * (triangle_count + 1));
	float error;

	if (errors == NULL || triangle_count == 0)
	{
		free(errors);
		return 0.0f;
	}
	for (size_t t = 0; t < triangle_count; t++)
	{
		vec_t p[3];
		vec_t n[3];
		float worst = 0.0f;
		float longest = 0.0f;

		for (int k = 0; k < 3; k++)
		{
			const object_file_vertex_t *vertex = &mesh->vertices[mesh->indices[t * 3 + (size_t)k]];

			p[k] = vec(vertex->position[0], vertex->position[1], vertex->position[2]);
			n[k] = vec(vertex->normal[0], vertex->normal[1], vertex->normal[2]);
		}
		for (int k = 0; k < 3; k++)
		{
			vec_t middle = scale(add(p[k], p[(k + 1) % 3]), 0.5f);

			worst = maximum_of(worst, fabsf(grid_sample(grid, p[k])));
			worst = maximum_of(worst, fabsf(grid_sample(grid, middle)));
			longest = maximum_of(longest, length_of(sub(p[k], p[(k + 1) % 3])));
		}
		{
			vec_t centre = scale(add(p[0], add(p[1], p[2])), 1.0f / 3.0f);
			vec_t normal = normalized(add(n[0], add(n[1], n[2])));
			float step = grid->cell;
			vec_t real = normalized(vec(grid_sample(grid, add(centre, vec(step, 0.0f, 0.0f))) - grid_sample(grid, sub(centre, vec(step, 0.0f, 0.0f))),
				grid_sample(grid, add(centre, vec(0.0f, step, 0.0f))) - grid_sample(grid, sub(centre, vec(0.0f, step, 0.0f))),
				grid_sample(grid, add(centre, vec(0.0f, 0.0f, step))) - grid_sample(grid, sub(centre, vec(0.0f, 0.0f, step)))));

			worst = maximum_of(worst, fabsf(grid_sample(grid, centre)));
			worst = maximum_of(worst, length_of(sub(normal, real)) * longest * 0.25f);
		}
		errors[t] = worst;
	}
	qsort(errors, triangle_count, sizeof(float), compare_floats);
	error = errors[(triangle_count - 1) * 99 / 100];
	free(errors);
	return error;
}

// A copy of a mesh's vertices and indices (the rest left out)
static bool mesh_copy(const prop_mesh_t *from, prop_mesh_t *to)
{
	memset(to, 0, sizeof(*to));
	to->vertices = malloc(sizeof(object_file_vertex_t) * (from->vertex_count + 1));
	to->indices = malloc(sizeof(uint32_t) * (from->index_count + 1));
	if (to->vertices == NULL || to->indices == NULL)
	{
		prop_mesh_free(to);
		return false;
	}
	memcpy(to->vertices, from->vertices, sizeof(object_file_vertex_t) * from->vertex_count);
	memcpy(to->indices, from->indices, sizeof(uint32_t) * from->index_count);
	to->vertex_count = to->vertex_capacity = from->vertex_count;
	to->index_count = to->index_capacity = from->index_count;
	return true;
}

// A level's mesh after the others: its vertices numbered after theirs
static bool mesh_append(prop_mesh_t *mesh, const prop_mesh_t *level)
{
	uint32_t base = (uint32_t)mesh->vertex_count;

	for (size_t v = 0; v < level->vertex_count; v++)
	{
		const object_file_vertex_t *vertex = &level->vertices[v];

		if (!mesh_vertex(mesh, vec(vertex->position[0], vertex->position[1], vertex->position[2]),
			vec(vertex->normal[0], vertex->normal[1], vertex->normal[2]), vertex->uv[0], vertex->uv[1], vertex->tangent))
		{
			return false;
		}
	}
	for (size_t i = 0; i + 2 < level->index_count; i += 3)
	{
		if (!mesh_triangle(mesh, base + level->indices[i], base + level->indices[i + 1], base + level->indices[i + 2]))
		{
			return false;
		}
	}
	return true;
}

// The stones' surface into the mesh: their foot sink deep in the ground
// (y 0), the weather's marks on it; and its levels of detail, each
// simplified from the same surface, with marks of its own
// POTOP_PROP_TIMES set: how long carve's steps take, on stderr
static double seconds_now(void)
{
	return (double)SDL_GetTicksNS() * 1e-9;
}

static void step_time(const char *step, double *since)
{
	static int asked = -1;
	double now = seconds_now();

	if (asked < 0)
	{
		asked = getenv("POTOP_PROP_TIMES") != NULL ? 1 : 0;
	}
	if (asked)
	{
		fprintf(stderr, "  %-28s %8.3f s\n", step, now - *since);
	}
	*since = now;
}

static bool carve(const scene_t *scene, const prop_recipe_t *recipe, float stone_size, prop_mesh_t *mesh)
{
	double since = seconds_now();
	grid_t grid;
	prop_mesh_t surface;
	prop_mesh_t own;                     // its own level, done (the others' weathering)
	prop_mesh_t chain;                   // its own level, before it was moved and weathered (the others' start)
	float shift = 0.0f;
	size_t targets[4];
	size_t previous_count = 0;
	float previous_error = 0.0f;
	prop_material_t *material = material_begin(mesh, "stone");
	bool ok = true;

	memset(&grid, 0, sizeof(grid));
	memset(&surface, 0, sizeof(surface));
	memset(&own, 0, sizeof(own));
	memset(&chain, 0, sizeof(chain));
	if (!grid_fill(&grid, scene, recipe->resolution, stone_size))
	{
		free(grid.values);
		return false;
	}
	step_time("the grid's distances", &since);
	if (!surface_nets(&grid, recipe->dual_contouring ? scene : NULL, &surface))
	{
		free(grid.values);
		prop_mesh_free(&surface);
		return false;
	}
	step_time("surface nets", &since);
	if (getenv("POTOP_PROP_TIMES") != NULL)
	{
		fprintf(stderr, "  (%zu triangles carved; the grid %d x %d x %d)\n", surface.index_count / 3, grid.counts[0], grid.counts[1], grid.counts[2]);
	}
	drop_crumbs(&surface);
	smooth_surface(&surface, recipe->smoothing < 0 ? 0 : (recipe->smoothing > 8 ? 8 : recipe->smoothing));
	step_time("crumbs, smoothing", &since);
	if (surface.index_count == 0)
	{
		free(grid.values);
		prop_mesh_free(&surface);
		prop_error("Nothing is left of it (too small for its grid?)");
		return false;
	}
	// Its own as asked; the levels a quarter, a twelfth, a fortieth of it
	targets[0] = recipe->triangles > 0 ? (size_t)recipe->triangles : surface.index_count / 3;
	for (int level = 0; level < 4 && ok; level++)
	{
		prop_mesh_t made;

		// (the levels from what its own came to: by the error, it may be fewer)
		if (level == 1)
		{
			targets[1] = previous_count / 4 > 48 ? previous_count / 4 : 48;
			targets[2] = previous_count / 12 > 32 ? previous_count / 12 : 32;
			targets[3] = previous_count / 40 > 24 ? previous_count / 40 : 24;
			// (its last as the recipe says: the two before it no simpler)
			if (recipe->far_triangles > 0)
			{
				targets[3] = recipe->far_triangles > 24 ? (size_t)recipe->far_triangles : 24;
				targets[1] = targets[1] > targets[3] ? targets[1] : targets[3];
				targets[2] = targets[2] > targets[3] ? targets[2] : targets[3];
			}
		}

		// No fewer than the level before (a small one): that one again
		if (level > 0 && targets[level] * 10 >= previous_count * 9)
		{
			size_t start = mesh->index_count - previous_count * 3;

			for (size_t i = 0; i < previous_count * 3 && ok; i += 3)
			{
				ok = mesh_triangle(mesh, mesh->indices[start + i], mesh->indices[start + i + 1], mesh->indices[start + i + 2]);
			}
			material_level_done(mesh, material, level);
			mesh->lod_errors[level - 1] = previous_error;
			continue;
		}
		// (the levels from its own level, simplified further: not from the
		// carved surface again, hundreds of thousands of triangles each
		// time; not from the level before either, worse each step)
		if (!mesh_copy(level == 0 ? &surface : &chain, &made))
		{
			ok = false;
			break;
		}
		// (its own: as far as the error allowed lets it, if any, then to its
		// most triangles still if more; its levels: by count)
		step_time(level == 0 ? "copy" : "level: copy", &since);
		if (level == 0 && recipe->detail_mm > 0.0f)
		{
			simplify(&made, 4, recipe->detail_mm * 0.001f);
		}
		simplify(&made, targets[level], 0.0f);
		step_time(level == 0 ? "simplify" : "level: simplify", &since);
		// (its own, the levels' start, before it is split at its creases:
		// split, its vertices would be borders the simplifying keeps)
		if (level == 0 && !mesh_copy(&made, &chain))
		{
			prop_mesh_free(&made);
			ok = false;
			break;
		}
		// (a tor's lump: its crack sculpted on its own level only, once
		// simplified: the triangles near it split as small as it needs, the
		// rest as they are; the levels from it unsculpted (far off, a crack
		// is its texture's))
		if (level == 0)
		{
			if (!tor_sculpt(scene->tor, &made))
			{
				prop_mesh_free(&made);
				ok = false;
				break;
			}
			step_time("sculpting", &since);
		}
		if (recipe->crease_degrees > 0.0f && !split_creases(&made, recipe->crease_degrees))
		{
			prop_mesh_free(&made);
			ok = false;
			break;
		}
		surface_normals(&made);
		// (each level at least as far off as the one before)
		previous_error = maximum_of(surface_error(&grid, &made), previous_error);
		step_time(level == 0 ? "normals, its error" : "level: normals, its error", &since);
		if (level > 0)
		{
			mesh->lod_errors[level - 1] = previous_error;
		}
		if (level == 0)
		{
			float lowest = 1e9f;

			for (size_t i = 0; i < made.vertex_count; i++)
			{
				lowest = minimum_of(lowest, made.vertices[i].position[1]);
			}
			// (every level as deep in the ground as its own)
			shift = -maximum_of(recipe->sink, 0.0f) - lowest;
		}
		// The weather's marks, the ground where it will be; the levels' from
		// their own surface's
		if (level == 0)
		{
			weathering(&grid, &made, -shift);
			step_time("weathering", &since);
		}
		for (size_t i = 0; i < made.vertex_count; i++)
		{
			made.vertices[i].position[1] += shift;
		}
		if (level == 0)
		{
			ok = mesh_copy(&made, &own) && mesh_append(mesh, &made);
		}
		else
		{
			weathering_from(&made, &own);
			ok = mesh_append(mesh, &made);
			step_time("level: weathering from its own", &since);
		}
		previous_count = made.index_count / 3;
		material_level_done(mesh, material, level);
		prop_mesh_free(&made);
	}
	free(grid.values);
	prop_mesh_free(&surface);
	prop_mesh_free(&own);
	prop_mesh_free(&chain);
	if (!ok)
	{
		prop_error("No memory for its levels of detail");
	}
	return ok;
}

// ---------------------------------------------------------------------------
// Ledges: sandstone outcrops, beds of rock on one another (some split in
// thin plates); the soft ones hollowed, the lower ones worn back under the
// upper ones, beds' edges broken off square; vertical joints through them

#define LEDGE_MAX_BEDS 96
#define LEDGE_MAX_JOINTS 16
#define LEDGE_MAX_SIDES 12
#define LEDGE_BED_BREAKS 3
#define LEDGE_MAX_BLOCKS 4

struct ledge
{
	float half_length;
	float half_width;
	float corner;                        // the outline's corners' radius
	int block_count;                     // the outline: blocks side by side (the first the biggest), each turned a little
	float block_centers[LEDGE_MAX_BLOCKS][2];
	float block_halves[LEDGE_MAX_BLOCKS][2];
	float block_axes[LEDGE_MAX_BLOCKS][2];      // its own x (x, z)
	float block_tops[LEDGE_MAX_BLOCKS];         // only the beds below this (the bedded height) on it
	int side_count;                      // the outline's straight sides (corners cut off)
	float side_normals[LEDGE_MAX_SIDES][2];
	float side_offsets[LEDGE_MAX_SIDES];
	float dip[2];                        // the beds' rise along x, along z (their tilt, toward one side)
	int bed_count;
	float bed_bottoms[LEDGE_MAX_BEDS + 1];   // and the last one's top
	float bed_insets[LEDGE_MAX_BEDS];        // in from the outline (less than 0: out over it)
	float bed_slants[LEDGE_MAX_BEDS][2];     // more in on one side than the other: per half length, half width
	float bed_undercuts[LEDGE_MAX_BEDS];     // hollowed in its middle, more
	float bed_roundings[LEDGE_MAX_BEDS];
	int bed_break_counts[LEDGE_MAX_BEDS];    // its edge broken off: vertical cuts
	float bed_break_normals[LEDGE_MAX_BEDS][LEDGE_BED_BREAKS][2];
	float bed_break_offsets[LEDGE_MAX_BEDS][LEDGE_BED_BREAKS];
	float top_wander;                    // its top, up and down
	int bed_groups[LEDGE_MAX_BEDS];          // which bed it is a plate of (the plates of one bed: one outline)
	float ragged_top;                    // its top worn down in places (0..1 of its height)
	float height;
	float wander;                        // the outline's
	float wander_size;
	float roughness;                     // the faces' (meters)
	float roughness_size;
	float grain;
	int joint_count;
	float joint_normals[LEDGE_MAX_JOINTS][2];   // across them (x, z)
	float joint_offsets[LEDGE_MAX_JOINTS];
	float joint_widths[LEDGE_MAX_JOINTS];
	float joint_bottoms[LEDGE_MAX_JOINTS];      // they reach down to here
	int break_sides;                     // 1: +z; 2: -z too
	float break_flatness;
	float break_reach;                   // how far out the rest may stand past a break face
	float top;                           // its highest (for its bounds)
	float reach;                         // past its outline, at most
	uint32_t seed;
};

static float smooth_maximum(float a, float b, float k)
{
	float h;

	if (k <= 0.0f)
	{
		return maximum_of(a, b);
	}
	h = clamp_float(0.5f - 0.5f * (b - a) / k, 0.0f, 1.0f);
	return lerp(b, a, h) + k * h * (1.0f - h);
}

// How flat it is here: 1 on a break face (and its flatness), 0 away from it
static float ledge_breaking(const ledge_t *ledge, float z)
{
	float toward = 0.0f;

	if (ledge->break_sides >= 1)
	{
		toward = smooth_step(0.1f, 0.75f, z / ledge->half_width);
	}
	if (ledge->break_sides >= 2)
	{
		toward = maximum_of(toward, smooth_step(0.1f, 0.75f, -z / ledge->half_width));
	}
	return toward * ledge->break_flatness;
}

// Toward a break face (a cut there would show on it)
static bool ledge_faces_break(const ledge_t *ledge, float normal_z)
{
	return (ledge->break_sides >= 1 && normal_z > 0.5f) || (ledge->break_sides >= 2 && normal_z < -0.5f);
}

// The blocks' outline (no cuts, no wandering)
static float ledge_whole_outline(const ledge_t *ledge, float x, float z)
{
	float outline = 1e9f;

	for (int k = 0; k < ledge->block_count; k++)
	{
		float dx = x - ledge->block_centers[k][0];
		float dz = z - ledge->block_centers[k][1];
		float u = dx * ledge->block_axes[k][0] + dz * ledge->block_axes[k][1];
		float v = -dx * ledge->block_axes[k][1] + dz * ledge->block_axes[k][0];
		float corner = minimum_of(ledge->corner, minimum_of(ledge->block_halves[k][0], ledge->block_halves[k][1]) * 0.5f);
		float qx = fabsf(u) - (ledge->block_halves[k][0] - corner);
		float qz = fabsf(v) - (ledge->block_halves[k][1] - corner);

		outline = minimum_of(outline, hypotf(maximum_of(qx, 0.0f), maximum_of(qz, 0.0f)) + minimum_of(maximum_of(qx, qz), 0.0f) - corner);
	}
	return outline;
}

// How high its beds still reach here: its top broken off in blocks (the
// cells of a jittered grid, straight edges between them), each worn down
// as the broad noise at it says, more by the edges, a little at random
// (neighbors alike: no lone pillars, no rims round a hollow)
static float ledge_worn_top(const ledge_t *ledge, float x, float z)
{
	float cell = maximum_of(ledge->wander_size * 0.45f, 1.2f);
	float px = x / cell;
	float pz = z / cell;
	int ix = (int)floorf(px);
	int iz = (int)floorf(pz);
	float nearest = 1e9f;
	float center_x = 0.0f;
	float center_z = 0.0f;
	uint32_t chosen = 0u;
	float edge;
	float wear;

	if (ledge->ragged_top <= 0.0f)
	{
		return ledge->height;
	}
	for (int dz = -1; dz <= 1; dz++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			uint32_t h = hash_cell(ix + dx, iz + dz, 7, ledge->seed + 17u);
			float sx = (float)(ix + dx) + 0.15f + 0.7f * (float)(h & 0xFFu) / 255.0f;
			float sz = (float)(iz + dz) + 0.15f + 0.7f * (float)((h >> 8) & 0xFFu) / 255.0f;
			float distance = (px - sx) * (px - sx) + (pz - sz) * (pz - sz);

			if (distance < nearest)
			{
				nearest = distance;
				center_x = sx * cell;
				center_z = sz * cell;
				chosen = h;
			}
		}
	}
	edge = 1.0f - smooth_step(0.0f, cell * 1.2f, -ledge_whole_outline(ledge, center_x, center_z));
	wear = 0.35f + 0.6f * noise3(vec(center_x / (ledge->wander_size * 1.6f), 5.1f, center_z / (ledge->wander_size * 1.6f)), ledge->seed + 19u)
		+ 0.3f * ((float)((chosen >> 16) & 0xFFu) / 255.0f - 0.5f) + 0.3f * edge;
	return ledge->height * (1.0f - ledge->ragged_top * clamp_float(wear, 0.0f, 1.0f));
}

static float ledge_distance(const ledge_t *ledge, vec_t p)
{
	float breaking = ledge_breaking(ledge, p.z);
	float keep = 1.0f - breaking;
	float outline;
	float wander;
	float worn_top;
	float bed_wander = 0.0f;
	int wander_group = -1;
	float distance = 1e9f;
	float bedded_y = p.y - p.x * ledge->dip[0] - p.z * ledge->dip[1];
	float side_x = p.x / ledge->half_length;
	float side_z = p.z / ledge->half_width;
	float rough;

	// The outline: blocks side by side, their corners cut off straight
	// (within the whole's), wandering
	float block_outlines[LEDGE_MAX_BLOCKS];
	float cuts = -1e9f;

	for (int k = 0; k < ledge->block_count; k++)
	{
		float dx = p.x - ledge->block_centers[k][0];
		float dz = p.z - ledge->block_centers[k][1];
		float u = dx * ledge->block_axes[k][0] + dz * ledge->block_axes[k][1];
		float v = -dx * ledge->block_axes[k][1] + dz * ledge->block_axes[k][0];
		float corner = minimum_of(ledge->corner, minimum_of(ledge->block_halves[k][0], ledge->block_halves[k][1]) * 0.5f);
		float qx = fabsf(u) - (ledge->block_halves[k][0] - corner);
		float qz = fabsf(v) - (ledge->block_halves[k][1] - corner);

		block_outlines[k] = hypotf(maximum_of(qx, 0.0f), maximum_of(qz, 0.0f)) + minimum_of(maximum_of(qx, qz), 0.0f) - corner;
	}
	for (int s = 0; s < ledge->side_count; s++)
	{
		cuts = maximum_of(cuts, p.x * ledge->side_normals[s][0] + p.z * ledge->side_normals[s][1] - ledge->side_offsets[s]);
	}
	// (the outline wanders: a little all the way up, more bed by bed, each
	// its own way: not one outline stood up, a prism)
	wander = ledge->wander * 0.35f * keep * fractal3(vec(p.x / ledge->wander_size, 0.37f, p.z / ledge->wander_size), 2, ledge->seed);
	// Its top worn down in places: the beds above this gone there
	worn_top = ledge_worn_top(ledge, p.x, p.z);
	// The faces' roughness, along the beds more than across them
	rough = ledge->roughness * keep * fractal3(vec(p.x / ledge->roughness_size, p.y / (ledge->roughness_size * 0.3f),
		p.z / ledge->roughness_size), 3, ledge->seed + 3u);
	for (int b = 0; b < ledge->bed_count; b++)
	{
		float bottom = ledge->bed_bottoms[b];
		float top = ledge->bed_bottoms[b + 1];
		float thickness = top - bottom;
		float within;
		float across;
		float up;
		float rounding;
		float bed;

		if (b == ledge->bed_count - 1)
		{
			top += ledge->top_wander * fractal3(vec(p.x / ledge->wander_size * 1.7f, 0.71f, p.z / ledge->wander_size * 1.7f), 3,
				ledge->seed + 5u);
		}
		// (a cheap way out: far above or below it)
		if (bedded_y < bottom - ledge->reach - 0.2f || bedded_y > top + ledge->reach + 0.2f)
		{
			distance = minimum_of(distance, maximum_of(bottom - bedded_y, bedded_y - top));
			continue;
		}
		// The blocks this high (the others' tops lower)
		outline = 1e9f;
		for (int k = 0; k < ledge->block_count; k++)
		{
			if (ledge->block_tops[k] > bottom + 0.01f)
			{
				outline = minimum_of(outline, block_outlines[k]);
			}
		}
		if (outline > 1e8f)
		{
			continue;
		}
		if (ledge->bed_groups[b] != wander_group)
		{
			wander_group = ledge->bed_groups[b];
			bed_wander = ledge->wander * keep * fractal3(vec(p.x / (ledge->wander_size * 0.6f), 1.7f * (float)wander_group + 0.5f,
				p.z / (ledge->wander_size * 0.6f)), 2, ledge->seed + 23u);
		}
		outline = maximum_of(outline, cuts) + wander + bed_wander;
		within = clamp_float((bedded_y - bottom) / thickness, 0.0f, 1.0f);
		across = outline + (ledge->bed_insets[b] + ledge->bed_slants[b][0] * side_x + ledge->bed_slants[b][1] * side_z
			+ ledge->bed_undercuts[b] * sinf(within * PROP_PI)) * keep + rough;
		for (int k = 0; k < ledge->bed_break_counts[b]; k++)
		{
			across = maximum_of(across, p.x * ledge->bed_break_normals[b][k][0] + p.z * ledge->bed_break_normals[b][k][1]
				- ledge->bed_break_offsets[b][k] + rough * 0.3f);
		}
		// (gone where its top is worn down below it; the lowest always there)
		if (b > 0)
		{
			across = maximum_of(across, (bottom + thickness * 0.5f - worn_top) * 1.5f);
		}
		// (the lowest bed's foot: flat, in the ground)
		up = b == 0 ? bedded_y - top : maximum_of(bottom - bedded_y, bedded_y - top);
		rounding = minimum_of(lerp(ledge->bed_roundings[b], 0.02f, breaking), thickness * 0.49f);
		{
			float qx = across + rounding;
			float qy = up + rounding;

			bed = hypotf(maximum_of(qx, 0.0f), maximum_of(qy, 0.0f)) + minimum_of(maximum_of(qx, qy), 0.0f) - rounding;
		}
		distance = minimum_of(distance, bed);
	}
	distance = maximum_of(distance, -p.y);
	// The break faces: cut flat (wavy, the less flat)
	if (ledge->break_sides >= 1)
	{
		float waves = 0.12f * (1.0f - ledge->break_flatness) * fractal3(vec(p.x * 0.6f, p.y * 0.6f, 0.13f), 2, ledge->seed + 9u);

		distance = maximum_of(distance, p.z - ledge->half_width - (1.0f - ledge->break_flatness) * ledge->break_reach - waves);
		if (ledge->break_sides >= 2)
		{
			distance = maximum_of(distance, -p.z - ledge->half_width - (1.0f - ledge->break_flatness) * ledge->break_reach - waves);
		}
	}
	// The joints: cracks, wider up high, their lips worn a little
	for (int j = 0; j < ledge->joint_count; j++)
	{
		float along = p.x * ledge->joint_normals[j][0] + p.z * ledge->joint_normals[j][1] - ledge->joint_offsets[j];
		float up = clamp_float(p.y / maximum_of(ledge->top, 0.1f), 0.0f, 1.0f);
		float width = ledge->joint_widths[j] * (0.3f + 0.7f * up * up);
		float crack;

		if (fabsf(along) > width + 0.5f)
		{
			continue;
		}
		along += 0.25f * width * noise3(vec(p.x * 0.8f, p.y * 0.8f, p.z * 0.8f), ledge->seed + 31u + (uint32_t)j);
		crack = maximum_of(fabsf(along) - width * 0.5f, ledge->joint_bottoms[j] - p.y);
		distance = smooth_maximum(distance, -crack, width * 0.3f);
	}
	if (ledge->grain > 0.0f)
	{
		distance += ledge->grain * fractal3(scale(p, 1.0f / 0.18f), 3, ledge->seed + 41u);
	}
	return distance;
}

static void ledge_bounds(const ledge_t *ledge, vec_t *low, vec_t *high)
{
	float reach = ledge->reach;

	*low = vec(minimum_of(low->x, -ledge->half_length - reach), minimum_of(low->y, -0.1f), minimum_of(low->z, -ledge->half_width - reach));
	*high = vec(maximum_of(high->x, ledge->half_length + reach), maximum_of(high->y, ledge->top + reach),
		maximum_of(high->z, ledge->half_width + reach));
}

// How far the long block reaches along a direction (x, z)
static float ledge_support(const ledge_t *ledge, float nx, float nz)
{
	return fabsf(nx) * ledge->half_length + fabsf(nz) * ledge->half_width;
}

// A bed's edge broken off: one to LEDGE_BED_BREAKS vertical cuts, in from
// the outline by up to deep (not on the break faces)
static void ledge_bed_breaks(ledge_t *ledge, int b, int most, float deep, random_t *random)
{
	int count = (int)(random_unit(random) * (float)(most + 1));

	count = count > LEDGE_BED_BREAKS ? LEDGE_BED_BREAKS : count;
	ledge->bed_break_counts[b] = 0;
	for (int k = 0; k < count; k++)
	{
		float angle = random_between(random, 0.0f, 2.0f * PROP_PI);
		float nx = cosf(angle);
		float nz = sinf(angle);
		int n = ledge->bed_break_counts[b];

		if (ledge_faces_break(ledge, nz))
		{
			continue;
		}
		ledge->bed_break_normals[b][n][0] = nx;
		ledge->bed_break_normals[b][n][1] = nz;
		ledge->bed_break_offsets[b][n] = ledge_support(ledge, nx, nz) * 0.92f - ledge->corner * 0.3f - deep * random_between(random, 0.2f, 1.0f);
		ledge->bed_break_counts[b]++;
	}
}

// The outline's blocks: the first big, the others smaller, off to the
// sides, each turned a little; a break face's side reached by each (flat)
static void ledge_blocks(ledge_t *ledge, int count, float height, random_t *random)
{
	float hl = ledge->half_length;
	float hw = ledge->half_width;

	ledge->block_count = count < 1 ? 1 : (count > LEDGE_MAX_BLOCKS ? LEDGE_MAX_BLOCKS : count);
	for (int k = 0; k < ledge->block_count; k++)
	{
		float half_x = k == 0 ? hl * random_between(random, 0.7f, 0.95f) : hl * random_between(random, 0.3f, 0.6f);
		float half_z = k == 0 ? hw * random_between(random, 0.7f, 0.95f) : hw * random_between(random, 0.4f, 0.85f);
		float center_x = (hl - half_x) * random_between(random, -1.0f, 1.0f);
		float center_z = (hw - half_z) * random_between(random, -1.0f, 1.0f);
		float angle = random_between(random, -1.0f, 1.0f) * (k == 0 ? 0.12f : 0.3f);

		if (ledge->break_sides >= 1)
		{
			float low = ledge->break_sides >= 2 ? -hw : center_z - half_z;

			angle *= 0.25f;
			center_z = (low + hw) * 0.5f;
			half_z = (hw - low) * 0.5f;
		}
		ledge->block_centers[k][0] = center_x;
		ledge->block_centers[k][1] = center_z;
		ledge->block_halves[k][0] = half_x;
		ledge->block_halves[k][1] = half_z;
		ledge->block_axes[k][0] = cosf(angle);
		ledge->block_axes[k][1] = sinf(angle);
		ledge->block_tops[k] = k == 0 ? 1e9f : height * random_between(random, 0.5f, 1.05f);
	}
}

// How far past the whole's half sizes its blocks reach (turned)
static float ledge_blocks_beyond(const ledge_t *ledge)
{
	float beyond = 0.0f;

	for (int k = 0; k < ledge->block_count; k++)
	{
		float c = fabsf(ledge->block_axes[k][0]);
		float s = fabsf(ledge->block_axes[k][1]);

		beyond = maximum_of(beyond, fabsf(ledge->block_centers[k][0]) + c * ledge->block_halves[k][0] + s * ledge->block_halves[k][1]
			- ledge->half_length);
		beyond = maximum_of(beyond, fabsf(ledge->block_centers[k][1]) + s * ledge->block_halves[k][0] + c * ledge->block_halves[k][1]
			- ledge->half_width);
	}
	return beyond;
}

static void ledge_make(ledge_t *ledge, const prop_recipe_t *recipe, random_t *random)
{
	float height = maximum_of(recipe->height, 0.3f);
	float steps = maximum_of(recipe->bed_steps, 0.0f);
	float undercut = maximum_of(recipe->undercut, 0.0f);
	float variety = clamp_float(recipe->bed_variety, 0.0f, 1.0f);
	float overhang = recipe->overhang;
	float laminae = clamp_float(recipe->laminae, 0.0f, 1.0f);
	float rounding = clamp_float(recipe->rounding, 0.0f, 1.0f);
	int main_count = recipe->beds < 1 ? 1 : (recipe->beds > 32 ? 32 : recipe->beds);
	float weights[32];
	float total = 0.0f;
	float most_out = 0.0f;
	float inset = 0.0f;
	float bottom = 0.0f;
	// The weather's side: worn back most there
	float weather = random_between(random, 0.0f, 2.0f * PROP_PI);
	float taper = maximum_of(recipe->taper, 0.0f);
	float summit = random_between(random, 0.0f, 2.0f * PROP_PI);

	memset(ledge, 0, sizeof(*ledge));
	ledge->seed = random_next(random);
	ledge->half_length = maximum_of(recipe->length, 0.5f) * 0.5f;
	ledge->half_width = maximum_of(recipe->width, 0.3f) * 0.5f;
	ledge->corner = minimum_of(ledge->half_length, ledge->half_width) * 0.2f;
	{
		float toward = random_between(random, 0.0f, 2.0f * PROP_PI);
		float rise = tanf(clamp_float(recipe->layer_tilt, -30.0f, 30.0f) * PROP_PI / 180.0f);

		ledge->dip[0] = rise * cosf(toward);
		ledge->dip[1] = rise * sinf(toward);
	}
	ledge_blocks(ledge, recipe->blocks, height, random);
	ledge->wander = maximum_of(recipe->wander, 0.0f);
	ledge->wander_size = maximum_of(minimum_of(ledge->half_length, ledge->half_width * 2.0f), 0.5f);
	ledge->roughness = clamp_float(recipe->lumps, 0.0f, 1.0f) * 0.2f;
	ledge->roughness_size = maximum_of(recipe->lump_size, 0.1f);
	ledge->grain = clamp_float(recipe->grain, 0.0f, 1.0f) * 0.03f;
	ledge->break_sides = recipe->break_faces < 0 ? 0 : (recipe->break_faces > 2 ? 2 : recipe->break_faces);
	ledge->break_flatness = clamp_float(recipe->break_flatness, 0.0f, 1.0f);
	ledge->ragged_top = clamp_float(recipe->ragged_top, 0.0f, 0.9f);
	ledge->height = height;
	// The outline's corners cut off straight: a block's, broken
	for (int s = 0; s < LEDGE_MAX_SIDES; s++)
	{
		float angle = ((float)s + random_between(random, -0.3f, 0.3f)) * 2.0f * PROP_PI / (float)LEDGE_MAX_SIDES;
		float nx = cosf(angle);
		float nz = sinf(angle);
		int n = ledge->side_count;

		if (ledge_faces_break(ledge, nz))
		{
			continue;
		}
		ledge->side_normals[n][0] = nx;
		ledge->side_normals[n][1] = nz;
		ledge->side_offsets[n] = ledge_support(ledge, nx, nz) * random_between(random, 0.72f, 1.0f);
		ledge->side_count++;
	}
	// The beds' thicknesses: some thin, some thick (the more variety)
	for (int b = 0; b < main_count; b++)
	{
		float r = random_unit(random);

		weights[b] = lerp(1.0f, 0.25f + 2.2f * r * r, variety);
		total += weights[b];
	}
	for (int b = 0; b < main_count && ledge->bed_count < LEDGE_MAX_BEDS; b++)
	{
		float thickness = height * weights[b] / total;
		float middle = (bottom + thickness * 0.5f) / height;
		// Soft or hard: the soft hollowed, rounder; the lowest soft more often
		bool soft = random_unit(random) < (b == 0 ? 0.6f : 0.35f);
		// Split in thin plates (hard, flaggy beds)
		int plates = !soft && random_unit(random) < laminae ? (int)(thickness / random_between(random, 0.15f, 0.35f)) : 1;
		// Worn back down low: the upper beds over the lower ones
		float worn = overhang * powf(1.0f - middle, 1.5f);
		// Narrower up high (an outcrop on flat ground): in toward a summit off
		// its middle, so more on one side than the other
		float narrowing = taper * powf(middle, 1.2f);
		float bed_inset;
		// (in more on one side than the other: its own way, and the weather's)
		float slant_angle = random_between(random, 0.0f, 2.0f * PROP_PI);
		float slant = random_between(random, 0.2f, 0.8f) * steps;
		float slant_x = slant * cosf(slant_angle) + worn * 0.5f * cosf(weather) - narrowing * 0.7f * cosf(summit);
		float slant_z = slant * sinf(slant_angle) + worn * 0.5f * sinf(weather) - narrowing * 0.7f * sinf(summit);

		// (in or out of the one below)
		if (b > 0)
		{
			inset += random_between(random, -1.0f, 1.0f) * steps + steps * 0.1f;
			inset = clamp_float(inset, -steps * 1.5f, steps * 2.5f + ledge->half_width * 0.25f);
		}
		bed_inset = inset + worn + narrowing + (soft ? random_between(random, 0.3f, 0.8f) * steps : 0.0f);
		plates = plates < 1 ? 1 : (plates > 10 ? 10 : plates);
		if (ledge->bed_count + plates > LEDGE_MAX_BEDS)
		{
			plates = LEDGE_MAX_BEDS - ledge->bed_count;
		}
		for (int k = 0; k < plates; k++)
		{
			int n = ledge->bed_count;
			float plate = thickness / (float)plates;

			ledge->bed_bottoms[n] = bottom + plate * (float)k;
			// (the plates in and out of one another a little)
			ledge->bed_insets[n] = bed_inset + (plates > 1 ? random_between(random, -0.15f, 1.0f) * maximum_of(steps * 0.4f, 0.06f) : 0.0f);
			ledge->bed_slants[n][0] = slant_x;
			ledge->bed_slants[n][1] = slant_z;
			ledge->bed_undercuts[n] = soft ? undercut * random_between(random, 0.6f, 1.2f) : undercut * random_between(random, 0.0f, 0.1f);
			ledge->bed_roundings[n] = rounding * (plates > 1 ? plate * 0.4f : thickness * (soft ? 0.4f : 0.15f));
			// (the higher, the more broken off: a smaller, ragged top)
			ledge_bed_breaks(ledge, n, soft ? 1 : 2, (maximum_of(steps * 2.0f, 0.2f) + (plates > 1 ? 0.0f : thickness * 0.2f))
				* (0.6f + 1.0f * middle * middle), random);
			most_out = maximum_of(most_out, -ledge->bed_insets[n] + fabsf(slant_x) + fabsf(slant_z));
			ledge->bed_groups[n] = b;
			ledge->bed_count++;
		}
		bottom += thickness;
	}
	ledge->bed_bottoms[ledge->bed_count] = bottom;
	ledge->top_wander = minimum_of((ledge->bed_bottoms[ledge->bed_count] - ledge->bed_bottoms[ledge->bed_count - 1]) * 0.35f, 0.4f);
	ledge->top = height + ledge->top_wander + fabsf(ledge->dip[0]) * ledge->half_length + fabsf(ledge->dip[1]) * ledge->half_width;
	ledge->reach = most_out + ledge_blocks_beyond(ledge) + ledge->wander * 1.2f + ledge->roughness * 1.2f + ledge->grain * 2.0f + 0.1f;
	ledge->break_reach = ledge->reach;
	// The joints: across its length mostly, some along it (a wide one's)
	ledge->joint_count = recipe->joints < 0 ? 0 : (recipe->joints > LEDGE_MAX_JOINTS ? LEDGE_MAX_JOINTS : recipe->joints);
	for (int j = 0; j < ledge->joint_count; j++)
	{
		bool lengthwise = ledge->half_width > 2.0f && random_unit(random) < 0.25f;
		float angle = random_between(random, -0.3f, 0.3f) + (lengthwise ? PROP_PI * 0.5f : 0.0f);
		// Spread over its length evenly, each a little off its place
		float place = random_between(random, 0.08f, 0.92f);

		ledge->joint_normals[j][0] = cosf(angle);
		ledge->joint_normals[j][1] = sinf(angle);
		ledge->joint_offsets[j] = lengthwise ? random_between(random, -0.5f, 0.5f) * ledge->half_width
			: (place * 2.0f - 1.0f) * ledge->half_length * 0.85f;
		ledge->joint_widths[j] = maximum_of(recipe->joint_width, 0.01f) * random_between(random, 0.5f, 1.4f);
		ledge->joint_bottoms[j] = random_unit(random) < 0.4f ? -1.0f : height * random_between(random, 0.15f, 0.7f);
	}
}

static bool grow_ledge(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	random_t random;
	ledge_t ledge;
	scene_t scene = { NULL, 0, &ledge, NULL };
	int count = recipe->slumps < 0 ? 0 : (recipe->slumps > 48 ? 48 : recipe->slumps);
	prop_recipe_t block = *recipe;
	float average_bed;
	bool ok;

	random_seed(&random, recipe->seed);
	ledge_make(&ledge, recipe, &random);
	average_bed = ledge.bed_bottoms[ledge.bed_count] / (float)maximum_of((float)recipe->beds, 1.0f);
	if (count > 0)
	{
		scene.stones = calloc((size_t)count, sizeof(stone_t));
		if (scene.stones == NULL)
		{
			prop_error("No memory");
			return false;
		}
	}
	// The fallen blocks: broken off square, bedded too, lying at its foot
	// (not by a break face); a few big ones, the rest rubble
	block.boxiness = 0.95f;
	block.lumps = 0.05f;
	block.lump_size = 1.0f;
	block.grain = recipe->grain;
	block.facets = 2;
	block.facet_depth = 0.15f;
	block.flat_bottom = 0.5f;
	block.layers = 0.15f;
	block.layer_tilt = random_between(&random, 0.0f, 10.0f);
	block.holes = 0;
	for (int s = 0; s < count; s++)
	{
		stone_t *stone = &scene.stones[scene.count];
		bool big = s < (count + 2) / 3;
		float thick = big ? minimum_of(average_bed, 1.6f) * random_between(&random, 0.7f, 1.2f)
			: minimum_of(average_bed, 1.6f) * random_between(&random, 0.15f, 0.4f);
		vec_t half = vec(thick * random_between(&random, 0.8f, 1.6f), thick * 0.5f, thick * random_between(&random, 0.7f, 1.3f));
		// Its sides but the break faces': -x, +x, -z, +z
		int sides[4];
		int side_count = 0;
		int side;
		float out = big ? 0.2f : random_between(&random, 0.8f, 2.5f);
		vec_t place;

		sides[side_count++] = 0;
		sides[side_count++] = 1;
		if (ledge.break_sides < 2)
		{
			sides[side_count++] = 2;
		}
		if (ledge.break_sides < 1)
		{
			sides[side_count++] = 3;
		}
		side = sides[(int)(random_unit(&random) * (float)side_count) % side_count];
		if (side < 2)
		{
			place = vec((side == 0 ? -1.0f : 1.0f) * (ledge.half_length + half.x * out), 0.0f,
				random_between(&random, -0.7f, 0.7f) * ledge.half_width);
		}
		else
		{
			place = vec(random_between(&random, -0.85f, 0.85f) * ledge.half_length, 0.0f,
				(side == 2 ? -1.0f : 1.0f) * (ledge.half_width + half.z * out));
		}
		block.layer_spacing = maximum_of(thick * random_between(&random, 0.25f, 0.45f), 0.05f);
		stone_make(stone, &block, half, &random, 1.0f);
		stone->center = vec(place.x, half.y * random_between(&random, 0.5f, 0.85f), place.z);
		stone_turn(stone, random_between(&random, 0.0f, 2.0f * PROP_PI), random_between(&random, -0.3f, 0.3f),
			random_between(&random, -0.3f, 0.3f));
		scene.count++;
	}
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(scene.stones);
	return ok;
}

// ---------------------------------------------------------------------------
// Tors: what is left of a granite mass once the rock round it has rotted
// and been washed away. The granite cracked as it cooled, along joints:
// sheeting lying (thin near the top, thick down low, each sheet thicker
// here and thinner there), and in each sheet upright joints of two sets
// about square to each other, some going on up through the next sheet,
// some not (blocks staggered, as in a wall). The joints cut it in blocks;
// where they stand, each is worn back from its bare faces (more up high,
// some at the foot), its edges as round as it is old. Angular stones on
// top.

#define TOR_MAX_PLANES 48
#define TOR_MAX_SHEETS 48
#define TOR_MAX_STACKS 4
#define TOR_SWEEP_SAMPLES 96

// A crack sculpted on the lump: along a plane, wandering off it
typedef struct
{
	float normal[3];
	float offset;                        // its middle plane: how far along the normal
	float tangents[2][3];                // along its plane
	float half;                          // half its width where widest (meters)
	float half_least;                    // where narrowest
	float depth;                         // how far in from the surface (meters)
	float length;                        // its width and its middle changing over about this far (meters)
	float rise;                          // its middle off its plane, at most (meters)
	int parent;                          // a branch: this crack's middle, off it up or down along an arc round the lump (-1: none)
	float arc_start;                     // the arc: from (radians round the lump's middle)
	float arc_length;                    // so far round
	float branch_height;                 // off it by up to this (meters; under 0: down)
	int below;                           // only over this crack (-1: anywhere)
	int above;                           // only under this one (-1: anywhere)
	float facing[3];                     // only on this side of the lump's middle (0, 0, 0: either)
	int stop;                            // only on one side of this crack (-1: right round)
	float stop_side;                     // which (1: where that one's across is over 0; -1: under)
	uint32_t seed;
} tor_crack_t;

// A distance field on voxels (a weathered lump's)
typedef struct
{
	int counts[3];
	float origin[3];
	float step;
	float *values;                       // NULL: none
} tor_field_t;

struct tor
{
	// The upright joints' two sets: across normals[0], normals[1] (x, z),
	// wandering off flat by up to wave over wave_length
	float normals[2][2];
	float wave;
	float wave_length;
	// The sheeting: its planes, lowest first; each sheet's thickness its
	// own here and there (down to nothing: lenses), each plane the sum of
	// the sheets under it, so they never cross. heights: where they would
	// be, all flat; their heights over a grid in x, z (table: plane by
	// plane, x fastest), lowest and highest
	int sheet_planes;
	float heights[TOR_MAX_SHEETS + 1];
	float *table;
	int table_counts[2];
	float table_low[2];
	float table_step;
	float plane_low[TOR_MAX_SHEETS + 1];
	float plane_high[TOR_MAX_SHEETS + 1];
	// Each sheet's upright joints, set by set, along the set's normal
	int counts[TOR_MAX_SHEETS][2];
	float planes[TOR_MAX_SHEETS][2][TOR_MAX_PLANES];
	// The cells between them: each sheet's from firsts[sheet] on, set 0's
	// index fastest
	int firsts[TOR_MAX_SHEETS];
	int cell_count;
	unsigned char *kept;
	float (*offsets)[6];                 // each face in from its joint (meters): -a, +a, -b, +b, below, above
	float rounding;                      // every edge worn round by so much (meters; at most, if roundings)
	float *roundings;                    // each cell's own (NULL: all rounding)
	unsigned char *bare;                 // each cell's faces in the open (bit by face): lumpy
	float lumps;                         // their lumps, at most (meters)
	float crack_chance;                  // a crack in a face in the open: how likely
	float crack_width;                   // its mouth (meters)
	float crack_depth;                   // how far in (meters)
	float crack_apart;                   // the lines they're on, this far apart (meters)
	float lump_length;                   // over how far
	float apart;                         // no kept cell nearer than this, past the cells round a point (meters)
	float edge_noise;                    // its edges' fine wandering (meters)
	// Only its shape, no joints (shape_only): a lump, as a ball of
	// plasticine squashed a little and pressed flat here and there; lumpy
	// on three scales
	bool shape_only;
	float blob_center[3];
	float blob_radii[3];
	float blob_turn;
	float blob_power;                    // 2: an ellipsoid .. 3: fuller, flatter
	int dent_count;
	float dents[8][4];                   // each a plane it's pressed flat by: its normal (x, y, z, out), how far out
	// Cracks right across it (cracks over 0), sculpted on its surface: as a
	// ball ended cutter's, along a plane, so deep in, so wide (its width
	// changing slowly along it, its middle going this way and that)
	int crack_count;
	tor_crack_t cracks[24];              // their stops, parents, ends: cracks before them
	bool pillows;                        // the cracks the edges of pillows (in its distance), not sculpted
	tor_field_t field;                   // weathered on voxels: its distance (values NULL: none)
	float cap;                           // its top cut off this high (meters; 0: not), tilted, wavy
	float cap_tilt[2];
	float cap_columns[4];                // each column's share of it (by the upright cracks' sides)
	// A boulder split along joints (a slab): a convex body of planes (each
	// a, b, c, d: a*x + b*y + c*z = d, outward), its spalls (shallow dishes
	// where flakes came off: spheres, x, y, z, radius)
	int facet_count;
	float facets[24][4];
	int spall_count;
	float spalls[8][4];
	// its faces bulged out (never in): each a low dome over it, up to
	// bulge in its middle (its own share), none past bulge_reach from it
	float bulge;
	// A formation (shape_only 7 and on: a hoodoo, ...): its own
	// distance (formation_distance), exact like a boulder of planes
	int formation;
	int layer_count;                     // hoodoo: its beds, soft and hard, up its height
	float layers[24][2];                 // each its top's height, its hardness (0 soft .. 1 hard)
	float form[24];                      // a formation's own numbers (see its grower)
	int sweep_count;                     // an arch: its span's samples along it
	float sweep[TOR_SWEEP_SAMPLES][6];   // each x, y, z, its half thickness, its half width, how far along it
	float knobs;                         // its knobs' height at most
	float floor;                         // a boulder of planes, a formation: nothing under this (its mesh closed under it)
	float undercut;                      // a boulder of planes: worn in near the ground by this (a mushroom rock's neck)
	int stack_count;                     // a boulder of planes: stones balanced on it, its own body again
	float stack[2][6];                   // each moved to (x, y, z), turned (about upright), scaled, tipped (about its x)
	float undercut_height;               // over this height, fading up
	float bulge_middle[3];
	float bulge_reach;
	float blend;                         // the dents' edges smoothed over this far (meters)
	float lumps_large;                   // its lumps' (meters): large, middle, small
	float lumps_middle;
	float lumps_small;
	float low[3];
	float high[3];
	uint32_t seed;
};

// Where a point is across each upright set (along its normal, the joints'
// wandering in it)
static void tor_upright(const tor_t *tor, vec_t p, float across[2])
{
	vec_t q = scale(p, 1.0f / tor->wave_length);

	across[0] = tor->normals[0][0] * p.x + tor->normals[0][1] * p.z + tor->wave * noise3(q, tor->seed + 1u);
	across[1] = tor->normals[1][0] * p.x + tor->normals[1][1] * p.z + tor->wave * noise3(q, tor->seed + 2u);
}

// Where a point is in the sheeting's grid: its cell's first corner, and
// how far across it
static int tor_table_corner(const tor_t *tor, float x, float z, float *u, float *v)
{
	float gx = clamp_float((x - tor->table_low[0]) / tor->table_step, 0.0f, (float)(tor->table_counts[0] - 1) - 0.001f);
	float gz = clamp_float((z - tor->table_low[1]) / tor->table_step, 0.0f, (float)(tor->table_counts[1] - 1) - 0.001f);
	int ix = (int)gx;
	int iz = (int)gz;

	*u = gx - (float)ix;
	*v = gz - (float)iz;
	return ix + tor->table_counts[0] * iz;
}

// A sheeting plane's height over a point
static float tor_sheet_height(const tor_t *tor, int plane, float x, float z)
{
	float u;
	float v;
	int corner = tor_table_corner(tor, x, z, &u, &v);
	const float *heights = tor->table + (size_t)plane * (size_t)(tor->table_counts[0] * tor->table_counts[1]) + corner;
	int row = tor->table_counts[0];

	return lerp(lerp(heights[0], heights[1], u), lerp(heights[row], heights[row + 1], u), v);
}

// All the sheeting planes' heights over a point
static void tor_sheet_heights(const tor_t *tor, float x, float z, float *out)
{
	float u;
	float v;
	int corner = tor_table_corner(tor, x, z, &u, &v);
	int row = tor->table_counts[0];
	size_t size = (size_t)(tor->table_counts[0] * tor->table_counts[1]);

	for (int k = 0; k < tor->sheet_planes; k++)
	{
		const float *heights = tor->table + (size_t)k * size + corner;

		out[k] = lerp(lerp(heights[0], heights[1], u), lerp(heights[row], heights[row + 1], u), v);
	}
}

// Which of a list's gaps a value is in (the nearest, past its ends)
static int tor_find(const float *planes, int count, float across)
{
	int low = 0;
	int high = count - 2;

	while (low < high)
	{
		int middle = (low + high + 1) / 2;

		if (planes[middle] <= across)
		{
			low = middle;
		}
		else
		{
			high = middle - 1;
		}
	}
	return low;
}

static int tor_cell(const tor_t *tor, int sheet, int a, int b)
{
	return tor->firsts[sheet] + a + (tor->counts[sheet][0] - 1) * b;
}

// A number 0..1 from a few others (each cell's own, each joint's own)
static float tor_chance(int a, int b, int c, uint32_t seed)
{
	return (float)(hash_cell(a, b, c, seed) >> 8) / 16777216.0f;
}

// A cell's distance: a box between its joints, each face in by its
// offset, its edges round
static float tor_cell_distance(const tor_t *tor, vec_t p, const float across[2], float below, float above, float lump, int sheet, int a, int b)
{
	int cell = tor_cell(tor, sheet, a, b);
	const float *worn = tor->offsets[cell];
	float offsets[6];
	int index[2] = { a, b };
	float q[3];
	float outside = 0.0f;
	float r = tor->roundings != NULL ? tor->roundings[cell] : tor->rounding;
	float distance;

	// (its faces in the open lumpy, the same lumps whichever block's face:
	// side by side faces as flush as they were)
	for (int f = 0; f < 6; f++)
	{
		offsets[f] = worn[f] + ((tor->bare[cell] >> f) & 1 ? lump : 0.0f);
	}
	for (int s = 0; s < 2; s++)
	{
		const float *planes = tor->planes[sheet][s];

		q[s] = maximum_of(planes[index[s]] + offsets[2 * s] - across[s], across[s] - planes[index[s] + 1] + offsets[2 * s + 1]);
	}
	q[2] = maximum_of(below + offsets[4] - p.y, p.y - above + offsets[5]);
	for (int s = 0; s < 3; s++)
	{
		float m = maximum_of(q[s] + r, 0.0f);

		outside += m * m;
	}
	distance = sqrtf(outside) + minimum_of(maximum_of(maximum_of(q[0], q[1]), q[2]) + r, 0.0f) - r;
	// Cracks into its upright faces in the open, near them only: each a V
	// (open at the face, shut at its depth), from the block's top down
	// some way, leaning a little, wandering
	if (tor->crack_chance > 0.0f && distance < tor->crack_depth && distance > -tor->crack_depth)
	{
		for (int f = 0; f < 4; f++)
		{
			int s = f / 2;
			int other = 1 - s;
			const float *planes = tor->planes[sheet][s];
			const float *others = tor->planes[sheet][other];
			float in;
			float along;
			float low;
			float half;
			float crack;

			int line;
			float middle;

			if (!((tor->bare[cell] >> f) & 1))
			{
				continue;
			}
			in = (f % 2) == 0 ? across[s] - planes[index[s]] - offsets[f] : planes[index[s] + 1] - offsets[f] - across[s];
			if (in > tor->crack_depth || in < -tor->crack_depth)
			{
				continue;
			}
			// (along lines across the face the same in every sheet, as
			// minor joints going on up through the tor: the nearest one,
			// cracked in this sheet's block or not)
			line = (int)floorf(across[other] / tor->crack_apart + 0.5f);
			middle = ((float)line + lerp(-0.3f, 0.3f, tor_chance(line, other, 11, tor->seed + 37u))) * tor->crack_apart;
			if (middle < others[index[other]] + tor->crack_width * 2.0f || middle > others[index[other] + 1] - tor->crack_width * 2.0f
				|| tor_chance(line * 4 + f, sheet, 7, tor->seed + 37u) >= tor->crack_chance)
			{
				continue;
			}
			along = across[other] - middle + tor->crack_width * 0.8f * noise3(scale(p, 2.0f), tor->seed + 41u + (uint32_t)f);
			low = lerp(above, below, lerp(0.5f, 1.0f, tor_chance(line * 4 + f, sheet, 10, tor->seed + 37u)));
			half = tor->crack_width * 0.5f * clamp_float(1.0f - in / tor->crack_depth, 0.0f, 1.0f) * clamp_float((p.y - low) / (tor->crack_width * 2.0f), 0.0f, 1.0f);
			crack = maximum_of(fabsf(along) - half, maximum_of(in - tor->crack_depth, low - p.y));
			distance = maximum_of(distance, -crack);
		}
	}
	return distance;
}

// Only its shape: the lump, pressed in, lumpy
static float tor_crack_across(const tor_t *tor, const tor_crack_t *crack, vec_t p);
static float tor_field_distance(const tor_field_t *field, vec_t p);
static bool tor_crack_here(const tor_t *tor, const tor_crack_t *crack, vec_t p, float margin);

// A hoodoo: a pillar of soft beds under a hard cap rock, the soft ones worn
// back more than the hard (its outline in and out up its height), its foot
// flared into its own debris; its cap a wider slab, tilted a little. Its
// numbers (form): 0 its foot's height, 1 its pillar's radius, 2 its cap's
// bottom, 3 its cap's top, 4 its cap's radius, 5 6 its lean (x, z per meter
// up), 7 8 its cap's tilt (x, z), 9 its pillar's top radius share
static float hoodoo_distance(const tor_t *tor, vec_t p)
{
	const float *form = tor->form;
	float up = p.y - form[0];
	float height = form[2] - form[0];
	// (its axis: leaning, wandering a little up it)
	float axis_x = form[5] * up + 0.12f * form[1] * fractal3(vec(0.0f, p.y * 0.35f, 0.0f), 2, tor->seed + 85u);
	float axis_z = form[6] * up + 0.12f * form[1] * fractal3(vec(5.0f, p.y * 0.35f, 0.0f), 2, tor->seed + 86u);
	float dx = p.x - axis_x;
	float dz = p.z - axis_z;
	float hard = 1.0f;
	float radius;
	float out;
	float pillar;
	float cap;

	// (its beds: the hardness where it is, eased over 0.5 m across each
	// bed's bottom and top alike: no step)
	for (int k = 0; k < tor->layer_count; k++)
	{
		if (p.y <= tor->layers[k][0] || k == tor->layer_count - 1)
		{
			float below = k == 0 ? form[0] - 1.0f : tor->layers[k - 1][0];
			float previous = k == 0 ? tor->layers[0][1] : tor->layers[k - 1][1];
			float next = k + 1 < tor->layer_count ? tor->layers[k + 1][1] : tor->layers[k][1];
			float from_below = clamp_float((p.y - below) / 0.5f + 0.5f, 0.0f, 1.0f);
			float to_above = clamp_float((p.y - tor->layers[k][0]) / 0.5f + 0.5f, 0.0f, 1.0f);

			from_below = from_below * from_below * (3.0f - 2.0f * from_below);
			to_above = to_above * to_above * (3.0f - 2.0f * to_above);
			hard = lerp(lerp(previous, tor->layers[k][1], from_below), next, to_above);
			break;
		}
	}
	// (its section: an ellipse, turned, uneven all over)
	{
		float turned_x = dx * cosf(form[10]) + dz * sinf(form[10]);
		float turned_z = -dx * sinf(form[10]) + dz * cosf(form[10]);

		out = sqrtf(turned_x * turned_x + (turned_z * turned_z) / (form[11] * form[11]));
	}
	// (its radius: narrowing up, each bed in by its softness; its foot
	// flared, rubbly)
	radius = form[1] * lerp(1.0f, form[9], clamp_float(up / maximum_of(height, 0.1f), 0.0f, 1.0f));
	radius *= 0.5f + 0.5f * hard;
	// (uneven round it more than up it: fluted by the rain)
	radius += form[1] * 0.14f * fractal3(vec(p.x / (0.6f * form[1]), p.y / (2.0f * form[1]), p.z / (0.6f * form[1])), 3, tor->seed + 81u);
	radius += form[1] * 0.12f * fractal3(scale(p, 1.0f / (0.5f * form[1])), 2, tor->seed + 84u);
	radius += form[1] * 0.55f * expf(-maximum_of(up, 0.0f) / (0.06f * height + 0.15f)) * (1.0f + 0.4f * fractal3(scale(p, 1.5f), 2, tor->seed + 82u));
	pillar = (out - radius) * 0.7f;
	pillar = maximum_of(pillar, p.y - form[2] - 0.15f);
	// (its cap: a boulder of hard rock, flattish, lumpy, its edges round,
	// tilted)
	{
		float cap_x = p.x - (form[5] * height + axis_x * 0.0f);
		float cap_z = p.z - form[6] * height;
		float middle = 0.5f * (form[2] + form[3]) + form[7] * cap_x + form[8] * cap_z;
		float half_thick = 0.5f * (form[3] - form[2]);
		// (its outline uneven, broken: big bites round it)
		float outline = 1.0f + 0.22f * fractal3(vec(cap_x / form[4] * 1.3f, 0.0f, cap_z / form[4] * 1.3f), 2, tor->seed + 87u);
		float across = (cap_x * cap_x / (form[4] * form[4]) + cap_z * cap_z / (form[4] * form[4] * form[12] * form[12])) / (outline * outline);
		float vertical = (p.y - middle) / half_thick;
		// (a superellipsoid, flattish: its sides steep, its top and bottom
		// rounded)
		float shape = powf(powf(across, form[13]) + powf(vertical * vertical, form[13]), 1.0f / (2.0f * form[13]));

		cap = (shape - 1.0f) * minimum_of(half_thick, form[4]) * 0.9f;
		cap += half_thick * 0.15f * fractal3(scale(p, 1.0f / (0.6f * form[4])), 3, tor->seed + 83u);
	}
	// (the cap sat on the pillar: joined smoothly a little)
	{
		float k = 0.12f * form[1];
		float h = clamp_float(0.5f + 0.5f * (cap - pillar) / k, 0.0f, 1.0f);

		return lerp(cap, pillar, h) - k * h * (1.0f - h);
	}
}

// A natural arch: a span of rock (a ribbon, its thickness and its width
// changing along it) swept along a lopsided curve, its feet spreading
// down into the ground (no separate masses beside it: glued on, they read
// as tombstones); its apex off its middle, one side a long low sweep, the
// other steep. Its numbers (form): 0 its foot; 1 5 its feet's middles
// (x); 2 how smoothly its stretches join; the span's samples in tor->sweep (x, y, z, then its half
// thickness, its half width)
// The span: the nearest of its stretches (in the plane of its curve, x y),
// its cross section there a rounded box (its thickness, its width)
static float arch_span(const tor_t *tor, vec_t p)
{
	float best = 1e9f;
	float k = tor->form[2];

	// Each stretch its own box (its cross section as it goes along it),
	// the stretches joined smoothly: the nearest point's alone creased
	// its legs where they bend, its stretches' boxes by a plain union
	// stepped in rings over its legs
	for (int s = 0; s + 1 < tor->sweep_count; s++)
	{
		const float *a = tor->sweep[s];
		const float *b = tor->sweep[s + 1];
		float dx = b[0] - a[0];
		float dy = b[1] - a[1];
		float length_squared = dx * dx + dy * dy;
		float t = clamp_float(((p.x - a[0]) * dx + (p.y - a[1]) * dy) / maximum_of(length_squared, 1e-8f), 0.0f, 1.0f);
		float cx = a[0] + t * dx;
		float cy = a[1] + t * dy;
		float normal = sqrtf((p.x - cx) * (p.x - cx) + (p.y - cy) * (p.y - cy));
		float side = p.z - lerp(a[2], b[2], t);
		float thick = lerp(a[3], b[3], t);
		float wide = lerp(a[4], b[4], t);
		// (its sides flat, its edges a little round: no sausage)
		float round = 0.3f * minimum_of(thick, wide);
		float qa = normal - thick + round;
		float qb = fabsf(side) - wide + round;
		float distance = minimum_of(maximum_of(qa, qb), 0.0f) + sqrtf(maximum_of(qa, 0.0f) * maximum_of(qa, 0.0f) + maximum_of(qb, 0.0f) * maximum_of(qb, 0.0f)) - round;

		if (distance > best + k)
		{
			continue;
		}
		{
			float h = clamp_float(0.5f + 0.5f * (distance - best) / k, 0.0f, 1.0f);

			best = lerp(distance, best, h) - k * h * (1.0f - h);
		}
	}
	return best;
}

static float arch_distance(const tor_t *tor, vec_t p)
{
	float body = arch_span(tor, p);
	float nearest = 1e18f;
	float along = 0.0f;
	float out = 0.0f;
	float side = 0.0f;
	float wide = 1.0f;

	if (body > 0.4f)
	{
		return body;
	}
	// Where along its curve it is (meters), how far out from it (above
	// it: out), how far across it: its marks follow its curve, as its
	// sheets peeled off it along its stresses
	for (int k = 0; k + 1 < tor->sweep_count; k++)
	{
		const float *a = tor->sweep[k];
		const float *b = tor->sweep[k + 1];
		float dx = b[0] - a[0];
		float dy = b[1] - a[1];
		float length_squared = dx * dx + dy * dy;
		float t = clamp_float(((p.x - a[0]) * dx + (p.y - a[1]) * dy) / maximum_of(length_squared, 1e-8f), 0.0f, 1.0f);
		float ex = p.x - (a[0] + t * dx);
		float ey = p.y - (a[1] + t * dy);
		float apart = ex * ex + ey * ey;

		if (apart < nearest)
		{
			float length = sqrtf(maximum_of(length_squared, 1e-8f));

			nearest = apart;
			along = lerp(a[5], b[5], t);
			out = (ex * -dy + ey * dx) / length;
			side = p.z - lerp(a[2], b[2], t);
			wide = lerp(a[4], b[4], t);
		}
	}
	// Its sheets: a few big slabs peeled off it (a meter or few across,
	// long along its curve), a step of a dozen centimeters at their edges,
	// soft; inside each, the next sheet a little further in
	{
		float big = noise3(vec(along / 5.0f, side / 2.2f, out / 3.0f), tor->seed + 121u);
		float inner = noise3(vec(along / 2.5f, side / 1.4f, out / 2.0f), tor->seed + 123u);
		float peeled = smooth_step(0.27f, 0.42f, big);

		body += 0.12f * peeled + 0.05f * peeled * smooth_step(0.24f, 0.38f, inner);
	}
	// Its flutes: shallow grooves along its curve over its sides, wandering
	{
		float across = side / maximum_of(wide, 0.1f);
		float wander = 0.8f * noise3(vec(along / 3.0f, 0.4f, 0.0f), tor->seed + 125u);
		float side_weight = smooth_step(0.55f, 0.95f, fabsf(across));

		body += 0.02f * side_weight * sinf(out * 9.0f + wander * 3.0f) * (0.6f + 0.4f * noise3(vec(along / 1.5f, out, 1.7f), tor->seed + 127u));
	}
	// Its streaks down it, where the water runs; broad unevenness
	body += 0.012f * noise3(vec(p.x / 0.7f, p.y / 3.0f, p.z / 0.7f), tor->seed + 107u);
	body += 0.03f * noise3(scale(p, 1.0f / 1.2f), tor->seed + 99u);
	body += 0.008f * fractal3(scale(p, 1.0f / 0.3f), 2, tor->seed + 96u);
	return body;
}

// A butte: a hill of flat beds under a hard cap, its sides cliffs (the hard
// beds standing out as ledges, the soft worn back), its foot in a slope of
// its own fallen rock. Its numbers (form): 0 its foot, 1 its radius at its
// top, 2 its height, 3 its talus' height (share), 4 its outline's
// unevenness, 5 its beds' thickness
static float butte_distance(const tor_t *tor, vec_t p)
{
	const float *form = tor->form;
	float up = p.y - form[0];
	float out = sqrtf(p.x * p.x + p.z * p.z);
	float angle = atan2f(p.z, p.x);
	float hard;
	float radius;
	float cliff;
	float talus;

	// (its beds: hard and soft, their bounds wandering a little)
	{
		float bed = up / form[5] + 0.4f * fractal3(vec(p.x / 6.0f, 0.0f, p.z / 6.0f), 1, tor->seed + 101u);
		float within = bed - floorf(bed);
		float own = (float)(hash_cell((int)floorf(bed), 9, 11, tor->seed + 103u) >> 8) / 16777216.0f;
		float eased = 1.0f - 4.0f * (within - 0.5f) * (within - 0.5f);

		hard = own < 0.35f ? 1.0f - 0.9f * eased * (own / 0.35f + 0.3f) : 1.0f;
	}
	// (its outline: a lobed blob; its cliffs a little wider down them,
	// soft beds back, fluted)
	radius = form[1] * (1.0f + form[4] * fractal3(vec(cosf(angle) * 1.4f, 0.0f, sinf(angle) * 1.4f), 3, tor->seed + 105u));
	radius *= 1.0f + 0.12f * clamp_float(1.0f - up / form[2], 0.0f, 1.0f);
	// (its foot's outline, for its talus: before its beds and gullies)
	float base = radius;
	// (gullies: cut down its cliffs, here and there, deeper down them;
	// buttresses between)
	{
		float gully = fractal3(vec(p.x / 2.2f, p.y / 9.0f, p.z / 2.2f), 2, tor->seed + 113u);

		radius -= form[5] * 1.6f * maximum_of(gully, 0.0f) * (0.5f + 0.5f * clamp_float(1.0f - up / form[2], 0.0f, 1.0f));
	}
	radius -= form[5] * 0.4f * (1.0f - hard);
	radius += form[5] * 0.2f * fractal3(vec(p.x / 1.0f, p.y / 3.0f, p.z / 1.0f), 2, tor->seed + 107u);
	cliff = maximum_of((out - radius) * 0.8f, up - form[2] - 0.15f * form[5] * fractal3(vec(p.x / 3.0f, 0.0f, p.z / 3.0f), 2, tor->seed + 109u));
	// (its talus: a slope of 33 degrees from its cliffs' foot, up a share
	// of its height, lumpy)
	{
		float apron = base + form[2] * form[3] * 1.5f;
		float slope_height = (apron - out) * 0.65f;

		talus = (up - minimum_of(slope_height, form[2] * form[3] + 0.05f * form[2])) * 0.8f;
		// (rubble: lumps out only, no pits)
		talus -= form[5] * 0.12f * maximum_of(fractal3(scale(p, 1.0f / 1.2f), 2, tor->seed + 111u), 0.0f);
	}
	{
		float k = 0.15f * form[5];
		float h = clamp_float(0.5f + 0.5f * (talus - cliff) / k, 0.0f, 1.0f);

		return lerp(talus, cliff, h) - k * h * (1.0f - h);
	}
}

// A boulder of planes' body alone (no floor, no neck): its planes met
// smoothly, bulged, its lumps and knobs
static float slab_body(const tor_t *tor, vec_t p)
{
	float body = -1e9f;

	// (its planes met smoothly: its edges round by blend; each face a
	// little wavy, not sawn flat)
	for (int k = 0; k < tor->facet_count; k++)
	{
		float plane = p.x * tor->facets[k][0] + p.y * tor->facets[k][1] + p.z * tor->facets[k][2] - tor->facets[k][3];
		float h;

		// (bulged: a dome over the face, highest where the middle's
		// line out meets it; along the face only, never a hollow)
		if (tor->bulge > 0.0f)
		{
			vec_t normal = vec(tor->facets[k][0], tor->facets[k][1], tor->facets[k][2]);
			vec_t from = sub(p, vec(tor->bulge_middle[0], tor->bulge_middle[1], tor->bulge_middle[2]));
			vec_t along = sub(from, scale(normal, dot(from, normal)));
			float share = 0.4f + 0.6f * (float)(hash_cell(k, 3, 5, tor->seed + 61u) >> 8) / 16777216.0f;
			float t = dot(along, along) / (tor->bulge_reach * tor->bulge_reach);

			plane -= tor->bulge * share * maximum_of(1.0f - t, 0.0f);
		}
		h = clamp_float(0.5f + 0.5f * (plane - body) / tor->blend, 0.0f, 1.0f);

		body = k == 0 ? plane : lerp(body, plane, h) + tor->blend * h * (1.0f - h);
	}
	body += tor->lumps_large * fractal3(scale(p, 1.0f / 0.9f), 2, tor->seed + 51u);
	body += tor->lumps_middle * fractal3(scale(p, 1.0f / 0.3f), 2, tor->seed + 52u);
	// (knobs: out only, where a noise is over nothing (its square
	// there: no crease at their feet); between them the face as it was)
	if (tor->knobs > 0.0f)
	{
		float knob = maximum_of(fractal3(scale(p, 1.0f / 0.6f), 2, tor->seed + 57u), 0.0f) * 1.8f;

		body -= tor->knobs * minimum_of(knob * knob, 1.0f);
	}
	return body;
}

// A stone balanced on a boulder of planes: its own body again, moved,
// turned about upright, tipped about its x, scaled (its distance scaled
// back)
static float stacked_body(const tor_t *tor, const float *stack, vec_t p)
{
	vec_t from = scale(sub(p, vec(stack[0], stack[1], stack[2])), 1.0f / stack[4]);
	vec_t turned = vec(from.x * cosf(stack[3]) + from.z * sinf(stack[3]), from.y, -from.x * sinf(stack[3]) + from.z * cosf(stack[3]));
	float middle = tor->bulge_middle[1];
	vec_t tipped = vec(turned.x, middle + (turned.y - middle) * cosf(stack[5]) + turned.z * sinf(stack[5]),
		-(turned.y - middle) * sinf(stack[5]) + turned.z * cosf(stack[5]));

	return slab_body(tor, tipped) * stack[4];
}

static float tor_mass_distance(const tor_t *tor, vec_t p)
{
	if (tor->formation == 10)
	{
		return maximum_of(butte_distance(tor, p), tor->floor - p.y);
	}
	if (tor->formation == 8)
	{
		return maximum_of(arch_distance(tor, p), tor->floor - p.y);
	}
	if (tor->formation == 7)
	{
		return maximum_of(hoodoo_distance(tor, p), tor->floor - p.y);
	}
	// (a boulder of planes: inside all of them; its spalls dished out;
	// stones on it (balanced): each its own body moved, turned, scaled)
	if (tor->facet_count > 0)
	{
		float body = slab_body(tor, p);

		for (int k = 0; k < tor->stack_count; k++)
		{
			const float *stack = tor->stack[k];
			// (joined smoothly where they touch: a hard seam there pinched
			// the mesh, folded and non-manifold)
			float other = stacked_body(tor, stack, p);
			float k_join = 0.08f * tor->stack[k][4] + 0.05f;
			float h_join = clamp_float(0.5f + 0.5f * (other - body) / k_join, 0.0f, 1.0f);

			body = lerp(other, body, h_join) - k_join * h_join * (1.0f - h_join);
		}
		for (int k = 0; k < tor->spall_count; k++)
		{
			body = maximum_of(body, tor->spalls[k][3] - length_of(sub(p, vec(tor->spalls[k][0], tor->spalls[k][1], tor->spalls[k][2]))));
		}
		// (a mushroom rock: worn in near the ground, by sand on the wind and
		// wet soil, fading up; its neck)
		if (tor->undercut > 0.0f)
		{
			// (a neck: deepest a little up (a third of its height there),
			// its very foot flaring out again in its own debris)
			float up = (p.y - tor->floor - tor->undercut_height) / (0.6f * tor->undercut_height);

			body += tor->undercut * expf(-up * up) * (1.0f + 0.25f * fractal3(scale(p, 1.0f / 0.5f), 2, tor->seed + 98u));
		}
		return maximum_of(body, tor->floor - p.y);
	}
	float dx = p.x - tor->blob_center[0];
	float dy = p.y - tor->blob_center[1];
	float dz = p.z - tor->blob_center[2];
	float u = fabsf(dx * cosf(tor->blob_turn) + dz * sinf(tor->blob_turn)) / tor->blob_radii[0];
	float v = fabsf(dy) / tor->blob_radii[1];
	float w = fabsf(-dx * sinf(tor->blob_turn) + dz * cosf(tor->blob_turn)) / tor->blob_radii[2];
	float power = tor->blob_power;
	float smaller = minimum_of(minimum_of(tor->blob_radii[0], tor->blob_radii[1]), tor->blob_radii[2]);
	// (a squashed ball: flatter, its sides fuller than an ellipsoid's)
	float best = (powf(powf(u, power) + powf(v, power) + powf(w, power), 1.0f / power) - 1.0f) * smaller;

	// (pressed flat here and there: cut by planes, the cuts' edges
	// smooth; it stays convex, no hollow anywhere)
	for (int k = 0; k < tor->dent_count; k++)
	{
		float plane = p.x * tor->dents[k][0] + p.y * tor->dents[k][1] + p.z * tor->dents[k][2] - tor->dents[k][3];
		float h = clamp_float(0.5f + 0.5f * (best - plane) / tor->blend, 0.0f, 1.0f);

		best = lerp(plane, best, h) + tor->blend * h * (1.0f - h);
	}
	// (its cracks as the edges of pillows: each block between them (by
	// which side of each crack it is on) out or in by its own, its edges
	// round down into the cracks, a groove between two blocks; near its
	// surface only)
	if (tor->pillows && tor->crack_count > 0 && fabsf(best) < 1.0f)
	{
		float radius;
		float nearest = 1e9f;
		float out;
		float t;
		uint32_t sides = 0;

		for (int c = 0; c < tor->crack_count; c++)
		{
			float across;

			// (one with ends: only between them; elsewhere as if not there)
			if (!tor_crack_here(tor, &tor->cracks[c], p, 0.0f))
			{
				continue;
			}
			across = tor_crack_across(tor, &tor->cracks[c], p);
			if (across > 0.0f)
			{
				sides |= 1u << c;
			}
			nearest = minimum_of(nearest, fabsf(across));
		}
		// (each block its own: out or in, a little more often in; its
		// edges' rounding)
		out = lerp(-0.3f, 0.1f, (float)(hash_cell((int)sides, 7, 3, tor->seed + 81u) >> 8) / 16777216.0f);
		radius = lerp(0.06f, 0.15f, (float)(hash_cell((int)sides, 11, 5, tor->seed + 85u) >> 8) / 16777216.0f);
		t = clamp_float(nearest / radius, 0.0f, 1.0f);
		best += radius * (1.0f - t) * (1.0f - t) - out;
	}
	// (its top cut off, after the pillows: flat, tilted a little, wavy,
	// its edge round)
	if (tor->cap > 0.0f)
	{
		const float round = 0.2f;
		// (each column between the upright cracks cut off at its own
		// height: the cut a union of the columns, each its region (between
		// its upright cracks) and under its height, so the step between two
		// is a wall along the crack, not a jump)
		float base = tor->cap_tilt[0] * p.x + tor->cap_tilt[1] * p.z + 0.12f * fractal3(vec(p.x / 2.0f, 3.3f, p.z / 2.0f), 2, tor->seed + 83u);
		float plane = p.y - (tor->cap + base);

		if (tor->crack_count >= 2)
		{
			float first = tor_crack_across(tor, &tor->cracks[0], p);
			float second = tor_crack_across(tor, &tor->cracks[1], p);
			float parts[3];

			parts[0] = maximum_of(p.y - (tor->cap * tor->cap_columns[0] + base), first);
			parts[1] = maximum_of(p.y - (tor->cap * tor->cap_columns[1] + base), maximum_of(-first, second));
			parts[2] = maximum_of(p.y - (tor->cap * tor->cap_columns[3] + base), -second);
			plane = minimum_of(minimum_of(parts[0], parts[1]), parts[2]);
		}
		float h = clamp_float(0.5f + 0.5f * (best - plane) / round, 0.0f, 1.0f);

		best = lerp(plane, best, h) + round * h * (1.0f - h);
	}
	// (lumps: large, middle, small; everywhere: a jump in the distance is
	// a hole in its mesh)
	best += tor->lumps_large * fractal3(scale(p, 1.0f / 2.5f), 2, tor->seed + 51u);
	best += tor->lumps_middle * fractal3(scale(p, 1.0f / 0.6f), 2, tor->seed + 52u);
	best += tor->lumps_small * fractal3(scale(p, 1.0f / 0.15f), 2, tor->seed + 53u);
	return best;
}

// ---------------------------------------------------------------------------
// The tor's lump sculpted on its surface, as with a toothpick in
// plasticine: its crack drawn on it, the triangles near the crack split
// until small for the crack's width there, then pushed in by its profile

// The lump's surface's outward normal at a point (its distance's slope)
static vec_t tor_mass_normal(const tor_t *tor, vec_t p)
{
	const float step = 0.0005f;
	float here = tor_mass_distance(tor, p);

	return normalized(vec(tor_mass_distance(tor, vec(p.x + step, p.y, p.z)) - here, tor_mass_distance(tor, vec(p.x, p.y + step, p.z)) - here,
		tor_mass_distance(tor, vec(p.x, p.y, p.z + step)) - here));
}

// A point moved onto the lump's surface
static vec_t tor_onto_surface(const tor_t *tor, vec_t p)
{
	for (int k = 0; k < 3; k++)
	{
		p = sub(p, scale(tor_mass_normal(tor, p), tor_mass_distance(tor, p)));
	}
	return p;
}

// Where a point is along a crack's plane
static void tor_crack_along(const tor_crack_t *crack, vec_t p, float *u, float *v)
{
	*u = p.x * crack->tangents[0][0] + p.y * crack->tangents[0][1] + p.z * crack->tangents[0][2];
	*v = p.x * crack->tangents[1][0] + p.y * crack->tangents[1][1] + p.z * crack->tangents[1][2];
}

// A crack's half width at a point (its width changing slowly along it)
static float tor_crack_half(const tor_crack_t *crack, vec_t p)
{
	float u;
	float v;
	float wide;

	tor_crack_along(crack, p, &u, &v);
	wide = clamp_float(0.5f + 0.7f * fractal3(vec(u / crack->length, 0.37f, v / crack->length), 2, crack->seed + 71u), 0.0f, 1.0f);
	return maximum_of(lerp(crack->half_least, crack->half, wide), 0.0002f);
}

// How far across from a crack's middle a point is (under 0: on the other
// side); its middle going this way and that slowly along it, by a smooth
// noise over its plane (by where along it, not how far round: it meets
// itself again with no seam)
static float tor_crack_across(const tor_t *tor, const tor_crack_t *crack, vec_t p)
{
	float u;
	float v;
	float wander;

	// (a branch: its parent's middle, off it by a smooth hump along its
	// arc, none outside it: off it and back with no seam)
	if (crack->parent >= 0)
	{
		float angle = atan2f(p.z - tor->blob_center[2], p.x - tor->blob_center[0]);
		float into = remainderf(angle - crack->arc_start, 2.0f * PROP_PI);
		float hump = 0.0f;

		into = into < 0.0f ? into + 2.0f * PROP_PI : into;
		if (into < crack->arc_length)
		{
			hump = sinf(PROP_PI * into / crack->arc_length);
			hump *= hump;
		}
		return tor_crack_across(tor, &tor->cracks[crack->parent], p) - crack->branch_height * hump;
	}
	tor_crack_along(crack, p, &u, &v);
	wander = crack->rise * fractal3(vec(u / crack->length, 1.91f, v / crack->length), 2, crack->seed + 73u);
	return p.x * crack->normal[0] + p.y * crack->normal[1] + p.z * crack->normal[2] - crack->offset - wander;
}

// Whether a crack is at a point (on its side of the crack it stops at, by
// more than margin)
static bool tor_crack_here(const tor_t *tor, const tor_crack_t *crack, vec_t p, float margin)
{
	if (crack->stop >= 0 && tor_crack_across(tor, &tor->cracks[crack->stop], p) * crack->stop_side <= -margin)
	{
		return false;
	}
	if (crack->below >= 0 && tor_crack_across(tor, &tor->cracks[crack->below], p) <= -margin)
	{
		return false;
	}
	if (crack->above >= 0 && tor_crack_across(tor, &tor->cracks[crack->above], p) >= margin)
	{
		return false;
	}
	return (p.x - tor->blob_center[0]) * crack->facing[0] + (p.z - tor->blob_center[2]) * crack->facing[2] >= -margin;
}

// Its lips: round over this share of its half width
static float tor_crack_lip(float half)
{
	return half * 0.35f + 0.0002f;
}

// How far in the crack pushes a point of the surface so far across: as a
// ball ended cutter would cut, its walls straight in, its bottom round, its
// lips round a little
static float tor_crack_push(const tor_crack_t *crack, float across, float half)
{
	float lip = tor_crack_lip(half);
	float off = fabsf(across);
	float bottom;

	if (off >= half + lip)
	{
		return 0.0f;
	}
	bottom = crack->depth - half + sqrtf(maximum_of(half * half - minimum_of(off, half) * minimum_of(off, half), 0.0f));
	return bottom * (1.0f - smooth_step(half, half + lip, off));
}

typedef struct
{
	uint64_t *keys;                      // the edge's two vertices, the smaller first (0: empty)
	uint32_t *values;                    // the vertex at its middle
	size_t capacity;                     // a power of two
	size_t count;
} tor_edges_t;

static uint64_t tor_edge_key(uint32_t a, uint32_t b)
{
	uint32_t low = a < b ? a : b;
	uint32_t high = a < b ? b : a;

	return ((uint64_t)low << 32 | (uint64_t)high) + 1u;
}

static size_t tor_edge_slot(const tor_edges_t *edges, uint64_t key)
{
	size_t slot = (size_t)((key * 0x9E3779B97F4A7C15ull) >> 17) & (edges->capacity - 1);

	while (edges->keys[slot] != 0 && edges->keys[slot] != key)
	{
		slot = (slot + 1) & (edges->capacity - 1);
	}
	return slot;
}

// Its crack sculpted into its surface: the triangles near it split, pass
// by pass, each edge near enough in two while longer than a little of the
// crack's width there (its middle moved onto the surface); then every
// vertex pushed in along the surface's normal by the crack's profile
static bool tor_sculpt(const tor_t *tor, prop_mesh_t *mesh)
{
	const size_t most_triangles = 12000000;
	const float no_tangent[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	tor_edges_t edges;
	bool ok = true;

	if (tor == NULL || !tor->shape_only || tor->crack_count == 0 || tor->pillows)
	{
		return true;
	}
	memset(&edges, 0, sizeof(edges));
	for (int pass = 0; pass < 24 && ok; pass++)
	{
		size_t triangle_count = mesh->index_count / 3;
		size_t split_count = 0;
		uint32_t *indices;
		size_t made = 0;

		// (the edges to split this pass: each with its middle's vertex)
		edges.capacity = 1;
		while (edges.capacity < triangle_count * 4)
		{
			edges.capacity *= 2;
		}
		free(edges.keys);
		free(edges.values);
		edges.keys = calloc(edges.capacity, sizeof(uint64_t));
		edges.values = malloc(edges.capacity * sizeof(uint32_t));
		edges.count = 0;
		if (edges.keys == NULL || edges.values == NULL)
		{
			ok = false;
			break;
		}
		for (size_t t = 0; t < triangle_count && ok; t++)
		{
			for (int e = 0; e < 3 && ok; e++)
			{
				uint32_t a = mesh->indices[t * 3 + (size_t)e];
				uint32_t b = mesh->indices[t * 3 + (size_t)(e + 1) % 3];
				uint64_t key = tor_edge_key(a, b);
				size_t slot = tor_edge_slot(&edges, key);
				vec_t pa;
				vec_t pb;
				vec_t middle;
				float length;
				float half;
				float across_a;
				float across_b;
				float nearest;
				float target;

				bool wanted = false;

				if (edges.keys[slot] == key)
				{
					continue;
				}
				pa = vertex_position(mesh, a);
				pb = vertex_position(mesh, b);
				middle = scale(add(pa, pb), 0.5f);
				length = length_of(sub(pb, pa));
				// (split if any crack wants it: small across it, for its
				// profile; along it, a few of its widths do: it doesn't change
				// fast that way)
				for (int c = 0; c < tor->crack_count && !wanted; c++)
				{
					const tor_crack_t *crack = &tor->cracks[c];
					float step_across;
					float step_along;

					if (!tor_crack_here(tor, crack, pa, length) && !tor_crack_here(tor, crack, pb, length))
					{
						continue;
					}
					half = tor_crack_half(crack, middle);
					target = maximum_of(minimum_of(half * 0.5f, tor_crack_lip(half) * 0.7f), 0.0002f);
					across_a = tor_crack_across(tor, crack, pa);
					across_b = tor_crack_across(tor, crack, pb);
					nearest = across_a * across_b <= 0.0f ? 0.0f : minimum_of(fabsf(across_a), fabsf(across_b));
					step_across = fabsf(across_a - across_b);
					step_along = sqrtf(maximum_of(length * length - step_across * step_across, 0.0f));
					wanted = (step_across > target || step_along > maximum_of(half * 3.0f, 0.01f)) && nearest <= half + tor_crack_lip(half) + length * 0.5f;
				}
				if (!wanted)
				{
					continue;
				}
				if (triangle_count + split_count * 2 > most_triangles)
				{
					continue;
				}
				middle = tor_onto_surface(tor, middle);
				ok = mesh_vertex(mesh, middle, tor_mass_normal(tor, middle), 0.0f, 0.0f, no_tangent);
				edges.keys[slot] = key;
				edges.values[slot] = (uint32_t)(mesh->vertex_count - 1);
				edges.count++;
				split_count++;
			}
		}
		if (!ok || split_count == 0)
		{
			break;
		}
		// The triangles again, each split by its split edges (one: in two;
		// two: in three; three: in four)
		indices = malloc((triangle_count * 4 * 3) * sizeof(uint32_t));
		if (indices == NULL)
		{
			ok = false;
			break;
		}
		for (size_t t = 0; t < triangle_count; t++)
		{
			uint32_t corner[3] = { mesh->indices[t * 3], mesh->indices[t * 3 + 1], mesh->indices[t * 3 + 2] };
			int64_t middles[3];
			int split = 0;

			for (int e = 0; e < 3; e++)
			{
				uint64_t key = tor_edge_key(corner[e], corner[(e + 1) % 3]);
				size_t slot = tor_edge_slot(&edges, key);

				middles[e] = edges.keys[slot] == key ? (int64_t)edges.values[slot] : -1;
				split += middles[e] >= 0 ? 1 : 0;
			}
			if (split == 0)
			{
				indices[made++] = corner[0];
				indices[made++] = corner[1];
				indices[made++] = corner[2];
			}
			else if (split == 3)
			{
				uint32_t m0 = (uint32_t)middles[0];
				uint32_t m1 = (uint32_t)middles[1];
				uint32_t m2 = (uint32_t)middles[2];
				uint32_t four[12] = { corner[0], m0, m2, m0, corner[1], m1, m2, m1, corner[2], m0, m1, m2 };

				memcpy(indices + made, four, sizeof(four));
				made += 12;
			}
			else
			{
				// (turned so its first split edge is edge 0: corner 0 to 1)
				int first = middles[0] >= 0 ? 0 : (middles[1] >= 0 ? 1 : 2);
				uint32_t c0;
				uint32_t c1;
				uint32_t c2;
				uint32_t m0;

				if (split == 2 && middles[(first + 2) % 3] >= 0)
				{
					first = (first + 2) % 3;
				}
				c0 = corner[first];
				c1 = corner[(first + 1) % 3];
				c2 = corner[(first + 2) % 3];
				m0 = (uint32_t)middles[first];
				if (split == 1)
				{
					uint32_t two[6] = { c0, m0, c2, m0, c1, c2 };

					memcpy(indices + made, two, sizeof(two));
					made += 6;
				}
				else
				{
					// (edges 0 and 1 split: corner 1 cut off, the rest a quad
					// in two)
					uint32_t m1 = (uint32_t)middles[(first + 1) % 3];
					uint32_t three[9] = { m0, c1, m1, c0, m0, m1, c0, m1, c2 };

					memcpy(indices + made, three, sizeof(three));
					made += 9;
				}
			}
		}
		free(mesh->indices);
		mesh->indices = indices;
		mesh->index_count = made;
		mesh->index_capacity = triangle_count * 4 * 3;
		if (getenv("POTOP_PROP_TIMES") != NULL)
		{
			fprintf(stderr, "  sculpt pass %d: %zu edges split, %zu triangles\n", pass, split_count, made / 3);
		}
	}
	free(edges.keys);
	free(edges.values);
	// Pushed in by the crack
	for (size_t i = 0; i < mesh->vertex_count && ok; i++)
	{
		vec_t p = vertex_position(mesh, (uint32_t)i);
		float push = 0.0f;

		// (where two cross, the deeper)
		for (int c = 0; c < tor->crack_count; c++)
		{
			const tor_crack_t *crack = &tor->cracks[c];

			// (one that stops at another: up to that one's middle, where
			// that one is deepest: its end lost in it)
			if (tor_crack_here(tor, crack, p, 0.0f))
			{
				push = maximum_of(push, tor_crack_push(crack, tor_crack_across(tor, crack, p), tor_crack_half(crack, p)));
			}
		}

		if (push > 0.0f)
		{
			vec_t moved = sub(p, scale(tor_mass_normal(tor, p), push));

			mesh->vertices[i].position[0] = moved.x;
			mesh->vertices[i].position[1] = moved.y;
			mesh->vertices[i].position[2] = moved.z;
		}
	}
	return ok;
}


static float tor_distance(const tor_t *tor, vec_t p, float give_up)
{
	float across[2];
	float best;
	float box = 0.0f;
	float coordinates[3] = { p.x, p.y, p.z };
	float heights[TOR_MAX_SHEETS + 1];
	float lump;
	int sheet;

	// (off its bounds: that far at least)
	for (int k = 0; k < 3; k++)
	{
		float off = maximum_of(tor->low[k] - coordinates[k], coordinates[k] - tor->high[k]);

		if (off > 0.0f)
		{
			box += off * off;
		}
	}
	box = sqrtf(box);
	if (box > give_up)
	{
		return box;
	}
	if (tor->shape_only)
	{
		// (a boulder of planes: its own smooth surface, exact, wherever the
		// weathering took little; sampled off the voxels it showed their
		// cells as rings on its broad curved faces)
		if (tor->field.values != NULL && (tor->facet_count > 0 || tor->formation != 0))
		{
			return maximum_of(tor_mass_distance(tor, p), tor_field_distance(&tor->field, p));
		}
		return tor->field.values != NULL ? tor_field_distance(&tor->field, p) : tor_mass_distance(tor, p);
	}
	tor_upright(tor, p, across);
	tor_sheet_heights(tor, p.x, p.z, heights);
	lump = tor->lumps > 0.0f ? tor->lumps * fractal3(scale(p, 1.0f / tor->lump_length), 2, tor->seed + 9u) : 0.0f;
	sheet = 0;
	while (sheet + 2 < tor->sheet_planes && heights[sheet + 1] <= p.y)
	{
		sheet++;
	}
	// (the cells round it in its sheet, and in the sheets below and above
	// as long as one could be nearer (a sheet thin or none here: the next
	// one too); any other one is further than apart)
	best = tor->apart;
	for (int way = 0; way < 2; way++)
	{
		for (int y = way == 0 ? sheet : sheet + 1; y >= 0 && y <= tor->sheet_planes - 2; y += way == 0 ? -1 : 1)
		{
			int found[2];

			if ((way == 0 && p.y - heights[y + 1] > best) || (way == 1 && heights[y] - p.y > best))
			{
				break;
			}
			for (int s = 0; s < 2; s++)
			{
				found[s] = tor_find(tor->planes[y][s], tor->counts[y][s], across[s]);
			}
			for (int db = -1; db <= 1; db++)
			{
				for (int da = -1; da <= 1; da++)
				{
					int a = found[0] + da;
					int b = found[1] + db;

					if (a < 0 || b < 0 || a > tor->counts[y][0] - 2 || b > tor->counts[y][1] - 2 || !tor->kept[tor_cell(tor, y, a, b)])
					{
						continue;
					}
					best = minimum_of(best, tor_cell_distance(tor, p, across, heights[y], heights[y + 1], lump, y, a, b));
				}
			}
		}
	}
	if (tor->edge_noise > 0.0f && best < 0.3f)
	{
		best += tor->edge_noise * fractal3(scale(p, 1.0f / 0.35f), 2, tor->seed + 5u);
	}
	return box > 0.0f ? maximum_of(best, box) : best;
}

static void tor_bounds(const tor_t *tor, vec_t *low, vec_t *high)
{
	*low = vec(tor->low[0], tor->low[1], tor->low[2]);
	*high = vec(tor->high[0], tor->high[1], tor->high[2]);
}

// From where a point is across the two upright sets back to x, z
static void tor_place(const tor_t *tor, float a, float b, float *x, float *z)
{
	float determinant = tor->normals[0][0] * tor->normals[1][1] - tor->normals[0][1] * tor->normals[1][0];

	*x = (a * tor->normals[1][1] - b * tor->normals[0][1]) / determinant;
	*z = (b * tor->normals[0][0] - a * tor->normals[1][0]) / determinant;
}


// How much of a cell's area (a0..a1 by b0..b1, across the upright sets)
// kept cells of another sheet cover
static float tor_covered(const tor_t *tor, int sheet, float a0, float a1, float b0, float b1)
{
	int first_a = tor_find(tor->planes[sheet][0], tor->counts[sheet][0], a0);
	int last_a = tor_find(tor->planes[sheet][0], tor->counts[sheet][0], a1);
	int first_b = tor_find(tor->planes[sheet][1], tor->counts[sheet][1], b0);
	int last_b = tor_find(tor->planes[sheet][1], tor->counts[sheet][1], b1);
	float covered = 0.0f;

	for (int b = first_b; b <= last_b; b++)
	{
		for (int a = first_a; a <= last_a; a++)
		{
			float along_a;
			float along_b;

			if (!tor->kept[tor_cell(tor, sheet, a, b)])
			{
				continue;
			}
			along_a = minimum_of(a1, tor->planes[sheet][0][a + 1]) - maximum_of(a0, tor->planes[sheet][0][a]);
			along_b = minimum_of(b1, tor->planes[sheet][1][b + 1]) - maximum_of(b0, tor->planes[sheet][1][b]);
			if (along_a > 0.0f && along_b > 0.0f)
			{
				covered += along_a * along_b;
			}
		}
	}
	return covered / maximum_of((a1 - a0) * (b1 - b0), 1e-6f);
}

// A sheet's upright joints of one set: the ones of the sheet below that
// go on up through it (continuity: how many), others between them, about
// spacing apart (0.55 to 1.45 of it); none nearer one below than a step
// and a half unless on it (two faces a hair apart up a wall: teeth); every
// one on a whole step (min_step: faces flush or a step apart)
static int tor_sheet_joints(float *planes, const float *below, int below_count, float reach, float spacing, float continuity,
	float min_step, random_t *random)
{
	float going_on[TOR_MAX_PLANES];
	int going = 0;
	int count = 0;
	int next = 0;
	float at = -reach - spacing * random_unit(random);

	for (int k = 0; k < below_count; k++)
	{
		if (random_unit(random) < continuity)
		{
			going_on[going++] = below[k];
		}
	}
	at = roundf(at / min_step) * min_step;
	planes[count++] = at;
	while (at <= reach && count < TOR_MAX_PLANES)
	{
		float candidate = at + spacing * random_between(random, 0.55f, 1.45f);

		// (a joint going on up, if it isn't too near this one)
		while (next < going && going_on[next] < at + spacing * 0.45f)
		{
			next++;
		}
		if (next < going && going_on[next] <= candidate + spacing * 0.3f)
		{
			at = going_on[next++];
		}
		else
		{
			at = roundf(candidate / min_step) * min_step;
			for (int k = 0; k < below_count; k++)
			{
				if (fabsf(at - below[k]) < min_step * 1.5f)
				{
					at = below[k];
				}
			}
		}
		planes[count++] = at;
	}
	return count;
}

// A stack's shape, for which blocks stand: an ellipse round its middle,
// lumpy (waves round it)
typedef struct
{
	float center[2];
	float half_x;
	float half_z;
	float turn;
	float height;
	float amplitudes[3];
	float phases[3];
} tor_core_t;

// How far out a point is in a stack's shape (under 1: in it)
static float tor_core_reach(const tor_core_t *core, float x, float z)
{
	float dx = x - core->center[0];
	float dz = z - core->center[1];
	float u = dx * cosf(core->turn) + dz * sinf(core->turn);
	float v = -dx * sinf(core->turn) + dz * cosf(core->turn);
	float angle = atan2f(v, u);
	float wave = 1.0f;

	for (int k = 0; k < 3; k++)
	{
		wave += core->amplitudes[k] * cosf((float)(k + 2) * angle + core->phases[k]);
	}
	return sqrtf((u * u) / (core->half_x * core->half_x) + (v * v) / (core->half_z * core->half_z)) / maximum_of(wave, 0.3f);
}

// How high the rock stands over a point: full height in the middle of a
// stack's shape (out to shrink of it), lower out to its edge, higher or
// lower here and there (irregular, smoothly: no column on its own); the
// tallest stack's says; under 0: none
static float tor_stands(const tor_core_t *cores, int stacks, float x, float z, float shrink, float irregular, float spacing, uint32_t seed)
{
	float best = -1.0f;
	float lumps = irregular * 0.6f * fractal3(vec(x / (spacing * 2.0f), 0.37f, z / (spacing * 2.0f)), 2, seed + 21u);

	for (int k = 0; k < stacks; k++)
	{
		float out = tor_core_reach(&cores[k], x, z);
		// (a little at least, anywhere in it: no holes at its foot)
		float rise = clamp_float((1.0f - out) / maximum_of(1.0f - shrink, 0.05f) + lumps, 0.15f, 1.0f);

		if (out < 1.0f)
		{
			best = maximum_of(best, cores[k].height * rise);
		}
	}
	return best;
}

// The hill the tor was once deep under (by geology): domed over it,
// tilted a little, lumpy; the sheeting runs along under it, and water
// came in from it
typedef struct
{
	float top;                           // over the tor's middle
	float overburden;                    // how far over the tor's top
	float dome;                          // 0: flat .. 1: falling off by all of the overburden out past its edge
	float half_x;
	float half_z;
	float tilt[2];
	float lump_length;
	uint32_t seed;
} tor_hill_t;

static float tor_hill(const tor_hill_t *hill, float x, float z)
{
	float r2 = ((x * x) / (hill->half_x * hill->half_x) + (z * z) / (hill->half_z * hill->half_z)) / 2.25f;

	return hill->top - hill->overburden * hill->dome * r2 + hill->tilt[0] * x + hill->tilt[1] * z
		+ hill->overburden * 0.12f * noise3(vec(x / hill->lump_length, 0.71f, z / hill->lump_length), hill->seed);
}

// How rotten a block is (1 or more: gone to sand, washed away), by the
// time the rock round it was: water came in from the hill along the
// joints, less of it the deeper; it rots a block the more of the block's
// sides it gets at (a small block, a thin one: more of them for its size),
// the closer the joints are where it is (far apart in the stacks' shapes,
// close outside them; shrink: from where, between halfway out and the
// edge, closer), the softer the
// rock is (a little each block its own). So much water that a block like
// those in the stacks' middles rots down to the tor's top, and one where
// the joints are close twice over down at the ground
static float tor_rotted(const tor_hill_t *hill, const tor_core_t *cores, int stacks, float x, float z, float middle_y, float thickness,
	float width_a, float width_b, float spacing, float sheet, float height, float shrink, float irregular, float chance)
{
	const float close = 5.0f;
	float depth_length = height / logf(close * 0.5f);
	float out = 1e9f;
	float joints;
	float sides;
	float soft = lerp(1.0f - 0.25f * irregular, 1.0f + 0.25f * irregular, chance);

	for (int k = 0; k < stacks; k++)
	{
		out = minimum_of(out, tor_core_reach(&cores[k], x, z) / 1.15f);
	}
	joints = 1.0f + (close - 1.0f) * smooth_step(0.5f + 0.5f * shrink, 1.0f, out);
	joints *= 1.0f + irregular * 0.5f * fractal3(vec(x / (spacing * 2.0f), 1.93f, z / (spacing * 2.0f)), 2, hill->seed + 7u);
	sides = (spacing / maximum_of(width_a, 0.01f) + spacing / maximum_of(width_b, 0.01f) + sheet / maximum_of(thickness, 0.01f)) / 3.0f;
	return expf((hill->overburden - (tor_hill(hill, x, z) - middle_y)) / depth_length) * joints * sides * soft;
}

// ---------------------------------------------------------------------------
// The tor's lump weathered on voxels, as rock weathers round (spheroidal
// weathering, after Beardall et al. 2007, "Goblins by Spheroidal
// Weathering"): every voxel of rock in the open wears away by how much air
// it sees about it (a corner more than a face: edges go round) over how
// hard it is (its sheet's own, a little each place its own; weak along the
// joints); then its distance, smoothed, for the meshing

// A voxel's index
static size_t tor_voxel(const tor_field_t *field, int x, int y, int z)
{
	return (size_t)x + (size_t)field->counts[0] * ((size_t)y + (size_t)field->counts[1] * (size_t)z);
}

// The field's distance at a point (trilinear; off it, far)
static float tor_field_distance(const tor_field_t *field, vec_t p)
{
	float g[3] = { (p.x - field->origin[0]) / field->step, (p.y - field->origin[1]) / field->step, (p.z - field->origin[2]) / field->step };
	int i[3];
	float f[3];
	float off = 0.0f;
	float c[8];

	for (int k = 0; k < 3; k++)
	{
		float clamped = clamp_float(g[k], 0.0f, (float)(field->counts[k] - 1) - 0.001f);

		off += (g[k] - clamped) * (g[k] - clamped);
		i[k] = (int)clamped;
		f[k] = clamped - (float)i[k];
	}
	for (int k = 0; k < 8; k++)
	{
		c[k] = field->values[tor_voxel(field, i[0] + (k & 1), i[1] + ((k >> 1) & 1), i[2] + ((k >> 2) & 1))];
	}
	return lerp(lerp(lerp(c[0], c[1], f[0]), lerp(c[2], c[3], f[0]), f[1]), lerp(lerp(c[4], c[5], f[0]), lerp(c[6], c[7], f[0]), f[1]), f[2])
		+ sqrtf(off) * field->step;
}

// A pile of blocks, for weathering: lying sheets one on another (each its
// own thickness), each sheet cut into blocks by upright joints along two
// ways (each sheet's shifted its own, so the joints of two sheets don't
// meet); the joints a little wavy
typedef struct tor_blocks
{
	int sheet_count;
	float sheets[33];          // the sheets' bounds, low to high
	float shifts[32][2];       // each sheet's upright joints shifted along each way
	int cut_count[2];
	float cuts[2][40];         // the upright joints along each way, low to high
	float turn;
	uint32_t seed;
} tor_blocks_t;

// The nearest of sorted bounds to a value: its index (of the span the value
// is in) and how far to its nearer bound
static int tor_blocks_span(const float *bounds, int count, float value, float *apart)
{
	int span = 0;

	while (span + 2 < count && value > bounds[span + 1])
	{
		span++;
	}
	*apart = minimum_of(fabsf(value - bounds[span]), fabsf(bounds[span + 1] - value));
	return span;
}

// Which block a point is in (its id), how far it is to its nearest joint
// and the block's middle
static uint32_t tor_blocks_at(const tor_blocks_t *blocks, vec_t p, float *apart, vec_t *middle)
{
	float wave_y = 0.25f * fractal3(scale(p, 1.0f / 2.5f), 2, blocks->seed + 3u);
	float wave_u = 0.30f * fractal3(scale(p, 1.0f / 2.5f), 2, blocks->seed + 5u);
	float wave_v = 0.30f * fractal3(scale(p, 1.0f / 2.5f), 2, blocks->seed + 7u);
	float u = p.x * cosf(blocks->turn) + p.z * sinf(blocks->turn);
	float v = -p.x * sinf(blocks->turn) + p.z * cosf(blocks->turn);
	float apart_y;
	float apart_u;
	float apart_v;
	int sheet = tor_blocks_span(blocks->sheets, blocks->sheet_count + 1, p.y + wave_y, &apart_y);
	int along_u = tor_blocks_span(blocks->cuts[0], blocks->cut_count[0], u + blocks->shifts[sheet][0] + wave_u, &apart_u);
	int along_v = tor_blocks_span(blocks->cuts[1], blocks->cut_count[1], v + blocks->shifts[sheet][1] + wave_v, &apart_v);

	float middle_u = 0.5f * (blocks->cuts[0][along_u] + blocks->cuts[0][along_u + 1]) - blocks->shifts[sheet][0];
	float middle_v = 0.5f * (blocks->cuts[1][along_v] + blocks->cuts[1][along_v + 1]) - blocks->shifts[sheet][1];

	*apart = minimum_of(minimum_of(apart_y, apart_u), apart_v);
	*middle = vec(middle_u * cosf(blocks->turn) - middle_v * sinf(blocks->turn), 0.5f * (blocks->sheets[sheet] + blocks->sheets[sheet + 1]),
		middle_u * sinf(blocks->turn) + middle_v * cosf(blocks->turn));
	return (uint32_t)sheet * 4096u + (uint32_t)along_u * 64u + (uint32_t)along_v;
}

// Blocks loose after weathering (not held by the ground through others)
// dropped straight down until they rest on something, lowest first; crumbs
// (too small) gone
static bool tor_settle(tor_field_t *field, unsigned char *solid, int ground)
{
	size_t count = (size_t)field->counts[0] * (size_t)field->counts[1] * (size_t)field->counts[2];
	size_t layer = (size_t)field->counts[0];
	size_t sheet = (size_t)field->counts[0] * (size_t)field->counts[1];
	int32_t *labels = malloc(count * sizeof(int32_t));
	uint32_t *stack = malloc(count * sizeof(uint32_t));
	uint32_t *members = malloc(count * sizeof(uint32_t));
	int part_count = 0;
	int part_capacity = 256;
	int *part_low = malloc((size_t)part_capacity * sizeof(int));
	size_t *part_size = malloc((size_t)part_capacity * sizeof(size_t));
	size_t *part_first = NULL;
	int *order = NULL;
	bool ok = labels != NULL && stack != NULL && members != NULL && part_low != NULL && part_size != NULL;

	// (the parts: voxels of rock joined face to face)
	for (size_t at = 0; at < count && ok; at++)
	{
		labels[at] = -1;
	}
	for (size_t start = 0; start < count && ok; start++)
	{
		size_t top = 0;

		if (!solid[start] || labels[start] >= 0)
		{
			continue;
		}
		if (part_count == part_capacity)
		{
			int *more_low;
			size_t *more_size;

			part_capacity *= 2;
			more_low = realloc(part_low, (size_t)part_capacity * sizeof(int));
			if (more_low != NULL)
			{
				part_low = more_low;
			}
			more_size = realloc(part_size, (size_t)part_capacity * sizeof(size_t));
			if (more_size != NULL)
			{
				part_size = more_size;
			}
			if (more_low == NULL || more_size == NULL)
			{
				ok = false;
				break;
			}
		}
		part_low[part_count] = field->counts[1];
		part_size[part_count] = 0;
		labels[start] = part_count;
		stack[top++] = (uint32_t)start;
		while (top > 0)
		{
			size_t at = stack[--top];
			int x = (int)(at % layer);
			int y = (int)((at / layer) % (size_t)field->counts[1]);
			int z = (int)(at / sheet);
			int ns[6][3] = { { x - 1, y, z }, { x + 1, y, z }, { x, y - 1, z }, { x, y + 1, z }, { x, y, z - 1 }, { x, y, z + 1 } };

			part_size[part_count]++;
			part_low[part_count] = y < part_low[part_count] ? y : part_low[part_count];
			for (int n = 0; n < 6; n++)
			{
				size_t next;

				if (ns[n][0] < 0 || ns[n][1] < 0 || ns[n][2] < 0 || ns[n][0] >= field->counts[0] || ns[n][1] >= field->counts[1] || ns[n][2] >= field->counts[2])
				{
					continue;
				}
				next = tor_voxel(field, ns[n][0], ns[n][1], ns[n][2]);
				if (solid[next] && labels[next] < 0)
				{
					labels[next] = part_count;
					stack[top++] = (uint32_t)next;
				}
			}
		}
		part_count++;
	}
	if (ok)
	{
		part_first = calloc((size_t)part_count + 1, sizeof(size_t));
		order = malloc((size_t)(part_count > 0 ? part_count : 1) * sizeof(int));
		ok = part_first != NULL && order != NULL;
	}
	if (ok)
	{
		// (each part's voxels together, by a count sort)
		for (int k = 0; k < part_count; k++)
		{
			part_first[k + 1] = part_first[k] + part_size[k];
		}
		for (int k = 0; k < part_count; k++)
		{
			part_size[k] = 0;
		}
		for (size_t at = 0; at < count; at++)
		{
			if (labels[at] >= 0)
			{
				members[part_first[labels[at]] + part_size[labels[at]]++] = (uint32_t)at;
			}
		}
		// (lowest first: a simple insertion sort, the parts few)
		for (int k = 0; k < part_count; k++)
		{
			int i = k;

			order[k] = k;
			while (i > 0 && part_low[order[i - 1]] > part_low[k])
			{
				order[i] = order[i - 1];
				i--;
			}
			order[i] = k;
		}
		for (int o = 0; o < part_count; o++)
		{
			int part = order[o];
			int drop = field->counts[1];

			if (part_low[part] <= ground)
			{
				continue;
			}
			// (crumbs: gone)
			if (part_size[part] < 300)
			{
				for (size_t m = part_first[part]; m < part_first[part + 1]; m++)
				{
					solid[members[m]] = 0;
					labels[members[m]] = -1;
				}
				continue;
			}
			// (how far it can fall: the least free run under any of its
			// voxels, down to rock not its own or the ground)
			for (size_t m = part_first[part]; m < part_first[part + 1] && drop > 0; m++)
			{
				size_t at = members[m];
				int y = (int)((at / layer) % (size_t)field->counts[1]);
				int run = 0;

				while (y - run - 1 > ground && run < drop)
				{
					size_t below = at - (size_t)(run + 1) * layer;

					if (solid[below] && labels[below] != part)
					{
						break;
					}
					run++;
				}
				drop = run < drop ? run : drop;
			}
			if (drop <= 0)
			{
				continue;
			}
			for (size_t m = part_first[part]; m < part_first[part + 1]; m++)
			{
				solid[members[m]] = 0;
				labels[members[m]] = -1;
			}
			for (size_t m = part_first[part]; m < part_first[part + 1]; m++)
			{
				members[m] -= (uint32_t)((size_t)drop * layer);
				solid[members[m]] = 1;
				labels[members[m]] = part;
			}
		}
	}
	free(labels);
	free(stack);
	free(members);
	free(part_low);
	free(part_size);
	free(part_first);
	free(order);
	return ok;
}

// Weathered: the lump (as it is, its cracks not in it) on voxels, worn away
// step by step; the field its smoothed distance
static bool tor_weather(tor_t *tor, int across_count, bool in_blocks, bool curvature_only, int steps)
{
	// (no steps: no voxels at all, its own exact surface only; the voxels'
	// distance alone showed their steps as streaks on slanted faces)
	if (steps <= 0 && !in_blocks)
	{
		tor->field.values = NULL;
		return true;
	}
	const int radius = 3;                // the air it sees: within so many voxels
	const float wear = 0.22f;            // a step's, of a voxel's life, by air over hardness
	const float joint_weakness = 0.4f;   // along a joint, this hard
	tor_field_t *field = &tor->field;
	int offsets[200][3];
	int offset_count = 0;
	size_t count;
	unsigned char *solid;
	float *life;
	float *hard;
	uint32_t *surface;
	bool pillows = tor->pillows;
	float cap = tor->cap;
	bool ok = true;
	tor_blocks_t blocks;

	// The voxels: over its bounds, across_count along its longest side
	field->step = maximum_of(maximum_of(tor->high[0] - tor->low[0], tor->high[2] - tor->low[2]), tor->high[1] - tor->low[1]) / (float)across_count;
	for (int k = 0; k < 3; k++)
	{
		field->origin[k] = tor->low[k];
		field->counts[k] = (int)ceilf((tor->high[k] - tor->low[k]) / field->step) + 1;
	}
	count = (size_t)field->counts[0] * (size_t)field->counts[1] * (size_t)field->counts[2];
	solid = calloc(count, 1);
	life = malloc(count * sizeof(float));
	hard = malloc(count * sizeof(float));
	surface = malloc(count * sizeof(uint32_t));
	field->values = malloc(count * sizeof(float));
	if (solid == NULL || life == NULL || hard == NULL || surface == NULL || field->values == NULL)
	{
		free(solid);
		free(life);
		free(hard);
		free(surface);
		free(field->values);
		field->values = NULL;
		return false;
	}
	for (int z = -radius; z <= radius; z++)
	{
		for (int y = -radius; y <= radius; y++)
		{
			for (int x = -radius; x <= radius; x++)
			{
				if ((x != 0 || y != 0 || z != 0) && x * x + y * y + z * z <= radius * radius && offset_count < 200)
				{
					offsets[offset_count][0] = x;
					offsets[offset_count][1] = y;
					offsets[offset_count][2] = z;
					offset_count++;
				}
			}
		}
	}
	// (in blocks: the sheets, the upright joints, each sheet's shift)
	memset(&blocks, 0, sizeof(blocks));
	if (in_blocks)
	{
		random_t random;
		float reach = maximum_of(maximum_of(fabsf(tor->low[0]), tor->high[0]), maximum_of(fabsf(tor->low[2]), tor->high[2])) * 1.5f;

		random_seed(&random, tor->seed * 4099u + 17u);
		blocks.seed = tor->seed + 211u;
		blocks.turn = tor->blob_turn + random_between(&random, -0.15f, 0.15f);
		blocks.sheets[0] = tor->low[1] - 1.0f;
		blocks.sheets[1] = -0.3f;
		blocks.sheet_count = 1;
		while (blocks.sheet_count < 32 && blocks.sheets[blocks.sheet_count] < tor->high[1])
		{
			blocks.sheets[blocks.sheet_count + 1] = blocks.sheets[blocks.sheet_count] + random_between(&random, 0.9f, 1.9f);
			blocks.sheet_count++;
		}
		for (int k = 0; k < blocks.sheet_count; k++)
		{
			blocks.shifts[k][0] = random_between(&random, 0.0f, 2.0f);
			blocks.shifts[k][1] = random_between(&random, 0.0f, 2.0f);
		}
		for (int way = 0; way < 2; way++)
		{
			blocks.cuts[way][0] = -reach;
			blocks.cut_count[way] = 1;
			while (blocks.cut_count[way] < 40 && blocks.cuts[way][blocks.cut_count[way] - 1] < reach + 2.0f)
			{
				blocks.cuts[way][blocks.cut_count[way]] = blocks.cuts[way][blocks.cut_count[way] - 1] + random_between(&random, 1.2f, 2.7f);
				blocks.cut_count[way]++;
			}
		}
	}
	// The rock to start with: the lump, its top cut, no pillows; each voxel's
	// hardness: its sheet's (by which side of each lying crack), a little
	// each place its own, weak along any crack
	tor->pillows = false;
	for (int z = 0; z < field->counts[2]; z++)
	{
		for (int y = 0; y < field->counts[1]; y++)
		{
			for (int x = 0; x < field->counts[0]; x++)
			{
				size_t at = tor_voxel(field, x, y, z);
				vec_t p = vec(field->origin[0] + (float)x * field->step, field->origin[1] + (float)y * field->step, field->origin[2] + (float)z * field->step);
				uint32_t sides = 0;
				float nearest = 1e9f;
				float h;

				if (!in_blocks && tor_mass_distance(tor, p) >= 0.0f)
				{
					continue;
				}
				// (in blocks: whole blocks, each kept if its middle is in the
				// lump, some (above the ground) gone; its joints open, a few
				// voxels wide; each block its own hardness)
				if (in_blocks)
				{
					float apart;
					vec_t middle;
					uint32_t block = tor_blocks_at(&blocks, p, &apart, &middle);

					// (none under the ground: it lies on soil)
					if (p.y < -0.3f || apart < field->step * 1.2f || tor_mass_distance(tor, middle) >= 0.0f
						|| (hash_cell((int)block, 29, 31, tor->seed + 101u) >> 8) < (uint32_t)(0.2f * 16777216.0f))
					{
						continue;
					}
					solid[at] = 1;
					life[at] = 1.0f;
					h = lerp(0.55f, 1.5f, (float)(hash_cell((int)block, 19, 23, tor->seed + 97u) >> 8) / 16777216.0f);
					h *= 1.0f + 0.25f * fractal3(scale(p, 1.0f / 0.8f), 2, tor->seed + 93u);
					hard[at] = maximum_of(h, 0.05f);
					continue;
				}
				solid[at] = 1;
				life[at] = 1.0f;
				for (int c = 0; c < tor->crack_count; c++)
				{
					float across;

					if (!tor_crack_here(tor, &tor->cracks[c], p, 0.0f))
					{
						continue;
					}
					across = tor_crack_across(tor, &tor->cracks[c], p);
					sides |= across > 0.0f ? 1u << c : 0u;
					nearest = minimum_of(nearest, fabsf(across));
				}
				h = lerp(0.7f, 1.4f, (float)(hash_cell((int)sides, 13, 7, tor->seed + 91u) >> 8) / 16777216.0f);
				h *= 1.0f + 0.35f * fractal3(scale(p, 1.0f / 0.8f), 2, tor->seed + 93u);
				// (a boulder of planes: softer spots here and there, small,
				// for pits; granite crumbling grain by grain)
				if (tor->facet_count > 0 || tor->formation != 0)
				{
					h = 1.0f + 0.35f * fractal3(scale(p, 1.0f / 0.5f), 2, tor->seed + 95u) + 0.25f * fractal3(scale(p, 1.0f / 0.15f), 2, tor->seed + 97u);
				}
				if (nearest < field->step * 1.5f)
				{
					h *= joint_weakness;
				}
				hard[at] = maximum_of(h, 0.05f);
			}
		}
	}
	tor->pillows = pillows;
	(void)cap;
	// Weathered, step by step: each voxel of rock in the open (air by it)
	// loses life by the air it sees over its hardness; gone at none (the
	// ground under 0 never: rock to all about it)
	for (int step = 0; step < steps && ok; step++)
	{
		size_t surface_count = 0;
		// (the ground where it will stand: its mesh is moved so its lowest,
		// 0.3 under its foot, is in the ground by sink)
		int ground = (int)floorf((-0.3f - field->origin[1]) / field->step);

		for (int z = 1; z + 1 < field->counts[2]; z++)
		{
			for (int y = 1; y + 1 < field->counts[1]; y++)
			{
				for (int x = 1; x + 1 < field->counts[0]; x++)
				{
					size_t at = tor_voxel(field, x, y, z);

					// (under the ground: soil all about it, it sees no air)
					if (!solid[at] || y < ground)
					{
						continue;
					}
					if (!solid[at - 1] || !solid[at + 1] || !solid[tor_voxel(field, x, y - 1, z)] || !solid[tor_voxel(field, x, y + 1, z)]
						|| !solid[tor_voxel(field, x, y, z - 1)] || !solid[tor_voxel(field, x, y, z + 1)])
					{
						surface[surface_count++] = (uint32_t)at;
					}
				}
			}
		}
		for (size_t s = 0; s < surface_count; s++)
		{
			size_t at = surface[s];
			int x = (int)(at % (size_t)field->counts[0]);
			int y = (int)((at / (size_t)field->counts[0]) % (size_t)field->counts[1]);
			int z = (int)(at / ((size_t)field->counts[0] * (size_t)field->counts[1]));
			int air = 0;

			for (int o = 0; o < offset_count; o++)
			{
				int nx = x + offsets[o][0];
				int ny = y + offsets[o][1];
				int nz = z + offsets[o][2];

				if (ny < ground)
				{
					continue;
				}
				if (nx < 0 || ny < 0 || nz < 0 || nx >= field->counts[0] || ny >= field->counts[1] || nz >= field->counts[2]
					|| !solid[tor_voxel(field, nx, ny, nz)])
				{
					air++;
				}
			}
			// (in blocks: only what sees more air than a flat face wears,
			// corners most: they go round, its faces stay; as a flow by its
			// curvature)
			if (curvature_only)
			{
				life[at] -= wear * maximum_of((float)air / (float)offset_count - 0.5f, 0.0f) * 2.0f / hard[at];
			}
			else
			{
				life[at] -= wear * (float)air / (float)offset_count / hard[at];
			}
		}
		for (size_t s = 0; s < surface_count; s++)
		{
			if (life[surface[s]] <= 0.0f)
			{
				solid[surface[s]] = 0;
			}
		}
	}
	// (in blocks: the loose ones fallen till they rest)
	if (in_blocks && ok)
	{
		ok = tor_settle(field, solid, (int)floorf((-0.3f - field->origin[1]) / field->step));
	}
	// (under the ground: the rock as it is at the ground, straight down; not
	// the lump's foot as it was, wider than what weathering left)
	{
		int ground = (int)floorf((-0.3f - field->origin[1]) / field->step);

		if (ground >= 0 && ground < field->counts[1])
		{
			for (int z = 0; z < field->counts[2]; z++)
			{
				// (its lowest row empty: its mesh closed under it, no hole
				// at the grid's edge)
				for (int y = 0; y < ground; y++)
				{
					for (int x = 0; x < field->counts[0]; x++)
					{
						solid[tor_voxel(field, x, y, z)] = y == 0 ? 0 : solid[tor_voxel(field, x, ground, z)];
					}
				}
			}
		}
	}
	// Its distance: from each voxel to the nearest of the other kind (a
	// chamfer sweep, in voxels), signed, then smoothed twice over three
	{
		float *distance = field->values;
		float *spare = hard;
		const float big = 1e6f;

		for (size_t at = 0; at < count; at++)
		{
			distance[at] = big;
		}
		// (the boundary: voxels with a neighbor of the other kind, half a
		// voxel off)
		for (int z = 0; z < field->counts[2]; z++)
		{
			for (int y = 0; y < field->counts[1]; y++)
			{
				for (int x = 0; x < field->counts[0]; x++)
				{
					size_t at = tor_voxel(field, x, y, z);
					int ns[6][3] = { { x - 1, y, z }, { x + 1, y, z }, { x, y - 1, z }, { x, y + 1, z }, { x, y, z - 1 }, { x, y, z + 1 } };

					for (int n = 0; n < 6; n++)
					{
						if (ns[n][0] < 0 || ns[n][1] < 0 || ns[n][2] < 0 || ns[n][0] >= field->counts[0] || ns[n][1] >= field->counts[1]
							|| ns[n][2] >= field->counts[2])
						{
							continue;
						}
						if (solid[tor_voxel(field, ns[n][0], ns[n][1], ns[n][2])] != solid[at])
						{
							distance[at] = 0.5f;
						}
					}
				}
			}
		}
		// (two sweeps, forward and back, of the 26 neighbors' chamfer)
		for (int pass = 0; pass < 2; pass++)
		{
			int dir = pass == 0 ? 1 : -1;
			int zs = pass == 0 ? 0 : field->counts[2] - 1;
			int ys = pass == 0 ? 0 : field->counts[1] - 1;
			int xs = pass == 0 ? 0 : field->counts[0] - 1;

			for (int z = zs; z >= 0 && z < field->counts[2]; z += dir)
			{
				for (int y = ys; y >= 0 && y < field->counts[1]; y += dir)
				{
					for (int x = xs; x >= 0 && x < field->counts[0]; x += dir)
					{
						size_t at = tor_voxel(field, x, y, z);
						float best = distance[at];

						for (int dz = -1; dz <= 0; dz++)
						{
							for (int dy = -1; dy <= 1; dy++)
							{
								for (int dx = -1; dx <= 1; dx++)
								{
									int nx = x + dx * dir;
									int ny = y + dy * dir;
									int nz = z + dz * dir;

									if ((dz == 0 && (dy > 0 || (dy == 0 && dx >= 0))) || nx < 0 || ny < 0 || nz < 0 || nx >= field->counts[0]
										|| ny >= field->counts[1] || nz >= field->counts[2])
									{
										continue;
									}
									best = minimum_of(best, distance[tor_voxel(field, nx, ny, nz)] + sqrtf((float)(dx * dx + dy * dy + dz * dz)));
								}
							}
						}
						distance[at] = best;
					}
				}
			}
		}
		for (size_t at = 0; at < count; at++)
		{
			distance[at] = (solid[at] ? -distance[at] : distance[at]) * field->step;
		}
		// (smoothed: a voxel's grid's steps rounded off)
		for (int round = 0; round < 2; round++)
		{
			for (int axis = 0; axis < 3; axis++)
			{
				for (int z = 0; z < field->counts[2]; z++)
				{
					for (int y = 0; y < field->counts[1]; y++)
					{
						for (int x = 0; x < field->counts[0]; x++)
						{
							int c[3] = { x, y, z };
							int lo[3] = { x, y, z };
							int hi[3] = { x, y, z };

							lo[axis] = c[axis] > 0 ? c[axis] - 1 : c[axis];
							hi[axis] = c[axis] + 1 < field->counts[axis] ? c[axis] + 1 : c[axis];
							spare[tor_voxel(field, x, y, z)] = (distance[tor_voxel(field, lo[0], lo[1], lo[2])] + 2.0f * distance[tor_voxel(field, x, y, z)]
								+ distance[tor_voxel(field, hi[0], hi[1], hi[2])]) * 0.25f;
						}
					}
				}
				memcpy(distance, spare, count * sizeof(float));
			}
		}
		// (a boulder of planes: the voxels' surface pulled in by most of a
		// voxel; its own exact surface (tor_distance) wins where weathering
		// took little, these where it took more)
		if (tor->facet_count > 0 || tor->formation != 0)
		{
			for (size_t at = 0; at < count; at++)
			{
				distance[at] -= 0.8f * field->step;
			}
		}
	}
	free(solid);
	free(life);
	free(hard);
	free(surface);
	return ok;
}

// Only its shape, no joints: a lump, as a ball of plasticine squashed a
// little (its size: length, height, width; its foot in the ground) and
// pressed flat here and there (irregular: how many, how far); convex, no
// hollow anywhere (the joints cut it next);
// lumpy on three scales (large: face_lumps; middle and small: grain)
// A boulder split along joints, lying on the ground: a slab (its three
// sides length, width, height; disc-like, its height under two thirds of
// its width): its faces the joints' planes, two great ones (top and bottom,
// a little off parallel: a wedge), its outline 5 to 8 sides, not quite
// upright; a corner or two broken off; flakes gone here and there (spalls);
// then weathered on voxels a little (its edges round, a few centimeters;
// its faces pitted)
static bool grow_slab_boulder(const prop_recipe_t *recipe, tor_t *tor, prop_mesh_t *mesh)
{
	random_t random;
	scene_t scene = { NULL, 0, NULL, NULL };
	float half_length = maximum_of(recipe->length, 0.2f) * 0.5f;
	float half_width = maximum_of(recipe->width, 0.2f) * 0.5f;
	float thick = maximum_of(recipe->height, 0.1f);
	float foot = -0.3f - maximum_of(recipe->sink, 0.0f);
	// (its least side: its edges' rounding, its spalls, its lumps by it;
	// by its height alone a pillar went round as a column)
	float least = minimum_of(thick, 2.0f * minimum_of(half_length, half_width));
	int sides;
	float start;
	float lean;
	bool ok;
	double since;

	random_seed(&random, recipe->seed * 7907u + 29u);
	tor->shape_only = true;
	// (its bottom: lying on the ground, tilted a little; its top: off
	// parallel to it, a wedge)
	{
		float tilt_x = random_between(&random, -0.12f, 0.12f);
		float tilt_z = random_between(&random, -0.12f, 0.12f);
		vec_t down = normalized(vec(tilt_x, -1.0f, tilt_z));
		float wedge = tanf(clamp_float(recipe->slab_wedge, 0.0f, 45.0f) * PROP_PI / 180.0f);
		vec_t up = normalized(vec(tilt_x + random_between(&random, -wedge, wedge), 1.0f, tilt_z + random_between(&random, -wedge, wedge)));

		tor->facets[0][0] = down.x;
		tor->facets[0][1] = down.y;
		tor->facets[0][2] = down.z;
		tor->facets[0][3] = -foot * -down.y;
		tor->facets[1][0] = up.x;
		tor->facets[1][1] = up.y;
		tor->facets[1][2] = up.z;
		tor->facets[1][3] = (foot + thick) * up.y;
	}
	tor->facet_count = 2;
	// (its outline: sides round it, each at its own angle, its distance
	// by the ellipse of its length and width, a little in; each leaning a
	// little off upright)
	// (how far its sides lean off upright: less the taller it is for its
	// size, a pillar's sides near upright)
	lean = tanf(clamp_float(recipe->slab_lean, 0.0f, 60.0f) * PROP_PI / 180.0f) * minimum_of(1.0f, 2.0f * minimum_of(half_length, half_width) / thick);
	sides = (recipe->slab_sides < 5 ? 5 : (recipe->slab_sides > 12 ? 12 : recipe->slab_sides)) - 2 + (int)(random_unit(&random) * 4.99f);
	start = random_between(&random, 0.0f, 2.0f * PROP_PI);
	for (int k = 0; k < sides; k++)
	{
		float angle = start + ((float)k + random_between(&random, -0.3f, 0.3f)) * 2.0f * PROP_PI / (float)sides;
		// (standing: its sides narrowing up if anything, never down to its
		// foot: it stood on a point)
		vec_t normal = normalized(vec(cosf(angle), random_between(&random, thick > least * 1.2f ? -0.2f * lean : -lean, lean), sinf(angle)));
		float reach = hypotf(half_length * cosf(angle), half_width * sinf(angle)) * random_between(&random, 1.0f - clamp_float(recipe->slab_inset, 0.0f, 0.5f), 1.0f);
		float *facet = tor->facets[tor->facet_count++];

		facet[0] = normal.x;
		facet[1] = normal.y;
		facet[2] = normal.z;
		// (through the point at its reach, at its middle height)
		facet[3] = normal.x * cosf(angle) * reach + normal.y * (foot + thick * 0.5f) + normal.z * sinf(angle) * reach;
	}
	// (standing, taller than wide: its head split off by one steep joint
	// (a slanted head) or two from about opposite sides (a blunt point),
	// 30 to 55 degrees off flat, through its axis near its top)
	if (thick > least * 1.2f)
	{
		int heads = random_unit(&random) < 1.0f - clamp_float(recipe->slab_head_points, 0.0f, 1.0f) ? 1 : 2;
		float slant = clamp_float(recipe->slab_head_slant, 5.0f, 80.0f) * PROP_PI / 180.0f;
		float angle = random_between(&random, 0.0f, 2.0f * PROP_PI);

		for (int k = 0; k < heads; k++)
		{
			float slope = slant + random_between(&random, -0.22f, 0.22f);
			float side = angle + (k == 0 ? 0.0f : PROP_PI + random_between(&random, -0.6f, 0.6f));
			vec_t normal = vec(cosf(side) * sinf(slope), cosf(slope), sinf(side) * sinf(slope));
			float through = foot + thick * (heads == 1 ? random_between(&random, 0.85f, 0.95f) : random_between(&random, 0.9f, 0.98f));
			float *facet = tor->facets[tor->facet_count++];

			facet[0] = normal.x;
			facet[1] = normal.y;
			facet[2] = normal.z;
			facet[3] = normal.y * through;
		}
	}
	// (a corner or two broken off its top: a plane slanting down outward)
	for (int k = (int)(random_unit(&random) * 2.99f); k > 0; k--)
	{
		float angle = random_between(&random, 0.0f, 2.0f * PROP_PI);
		float slant = random_between(&random, 0.6f, 1.1f);
		vec_t normal = normalized(vec(cosf(angle) * sinf(slant), cosf(slant), sinf(angle) * sinf(slant)));
		float reach = hypotf(half_length * cosf(angle), half_width * sinf(angle)) * random_between(&random, 0.55f, 0.8f);
		float *facet = tor->facets[tor->facet_count++];

		facet[0] = normal.x;
		facet[1] = normal.y;
		facet[2] = normal.z;
		facet[3] = normal.x * cosf(angle) * reach + normal.y * (foot + thick) + normal.z * sinf(angle) * reach;
	}
	// (spalls: by its top's edges and on its sides, shallow)
	// (its surface as it will be, before its spalls look for it: with no
	// rounding yet its distance was not a number (a division by nothing)
	// and a spall went in deep, a hole)
	tor->blend = least * maximum_of(recipe->slab_round, 0.005f) * (thick > least * 1.2f ? 0.6f : 1.0f);
	// (no lumps: their hollows read as scooped stone; its faces bulged out
	// a little instead, and a fine waviness, the texture does the rest)
	tor->lumps_large = 0.0f;
	tor->lumps_middle = minimum_of(least * 0.01f, 0.006f);
	tor->bulge = minimum_of(least * maximum_of(recipe->slab_bulge, 0.0f), 0.08f);
	tor->knobs = minimum_of(least * maximum_of(recipe->slab_knobs, 0.0f), 0.03f);
	tor->bulge_middle[0] = 0.0f;
	tor->bulge_middle[1] = foot + thick * 0.5f;
	tor->bulge_middle[2] = 0.0f;
	tor->bulge_reach = maximum_of(maximum_of(half_length, half_width), thick * 0.5f) * 1.3f;
	// (9: a mushroom rock, its foot worn in to a neck)
	if (recipe->shape_only == 9)
	{
		tor->undercut = least * random_between(&random, 0.28f, 0.36f);
		tor->undercut_height = thick * random_between(&random, 0.22f, 0.32f);
		// (never through it: at most 0.6 of how far in its middle is there,
		// or it stood on nothing)
		{
			float wanted = tor->undercut;
			float inside;

			tor->undercut = 0.0f;
			// (how far in its middle is there, across: the nearest of its
			// surface along 12 ways round, level; not its foot under it)
			inside = 1e9f;
			for (int k = 0; k < 12; k++)
			{
				float way = (float)k * 2.0f * PROP_PI / 12.0f;
				float near = 0.0f;
				float far = 2.0f * maximum_of(half_length, half_width) + 1.0f;

				for (int i = 0; i < 24; i++)
				{
					float half = 0.5f * (near + far);

					if (tor_mass_distance(tor, vec(cosf(way) * half, foot + tor->undercut_height, sinf(way) * half)) < 0.0f)
					{
						near = half;
					}
					else
					{
						far = half;
					}
				}
				inside = minimum_of(inside, near);
			}
			tor->undercut = minimum_of(wanted, 0.6f * inside);
		}
	}
	// (chips: 3 to 6 small fracture faces where flakes split off along
	// joints, breaking its long edges and corners: each a plane facing a
	// random way, set a little in from its outermost point that way (its
	// support): it takes off that much at most, an edge or a corner, never
	// a slice through it)
	{
		int most = recipe->slab_chips < 0 ? 0 : (recipe->slab_chips > 16 ? 16 : recipe->slab_chips);
		int chips = most - most / 2 + (int)(random_unit(&random) * ((float)(most / 2) + 0.99f));
		vec_t middle = vec(0.0f, foot + thick * 0.5f, 0.0f);
		float far = 2.0f * maximum_of(maximum_of(half_length, half_width), thick) + 1.0f;

		for (int k = 0; k < chips && tor->facet_count < 24; k++)
		{
			float up = random_between(&random, -0.3f, 0.9f);
			float around = random_between(&random, 0.0f, 2.0f * PROP_PI);
			vec_t normal = normalized(vec(cosf(around) * sqrtf(1.0f - up * up), up, sinf(around) * sqrtf(1.0f - up * up)));
			vec_t across = normalized(cross(normal, fabsf(normal.y) < 0.9f ? vec(0.0f, 1.0f, 0.0f) : vec(1.0f, 0.0f, 0.0f)));
			vec_t across_too = cross(normal, across);
			float cut = minimum_of(least * maximum_of(recipe->slab_chip_depth, 0.0f) * random_between(&random, 0.57f, 1.43f), 0.15f);
			float support = -1e9f;
			float *facet;

			// (its support: the farthest that way of its surface points
			// found out from its middle along a cone of ways round it)
			for (int ring = 0; ring < 4; ring++)
			{
				int count = ring == 0 ? 1 : 8 * ring;

				for (int j = 0; j < count; j++)
				{
					float tilt = (float)ring * 0.25f;
					float turn = (float)j * 2.0f * PROP_PI / (float)count;
					vec_t direction = normalized(add(normal, add(scale(across, tilt * cosf(turn)), scale(across_too, tilt * sinf(turn)))));
					float inside = 0.0f;
					float outside = far;

					for (int i = 0; i < 24; i++)
					{
						float half = 0.5f * (inside + outside);

						if (tor_mass_distance(tor, add(middle, scale(direction, half))) < 0.0f)
						{
							inside = half;
						}
						else
						{
							outside = half;
						}
					}
					support = maximum_of(support, dot(normal, add(middle, scale(direction, inside))));
				}
			}
			facet = tor->facets[tor->facet_count++];
			facet[0] = normal.x;
			facet[1] = normal.y;
			facet[2] = normal.z;
			facet[3] = support - cut;
		}
	}
	// (spalls: none (any dish read as a scoop; on a thin slab it took its
	// whole side); their count still drawn, the seeds as they were)
	(void)random_unit(&random);
	{
		// (its bounds: room for its sides' lean, up and down from its
		// middle height, and its top's tilt over its reach; nothing of it
		// cut off by them, or its mesh is open there)
		float reach = maximum_of(half_length, half_width) + lean * thick * 0.6f + 0.15f;

		tor->low[0] = -reach;
		tor->high[0] = reach;
		tor->low[2] = -reach;
		tor->high[2] = reach;
		tor->floor = foot;
		tor->low[1] = foot - 0.08f;
		tor->high[1] = foot + thick + 0.45f * reach + 0.15f;
	}
	// (its edges' rounding: a share of its least side)
	// (standing: crisper, a round head on a tall stone reads as something
	// else)
	tor->blend = least * maximum_of(recipe->slab_round, 0.005f) * (thick > least * 1.2f ? random_between(&random, 0.45f, 0.73f) : random_between(&random, 0.73f, 1.27f));
	// (11: stones balanced on it, one or two, each its own body again (the
	// same joints), turned, smaller or larger, set down on what is under
	// it, sitting on its own rounded foot)
	if (recipe->shape_only == 11)
	{
		int count = random_unit(&random) < 0.6f ? 1 : 2;

		for (int k = 0; k < count; k++)
		{
			float *stack = tor->stack[k];
			float size = k == 0 ? random_between(&random, 0.6f, 1.1f) : random_between(&random, 0.45f, 0.8f);
			float x = random_between(&random, -0.15f, 0.15f) * least;
			float z = random_between(&random, -0.15f, 0.15f) * least;
			float lift = -1e9f;

			if (k > 0)
			{
				x += tor->stack[0][0];
				z += tor->stack[0][2];
			}
			stack[0] = x;
			stack[1] = 0.0f;
			stack[2] = z;
			stack[3] = random_between(&random, 0.0f, 2.0f * PROP_PI);
			stack[4] = size;
			stack[5] = random_between(&random, -0.45f, 0.45f);
			// (set down: over a grid of lines through its footprint, the
			// most its foot there is under the top of what is under it;
			// lifted by that, sunk a little)
			for (int j = 0; j < 9; j++)
			{
				for (int i = 0; i < 9; i++)
				{
					float line_x = x + ((float)i / 8.0f - 0.5f) * 2.0f * size * maximum_of(half_length, half_width);
					float line_z = z + ((float)j / 8.0f - 0.5f) * 2.0f * size * maximum_of(half_length, half_width);
					float under_low = foot;
					float under_high = tor->high[1] + 4.0f * thick;
					float its_low = -4.0f * thick - 10.0f;
					float its_high = 4.0f * thick + 10.0f;
					float probe;

					// (its own foot there: up from far under it)
					probe = its_low;
					while (probe < its_high && stacked_body(tor, stack, vec(line_x, probe, line_z)) >= 0.0f)
					{
						probe += 0.05f;
					}
					if (probe >= its_high)
					{
						continue;
					}
					// (the top of what is under it there: down from high)
					if (tor_mass_distance(tor, vec(line_x, under_low + 0.01f, line_z)) >= 0.0f)
					{
						continue;
					}
					for (int n = 0; n < 30; n++)
					{
						float half = 0.5f * (under_low + under_high);

						if (tor_mass_distance(tor, vec(line_x, half, line_z)) < 0.0f)
						{
							under_low = half;
						}
						else
						{
							under_high = half;
						}
					}
					lift = maximum_of(lift, under_low - probe);
				}
			}
			stack[1] = (lift > -1e8f ? lift : tor->high[1]) - 0.03f * least;
			tor->stack_count = k + 1;
		}
		// (its bounds: room for them)
		{
			float top = tor->stack[tor->stack_count - 1][1] + tor->stack[tor->stack_count - 1][4] * (tor->high[1] - foot + maximum_of(half_length, half_width));
			float wide = 0.0f;

			for (int k = 0; k < tor->stack_count; k++)
			{
				wide = maximum_of(wide, maximum_of(fabsf(tor->stack[k][0]), fabsf(tor->stack[k][2])) + tor->stack[k][4] * tor->high[0] * 1.42f);
			}
			tor->high[1] = maximum_of(tor->high[1], top + 0.2f);
			for (int k = 0; k < 3; k += 2)
			{
				tor->low[k] = minimum_of(tor->low[k], -wide);
				tor->high[k] = maximum_of(tor->high[k], wide);
			}
		}
	}
	since = seconds_now();
	if (!tor_weather(tor, recipe->resolution < 40 ? 40 : (recipe->resolution > 400 ? 400 : recipe->resolution), false, true,
		recipe->slab_weather < 0 ? 0 : (recipe->slab_weather > 2000 ? 2000 : recipe->slab_weather)))
	{
		free(tor);
		prop_error("No memory");
		return false;
	}
	step_time("weathering on voxels", &since);
	scene.tor = tor;
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(tor->field.values);
	free(tor);
	return ok;
}

// Columns of basalt (shape_only 6): a cluster over an ellipse of its
// length and width, its columns about 0.5 m across, standing highest at its
// back and stepping down to its front, a few broken low. Built as they
// are, prisms (no grid): each a cell of a 2D Voronoi of seeds on a jittered
// hexagonal lattice (5 to 7 sides), less half a joint all round; its top a
// little tilted, a little hollow or bulging (the ball and socket of its
// cross joints), its rim chamfered; across it, its cross joints, each a
// narrow groove all round, a little tilted

#define COLUMN_MAX_SIDES 12
#define COLUMN_MAX_JOINTS 16

typedef struct
{
	float points[COLUMN_MAX_SIDES][2];   // its cell, counterclockwise seen from above (x, z)
	int count;
	float centre[2];
	float top;                           // over its centre
	float tilt[2];                       // its top's slope along x, along z
	float dome;                          // its top's middle over its rim (below 0: hollow)
	float chamfer;
	uint32_t seed;                       // its own noises'
	float joints[COLUMN_MAX_JOINTS];     // the cross joints, over its centre
	float joint_tilts[COLUMN_MAX_JOINTS][2];
	float grooves[COLUMN_MAX_JOINTS];    // each joint's groove, as deep as half as wide
	// Each joint's line round it: two waves (each how high, where), its
	// lip broken off once maybe (round which corner, 0 none; how deep;
	// the piece over it or under)
	float waves[COLUMN_MAX_JOINTS][4];
	int spall_corners[COLUMN_MAX_JOINTS];
	float spall_depths[COLUMN_MAX_JOINTS];
	int spall_above[COLUMN_MAX_JOINTS];
	int joint_count;
	// Its pieces between the joints (one more than they): each a little
	// off the next, drawn in a little (no stack of them lined up exactly)
	float shifts[COLUMN_MAX_JOINTS + 1][2];
	float shrinks[COLUMN_MAX_JOINTS + 1];
	float chips[COLUMN_MAX_SIDES];       // its top's corners broken off, each this much more
	float bulges[COLUMN_MAX_SIDES];      // each side's middle out (in, below 0)
} basalt_column_t;

#define COLUMN_MAX_SAMPLES (COLUMN_MAX_SIDES * 6)
#define COLUMN_MAX_RINGS 256

// Its rings, bottom to top, each round all its samples (its corners, and
// at its own level each side's middle too); each sample's way in
typedef struct
{
	vec_t rings[COLUMN_MAX_RINGS][COLUMN_MAX_SAMPLES];
	float hidden[COLUMN_MAX_RINGS];
	float edges[COLUMN_MAX_RINGS];
	float skies[COLUMN_MAX_RINGS];
	int ring_count;
	int samples;                         // round it
	int per_side;
	vec_t inward[COLUMN_MAX_SAMPLES];    // flat, unit
	float in_scale[COLUMN_MAX_SAMPLES];  // an inset's reach at it (more at a corner)
	float base[COLUMN_MAX_SAMPLES][2];   // on its cell
} column_rings_t;

// The weather's marks at a vertex (object_format.h): how hidden, how sharp
// an edge, how much sky; by where on the column it is (no grid to look in)
static void column_weathering(float tangent[4], float hidden, float edge, float sky, float height)
{
	// (down by the ground: hidden, little sky)
	float low = 1.0f - smooth_step(0.0f, 0.25f, height);

	tangent[0] = clamp_float(maximum_of(hidden, 0.5f * low), 0.0f, 1.0f);
	tangent[1] = edge;
	tangent[2] = sky * (1.0f - 0.6f * low);
	tangent[3] = 1.0f;
}

// Where round it each sample is, which way is in
static void column_samples(const basalt_column_t *column, column_rings_t *rings, int per_side)
{
	rings->per_side = per_side;
	rings->samples = column->count * per_side;
	for (int i = 0; i < column->count; i++)
	{
		const float *before = column->points[(i + column->count - 1) % column->count];
		const float *here = column->points[i];
		const float *after = column->points[(i + 1) % column->count];
		float in_before[2] = { -(here[1] - before[1]), here[0] - before[0] };
		float in_after[2] = { -(after[1] - here[1]), after[0] - here[0] };
		float length_before = sqrtf(in_before[0] * in_before[0] + in_before[1] * in_before[1]);
		float length_after = sqrtf(in_after[0] * in_after[0] + in_after[1] * in_after[1]);
		float together;
		vec_t corner_in;

		in_before[0] /= length_before;
		in_before[1] /= length_before;
		in_after[0] /= length_after;
		in_after[1] /= length_after;
		// (a corner: its two sides' offsets meet along its bisector)
		together = maximum_of(1.0f + in_before[0] * in_after[0] + in_before[1] * in_after[1], 0.3f);
		corner_in = vec((in_before[0] + in_after[0]) / together, 0.0f, (in_before[1] + in_after[1]) / together);
		for (int s = 0; s < per_side; s++)
		{
			int k = i * per_side + s;
			float t = (float)s / (float)per_side;

			rings->base[k][0] = lerp(here[0], after[0], t);
			rings->base[k][1] = lerp(here[1], after[1], t);
			if (s == 0)
			{
				rings->in_scale[k] = length_of(corner_in);
				rings->inward[k] = normalized(corner_in);
			}
			else
			{
				rings->in_scale[k] = 1.0f;
				rings->inward[k] = vec(in_after[0], 0.0f, in_after[1]);
			}
		}
	}
}

// A ring: drawn in by inset (more at each sample by extra, if any), off by
// shift, at height (over its centre) along the tilt, each sample up by
// rise (if any)
static bool column_add_ring(const basalt_column_t *column, column_rings_t *rings, float inset, const float *extra, const float shift[2],
	float height, const float tilt[2], const float *rise, float hidden, float edge, float sky)
{
	vec_t *ring;

	if (rings->ring_count >= COLUMN_MAX_RINGS)
	{
		return false;
	}
	ring = rings->rings[rings->ring_count];
	for (int k = 0; k < rings->samples; k++)
	{
		float in = (inset + (extra != NULL ? extra[k] : 0.0f)) * rings->in_scale[k];
		float x = rings->base[k][0] + shift[0] + rings->inward[k].x * in;
		float z = rings->base[k][1] + shift[1] + rings->inward[k].z * in;

		ring[k] = vec(x, height + tilt[0] * (x - column->centre[0]) + tilt[1] * (z - column->centre[1]) + (rise != NULL ? rise[k] : 0.0f), z);
	}
	rings->hidden[rings->ring_count] = hidden;
	rings->edges[rings->ring_count] = edge;
	rings->skies[rings->ring_count] = sky;
	rings->ring_count++;
	return true;
}

// Between the last two rings, more (no flat stretch longer than most):
// the last one moved up past them
static bool column_fill_between(column_rings_t *rings, float most)
{
	int last = rings->ring_count - 1;
	float apart;
	int more;
	vec_t top[COLUMN_MAX_SAMPLES];
	float hidden;
	float edge;
	float sky;

	if (last < 1 || most <= 0.0f)
	{
		return true;
	}
	apart = rings->rings[last][0].y - rings->rings[last - 1][0].y;
	more = (int)(apart / most);
	if (more < 1)
	{
		return true;
	}
	if (rings->ring_count + more > COLUMN_MAX_RINGS)
	{
		return false;
	}
	memcpy(top, rings->rings[last], sizeof(top));
	hidden = rings->hidden[last];
	edge = rings->edges[last];
	sky = rings->skies[last];
	for (int m = 1; m <= more; m++)
	{
		float t = (float)m / (float)(more + 1);
		int at = last - 1 + m;

		for (int k = 0; k < rings->samples; k++)
		{
			rings->rings[at][k] = add(rings->rings[last - 1][k], scale(sub(top[k], rings->rings[last - 1][k]), t));
		}
		rings->hidden[at] = 0.0f;
		rings->edges[at] = 0.0f;
		rings->skies[at] = lerp(rings->skies[last - 1], sky, t);
	}
	memcpy(rings->rings[last + more], top, sizeof(top));
	rings->hidden[last + more] = hidden;
	rings->edges[last + more] = edge;
	rings->skies[last + more] = sky;
	rings->ring_count += more;
	return true;
}

// One column into the mesh: at a level of detail (0 all of it: a sample
// every 4 cm round it, a ring every 5 cm up it, its faces' cooling bands,
// flakes off them, its corners chipped along, its joints wandering round
// it, their lips broken off here and there; 1 the same shape coarser,
// without its faces' marks; 2 straight, its cross joints level all round;
// 3 without its cross joints nor its chamfer, its top flat, its foot open
// under the ground). Welded, its normals split at its edges
static bool column_mesh(prop_mesh_t *mesh, const basalt_column_t *column, float bottom, int level)
{
	column_rings_t *rings = calloc(1, sizeof(column_rings_t));
	prop_mesh_t piece;
	float flat[2] = { 0.0f, 0.0f };
	float no_shift[2] = { 0.0f, 0.0f };
	float chamfer = level >= 3 ? 0.0f : column->chamfer;
	float rise[COLUMN_MAX_SAMPLES];
	float extra[COLUMN_MAX_SAMPLES];
	// (its own level fine: a sample every 4 cm round it, a ring every 5
	// up it, its faces' marks; the next uneven, coarser, without them)
	bool fine = level == 0;
	bool uneven = level <= 1;
	float fill = fine ? 0.05f : (uneven ? 0.3f : 0.0f);
	int last = level <= 2 ? column->joint_count : 0;  // its top piece
	bool ok = rings != NULL;
	uint32_t first;

	memset(&piece, 0, sizeof(piece));
	if (!ok)
	{
		return false;
	}
	column_samples(column, rings, fine ? 6 : (uneven ? 2 : 1));
	// (its sides' middles out or in; its corners worn back, more here
	// than there up its height)
	for (int k = 0; k < rings->samples; k++)
	{
		extra[k] = 0.0f;
		if (uneven && k % rings->per_side != 0)
		{
			extra[k] = -column->bulges[k / rings->per_side] * sinf(PROP_PI * (float)(k % rings->per_side) / (float)rings->per_side);
		}
	}
	ok = column_add_ring(column, rings, uneven ? column->shrinks[0] : 0.0f, extra, uneven ? column->shifts[0] : no_shift, bottom, flat, NULL, 0.0f, 0.0f, 0.4f);
	for (int j = 0; j < column->joint_count && level <= 2 && ok; j++)
	{
		float groove = column->grooves[j];
		float lip_extra[2][COLUMN_MAX_SAMPLES];
		float near_extra[2][COLUMN_MAX_SAMPLES];
		float lip_rise[2][COLUMN_MAX_SAMPLES];
		float depth[COLUMN_MAX_SAMPLES];

		// Its line round it: the waves; its groove deeper and shallower; its
		// lip broken off round a corner, maybe
		for (int k = 0; k < rings->samples; k++)
		{
			float round = 2.0f * PROP_PI * (float)k / (float)rings->samples;
			vec_t at = vec(rings->base[k][0], column->joints[j], rings->base[k][1]);

			// (and ragged, a few millimeters every ten centimeters or so)
			rise[k] = uneven ? column->waves[j][0] * sinf(round + column->waves[j][1]) + column->waves[j][2] * sinf(2.0f * round + column->waves[j][3])
				+ 0.004f * noise3(scale(at, 7.0f), column->seed + 29u + (uint32_t)j) : 0.0f;
			depth[k] = uneven ? groove * (0.75f + 0.6f * noise3(scale(at, 9.0f), column->seed + 3u + (uint32_t)j)) : groove;
			for (int side = 0; side < 2; side++)
			{
				// (its lips crumbled along it, in patches, each side its own)
				float crumble = uneven ? column->spall_depths[j] * 0.8f
					* smooth_step(0.1f, 0.7f, noise3(scale(at, 4.0f), column->seed + 37u + (uint32_t)(j * 2 + side))) : 0.0f;

				lip_extra[side][k] = extra[k] + crumble;
				near_extra[side][k] = extra[k] + crumble * 0.3f;
				lip_rise[side][k] = rise[k] + (side == 1 ? 1.0f : -1.0f) * crumble * 0.7f;
			}
			if (uneven && column->spall_corners[j] > 0)
			{
				int corner = (column->spall_corners[j] - 1) % column->count * rings->per_side;
				int apart = abs(k - corner);
				float spall;
				int side = column->spall_above[j];

				apart = apart < rings->samples - apart ? apart : rings->samples - apart;
				// (about 15 cm either way of its corner, less and less)
				spall = maximum_of(1.0f - (float)apart * 4.0f / (float)rings->per_side / 3.0f, 0.0f);
				spall *= column->spall_depths[j];
				lip_extra[side][k] += spall;
				near_extra[side][k] += spall * 0.35f;
				lip_rise[side][k] += (side == 1 ? 1.0f : -1.0f) * spall * 0.6f;
			}
		}
		for (int side = 0; side < 2 && ok; side++)
		{
			int piece_index = j + side;
			float sign = side == 0 ? -1.0f : 1.0f;
			float shrink = uneven ? column->shrinks[piece_index] : 0.0f;
			const float *shift = uneven ? column->shifts[piece_index] : no_shift;

			// (under it: the piece below's ring near its lip, its lip; then
			// the groove's bottom; over it the other way)
			if (side == 1)
			{
				float middle_shift[2] = { 0.5f * (column->shifts[j][0] + column->shifts[j + 1][0]), 0.5f * (column->shifts[j][1] + column->shifts[j + 1][1]) };
				float in[COLUMN_MAX_SAMPLES];

				for (int k = 0; k < rings->samples; k++)
				{
					in[k] = extra[k] + depth[k];
				}
				ok = column_add_ring(column, rings, uneven ? maximum_of(column->shrinks[j], column->shrinks[j + 1]) : 0.0f, in, uneven ? middle_shift : no_shift,
					column->joints[j], column->joint_tilts[j], rise, 0.8f, 0.0f, 0.15f);
				if (ok)
				{
					ok = column_add_ring(column, rings, shrink, lip_extra[1], shift, column->joints[j] + groove, column->joint_tilts[j], lip_rise[1], 0.0f, 0.35f, 0.4f);
				}
				if (ok && uneven)
				{
					ok = column_add_ring(column, rings, shrink, near_extra[1], shift, column->joints[j] + groove + 0.04f, column->joint_tilts[j], rise, 0.0f, 0.0f, 0.4f);
				}
			}
			else
			{
				if (uneven)
				{
					ok = column_add_ring(column, rings, shrink, near_extra[0], shift, column->joints[j] - groove - 0.04f, column->joint_tilts[j], rise, 0.0f, 0.0f, 0.4f);
					ok = ok && column_fill_between(rings, fill);
				}
				if (ok)
				{
					ok = column_add_ring(column, rings, shrink, lip_extra[0], shift, column->joints[j] + sign * groove, column->joint_tilts[j], lip_rise[0], 0.0f, 0.35f, 0.4f);
				}
			}
		}
	}
	// Its top's rim, its chamfer (its corners broken off: down and in)
	if (ok)
	{
		float shrink = uneven ? column->shrinks[last] : 0.0f;
		const float *shift = uneven ? column->shifts[last] : no_shift;
		float down[COLUMN_MAX_SAMPLES];
		float in[COLUMN_MAX_SAMPLES];

		for (int k = 0; k < rings->samples; k++)
		{
			// (a broken corner: its corner most, a few centimeters either way some)
			int along = k % rings->per_side;
			int from_corner = along < rings->per_side - along ? along : rings->per_side - along;
			int corner = (k / rings->per_side + (along * 2 > rings->per_side ? 1 : 0)) % column->count;
			float share = from_corner == 0 ? 1.0f : (fine && from_corner == 1 ? 0.4f : (fine && from_corner == 2 ? 0.1f : 0.0f));
			float chip = level <= 2 ? column->chips[corner] * share : 0.0f;

			down[k] = -chip;
			in[k] = extra[k] + chip;
		}
		ok = column_add_ring(column, rings, shrink, extra, shift, column->top - chamfer, column->tilt, down, 0.0f, chamfer > 0.0f ? 0.6f : 1.0f, 0.5f);
		ok = ok && column_fill_between(rings, fill);
		if (ok && chamfer > 0.0f)
		{
			ok = column_add_ring(column, rings, shrink + chamfer, in, shift, column->top, column->tilt, NULL, 0.0f, 0.6f, 0.9f);
		}
	}
	// Its faces' marks, its corners worn: out and in along the way in.
	// A broad wave over it; its own level besides: the bands of its
	// cooling across it (chisel marks: each a few centimeters high, a
	// shallow scoop, a little ridge between), a few shallow hollows where
	// a flake came off, its corners chipped along (the corner most, a
	// few centimeters either way some)
	if (ok && uneven)
	{
		float band = 0.08f + 0.12f * (float)(hash_cell(1, 2, 3, column->seed) >> 8) / 16777216.0f;
		float scoop = 0.004f + 0.005f * (float)(hash_cell(4, 5, 6, column->seed) >> 8) / 16777216.0f;

		for (int r = 0; r < rings->ring_count; r++)
		{
			for (int k = 0; k < rings->samples; k++)
			{
				vec_t p = rings->rings[r][k];
				int along = k % rings->per_side;
				int from_corner = along < rings->per_side - along ? along : rings->per_side - along;
				float in = 0.003f * noise3(scale(p, 1.5f), column->seed + 13u);
				float wear = 0.001f + 0.006f * maximum_of(noise3(vec(p.x * 3.0f, p.y * 3.0f, p.z * 3.0f), column->seed + 17u), 0.0f);

				if (fine)
				{
					float across = (p.y + 0.03f * noise3(scale(p, 2.0f), column->seed + 43u)) / band;
					float within = across - floorf(across);
					float flake = maximum_of(noise3(scale(p, 2.5f), column->seed + 47u) - 0.35f, 0.0f) / 0.65f;

					in += scoop * sinf(PROP_PI * within);
					in += 0.025f * flake * flake;
					wear += 0.018f * smooth_step(0.15f, 0.6f, noise3(vec(p.x * 5.0f, p.y * 5.0f, p.z * 5.0f), column->seed + 19u));
					in += wear * (from_corner == 0 ? 1.0f : (from_corner == 1 ? 0.5f : (from_corner == 2 ? 0.15f : 0.0f)));
				}
				else
				{
					in += from_corner == 0 ? wear : (from_corner == 1 ? 0.15f * wear : 0.0f);
				}
				rings->rings[r][k] = add(p, scale(rings->inward[k], in * rings->in_scale[k]));
			}
		}
	}
	// Into the mesh: its rings, its top's middle (a ring half way in
	// besides, its own level: the socket round), its foot's
	first = 0;
	for (int r = 0; r < rings->ring_count && ok; r++)
	{
		for (int k = 0; k < rings->samples && ok; k++)
		{
			float tangent[4];

			column_weathering(tangent, rings->hidden[r], rings->edges[r], rings->skies[r], rings->rings[r][k].y);
			ok = mesh_vertex(&piece, rings->rings[r][k], vec(0.0f, 1.0f, 0.0f), 0.0f, 0.0f, tangent);
		}
	}
	for (int r = 0; r + 1 < rings->ring_count && ok; r++)
	{
		for (int k = 0; k < rings->samples && ok; k++)
		{
			uint32_t a = (uint32_t)(r * rings->samples + k);
			uint32_t a_next = (uint32_t)(r * rings->samples + (k + 1) % rings->samples);
			uint32_t b = a + (uint32_t)rings->samples;
			uint32_t b_next = a_next + (uint32_t)rings->samples;

			ok = mesh_triangle(&piece, a, b_next, a_next) && mesh_triangle(&piece, a, b, b_next);
		}
	}
	if (ok)
	{
		float dome = level >= 3 ? 0.0f : column->dome;
		int rim = rings->ring_count - 1;
		uint32_t rim_first = (uint32_t)(rim * rings->samples);
		vec_t middle = vec(column->centre[0], column->top + dome, column->centre[1]);
		float tangent[4];

		// (rings in toward its middle, the socket's round: one at the
		// coarser level, four at its own)
		for (int c = 1; uneven && c <= (fine ? 4 : 1) && ok; c++)
		{
			float toward = (float)c / (float)((fine ? 4 : 1) + 1);
			float radius = 1.0f - toward;
			uint32_t ring_first = (uint32_t)piece.vertex_count;

			for (int k = 0; k < rings->samples && ok; k++)
			{
				vec_t p = add(rings->rings[rim][k], scale(sub(middle, rings->rings[rim][k]), toward));

				p.y = lerp(rings->rings[rim][k].y, column->top, toward) + dome * (1.0f - radius * radius) + 0.002f * noise3(scale(p, 3.0f), column->seed + 23u);
				column_weathering(tangent, 0.0f, 0.0f, 1.0f, p.y);
				ok = mesh_vertex(&piece, p, vec(0.0f, 1.0f, 0.0f), 0.0f, 0.0f, tangent);
			}
			for (int k = 0; k < rings->samples && ok; k++)
			{
				uint32_t a = rim_first + (uint32_t)k;
				uint32_t a_next = rim_first + (uint32_t)((k + 1) % rings->samples);
				uint32_t b = ring_first + (uint32_t)k;
				uint32_t b_next = ring_first + (uint32_t)((k + 1) % rings->samples);

				ok = mesh_triangle(&piece, a, b_next, a_next) && mesh_triangle(&piece, a, b, b_next);
			}
			rim_first = ring_first;
		}
		column_weathering(tangent, 0.0f, 0.0f, 1.0f, middle.y);
		first = (uint32_t)piece.vertex_count;
		ok = ok && mesh_vertex(&piece, middle, vec(0.0f, 1.0f, 0.0f), 0.0f, 0.0f, tangent);
		for (int k = 0; k < rings->samples && ok; k++)
		{
			ok = mesh_triangle(&piece, first, rim_first + (uint32_t)((k + 1) % rings->samples), rim_first + (uint32_t)k);
		}
	}
	if (ok && level <= 2)
	{
		float tangent[4];

		column_weathering(tangent, 1.0f, 0.0f, 0.0f, bottom);
		first = (uint32_t)piece.vertex_count;
		ok = mesh_vertex(&piece, vec(column->centre[0], bottom, column->centre[1]), vec(0.0f, -1.0f, 0.0f), 0.0f, 0.0f, tangent);
		for (int k = 0; k < rings->samples && ok; k++)
		{
			ok = mesh_triangle(&piece, first, (uint32_t)k, (uint32_t)((k + 1) % rings->samples));
		}
	}
	// (its edges: the sides 60 degrees apart, the grooves' and the
	// chamfer's 45; the faces' waves a few)
	ok = ok && split_creases(&piece, 30.0f);
	if (ok)
	{
		surface_normals(&piece);
		ok = mesh_append(mesh, &piece);
	}
	prop_mesh_free(&piece);
	free(rings);
	return ok;
}

// Its cell: the square round its seed cut down by the bisector to each
// seed near it, less half a joint (Sutherland and Hodgman); its corners
// closer than a few centimeters made one (no sliver of a side)
static int column_cell(const float (*seeds)[2], int seed_count, int own, float gap, float out[COLUMN_MAX_SIDES][2])
{
	float polygon[64][2];
	float clipped[64][2];
	int count = 4;
	float reach = 2.0f;
	const float *centre = seeds[own];

	polygon[0][0] = centre[0] - reach; polygon[0][1] = centre[1] - reach;
	polygon[1][0] = centre[0] - reach; polygon[1][1] = centre[1] + reach;
	polygon[2][0] = centre[0] + reach; polygon[2][1] = centre[1] + reach;
	polygon[3][0] = centre[0] + reach; polygon[3][1] = centre[1] - reach;
	for (int s = 0; s < seed_count && count >= 3; s++)
	{
		float apart[2] = { seeds[s][0] - centre[0], seeds[s][1] - centre[1] };
		float distance = sqrtf(apart[0] * apart[0] + apart[1] * apart[1]);
		float limit;
		int kept = 0;

		if (s == own || distance < 1e-4f || distance > 2.5f)
		{
			continue;
		}
		apart[0] /= distance;
		apart[1] /= distance;
		// (inside: along apart, no farther than the bisector less half a joint)
		limit = (apart[0] * (seeds[s][0] + centre[0]) + apart[1] * (seeds[s][1] + centre[1])) * 0.5f - gap * 0.5f;
		for (int i = 0; i < count && kept < 62; i++)
		{
			const float *a = polygon[i];
			const float *b = polygon[(i + 1) % count];
			float along_a = apart[0] * a[0] + apart[1] * a[1] - limit;
			float along_b = apart[0] * b[0] + apart[1] * b[1] - limit;

			if (along_a <= 0.0f)
			{
				clipped[kept][0] = a[0];
				clipped[kept][1] = a[1];
				kept++;
			}
			if ((along_a <= 0.0f) != (along_b <= 0.0f))
			{
				float t = along_a / (along_a - along_b);

				clipped[kept][0] = a[0] + t * (b[0] - a[0]);
				clipped[kept][1] = a[1] + t * (b[1] - a[1]);
				kept++;
			}
		}
		memcpy(polygon, clipped, sizeof(float) * 2 * (size_t)kept);
		count = kept;
	}
	// (its short sides gone: their two corners one, between them)
	for (bool merged = true; merged && count > 3;)
	{
		merged = false;
		for (int i = 0; i < count && count > 3; i++)
		{
			int next = (i + 1) % count;
			float dx = polygon[next][0] - polygon[i][0];
			float dz = polygon[next][1] - polygon[i][1];

			if (dx * dx + dz * dz < 0.04f * 0.04f)
			{
				polygon[i][0] = 0.5f * (polygon[i][0] + polygon[next][0]);
				polygon[i][1] = 0.5f * (polygon[i][1] + polygon[next][1]);
				memmove(polygon[next], polygon[next + 1], sizeof(float) * 2 * (size_t)(count - next - 1));
				count--;
				merged = true;
			}
		}
	}
	if (count < 3 || count > COLUMN_MAX_SIDES)
	{
		return 0;
	}
	// (counterclockwise in x, z)
	{
		float area = 0.0f;

		for (int i = 0; i < count; i++)
		{
			area += polygon[i][0] * polygon[(i + 1) % count][1] - polygon[(i + 1) % count][0] * polygon[i][1];
		}
		for (int i = 0; i < count; i++)
		{
			int from = area > 0.0f ? i : count - 1 - i;

			out[i][0] = polygon[from][0];
			out[i][1] = polygon[from][1];
		}
	}
	return count;
}

static bool grow_basalt_columns(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	random_t random;
	float half_length = maximum_of(recipe->length, 0.5f) * 0.5f;
	float half_width = maximum_of(recipe->width, 0.5f) * 0.5f;
	float tall = maximum_of(recipe->height, 0.2f);
	float bottom = -maximum_of(recipe->sink, 0.0f) - 0.02f;
	float across = 0.42f;
	// (the joints between them: open a finger's width)
	float gap = 0.02f;
	int lattice[2];
	float origin[2];
	float (*seeds)[2];
	float *heights;
	basalt_column_t *columns;
	int column_count = 0;
	prop_material_t *material = material_begin(mesh, "stone");
	bool ok = true;

	random_seed(&random, recipe->seed * 6113u + 41u);
	lattice[0] = minimum_of(32, (int)(2.0f * half_length / across) + 3);
	lattice[1] = minimum_of(32, (int)(2.0f * half_width / (across * 0.866f)) + 3);
	origin[0] = -0.5f * (float)(lattice[0] - 1) * across;
	origin[1] = -0.5f * (float)(lattice[1] - 1) * across * 0.866f;
	seeds = malloc(sizeof(float) * 2 * (size_t)(lattice[0] * lattice[1]));
	heights = malloc(sizeof(float) * (size_t)(lattice[0] * lattice[1]));
	columns = malloc(sizeof(basalt_column_t) * (size_t)(lattice[0] * lattice[1]));
	if (seeds == NULL || heights == NULL || columns == NULL)
	{
		free(seeds);
		free(heights);
		free(columns);
		prop_error("No memory");
		return false;
	}
	// The seeds, each column's height: highest at its back, down to its
	// front; each column its own step, a few broken off low; by its edge
	// lower (its outline no wall); none past its ellipse
	{
		float back = random_between(&random, 0.0f, 2.0f * PROP_PI);

		for (int v = 0; v < lattice[1]; v++)
		{
			for (int u = 0; u < lattice[0]; u++)
			{
				int index = v * lattice[0] + u;
				float x = origin[0] + ((float)u + (v % 2 != 0 ? 0.5f : 0.0f)) * across + random_between(&random, -0.18f, 0.18f) * across;
				float z = origin[1] + (float)v * across * 0.866f + random_between(&random, -0.18f, 0.18f) * across;
				float inside = (x * x) / (half_length * half_length) + (z * z) / (half_width * half_width);
				float toward_back = 0.5f + 0.5f * (x * cosf(back) + z * sinf(back)) / maximum_of(half_length, half_width);
				float height = tall * lerp(0.25f, 1.0f, clamp_float(toward_back, 0.0f, 1.0f)) * random_between(&random, 0.8f, 1.0f);

				if (random_unit(&random) < 0.12f)
				{
					height *= random_between(&random, 0.2f, 0.6f);
				}
				height *= clamp_float((1.0f - inside) * 3.0f, 0.0f, 1.0f);
				seeds[index][0] = x;
				seeds[index][1] = z;
				heights[index] = inside >= 1.0f || height < 0.1f ? -1.0f : height;
			}
		}
	}
	// Each column: its cell, its top, its cross joints (from its foot up,
	// every 0.7 to 1.8 of its width; its top on one, broken there)
	for (int index = 0; index < lattice[0] * lattice[1]; index++)
	{
		basalt_column_t *column = &columns[column_count];
		float at;

		if (heights[index] <= 0.0f)
		{
			continue;
		}
		column->count = column_cell((const float (*)[2])seeds, lattice[0] * lattice[1], index, gap, column->points);
		if (column->count == 0)
		{
			continue;
		}
		column->centre[0] = 0.0f;
		column->centre[1] = 0.0f;
		for (int i = 0; i < column->count; i++)
		{
			column->centre[0] += column->points[i][0] / (float)column->count;
			column->centre[1] += column->points[i][1] / (float)column->count;
		}
		column->top = heights[index];
		column->tilt[0] = random_between(&random, -0.08f, 0.08f);
		column->tilt[1] = random_between(&random, -0.08f, 0.08f);
		// (more often a socket than a ball)
		column->dome = random_unit(&random) < 0.65f ? random_between(&random, -0.035f, -0.01f) : random_between(&random, 0.005f, 0.02f);
		column->chamfer = random_between(&random, 0.004f, 0.01f);
		column->joint_count = 0;
		column->seed = random_next(&random);
		for (int i = 0; i < column->count; i++)
		{
			column->chips[i] = random_unit(&random) < 0.2f ? random_between(&random, 0.02f, 0.06f) : 0.0f;
			column->bulges[i] = random_between(&random, -0.004f, 0.001f);
		}
		for (int k = 0; k <= COLUMN_MAX_JOINTS; k++)
		{
			column->shifts[k][0] = random_between(&random, -0.004f, 0.004f);
			column->shifts[k][1] = random_between(&random, -0.004f, 0.004f);
			column->shrinks[k] = random_between(&random, 0.0f, 0.006f);
		}
		at = random_unit(&random) < 0.35f ? column->top : random_between(&random, 0.5f, 3.0f) * across;
		while (column->joint_count < COLUMN_MAX_JOINTS && at < column->top - 0.15f)
		{
			if (at > 0.08f)
			{
				int j = column->joint_count;

				column->waves[j][0] = random_between(&random, 0.004f, 0.02f);
				column->waves[j][1] = random_between(&random, 0.0f, 2.0f * PROP_PI);
				column->waves[j][2] = random_between(&random, 0.0f, 0.01f);
				column->waves[j][3] = random_between(&random, 0.0f, 2.0f * PROP_PI);
				column->spall_corners[j] = random_unit(&random) < 0.45f ? 1 + (int)(random_unit(&random) * (float)column->count) : 0;
				column->spall_depths[j] = random_between(&random, 0.012f, 0.035f);
				column->spall_above[j] = random_unit(&random) < 0.5f ? 1 : 0;
				column->joints[column->joint_count] = at;
				column->joint_tilts[column->joint_count][0] = column->tilt[0] * 0.3f + random_between(&random, -0.04f, 0.04f);
				column->joint_tilts[column->joint_count][1] = column->tilt[1] * 0.3f + random_between(&random, -0.04f, 0.04f);
				column->grooves[column->joint_count] = random_between(&random, 0.007f, 0.018f);
				column->joint_count++;
			}
			at += random_between(&random, 2.0f, 5.0f) * across;
		}
		column_count++;
	}
	// Its levels: its own; coarser, its faces plain; straight; without
	// the cross joints nor the chamfers (each the worst it moves off)
	for (int level = 0; level < 4 && ok; level++)
	{
		for (int c = 0; c < column_count && ok; c++)
		{
			ok = column_mesh(mesh, &columns[c], bottom, level);
		}
		material_level_done(mesh, material, level);
		if (level > 0)
		{
			mesh->lod_errors[level - 1] = level == 1 ? 0.015f : (level == 2 ? 0.04f : 0.07f);
		}
	}
	free(seeds);
	free(heights);
	free(columns);
	if (!ok)
	{
		prop_error("No memory");
	}
	return ok;
}

// A hoodoo (shape_only 7): its height, its pillar as wide as its width at
// its foot, its cap a third wider or more
static bool grow_hoodoo(const prop_recipe_t *recipe, tor_t *tor, prop_mesh_t *mesh)
{
	random_t random;
	scene_t scene = { NULL, 0, NULL, NULL };
	float tall = maximum_of(recipe->height, 1.0f);
	float radius = maximum_of(recipe->width, 0.3f) * 0.5f;
	float foot = -0.3f - maximum_of(recipe->sink, 0.0f);
	float cap_thick;
	float reach;
	float y;
	bool ok;
	double since;

	random_seed(&random, recipe->seed * 5309u + 43u);
	tor->shape_only = true;
	tor->formation = 7;
	cap_thick = tall * clamp_float(recipe->hoodoo_cap_thick, 0.02f, 0.5f) * random_between(&random, 0.78f, 1.22f);
	tor->form[0] = foot;
	tor->form[1] = radius;
	tor->form[2] = foot + 0.3f + tall - cap_thick;
	tor->form[3] = foot + 0.3f + tall;
	tor->form[4] = radius * clamp_float(recipe->hoodoo_cap_width, 0.5f, 3.0f) * random_between(&random, 0.88f, 1.12f);
	tor->form[5] = random_between(&random, -0.04f, 0.04f);
	tor->form[6] = random_between(&random, -0.04f, 0.04f);
	{
		float tilt = tanf(clamp_float(recipe->hoodoo_cap_tilt, 0.0f, 45.0f) * PROP_PI / 180.0f);

		tor->form[7] = random_between(&random, -tilt, tilt);
		tor->form[8] = random_between(&random, -tilt, tilt);
	}
	// (its cap's roundness: the superellipsoid's power, 2.5 flat .. 1 an
	// ellipsoid)
	tor->form[13] = lerp(2.5f, 1.0f, clamp_float(recipe->hoodoo_cap_round, 0.0f, 1.0f));
	tor->form[9] = random_between(&random, 0.55f, 0.8f);
	tor->form[10] = random_between(&random, 0.0f, PROP_PI);
	tor->form[11] = random_between(&random, 0.65f, 0.95f);
	tor->form[12] = random_between(&random, 0.7f, 1.0f);
	// (its beds: 0.3 to 0.9 m each, soft and hard by turns, more or less)
	y = foot + random_between(&random, 0.2f, 0.6f);
	tor->layer_count = 0;
	while (y < tor->form[2] && tor->layer_count < 24)
	{
		bool soft = tor->layer_count % 2 == 0 ? random_unit(&random) < 0.7f : random_unit(&random) < 0.3f;

		tor->layers[tor->layer_count][0] = y;
		tor->layers[tor->layer_count][1] = soft ? random_between(&random, 0.0f, 0.35f) : random_between(&random, 0.65f, 1.0f);
		tor->layer_count++;
		y += random_between(&random, 0.3f, 0.9f);
	}
	if (tor->layer_count < 24)
	{
		tor->layers[tor->layer_count][0] = tor->form[2] + 1.0f;
		tor->layers[tor->layer_count][1] = 0.2f;
		tor->layer_count++;
	}
	reach = maximum_of(tor->form[4] * 1.45f, radius * 2.0f) + 0.05f * tall + 0.2f;
	tor->low[0] = -reach;
	tor->high[0] = reach;
	tor->low[2] = -reach;
	tor->high[2] = reach;
	tor->floor = foot;
	tor->low[1] = foot - 0.08f;
	tor->high[1] = tor->form[3] + fabsf(tor->form[7]) * tor->form[4] * 1.5f + fabsf(tor->form[8]) * tor->form[4] * 1.5f + 0.15f * cap_thick + 0.3f;
	since = seconds_now();
	if (!tor_weather(tor, recipe->resolution < 40 ? 40 : (recipe->resolution > 400 ? 400 : recipe->resolution), false, true, 0))
	{
		free(tor);
		prop_error("No memory");
		return false;
	}
	step_time("weathering on voxels", &since);
	scene.tor = tor;
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(tor->field.values);
	free(tor);
	return ok;
}

// A natural arch (shape_only 8): its length (foot to foot, about), its
// height (its apex' top), its width (the span narrower)
static bool grow_arch(const prop_recipe_t *recipe, tor_t *tor, prop_mesh_t *mesh)
{
	random_t random;
	scene_t scene = { NULL, 0, NULL, NULL };
	float half_length = maximum_of(recipe->length, 2.0f) * 0.5f;
	float tall = maximum_of(recipe->height, 1.0f);
	float half_width = maximum_of(recipe->width, 0.4f) * 0.5f;
	float foot = -0.3f - maximum_of(recipe->sink, 0.0f);
	float inner[2];
	bool ok;
	double since;

	random_seed(&random, recipe->seed * 4211u + 47u);
	tor->shape_only = true;
	tor->formation = 8;
	tor->form[0] = foot;
	// (its stretches joined this smoothly)
	tor->form[2] = 0.25f;
	// Its feet: where along it each goes into the ground (each its own)
	for (int m = 0; m < 2; m++)
	{
		inner[m] = (m == 0 ? -1.0f : 1.0f) * half_length * random_between(&random, 0.72f, 0.9f);
		tor->form[1 + m * 4] = inner[m];
	}
	// Its span: a cubic curve up from the one foot, over its apex (off
	// its middle), down into the other; the one side a long low sweep, the
	// other steep
	{
		float thick_middle = (tall + 0.3f) * random_between(&random, 0.05f, 0.11f);
		float wide_middle = half_width * random_between(&random, 0.5f, 0.8f);
		float apex = tall + 0.3f - thick_middle;
		float start[2] = { inner[0], foot + 0.3f };
		float end[2] = { inner[1], foot + 0.3f };
		float lean = random_between(&random, -0.6f, 0.6f);
		float handles[2][2];
		float bend = random_between(&random, -0.5f, 0.5f) * half_width;
		// (thicker toward one end, or both: the span thinnest off its middle)
		float thin_at = random_between(&random, 0.3f, 0.7f);
		float thicken[2] = { random_between(&random, 0.6f, 2.0f), random_between(&random, 0.6f, 2.0f) };

		// (the handles: up from its ends, the curve's top near the apex;
		// leaning one way, so one side sweeps long and low)
		handles[0][0] = start[0] + (end[0] - start[0]) * (0.25f + lean * 0.5f);
		handles[0][1] = foot + (apex - foot) * random_between(&random, 0.95f, 1.45f);
		handles[1][0] = end[0] - (end[0] - start[0]) * (0.25f - lean * 0.5f);
		handles[1][1] = foot + (apex - foot) * random_between(&random, 0.95f, 1.45f);
		tor->sweep_count = TOR_SWEEP_SAMPLES;
		for (int k = 0; k < TOR_SWEEP_SAMPLES; k++)
		{
			float t = (float)k / (float)(TOR_SWEEP_SAMPLES - 1);
			float s = 1.0f - t;
			float *sample = tor->sweep[k];
			float from_thin = t < thin_at ? (thin_at - t) / thin_at : (t - thin_at) / (1.0f - thin_at);
			// (flared where it grows out of the masses)
			// (spreading down its legs, gradually, no more than three times
			// its thinnest)
			float thicker = minimum_of((1.0f + thicken[t < thin_at ? 0 : 1] * from_thin * from_thin)
				* (1.0f + 1.3f * smooth_step(0.3f, 1.0f, fabsf(2.0f * t - 1.0f))), 3.0f);

			sample[0] = s * s * s * start[0] + 3.0f * s * s * t * handles[0][0] + 3.0f * s * t * t * handles[1][0] + t * t * t * end[0];
			sample[1] = s * s * s * start[1] + 3.0f * s * s * t * handles[0][1] + 3.0f * s * t * t * handles[1][1] + t * t * t * end[1];
			sample[2] = bend * 4.0f * t * s;
			sample[3] = thick_middle * thicker * (1.0f + 0.12f * fractal3(vec(t * 6.0f, 1.3f, 0.0f), 2, tor->seed + 111u));
			sample[4] = wide_middle * (1.0f + 0.45f * (thicker - 1.0f)) * (1.0f + 0.12f * fractal3(vec(t * 6.0f, 4.1f, 0.0f), 2, tor->seed + 113u));
		}
		// (its ends on down into the ground, straight on as they go, deeper
		// than they are thick: a round cap a little under it showed over it
		// as a half disc; turned straight down, its feet bent at an ankle)
		for (int e = 0; e < 2; e++)
		{
			float *last = tor->sweep[e == 0 ? 0 : TOR_SWEEP_SAMPLES - 1];
			const float *before = tor->sweep[e == 0 ? 1 : TOR_SWEEP_SAMPLES - 2];
			float dx = last[0] - before[0];
			float dy = last[1] - before[1];
			float length = sqrtf(dx * dx + dy * dy);
			float down = minimum_of(dy / maximum_of(length, 1e-6f), -0.3f);
			float reach = (last[1] - (foot - last[3] * 1.2f - 0.3f)) / -down;

			last[0] += dx / maximum_of(length, 1e-6f) * reach;
			last[1] += down * reach;
		}
		// (its top where it is: the apex as asked; then how far along it
		// each sample is)
		{
			float highest = -1e9f;

			for (int k = 0; k < TOR_SWEEP_SAMPLES; k++)
			{
				highest = maximum_of(highest, tor->sweep[k][1] + tor->sweep[k][3]);
			}
			for (int k = 0; k < TOR_SWEEP_SAMPLES; k++)
			{
				float t = (float)k / (float)(TOR_SWEEP_SAMPLES - 1);
				// (only its middle raised or lowered: its ends stay in the ground)
				float middle = 4.0f * t * (1.0f - t);

				tor->sweep[k][1] += (foot + tall + 0.3f - highest) * middle;
			}
		}
		tor->sweep[0][5] = 0.0f;
		for (int k = 1; k < TOR_SWEEP_SAMPLES; k++)
		{
			float dx = tor->sweep[k][0] - tor->sweep[k - 1][0];
			float dy = tor->sweep[k][1] - tor->sweep[k - 1][1];

			tor->sweep[k][5] = tor->sweep[k - 1][5] + sqrtf(dx * dx + dy * dy);
		}
	}
	// (its bounds round its span over the ground as it came out: its legs
	// spread and lean out past its length, and the grid cut them open;
	// each stretch clipped at the ground, less its thickness)
	tor->low[0] = 1e9f;
	tor->high[0] = -1e9f;
	tor->low[2] = 1e9f;
	tor->high[2] = -1e9f;
	for (int k = 0; k + 1 < TOR_SWEEP_SAMPLES; k++)
	{
		for (int e = 0; e < 2; e++)
		{
			const float *here = tor->sweep[k + e];
			const float *other = tor->sweep[k + 1 - e];
			float reach = maximum_of(here[3], here[4]) + tor->form[2] + 0.4f;
			float lowest = foot - reach;
			float x = here[0];
			float z = here[2];

			if (here[1] < lowest)
			{
				if (other[1] < lowest)
				{
					continue;
				}
				x = here[0] + (other[0] - here[0]) * (lowest - here[1]) / (other[1] - here[1]);
			}
			tor->low[0] = minimum_of(tor->low[0], x - reach);
			tor->high[0] = maximum_of(tor->high[0], x + reach);
			tor->low[2] = minimum_of(tor->low[2], z - here[4] - tor->form[2] - 0.6f);
			tor->high[2] = maximum_of(tor->high[2], z + here[4] + tor->form[2] + 0.6f);
		}
	}
	tor->floor = foot;
	tor->low[1] = foot - 0.08f;
	tor->high[1] = foot + (tall + 0.3f) * 1.15f + 0.5f;
	since = seconds_now();
	if (!tor_weather(tor, recipe->resolution < 40 ? 40 : (recipe->resolution > 400 ? 400 : recipe->resolution), false, true, 0))
	{
		free(tor);
		prop_error("No memory");
		return false;
	}
	step_time("weathering on voxels", &since);
	scene.tor = tor;
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(tor->field.values);
	free(tor);
	return ok;
}

// A butte (shape_only 10): its length its width over its top, its height
static bool grow_butte(const prop_recipe_t *recipe, tor_t *tor, prop_mesh_t *mesh)
{
	random_t random;
	scene_t scene = { NULL, 0, NULL, NULL };
	float radius = maximum_of(recipe->length, 2.0f) * 0.5f;
	float tall = maximum_of(recipe->height, 1.0f);
	float foot = -0.3f - maximum_of(recipe->sink, 0.0f);
	float reach;
	bool ok;
	double since;

	random_seed(&random, recipe->seed * 3917u + 53u);
	tor->shape_only = true;
	tor->formation = 10;
	tor->form[0] = foot;
	tor->form[1] = radius;
	tor->form[2] = tall + 0.3f;
	tor->form[3] = random_between(&random, 0.3f, 0.45f);
	tor->form[4] = random_between(&random, 0.3f, 0.45f);
	tor->form[5] = tall * random_between(&random, 0.08f, 0.14f);
	reach = radius * 1.45f + tall * 0.6f + 0.5f;
	tor->low[0] = -reach;
	tor->high[0] = reach;
	tor->low[2] = -reach;
	tor->high[2] = reach;
	tor->floor = foot;
	tor->low[1] = foot - 0.08f;
	tor->high[1] = foot + tall + 0.3f + 0.3f * tor->form[5] + 0.3f;
	since = seconds_now();
	if (!tor_weather(tor, recipe->resolution < 40 ? 40 : (recipe->resolution > 400 ? 400 : recipe->resolution), false, true, 0))
	{
		free(tor);
		prop_error("No memory");
		return false;
	}
	step_time("weathering on voxels", &since);
	scene.tor = tor;
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(tor->field.values);
	free(tor);
	return ok;
}

static bool grow_tor_mass(const prop_recipe_t *recipe, tor_t *tor, prop_mesh_t *mesh)
{
	if (recipe->shape_only == 11)
	{
		return grow_slab_boulder(recipe, tor, mesh);
	}
	if (recipe->shape_only == 10)
	{
		return grow_butte(recipe, tor, mesh);
	}
	if (recipe->shape_only == 9)
	{
		return grow_slab_boulder(recipe, tor, mesh);
	}
	if (recipe->shape_only == 8)
	{
		return grow_arch(recipe, tor, mesh);
	}
	if (recipe->shape_only == 7)
	{
		return grow_hoodoo(recipe, tor, mesh);
	}
	if (recipe->shape_only == 6)
	{
		free(tor);
		return grow_basalt_columns(recipe, mesh);
	}
	if (recipe->shape_only == 5)
	{
		return grow_slab_boulder(recipe, tor, mesh);
	}
	random_t random;
	scene_t scene = { NULL, 0, NULL, NULL };
	float irregular = clamp_float(recipe->irregular, 0.0f, 1.0f);
	float height = maximum_of(recipe->height, 0.3f);
	float bottom = -maximum_of(recipe->sink, 0.0f) - 0.3f;
	float smaller;
	bool ok;

	random_seed(&random, recipe->seed * 7919u + 61u);
	tor->shape_only = true;
	// (its middle a little under half its height: its foot wider, squashed
	// on the ground)
	tor->blob_radii[0] = maximum_of(recipe->length, 0.5f) * 0.5f;
	tor->blob_radii[1] = height * 0.6f;
	tor->blob_radii[2] = maximum_of(recipe->width, 0.5f) * 0.5f;
	tor->blob_center[0] = 0.0f;
	tor->blob_center[1] = height - tor->blob_radii[1];
	// (with cracks: taller, deep in the ground, its top cut off: its sides
	// steep at the ground, no belly under it)
	if (recipe->cracks > 0.0f)
	{
		tor->blob_radii[1] = height * 0.85f;
		tor->blob_center[1] = height * 0.35f;
	}
	tor->blob_center[2] = 0.0f;
	tor->blob_turn = random_between(&random, -0.3f, 0.3f);
	smaller = minimum_of(minimum_of(tor->blob_radii[0], tor->blob_radii[1]), tor->blob_radii[2]);
	tor->blend = smaller * 0.2f;
	tor->blob_power = random_between(&random, 2.5f, 3.2f);
	// (the flats: on its sides and its top, never under it; each a plane
	// cutting a little into it)
	tor->dent_count = 2 + (int)(irregular * 5.0f + random_unit(&random) * 2.0f);
	tor->dent_count = tor->dent_count > 8 ? 8 : tor->dent_count;
	for (int k = 0; k < tor->dent_count; k++)
	{
		float around = random_between(&random, 0.0f, 2.0f * PROP_PI);
		float up = random_between(&random, -0.15f, 1.3f);
		float nx = cosf(around) * cosf(up);
		float ny = sinf(up);
		float nz = sinf(around) * cosf(up);
		float x = nx * tor->blob_radii[0];
		float z = nz * tor->blob_radii[2];
		// (the ellipsoid's reach that way, about, less a cut)
		float reach = sqrtf(x * x + ny * ny * tor->blob_radii[1] * tor->blob_radii[1] + z * z);
		float world_x = nx * cosf(tor->blob_turn) - nz * sinf(tor->blob_turn);
		float world_z = nx * sinf(tor->blob_turn) + nz * cosf(tor->blob_turn);

		tor->dents[k][0] = world_x;
		tor->dents[k][1] = ny;
		tor->dents[k][2] = world_z;
		tor->dents[k][3] = world_x * tor->blob_center[0] + ny * tor->blob_center[1] + world_z * tor->blob_center[2]
			+ reach * (1.0f - random_between(&random, 0.05f, 0.18f) * (0.5f + irregular));
	}
	// (the cracks: through its middle, one lying (tilted from flat by
	// crack_tilt), one upright, turned at random; sculpted on its surface,
	// any width)
	if (recipe->cracks > 0.0f)
	{
		// (two upright ones, about the same way, a little apart, off the
		// middle either side: never crossing in it; six lying ones up it,
		// right round, wandering less than half the way to the next; three
		// branches off lying ones, up or down along an arc and back)
		const int uprights = 2;
		const int lying = 6;
		const int branches = 3;
		float tilts[16];
		float heights[16];
		float aside[16];
		float arounds[16];
		float rise = 0.15f;
		float upright_turn = random_between(&random, 0.0f, 2.0f * PROP_PI);

		tor->crack_count = uprights + lying;
		tor->pillows = true;
		// (its top cut off, a little under where its dome would be)
		tor->cap = height * random_between(&random, 0.8f, 0.88f);
		tor->cap_tilt[0] = random_between(&random, -0.04f, 0.04f);
		tor->cap_tilt[1] = random_between(&random, -0.04f, 0.04f);
		// (one column the tallest, the others lower by their own)
		{
			int tallest = (int)(random_unit(&random) * 3.0f);
			int columns[3] = { 0, 1, 3 };

			for (int k = 0; k < 4; k++)
			{
				tor->cap_columns[k] = random_between(&random, 0.55f, 0.85f);
			}
			tor->cap_columns[columns[tallest > 2 ? 2 : tallest]] = 1.0f;
		}
		for (int c = 0; c < uprights; c++)
		{
			tilts[c] = PROP_PI * 0.5f;
			heights[c] = 0.5f;
			arounds[c] = upright_turn + (c == 0 ? -1.0f : 1.0f) * random_between(&random, 0.04f, 0.14f);
			aside[c] = (c == 0 ? -1.0f : 1.0f) * random_between(&random, 0.15f, 0.35f) * maximum_of(tor->blob_radii[0], tor->blob_radii[2]);
		}
		for (int c = 0; c < lying; c++)
		{
			int k = uprights + c;

			tilts[k] = clamp_float(recipe->crack_tilt, 0.0f, 90.0f) * PROP_PI / 180.0f;
			heights[k] = lerp(0.12f, 0.82f, ((float)c + random_between(&random, 0.1f, 0.9f)) / (float)lying);
			arounds[k] = random_between(&random, 0.0f, 2.0f * PROP_PI);
			aside[k] = 0.0f;
		}
		rise = minimum_of(rise, height * 0.75f / (float)lying * 0.3f);
		for (int c = 0; c < tor->crack_count; c++)
		{
			tor_crack_t *crack = &tor->cracks[c];
			float around = arounds[c];
			float *n = crack->normal;
			float helper[3];
			float *first = crack->tangents[0];
			float *second = crack->tangents[1];
			float size;

			n[0] = sinf(tilts[c]) * cosf(around);
			n[1] = cosf(tilts[c]);
			n[2] = sinf(tilts[c]) * sinf(around);
			crack->offset = n[0] * tor->blob_center[0] + n[1] * height * heights[c] + n[2] * tor->blob_center[2] + aside[c];
			crack->stop = -1;
			crack->stop_side = 1.0f;
			crack->parent = -1;
			crack->below = -1;
			crack->above = -1;
			crack->facing[0] = crack->facing[1] = crack->facing[2] = 0.0f;
			crack->half = maximum_of(recipe->crack_width * 0.5f, 0.0005f);
			crack->half_least = clamp_float(recipe->crack_width_least * 0.5f, 0.0f, crack->half);
			crack->depth = maximum_of(recipe->crack_depth, crack->half * 2.0f);
			crack->length = c < uprights ? 1.0f : 1.5f;
			crack->rise = c < uprights ? 0.2f : rise;
			crack->seed = tor->seed + (uint32_t)c * 101u;
			// (two directions along its plane)
			helper[0] = fabsf(n[1]) < 0.9f ? 0.0f : 1.0f;
			helper[1] = fabsf(n[1]) < 0.9f ? 1.0f : 0.0f;
			helper[2] = 0.0f;
			first[0] = helper[1] * n[2] - helper[2] * n[1];
			first[1] = helper[2] * n[0] - helper[0] * n[2];
			first[2] = helper[0] * n[1] - helper[1] * n[0];
			size = sqrtf(first[0] * first[0] + first[1] * first[1] + first[2] * first[2]);
			for (int k = 0; k < 3; k++)
			{
				first[k] /= size;
			}
			second[0] = n[1] * first[2] - n[2] * first[1];
			second[1] = n[2] * first[0] - n[0] * first[2];
			second[2] = n[0] * first[1] - n[1] * first[0];
		}
		for (int b = 0; b < branches && tor->crack_count < 24; b++)
		{
			int parent = uprights + (int)(random_unit(&random) * (float)lying) % lying;
			tor_crack_t *crack = &tor->cracks[tor->crack_count++];

			*crack = tor->cracks[parent];
			crack->parent = parent;
			crack->arc_start = random_between(&random, 0.0f, 2.0f * PROP_PI);
			crack->arc_length = random_between(&random, 0.6f, 1.6f);
			crack->branch_height = random_between(&random, 0.3f, 0.45f) * height * 0.75f / (float)lying * (random_unit(&random) < 0.5f ? -1.0f : 1.0f);
			crack->seed = tor->seed + (uint32_t)tor->crack_count * 101u;
		}
		// (short steep ones, from a lying crack down to the one under it,
		// 75 degrees from flat: each on a plane across the lump's side at
		// an angle round it, between the two only, on that side only)
		for (int k = 0; k < 8 && tor->crack_count < 24; k++)
		{
			int lower = uprights + (int)(random_unit(&random) * (float)(lying - 1)) % (lying - 1);
			tor_crack_t *crack = &tor->cracks[tor->crack_count];
			float around = random_between(&random, 0.0f, 2.0f * PROP_PI);
			float lean = (random_unit(&random) < 0.5f ? -1.0f : 1.0f) * 15.0f * PROP_PI / 180.0f;
			float tangent[3] = { -sinf(around), 0.0f, cosf(around) };
			float middle_y = height * (heights[lower] + heights[lower + 1]) * 0.5f;
			float *n = crack->normal;
			float *first = crack->tangents[0];
			float *second = crack->tangents[1];
			float size;

			*crack = tor->cracks[0];
			// (its normal round the lump, leaning up or down by 15 degrees:
			// the crack 75 degrees from flat)
			n[0] = tangent[0] * cosf(lean);
			n[1] = sinf(lean);
			n[2] = tangent[2] * cosf(lean);
			crack->offset = n[0] * tor->blob_center[0] + n[1] * middle_y + n[2] * tor->blob_center[2];
			crack->rise = 0.05f;
			crack->length = 0.6f;
			crack->parent = -1;
			crack->stop = -1;
			crack->below = lower;
			crack->above = lower + 1;
			crack->facing[0] = cosf(around);
			crack->facing[1] = 0.0f;
			crack->facing[2] = sinf(around);
			crack->seed = tor->seed + (uint32_t)(tor->crack_count + 50) * 101u;
			first[0] = cosf(around);
			first[1] = 0.0f;
			first[2] = sinf(around);
			second[0] = n[1] * first[2] - n[2] * first[1];
			second[1] = n[2] * first[0] - n[0] * first[2];
			second[2] = n[0] * first[1] - n[1] * first[0];
			size = sqrtf(second[0] * second[0] + second[1] * second[1] + second[2] * second[2]);
			for (int j = 0; j < 3; j++)
			{
				second[j] /= size;
			}
			tor->crack_count++;
		}
	}
	tor->lumps_large = clamp_float(recipe->face_lumps, 0.0f, 1.0f) * smaller * 0.15f;
	tor->lumps_middle = clamp_float(recipe->grain, 0.0f, 1.0f) * 0.08f;
	tor->lumps_small = clamp_float(recipe->grain, 0.0f, 1.0f) * 0.015f;
	{
		float pad = tor->lumps_large + tor->lumps_middle + tor->lumps_small + 0.2f;
		float reach = maximum_of(tor->blob_radii[0], tor->blob_radii[2]);

		tor->low[0] = -reach - pad;
		tor->high[0] = reach + pad;
		tor->low[2] = -reach - pad;
		tor->high[2] = reach + pad;
		tor->low[1] = bottom;
		tor->high[1] = height + pad;
	}
	// (shape_only 2: weathered on voxels, from its lump and its cracks; 3:
	// the same with no cracks, its hardness only its own place by place)
	if (recipe->shape_only == 3 || recipe->shape_only == 4)
	{
		tor->crack_count = 0;
	}
	// (4: a pile of blocks, weathered round: the lump a dome, room round it
	// for whole blocks)
	if (recipe->shape_only == 4)
	{
		tor->cap = 0.0f;
		tor->blob_radii[1] = height * 0.75f;
		tor->blob_center[1] = height * 0.25f;
		tor->blob_power = 2.0f;
		for (int k = 0; k < 3; k += 2)
		{
			tor->low[k] -= 1.0f;
			tor->high[k] += 1.0f;
		}
		tor->high[1] += 1.0f;
	}
	if ((recipe->shape_only == 2 && tor->crack_count > 0) || recipe->shape_only == 3 || recipe->shape_only == 4)
	{
		double since = seconds_now();

		if (!tor_weather(tor, recipe->shape_only == 4 ? 170 : 220, recipe->shape_only == 4, recipe->shape_only == 4, recipe->shape_only == 4 ? 220 : 70))
		{
			free(tor);
			prop_error("No memory");
			return false;
		}
		step_time("weathering on voxels", &since);
	}
	scene.tor = tor;
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(tor->field.values);
	free(tor);
	return ok;
}

static bool grow_tor(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	random_t random;
	tor_t *tor = calloc(1, sizeof(tor_t));
	scene_t scene = { NULL, 0, NULL, NULL };
	int stacks = recipe->stacks < 1 ? 1 : (recipe->stacks > TOR_MAX_STACKS ? TOR_MAX_STACKS : recipe->stacks);
	int caps = recipe->cap_stones < 0 ? 0 : (recipe->cap_stones > 16 ? 16 : recipe->cap_stones);
	// The grid's cell, about (its longest side's share): no sheet thinner
	// than four, no step between faces smaller than two and a half (the
	// grid would show them as teeth)
	float cell = maximum_of(maximum_of(recipe->length, recipe->width), recipe->height)
		/ (float)(recipe->resolution < 8 ? 8 : (recipe->resolution > 500 ? 500 : recipe->resolution));
	float min_step = maximum_of(cell * 2.5f, 0.04f);
	float thin = maximum_of(maximum_of(recipe->slab_thin, 0.1f), cell * 4.0f);
	float thick = maximum_of(recipe->slab_thick, thin);
	float irregular = clamp_float(recipe->irregular, 0.0f, 1.0f);
	float shrink = clamp_float(recipe->shrink, 0.3f, 1.0f);
	float half_length = maximum_of(recipe->length, 0.5f) * 0.5f;
	float half_width = maximum_of(recipe->width, 0.5f) * 0.5f;
	float height = maximum_of(recipe->height, 0.3f);
	float spacing = maximum_of(recipe->joint_spacing, cell * 8.0f);
	float bottom = -maximum_of(recipe->sink, 0.0f) - 0.3f;
	float reach = hypotf(half_length, half_width) + spacing;
	float continuity = clamp_float(recipe->joint_continuity, 0.0f, 1.0f);
	float open = clamp_float(recipe->open_joints, 0.0f, 1.0f);
	float erosion = clamp_float(recipe->erosion, 0.0f, 1.0f);
	float wavy = clamp_float(recipe->sheet_wave, 0.0f, 1.0f);
	bool geology = recipe->geology != 0;
	tor_hill_t hill;
	tor_core_t cores[TOR_MAX_STACKS];
	int sheets;
	prop_recipe_t cap = *recipe;
	bool ok;

	if (tor == NULL)
	{
		prop_error("No memory");
		return false;
	}
	random_seed(&random, recipe->seed);
	tor->seed = random_next(&random);
	tor->rounding = clamp_float(recipe->bevel, 0.0f, 0.5f);
	tor->edge_noise = clamp_float(recipe->grain, 0.0f, 1.0f) * 0.05f;
	if (recipe->shape_only != 0)
	{
		return grow_tor_mass(recipe, tor, mesh);
	}
	tor->wave = clamp_float(recipe->joint_wave, 0.0f, 1.0f) * 0.3f * spacing;
	tor->wave_length = spacing * 1.2f;
	// (no more joints than fit: wider apart then)
	spacing = maximum_of(spacing, 2.0f * reach / (float)(TOR_MAX_PLANES - 4));
	// The upright sets: about square (off by up to joint_angle), turned at
	// random
	{
		float turn = random_between(&random, -0.4f, 0.4f);
		float other = turn + PROP_PI * 0.5f + random_between(&random, -1.0f, 1.0f) * clamp_float(recipe->joint_angle, 0.0f, 45.0f) * PROP_PI / 180.0f;

		tor->normals[0][0] = cosf(turn);
		tor->normals[0][1] = sinf(turn);
		tor->normals[1][0] = cosf(other);
		tor->normals[1][1] = sinf(other);
	}
	// (by geology: the hill it was under)
	hill.overburden = maximum_of(recipe->overburden, 0.0f);
	hill.top = height + hill.overburden;
	hill.dome = clamp_float(recipe->dome, 0.0f, 1.0f);
	hill.half_x = half_length;
	hill.half_z = half_width;
	hill.tilt[0] = random_between(&random, -0.03f, 0.03f);
	hill.tilt[1] = random_between(&random, -0.03f, 0.03f);
	hill.lump_length = spacing * 3.0f;
	hill.seed = tor->seed + 31u;
	// The sheeting: from the top down, thin up high and thick down low
	// (where its planes would be, flat; each sheet's thickness varies
	// below). By geology: from under the hill's top down (the sheets in
	// all of the rock that was over it too; the first ones a little over
	// where its top is, past the dome's edge), each plane along under the
	// hill below
	{
		float lying[TOR_MAX_SHEETS + 1];
		int count = 0;
		float at = height;

		if (geology)
		{
			at = hill.top - maximum_of(hill.overburden * (1.0f - hill.dome) - thick * 2.0f, 0.0f);
		}

		lying[count++] = at;
		while (at > bottom && count < TOR_MAX_SHEETS)
		{
			// (by geology: thin down to as deep as the tor's top under
			// the hill, thicker down from there)
			float down = geology ? clamp_float((hill.top - hill.overburden - at) / height, 0.0f, 1.0f) : clamp_float((height - at) / height, 0.0f, 1.0f);
			float thickness = maximum_of(lerp(thin, thick, down) * random_between(&random, 0.75f, 1.3f), cell * 4.0f);

			at -= thickness;
			// (the last one: down to the bottom, or past it if it would be thin)
			if (at - bottom < cell * 4.0f)
			{
				at = minimum_of(at, bottom);
			}
			lying[count++] = at;
		}
		for (int k = 0; k < count; k++)
		{
			tor->heights[k] = lying[count - 1 - k];
		}
		tor->sheet_planes = count;
	}
	// The sheets' thicknesses over a grid: each its own, thicker and
	// thinner in long waves and short ones (sheet_wave), now and then
	// thicker past a line (a step up in every joint above it), down to
	// nothing (lenses: from four cells down, quickly to none, no long
	// sliver); the lowest one (under the ground) as it is
	{
		float lengths[2] = { spacing * 2.5f, spacing * 1.0f };
		float steps[TOR_MAX_SHEETS];
		float lines[TOR_MAX_SHEETS][3];
		float least = cell * 4.0f;
		float step_width = 0.0f;
		size_t size;

		for (int k = 0; k + 1 < tor->sheet_planes; k++)
		{
			float thickness = tor->heights[k + 1] - tor->heights[k];

			steps[k] = 0.0f;
			if (k > 0 && random_unit(&random) < wavy * 0.8f)
			{
				float angle = random_between(&random, 0.0f, 2.0f * PROP_PI);

				steps[k] = random_between(&random, 0.4f, 1.0f) * thickness * wavy * (random_unit(&random) < 0.5f ? -1.0f : 1.0f);
				lines[k][0] = cosf(angle);
				lines[k][1] = sinf(angle);
				lines[k][2] = random_between(&random, -0.6f, 0.6f) * minimum_of(half_length, half_width);
				step_width = maximum_of(step_width, fabsf(steps[k]));
			}
		}
		// (steep, about 45 degrees at its steepest: not straight up)
		step_width = maximum_of(step_width * 1.5f, cell * 3.0f);
		tor->table_step = maximum_of(cell, 2.0f * reach / 400.0f);
		tor->table_low[0] = -reach;
		tor->table_low[1] = -reach;
		tor->table_counts[0] = (int)ceilf(2.0f * reach / tor->table_step) + 2;
		tor->table_counts[1] = tor->table_counts[0];
		size = (size_t)(tor->table_counts[0] * tor->table_counts[1]);
		tor->table = malloc(size * (size_t)tor->sheet_planes * sizeof(float));
		if (tor->table == NULL)
		{
			free(tor);
			prop_error("No memory");
			return false;
		}
		for (int k = 0; k < tor->sheet_planes; k++)
		{
			tor->plane_low[k] = 1e9f;
			tor->plane_high[k] = -1e9f;
		}
		for (int iz = 0; iz < tor->table_counts[1]; iz++)
		{
			for (int ix = 0; ix < tor->table_counts[0]; ix++)
			{
				float x = tor->table_low[0] + (float)ix * tor->table_step;
				float z = tor->table_low[1] + (float)iz * tor->table_step;
				size_t at = (size_t)(ix + tor->table_counts[0] * iz);
				float height = tor->heights[0];

				for (int k = 0; k < tor->sheet_planes; k++)
				{
					tor->table[(size_t)k * size + at] = height;
					tor->plane_low[k] = minimum_of(tor->plane_low[k], height);
					tor->plane_high[k] = maximum_of(tor->plane_high[k], height);
					if (k + 1 < tor->sheet_planes)
					{
						float thickness = tor->heights[k + 1] - tor->heights[k];

						// (to where the plane would be, flat, or by geology along
						// under the hill, less where the one below is here:
						// the planes don't drift off, every sheet's ups and
						// downs adding up up the tor)
						if (k > 0)
						{
							thickness = tor->heights[k + 1] - height + (geology ? tor_hill(&hill, x, z) - hill.top : 0.0f);
						}
						if (k > 0)
						{
							float shape = 0.8f * noise3(vec(x / lengths[0], (float)k * 7.31f, z / lengths[0]), tor->seed + 4u)
								+ 0.2f * noise3(vec(x / lengths[1], (float)k * 3.17f + 50.0f, z / lengths[1]), tor->seed + 6u);

							thickness *= 1.0f + wavy * (geology ? 0.6f : 1.1f) * shape;
							if (steps[k] != 0.0f)
							{
								float t = clamp_float((lines[k][0] * x + lines[k][1] * z - lines[k][2]) / step_width, -1.0f, 1.0f);

								thickness += steps[k] * 0.5f * (1.0f + t * (1.5f - 0.5f * t * t));
							}
							if (thickness < least)
							{
								thickness = least * clamp_float((thickness - least * 0.5f) / (least * 0.5f), 0.0f, 1.0f);
							}
						}
						height += thickness;
					}
				}
			}
		}
	}
	sheets = tor->sheet_planes - 1;
	// Each sheet's upright joints, from the bottom up
	for (int y = 0; y < sheets; y++)
	{
		for (int s = 0; s < 2; s++)
		{
			tor->counts[y][s] = tor_sheet_joints(tor->planes[y][s], y == 0 ? NULL : tor->planes[y - 1][s], y == 0 ? 0 : tor->counts[y - 1][s], reach,
				spacing, continuity, min_step, &random);
		}
		tor->firsts[y] = tor->cell_count;
		tor->cell_count += (tor->counts[y][0] - 1) * (tor->counts[y][1] - 1);
	}
	tor->kept = calloc((size_t)tor->cell_count, 1);
	tor->offsets = calloc((size_t)tor->cell_count, sizeof(tor->offsets[0]));
	tor->bare = calloc((size_t)tor->cell_count, 1);
	tor->lumps = clamp_float(recipe->face_lumps, 0.0f, 1.0f) * 0.15f;
	tor->lump_length = 1.2f;
	// (cracks no narrower than two cells: the grid would lose them)
	tor->crack_chance = clamp_float(recipe->cracks, 0.0f, 1.0f);
	tor->crack_width = maximum_of(recipe->crack_width, cell * 2.0f);
	tor->crack_depth = maximum_of(recipe->crack_depth, tor->crack_width);
	tor->crack_apart = spacing * 0.45f;
	if (geology)
	{
		tor->roundings = calloc((size_t)tor->cell_count, sizeof(float));
		tor->rounding = clamp_float(recipe->bevel, 0.0f, 0.5f) * 1.5f;
	}
	if (tor->kept == NULL || tor->offsets == NULL || tor->bare == NULL || (geology && tor->roundings == NULL))
	{
		free(tor->bare);
		free(tor->roundings);
		free(tor->kept);
		free(tor->offsets);
		free(tor->table);
		free(tor);
		prop_error("No memory");
		return false;
	}
	// The stacks' shapes: side by side along its length, the first the
	// biggest and the tallest
	for (int k = 0; k < stacks; k++)
	{
		float share = stacks == 1 ? 1.0f : (k == 0 ? random_between(&random, 0.45f, 0.6f) : random_between(&random, 0.25f, 0.45f));
		tor_core_t *core = &cores[k];

		core->center[0] = stacks == 1 ? 0.0f : random_between(&random, -1.0f, 1.0f) * half_length * (1.0f - share);
		core->center[1] = stacks == 1 ? 0.0f : random_between(&random, -1.0f, 1.0f) * half_width * 0.4f;
		core->half_x = half_length * (stacks == 1 ? 1.0f : share * 1.3f);
		core->half_z = half_width * random_between(&random, 0.8f, 1.0f);
		core->turn = random_between(&random, -0.3f, 0.3f);
		core->height = height * (k == 0 ? 1.0f : random_between(&random, 0.45f, 0.85f));
		for (int h = 0; h < 3; h++)
		{
			core->amplitudes[h] = irregular * random_between(&random, 0.0f, 0.15f);
			core->phases[h] = random_between(&random, 0.0f, 2.0f * PROP_PI);
		}
	}
	// Which cells stand, sheet by sheet from the bottom: under the height
	// the rock stands over its middle (under the ground: wherever any
	// stands), on cells below (most of it)
	for (int y = 0; y < sheets; y++)
	{
		for (int b = 0; b + 1 < tor->counts[y][1]; b++)
		{
			for (int a = 0; a + 1 < tor->counts[y][0]; a++)
			{
				const float *along_a = tor->planes[y][0];
				const float *along_b = tor->planes[y][1];
				float x;
				float z;
				float lower;
				float upper;
				float middle_y;
				bool in;

				tor_place(tor, (along_a[a] + along_a[a + 1]) * 0.5f, (along_b[b] + along_b[b + 1]) * 0.5f, &x, &z);
				lower = tor_sheet_height(tor, y, x, z);
				upper = tor_sheet_height(tor, y + 1, x, z);
				middle_y = (lower + upper) * 0.5f;
				if (geology)
				{
					in = tor_rotted(&hill, cores, stacks, x, z, middle_y, upper - lower, along_a[a + 1] - along_a[a], along_b[b + 1] - along_b[b],
						spacing, (thin + thick) * 0.5f, height, shrink, irregular, tor_chance(y, a, b, tor->seed + 29u)) < 1.0f;
				}
				else
				{
					float stands = tor_stands(cores, stacks, x, z, shrink, irregular, spacing, tor->seed);

					in = middle_y < stands || (middle_y < 0.0f && stands > 0.0f);
				}
				if (in && y > 0)
				{
					in = tor_covered(tor, y - 1, along_a[a], along_a[a + 1], along_b[b], along_b[b + 1]) >= 0.6f;
				}
				tor->kept[tor_cell(tor, y, a, b)] = in;
			}
		}
	}
	// Each face: at a joint with a cell standing beside it, shut or open
	// (open_joints: how many; the lying ones more), or worn back if bare
	// (more up high, some at the foot), by whole steps (min_step: faces
	// side by side flush or a step apart, never a little: teeth). Below:
	// as it is; above: open or worn only if all or nothing is on it.
	for (int y = 0; y < sheets; y++)
	{
		float up = clamp_float(((tor->heights[y] + tor->heights[y + 1]) * 0.5f) / height, 0.0f, 1.0f);
		float wear = erosion * spacing * 0.2f * (0.25f + 0.75f * up * up + 0.5f * (1.0f - up) * (1.0f - up) * (1.0f - up));

		for (int b = 0; b + 1 < tor->counts[y][1]; b++)
		{
			for (int a = 0; a + 1 < tor->counts[y][0]; a++)
			{
				int here = tor_cell(tor, y, a, b);
				float *offsets = tor->offsets[here];

				if (!tor->kept[here])
				{
					continue;
				}
				// (by geology: the longer in the air, the rounder: the
				// highest out first as the sand was washed off it)
				if (tor->roundings != NULL)
				{
					float x;
					float z;
					float aired;

					tor_place(tor, (tor->planes[y][0][a] + tor->planes[y][0][a + 1]) * 0.5f, (tor->planes[y][1][b] + tor->planes[y][1][b + 1]) * 0.5f, &x, &z);
					aired = clamp_float(tor_sheet_height(tor, y + 1, x, z) / height, 0.0f, 1.0f);
					tor->roundings[here] = clamp_float(recipe->bevel, 0.0f, 0.5f) * (0.5f + aired);
				}
				for (int f = 0; f < 4; f++)
				{
					int set = f / 2;
					int next_a = a + (set == 0 ? ((f % 2) == 0 ? -1 : 1) : 0);
					int next_b = b + (set == 1 ? ((f % 2) == 0 ? -1 : 1) : 0);
					bool beside = next_a >= 0 && next_b >= 0 && next_a + 1 < tor->counts[y][0] && next_b + 1 < tor->counts[y][1]
						&& tor->kept[tor_cell(tor, y, next_a, next_b)];

					if (beside)
					{
						int other = tor_cell(tor, y, next_a, next_b);
						int first = here < other ? here : other;
						int second = here < other ? other : here;

						offsets[f] = tor_chance(first, second, 1, tor->seed + 17u) < open * 0.25f ? min_step : 0.0f;
					}
					else
					{
						// (a sheet worn back about as much all along a side;
						// now and then a block a step more or less)
						float step_more = tor_chance(here, f, 3, tor->seed + 23u) < 0.1f ? (tor_chance(here, f, 4, tor->seed + 23u) < 0.5f ? -1.0f : 1.0f) : 0.0f;

						tor->bare[here] |= (unsigned char)(1u << f);

						offsets[f] = maximum_of(roundf(wear * lerp(0.6f, 1.4f, tor_chance(y, f, 2, tor->seed + 19u)) / min_step) + step_more, 0.0f) * min_step;
					}
				}
				// (worn from both sides, never to less than about half of it:
				// no fins)
				for (int set = 0; set < 2; set++)
				{
					float width = tor->planes[y][set][(set == 0 ? a : b) + 1] - tor->planes[y][set][set == 0 ? a : b];

					while (offsets[2 * set] + offsets[2 * set + 1] > width * 0.45f && offsets[2 * set] + offsets[2 * set + 1] > 0.0f)
					{
						int larger = offsets[2 * set] >= offsets[2 * set + 1] ? 2 * set : 2 * set + 1;

						offsets[larger] = maximum_of(offsets[larger] - min_step, 0.0f);
					}
				}
				offsets[4] = 0.0f;
				offsets[5] = 0.0f;
				if (y + 1 == sheets)
				{
					tor->bare[here] |= (unsigned char)(1u << 5);
				}
				if (y + 1 < sheets)
				{
					float covered = tor_covered(tor, y + 1, tor->planes[y][0][a], tor->planes[y][0][a + 1], tor->planes[y][1][b], tor->planes[y][1][b + 1]);

					if (covered > 0.999f)
					{
						offsets[5] = tor_chance(here, 5, 1, tor->seed + 17u) < open ? min_step : 0.0f;
					}
					else if (covered < 0.001f)
					{
						offsets[5] = roundf(wear * 0.5f * lerp(0.6f, 1.4f, tor_chance(here, 5, 2, tor->seed + 19u)) / min_step) * min_step;
						tor->bare[here] |= (unsigned char)(1u << 5);
					}
				}
			}
		}
	}
	// No other kept cell nearer than this past the cells round a point
	{
		float smallest = 1e9f;

		for (int y = 0; y < sheets; y++)
		{
			for (int s = 0; s < 2; s++)
			{
				for (int k = 0; k + 1 < tor->counts[y][s]; k++)
				{
					smallest = minimum_of(smallest, tor->planes[y][s][k + 1] - tor->planes[y][s][k]);
				}
			}
		}
		tor->apart = maximum_of(smallest - tor->wave * 2.0f - tor->rounding - tor->lumps - min_step, cell);
	}
	// Its bounds: the kept cells' corners
	tor->low[0] = tor->low[1] = tor->low[2] = 1e9f;
	tor->high[0] = tor->high[1] = tor->high[2] = -1e9f;
	for (int y = 0; y < sheets; y++)
	{
		for (int b = 0; b + 1 < tor->counts[y][1]; b++)
		{
			for (int a = 0; a + 1 < tor->counts[y][0]; a++)
			{
				if (!tor->kept[tor_cell(tor, y, a, b)])
				{
					continue;
				}
				for (int corner = 0; corner < 4; corner++)
				{
					float x;
					float z;

					tor_place(tor, tor->planes[y][0][a + (corner & 1)], tor->planes[y][1][b + (corner >> 1)], &x, &z);
					tor->low[0] = minimum_of(tor->low[0], x);
					tor->high[0] = maximum_of(tor->high[0], x);
					tor->low[2] = minimum_of(tor->low[2], z);
					tor->high[2] = maximum_of(tor->high[2], z);
				}
				tor->low[1] = minimum_of(tor->low[1], tor->plane_low[y]);
				tor->high[1] = maximum_of(tor->high[1], tor->plane_high[y + 1]);
			}
		}
	}
	if (tor->low[0] > tor->high[0])
	{
		// (nothing stands: the lowest middle cell, at least)
		int a = (tor->counts[0][0] - 1) / 2;
		int b = (tor->counts[0][1] - 1) / 2;
		float x;
		float z;

		tor->kept[tor_cell(tor, 0, a, b)] = 1;
		tor_place(tor, tor->planes[0][0][a], tor->planes[0][1][b], &x, &z);
		tor->low[0] = tor->high[0] = x;
		tor->low[2] = tor->high[2] = z;
		tor->low[1] = tor->plane_low[0];
		tor->high[1] = tor->plane_high[1];
	}
	for (int k = 0; k < 3; k++)
	{
		float pad = tor->wave * 2.0f + tor->rounding + tor->edge_noise + tor->lumps + min_step + 0.1f;

		tor->low[k] -= pad;
		tor->high[k] += pad;
	}
	// The stones on top: angular (flat faces, a little bevel), on cells
	// with nothing on them, the higher the likelier
	if (caps > 0)
	{
		scene.stones = calloc((size_t)caps, sizeof(stone_t));
		if (scene.stones == NULL)
		{
			free(tor->kept);
			free(tor->offsets);
			free(tor->roundings);
			free(tor->bare);
			free(tor->table);
			free(tor);
			prop_error("No memory");
			return false;
		}
	}
	cap.boxiness = 0.55f;
	cap.lumps = 0.04f;
	cap.lump_size = 1.0f;
	cap.facets = 7;
	cap.facet_depth = 0.35f;
	cap.flat_bottom = 0.6f;
	cap.layers = 0.0f;
	cap.holes = 0;
	for (int c = 0; c < caps; c++)
	{
		int pick_y = -1;
		int pick_a = 0;
		int pick_b = 0;
		float best = -1e9f;

		for (int y = 0; y < sheets; y++)
		{
			for (int b = 0; b + 1 < tor->counts[y][1]; b++)
			{
				for (int a = 0; a + 1 < tor->counts[y][0]; a++)
				{
					float score;

					if (!tor->kept[tor_cell(tor, y, a, b)] || (y + 1 < sheets && tor_covered(tor, y + 1, tor->planes[y][0][a], tor->planes[y][0][a + 1],
						tor->planes[y][1][b], tor->planes[y][1][b + 1]) > 0.001f))
					{
						continue;
					}
					score = tor->heights[y + 1] + random_between(&random, 0.0f, 1.5f);
					if (score > best)
					{
						best = score;
						pick_y = y;
						pick_a = a;
						pick_b = b;
					}
				}
			}
		}
		if (pick_y >= 0)
		{
			const float *along_a = tor->planes[pick_y][0];
			const float *along_b = tor->planes[pick_y][1];
			float width = minimum_of(along_a[pick_a + 1] - along_a[pick_a], along_b[pick_b + 1] - along_b[pick_b]);
			float size = maximum_of(width * random_between(&random, 0.18f, 0.3f), thin * 0.8f);
			vec_t half = vec(size * random_between(&random, 0.9f, 1.3f), size * random_between(&random, 0.5f, 0.8f),
				size * random_between(&random, 0.7f, 1.1f));
			float x;
			float z;
			stone_t *stone = &scene.stones[scene.count];

			tor_place(tor, lerp(along_a[pick_a], along_a[pick_a + 1], random_between(&random, 0.3f, 0.7f)),
				lerp(along_b[pick_b], along_b[pick_b + 1], random_between(&random, 0.3f, 0.7f)), &x, &z);
			stone_make(stone, &cap, half, &random, 1.0f);
			stone->center = vec(x, tor_sheet_height(tor, pick_y + 1, x, z) - tor->offsets[tor_cell(tor, pick_y, pick_a, pick_b)][5] + half.y * 0.55f, z);
			stone_turn(stone, random_between(&random, 0.0f, 2.0f * PROP_PI), random_between(&random, -0.15f, 0.15f),
				random_between(&random, -0.15f, 0.15f));
			scene.count++;
		}
	}
	scene.tor = tor;
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(scene.stones);
	free(tor->kept);
	free(tor->offsets);
	free(tor->roundings);
	free(tor->bare);
	free(tor->table);
	free(tor);
	return ok;
}

// ---------------------------------------------------------------------------
// Rocks and walls

static bool grow_rock(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	random_t random;
	scene_t scene = { NULL, 0, NULL, NULL };
	int count = recipe->stones < 1 ? 1 : (recipe->stones > 64 ? 64 : recipe->stones);
	vec_t half = vec(maximum_of(recipe->length, 0.02f) * 0.5f, maximum_of(recipe->height, 0.02f) * 0.5f, maximum_of(recipe->width, 0.02f) * 0.5f);
	bool ok;

	random_seed(&random, recipe->seed);
	scene.count = count;
	scene.stones = calloc((size_t)count, sizeof(stone_t));
	if (scene.stones == NULL)
	{
		prop_error("No memory");
		return false;
	}
	if (count == 1)
	{
		stone_make(&scene.stones[0], recipe, half, &random, 1.0f);
	}
	else
	{
		// A heap: the stones round the middle, the bigger ones first, nearer it
		for (int s = 0; s < count; s++)
		{
			float size = s == 0 ? 1.0f : random_between(&random, 0.4f, 0.95f);
			vec_t own = vec(half.x * size * random_between(&random, 0.8f, 1.2f), half.y * size * random_between(&random, 0.75f, 1.2f),
				half.z * size * random_between(&random, 0.8f, 1.2f));
			stone_t *stone = &scene.stones[s];
			vec_t place = vec(0.0f, 0.0f, 0.0f);

			stone_make(stone, recipe, own, &random, 1.0f);
			// (a few tries for a place not too much in the others)
			for (int attempt = 0; attempt < 12 && s > 0; attempt++)
			{
				float angle = random_between(&random, 0.0f, 2.0f * PROP_PI);
				float reach = maximum_of(recipe->spread, 0.01f) * sqrtf(random_unit(&random));
				bool clear = true;

				place = vec(cosf(angle) * reach, 0.0f, sinf(angle) * reach);
				for (int o = 0; o < s && clear; o++)
				{
					float apart = length_of(sub(vec(place.x, 0.0f, place.z), vec(scene.stones[o].center.x, 0.0f, scene.stones[o].center.z)));

					clear = apart > (own.x + own.z) * 0.35f + (scene.stones[o].half.x + scene.stones[o].half.z) * 0.35f;
				}
				if (clear)
				{
					break;
				}
			}
			stone->center = vec(place.x, own.y * 0.6f, place.z);
			stone_turn(stone, random_between(&random, 0.0f, 2.0f * PROP_PI), random_between(&random, -0.25f, 0.25f),
				random_between(&random, -0.25f, 0.25f));
		}
	}
	ok = carve(&scene, recipe, 0.0f, mesh);
	free(scene.stones);
	return ok;
}

// Where along the wall's line, and which way it runs there (a ring: round
// its middle)
static void wall_line(const prop_recipe_t *recipe, float along, vec_t *point_out, float *yaw_out)
{
	if (recipe->ring_radius > 0.05f)
	{
		float angle = along / recipe->ring_radius;

		*point_out = vec(cosf(angle) * recipe->ring_radius, 0.0f, sinf(angle) * recipe->ring_radius);
		// (its own x along the ring: the tangent)
		*yaw_out = -angle - PROP_PI * 0.5f;
	}
	else
	{
		*point_out = vec(along - recipe->wall_length * 0.5f, 0.0f, 0.0f);
		*yaw_out = 0.0f;
	}
}

static bool grow_wall(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	random_t random;
	scene_t scene = { NULL, 0, NULL, NULL };
	bool ring = recipe->ring_radius > 0.05f;
	float total = ring ? 2.0f * PROP_PI * recipe->ring_radius : maximum_of(recipe->wall_length, 0.2f);
	float height = maximum_of(recipe->wall_height, 0.1f);
	float stone_size = clamp_float(recipe->stone_size, 0.05f, 2.0f);
	float y = 0.0f;
	int course = 0;
	prop_recipe_t stone_recipe = *recipe;
	bool ok;

	random_seed(&random, recipe->seed);
	scene.count = 0;
	scene.stones = calloc(MAX_STONES, sizeof(stone_t));
	if (scene.stones == NULL)
	{
		prop_error("No memory");
		return false;
	}
	// The wall's stones: rough blocks, a few split faces
	stone_recipe.facets = recipe->facets < 3 ? recipe->facets : 3;
	stone_recipe.flat_bottom = 0.0f;
	stone_recipe.holes = 0;
	stone_recipe.layers = 0.0f;
	stone_recipe.lump_size = stone_size * 0.8f;
	while (y < height - stone_size * 0.12f && scene.count < MAX_STONES)
	{
		float course_height = minimum_of(stone_size * random_between(&random, 0.42f, 0.62f), height - y + stone_size * 0.05f);
		float up = y / height;
		float thickness = maximum_of(recipe->wall_thickness, 0.1f) * (1.0f - clamp_float(recipe->batter, 0.0f, 0.6f) * up);
		// Thick walls: two stones across, their joints apart
		int across = thickness > stone_size * 1.6f ? 2 : 1;
		float along = (course & 1) != 0 ? stone_size * 0.5f : random_between(&random, 0.0f, stone_size * 0.3f);
		float start = along;

		for (int side = 0; side < across; side++)
		{
			along = start + (float)side * stone_size * 0.37f;
			while (along < total - (ring ? 0.0f : stone_size * 0.2f) && scene.count < MAX_STONES)
			{
				float stone_length = stone_size * random_between(&random, 0.65f, 1.35f);
				float gone = clamp_float(recipe->ruin, 0.0f, 1.0f) * smooth_step(0.25f, 1.0f, up) * 1.3f;
				vec_t point;
				float yaw;
				stone_t *stone;
				float depth = thickness / (float)across;
				float out = across == 2 ? (side == 0 ? -0.25f : 0.25f) * thickness : 0.0f;

				if (ring)
				{
					stone_length = minimum_of(stone_length, total - along + stone_size * 0.05f);
				}
				else
				{
					stone_length = minimum_of(stone_length, total - along);
				}
				if (stone_length < stone_size * 0.25f)
				{
					break;
				}
				if (random_unit(&random) < gone)
				{
					along += stone_length;
					continue;
				}
				wall_line(recipe, along + stone_length * 0.5f, &point, &yaw);
				stone = &scene.stones[scene.count++];
				// (a little bigger than its place: the stones grown into one
				// another, their rounded edges the joints)
				stone_make(stone, &stone_recipe, vec(stone_length * 0.55f, course_height * 0.56f, depth * random_between(&random, 0.47f, 0.53f)),
					&random, 1.0f);
				stone_turn(stone, yaw + random_between(&random, -0.07f, 0.07f), random_between(&random, -0.05f, 0.05f),
					random_between(&random, -0.06f, 0.06f));
				// Out from the line (a ring: out from its middle)
				stone->center = add(point, scale(stone->axes[2], out + random_between(&random, -0.04f, 0.04f) * depth));
				stone->center.y = y + course_height * 0.5f + random_between(&random, -0.02f, 0.02f) * course_height;
				along += stone_length + stone_size * random_between(&random, -0.02f, 0.03f);
			}
		}
		y += course_height;
		course++;
	}
	if (scene.count == 0)
	{
		free(scene.stones);
		prop_error("No stones: the wall is too small for them");
		return false;
	}
	ok = carve(&scene, recipe, stone_size, mesh);
	free(scene.stones);
	return ok;
}

// ---------------------------------------------------------------------------
// Fences: pieces of wood

typedef struct
{
	vec_t origin;                        // the middle of its foot
	vec_t axis;                          // along it (the grain)
	vec_t side_a;                        // its cross section's two axes
	vec_t side_b;
	float length;
	float half_a;                        // its cross section's half sizes
	float half_b;
	float point;                         // its far end pointed this much (meters, along side_a)
} piece_t;

// A face's triangle, its normal and tangent its own (flat)
static bool wood_triangle(prop_mesh_t *mesh, const vec_t corners[3], const float corner_uv[3][2], vec_t outward)
{
	vec_t p[3] = { corners[0], corners[1], corners[2] };
	float uv[3][2] = { { corner_uv[0][0], corner_uv[0][1] }, { corner_uv[1][0], corner_uv[1][1] }, { corner_uv[2][0], corner_uv[2][1] } };

	// Facing out (counter clockwise from outside)
	if (dot(cross(sub(p[1], p[0]), sub(p[2], p[0])), outward) < 0.0f)
	{
		p[1] = corners[2];
		p[2] = corners[1];
		uv[1][0] = corner_uv[2][0];
		uv[1][1] = corner_uv[2][1];
		uv[2][0] = corner_uv[1][0];
		uv[2][1] = corner_uv[1][1];
	}
	vec_t e1 = sub(p[1], p[0]);
	vec_t e2 = sub(p[2], p[0]);
	vec_t normal = cross(e1, e2);
	float du1 = uv[1][0] - uv[0][0];
	float dv1 = uv[1][1] - uv[0][1];
	float du2 = uv[2][0] - uv[0][0];
	float dv2 = uv[2][1] - uv[0][1];
	float determinant = du1 * dv2 - du2 * dv1;
	vec_t tangent;
	vec_t bitangent;
	float frame[4];
	uint32_t first = (uint32_t)mesh->vertex_count;

	if (dot(normal, normal) < 1e-16f)
	{
		return true;
	}
	normal = normalized(normal);
	if (fabsf(determinant) < 1e-12f)
	{
		tangent = normalized(cross(vec(0.0f, 1.0f, 0.0f), normal));
		bitangent = cross(normal, tangent);
	}
	else
	{
		tangent = scale(sub(scale(e1, dv2), scale(e2, dv1)), 1.0f / determinant);
		bitangent = scale(sub(scale(e2, du1), scale(e1, du2)), 1.0f / determinant);
	}
	tangent = normalized(sub(tangent, scale(normal, dot(normal, tangent))));
	frame[0] = tangent.x;
	frame[1] = tangent.y;
	frame[2] = tangent.z;
	// The bitangent up the picture (against V: the normal maps' green up,
	// OpenGL's way)
	frame[3] = dot(cross(normal, tangent), bitangent) < 0.0f ? 1.0f : -1.0f;
	for (int k = 0; k < 3; k++)
	{
		if (!mesh_vertex(mesh, p[k], normal, uv[k][0], uv[k][1], frame))
		{
			return false;
		}
	}
	return mesh_triangle(mesh, first, first + 1, first + 2);
}

// The cross section's corners, round it (counter clockwise seen from the
// far end): a, b; with a pointed end, the middle of the two wide sides too
static int piece_outline(const piece_t *piece, float outline[6][2])
{
	if (piece->point > 0.0f)
	{
		float corners[6][2] =
		{
			{ -piece->half_a, -piece->half_b }, { 0.0f, -piece->half_b }, { piece->half_a, -piece->half_b },
			{ piece->half_a, piece->half_b }, { 0.0f, piece->half_b }, { -piece->half_a, piece->half_b },
		};

		memcpy(outline, corners, sizeof(corners));
		return 6;
	}
	{
		float corners[4][2] =
		{
			{ -piece->half_a, -piece->half_b }, { piece->half_a, -piece->half_b }, { piece->half_a, piece->half_b }, { -piece->half_a, piece->half_b },
		};

		memcpy(outline, corners, sizeof(corners));
		return 4;
	}
}

// How far along a corner of the outline reaches (shorter towards the
// pointed end's sides)
static float piece_reach(const piece_t *piece, const float corner[2])
{
	return piece->length - (piece->point > 0.0f ? piece->point * fabsf(corner[0]) / maximum_of(piece->half_a, 1e-6f) : 0.0f);
}

static vec_t piece_point(const piece_t *piece, const float corner[2], float along)
{
	return add(piece->origin, add(scale(piece->axis, along), add(scale(piece->side_a, corner[0]), scale(piece->side_b, corner[1]))));
}

// A piece of wood: its sides along the grain from a random place of the
// texture's side part, its ends from one of its four end pictures
static bool wood_piece(prop_mesh_t *mesh, const piece_t *piece, float meters, random_t *random)
{
	float outline[6][2];
	int count = piece_outline(piece, outline);
	float around = 0.0f;
	float perimeter = 0.0f;
	float u_start = random_unit(random);
	float v_scale;
	float v_start;

	for (int k = 0; k < count; k++)
	{
		const float *a = outline[k];
		const float *b = outline[(k + 1) % count];

		perimeter += hypotf(b[0] - a[0], b[1] - a[1]);
	}
	// Round it within the side part (shrunk to fit if it is too thick)
	v_scale = minimum_of(1.0f / meters, (WOOD_SIDE_PART - 0.02f) / perimeter);
	v_start = random_between(random, 0.01f, maximum_of(WOOD_SIDE_PART - 0.01f - perimeter * v_scale, 0.011f));
	for (int k = 0; k < count; k++)
	{
		const float *a = outline[k];
		const float *b = outline[(k + 1) % count];
		float side = hypotf(b[0] - a[0], b[1] - a[1]);
		float reach_a = piece_reach(piece, a);
		float reach_b = piece_reach(piece, b);
		vec_t p0 = piece_point(piece, a, 0.0f);
		vec_t p1 = piece_point(piece, b, 0.0f);
		vec_t p2 = piece_point(piece, b, reach_b);
		vec_t p3 = piece_point(piece, a, reach_a);
		float v0 = v_start + around * v_scale;
		float v1 = v_start + (around + side) * v_scale;
		// (the texture's V runs down its rows: the side part from the top)
		vec_t first[3] = { p0, p1, p2 };
		vec_t second[3] = { p0, p2, p3 };
		float first_uv[3][2] = { { u_start, v0 }, { u_start, v1 }, { u_start + reach_b / meters, v1 } };
		float second_uv[3][2] = { { u_start, v0 }, { u_start + reach_b / meters, v1 }, { u_start + reach_a / meters, v0 } };

		vec_t outward = add(scale(piece->side_a, (a[0] + b[0]) * 0.5f), scale(piece->side_b, (a[1] + b[1]) * 0.5f));

		if (!wood_triangle(mesh, first, first_uv, outward) || !wood_triangle(mesh, second, second_uv, outward))
		{
			return false;
		}
		around += side;
	}
	// The two ends: the foot, the top (a pointed top: fanned from the first
	// middle corner, which keeps its two slopes flat)
	{
		float largest = maximum_of(piece->half_a, piece->half_b);

		for (int end = 0; end < 2; end++)
		{
			int picture = (int)(random_unit(random) * 3.999f);
			float centre_u = ((float)picture + 0.5f) * 0.25f;
			float centre_v = WOOD_SIDE_PART + (1.0f - WOOD_SIDE_PART) * 0.5f;
			float spread = 0.25f * 0.44f / maximum_of(largest, 1e-6f);
			int fan = piece->point > 0.0f && end == 1 ? 1 : 0;

			for (int k = 1; k < count - 1; k++)
			{
				int corners[3] = { fan, (fan + k) % count, (fan + k + 1) % count };
				vec_t p[3];
				float uv[3][2];

				for (int c = 0; c < 3; c++)
				{
					const float *corner = outline[corners[c]];

					p[c] = piece_point(piece, corner, end == 0 ? 0.0f : piece_reach(piece, corner));
					uv[c][0] = centre_u + corner[0] * spread;
					uv[c][1] = centre_v + corner[1] * spread;
				}
				// (the foot faces back along it)
				if (!wood_triangle(mesh, p, uv, end == 0 ? scale(piece->axis, -1.0f) : piece->axis))
				{
					return false;
				}
			}
		}
	}
	return true;
}

// A piece along a direction, its cross section's a axis as near level (or,
// standing, along x) as it can be
static piece_t piece_along(vec_t origin, vec_t axis, float length, float half_a, float half_b, float point)
{
	piece_t piece;
	vec_t reference = fabsf(axis.y) > 0.9f ? vec(1.0f, 0.0f, 0.0f) : vec(0.0f, 1.0f, 0.0f);

	piece.origin = origin;
	piece.axis = normalized(axis);
	piece.side_b = normalized(cross(piece.axis, reference));
	// (standing: a along x, b across; lying: a up, b across)
	piece.side_a = normalized(cross(piece.side_b, piece.axis));
	piece.length = length;
	piece.half_a = half_a;
	piece.half_b = half_b;
	piece.point = point;
	return piece;
}

static vec_t leaning(vec_t axis, float amount, random_t *random)
{
	float toward = random_between(random, 0.0f, 2.0f * PROP_PI);

	return normalized(add(axis, vec(cosf(toward) * amount, 0.0f, sinf(toward) * amount)));
}

static bool grow_fence(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	random_t random;
	float length = maximum_of(recipe->fence_length, 0.3f);
	float height = maximum_of(recipe->fence_height, 0.2f);
	float wear = clamp_float(recipe->wear, 0.0f, 1.0f);
	int posts = (int)roundf(length / maximum_of(recipe->post_spacing, 0.2f)) + 1;
	float post_half = maximum_of(recipe->post_thickness, 0.02f) * 0.5f;
	float rail_half_height = maximum_of(recipe->rail_height, 0.01f) * 0.5f;
	float rail_half_depth = maximum_of(recipe->rail_depth, 0.01f) * 0.5f;
	float meters = maximum_of(recipe->texture_meters, 0.1f);
	float sink = maximum_of(recipe->sink, 0.0f);
	int rails = recipe->rails < 0 ? 0 : (recipe->rails > 6 ? 6 : recipe->rails);
	float post_x[256];
	float post_top[256];

	random_seed(&random, recipe->seed);
	posts = posts < 2 ? 2 : (posts > 256 ? 256 : posts);
	for (int p = 0; p < posts; p++)
	{
		float top = height * (1.0f + random_between(&random, -0.04f, 0.04f) * (0.3f + wear));
		vec_t axis = leaning(vec(0.0f, 1.0f, 0.0f), random_between(&random, 0.0f, 0.1f) * wear, &random);
		piece_t post;

		post_x[p] = -length * 0.5f + length * (float)p / (float)(posts - 1);
		post_top[p] = top;
		post = piece_along(vec(post_x[p], -sink, 0.0f), axis, top + sink + (recipe->picket_spacing > 0.0f ? 0.0f : 0.04f), post_half,
			post_half, recipe->picket_spacing > 0.0f ? 0.0f : post_half * 0.6f);
		if (!wood_piece(mesh, &post, meters, &random))
		{
			prop_error("No memory");
			return false;
		}
	}
	// The rails, from post to post, on their front
	for (int p = 0; p + 1 < posts; p++)
	{
		for (int r = 0; r < rails; r++)
		{
			float at = rails == 1 ? 0.62f : 0.22f + 0.6f * (float)r / (float)(rails - 1);
			float y = minimum_of(post_top[p], post_top[p + 1]) * at + random_between(&random, -0.03f, 0.03f) * wear;
			float droop = random_between(&random, -0.06f, 0.06f) * wear;
			vec_t start = vec(post_x[p] - post_half * 0.6f, y - droop, post_half + rail_half_depth);
			vec_t end = vec(post_x[p + 1] + post_half * 0.6f, y + droop, post_half + rail_half_depth);
			piece_t rail;

			// Worn: now and then one fallen off
			if (rails > 1 && random_unit(&random) < wear * 0.12f)
			{
				continue;
			}
			rail = piece_along(start, sub(end, start), length_of(sub(end, start)), rail_half_height, rail_half_depth, 0.0f);
			if (!wood_piece(mesh, &rail, meters, &random))
			{
				prop_error("No memory");
				return false;
			}
		}
	}
	// The pickets, on the rails' front
	if (recipe->picket_spacing > 0.01f && rails > 0)
	{
		float spacing = recipe->picket_spacing;
		float half_width = clamp_float(recipe->picket_width, 0.01f, spacing) * 0.5f;
		float half_thickness = 0.011f;
		float z = post_half + rail_half_depth * 2.0f + half_thickness;

		for (float x = -length * 0.5f + spacing * 0.5f; x < length * 0.5f; x += spacing)
		{
			float top = height * random_between(&random, 0.97f, 1.02f) + recipe->picket_point * 0.5f;
			vec_t axis = leaning(vec(0.0f, 1.0f, 0.0f), random_between(&random, 0.0f, 0.06f) * wear, &random);
			piece_t picket;

			if (random_unit(&random) < wear * 0.08f)
			{
				continue;
			}
			picket = piece_along(vec(x, 0.04f, z), axis, top - 0.04f, half_width, half_thickness, maximum_of(recipe->picket_point, 0.0f));
			if (!wood_piece(mesh, &picket, meters, &random))
			{
				prop_error("No memory");
				return false;
			}
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Barrels, tubs, buckets: staves of wood round a bulging profile, iron
// hoops round them, a lid of boards. Every level of detail made again with
// fewer rows and segments (the same staves, the same hoops: each its own
// random numbers, the same at every level)

typedef struct
{
	int rows;                            // along a stave
	int columns;                         // across it
	bool sides;                          // the staves' sides (their joints, seen through the gaps)
	int hoop_segments;                   // round a hoop
	int handle_segments;                 // along a bucket's handle
} barrel_detail_t;

static const barrel_detail_t barrel_details[4] =
{
	{ 10, 2, true, 36, 16 },
	{ 5, 1, true, 24, 8 },
	{ 3, 1, false, 16, 5 },
	{ 2, 1, false, 12, 3 },
};

typedef struct
{
	float height;
	float belly;                         // radius at its middle
	float end;                           // radius at its ends
	float thickness;                     // a stave's
	float meters;                        // the wood's texture: a repeat along
	float wear;
	bool open;                           // no lid: its inside shows
	float bottom_top;                    // the bottom's top (its boards'), and the lid's
	float lid_top;
} barrel_shape_t;

// Its radius at a height, and how fast that changes with the height
static float barrel_radius(const barrel_shape_t *barrel, float y, float *slope_out)
{
	float s = 2.0f * y / barrel->height - 1.0f;

	if (slope_out != NULL)
	{
		*slope_out = (barrel->belly - barrel->end) * -2.0f * s * 2.0f / barrel->height;
	}
	return barrel->end + (barrel->belly - barrel->end) * (1.0f - s * s);
}

// A grid of vertices (rows x columns, row major) into the mesh, its
// triangles facing as its normals say; its tangents along U (from the grid
// itself), the bitangent up the picture as wood_triangle's
static bool wood_sheet(prop_mesh_t *mesh, int rows, int columns, const vec_t *points, const vec_t *normals, const float (*uvs)[2])
{
	uint32_t base = (uint32_t)mesh->vertex_count;

	for (int r = 0; r < rows; r++)
	{
		for (int c = 0; c < columns; c++)
		{
			int here = r * columns + c;
			int r0 = r > 0 ? r - 1 : r;
			int r1 = r < rows - 1 ? r + 1 : r;
			int c0 = c > 0 ? c - 1 : c;
			int c1 = c < columns - 1 ? c + 1 : c;
			vec_t normal = normals[here];
			// Which way U and V go across the grid here
			float du_rows = uvs[r1 * columns + c][0] - uvs[r0 * columns + c][0];
			float du_columns = uvs[r * columns + c1][0] - uvs[r * columns + c0][0];
			vec_t along_rows = sub(points[r1 * columns + c], points[r0 * columns + c]);
			vec_t along_columns = sub(points[r * columns + c1], points[r * columns + c0]);
			vec_t tangent = fabsf(du_rows) >= fabsf(du_columns) ? scale(along_rows, du_rows >= 0.0f ? 1.0f : -1.0f)
				: scale(along_columns, du_columns >= 0.0f ? 1.0f : -1.0f);
			vec_t across = fabsf(du_rows) >= fabsf(du_columns) ? along_columns : along_rows;
			float dv = fabsf(du_rows) >= fabsf(du_columns) ? uvs[r * columns + c1][1] - uvs[r * columns + c0][1]
				: uvs[r1 * columns + c][1] - uvs[r0 * columns + c][1];
			float frame[4];

			tangent = normalized(sub(tangent, scale(normal, dot(normal, tangent))));
			across = scale(across, dv >= 0.0f ? 1.0f : -1.0f);
			frame[0] = tangent.x;
			frame[1] = tangent.y;
			frame[2] = tangent.z;
			frame[3] = dot(cross(normal, tangent), across) < 0.0f ? 1.0f : -1.0f;
			if (!mesh_vertex(mesh, points[here], normal, uvs[here][0], uvs[here][1], frame))
			{
				return false;
			}
		}
	}
	for (int r = 0; r + 1 < rows; r++)
	{
		for (int c = 0; c + 1 < columns; c++)
		{
			uint32_t a = base + (uint32_t)(r * columns + c);
			uint32_t b = base + (uint32_t)((r + 1) * columns + c);
			uint32_t d = base + (uint32_t)(r * columns + c + 1);
			uint32_t e = base + (uint32_t)((r + 1) * columns + c + 1);
			vec_t face = cross(sub(points[(r + 1) * columns + c], points[r * columns + c]), sub(points[r * columns + c + 1], points[r * columns + c]));
			bool flip = dot(face, normals[r * columns + c]) < 0.0f;

			// (a, b, d's turn is the face's: as its normal, unless flipped)
			if (!(flip ? mesh_triangle(mesh, a, e, b) && mesh_triangle(mesh, a, d, e)
				: mesh_triangle(mesh, a, b, e) && mesh_triangle(mesh, a, e, d)))
			{
				return false;
			}
		}
	}
	return true;
}

// One stave, between two angles, from foot to top (its own push out from
// the profile, a worn one's)
static bool barrel_stave(prop_mesh_t *mesh, const barrel_shape_t *barrel, const barrel_detail_t *detail, float angle0, float angle1,
	float foot, float top, float push, random_t *random)
{
	int rows = detail->rows + 1;
	int columns = detail->columns + 1;
	vec_t points[11 * 3];
	vec_t normals[11 * 3];
	float uvs[11 * 3][2];
	float u_start = random_unit(random);
	float width = (angle1 - angle0) * barrel->belly;
	float v_start = random_between(random, 0.01f, maximum_of(WOOD_SIDE_PART - 0.02f - (width + barrel->thickness * 2.0f) / barrel->meters, 0.011f));
	int pictures[2] = { (int)(random_unit(random) * 3.999f), (int)(random_unit(random) * 3.999f) };

	// Outside, then inside: all of it in an open one; else what shows over
	// the lid and under the bottom (looking in past the lid's edge)
	for (int part = 0; part < (barrel->open ? 2 : 3); part++)
	{
		int side = part == 0 ? 0 : 1;
		float from = foot;
		float to = top;
		int part_rows = rows;

		if (side == 1 && !barrel->open)
		{
			from = part == 1 ? maximum_of(foot, barrel->lid_top - 0.03f) : foot;
			to = part == 1 ? top : minimum_of(top, barrel->bottom_top + 0.005f);
			part_rows = 2;
			if (to <= from)
			{
				continue;
			}
		}
		for (int r = 0; r < part_rows; r++)
		{
			float y = from + (to - from) * (float)r / (float)(part_rows - 1);
			float slope;
			float radius = barrel_radius(barrel, y, &slope) + push - (side == 1 ? barrel->thickness : 0.0f);

			for (int c = 0; c < columns; c++)
			{
				float angle = angle0 + (angle1 - angle0) * (float)c / (float)(columns - 1);
				vec_t out = normalized(vec(cosf(angle), -slope, sinf(angle)));

				points[r * columns + c] = vec(cosf(angle) * radius, y, sinf(angle) * radius);
				normals[r * columns + c] = side == 0 ? out : scale(out, -1.0f);
				uvs[r * columns + c][0] = u_start + y / barrel->meters;
				uvs[r * columns + c][1] = v_start + (float)c / (float)(columns - 1) * width / barrel->meters;
			}
		}
		if (!wood_sheet(mesh, part_rows, columns, points, normals, (const float (*)[2])uvs))
		{
			return false;
		}
	}
	// Its two sides, across its thickness (the joints)
	for (int side = 0; detail->sides && side < 2; side++)
	{
		float angle = side == 0 ? angle0 : angle1;
		vec_t facing = vec(-sinf(angle) * (side == 0 ? -1.0f : 1.0f), 0.0f, cosf(angle) * (side == 0 ? -1.0f : 1.0f));

		for (int r = 0; r < rows; r++)
		{
			float y = foot + (top - foot) * (float)r / (float)(rows - 1);
			float radius = barrel_radius(barrel, y, NULL) + push;

			for (int c = 0; c < 2; c++)
			{
				float at = radius - (c == 0 ? barrel->thickness : 0.0f);

				points[r * 2 + c] = vec(cosf(angle) * at, y, sinf(angle) * at);
				normals[r * 2 + c] = facing;
				uvs[r * 2 + c][0] = u_start + y / barrel->meters;
				uvs[r * 2 + c][1] = v_start + (width + (float)c * barrel->thickness) / barrel->meters;
			}
		}
		if (!wood_sheet(mesh, rows, 2, points, normals, (const float (*)[2])uvs))
		{
			return false;
		}
	}
	// Its ends: the end grain, from one of the end pictures
	for (int end = 0; end < 2; end++)
	{
		float y = end == 0 ? foot : top;
		float radius = barrel_radius(barrel, y, NULL) + push;
		float centre_u = ((float)pictures[end] + 0.5f) * 0.25f;
		float centre_v = WOOD_SIDE_PART + (1.0f - WOOD_SIDE_PART) * 0.5f;
		float spread = 0.25f * 0.44f / maximum_of(width * 0.5f, barrel->thickness);

		for (int c = 0; c + 1 < columns; c++)
		{
			float a0 = angle0 + (angle1 - angle0) * (float)c / (float)(columns - 1);
			float a1 = angle0 + (angle1 - angle0) * (float)(c + 1) / (float)(columns - 1);
			float middle = (angle0 + angle1) * 0.5f;
			vec_t corners[4] =
			{
				vec(cosf(a0) * radius, y, sinf(a0) * radius), vec(cosf(a1) * radius, y, sinf(a1) * radius),
				vec(cosf(a1) * (radius - barrel->thickness), y, sinf(a1) * (radius - barrel->thickness)),
				vec(cosf(a0) * (radius - barrel->thickness), y, sinf(a0) * (radius - barrel->thickness)),
			};
			float corner_uv[4][2];

			for (int k = 0; k < 4; k++)
			{
				float across = (k == 0 || k == 3 ? a0 - middle : a1 - middle) * radius;
				float depth = (k < 2 ? 0.5f : -0.5f) * barrel->thickness;

				corner_uv[k][0] = centre_u + across * spread;
				corner_uv[k][1] = centre_v + depth * spread;
			}
			{
				vec_t first[3] = { corners[0], corners[1], corners[2] };
				vec_t second[3] = { corners[0], corners[2], corners[3] };
				float first_uv[3][2] = { { corner_uv[0][0], corner_uv[0][1] }, { corner_uv[1][0], corner_uv[1][1] }, { corner_uv[2][0], corner_uv[2][1] } };
				float second_uv[3][2] = { { corner_uv[0][0], corner_uv[0][1] }, { corner_uv[2][0], corner_uv[2][1] }, { corner_uv[3][0], corner_uv[3][1] } };
				vec_t facing = vec(0.0f, end == 0 ? -1.0f : 1.0f, 0.0f);

				if (!wood_triangle(mesh, first, first_uv, facing) || !wood_triangle(mesh, second, second_uv, facing))
				{
					return false;
				}
			}
		}
	}
	return true;
}

// A flat board of a lid (the grain along z), its outline in x, z (convex,
// counter clockwise from above), between two heights
static bool wood_slab(prop_mesh_t *mesh, const float (*outline)[2], int count, float bottom, float top, float meters, random_t *random)
{
	float u_start = random_unit(random);
	float v_start = random_between(random, 0.05f, WOOD_SIDE_PART - 0.3f);

	for (int face = 0; face < 2; face++)
	{
		float y = face == 0 ? top : bottom;
		vec_t facing = vec(0.0f, face == 0 ? 1.0f : -1.0f, 0.0f);

		for (int k = 1; k + 1 < count; k++)
		{
			int corner_indices[3] = { 0, k, k + 1 };
			vec_t corners[3];
			float uv[3][2];

			for (int c = 0; c < 3; c++)
			{
				const float *corner = outline[corner_indices[c]];

				corners[c] = vec(corner[0], y, corner[1]);
				uv[c][0] = u_start + corner[1] / meters;
				uv[c][1] = v_start + corner[0] / meters * 0.5f + 0.12f;
			}
			if (!wood_triangle(mesh, corners, uv, facing))
			{
				return false;
			}
		}
	}
	for (int k = 0; k < count; k++)
	{
		const float *a = outline[k];
		const float *b = outline[(k + 1) % count];
		vec_t facing = normalized(vec(b[1] - a[1], 0.0f, -(b[0] - a[0])));
		vec_t first[3] = { vec(a[0], bottom, a[1]), vec(b[0], bottom, b[1]), vec(b[0], top, b[1]) };
		vec_t second[3] = { vec(a[0], bottom, a[1]), vec(b[0], top, b[1]), vec(a[0], top, a[1]) };
		float run = hypotf(b[0] - a[0], b[1] - a[1]);
		float first_uv[3][2] = { { u_start, v_start }, { u_start + run / meters, v_start }, { u_start + run / meters, v_start + (top - bottom) / meters } };
		float second_uv[3][2] = { { u_start, v_start }, { u_start + run / meters, v_start + (top - bottom) / meters }, { u_start, v_start + (top - bottom) / meters } };

		// (outward: the outline goes counter clockwise seen from above)
		if (dot(facing, vec((a[0] + b[0]) * 0.5f, 0.0f, (a[1] + b[1]) * 0.5f)) < 0.0f)
		{
			facing = scale(facing, -1.0f);
		}
		if (!wood_triangle(mesh, first, first_uv, facing) || !wood_triangle(mesh, second, second_uv, facing))
		{
			return false;
		}
	}
	return true;
}

// A lid (or a bottom) of boards inside the staves, at a height
static bool barrel_lid(prop_mesh_t *mesh, const barrel_shape_t *barrel, float y, float board_thickness, random_t *random)
{
	float inner = barrel_radius(barrel, y, NULL) - barrel->thickness + 0.002f;
	int boards = (int)roundf(2.0f * inner / 0.13f);
	float outline[6][2];

	boards = boards < 2 ? 2 : (boards > 8 ? 8 : boards);
	for (int b = 0; b < boards; b++)
	{
		float x0 = -inner + 2.0f * inner * (float)b / (float)boards + 0.002f;
		float x1 = -inner + 2.0f * inner * (float)(b + 1) / (float)boards - 0.002f;
		float xs[3] = { x0, (x0 + x1) * 0.5f, x1 };
		float lift = random_between(random, -0.004f, 0.004f) * (0.3f + barrel->wear);

		// The circle's segment between x0 and x1: three points along each side
		for (int k = 0; k < 3; k++)
		{
			float half = sqrtf(maximum_of(inner * inner - xs[k] * xs[k], 0.0f)) * 0.995f;

			outline[k][0] = xs[k];
			outline[k][1] = -half;
			outline[5 - k][0] = xs[k];
			outline[5 - k][1] = half;
		}
		if (!wood_slab(mesh, (const float (*)[2])outline, 6, y - board_thickness + lift, y + lift, barrel->meters, random))
		{
			return false;
		}
	}
	return true;
}

// An iron hoop round it at a height (its middle), this wide and thick
static bool barrel_hoop(prop_mesh_t *mesh, const barrel_shape_t *barrel, float y, float width, float thickness, int segments)
{
	float meters = 0.5f;
	int columns = segments + 1;
	vec_t points[2 * 64];
	vec_t normals[2 * 64];
	float uvs[2 * 64][2];

	columns = columns > 64 ? 64 : columns;
	// Its outside, then its two edges
	for (int r = 0; r < 2; r++)
	{
		float at = y + (r == 0 ? -0.5f : 0.5f) * width;
		float slope;
		// (out round its corners: a few segments' flat sides would sink
		// into the staves)
		float radius = (barrel_radius(barrel, at, &slope) + thickness) / cosf(PROP_PI / (float)segments);

		for (int c = 0; c < columns; c++)
		{
			float angle = 2.0f * PROP_PI * (float)c / (float)(columns - 1);

			points[r * columns + c] = vec(cosf(angle) * radius, at, sinf(angle) * radius);
			normals[r * columns + c] = normalized(vec(cosf(angle), -slope, sinf(angle)));
			uvs[r * columns + c][0] = angle * radius / meters;
			uvs[r * columns + c][1] = (float)r * width / meters;
		}
	}
	if (!wood_sheet(mesh, 2, columns, points, normals, (const float (*)[2])uvs))
	{
		return false;
	}
	for (int edge = 0; edge < 2; edge++)
	{
		float at = y + (edge == 0 ? -0.5f : 0.5f) * width;
		float radius = barrel_radius(barrel, at, NULL);

		for (int r = 0; r < 2; r++)
		{
			for (int c = 0; c < columns; c++)
			{
				float angle = 2.0f * PROP_PI * (float)c / (float)(columns - 1);
				float here = (radius + (r == 0 ? -0.002f : thickness)) / (r == 0 ? 1.0f : cosf(PROP_PI / (float)segments));

				points[r * columns + c] = vec(cosf(angle) * here, at, sinf(angle) * here);
				normals[r * columns + c] = vec(0.0f, edge == 0 ? -1.0f : 1.0f, 0.0f);
				uvs[r * columns + c][0] = angle * radius / meters;
				uvs[r * columns + c][1] = 0.3f + (float)r * thickness / meters;
			}
		}
		if (!wood_sheet(mesh, 2, columns, points, normals, (const float (*)[2])uvs))
		{
			return false;
		}
	}
	return true;
}

// A bucket's handle: an iron bar bent over its top, from side to side
static bool barrel_handle(prop_mesh_t *mesh, const barrel_shape_t *barrel, int segments)
{
	float radius = barrel_radius(barrel, barrel->height, NULL) + 0.012f;
	float bar = 0.006f;
	int rows = segments + 1;
	vec_t points[17 * 7];
	vec_t normals[17 * 7];
	float uvs[17 * 7][2];

	rows = rows > 17 ? 17 : rows;
	for (int r = 0; r < rows; r++)
	{
		// From one side (its ear, a little below the top) over to the other
		float turn = PROP_PI * (float)r / (float)(rows - 1);
		vec_t centre = vec(cosf(turn) * radius, barrel->height - 0.03f + sinf(turn) * radius * 0.9f, 0.0f);
		vec_t along = normalized(vec(-sinf(turn) * radius, cosf(turn) * radius * 0.9f, 0.0f));
		vec_t side = vec(0.0f, 0.0f, 1.0f);
		vec_t up = cross(side, along);

		for (int c = 0; c < 7; c++)
		{
			float around = 2.0f * PROP_PI * (float)c / 6.0f;
			vec_t out = add(scale(up, cosf(around)), scale(side, sinf(around)));

			points[r * 7 + c] = add(centre, scale(out, bar));
			normals[r * 7 + c] = out;
			uvs[r * 7 + c][0] = (float)r * 0.1f;
			uvs[r * 7 + c][1] = (float)c / 6.0f * 0.1f;
		}
	}
	return wood_sheet(mesh, rows, 7, points, normals, (const float (*)[2])uvs);
}

// Where the hoops go (of its height, from the foot), as many as asked
static int barrel_hoop_places(int count, float places_out[8])
{
	static const float from_ends[3] = { 0.07f, 0.27f, 0.15f };
	int placed = 0;

	count = count < 0 ? 0 : (count > 8 ? 8 : count);
	for (int k = 0; k < count / 2 && k < 3; k++)
	{
		places_out[placed++] = from_ends[k];
		places_out[placed++] = 1.0f - from_ends[k];
	}
	if ((count & 1) != 0 || placed < count)
	{
		places_out[placed++] = 0.5f;
	}
	return placed;
}

// How far off a level is: the profile's chords, the round's facets
static float barrel_error(const barrel_shape_t *barrel, const barrel_detail_t *detail, int staves)
{
	float profile = (barrel->belly - barrel->end) / (float)(detail->rows * detail->rows);
	float round = barrel->belly * (1.0f - cosf(PROP_PI / (float)(staves * detail->columns)));
	float hoops = barrel->belly * (1.0f - cosf(PROP_PI / (float)detail->hoop_segments));
	float joints = detail->sides ? 0.0f : barrel->thickness * 0.3f;

	return maximum_of(maximum_of(profile, round), maximum_of(hoops, joints));
}

// Lying on its side (its axis along x, its belly on the ground)
static void barrel_lie_down(prop_mesh_t *mesh, size_t first_vertex, const barrel_shape_t *barrel)
{
	for (size_t v = first_vertex; v < mesh->vertex_count; v++)
	{
		object_file_vertex_t *vertex = &mesh->vertices[v];
		float x = vertex->position[0];
		float y = vertex->position[1];
		float nx = vertex->normal[0];
		float ny = vertex->normal[1];
		float tx = vertex->tangent[0];
		float ty = vertex->tangent[1];

		// (turned about z: up becomes along x)
		vertex->position[0] = y - barrel->height * 0.5f;
		vertex->position[1] = -x + barrel->belly;
		vertex->normal[0] = ny;
		vertex->normal[1] = -nx;
		vertex->tangent[0] = ty;
		vertex->tangent[1] = -tx;
	}
}

static bool grow_barrel(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	barrel_shape_t barrel;
	int staves = recipe->staves < 6 ? 6 : (recipe->staves > 48 ? 48 : recipe->staves);
	float hoop_places[8];
	int hoop_count = barrel_hoop_places(recipe->hoops, hoop_places);
	float previous_error = 0.0f;
	prop_material_t *wood;
	prop_material_t *metal;

	barrel.height = maximum_of(recipe->barrel_height, 0.05f);
	barrel.belly = maximum_of(recipe->barrel_radius, 0.03f);
	barrel.end = clamp_float(recipe->barrel_end_radius, 0.02f, barrel.belly * 1.5f);
	barrel.thickness = clamp_float(recipe->stave_thickness, 0.004f, barrel.end * 0.5f);
	barrel.meters = maximum_of(recipe->texture_meters, 0.1f);
	barrel.wear = clamp_float(recipe->wear, 0.0f, 1.0f);
	barrel.open = recipe->lid == 0 || barrel.wear > 0.75f;
	barrel.bottom_top = barrel.height * 0.06f + 0.02f;
	barrel.lid_top = barrel.height - 0.025f;
	// The wood: every level, the same staves
	wood = material_begin(mesh, "wood");
	for (int level = 0; level < 4; level++)
	{
		const barrel_detail_t *detail = &barrel_details[level];
		size_t first_vertex = mesh->vertex_count;
		random_t random;

		for (int s = 0; s < staves; s++)
		{
			float span = 2.0f * PROP_PI / (float)staves;
			float gap = span * (0.025f + 0.04f * barrel.wear);
			float start = span * (float)s;

			random_seed(&random, recipe->seed * 7919u + (uint32_t)s * 104729u + 17u);
			{
				float foot = random_between(&random, 0.0f, 0.006f) * (0.3f + barrel.wear);
				float top = barrel.height - random_between(&random, 0.0f, 0.012f) * (0.3f + barrel.wear);
				float push = random_between(&random, -0.002f, 0.004f) * (0.3f + barrel.wear);
				// A broken one: staves gone, a few short
				bool gone = barrel.wear > 0.6f && random_unit(&random) < (barrel.wear - 0.6f) * 0.6f;
				bool short_one = barrel.wear > 0.6f && random_unit(&random) < (barrel.wear - 0.6f);

				if (gone)
				{
					continue;
				}
				if (short_one)
				{
					top = barrel.height * random_between(&random, 0.45f, 0.85f);
				}
				if (!barrel_stave(mesh, &barrel, detail, start + gap * 0.5f, start + span - gap * 0.5f, foot, top, push, &random))
				{
					return false;
				}
			}
		}
		random_seed(&random, recipe->seed * 31u + 5u);
		if (!barrel_lid(mesh, &barrel, barrel.bottom_top, 0.022f, &random)
			|| (!barrel.open && !barrel_lid(mesh, &barrel, barrel.lid_top, 0.022f, &random)))
		{
			return false;
		}
		if (recipe->lying)
		{
			barrel_lie_down(mesh, first_vertex, &barrel);
		}
		previous_error = maximum_of(previous_error, level > 0 ? barrel_error(&barrel, detail, staves) : 0.0f);
		if (level > 0)
		{
			mesh->lod_errors[level - 1] = previous_error;
		}
		material_level_done(mesh, wood, level);
	}
	// The iron: the hoops (and a bucket's handle)
	if (hoop_count == 0 && !recipe->handle)
	{
		return true;
	}
	metal = material_begin(mesh, "metal");
	metal->metallic = 1.0f;
	metal->roughness = 1.0f;
	for (int level = 0; level < 4; level++)
	{
		const barrel_detail_t *detail = &barrel_details[level];
		size_t first_vertex = mesh->vertex_count;

		for (int h = 0; h < hoop_count; h++)
		{
			random_t random;
			float y;

			random_seed(&random, recipe->seed * 6007u + (uint32_t)h * 7u + 3u);
			// Worn: slipped down a little
			y = hoop_places[h] * barrel.height - random_between(&random, 0.0f, 0.04f) * barrel.wear * barrel.height;
			if (!barrel_hoop(mesh, &barrel, y, maximum_of(recipe->hoop_width, 0.005f), maximum_of(recipe->hoop_thickness, 0.001f),
				detail->hoop_segments))
			{
				return false;
			}
		}
		if (recipe->handle && !barrel_handle(mesh, &barrel, detail->handle_segments))
		{
			return false;
		}
		if (recipe->lying)
		{
			barrel_lie_down(mesh, first_vertex, &barrel);
		}
		material_level_done(mesh, metal, level);
	}
	return true;
}

// ---------------------------------------------------------------------------
// A haystack, raked round its pole: a body of hay (triplanar) in a coat of
// locks hanging down it, course over course as a roof's reeds, cut out by
// their texture's alpha (potop_texture hay_locks: thick locks in its upper
// half, thin tufts in its lower), tufts standing out of it, its pole up
// through its top, sticks laid down from there against the wind, props
// leaned on it. After photographs from Maramures

#define HAY_PROFILE_COUNT 11
#define HAY_ARC_COUNT 64
#define HAY_LOCKS_METERS 1.0f            // the locks' texture across; a row of it half of that

// Its half width by its height (foot to top, shares of its widest): bellied
// as a bell, or drawn up narrow from its foot
static const float hay_bell[HAY_PROFILE_COUNT] = { 0.90f, 0.89f, 0.92f, 0.97f, 1.00f, 0.985f, 0.92f, 0.79f, 0.60f, 0.35f, 0.05f };
static const float hay_cone[HAY_PROFILE_COUNT] = { 1.00f, 0.985f, 0.95f, 0.89f, 0.81f, 0.71f, 0.60f, 0.48f, 0.35f, 0.21f, 0.04f };

typedef struct
{
	float radius;
	float height;
	float narrow;                        // 0: the bell .. 1: the cone
	float lumps;
	float lean[2];                       // how far its top is off its foot's middle (meters)
	uint32_t seed;
	float arc;                           // from its foot to its top, over its side (meters)
	float heights[HAY_ARC_COUNT + 1];    // its height by the share of that way (0..1)
} haystack_t;

typedef struct
{
	int body_columns;
	int body_rows;
	float body_inset;                    // the body in under the locks by so much (meters; below 0: out to their middle)
	float course;                        // meters from a course of locks to the next (0: none)
	int course_columns;
	int course_rows;
	int tufts;                           // tufts a square meter
	float tuft_size;
	int pole_sides;
	float error;                         // about how far off it is (meters)
} haystack_detail_t;

static const haystack_detail_t haystack_details[4] =
{
	{ 40, 22, 0.03f, 0.13f, 44, 3, 34, 1.0f, 8, 0.0f },
	{ 28, 14, 0.05f, 0.22f, 28, 2, 13, 1.35f, 6, 0.02f },
	{ 18, 9, 0.09f, 0.27f, 18, 1, 0, 0.0f, 5, 0.05f },
	{ 12, 7, 0.12f, 0.32f, 12, 1, 0, 0.0f, 3, 0.10f },
};

static float hay_profile(const float *profile, float share)
{
	float at = clamp_float(share, 0.0f, 1.0f) * (float)(HAY_PROFILE_COUNT - 1);
	int k = (int)at < HAY_PROFILE_COUNT - 2 ? (int)at : HAY_PROFILE_COUNT - 2;
	float t = at - (float)k;
	float before = profile[k > 0 ? k - 1 : 0];
	float after = profile[k + 2 < HAY_PROFILE_COUNT ? k + 2 : HAY_PROFILE_COUNT - 1];
	float in = 0.5f * (profile[k + 1] - before);
	float out = 0.5f * (after - profile[k]);

	// (a smooth curve through them)
	return profile[k] + t * (in + t * (3.0f * (profile[k + 1] - profile[k]) - 2.0f * in - out + t * (2.0f * (profile[k] - profile[k + 1]) + in + out)));
}

static float hay_width(const haystack_t *hay, float share)
{
	return hay->radius * lerp(hay_profile(hay_bell, share), hay_profile(hay_cone, share), hay->narrow);
}

static void haystack_make(haystack_t *hay, const prop_recipe_t *recipe)
{
	enum { STEPS = 512 };
	float along[STEPS + 1];
	int k = 0;
	random_t random;
	float toward;

	random_seed(&random, recipe->seed * 5381u + 77u);
	hay->radius = maximum_of(recipe->hay_radius, 0.1f);
	hay->height = maximum_of(recipe->hay_height, 0.1f);
	hay->narrow = clamp_float(recipe->hay_narrow, 0.0f, 1.0f);
	hay->lumps = clamp_float(recipe->lumps, 0.0f, 1.0f);
	hay->seed = recipe->seed;
	toward = random_between(&random, 0.0f, 2.0f * PROP_PI);
	hay->lean[0] = cosf(toward) * hay->lumps * hay->height * 0.06f;
	hay->lean[1] = sinf(toward) * hay->lumps * hay->height * 0.06f;
	along[0] = 0.0f;
	for (int s = 1; s <= STEPS; s++)
	{
		float share = (float)s / (float)STEPS;

		along[s] = along[s - 1] + hypotf(hay->height / (float)STEPS, hay_width(hay, share) - hay_width(hay, share - 1.0f / (float)STEPS));
	}
	hay->arc = along[STEPS];
	for (int a = 0; a <= HAY_ARC_COUNT; a++)
	{
		float want = hay->arc * (float)a / (float)HAY_ARC_COUNT;

		while (k < STEPS - 1 && along[k + 1] < want)
		{
			k++;
		}
		hay->heights[a] = ((float)k + clamp_float((want - along[k]) / maximum_of(along[k + 1] - along[k], 1e-6f), 0.0f, 1.0f)) / (float)STEPS;
	}
}

// A point of its side: round it, up along it from its foot (meters; under
// its foot straight down)
static vec_t hay_point(const haystack_t *hay, float angle, float up)
{
	float at = clamp_float(up / hay->arc, 0.0f, 1.0f) * (float)HAY_ARC_COUNT;
	int k = (int)at < HAY_ARC_COUNT - 1 ? (int)at : HAY_ARC_COUNT - 1;
	float share = lerp(hay->heights[k], hay->heights[k + 1], at - (float)k);
	float width = hay_width(hay, share);
	vec_t way = vec(cosf(angle), 0.0f, sinf(angle));
	float height = share * hay->height;
	float broad = noise3(vec(way.x * 1.1f, height * 0.7f, way.z * 1.1f), hay->seed * 13u + 5u);
	float fine = noise3(vec(way.x * 3.1f, height * 1.9f, way.z * 3.1f), hay->seed * 13u + 6u);
	float lump = 1.0f + hay->lumps * (0.30f * broad + 0.16f * fine) * (1.0f - 0.7f * share);
	float lean = share * share;

	return vec(way.x * width * lump + hay->lean[0] * lean, height + minimum_of(up, 0.0f), way.z * width * lump + hay->lean[1] * lean);
}

static vec_t hay_normal(const haystack_t *hay, float angle, float up)
{
	float inside = clamp_float(up, 0.05f, hay->arc - 0.05f);
	vec_t round_it = sub(hay_point(hay, angle + 0.05f, inside), hay_point(hay, angle - 0.05f, inside));
	vec_t up_it = sub(hay_point(hay, angle, inside + 0.05f), hay_point(hay, angle, inside - 0.05f));

	return normalized(cross(up_it, round_it));
}

// The hay itself: closed, a bottom under it (it may be tipped over)
static bool hay_body(prop_mesh_t *mesh, const haystack_t *hay, const haystack_detail_t *detail)
{
	uint32_t base = (uint32_t)mesh->vertex_count;
	int columns = detail->body_columns;
	int rows = detail->body_rows;

	for (int r = 0; r <= rows; r++)
	{
		float up = hay->arc * (float)r / (float)rows;

		for (int c = 0; c < columns; c++)
		{
			float angle = 2.0f * PROP_PI * (float)c / (float)columns;
			vec_t normal = hay_normal(hay, angle, up);
			vec_t point = sub(hay_point(hay, angle, up), scale(normal, detail->body_inset * minimum_of(1.0f, 4.0f * (1.0f - (float)r / (float)rows))));
			// (no crevices, no edges; less sky down by the ground)
			float weathering[4] = { 0.0f, 0.0f, 0.55f + 0.45f * smooth_step(0.0f, 0.5f, point.y / hay->height), 1.0f };

			point.y = maximum_of(point.y, 0.0f);
			if (!mesh_vertex(mesh, point, normal, 0.0f, 0.0f, weathering))
			{
				return false;
			}
		}
	}
	for (int r = 0; r < rows; r++)
	{
		for (int c = 0; c < columns; c++)
		{
			uint32_t a = base + (uint32_t)(r * columns + c);
			uint32_t b = base + (uint32_t)(r * columns + (c + 1) % columns);
			uint32_t above_a = a + (uint32_t)columns;
			uint32_t above_b = b + (uint32_t)columns;

			if (!mesh_triangle(mesh, a, above_a, above_b) || !mesh_triangle(mesh, a, above_b, b))
			{
				return false;
			}
		}
	}
	for (int end = 0; end < 2; end++)
	{
		uint32_t ring = base + (uint32_t)(end == 0 ? 0 : rows * columns);
		uint32_t middle = (uint32_t)mesh->vertex_count;
		float weathering[4] = { 0.0f, 0.0f, (float)end, 1.0f };
		vec_t normal = vec(0.0f, end == 0 ? -1.0f : 1.0f, 0.0f);

		if (!mesh_vertex(mesh, vec(end == 0 ? 0.0f : hay->lean[0], end == 0 ? 0.0f : hay->height, end == 0 ? 0.0f : hay->lean[1]), normal, 0.0f, 0.0f, weathering))
		{
			return false;
		}
		for (int c = 0; c < columns; c++)
		{
			vec_t p = vertex_position(mesh, ring + (uint32_t)c);

			if (!mesh_vertex(mesh, p, normal, 0.0f, 0.0f, weathering))
			{
				return false;
			}
		}
		for (int c = 0; c < columns; c++)
		{
			uint32_t a = middle + 1 + (uint32_t)c;
			uint32_t b = middle + 1 + (uint32_t)((c + 1) % columns);

			if (!(end == 0 ? mesh_triangle(mesh, middle, a, b) : mesh_triangle(mesh, middle, b, a)))
			{
				return false;
			}
		}
	}
	return true;
}

// Its coat: courses of locks round it, from its foot up, each one's root
// under the next one's, its foot standing off a little
static bool hay_courses(prop_mesh_t *mesh, const haystack_t *hay, const haystack_detail_t *detail, float shaggy)
{
	enum { MOST_COLUMNS = 64, MOST_ROWS = 4 };
	static vec_t points[(MOST_ROWS + 1) * (MOST_COLUMNS + 1)];
	static vec_t normals[(MOST_ROWS + 1) * (MOST_COLUMNS + 1)];
	static float uvs[(MOST_ROWS + 1) * (MOST_COLUMNS + 1)][2];
	float row_meters = HAY_LOCKS_METERS * 0.5f;
	int columns = detail->course_columns;
	int rows = detail->course_rows;
	float root = 0.16f;
	bool last = false;
	random_t random;

	random_seed(&random, hay->seed * 911u + 3u);
	while (!last)
	{
		float top = minimum_of(root, hay->arc);
		// (as many stalks round it as it is wide there, between its root and its foot)
		vec_t wide = hay_point(hay, 0.0f, top - row_meters * 0.5f);
		vec_t across = hay_point(hay, PROP_PI, top - row_meters * 0.5f);
		float round_it = length_of(vec(wide.x - across.x, 0.0f, wide.z - across.z)) * PROP_PI / HAY_LOCKS_METERS;
		float repeats = maximum_of(1.0f, floorf(round_it + 0.5f));
		float shift = random_unit(&random);
		float phase = random_unit(&random) * 6.0f;
		// (down at the ground cut short, its roots left out)
		float reach = minimum_of(row_meters, top + 0.1f);

		last = root >= hay->arc;

		for (int r = 0; r <= rows; r++)
		{
			float down = (float)r / (float)rows;

			for (int c = 0; c <= columns; c++)
			{
				float angle = 2.0f * PROP_PI * (float)c / (float)columns;
				vec_t way = vec(cosf(angle), 0.0f, sinf(angle));
				float wave = noise3(vec(way.x * 2.3f + phase, phase, way.z * 2.3f), hay->seed * 17u + 9u);
				float lift = noise3(vec(way.x * 4.1f, phase * 3.0f, way.z * 4.1f + phase), hay->seed * 17u + 10u);
				float up = top - down * reach + (last ? 0.0f : 0.12f * wave);
				float turned = angle + 0.10f * noise3(vec(way.x * 1.7f + phase, 3.0f, way.z * 1.7f), hay->seed * 17u + 11u) * down;
				vec_t normal = hay_normal(hay, turned, up);
				float off = -0.012f + down * shaggy * (0.026f + 0.04f * lift);
				int here = r * (columns + 1) + c;

				points[here] = add(hay_point(hay, turned, maximum_of(up, -0.12f)), scale(normal, off));
				// (at its foot turned out over the ground)
				if (up < 0.1f)
				{
					points[here] = add(points[here], scale(vec(normal.x, 0.0f, normal.z), (0.1f - up) * 0.4f * shaggy));
				}
				normals[here] = normal;
				uvs[here][0] = shift + repeats * (float)c / (float)columns;
				uvs[here][1] = 0.492f - (1.0f - down) * reach * 0.976f;
			}
		}
		if (!wood_sheet(mesh, rows + 1, columns + 1, points, normals, (const float (*)[2])uvs))
		{
			return false;
		}
		root += detail->course * random_between(&random, 0.85f, 1.15f);
	}
	return true;
}

// Tufts out of it: cards of the texture's thin row, hanging away from it
static bool hay_tufts(prop_mesh_t *mesh, const haystack_t *hay, const haystack_detail_t *detail, float shaggy)
{
	int count = (int)((float)detail->tufts * 2.0f * PROP_PI * hay->radius * 0.8f * hay->arc * minimum_of(shaggy, 2.0f));
	random_t random;

	random_seed(&random, hay->seed * 1201u + 19u);
	for (int k = 0; k < count; k++)
	{
		float angle = random_between(&random, 0.0f, 2.0f * PROP_PI);
		float share = random_unit(&random);
		float width = random_between(&random, 0.10f, 0.26f) * detail->tuft_size;
		float reach = minimum_of(random_between(&random, 0.18f, 0.40f) * detail->tuft_size, 0.47f);
		float stray = random_unit(&random);
		// (most lie nearly flat on it, a few stand out)
		float out = 0.05f + 0.38f * stray * stray * stray;
		float aside = random_between(&random, -0.6f, 0.6f);
		float shift = random_unit(&random);
		float keep = random_unit(&random);
		float up;
		vec_t normal;
		vec_t round_it;
		vec_t down_it;
		vec_t root;
		vec_t way;
		vec_t side;
		vec_t points[4];
		vec_t normals[4];
		float uvs[4][2];

		// (as many a square meter up at its top as down at its foot)
		up = share * hay->arc;
		if (keep * hay->radius > hay_width(hay, hay->heights[(int)(share * (float)HAY_ARC_COUNT)]))
		{
			continue;
		}
		normal = hay_normal(hay, angle, up);
		round_it = normalized(cross(normal, vec(0.0f, 1.0f, 0.0f)));
		down_it = cross(normal, round_it);
		down_it = down_it.y > 0.0f ? scale(down_it, -1.0f) : down_it;
		root = sub(hay_point(hay, angle, up), scale(normal, 0.01f));
		way = normalized(add(down_it, add(scale(normal, out), scale(round_it, aside))));
		side = normalized(cross(way, normal));
		for (int c = 0; c < 4; c++)
		{
			float across = (c & 1) != 0 ? 0.5f : -0.5f;
			float along = c >= 2 ? 1.0f : 0.0f;

			points[c] = add(root, add(scale(side, across * width), scale(way, along * reach)));
			points[c].y = maximum_of(points[c].y, -0.1f);
			normals[c] = normal;
			uvs[c][0] = shift + (across + 0.5f) * width / HAY_LOCKS_METERS;
			// (its tips at the row's, its root somewhere up it)
			uvs[c][1] = along > 0.5f ? 0.985f : 0.985f - reach / HAY_LOCKS_METERS;
		}
		if (!wood_sheet(mesh, 2, 2, points, normals, (const float (*)[2])uvs))
		{
			return false;
		}
	}
	return true;
}

// A stick, a pole: round, a little crooked, its grain along U, closed ends
static bool hay_stick(prop_mesh_t *mesh, vec_t from, vec_t to, float thick_from, float thick_to, float crooked, int sides, float meters, random_t *random)
{
	enum { RINGS = 4, MOST_SIDES = 12 };
	vec_t points[(RINGS + 1) * (MOST_SIDES + 1)];
	vec_t normals[(RINGS + 1) * (MOST_SIDES + 1)];
	float uvs[(RINGS + 1) * (MOST_SIDES + 1)][2];
	piece_t piece = piece_along(from, sub(to, from), length_of(sub(to, from)), 1.0f, 1.0f, 0.0f);
	float bow = random_between(random, -crooked, crooked);
	float bow_across = random_between(random, -crooked, crooked);
	float shift_u = random_unit(random);
	float shift_v = random_unit(random);

	for (int r = 0; r <= RINGS; r++)
	{
		float share = (float)r / (float)RINGS;
		float bend = sinf(share * PROP_PI);
		vec_t middle = add(add(from, scale(piece.axis, piece.length * share)), add(scale(piece.side_a, bow * bend), scale(piece.side_b, bow_across * bend)));

		for (int s = 0; s <= sides; s++)
		{
			float angle = 2.0f * PROP_PI * (float)s / (float)sides;
			vec_t normal = add(scale(piece.side_a, cosf(angle)), scale(piece.side_b, sinf(angle)));
			int here = r * (sides + 1) + s;

			points[here] = add(middle, scale(normal, 0.5f * lerp(thick_from, thick_to, share)));
			normals[here] = normal;
			uvs[here][0] = shift_u + piece.length * share / meters;
			uvs[here][1] = shift_v + PROP_PI * thick_from * (float)s / (float)sides / meters;
		}
	}
	if (!wood_sheet(mesh, RINGS + 1, sides + 1, points, normals, (const float (*)[2])uvs))
	{
		return false;
	}
	for (int end = 0; end < 2; end++)
	{
		const vec_t *ring = &points[end == 0 ? 0 : RINGS * (sides + 1)];

		for (int s = 1; s + 1 < sides; s++)
		{
			vec_t corners[3] = { ring[0], ring[s], ring[s + 1] };
			float corner_uv[3][2];

			for (int c = 0; c < 3; c++)
			{
				corner_uv[c][0] = dot(sub(corners[c], ring[0]), piece.side_a) / meters;
				corner_uv[c][1] = dot(sub(corners[c], ring[0]), piece.side_b) / meters;
			}
			if (!wood_triangle(mesh, corners, (const float (*)[2])corner_uv, scale(piece.axis, end == 0 ? -1.0f : 1.0f)))
			{
				return false;
			}
		}
	}
	return true;
}

static bool grow_haystack(const prop_recipe_t *recipe, prop_mesh_t *mesh)
{
	haystack_t hay;
	float shaggy = clamp_float(recipe->hay_shaggy, 0.0f, 3.0f);
	float meters = 0.9f;                 // (the wood's texture)
	prop_material_t *material;

	haystack_make(&hay, recipe);
	material = material_begin(mesh, "hay");
	material->triplanar = true;
	for (int level = 0; level < 4; level++)
	{
		if (level > 0)
		{
			mesh->lod_errors[level - 1] = haystack_details[level].error;
		}
		if (!hay_body(mesh, &hay, &haystack_details[level]))
		{
			return false;
		}
		material_level_done(mesh, material, level);
	}
	material = material_begin(mesh, "locks");
	material->cut_out = true;
	material->lit_by_normals = true;
	for (int level = 0; level < 4; level++)
	{
		const haystack_detail_t *detail = &haystack_details[level];

		if ((detail->course > 0.0f && !hay_courses(mesh, &hay, detail, shaggy)) || (detail->tufts > 0 && !hay_tufts(mesh, &hay, detail, shaggy)))
		{
			return false;
		}
		material_level_done(mesh, material, level);
	}
	if (recipe->hay_pole <= 0.0f && recipe->hay_sticks <= 0 && recipe->hay_props <= 0)
	{
		return true;
	}
	material = material_begin(mesh, "wood");
	// (not in the way, nor in its solid shape: the hay is what stands there)
	material->passable = true;
	for (int level = 0; level < 4; level++)
	{
		const haystack_detail_t *detail = &haystack_details[level];
		vec_t top = vec(hay.lean[0], hay.height, hay.lean[1]);
		random_t random;

		random_seed(&random, recipe->seed * 3571u + 29u);
		if (recipe->hay_pole > 0.0f)
		{
			vec_t tip = add(top, vec(hay.lean[0] * 0.3f, recipe->hay_pole, hay.lean[1] * 0.3f));

			if (!hay_stick(mesh, add(top, vec(0.0f, -0.4f, 0.0f)), tip, 0.085f, 0.055f, 0.02f, detail->pole_sides, meters, &random))
			{
				return false;
			}
		}
		// The sticks: down its side from the pole, their tails past it
		for (int k = 0; k < recipe->hay_sticks && level < 3; k++)
		{
			float angle = 2.0f * PROP_PI * ((float)k + random_between(&random, -0.3f, 0.3f)) / (float)recipe->hay_sticks;
			float down = minimum_of(random_between(&random, 0.9f, 1.4f), hay.arc * 0.45f);
			float tail = random_between(&random, 0.05f, 0.5f);
			vec_t normal = hay_normal(&hay, angle, hay.arc - down);
			vec_t foot = add(hay_point(&hay, angle, hay.arc - down), scale(normal, 0.045f));
			vec_t knot = add(top, vec(cosf(angle) * 0.07f, 0.06f + 0.03f * (float)k, sinf(angle) * 0.07f));
			vec_t way = normalized(sub(knot, foot));

			if (!hay_stick(mesh, foot, add(knot, scale(way, tail)), 0.030f, 0.020f, 0.03f, detail->pole_sides > 5 ? 5 : detail->pole_sides, meters, &random))
			{
				return false;
			}
		}
		// The props: from the ground out from it, up into its side
		for (int k = 0; k < recipe->hay_props && level < 3; k++)
		{
			float angle = 2.0f * PROP_PI * ((float)k + random_between(&random, -0.3f, 0.3f)) / (float)recipe->hay_props + 0.6f;
			float up = hay.arc * random_between(&random, 0.20f, 0.30f);
			vec_t held = sub(hay_point(&hay, angle, up), scale(hay_normal(&hay, angle, up), 0.12f));
			vec_t foot = hay_point(&hay, angle, 0.0f);
			float out = random_between(&random, 0.35f, 0.6f);

			foot = add(foot, vec(cosf(angle) * out, -0.1f, sinf(angle) * out));
			if (!hay_stick(mesh, foot, held, 0.065f, 0.045f, 0.03f, detail->pole_sides > 6 ? 6 : detail->pole_sides, meters, &random))
			{
				return false;
			}
		}
		material_level_done(mesh, material, level);
	}
	return true;
}

// ---------------------------------------------------------------------------
// The stand-in textures

typedef struct
{
	const char *name;
	float base[3];                       // sRGB 0..1
	float second[3];
	float dark[3];
	float speckles;                      // 0..1
	float speckle_color[3];
	float layering;                      // bands
	float cracks;
	float bumps;                         // the normal map's strength
	float roughness;
	bool wood;
	float bands;                         // the layering's bands a repeat (0: 9), finer and wavier the more
	float stains;                        // iron's rust: patches, and runs down from them (0..1)
	float stain_color[3];
} style_t;

static const style_t styles[] =
{
	{ "granite", { 0.56f, 0.55f, 0.53f }, { 0.48f, 0.46f, 0.45f }, { 0.20f, 0.20f, 0.21f }, 0.8f, { 0.78f, 0.70f, 0.66f }, 0.0f, 0.25f, 1.0f, 0.75f, false, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	{ "sandstone", { 0.58f, 0.54f, 0.48f }, { 0.52f, 0.47f, 0.40f }, { 0.32f, 0.29f, 0.25f }, 0.15f, { 0.72f, 0.66f, 0.56f }, 0.8f, 0.2f, 0.8f, 0.85f, false, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	{ "slate", { 0.34f, 0.34f, 0.35f }, { 0.28f, 0.28f, 0.29f }, { 0.15f, 0.15f, 0.16f }, 0.0f, { 0.45f, 0.45f, 0.45f }, 0.6f, 0.45f, 0.9f, 0.6f, false, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	{ "limestone", { 0.74f, 0.72f, 0.66f }, { 0.64f, 0.62f, 0.56f }, { 0.38f, 0.37f, 0.33f }, 0.25f, { 0.55f, 0.52f, 0.47f }, 0.2f, 0.35f, 1.1f, 0.8f, false, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	{ "wood", { 0.47f, 0.39f, 0.30f }, { 0.38f, 0.30f, 0.22f }, { 0.20f, 0.15f, 0.11f }, 0.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.3f, 1.0f, 0.8f, true, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	{ "rusty_iron", { 0.30f, 0.19f, 0.12f }, { 0.42f, 0.24f, 0.11f }, { 0.11f, 0.09f, 0.08f }, 0.3f, { 0.50f, 0.30f, 0.14f }, 0.0f, 0.0f, 0.8f, 0.8f, false, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	{ "iron", { 0.22f, 0.22f, 0.23f }, { 0.17f, 0.17f, 0.18f }, { 0.08f, 0.08f, 0.09f }, 0.1f, { 0.36f, 0.26f, 0.18f }, 0.0f, 0.0f, 0.5f, 0.55f, false, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	{ "old_wood", { 0.55f, 0.53f, 0.49f }, { 0.43f, 0.41f, 0.38f }, { 0.19f, 0.18f, 0.17f }, 0.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, 0.6f, 1.3f, 0.9f, true, 0.0f, 0.0f, { 0.0f, 0.0f, 0.0f } },
	// A weathered sandstone's, the ledges': gray green, fine beds, rust
	{ "gray_sandstone", { 0.45f, 0.48f, 0.41f }, { 0.39f, 0.42f, 0.35f }, { 0.20f, 0.22f, 0.18f }, 0.0f, { 0.62f, 0.60f, 0.53f }, 0.7f, 0.15f, 0.9f, 0.88f,
		false, 24.0f, 0.4f, { 0.60f, 0.42f, 0.27f } },
};

static const style_t *style_find(const char *name)
{
	for (size_t s = 0; s < sizeof(styles) / sizeof(styles[0]); s++)
	{
		if (strcmp(styles[s].name, name) == 0)
		{
			return &styles[s];
		}
	}
	return NULL;
}

// Value noise in 2D that repeats every period cells (period: the cells
// across the texture)
static float tiling_noise(float x, float y, int period, uint32_t seed)
{
	float fx = floorf(x);
	float fy = floorf(y);
	int ix = (int)fx;
	int iy = (int)fy;
	float u = fade_curve(x - fx);
	float v = fade_curve(y - fy);
	float c[4];

	for (int k = 0; k < 4; k++)
	{
		int cx = ((ix + (k & 1)) % period + period) % period;
		int cy = ((iy + (k >> 1)) % period + period) % period;

		c[k] = (float)(hash_cell(cx, cy, 0, seed) & 0xFFFFu) / 65535.0f;
	}
	return lerp(lerp(c[0], c[1], u), lerp(c[2], c[3], u), v);
}

// 0..1, x and y 0..1 across the texture (it tiles)
static float tiling_fractal(float x, float y, int cells, int octaves, uint32_t seed)
{
	float sum = 0.0f;
	float amplitude = 0.5f;
	float total = 0.0f;

	for (int o = 0; o < octaves; o++)
	{
		sum += amplitude * tiling_noise(x * (float)cells, y * (float)cells, cells, seed + (uint32_t)o * 31u);
		total += amplitude;
		cells *= 2;
		amplitude *= 0.5f;
	}
	return sum / total;
}

// Cracks: the edges between cells (that tile), 0 on one .. 1 away
static float tiling_cracks(float x, float y, int cells, uint32_t seed)
{
	float px = x * (float)cells;
	float py = y * (float)cells;
	int ix = (int)floorf(px);
	int iy = (int)floorf(py);
	float nearest = 9.0f;
	float second = 9.0f;

	for (int dy = -1; dy <= 1; dy++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			int cx = ix + dx;
			int cy = iy + dy;
			uint32_t h = hash_cell(((cx % cells) + cells) % cells, ((cy % cells) + cells) % cells, 5, seed);
			float sx = (float)cx + (float)(h & 0xFFu) / 255.0f;
			float sy = (float)cy + (float)((h >> 8) & 0xFFu) / 255.0f;
			float distance = hypotf(px - sx, py - sy);

			if (distance < nearest)
			{
				second = nearest;
				nearest = distance;
			}
			else if (distance < second)
			{
				second = distance;
			}
		}
	}
	return clamp_float((second - nearest) * 6.0f, 0.0f, 1.0f);
}

static void mix_color(float out[3], const float a[3], const float b[3], float t)
{
	for (int k = 0; k < 3; k++)
	{
		out[k] = lerp(a[k], b[k], t);
	}
}

// One texel's look: its color, how high it stands (0..1)
static void stone_texel(const style_t *style, float x, float y, float color[3], float *height_out)
{
	float broad = tiling_fractal(x, y, 4, 5, 11u);
	float fine = tiling_fractal(x, y, 32, 3, 23u);
	float cracks = tiling_cracks(x + 0.05f * tiling_fractal(x, y, 8, 2, 3u), y, 5, 17u);
	float height = broad * 0.6f + fine * 0.4f;

	mix_color(color, style->base, style->second, smooth_step(0.35f, 0.7f, broad));
	if (style->layering > 0.0f && style->bands > 0.0f)
	{
		// Fine beds, wavy, of varied thickness (a whole number of them a
		// repeat, and of their waves: it tiles); every fourth a deeper
		// parting (bands: a multiple of 4)
		float bands = floorf(style->bands);
		float wave = 0.25f * sinf(x * 2.0f * PROP_PI + broad * 4.0f) / bands + 0.05f * (tiling_fractal(x, y, 6, 3, 61u) - 0.5f);
		float along = (y + wave) * bands;
		float band = 0.5f + 0.5f * sinf(along * 2.0f * PROP_PI + 2.5f * tiling_fractal(x, y, 2, 2, 67u));
		float parting = 1.0f - smooth_step(0.0f, 0.06f, fabsf(along / 4.0f - floorf(along / 4.0f + 0.5f)));

		mix_color(color, color, style->second, band * style->layering * 0.5f);
		mix_color(color, color, style->dark, parting * style->layering * 0.45f);
		height -= band * style->layering * 0.05f + parting * style->layering * 0.18f;
	}
	else if (style->layering > 0.0f)
	{
		float band = 0.5f + 0.5f * sinf((y * 9.0f + broad * 1.6f) * 2.0f * PROP_PI);

		mix_color(color, color, style->second, band * style->layering * 0.6f);
		height -= band * style->layering * 0.08f;
	}
	if (style->stains > 0.0f)
	{
		// Rust: blotches, and runs down the sides (narrow across, long along
		// y: noise along x alone, faded in and out by a broad one)
		float blotch = smooth_step(0.55f, 0.85f, tiling_fractal(x, y, 6, 4, 71u)) * (0.5f + 0.5f * tiling_fractal(x, y, 16, 2, 83u));
		float run = smooth_step(0.55f, 0.85f, tiling_fractal(x, 0.37f, 24, 2, 73u)) * smooth_step(0.5f, 0.75f, tiling_fractal(x, y, 4, 2, 79u));

		mix_color(color, color, style->stain_color, clamp_float(blotch * 0.7f + run * 0.35f, 0.0f, 1.0f) * style->stains);
	}
	if (style->speckles > 0.0f)
	{
		float speck = tiling_fractal(x, y, 128, 2, 41u);
		float dark_speck = tiling_fractal(x, y, 96, 2, 43u);

		if (speck > 0.68f - style->speckles * 0.08f)
		{
			mix_color(color, color, style->speckle_color, style->speckles * smooth_step(0.6f, 0.75f, speck));
		}
		if (dark_speck > 0.7f - style->speckles * 0.08f)
		{
			mix_color(color, color, style->dark, style->speckles * 0.8f * smooth_step(0.66f, 0.78f, dark_speck));
		}
	}
	// Grime in the low places, the cracks dark and sunk
	mix_color(color, color, style->dark, (1.0f - smooth_step(0.25f, 0.55f, height)) * 0.35f);
	if (style->cracks > 0.0f)
	{
		float crack = (1.0f - cracks) * style->cracks;

		mix_color(color, color, style->dark, crack * 0.8f);
		height -= crack * 0.25f;
	}
	for (int k = 0; k < 3; k++)
	{
		color[k] *= 0.92f + 0.16f * fine;
	}
	*height_out = height;
}

// The wood's: the side grain above WOOD_SIDE_PART (along x, tiling along
// it), four ends' rings below it
static void wood_texel(const style_t *style, float x, float y, float color[3], float *height_out)
{
	if (y < WOOD_SIDE_PART)
	{
		float warp = tiling_fractal(x, y, 3, 3, 7u) * 2.0f;
		float grain = 0.5f + 0.5f * sinf((y * 46.0f + warp * 3.0f + 0.6f * sinf(x * 2.0f * PROP_PI * 2.0f)) * 2.0f * PROP_PI);
		float fibre = tiling_fractal(x * 0.25f, y * 4.0f, 64, 2, 19u);
		float crack_line = fabsf(sinf((y * 13.0f + warp) * PROP_PI));
		float crack = (1.0f - smooth_step(0.0f, 0.04f, crack_line)) * smooth_step(0.55f, 0.75f, tiling_fractal(x, y, 4, 2, 29u)) * style->cracks;
		float height = 0.55f + 0.25f * grain + 0.2f * fibre - crack * 0.5f;

		mix_color(color, style->base, style->second, grain * 0.8f);
		mix_color(color, color, style->dark, crack * 0.9f + (1.0f - fibre) * 0.15f);
		for (int k = 0; k < 3; k++)
		{
			color[k] *= 0.9f + 0.2f * tiling_fractal(x, y, 8, 3, 37u);
		}
		*height_out = height;
		return;
	}
	{
		// The end in its square: rings round a middle a little off it
		int picture = (int)(x * 4.0f);
		float local_x = x * 4.0f - (float)picture - 0.5f + 0.06f * (float)((picture * 7) % 3 - 1);
		float local_y = (y - WOOD_SIDE_PART) / (1.0f - WOOD_SIDE_PART) - 0.5f + 0.05f * (float)((picture * 5) % 3 - 1);
		float radius = hypotf(local_x, local_y);
		float angle = atan2f(local_y, local_x);
		float wobble = 0.02f * sinf(angle * 3.0f + (float)picture) + 0.015f * tiling_fractal(x, y, 16, 2, 53u);
		float ring = 0.5f + 0.5f * sinf((radius + wobble) * 2.0f * PROP_PI * 14.0f);
		float split = (1.0f - smooth_step(0.0f, 0.05f, fabsf(sinf(angle * 1.5f + (float)picture * 2.1f)))) * smooth_step(0.08f, 0.2f, radius)
			* style->cracks;
		float lighter[3] = { style->base[0] * 1.15f, style->base[1] * 1.12f, style->base[2] * 1.1f };

		mix_color(color, lighter, style->second, ring * 0.7f);
		mix_color(color, color, style->dark, split * 0.9f + smooth_step(0.42f, 0.5f, radius) * 0.6f);
		*height_out = 0.6f + 0.15f * ring - split * 0.5f;
	}
}

static float to_byte(float value)
{
	return clamp_float(value, 0.0f, 1.0f) * 255.0f + 0.5f;
}

static void write_to_file(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, (FILE *)context);
}

static bool write_png(const char *path, const uint8_t *pixels, int width, int height)
{
	FILE *file = fopen(path, "wb");
	bool ok;

	if (file == NULL)
	{
		prop_error("Cannot write '%s'", path);
		return false;
	}
	ok = stbi_write_png_to_func(write_to_file, file, width, height, 4, pixels, width * 4) != 0;
	fclose(file);
	if (!ok)
	{
		prop_error("Cannot write '%s'", path);
	}
	return ok;
}

static bool file_exists(const char *path)
{
	FILE *file = fopen(path, "rb");

	if (file != NULL)
	{
		fclose(file);
		return true;
	}
	return false;
}

bool prop_style_textures(const char *style_name, const char *data_directory, bool remake, char names_out[3][PROP_PATH_LENGTH])
{
	static const char *const suffixes[3] = { "color", "normal", "arm" };
	const style_t *style = style_find(style_name);
	char paths[3][PROP_PATH_LENGTH * 2];
	bool missing = remake;
	float *heights;
	uint8_t *maps[3];
	int size = TEXTURE_SIZE;

	if (style == NULL)
	{
		prop_error("No style '%s' (granite, sandstone, slate, limestone, wood, old_wood, rusty_iron, iron)", style_name);
		return false;
	}
	for (int m = 0; m < 3; m++)
	{
		snprintf(names_out[m], PROP_PATH_LENGTH, "props/textures/%s_%s.png", style->name, suffixes[m]);
		snprintf(paths[m], sizeof(paths[m]), "%s/%s", data_directory, names_out[m]);
		missing = missing || !file_exists(paths[m]);
	}
	if (!missing)
	{
		return true;
	}
	tool_make_folders(paths[0]);
	heights = malloc(sizeof(float) * (size_t)size * (size_t)size);
	for (int m = 0; m < 3; m++)
	{
		maps[m] = malloc((size_t)size * (size_t)size * 4);
	}
	if (heights == NULL || maps[0] == NULL || maps[1] == NULL || maps[2] == NULL)
	{
		free(heights);
		for (int m = 0; m < 3; m++)
		{
			free(maps[m]);
		}
		prop_error("No memory for the textures");
		return false;
	}
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float color[3];
			float height;
			uint8_t *texel = &maps[0][((size_t)y * (size_t)size + (size_t)x) * 4];

			if (style->wood)
			{
				wood_texel(style, ((float)x + 0.5f) / (float)size, ((float)y + 0.5f) / (float)size, color, &height);
			}
			else
			{
				stone_texel(style, ((float)x + 0.5f) / (float)size, ((float)y + 0.5f) / (float)size, color, &height);
			}
			heights[(size_t)y * (size_t)size + (size_t)x] = height;
			for (int k = 0; k < 3; k++)
			{
				texel[k] = (uint8_t)to_byte(color[k]);
			}
			texel[3] = 255;
		}
	}
	// The normals and the occlusion from the heights (wrapping round: it
	// tiles; the wood's ends' squares only within the ends' part, roughly)
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			size_t here = (size_t)y * (size_t)size + (size_t)x;
			float left = heights[(size_t)y * (size_t)size + (size_t)((x + size - 1) % size)];
			float right = heights[(size_t)y * (size_t)size + (size_t)((x + 1) % size)];
			float up = heights[(size_t)((y + size - 1) % size) * (size_t)size + (size_t)x];
			float down = heights[(size_t)((y + 1) % size) * (size_t)size + (size_t)x];
			float strength = style->bumps * 6.0f;
			// (the rows run down: the texture's V; OpenGL's normal maps: green up)
			vec_t normal = normalized(vec((left - right) * strength, (down - up) * strength, 1.0f));
			float around = (left + right + up + down) * 0.25f;
			float occlusion = clamp_float(1.0f - (around - heights[here]) * 4.0f - (1.0f - heights[here]) * 0.25f, 0.4f, 1.0f);
			uint8_t *n = &maps[1][here * 4];
			uint8_t *a = &maps[2][here * 4];

			n[0] = (uint8_t)to_byte(normal.x * 0.5f + 0.5f);
			n[1] = (uint8_t)to_byte(normal.y * 0.5f + 0.5f);
			n[2] = (uint8_t)to_byte(normal.z * 0.5f + 0.5f);
			n[3] = 255;
			a[0] = (uint8_t)to_byte(occlusion);
			a[1] = (uint8_t)to_byte(style->roughness + (0.5f - heights[here]) * 0.2f);
			// (iron is a metal; rust, where it is high, is not)
			a[2] = (uint8_t)to_byte(strcmp(style->name, "iron") == 0 ? 0.9f
				: (strcmp(style->name, "rusty_iron") == 0 ? 0.6f * (1.0f - smooth_step(0.4f, 0.7f, heights[here])) : 0.0f));
			a[3] = 255;
		}
	}
	{
		bool ok = write_png(paths[0], maps[0], size, size) && write_png(paths[1], maps[1], size, size) && write_png(paths[2], maps[2], size, size);

		free(heights);
		for (int m = 0; m < 3; m++)
		{
			free(maps[m]);
		}
		return ok;
	}
}

bool prop_wood_template(const char *path)
{
	int size = TEXTURE_SIZE;
	uint8_t *pixels = malloc((size_t)size * (size_t)size * 4);
	bool ok;

	if (pixels == NULL)
	{
		prop_error("No memory");
		return false;
	}
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float u = ((float)x + 0.5f) / (float)size;
			float v = ((float)y + 0.5f) / (float)size;
			uint8_t *texel = &pixels[((size_t)y * (size_t)size + (size_t)x) * 4];
			float shade;

			if (v < WOOD_SIDE_PART)
			{
				// The side grain: lines along U (the grain's way), a mark every
				// tenth of the width (the texture_meters' tenths)
				bool line = (y % 32) == 0;
				bool tick = (x % (size / 10)) == 0 && (y % 32) < 10;

				shade = line ? 0.55f : 0.85f;
				texel[0] = (uint8_t)(shade * 230.0f);
				texel[1] = (uint8_t)(shade * 190.0f);
				texel[2] = (uint8_t)(shade * 140.0f);
				if (tick)
				{
					texel[0] = 120;
					texel[1] = 60;
					texel[2] = 40;
				}
			}
			else
			{
				// The four ends: rings, the part a piece's end uses within the
				// square's dashed edge (0.88 of it), the square's own edge black
				int picture = (int)(u * 4.0f);
				float local_x = u * 4.0f - (float)picture - 0.5f;
				float local_y = (v - WOOD_SIDE_PART) / (1.0f - WOOD_SIDE_PART) - 0.5f;
				float radius = hypotf(local_x, local_y);
				bool edge = fabsf(local_x) > 0.49f || fabsf(local_y) > 0.49f;
				bool used = (fabsf(fabsf(local_x) - 0.44f) < 0.004f && fabsf(local_y) < 0.44f && ((y / 8) & 1) == 0)
					|| (fabsf(fabsf(local_y) - 0.44f) < 0.004f && fabsf(local_x) < 0.44f && ((x / 8) & 1) == 0);
				float ring = 0.5f + 0.5f * cosf(radius * 2.0f * PROP_PI * 10.0f);

				shade = 0.65f + 0.3f * ring;
				texel[0] = (uint8_t)(shade * 225.0f);
				texel[1] = (uint8_t)(shade * 200.0f);
				texel[2] = (uint8_t)(shade * 160.0f);
				if (used)
				{
					texel[0] = 200;
					texel[1] = 30;
					texel[2] = 30;
				}
				if (edge)
				{
					texel[0] = texel[1] = texel[2] = 0;
				}
			}
			texel[3] = 255;
		}
	}
	// The line between the two parts
	for (int x = 0; x < size; x++)
	{
		uint8_t *texel = &pixels[((size_t)(int)(WOOD_SIDE_PART * (float)size) * (size_t)size + (size_t)x) * 4];

		texel[0] = texel[1] = texel[2] = 0;
	}
	ok = write_png(path, pixels, size, size);
	free(pixels);
	return ok;
}

// ---------------------------------------------------------------------------
// Recipes

static const char *const kind_names[PROP_KIND_COUNT] = { "rock", "wall", "fence", "barrel", "ledge", "tor", "haystack" };

const char *prop_kind_name(prop_kind_t kind)
{
	return kind >= 0 && kind < PROP_KIND_COUNT ? kind_names[kind] : "rock";
}

int prop_kind_find(const char *name)
{
	for (int k = 0; k < PROP_KIND_COUNT; k++)
	{
		if (strcmp(kind_names[k], name) == 0)
		{
			return k;
		}
	}
	return -1;
}

typedef enum
{
	FIELD_FLOAT,
	FIELD_INT,
	FIELD_TEXT,
	FIELD_NAME,
	FIELD_SEED,
	FIELD_KIND
} field_type_t;

typedef struct
{
	const char *key;
	field_type_t type;
	size_t offset;
} field_t;

static const field_t fields[] =
{
	{ "kind", FIELD_KIND, offsetof(prop_recipe_t, kind) },
	{ "preset", FIELD_NAME, offsetof(prop_recipe_t, preset) },
	{ "seed", FIELD_SEED, offsetof(prop_recipe_t, seed) },
	{ "output", FIELD_TEXT, offsetof(prop_recipe_t, output) },
	{ "color_texture", FIELD_TEXT, offsetof(prop_recipe_t, textures[0]) },
	{ "normal_texture", FIELD_TEXT, offsetof(prop_recipe_t, textures[1]) },
	{ "arm_texture", FIELD_TEXT, offsetof(prop_recipe_t, textures[2]) },
	{ "style", FIELD_NAME, offsetof(prop_recipe_t, style) },
	{ "metal_color_texture", FIELD_TEXT, offsetof(prop_recipe_t, metal_textures[0]) },
	{ "metal_normal_texture", FIELD_TEXT, offsetof(prop_recipe_t, metal_textures[1]) },
	{ "metal_arm_texture", FIELD_TEXT, offsetof(prop_recipe_t, metal_textures[2]) },
	{ "metal_style", FIELD_NAME, offsetof(prop_recipe_t, metal_style) },
	{ "texture_meters", FIELD_FLOAT, offsetof(prop_recipe_t, texture_meters) },
	{ "moss", FIELD_FLOAT, offsetof(prop_recipe_t, moss) },
	{ "lichen", FIELD_FLOAT, offsetof(prop_recipe_t, lichen) },
	{ "resolution", FIELD_INT, offsetof(prop_recipe_t, resolution) },
	{ "sink", FIELD_FLOAT, offsetof(prop_recipe_t, sink) },
	{ "triangles", FIELD_INT, offsetof(prop_recipe_t, triangles) },
	{ "far_triangles", FIELD_INT, offsetof(prop_recipe_t, far_triangles) },
	{ "detail_mm", FIELD_FLOAT, offsetof(prop_recipe_t, detail_mm) },
	{ "smoothing", FIELD_INT, offsetof(prop_recipe_t, smoothing) },
	{ "crease_degrees", FIELD_FLOAT, offsetof(prop_recipe_t, crease_degrees) },
	{ "dual_contouring", FIELD_INT, offsetof(prop_recipe_t, dual_contouring) },
	{ "length", FIELD_FLOAT, offsetof(prop_recipe_t, length) },
	{ "height", FIELD_FLOAT, offsetof(prop_recipe_t, height) },
	{ "width", FIELD_FLOAT, offsetof(prop_recipe_t, width) },
	{ "boxiness", FIELD_FLOAT, offsetof(prop_recipe_t, boxiness) },
	{ "lumps", FIELD_FLOAT, offsetof(prop_recipe_t, lumps) },
	{ "lump_size", FIELD_FLOAT, offsetof(prop_recipe_t, lump_size) },
	{ "grain", FIELD_FLOAT, offsetof(prop_recipe_t, grain) },
	{ "facets", FIELD_INT, offsetof(prop_recipe_t, facets) },
	{ "facet_depth", FIELD_FLOAT, offsetof(prop_recipe_t, facet_depth) },
	{ "flat_bottom", FIELD_FLOAT, offsetof(prop_recipe_t, flat_bottom) },
	{ "layers", FIELD_FLOAT, offsetof(prop_recipe_t, layers) },
	{ "layer_spacing", FIELD_FLOAT, offsetof(prop_recipe_t, layer_spacing) },
	{ "layer_tilt", FIELD_FLOAT, offsetof(prop_recipe_t, layer_tilt) },
	{ "holes", FIELD_INT, offsetof(prop_recipe_t, holes) },
	{ "hole_size", FIELD_FLOAT, offsetof(prop_recipe_t, hole_size) },
	{ "stones", FIELD_INT, offsetof(prop_recipe_t, stones) },
	{ "spread", FIELD_FLOAT, offsetof(prop_recipe_t, spread) },
	{ "wall_length", FIELD_FLOAT, offsetof(prop_recipe_t, wall_length) },
	{ "wall_height", FIELD_FLOAT, offsetof(prop_recipe_t, wall_height) },
	{ "wall_thickness", FIELD_FLOAT, offsetof(prop_recipe_t, wall_thickness) },
	{ "stone_size", FIELD_FLOAT, offsetof(prop_recipe_t, stone_size) },
	{ "ring_radius", FIELD_FLOAT, offsetof(prop_recipe_t, ring_radius) },
	{ "ruin", FIELD_FLOAT, offsetof(prop_recipe_t, ruin) },
	{ "batter", FIELD_FLOAT, offsetof(prop_recipe_t, batter) },
	{ "fence_length", FIELD_FLOAT, offsetof(prop_recipe_t, fence_length) },
	{ "fence_height", FIELD_FLOAT, offsetof(prop_recipe_t, fence_height) },
	{ "post_spacing", FIELD_FLOAT, offsetof(prop_recipe_t, post_spacing) },
	{ "post_thickness", FIELD_FLOAT, offsetof(prop_recipe_t, post_thickness) },
	{ "rails", FIELD_INT, offsetof(prop_recipe_t, rails) },
	{ "rail_height", FIELD_FLOAT, offsetof(prop_recipe_t, rail_height) },
	{ "rail_depth", FIELD_FLOAT, offsetof(prop_recipe_t, rail_depth) },
	{ "picket_spacing", FIELD_FLOAT, offsetof(prop_recipe_t, picket_spacing) },
	{ "picket_width", FIELD_FLOAT, offsetof(prop_recipe_t, picket_width) },
	{ "picket_point", FIELD_FLOAT, offsetof(prop_recipe_t, picket_point) },
	{ "wear", FIELD_FLOAT, offsetof(prop_recipe_t, wear) },
	{ "barrel_height", FIELD_FLOAT, offsetof(prop_recipe_t, barrel_height) },
	{ "barrel_radius", FIELD_FLOAT, offsetof(prop_recipe_t, barrel_radius) },
	{ "barrel_end_radius", FIELD_FLOAT, offsetof(prop_recipe_t, barrel_end_radius) },
	{ "staves", FIELD_INT, offsetof(prop_recipe_t, staves) },
	{ "stave_thickness", FIELD_FLOAT, offsetof(prop_recipe_t, stave_thickness) },
	{ "hoops", FIELD_INT, offsetof(prop_recipe_t, hoops) },
	{ "hoop_width", FIELD_FLOAT, offsetof(prop_recipe_t, hoop_width) },
	{ "hoop_thickness", FIELD_FLOAT, offsetof(prop_recipe_t, hoop_thickness) },
	{ "lid", FIELD_INT, offsetof(prop_recipe_t, lid) },
	{ "lying", FIELD_INT, offsetof(prop_recipe_t, lying) },
	{ "handle", FIELD_INT, offsetof(prop_recipe_t, handle) },
	{ "hay_radius", FIELD_FLOAT, offsetof(prop_recipe_t, hay_radius) },
	{ "hay_height", FIELD_FLOAT, offsetof(prop_recipe_t, hay_height) },
	{ "hay_narrow", FIELD_FLOAT, offsetof(prop_recipe_t, hay_narrow) },
	{ "hay_shaggy", FIELD_FLOAT, offsetof(prop_recipe_t, hay_shaggy) },
	{ "hay_pole", FIELD_FLOAT, offsetof(prop_recipe_t, hay_pole) },
	{ "hay_sticks", FIELD_INT, offsetof(prop_recipe_t, hay_sticks) },
	{ "hay_props", FIELD_INT, offsetof(prop_recipe_t, hay_props) },
	{ "beds", FIELD_INT, offsetof(prop_recipe_t, beds) },
	{ "bed_variety", FIELD_FLOAT, offsetof(prop_recipe_t, bed_variety) },
	{ "bed_steps", FIELD_FLOAT, offsetof(prop_recipe_t, bed_steps) },
	{ "undercut", FIELD_FLOAT, offsetof(prop_recipe_t, undercut) },
	{ "rounding", FIELD_FLOAT, offsetof(prop_recipe_t, rounding) },
	{ "wander", FIELD_FLOAT, offsetof(prop_recipe_t, wander) },
	{ "joints", FIELD_INT, offsetof(prop_recipe_t, joints) },
	{ "joint_width", FIELD_FLOAT, offsetof(prop_recipe_t, joint_width) },
	{ "slumps", FIELD_INT, offsetof(prop_recipe_t, slumps) },
	{ "stacks", FIELD_INT, offsetof(prop_recipe_t, stacks) },
	{ "slab_thin", FIELD_FLOAT, offsetof(prop_recipe_t, slab_thin) },
	{ "slab_thick", FIELD_FLOAT, offsetof(prop_recipe_t, slab_thick) },
	{ "shrink", FIELD_FLOAT, offsetof(prop_recipe_t, shrink) },
	{ "irregular", FIELD_FLOAT, offsetof(prop_recipe_t, irregular) },
	{ "bevel", FIELD_FLOAT, offsetof(prop_recipe_t, bevel) },
	{ "cap_stones", FIELD_INT, offsetof(prop_recipe_t, cap_stones) },
	{ "profile", FIELD_FLOAT, offsetof(prop_recipe_t, profile) },
	{ "chips", FIELD_FLOAT, offsetof(prop_recipe_t, chips) },
	{ "chip_size", FIELD_FLOAT, offsetof(prop_recipe_t, chip_size) },
	{ "cracks", FIELD_FLOAT, offsetof(prop_recipe_t, cracks) },
	{ "crack_width", FIELD_FLOAT, offsetof(prop_recipe_t, crack_width) },
	{ "juts", FIELD_FLOAT, offsetof(prop_recipe_t, juts) },
	{ "block_turn", FIELD_FLOAT, offsetof(prop_recipe_t, block_turn) },
	{ "joint_spacing", FIELD_FLOAT, offsetof(prop_recipe_t, joint_spacing) },
	{ "joint_angle", FIELD_FLOAT, offsetof(prop_recipe_t, joint_angle) },
	{ "joint_wave", FIELD_FLOAT, offsetof(prop_recipe_t, joint_wave) },
	{ "joint_continuity", FIELD_FLOAT, offsetof(prop_recipe_t, joint_continuity) },
	{ "erosion", FIELD_FLOAT, offsetof(prop_recipe_t, erosion) },
	{ "open_joints", FIELD_FLOAT, offsetof(prop_recipe_t, open_joints) },
	{ "sheet_wave", FIELD_FLOAT, offsetof(prop_recipe_t, sheet_wave) },
	{ "geology", FIELD_INT, offsetof(prop_recipe_t, geology) },
	{ "overburden", FIELD_FLOAT, offsetof(prop_recipe_t, overburden) },
	{ "dome", FIELD_FLOAT, offsetof(prop_recipe_t, dome) },
	{ "face_lumps", FIELD_FLOAT, offsetof(prop_recipe_t, face_lumps) },
	{ "slab_sides", FIELD_INT, offsetof(prop_recipe_t, slab_sides) },
	{ "slab_inset", FIELD_FLOAT, offsetof(prop_recipe_t, slab_inset) },
	{ "slab_round", FIELD_FLOAT, offsetof(prop_recipe_t, slab_round) },
	{ "slab_wedge", FIELD_FLOAT, offsetof(prop_recipe_t, slab_wedge) },
	{ "slab_bulge", FIELD_FLOAT, offsetof(prop_recipe_t, slab_bulge) },
	{ "slab_knobs", FIELD_FLOAT, offsetof(prop_recipe_t, slab_knobs) },
	{ "slab_chips", FIELD_INT, offsetof(prop_recipe_t, slab_chips) },
	{ "slab_chip_depth", FIELD_FLOAT, offsetof(prop_recipe_t, slab_chip_depth) },
	{ "slab_head_slant", FIELD_FLOAT, offsetof(prop_recipe_t, slab_head_slant) },
	{ "slab_head_points", FIELD_FLOAT, offsetof(prop_recipe_t, slab_head_points) },
	{ "slab_lean", FIELD_FLOAT, offsetof(prop_recipe_t, slab_lean) },
	{ "slab_weather", FIELD_INT, offsetof(prop_recipe_t, slab_weather) },
	{ "hoodoo_cap_thick", FIELD_FLOAT, offsetof(prop_recipe_t, hoodoo_cap_thick) },
	{ "hoodoo_cap_round", FIELD_FLOAT, offsetof(prop_recipe_t, hoodoo_cap_round) },
	{ "hoodoo_cap_width", FIELD_FLOAT, offsetof(prop_recipe_t, hoodoo_cap_width) },
	{ "hoodoo_cap_tilt", FIELD_FLOAT, offsetof(prop_recipe_t, hoodoo_cap_tilt) },
	{ "shape_only", FIELD_INT, offsetof(prop_recipe_t, shape_only) },
	{ "crack_tilt", FIELD_FLOAT, offsetof(prop_recipe_t, crack_tilt) },
	{ "crack_width_least", FIELD_FLOAT, offsetof(prop_recipe_t, crack_width_least) },
	{ "crack_depth", FIELD_FLOAT, offsetof(prop_recipe_t, crack_depth) },
	{ "taper", FIELD_FLOAT, offsetof(prop_recipe_t, taper) },
	{ "ragged_top", FIELD_FLOAT, offsetof(prop_recipe_t, ragged_top) },
	{ "blocks", FIELD_INT, offsetof(prop_recipe_t, blocks) },
	{ "overhang", FIELD_FLOAT, offsetof(prop_recipe_t, overhang) },
	{ "laminae", FIELD_FLOAT, offsetof(prop_recipe_t, laminae) },
	{ "break_faces", FIELD_INT, offsetof(prop_recipe_t, break_faces) },
	{ "break_flatness", FIELD_FLOAT, offsetof(prop_recipe_t, break_flatness) },
	{ "variants", FIELD_INT, offsetof(prop_recipe_t, variants) },
};

// The presets: settings over the defaults
typedef struct
{
	const char *name;
	const char *settings;
} preset_t;

static const preset_t presets[] =
{
	{ "boulder", "triangles=2500 kind=rock style=granite length=1.6 height=1.1 width=1.3 boxiness=0.25 lumps=0.22 lump_size=0.8 grain=0.5 facets=3 "
		"facet_depth=0.2 flat_bottom=0.3 sink=0.12 resolution=44 moss=0.6 lichen=0.5" },
	{ "river_stone", "triangles=600 kind=rock style=granite length=0.45 height=0.22 width=0.34 boxiness=0 lumps=0.05 lump_size=0.4 grain=0.1 facets=0 "
		"flat_bottom=0 sink=0.02 resolution=30 moss=0.2 lichen=0.1 texture_meters=0.6" },
	{ "slab", "triangles=2000 kind=rock style=slate length=2.4 height=0.45 width=1.6 boxiness=0.8 lumps=0.12 lump_size=0.9 grain=0.4 facets=4 "
		"facet_depth=0.15 flat_bottom=0.4 layers=0.5 layer_spacing=0.11 layer_tilt=4 sink=0.08 resolution=56 moss=0.5 lichen=0.6" },
	{ "crag", "triangles=6000 kind=rock style=sandstone length=3.2 height=3.6 width=2.6 boxiness=0.6 lumps=0.28 lump_size=1.3 grain=0.6 facets=7 "
		"facet_depth=0.3 flat_bottom=0.15 layers=0.6 layer_spacing=0.34 layer_tilt=12 sink=0.35 resolution=64 moss=0.7 lichen=0.6 "
		"texture_meters=2" },
	{ "holed_rock", "triangles=4000 kind=rock style=limestone length=2.2 height=1.6 width=1.5 boxiness=0.3 lumps=0.25 lump_size=0.9 grain=0.5 facets=2 "
		"facet_depth=0.2 flat_bottom=0.25 holes=2 hole_size=0.32 sink=0.15 resolution=60 moss=0.5 lichen=0.7" },
	{ "split_rock", "triangles=2500 kind=rock style=granite length=1.8 height=1.3 width=1.4 boxiness=0.45 lumps=0.12 lump_size=1.0 grain=0.5 facets=6 "
		"facet_depth=0.45 flat_bottom=0.35 sink=0.1 resolution=52 moss=0.5 lichen=0.6" },
	{ "pebbles", "triangles=2500 kind=rock style=granite length=0.28 height=0.15 width=0.22 boxiness=0.1 lumps=0.08 lump_size=0.3 grain=0.15 facets=1 "
		"facet_depth=0.2 flat_bottom=0.1 stones=7 spread=0.45 sink=0.02 resolution=70 moss=0.25 lichen=0.2 texture_meters=0.6" },
	{ "sandstone_ledge", "triangles=6000 kind=ledge style=gray_sandstone length=12 height=6 width=5 beds=8 bed_variety=0.7 bed_steps=0.3 "
		"undercut=0.6 overhang=0.8 laminae=0.5 rounding=0.35 wander=0.8 lumps=0.3 lump_size=2 grain=0.4 joints=3 joint_width=0.35 slumps=12 blocks=3 ragged_top=0.5 "
		"layer_tilt=3 sink=0.4 resolution=220 moss=0.7 lichen=0.3 texture_meters=3" },
	{ "passage_ledge", "triangles=6000 kind=ledge style=gray_sandstone length=14 height=7 width=4 beds=9 bed_variety=0.7 bed_steps=0.3 "
		"undercut=0.6 overhang=0.7 laminae=0.5 rounding=0.35 wander=0.8 lumps=0.3 lump_size=2 grain=0.4 joints=2 joint_width=0.35 slumps=8 blocks=3 ragged_top=0.45 "
		"layer_tilt=2 sink=0.4 break_faces=1 break_flatness=0.55 resolution=230 moss=0.7 lichen=0.3 texture_meters=3" },
	{ "low_ledge", "triangles=4000 kind=ledge style=gray_sandstone length=8 height=3 width=4 beds=4 bed_variety=0.6 bed_steps=0.3 "
		"undercut=0.5 overhang=0.6 laminae=0.4 rounding=0.4 wander=0.7 lumps=0.3 lump_size=1.5 grain=0.4 joints=2 joint_width=0.25 slumps=8 blocks=2 ragged_top=0.4 "
		"layer_tilt=4 sink=0.3 resolution=170 moss=0.8 lichen=0.3 texture_meters=3" },
	{ "outcrop", "triangles=6000 kind=ledge style=gray_sandstone length=11 height=5 width=8 beds=7 bed_variety=0.7 bed_steps=0.3 "
		"undercut=0.3 overhang=0 taper=2.6 laminae=0.5 rounding=0.35 wander=0.9 lumps=0.3 lump_size=2 grain=0.4 joints=3 joint_width=0.3 "
		"slumps=12 blocks=3 ragged_top=0.55 layer_tilt=4 sink=0.4 resolution=220 moss=0.6 lichen=0.3 texture_meters=3" },
	{ "low_outcrop", "triangles=4000 kind=ledge style=gray_sandstone length=7 height=2.2 width=5 beds=4 bed_variety=0.6 bed_steps=0.25 "
		"undercut=0.2 overhang=0 taper=1.6 laminae=0.5 rounding=0.4 wander=0.7 lumps=0.3 lump_size=1.5 grain=0.4 joints=2 joint_width=0.2 "
		"slumps=8 blocks=3 ragged_top=0.5 layer_tilt=5 sink=0.25 resolution=170 moss=0.7 lichen=0.3 texture_meters=3" },
	{ "granite_pillar", "triangles=10000 detail_mm=10 kind=tor shape_only=5 style=granite color_texture=textures/granite_face.png normal_texture=textures/granite_face_normal.png arm_texture=textures/granite_face_arm.png "
		"length=2.2 height=6 width=2.0 face_lumps=0 grain=0 crease_degrees=0 dual_contouring=0 smoothing=2 moss=0.4 lichen=0.5 sink=0.15 resolution=200 texture_meters=3" },
	{ "basalt_columns", "kind=tor shape_only=6 style=granite color_texture=textures/basalt_face.png normal_texture=textures/basalt_face_normal.png arm_texture=textures/basalt_face_arm.png "
		"length=4 height=3 width=3 face_lumps=0 grain=0 moss=0 lichen=0 sink=0.1 texture_meters=4" },
	{ "hoodoo", "triangles=20000 detail_mm=10 kind=tor shape_only=7 style=granite color_texture=textures/granite_face.png normal_texture=textures/granite_face_normal.png arm_texture=textures/granite_face_arm.png "
		"length=2 height=6 width=2 face_lumps=0 grain=0 crease_degrees=0 dual_contouring=0 smoothing=2 moss=0.4 lichen=0.5 sink=0.1 resolution=220 texture_meters=3" },
	{ "natural_arch", "triangles=120000 detail_mm=2 kind=tor shape_only=8 style=granite color_texture=textures/red_cliff.png normal_texture=textures/red_cliff_normal.png arm_texture=textures/red_cliff_arm.png "
		"length=10 height=6 width=2.4 face_lumps=0 grain=0 crease_degrees=0 dual_contouring=0 smoothing=2 moss=0 lichen=0.15 sink=0.1 resolution=400 texture_meters=2.5" },
	{ "mushroom_rock", "triangles=15000 detail_mm=10 kind=tor shape_only=9 style=granite color_texture=textures/granite_face.png normal_texture=textures/granite_face_normal.png arm_texture=textures/granite_face_arm.png "
		"length=3 height=2.6 width=2.4 face_lumps=0 grain=0 crease_degrees=0 dual_contouring=0 smoothing=2 moss=0.4 lichen=0.5 sink=0.08 resolution=220 texture_meters=3" },
	{ "butte", "triangles=30000 detail_mm=20 kind=tor shape_only=10 style=granite color_texture=textures/granite_face.png normal_texture=textures/granite_face_normal.png arm_texture=textures/granite_face_arm.png "
		"length=12 height=9 width=12 face_lumps=0 grain=0 crease_degrees=0 dual_contouring=0 smoothing=2 moss=0.4 lichen=0.5 sink=0.1 resolution=260 texture_meters=6" },
	{ "balanced_rocks", "triangles=15000 detail_mm=10 kind=tor shape_only=11 style=granite color_texture=textures/granite_face.png normal_texture=textures/granite_face_normal.png arm_texture=textures/granite_face_arm.png "
		"length=2.6 height=1.4 width=2.0 face_lumps=0 grain=0 crease_degrees=0 dual_contouring=0 smoothing=2 moss=0.4 lichen=0.5 sink=0.08 resolution=220 texture_meters=3" },
	{ "granite_slab", "triangles=8000 detail_mm=10 kind=tor shape_only=5 style=granite color_texture=textures/granite_face.png "
		"normal_texture=textures/granite_face_normal.png arm_texture=textures/granite_face_arm.png length=2.2 height=0.6 width=1.5 "
		"face_lumps=0 grain=0 crease_degrees=0 dual_contouring=0 smoothing=2 sink=0.08 resolution=200 moss=0.5 lichen=0.6 texture_meters=2" },
	{ "tor", "triangles=60000 detail_mm=10 kind=tor style=granite color_texture=textures/granite_face.png normal_texture=textures/granite_face_normal.png "
		"arm_texture=textures/granite_face_arm.png length=9 height=4.5 width=7 stacks=1 slab_thin=0.35 slab_thick=1.0 shrink=0.5 irregular=0.6 "
		"bevel=0.03 cap_stones=2 joint_spacing=2.0 joint_angle=10 joint_wave=0.7 joint_continuity=0.6 erosion=0.5 open_joints=0.3 sheet_wave=0.6 crease_degrees=40 dual_contouring=1 smoothing=0 grain=0.4 sink=0.3 resolution=160 moss=0.5 lichen=0.5 texture_meters=8" },
	{ "tor_stacks", "triangles=80000 detail_mm=10 kind=tor style=granite color_texture=textures/granite_face.png "
		"normal_texture=textures/granite_face_normal.png arm_texture=textures/granite_face_arm.png length=14 height=5 width=8 stacks=3 slab_thin=0.35 slab_thick=1.0 shrink=0.5 "
		"irregular=0.6 bevel=0.03 cap_stones=3 joint_spacing=2.2 joint_angle=10 joint_wave=0.7 joint_continuity=0.6 erosion=0.5 open_joints=0.3 sheet_wave=0.6 crease_degrees=40 dual_contouring=1 smoothing=0 grain=0.4 sink=0.3 resolution=200 moss=0.5 lichen=0.5 texture_meters=8" },
	{ "tor_geology", "triangles=60000 detail_mm=10 kind=tor style=granite color_texture=textures/granite_face.png normal_texture=textures/granite_face_normal.png "
		"arm_texture=textures/granite_face_arm.png length=9 height=4.5 width=7 stacks=1 slab_thin=0.35 slab_thick=0.8 shrink=0.5 irregular=0.6 "
		"bevel=0.1 cap_stones=2 geology=1 overburden=4 dome=0.2 joint_spacing=2.0 joint_angle=10 joint_wave=0.7 joint_continuity=0.6 erosion=0.5 open_joints=0.3 sheet_wave=0.6 crease_degrees=40 dual_contouring=1 smoothing=0 grain=0.4 sink=0.3 resolution=160 moss=0.5 lichen=0.5 texture_meters=8" },
	{ "dry_wall", "triangles=6000 kind=wall style=granite wall_length=4 wall_height=1.1 wall_thickness=0.6 stone_size=0.4 batter=0.25 ruin=0.15 "
		"boxiness=0.8 lumps=0.12 grain=0.5 facets=2 facet_depth=0.15 sink=0.05 resolution=9 moss=0.7 lichen=0.6" },
	{ "ruined_wall", "triangles=7000 kind=wall style=limestone wall_length=4 wall_height=1.6 wall_thickness=0.7 stone_size=0.42 batter=0.15 ruin=0.65 "
		"boxiness=0.75 lumps=0.15 grain=0.6 facets=2 facet_depth=0.2 sink=0.08 resolution=9 moss=0.8 lichen=0.7" },
	{ "well", "triangles=6000 kind=wall style=granite ring_radius=0.75 wall_height=0.8 wall_thickness=0.38 stone_size=0.32 batter=0 ruin=0.05 "
		"boxiness=0.85 lumps=0.1 grain=0.5 facets=1 facet_depth=0.1 sink=0.05 resolution=9 moss=0.6 lichen=0.5" },
	{ "rail_fence", "kind=fence style=old_wood fence_length=4 fence_height=1.1 post_spacing=2 post_thickness=0.13 rails=2 rail_height=0.11 "
		"rail_depth=0.05 picket_spacing=0 wear=0.35 sink=0.3 moss=0.35 lichen=0.5 texture_meters=1" },
	{ "wine_barrel", "kind=barrel style=wood barrel_height=0.95 barrel_radius=0.31 barrel_end_radius=0.25 staves=22 stave_thickness=0.022 "
		"hoops=6 hoop_width=0.035 hoop_thickness=0.004 lid=1 wear=0.15 moss=0.15 lichen=0.15 texture_meters=1" },
	{ "water_barrel", "kind=barrel style=old_wood barrel_height=0.85 barrel_radius=0.3 barrel_end_radius=0.27 staves=20 stave_thickness=0.025 "
		"hoops=4 hoop_width=0.04 hoop_thickness=0.004 lid=0 wear=0.35 moss=0.35 lichen=0.15 texture_meters=1" },
	{ "lying_barrel", "kind=barrel style=wood barrel_height=0.95 barrel_radius=0.31 barrel_end_radius=0.25 staves=22 stave_thickness=0.022 "
		"hoops=4 hoop_width=0.035 hoop_thickness=0.004 lid=1 lying=1 wear=0.3 moss=0.3 lichen=0.15 texture_meters=1" },
	{ "broken_barrel", "kind=barrel style=old_wood barrel_height=0.9 barrel_radius=0.3 barrel_end_radius=0.25 staves=20 stave_thickness=0.022 "
		"hoops=3 hoop_width=0.035 hoop_thickness=0.004 lid=0 wear=0.95 moss=0.6 lichen=0.25 texture_meters=1" },
	{ "tub", "kind=barrel style=old_wood barrel_height=0.42 barrel_radius=0.5 barrel_end_radius=0.44 staves=28 stave_thickness=0.025 "
		"hoops=2 hoop_width=0.04 hoop_thickness=0.004 lid=0 wear=0.3 moss=0.3 lichen=0.15 texture_meters=1" },
	{ "bucket", "kind=barrel style=wood barrel_height=0.3 barrel_radius=0.15 barrel_end_radius=0.135 staves=14 stave_thickness=0.014 "
		"hoops=2 hoop_width=0.02 hoop_thickness=0.003 lid=0 handle=1 wear=0.2 moss=0.1 lichen=0.1 texture_meters=1" },
	{ "haystack", "kind=haystack color_texture=props/textures/hay_color.png normal_texture=props/textures/hay_normal.png "
		"arm_texture=props/textures/hay_arm.png metal_color_texture=props/textures/house_timber_old_color.png "
		"metal_normal_texture=props/textures/house_timber_old_normal.png metal_arm_texture=props/textures/house_timber_old_arm.png "
		"texture_meters=1.4 moss=0 lichen=0 "
		"hay_radius=1.6 hay_height=3.4 hay_narrow=0 hay_shaggy=1 hay_pole=1.4 hay_sticks=3 hay_props=3 lumps=0.35" },
	{ "haystack_tall", "kind=haystack color_texture=props/textures/hay_color.png normal_texture=props/textures/hay_normal.png "
		"arm_texture=props/textures/hay_arm.png metal_color_texture=props/textures/house_timber_old_color.png "
		"metal_normal_texture=props/textures/house_timber_old_normal.png metal_arm_texture=props/textures/house_timber_old_arm.png "
		"texture_meters=1.4 moss=0 lichen=0 "
		"hay_radius=1.45 hay_height=3.9 hay_narrow=0.85 hay_shaggy=1 hay_pole=0.8 hay_sticks=2 hay_props=0 lumps=0.35" },
	{ "hay_heap", "kind=haystack color_texture=props/textures/hay_color.png normal_texture=props/textures/hay_normal.png "
		"arm_texture=props/textures/hay_arm.png metal_color_texture=props/textures/house_timber_old_color.png "
		"metal_normal_texture=props/textures/house_timber_old_normal.png metal_arm_texture=props/textures/house_timber_old_arm.png "
		"texture_meters=1.4 moss=0 lichen=0 "
		"hay_radius=0.85 hay_height=1.2 hay_narrow=0.45 hay_shaggy=1.5 hay_pole=0 hay_sticks=0 hay_props=0 lumps=0.6" },
	{ "picket_fence", "kind=fence style=wood fence_length=4 fence_height=1.0 post_spacing=2 post_thickness=0.1 rails=2 rail_height=0.08 "
		"rail_depth=0.03 picket_spacing=0.13 picket_width=0.08 picket_point=0.06 wear=0.15 sink=0.3 moss=0.2 lichen=0.3 texture_meters=1" },
};

// The numbers before any preset (what a preset leaves out stays so)
static void base_defaults(prop_recipe_t *recipe)
{
	memset(recipe, 0, sizeof(*recipe));
	recipe->kind = PROP_KIND_ROCK;
	recipe->seed = 1;
	snprintf(recipe->style, sizeof(recipe->style), "granite");
	recipe->texture_meters = 1.5f;
	recipe->resolution = 44;
	recipe->triangles = 3000;
	recipe->stones = 1;
	recipe->length = 1.0f;
	recipe->height = 1.0f;
	recipe->width = 1.0f;
	recipe->lump_size = 0.8f;
	recipe->facet_depth = 0.2f;
	recipe->layer_spacing = 0.3f;
	recipe->hole_size = 0.3f;
	recipe->spread = 0.5f;
	recipe->wall_length = 4.0f;
	recipe->wall_height = 1.1f;
	recipe->wall_thickness = 0.6f;
	recipe->stone_size = 0.4f;
	recipe->fence_length = 4.0f;
	recipe->fence_height = 1.1f;
	recipe->post_spacing = 2.0f;
	recipe->post_thickness = 0.12f;
	recipe->rails = 2;
	recipe->rail_height = 0.1f;
	recipe->rail_depth = 0.05f;
	recipe->picket_width = 0.08f;
	recipe->picket_point = 0.05f;
	recipe->barrel_height = 0.95f;
	recipe->barrel_radius = 0.31f;
	recipe->barrel_end_radius = 0.25f;
	recipe->staves = 22;
	recipe->stave_thickness = 0.022f;
	recipe->hoops = 4;
	recipe->hoop_width = 0.035f;
	recipe->hoop_thickness = 0.004f;
	recipe->lid = 1;
	recipe->hay_radius = 1.6f;
	recipe->hay_height = 3.4f;
	recipe->hay_shaggy = 1.0f;
	recipe->hay_pole = 1.4f;
	recipe->hay_sticks = 3;
	recipe->hay_props = 3;
	recipe->beds = 7;
	recipe->bed_variety = 0.6f;
	recipe->bed_steps = 0.3f;
	recipe->undercut = 0.4f;
	recipe->rounding = 0.35f;
	recipe->wander = 0.4f;
	recipe->joints = 3;
	recipe->joint_width = 0.25f;
	recipe->slumps = 8;
	recipe->overhang = 1.0f;
	recipe->blocks = 3;
	recipe->ragged_top = 0.45f;
	recipe->smoothing = 2;
	recipe->stacks = 1;
	recipe->slab_thin = 0.3f;
	recipe->slab_thick = 1.0f;
	recipe->shrink = 0.8f;
	recipe->irregular = 0.6f;
	recipe->bevel = 0.07f;
	recipe->cap_stones = 2;
	recipe->profile = 0.6f;
	recipe->chips = 1.0f;
	recipe->chip_size = 0.4f;
	recipe->cracks = 0.6f;
	recipe->crack_width = 0.1f;
	recipe->block_turn = 8.0f;
	recipe->joint_spacing = 2.0f;
	recipe->joint_angle = 10.0f;
	recipe->joint_wave = 0.5f;
	recipe->joint_continuity = 0.6f;
	recipe->erosion = 0.5f;
	recipe->open_joints = 0.3f;
	recipe->sheet_wave = 0.6f;
	recipe->overburden = 4.0f;
	recipe->dome = 0.2f;
	recipe->face_lumps = 0.5f;
	recipe->slab_sides = 8;
	recipe->slab_inset = 0.22f;
	recipe->slab_round = 0.11f;
	recipe->slab_wedge = 14.0f;
	recipe->slab_bulge = 0.05f;
	recipe->slab_knobs = 0.02f;
	recipe->slab_chips = 6;
	recipe->slab_chip_depth = 0.07f;
	recipe->slab_head_slant = 42.5f;
	recipe->slab_head_points = 0.35f;
	recipe->slab_lean = 24.0f;
	recipe->slab_weather = 100;
	recipe->hoodoo_cap_thick = 0.09f;
	recipe->hoodoo_cap_round = 0.0f;
	recipe->hoodoo_cap_width = 1.25f;
	recipe->hoodoo_cap_tilt = 11.3f;
	recipe->crack_depth = 0.25f;
	recipe->laminae = 0.5f;
	recipe->break_flatness = 0.8f;
	snprintf(recipe->metal_style, sizeof(recipe->metal_style), "rusty_iron");
}

void prop_recipe_defaults(prop_recipe_t *recipe)
{
	base_defaults(recipe);
	prop_preset(recipe, "boulder");
}

int prop_preset_count(void)
{
	return (int)(sizeof(presets) / sizeof(presets[0]));
}

const char *prop_preset_name(int index)
{
	return index >= 0 && index < prop_preset_count() ? presets[index].name : "";
}

bool prop_preset(prop_recipe_t *recipe, const char *name)
{
	for (int p = 0; p < prop_preset_count(); p++)
	{
		if (strcmp(presets[p].name, name) == 0)
		{
			prop_recipe_t fresh;
			char settings[1024];
			char *token;
			char *rest = NULL;

			// The shape's numbers from the start, the rest kept
			base_defaults(&fresh);
			fresh.seed = recipe->seed;
			memcpy(fresh.output, recipe->output, sizeof(fresh.output));
			memcpy(fresh.textures, recipe->textures, sizeof(fresh.textures));
			memcpy(fresh.metal_textures, recipe->metal_textures, sizeof(fresh.metal_textures));
			fresh.variants = recipe->variants;
			snprintf(settings, sizeof(settings), "%s", presets[p].settings);
			for (token = strtok_r(settings, " ", &rest); token != NULL; token = strtok_r(NULL, " ", &rest))
			{
				char *equals = strchr(token, '=');

				if (equals != NULL)
				{
					*equals = '\0';
					prop_recipe_set(&fresh, token, equals + 1);
				}
			}
			snprintf(fresh.preset, sizeof(fresh.preset), "%s", presets[p].name);
			*recipe = fresh;
			return true;
		}
	}
	prop_error("No preset '%s'", name);
	return false;
}

bool prop_recipe_set(prop_recipe_t *recipe, const char *key, const char *value)
{
	for (size_t f = 0; f < sizeof(fields) / sizeof(fields[0]); f++)
	{
		const field_t *field = &fields[f];
		char *target = (char *)recipe + field->offset;

		if (strcmp(field->key, key) != 0)
		{
			continue;
		}
		switch (field->type)
		{
			case FIELD_FLOAT:
				*(float *)(void *)target = strtof(value, NULL);
				return true;
			case FIELD_INT:
				*(int *)(void *)target = (int)strtol(value, NULL, 10);
				return true;
			case FIELD_SEED:
				*(uint32_t *)(void *)target = (uint32_t)strtoul(value, NULL, 10);
				return true;
			case FIELD_TEXT:
				snprintf(target, PROP_PATH_LENGTH, "%s", value);
				return true;
			case FIELD_NAME:
				snprintf(target, PROP_NAME_LENGTH, "%s", value);
				return true;
			case FIELD_KIND:
			{
				int kind = prop_kind_find(value);

				if (kind < 0)
				{
					prop_error("No kind '%s' (rock, wall, fence, barrel)", value);
					return false;
				}
				recipe->kind = (prop_kind_t)kind;
				return true;
			}
		}
	}
	prop_error("No setting '%s'", key);
	return false;
}

static char *trimmed(char *text)
{
	char *end;

	while (*text == ' ' || *text == '\t')
	{
		text++;
	}
	end = text + strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
	{
		*--end = '\0';
	}
	return text;
}

bool prop_recipe_load(prop_recipe_t *recipe, const char *path)
{
	FILE *file = fopen(path, "r");
	char line[PROP_PATH_LENGTH + 64];

	if (file == NULL)
	{
		prop_error("Cannot read '%s'", path);
		return false;
	}
	prop_recipe_defaults(recipe);
	while (fgets(line, sizeof(line), file) != NULL)
	{
		char *text = trimmed(line);
		char *equals;

		if (text[0] == '\0' || text[0] == '#' || text[0] == ';')
		{
			continue;
		}
		equals = strchr(text, '=');
		if (equals == NULL)
		{
			continue;
		}
		*equals = '\0';
		// (an unknown key: skipped, said once)
		if (!prop_recipe_set(recipe, trimmed(text), trimmed(equals + 1)))
		{
			fprintf(stderr, "%s: %s\n", path, prop_last_error());
		}
	}
	fclose(file);
	return true;
}

bool prop_recipe_save(const prop_recipe_t *recipe, const char *path)
{
	FILE *file;

	tool_make_folders(path);
	file = fopen(path, "w");
	if (file == NULL)
	{
		prop_error("Cannot write '%s'", path);
		return false;
	}
	fprintf(file, "# A prop's recipe (tools/potop_prop, tools/prop_editor; see tools/prop_grow.h)\n");
	for (size_t f = 0; f < sizeof(fields) / sizeof(fields[0]); f++)
	{
		const field_t *field = &fields[f];
		const char *source = (const char *)recipe + field->offset;

		switch (field->type)
		{
			case FIELD_FLOAT:
				fprintf(file, "%s = %g\n", field->key, (double)*(const float *)(const void *)source);
				break;
			case FIELD_INT:
				fprintf(file, "%s = %d\n", field->key, *(const int *)(const void *)source);
				break;
			case FIELD_SEED:
				fprintf(file, "%s = %u\n", field->key, *(const uint32_t *)(const void *)source);
				break;
			case FIELD_TEXT:
			case FIELD_NAME:
				fprintf(file, "%s = %s\n", field->key, source);
				break;
			case FIELD_KIND:
				fprintf(file, "%s = %s\n", field->key, prop_kind_name(recipe->kind));
				break;
		}
	}
	fclose(file);
	return true;
}

// ---------------------------------------------------------------------------
// Growing, writing

bool prop_grow(const prop_recipe_t *recipe, const char *data_directory, prop_mesh_t *mesh_out)
{
	bool ok;

	memset(mesh_out, 0, sizeof(*mesh_out));
	switch (recipe->kind)
	{
		case PROP_KIND_WALL:
			ok = grow_wall(recipe, mesh_out);
			break;
		case PROP_KIND_FENCE:
			material_begin(mesh_out, "wood");
			ok = grow_fence(recipe, mesh_out);
			material_level_done(mesh_out, &mesh_out->materials[0], 0);
			break;
		case PROP_KIND_BARREL:
			ok = grow_barrel(recipe, mesh_out);
			break;
		case PROP_KIND_HAYSTACK:
			ok = grow_haystack(recipe, mesh_out);
			break;
		case PROP_KIND_LEDGE:
			ok = grow_ledge(recipe, mesh_out);
			break;
		case PROP_KIND_TOR:
			ok = grow_tor(recipe, mesh_out);
			break;
		case PROP_KIND_ROCK:
		default:
			ok = grow_rock(recipe, mesh_out);
			break;
	}
	if (!ok)
	{
		prop_mesh_free(mesh_out);
		return false;
	}
	mesh_bounds(mesh_out);
	mesh_out->moss = clamp_float(recipe->moss, 0.0f, 1.0f);
	mesh_out->lichen = clamp_float(recipe->lichen, 0.0f, 1.0f);
	// The first material (the stone, the wood): the recipe's textures or its
	// style's; the metal's (a barrel's hoops) the same way
	for (int m = 0; m < mesh_out->material_count; m++)
	{
		prop_material_t *material = &mesh_out->materials[m];
		bool haystack = recipe->kind == PROP_KIND_HAYSTACK;
		// (a haystack's poles take the metal's place in its recipe)
		bool metal = strcmp(material->name, "metal") == 0 || (haystack && strcmp(material->name, "wood") == 0);
		const char (*given)[PROP_PATH_LENGTH] = metal ? recipe->metal_textures : recipe->textures;
		const char *style = metal ? (recipe->metal_style[0] != '\0' ? recipe->metal_style : "rusty_iron")
			: (recipe->style[0] != '\0' ? recipe->style : (recipe->kind == PROP_KIND_FENCE || recipe->kind == PROP_KIND_BARREL ? "wood" : "granite"));

		material->triplanar = material->triplanar || recipe->kind == PROP_KIND_ROCK || recipe->kind == PROP_KIND_WALL || recipe->kind == PROP_KIND_LEDGE
		|| recipe->kind == PROP_KIND_TOR;
		// (the hay itself drawn as a farm's: no stone, no moss)
		material->weathered = haystack ? !material->triplanar : !metal;
		material->texture_meters = maximum_of(recipe->texture_meters, 0.05f);
		if (material->cut_out)
		{
			snprintf(material->textures[0], sizeof(material->textures[0]), "props/textures/hay_locks_color.png");
			snprintf(material->textures[1], sizeof(material->textures[1]), "props/textures/hay_locks_normal.png");
			snprintf(material->textures[2], sizeof(material->textures[2]), "props/textures/hay_locks_arm.png");
		}
		else if (given[0][0] != '\0')
		{
			memcpy(material->textures, given, sizeof(material->textures));
			// No arm map: its factors alone say how rough and how metal (as
			// they are, 1 and 1, they multiply a map's: without one the wood
			// would be all metal)
			if (material->textures[2][0] == '\0')
			{
				material->roughness = metal && !haystack ? 0.6f : 0.85f;
				material->metallic = metal && !haystack ? 0.7f : 0.0f;
			}
		}
		else if (!prop_style_textures(style, data_directory, false, material->textures))
		{
			prop_mesh_free(mesh_out);
			return false;
		}
	}
	return true;
}

bool prop_write(const char *path, const prop_mesh_t *mesh)
{
	object_file_header_t header;
	FILE *file;
	int texture_count = 0;
	int32_t texture_indices[PROP_MAX_MATERIALS][3];

	tool_make_folders(path);
	file = fopen(path, "wb");
	if (file == NULL)
	{
		prop_error("Cannot write '%s'", path);
		return false;
	}
	// Every material's textures, one after the other (a file named by two
	// is named twice: the game loads it once)
	for (int m = 0; m < mesh->material_count; m++)
	{
		for (int t = 0; t < 3; t++)
		{
			texture_indices[m][t] = mesh->materials[m].textures[t][0] != '\0' ? texture_count++ : -1;
		}
	}
	memset(&header, 0, sizeof(header));
	memcpy(header.magic, OBJECT_FILE_MAGIC, 4);
	header.version = OBJECT_FILE_VERSION;
	header.vertex_count = (uint32_t)mesh->vertex_count;
	header.index_count = (uint32_t)mesh->index_count;
	header.material_count = (uint32_t)mesh->material_count;
	header.texture_count = (uint32_t)texture_count;
	header.flags = OBJECT_FILE_STILL;
	memcpy(header.bounds_minimum, mesh->minimum, sizeof(float) * 3);
	memcpy(header.bounds_maximum, mesh->maximum, sizeof(float) * 3);
	header.moss = mesh->moss;
	header.lichen = mesh->lichen;
	for (int k = 0; k < 3; k++)
	{
		header.lod_errors[k] = prop_mesh_has_levels(mesh) ? mesh->lod_errors[k] : 0.0f;
	}
	fwrite(&header, sizeof(header), 1, file);
	fwrite(mesh->vertices, sizeof(object_file_vertex_t), mesh->vertex_count, file);
	fwrite(mesh->indices, sizeof(uint32_t), mesh->index_count, file);
	for (int m = 0; m < mesh->material_count; m++)
	{
		const prop_material_t *source = &mesh->materials[m];
		object_file_material_t material;

		memset(&material, 0, sizeof(material));
		snprintf(material.name, sizeof(material.name), "%s", source->name);
		material.flags = (source->weathered ? OBJECT_MATERIAL_WEATHERED : 0u) | (source->triplanar ? OBJECT_MATERIAL_TRIPLANAR : 0u)
			| (source->cut_out ? OBJECT_MATERIAL_ALPHA_TESTED | OBJECT_MATERIAL_DOUBLE_SIDED : 0u)
			| (source->lit_by_normals ? OBJECT_MATERIAL_LIGHTING_NORMALS : 0u) | (source->collision_only ? OBJECT_MATERIAL_COLLISION_ONLY : 0u)
			| (source->passable ? OBJECT_MATERIAL_PASSABLE : 0u);
		material.index_offset = (uint32_t)source->first_index;
		material.index_count = (uint32_t)source->own_index_count;
		// Its levels of detail: meshes of their own, after its own indices
		if (source->lod_index_count[0] > 0)
		{
			material.flags |= OBJECT_MATERIAL_LODS | OBJECT_MATERIAL_LOD_MESHES;
			for (int k = 0; k < 3; k++)
			{
				material.lod_index_count[k] = (uint32_t)source->lod_index_count[k];
			}
		}
		memcpy(material.base_color, source->base_color, sizeof(float) * 3);
		material.base_color[3] = 1.0f;
		material.metallic = source->metallic;
		material.roughness = source->roughness;
		material.normal_scale = 1.0f;
		material.occlusion_strength = 1.0f;
		material.alpha_cutoff = 0.5f;
		material.base_color_texture = texture_indices[m][0];
		material.normal_texture = texture_indices[m][1];
		material.orm_texture = texture_indices[m][2];
		material.emissive_texture = -1;
		material.triplanar_meters = source->texture_meters;
		fwrite(&material, sizeof(material), 1, file);
	}
	for (int m = 0; m < mesh->material_count; m++)
	{
		for (int t = 0; t < 3; t++)
		{
			const char *named = mesh->materials[m].textures[t];
			object_file_texture_t texture;
			size_t length;
			size_t padded;
			char name[PROP_PATH_LENGTH + 4];

			if (named[0] == '\0')
			{
				continue;
			}
			length = strlen(named) + 1;
			padded = (length + 3) & ~(size_t)3;
			memset(&texture, 0, sizeof(texture));
			texture.kind = OBJECT_TEXTURE_REFERENCE | (t == 0 ? OBJECT_TEXTURE_COLOR : OBJECT_TEXTURE_DATA);
			texture.compressed_size = (uint32_t)padded;
			memset(name, 0, sizeof(name));
			memcpy(name, named, length);
			fwrite(&texture, sizeof(texture), 1, file);
			fwrite(name, 1, padded, file);
		}
	}
	fclose(file);
	return true;
}
