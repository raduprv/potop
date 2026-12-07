// roof_tiles.c - roof tiles, in the physics only while knocked loose (see
// roof_tiles.h)

#include "roof_tiles.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI_F 3.14159265358979f
#define TILE_FALLEN_METERS 5.0f        // a loose tile this far under the ground fell through it
#define TILE_HOLD_METERS 0.4f           // what is farther than this straight behind a tile does not hold it
#define TILE_SUPPORTS 2                 // what it lies on, looked at near its top and near its foot
#define TILE_SETTLE_UPDATES 30          // a building settles this many updates after it is put up
#define TILE_KILOGRAMS_A_CUBIC_METER 1900.0f
#define TILE_FRICTION 0.6f
#define TILE_REST_SPEED 0.2f            // a loose tile slower than this (meters a second) is still
#define TILE_REST_TURNING 0.5f          // and turning slower than this (radians a second)
#define TILE_ON_GROUND_METERS 1.0f      // a loose tile's middle this near the ground (on it, or on the heap of what fell): down
#define TILE_BLAST_BREAKS 0.85f         // in this share of a blast's reach a tile breaks where it is (a body beyond)
#define TILE_AFTERMATH_SECONDS 1.5f     // this long after a blast a tile knocked off as its roof comes apart...
#define TILE_AFTERMATH_BREAKS 0.75f     // ...breaks where it is this often (a body the rest)
#define TILE_LOOSE_A_STEP 150          // tiles made bodies in one step at most (the rest wait their turn, a step or two)
#define TILE_KNOCK_SPEED 3.0f           // a loose tile at least this fast may knock off a tile it slides over
#define TILE_KNOCK_CHANCE 0.05f         // a step's chance it does (hung on their battens, most stay)
#define TILE_COLLISION_GROUP -1        // the group of loose tiles that do not hit each other (hit_each_other 0)

typedef enum
{
	TILE_ON_ROOF,
	TILE_LOOSE,
	TILE_GONE,                         // fallen and broken, or lain its while and gone, or never there
} tile_state_t;

typedef struct
{
	int holder;                        // the piece holding it on the roof, -1: none (it comes loose at once)
	float local_position[3];           // its middle in the holder's frame, as put up
	float local_rotation[4];
	float holder_sizes[3];             // the holder's half sizes as put up: cut, held again
	int supports[TILE_SUPPORTS];       // what it lies on near its top and its foot (-1: nothing), each moving off with it or under it knocks it loose
	float support_points[TILE_SUPPORTS][3]; // where, in that piece's frame
	float support_rest[TILE_SUPPORTS][3];   // and in the world, as put up (settled)
	float rest_position[3];            // where it was put up (settled)
	float position[3];                 // where it is now
	float rotation[4];                 // its own x across, y up its length, z out of its face
	float previous_position[3];        // where it was before the step it last moved in (moved_step: fragments_step's)
	float previous_rotation[4];
	uint32_t moved_step;
	float picture_place[2];            // where on the pictures it is cut from (meters)
	b3BodyId body;                     // loose: its body
	b3Vec3 waiting_velocity;           // knocked loose but waiting to be made a body (too many this step): thrown at this
	bool waiting;
	float loose_seconds;
	float resting_seconds;             // down on the ground and still this long (it goes after the world's tiles_linger_seconds)
	float last_speed;
	tile_state_t state;
	unsigned char kind;                // WRECK_FILE_TILES, _SHINGLES or _SLATES (roof_tile_sizes)
	bool ridge;                        // a ridge tile (its own frame: x along the ridge, y across it, z up; its middle where its arch's edges stand)
} tile_t;

// A tile about to be moved to a new place in this step: where it is kept,
// to be drawn from there (only if it does move: most are told each step
// where they already are)
static void keep_previous(tile_t *tile, const float new_position[3])
{
	if (tile->moved_step != fragments_step() && memcmp(tile->position, new_position, sizeof(tile->position)) != 0)
	{
		memcpy(tile->previous_position, tile->position, sizeof(tile->previous_position));
		memcpy(tile->previous_rotation, tile->rotation, sizeof(tile->previous_rotation));
		tile->moved_step = fragments_step();
	}
}

typedef struct
{
	int first;                         // its tiles: rows of columns, from first
	int rows;
	int columns;
	b3Vec3 middle;                     // as put up (where the tiles' grid is)
	b3Quat turn;
	float half_width;
	float half_height;
	float gauge;                       // its rows' (at most its kind's: its top row's tops at its top edge, under the ridge)
	int kind;                          // WRECK_FILE_TILES, _SHINGLES or _SLATES
} slope_t;

const roof_tile_size_t roof_tile_sizes[WRECK_FILE_ROOF_KINDS] = {
	{ ROOF_TILE_HALF_WIDTH, ROOF_TILE_HALF_LENGTH, ROOF_TILE_HALF_THICKNESS, ROOF_TILE_SPACING, ROOF_TILE_GAUGE, 0.115f, FRAGMENT_SHAPE_TILE,
		FRAGMENT_PICTURES_TILES },
	{ ROOF_SHINGLE_HALF_WIDTH, ROOF_SHINGLE_HALF_LENGTH, ROOF_SHINGLE_HALF_THICKNESS, ROOF_SHINGLE_SPACING, ROOF_SHINGLE_GAUGE, 0.17f,
		FRAGMENT_SHAPE_BOX, FRAGMENT_PICTURES_SHINGLES },
	{ ROOF_SLATE_HALF_WIDTH, ROOF_SLATE_HALF_LENGTH, ROOF_SLATE_HALF_THICKNESS, ROOF_SLATE_SPACING, ROOF_SLATE_GAUGE, 0.155f,
		FRAGMENT_SHAPE_BOX, FRAGMENT_PICTURES_SLATES },
};

const roof_tile_size_t *roof_tile_size(int kind)
{
	return &roof_tile_sizes[kind == WRECK_FILE_SHINGLES || kind == WRECK_FILE_SLATES ? kind : WRECK_FILE_TILES];
}

static const roof_tile_size_t *size_of(int kind)
{
	return roof_tile_size(kind);
}

float roof_tile_texture_meters(const roof_tiles_settings_t *settings, int kind)
{
	if (kind == WRECK_FILE_SHINGLES)
	{
		return settings->shingle_texture_meters;
	}
	return kind == WRECK_FILE_SLATES ? settings->slate_texture_meters : settings->texture_meters;
}

// A kind's pictures' meters (0: none, drawn plain) and plain color
static float kind_picture_meters(const roof_tiles_settings_t *settings, int kind)
{
	if (kind == WRECK_FILE_SHINGLES)
	{
		return settings->shingles_textured ? settings->shingle_texture_meters : 0.0f;
	}
	if (kind == WRECK_FILE_SLATES)
	{
		return settings->slates_textured ? settings->slate_texture_meters : 0.0f;
	}
	return settings->textured ? settings->texture_meters : 0.0f;
}

static uint32_t kind_color(const roof_tiles_settings_t *settings, int kind)
{
	if (kind == WRECK_FILE_SLATES)
	{
		return settings->slate_shard_color;
	}
	return kind == WRECK_FILE_SHINGLES ? settings->shingle_shard_color : settings->shard_color;
}

struct roof_tiles_s
{
	b3WorldId physics;                 // where loose tiles go
	tile_t *tiles;
	int count;
	slope_t slopes[ROOF_TILES_PANELS_MAX];
	int slope_count;
	int on_roof;                       // tiles still on the roof
	int updates;                       // since it was put up (till TILE_SETTLE_UPDATES)
	int *loose;                        // the loose tiles, oldest first
	int loose_count;
	int *waiting;                      // knocked loose, waiting to be made bodies
	int waiting_count;
	int made_this_step;
	float since_blast;                 // seconds since the last blast it felt (large: none lately)
	uint32_t random_state;
	fragments_tracks_t tracks;         // the thrown things, where they were at the last update
	// (during a call: its settings, and what the fragments ask of the world)
	const roof_tiles_settings_t *settings;
	const fragments_host_t *host;
};

