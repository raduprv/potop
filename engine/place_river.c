// A river's bed, see place_river.h: the way down over the coarse field
// (find_way), a winding line of a point a meter out of it (make_line), how
// high the bed is at each (make_bed), where the bridge goes (find_bridge),
// then the ground (carve), its banks (dress_banks) and the water (fill).

#include "place_river.h"

#include "place_map.h"
#include "road_lay.h"
#include "roads.h"

// The bed: so wide at its bottom from the middle out (times 0.85 to 1.5),
// its banks so high
#define BED_HALF_METERS 1.8f
#define DEPTH_METERS 1.7f
// It falls at least so much (meters a meter)
#define FALL_LEAST 0.0015f
// The banks' slopes: on a straight, outside a bend, inside one
#define BANK_SLOPE 0.85f
#define BANK_SLOPE_OUTER 1.3f
#define BANK_SLOPE_INNER 0.4f
// A bend of this radius has them whole
#define BEND_METERS 22.0f
// How far from its middle the ground is changed at most
#define REACH_METERS 24.0f
// Ground so much higher than where it comes from is not cut through
#define CUT_MOST 11.0f
// An end nearer than that is none; the lowest ground may be nearer
#define LENGTH_LEAST 250.0f
#define HOLLOW_LEAST 150.0f
// How far it winds to the sides of its way, and how long a bend is
#define WIND_METERS 11.0f
#define WIND_LENGTH_METERS 95.0f
#define BORDER_METERS 12.0f
// How deep the water is put in
#define WATER_METERS 0.6f
// Stones and plants in patches so long, one or the other more
#define PATCH_METERS 17.0f
#define WILLOW_METERS 45.0f
// The cracked clay beside it is earth, grass on it: so far out past the
// banks, give or take (meters)
#define GREEN_METERS 5.5f
// The cart road over the bridge: so far on from either end, or to a road
// that is no farther than that from it
#define ROAD_METERS 55
#define ROAD_JOINS_METERS 40.0f
// It keeps so far from the river's middle once it has left it
#define ROAD_AWAY_METERS 11.0f
#define GREEN_MORE_OR_LESS 2.5f

typedef struct
{
	float x;
	float z;
	float across_x;                // a unit, to its left
	float across_z;
	float bend;                    // -1..1: to its left above 0
	float bed;                     // meters
	float bed_half;
	float calm;                    // 1 at the bridge: straight banks, one width
} river_point_t;

typedef struct
{
	place_t place;
	river_point_t *points;         // one a meter
	int count;
	int bridge_first;              // the point the bridge's middle is at, -1: none
	float bridge_level;            // how high the ground is brought at its ends
	float bridge_length;
	float bridge_half_width;
	int bridge_type;
} river_t;

// The way's queue: the cheapest first
typedef struct
{
	float cost;
	int cell;
} way_step_t;

typedef struct
{
	way_step_t *steps;
	int count;
	int capacity;
} way_queue_t;

static bool queue_add(way_queue_t *queue, float cost, int cell)
{
	int at;

	if (queue->count == queue->capacity)
	{
		int capacity = SDL_max(queue->capacity * 2, 4096);
		way_step_t *steps = SDL_realloc(queue->steps, sizeof(way_step_t) * (size_t)capacity);

		if (steps == NULL)
		{
			return false;
		}
		queue->steps = steps;
		queue->capacity = capacity;
	}
	at = queue->count++;
	while (at > 0 && queue->steps[(at - 1) / 2].cost > cost)
	{
		queue->steps[at] = queue->steps[(at - 1) / 2];
		at = (at - 1) / 2;
	}
	queue->steps[at] = (way_step_t){ cost, cell };
	return true;
}

static way_step_t queue_take(way_queue_t *queue)
{
	way_step_t first = queue->steps[0];
	way_step_t last = queue->steps[--queue->count];
	int at = 0;

	for (;;)
	{
		int child = at * 2 + 1;

		if (child >= queue->count)
		{
			break;
		}
		if (child + 1 < queue->count && queue->steps[child + 1].cost < queue->steps[child].cost)
		{
			child++;
		}
		if (queue->steps[child].cost >= last.cost)
		{
			break;
		}
		queue->steps[at] = queue->steps[child];
		at = child;
	}
	queue->steps[at] = last;
	return first;
}

// The mean of the coarse heights for some 40 m about every cell: lower than
// it is a valley
static float *make_broad(const place_t *place)
{
	const int reach = 10;
	int size = place->field_size;
	double *sums = SDL_calloc((size_t)(size + 1) * (size_t)(size + 1), sizeof(double));
	float *broad = SDL_malloc(sizeof(float) * (size_t)size * (size_t)size);

	if (sums == NULL || broad == NULL)
	{
		SDL_free(sums);
		SDL_free(broad);
		return NULL;
	}
	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			sums[(j + 1) * (size + 1) + i + 1] = (double)place->field[j * size + i] + sums[j * (size + 1) + i + 1] + sums[(j + 1) * (size + 1) + i]
				- sums[j * (size + 1) + i];
		}
	}
	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			int low_i = SDL_max(i - reach, 0);
			int low_j = SDL_max(j - reach, 0);
			int high_i = SDL_min(i + reach + 1, size);
			int high_j = SDL_min(j + reach + 1, size);

			broad[j * size + i] = (float)((sums[high_j * (size + 1) + high_i] - sums[low_j * (size + 1) + high_i] - sums[high_j * (size + 1) + low_i]
				+ sums[low_j * (size + 1) + low_i]) / (double)((high_i - low_i) * (high_j - low_j)));
		}
	}
	SDL_free(sums);
	return broad;
}

