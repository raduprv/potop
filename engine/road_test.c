// The trial road. See road_test.h.

#include "road_test.h"

#include <SDL3/SDL.h>

#include "gpu.h"
#include "material_map.h"
#include "noise_lattice.h"

#define ROAD_LENGTH_METERS 100.0f
#define ROAD_POINT_COUNT 201               // one every half a meter
#define ROAD_FIRST_METERS 2.0f             // starts so far ahead
#define ROAD_BEND_RADIANS 0.5f             // turns this far to one side, then as far to the other
// How far from its middle its dirt may reach at most (the shader's), and
// how many cells away from a pixel the shader's gather may look (the
// borders between cells moved by noise, the four cells round it)
#define ROAD_MOST_HALF_WIDTH_METERS 2.8f
#define ROAD_GATHER_CELLS 2.6f

// How much of the ground's color its earth takes, and over how many texels
// either way that is smoothed (twice: some three meters)
#define ROAD_TINT_SHARE 0.3f
// ...where it is that ground itself, its crust crushed: nearly all of it,
// somewhat darker than where no wheel went
#define ROAD_TINT_CRUST_SHARE 0.75f
#define ROAD_CRUST_TONE 0.86f
#define ROAD_TINT_REACH_TEXELS 4

// A piece (tools/rock_roadside.h: WAY_METERS along its z, WAY_HALF_WIDE)
#define WAY_METERS 3.2f
#define WAY_HALF_WIDE 2.35f
#define WAY_KINDS 4
#define WAY_MOST_PIECES 48

typedef struct
{
	float x;
	float z;
} road_point_t;

// Its middle: an S, bending to one side and back
static void road_points(road_point_t points[ROAD_POINT_COUNT], float x, float z, float yaw_degrees)
{
	const float segment_meters = ROAD_LENGTH_METERS / (float)(ROAD_POINT_COUNT - 1);
	float yaw = yaw_degrees * SDL_PI_F / 180.0f;
	float at_x = x - SDL_sinf(yaw) * ROAD_FIRST_METERS;
	float at_z = z - SDL_cosf(yaw) * ROAD_FIRST_METERS;

	for (int i = 0; i < ROAD_POINT_COUNT; i++)
	{
		float share = ((float)i + 0.5f) / (float)(ROAD_POINT_COUNT - 1);
		float heading = yaw + ROAD_BEND_RADIANS * SDL_sinf(2.0f * SDL_PI_F * share);

		points[i].x = at_x;
		points[i].z = at_z;
		at_x -= SDL_sinf(heading) * segment_meters;
		at_z -= SDL_cosf(heading) * segment_meters;
	}
}

// The nearest spot of the road to (x, z): how far to its side (positive to
// its right), how far from its nearer end (negative past it), its side's
// direction
typedef struct
{
	float across;
	float to_end;
	float along;                   // from its start
	float side_x;
	float side_z;
} road_spot_t;

static road_spot_t nearest_spot(const road_point_t *points, float x, float z)
{
	const float segment_meters = ROAD_LENGTH_METERS / (float)(ROAD_POINT_COUNT - 1);
	float nearest_squared = 1e30f;
	road_spot_t spot = { .side_x = 1.0f };

	for (int i = 0; i < ROAD_POINT_COUNT - 1; i++)
	{
		float direction_x = (points[i + 1].x - points[i].x) / segment_meters;
		float direction_z = (points[i + 1].z - points[i].z) / segment_meters;
		float from_x = x - points[i].x;
		float from_z = z - points[i].z;
		float along = from_x * direction_x + from_z * direction_z;
		float on_segment = SDL_clamp(along, 0.0f, segment_meters);
		float away_x = from_x - direction_x * on_segment;
		float away_z = from_z - direction_z * on_segment;
		float distance_squared = away_x * away_x + away_z * away_z;

		if (distance_squared < nearest_squared)
		{
			float whole;

			// (past its ends the first and the last segment go on straight:
			// the distance to the side does not jump there)
			if (i > 0)
			{
				along = SDL_max(along, 0.0f);
			}
			if (i < ROAD_POINT_COUNT - 2)
			{
				along = SDL_min(along, segment_meters);
			}
			nearest_squared = distance_squared;
			whole = (float)i * segment_meters + along;
			away_x = from_x - direction_x * along;
			away_z = from_z - direction_z * along;
			spot.side_x = -direction_z;
			spot.side_z = direction_x;
			spot.across = SDL_sqrtf(away_x * away_x + away_z * away_z);
			if (away_x * spot.side_x + away_z * spot.side_z < 0.0f)
			{
				spot.across = -spot.across;
			}
			spot.along = whole;
			spot.to_end = SDL_min(whole, ROAD_LENGTH_METERS - whole);
		}
	}
	return spot;
}

