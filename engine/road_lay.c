// Laying roads. See road_lay.h.

#include "road_lay.h"

#include <SDL3/SDL.h>

#include "math3d.h"
#include "road_pieces.h"

// How far apart a road's points are (about)
#define POINT_METERS 3.0f
// A line worked on: a point so far from the next
#define FINE_METERS 0.5f
#define LEAST_LENGTH_METERS 6.0f
#define MOST_FINE_POINTS 200000
// An end so near another road runs into it
#define JOIN_METERS 5.0f

// The ground smoothed: along the road over so much either way (less near
// its ends), out to its bed's side whole, from there less and less over the
// shoulder; how much of its slope across is left, at most
#define SMOOTH_ALONG_METERS 7.0f
#define SHOULDER_METERS 3.5f
#define ROLL_LEFT 0.4f
#define MOST_ROLL 0.06f

// Asphalt: across and along a piece, where the ground is looked at
#define ACROSS_SAMPLES 7
#define ALONG_SAMPLES 5
#define PIECE_KINDS 4
// The ground may come so far over a piece's foot (its top is some 7 cm
// over it), and the road be raised at most so much to clear it
#define GROUND_OVER_METERS 0.04f
#define MOST_RAISED_METERS 0.30f
// Where it would have to be raised more than this, it is gone
#define GONE_RAISED_METERS 0.16f
// ...and here and there anyway: how likely a gap begins at a piece (of
// 256), how many pieces long at most
#define GAP_CHANCE 36u
#define GAP_MOST_PIECES 3u
// What is left lying where it is gone
#define LEFT_KINDS 4
// The object's own tilt (objects_update_rotation: its flatten times this)
#define FLATTEN_RADIANS 1.4f

static const char *const piece_names[PIECE_KINDS] = { "road_way_1", "road_way_2", "road_way_3", "road_way_4" };
static const char *const left_names[LEFT_KINDS] = { "road_chunks", "road_slab_1", "road_slab_2", "road_slabs_heaved" };

// A line with a point every so often
typedef struct
{
	road_line_point_t *points;
	int count;
	float spacing;
} fine_line_t;

// A cell the road smoothed: before and after
typedef struct
{
	int32_t index;
	int32_t height;
	int32_t bedrock;
	int32_t silt;
	int32_t laid_height;
} changed_cell_t;

// The roads laid since the map was made or loaded, the last one last
typedef struct
{
	changed_cell_t *cells;
	int cell_count;
	int32_t rectangle[4];
} laid_road_t;

static struct
{
	laid_road_t *roads;
	int count;
} laid;

void road_lay_forget(void)
{
	for (int i = 0; i < laid.count; i++)
	{
		SDL_free(laid.roads[i].cells);
	}
	SDL_free(laid.roads);
	SDL_zero(laid);
}

static float distance_between(road_line_point_t a, road_line_point_t b)
{
	return SDL_sqrtf((b.x - a.x) * (b.x - a.x) + (b.z - a.z) * (b.z - a.z));
}