// The cheapest way (coarse cells) from there to an end: along valleys, with
// as little cut and as little aslant of a hill as can be. Each cell knows how
// high the river is once it got there: never higher than before. Out: the
// cells from the end back to the start, their count (0: no way), -1: no memory
static int find_way(const place_t *place, float from_x, float from_z, int **cells_out, river_end_t *end_out)
{
	int size = place->field_size;
	size_t cell_count = (size_t)size * (size_t)size;
	float *costs = SDL_malloc(sizeof(float) * cell_count);
	float *levels = SDL_malloc(sizeof(float) * cell_count);
	float *lengths = SDL_malloc(sizeof(float) * cell_count);
	int *before = SDL_malloc(sizeof(int) * cell_count);
	uint8_t *done = SDL_calloc(cell_count, 1);
	float *broad = make_broad(place);
	way_queue_t queue = { 0 };
	int start_i = SDL_clamp((int)(from_x / FIELD_CELL_METERS), 1, size - 2);
	int start_j = SDL_clamp((int)(from_z / FIELD_CELL_METERS), 1, size - 2);
	int start = start_j * size + start_i;
	int end = -1;
	int lowest = -1;
	int count = -1;
	bool ok = costs != NULL && levels != NULL && lengths != NULL && before != NULL && done != NULL && broad != NULL;

	*cells_out = NULL;
	if (ok)
	{
		for (size_t i = 0; i < cell_count; i++)
		{
			costs[i] = 1e30f;
		}
		costs[start] = 0.0f;
		levels[start] = place->field[start];
		lengths[start] = 0.0f;
		before[start] = -1;
		ok = queue_add(&queue, 0.0f, start);
	}
	while (ok && queue.count > 0)
	{
		way_step_t step = queue_take(&queue);
		int i = step.cell % size;
		int j = step.cell / size;
		float x = ((float)i + 0.5f) * FIELD_CELL_METERS;
		float z = ((float)j + 0.5f) * FIELD_CELL_METERS;

		if (done[step.cell])
		{
			continue;
		}
		done[step.cell] = 1;
		if (lengths[step.cell] >= LENGTH_LEAST)
		{
			if (i == 0 || j == 0 || i == size - 1 || j == size - 1)
			{
				end = step.cell;
				*end_out = RIVER_ENDS_AT_EDGE;
				break;
			}
			if (place_any_water(place, x, z, 1.0f))
			{
				end = step.cell;
				*end_out = RIVER_ENDS_IN_WATER;
				break;
			}
		}
		if (lengths[step.cell] >= HOLLOW_LEAST)
		{
			if (lowest < 0 || levels[step.cell] + 0.002f * lengths[step.cell] < levels[lowest] + 0.002f * lengths[lowest])
			{
				lowest = step.cell;
			}
		}
		for (int k = 0; k < 9 && ok; k++)
		{
			int next_i = i + k % 3 - 1;
			int next_j = j + k / 3 - 1;
			int next = next_j * size + next_i;
			float meters = (k & 1) != 0 ? FIELD_CELL_METERS : FIELD_CELL_METERS * 1.4142f;
			float level;
			float cut;
			float aslant;
			float cost;

			if (k == 4 || next_i < 0 || next_j < 0 || next_i >= size || next_j >= size || done[next] || (place->taken[next] & 3) != 0)
			{
				continue;
			}
			level = SDL_min(levels[step.cell], place->field[next]);
			cut = place->field[next] - level;
			if (cut > CUT_MOST)
			{
				continue;
			}
			{
				// (how much the ground falls across its way there)
				float side_x = (float)(next_j - j) * FIELD_CELL_METERS / meters;
				float side_z = -(float)(next_i - i) * FIELD_CELL_METERS / meters;
				float next_x = ((float)next_i + 0.5f) * FIELD_CELL_METERS;
				float next_z = ((float)next_j + 0.5f) * FIELD_CELL_METERS;

				aslant = SDL_fabsf(place_field_at(place, next_x + side_x * 6.0f, next_z + side_z * 6.0f)
					- place_field_at(place, next_x - side_x * 6.0f, next_z - side_z * 6.0f)) / 12.0f;
				// (and the noise: no straight lines over level ground)
				cost = 1.0f + 0.9f * noise_fbm(&place->noise, next_x / 130.0f, next_z / 130.0f, 2, 0.5f);
			}
			cost = SDL_max(cost, 0.25f) + 0.8f * cut + 0.15f * cut * cut + 8.0f * aslant + SDL_clamp(0.5f * (place->field[next] - broad[next]), -0.2f, 3.0f);
			cost = costs[step.cell] + meters * SDL_max(cost, 0.1f);
			if (cost < costs[next])
			{
				costs[next] = cost;
				levels[next] = level;
				lengths[next] = lengths[step.cell] + meters;
				before[next] = step.cell;
				ok = queue_add(&queue, cost, next);
			}
		}
	}
	if (ok && end < 0)
	{
		end = lowest;
		*end_out = RIVER_ENDS_IN_HOLLOW;
	}
	if (ok)
	{
		count = 0;
		for (int cell = end; cell >= 0; cell = before[cell])
		{
			count++;
		}
		*cells_out = SDL_malloc(sizeof(int) * (size_t)SDL_max(count, 1));
		if (*cells_out == NULL)
		{
			count = -1;
		}
		for (int cell = end, n = 0; cell >= 0 && count > 0; cell = before[cell])
		{
			(*cells_out)[n++] = cell;
		}
	}
	SDL_free(costs);
	SDL_free(levels);
	SDL_free(lengths);
	SDL_free(before);
	SDL_free(done);
	SDL_free(broad);
	SDL_free(queue.steps);
	return count;
}

// Every point the mean of it and the two beside it, the ends kept
static void smooth_points(river_point_t *points, int count, int times)
{
	for (int n = 0; n < times; n++)
	{
		float last_x = points[0].x;
		float last_z = points[0].z;

		for (int i = 1; i < count - 1; i++)
		{
			float x = points[i].x;
			float z = points[i].z;

			points[i].x = 0.25f * last_x + 0.5f * x + 0.25f * points[i + 1].x;
			points[i].z = 0.25f * last_z + 0.5f * z + 0.25f * points[i + 1].z;
			last_x = x;
			last_z = z;
		}
	}
}

// The same line, a point a meter
static bool space_points(river_t *river)
{
	float length = 0.0f;
	river_point_t *points;
	int count;
	int from = 0;
	float passed = 0.0f;

	for (int i = 1; i < river->count; i++)
	{
		length += SDL_sqrtf((river->points[i].x - river->points[i - 1].x) * (river->points[i].x - river->points[i - 1].x)
			+ (river->points[i].z - river->points[i - 1].z) * (river->points[i].z - river->points[i - 1].z));
	}
	count = SDL_max((int)length, 2) + 1;
	points = SDL_calloc((size_t)count, sizeof(river_point_t));
	if (points == NULL)
	{
		return false;
	}
	for (int n = 0; n < count; n++)
	{
		float at = length * (float)n / (float)(count - 1);

		for (;;)
		{
			const river_point_t *a = &river->points[from];
			const river_point_t *b = &river->points[from + 1];
			float meters = SDL_sqrtf((b->x - a->x) * (b->x - a->x) + (b->z - a->z) * (b->z - a->z));

			if (passed + meters >= at || from >= river->count - 2)
			{
				float share = SDL_clamp((at - passed) / SDL_max(meters, 0.001f), 0.0f, 1.0f);

				points[n].x = mix_float(a->x, b->x, share);
				points[n].z = mix_float(a->z, b->z, share);
				break;
			}
			passed += meters;
			from++;
		}
	}
	SDL_free(river->points);
	river->points = points;
	river->count = count;
	return true;
}

// Which way each point looks, and how it bends there
static void point_ways(river_t *river)
{
	river_point_t *points = river->points;
	int count = river->count;

	for (int i = 0; i < count; i++)
	{
		const river_point_t *a = &points[SDL_max(i - 2, 0)];
		const river_point_t *b = &points[SDL_min(i + 2, count - 1)];
		float length = SDL_max(SDL_sqrtf((b->x - a->x) * (b->x - a->x) + (b->z - a->z) * (b->z - a->z)), 0.001f);

		points[i].across_x = (b->z - a->z) / length;
		points[i].across_z = -(b->x - a->x) / length;
	}
	for (int i = 0; i < count; i++)
	{
		const river_point_t *a = &points[SDL_max(i - 6, 0)];
		const river_point_t *b = &points[SDL_min(i + 6, count - 1)];
		// (how far its left turns towards its way over 12 m: that over
		// them is one through the bend's radius)
		float turn = (b->across_x - a->across_x) * -points[i].across_z + (b->across_z - a->across_z) * points[i].across_x;

		points[i].bend = SDL_clamp(-turn / 12.0f * BEND_METERS, -1.0f, 1.0f);
	}
}