// The one there is, for the grass (road_test_growth)
static struct
{
	bool laid;
	road_point_t points[ROAD_POINT_COUNT];
	// Where its asphalt lies: from so far along it to so far
	int piece_count;
	float pieces[WAY_MOST_PIECES][2];
} the_road;

static float smooth_between(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

float road_test_growth(float x, float z)
{
	road_spot_t spot;
	float aside;
	bool covered = false;

	if (!the_road.laid)
	{
		return 1.0f;
	}
	spot = nearest_spot(the_road.points, x, z);
	aside = SDL_fabsf(spot.across) + 0.5f * (noise_lattice_value(x * 1.9f + 7.0f, z * 1.9f + 3.0f) - 0.5f);
	if (aside > WAY_HALF_WIDE + 0.6f || spot.to_end < 0.0f)
	{
		return 1.0f;
	}
	for (int i = 0; i < the_road.piece_count && !covered; i++)
	{
		covered = spot.along >= the_road.pieces[i][0] && spot.along <= the_road.pieces[i][1];
	}
	if (covered)
	{
		return smooth_between(WAY_HALF_WIDE - 0.25f, WAY_HALF_WIDE + 0.08f, aside);
	}
	// (the strip between the ruts; then from their outer sides on)
	return SDL_max(0.35f * (1.0f - smooth_between(0.20f, 0.42f, aside)), smooth_between(1.35f, 2.3f, aside));
}

static int16_t signed_unit(float value)
{
	return (int16_t)SDL_lroundf(SDL_clamp(value, -1.0f, 1.0f) * 32767.0f);
}

// A material's average color, linear
static void material_average(const material_set_t *materials, int material, float color_out[3])
{
	int layer = materials->first_layer[material];

	for (int i = 0; i < 3; i++)
	{
		color_out[i] = layer >= 0 && layer < MATERIAL_MAX_LAYERS ? SDL_powf((float)materials->layer_average[layer][i] / 255.0f, 2.2f) : 0.2f;
	}
}

// Smooths the tint along one axis (step: from a texel to the next along it,
// line: from one line to the next, in texels)
static void smooth_tint(const float *from, float *to, int step, int line)
{
#pragma omp parallel for schedule(static)
	for (int i = 0; i < ROAD_TEXTURE_SIDE; i++)
	{
		for (int j = 0; j < ROAD_TEXTURE_SIDE; j++)
		{
			for (int k = 0; k < 3; k++)
			{
				float sum = 0.0f;

				for (int offset = -ROAD_TINT_REACH_TEXELS; offset <= ROAD_TINT_REACH_TEXELS; offset++)
				{
					int at = SDL_clamp(j + offset, 0, ROAD_TEXTURE_SIDE - 1);

					sum += from[(i * line + at * step) * 3 + k];
				}
				to[(i * line + j * step) * 3 + k] = sum / (float)(2 * ROAD_TINT_REACH_TEXELS + 1);
			}
		}
	}
}

// How the ground colors the road's earth over the window (texels_out: the
// texture's other half). Grass does not: the road's own earth is what is
// under it
static bool make_tint(const terrain_t *terrain, const material_set_t *materials, float window_x, float window_z, float texel_meters,
	int16_t *texels_out)
{
	const size_t texel_count = (size_t)ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE;
	float *tint = SDL_malloc(sizeof(float) * 3 * texel_count);
	float *smoothed = SDL_malloc(sizeof(float) * 3 * texel_count);
	float material_tints[MATERIAL_COUNT][3];
	float road_color[3];

	if (tint == NULL || smoothed == NULL)
	{
		SDL_free(tint);
		SDL_free(smoothed);
		return false;
	}
	material_average(materials, MATERIAL_TRAMPLED_DIRT, road_color);
	for (int material = 0; material < MATERIAL_COUNT; material++)
	{
		float color[3];

		bool crust = material == MATERIAL_CLAY || material == MATERIAL_ARID;

		material_average(materials, material, color);
		for (int k = 0; k < 3; k++)
		{
			float ratio = material == MATERIAL_GRASS ? 1.0f : color[k] / SDL_max(road_color[k], 0.01f);

			material_tints[material][k] = SDL_min((1.0f + (crust ? ROAD_TINT_CRUST_SHARE : ROAD_TINT_SHARE) * (ratio - 1.0f)) * (crust ? ROAD_CRUST_TONE : 1.0f), ROAD_TINT_MOST);
		}
	}
	for (int v = 0; v < ROAD_TEXTURE_SIDE; v++)
	{
		for (int u = 0; u < ROAD_TEXTURE_SIDE; u++)
		{
			int32_t cell_x = (int32_t)SDL_lroundf((window_x + ((float)u + 0.5f) * texel_meters) / terrain->cell_size_meters);
			int32_t cell_y = (int32_t)SDL_lroundf((window_z + ((float)v + 0.5f) * texel_meters) / terrain->cell_size_meters);
			int32_t index = terrain_index(terrain, SDL_clamp(cell_x, 0, terrain->size - 1), SDL_clamp(cell_y, 0, terrain->size - 1));
			int base = SDL_min(terrain->materials[(size_t)index * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_BASE], MATERIAL_COUNT - 1);

			SDL_memcpy(&tint[(v * ROAD_TEXTURE_SIDE + u) * 3], material_tints[base], sizeof(material_tints[base]));
		}
	}
	for (int pass = 0; pass < 2; pass++)
	{
		smooth_tint(tint, smoothed, 1, ROAD_TEXTURE_SIDE);
		smooth_tint(smoothed, tint, ROAD_TEXTURE_SIDE, 1);
	}
	for (size_t i = 0; i < texel_count; i++)
	{
		for (int k = 0; k < 3; k++)
		{
			texels_out[i * 4 + (size_t)k] = signed_unit(tint[i * 3 + (size_t)k] / ROAD_TINT_MOST);
		}
		texels_out[i * 4 + 3] = 0;
	}
	SDL_free(tint);
	SDL_free(smoothed);
	return true;
}

static void unmark_cells(terrain_t *terrain)
{
	size_t cell_count = (size_t)terrain->size * (size_t)terrain->size;

	for (size_t i = 0; i < cell_count; i++)
	{
		uint8_t *spare = &terrain->materials[i * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_SPARE];

		// (the trial scatter's marks left: scatter_test.h)
		if (*spare == MATERIAL_ROAD)
		{
			*spare = MATERIAL_NONE;
		}
	}
	terrain_mark_materials_changed(terrain, 0, 0, terrain->size - 1, terrain->size - 1);
}

void road_test_clear(terrain_t *terrain, terrain_renderer_t *renderer)
{
	if (terrain->materials != NULL)
	{
		unmark_cells(terrain);
	}
	SDL_zeroa(renderer->road_window);
	SDL_zero(the_road);
}

bool road_test_lay(terrain_t *terrain, terrain_renderer_t *renderer, float x, float z, float yaw_degrees)
{
	const float texel_meters = 1.0f / ROAD_TEXTURE_TEXELS_PER_METER;
	road_point_t points[ROAD_POINT_COUNT];
	float minimum_x = 1e30f;
	float minimum_z = 1e30f;
	float maximum_x = -1e30f;
	float maximum_z = -1e30f;
	float window_x;
	float window_z;
	int16_t *texels;

	if (terrain->materials == NULL)
	{
		return false;
	}
	texels = SDL_malloc(sizeof(int16_t) * 4 * ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE * 2);
	if (texels == NULL)
	{
		return false;
	}
	if (renderer->road_texture == NULL)
	{
		renderer->road_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16B16A16_SNORM, ROAD_TEXTURE_SIDE,
			ROAD_TEXTURE_SIDE * 2, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (renderer->road_texture == NULL)
		{
			SDL_free(texels);
			return false;
		}
		gpu_vram_name(renderer->road_texture, "road trial");
	}

	road_points(points, x, z, yaw_degrees);
	for (int i = 0; i < ROAD_POINT_COUNT; i++)
	{
		minimum_x = SDL_min(minimum_x, points[i].x);
		minimum_z = SDL_min(minimum_z, points[i].z);
		maximum_x = SDL_max(maximum_x, points[i].x);
		maximum_z = SDL_max(maximum_z, points[i].z);
	}

	// Its texture, the road in the middle of the window
	window_x = 0.5f * (minimum_x + maximum_x) - 0.5f * ROAD_TEXTURE_SIDE * texel_meters;
	window_z = 0.5f * (minimum_z + maximum_z) - 0.5f * ROAD_TEXTURE_SIDE * texel_meters;
#pragma omp parallel for schedule(static)
	for (int v = 0; v < ROAD_TEXTURE_SIDE; v++)
	{
		for (int u = 0; u < ROAD_TEXTURE_SIDE; u++)
		{
			road_spot_t spot = nearest_spot(points, window_x + ((float)u + 0.5f) * texel_meters, window_z + ((float)v + 0.5f) * texel_meters);
			int16_t *texel = &texels[(v * ROAD_TEXTURE_SIDE + u) * 4];

			texel[0] = signed_unit(spot.across / ROAD_TEXTURE_REACH_METERS);
			texel[1] = signed_unit(spot.to_end / ROAD_TEXTURE_REACH_METERS);
			texel[2] = signed_unit(spot.side_x);
			texel[3] = signed_unit(spot.side_z);
		}
	}
	if (!make_tint(terrain, &renderer->materials, window_x, window_z, texel_meters, &texels[ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE * 4]))
	{
		SDL_free(texels);
		return false;
	}
	gpu_upload_texture(renderer->road_texture, 0, 0, 0, 0, ROAD_TEXTURE_SIDE, ROAD_TEXTURE_SIDE * 2, texels,
		sizeof(int16_t) * 4 * ROAD_TEXTURE_SIDE * ROAD_TEXTURE_SIDE * 2);
	SDL_free(texels);
	renderer->road_window[0] = window_x;
	renderer->road_window[1] = window_z;
	renderer->road_window[2] = ROAD_TEXTURE_TEXELS_PER_METER / (float)ROAD_TEXTURE_SIDE;
	renderer->road_window[3] = 1.0f;
	SDL_memcpy(the_road.points, points, sizeof(the_road.points));
	the_road.piece_count = 0;
	the_road.laid = true;

	// Its cells
	{
		float cell_size = terrain->cell_size_meters;
		float reach = ROAD_MOST_HALF_WIDTH_METERS + ROAD_GATHER_CELLS * cell_size;
		int32_t first_x = SDL_max((int32_t)SDL_floorf((minimum_x - reach) / cell_size), 0);
		int32_t first_y = SDL_max((int32_t)SDL_floorf((minimum_z - reach) / cell_size), 0);
		int32_t last_x = SDL_min((int32_t)SDL_ceilf((maximum_x + reach) / cell_size), terrain->size - 1);
		int32_t last_y = SDL_min((int32_t)SDL_ceilf((maximum_z + reach) / cell_size), terrain->size - 1);

		unmark_cells(terrain);
		for (int32_t cell_y = first_y; cell_y <= last_y; cell_y++)
		{
			for (int32_t cell_x = first_x; cell_x <= last_x; cell_x++)
			{
				road_spot_t spot = nearest_spot(points, (float)cell_x * cell_size, (float)cell_y * cell_size);

				if (SDL_fabsf(spot.across) <= reach && spot.to_end >= -reach)
				{
					terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_y) * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_SPARE] = MATERIAL_ROAD;
				}
			}
		}
	}
	return true;
}

