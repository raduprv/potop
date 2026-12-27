// The map's roads. See roads.h.

#include "roads.h"

#include <SDL3/SDL.h>

#include "material_map.h"
#include "noise_lattice.h"
#include "road_pieces.h"

// How far past its reach the cells know of a road: the borders between
// ground materials wander by noise in the shaders, and the four cells round
// the spot so moved must tell of it
#define ROAD_GATHER_CELLS 2.6f
// A joined end is so far away (it does not fade)
#define ROAD_JOINED_METERS 100.0f

// From its middle: how far a kind draws anything at most (the shaders'),
// and its bed
static const float kind_reach_meters[ROAD_KIND_COUNT] = { 3.0f, 1.4f, 3.2f };
static const float kind_bed_half_meters[ROAD_KIND_COUNT] = { 1.5f, 0.35f, 2.4f };

static uint32_t next_serial = 1;

float roads_bed_half_meters(road_kind_t kind)
{
	return kind_bed_half_meters[kind];
}

void roads_free(terrain_t *terrain)
{
	roads_t *roads = terrain->roads;

	if (roads == NULL)
	{
		return;
	}
	SDL_free(roads->roads);
	SDL_free(roads->points);
	SDL_free(roads->segments);
	SDL_free(roads->chunk_first);
	SDL_free(roads->chunk_count);
	SDL_free(roads->chunk_segments);
	SDL_free(roads);
	terrain->roads = NULL;
}

// Where a spot is by a segment: how far from its line; across it (signed),
// so far along it (past an open end, on)
static float by_segment(const road_segment_t *segment, float x, float z, float *across_out, float *along_out)
{
	float way_x = segment->to_x - segment->from_x;
	float way_z = segment->to_z - segment->from_z;
	float length = SDL_max(SDL_sqrtf(way_x * way_x + way_z * way_z), 0.001f);
	float from_x = x - segment->from_x;
	float from_z = z - segment->from_z;
	float along;
	float away_x;
	float away_z;
	float away;

	way_x /= length;
	way_z /= length;
	along = from_x * way_x + from_z * way_z;
	along = SDL_clamp(along, segment->open_start ? -1000.0f : 0.0f, segment->open_end ? 1000.0f : length);
	away_x = from_x - way_x * along;
	away_z = from_z - way_z * along;
	away = SDL_sqrtf(away_x * away_x + away_z * away_z);
	*across_out = away_z * way_x - away_x * way_z < 0.0f ? -away : away;
	*along_out = along;
	return away;
}

static float segment_length(const road_segment_t *segment)
{
	float way_x = segment->to_x - segment->from_x;
	float way_z = segment->to_z - segment->from_z;

	return SDL_sqrtf(way_x * way_x + way_z * way_z);
}

static float segment_to_end(const road_segment_t *segment, float along)
{
	return SDL_min(segment->from_start + along, segment->from_end + segment_length(segment) - along);
}

// --- Made of the lines --------------------------------------------------------

static float heading_between(const road_point_t *from, const road_point_t *to)
{
	return SDL_atan2f(to->z - from->z, to->x - from->x);
}

static float turn_between(float from, float to)
{
	float turn = to - from;

	return turn - 2.0f * SDL_PI_F * SDL_roundf(turn / (2.0f * SDL_PI_F));
}