// The line out of the way's cells: smoothed, then winding to both sides
// where there is room and the ground is level
static bool make_line(river_t *river, const int *cells, int cell_count, river_end_t end)
{
	const place_t *place = &river->place;
	int extra = end == RIVER_ENDS_AT_EDGE ? 1 : 0;
	float *room;
	float phase = 0.0f;

	river->count = cell_count + extra;
	river->points = SDL_calloc((size_t)river->count, sizeof(river_point_t));
	if (river->points == NULL)
	{
		return false;
	}
	for (int n = 0; n < cell_count; n++)
	{
		int cell = cells[cell_count - 1 - n];

		river->points[n].x = ((float)(cell % place->field_size) + 0.5f) * FIELD_CELL_METERS;
		river->points[n].z = ((float)(cell / place->field_size) + 0.5f) * FIELD_CELL_METERS;
	}
	if (extra != 0)
	{
		// (out over the edge)
		int i = cells[0] % place->field_size;
		int j = cells[0] / place->field_size;
		river_point_t *last = &river->points[cell_count];

		*last = river->points[cell_count - 1];
		last->x += i == 0 ? -BORDER_METERS : i == place->field_size - 1 ? BORDER_METERS : 0.0f;
		last->z += j == 0 ? -BORDER_METERS : j == place->field_size - 1 ? BORDER_METERS : 0.0f;
	}
	smooth_points(river->points, river->count, 12);
	if (!space_points(river))
	{
		return false;
	}
	smooth_points(river->points, river->count, 60);
	point_ways(river);
	room = SDL_malloc(sizeof(float) * (size_t)river->count);
	if (room == NULL)
	{
		return false;
	}
	for (int i = 0; i < river->count; i++)
	{
		const river_point_t *at = &river->points[i];
		float ends = smooth_between(0.0f, 30.0f, (float)SDL_min(i, river->count - 1 - i));
		float aslant = SDL_fabsf(place_field_at(place, at->x + at->across_x * 10.0f, at->z + at->across_z * 10.0f)
			- place_field_at(place, at->x - at->across_x * 10.0f, at->z - at->across_z * 10.0f)) / 20.0f;
		float along = SDL_fabsf(place_field_at(place, at->x + at->across_z * 10.0f, at->z - at->across_x * 10.0f)
			- place_field_at(place, at->x - at->across_z * 10.0f, at->z + at->across_x * 10.0f)) / 20.0f;

		room[i] = place_any_taken(place, at->x, at->z, WIND_METERS + 10.0f, 3) ? 0.0f : ends / (1.0f + 14.0f * aslant + 6.0f * along);
	}
	for (int n = 0; n < 40; n++)
	{
		float last = room[0];

		for (int i = 1; i < river->count - 1; i++)
		{
			float now = room[i];

			// (never more than it was at a house)
			room[i] = SDL_min(now, 0.25f * last + 0.5f * now + 0.25f * room[i + 1]);
			last = now;
		}
	}
	for (int i = 0; i < river->count; i++)
	{
		river_point_t *at = &river->points[i];
		float drift = noise_simplex(&place->noise, (float)i / 140.0f, 17.3f);
		float wide = 0.75f + 0.45f * noise_simplex(&place->noise, (float)i / 170.0f, 61.9f);
		float out = WIND_METERS * room[i] * wide * SDL_sinf(phase);

		phase += 2.0f * SDL_PI_F / (WIND_LENGTH_METERS * (1.0f + 0.4f * drift));
		at->x += at->across_x * out;
		at->z += at->across_z * out;
	}
	SDL_free(room);
	smooth_points(river->points, river->count, 12);
	if (!space_points(river))
	{
		return false;
	}
	point_ways(river);
	return true;
}

// How high the bed is: between a line that is cut through whatever stands
// higher than what came before, and one that fills every dip, but never far
// over the first; neither climbs
static bool make_bed(river_t *river)
{
	const terrain_t *terrain = river->place.terrain;
	int count = river->count;
	float *ground = SDL_malloc(sizeof(float) * (size_t)count * 3u);
	float *cut = ground + count;
	float *fill = ground + count * 2;

	if (ground == NULL)
	{
		return false;
	}
	for (int i = 0; i < count; i++)
	{
		const river_point_t *at = &river->points[i];
		float left = terrain_sample_height_meters(terrain, at->x + at->across_x * 5.0f, at->z + at->across_z * 5.0f);
		float right = terrain_sample_height_meters(terrain, at->x - at->across_x * 5.0f, at->z - at->across_z * 5.0f);
		float middle = terrain_sample_height_meters(terrain, at->x, at->z);

		ground[i] = SDL_min(SDL_min(left, right), middle + 0.5f);
	}
	for (int i = 0; i < count; i++)
	{
		float sum = 0.0f;

		for (int n = -6; n <= 6; n++)
		{
			sum += ground[SDL_clamp(i + n, 0, count - 1)];
		}
		cut[i] = sum / 13.0f;
	}
	SDL_memcpy(fill, cut, sizeof(float) * (size_t)count);
	for (int i = 1; i < count; i++)
	{
		cut[i] = SDL_min(cut[i], cut[i - 1] - FALL_LEAST);
	}
	for (int i = count - 2; i >= 0; i--)
	{
		fill[i] = SDL_max(fill[i], fill[i + 1] + FALL_LEAST);
	}
	for (int i = 0; i < count; i++)
	{
		river->points[i].bed = 0.5f * (cut[i] + SDL_min(fill[i], cut[i] + 2.0f)) - DEPTH_METERS;
		river->points[i].bed_half = BED_HALF_METERS * (1.15f + 0.35f * noise_simplex(&river->place.noise, (float)i / 37.0f, 5.1f));
	}
	SDL_free(ground);
	return true;
}

// The best spot for the bridge: a straight stretch, both its banks level
// and as high over the bed as it wants, level ground on to both sides
static int find_bridge(river_t *river)
{
	const place_t *place = &river->place;
	const terrain_t *terrain = place->terrain;
	float half = 0.5f * river->bridge_length;
	float best_score = -1000.0f;
	int best = -1;

	for (int i = river->count / 6; i < river->count - river->count / 6; i += 2)
	{
		const river_point_t *at = &river->points[i];
		const river_point_t *a = &river->points[SDL_max(i - 12, 0)];
		const river_point_t *b = &river->points[SDL_min(i + 12, river->count - 1)];
		float heights[4];
		float turn = 1.0f - (a->across_x * b->across_x + a->across_z * b->across_z);
		float fall = (a->bed - b->bed) / 24.0f;
		float high;
		float score;

		for (int k = 0; k < 4; k++)
		{
			float out = ((k & 1) != 0 ? 1.0f : -1.0f) * (k < 2 ? half : half + 12.0f);

			heights[k] = terrain_sample_height_meters(terrain, at->x + at->across_x * out, at->z + at->across_z * out);
		}
		high = 0.5f * (heights[0] + heights[1]) - at->bed;
		if (turn > 0.15f || fall > 0.08f || SDL_fabsf(heights[0] - heights[1]) > 2.0f || high < 1.0f || high > 3.2f
			|| place_any_taken(place, at->x, at->z, half + 6.0f, 3) || at->x < 40.0f || at->z < 40.0f || at->x > place->map_meters - 40.0f
			|| at->z > place->map_meters - 40.0f)
		{
			continue;
		}
		score = -12.0f * turn - 20.0f * fall - SDL_fabsf(heights[0] - heights[1]) - SDL_fabsf(high - 2.0f) - 0.4f * SDL_fabsf(heights[2] - heights[0])
			- 0.4f * SDL_fabsf(heights[3] - heights[1]) - 1.5f * SDL_fabsf((float)i / (float)river->count - 0.5f);
		// (a road goes on from it: nothing in its way there, no mountain)
		for (int k = 0; k < 2; k++)
		{
			float side = k == 0 ? 1.0f : -1.0f;

			for (int out = 10; out <= 40; out += 10)
			{
				float at_x = at->x + at->across_x * side * (half + (float)out);
				float at_z = at->z + at->across_z * side * (half + (float)out);

				score -= place_any_taken(place, at_x, at_z, 4.0f, 3) ? 2.0f : 0.0f;
				score -= 0.08f * SDL_fabsf(place_field_at(place, at_x, at_z) - at->bed - 2.0f);
			}
		}
		if (score > best_score)
		{
			best_score = score;
			best = i;
			river->bridge_level = at->bed + SDL_clamp(high, 1.7f, 2.4f);
		}
	}
	return best;
}