// --- Asphalt ----------------------------------------------------------------

#define WAY_ACROSS_SAMPLES 7
#define WAY_ALONG_SAMPLES 5
// The ground may come so far over a piece's foot (its top is some 7 cm
// over it), and the road be raised at most so much to clear it
#define WAY_GROUND_OVER_METERS 0.04f
#define WAY_MOST_RAISED_METERS 0.30f
// Where it would have to be raised more than this, it is gone
#define WAY_GONE_RAISED_METERS 0.16f
// ...and here and there anyway: how likely a gap begins at a piece (of
// 256), how many pieces long at most
#define WAY_GAP_CHANCE 36u
#define WAY_GAP_MOST_PIECES 3u
// What is left lying where it is gone
#define WAY_LEFT_KINDS 4
// The object's own tilt (objects_update_rotation: its flatten times this)
#define FLATTEN_RADIANS 1.4f

// Where one piece ends and the next begins
typedef struct
{
	float x;
	float z;
	float side_x;                  // the road's right there
	float side_z;
	float height;                  // the ground's there, the mean across the road
	float roll;                    // its rise a meter to the right
	float raised;
} way_joint_t;

// A number of a place and of what is asked there, the same every time
static uint32_t way_chance(float x, float z, int which)
{
	uint32_t chance = (uint32_t)which * 2654435761u ^ (uint32_t)(int32_t)(x * 16.0f) * 0x8DA6B343u ^ (uint32_t)(int32_t)(z * 16.0f) * 0xD8163841u;

	chance ^= chance >> 15;
	chance *= 0x5BD1E995u;
	chance ^= chance >> 13;
	chance *= 0x5BD1E995u;
	return chance ^ chance >> 15;
}

