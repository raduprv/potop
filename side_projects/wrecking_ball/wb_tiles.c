// wb_tiles.c - roof tiles, in the physics only when knocked loose (see
// wb_tiles.h)

#include "wb_tiles.h"

#include <SDL3/SDL.h>

#define TILE_HALF_WIDTH 0.09f           // a beaver tail tile: 18 by 38 cm, 1.4 thick
#define TILE_HALF_LENGTH 0.19f
#define TILE_HALF_THICKNESS 0.007f
#define TILE_SPACING 0.185f             // side by side in a row
#define TILE_GAUGE 0.15f                // a row over the one under it (each tile lies on two)
#define TILE_HOLD_METERS 0.4f           // what is farther than this straight behind a tile does not hold it
#define TILE_SUPPORTS 2                 // what it lies on, looked at near its top and near its foot
#define TILE_SUPPORT_REACH 0.13f        // (that far up and down it from its middle)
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
	float picture_place[2];            // where on the pictures it is cut from (meters)
	b3BodyId body;                     // loose: its body
	b3Vec3 waiting_velocity;           // knocked loose but waiting to be made a body (too many this step): thrown at this
	bool waiting;
	float loose_seconds;
	float resting_seconds;             // down on the ground and still this long (it goes after the world's tiles_linger_seconds)
	float last_speed;
	tile_state_t state;
} tile_t;

typedef struct
{
	int first;                         // its tiles: rows of columns, from first
	int rows;
	int columns;
	b3Vec3 middle;                     // as put up (where the tiles' grid is)
	b3Quat turn;
	float half_width;
	float half_height;
} slope_t;

struct wb_tiles_s
{
	tile_t *tiles;
	int count;
	slope_t slopes[WB_TILE_PANELS_MAX];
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
	float ball_places[WB_BALLS_MAX][3];
	bool ball_known[WB_BALLS_MAX];
};

static float random_unit(wb_tiles_t *tiles)
{
	tiles->random_state = tiles->random_state * 1664525u + 1013904223u;
	return (float)(tiles->random_state >> 8) / 16777216.0f;
}

static float random_between(wb_tiles_t *tiles, float low, float high)
{
	return low + (high - low) * random_unit(tiles);
}

static uint32_t scale_color(uint32_t color, float factor)
{
	uint32_t result = 0;

	for (int shift = 0; shift <= 16; shift += 8)
	{
		float channel = (float)((color >> shift) & 0xff) * factor;

		result |= (uint32_t)SDL_clamp(channel, 0.0f, 255.0f) << shift;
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
static bool ray_into_piece(const wreck_model_t *model, int piece_index, b3Vec3 from, b3Vec3 direction, float reach, float *distance)
{
	const wreck_piece_t *piece = &model->pieces[piece_index];
	b3Transform transform = wreck_model_piece_transform(model, piece_index);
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
		half[1] = SDL_max(piece->radius_start, piece->radius_end);
		half[2] = half[1];
	}
	for (int k = 0; k < 3; k++)
	{
		float near_side;
		float far_side;

		if (SDL_fabsf(way[k]) < 1e-6f)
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
		enter = SDL_max(enter, near_side);
		leave = SDL_min(leave, far_side);
	}
	if (enter > leave)
	{
		return false;
	}
	*distance = enter;
	return true;
}

// The piece straight behind a tile (from its back face), -1 if none
static int find_holder(const wreck_model_t *model, b3Vec3 middle, b3Vec3 out)
{
	b3Vec3 back = b3Sub(middle, b3MulSV(TILE_HALF_THICKNESS, out));
	b3Vec3 inward = b3MulSV(-1.0f, out);
	float nearest = TILE_HOLD_METERS;
	int found = -1;

	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		float distance;

		float sizes[3];
		float bound;
		b3Vec3 away;

		if (piece->group == WRECK_GONE || piece->crushed)
		{
			continue;
		}
		// (not near enough to be in the way at all: no ray)
		piece_sizes(piece, sizes);
		bound = SDL_sqrtf(sizes[0] * sizes[0] + sizes[1] * sizes[1] + sizes[2] * sizes[2]) + (piece->shape == WRECK_PIECE_LOG ? 1.5f * piece->radius : 0.0f)
			+ TILE_HOLD_METERS;
		away = b3Sub(wreck_model_piece_transform(model, p).p, back);
		if (b3Dot(away, away) > bound * bound)
		{
			continue;
		}
		if (ray_into_piece(model, p, back, inward, TILE_HOLD_METERS, &distance) && distance < nearest)
		{
			nearest = distance;
			found = p;
		}
	}
	return found;
}

