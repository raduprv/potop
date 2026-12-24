// The foxes' minds (game.h). A fox minds its own business: trots a way,
// stands and listens, trots on. Someone seen or heard: it freezes, its eyes
// on them; let be, it goes its way, away from them; come near, it trots
// off, looks back; rushed, shot at or too near, it runs, jinking.
//
// It does not search its ways (no path finding, but to get out of where it
// is caught): it is never after anyone and has nowhere to be. It looks where it means to go with one ray
// (potop_actor_heading_reach); only when that meets something it looks to
// either side, picks the best way round, and keeps to that side till it is
// past. What is low it leaps, when it runs (the engine's doing).
//
// Each fox thinks and looks at its own moment, less often far from the
// player.

#include "game.h"

#include <SDL3/SDL.h>

static const float THINK_SECONDS = 0.15f;
// How often it looks at its way, by its state; and how far ahead
static const float LOOK_SECONDS[FOX_STATE_COUNT] = { 0.25f, 0.25f, 0.15f, 0.1f };
static const float LOOK_METERS[FOX_STATE_COUNT] = { 6.0f, 6.0f, 7.0f, 9.0f };
// So far from the player it thinks and looks this many times less often
static const float FAR_METERS = 120.0f;
static const float FAR_SLOWER = 4.0f;
// Round what is in its way: the ways it looks at, on either side
static const float ROUND_DEGREES[] = { 15.0f, 30.0f, 50.0f, 75.0f, 100.0f, 130.0f, 160.0f, 180.0f };
static const float ROUND_ROOM_METERS = 1.0f;       // free this far at least, or it is no way
static const float ROUND_SIDE_SECONDS = 1.5f;      // it keeps to a side this long after
static const float BACK_DEGREES = 110.0f;          // a way so far round is out of a dead end:
static const float BACK_SECONDS = 1.4f;            // that way alone for so long
static const float STILL_SECONDS = 1.6f;           // not got on this far in so long (a jump from standing is over by then): caught
static const float STILL_METERS = 0.2f;
static const float OUT_METERS = 8.0f;               // caught twice: by a searched way to a place so far off
static const float OUT_NEAR_METERS = 3.0f;
static const float OUT_SECONDS = 4.0f;
static const float PLACE_SECONDS = 0.8f;           // where it is, noted this often
static const float PLACE_NEAR_METERS = 2.5f;
// Roaming: a spell of going, a spell of standing
static const float GO_SECONDS_LEAST = 5.0f;
static const float GO_SECONDS_MOST = 16.0f;
static const float STAND_SECONDS_LEAST = 1.5f;
static const float STAND_SECONDS_MOST = 5.0f;
static const float TROT_SHARE = 0.75f;             // so many of its goings at a trot
static const float DRIFT_RADIANS = 0.35f;
// Seen this well (0..1), it notices; nearer than this it knows without seeing
static const float NOTICE_SIGHT = 0.12f;
static const float FEEL_METERS = 4.0f;
// Frozen this long; someone this near: it leaves; this near, or coming at it
// this fast within so far: it runs
static const float FREEZE_SECONDS_LEAST = 2.5f;
static const float FREEZE_SECONDS_MOST = 6.0f;
static const float LEAVE_METERS = 16.0f;
static const float FLEE_METERS = 7.0f;
static const float RUSH_METERS_PER_SECOND = 3.5f;
static const float RUSH_METERS = 25.0f;
static const float LEAVE_SECONDS_LEAST = 4.0f;
static const float LEAVE_SECONDS_MOST = 8.0f;
// Watched them and left: it does not mind them for so long, further than this
static const float KNOWN_SECONDS = 40.0f;
static const float KNOWN_METERS = 22.0f;
// Running: jinking so far to either side, so often; on till they are this
// far and it has run this long
static const float JINK_RADIANS = 0.32f;
static const float JINK_SECONDS_LEAST = 0.7f;
static const float JINK_SECONDS_MOST = 1.6f;
static const float FLED_METERS = 50.0f;
static const float FLED_SECONDS = 4.0f;
static const float FLEE_SECONDS_MOST = 25.0f;
// Its type
static const char *const FOX_TYPE = "fox";