// The river runs straight under it, its banks alike
static void straighten_at_bridge(river_t *river)
{
	river_point_t *points = river->points;
	river_point_t middle = points[river->bridge_first];
	float way_x = -middle.across_z;
	float way_z = middle.across_x;

	for (int i = SDL_max(river->bridge_first - 26, 1); i < SDL_min(river->bridge_first + 27, river->count - 1); i++)
	{
		float along = (float)(i - river->bridge_first);
		float share = 1.0f - smooth_between(9.0f, 26.0f, SDL_fabsf(along));

		points[i].x = mix_float(points[i].x, middle.x + way_x * along, share);
		points[i].z = mix_float(points[i].z, middle.z + way_z * along, share);
		points[i].calm = share;
	}
	point_ways(river);
	for (int i = 0; i < river->count; i++)
	{
		points[i].bend *= 1.0f - points[i].calm;
		points[i].bed_half = mix_float(points[i].bed_half, BED_HALF_METERS, points[i].calm);
	}
}

// The lower of both, rounded where they meet
static float round_lower(float a, float b, float round)
{
	float near = SDL_max(round - SDL_fabsf(a - b), 0.0f) / round;

	return SDL_min(a, b) - near * near * round * 0.25f;
}

// The cells that were changed, twice the mean of them and those about them,
// the nearer more: a bank aslant of the cells is steps otherwise
static void smooth_cells(terrain_t *terrain, const uint8_t *changed, float *means)
{
	int size = terrain->size;

	for (int times = 0; times < 2; times++)
	{
#pragma omp parallel for schedule(dynamic, 16)
		for (int j = 1; j < size - 1; j++)
		{
			for (int i = 1; i < size - 1; i++)
			{
				const int32_t *at = &terrain->heights[j * size + i];

				if (changed[j * size + i])
				{
					double sum = 4.0 * at[0] + 2.0 * ((double)at[-1] + at[1] + at[-size] + at[size]) + (double)at[-size - 1] + at[-size + 1]
						+ at[size - 1] + at[size + 1];

					means[j * size + i] = (float)(sum / 16.0 - at[0]);
				}
			}
		}
#pragma omp parallel for schedule(dynamic, 16)
		for (int j = 1; j < size - 1; j++)
		{
			for (int i = 1; i < size - 1; i++)
			{
				if (changed[j * size + i])
				{
					terrain->heights[j * size + i] += (int32_t)SDL_lroundf(means[j * size + i]);
				}
			}
		}
	}
}

