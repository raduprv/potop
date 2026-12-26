// The trial of the new scatter. See scatter_test.h.

#include "scatter_test.h"

#include <SDL3/SDL.h>

#include "lights.h"
#include "material_map.h"
#include "math3d.h"
#include "noise_lattice.h"

#define KIND_COUNT 5
#define SHAPES_PER_KIND 6
#define LEVEL_COUNT 3
#define SHAPE_COUNT (KIND_COUNT * SHAPES_PER_KIND)
#define DRAW_COUNT (SHAPE_COUNT * LEVEL_COUNT)
#define DRAW_ARGUMENT_WORDS 5              // index count, instances, first index, vertex offset, first instance

// One spot looked at every so far, a tuft at most on each
#define SPOT_METERS 0.105f
// Levels of detail from these distances; past FULL_METERS they thin out
// (each as much wider as they are fewer: they cover the ground as much)
#define LEVEL_1_METERS 7.0f
#define LEVEL_2_METERS 18.0f
#define FULL_METERS 22.0f
// The records' packing (scatter_test.comp and .vert have the same)
#define LEAST_SIZE 0.5f
#define SIZE_RANGE 1.1f
#define MOST_HALF_WIDTH_METERS 0.032f
#define SHOWN_WORDS 5
#define MOST_RISE 2.0f
#define CULL_THREADS 64
// (radians, in a gale: less than half of what the blades of grass.c do)
#define GALE_BOW 0.4f

#define MODE_BEGIN 1
#define MODE_CULL 2

// A tuft as placed: where, then bytes: its size, its turn, its threshold
// (it goes as the share kept falls under it), its shape; the ground's rise
// there along x and z, over MOST_RISE (signed 16 bits each)
typedef struct
{
	float x;
	float y;
	float z;
	uint32_t packed;
	int16_t rise[2];
} tuft_t;

typedef struct
{
	float center[3];                       // the middle of the blade there
	int8_t normal[4];
	uint8_t color[4];                      // rgb: the root of it, linear; a: how far up the blade
	int8_t side[4];                        // xyz: from the middle to its edge; w: how far, over MOST_HALF_WIDTH_METERS
} tuft_vertex_t;

typedef struct
{
	tuft_vertex_t *vertices;
	uint32_t *indices;
	uint32_t vertex_count;
	uint32_t vertex_capacity;
	uint32_t index_count;
	uint32_t index_capacity;
	bool failed;
} tuft_mesh_t;

typedef struct
{
	int blades;
	int blades_more;                       // up to so many more
	float foot_meters;                     // its foot's radius
	float length_meters;
	float length_more;
	float width_meters;
	float lean_degrees;
	float lean_more;
	float droop;
	float dry_share;
	float broken_share;
	bool folded;                           // two faces to a blade, a keel between them
	int straws;                            // stalks with seeds
} tuft_kind_t;

typedef enum
{
	KIND_FINE = 0,
	KIND_TALL,
	KIND_BROAD,
	KIND_LAID,
	KIND_SHORT
} tuft_kind_name_t;

static const tuft_kind_t kinds[KIND_COUNT] =
{
	{ 15, 8, 0.045f, 0.09f, 0.16f, 0.0068f, 4.0f, 30.0f, 0.75f, 0.16f, 0.06f, false, 0 },
	{ 14, 8, 0.055f, 0.24f, 0.32f, 0.0078f, 3.0f, 24.0f, 0.95f, 0.62f, 0.10f, false, 3 },
	{ 8, 5, 0.035f, 0.12f, 0.18f, 0.0130f, 8.0f, 34.0f, 0.95f, 0.14f, 0.08f, true, 0 },
	{ 10, 7, 0.060f, 0.08f, 0.18f, 0.0072f, 48.0f, 36.0f, 0.50f, 0.88f, 0.25f, false, 0 },
	{ 12, 7, 0.075f, 0.03f, 0.06f, 0.0058f, 5.0f, 45.0f, 0.60f, 0.22f, 0.0f, false, 0 },
};

// What sets one look from another
typedef struct
{
	const char *name;
	float dry_times;                       // the kinds' dry shares times this
	int most_straws;
	// How the turf goes from none to whole (its noise), the chance of a
	// tuft where there is none, how much more where it is whole
	float turf_from;
	float turf_to;
	float bare_chance;
	float turf_chance;
	float earth[3];                        // the blades' feet (sRGB, as the rest)
	float dark[3];                         // a blade: anything between these two
	float light[3];
	float stalk[3];
} look_t;

// (turf_from, turf_to: terrain_materials.glsl's scatter_turf has the same)
static const look_t looks[SCATTER_LOOK_COUNT] =
{
	{ "green", 0.12f, 1, 0.24f, 0.48f, 0.12f, 0.70f, { 0.17f, 0.21f, 0.09f }, { 0.27f, 0.37f, 0.13f }, { 0.46f, 0.56f, 0.25f }, { 0.55f, 0.57f, 0.32f } },
	{ "dry", 1.0f, 3, 0.36f, 0.66f, 0.05f, 0.85f, { 0.25f, 0.23f, 0.13f }, { 0.40f, 0.44f, 0.21f }, { 0.50f, 0.52f, 0.27f }, { 0.66f, 0.59f, 0.39f } },
};

// scatter_test.comp's block (std140)
typedef struct
{
	float planes[24];
	float eye[4];                          // w: FULL_METERS
	float levels[4];                       // level 1 from, level 2 from (m); cells a side, a cell (m)
	int32_t control[4];                    // mode, tufts, draws, -
} cull_uniforms_t;