static int way_types(const objects_t *objects, int types_out[WAY_KINDS])
{
	int count = 0;

	for (int i = 0; i < WAY_KINDS; i++)
	{
		char name[32];
		int type;

		SDL_snprintf(name, sizeof(name), "road_way_%d", i + 1);
		type = object_types_find(&objects->types, name);
		if (type >= 0 && objects->types.types[type].model >= 0)
		{
			types_out[count++] = type;
		}
	}
	return count;
}

// The road so many meters from its start (straight on past its end)
static way_joint_t joint_at(const terrain_t *terrain, const road_point_t *points, float along)
{
	const float segment_meters = ROAD_LENGTH_METERS / (float)(ROAD_POINT_COUNT - 1);
	int i = SDL_clamp((int)(along / segment_meters), 0, ROAD_POINT_COUNT - 2);
	float share = along / segment_meters - (float)i;
	float way_x = (points[i + 1].x - points[i].x) / segment_meters;
	float way_z = (points[i + 1].z - points[i].z) / segment_meters;
	way_joint_t joint = { 0 };
	float square = 0.0f;

	joint.x = points[i].x + share * (points[i + 1].x - points[i].x);
	joint.z = points[i].z + share * (points[i + 1].z - points[i].z);
	joint.side_x = -way_z;
	joint.side_z = way_x;
	for (int k = 0; k < WAY_ACROSS_SAMPLES; k++)
	{
		float across = WAY_HALF_WIDE * (2.0f * (float)k / (float)(WAY_ACROSS_SAMPLES - 1) - 1.0f);
		float height = terrain_sample_height_meters(terrain, joint.x + joint.side_x * across, joint.z + joint.side_z * across);

		joint.height += height / (float)WAY_ACROSS_SAMPLES;
		joint.roll += height * across;
		square += across * across;
	}
	joint.roll /= square;
	return joint;
}