static bool make_segments(roads_t *roads)
{
	int count = 0;

	roads->segments = SDL_calloc((size_t)SDL_max(roads->point_count, 1), sizeof(road_segment_t));
	if (roads->segments == NULL)
	{
		return false;
	}
	for (int i = 0; i < roads->road_count; i++)
	{
		const road_t *road = &roads->roads[i];
		const road_point_t *points = &roads->points[road->first_point];
		float whole = 0.0f;
		float along = 0.0f;

		for (int k = 0; k + 1 < road->point_count; k++)
		{
			whole += SDL_sqrtf((points[k + 1].x - points[k].x) * (points[k + 1].x - points[k].x)
				+ (points[k + 1].z - points[k].z) * (points[k + 1].z - points[k].z));
		}
		for (int k = 0; k + 1 < road->point_count; k++)
		{
			road_segment_t *segment = &roads->segments[count++];
			float heading = heading_between(&points[k], &points[k + 1]);
			float length;

			segment->from_x = points[k].x;
			segment->from_z = points[k].z;
			segment->to_x = points[k + 1].x;
			segment->to_z = points[k + 1].z;
			// (halfway between it and its neighbor: the side does not turn at a point)
			segment->from_heading = heading + (k > 0 ? 0.5f * turn_between(heading, heading_between(&points[k - 1], &points[k])) : 0.0f);
			segment->to_heading = heading + (k + 2 < road->point_count
				? 0.5f * turn_between(heading, heading_between(&points[k + 1], &points[k + 2])) : 0.0f);
			segment->road = i;
			segment->open_start = k == 0 && (road->flags & ROAD_STARTS_JOINED) == 0;
			segment->open_end = k + 2 == road->point_count && (road->flags & ROAD_ENDS_JOINED) == 0;
			segment->gone = (points[k].flags & ROAD_POINT_GONE) != 0;
			length = segment_length(segment);
			segment->from_start = along + ((road->flags & ROAD_STARTS_JOINED) != 0 ? ROAD_JOINED_METERS : 0.0f);
			segment->from_end = whole - along - length + ((road->flags & ROAD_ENDS_JOINED) != 0 ? ROAD_JOINED_METERS : 0.0f);
			along += length;
		}
	}
	roads->segment_count = count;
	return true;
}

static float segment_reach(const terrain_t *terrain, const roads_t *roads, const road_segment_t *segment)
{
	return kind_reach_meters[roads->roads[segment->road].kind] + ROAD_GATHER_CELLS * terrain->cell_size_meters;
}

// The chunks a segment is about (inclusive), its reach round it. False: off
// the map
static bool segment_chunks(const terrain_t *terrain, const road_segment_t *segment, float reach, int32_t range_out[4])
{
	float chunk_meters = (float)TERRAIN_CHUNK_SIZE * terrain->cell_size_meters;

	// (the cell at x meters is the one nearest: half a cell more)
	reach += 0.5f * terrain->cell_size_meters;
	range_out[0] = (int32_t)SDL_floorf((SDL_min(segment->from_x, segment->to_x) - reach) / chunk_meters);
	range_out[1] = (int32_t)SDL_floorf((SDL_min(segment->from_z, segment->to_z) - reach) / chunk_meters);
	range_out[2] = (int32_t)SDL_floorf((SDL_max(segment->from_x, segment->to_x) + reach) / chunk_meters);
	range_out[3] = (int32_t)SDL_floorf((SDL_max(segment->from_z, segment->to_z) + reach) / chunk_meters);
	range_out[0] = SDL_max(range_out[0], 0);
	range_out[1] = SDL_max(range_out[1], 0);
	range_out[2] = SDL_min(range_out[2], terrain->chunks_per_side - 1);
	range_out[3] = SDL_min(range_out[3], terrain->chunks_per_side - 1);
	return range_out[0] <= range_out[2] && range_out[1] <= range_out[3];
}