// scatter_test.vert's block: the blades' (grass.vert)
typedef struct
{
	float wind[4];
	float gusts[4];
	float screen[4];                       // x: a pixel's size a meter off (meters)
} draw_uniforms_t;

typedef struct
{
	float azimuth;
	float lean;
	float droop;
	float length;
	float width;
	int segments;
	bool folded;
	float break_at;                        // how far up it is broken (over 1: not)
	bool seeds;
	vec3_t foot;
	vec3_t foot_color;
	vec3_t tip_color;
} blade_t;

// --- Chance ---------------------------------------------------------------

static uint32_t random_state = 1u;

static uint32_t spot_hash(int32_t x, int32_t y)
{
	uint32_t hash = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;

	hash = (hash ^ (hash >> 13)) * 1274126177u;
	hash ^= hash >> 16;
	return hash != 0u ? hash : 1u;
}

static float random_unit(void)
{
	random_state ^= random_state << 13;
	random_state ^= random_state >> 17;
	random_state ^= random_state << 5;
	return (float)(random_state >> 8) / 16777216.0f;
}

static float random_between(float least, float most)
{
	return least + (most - least) * random_unit();
}

// --- The shapes -----------------------------------------------------------

static float smooth(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

static vec3_t blend(vec3_t from, vec3_t to, float share)
{
	return vec3_add(vec3_scale(from, 1.0f - share), vec3_scale(to, share));
}

// An sRGB color, linear
static vec3_t color_of(float red, float green, float blue)
{
	return vec3_make(SDL_powf(red, 2.2f), SDL_powf(green, 2.2f), SDL_powf(blue, 2.2f));
}

static int8_t signed_byte(float value)
{
	return (int8_t)SDL_lroundf(SDL_clamp(value, -1.0f, 1.0f) * 127.0f);
}

static uint8_t unsigned_byte(float value)
{
	return (uint8_t)SDL_lroundf(SDL_clamp(value, 0.0f, 1.0f) * 255.0f);
}

// Adds a vertex, side_way to one side of center (its length: how far);
// its number in the shape
static uint32_t add_vertex(tuft_mesh_t *mesh, uint32_t shape_first, vec3_t center, vec3_t side_way, vec3_t normal, vec3_t color, float along)
{
	tuft_vertex_t *vertex;
	float reach = SDL_sqrtf(vec3_dot(side_way, side_way));
	vec3_t towards = reach > 1e-6f ? vec3_scale(side_way, 1.0f / reach) : vec3_make(0.0f, 0.0f, 0.0f);

	if (mesh->vertex_count == mesh->vertex_capacity)
	{
		uint32_t capacity = SDL_max(mesh->vertex_capacity * 2u, 4096u);
		tuft_vertex_t *grown = SDL_realloc(mesh->vertices, sizeof(tuft_vertex_t) * capacity);

		if (grown == NULL)
		{
			mesh->failed = true;
			return 0u;
		}
		mesh->vertices = grown;
		mesh->vertex_capacity = capacity;
	}
	vertex = &mesh->vertices[mesh->vertex_count++];
	vertex->center[0] = center.x;
	vertex->center[1] = center.y;
	vertex->center[2] = center.z;
	normal = vec3_normalize(normal);
	vertex->normal[0] = signed_byte(normal.x);
	vertex->normal[1] = signed_byte(normal.y);
	vertex->normal[2] = signed_byte(normal.z);
	vertex->normal[3] = 0;
	vertex->color[0] = unsigned_byte(SDL_sqrtf(color.x));
	vertex->color[1] = unsigned_byte(SDL_sqrtf(color.y));
	vertex->color[2] = unsigned_byte(SDL_sqrtf(color.z));
	vertex->color[3] = unsigned_byte(along);
	vertex->side[0] = signed_byte(towards.x);
	vertex->side[1] = signed_byte(towards.y);
	vertex->side[2] = signed_byte(towards.z);
	vertex->side[3] = signed_byte(reach / MOST_HALF_WIDTH_METERS);
	return mesh->vertex_count - 1u - shape_first;
}

static void add_triangle(tuft_mesh_t *mesh, uint32_t a, uint32_t b, uint32_t c)
{
	if (mesh->index_count + 3u > mesh->index_capacity)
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
	mesh->indices[mesh->index_count++] = a;
	mesh->indices[mesh->index_count++] = b;
	mesh->indices[mesh->index_count++] = c;
}

// Seeds along the stalk's top: slivers standing off it
static void add_seeds(tuft_mesh_t *mesh, uint32_t shape_first, vec3_t point, vec3_t direction, vec3_t side, vec3_t normal, vec3_t color,
	float along, float segment_meters, int count)
{
	for (int i = 0; i < count; i++)
	{
		float turn = random_between(0.0f, 2.0f * SDL_PI_F);
		float reach = random_between(0.010f, 0.022f) * (1.35f - along) * 2.0f * (count > 1 ? 1.0f : 1.6f);
		vec3_t outwards = vec3_add(vec3_scale(side, SDL_cosf(turn)), vec3_scale(normal, SDL_sinf(turn)));
		vec3_t from = vec3_subtract(point, vec3_scale(direction, segment_meters * (float)i / (float)count));
		vec3_t tip = vec3_add(from, vec3_add(vec3_scale(direction, reach * 1.3f), vec3_scale(outwards, reach * 0.55f)));
		vec3_t half_width = vec3_scale(vec3_cross(direction, outwards), count > 1 ? 0.0016f : 0.003f);
		uint32_t left = add_vertex(mesh, shape_first, from, vec3_scale(half_width, -1.0f), normal, vec3_scale(color, 0.9f), 1.0f);
		uint32_t right = add_vertex(mesh, shape_first, from, half_width, normal, color, 1.0f);
		uint32_t end = add_vertex(mesh, shape_first, tip, vec3_make(0.0f, 0.0f, 0.0f), normal, vec3_scale(color, 1.1f), 1.0f);

		add_triangle(mesh, left, right, end);
	}
}

// A blade from its foot up, bending over as it goes
static void add_blade(tuft_mesh_t *mesh, uint32_t shape_first, const blade_t *blade)
{
	vec3_t outwards = vec3_make(SDL_cosf(blade->azimuth), 0.0f, SDL_sinf(blade->azimuth));
	vec3_t side = vec3_make(-outwards.z, 0.0f, outwards.x);
	vec3_t point = blade->foot;
	float twist = random_between(-0.7f, 0.7f);
	float segment_meters = blade->length / (float)blade->segments;
	uint32_t before[4] = { 0u, 0u, 0u, 0u };   // the left edge, the keel twice (a face each), the right edge

	side = vec3_normalize(vec3_add(vec3_scale(side, SDL_cosf(twist)), vec3_scale(outwards, SDL_sinf(twist))));
	for (int i = 0; i <= blade->segments; i++)
	{
		float along = (float)i / (float)blade->segments;
		float angle = blade->lean + blade->droop * SDL_powf(along, 1.4f) * 1.3f + (along > blade->break_at ? 1.35f : 0.0f);
		bool tip = i == blade->segments;
		uint32_t now[4];
		vec3_t direction;
		vec3_t normal;
		vec3_t color;
		vec3_t half_width;
		float width;

		angle = SDL_min(angle, 2.6f);
		direction = vec3_add(vec3_scale(outwards, SDL_sinf(angle)), vec3_make(0.0f, SDL_cosf(angle), 0.0f));
		if (i > 0)
		{
			point = vec3_add(point, vec3_scale(direction, segment_meters));
			point.y = SDL_max(point.y, 0.004f);
		}
		// (its width kept most of the way up, then the point; a stalk's nearly to its end)
		width = blade->seeds ? blade->width * (1.0f - 0.5f * along)
			: blade->width * (0.75f + 0.25f * smooth(0.0f, 0.3f, along)) * (1.0f - SDL_powf(along, 2.6f));
		normal = vec3_normalize(vec3_cross(side, direction));
		if (normal.y < 0.0f)
		{
			normal = vec3_scale(normal, -1.0f);
		}
		// (darker low down, in the tuft's own shade)
		color = vec3_scale(blend(blade->foot_color, blade->tip_color, smooth(0.0f, 0.55f, along)), 0.8f + 0.2f * smooth(0.0f, 0.7f, along));
		half_width = vec3_scale(side, width * 0.5f);
		{
			vec3_t rounding = vec3_scale(side, blade->folded ? 0.75f : -0.35f);
			vec3_t left_normal = vec3_add(normal, rounding);
			vec3_t right_normal = vec3_subtract(normal, rounding);

			if (tip && !blade->seeds)
			{
				// (one point, and one more for a folded blade's other face)
				now[0] = add_vertex(mesh, shape_first, point, vec3_make(0.0f, 0.0f, 0.0f), blade->folded ? left_normal : normal, color, along);
				now[3] = blade->folded ? add_vertex(mesh, shape_first, point, vec3_make(0.0f, 0.0f, 0.0f), right_normal, color, along) : now[0];
				now[1] = now[0];
				now[2] = now[3];
			}
			else
			{
				now[0] = add_vertex(mesh, shape_first, point, vec3_scale(half_width, -1.0f), left_normal, color, along);
				now[3] = add_vertex(mesh, shape_first, point, half_width, right_normal, color, along);
				now[1] = now[0];
				now[2] = now[3];
				if (blade->folded)
				{
					vec3_t keel = vec3_subtract(point, vec3_scale(normal, width * 0.42f));
					vec3_t keel_color = vec3_scale(color, 0.86f);

					now[1] = add_vertex(mesh, shape_first, keel, vec3_make(0.0f, 0.0f, 0.0f), left_normal, keel_color, along);
					now[2] = add_vertex(mesh, shape_first, keel, vec3_make(0.0f, 0.0f, 0.0f), right_normal, keel_color, along);
				}
			}
		}
		if (i > 0)
		{
			bool pointed = tip && !blade->seeds;

			if (blade->folded)
			{
				add_triangle(mesh, before[0], before[1], now[0]);
				add_triangle(mesh, before[2], before[3], now[3]);
				if (!pointed)
				{
					add_triangle(mesh, before[1], now[1], now[0]);
					add_triangle(mesh, before[2], now[3], now[2]);
				}
			}
			else
			{
				add_triangle(mesh, before[0], before[3], now[0]);
				if (!pointed)
				{
					add_triangle(mesh, before[3], now[3], now[0]);
				}
			}
		}
		// (none on the last level: specks smaller than a pixel)
		if (blade->seeds && along > 0.7f && blade->segments >= 5)
		{
			add_seeds(mesh, shape_first, point, direction, side, normal, color, along, segment_meters, blade->segments >= 8 ? 3 : 1);
		}
		SDL_memcpy(before, now, sizeof(before));
	}
}

// A tuft: fewer blades, wider, of fewer segments at each level further
static void add_tuft(tuft_mesh_t *mesh, const look_t *look, int kind_index, int shape, int level)
{
	// (together they cover as much at every level)
	static const float blade_share[LEVEL_COUNT] = { 1.0f, 0.55f, 0.30f };
	static const float wider[LEVEL_COUNT] = { 1.0f, 1.8f, 3.3f };
	const tuft_kind_t *kind = &kinds[kind_index];
	const vec3_t earth = color_of(look->earth[0], look->earth[1], look->earth[2]);
	const vec3_t green = color_of(look->dark[0], look->dark[1], look->dark[2]);
	const vec3_t pale_green = color_of(look->light[0], look->light[1], look->light[2]);
	const vec3_t stalk_color = color_of(look->stalk[0], look->stalk[1], look->stalk[2]);
	const vec3_t straw = color_of(0.60f, 0.53f, 0.34f);
	const vec3_t pale_straw = color_of(0.72f, 0.64f, 0.43f);
	const vec3_t old = color_of(0.42f, 0.35f, 0.24f);
	uint32_t shape_first = mesh->vertex_count;
	float heavy_side;
	int blade_count;

	random_state = spot_hash(kind_index * 17 + 3, shape * 31 + 5);
	blade_count = (int)SDL_ceilf((float)(kind->blades + (int)(random_unit() * (float)kind->blades_more)) * blade_share[level]);
	heavy_side = random_between(0.0f, 2.0f * SDL_PI_F);
	for (int i = 0; i < blade_count; i++)
	{
		blade_t blade;
		float around = random_between(0.0f, 2.0f * SDL_PI_F);
		float from_middle = kind->foot_meters * SDL_sqrtf(random_unit());
		bool dry;

		SDL_zero(blade);
		blade.foot = vec3_make(SDL_cosf(around) * from_middle, -0.01f, SDL_sinf(around) * from_middle);
		blade.azimuth = random_unit() < 0.3f ? heavy_side + random_between(-0.6f, 0.6f) : around + random_between(-0.9f, 0.9f);
		dry = random_unit() < kind->dry_share * look->dry_times;
		if (dry)
		{
			blade.tip_color = random_unit() < 0.3f ? old : blend(straw, pale_straw, random_unit());
		}
		else
		{
			blade.tip_color = blend(green, pale_green, random_unit());
		}
		blade.tip_color = vec3_scale(blade.tip_color, random_between(0.8f, 1.15f));
		blade.foot_color = blend(earth, blade.tip_color, dry ? 0.6f : 0.45f);
		blade.length = kind->length_meters + kind->length_more * SDL_powf(random_unit(), 1.4f);
		blade.lean = (kind->lean_degrees + kind->lean_more * random_unit()) * SDL_PI_F / 180.0f;
		blade.droop = kind->droop * random_between(0.4f, 1.3f);
		blade.width = kind->width_meters * random_between(0.75f, 1.25f) * wider[level];
		blade.segments = level == 2 ? 1 : (level == 1 ? 2 : (blade.length > 0.2f ? 5 : (blade.length > 0.09f ? 4 : 2)));
		blade.folded = kind->folded && level == 0;
		blade.break_at = random_unit() < kind->broken_share ? random_between(0.35f, 0.75f) : 2.0f;
		add_blade(mesh, shape_first, &blade);
	}
	for (int i = 0; i < SDL_min(kind->straws, level == 2 ? 1 : look->most_straws); i++)
	{
		static const int straw_segments[LEVEL_COUNT] = { 10, 5, 3 };
		blade_t stalk;

		SDL_zero(stalk);
		stalk.tip_color = vec3_scale(stalk_color, random_between(0.8f, 1.15f));
		stalk.foot_color = blend(earth, stalk.tip_color, 0.6f);
		stalk.azimuth = random_between(0.0f, 2.0f * SDL_PI_F);
		stalk.foot = vec3_make(SDL_cosf(stalk.azimuth) * 0.02f, 0.0f, SDL_sinf(stalk.azimuth) * 0.02f);
		stalk.lean = random_between(0.03f, 0.28f);
		stalk.droop = random_between(0.1f, 0.45f);
		stalk.length = random_between(0.40f, 0.68f);
		// (hardly wider far off: their straw ran together into a pale band)
		stalk.width = 0.0036f * (level == 0 ? 1.0f : 1.4f);
		stalk.segments = straw_segments[level];
		stalk.break_at = 2.0f;
		stalk.seeds = true;
		add_blade(mesh, shape_first, &stalk);
	}
}

// --- The placing ----------------------------------------------------------

// How much turf there (0..1): terrain_materials.glsl's scatter_turf
static float turf_at(const look_t *look, float x, float z)
{
	float broad = noise_lattice_value(x * 0.28f + 31.0f, z * 0.28f + 11.0f);
	float middling = noise_lattice_value(x * 0.95f + 5.0f, z * 0.95f + 71.0f);
	float fine = noise_lattice_value(x * 3.1f, z * 3.1f + 9.0f);

	return smooth(look->turf_from, look->turf_to, broad * 0.55f + middling * 0.30f + fine * 0.15f);
}

// The ground's height on the terrain's own two triangles a cell (the
// quad split from corner 10 to corner 01, terrain_renderer.c), and how
// much it rises a meter along x and z
static float ground_height(const terrain_t *terrain, float x, float z, float rise_out[2])
{
	float grid_x = SDL_clamp(x / terrain->cell_size_meters, 0.0f, (float)(terrain->size - 1));
	float grid_z = SDL_clamp(z / terrain->cell_size_meters, 0.0f, (float)(terrain->size - 1));
	int32_t cell_x = (int32_t)grid_x;
	int32_t cell_z = (int32_t)grid_z;
	float within_x = grid_x - (float)cell_x;
	float within_z = grid_z - (float)cell_z;
	float height_10 = terrain_height_meters_clamped(terrain, cell_x + 1, cell_z);
	float height_01 = terrain_height_meters_clamped(terrain, cell_x, cell_z + 1);

	if (within_x + within_z <= 1.0f)
	{
		float height_00 = terrain_height_meters_clamped(terrain, cell_x, cell_z);

		rise_out[0] = (height_10 - height_00) / terrain->cell_size_meters;
		rise_out[1] = (height_01 - height_00) / terrain->cell_size_meters;
		return height_00 + within_x * (height_10 - height_00) + within_z * (height_01 - height_00);
	}
	{
		float height_11 = terrain_height_meters_clamped(terrain, cell_x + 1, cell_z + 1);

		rise_out[0] = (height_11 - height_01) / terrain->cell_size_meters;
		rise_out[1] = (height_11 - height_10) / terrain->cell_size_meters;
		return height_11 - (1.0f - within_x) * (height_11 - height_01) - (1.0f - within_z) * (height_11 - height_10);
	}
}

// Whether tufts grow on the cell there: on grass and earth, nothing lying
// over it, nothing standing on it, no trial road
static bool grows_at(const terrain_t *terrain, float x, float z)
{
	int32_t cell_x;
	int32_t cell_z;
	const uint8_t *cell;

	if (!terrain_world_to_cell(terrain, x, z, &cell_x, &cell_z))
	{
		return false;
	}
	cell = &terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_z) * TERRAIN_MATERIAL_BYTES];
	return (cell[MATERIAL_MAP_BASE] == MATERIAL_GRASS || cell[MATERIAL_MAP_BASE] == MATERIAL_DIRT) && cell[MATERIAL_MAP_COVER] == MATERIAL_NONE
		&& cell[MATERIAL_MAP_SPARE] != MATERIAL_ROAD && (cell[MATERIAL_MAP_GROUND] & (MATERIAL_GROUND_NO_GRASS | MATERIAL_GROUND_HIDDEN)) == 0;
}