// A tile given to what is straight behind it as it is now; false if nothing
static bool hold(tile_t *tile, const wreck_model_t *model)
{
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	b3Vec3 place = { tile->position[0], tile->position[1], tile->position[2] };
	b3Transform holder;
	b3Vec3 local;
	b3Quat local_turn;

	tile->holder = find_holder(model, place, b3RotateVector(turn, (b3Vec3){ 0.0f, 0.0f, 1.0f }));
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
static void find_supports(tile_t *tile, const wreck_model_t *model)
{
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	b3Vec3 middle = { tile->position[0], tile->position[1], tile->position[2] };
	b3Vec3 up = b3RotateVector(turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
	b3Vec3 out = b3RotateVector(turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });

	for (int k = 0; k < TILE_SUPPORTS; k++)
	{
		b3Vec3 probe = b3Add(middle, b3MulSV(k == 0 ? TILE_SUPPORT_REACH : -TILE_SUPPORT_REACH, up));
		b3Vec3 back = b3Sub(probe, b3MulSV(TILE_HALF_THICKNESS, out));
		int found = find_holder(model, probe, out);

		tile->supports[k] = found;
		if (found >= 0)
		{
			float distance = 0.0f;
			b3Vec3 hit;
			b3Vec3 local;

			ray_into_piece(model, found, back, b3MulSV(-1.0f, out), TILE_HOLD_METERS, &distance);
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

wb_tiles_t *wb_tiles_create(const wb_world_t *world, const wreck_model_t *model, const wreck_file_plaster_t *panels, int count)
{
	wb_tiles_t *tiles = SDL_calloc(1, sizeof(*tiles));
	// (a tile lies on the two under it: its foot that much out of the
	// slope more than its top, turned so; its middle out by about that)
	float tilt = SDL_atan2f(2.0f * TILE_HALF_THICKNESS, 2.0f * TILE_HALF_LENGTH);
	b3Quat tilted = { { -SDL_sinf(0.5f * tilt), 0.0f, 0.0f }, SDL_cosf(0.5f * tilt) };
	int total = 0;

	if (tiles == NULL)
	{
		return NULL;
	}
	count = SDL_min(count, WB_TILE_PANELS_MAX);
	for (int i = 0; i < count; i++)
	{
		int rows = SDL_max((int)SDL_floorf((2.0f * panels[i].half_size[1] - 2.0f * TILE_HALF_LENGTH) / TILE_GAUGE) + 1, 1);
		int columns = (int)SDL_ceilf(2.0f * panels[i].half_size[0] / TILE_SPACING) + 1;

		total += rows * columns;
	}
	tiles->tiles = SDL_calloc((size_t)SDL_max(total, 1), sizeof(tile_t));
	tiles->loose = SDL_calloc((size_t)SDL_max(total, 1), sizeof(int));
	tiles->waiting = SDL_calloc((size_t)SDL_max(total, 1), sizeof(int));
	if (tiles->tiles == NULL || tiles->loose == NULL || tiles->waiting == NULL)
	{
		wb_tiles_free(tiles);
		return NULL;
	}
	tiles->random_state = 0x2545f491u;
	tiles->since_blast = 1e9f;
	for (int i = 0; i < count; i++)
	{
		const wreck_file_plaster_t *panel = &panels[i];
		slope_t *slope = &tiles->slopes[tiles->slope_count++];
		b3Vec3 across;
		b3Vec3 up;
		b3Vec3 out;
		b3Quat tile_turn;

		slope->turn = (b3Quat){ { panel->rotation[0], panel->rotation[1], panel->rotation[2] }, panel->rotation[3] };
		slope->middle = (b3Vec3){ panel->position[0], panel->position[1], panel->position[2] };
		slope->half_width = panel->half_size[0];
		slope->half_height = panel->half_size[1];
		slope->rows = SDL_max((int)SDL_floorf((2.0f * slope->half_height - 2.0f * TILE_HALF_LENGTH) / TILE_GAUGE) + 1, 1);
		slope->columns = (int)SDL_ceilf(2.0f * slope->half_width / TILE_SPACING) + 1;
		slope->first = tiles->count;
		across = b3RotateVector(slope->turn, (b3Vec3){ 1.0f, 0.0f, 0.0f });
		up = b3RotateVector(slope->turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
		out = b3RotateVector(slope->turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });
		tile_turn = b3NormalizeQuat(b3MulQuat(slope->turn, tilted));
		for (int row = 0; row < slope->rows; row++)
		{
			for (int column = 0; column < slope->columns; column++)
			{
				tile_t *tile = &tiles->tiles[tiles->count++];
				float x = -slope->half_width + ((float)column + ((row % 2) != 0 ? 0.0f : 0.5f)) * TILE_SPACING;
				float y = -slope->half_height + TILE_HALF_LENGTH + (float)row * TILE_GAUGE;
				b3Vec3 place = b3Add(slope->middle, b3Add(b3Add(b3MulSV(x, across), b3MulSV(y, up)), b3MulSV(2.5f * TILE_HALF_THICKNESS + 0.002f, out)));

				tile->state = TILE_GONE;
				tile->body = b3_nullBodyId;
				// (none past the slope's sides)
				if (x < -slope->half_width - 0.25f * TILE_SPACING || x > slope->half_width + 0.25f * TILE_SPACING)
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
				SDL_memcpy(tile->rest_position, tile->position, sizeof(tile->rest_position));
				tile->picture_place[0] = random_between(tiles, 0.0f, world->tiles_texture_meters);
				tile->picture_place[1] = random_between(tiles, 0.0f, world->tiles_texture_meters);
				if (hold(tile, model))
				{
					tile->state = TILE_ON_ROOF;
					tiles->on_roof++;
					find_supports(tile, model);
				}
			}
		}
	}
	SDL_Log("Tiles: %d on the roof", tiles->on_roof);
	return tiles;
}

void wb_tiles_free(wb_tiles_t *tiles)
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
	SDL_free(tiles->tiles);
	SDL_free(tiles->loose);
	SDL_free(tiles->waiting);
	SDL_free(tiles);
}

// A tile off the roof into the physics, thrown at a speed
static void come_loose(wb_tiles_t *tiles, wb_world_t *world, int index, b3Vec3 velocity)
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
	tile->body = b3CreateBody(world->world, &body_definition);
	shape_definition.density = TILE_KILOGRAMS_A_CUBIC_METER;
	shape_definition.baseMaterial.friction = TILE_FRICTION;
	hull = b3MakeBoxHull(TILE_HALF_WIDTH, TILE_HALF_LENGTH, TILE_HALF_THICKNESS);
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
static void finish_loose(wb_tiles_t *tiles, const wb_world_t *world, int index, bool broken, wb_debris_t *debris, wb_particles_t *particles)
{
	tile_t *tile = &tiles->tiles[index];
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	// (the debris' thinnest side, its y, the tile's face's out: its own z)
	b3Quat lying = b3MulQuat(turn, (b3Quat){ { 0.70710678f, 0.0f, 0.0f }, 0.70710678f });
	b3Vec3 velocity = b3Body_IsValid(tile->body) ? b3Body_GetLinearVelocity(tile->body) : (b3Vec3){ 0.0f, 0.0f, 0.0f };
	float picture_meters = world->tiles_textured ? world->tiles_texture_meters : 0.0f;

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
			SDL_memmove(&tiles->loose[i], &tiles->loose[i + 1], sizeof(int) * (size_t)(tiles->loose_count - i - 1));
			tiles->loose_count--;
			break;
		}
	}
	if (debris == NULL)
	{
		return;
	}
	if (!broken)
	{
		const float rotation[4] = { lying.v.x, lying.v.y, lying.v.z, lying.s };
		const float half_extents[3] = { TILE_HALF_WIDTH, TILE_HALF_THICKNESS, TILE_HALF_LENGTH };
		// (at rest: left lying as it lies; still moving (too many loose):
		// thrown on as debris)
		if (b3Length(velocity) < 2.0f * TILE_REST_SPEED)
		{
			wb_debris_place(debris, world, tile->position, rotation, half_extents, world->tiles_shard_color, WB_MESH_TILE, WB_PICTURES_TILES,
				picture_meters);
		}
		else
		{
			const float thrown[3] = { velocity.x, velocity.y, velocity.z };

			wb_debris_throw(debris, tile->position, thrown, rotation, half_extents, world->tiles_shard_color, WB_MESH_TILE, WB_PICTURES_TILES,
				picture_meters);
		}
		return;
	}
	{
		int count = 2 + (int)(random_unit(tiles) * 2.999f);

		for (int i = 0; i < count; i++)
		{
			float spin = random_between(tiles, 0.0f, 2.0f * SDL_PI_F);
			b3Quat shard_turn = b3MulQuat(lying, (b3Quat){ { 0.0f, SDL_sinf(0.5f * spin), 0.0f }, SDL_cosf(0.5f * spin) });
			const float rotation[4] = { shard_turn.v.x, shard_turn.v.y, shard_turn.v.z, shard_turn.s };
			float size = random_between(tiles, 0.04f, 0.08f);
			const float half_extents[3] = { size, TILE_HALF_THICKNESS, size * random_between(tiles, 0.7f, 1.3f) };
			const float position[3] = { tile->position[0] + random_between(tiles, -0.08f, 0.08f), tile->position[1] + 0.02f,
				tile->position[2] + random_between(tiles, -0.08f, 0.08f) };
			const float thrown[3] = { 0.3f * velocity.x + random_between(tiles, -1.0f, 1.0f), random_between(tiles, 0.5f, 2.0f),
				0.3f * velocity.z + random_between(tiles, -1.0f, 1.0f) };

			wb_debris_throw(debris, position, thrown, rotation, half_extents, scale_color(world->tiles_shard_color, random_between(tiles, 0.85f, 1.1f)),
				(wb_mesh_t)(WB_MESH_SHARD_0 + (int)(random_unit(tiles) * 2.999f)), WB_PICTURES_TILES, picture_meters);
		}
		if (particles != NULL)
		{
			wb_particles_emit(particles, WB_PARTICLE_DUST, tile->position, 0.5f);
		}
	}
}

// The tiles of a slope round a point on it (in its plane: across, up from
// its middle) within a reach
static void knock_round(wb_tiles_t *tiles, wb_world_t *world, const slope_t *slope, float x, float y, float reach, b3Vec3 velocity)
{
	int row_from = (int)SDL_floorf((y - reach + slope->half_height - TILE_HALF_LENGTH) / TILE_GAUGE) - 1;
	int row_to = (int)SDL_ceilf((y + reach + slope->half_height + TILE_HALF_LENGTH) / TILE_GAUGE) + 1;

	row_from = SDL_max(row_from, 0);
	row_to = SDL_min(row_to, slope->rows - 1);
	for (int row = row_from; row <= row_to; row++)
	{
		float tile_y = -slope->half_height + TILE_HALF_LENGTH + (float)row * TILE_GAUGE;
		float shift = (row % 2) != 0 ? 0.0f : 0.5f;
		int column_from = SDL_max((int)SDL_floorf((x - reach + slope->half_width) / TILE_SPACING - shift) - 1, 0);
		int column_to = SDL_min((int)SDL_ceilf((x + reach + slope->half_width) / TILE_SPACING - shift) + 1, slope->columns - 1);

		if (SDL_fabsf(tile_y - y) > reach + TILE_HALF_LENGTH)
		{
			continue;
		}
		for (int column = column_from; column <= column_to; column++)
		{
			float tile_x = -slope->half_width + ((float)column + shift) * TILE_SPACING;

			if (SDL_fabsf(tile_x - x) <= reach + TILE_HALF_WIDTH)
			{
				come_loose(tiles, world, slope->first + row * slope->columns + column, velocity);
			}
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
static void shatter_on_roof(wb_tiles_t *tiles, wb_world_t *world, int index, b3Vec3 velocity, wb_debris_t *debris)
{
	tile_t *tile = &tiles->tiles[index];
	b3Quat turn = { { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] };
	b3Quat lying = b3MulQuat(turn, (b3Quat){ { 0.70710678f, 0.0f, 0.0f }, 0.70710678f });
	float picture_meters = world->tiles_textured ? world->tiles_texture_meters : 0.0f;
	int count = 2 + (int)(random_unit(tiles) * 1.999f);

	if (tile->state != TILE_ON_ROOF)
	{
		return;
	}
	tile->state = TILE_GONE;
	tiles->on_roof--;
	for (int i = 0; debris != NULL && i < count; i++)
	{
		float spin = random_between(tiles, 0.0f, 2.0f * SDL_PI_F);
		b3Quat shard_turn = b3MulQuat(lying, (b3Quat){ { 0.0f, SDL_sinf(0.5f * spin), 0.0f }, SDL_cosf(0.5f * spin) });
		const float rotation[4] = { shard_turn.v.x, shard_turn.v.y, shard_turn.v.z, shard_turn.s };
		float size = random_between(tiles, 0.05f, 0.09f);
		const float half_extents[3] = { size, TILE_HALF_THICKNESS, size * random_between(tiles, 0.7f, 1.3f) };
		const float thrown[3] = { velocity.x * random_between(tiles, 0.7f, 1.2f) + random_between(tiles, -1.0f, 1.0f),
			velocity.y * random_between(tiles, 0.7f, 1.2f) + random_between(tiles, 0.0f, 1.5f),
			velocity.z * random_between(tiles, 0.7f, 1.2f) + random_between(tiles, -1.0f, 1.0f) };

		wb_debris_throw(debris, tile->position, thrown, rotation, half_extents, scale_color(world->tiles_shard_color, random_between(tiles, 0.85f, 1.1f)),
			(wb_mesh_t)(WB_MESH_SHARD_0 + (int)(random_unit(tiles) * 2.999f)), WB_PICTURES_TILES, picture_meters);
	}
}

// A tile knocked off the roof by what holds it: loose; soon after a blast
// (its roof coming apart round it), mostly broken where it is instead
static void knocked_off(wb_tiles_t *tiles, wb_world_t *world, int index, b3Vec3 velocity, wb_debris_t *debris)
{
	if (tiles->since_blast < TILE_AFTERMATH_SECONDS && random_unit(tiles) < TILE_AFTERMATH_BREAKS)
	{
		shatter_on_roof(tiles, world, index, velocity, debris);
		return;
	}
	come_loose(tiles, world, index, velocity);
}

// The tiles on the roof moved with what holds them; those whose holder
// went, moved off or burns come loose
static void follow_holders(wb_tiles_t *tiles, wb_world_t *world, const wreck_model_t *model, wb_debris_t *debris)
{
	const b3Vec3 still = { 0.0f, 0.0f, 0.0f };
	float moved_most = world->tiles_moved_meters;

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
			knocked_off(tiles, world, i, still, debris);
			continue;
		}
		piece = &model->pieces[tile->holder];
		if (piece->group == WRECK_GONE || piece->crushed || wb_world_piece_fallen(model, tile->holder))
		{
			knocked_off(tiles, world, i, still, debris);
			continue;
		}
		piece_sizes(piece, sizes);
		// (its holder cut: settling, held by the part behind it if one is;
		// after, it comes loose)
		if ((sizes[0] != tile->holder_sizes[0] || sizes[1] != tile->holder_sizes[1] || sizes[2] != tile->holder_sizes[2])
			&& (tiles->updates >= TILE_SETTLE_UPDATES || !hold(tile, model)))
		{
			knocked_off(tiles, world, i, still, debris);
			continue;
		}
		holder = wreck_model_piece_transform(model, tile->holder);
		place = b3TransformPoint(holder, (b3Vec3){ tile->local_position[0], tile->local_position[1], tile->local_position[2] });
		turn = b3MulQuat(holder.q, (b3Quat){ { tile->local_rotation[0], tile->local_rotation[1], tile->local_rotation[2] }, tile->local_rotation[3] });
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

			if (b3Dot(moved, moved) > moved_most * moved_most)
			{
				knocked_off(tiles, world, i, b3Body_GetLinearVelocity(model->groups[piece->group].body), debris);
				continue;
			}
		}
		else if (tiles->updates == TILE_SETTLE_UPDATES - 1)
		{
			SDL_memcpy(tile->rest_position, tile->position, sizeof(tile->rest_position));
			supports_settled(tile, model);
		}
		// (what it lies on slid from under it, or went)
		if (supports_moved(tile, model, moved_most, tiles->updates < TILE_SETTLE_UPDATES))
		{
			knocked_off(tiles, world, i, still, debris);
			continue;
		}
		if (model->any_fire && burning_behind(model, tile))
		{
			knocked_off(tiles, world, i, still, debris);
		}
	}
}

// Balls through the slopes since the last update: the tiles round where
// each went through, knocked off with it
static void balls_through(wb_tiles_t *tiles, wb_world_t *world)
{
	for (int b = 0; b < WB_BALLS_MAX; b++)
	{
		const wb_ball_t *ball = &world->balls[b];
		b3Vec3 now;
		b3Vec3 before;

		if (!ball->used || !b3Body_IsValid(ball->body))
		{
			tiles->ball_known[b] = false;
			continue;
		}
		now = b3Body_GetPosition(ball->body);
		before = (b3Vec3){ tiles->ball_places[b][0], tiles->ball_places[b][1], tiles->ball_places[b][2] };
		tiles->ball_places[b][0] = now.x;
		tiles->ball_places[b][1] = now.y;
		tiles->ball_places[b][2] = now.z;
		if (!tiles->ball_known[b])
		{
			tiles->ball_known[b] = true;
			continue;
		}
		for (int s = 0; s < tiles->slope_count; s++)
		{
			const slope_t *slope = &tiles->slopes[s];
			b3Vec3 from = b3InvRotateVector(slope->turn, b3Sub(before, slope->middle));
			b3Vec3 to = b3InvRotateVector(slope->turn, b3Sub(now, slope->middle));
			float reach = ball->radius * world->tiles_hole_scale;
			float t;
			b3Vec3 through;

			// (through its plane, or touching it)
			if ((from.z > ball->radius && to.z > ball->radius) || (from.z < -ball->radius && to.z < -ball->radius))
			{
				continue;
			}
			t = SDL_fabsf(from.z - to.z) > 1e-6f ? SDL_clamp(from.z / (from.z - to.z), 0.0f, 1.0f) : 1.0f;
			through = b3Add(from, b3MulSV(t, b3Sub(to, from)));
			if (SDL_fabsf(through.x) > slope->half_width + reach || SDL_fabsf(through.y) > slope->half_height + reach)
			{
				continue;
			}
			knock_round(tiles, world, slope, through.x, through.y, reach, b3MulSV(0.4f, b3Body_GetLinearVelocity(ball->body)));
		}
	}
}

// Whether a loose tile is down on the ground (out of the physics only then:
// on a roof or a beam it stays a body, to slide or fall off with them)
static bool on_ground(const wb_world_t *world, const tile_t *tile)
{
	return tile->position[1] - wb_world_terrain_height(world, tile->position[0], tile->position[2]) < TILE_ON_GROUND_METERS;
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
static void follow_loose(wb_tiles_t *tiles, wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles, float seconds)
{
	// (0 or less: no limit)
	int most = world->tiles_loose_most > 0 ? world->tiles_loose_most : tiles->count + 1;

	for (int i = 0; i < tiles->loose_count && tiles->loose_count > most; i++)
	{
		if (on_ground(world, &tiles->tiles[tiles->loose[i]]) && at_rest(&tiles->tiles[tiles->loose[i]]))
		{
			finish_loose(tiles, world, tiles->loose[i], false, NULL, NULL);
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
		tile->position[0] = transform.p.x;
		tile->position[1] = transform.p.y;
		tile->position[2] = transform.p.z;
		tile->rotation[0] = transform.q.v.x;
		tile->rotation[1] = transform.q.v.y;
		tile->rotation[2] = transform.q.v.z;
		tile->rotation[3] = transform.q.s;
		tile->loose_seconds += seconds;
		down = on_ground(world, tile);
		// (stopped short: it hit something hard)
		if (tile->last_speed - speed > world->tiles_shatter_speed)
		{
			finish_loose(tiles, world, index, true, debris, particles);
			i--;
			continue;
		}
		tile->last_speed = speed;
		// (down and still a while: out of the physics and the world both)
		tile->resting_seconds = down && at_rest(tile) ? tile->resting_seconds + seconds : 0.0f;
		if (tile->resting_seconds > world->tiles_linger_seconds)
		{
			finish_loose(tiles, world, index, false, NULL, NULL);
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

				if (SDL_fabsf(local.z) < 0.06f && SDL_fabsf(local.x) < slope->half_width && SDL_fabsf(local.y) < slope->half_height
					&& random_unit(tiles) < TILE_KNOCK_CHANCE)
				{
					knock_round(tiles, world, slope, local.x, local.y, 0.0f, b3MulSV(0.5f, velocity));
				}
			}
		}
	}
}

void wb_tiles_update(wb_world_t *world, wb_debris_t *debris, wb_particles_t *particles, float seconds)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];
		wb_tiles_t *tiles = building->tiles;

		if (!building->used || tiles == NULL)
		{
			continue;
		}
		// (those waiting their turn to be made bodies first)
		tiles->made_this_step = 0;
		{
			int waiting_count = tiles->waiting_count;

			tiles->waiting_count = 0;
			for (int i = 0; i < waiting_count; i++)
			{
				tile_t *tile = &tiles->tiles[tiles->waiting[i]];

				tile->waiting = false;
				come_loose(tiles, world, tiles->waiting[i], tile->waiting_velocity);
			}
		}
		if (tiles->on_roof > 0)
		{
			follow_holders(tiles, world, building->model, debris);
			balls_through(tiles, world);
		}
		if (tiles->updates < TILE_SETTLE_UPDATES)
		{
			tiles->updates++;
		}
		tiles->since_blast += seconds;
		follow_loose(tiles, world, debris, particles, seconds);
	}
}