static float random_unit(game_t *game)
{
	uint32_t value = game->fox_random != 0 ? game->fox_random : 0x9e3779b9u;

	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	game->fox_random = value;
	return (float)(value >> 8) / 16777216.0f;
}

static float random_between(game_t *game, float least, float most)
{
	return least + (most - least) * random_unit(game);
}

static float wrap_radians(float radians)
{
	return radians - 2.0f * SDL_PI_F * SDL_floorf(radians / (2.0f * SDL_PI_F) + 0.5f);
}

static float distance_2d(float ax, float az, float bx, float bz)
{
	return SDL_sqrtf((ax - bx) * (ax - bx) + (az - bz) * (az - bz));
}

static void set_state(fox_mind_t *fox, fox_state_t state)
{
	fox->state = state;
	fox->state_seconds = 0.0f;
	fox->look_in = 0.0f;
	fox->back_seconds = 0.0f;
}

// ---------------------------------------------------------------------------
// Its way

// How much it has been where a way leads (0..1)
static float been_there(const fox_mind_t *fox, float x, float z)
{
	float nearest = PLACE_NEAR_METERS;

	// (the latest is where it is now)
	for (int i = 1; i < GAME_FOX_PLACES; i++)
	{
		const float *place = fox->places[(fox->place_next + GAME_FOX_PLACES - 1 - i) % GAME_FOX_PLACES];

		nearest = SDL_min(nearest, distance_2d(x, z, place[0], place[1]));
	}
	return 1.0f - nearest / PLACE_NEAR_METERS;
}

// Something in its way: the best way round it, looked for to either side;
// how far it is free that way. Below 0: nowhere to go
static float way_round(fox_mind_t *fox, potop_t *potop, const potop_actor_info_t *actor, float wanted, float look, float *heading_out)
{
	enum { WAYS = 2 * SDL_arraysize(ROUND_DEGREES) };
	float reaches[WAYS];
	float scores[WAYS];

	for (int i = 0; i < WAYS; i++)
	{
		float side = i % 2 == 0 ? 1.0f : -1.0f;
		float off = side * ROUND_DEGREES[i / 2] * SDL_PI_F / 180.0f;
		float heading = wrap_radians(wanted + off);
		float to = SDL_min(look, 3.0f);

		reaches[i] = potop_actor_heading_reach(potop, fox->actor_id, heading, look, false);
		scores[i] = 1.4f * reaches[i] / look + 0.8f * SDL_cosf(off) - 0.2f * SDL_fabsf(wrap_radians(heading - actor->yaw_radians)) / SDL_PI_F
			+ (fox->side != 0 && (float)fox->side == side ? 0.4f : 0.0f)
			- 0.7f * been_there(fox, actor->x + SDL_sinf(heading) * to, actor->z + SDL_cosf(heading) * to);
		if (reaches[i] < ROUND_ROOM_METERS)
		{
			scores[i] = -1e9f;
		}
	}
	// (the best one its whole body goes)
	for (int tries = 0; tries < 4; tries++)
	{
		int best = 0;
		float reach;

		for (int i = 1; i < WAYS; i++)
		{
			best = scores[i] > scores[best] ? i : best;
		}
		if (scores[best] < -1e8f)
		{
			break;
		}
		reach = potop_actor_heading_reach(potop, fox->actor_id, wrap_radians(wanted + (best % 2 == 0 ? 1.0f : -1.0f) * ROUND_DEGREES[best / 2] * SDL_PI_F / 180.0f),
			SDL_min(look, reaches[best]), true);
		if (reach >= ROUND_ROOM_METERS)
		{
			fox->side = best % 2 == 0 ? 1 : -1;
			fox->side_seconds = ROUND_SIDE_SECONDS;
			*heading_out = wrap_radians(wanted + (float)fox->side * ROUND_DEGREES[best / 2] * SDL_PI_F / 180.0f);
			if (ROUND_DEGREES[best / 2] >= BACK_DEGREES)
			{
				fox->back_seconds = BACK_SECONDS;
			}
			return reach;
		}
		scores[best] = -1e9f;
	}
	return -1.0f;
}