// Which kind stands there: short and laid ones where the turf thins, the
// tall ones together
static int kind_at(const look_t *look, float x, float z, float turf)
{
	float chance = random_unit();
	bool tall_place = noise_lattice_value(x * 0.45f + 90.0f, z * 0.45f) > 0.60f;

	if (look == &looks[SCATTER_LOOK_GREEN])
	{
		if (turf < 0.25f)
		{
			return chance < 0.50f ? KIND_SHORT : (chance < 0.80f ? KIND_FINE : KIND_BROAD);
		}
		if (tall_place)
		{
			return chance < 0.30f ? KIND_TALL : (chance < 0.65f ? KIND_FINE : (chance < 0.85f ? KIND_BROAD : KIND_SHORT));
		}
		return chance < 0.42f ? KIND_FINE : (chance < 0.67f ? KIND_BROAD : (chance < 0.75f ? KIND_TALL : KIND_SHORT));
	}

	if (turf < 0.25f)
	{
		return chance < 0.55f ? KIND_SHORT : (chance < 0.85f ? KIND_LAID : KIND_FINE);
	}
	if (tall_place)
	{
		return chance < 0.34f ? KIND_TALL : (chance < 0.55f ? KIND_LAID : (chance < 0.80f ? KIND_FINE : KIND_SHORT));
	}
	return chance < 0.40f ? KIND_FINE : (chance < 0.52f ? KIND_BROAD : (chance < 0.62f ? KIND_LAID : (chance < 0.66f ? KIND_TALL : KIND_SHORT)));
}