static float clampf(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

static float maxf(float a, float b)
{
	return a > b ? a : b;
}

static float minf(float a, float b)
{
	return a < b ? a : b;
}

static int maxi(int a, int b)
{
	return a > b ? a : b;
}

static int mini(int a, int b)
{
	return a < b ? a : b;
}

static float random_unit(roof_tiles_t *tiles)
{
	tiles->random_state = tiles->random_state * 1664525u + 1013904223u;
	return (float)(tiles->random_state >> 8) / 16777216.0f;
}

static float random_between(roof_tiles_t *tiles, float low, float high)
{
	return low + (high - low) * random_unit(tiles);
}

static uint32_t scale_color(uint32_t color, float factor)
{
	uint32_t result = 0;

	for (int shift = 0; shift <= 16; shift += 8)
	{
		float channel = (float)((color >> shift) & 0xff) * factor;

		result |= (uint32_t)clampf(channel, 0.0f, 255.0f) << shift;
	}
	return result;
}

static void piece_sizes(const wreck_piece_t *piece, float sizes[3])
{
	if (piece->shape == WRECK_PIECE_LOG)
	{
		sizes[0] = piece->half_length;
		sizes[1] = piece->radius;
		sizes[2] = 0.0f;
	}
	else
	{
		sizes[0] = piece->half_extents.x;
		sizes[1] = piece->half_extents.y;
		sizes[2] = piece->half_extents.z;
	}
}

// How far along a ray it goes into a piece, if it does within a reach (a
// log as the box round it)
static bool ray_into_piece(const wreck_model_t *model, int piece_index, b3Transform transform, b3Vec3 from, b3Vec3 direction, float reach,
	float *distance)
{
	const wreck_piece_t *piece = &model->pieces[piece_index];
	b3Vec3 local_from = b3InvTransformPoint(transform, from);
	b3Vec3 local_direction = b3InvRotateVector(transform.q, direction);
	float half[3];
	float start[3] = { local_from.x, local_from.y, local_from.z };
	float way[3] = { local_direction.x, local_direction.y, local_direction.z };
	float enter = 0.0f;
	float leave = reach;

	piece_sizes(piece, half);
	if (piece->shape == WRECK_PIECE_LOG)
	{
		half[1] = maxf(piece->radius_start, piece->radius_end);
		half[2] = half[1];
	}
	for (int k = 0; k < 3; k++)
	{
		float near_side;
		float far_side;

		if (fabsf(way[k]) < 1e-6f)
		{
			if (start[k] < -half[k] || start[k] > half[k])
			{
				return false;
			}
			continue;
		}
		near_side = (-half[k] - start[k]) / way[k];
		far_side = (half[k] - start[k]) / way[k];
		if (near_side > far_side)
		{
			float swap = near_side;

			near_side = far_side;
			far_side = swap;
		}
		enter = maxf(enter, near_side);
		leave = minf(leave, far_side);
	}
	if (enter > leave)
	{
		return false;
	}
	*distance = enter;
	return true;
}

// The model's pieces as they stand, looked up once for the many tiles put
// up at a time (each of them was asking every piece of the building where
// it was): where each is and how near a point must be for it to be in the
// way at all, and the ones near the wall being covered now
typedef struct
{
	b3Transform *transforms;
	float *bounds;                     // (under 0: gone or crushed)
	int *near;
	int near_count;
	int *close;                        // of the near ones, those by the row being covered
	int close_count;
	float (*halves)[3];                // each one's box, as the rays are tried against it
} holder_search_t;

static float holder_bound(const wreck_piece_t *piece)
{
	float sizes[3];

	piece_sizes(piece, sizes);
	return sqrtf(sizes[0] * sizes[0] + sizes[1] * sizes[1] + sizes[2] * sizes[2]) + (piece->shape == WRECK_PIECE_LOG ? 1.5f * piece->radius : 0.0f)
		+ TILE_HOLD_METERS;
}

static void search_end(holder_search_t *search)
{
	free(search->transforms);
	free(search->bounds);
	free(search->near);
	free(search->close);
	free(search->halves);
	memset(search, 0, sizeof(*search));
}

// False (and nothing kept) with no memory: every piece is then asked, as before
static bool search_begin(holder_search_t *search, const wreck_model_t *model)
{
	size_t count = (size_t)(model->piece_count > 1 ? model->piece_count : 1);

	search->transforms = malloc(sizeof(b3Transform) * count);
	search->bounds = malloc(sizeof(float) * count);
	search->near = malloc(sizeof(int) * count);
	search->close = malloc(sizeof(int) * count);
	search->halves = malloc(sizeof(*search->halves) * count);
	search->near_count = 0;
	search->close_count = 0;
	if (search->transforms == NULL || search->bounds == NULL || search->near == NULL || search->close == NULL || search->halves == NULL)
	{
		search_end(search);
		return false;
	}
	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];

		search->bounds[p] = piece->group == WRECK_GONE || piece->crushed ? -1.0f : holder_bound(piece);
		search->transforms[p] = wreck_model_piece_transform(model, p);
		if (piece->shape == WRECK_PIECE_LOG)
		{
			search->halves[p][0] = piece->half_length;
			search->halves[p][1] = maxf(piece->radius_start, piece->radius_end);
			search->halves[p][2] = search->halves[p][1];
		}
		else
		{
			search->halves[p][0] = piece->half_extents.x;
			search->halves[p][1] = piece->half_extents.y;
			search->halves[p][2] = piece->half_extents.z;
		}
	}
	return true;
}

// The pieces that can be in the way of anything within reach of a point (a
// wall's middle and half its diagonal), in their order
static void search_near(holder_search_t *search, const wreck_model_t *model, b3Vec3 middle, float reach)
{
	search->near_count = 0;
	for (int p = 0; p < model->piece_count; p++)
	{
		b3Vec3 away = b3Sub(search->transforms[p].p, middle);
		float bound = search->bounds[p] + reach;

		if (search->bounds[p] >= 0.0f && b3Dot(away, away) <= bound * bound)
		{
			search->near[search->near_count++] = p;
		}
	}
}

// Of those, the ones that can be in the way of anything within reach of a
// row across the wall (from a point to another), in their order: a wall
// the size of the building has nearly all its pieces near
static void search_close(holder_search_t *search, b3Vec3 from, b3Vec3 to, float reach)
{
	b3Vec3 along = b3Sub(to, from);
	float length_squared = b3Dot(along, along);

	search->close_count = 0;
	for (int n = 0; n < search->near_count; n++)
	{
		int p = search->near[n];
		b3Vec3 away = b3Sub(search->transforms[p].p, from);
		float share = length_squared > 1e-12f ? b3Dot(away, along) / length_squared : 0.0f;
		float bound = search->bounds[p] + reach;

		share = share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
		away = b3Sub(away, b3MulSV(share, along));
		if (b3Dot(away, away) <= bound * bound)
		{
			// (and the row passes within that of its box, not only of the
			// ball round it: a long beam's ball takes in half the roof)
			b3Vec3 local_from = b3InvTransformPoint(search->transforms[p], from);
			b3Vec3 local_along = b3InvRotateVector(search->transforms[p].q, along);
			float start[3] = { local_from.x, local_from.y, local_from.z };
			float way[3] = { local_along.x, local_along.y, local_along.z };
			float enter = 0.0f;
			float leave = 1.0f;
			bool passes = true;

			for (int k = 0; k < 3 && passes; k++)
			{
				float half = search->halves[p][k] + TILE_HOLD_METERS + reach;

				if (fabsf(way[k]) < 1e-9f)
				{
					passes = start[k] >= -half && start[k] <= half;
				}
				else
				{
					float first = (-half - start[k]) / way[k];
					float second = (half - start[k]) / way[k];

					enter = maxf(enter, minf(first, second));
					leave = minf(leave, maxf(first, second));
					passes = enter <= leave;
				}
			}
			if (passes)
			{
				search->close[search->close_count++] = p;
			}
		}
	}
}

// The piece straight behind a tile (from its back face), -1 if none
// (search: the pieces near, looked up ahead; NULL: all of them asked)
static int find_holder(const wreck_model_t *model, const holder_search_t *search, b3Vec3 middle, b3Vec3 out, float half_thickness)
{
	b3Vec3 back = b3Sub(middle, b3MulSV(half_thickness, out));
	b3Vec3 inward = b3MulSV(-1.0f, out);
	float nearest = TILE_HOLD_METERS;
	int found = -1;

	int count = search != NULL ? search->close_count : model->piece_count;

	for (int n = 0; n < count; n++)
	{
		int p = search != NULL ? search->close[n] : n;
		b3Transform transform;
		float distance;
		float bound;
		b3Vec3 away;

		// (not near enough to be in the way at all: no ray. The ones looked
		// up ahead are all there, and the piece itself is not read for it)
		if (search != NULL)
		{
			bound = search->bounds[p];
			away = b3Sub(search->transforms[p].p, back);
			if (b3Dot(away, away) > bound * bound)
			{
				continue;
			}
			transform = search->transforms[p];
		}
		else
		{
			const wreck_piece_t *piece = &model->pieces[p];

			if (piece->group == WRECK_GONE || piece->crushed)
			{
				continue;
			}
			bound = holder_bound(piece);
			transform = wreck_model_piece_transform(model, p);
			away = b3Sub(transform.p, back);
			if (b3Dot(away, away) > bound * bound)
			{
				continue;
			}
		}
		if (ray_into_piece(model, p, transform, back, inward, TILE_HOLD_METERS, &distance) && distance < nearest)
		{
			nearest = distance;
			found = p;
		}
	}
	return found;
}

// A tile given to what is straight behind it as it is now; false if nothing
static bool hold(tile_t *tile, const wreck_model_t *model, const holder_search_t *search)
{
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	b3Vec3 place = { tile->position[0], tile->position[1], tile->position[2] };
	b3Transform holder;
	b3Vec3 local;
	b3Quat local_turn;

	b3Vec3 out = b3RotateVector(turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });

	tile->holder = find_holder(model, search, place, out, size_of(tile->kind)->half_thickness);
	// (a ridge tile's middle is where its arch's edges stand, in the ridge
	// it lies on: looked for from its arch's top, over its middle, then over
	// either slope's top boards, at its edges and a little past them)
	for (int k = 0; k < 5 && tile->ridge; k++)
	{
		static const float offsets[5] = { 0.0f, 1.0f, -1.0f, 1.6f, -1.6f };
		b3Vec3 side = b3RotateVector(turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
		float offset = offsets[k] * ROOF_RIDGE_RADIUS;

		tile->holder = find_holder(model, search, b3Add(place, b3Add(b3MulSV(ROOF_RIDGE_RADIUS, out), b3MulSV(offset, side))), out,
			size_of(tile->kind)->half_thickness);
		if (tile->holder >= 0)
		{
			break;
		}
	}
	if (tile->holder < 0)
	{
		return false;
	}
	holder = wreck_model_piece_transform(model, tile->holder);
	local = b3InvTransformPoint(holder, place);
	local_turn = b3MulQuat(b3Conjugate(holder.q), turn);
	tile->local_position[0] = local.x;
	tile->local_position[1] = local.y;
	tile->local_position[2] = local.z;
	tile->local_rotation[0] = local_turn.v.x;
	tile->local_rotation[1] = local_turn.v.y;
	tile->local_rotation[2] = local_turn.v.z;
	tile->local_rotation[3] = local_turn.s;
	piece_sizes(&model->pieces[tile->holder], tile->holder_sizes);
	return true;
}