// Each chunk's segments
static bool sort_into_chunks(const terrain_t *terrain, roads_t *roads)
{
	int32_t chunk_total = terrain->chunks_per_side * terrain->chunks_per_side;
	int32_t total = 0;
	int left_out = 0;

	roads->chunk_first = SDL_calloc((size_t)chunk_total, sizeof(int32_t));
	roads->chunk_count = SDL_calloc((size_t)chunk_total, sizeof(int32_t));
	if (roads->chunk_first == NULL || roads->chunk_count == NULL)
	{
		return false;
	}
	// (counted, then put there)
	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 0; i < roads->segment_count; i++)
		{
			const road_segment_t *segment = &roads->segments[i];
			int32_t range[4];

			if (!segment_chunks(terrain, segment, segment_reach(terrain, roads, segment), range))
			{
				continue;
			}
			for (int32_t chunk_y = range[1]; chunk_y <= range[3]; chunk_y++)
			{
				for (int32_t chunk_x = range[0]; chunk_x <= range[2]; chunk_x++)
				{
					int32_t chunk = chunk_y * terrain->chunks_per_side + chunk_x;

					if (roads->chunk_count[chunk] >= ROADS_MOST_IN_CHUNK)
					{
						left_out += pass;
						continue;
					}
					if (pass == 1)
					{
						roads->chunk_segments[roads->chunk_first[chunk] + roads->chunk_count[chunk]] = i;
					}
					roads->chunk_count[chunk]++;
				}
			}
		}
		if (pass == 0)
		{
			for (int32_t chunk = 0; chunk < chunk_total; chunk++)
			{
				roads->chunk_first[chunk] = total;
				total += roads->chunk_count[chunk];
				roads->chunk_count[chunk] = 0;
			}
			roads->chunk_segments = SDL_malloc(sizeof(int32_t) * (size_t)SDL_max(total, 1));
			if (roads->chunk_segments == NULL)
			{
				return false;
			}
		}
	}
	roads->chunk_segment_count = total;
	if (left_out > 0)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Roads: too many in one place, %d pieces of them left out", left_out);
	}
	return true;
}

// A chunk's cells told their nearest segment
static void mark_chunk(terrain_t *terrain, int32_t chunk_x, int32_t chunk_y)
{
	const roads_t *roads = terrain->roads;
	int32_t chunk = chunk_y * terrain->chunks_per_side + chunk_x;
	int32_t count = roads != NULL ? roads->chunk_count[chunk] : 0;
	const int32_t *indices = count > 0 ? &roads->chunk_segments[roads->chunk_first[chunk]] : NULL;

	for (int32_t y = 0; y < TERRAIN_CHUNK_SIZE; y++)
	{
		int32_t cell_y = chunk_y * TERRAIN_CHUNK_SIZE + y;
		uint8_t *row = &terrain->materials[(size_t)terrain_index(terrain, chunk_x * TERRAIN_CHUNK_SIZE, cell_y) * TERRAIN_MATERIAL_BYTES];

		for (int32_t x = 0; x < TERRAIN_CHUNK_SIZE; x++)
		{
			float world_x = (float)(chunk_x * TERRAIN_CHUNK_SIZE + x) * terrain->cell_size_meters;
			float world_z = (float)cell_y * terrain->cell_size_meters;
			uint8_t nearest = MATERIAL_NONE;
			float nearest_away = 1e30f;

			for (int32_t i = 0; i < count; i++)
			{
				const road_segment_t *segment = &roads->segments[indices[i]];
				float reach = segment_reach(terrain, roads, segment);
				float across;
				float along;
				float away = by_segment(segment, world_x, world_z, &across, &along);

				if (away <= reach && segment_to_end(segment, along) >= -reach)
				{
					// (from its bed's side: the wider road's cells go farther)
					away -= kind_bed_half_meters[roads->roads[segment->road].kind];
					if (away < nearest_away)
					{
						nearest_away = away;
						nearest = (uint8_t)i;
					}
				}
			}
			row[(size_t)x * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_SPARE] = nearest;
		}
	}
}