// The tufts of the disc round (x, z), and how many of each shape
static tuft_t *place_tufts(const terrain_t *terrain, const look_t *look, float x, float z, uint32_t *tuft_count_out, uint32_t shape_counts[SHAPE_COUNT])
{
	int32_t first_x = (int32_t)SDL_floorf((x - SCATTER_TEST_RADIUS_METERS) / SPOT_METERS);
	int32_t first_z = (int32_t)SDL_floorf((z - SCATTER_TEST_RADIUS_METERS) / SPOT_METERS);
	int32_t side = (int32_t)SDL_ceilf(2.0f * SCATTER_TEST_RADIUS_METERS / SPOT_METERS) + 1;
	tuft_t *tufts = SDL_malloc(sizeof(tuft_t) * (size_t)side * (size_t)side);
	uint32_t tuft_count = 0;

	SDL_memset(shape_counts, 0, sizeof(uint32_t) * SHAPE_COUNT);
	*tuft_count_out = 0;
	if (tufts == NULL)
	{
		return NULL;
	}
	for (int32_t j = 0; j < side; j++)
	{
		for (int32_t i = 0; i < side; i++)
		{
			float spot_x;
			float spot_z;
			float away_x;
			float away_z;
			float turf;
			float size;
			float rise[2];
			int shape;
			tuft_t *tuft;

			random_state = spot_hash(first_x + i, first_z + j);
			spot_x = ((float)(first_x + i) + random_unit()) * SPOT_METERS;
			spot_z = ((float)(first_z + j) + random_unit()) * SPOT_METERS;
			away_x = spot_x - x;
			away_z = spot_z - z;
			if (away_x * away_x + away_z * away_z > SCATTER_TEST_RADIUS_METERS * SCATTER_TEST_RADIUS_METERS)
			{
				continue;
			}
			turf = turf_at(look, spot_x, spot_z);
			if (random_unit() > look->bare_chance + look->turf_chance * turf || !grows_at(terrain, spot_x, spot_z))
			{
				continue;
			}
			shape = kind_at(look, spot_x, spot_z, turf) * SHAPES_PER_KIND + SDL_min((int)(random_unit() * SHAPES_PER_KIND), SHAPES_PER_KIND - 1);
			size = random_between(0.75f, 1.25f) * (0.8f + 0.4f * turf);
			tuft = &tufts[tuft_count++];
			tuft->x = spot_x;
			tuft->y = ground_height(terrain, spot_x, spot_z, rise);
			tuft->rise[0] = (int16_t)SDL_lroundf(SDL_clamp(rise[0] / MOST_RISE, -1.0f, 1.0f) * 32767.0f);
			tuft->rise[1] = (int16_t)SDL_lroundf(SDL_clamp(rise[1] / MOST_RISE, -1.0f, 1.0f) * 32767.0f);
			tuft->z = spot_z;
			tuft->packed = (uint32_t)unsigned_byte((size - LEAST_SIZE) / SIZE_RANGE) | (uint32_t)unsigned_byte(random_unit()) << 8
				| (uint32_t)unsigned_byte(random_unit()) << 16 | (uint32_t)shape << 24;
			shape_counts[shape]++;
		}
	}
	*tuft_count_out = tuft_count;
	return tufts;
}