// The ground along it; in_way: the objects that are in it
static bool carve(river_t *river, uint8_t *in_way, place_river_result_t *result)
{
	const place_t *place = &river->place;
	const objects_t *objects = place->objects;
	terrain_t *terrain = place->terrain;
	int size = terrain->size;
	float cell_meters = terrain->cell_size_meters;
	int reach = (int)(REACH_METERS / cell_meters) + 1;
	size_t cell_count = (size_t)size * (size_t)size;
	int *nearest = SDL_malloc(sizeof(int) * cell_count);
	float *distances = SDL_malloc(sizeof(float) * cell_count);
	uint8_t *changed = SDL_calloc(cell_count, 1);

	if (nearest == NULL || distances == NULL || changed == NULL)
	{
		SDL_free(nearest);
		SDL_free(distances);
		SDL_free(changed);
		return false;
	}
	for (size_t i = 0; i < cell_count; i++)
	{
		nearest[i] = -1;
		distances[i] = REACH_METERS * REACH_METERS;
	}
	for (int n = 0; n < river->count; n++)
	{
		const river_point_t *at = &river->points[n];
		int middle_x = (int)SDL_floorf(at->x / cell_meters + 0.5f);
		int middle_z = (int)SDL_floorf(at->z / cell_meters + 0.5f);

		for (int j = SDL_max(middle_z - reach, 0); j <= SDL_min(middle_z + reach, size - 1); j++)
		{
			for (int i = SDL_max(middle_x - reach, 0); i <= SDL_min(middle_x + reach, size - 1); i++)
			{
				float off_x = (float)i * cell_meters - at->x;
				float off_z = (float)j * cell_meters - at->z;
				float distance = off_x * off_x + off_z * off_z;

				if (distance < distances[j * size + i])
				{
					distances[j * size + i] = distance;
					nearest[j * size + i] = n;
				}
			}
		}
	}
#pragma omp parallel for schedule(dynamic, 16)
	for (int j = 0; j < size; j++)
	{
		for (int i = 0; i < size; i++)
		{
			int index = j * size + i;
			const river_point_t *at;
			float x = (float)i * cell_meters;
			float z = (float)j * cell_meters;
			float now = (float)terrain->heights[index] * TERRAIN_METERS_PER_HEIGHT_UNIT;
			float then;
			float side;
			float out;
			float past;
			float slope;
			float channel;
			float rough;

			if (nearest[index] < 0 || place_any_taken(place, x, z, 0.0f, 1))
			{
				continue;
			}
			// (what is under water already stays)
			if (place->water != NULL && place->water->depth != NULL && place->water->depth[index] > TERRAIN_HEIGHT_UNITS_PER_METER / 5)
			{
				continue;
			}
			at = &river->points[nearest[index]];
			side = (x - at->x) * at->across_x + (z - at->z) * at->across_z >= 0.0f ? 1.0f : -1.0f;
			// (in long waves: short ones are teeth on cells of a meter)
			rough = (1.0f - at->calm) * noise_simplex(&place->noise, x / 13.0f, z / 13.0f);
			// (its deepest is nearer the outer bank)
			out = SDL_sqrtf(distances[index]) + side * at->bend * 0.8f + 0.7f * rough;
			out = SDL_max(out, 0.0f);
			past = out - at->bed_half;
			slope = side * at->bend > 0.0f ? mix_float(BANK_SLOPE, BANK_SLOPE_INNER, side * at->bend) : mix_float(BANK_SLOPE, BANK_SLOPE_OUTER, -side * at->bend);
			channel = at->bed + 0.25f * SDL_min(out / at->bed_half, 1.0f) * SDL_min(out / at->bed_half, 1.0f);
			if (past > 0.0f)
			{
				float high = slope * past;

				// (an inner bank that goes on up is a hill's, not the river's)
				if (high > DEPTH_METERS - 0.25f)
				{
					float from = (DEPTH_METERS - 0.25f) / slope;

					high = DEPTH_METERS - 0.25f + SDL_min(slope, 0.6f) * (past - from) + 0.02f * (past - from) * (past - from);
				}
				channel += high;
			}
			// Where a dip was not cut down to, its banks are raised first
			then = SDL_max(now, at->bed + DEPTH_METERS - 0.15f - 0.25f * SDL_max(past - 4.0f, 0.0f));
			// (and a mountain beside it is not eaten into)
			then = mix_float(round_lower(then, channel, 0.5f), then, smooth_between(11.0f, REACH_METERS, out));
			if (channel < at->bed + 0.7f + 0.3f * rough && terrain->soil_types[index] != SOIL_ROCK)
			{
				terrain->soil_types[index] = SOIL_SAND;
			}
			// (on the rock of a mountain it lies only where it runs level)
			else if (channel < at->bed + 0.4f && SDL_fabsf(river->points[SDL_max(nearest[index] - 8, 0)].bed
				- river->points[SDL_min(nearest[index] + 8, river->count - 1)].bed) < 1.5f)
			{
				terrain->soil_types[index] = SOIL_SAND;
			}
			else if (terrain->soil_types[index] == SOIL_CLAY && past < DEPTH_METERS / BANK_SLOPE + GREEN_METERS
				+ GREEN_MORE_OR_LESS * noise_simplex(&place->noise, x / 21.0f, z / 21.0f) + 1.5f * noise_simplex(&place->noise, x / 6.0f, z / 6.0f))
			{
				terrain->soil_types[index] = SOIL_EARTH;
			}
			if (river->bridge_first >= 0)
			{
				const river_point_t *middle = &river->points[river->bridge_first];
				float across = SDL_fabsf((x - middle->x) * middle->across_x + (z - middle->z) * middle->across_z);
				float along = SDL_fabsf((x - middle->x) * -middle->across_z + (z - middle->z) * middle->across_x);
				float half = 0.5f * river->bridge_length;
				float off;

				// Level before both its ends, and so out into the ground
				off = SDL_max(SDL_max(across - half - 5.0f, along - river->bridge_half_width - 0.7f), 0.0f);
				if (across > half - 0.9f)
				{
					then = mix_float(river->bridge_level - 0.02f, then, smooth_between(0.0f, 6.0f, off));
				}
			}
			if (SDL_fabsf(then - now) > 0.002f)
			{
				terrain->heights[index] = (int32_t)SDL_lround((double)then * (double)TERRAIN_HEIGHT_UNITS_PER_METER);
			}
			distances[index] = then - now;
			changed[index] = at->calm < 0.5f && SDL_fabsf(then - now) > 0.002f ? 1 : 0;
		}
	}
	for (size_t i = 0; i < cell_count; i++)
	{
		if (nearest[i] >= 0 && distances[i] < 0.0f)
		{
			result->deepest_cut = SDL_max(result->deepest_cut, -distances[i]);
		}
	}
	smooth_cells(terrain, changed, distances);
	SDL_free(changed);
	for (int n = 0; n < objects->instance_count; n++)
	{
		const object_instance_t *instance = &objects->instances[n];
		int index = SDL_clamp((int)(instance->z / cell_meters + 0.5f), 0, size - 1) * size + SDL_clamp((int)(instance->x / cell_meters + 0.5f), 0, size - 1);
		const river_point_t *at;

		if (nearest[index] < 0 || !place_is_nature(place, instance))
		{
			continue;
		}
		at = &river->points[nearest[index]];
		if (terrain_sample_height_meters(terrain, instance->x, instance->z) < at->bed + 0.8f * DEPTH_METERS
			&& (instance->x - at->x) * (instance->x - at->x) + (instance->z - at->z) * (instance->z - at->z) < 64.0f)
		{
			in_way[n] = 1;
		}
		if (river->bridge_first >= 0)
		{
			const river_point_t *middle = &river->points[river->bridge_first];
			float across = SDL_fabsf((instance->x - middle->x) * middle->across_x + (instance->z - middle->z) * middle->across_z);
			float along = SDL_fabsf((instance->x - middle->x) * -middle->across_z + (instance->z - middle->z) * middle->across_x);

			if (across < 0.5f * river->bridge_length + 8.0f && along < river->bridge_half_width + 2.0f)
			{
				in_way[n] = 1;
			}
		}
	}
	SDL_free(nearest);
	SDL_free(distances);
	// (a piece of it at a time: all the map's chunks are not to be made again)
	for (int first = 0; first < river->count; first += 32)
	{
		int bounds[4] = { size, size, 0, 0 };

		for (int n = first; n < SDL_min(first + 32, river->count); n++)
		{
			bounds[0] = SDL_min(bounds[0], (int)(river->points[n].x / cell_meters) - reach - 1);
			bounds[1] = SDL_min(bounds[1], (int)(river->points[n].z / cell_meters) - reach - 1);
			bounds[2] = SDL_max(bounds[2], (int)(river->points[n].x / cell_meters) + reach + 1);
			bounds[3] = SDL_max(bounds[3], (int)(river->points[n].z / cell_meters) + reach + 1);
		}
		bounds[0] = SDL_clamp(bounds[0], 0, size - 1);
		bounds[1] = SDL_clamp(bounds[1], 0, size - 1);
		bounds[2] = SDL_clamp(bounds[2], 0, size - 1);
		bounds[3] = SDL_clamp(bounds[3], 0, size - 1);
		terrain_fix_layers(terrain, bounds[0], bounds[1], bounds[2], bounds[3]);
		terrain_mark_cells_changed(terrain, bounds[0], bounds[1], bounds[2], bounds[3]);
	}
	return true;
}

static void add_bridge(river_t *river, place_river_result_t *result)
{
	const river_point_t *middle = &river->points[river->bridge_first];
	float half = 0.5f * river->bridge_length;

	// (it goes out along its own +x from where it stands)
	result->bridge = objects_add(river->place.objects, river->place.terrain, river->bridge_type, middle->x - middle->across_x * half,
		middle->z - middle->across_z * half, SDL_atan2f(-middle->across_z, middle->across_x), 1.0f, 0);
	result->bridge_at[0] = middle->x;
	result->bridge_at[1] = middle->z;
}

// How bad a spot is for the road (below 0: it may not go there)
static float road_cost(const river_t *river, float x, float z, int step)
{
	const place_t *place = &river->place;
	float cost;

	if (x < 12.0f || z < 12.0f || x > place->map_meters - 12.0f || z > place->map_meters - 12.0f || place_any_taken(place, x, z, 3.0f, 3)
		|| place_any_water(place, x, z, 3.0f))
	{
		return -1.0f;
	}
	cost = place_any_taken(place, x, z, 1.5f, 4) ? 1.0f : 0.0f;
	if (step > 12)
	{
		for (int i = SDL_max(river->bridge_first - 110, 0); i < SDL_min(river->bridge_first + 110, river->count); i += 3)
		{
			float off_x = river->points[i].x - x;
			float off_z = river->points[i].z - z;

			if (off_x * off_x + off_z * off_z < ROAD_AWAY_METERS * ROAD_AWAY_METERS)
			{
				return -1.0f;
			}
		}
	}
	return cost;
}