// Caught, again: in something, or shut in. The one time a way is searched
// for, out of there; false: none
static bool way_out(fox_mind_t *fox, potop_t *potop, const potop_actor_info_t *actor, float wanted)
{
	for (int i = 0; i < 4; i++)
	{
		float heading = wanted + (float)i * 0.5f * SDL_PI_F;
		float x;
		float z;

		if (potop_actor_stand_near(potop, fox->actor_id, actor->x + SDL_sinf(heading) * OUT_METERS, actor->z + SDL_cosf(heading) * OUT_METERS, OUT_NEAR_METERS, &x, &z))
		{
			potop_actor_set_effort(potop, fox->actor_id, POTOP_EFFORT_ERRAND);
			if (potop_actor_go_to(potop, fox->actor_id, x, z))
			{
				fox->path_seconds = OUT_SECONDS;
				return true;
			}
		}
	}
	return false;
}

// On, the way it means to go, or round what is there; at a pace at the most
static void go(fox_mind_t *fox, game_t *game, potop_t *potop, const potop_actor_info_t *actor, float wanted, int pace, float look, float seconds)
{
	float reach;
	float turn;
	bool caught;

	// (getting out by a way searched for)
	fox->path_seconds -= seconds;
	if (fox->path_seconds > 0.0f && actor->moving)
	{
		return;
	}
	fox->path_seconds = 0.0f;
	fox->side_seconds -= seconds;
	fox->back_seconds -= seconds;
	if (fox->side_seconds <= 0.0f)
	{
		fox->side = 0;
	}
	// (out of a dead end: not at once back in)
	if (fox->back_seconds > 0.0f)
	{
		wanted = fox->going;
	}
	// (it means to go and does not: caught by its side on something its one
	// ray goes past. Its whole body looked at, and off to the side)
	fox->still_seconds += seconds;
	if (distance_2d(actor->x, actor->z, fox->still_x, fox->still_z) > STILL_METERS)
	{
		fox->still_seconds = 0.0f;
		fox->still_x = actor->x;
		fox->still_z = actor->z;
		fox->caught = fox->caught > 0 && distance_2d(actor->x, actor->z, fox->caught_x, fox->caught_z) > 1.5f ? 0 : fox->caught;
	}
	caught = fox->still_seconds > STILL_SECONDS;
	if (caught)
	{
		fox->still_seconds = 0.0f;
		fox->caught++;
		fox->caught_x = actor->x;
		fox->caught_z = actor->z;
		game_trace_event(game, potop, fox->actor_id, "fox_caught");
		if (fox->caught > 1 && way_out(fox, potop, actor, wanted))
		{
			return;
		}
	}
	reach = caught ? 0.0f : potop_actor_heading_reach(potop, fox->actor_id, wanted, look, false);
	fox->going = wanted;
	if (reach < look)
	{
		float round;
		float round_reach = way_round(fox, potop, actor, wanted, look, &round);

		if (round_reach > 0.0f)
		{
			fox->going = round;
			reach = round_reach;
			if (caught)
			{
				fox->back_seconds = BACK_SECONDS;
			}
			game_trace_event(game, potop, fox->actor_id, "fox_round");
		}
		else
		{
			// (nowhere: round on the spot, to look again)
			fox->going = wrap_radians(actor->yaw_radians + 1.5f * (fox->side != 0 ? (float)fox->side : 1.0f));
			potop_actor_wander(potop, fox->actor_id, fox->going, 0.0f);
			return;
		}
	}
	// (no faster than it can see its way, nor than its turn is made at)
	turn = SDL_fabsf(wrap_radians(fox->going - actor->yaw_radians));
	if (pace == POTOP_PACE_RUN && (turn > 1.2f || reach < 3.0f))
	{
		pace = POTOP_PACE_TROT;
	}
	if (pace == POTOP_PACE_TROT && (turn > 2.0f || reach < 1.2f))
	{
		pace = POTOP_PACE_WALK;
	}
	potop_actor_set_pace(potop, fox->actor_id, pace);
	potop_actor_wander(potop, fox->actor_id, fox->going, 1.0f);
}