// --- The trial ------------------------------------------------------------

static bool make_pipelines(scatter_test_t *scatter)
{
	static const SDL_GPUVertexBufferDescription buffers[2] =
	{
		{ 0, sizeof(tuft_vertex_t), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
		{ 1, sizeof(uint32_t) * SHOWN_WORDS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	};
	static const SDL_GPUVertexAttribute attributes[6] =
	{
		{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
		{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 12 },
		{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_UBYTE4_NORM, 16 },
		{ 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 20 },
		{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT4, 0 },
		{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT, 16 },
	};
	gpu_compute_layout_t layout;
	gpu_pipeline_info_t info;

	SDL_zero(layout);
	layout.samplers = 5;
	layout.readonly_storage_buffers = 1;
	layout.readwrite_storage_buffers = 2;
	layout.uniform_buffers = 2;
	layout.threads_x = CULL_THREADS;
	scatter->cull_pipeline = gpu_load_compute("scatter_test.comp", &layout);
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("scatter_test.vert", 0, 0, 2);
	// (as the blades': grass.c)
	info.fragment_shader = gpu_table_available() && gpu_rays_available() ? gpu_load_shader("grass.frag.shadows", 3, LIGHTS_STORAGE_BUFFERS, 1) : NULL;
	if (info.fragment_shader == NULL)
	{
		info.fragment_shader = gpu_load_shader("grass.frag", 3, LIGHTS_STORAGE_BUFFERS, 1);
	}
	info.vertex_buffers = buffers;
	info.vertex_buffer_count = 2;
	info.vertex_attributes = attributes;
	info.vertex_attribute_count = 6;
	info.primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.depth_test = true;
	info.depth_write = true;
	info.multisampled = true;
	if (info.vertex_shader != NULL && info.fragment_shader != NULL)
	{
		scatter->pipeline = gpu_make_pipeline(&info, "scatter trial");
	}
	if (info.vertex_shader != NULL)
	{
		gpu_release_shader(info.vertex_shader);
	}
	if (info.fragment_shader != NULL)
	{
		gpu_release_shader(info.fragment_shader);
	}
	return scatter->cull_pipeline != NULL && scatter->pipeline != NULL;
}

// The disc's grass cells marked: shown as earth (terrain_renderer.c)
static void mark_cells(terrain_t *terrain, float x, float z)
{
	int32_t reach = (int32_t)SDL_ceilf(SCATTER_TEST_RADIUS_METERS / terrain->cell_size_meters);
	int32_t middle_x = (int32_t)SDL_lroundf(x / terrain->cell_size_meters);
	int32_t middle_z = (int32_t)SDL_lroundf(z / terrain->cell_size_meters);

	for (int32_t cell_z = SDL_max(middle_z - reach, 0); cell_z <= SDL_min(middle_z + reach, terrain->size - 1); cell_z++)
	{
		for (int32_t cell_x = SDL_max(middle_x - reach, 0); cell_x <= SDL_min(middle_x + reach, terrain->size - 1); cell_x++)
		{
			float away_x = (float)cell_x * terrain->cell_size_meters - x;
			float away_z = (float)cell_z * terrain->cell_size_meters - z;
			uint8_t *cell = &terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_z) * TERRAIN_MATERIAL_BYTES];

			if (away_x * away_x + away_z * away_z <= SCATTER_TEST_RADIUS_METERS * SCATTER_TEST_RADIUS_METERS && cell[MATERIAL_MAP_BASE] == MATERIAL_GRASS
				&& cell[MATERIAL_MAP_SPARE] != MATERIAL_ROAD)
			{
				cell[MATERIAL_MAP_SPARE] = MATERIAL_SCATTER;
			}
		}
	}
	terrain_mark_materials_changed(terrain, 0, 0, terrain->size - 1, terrain->size - 1);
}

static void unmark_cells(terrain_t *terrain)
{
	size_t cell_count = (size_t)terrain->size * (size_t)terrain->size;

	for (size_t i = 0; i < cell_count; i++)
	{
		uint8_t *spare = &terrain->materials[i * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_SPARE];

		if (*spare == MATERIAL_SCATTER)
		{
			*spare = MATERIAL_NONE;
		}
	}
	terrain_mark_materials_changed(terrain, 0, 0, terrain->size - 1, terrain->size - 1);
}

void scatter_test_clear(scatter_test_t *scatter, terrain_t *terrain, terrain_renderer_t *renderer)
{
	gpu_buffer_t *buffers[6] = { scatter->vertex_buffer, scatter->index_buffer, scatter->tuft_buffer, scatter->shown_buffer, scatter->count_buffer,
		scatter->argument_buffer };

	for (int i = 0; i < 6; i++)
	{
		if (buffers[i] != NULL)
		{
			gpu_release_buffer(buffers[i]);
		}
	}
	if (scatter->cull_pipeline != NULL)
	{
		gpu_release_compute_pipeline(scatter->cull_pipeline);
	}
	if (scatter->pipeline != NULL)
	{
		gpu_release_pipeline(scatter->pipeline);
	}
	if (scatter->tuft_count > 0 && terrain != NULL && terrain->materials != NULL)
	{
		unmark_cells(terrain);
	}
	if (renderer != NULL)
	{
		SDL_zeroa(renderer->scatter_window);
	}
	SDL_zerop(scatter);
}

scatter_look_t scatter_test_look(const char *name)
{
	int look = 0;

	while (look < SCATTER_LOOK_COUNT && SDL_strcasecmp(looks[look].name, name) != 0)
	{
		look++;
	}
	return (scatter_look_t)look;
}

bool scatter_test_lay(scatter_test_t *scatter, terrain_t *terrain, terrain_renderer_t *renderer, scatter_look_t look, float x, float z)
{
	uint64_t start = SDL_GetPerformanceCounter();
	uint32_t arguments[DRAW_COUNT][DRAW_ARGUMENT_WORDS];
	uint32_t shape_counts[SHAPE_COUNT];
	uint32_t level_triangles[LEVEL_COUNT];
	uint32_t tuft_count = 0;
	uint32_t shown_first = 0;
	tuft_mesh_t mesh;
	tuft_t *tufts;

	scatter_test_clear(scatter, terrain, renderer);
	if (terrain->materials == NULL)
	{
		return false;
	}
	tufts = place_tufts(terrain, &looks[look], x, z, &tuft_count, shape_counts);
	if (tufts == NULL || tuft_count == 0)
	{
		SDL_free(tufts);
		return false;
	}
	SDL_zero(mesh);
	SDL_zeroa(level_triangles);
	for (int shape = 0; shape < SHAPE_COUNT; shape++)
	{
		for (int level = 0; level < LEVEL_COUNT; level++)
		{
			uint32_t *draw = arguments[shape * LEVEL_COUNT + level];

			draw[2] = mesh.index_count;
			draw[3] = mesh.vertex_count;
			add_tuft(&mesh, &looks[look], shape / SHAPES_PER_KIND, shape % SHAPES_PER_KIND, level);
			draw[0] = mesh.index_count - draw[2];
			draw[1] = 0;
			// (room for every one of the shape at each level)
			draw[4] = shown_first;
			shown_first += shape_counts[shape];
			level_triangles[level] += draw[0] / 3;
		}
	}
	if (!mesh.failed && make_pipelines(scatter))
	{
		scatter->vertex_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, mesh.vertex_count * (uint32_t)sizeof(tuft_vertex_t));
		scatter->index_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, mesh.index_count * (uint32_t)sizeof(uint32_t));
		scatter->tuft_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, tuft_count * (uint32_t)sizeof(tuft_t));
		scatter->shown_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			shown_first * SHOWN_WORDS * (uint32_t)sizeof(uint32_t));
		scatter->count_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, sizeof(arguments));
		scatter->argument_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDIRECT, sizeof(arguments));
	}
	if (scatter->vertex_buffer == NULL || scatter->index_buffer == NULL || scatter->tuft_buffer == NULL || scatter->shown_buffer == NULL
		|| scatter->count_buffer == NULL || scatter->argument_buffer == NULL)
	{
		SDL_free(mesh.vertices);
		SDL_free(mesh.indices);
		SDL_free(tufts);
		scatter_test_clear(scatter, terrain, renderer);
		return false;
	}
	gpu_vram_name(scatter->tuft_buffer, "scatter trial");
	gpu_vram_name(scatter->shown_buffer, "scatter trial");
	gpu_upload_buffer(scatter->vertex_buffer, 0, mesh.vertices, sizeof(tuft_vertex_t) * mesh.vertex_count);
	gpu_upload_buffer(scatter->index_buffer, 0, mesh.indices, sizeof(uint32_t) * mesh.index_count);
	gpu_upload_buffer(scatter->tuft_buffer, 0, tufts, sizeof(tuft_t) * tuft_count);
	gpu_upload_buffer(scatter->count_buffer, 0, arguments, sizeof(arguments));
	SDL_free(mesh.vertices);
	SDL_free(mesh.indices);
	SDL_free(tufts);
	scatter->tuft_count = tuft_count;
	mark_cells(terrain, x, z);
	renderer->scatter_window[0] = x;
	renderer->scatter_window[1] = z;
	renderer->scatter_window[2] = SCATTER_TEST_RADIUS_METERS;
	renderer->scatter_window[3] = (float)look + 1.0f;
	SDL_Log("The trial scatter, %s: %u tufts within %.0f m, laid in %.0f ms; a tuft has %u, %u, %u triangles on average (from 0, %.0f, %.0f m)", looks[look].name, tuft_count,
		(double)SCATTER_TEST_RADIUS_METERS, (double)(SDL_GetPerformanceCounter() - start) * 1000.0 / (double)SDL_GetPerformanceFrequency(),
		level_triangles[0] / SHAPE_COUNT, level_triangles[1] / SHAPE_COUNT, level_triangles[2] / SHAPE_COUNT, (double)LEVEL_1_METERS, (double)LEVEL_2_METERS);
	return true;
}