// The road from one end of the bridge (side: 1 or -1) out into the land:
// straight off it, then where it is level and free, a little winding, on to
// a road if there is one near. How many points
static int make_road(const river_t *river, float side, road_line_point_t *line, int most)
{
	const place_t *place = &river->place;
	const river_point_t *middle = &river->points[river->bridge_first];
	float out_x = middle->across_x * side;
	float out_z = middle->across_z * side;
	float straight = SDL_atan2f(out_x, out_z);
	float heading = straight;
	float x = middle->x + out_x * (0.5f * river->bridge_length - 0.3f);
	float z = middle->z + out_z * (0.5f * river->bridge_length - 0.3f);
	int count = 0;

	while (count < most)
	{
		float best_cost = 1e9f;
		float best = heading;
		float wanted = straight + 0.45f * noise_simplex(&place->noise, (float)count / 38.0f, 400.0f + 50.0f * side);
		float joins[2];
		bool near_road = count > 8 && roads_nearest(place->terrain, x, z, ROAD_JOINS_METERS, joins) >= 0;

		line[count++] = (road_line_point_t){ x, z };
		if (near_road)
		{
			float off = SDL_sqrtf((joins[0] - x) * (joins[0] - x) + (joins[1] - z) * (joins[1] - z));

			// (road_lay runs it into that one from there)
			if (off < 3.0f)
			{
				break;
			}
			wanted = SDL_atan2f(joins[0] - x, joins[1] - z);
		}
		if (count > 8)
		{
			for (int k = -3; k <= 3; k++)
			{
				float try = heading + 0.035f * (float)k;
				float off = SDL_atan2f(SDL_sinf(try - wanted), SDL_cosf(try - wanted));
				float cost = 1.2f * off * off + 2.0f * (float)(k * k) * 0.01f;
				float last = terrain_sample_height_meters(place->terrain, x, z);

				for (int ahead = 4; ahead <= 16; ahead += 4)
				{
					float at_x = x + SDL_sinf(try) * (float)ahead;
					float at_z = z + SDL_cosf(try) * (float)ahead;
					float here = terrain_sample_height_meters(place->terrain, at_x, at_z);
					float bad = road_cost(river, at_x, at_z, count + ahead);
					float climb = SDL_fabsf(here - last) / 4.0f;

					cost += (bad < 0.0f ? 20.0f / (float)ahead : 0.5f * bad) + 8.0f * climb * climb;
					last = here;
				}
				if (cost < best_cost)
				{
					best_cost = cost;
					best = try;
				}
			}
			heading = best;
		}
		x += SDL_sinf(heading);
		z += SDL_cosf(heading);
		// (it ends before what it cannot go round; a road there is none)
		if (count > 4 && !near_road && road_cost(river, x, z, count) < 0.0f)
		{
			break;
		}
		if (count > 4 && SDL_fabsf(terrain_sample_height_meters(place->terrain, x + SDL_sinf(heading) * 2.0f, z + SDL_cosf(heading) * 2.0f)
			- terrain_sample_height_meters(place->terrain, x, z)) > 1.1f)
		{
			break;
		}
	}
	return count;
}

// A cart road over the bridge: a piece out from either end, nothing between
// them (what smooths the ground under a road leaves its very ends, so the
// bed stays). What grows or lies on it goes
static void lay_roads(river_t *river, place_river_result_t *result)
{
	place_t *place = &river->place;
	objects_t *objects = place->objects;
	road_line_point_t *lines = SDL_malloc(sizeof(road_line_point_t) * ROAD_METERS * 2);
	uint8_t *remove = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
	int counts[2];

	if (lines == NULL || remove == NULL)
	{
		SDL_free(lines);
		SDL_free(remove);
		return;
	}
	// (both lines before either is laid: the second must not run into the
	// first)
	for (int s = 0; s < 2; s++)
	{
		counts[s] = make_road(river, s == 0 ? 1.0f : -1.0f, lines + s * ROAD_METERS, ROAD_METERS);
	}
	for (int s = 0; s < 2; s++)
	{
		const road_line_point_t *line = lines + s * ROAD_METERS;

		if (counts[s] < 10 || !road_lay(place->terrain, objects, ROAD_DIRT, line, counts[s], place->terrain->seed + (uint32_t)s, NULL))
		{
			continue;
		}
		result->road_meters += (float)(counts[s] - 1);
		for (int n = 0; n < objects->instance_count; n++)
		{
			const object_instance_t *instance = &objects->instances[n];
			bool tree = place->tree_category >= 0 && objects->types.types[instance->type].category == place->tree_category;
			float clear = roads_bed_half_meters(ROAD_DIRT) + (tree ? 1.3f : 0.5f);

			if (remove[n] || SDL_fabsf(instance->x - line[0].x) > (float)ROAD_METERS + 4.0f || SDL_fabsf(instance->z - line[0].z) > (float)ROAD_METERS + 4.0f
				|| !place_is_nature(place, instance))
			{
				continue;
			}
			for (int i = 0; i < counts[s] && !remove[n]; i++)
			{
				float off_x = instance->x - line[i].x;
				float off_z = instance->z - line[i].z;

				remove[n] = off_x * off_x + off_z * off_z < clear * clear ? 1 : 0;
			}
		}
		for (int i = 0; i < counts[s]; i++)
		{
			place_mark_taken(place, line[i].x, line[i].z, 1.5f, 1);
		}
	}
	result->removed += objects_remove_flagged(objects, remove);
	SDL_free(lines);
	SDL_free(remove);
}

// What stands on its banks already, for the room the next one wants
typedef struct
{
	float x;
	float z;
	float radius;
} bank_thing_t;

typedef struct
{
	river_t *river;
	bank_thing_t *things;
	int count;
	int capacity;
	int added;
} banks_t;

// Whether there is room (the last few are the near ones: it goes along the
// river); then it is kept
static bool take_room(banks_t *banks, float x, float z, float radius)
{
	const river_t *river = banks->river;

	if (x < 2.0f || z < 2.0f || x > river->place.map_meters - 2.0f || z > river->place.map_meters - 2.0f
		|| place_any_taken(&river->place, x, z, radius + 1.0f, 3))
	{
		return false;
	}
	if (river->bridge_first >= 0)
	{
		const river_point_t *middle = &river->points[river->bridge_first];
		float across = SDL_fabsf((x - middle->x) * middle->across_x + (z - middle->z) * middle->across_z);
		float along = SDL_fabsf((x - middle->x) * -middle->across_z + (z - middle->z) * middle->across_x);

		if (across < 0.5f * river->bridge_length + 8.0f && along < river->bridge_half_width + 1.0f + radius)
		{
			return false;
		}
	}
	for (int n = SDL_max(banks->count - 160, 0); n < banks->count; n++)
	{
		const bank_thing_t *other = &banks->things[n];
		float apart = 0.75f * (radius + other->radius);

		if ((other->x - x) * (other->x - x) + (other->z - z) * (other->z - z) < apart * apart)
		{
			return false;
		}
	}
	if (banks->count == banks->capacity)
	{
		int capacity = SDL_max(banks->capacity * 2, 1024);
		bank_thing_t *things = SDL_realloc(banks->things, sizeof(bank_thing_t) * (size_t)capacity);

		if (things == NULL)
		{
			return false;
		}
		banks->things = things;
		banks->capacity = capacity;
	}
	banks->things[banks->count++] = (bank_thing_t){ x, z, radius };
	return true;
}

// A stone of that sort, some 'radius' meters wide from its middle out,
// leaning with the ground and sunk into it
static void add_stone(banks_t *banks, rock_sort_t sort, float x, float z, float radius)
{
	place_t *place = &banks->river->place;
	random_t *random = &place->random;
	objects_t *objects = place->objects;
	const terrain_t *terrain = place->terrain;
	const object_model_t *model;
	object_instance_t *instance;
	int types[ROCK_KINDS];
	int count = 0;
	int type;
	float scale;
	float half = SDL_max(radius, 0.5f);
	float fall_x = (terrain_sample_height_meters(terrain, x - half, z) - terrain_sample_height_meters(terrain, x + half, z)) / (2.0f * half);
	float fall_z = (terrain_sample_height_meters(terrain, x, z - half) - terrain_sample_height_meters(terrain, x, z + half)) / (2.0f * half);
	float fall = SDL_sqrtf(fall_x * fall_x + fall_z * fall_z);

	for (int k = 0; k < ROCK_KINDS; k++)
	{
		if (rock_kinds[k].sort == sort && place->rock_types[k] >= 0)
		{
			types[count++] = place->rock_types[k];
		}
	}
	if (count == 0 || fall > 0.9f)
	{
		return;
	}
	type = types[SDL_min((int)random_range(random, 0.0f, (float)count), count - 1)];
	if (!objects_need_type(objects, type))
	{
		return;
	}
	model = &objects->models[objects->types.types[type].model];
	scale = SDL_clamp(radius / SDL_max(model->horizontal_radius, 0.05f), 0.2f, 1.8f);
	if (!take_room(banks, x, z, model->horizontal_radius * scale)
		|| !objects_add_lifted(objects, terrain, type, x, z, random_range(random, 0.0f, 2.0f * SDL_PI_F), scale, 0,
			-(random_range(random, 0.15f, 0.4f) + 0.2f * fall) * model->bounds_maximum.y * scale))
	{
		return;
	}
	instance = &objects->instances[objects->instance_count - 1];
	instance->flatten = SDL_atanf(fall) / FLATTEN_RADIANS;
	instance->flatten_yaw = SDL_atan2f(fall_x, fall_z);
	objects_update_rotation(instance);
	objects_touch(objects, objects->instance_count - 1);
	banks->added++;
}