// What a tile lies on near its top and its foot: the piece straight behind
// each, and the point there in its frame (to see it move off)
static void find_supports(tile_t *tile, const wreck_model_t *model, const holder_search_t *search)
{
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	b3Vec3 middle = { tile->position[0], tile->position[1], tile->position[2] };
	b3Vec3 up = b3RotateVector(turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
	b3Vec3 out = b3RotateVector(turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });

	// (a ridge tile: looked for from its arch's top, each side of it)
	if (tile->ridge)
	{
		middle = b3Add(middle, b3MulSV(ROOF_RIDGE_RADIUS, out));
	}
	for (int k = 0; k < TILE_SUPPORTS; k++)
	{
		const roof_tile_size_t *size = size_of(tile->kind);
		b3Vec3 probe = b3Add(middle, b3MulSV(k == 0 ? size->support_reach : -size->support_reach, up));
		b3Vec3 back = b3Sub(probe, b3MulSV(size->half_thickness, out));
		int found = find_holder(model, search, probe, out, size->half_thickness);

		tile->supports[k] = found;
		if (found >= 0)
		{
			float distance = 0.0f;
			b3Vec3 hit;
			b3Vec3 local;

			ray_into_piece(model, found, wreck_model_piece_transform(model, found), back, b3MulSV(-1.0f, out), TILE_HOLD_METERS, &distance);
			hit = b3Sub(back, b3MulSV(distance, out));
			local = b3InvTransformPoint(wreck_model_piece_transform(model, found), hit);
			tile->support_points[k][0] = local.x;
			tile->support_points[k][1] = local.y;
			tile->support_points[k][2] = local.z;
			tile->support_rest[k][0] = hit.x;
			tile->support_rest[k][1] = hit.y;
			tile->support_rest[k][2] = hit.z;
		}
	}
}

// Whether what a tile lies on moved off where it was (or went): it slid
// out from under it, or carried it off
static bool supports_moved(const tile_t *tile, const wreck_model_t *model, float most, bool settling)
{
	for (int k = 0; k < TILE_SUPPORTS; k++)
	{
		int piece_index = tile->supports[k];
		const wreck_piece_t *piece;
		b3Vec3 now;
		b3Vec3 moved;

		if (piece_index < 0 || piece_index >= model->piece_count)
		{
			continue;
		}
		piece = &model->pieces[piece_index];
		if (piece->group == WRECK_GONE || piece->crushed)
		{
			return !settling;
		}
		// (what stands has not moved)
		if (!settling && model->groups[piece->group].anchored)
		{
			continue;
		}
		now = b3TransformPoint(wreck_model_piece_transform(model, piece_index),
			(b3Vec3){ tile->support_points[k][0], tile->support_points[k][1], tile->support_points[k][2] });
		moved = b3Sub(now, (b3Vec3){ tile->support_rest[k][0], tile->support_rest[k][1], tile->support_rest[k][2] });
		if (!settling && b3Dot(moved, moved) > most * most)
		{
			return true;
		}
	}
	return false;
}

// (while it settles: where what it lies on is counts as where it was put up)
static void supports_settled(tile_t *tile, const wreck_model_t *model)
{
	for (int k = 0; k < TILE_SUPPORTS; k++)
	{
		b3Vec3 now;

		if (tile->supports[k] < 0 || tile->supports[k] >= model->piece_count || model->pieces[tile->supports[k]].group == WRECK_GONE)
		{
			continue;
		}
		now = b3TransformPoint(wreck_model_piece_transform(model, tile->supports[k]),
			(b3Vec3){ tile->support_points[k][0], tile->support_points[k][1], tile->support_points[k][2] });
		tile->support_rest[k][0] = now.x;
		tile->support_rest[k][1] = now.y;
		tile->support_rest[k][2] = now.z;
	}
}

void roof_tiles_settings_default(roof_tiles_settings_t *settings)
{
	settings->texture_meters = 0.6f;
	settings->blast_reach = 3.0f;
	settings->hole_scale = 1.4f;
	settings->shatter_reach = 0.0f;
	settings->loose_reach = 0.0f;
	settings->shatter_speed = 3.0f;
	settings->moved_meters = 0.03f;
	settings->loose_most = 0;
	settings->hit_each_other = true;
	settings->linger_seconds = 3.0f;
	settings->textured = false;
	settings->shard_color = 0xa8502eu;
	settings->shingle_texture_meters = 1.0f;
	settings->shingles_textured = false;
	settings->shingle_shard_color = 0x8a6a4au;
	settings->shingle_blast_share = 0.5f;
	settings->shingle_shock_speed = 4.0f;
	settings->shingle_shock_reach = 0.4f;
	settings->slate_texture_meters = 1.0f;
	settings->slates_textured = false;
	settings->slate_shard_color = 0x4c5157u;
}

bool roof_tiles_settings_set(roof_tiles_settings_t *settings, const char *key, const char *value)
{
	float number = (float)atof(value);

	if (strcmp(key, "texture_meters") == 0)
	{
		settings->texture_meters = maxf(number, 0.05f);
	}
	else if (strcmp(key, "shingle_texture_meters") == 0)
	{
		settings->shingle_texture_meters = maxf(number, 0.05f);
	}
	else if (strcmp(key, "slate_texture_meters") == 0)
	{
		settings->slate_texture_meters = maxf(number, 0.05f);
	}
	else if (strcmp(key, "blast_reach") == 0)
	{
		settings->blast_reach = number;
	}
	else if (strcmp(key, "hole_scale") == 0)
	{
		settings->hole_scale = number;
	}
	else if (strcmp(key, "shatter_reach") == 0)
	{
		settings->shatter_reach = maxf(number, 0.0f);
	}
	else if (strcmp(key, "loose_reach") == 0)
	{
		settings->loose_reach = maxf(number, 0.0f);
	}
	else if (strcmp(key, "shatter_speed") == 0)
	{
		settings->shatter_speed = number;
	}
	else if (strcmp(key, "moved_meters") == 0)
	{
		settings->moved_meters = number;
	}
	else if (strcmp(key, "loose_most") == 0)
	{
		settings->loose_most = (int)number;
	}
	else if (strcmp(key, "hit_each_other") == 0)
	{
		settings->hit_each_other = number != 0.0f;
	}
	else if (strcmp(key, "linger_seconds") == 0)
	{
		settings->linger_seconds = number;
	}
	else if (strcmp(key, "shingle_blast_share") == 0)
	{
		settings->shingle_blast_share = clampf(number, 0.0f, 1.0f);
	}
	else if (strcmp(key, "shingle_shock_speed") == 0)
	{
		settings->shingle_shock_speed = maxf(number, 0.1f);
	}
	else if (strcmp(key, "shingle_shock_reach") == 0)
	{
		settings->shingle_shock_reach = maxf(number, 0.0f);
	}
	else
	{
		return false;
	}
	return true;
}

// A turn from its axes (the columns of its matrix)
static b3Quat turn_from_axes(b3Vec3 x, b3Vec3 y, b3Vec3 z)
{
	float trace = x.x + y.y + z.z;
	b3Quat q;

	if (trace > 0.0f)
	{
		float s = sqrtf(trace + 1.0f) * 2.0f;

		q.s = 0.25f * s;
		q.v.x = (y.z - z.y) / s;
		q.v.y = (z.x - x.z) / s;
		q.v.z = (x.y - y.x) / s;
	}
	else if (x.x > y.y && x.x > z.z)
	{
		float s = sqrtf(1.0f + x.x - y.y - z.z) * 2.0f;

		q.s = (y.z - z.y) / s;
		q.v.x = 0.25f * s;
		q.v.y = (y.x + x.y) / s;
		q.v.z = (z.x + x.z) / s;
	}
	else if (y.y > z.z)
	{
		float s = sqrtf(1.0f + y.y - x.x - z.z) * 2.0f;

		q.s = (z.x - x.z) / s;
		q.v.x = (y.x + x.y) / s;
		q.v.y = 0.25f * s;
		q.v.z = (z.y + y.z) / s;
	}
	else
	{
		float s = sqrtf(1.0f + z.z - x.x - y.y) * 2.0f;

		q.s = (x.y - y.x) / s;
		q.v.x = (z.x + x.z) / s;
		q.v.y = (z.y + y.z) / s;
		q.v.z = 0.25f * s;
	}
	return b3NormalizeQuat(q);
}