static void dispatch(const scatter_test_t *scatter, const grass_world_t *world, cull_uniforms_t *uniforms, int mode, uint32_t threads)
{
	// (what is not there: anything stands in, not read, as the blades' scatter has it)
	gpu_sampled_texture_t samplers[5] =
	{
		{ world->variation_texture, gpu.linear_repeat },
		{ world->sky_occlusion_texture != NULL ? world->sky_occlusion_texture : world->variation_texture, gpu.linear_clamp },
		{ world->sky_layers_texture != NULL ? world->sky_layers_texture : world->variation_texture, gpu.linear_clamp },
		{ world->cloud_shadow_texture != NULL ? world->cloud_shadow_texture : world->variation_texture, gpu.linear_repeat },
		{ world->water_texture, gpu.nearest_clamp },
	};
	SDL_GPUStorageBufferReadWriteBinding read_write[2];
	gpu_buffer_t *read_only[1] = { scatter->tuft_buffer };
	gpu_compute_pass_t *compute;

	SDL_zeroa(read_write);
	read_write[0].buffer = scatter->shown_buffer;
	read_write[1].buffer = scatter->count_buffer;
	compute = gpu_compute_begin_described(NULL, 0, read_write, 2);
	if (compute == NULL)
	{
		return;
	}
	gpu_compute_pipeline(compute, scatter->cull_pipeline);
	gpu_compute_textures(compute, 0, samplers, 5);
	gpu_compute_read_buffers(compute, 0, read_only, 1);
	uniforms->control[0] = mode;
	gpu_compute_push_block(0, world->scene, sizeof(*world->scene));
	gpu_compute_push_block(1, uniforms, sizeof(*uniforms));
	gpu_compute_dispatch(compute, (threads + CULL_THREADS - 1) / CULL_THREADS, 1, 1);
	gpu_compute_end(compute);
}