void wb_tiles_blasts(wb_world_t *world, const float blasts[][4], int blast_count, wb_debris_t *debris)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];
		wb_tiles_t *tiles = building->tiles;

		if (!building->used || tiles == NULL || tiles->on_roof == 0)
		{
			continue;
		}
		if (blast_count > 0)
		{
			tiles->since_blast = 0.0f;
		}
		for (int k = 0; k < blast_count; k++)
		{
			float size = SDL_powf(SDL_max(blasts[k][3], 0.0f), 1.0f / 3.0f);
			float reach = world->tiles_blast_reach * size;

			for (int i = 0; i < tiles->count; i++)
			{
				tile_t *tile = &tiles->tiles[i];
				b3Vec3 away = { tile->position[0] - blasts[k][0], tile->position[1] - blasts[k][1], tile->position[2] - blasts[k][2] };
				float distance = b3Length(away);
				float speed;

				// (all of them in the near half of the reach, then fewer and
				// fewer out to its end)
				if (tile->state != TILE_ON_ROOF || distance > reach || random_unit(tiles) > 2.0f * (1.0f - distance / SDL_max(reach, 1e-4f)))
				{
					continue;
				}
				speed = SDL_min(16.0f, 9.0f * size / SDL_max(distance, 0.7f));
				// (all but the farthest broken where they are, the shards thrown
				// off; the farthest knocked loose whole)
				if (distance < TILE_BLAST_BREAKS * reach)
				{
					shatter_on_roof(tiles, world, i, b3MulSV(speed / SDL_max(distance, 1e-4f), away), debris);
				}
				else
				{
					come_loose(tiles, world, i, b3MulSV(speed / SDL_max(distance, 1e-4f), away));
				}
			}
		}
	}
}