static void stand(fox_mind_t *fox, potop_t *potop)
{
	potop_actor_stop(potop, fox->actor_id);
	potop_actor_set_pace(potop, fox->actor_id, POTOP_PACE_WALK);
}

// ---------------------------------------------------------------------------
// Its mind

static float away_from_threat(const fox_mind_t *fox, const potop_actor_info_t *actor)
{
	return SDL_atan2f(actor->x - fox->threat_x, actor->z - fox->threat_z);
}

static void freeze(fox_mind_t *fox, game_t *game, potop_t *potop, float x, float z, float most)
{
	stand(fox, potop);
	potop_actor_look_at(potop, fox->actor_id, x, z);
	fox->has_threat = true;
	fox->threat_x = x;
	fox->threat_z = z;
	set_state(fox, FOX_FREEZE);
	fox->state_most = random_between(game, FREEZE_SECONDS_LEAST, most);
}

static void leave(fox_mind_t *fox, game_t *game, potop_t *potop, const potop_actor_info_t *actor)
{
	potop_actor_stop_looking(potop, fox->actor_id);
	fox->heading = wrap_radians(away_from_threat(fox, actor) + random_between(game, -0.6f, 0.6f));
	set_state(fox, FOX_LEAVE);
	fox->state_most = random_between(game, LEAVE_SECONDS_LEAST, LEAVE_SECONDS_MOST);
}

static void flee(fox_mind_t *fox, game_t *game, potop_t *potop, float x, float z)
{
	potop_actor_stop_looking(potop, fox->actor_id);
	fox->has_threat = true;
	fox->threat_x = x;
	fox->threat_z = z;
	set_state(fox, FOX_FLEE);
	fox->jink = random_unit(game) < 0.5f ? 1.0f : -1.0f;
	// (straight off first)
	fox->drift_in = JINK_SECONDS_LEAST;
}

// What it heard since it last listened: the nearest; true if anything
static bool listen(fox_mind_t *fox, potop_t *potop, const potop_actor_info_t *actor, double now, potop_noise_t *heard_out)
{
	potop_noise_t noises[16];
	int count = potop_noises_heard(potop, actor->x, actor->y + 0.3f, actor->z, fox->heard_until, noises, 16);
	float nearest = 1e30f;

	fox->heard_until = now;
	for (int i = 0; i < count; i++)
	{
		float distance = distance_2d(actor->x, actor->z, noises[i].x, noises[i].z);

		if (noises[i].source != fox->actor_id && distance < noises[i].radius_meters && distance < nearest)
		{
			nearest = distance;
			*heard_out = noises[i];
		}
	}
	return nearest < 1e30f;
}