void road_test_clear_asphalt(objects_t *objects)
{
	int types[WAY_KINDS];
	int type_count = way_types(objects, types);

	for (int k = 0; k < objects->instance_count; k++)
	{
		const object_instance_t *instance = &objects->instances[k];

		for (int i = 0; i < type_count; i++)
		{
			if (instance->type == types[i] && (instance->state & OBJECT_STATE_DEAD) == 0)
			{
				// (its road whole, with what lies in its gaps)
				if (instance->group != 0)
				{
					objects_kill_group(objects, instance->group);
				}
				else
				{
					objects_kill(objects, k);
				}
				break;
			}
		}
	}
}

// One of the road's objects, its foot at that height, tilted as the ground
// that rises so much a meter along x and z
static bool lay_tilted(const terrain_t *terrain, objects_t *objects, int type, int group, float x, float z, float height, float yaw, float rise_x, float rise_z)
{
	object_instance_t *instance;

	if (!objects_add(objects, terrain, type, x, z, yaw, 1.0f, group))
	{
		return false;
	}
	instance = &objects->instances[objects->instance_count - 1];
	instance->lift_meters = height - instance->ground_height;
	instance->y = height;
	// (it tips the way the ground falls)
	instance->flatten = SDL_atanf(SDL_sqrtf(rise_x * rise_x + rise_z * rise_z)) / FLATTEN_RADIANS;
	instance->flatten_yaw = SDL_atan2f(-rise_x, -rise_z);
	objects_update_rotation(instance);
	objects_touch(objects, objects->instance_count - 1);
	return true;
}