// The ridges: where two slopes' top edges meet (together within a few
// tens of centimeters, along each other, facing apart, the two between
// them up), half round tiles from side to side over them, their arches'
// edges on the tiles of the two slopes, each a hair tilted to lie over the
// one before it; each held as a tile (by what is under its middle)
static void make_ridges(roof_tiles_t *tiles, const roof_tiles_settings_t *settings, const wreck_model_t *model, int room)
{
	float thickness = ROOF_RIDGE_RADIUS * (1.0f - FRAGMENT_RIDGE_INNER);
	float tilt = atan2f(thickness, 2.0f * ROOF_RIDGE_HALF_LENGTH);
	int ridge_number = 0;

	for (int a = 0; a < tiles->slope_count; a++)
	{
		for (int b = a + 1; b < tiles->slope_count; b++)
		{
			const slope_t *first = &tiles->slopes[a];
			const slope_t *second = &tiles->slopes[b];
			const float tile_half_thickness = ROOF_TILE_HALF_THICKNESS;
			b3Vec3 across = b3RotateVector(first->turn, (b3Vec3){ 1.0f, 0.0f, 0.0f });
			b3Vec3 up_first = b3RotateVector(first->turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
			b3Vec3 up_second = b3RotateVector(second->turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
			b3Vec3 out_first = b3RotateVector(first->turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });
			b3Vec3 out_second = b3RotateVector(second->turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });
			b3Vec3 top_first = b3Add(first->middle, b3MulSV(first->half_height, up_first));
			b3Vec3 top_second = b3Add(second->middle, b3MulSV(second->half_height, up_second));
			b3Vec3 apart = b3Sub(top_second, top_first);
			b3Vec3 skew;
			b3Vec3 up;
			b3Vec3 side;
			b3Vec3 surface;
			b3Vec3 axis_point;
			float height = 0.0f;
			float along_first;
			float along_second;
			float start;
			float end;
			int count;
			float step;

			// (clay tiles' and slates': shingles meet without one)
			if (first->kind == WRECK_FILE_SHINGLES || second->kind == WRECK_FILE_SHINGLES
				|| fabsf(b3Dot(across, b3RotateVector(second->turn, (b3Vec3){ 1.0f, 0.0f, 0.0f }))) < 0.98f)
			{
				continue;
			}
			skew = b3Sub(apart, b3MulSV(b3Dot(apart, across), across));
			if (b3Length(skew) > 0.4f || b3Dot(out_first, out_second) > 0.95f)
			{
				continue;
			}
			up = b3Add(out_first, out_second);
			up = b3Sub(up, b3MulSV(b3Dot(up, across), across));
			if (b3Length(up) < 1e-4f)
			{
				continue;
			}
			up = b3Normalize(up);
			if (up.y < 0.3f)
			{
				continue;
			}
			side = b3Cross(up, across);
			// (its arch's edges, a radius to each side of its middle, on the
			// two slopes' tiles' faces near their tops (each slope's top edge
			// out by a tile's face): its middle that far up from between the
			// two top edges)
			surface = b3MulSV(0.5f, b3Add(top_first, top_second));
			for (int k = 0; k < 2; k++)
			{
				b3Vec3 out = k == 0 ? out_first : out_second;
				b3Vec3 toward = k == 0 ? up_first : up_second;
				b3Vec3 face = b3Add(k == 0 ? top_first : top_second, b3MulSV(3.5f * tile_half_thickness + 0.002f, out));
				// (across the ridge, toward that slope's foot)
				b3Vec3 down = b3Dot(toward, side) > 0.0f ? b3MulSV(-1.0f, side) : side;

				height += 0.5f * b3Dot(b3Sub(b3Sub(face, surface), b3MulSV(ROOF_RIDGE_RADIUS, down)), out) / maxf(b3Dot(up, out), 0.1f);
			}
			axis_point = b3Add(surface, b3MulSV(height, up));
			// (from side to side: where both slopes are)
			along_first = b3Dot(b3Sub(first->middle, axis_point), across);
			along_second = b3Dot(b3Sub(second->middle, axis_point), across);
			start = maxf(along_first - first->half_width, along_second - second->half_width);
			end = minf(along_first + first->half_width, along_second + second->half_width);
			if (end - start < 2.0f * ROOF_RIDGE_HALF_LENGTH)
			{
				continue;
			}
			count = 1 + (int)ceilf((end - start - 2.0f * ROOF_RIDGE_HALF_LENGTH) / ROOF_RIDGE_SPACING);
			step = count > 1 ? (end - start - 2.0f * ROOF_RIDGE_HALF_LENGTH) / (float)(count - 1) : 0.0f;
			for (int k = 0; k < count && tiles->count < room; k++)
			{
				tile_t *tile = &tiles->tiles[tiles->count++];
				// (its end toward the one before it up a thickness: over it)
				b3Vec3 x = b3Sub(b3MulSV(cosf(tilt), across), b3MulSV(sinf(tilt), up));
				b3Vec3 z = b3Add(b3MulSV(sinf(tilt), across), b3MulSV(cosf(tilt), up));
				b3Quat turn = turn_from_axes(x, side, z);
				b3Vec3 place = b3Add(axis_point, b3Add(b3MulSV(start + ROOF_RIDGE_HALF_LENGTH + (float)k * step, across), b3MulSV(0.5f * thickness, up)));

				memset(tile, 0, sizeof(*tile));
				tile->ridge = true;
				tile->state = TILE_GONE;
				tile->body = b3_nullBodyId;
				tile->position[0] = place.x;
				tile->position[1] = place.y;
				tile->position[2] = place.z;
				tile->rotation[0] = turn.v.x;
				tile->rotation[1] = turn.v.y;
				tile->rotation[2] = turn.v.z;
				tile->rotation[3] = turn.s;
				memcpy(tile->rest_position, tile->position, sizeof(tile->rest_position));
				roof_tile_picture_place(-1 - ridge_number, k, settings->texture_meters, tile->picture_place);
				if (hold(tile, model, NULL))
				{
					tile->state = TILE_ON_ROOF;
					tiles->on_roof++;
					find_supports(tile, model, NULL);
				}
			}
			ridge_number++;
		}
	}
}

roof_tiles_t *roof_tiles_create(const roof_tiles_settings_t *settings, b3WorldId physics, const wreck_model_t *model,
	const wreck_file_plaster_t *panels, int count)
{
	roof_tiles_t *tiles = calloc(1, sizeof(*tiles));
	holder_search_t search;
	bool searching;
	int total = 0;

	if (tiles == NULL)
	{
		return NULL;
	}
	tiles->physics = physics;
	count = mini(count, ROOF_TILES_PANELS_MAX);
	for (int i = 0; i < count; i++)
	{
		const roof_tile_size_t *size = size_of(panels[i].kind);
		int rows = maxi((int)ceilf((2.0f * panels[i].half_size[1] - 2.0f * size->half_length) / size->gauge - 0.001f) + 1, 1);
		int columns = (int)ceilf(2.0f * panels[i].half_size[0] / size->spacing) + 1;

		total += rows * columns;
		// (and the ridge tiles over its top edge, at most)
		total += (int)ceilf(2.0f * panels[i].half_size[0] / (ROOF_RIDGE_SPACING - 0.05f)) + 2;
	}
	tiles->tiles = calloc((size_t)maxi(total, 1), sizeof(tile_t));
	tiles->loose = calloc((size_t)maxi(total, 1), sizeof(int));
	tiles->waiting = calloc((size_t)maxi(total, 1), sizeof(int));
	if (tiles->tiles == NULL || tiles->loose == NULL || tiles->waiting == NULL)
	{
		roof_tiles_free(tiles);
		return NULL;
	}
	tiles->random_state = 0x2545f491u;
	tiles->since_blast = 1e9f;
	searching = search_begin(&search, model);
	for (int i = 0; i < count; i++)
	{
		const wreck_file_plaster_t *panel = &panels[i];
		slope_t *slope = &tiles->slopes[tiles->slope_count++];
		const roof_tile_size_t *size = size_of(panel->kind);
		// (a tile lies on the two under it: its foot that much out of the
		// slope more than its top, turned so; its middle out by about that)
		float tilt = atan2f(2.0f * size->half_thickness, 2.0f * size->half_length);
		b3Quat tilted = { { -sinf(0.5f * tilt), 0.0f, 0.0f }, cosf(0.5f * tilt) };
		b3Vec3 across;
		b3Vec3 up;
		b3Vec3 out;
		b3Quat tile_turn;

		slope->kind = panel->kind == WRECK_FILE_SHINGLES || panel->kind == WRECK_FILE_SLATES ? panel->kind : WRECK_FILE_TILES;
		slope->turn = (b3Quat){ { panel->rotation[0], panel->rotation[1], panel->rotation[2] }, panel->rotation[3] };
		slope->middle = (b3Vec3){ panel->position[0], panel->position[1], panel->position[2] };
		slope->half_width = panel->half_size[0];
		slope->half_height = panel->half_size[1];
		// (as many rows as reach from its foot to its top edge, a hair
		// closer than the gauge if need be: nothing bare under the ridge)
		slope->rows = maxi((int)ceilf((2.0f * slope->half_height - 2.0f * size->half_length) / size->gauge - 0.001f) + 1, 1);
		slope->gauge = slope->rows > 1 ? maxf(2.0f * slope->half_height - 2.0f * size->half_length, 0.0f) / (float)(slope->rows - 1) : size->gauge;
		slope->columns = (int)ceilf(2.0f * slope->half_width / size->spacing) + 1;
		slope->first = tiles->count;
		across = b3RotateVector(slope->turn, (b3Vec3){ 1.0f, 0.0f, 0.0f });
		up = b3RotateVector(slope->turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
		out = b3RotateVector(slope->turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });
		tile_turn = b3NormalizeQuat(b3MulQuat(slope->turn, tilted));
		// (what can hold a tile of this slope or lie under one's top or
		// foot: within its half diagonal, and a tile's own size, of its
		// middle)
		if (searching)
		{
			search_near(&search, model, slope->middle, sqrtf(slope->half_width * slope->half_width + slope->half_height * slope->half_height)
				+ size->spacing + size->support_reach + 2.0f * size->half_length + 0.2f);
		}
		for (int row = 0; row < slope->rows; row++)
		{
			if (searching)
			{
				b3Vec3 line = b3Add(slope->middle, b3MulSV(-slope->half_height + size->half_length + (float)row * slope->gauge, up));

				// (its tiles' middles, and under their tops and feet)
				search_close(&search, b3Sub(line, b3MulSV(slope->half_width + size->spacing, across)),
					b3Add(line, b3MulSV(slope->half_width + size->spacing, across)), size->support_reach + 6.0f * size->half_thickness + 0.1f);
			}
			for (int column = 0; column < slope->columns; column++)
			{
				tile_t *tile = &tiles->tiles[tiles->count++];
				float x = -slope->half_width + ((float)column + ((row % 2) != 0 ? 0.0f : 0.5f)) * size->spacing;
				float y = -slope->half_height + size->half_length + (float)row * slope->gauge;
				b3Vec3 place = b3Add(slope->middle, b3Add(b3Add(b3MulSV(x, across), b3MulSV(y, up)), b3MulSV(2.5f * size->half_thickness + 0.002f, out)));

				tile->state = TILE_GONE;
				tile->kind = (unsigned char)slope->kind;
				tile->body = b3_nullBodyId;
				// (none past the slope's sides: a row's end tile at most half
				// over its edge, its middle on it, as every other row's.
				// A quarter of a spacing past it let one more in, more than
				// half over: held only where something stood behind its
				// middle (two rows of a roof, sticking out))
				if (x < -slope->half_width - 0.01f || x > slope->half_width + 0.01f)
				{
					continue;
				}
				tile->position[0] = place.x;
				tile->position[1] = place.y;
				tile->position[2] = place.z;
				tile->rotation[0] = tile_turn.v.x;
				tile->rotation[1] = tile_turn.v.y;
				tile->rotation[2] = tile_turn.v.z;
				tile->rotation[3] = tile_turn.s;
				memcpy(tile->rest_position, tile->position, sizeof(tile->rest_position));
				roof_tile_picture_place(row, column, roof_tile_texture_meters(settings, slope->kind),
					tile->picture_place);
				if (hold(tile, model, searching ? &search : NULL))
				{
					tile->state = TILE_ON_ROOF;
					tiles->on_roof++;
					find_supports(tile, model, searching ? &search : NULL);
				}
			}
		}
	}
	if (searching)
	{
		search_end(&search);
	}
	make_ridges(tiles, settings, model, total);
	return tiles;
}