static void think(fox_mind_t *fox, game_t *game, potop_t *potop, const potop_actor_info_t *actor, const potop_camera_info_t *camera, float seconds, double now)
{
	float meters = distance_2d(actor->x, actor->z, camera->walker_x, camera->walker_z);
	float closing = seconds > 0.0f ? (fox->player_meters - meters) / seconds : 0.0f;
	float sight = potop_actor_sees_player(potop, fox->actor_id);
	potop_noise_t noise = { 0 };
	bool heard = listen(fox, potop, actor, now, &noise);
	bool loud = heard && (noise.kind == POTOP_NOISE_SHOT || noise.kind == POTOP_NOISE_EXPLOSION);
	bool steps = heard && noise.kind == POTOP_NOISE_STEP;
	// (it need not see one who is as near as that, if there is a walker)
	bool aware = sight >= NOTICE_SIGHT || steps || (sight > 0.0f && meters < FEEL_METERS);

	// (its own running at them is no rush of theirs; nor is the first look)
	if (fox->state == FOX_ROAM || fox->state == FOX_LEAVE)
	{
		closing -= actor->moving || actor->wandering ? 1.5f : 0.0f;
	}
	fox->player_meters = meters;
	if (aware)
	{
		fox->has_threat = true;
		fox->threat_x = camera->walker_x;
		fox->threat_z = camera->walker_z;
	}
	if (loud)
	{
		flee(fox, game, potop, noise.x, noise.z);
		return;
	}
	if (fox->state != FOX_FLEE && aware && (meters < FLEE_METERS || (meters < RUSH_METERS && closing > RUSH_METERS_PER_SECOND)))
	{
		flee(fox, game, potop, camera->walker_x, camera->walker_z);
		return;
	}
	switch (fox->state)
	{
		case FOX_ROAM:
			if (aware && (now >= fox->knows_player_until || meters < KNOWN_METERS))
			{
				freeze(fox, game, potop, camera->walker_x, camera->walker_z, FREEZE_SECONDS_MOST);
			}
			else if (heard && !steps)
			{
				freeze(fox, game, potop, noise.x, noise.z, FREEZE_SECONDS_MOST);
			}
			break;
		case FOX_FREEZE:
			if (aware)
			{
				potop_actor_look_at(potop, fox->actor_id, camera->walker_x, camera->walker_z);
			}
			if ((aware && meters < LEAVE_METERS && fox->state_seconds > 0.6f) || fox->state_seconds > fox->state_most)
			{
				if (aware)
				{
					fox->knows_player_until = now + KNOWN_SECONDS;
				}
				leave(fox, game, potop, actor);
			}
			break;
		case FOX_LEAVE:
			if (fox->state_seconds > fox->state_most)
			{
				if (aware && meters < LEAVE_METERS)
				{
					// (followed: on, no looking back)
					leave(fox, game, potop, actor);
				}
				else if (now >= fox->knows_player_until && fox->has_threat)
				{
					// (a look back, once, then it is over)
					fox->knows_player_until = now + KNOWN_SECONDS;
					freeze(fox, game, potop, fox->threat_x, fox->threat_z, FREEZE_SECONDS_LEAST + 0.5f);
				}
				else
				{
					fox->has_threat = false;
					fox->standing = false;
					fox->trotting = true;
					fox->spell_seconds = random_between(game, GO_SECONDS_LEAST, GO_SECONDS_MOST);
					set_state(fox, FOX_ROAM);
				}
			}
			break;
		case FOX_FLEE:
		{
			float threat_meters = distance_2d(actor->x, actor->z, fox->threat_x, fox->threat_z);

			if ((fox->state_seconds > FLED_SECONDS && threat_meters > FLED_METERS) || fox->state_seconds > FLEE_SECONDS_MOST)
			{
				fox->knows_player_until = 0.0;
				leave(fox, game, potop, actor);
			}
			break;
		}
		case FOX_STATE_COUNT:
			break;
	}
}

// What it does with its legs, by its state
static void act(fox_mind_t *fox, game_t *game, potop_t *potop, const potop_actor_info_t *actor, float seconds)
{
	switch (fox->state)
	{
		case FOX_ROAM:
			fox->spell_seconds -= seconds;
			if (fox->spell_seconds <= 0.0f)
			{
				fox->standing = !fox->standing;
				if (fox->standing)
				{
					float side = actor->yaw_radians + random_between(game, -1.6f, 1.6f);

					stand(fox, potop);
					potop_actor_look_at(potop, fox->actor_id, actor->x + SDL_sinf(side) * 5.0f, actor->z + SDL_cosf(side) * 5.0f);
					fox->spell_seconds = random_between(game, STAND_SECONDS_LEAST, STAND_SECONDS_MOST);
				}
				else
				{
					potop_actor_stop_looking(potop, fox->actor_id);
					fox->trotting = random_unit(game) < TROT_SHARE;
					fox->heading = wrap_radians(actor->yaw_radians + random_between(game, -0.5f, 0.5f));
					fox->spell_seconds = random_between(game, GO_SECONDS_LEAST, GO_SECONDS_MOST);
				}
			}
			if (fox->standing)
			{
				return;
			}
			fox->drift_in -= seconds;
			if (fox->drift_in <= 0.0f)
			{
				fox->drift_in = random_between(game, 1.0f, 2.5f);
				// (from where it goes now: round something, it does not come
				// back to the old way)
				fox->heading = wrap_radians(fox->going + random_between(game, -DRIFT_RADIANS, DRIFT_RADIANS));
			}
			go(fox, game, potop, actor, fox->heading, fox->trotting ? POTOP_PACE_TROT : POTOP_PACE_WALK, LOOK_METERS[FOX_ROAM], seconds);
			break;
		case FOX_FREEZE:
			break;
		case FOX_LEAVE:
			go(fox, game, potop, actor, fox->heading, POTOP_PACE_TROT, LOOK_METERS[FOX_LEAVE], seconds);
			break;
		case FOX_FLEE:
			fox->drift_in -= seconds;
			if (fox->drift_in <= 0.0f)
			{
				fox->jink = -fox->jink;
				fox->drift_in = random_between(game, JINK_SECONDS_LEAST, JINK_SECONDS_MOST);
			}
			fox->heading = wrap_radians(away_from_threat(fox, actor) + (fox->state_seconds > JINK_SECONDS_LEAST ? fox->jink * JINK_RADIANS : 0.0f));
			go(fox, game, potop, actor, fox->heading, POTOP_PACE_RUN, LOOK_METERS[FOX_FLEE], seconds);
			break;
		case FOX_STATE_COUNT:
			break;
	}
}