void scatter_test_prepare(scatter_test_t *scatter, const camera_t *camera, const grass_world_t *world)
{
	cull_uniforms_t uniforms;
	frustum_t frustum = frustum_from_matrix(camera->view_projection);
	gpu_copy_pass_t *copy;

	scatter->prepared = false;
	if (scatter->tuft_count == 0 || gpu_commands() == NULL || world->scene == NULL || world->variation_texture == NULL || world->water_texture == NULL
		|| world->far_shadow_texture == NULL || world->near_shadow_texture == NULL)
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
	uniforms.eye[3] = FULL_METERS;
	uniforms.levels[0] = LEVEL_1_METERS;
	uniforms.levels[1] = LEVEL_2_METERS;
	uniforms.levels[2] = (float)world->map_size;
	uniforms.levels[3] = world->cell_size_meters;
	uniforms.control[1] = (int32_t)scatter->tuft_count;
	uniforms.control[2] = DRAW_COUNT;
	// (the frame's uploads go up only after this: what was laid since the
	// last one has to be there before the shader reads it)
	if (!scatter->uploaded)
	{
		gpu_flush_uploads();
		scatter->uploaded = true;
	}
	dispatch(scatter, world, &uniforms, MODE_BEGIN, DRAW_COUNT);
	dispatch(scatter, world, &uniforms, MODE_CULL, scatter->tuft_count);
	copy = gpu_copy_begin();
	if (copy == NULL)
	{
		return;
	}
	{
		SDL_GPUBufferLocation source = { scatter->count_buffer, 0 };
		SDL_GPUBufferLocation destination = { scatter->argument_buffer, 0 };

		gpu_copy_buffer_at(copy, &source, &destination, sizeof(uint32_t) * DRAW_COUNT * DRAW_ARGUMENT_WORDS);
	}
	gpu_copy_end(copy);
	scatter->prepared = true;
}