int road_test_lay_asphalt(const terrain_t *terrain, objects_t *objects, float x, float z, float yaw_degrees)
{
	road_point_t points[ROAD_POINT_COUNT];
	way_joint_t joints[WAY_MOST_PIECES + 1];
	float alongs[WAY_MOST_PIECES + 1];
	int types[WAY_KINDS];
	int type_count = way_types(objects, types);
	int piece_count = 0;
	int laid = 0;
	int before = -1;
	int left_types[WAY_LEFT_KINDS];
	int left_count = 0;
	int group;
	bool gone[WAY_MOST_PIECES] = { false };
	float along = 0.0f;

	if (type_count == 0)
	{
		return 0;
	}
	{
		static const char *const names[WAY_LEFT_KINDS] = { "road_chunks", "road_slab_1", "road_slab_2", "road_slabs_heaved" };

		for (int i = 0; i < WAY_LEFT_KINDS; i++)
		{
			int type = object_types_find(&objects->types, names[i]);

			if (type >= 0 && objects->types.types[type].model >= 0)
			{
				left_types[left_count++] = type;
			}
		}
	}
	group = objects_new_group(objects);
	road_points(points, x, z, yaw_degrees);
	joints[0] = joint_at(terrain, points, 0.0f);
	alongs[0] = 0.0f;
	the_road.piece_count = 0;
	while (piece_count < WAY_MOST_PIECES && along + WAY_METERS <= ROAD_LENGTH_METERS)
	{
		// (a piece's length is along the slope: a shorter step over the map)
		way_joint_t next = joint_at(terrain, points, along + WAY_METERS);
		float rise = (next.height - joints[piece_count].height) / WAY_METERS;

		along += WAY_METERS / SDL_sqrtf(1.0f + rise * rise);
		joints[++piece_count] = joint_at(terrain, points, along);
		alongs[piece_count] = along;
	}

	// The gaps (none at its very start)
	for (int i = 1; i < piece_count; i++)
	{
		uint32_t chance = way_chance(x, z, 1000 + i);

		if ((chance & 0xFFu) < WAY_GAP_CHANCE)
		{
			int length = 1 + (int)((chance >> 8) % WAY_GAP_MOST_PIECES);

			for (int k = i; k < i + length && k < piece_count; k++)
			{
				gone[k] = true;
			}
			// (some of it there again before the next)
			i += length + 1;
		}
	}

	// Raised where the ground between two joints would come through; gone
	// where that is much
	for (int i = 0; i < piece_count; i++)
	{
		float most = 0.0f;

		for (int j = 0; j < WAY_ALONG_SAMPLES; j++)
		{
			float share = (float)j / (float)(WAY_ALONG_SAMPLES - 1);
			float height = joints[i].height + share * (joints[i + 1].height - joints[i].height);
			float roll = 0.5f * (joints[i].roll + joints[i + 1].roll);

			for (int k = 0; k < WAY_ACROSS_SAMPLES; k++)
			{
				float across = WAY_HALF_WIDE * (2.0f * (float)k / (float)(WAY_ACROSS_SAMPLES - 1) - 1.0f);
				float at_x = joints[i].x + share * (joints[i + 1].x - joints[i].x) + joints[i].side_x * across;
				float at_z = joints[i].z + share * (joints[i + 1].z - joints[i].z) + joints[i].side_z * across;

				most = SDL_max(most, terrain_sample_height_meters(terrain, at_x, at_z) - height - roll * across - WAY_GROUND_OVER_METERS);
			}
		}
		if (most > WAY_GONE_RAISED_METERS)
		{
			gone[i] = true;
		}
		if (gone[i])
		{
			continue;
		}
		most = SDL_min(most, WAY_MOST_RAISED_METERS);
		joints[i].raised = SDL_max(joints[i].raised, most);
		joints[i + 1].raised = SDL_max(joints[i + 1].raised, most);
	}

	for (int i = 0; i < piece_count; i++)
	{
		const way_joint_t *from = &joints[i];
		const way_joint_t *to = &joints[i + 1];
		float way_x = to->x - from->x;
		float way_z = to->z - from->z;
		float length = SDL_sqrtf(way_x * way_x + way_z * way_z);
		float from_height = from->height + from->raised;
		float to_height = to->height + to->raised;
		uint32_t chance = way_chance(x, z, i);
		float roll = 0.5f * (from->roll + to->roll);
		float right_x;
		float right_z;
		float rise;
		int kind;

		if (length < 0.1f)
		{
			continue;
		}
		way_x /= length;
		way_z /= length;
		right_x = -way_z;
		right_z = way_x;
		rise = (to_height - from_height) / length;
		if (gone[i])
		{
			// (one or two things left of it, or nothing)
			int things = left_count > 0 ? (int)((chance >> 4) % 3u) : 0;

			for (int k = 0; k < things; k++)
			{
				uint32_t own = way_chance(x, z, 2000 + i * 4 + k);
				float across = ((float)(own & 0xFFu) / 255.0f - 0.5f) * 1.5f * WAY_HALF_WIDE;
				float at = ((float)k + 0.25f + 0.5f * (float)((own >> 8) & 0xFFu) / 255.0f) / (float)things;
				float at_x = from->x + at * (to->x - from->x) + right_x * across;
				float at_z = from->z + at * (to->z - from->z) + right_z * across;
				float ground = terrain_sample_height_meters(terrain, at_x, at_z);

				lay_tilted(terrain, objects, left_types[(own >> 16) % (uint32_t)left_count], group, at_x, at_z, ground, (float)(own >> 24) / 256.0f * 2.0f * SDL_PI_F,
					terrain_sample_height_meters(terrain, at_x + 0.5f, at_z) - terrain_sample_height_meters(terrain, at_x - 0.5f, at_z),
					terrain_sample_height_meters(terrain, at_x, at_z + 0.5f) - terrain_sample_height_meters(terrain, at_x, at_z - 0.5f));
			}
			continue;
		}
		// (mostly the whole ones, the first two; by a gap the ones broken
		// already; the same not twice in a row)
		if ((i > 0 && gone[i - 1]) || (i + 1 < piece_count && gone[i + 1]) || (chance & 0xFFu) >= 170u)
		{
			kind = (int)(2u + ((chance >> 8) & 1u)) % type_count;
		}
		else
		{
			kind = (int)((chance >> 8) & 1u) % type_count;
		}
		if (kind == before)
		{
			kind = (kind ^ 1) % type_count;
		}
		before = kind;
		if (lay_tilted(terrain, objects, types[kind], group, 0.5f * (from->x + to->x), 0.5f * (from->z + to->z), 0.5f * (from_height + to_height),
			SDL_atan2f(way_x, way_z), rise * way_x + roll * right_x, rise * way_z + roll * right_z))
		{
			the_road.pieces[the_road.piece_count][0] = alongs[i];
			the_road.pieces[the_road.piece_count++][1] = alongs[i + 1];
			laid++;
		}
	}
	return laid;
}