// foot: how wide its foot is (place_foot_radius; 0: no tree)
static void add_plant(banks_t *banks, const int *types, int count, float x, float z, float foot)
{
	place_t *place = &banks->river->place;
	random_t *random = &place->random;
	objects_t *objects = place->objects;
	const object_type_t *type;
	int which;
	float scale;

	if (count == 0)
	{
		return;
	}
	which = types[SDL_min((int)random_range(random, 0.0f, (float)count), count - 1)];
	if (!objects_need_type(objects, which))
	{
		return;
	}
	type = &objects->types.types[which];
	scale = mix_float(type->scale_minimum, type->scale_maximum, random_range(random, 0.0f, 1.0f)) * random_range(random, 0.85f, 1.15f);
	// (they grow into one another: half of what they reach)
	if (take_room(banks, x, z, SDL_clamp(0.5f * objects->models[type->model].horizontal_radius * scale, 0.15f, 1.5f))
		&& objects_add_lifted(objects, place->terrain, which, x, z, random_range(random, 0.0f, 2.0f * SDL_PI_F), scale, 0, place_sink(place->terrain, x, z, foot * scale)))
	{
		banks->added++;
	}
}

static int find_plants(const objects_t *objects, const char *const *names, int count, int *types_out)
{
	int found = 0;

	for (int k = 0; k < count; k++)
	{
		types_out[found] = object_types_find(&objects->types, names[k]);
		found += types_out[found] >= 0 ? 1 : 0;
	}
	return found;
}

// How far from its middle the water ends on that side, by the ground as it
// is now (below 0: it does not within some meters)
static float find_shore(const river_t *river, const river_point_t *at, float side)
{
	for (float out = 0.5f; out < 11.0f; out += 0.25f)
	{
		if (terrain_sample_height_meters(river->place.terrain, at->x + at->across_x * side * out, at->z + at->across_z * side * out) > at->bed + WATER_METERS)
		{
			return out;
		}
	}
	return -1.0f;
}

// Stones and plants along the water on both sides: gravel where a bank is
// shallow, bigger stones at the foot of a steep one, reeds in the water's
// edge, weeds up the bank, a willow here and there
static int dress_banks(river_t *river)
{
	static const char *const wet_names[] = { "reed", "reed", "cattail", "cattail_patch", "yellow_flag" };
	static const char *const moist_names[] = { "sedge", "sedge", "horsetail", "marsh_marigold", "yellow_flag", "valerian" };
	static const char *const weed_names[] = { "tall_grass_1", "tall_grass_2", "tall_grass_3", "tall_grass_4", "burdock", "nettle", "mugwort", "wild_carrot", "fireweed" };
	static const char *const dry_names[] = { "bunchgrass", "bunchgrass_patch", "tall_grass_1" };
	static const char *const willow_names[] = { "weeping_willow" };
	place_t *place = &river->place;
	random_t *random = &place->random;
	const terrain_t *terrain = place->terrain;
	banks_t banks = { .river = river };
	int wet[SDL_arraysize(wet_names)];
	int moist[SDL_arraysize(moist_names)];
	int weeds[SDL_arraysize(weed_names)];
	int dry[SDL_arraysize(dry_names)];
	int willow[1];
	int wet_count = find_plants(place->objects, wet_names, SDL_arraysize(wet_names), wet);
	int moist_count = find_plants(place->objects, moist_names, SDL_arraysize(moist_names), moist);
	int weed_count = find_plants(place->objects, weed_names, SDL_arraysize(weed_names), weeds);
	int dry_count = find_plants(place->objects, dry_names, SDL_arraysize(dry_names), dry);
	int willow_count = find_plants(place->objects, willow_names, 1, willow);
	float willow_foot = willow_count > 0 && objects_need_type(place->objects, willow[0]) ? place_foot_radius(place->objects, willow[0]) : 0.0f;

	for (int i = 2; i < river->count - 2; i++)
	{
		const river_point_t *at = &river->points[i];

		// (a river that comes to a lake: no reeds in the middle of that)
		if (place_any_water(place, at->x, at->z, 2.0f))
		{
			continue;
		}
		for (int s = 0; s < 2; s++)
		{
			float side = s == 0 ? 1.0f : -1.0f;
			float shore = find_shore(river, at, side);
			float inside = SDL_clamp(side * at->bend, 0.0f, 1.0f);
			float outside = SDL_clamp(-side * at->bend, 0.0f, 1.0f);
			float stones = 0.5f + 0.9f * noise_simplex(&place->noise, (float)i / PATCH_METERS, 31.0f + 40.0f * (float)s);
			float plants = 0.45f + 0.9f * noise_simplex(&place->noise, (float)i / PATCH_METERS, 211.0f + 40.0f * (float)s);
			int cell_x;
			int cell_z;
			bool barren;
			int tries;

			if (shore < 0.0f)
			{
				continue;
			}
			cell_x = SDL_clamp((int)((at->x + at->across_x * side * (shore + 4.0f)) / terrain->cell_size_meters), 0, terrain->size - 1);
			cell_z = SDL_clamp((int)((at->z + at->across_z * side * (shore + 4.0f)) / terrain->cell_size_meters), 0, terrain->size - 1);
			barren = terrain->soil_types[cell_z * terrain->size + cell_x] != SOIL_EARTH;
			tries = (int)(SDL_max(stones, 0.0f) * (2.0f + 4.0f * inside) + random_range(random, 0.0f, 1.0f));
			for (int n = 0; n < tries; n++)
			{
				float small = random_range(random, 0.0f, 1.0f);
				float out = shore + random_range(random, -0.9f, 0.6f + 2.0f * inside);
				float along = random_range(random, -0.5f, 0.5f);

				add_stone(&banks, ROCK_RIVER, at->x + at->across_x * side * out - at->across_z * along, at->z + at->across_z * side * out + at->across_x * along,
					mix_float(0.14f, 0.5f + 0.4f * outside, small * small));
			}
			if (random_range(random, 0.0f, 1.0f) < 0.05f + 0.15f * outside)
			{
				float out = shore + random_range(random, -0.8f, 0.3f);

				add_stone(&banks, ROCK_WOODS, at->x + at->across_x * side * out, at->z + at->across_z * side * out, random_range(random, 0.5f, 1.0f));
			}
			if (s == 0 && random_range(random, 0.0f, 1.0f) < 0.03f)
			{
				float out = random_range(random, -1.5f, 1.5f);

				add_stone(&banks, ROCK_WOODS, at->x + at->across_x * out, at->z + at->across_z * out, random_range(random, 0.5f, 0.95f));
			}
			if (random_range(random, 0.0f, 1.0f) < 1.3f * plants - 0.2f)
			{
				float out = shore + random_range(random, -0.7f, 0.15f);

				add_plant(&banks, wet, wet_count, at->x + at->across_x * side * out, at->z + at->across_z * side * out, 0.0f);
			}
			if (random_range(random, 0.0f, 1.0f) < plants + 0.15f)
			{
				float out = shore + random_range(random, 0.2f, 1.5f);

				add_plant(&banks, moist, moist_count, at->x + at->across_x * side * out, at->z + at->across_z * side * out, 0.0f);
			}
			if (random_range(random, 0.0f, 1.0f) < (barren ? 0.3f : 0.9f))
			{
				float out = shore + random_range(random, 0.8f, 3.8f);

				add_plant(&banks, barren ? dry : weeds, barren ? dry_count : weed_count, at->x + at->across_x * side * out, at->z + at->across_z * side * out, 0.0f);
			}
			if (!barren && random_range(random, 0.0f, 1.0f) < 1.0f / WILLOW_METERS)
			{
				float out = shore + random_range(random, 2.5f, 5.0f);
				float x = at->x + at->across_x * side * out;
				float z = at->z + at->across_z * side * out;

				// (none in the crown of a tree that is there: 4)
				if (!place_any_taken(place, x, z, 5.0f, 4))
				{
					add_plant(&banks, willow, willow_count, x, z, willow_foot);
					place_mark_taken(place, x, z, 5.0f, 4);
				}
			}
		}
	}
	SDL_free(banks.things);
	return banks.added;
}