static float smooth_between(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

// --- The line -----------------------------------------------------------------

static bool make_fine(const road_line_point_t *line, int count, fine_line_t *fine)
{
	float length = 0.0f;
	float at = 0.0f;
	int next = 1;

	SDL_zerop(fine);
	for (int i = 1; i < count; i++)
	{
		length += distance_between(line[i - 1], line[i]);
	}
	if (count < 2 || length < LEAST_LENGTH_METERS || length / FINE_METERS > (float)MOST_FINE_POINTS)
	{
		return false;
	}
	fine->count = (int)SDL_ceilf(length / FINE_METERS) + 1;
	fine->spacing = length / (float)(fine->count - 1);
	fine->points = SDL_malloc(sizeof(road_line_point_t) * (size_t)fine->count);
	if (fine->points == NULL)
	{
		return false;
	}
	// (at: how far along the line its point before next is)
	for (int i = 0; i < fine->count; i++)
	{
		float along = (float)i * fine->spacing;
		float step = distance_between(line[next - 1], line[next]);

		while (next < count - 1 && at + step < along)
		{
			at += step;
			next++;
			step = distance_between(line[next - 1], line[next]);
		}
		{
			float share = step > 0.0f ? SDL_clamp((along - at) / step, 0.0f, 1.0f) : 0.0f;

			fine->points[i].x = lerp_float(line[next - 1].x, line[next].x, share);
			fine->points[i].z = lerp_float(line[next - 1].z, line[next].z, share);
		}
	}
	return true;
}

// The road so many meters from its start: where, and which way it runs
static road_line_point_t fine_at(const fine_line_t *fine, float along, float way_out[2])
{
	int i = SDL_clamp((int)(along / fine->spacing), 0, fine->count - 2);
	float share = SDL_clamp(along / fine->spacing - (float)i, 0.0f, 1.0f);
	road_line_point_t from = fine->points[i];
	road_line_point_t to = fine->points[i + 1];
	road_line_point_t at = { lerp_float(from.x, to.x, share), lerp_float(from.z, to.z, share) };

	if (way_out != NULL)
	{
		float length = SDL_max(distance_between(from, to), 0.0001f);

		way_out[0] = (to.x - from.x) / length;
		way_out[1] = (to.z - from.z) / length;
	}
	return at;
}

static float fine_length(const fine_line_t *fine)
{
	return (float)(fine->count - 1) * fine->spacing;
}

// --- The ground ----------------------------------------------------------------

// What the ground is to be at a point of the line
typedef struct
{
	float height;
	float roll;                    // its rise a meter to the right
} profile_t;

// Smoothed along (over fewer to an end than to the middle: an end stays
// where it is)
static bool smooth_profile(profile_t *profile, int count, int reach)
{
	profile_t *copy = SDL_malloc(sizeof(profile_t) * (size_t)count);

	if (copy == NULL)
	{
		return false;
	}
	for (int pass = 0; pass < 2; pass++)
	{
		SDL_memcpy(copy, profile, sizeof(profile_t) * (size_t)count);
#pragma omp parallel for schedule(static)
		for (int i = 0; i < count; i++)
		{
			int about = SDL_min(reach, SDL_min(i, count - 1 - i));
			profile_t sum = { 0 };
			float weights = 0.0f;

			for (int k = -about; k <= about; k++)
			{
				float weight = (float)(about + 1 - SDL_abs(k));

				sum.height += copy[i + k].height * weight;
				sum.roll += copy[i + k].roll * weight;
				weights += weight;
			}
			profile[i].height = sum.height / weights;
			profile[i].roll = sum.roll / weights;
		}
	}
	SDL_free(copy);
	return true;
}

// The ground there: the mean height across a road's bed, and its slope across
static profile_t ground_across(const terrain_t *terrain, road_line_point_t at, float side_x, float side_z, float half_wide)
{
	profile_t profile = { 0 };
	float square = 0.0f;

	for (int k = 0; k < ACROSS_SAMPLES; k++)
	{
		float across = half_wide * (2.0f * (float)k / (float)(ACROSS_SAMPLES - 1) - 1.0f);
		float height = terrain_sample_height_meters(terrain, at.x + side_x * across, at.z + side_z * across);

		profile.height += height / (float)ACROSS_SAMPLES;
		profile.roll += height * across;
		square += across * across;
	}
	profile.roll /= square;
	return profile;
}

// The nearest spot of the line to a cell, kept while the line is gone along
typedef struct
{
	float squared;
	float along;
	float across;
} cell_spot_t;

static bool smooth_ground(terrain_t *terrain, const fine_line_t *fine, road_kind_t kind, laid_road_t *record)
{
	float cell_size = terrain->cell_size_meters;
	float half_wide = roads_bed_half_meters(kind);
	float reach = half_wide + SHOULDER_METERS;
	float length = fine_length(fine);
	profile_t *profile = SDL_malloc(sizeof(profile_t) * (size_t)fine->count);
	float minimum_x = 1e30f;
	float minimum_z = 1e30f;
	float maximum_x = -1e30f;
	float maximum_z = -1e30f;
	int32_t first_x;
	int32_t first_z;
	int32_t wide;
	int32_t deep;
	cell_spot_t *spots;
	int count = 0;

	if (profile == NULL)
	{
		return false;
	}
	for (int i = 0; i < fine->count; i++)
	{
		float way[2];
		road_line_point_t at = fine_at(fine, (float)i * fine->spacing, way);

		profile[i] = ground_across(terrain, at, -way[1], way[0], half_wide);
		minimum_x = SDL_min(minimum_x, at.x);
		minimum_z = SDL_min(minimum_z, at.z);
		maximum_x = SDL_max(maximum_x, at.x);
		maximum_z = SDL_max(maximum_z, at.z);
	}
	first_x = SDL_max((int32_t)SDL_floorf((minimum_x - reach) / cell_size), 0);
	first_z = SDL_max((int32_t)SDL_floorf((minimum_z - reach) / cell_size), 0);
	wide = SDL_min((int32_t)SDL_ceilf((maximum_x + reach) / cell_size), terrain->size - 1) - first_x + 1;
	deep = SDL_min((int32_t)SDL_ceilf((maximum_z + reach) / cell_size), terrain->size - 1) - first_z + 1;
	if (wide <= 0 || deep <= 0 || !smooth_profile(profile, fine->count, (int)(SMOOTH_ALONG_METERS / fine->spacing)))
	{
		SDL_free(profile);
		return false;
	}
	spots = SDL_malloc(sizeof(cell_spot_t) * (size_t)wide * (size_t)deep);
	if (spots == NULL)
	{
		SDL_free(profile);
		return false;
	}
	for (size_t i = 0; i < (size_t)wide * (size_t)deep; i++)
	{
		spots[i].squared = reach * reach;
		spots[i].along = -1.0f;
	}
	for (int i = 0; i + 1 < fine->count; i++)
	{
		road_line_point_t from = fine->points[i];
		road_line_point_t to = fine->points[i + 1];
		float step = SDL_max(distance_between(from, to), 0.0001f);
		float way_x = (to.x - from.x) / step;
		float way_z = (to.z - from.z) / step;
		int32_t low_x = SDL_max((int32_t)SDL_floorf((SDL_min(from.x, to.x) - reach) / cell_size) - first_x, 0);
		int32_t low_z = SDL_max((int32_t)SDL_floorf((SDL_min(from.z, to.z) - reach) / cell_size) - first_z, 0);
		int32_t high_x = SDL_min((int32_t)SDL_ceilf((SDL_max(from.x, to.x) + reach) / cell_size) - first_x, wide - 1);
		int32_t high_z = SDL_min((int32_t)SDL_ceilf((SDL_max(from.z, to.z) + reach) / cell_size) - first_z, deep - 1);

		for (int32_t z = low_z; z <= high_z; z++)
		{
			for (int32_t x = low_x; x <= high_x; x++)
			{
				cell_spot_t *spot = &spots[(size_t)z * (size_t)wide + (size_t)x];
				float from_x = (float)(first_x + x) * cell_size - from.x;
				float from_z = (float)(first_z + z) * cell_size - from.z;
				float on = SDL_clamp(from_x * way_x + from_z * way_z, 0.0f, step);
				float away_x = from_x - way_x * on;
				float away_z = from_z - way_z * on;
				float squared = away_x * away_x + away_z * away_z;

				if (squared < spot->squared)
				{
					spot->squared = squared;
					spot->along = (float)i * fine->spacing + on;
					spot->across = away_z * way_x - away_x * way_z;
				}
			}
		}
	}
	for (size_t i = 0; i < (size_t)wide * (size_t)deep; i++)
	{
		count += spots[i].along >= 0.0f ? 1 : 0;
	}
	record->cells = SDL_malloc(sizeof(changed_cell_t) * (size_t)SDL_max(count, 1));
	if (record->cells == NULL)
	{
		SDL_free(spots);
		SDL_free(profile);
		return false;
	}
	for (int32_t z = 0; z < deep; z++)
	{
		for (int32_t x = 0; x < wide; x++)
		{
			const cell_spot_t *spot = &spots[(size_t)z * (size_t)wide + (size_t)x];
			int32_t index = terrain_index(terrain, first_x + x, first_z + z);
			changed_cell_t *cell = &record->cells[record->cell_count];
			float away = SDL_sqrtf(spot->squared);
			road_spot_t other;
			float weight;
			float height;
			float roll;
			int at;

			if (spot->along < 0.0f)
			{
				continue;
			}
			// (nothing at its very ends; and the road it runs into stays
			// as it was laid)
			weight = (1.0f - smooth_between(half_wide, reach, away)) * smooth_between(0.0f, 6.0f, SDL_min(spot->along, length - spot->along));
			if (roads_at(terrain, (float)(first_x + x) * cell_size, (float)(first_z + z) * cell_size, &other))
			{
				weight *= smooth_between(0.0f, 2.5f, SDL_max(SDL_fabsf(other.across) - roads_bed_half_meters(other.kind), -other.to_end));
			}
			if (weight <= 0.0f)
			{
				continue;
			}
			at = SDL_clamp((int)(spot->along / fine->spacing + 0.5f), 0, fine->count - 1);
			roll = SDL_clamp(profile[at].roll * ROLL_LEFT, -MOST_ROLL, MOST_ROLL);
			height = profile[at].height + roll * SDL_clamp(spot->across, -half_wide, half_wide);
			cell->index = index;
			cell->height = terrain->heights[index];
			cell->bedrock = terrain->bedrock_heights[index];
			cell->silt = terrain->silt_thickness[index];
			cell->laid_height = cell->height + (int32_t)SDL_lroundf((height * (float)TERRAIN_HEIGHT_UNITS_PER_METER - (float)cell->height) * weight);
			record->cell_count++;
		}
	}
	for (int i = 0; i < record->cell_count; i++)
	{
		terrain->heights[record->cells[i].index] = record->cells[i].laid_height;
	}
	record->rectangle[0] = first_x;
	record->rectangle[1] = first_z;
	record->rectangle[2] = first_x + wide - 1;
	record->rectangle[3] = first_z + deep - 1;
	SDL_free(spots);
	SDL_free(profile);
	terrain_fix_layers(terrain, record->rectangle[0], record->rectangle[1], record->rectangle[2], record->rectangle[3]);
	terrain_mark_cells_changed(terrain, record->rectangle[0], record->rectangle[1], record->rectangle[2], record->rectangle[3]);
	return true;
}

// --- Asphalt --------------------------------------------------------------------

// Where one piece ends and the next begins
typedef struct
{
	road_line_point_t at;
	float side_x;                  // the road's right there
	float side_z;
	float height;
	float roll;
	float raised;
	bool gone;                     // the piece from here on
} joint_t;

static int types_of(const objects_t *objects, const char *const *names, int name_count, int *types_out)
{
	int count = 0;

	for (int i = 0; i < name_count; i++)
	{
		int type = object_types_find(&objects->types, names[i]);

		if (type >= 0 && objects->types.types[type].model >= 0)
		{
			types_out[count++] = type;
		}
	}
	return count;
}

// A number of the road and of what is asked, the same every time
static uint32_t chance_of(uint32_t seed, int which)
{
	uint32_t chance = seed * 0x8DA6B343u ^ (uint32_t)which * 2654435761u;

	chance ^= chance >> 15;
	chance *= 0x5BD1E995u;
	chance ^= chance >> 13;
	chance *= 0x5BD1E995u;
	return chance ^ chance >> 15;
}

static joint_t joint_at(const terrain_t *terrain, const fine_line_t *fine, float along)
{
	float way[2];
	joint_t joint = { 0 };
	profile_t ground;

	joint.at = fine_at(fine, along, way);
	joint.side_x = -way[1];
	joint.side_z = way[0];
	ground = ground_across(terrain, joint.at, joint.side_x, joint.side_z, ROAD_PIECE_HALF_WIDE_METERS);
	joint.height = ground.height;
	joint.roll = ground.roll;
	return joint;
}

// The joints along the whole road, the gaps between them chosen. NULL: no
// memory
static joint_t *make_joints(const terrain_t *terrain, const fine_line_t *fine, uint32_t seed, int *piece_count_out)
{
	float length = fine_length(fine);
	joint_t *joints = SDL_calloc((size_t)(length / ROAD_PIECE_METERS * 2.0f) + 4, sizeof(joint_t));
	int most = (int)(length / ROAD_PIECE_METERS * 2.0f) + 2;
	int count = 0;
	float along = 0.0f;

	if (joints == NULL)
	{
		return NULL;
	}
	joints[0] = joint_at(terrain, fine, 0.0f);
	while (count < most && along + ROAD_PIECE_METERS <= length)
	{
		// (a piece's length is along the slope: a shorter step over the map)
		joint_t next = joint_at(terrain, fine, along + ROAD_PIECE_METERS);
		float rise = (next.height - joints[count].height) / ROAD_PIECE_METERS;

		along += ROAD_PIECE_METERS / SDL_sqrtf(1.0f + rise * rise);
		joints[++count] = joint_at(terrain, fine, along);
	}
	// (none at its very start; some of it there again before the next)
	for (int i = 1; i < count; i++)
	{
		uint32_t chance = chance_of(seed, 1000000 + i);

		if ((chance & 0xFFu) < GAP_CHANCE)
		{
			int gap = 1 + (int)((chance >> 8) % GAP_MOST_PIECES);

			for (int k = i; k < i + gap && k < count; k++)
			{
				joints[k].gone = true;
			}
			i += gap + 1;
		}
	}
	// Raised where the ground between two joints would come through; gone
	// where that is much
	for (int i = 0; i < count; i++)
	{
		float over = 0.0f;

		for (int j = 0; j < ALONG_SAMPLES; j++)
		{
			float share = (float)j / (float)(ALONG_SAMPLES - 1);
			float height = lerp_float(joints[i].height, joints[i + 1].height, share);
			float roll = 0.5f * (joints[i].roll + joints[i + 1].roll);

			for (int k = 0; k < ACROSS_SAMPLES; k++)
			{
				float across = ROAD_PIECE_HALF_WIDE_METERS * (2.0f * (float)k / (float)(ACROSS_SAMPLES - 1) - 1.0f);
				float at_x = lerp_float(joints[i].at.x, joints[i + 1].at.x, share) + joints[i].side_x * across;
				float at_z = lerp_float(joints[i].at.z, joints[i + 1].at.z, share) + joints[i].side_z * across;

				over = SDL_max(over, terrain_sample_height_meters(terrain, at_x, at_z) - height - roll * across - GROUND_OVER_METERS);
			}
		}
		joints[i].gone = joints[i].gone || over > GONE_RAISED_METERS;
		if (!joints[i].gone)
		{
			over = SDL_min(over, MOST_RAISED_METERS);
			joints[i].raised = SDL_max(joints[i].raised, over);
			joints[i + 1].raised = SDL_max(joints[i + 1].raised, over);
		}
	}
	*piece_count_out = count;
	return joints;
}

// One of the road's objects, its foot at that height, tilted as the ground
// that rises so much a meter along x and z
static bool lay_tilted(const terrain_t *terrain, objects_t *objects, int type, int group, float x, float z, float height, float yaw,
	float rise_x, float rise_z)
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

static int lay_pieces(const terrain_t *terrain, objects_t *objects, const joint_t *joints, int piece_count, uint32_t seed)
{
	int types[PIECE_KINDS];
	int type_count = types_of(objects, piece_names, PIECE_KINDS, types);
	int left_types[LEFT_KINDS];
	int left_count = types_of(objects, left_names, LEFT_KINDS, left_types);
	int laid_count = 0;
	int before = -1;
	int group;

	if (type_count == 0)
	{
		return 0;
	}
	group = objects_new_group(objects);
	for (int i = 0; i < piece_count; i++)
	{
		const joint_t *from = &joints[i];
		const joint_t *to = &joints[i + 1];
		float length = distance_between(from->at, to->at);
		float from_height = from->height + from->raised;
		float to_height = to->height + to->raised;
		uint32_t chance = chance_of(seed, i);
		float roll = 0.5f * (from->roll + to->roll);
		float way_x;
		float way_z;
		float right_x;
		float right_z;
		float rise;
		int kind;

		if (length < 0.1f)
		{
			continue;
		}
		way_x = (to->at.x - from->at.x) / length;
		way_z = (to->at.z - from->at.z) / length;
		right_x = -way_z;
		right_z = way_x;
		rise = (to_height - from_height) / length;
		if (from->gone)
		{
			// (one or two things left of it, or nothing)
			int things = left_count > 0 ? (int)((chance >> 4) % 3u) : 0;

			for (int k = 0; k < things; k++)
			{
				uint32_t own = chance_of(seed, 2000000 + i * 4 + k);
				float across = ((float)(own & 0xFFu) / 255.0f - 0.5f) * 1.5f * ROAD_PIECE_HALF_WIDE_METERS;
				float at = ((float)k + 0.25f + 0.5f * (float)((own >> 8) & 0xFFu) / 255.0f) / (float)things;
				float at_x = lerp_float(from->at.x, to->at.x, at) + right_x * across;
				float at_z = lerp_float(from->at.z, to->at.z, at) + right_z * across;
				float ground = terrain_sample_height_meters(terrain, at_x, at_z);

				lay_tilted(terrain, objects, left_types[(own >> 16) % (uint32_t)left_count], group, at_x, at_z, ground,
					(float)(own >> 24) / 256.0f * 2.0f * SDL_PI_F,
					terrain_sample_height_meters(terrain, at_x + 0.5f, at_z) - terrain_sample_height_meters(terrain, at_x - 0.5f, at_z),
					terrain_sample_height_meters(terrain, at_x, at_z + 0.5f) - terrain_sample_height_meters(terrain, at_x, at_z - 0.5f));
			}
			continue;
		}
		// (mostly the whole ones, the first two; by a gap the ones broken
		// already; the same not twice in a row)
		if ((i > 0 && joints[i - 1].gone) || (i + 1 < piece_count && to->gone) || (chance & 0xFFu) >= 170u)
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
		if (lay_tilted(terrain, objects, types[kind], group, 0.5f * (from->at.x + to->at.x), 0.5f * (from->at.z + to->at.z),
			0.5f * (from_height + to_height), SDL_atan2f(way_x, way_z), rise * way_x + roll * right_x, rise * way_z + roll * right_z))
		{
			laid_count++;
		}
	}
	return laid_count;
}

// The pieces that lie on a road (-1: on any), and what lies in its gaps
static void kill_pieces(const terrain_t *terrain, objects_t *objects, int road)
{
	int types[PIECE_KINDS + LEFT_KINDS];
	int type_count = types_of(objects, piece_names, PIECE_KINDS, types);

	type_count += types_of(objects, left_names, LEFT_KINDS, &types[type_count]);
	for (int k = 0; k < objects->instance_count; k++)
	{
		const object_instance_t *instance = &objects->instances[k];
		float at[2];

		for (int i = 0; i < type_count; i++)
		{
			if (instance->type == types[i] && (instance->state & OBJECT_STATE_DEAD) == 0)
			{
				int nearest = roads_nearest(terrain, instance->x, instance->z, ROAD_PIECE_HALF_WIDE_METERS, at);

				if (nearest >= 0 && terrain->roads->roads[nearest].kind == ROAD_ASPHALT && (road < 0 || nearest == road))
				{
					objects_kill(objects, k);
				}
				break;
			}
		}
	}
}

// --- Laid, taken away -------------------------------------------------------------

bool road_lay(terrain_t *terrain, objects_t *objects, road_kind_t kind, const road_line_point_t *line, int line_count, uint32_t seed,
	int *pieces_out)
{
	road_line_point_t *joined = SDL_malloc(sizeof(road_line_point_t) * (size_t)SDL_max(line_count, 0) + sizeof(road_line_point_t) * 2);
	road_t road = { .kind = kind };
	fine_line_t fine;
	laid_road_t record = { 0 };
	laid_road_t *records;
	road_point_t *points = NULL;
	joint_t *joints = NULL;
	int count = 0;
	float extent = (float)terrain->size * terrain->cell_size_meters;
	bool ok;

	if (pieces_out != NULL)
	{
		*pieces_out = 0;
	}
	if (joined == NULL || line_count < 2)
	{
		SDL_free(joined);
		return false;
	}
	// Its ends run into the roads near them
	{
		float at[2];

		if (roads_nearest(terrain, line[0].x, line[0].z, JOIN_METERS, at) >= 0)
		{
			joined[count++] = (road_line_point_t){ at[0], at[1] };
			road.flags |= ROAD_STARTS_JOINED;
		}
		for (int i = 0; i < line_count; i++)
		{
			joined[count++] = (road_line_point_t){ SDL_clamp(line[i].x, 0.0f, extent), SDL_clamp(line[i].z, 0.0f, extent) };
		}
		if (roads_nearest(terrain, line[line_count - 1].x, line[line_count - 1].z, JOIN_METERS, at) >= 0)
		{
			joined[count++] = (road_line_point_t){ at[0], at[1] };
			road.flags |= ROAD_ENDS_JOINED;
		}
	}
	ok = make_fine(joined, count, &fine);
	SDL_free(joined);
	if (!ok)
	{
		return false;
	}
	if (kind != ROAD_PATH && !terrain->baked && !smooth_ground(terrain, &fine, kind, &record))
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Road: the ground could not be smoothed under it");
	}

	// Its own points: the pieces' joints, or one every few meters
	if (kind == ROAD_ASPHALT)
	{
		int piece_count = 0;

		joints = make_joints(terrain, &fine, seed, &piece_count);
		road.point_count = piece_count + 1;
		points = joints != NULL ? SDL_calloc((size_t)road.point_count, sizeof(road_point_t)) : NULL;
		for (int i = 0; points != NULL && i < road.point_count; i++)
		{
			points[i].x = joints[i].at.x;
			points[i].z = joints[i].at.z;
			points[i].flags = joints[i].gone ? ROAD_POINT_GONE : 0;
		}
	}
	else
	{
		float length = fine_length(&fine);

		road.point_count = SDL_max((int)SDL_lroundf(length / POINT_METERS), 1) + 1;
		points = SDL_calloc((size_t)road.point_count, sizeof(road_point_t));
		for (int i = 0; points != NULL && i < road.point_count; i++)
		{
			road_line_point_t at = fine_at(&fine, length * (float)i / (float)(road.point_count - 1), NULL);

			points[i].x = at.x;
			points[i].z = at.z;
		}
	}
	ok = points != NULL && road.point_count >= 2 && roads_add(terrain, &road, points);
	if (ok && kind == ROAD_ASPHALT)
	{
		int pieces = lay_pieces(terrain, objects, joints, road.point_count - 1, seed);

		if (pieces_out != NULL)
		{
			*pieces_out = pieces;
		}
	}
	SDL_free(points);
	SDL_free(joints);
	SDL_free(fine.points);
	records = SDL_realloc(laid.roads, sizeof(laid_road_t) * (size_t)(laid.count + 1));
	if (ok && records != NULL)
	{
		records[laid.count++] = record;
	}
	else
	{
		SDL_free(record.cells);
	}
	laid.roads = records != NULL ? records : laid.roads;
	return ok;
}