bool roads_set(terrain_t *terrain, const road_t *roads, int road_count, const road_point_t *points, int point_count)
{
	int32_t chunk_total = terrain->chunks_per_side * terrain->chunks_per_side;
	uint8_t *had = SDL_calloc((size_t)chunk_total, 1);
	roads_t *made = NULL;
	bool ok = had != NULL;

	if (ok && terrain->roads != NULL)
	{
		for (int32_t chunk = 0; chunk < chunk_total; chunk++)
		{
			had[chunk] = terrain->roads->chunk_count[chunk] > 0;
		}
	}
	if (ok && road_count > 0 && point_count > 0)
	{
		made = SDL_calloc(1, sizeof(roads_t));
		ok = made != NULL;
		if (ok)
		{
			made->roads = SDL_malloc(sizeof(road_t) * (size_t)road_count);
			made->points = SDL_malloc(sizeof(road_point_t) * (size_t)point_count);
			ok = made->roads != NULL && made->points != NULL;
		}
		if (ok)
		{
			SDL_memcpy(made->roads, roads, sizeof(road_t) * (size_t)road_count);
			SDL_memcpy(made->points, points, sizeof(road_point_t) * (size_t)point_count);
			made->road_count = road_count;
			made->point_count = point_count;
			ok = make_segments(made) && sort_into_chunks(terrain, made);
		}
	}
	roads_free(terrain);
	terrain->roads = made;
	if (!ok)
	{
		SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Out of memory for the roads");
		roads_free(terrain);
	}
	else if (made != NULL)
	{
		made->serial = next_serial++;
	}

	// The chunks that had some, and those that have
#pragma omp parallel for schedule(dynamic, 8)
	for (int32_t chunk = 0; chunk < chunk_total; chunk++)
	{
		bool has = terrain->roads != NULL && terrain->roads->chunk_count[chunk] > 0;

		// (no memory for what had some: all looked at)
		if (had == NULL || had[chunk] != 0 || has)
		{
			// (told even where its cells' numbers are the same: they may be
			// other segments')
			mark_chunk(terrain, chunk % terrain->chunks_per_side, chunk / terrain->chunks_per_side);
			terrain->chunks[chunk].materials_changed = true;
		}
	}
	for (int32_t chunk = 0; chunk < chunk_total; chunk++)
	{
		terrain->any_chunk_materials_changed = terrain->any_chunk_materials_changed || terrain->chunks[chunk].materials_changed;
	}
	SDL_free(had);
	return ok;
}

bool roads_add(terrain_t *terrain, const road_t *road, const road_point_t *points)
{
	int road_count = terrain->roads != NULL ? terrain->roads->road_count : 0;
	int point_count = terrain->roads != NULL ? terrain->roads->point_count : 0;
	road_t *all_roads = SDL_malloc(sizeof(road_t) * (size_t)(road_count + 1));
	road_point_t *all_points = SDL_malloc(sizeof(road_point_t) * (size_t)(point_count + road->point_count));
	bool ok = all_roads != NULL && all_points != NULL;

	if (ok)
	{
		if (road_count > 0)
		{
			SDL_memcpy(all_roads, terrain->roads->roads, sizeof(road_t) * (size_t)road_count);
			SDL_memcpy(all_points, terrain->roads->points, sizeof(road_point_t) * (size_t)point_count);
		}
		all_roads[road_count] = *road;
		all_roads[road_count].first_point = point_count;
		SDL_memcpy(&all_points[point_count], points, sizeof(road_point_t) * (size_t)road->point_count);
		ok = roads_set(terrain, all_roads, road_count + 1, all_points, point_count + road->point_count);
	}
	SDL_free(all_roads);
	SDL_free(all_points);
	return ok;
}

void roads_remove(terrain_t *terrain, int road)
{
	roads_t *roads = terrain->roads;
	int first;
	int count;

	if (roads == NULL || road < 0 || road >= roads->road_count)
	{
		return;
	}
	first = roads->roads[road].first_point;
	count = roads->roads[road].point_count;
	SDL_memmove(&roads->points[first], &roads->points[first + count], sizeof(road_point_t) * (size_t)(roads->point_count - first - count));
	SDL_memmove(&roads->roads[road], &roads->roads[road + 1], sizeof(road_t) * (size_t)(roads->road_count - road - 1));
	roads->point_count -= count;
	roads->road_count--;
	for (int i = 0; i < roads->road_count; i++)
	{
		roads->roads[i].first_point -= roads->roads[i].first_point > first ? count : 0;
	}
	roads_set(terrain, roads->roads, roads->road_count, roads->points, roads->point_count);
}

// --- Asked --------------------------------------------------------------------

