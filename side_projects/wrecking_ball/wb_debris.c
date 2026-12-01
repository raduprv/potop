// Debris: see wb_debris.h

#include "wb_debris.h"

#include <SDL3/SDL.h>

#include "wb_math.h"

#define GRAVITY 9.81f
#define RAYS_PER_FRAME 3000            // floors of new shards looked up a frame at most (the rest the next)
#define RECHECKS_PER_FRAME 256         // lying shards looked at again a frame
#define STEEPEST_LYING 0.82f            // what is under a shard steeper than this (its normal's up, about 35 degrees) it slides off
#define SLIDE_SPEED 1.5f                // sliding off a slope at least this fast (meters a second)
#define SINK_SECONDS 1.5f               // the last of a shard's time lying: sinking out of sight
#define BOUNCE_SPEED 1.5f              // coming down faster than this (meters a second) it bounces
#define SHARDS_PER_PIECE_MAX 24

typedef enum
{
	SHARD_GLASS,
	SHARD_WOOD,
	SHARD_BRICK,
	SHARD_ASH
} shard_kind_t;

static float random_unit(wb_debris_t *debris)
{
	uint32_t value = debris->random_state;

	// (xorshift)
	if (value == 0)
	{
		value = 0x2545f491u;
	}
	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	debris->random_state = value;
	return (float)(value & 0xffffff) / (float)0xffffff;
}