bool road_undo(terrain_t *terrain, objects_t *objects)
{
	int road = terrain->roads != NULL ? terrain->roads->road_count - 1 : -1;

	if (road < 0)
	{
		return false;
	}
	if (terrain->roads->roads[road].kind == ROAD_ASPHALT)
	{
		kill_pieces(terrain, objects, road);
	}
	roads_remove(terrain, road);
	if (laid.count > 0)
	{
		laid_road_t *record = &laid.roads[--laid.count];
		int32_t cell_count = terrain->size * terrain->size;

		for (int i = 0; i < record->cell_count && !terrain->baked; i++)
		{
			const changed_cell_t *cell = &record->cells[i];

			if (cell->index < cell_count && terrain->heights[cell->index] == cell->laid_height)
			{
				terrain->heights[cell->index] = cell->height;
				terrain->bedrock_heights[cell->index] = cell->bedrock;
				terrain->silt_thickness[cell->index] = cell->silt;
			}
		}
		if (record->cell_count > 0)
		{
			terrain_mark_cells_changed(terrain, record->rectangle[0], record->rectangle[1], record->rectangle[2], record->rectangle[3]);
		}
		SDL_free(record->cells);
	}
	return true;
}

void road_remove_all(terrain_t *terrain, objects_t *objects)
{
	kill_pieces(terrain, objects, -1);
	roads_set(terrain, NULL, 0, NULL, 0);
	road_lay_forget();
}