bool roads_at(const terrain_t *terrain, float x, float z, road_spot_t *spot_out)
{
	const roads_t *roads = terrain->roads;
	int32_t low_x;
	int32_t low_z;
	float nearest_away = 1e30f;

	if (roads == NULL)
	{
		return false;
	}
	low_x = SDL_clamp((int32_t)SDL_floorf(x / terrain->cell_size_meters), 0, terrain->size - 2);
	low_z = SDL_clamp((int32_t)SDL_floorf(z / terrain->cell_size_meters), 0, terrain->size - 2);
	for (int corner = 0; corner < 4; corner++)
	{
		int32_t cell_x = low_x + (corner & 1);
		int32_t cell_z = low_z + (corner >> 1);
		int32_t chunk = cell_z / TERRAIN_CHUNK_SIZE * terrain->chunks_per_side + cell_x / TERRAIN_CHUNK_SIZE;
		uint8_t number = terrain->materials[(size_t)terrain_index(terrain, cell_x, cell_z) * TERRAIN_MATERIAL_BYTES + MATERIAL_MAP_SPARE];
		const road_segment_t *segment;
		road_kind_t kind;
		float across;
		float along;
		float away;

		if ((int32_t)number >= roads->chunk_count[chunk])
		{
			continue;
		}
		segment = &roads->segments[roads->chunk_segments[roads->chunk_first[chunk] + number]];
		kind = roads->roads[segment->road].kind;
		away = by_segment(segment, x, z, &across, &along) - kind_bed_half_meters[kind];
		if (away < nearest_away)
		{
			nearest_away = away;
			spot_out->kind = kind;
			spot_out->across = across;
			spot_out->to_end = segment_to_end(segment, along);
			spot_out->gone = segment->gone;
		}
	}
	return nearest_away < 1e29f;
}

int roads_nearest(const terrain_t *terrain, float x, float z, float reach_meters, float point_out[2])
{
	const roads_t *roads = terrain->roads;
	float nearest_squared = reach_meters * reach_meters;
	int nearest = -1;

	for (int i = 0; roads != NULL && i < roads->segment_count; i++)
	{
		const road_segment_t *segment = &roads->segments[i];
		float way_x = segment->to_x - segment->from_x;
		float way_z = segment->to_z - segment->from_z;
		float share = ((x - segment->from_x) * way_x + (z - segment->from_z) * way_z) / SDL_max(way_x * way_x + way_z * way_z, 1e-6f);
		float at_x;
		float at_z;
		float squared;

		share = SDL_clamp(share, 0.0f, 1.0f);
		at_x = segment->from_x + share * way_x;
		at_z = segment->from_z + share * way_z;
		squared = (x - at_x) * (x - at_x) + (z - at_z) * (z - at_z);
		if (squared < nearest_squared)
		{
			nearest_squared = squared;
			nearest = segment->road;
			point_out[0] = at_x;
			point_out[1] = at_z;
		}
	}
	return nearest;
}

static float smooth_between(float from, float to, float value)
{
	float share = SDL_clamp((value - from) / (to - from), 0.0f, 1.0f);

	return share * share * (3.0f - 2.0f * share);
}

float roads_growth(const terrain_t *terrain, float x, float z)
{
	road_spot_t spot;
	float aside;

	if (!roads_at(terrain, x, z, &spot) || spot.to_end < 0.0f)
	{
		return 1.0f;
	}
	aside = SDL_fabsf(spot.across) + 0.5f * (noise_lattice_value(x * 1.9f + 7.0f, z * 1.9f + 3.0f) - 0.5f);
	switch (spot.kind)
	{
	case ROAD_PATH:
		return smooth_between(0.30f, 0.75f, aside);
	case ROAD_ASPHALT:
		if (!spot.gone)
		{
			return smooth_between(ROAD_PIECE_HALF_WIDE_METERS - 0.25f, ROAD_PIECE_HALF_WIDE_METERS + 0.08f, aside);
		}
		// (its bed bare: something comes up in it here and there)
		return SDL_max(0.45f * smooth_between(0.55f, 0.75f, noise_lattice_value(x * 0.7f + 31.0f, z * 0.7f + 17.0f)), smooth_between(1.6f, 2.5f, aside));
	default:
		// (the strip between the ruts; then from their outer sides on)
		return SDL_max(0.35f * (1.0f - smooth_between(0.20f, 0.42f, aside)), smooth_between(1.35f, 2.3f, aside));
	}
}