void game_fox_hurt(game_t *game, potop_t *potop, uint32_t actor_id)
{
	potop_camera_info_t camera;

	potop_camera_get(potop, &camera);
	for (int i = 0; i < game->fox_count; i++)
	{
		if (game->foxes[i].actor_id == actor_id)
		{
			flee(&game->foxes[i], game, potop, camera.walker_x, camera.walker_z);
		}
	}
}

// The foxes there are now: a mind for each new one, none for the dead and
// gone
static void count_foxes(game_t *game, potop_t *potop, const potop_camera_info_t *camera)
{
	static uint32_t ids[2048];
	int count = potop_actors_near(potop, camera->eye_x, camera->eye_z, 2.0f * potop_world_extent_meters(potop), ids, (int)SDL_arraysize(ids));
	int kept = 0;

	for (int i = 0; i < game->fox_count; i++)
	{
		potop_actor_info_t actor;

		if (potop_actor_get(potop, game->foxes[i].actor_id, &actor) && !actor.dead)
		{
			game->foxes[kept++] = game->foxes[i];
		}
	}
	game->fox_count = kept;
	for (int i = 0; i < count && game->fox_count < GAME_FOXES_MAX; i++)
	{
		potop_actor_info_t actor;
		fox_mind_t *fox;
		bool known = false;

		// (a named one is someone: a game's own)
		if (!potop_actor_get(potop, ids[i], &actor) || actor.dead || SDL_strcmp(actor.type_name, FOX_TYPE) != 0 || actor.name[0] != '\0')
		{
			continue;
		}
		for (int k = 0; k < kept && !known; k++)
		{
			known = game->foxes[k].actor_id == ids[i];
		}
		if (known)
		{
			continue;
		}
		fox = &game->foxes[game->fox_count++];
		SDL_zerop(fox);
		fox->actor_id = ids[i];
		fox->state = FOX_ROAM;
		fox->standing = true;
		fox->spell_seconds = random_between(game, 0.5f, STAND_SECONDS_MOST);
		fox->heading = actor.yaw_radians;
		fox->going = actor.yaw_radians;
		fox->player_meters = distance_2d(actor.x, actor.z, camera->walker_x, camera->walker_z);
		fox->think_in = random_between(game, 0.0f, THINK_SECONDS);
		fox->look_in = random_between(game, 0.0f, LOOK_SECONDS[FOX_ROAM]);
		fox->heard_until = potop_world_time(potop);
		for (int k = 0; k < GAME_FOX_PLACES; k++)
		{
			fox->places[k][0] = -1e6f;
		}
	}
}