// The water, as deep all along over the bed; what was there stays. And a
// spring at the upper end, so that it goes on
static void fill_river(const river_t *river, water_t *water, place_river_result_t *result)
{
	const terrain_t *terrain = river->place.terrain;
	float cell_meters = terrain->cell_size_meters;
	int reach = (int)(11.0f / cell_meters) + 1;
	int size = terrain->size;
	int64_t units = 0;

	if (water == NULL || water->baked || water->depth == NULL || water->size != size)
	{
		return;
	}
	for (int n = 0; n < river->count; n++)
	{
		const river_point_t *at = &river->points[n];
		int level = (int)SDL_lroundf((at->bed + WATER_METERS) * (float)TERRAIN_HEIGHT_UNITS_PER_METER);
		int middle_x = (int)SDL_floorf(at->x / cell_meters + 0.5f);
		int middle_z = (int)SDL_floorf(at->z / cell_meters + 0.5f);

		// (a slice across the river, no circle: on a fall the higher bed's
		// water would lie deep over the lower)
		for (int j = SDL_max(middle_z - reach, 0); j <= SDL_min(middle_z + reach, size - 1); j++)
		{
			for (int i = SDL_max(middle_x - reach, 0); i <= SDL_min(middle_x + reach, size - 1); i++)
			{
				float off_x = (float)i * cell_meters - at->x;
				float off_z = (float)j * cell_meters - at->z;
				float side = off_x * at->across_x + off_z * at->across_z;
				float along = off_z * at->across_x - off_x * at->across_z;
				int more = level - terrain->heights[j * size + i] - water->depth[j * size + i];

				if (SDL_fabsf(along) > 0.75f || more <= 0 || SDL_fabsf(side) > at->bed_half + 5.0f)
				{
					continue;
				}
				water_add_units(water, i, j, more);
				units += more;
			}
		}
	}
	result->water_cubic_meters = (float)((double)units / (double)TERRAIN_HEIGHT_UNITS_PER_METER) * cell_meters * cell_meters;
	result->spring = water_toggle_spring(water, river->points[SDL_min(3, river->count - 1)].x, river->points[SDL_min(3, river->count - 1)].z);
}

// The cliffs are no nature: nothing runs through them
static void mark_cliffs(place_t *place)
{
	const objects_t *objects = place->objects;

	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		int model = objects->types.types[instance->type].model;

		if (place_kind_of_type(place, instance->type) >= 0 && model >= 0)
		{
			place_mark_taken(place, instance->x, instance->z, objects->models[model].horizontal_radius * instance->scale + 6.0f, 2);
		}
	}
}

// The trees that are left (4): no willow in their crowns
static void mark_trees(place_t *place)
{
	const objects_t *objects = place->objects;

	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];

		if (place->tree_category >= 0 && objects->types.types[instance->type].category == place->tree_category)
		{
			place_mark_taken(place, instance->x, instance->z, 3.0f, 4);
		}
	}
}

bool place_river(objects_t *objects, terrain_t *terrain, water_t *water, float from_x, float from_z, const char *bridge_type,
	place_river_result_t *result)
{
	river_t river;
	int *cells = NULL;
	int cell_count = 0;
	uint8_t *in_way = NULL;
	bool ok;

	SDL_zerop(result);
	SDL_zero(river);
	river.bridge_first = -1;
	river.bridge_type = bridge_type != NULL ? object_types_find(&objects->types, bridge_type) : -1;
	if (bridge_type != NULL && (river.bridge_type < 0 || !objects_need_type(objects, river.bridge_type)))
	{
		river.bridge_type = -1;
		result->bridge_type_missing = true;
	}
	// (another spot, another river)
	place_start(&river.place, objects, terrain, water, 0x51FE5ull + (uint64_t)(from_x * 7.0f) * 131u + (uint64_t)(from_z * 7.0f));
	ok = place_make_field(&river.place);
	if (ok)
	{
		place_mark_built(&river.place);
		mark_cliffs(&river.place);
		cell_count = find_way(&river.place, from_x, from_z, &cells, &result->end);
		ok = cell_count >= 0;
		result->found = cell_count >= 2;
	}
	if (ok && result->found)
	{
		in_way = SDL_calloc((size_t)SDL_max(objects->instance_count, 1), 1);
		ok = in_way != NULL && make_line(&river, cells, cell_count, result->end) && make_bed(&river);
		if (ok && river.bridge_type >= 0)
		{
			const object_model_t *model = &objects->models[objects->types.types[river.bridge_type].model];

			river.bridge_length = model->bounds_maximum.x + SDL_min(model->bounds_minimum.x, 0.0f);
			river.bridge_half_width = 0.5f * (model->bounds_maximum.z - model->bounds_minimum.z);
			river.bridge_first = find_bridge(&river);
			if (river.bridge_first >= 0)
			{
				straighten_at_bridge(&river);
			}
		}
		ok = ok && carve(&river, in_way, result);
		if (ok)
		{
			result->removed = objects_remove_flagged(objects, in_way);
			result->length_meters = (float)(river.count - 1);
			result->start[0] = river.points[0].x;
			result->start[1] = river.points[0].z;
			result->finish[0] = SDL_clamp(river.points[river.count - 1].x, 0.0f, river.place.map_meters);
			result->finish[1] = SDL_clamp(river.points[river.count - 1].z, 0.0f, river.place.map_meters);
			result->drop_meters = river.points[0].bed - river.points[river.count - 1].bed;
			if (river.bridge_first >= 0)
			{
				add_bridge(&river, result);
			}
			mark_trees(&river.place);
			if (result->bridge)
			{
				lay_roads(&river, result);
			}
			result->dressed = dress_banks(&river);
			objects_sort(objects);
			fill_river(&river, water, result);
		}
	}
	SDL_free(cells);
	SDL_free(in_way);
	SDL_free(river.points);
	SDL_free(river.place.field);
	SDL_free(river.place.taken);
	return ok;
}