void scatter_test_draw(scatter_test_t *scatter, gpu_render_pass_t *pass, const camera_t *camera, uint32_t scene_height,
	const render_settings_t *render, const grass_world_t *world)
{
	draw_uniforms_t uniforms;

	if (!scatter->prepared || pass == NULL)
	{
		return;
	}
	SDL_zero(uniforms);
	if (world->wind_uniform != NULL)
	{
		SDL_memcpy(uniforms.wind, world->wind_uniform, sizeof(float) * 4);
		uniforms.gusts[0] = world->wind_uniform[4];
		uniforms.gusts[1] = world->wind_uniform[5];
	}
	uniforms.gusts[2] = GALE_BOW;
	uniforms.gusts[3] = render->grass_gust_sheen;
	// (the matrix's second row, without where the eye is: as long as the
	// view's own zoom, its turn changes nothing of it)
	{
		const float *m = camera->view_projection.m;
		float zoom = SDL_sqrtf(m[1] * m[1] + m[5] * m[5] + m[9] * m[9]);

		uniforms.screen[0] = 2.0f / (SDL_max(zoom, 0.01f) * (float)SDL_max(scene_height, 1u));
	}
	gpu_pass_pipeline(pass, scatter->pipeline);
	{
		gpu_buffer_binding_t vertices[2] = { { scatter->vertex_buffer, 0 }, { scatter->shown_buffer, 0 } };
		gpu_sampled_texture_t fragment_samplers[3] =
		{
			{ world->far_shadow_texture, gpu.shadow_compare },
			{ world->near_shadow_texture, gpu.shadow_compare },
			{ world->variation_texture, gpu.linear_repeat },
		};

		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, fragment_samplers, 3);
		lights_bind(pass);
		gpu_pass_vertex_bindings(pass, 0, vertices, 2);
	}
	gpu_pass_index_buffer(pass, scatter->index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
	gpu_push_block(GPU_STAGE_VERTEX, 1, &uniforms, sizeof(uniforms));
	gpu_draw_indexed_indirect(pass, scatter->argument_buffer, 0, DRAW_COUNT);
}