void game_update_foxes(game_t *game, potop_t *potop, float seconds)
{
	uint64_t start = SDL_GetPerformanceCounter();
	potop_camera_info_t camera;
	double now = potop_world_time(potop);
	bool can_look = potop_can_look(potop);

	potop_camera_get(potop, &camera);
	game->fox_count_seconds -= seconds;
	if (game->fox_count_seconds <= 0.0f)
	{
		game->fox_count_seconds = 1.0f;
		count_foxes(game, potop, &camera);
	}
	for (int i = 0; i < game->fox_count; i++)
	{
		fox_mind_t *fox = &game->foxes[i];
		float slower = fox->player_meters > FAR_METERS ? FAR_SLOWER : 1.0f;
		potop_actor_info_t actor;

		fox->state_seconds += seconds;
		fox->think_in -= seconds;
		fox->look_in -= seconds;
		fox->place_in -= seconds;
		fox->unthought_seconds += seconds;
		if ((fox->think_in > 0.0f && fox->look_in > 0.0f) || !potop_actor_get(potop, fox->actor_id, &actor) || actor.dead)
		{
			continue;
		}
		if (fox->think_in <= 0.0f)
		{
			think(fox, game, potop, &actor, &camera, fox->unthought_seconds, now);
			fox->think_in = (THINK_SECONDS + random_between(game, 0.0f, 0.05f)) * slower;
			fox->unthought_seconds = 0.0f;
		}
		if (fox->place_in <= 0.0f)
		{
			fox->place_in = PLACE_SECONDS;
			fox->places[fox->place_next][0] = actor.x;
			fox->places[fox->place_next][1] = actor.z;
			fox->place_next = (fox->place_next + 1) % GAME_FOX_PLACES;
		}
		// (not now: it goes on as it goes, and looks the next frame)
		if (fox->look_in <= 0.0f && can_look)
		{
			float every = LOOK_SECONDS[fox->state] * slower;

			act(fox, game, potop, &actor, every);
			fox->look_in = every;
		}
	}
	{
		float milliseconds = 1000.0f * (float)(SDL_GetPerformanceCounter() - start) / (float)SDL_GetPerformanceFrequency();

		game->fox_milliseconds += (milliseconds - game->fox_milliseconds) * 0.05f;
	}
}

// foxes: what each is about (the first twenty); run: all of them off, away
// from the player; leap: the same, and a leap as soon as they are at a run
static void foxes_command(void *user, const char *arguments)
{
	game_t *game = user;
	bool leap = SDL_strstr(arguments, "leap") != NULL;

	if (leap || SDL_strstr(arguments, "run") != NULL)
	{
		potop_camera_info_t camera;
		int cannot = 0;

		potop_camera_get(game->potop, &camera);
		for (int i = 0; i < game->fox_count; i++)
		{
			// (already running: on, as it runs)
			if (game->foxes[i].state != FOX_FLEE)
			{
				flee(&game->foxes[i], game, game->potop, camera.walker_x, camera.walker_z);
			}
			if (leap && !potop_actor_leap(game->potop, game->foxes[i].actor_id))
			{
				cannot++;
			}
		}
		if (cannot > 0)
		{
			SDL_Log("%d of %d foxes cannot leap: [fox] in actors.ini needs run_cycle_meters and leap_over_meters (all its lines: the fox.ini that "
				"tools/potop_animal writes beside the .pact)", cannot, game->fox_count);
		}
		SDL_Log("%d foxes %s", game->fox_count, leap ? "off, to leap" : "off");
		return;
	}
	for (int i = 0; i < game->fox_count && i < 20; i++)
	{
		const fox_mind_t *fox = &game->foxes[i];

		SDL_Log("Fox %u: %s for %.1f s, %.0f m from you, goes round by %s", fox->actor_id, game_fox_state_name(fox->state), fox->state_seconds, fox->player_meters,
			fox->side > 0 ? "its left" : fox->side < 0 ? "its right" : "neither side");
	}
	SDL_Log("%d foxes", game->fox_count);
}

void game_start_foxes(game_t *game, potop_t *potop)
{
	game->potop = potop;
	potop_console_add_command(potop, "foxes", "foxes [run | leap]", "What the foxes are about; run: off they go, away from you; leap: and they leap, over nothing", foxes_command, game);
}

const char *game_fox_state_name(fox_state_t state)
{
	static const char *const names[FOX_STATE_COUNT] = { "roam", "freeze", "leave", "flee" };

	return state >= 0 && state < FOX_STATE_COUNT ? names[state] : "?";
}