void wb_tiles_draw(const wb_world_t *world, wb_render_t *render)
{
	const float scale[3] = { TILE_HALF_WIDTH, TILE_HALF_THICKNESS, TILE_HALF_LENGTH };
	// (the tile mesh's face, its y, the tile's own z; its round foot, its
	// +z, down the tile)
	const b3Quat to_mesh = { { 0.70710678f, 0.0f, 0.0f }, 0.70710678f };

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];
		const wb_tiles_t *tiles = building->tiles;

		if (!building->used || tiles == NULL)
		{
			continue;
		}
		for (int i = 0; i < tiles->count; i++)
		{
			const tile_t *tile = &tiles->tiles[i];
			b3Quat turn;
			float rotation[4];
			float placing[4];

			if (tile->state == TILE_GONE)
			{
				continue;
			}
			turn = b3MulQuat((b3Quat){ { tile->rotation[0], tile->rotation[1], tile->rotation[2] }, tile->rotation[3] }, to_mesh);
			rotation[0] = turn.v.x;
			rotation[1] = turn.v.y;
			rotation[2] = turn.v.z;
			rotation[3] = turn.s;
			if (world->tiles_textured)
			{
				placing[0] = tile->picture_place[0];
				placing[1] = tile->picture_place[1];
				placing[2] = 1.0f / world->tiles_texture_meters;
				placing[3] = 0.0f;
				wb_render_add_textured(render, WB_TEXTURED_TILE, tile->position, rotation, scale, placing);
			}
			else
			{
				wb_render_add(render, WB_MESH_TILE, tile->position, rotation, scale, world->tiles_shard_color);
			}
		}
	}
}