static float random_between(wb_debris_t *debris, float low, float high)
{
	return low + (high - low) * random_unit(debris);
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

static void quaternion_multiply(const float a[4], const float b[4], float out[4])
{
	float result[4];

	result[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
	result[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
	result[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
	result[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	SDL_memcpy(out, result, sizeof(result));
}

static void quaternion_normalize(float rotation[4])
{
	float length = SDL_sqrtf(rotation[0] * rotation[0] + rotation[1] * rotation[1] + rotation[2] * rotation[2] + rotation[3] * rotation[3]);

	if (length < 1e-6f)
	{
		rotation[0] = rotation[1] = rotation[2] = 0.0f;
		rotation[3] = 1.0f;
		return;
	}
	for (int k = 0; k < 4; k++)
	{
		rotation[k] /= length;
	}
}

// A turn about the vertical
static void yaw_rotation(float yaw, float rotation[4])
{
	rotation[0] = 0.0f;
	rotation[1] = SDL_sinf(0.5f * yaw);
	rotation[2] = 0.0f;
	rotation[3] = SDL_cosf(0.5f * yaw);
}

// Any way round, all alike likely
static void random_rotation(wb_debris_t *debris, float rotation[4])
{
	float u = random_unit(debris);
	float v = random_between(debris, 0.0f, 2.0f * SDL_PI_F);
	float w = random_between(debris, 0.0f, 2.0f * SDL_PI_F);

	rotation[0] = SDL_sqrtf(1.0f - u) * SDL_sinf(v);
	rotation[1] = SDL_sqrtf(1.0f - u) * SDL_cosf(v);
	rotation[2] = SDL_sqrtf(u) * SDL_sinf(w);
	rotation[3] = SDL_sqrtf(u) * SDL_cosf(w);
}

void wb_debris_clear(wb_debris_t *debris)
{
	debris->count = 0;
	debris->oldest = 0;
	debris->next_checked = 0;
	SDL_memset(debris->gone, 0, sizeof(debris->gone));
	SDL_memset(debris->piece_counts, 0, sizeof(debris->piece_counts));
}

// A new shard's place in the list (the oldest written over once full)
static wb_shard_t *new_shard(wb_debris_t *debris)
{
	wb_shard_t *shard;

	if (debris->count < WB_DEBRIS_MAX)
	{
		shard = &debris->shards[debris->count++];
	}
	else
	{
		shard = &debris->shards[debris->oldest];
		debris->oldest = (debris->oldest + 1) % WB_DEBRIS_MAX;
	}
	SDL_zerop(shard);
	shard->pictures = -1;
	shard->life_share = random_between(debris, 0.3f, 1.7f);
	return shard;
}

// A shattered piece's shards: how many and how big by what it was made of
// and how big it was, scattered through where it was, flying with it and
// away from the blasts near
static void shatter(wb_debris_t *debris, const wreck_model_t *model, int piece_index, const float last_place[7], const float blasts[][4],
	int blast_count, wb_particles_t *particles)
{
	static const uint32_t kind_colors[4] = { 0xb8d8e6, 0xa87a4c, 0xa04a35, 0x2c2a28 };
	const wreck_piece_t *piece = &model->pieces[piece_index];
	const float *piece_rotation = &last_place[3];
	float half[3];
	float carried[3] = { 0.0f, 0.0f, 0.0f };
	float volume;
	float thinnest;
	float longest;
	shard_kind_t kind;
	int count;
	bool burnt = false;

	if (piece->shape == WRECK_PIECE_LOG)
	{
		half[0] = piece->half_length;
		half[1] = piece->radius_start * 0.7f;
		half[2] = piece->radius_start * 0.7f;
	}
	else
	{
		half[0] = piece->half_extents.x;
		half[1] = piece->half_extents.y;
		half[2] = piece->half_extents.z;
	}
	volume = 8.0f * half[0] * half[1] * half[2];
	thinnest = 2.0f * SDL_min(half[0], SDL_min(half[1], half[2]));
	longest = 2.0f * SDL_max(half[0], SDL_max(half[1], half[2]));
	for (int slice = 0; slice < piece->fire_slice_count; slice++)
	{
		burnt = burnt || piece->burnt[slice] > 0.0f;
	}
	if (burnt)
	{
		kind = SHARD_ASH;
		count = 4;
	}
	else if (piece->material == WRECK_MATERIAL_GLASS)
	{
		kind = SHARD_GLASS;
		count = (int)SDL_clamp(volume / SDL_max(thinnest, 0.004f) / 0.04f, 4.0f, (float)SHARDS_PER_PIECE_MAX);
	}
	else if (piece->material == WRECK_MATERIAL_BRICK)
	{
		kind = SHARD_BRICK;
		count = (int)SDL_clamp(volume / 0.002f, 3.0f, 16.0f);
	}
	else
	{
		kind = SHARD_WOOD;
		count = (int)SDL_clamp(volume / 0.0015f, 3.0f, 16.0f);
	}
	// (what it moved with when it went)
	if (piece->group != WRECK_GONE && model->groups[piece->group].used && b3Body_IsValid(model->groups[piece->group].body))
	{
		b3Vec3 velocity = b3Body_GetLinearVelocity(model->groups[piece->group].body);

		carried[0] = velocity.x;
		carried[1] = velocity.y;
		carried[2] = velocity.z;
	}
	for (int i = 0; i < count; i++)
	{
		wb_shard_t *shard = new_shard(debris);
		float local[3];
		float offset[3];
		float spread = kind == SHARD_GLASS ? 2.5f : 1.5f;

		for (int k = 0; k < 3; k++)
		{
			local[k] = random_between(debris, -half[k], half[k]);
		}
		wb_quaternion_rotate(piece_rotation, local, offset);
		shard->position[0] = last_place[0] + offset[0];
		shard->position[1] = last_place[1] + offset[1];
		shard->position[2] = last_place[2] + offset[2];
		switch (kind)
		{
		case SHARD_GLASS:
		{
			float area = volume / SDL_max(thinnest, 0.004f);
			float side = SDL_clamp(SDL_sqrtf(area / (float)count), 0.06f, 0.35f);

			shard->half_extents[0] = 0.5f * side * random_between(debris, 0.5f, 1.2f);
			shard->half_extents[1] = 0.5f * SDL_max(thinnest, 0.004f);
			shard->half_extents[2] = 0.5f * side * random_between(debris, 0.4f, 1.0f);
			break;
		}
		case SHARD_WOOD:
		{
			float width = SDL_clamp(thinnest * 0.5f, 0.025f, 0.12f) * random_between(debris, 0.6f, 1.2f);

			shard->half_extents[0] = 0.5f * SDL_clamp(longest * 0.3f, 0.15f, 0.7f) * random_between(debris, 0.6f, 1.2f);
			shard->half_extents[1] = 0.25f * width;
			shard->half_extents[2] = 0.5f * width;
			break;
		}
		case SHARD_BRICK:
		{
			float side = SDL_clamp(SDL_powf(volume / (float)count, 1.0f / 3.0f), 0.05f, 0.22f);

			shard->half_extents[0] = 0.5f * side * random_between(debris, 0.7f, 1.2f);
			shard->half_extents[2] = 0.5f * side * random_between(debris, 0.7f, 1.2f);
			shard->half_extents[1] = 0.5f * side * random_between(debris, 0.4f, 0.7f);
			break;
		}
		default:
			shard->half_extents[0] = random_between(debris, 0.015f, 0.03f);
			shard->half_extents[1] = random_between(debris, 0.004f, 0.008f);
			shard->half_extents[2] = random_between(debris, 0.015f, 0.03f);
			break;
		}
		shard->color = scale_color(kind_colors[kind], random_between(debris, 0.8f, 1.15f));
		for (int k = 0; k < 3; k++)
		{
			shard->velocity[k] = carried[k] + spread * random_between(debris, -1.0f, 1.0f);
			shard->spin[k] = random_between(debris, -8.0f, 8.0f);
		}
		shard->velocity[1] += random_between(debris, 0.0f, 1.0f);
		// Thrown off by the blasts near (harder the nearer and the bigger)
		for (int b = 0; b < blast_count; b++)
		{
			float away[3] = { shard->position[0] - blasts[b][0], shard->position[1] - blasts[b][1], shard->position[2] - blasts[b][2] };
			float distance = wb_vector_length(away);
			float size = SDL_powf(SDL_max(blasts[b][3], 0.0f), 1.0f / 3.0f);
			float speed;

			if (distance > 25.0f * size || distance < 1e-4f)
			{
				continue;
			}
			speed = SDL_min(14.0f, 8.0f * size / SDL_max(distance, 0.7f)) * random_between(debris, 0.6f, 1.2f);
			for (int k = 0; k < 3; k++)
			{
				shard->velocity[k] += away[k] / distance * speed;
			}
		}
		random_rotation(debris, shard->rotation);
		shard->yaw = random_between(debris, 0.0f, 2.0f * SDL_PI_F);
	}
	// A puff of dust where brick or wood broke up
	if (particles != NULL && (kind == SHARD_BRICK || kind == SHARD_WOOD))
	{
		const float *place = last_place;
		int puffs = kind == SHARD_BRICK ? 3 : 1;

		for (int i = 0; i < puffs; i++)
		{
			wb_particles_emit(particles, WB_PARTICLE_DUST, place, SDL_clamp(longest, 0.3f, 1.5f));
		}
	}
}

// Which pictures a shard is drawn with, and where on them
static void set_pictures(wb_debris_t *debris, wb_shard_t *shard, int pictures, float picture_meters)
{
	shard->pictures = picture_meters > 0.0f ? pictures : -1;
	shard->picture_place[0] = random_between(debris, 0.0f, picture_meters);
	shard->picture_place[1] = random_between(debris, 0.0f, picture_meters);
	shard->picture_place[2] = picture_meters > 0.0f ? 1.0f / picture_meters : 0.0f;
}

void wb_debris_throw(wb_debris_t *debris, const float position[3], const float velocity[3], const float rotation[4], const float half_extents[3],
	uint32_t color, wb_mesh_t mesh, int pictures, float picture_meters)
{
	wb_shard_t *shard = new_shard(debris);

	SDL_memcpy(shard->position, position, sizeof(shard->position));
	SDL_memcpy(shard->velocity, velocity, sizeof(shard->velocity));
	SDL_memcpy(shard->rotation, rotation, sizeof(shard->rotation));
	SDL_memcpy(shard->half_extents, half_extents, sizeof(shard->half_extents));
	for (int k = 0; k < 3; k++)
	{
		shard->spin[k] = random_between(debris, -4.0f, 4.0f);
	}
	shard->yaw = random_between(debris, 0.0f, 2.0f * SDL_PI_F);
	shard->color = color;
	shard->mesh = mesh;
	set_pictures(debris, shard, pictures, picture_meters);
}

void wb_debris_watch(wb_debris_t *debris, const wb_world_t *world, const float blasts[][4], int blast_count, wb_particles_t *particles)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];
		int piece_count = building->used ? building->model->piece_count : 0;

		int seen_count = debris->piece_counts[b];

		// (a building gone or taken up again: what it had is forgotten)
		if (piece_count < seen_count)
		{
			SDL_memset(&debris->gone[b][piece_count], 0, sizeof(bool) * (size_t)(seen_count - piece_count));
		}
		debris->piece_counts[b] = piece_count;
		for (int p = 0; p < piece_count; p++)
		{
			const wreck_piece_t *piece = &building->model->pieces[p];
			bool gone = piece->crushed || piece->group == WRECK_GONE;
			float *last_place = debris->last_places[b][p];

			// (where it is, while it is in the world)
			if (piece->group != WRECK_GONE)
			{
				b3Transform transform = wreck_model_piece_transform(building->model, p);

				last_place[0] = transform.p.x;
				last_place[1] = transform.p.y;
				last_place[2] = transform.p.z;
				last_place[3] = transform.q.v.x;
				last_place[4] = transform.q.v.y;
				last_place[5] = transform.q.v.z;
				last_place[6] = transform.q.s;
			}
			else if (p >= seen_count)
			{
				// (cut off and gone before it was ever seen: nowhere known
				// to put its shards)
				debris->gone[b][p] = true;
				continue;
			}
			if (gone && !debris->gone[b][p] && piece->crushed)
			{
				shatter(debris, building->model, p, last_place, blasts, blast_count, particles);
			}
			debris->gone[b][p] = gone;
		}
	}
}

// The top of what is under a point (the ground if nothing), and which way
// it faces
static float floor_under(const wb_world_t *world, const float position[3], float normal[3])
{
	const float down[3] = { 0.0f, -1.0f, 0.0f };
	float hit[3];
	float ground = wb_world_terrain_height(world, position[0], position[2]);

	normal[0] = 0.0f;
	normal[1] = 1.0f;
	normal[2] = 0.0f;
	if (wb_world_cast_ray_normal(world, position, down, SDL_max(position[1] - ground, 0.0f) + 0.5f, hit, normal) && hit[1] > ground)
	{
		return hit[1];
	}
	normal[0] = 0.0f;
	normal[1] = 1.0f;
	normal[2] = 0.0f;
	return ground;
}

static void lay_down(wb_shard_t *shard)
{
	shard->lying = true;
	SDL_zeroa(shard->velocity);
	SDL_zeroa(shard->spin);
	yaw_rotation(shard->yaw, shard->rotation);
	shard->position[1] = shard->floor_height + shard->half_extents[1];
}

void wb_debris_place(wb_debris_t *debris, const wb_world_t *world, const float position[3], const float rotation[4], const float half_extents[3],
	uint32_t color, wb_mesh_t mesh, int pictures, float picture_meters)
{
	wb_shard_t *shard = new_shard(debris);
	float above[3] = { position[0], position[1] + 0.05f, position[2] };

	SDL_memcpy(shard->position, position, sizeof(shard->position));
	SDL_zeroa(shard->velocity);
	SDL_zeroa(shard->spin);
	SDL_memcpy(shard->rotation, rotation, sizeof(shard->rotation));
	SDL_memcpy(shard->half_extents, half_extents, sizeof(shard->half_extents));
	shard->yaw = 0.0f;
	shard->color = color;
	shard->mesh = mesh;
	set_pictures(debris, shard, pictures, picture_meters);
	// (what it rests on, as the lying ones are looked at again)
	shard->floor_height = floor_under(world, above, shard->floor_normal);
	shard->floor_known = true;
	shard->lying = true;
}

void wb_debris_update(wb_debris_t *debris, const wb_world_t *world, float seconds)
{
	int rays = 0;
	bool any_gone = false;

	if (seconds <= 0.0f)
	{
		return;
	}
	for (int i = 0; i < debris->count; i++)
	{
		wb_shard_t *shard = &debris->shards[i];
		float turn[4];
		float bottom;

		// Lying: for a while, then sinking out of sight, then gone
		if (shard->lying)
		{
			float life = world->debris_seconds * shard->life_share;

			shard->lying_seconds += seconds;
			if (world->debris_seconds > 0.0f && shard->lying_seconds > life - SINK_SECONDS)
			{
				shard->position[1] -= (2.0f * shard->half_extents[1] + 0.02f) / SINK_SECONDS * seconds;
				any_gone = any_gone || shard->lying_seconds > life;
			}
			continue;
		}
		if (!shard->floor_known)
		{
			if (rays < RAYS_PER_FRAME)
			{
				shard->floor_height = floor_under(world, shard->position, shard->floor_normal);
				shard->floor_known = true;
				rays++;
			}
			else
			{
				shard->floor_height = wb_world_terrain_height(world, shard->position[0], shard->position[2]);
				shard->floor_normal[0] = 0.0f;
				shard->floor_normal[1] = 1.0f;
				shard->floor_normal[2] = 0.0f;
			}
		}
		shard->velocity[1] -= GRAVITY * seconds;
		for (int k = 0; k < 3; k++)
		{
			// (a little held back by the air)
			shard->velocity[k] *= 1.0f - 0.3f * seconds;
			shard->position[k] += shard->velocity[k] * seconds;
		}
		turn[0] = 0.5f * shard->spin[0] * seconds;
		turn[1] = 0.5f * shard->spin[1] * seconds;
		turn[2] = 0.5f * shard->spin[2] * seconds;
		turn[3] = 0.0f;
		quaternion_multiply(turn, shard->rotation, turn);
		for (int k = 0; k < 4; k++)
		{
			shard->rotation[k] += turn[k];
		}
		quaternion_normalize(shard->rotation);
		bottom = shard->position[1] - shard->half_extents[1];
		if (bottom <= shard->floor_height && shard->floor_known && shard->floor_normal[1] < STEEPEST_LYING)
		{
			// (come down on a slope too steep to lie on, a roof's: off down
			// it, sliding, to come down again a little lower)
			float downhill[3] = { shard->floor_normal[0], 0.0f, shard->floor_normal[2] };
			float length = SDL_sqrtf(downhill[0] * downhill[0] + downhill[2] * downhill[2]);
			float speed = SDL_max(SDL_sqrtf(shard->velocity[0] * shard->velocity[0] + shard->velocity[2] * shard->velocity[2]), SLIDE_SPEED);

			shard->position[1] = shard->floor_height + shard->half_extents[1];
			if (length > 1e-4f)
			{
				shard->velocity[0] = downhill[0] / length * speed;
				shard->velocity[2] = downhill[2] / length * speed;
			}
			shard->velocity[1] = -speed * length / SDL_max(shard->floor_normal[1], 0.1f) * 0.5f;
			for (int k = 0; k < 3; k++)
			{
				shard->spin[k] *= 0.8f;
			}
			shard->floor_known = false;
		}
		else if (bottom <= shard->floor_height)
		{
			if (shard->velocity[1] < -BOUNCE_SPEED)
			{
				shard->position[1] = shard->floor_height + shard->half_extents[1];
				shard->velocity[1] *= -0.3f;
				shard->velocity[0] *= 0.5f;
				shard->velocity[2] *= 0.5f;
				for (int k = 0; k < 3; k++)
				{
					shard->spin[k] *= 0.5f;
				}
				// (it may have bounced over the edge of what it hit)
				shard->floor_known = false;
			}
			else
			{
				lay_down(shard);
			}
		}
	}
	// The lying ones, a few a frame: still something under them?
	for (int n = 0; n < SDL_min(RECHECKS_PER_FRAME, debris->count); n++)
	{
		wb_shard_t *shard;

		if (debris->next_checked >= debris->count)
		{
			debris->next_checked = 0;
		}
		shard = &debris->shards[debris->next_checked++];
		if (shard->lying)
		{
			float above[3] = { shard->position[0], shard->position[1] + shard->half_extents[1] + 0.02f, shard->position[2] };
			float floor_normal[3];
			float floor_height = floor_under(world, above, floor_normal);

			if (floor_height < shard->floor_height - 0.03f)
			{
				shard->floor_height = floor_height;
				shard->lying = false;
				random_rotation(debris, shard->rotation);
				for (int k = 0; k < 3; k++)
				{
					shard->spin[k] = random_between(debris, -4.0f, 4.0f);
				}
			}
		}
	}
	// Those lain their time out of the list (in order, the oldest first)
	if (any_gone)
	{
		int kept = 0;

		for (int i = 0; i < debris->count; i++)
		{
			const wb_shard_t *shard = &debris->shards[(debris->count == WB_DEBRIS_MAX ? debris->oldest + i : i) % WB_DEBRIS_MAX];

			if (!(shard->lying && world->debris_seconds > 0.0f && shard->lying_seconds > world->debris_seconds * shard->life_share))
			{
				debris->compacted[kept++] = *shard;
			}
		}
		SDL_memcpy(debris->shards, debris->compacted, sizeof(wb_shard_t) * (size_t)kept);
		debris->count = kept;
		debris->oldest = 0;
		debris->next_checked = 0;
	}
}

void wb_debris_draw(const wb_debris_t *debris, wb_render_t *render)
{
	for (int i = 0; i < debris->count; i++)
	{
		const wb_shard_t *shard = &debris->shards[i];
		// (its pictures over its own face, its y: as a flake turned no way)
		const float placing[4] = { shard->picture_place[0], shard->picture_place[1], shard->picture_place[2], 0.0f };

		if (shard->pictures < 0
			|| !wb_render_add_pictured(render, shard->mesh, shard->pictures, shard->position, shard->rotation, shard->half_extents, placing))
		{
			wb_render_add(render, shard->mesh, shard->position, shard->rotation, shard->half_extents, shard->color);
		}
	}
}