void roof_tiles_free(roof_tiles_t *tiles)
{
	if (tiles == NULL)
	{
		return;
	}
	for (int i = 0; tiles->tiles != NULL && i < tiles->count; i++)
	{
		if (tiles->tiles[i].state == TILE_LOOSE && b3Body_IsValid(tiles->tiles[i].body))
		{
			b3DestroyBody(tiles->tiles[i].body);
		}
	}
	free(tiles->tiles);
	free(tiles->loose);
	free(tiles->waiting);
	free(tiles);
}

// A tile off the roof into the physics, thrown at a speed
static void come_loose(roof_tiles_t *tiles, int index, b3Vec3 velocity)
{
	tile_t *tile = &tiles->tiles[index];
	b3BodyDef body_definition = b3DefaultBodyDef();
	b3ShapeDef shape_definition = b3DefaultShapeDef();
	b3BoxHull hull;

	if (tile->state != TILE_ON_ROOF)
	{
		return;
	}
	// (too many made bodies this step: it waits its turn, still on the roof)
	if (tiles->made_this_step >= TILE_LOOSE_A_STEP)
	{
		if (!tile->waiting)
		{
			tile->waiting = true;
			tile->waiting_velocity = velocity;
			tiles->waiting[tiles->waiting_count++] = index;
		}
		return;
	}
	tiles->made_this_step++;
	tile->waiting = false;
	body_definition.type = b3_dynamicBody;
	body_definition.position = (b3Vec3){ tile->position[0], tile->position[1], tile->position[2] };
	body_definition.rotation = (b3Quat){ { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	body_definition.linearVelocity = velocity;
	body_definition.angularVelocity = (b3Vec3){ random_between(tiles, -2.0f, 2.0f), random_between(tiles, -2.0f, 2.0f), random_between(tiles, -2.0f, 2.0f) };
	tile->body = b3CreateBody(tiles->physics, &body_definition);
	shape_definition.density = TILE_KILOGRAMS_A_CUBIC_METER;
	shape_definition.baseMaterial.friction = TILE_FRICTION;
	if (!tiles->settings->hit_each_other)
	{
		// (shapes of one negative group never collide with each other; with
		// all else as ever)
		shape_definition.filter.groupIndex = TILE_COLLISION_GROUP;
	}
	// (a ridge tile: the box its arch stands in)
	hull = tile->ridge ? b3MakeOffsetBoxHull(ROOF_RIDGE_HALF_LENGTH, ROOF_RIDGE_RADIUS, 0.5f * ROOF_RIDGE_RADIUS, (b3Vec3){ 0.0f, 0.0f, 0.5f * ROOF_RIDGE_RADIUS })
		: b3MakeBoxHull(size_of(tile->kind)->half_width, size_of(tile->kind)->half_length, size_of(tile->kind)->half_thickness);
	b3CreateHullShape(tile->body, &shape_definition, &hull.base);
	tile->state = TILE_LOOSE;
	tile->loose_seconds = 0.0f;
	tile->resting_seconds = 0.0f;
	tile->last_speed = b3Length(velocity);
	tiles->on_roof--;
	tiles->loose[tiles->loose_count++] = index;
}

// A loose tile out of the physics: broken into shards where it is, or
// (no debris given) gone; or left lying as one piece of debris
static void finish_loose(roof_tiles_t *tiles, int index, bool broken, fragments_t *fragments)
{
	tile_t *tile = &tiles->tiles[index];
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	// (the debris' thinnest side, its y, the tile's face's out: its own z)
	b3Quat lying = b3MulQuat(turn, (b3Quat){ { 0.70710678f, 0.0f, 0.0f }, 0.70710678f });
	b3Vec3 velocity = b3Body_IsValid(tile->body) ? b3Body_GetLinearVelocity(tile->body) : (b3Vec3){ 0.0f, 0.0f, 0.0f };
	const roof_tile_size_t *kind_size = size_of(tile->kind);
	float picture_meters = kind_picture_meters(tiles->settings, tile->kind);
	uint32_t color = kind_color(tiles->settings, tile->kind);

	if (b3Body_IsValid(tile->body))
	{
		b3DestroyBody(tile->body);
	}
	tile->body = b3_nullBodyId;
	tile->state = TILE_GONE;
	for (int i = 0; i < tiles->loose_count; i++)
	{
		if (tiles->loose[i] == index)
		{
			memmove(&tiles->loose[i], &tiles->loose[i + 1], sizeof(int) * (size_t)(tiles->loose_count - i - 1));
			tiles->loose_count--;
			break;
		}
	}
	if (fragments == NULL)
	{
		return;
	}
	// (a ridge tile is not left lying whole: in shards)
	if (!broken && !tile->ridge)
	{
		const float rotation[4] = { lying.v.x, lying.v.y, lying.v.z, lying.s };
		const float half_extents[3] = { kind_size->half_width, kind_size->half_thickness, kind_size->half_length };
		// (at rest: left lying as it lies; still moving (too many loose):
		// thrown on as debris)
		if (b3Length(velocity) < 2.0f * TILE_REST_SPEED)
		{
			fragments_place(fragments, tiles->host, tile->position, rotation, half_extents, color, (fragment_shape_t)kind_size->shape, kind_size->pictures,
				picture_meters);
		}
		else
		{
			const float thrown[3] = { velocity.x, velocity.y, velocity.z };

			fragments_throw(fragments, tile->position, thrown, rotation, half_extents, color, (fragment_shape_t)kind_size->shape, kind_size->pictures,
				picture_meters);
		}
		return;
	}
	{
		int count = 2 + (int)(random_unit(tiles) * 2.999f);

		for (int i = 0; i < count; i++)
		{
			float spin = random_between(tiles, 0.0f, 2.0f * PI_F);
			b3Quat shard_turn = b3MulQuat(lying, (b3Quat){ { 0.0f, sinf(0.5f * spin), 0.0f }, cosf(0.5f * spin) });
			const float rotation[4] = { shard_turn.v.x, shard_turn.v.y, shard_turn.v.z, shard_turn.s };
			float size = random_between(tiles, 0.04f, 0.08f);
			const float half_extents[3] = { size, kind_size->half_thickness, size * random_between(tiles, 0.7f, 1.3f) };
			const float position[3] = { tile->position[0] + random_between(tiles, -0.08f, 0.08f), tile->position[1] + 0.02f,
				tile->position[2] + random_between(tiles, -0.08f, 0.08f) };
			const float thrown[3] = { 0.3f * velocity.x + random_between(tiles, -1.0f, 1.0f), random_between(tiles, 0.5f, 2.0f),
				0.3f * velocity.z + random_between(tiles, -1.0f, 1.0f) };

			fragments_throw(fragments, position, thrown, rotation, half_extents, scale_color(color, random_between(tiles, 0.85f, 1.1f)),
				(fragment_shape_t)(FRAGMENT_SHAPE_SHARD_0 + (int)(random_unit(tiles) * 2.999f)), kind_size->pictures, picture_meters);
		}
		if (tiles->host != NULL && tiles->host->dust != NULL)
		{
			tiles->host->dust(tiles->host->user, tile->position, 0.5f);
		}
	}
}

static void shatter_on_roof(roof_tiles_t *tiles, int index, b3Vec3 velocity, fragments_t *fragments);

// The tiles of a slope round a point on it (in its plane: across, up from
// its middle) within a reach knocked loose; those within shatter_reach of
// it broken where they are instead
static void knock_round(roof_tiles_t *tiles, const slope_t *slope, float x, float y, float reach, float shatter_reach, b3Vec3 velocity,
	fragments_t *fragments, bool nailed_too)
{
	// (a slope of shingles: nailed, not knocked off by a loose one sliding)
	if (!nailed_too && slope->kind == WRECK_FILE_SHINGLES)
	{
		return;
	}
	const roof_tile_size_t *size = size_of(slope->kind);
	int row_from = (int)floorf((y - reach + slope->half_height - size->half_length) / slope->gauge) - 1;
	int row_to = (int)ceilf((y + reach + slope->half_height + size->half_length) / slope->gauge) + 1;

	row_from = maxi(row_from, 0);
	row_to = mini(row_to, slope->rows - 1);
	for (int row = row_from; row <= row_to; row++)
	{
		float tile_y = -slope->half_height + size->half_length + (float)row * slope->gauge;
		float shift = (row % 2) != 0 ? 0.0f : 0.5f;
		int column_from = maxi((int)floorf((x - reach + slope->half_width) / size->spacing - shift) - 1, 0);
		int column_to = mini((int)ceilf((x + reach + slope->half_width) / size->spacing - shift) + 1, slope->columns - 1);

		if (fabsf(tile_y - y) > reach + size->half_length)
		{
			continue;
		}
		for (int column = column_from; column <= column_to; column++)
		{
			float tile_x = -slope->half_width + ((float)column + shift) * size->spacing;

			if (fabsf(tile_x - x) > reach + size->half_width)
			{
				continue;
			}
			// (round where it went: broken there, not a body)
			if (shatter_reach > 0.0f && (tile_x - x) * (tile_x - x) + (tile_y - y) * (tile_y - y) <= shatter_reach * shatter_reach)
			{
				shatter_on_roof(tiles, slope->first + row * slope->columns + column, velocity, fragments);
				continue;
			}
			come_loose(tiles, slope->first + row * slope->columns + column, velocity);
		}
	}
}

// Whether a slice of the piece holding a tile burns near it
static bool burning_behind(const wreck_model_t *model, const tile_t *tile)
{
	const wreck_piece_t *piece = &model->pieces[tile->holder];
	b3Vec3 place = { tile->position[0], tile->position[1], tile->position[2] };

	for (int slice = 0; slice < piece->fire_slice_count; slice++)
	{
		if (piece->heat[slice] >= 1.0f || piece->burnt[slice] > 0.0f)
		{
			if (b3Length(b3Sub(wreck_model_fire_slice_place(model, tile->holder, slice), place)) < 0.5f)
			{
				return true;
			}
		}
	}
	return false;
}

// A tile on the roof broken where it is (a blast right by it): its shards
// thrown at a speed, never a body
static void shatter_on_roof(roof_tiles_t *tiles, int index, b3Vec3 velocity, fragments_t *fragments)
{
	tile_t *tile = &tiles->tiles[index];
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	b3Quat lying = b3MulQuat(turn, (b3Quat){ { 0.70710678f, 0.0f, 0.0f }, 0.70710678f });
	const roof_tile_size_t *kind_size = size_of(tile->kind);
	float picture_meters = kind_picture_meters(tiles->settings, tile->kind);
	uint32_t color = kind_color(tiles->settings, tile->kind);
	int count = 2 + (int)(random_unit(tiles) * 1.999f);

	if (tile->state != TILE_ON_ROOF)
	{
		return;
	}
	tile->state = TILE_GONE;
	tiles->on_roof--;
	for (int i = 0; fragments != NULL && i < count; i++)
	{
		float spin = random_between(tiles, 0.0f, 2.0f * PI_F);
		b3Quat shard_turn = b3MulQuat(lying, (b3Quat){ { 0.0f, sinf(0.5f * spin), 0.0f }, cosf(0.5f * spin) });
		const float rotation[4] = { shard_turn.v.x, shard_turn.v.y, shard_turn.v.z, shard_turn.s };
		float size = random_between(tiles, 0.05f, 0.09f);
		const float half_extents[3] = { size, kind_size->half_thickness, size * random_between(tiles, 0.7f, 1.3f) };
		const float thrown[3] = { velocity.x * random_between(tiles, 0.7f, 1.2f) + random_between(tiles, -1.0f, 1.0f),
			velocity.y * random_between(tiles, 0.7f, 1.2f) + random_between(tiles, 0.0f, 1.5f),
			velocity.z * random_between(tiles, 0.7f, 1.2f) + random_between(tiles, -1.0f, 1.0f) };

		fragments_throw(fragments, tile->position, thrown, rotation, half_extents, scale_color(color, random_between(tiles, 0.85f, 1.1f)),
			(fragment_shape_t)(FRAGMENT_SHAPE_SHARD_0 + (int)(random_unit(tiles) * 2.999f)), kind_size->pictures, picture_meters);
	}
}

// A tile knocked off the roof by what holds it: loose; soon after a blast
// (its roof coming apart round it), mostly broken where it is instead
static void knocked_off(roof_tiles_t *tiles, int index, b3Vec3 velocity, fragments_t *fragments)
{
	if (tiles->since_blast < TILE_AFTERMATH_SECONDS && random_unit(tiles) < TILE_AFTERMATH_BREAKS)
	{
		shatter_on_roof(tiles, index, velocity, fragments);
		return;
	}
	come_loose(tiles, index, velocity);
}

// The tiles on the roof moved with what holds them; those whose holder
// went, moved off or burns come loose
static void follow_holders(roof_tiles_t *tiles, const wreck_model_t *model, fragments_t *fragments)
{
	const b3Vec3 still = { 0.0f, 0.0f, 0.0f };
	float moved_most = tiles->settings->moved_meters;

	for (int i = 0; i < tiles->count; i++)
	{
		tile_t *tile = &tiles->tiles[i];
		const wreck_piece_t *piece;
		float sizes[3];
		b3Transform holder;
		b3Vec3 place;
		b3Quat turn;

		if (tile->state != TILE_ON_ROOF)
		{
			continue;
		}
		if (tile->holder < 0 || tile->holder >= model->piece_count)
		{
			knocked_off(tiles, i, still, fragments);
			continue;
		}
		piece = &model->pieces[tile->holder];
		if (piece->group == WRECK_GONE || piece->crushed)
		{
			knocked_off(tiles, i, still, fragments);
			continue;
		}
		piece_sizes(piece, sizes);
		// (its holder cut: settling, held by the part behind it if one is;
		// after, it comes loose)
		// (a shingle's nailed: held by the part behind it whenever it is
		// cut, loose only with nothing behind it)
		if ((sizes[0] != tile->holder_sizes[0] || sizes[1] != tile->holder_sizes[1] || sizes[2] != tile->holder_sizes[2])
			&& ((tiles->updates >= TILE_SETTLE_UPDATES && tile->kind != WRECK_FILE_SHINGLES) || !hold(tile, model, NULL)))
		{
			knocked_off(tiles, i, still, fragments);
			continue;
		}
		// (settled, on a piece that stands: what stands does not move, so
		// the tile is where it was at the last update. Asking where each
		// of a roof's thousands of tiles and the two pieces under it are,
		// at every step, was a good part of a collapse's step)
		if (tiles->updates >= TILE_SETTLE_UPDATES && model->groups[piece->group].anchored)
		{
			if (tile->kind != WRECK_FILE_SHINGLES && supports_moved(tile, model, moved_most, false))
			{
				knocked_off(tiles, i, still, fragments);
				continue;
			}
			if (model->any_fire && burning_behind(model, tile))
			{
				knocked_off(tiles, i, still, fragments);
			}
			continue;
		}
		holder = wreck_model_piece_transform(model, tile->holder);
		place = b3TransformPoint(holder, (b3Vec3){ tile->local_position[0], tile->local_position[1], tile->local_position[2] });
		turn = b3MulQuat(holder.q, (b3Quat){ { tile->local_rotation[0], tile->local_rotation[1], tile->local_rotation[2] }, tile->local_rotation[3] });
		keep_previous(tile, (float[3]){ place.x, place.y, place.z });
		tile->position[0] = place.x;
		tile->position[1] = place.y;
		tile->position[2] = place.z;
		tile->rotation[0] = turn.v.x;
		tile->rotation[1] = turn.v.y;
		tile->rotation[2] = turn.v.z;
		tile->rotation[3] = turn.s;
		if (tiles->updates >= TILE_SETTLE_UPDATES)
		{
			b3Vec3 moved = b3Sub(place, (b3Vec3){ tile->rest_position[0], tile->rest_position[1], tile->rest_position[2] });

			// (a shingle goes where its board goes)
			if (tile->kind != WRECK_FILE_SHINGLES && b3Dot(moved, moved) > moved_most * moved_most)
			{
				knocked_off(tiles, i, b3Body_GetLinearVelocity(model->groups[piece->group].body), fragments);
				continue;
			}
		}
		else if (tiles->updates == TILE_SETTLE_UPDATES - 1)
		{
			memcpy(tile->rest_position, tile->position, sizeof(tile->rest_position));
			supports_settled(tile, model);
		}
		// (what it lies on slid from under it, or went; not a shingle's:
		// nailed)
		if (tile->kind != WRECK_FILE_SHINGLES && supports_moved(tile, model, moved_most, tiles->updates < TILE_SETTLE_UPDATES))
		{
			knocked_off(tiles, i, still, fragments);
			continue;
		}
		if (model->any_fire && burning_behind(model, tile))
		{
			knocked_off(tiles, i, still, fragments);
		}
	}
}

// Thrown things through the slopes since the last update: the tiles round
// where each went through, knocked off with it
static void thrown_through(roof_tiles_t *tiles, const fragments_projectile_t *projectiles, int projectile_count, fragments_t *fragments)
{
	fragments_segment_t segments[FRAGMENTS_TRACKED_MAX];
	int segment_count = fragments_track(&tiles->tracks, projectiles, projectile_count, segments);

	for (int n = 0; n < segment_count; n++)
	{
		const fragments_segment_t *segment = &segments[n];
		b3Vec3 before = { segment->before[0], segment->before[1], segment->before[2] };
		b3Vec3 now = { segment->now[0], segment->now[1], segment->now[2] };
		b3Vec3 velocity = { segment->velocity[0], segment->velocity[1], segment->velocity[2] };
		float radius = segment->radius;
		// (in meters, if given: broken round it, loose a little farther)
		bool in_meters = tiles->settings->shatter_reach > 0.0f || tiles->settings->loose_reach > 0.0f;
		float shatter_reach = in_meters ? tiles->settings->shatter_reach : 0.0f;

		for (int s = 0; s < tiles->slope_count; s++)
		{
			const slope_t *slope = &tiles->slopes[s];
			b3Vec3 from = b3InvRotateVector(slope->turn, b3Sub(before, slope->middle));
			b3Vec3 to = b3InvRotateVector(slope->turn, b3Sub(now, slope->middle));
			float reach = in_meters ? tiles->settings->shatter_reach + tiles->settings->loose_reach : radius * tiles->settings->hole_scale;
			float t;
			b3Vec3 through;

			// (through its plane, or touching it)
			if ((from.z > radius && to.z > radius) || (from.z < -radius && to.z < -radius))
			{
				continue;
			}
			t = fabsf(from.z - to.z) > 1e-6f ? clampf(from.z / (from.z - to.z), 0.0f, 1.0f) : 1.0f;
			through = b3Add(from, b3MulSV(t, b3Sub(to, from)));
			if (fabsf(through.x) > slope->half_width + reach || fabsf(through.y) > slope->half_height + reach)
			{
				continue;
			}
			knock_round(tiles, slope, through.x, through.y, reach, shatter_reach, b3MulSV(0.4f, velocity), fragments, true);
		}
	}
}

// Whether a loose tile is down on the ground (out of the physics only then:
// on a roof or a beam it stays a body, to slide or fall off with them)
static bool on_ground(const roof_tiles_t *tiles, const tile_t *tile)
{
	return tile->position[1] - tiles->host->ground_height(tiles->host->user, tile->position[0], tile->position[2]) < TILE_ON_GROUND_METERS;
}

// Whether a loose tile is still, or near enough: not moving, not turning
static bool at_rest(const tile_t *tile)
{
	return b3Body_IsValid(tile->body) && b3Length(b3Body_GetLinearVelocity(tile->body)) < TILE_REST_SPEED
		&& b3Length(b3Body_GetAngularVelocity(tile->body)) < TILE_REST_TURNING;
}

// The loose tiles: moved by the physics; on the ground, broken where they
// hit it hard; knocking off what they slide over; down and still for tiles_linger_seconds, gone (too many loose, the
// oldest of those down and still goes at once; none such: the limit waits)
static void follow_loose(roof_tiles_t *tiles, fragments_t *fragments, float seconds)
{
	// (0 or less: no limit)
	int most = tiles->settings->loose_most > 0 ? tiles->settings->loose_most : tiles->count + 1;

	for (int i = 0; i < tiles->loose_count && tiles->loose_count > most; i++)
	{
		if (on_ground(tiles, &tiles->tiles[tiles->loose[i]]) && at_rest(&tiles->tiles[tiles->loose[i]]))
		{
			finish_loose(tiles, tiles->loose[i], false, NULL);
			i--;
		}
	}
	for (int i = 0; i < tiles->loose_count; i++)
	{
		int index = tiles->loose[i];
		tile_t *tile = &tiles->tiles[index];
		b3Transform transform;
		b3Vec3 velocity;
		float speed;
		bool down;

		if (!b3Body_IsValid(tile->body))
		{
			continue;
		}
		transform = b3Body_GetTransform(tile->body);
		velocity = b3Body_GetLinearVelocity(tile->body);
		speed = b3Length(velocity);
		keep_previous(tile, (float[3]){ transform.p.x, transform.p.y, transform.p.z });
		tile->position[0] = transform.p.x;
		tile->position[1] = transform.p.y;
		tile->position[2] = transform.p.z;
		tile->rotation[0] = transform.q.v.x;
		tile->rotation[1] = transform.q.v.y;
		tile->rotation[2] = transform.q.v.z;
		tile->rotation[3] = transform.q.s;
		tile->loose_seconds += seconds;
		// (fallen through the ground: gone, nothing left of it; falling for
		// ever it would keep itself, and all it ever touched, awake)
		if (tile->position[1] < tiles->host->ground_height(tiles->host->user, tile->position[0], tile->position[2]) - TILE_FALLEN_METERS)
		{
			finish_loose(tiles, index, false, NULL);
			i--;
			continue;
		}
		down = on_ground(tiles, tile);
		// (stopped short: it hit something hard)
		if (tile->last_speed - speed > tiles->settings->shatter_speed)
		{
			finish_loose(tiles, index, true, fragments);
			i--;
			continue;
		}
		tile->last_speed = speed;
		// (down and still a while: out of the physics and the world both)
		tile->resting_seconds = down && at_rest(tile) ? tile->resting_seconds + seconds : 0.0f;
		if (tile->resting_seconds > tiles->settings->linger_seconds)
		{
			finish_loose(tiles, index, false, NULL);
			i--;
			continue;
		}
		// Sliding over the roof: knocks off the tiles it goes over now and then
		if (speed > TILE_KNOCK_SPEED)
		{
			for (int s = 0; s < tiles->slope_count; s++)
			{
				const slope_t *slope = &tiles->slopes[s];
				b3Vec3 local = b3InvRotateVector(slope->turn, b3Sub(transform.p, slope->middle));

				if (fabsf(local.z) < 0.06f && fabsf(local.x) < slope->half_width && fabsf(local.y) < slope->half_height
					&& random_unit(tiles) < TILE_KNOCK_CHANCE)
				{
					knock_round(tiles, slope, local.x, local.y, 0.0f, 0.0f, b3MulSV(0.5f, velocity), fragments, false);
				}
			}
		}
	}
}

int roof_tiles_on_roof(const roof_tiles_t *tiles)
{
	return tiles != NULL ? tiles->on_roof : 0;
}

int roof_tiles_loose(const roof_tiles_t *tiles)
{
	return tiles != NULL ? tiles->loose_count : 0;
}

int roof_tiles_awake(const roof_tiles_t *tiles)
{
	int awake = 0;

	for (int i = 0; tiles != NULL && i < tiles->loose_count; i++)
	{
		const tile_t *tile = &tiles->tiles[tiles->loose[i]];

		awake += b3Body_IsValid(tile->body) && b3Body_IsAwake(tile->body) ? 1 : 0;
	}
	return awake;
}

int roof_tiles_awake_bodies(const roof_tiles_t *tiles, b3BodyId *bodies, int most)
{
	int count = 0;

	for (int i = 0; tiles != NULL && i < tiles->loose_count && count < most; i++)
	{
		const tile_t *tile = &tiles->tiles[tiles->loose[i]];

		if (b3Body_IsValid(tile->body) && b3Body_IsAwake(tile->body))
		{
			bodies[count++] = tile->body;
		}
	}
	return count;
}

bool roof_tiles_moving(const roof_tiles_t *tiles, const fragments_host_t *host)
{
	if (tiles == NULL)
	{
		return false;
	}
	if (tiles->waiting_count > 0)
	{
		return true;
	}
	for (int i = 0; i < tiles->loose_count; i++)
	{
		const tile_t *tile = &tiles->tiles[tiles->loose[i]];

		// (awake in the physics, or down on the ground: its linger counting)
		if ((b3Body_IsValid(tile->body) && b3Body_IsAwake(tile->body))
			|| tile->position[1] - host->ground_height(host->user, tile->position[0], tile->position[2]) < TILE_ON_GROUND_METERS)
		{
			return true;
		}
	}
	return false;
}

void roof_tiles_update(roof_tiles_t *tiles, const roof_tiles_settings_t *settings, const wreck_model_t *model,
	const fragments_projectile_t *projectiles, int projectile_count, fragments_t *fragments, const fragments_host_t *host, float seconds)
{
	if (tiles == NULL)
	{
		return;
	}
	tiles->settings = settings;
	tiles->host = host;
	// (those waiting their turn to be made bodies first)
	tiles->made_this_step = 0;
	{
		int waiting_count = tiles->waiting_count;

		tiles->waiting_count = 0;
		for (int i = 0; i < waiting_count; i++)
		{
			tile_t *tile = &tiles->tiles[tiles->waiting[i]];

			tile->waiting = false;
			come_loose(tiles, tiles->waiting[i], tile->waiting_velocity);
		}
	}
	if (tiles->on_roof > 0)
	{
		follow_holders(tiles, model, fragments);
		thrown_through(tiles, projectiles, projectile_count, fragments);
	}
	if (tiles->updates < TILE_SETTLE_UPDATES)
	{
		tiles->updates++;
	}
	tiles->since_blast += seconds;
	follow_loose(tiles, fragments, seconds);
	tiles->host = NULL;
}

void roof_tiles_blasts(roof_tiles_t *tiles, const roof_tiles_settings_t *settings, const float blasts[][4], int blast_count, fragments_t *fragments)
{
	if (tiles == NULL || tiles->on_roof == 0)
	{
		return;
	}
	tiles->settings = settings;
	if (blast_count > 0)
	{
		tiles->since_blast = 0.0f;
	}
	for (int k = 0; k < blast_count; k++)
	{
		float size = powf(maxf(blasts[k][3], 0.0f), 1.0f / 3.0f);
		float blast_reach = settings->blast_reach * size;

		for (int i = 0; i < tiles->count; i++)
		{
			tile_t *tile = &tiles->tiles[i];
			b3Vec3 away = { tile->position[0] - blasts[k][0], tile->position[1] - blasts[k][1], tile->position[2] - blasts[k][2] };
			float distance = b3Length(away);
			float speed;
			// (a shingle's nailed: only nearer)
			float reach = tile->kind == WRECK_FILE_SHINGLES ? blast_reach * settings->shingle_blast_share : blast_reach;

			// (all of them in the near half of the reach, then fewer and fewer
			// out to its end)
			if (tile->state != TILE_ON_ROOF || distance > reach || random_unit(tiles) > 2.0f * (1.0f - distance / maxf(reach, 1e-4f)))
			{
				continue;
			}
			speed = minf(16.0f, 9.0f * size / maxf(distance, 0.7f));
			// (all but the farthest broken where they are, the shards thrown
			// off; the farthest knocked loose whole)
			if (distance < TILE_BLAST_BREAKS * reach)
			{
				shatter_on_roof(tiles, i, b3MulSV(speed / maxf(distance, 1e-4f), away), fragments);
			}
			else
			{
				come_loose(tiles, i, b3MulSV(speed / maxf(distance, 1e-4f), away));
			}
		}
	}
}

void roof_tiles_shock(roof_tiles_t *tiles, const roof_tiles_settings_t *settings, const float point[3], float speed)
{
	float reach;

	if (tiles == NULL || tiles->on_roof == 0 || speed <= settings->shingle_shock_speed)
	{
		return;
	}
	tiles->settings = settings;
	reach = settings->shingle_shock_reach * minf(speed / settings->shingle_shock_speed - 1.0f, 3.0f);
	for (int i = 0; i < tiles->count; i++)
	{
		tile_t *tile = &tiles->tiles[i];
		b3Vec3 away = { tile->position[0] - point[0], tile->position[1] - point[1], tile->position[2] - point[2] };
		float distance = b3Length(away);

		// (shingles only, those near it: all in the near half, fewer out
		// to the end)
		if (tile->kind != WRECK_FILE_SHINGLES || tile->state != TILE_ON_ROOF || distance > reach
			|| random_unit(tiles) > 2.0f * (1.0f - distance / maxf(reach, 1e-4f)))
		{
			continue;
		}
		come_loose(tiles, i, b3MulSV(minf(0.3f * speed, 4.0f) / maxf(distance, 0.1f), away));
	}
}

void roof_tile_picture_place(int row, int column, float texture_meters, float place[2])
{
	int period = ROOF_TILE_PICTURE_PERIOD;
	uint32_t hash = (uint32_t)(((row % period + period) % period) * period + (column % period + period) % period) + 1u;

	for (int k = 0; k < 2; k++)
	{
		// (an integer hash: its top 24 bits a share of the repeat)
		hash ^= hash >> 16;
		hash *= 0x7feb352du;
		hash ^= hash >> 15;
		hash *= 0x846ca68bu;
		hash ^= hash >> 16;
		place[k] = (float)(hash >> 8) / 16777216.0f * texture_meters;
	}
}

// A tile as drawn (the tile mesh's face, its y, the tile's own z; its
// round foot, its +z, down the tile)
static void tile_instance(const roof_tiles_settings_t *settings, const tile_t *tile, fragment_instance_t *instance)
{
	const b3Quat to_mesh = { { 0.70710678f, 0.0f, 0.0f }, 0.70710678f };
	b3Quat own = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	// (a ridge tile's mesh in its own frame; its pictures laid as its own
	// x and y: along it and across it, seen from above)
	b3Quat turn = tile->ridge ? own : b3MulQuat(own, to_mesh);
	// (where it was before the step just done, if it moved in it)
	bool moved = tile->moved_step == fragments_step();
	b3Quat own_before = { { tile->previous_rotation[0], tile->previous_rotation[1], tile->previous_rotation[2] }, tile->previous_rotation[3] };
	b3Quat turn_before = !moved ? turn : (tile->ridge ? own_before : b3MulQuat(own_before, to_mesh));

	memcpy(instance->previous_position, moved ? tile->previous_position : tile->position, sizeof(instance->previous_position));
	instance->previous_rotation[0] = turn_before.v.x;
	instance->previous_rotation[1] = turn_before.v.y;
	instance->previous_rotation[2] = turn_before.v.z;
	instance->previous_rotation[3] = turn_before.s;

	const roof_tile_size_t *size = size_of(tile->kind);

	instance->shape = tile->ridge ? FRAGMENT_SHAPE_RIDGE : size->shape;
	instance->pictures = tile->ridge ? FRAGMENT_PICTURES_TILES : size->pictures;
	instance->scale[0] = tile->ridge ? ROOF_RIDGE_HALF_LENGTH : size->half_width;
	instance->scale[1] = tile->ridge ? ROOF_RIDGE_RADIUS : size->half_thickness;
	instance->scale[2] = tile->ridge ? ROOF_RIDGE_RADIUS : size->half_length;
	instance->color = kind_color(settings, tile->kind);
	instance->placing[2] = 1.0f / roof_tile_texture_meters(settings, tile->kind);
	// (a shingle's pictures turned a quarter: the wood's grain, across
	// them, down its length)
	instance->placing[3] = tile->ridge ? -1.0f : (tile->kind == WRECK_FILE_SHINGLES ? 0.5f * PI_F : 0.0f);
	memcpy(instance->position, tile->position, sizeof(instance->position));
	instance->rotation[0] = turn.v.x;
	instance->rotation[1] = turn.v.y;
	instance->rotation[2] = turn.v.z;
	instance->rotation[3] = turn.s;
	instance->placing[0] = tile->picture_place[0];
	instance->placing[1] = tile->picture_place[1];
}

void roof_tiles_draw(const roof_tiles_t *tiles, const roof_tiles_settings_t *settings, fragment_draw_t draw, void *user)
{
	fragment_instance_t instance;

	if (tiles == NULL)
	{
		return;
	}
	for (int i = 0; i < tiles->count; i++)
	{
		if (tiles->tiles[i].state == TILE_GONE)
		{
			continue;
		}
		tile_instance(settings, &tiles->tiles[i], &instance);
		draw(user, &instance);
	}
}

void roof_tiles_draw_slopes(const roof_tiles_t *tiles, roof_tiles_slope_draw_t draw, void *user)
{
	if (tiles == NULL)
	{
		return;
	}
	for (int s = 0; s < tiles->slope_count; s++)
	{
		const slope_t *slope = &tiles->slopes[s];
		float (*reach)[2] = malloc(sizeof(float[2]) * (size_t)maxi(slope->rows, 1));
		bool any = false;

		if (reach == NULL)
		{
			continue;
		}
		for (int row = 0; row < slope->rows; row++)
		{
			reach[row][0] = 1e30f;
			reach[row][1] = -1e30f;
			for (int column = 0; column < slope->columns; column++)
			{
				int i = slope->first + row * slope->columns + column;
				float x = -slope->half_width + ((float)column + ((row % 2) != 0 ? 0.0f : 0.5f)) * size_of(slope->kind)->spacing;

				if (i >= tiles->count || tiles->tiles[i].state != TILE_ON_ROOF)
				{
					continue;
				}
				reach[row][0] = minf(reach[row][0], x - size_of(slope->kind)->half_width);
				reach[row][1] = maxf(reach[row][1], x + size_of(slope->kind)->half_width);
				any = true;
			}
		}
		if (any)
		{
			const float middle[3] = { slope->middle.x, slope->middle.y, slope->middle.z };
			const float rotation[4] = { slope->turn.v.x, slope->turn.v.y, slope->turn.v.z, slope->turn.s };

			draw(user, slope->kind, middle, rotation, slope->half_width, slope->half_height, slope->rows, slope->gauge, (const float (*)[2])reach);
		}
		free(reach);
	}
}

void roof_tiles_draw_rows(const roof_tiles_t *tiles, const roof_tiles_settings_t *settings, roof_tiles_run_draw_t draw, void *user)
{
	if (tiles == NULL)
	{
		return;
	}
	for (int s = 0; s < tiles->slope_count; s++)
	{
		const slope_t *slope = &tiles->slopes[s];

		for (int row = 0; row < slope->rows; row++)
		{
			int run_first = -1;

			for (int column = 0; column <= slope->columns; column++)
			{
				int i = slope->first + row * slope->columns + column;
				bool on_roof = column < slope->columns && i < tiles->count && tiles->tiles[i].state == TILE_ON_ROOF;

				if (on_roof && run_first < 0)
				{
					run_first = i;
				}
				else if (!on_roof && run_first >= 0)
				{
					fragment_instance_t first;
					fragment_instance_t last;

					tile_instance(settings, &tiles->tiles[run_first], &first);
					tile_instance(settings, &tiles->tiles[i - 1], &last);
					draw(user, &first, &last, i - run_first, row, run_first - slope->first - row * slope->columns);
					run_first = -1;
				}
			}
		}
	}
}
