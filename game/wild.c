// The wild animals' minds (game.h), the foxes', the hares' and the wolves': one mind,
// what each is like told by a table (KINDS). It minds its own business. A
// fox trots a way, stands and listens, trots on; a hare feeds, hops on a
// little, feeds, sits. Someone seen or heard: it freezes, its eyes on them.
// Let be, a fox goes its way, away from them, a hare feeds on; rushed, shot
// at or too near, it runs, jinking: a hare turning sharply when one is
// close behind. A hare minds foxes, wolves and bears as it minds the player;
// a fox minds wolves, and runs from them sooner than from the player.
// A wolf is alone and shy of people: it goes out of their way, from farther
// than a fox, and runs only from one close by or rushing at it.
//
// A fox or a wolf with a hare about hunts it, always: slowly up to it, still while the
// hare looks, a dash from near. Out of sight, it goes to where it last saw
// it, then by the places the hare went through, as if by its scent: no way
// has to be searched for, a hare just went there. It gives up after a
// while, gets its breath back, and is after it, or another, again.
//
// It does not search its ways (no path finding, but to get out of where it
// is caught): it is never after anyone and has nowhere to be. It looks where it means to go with one ray
// (potop_actor_heading_reach); only when that meets something it looks to
// either side, picks the best way round, and keeps to that side till it is
// past. What is low it leaps, when it runs (the engine's doing).
//
// Each thinks and looks at its own moment, less often far from the player.

#include "game.h"

#include <SDL3/SDL.h>

static const float THINK_SECONDS = 0.15f;
// How often it looks at its way, by its state; and how far ahead
static const float LOOK_SECONDS[WILD_STATE_COUNT] = { 0.25f, 0.25f, 0.15f, 0.1f, 0.2f, 0.1f, 0.2f };
static const float LOOK_METERS[WILD_STATE_COUNT] = { 6.0f, 6.0f, 7.0f, 9.0f, 5.0f, 6.0f, 2.0f };
// So far from the player it thinks and looks this many times less often
static const float FAR_METERS = 120.0f;
static const float FAR_SLOWER = 4.0f;
// Round what is in its way: the ways it looks at, on either side
static const float ROUND_DEGREES[] = { 15.0f, 30.0f, 50.0f, 75.0f, 100.0f, 130.0f, 160.0f, 180.0f };
static const float ABOUT_RADIANS = 1.5f;
static const float ROUND_ROOM_METERS = 1.0f;       // free this far at least, or it is no way
static const float ROUND_SIDE_SECONDS = 1.5f;      // it keeps to a side this long after
static const float BACK_DEGREES = 110.0f;          // a way so far round is out of a dead end:
static const float BACK_SECONDS = 1.4f;            // that way alone for so long
static const float STILL_SECONDS = 1.6f;           // not got on this far in so long (a jump from standing is over by then): caught
static const float STILL_METERS = 0.2f;
static const float STILL_TURN_RADIANS = 0.35f;
static const float OUT_METERS = 8.0f;               // caught twice: by a searched way to a place so far off
static const float OUT_NEAR_METERS = 3.0f;
static const float OUT_SECONDS = 4.0f;
static const float PLACE_SECONDS = 0.8f;           // where it is, noted this often
static const float PLACE_NEAR_METERS = 2.5f;
static const uint32_t PLACES_MINDED = 6;           // of them, the last so many are not gone back to
static const float DRIFT_RADIANS = 0.35f;
static const float EAT_IN_SECONDS = 0.4f;
// Seen this well (0..1), it notices; nearer than this it knows without seeing
static const float NOTICE_SIGHT = 0.12f;
static const float FEEL_METERS = 4.0f;
// Coming at it this fast within so far: it runs
static const float RUSH_METERS_PER_SECOND = 3.5f;
static const float RUSH_METERS = 25.0f;
static const float LEAVE_SECONDS_LEAST = 4.0f;
static const float LEAVE_SECONDS_MOST = 8.0f;
// Running: on till it has run this long, and so far (its kind's)
static const float FLED_SECONDS = 4.0f;
static const float FLEE_SECONDS_MOST = 25.0f;
static const float CHASED_METERS = 30.0f;          // one so near behind it knows of without seeing
static const float LOOK_BACK_SECONDS = 3.0f;       // ...and a look back at the end of it
// The other animals it fears: looked for this often, this far
static const float WATCH_SECONDS = 0.6f;
static const float WATCH_METERS = 30.0f;
// Noticing it: seen in full (sight 1) so much a second; less with its own
// mouth in the grass, less when that one goes slowly, stalking. 1: noticed
static const float NOTICE_A_SECOND = 1.05f;
static const float NOTICE_FEEDING = 0.5f;
static const float NOTICE_STALKED = 0.15f;
static const float NOTICE_TROTTING = 0.6f;
static const float NOTICE_FORGOTTEN = 0.15f;
// Hunting: prey looked for this often, this far; it, once found, this often
static const float PREY_LOOK_SECONDS = 1.5f;
static const float PREY_METERS = 75.0f;            // by its nose and ears: behind it, over a rise, in the dark too, and no ray cast
static const float PREY_VISIBILITY = 2.5f;         // its eyes are for this: farther than it makes out the player, at night above all
static const float PREY_HEAD_METERS = 0.30f;       // looked for by its head and ears, over the grass and the lay of the ground
static const float HUNTING_MINDS_METERS = 8.0f;    // after prey, it minds the player only this near
static const float PREY_SEEN_SECONDS = 0.3f;
static const float STALK_TROT_METERS = 22.0f;      // farther than this it trots up to it
static const float STALK_WAIT_SECONDS = 15.0f;     // the prey looks up: it waits so long, then goes for it, or, far, lets it be
static const float STALK_WAIT_METERS = 14.0f;
static const float STALK_SECONDS_MOST = 90.0f;
static const float DASH_SEEN_METERS = 10.0f;       // it has been seen and is this near: now or never
static const float POUNCE_SECONDS = 2.0f;
static const float CHASE_SECONDS_MOST = 20.0f;
static const float CHASE_FROM_METERS = 30.0f;      // one that runs already, from farther: up to it at a trot, till it stops
static const float CHASE_METERS_MOST = 38.0f;
static const float UNSEEN_SECONDS_MOST = 8.0f;
static const float TRAIL_REACHED_METERS = 1.5f;
static const float EAT_SECONDS = 28.0f;
static const float EAT_GET_THERE_SECONDS = 12.0f;
static const float EAT_TROT_METERS = 3.0f;         // run past it farther than this: back at a trot
static const float BREATH_SECONDS[2] = { 3.0f, 7.0f };      // given up: till it hunts again

// What a kind is like. Pairs are the least and the most
typedef struct
{
	const char *type_name;                 // in actors.ini
	const char *plural;                    // the console's command
	const char *fears[4];                  // types
	const char *hunts;                     // a type (NULL: nothing)
	// Roaming: a spell of going, then one of standing or feeding
	float go_seconds[2];
	float stand_seconds[2];
	float feed_seconds[2];
	float feed_share;                      // so many of its stops are to feed
	float nibble_share;                    // having fed, only so far on, to feed again: so often
	float nibble_seconds[2];
	float turn_share;                      // standing, it turns to look some way: so often
	float trot_share;                      // so many of its goings at a trot
	// Someone there
	float freeze_seconds[2];
	float leave_meters;                    // this near: it leaves (0: it does not, it stays as it is)
	float flee_meters;                     // this near: it runs
	float flee_feared_meters;              // from an animal it fears, if farther (0: the same)
	float known_seconds;                   // watched them: it does not mind them for so long, further than this
	float known_meters;
	// Running: so far to either side, and when they are close behind
	float jink_radians;
	float jink_near_radians;
	float jink_near_meters;
	float jink_seconds[2];
	float slow_turn_radians;               // a turn sharper than this it slows down for
	float fled_meters;                     // they are this far: enough
	bool looks_back;                       // then it stops and looks back (or goes on at a trot, away)
	// Hunting (its middle to its prey's)
	float dash_meters;                     // stalked up to this near: at it
	float catch_meters;                    // within its mouth's reach
	float pounce_meters[2];                // a leap at it, from so far to so far (0: it has it at the run)
	float eat_meters[2];                   // to eat, no nearer and no farther
} wild_kind_t;

static const wild_kind_t KINDS[] = {
	{
		.type_name = "fox", .plural = "foxes", .fears = { "wolf" }, .hunts = "hare",
		.go_seconds = { 5.0f, 16.0f }, .stand_seconds = { 1.5f, 5.0f }, .turn_share = 1.0f, .trot_share = 0.75f,
		.freeze_seconds = { 2.5f, 6.0f }, .leave_meters = 16.0f, .flee_meters = 7.0f, .flee_feared_meters = 20.0f, .known_seconds = 40.0f, .known_meters = 22.0f,
		.jink_radians = 0.32f, .jink_near_radians = 0.32f, .jink_seconds = { 0.7f, 1.6f }, .slow_turn_radians = 1.2f, .fled_meters = 50.0f,
		.dash_meters = 4.5f, .catch_meters = 0.90f, .pounce_meters = { 1.8f, 3.6f }, .eat_meters = { 0.38f, 0.62f }
	},
	{
		.type_name = "hare", .plural = "hares", .fears = { "fox", "wolf", "bear" },
		.go_seconds = { 2.0f, 7.0f }, .stand_seconds = { 5.0f, 18.0f }, .feed_seconds = { 6.0f, 22.0f }, .feed_share = 0.6f,
		.nibble_share = 0.6f, .nibble_seconds = { 0.5f, 1.4f }, .turn_share = 0.3f, .trot_share = 0.12f,
		.freeze_seconds = { 5.0f, 12.0f }, .leave_meters = 0.0f, .flee_meters = 12.0f, .known_seconds = 25.0f, .known_meters = 22.0f,
		.jink_radians = 0.25f, .jink_near_radians = 0.80f, .jink_near_meters = 14.0f, .jink_seconds = { 0.7f, 1.5f }, .slow_turn_radians = 0.9f,
		.fled_meters = 60.0f, .looks_back = true
	},
	{
		.type_name = "wolf", .plural = "wolves", .hunts = "hare",
		.go_seconds = { 8.0f, 25.0f }, .stand_seconds = { 2.0f, 7.0f }, .turn_share = 1.0f, .trot_share = 0.65f,
		.freeze_seconds = { 2.0f, 5.0f }, .leave_meters = 28.0f, .flee_meters = 9.0f, .known_seconds = 30.0f, .known_meters = 32.0f,
		.jink_radians = 0.15f, .jink_near_radians = 0.15f, .jink_seconds = { 1.0f, 2.5f }, .slow_turn_radians = 1.0f, .fled_meters = 60.0f,
		.dash_meters = 6.0f, .catch_meters = 1.05f, .eat_meters = { 0.45f, 0.75f }
	}
};

static float random_unit(game_t *game)
{
	uint32_t value = game->wild_random != 0 ? game->wild_random : 0x9e3779b9u;

	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	game->wild_random = value;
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

static float between(game_t *game, const float pair[2])
{
	return random_between(game, pair[0], pair[1]);
}

static const wild_kind_t *kind_of(const wild_mind_t *animal)
{
	return &KINDS[SDL_clamp(animal->kind, 0, (int)SDL_arraysize(KINDS) - 1)];
}

static void set_state(wild_mind_t *animal, wild_state_t state)
{
	animal->state = state;
	animal->state_seconds = 0.0f;
	animal->look_in = 0.0f;
	animal->back_seconds = 0.0f;
	if (state != WILD_STALK && state != WILD_CHASE && state != WILD_EAT)
	{
		animal->prey_id = 0;
	}
}

static wild_mind_t *mind_of(game_t *game, uint32_t actor_id)
{
	for (int i = 0; i < game->wild_count; i++)
	{
		if (game->wild[i].actor_id == actor_id)
		{
			return &game->wild[i];
		}
	}
	return NULL;
}

// ---------------------------------------------------------------------------
// Its way

// How much it has been where a way leads (0..1)
static float been_there(const wild_mind_t *animal, float x, float z)
{
	float nearest = PLACE_NEAR_METERS;

	// (the latest is where it is now)
	for (uint32_t i = 2; i <= PLACES_MINDED && i <= animal->place_count; i++)
	{
		const float *place = animal->places[(animal->place_count - i) % GAME_WILD_PLACES];

		nearest = SDL_min(nearest, distance_2d(x, z, place[0], place[1]));
	}
	return 1.0f - nearest / PLACE_NEAR_METERS;
}

// Something in its way: the best way round it, looked for to either side;
// how far it is free that way. Below 0: nowhere to go
static float way_round(wild_mind_t *animal, potop_t *potop, const potop_actor_info_t *actor, float wanted, float look, float *heading_out)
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

		reaches[i] = potop_actor_heading_reach(potop, animal->actor_id, heading, look, false);
		scores[i] = 1.4f * reaches[i] / look + 0.8f * SDL_cosf(off) - 0.2f * SDL_fabsf(wrap_radians(heading - actor->yaw_radians)) / SDL_PI_F
			+ (animal->side != 0 && (float)animal->side == side ? 0.4f : 0.0f)
			- 0.7f * been_there(animal, actor->x + SDL_sinf(heading) * to, actor->z + SDL_cosf(heading) * to);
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
		reach = potop_actor_heading_reach(potop, animal->actor_id, wrap_radians(wanted + (best % 2 == 0 ? 1.0f : -1.0f) * ROUND_DEGREES[best / 2] * SDL_PI_F / 180.0f),
			SDL_min(look, reaches[best]), true);
		if (reach >= ROUND_ROOM_METERS)
		{
			animal->side = best % 2 == 0 ? 1 : -1;
			animal->side_seconds = ROUND_SIDE_SECONDS;
			*heading_out = wrap_radians(wanted + (float)animal->side * ROUND_DEGREES[best / 2] * SDL_PI_F / 180.0f);
			if (ROUND_DEGREES[best / 2] >= BACK_DEGREES)
			{
				animal->back_seconds = BACK_SECONDS;
			}
			return reach;
		}
		scores[best] = -1e9f;
	}
	return -1.0f;
}

// Caught, again: in something, or shut in. The one time a way is searched
// for, out of there; false: none
static bool way_out(wild_mind_t *animal, potop_t *potop, const potop_actor_info_t *actor, float wanted)
{
	for (int i = 0; i < 4; i++)
	{
		float heading = wanted + (float)i * 0.5f * SDL_PI_F;
		float x;
		float z;

		if (potop_actor_stand_near(potop, animal->actor_id, actor->x + SDL_sinf(heading) * OUT_METERS, actor->z + SDL_cosf(heading) * OUT_METERS, OUT_NEAR_METERS, &x, &z))
		{
			potop_actor_set_effort(potop, animal->actor_id, POTOP_EFFORT_ERRAND);
			if (potop_actor_go_to(potop, animal->actor_id, x, z))
			{
				animal->path_seconds = OUT_SECONDS;
				return true;
			}
		}
	}
	return false;
}

// On, the way it means to go, or round what is there; at a pace at the most
static void go(wild_mind_t *animal, game_t *game, potop_t *potop, const potop_actor_info_t *actor, float wanted, int pace, float look, float seconds)
{
	float reach;
	float turn;
	bool caught;

	// (getting out by a way searched for)
	animal->path_seconds -= seconds;
	if (animal->path_seconds > 0.0f && actor->moving)
	{
		return;
	}
	animal->path_seconds = 0.0f;
	animal->side_seconds -= seconds;
	animal->back_seconds -= seconds;
	if (animal->side_seconds <= 0.0f)
	{
		animal->side = 0;
	}
	// (out of a dead end: not at once back in)
	if (animal->back_seconds > 0.0f)
	{
		wanted = animal->going;
	}
	// (it means to go and does not: caught by its side on something its one
	// ray goes past. Its whole body looked at, and off to the side)
	animal->still_seconds += seconds;
	// (coming round on the spot is getting on too)
	if (SDL_fabsf(wrap_radians(actor->yaw_radians - animal->still_yaw)) > STILL_TURN_RADIANS)
	{
		animal->still_seconds = 0.0f;
		animal->still_yaw = actor->yaw_radians;
	}
	if (distance_2d(actor->x, actor->z, animal->still_x, animal->still_z) > STILL_METERS)
	{
		animal->still_seconds = 0.0f;
		animal->still_x = actor->x;
		animal->still_z = actor->z;
		animal->caught = animal->caught > 0 && distance_2d(actor->x, actor->z, animal->caught_x, animal->caught_z) > 1.5f ? 0 : animal->caught;
	}
	caught = animal->still_seconds > (animal->caught_seconds > 0.0f ? animal->caught_seconds : STILL_SECONDS);
	if (caught)
	{
		animal->still_seconds = 0.0f;
		animal->caught++;
		animal->caught_x = actor->x;
		animal->caught_z = actor->z;
		game_trace_event(game, potop, animal->actor_id, "wild_caught");
		if (animal->caught > 1 && way_out(animal, potop, actor, wanted))
		{
			return;
		}
	}
	reach = caught ? 0.0f : potop_actor_heading_reach(potop, animal->actor_id, wanted, look, false);
	animal->going = wanted;
	if (reach < look)
	{
		float round;
		float round_reach = way_round(animal, potop, actor, wanted, look, &round);

		if (round_reach > 0.0f)
		{
			animal->going = round;
			reach = round_reach;
			if (caught)
			{
				animal->back_seconds = BACK_SECONDS;
			}
			game_trace_event(game, potop, animal->actor_id, "wild_round");
		}
		else
		{
			// (nowhere: round on the spot, to look again)
			animal->going = wrap_radians(actor->yaw_radians + 1.5f * (animal->side != 0 ? (float)animal->side : 1.0f));
			potop_actor_wander(potop, animal->actor_id, animal->going, 0.0f);
			return;
		}
	}
	// (no faster than it can see its way, nor than its turn is made at)
	turn = SDL_fabsf(wrap_radians(animal->going - actor->yaw_radians));
	// (off in a hurry the other way: round on the spot first, not in an arc
	// at a walk)
	if (pace == POTOP_PACE_RUN && turn > ABOUT_RADIANS)
	{
		potop_actor_wander(potop, animal->actor_id, animal->going, 0.0f);
		return;
	}
	if (pace == POTOP_PACE_RUN && (turn > animal->slow_turn_radians || reach < SDL_min(3.0f, look)))
	{
		pace = POTOP_PACE_TROT;
	}
	if (pace == POTOP_PACE_TROT && (turn > 2.0f || reach < 1.2f))
	{
		pace = POTOP_PACE_WALK;
	}
	potop_actor_set_pace(potop, animal->actor_id, pace);
	potop_actor_wander(potop, animal->actor_id, animal->going, 1.0f);
}

// Where it has been, noted now and then
static void note_place(wild_mind_t *animal, const potop_actor_info_t *actor, float seconds)
{
	animal->place_in -= seconds;
	if (animal->place_in <= 0.0f)
	{
		animal->place_in = PLACE_SECONDS;
		animal->places[animal->place_count % GAME_WILD_PLACES][0] = actor->x;
		animal->places[animal->place_count % GAME_WILD_PLACES][1] = actor->z;
		animal->place_count++;
	}
}

void game_wild_legs_begin(wild_mind_t *legs, const potop_actor_info_t *actor, float slow_turn_radians)
{
	SDL_zerop(legs);
	legs->actor_id = actor->id;
	legs->slow_turn_radians = slow_turn_radians;
	legs->heading = actor->yaw_radians;
	legs->going = actor->yaw_radians;
	legs->still_x = actor->x;
	legs->still_z = actor->z;
	for (int k = 0; k < GAME_WILD_PLACES; k++)
	{
		legs->places[k][0] = -1e6f;
	}
}

void game_wild_go(wild_mind_t *legs, game_t *game, potop_t *potop, const potop_actor_info_t *actor, float wanted, int pace, float look, float seconds)
{
	note_place(legs, actor, seconds);
	go(legs, game, potop, actor, wrap_radians(wanted), pace, look, seconds);
}

static void stand(wild_mind_t *animal, potop_t *potop)
{
	// (its mouth off the grass at once)
	if (animal->doing == WILD_FEED)
	{
		potop_actor_play(potop, animal->actor_id, "idle");
	}
	animal->doing = WILD_STAND;
	potop_actor_stop(potop, animal->actor_id);
	potop_actor_set_pace(potop, animal->actor_id, POTOP_PACE_WALK);
}

// ---------------------------------------------------------------------------
// Its mind

static float away_from_threat(const wild_mind_t *animal, const potop_actor_info_t *actor)
{
	return SDL_atan2f(actor->x - animal->threat_x, actor->z - animal->threat_z);
}

static void freeze(wild_mind_t *animal, game_t *game, potop_t *potop, float x, float z, float least, float most)
{
	stand(animal, potop);
	potop_actor_look_at(potop, animal->actor_id, x, z);
	animal->has_threat = true;
	animal->threat_x = x;
	animal->threat_z = z;
	set_state(animal, WILD_FREEZE);
	animal->state_most = random_between(game, least, most);
}

static void leave(wild_mind_t *animal, game_t *game, potop_t *potop, const potop_actor_info_t *actor)
{
	potop_actor_stop_looking(potop, animal->actor_id);
	animal->doing = WILD_GO;
	animal->heading = wrap_radians(away_from_threat(animal, actor) + random_between(game, -0.6f, 0.6f));
	set_state(animal, WILD_LEAVE);
	animal->state_most = random_between(game, LEAVE_SECONDS_LEAST, LEAVE_SECONDS_MOST);
}

static void flee(wild_mind_t *animal, game_t *game, potop_t *potop, float x, float z)
{
	potop_actor_stop_looking(potop, animal->actor_id);
	animal->doing = WILD_GO;
	animal->has_threat = true;
	animal->threat_x = x;
	animal->threat_z = z;
	set_state(animal, WILD_FLEE);
	animal->jink = random_unit(game) < 0.5f ? 1.0f : -1.0f;
	// (straight off first)
	animal->drift_in = kind_of(animal)->jink_seconds[0];
}

// What it heard since it last listened: the nearest; true if anything
static bool listen(wild_mind_t *animal, potop_t *potop, const potop_actor_info_t *actor, double now, potop_noise_t *heard_out)
{
	potop_noise_t noises[16];
	int count = potop_noises_heard(potop, actor->x, actor->y + 0.3f, actor->z, animal->heard_until, noises, 16);
	float nearest = 1e30f;

	animal->heard_until = now;
	for (int i = 0; i < count; i++)
	{
		float distance = distance_2d(actor->x, actor->z, noises[i].x, noises[i].z);

		if (noises[i].source != animal->actor_id && distance < noises[i].radius_meters && distance < nearest)
		{
			nearest = distance;
			*heard_out = noises[i];
		}
	}
	return nearest < 1e30f;
}

// Back to its own business: standing, or on
static void roam(wild_mind_t *animal, game_t *game, potop_t *potop, bool standing)
{
	animal->has_threat = false;
	if (standing)
	{
		stand(animal, potop);
		animal->spell_seconds = random_between(game, 0.5f, 2.5f);
	}
	else
	{
		animal->doing = WILD_GO;
		animal->trotting = true;
		animal->spell_seconds = between(game, kind_of(animal)->go_seconds);
	}
	set_state(animal, WILD_ROAM);
}

// The nearest animal it fears, looked for now and then: hunter_id (0: none)
static void watch(wild_mind_t *animal, potop_t *potop, const potop_actor_info_t *actor, float seconds)
{
	const wild_kind_t *kind = kind_of(animal);
	uint32_t near[32];
	uint32_t before;
	int count;

	animal->watch_in -= seconds;
	if (kind->fears[0] == NULL || animal->watch_in > 0.0f)
	{
		return;
	}
	animal->watch_in = WATCH_SECONDS;
	before = animal->hunter_id;
	animal->hunter_id = 0;
	count = potop_actors_near(potop, actor->x, actor->z, WATCH_METERS, near, (int)SDL_arraysize(near));
	for (int i = 0; i < count && animal->hunter_id == 0; i++)
	{
		potop_actor_info_t other;

		if (near[i] == animal->actor_id || !potop_actor_get(potop, near[i], &other) || other.dead)
		{
			continue;
		}
		for (int k = 0; k < (int)SDL_arraysize(kind->fears) && kind->fears[k] != NULL; k++)
		{
			animal->hunter_id = SDL_strcmp(other.type_name, kind->fears[k]) == 0 ? near[i] : animal->hunter_id;
		}
	}
	// (another one than the last, or none: how fast it comes is not known)
	if (animal->hunter_id != before)
	{
		animal->hunter_meters = -1.0f;
		animal->suspicion = 0.0f;
	}
}

// Whether it has its prey: by its scent, stalking; by its eyes at a run
static bool senses_prey(const wild_mind_t *animal, potop_t *potop, const potop_actor_info_t *actor, const potop_actor_info_t *prey, bool by_scent)
{
	return (by_scent && distance_2d(actor->x, actor->z, prey->x, prey->z) < PREY_METERS)
		|| potop_actor_sight(potop, animal->actor_id, prey->x, prey->y + PREY_HEAD_METERS, prey->z, PREY_VISIBILITY) > 0.0f;
}

static void give_up(wild_mind_t *animal, game_t *game, potop_t *potop, double now)
{
	game_trace_event(game, potop, animal->actor_id, "wild_gave_up");
	animal->hunts_at = now + between(game, BREATH_SECONDS);
	potop_actor_stop_looking(potop, animal->actor_id);
	roam(animal, game, potop, true);
}

// The hunt: prey looked for; the one it has found looked at, lost, given up.
// (what it sees between while the physics steps is nothing: not then)
static void hunt(wild_mind_t *animal, game_t *game, potop_t *potop, const potop_actor_info_t *actor, float seconds, double now)
{
	const wild_kind_t *kind = kind_of(animal);
	potop_actor_info_t prey;
	const wild_mind_t *mind;
	float meters;

	if (kind->hunts == NULL)
	{
		return;
	}
	animal->prey_in -= seconds;
	animal->pounce_in -= seconds;
	// (watching the player from far enough, or leaving: a hare is worth more)
	if (animal->state == WILD_ROAM || animal->state == WILD_FREEZE || animal->state == WILD_LEAVE)
	{
		uint32_t near[96];
		int count;

		if (now < animal->hunts_at || animal->prey_in > 0.0f || (animal->has_threat && animal->threat_id == 0 && animal->player_meters < HUNTING_MINDS_METERS + 1.0f))
		{
			return;
		}
		animal->prey_in = PREY_LOOK_SECONDS;
		count = potop_actors_near(potop, actor->x, actor->z, PREY_METERS, near, (int)SDL_arraysize(near));
		for (int i = 0; i < count; i++)
		{
			if (!potop_actor_get(potop, near[i], &prey) || prey.dead || SDL_strcmp(prey.type_name, kind->hunts) != 0)
			{
				continue;
			}
			// (the nearest one)
			animal->prey_id = near[i];
			animal->prey_x = prey.x;
			animal->prey_z = prey.z;
			animal->unseen_seconds = 0.0f;
			animal->pounce_in = 0.0f;
			animal->wait_seconds = 0.0f;
			potop_actor_stop_looking(potop, animal->actor_id);
			set_state(animal, WILD_STALK);
			game_trace_event(game, potop, animal->actor_id, "wild_stalks");
			return;
		}
		return;
	}
	if (animal->state != WILD_STALK && animal->state != WILD_CHASE)
	{
		return;
	}
	mind = mind_of(game, animal->prey_id);
	if (mind == NULL || !potop_actor_get(potop, animal->prey_id, &prey) || prey.dead)
	{
		// (gone, or another's)
		give_up(animal, game, potop, now);
		return;
	}
	animal->unseen_seconds += seconds;
	if (animal->prey_in <= 0.0f && potop_can_look(potop))
	{
		animal->prey_in = PREY_SEEN_SECONDS;
		// (at a run it goes by its eyes, or by the trail)
		if (senses_prey(animal, potop, actor, &prey, animal->state == WILD_STALK))
		{
			animal->unseen_seconds = 0.0f;
			animal->trail_next = mind->place_count;
		}
	}
	// (its eyes follow it between two looks)
	if (animal->unseen_seconds <= PREY_SEEN_SECONDS + 0.2f)
	{
		animal->prey_x = prey.x;
		animal->prey_z = prey.z;
	}
	meters = distance_2d(actor->x, actor->z, animal->prey_x, animal->prey_z);
	if (animal->state == WILD_STALK)
	{
		bool noticed = mind->threat_id == animal->actor_id && (mind->state == WILD_FREEZE || mind->state == WILD_FLEE);

		if (animal->unseen_seconds > UNSEEN_SECONDS_MOST || animal->state_seconds > STALK_SECONDS_MOST
			|| (animal->wait_seconds > STALK_WAIT_SECONDS && meters > STALK_WAIT_METERS))
		{
			give_up(animal, game, potop, now);
		}
		else if ((mind->state == WILD_FLEE && meters < CHASE_FROM_METERS) || meters < kind->dash_meters || (noticed && (meters < DASH_SEEN_METERS || animal->wait_seconds > STALK_WAIT_SECONDS)))
		{
			set_state(animal, WILD_CHASE);
			game_trace_event(game, potop, animal->actor_id, "wild_chases");
		}
	}
	else if (animal->unseen_seconds > UNSEEN_SECONDS_MOST || animal->state_seconds > CHASE_SECONDS_MOST || (animal->state_seconds > 3.0f && meters > CHASE_METERS_MOST))
	{
		give_up(animal, game, potop, now);
	}
}

// Its prey within reach: dead, and it is at it. Looked at each frame: at a
// run it is past it the next
static void catch_prey(wild_mind_t *animal, game_t *game, potop_t *potop)
{
	potop_actor_info_t actor;
	potop_actor_info_t prey;

	if (!potop_actor_get(potop, animal->actor_id, &actor) || actor.dead || !potop_actor_get(potop, animal->prey_id, &prey) || prey.dead
		|| distance_2d(actor.x, actor.z, prey.x, prey.z) > kind_of(animal)->catch_meters || SDL_fabsf(actor.y - prey.y) > 0.6f)
	{
		return;
	}
	if (!potop_actor_kill(potop, animal->prey_id) || !potop_actor_get(potop, animal->prey_id, &prey) || !prey.dead)
	{
		static bool told = false;

		if (!told)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "The %s's model has no clip 'die': a %s cannot catch it (make its .pact again: tools/potop_animal)", prey.type_name, actor.type_name);
			told = true;
		}
		return;
	}
	game_trace_event(game, potop, animal->actor_id, "wild_caught_prey");
	animal->prey_x = prey.x;
	animal->prey_z = prey.z;
	animal->doing = WILD_GO;
	set_state(animal, WILD_EAT);
}

static void think(wild_mind_t *animal, game_t *game, potop_t *potop, const potop_actor_info_t *actor, const potop_camera_info_t *camera, float seconds, double now)
{
	const wild_kind_t *kind = kind_of(animal);
	float who_x = camera->walker_x;
	float who_z = camera->walker_z;
	uint32_t who = 0;              // (0: the player)
	float meters = distance_2d(actor->x, actor->z, who_x, who_z);
	float closing = seconds > 0.0f ? (animal->player_meters - meters) / seconds : 0.0f;
	float sight = potop_actor_sees_player(potop, animal->actor_id);
	potop_noise_t noise = { 0 };
	bool heard = listen(animal, potop, actor, now, &noise);
	bool loud = heard && (noise.kind == POTOP_NOISE_SHOT || noise.kind == POTOP_NOISE_EXPLOSION);
	bool steps = heard && noise.kind == POTOP_NOISE_STEP;
	// (it need not see one who is as near as that, if there is a walker)
	bool aware = sight >= NOTICE_SIGHT || steps || (sight > 0.0f && meters < FEEL_METERS)
		|| (animal->state == WILD_FLEE && animal->has_threat && animal->threat_id == 0 && meters < CHASED_METERS);
	potop_actor_info_t hunter;

	animal->player_meters = meters;
	watch(animal, potop, actor, seconds);
	if (animal->hunter_id != 0 && potop_actor_get(potop, animal->hunter_id, &hunter) && !hunter.dead)
	{
		float hunter_meters = distance_2d(actor->x, actor->z, hunter.x, hunter.z);
		bool chased = animal->state == WILD_FLEE && animal->has_threat && animal->threat_id == animal->hunter_id;

		if (chased || hunter_meters < FEEL_METERS)
		{
			animal->suspicion = 1.0f;
		}
		else
		{
			const wild_mind_t *other = mind_of(game, animal->hunter_id);
			bool stalked = other != NULL && other->state == WILD_STALK;
			// (a fox that does not stir is not made out: forgotten)
			float shown = !stalked ? 1.0f : other->doing == WILD_STAND ? 0.0f : other->trotting ? NOTICE_TROTTING : NOTICE_STALKED;
			float seen = potop_actor_sight(potop, animal->actor_id, hunter.x, hunter.y + 0.3f, hunter.z, 1.0f);

			animal->suspicion += seconds * (seen * shown > 0.0f ? seen * shown * NOTICE_A_SECOND
				* (animal->state == WILD_ROAM && animal->doing == WILD_FEED ? NOTICE_FEEDING : 1.0f) : -NOTICE_FORGOTTEN);
			animal->suspicion = SDL_clamp(animal->suspicion, 0.0f, 1.0f);
		}
		// (the nearer of the two)
		if ((!aware || hunter_meters < meters) && animal->suspicion >= 1.0f)
		{
			closing = seconds > 0.0f && animal->hunter_meters >= 0.0f ? (animal->hunter_meters - hunter_meters) / seconds : 0.0f;
			aware = true;
			steps = false;
			who = animal->hunter_id;
			who_x = hunter.x;
			who_z = hunter.z;
			meters = hunter_meters;
		}
		animal->hunter_meters = hunter_meters;
	}
	// (its own running at them is no rush of theirs; nor is the first look)
	if (animal->state == WILD_ROAM || animal->state == WILD_LEAVE || animal->state == WILD_STALK || animal->state == WILD_CHASE)
	{
		closing -= animal->state == WILD_CHASE ? 6.0f : actor->moving || actor->wandering ? 1.5f : 0.0f;
	}
	if (aware)
	{
		animal->has_threat = true;
		animal->threat_id = who;
		animal->threat_x = who_x;
		animal->threat_z = who_z;
	}
	if (loud)
	{
		animal->threat_id = 0;
		flee(animal, game, potop, noise.x, noise.z);
		return;
	}
	if (animal->state != WILD_FLEE && aware && (meters < (who != 0 ? SDL_max(kind->flee_meters, kind->flee_feared_meters) : kind->flee_meters) || (meters < RUSH_METERS && closing > RUSH_METERS_PER_SECOND)))
	{
		flee(animal, game, potop, who_x, who_z);
		return;
	}
	switch (animal->state)
	{
		case WILD_STALK:
		case WILD_EAT:
			if (aware && meters < HUNTING_MINDS_METERS)
			{
				freeze(animal, game, potop, who_x, who_z, kind->freeze_seconds[0], kind->freeze_seconds[1]);
			}
			break;
		case WILD_ROAM:
			if (aware && (now >= animal->knows_until || meters < kind->known_meters))
			{
				freeze(animal, game, potop, who_x, who_z, kind->freeze_seconds[0], kind->freeze_seconds[1]);
			}
			else if (heard && !steps && noise.kind != POTOP_NOISE_STEP)
			{
				freeze(animal, game, potop, noise.x, noise.z, kind->freeze_seconds[0], kind->freeze_seconds[1]);
			}
			break;
		case WILD_FREEZE:
			if (aware)
			{
				potop_actor_look_at(potop, animal->actor_id, who_x, who_z);
			}
			if ((aware && meters < kind->leave_meters && animal->state_seconds > 0.6f) || animal->state_seconds > animal->state_most)
			{
				if (aware)
				{
					animal->knows_until = now + kind->known_seconds;
				}
				if (kind->leave_meters > 0.0f)
				{
					leave(animal, game, potop, actor);
				}
				else if (!aware || meters >= kind->known_meters)
				{
					potop_actor_stop_looking(potop, animal->actor_id);
					roam(animal, game, potop, true);
				}
			}
			break;
		case WILD_LEAVE:
			if (animal->state_seconds > animal->state_most)
			{
				if (aware && meters < kind->leave_meters)
				{
					// (followed: on, no looking back)
					leave(animal, game, potop, actor);
				}
				else if (now >= animal->knows_until && animal->has_threat)
				{
					// (a look back, once, then it is over)
					animal->knows_until = now + kind->known_seconds;
					freeze(animal, game, potop, animal->threat_x, animal->threat_z, kind->freeze_seconds[0], LOOK_BACK_SECONDS);
				}
				else
				{
					roam(animal, game, potop, false);
				}
			}
			break;
		case WILD_FLEE:
		{
			float threat_meters = distance_2d(actor->x, actor->z, animal->threat_x, animal->threat_z);

			if ((animal->state_seconds > FLED_SECONDS && threat_meters > kind->fled_meters) || animal->state_seconds > FLEE_SECONDS_MOST)
			{
				animal->knows_until = 0.0;
				if (kind->looks_back)
				{
					freeze(animal, game, potop, animal->threat_x, animal->threat_z, kind->freeze_seconds[0], kind->freeze_seconds[1]);
				}
				else
				{
					leave(animal, game, potop, actor);
				}
			}
			break;
		}
		case WILD_CHASE:
		case WILD_STATE_COUNT:
			break;
	}
	hunt(animal, game, potop, actor, seconds, now);
}

// Its next spell, about its own business
static void next_spell(wild_mind_t *animal, game_t *game, potop_t *potop, const potop_actor_info_t *actor)
{
	const wild_kind_t *kind = kind_of(animal);
	wild_doing_t before = animal->doing;
	bool feeds = before != WILD_FEED && random_unit(game) < kind->feed_share;

	potop_actor_stop_looking(potop, animal->actor_id);
	if (feeds)
	{
		stand(animal, potop);
		animal->doing = WILD_FEED;
		animal->eat_in = EAT_IN_SECONDS;
		animal->spell_seconds = between(game, kind->feed_seconds);
		return;
	}
	if (before == WILD_GO || (before == WILD_FEED && random_unit(game) >= kind->nibble_share))
	{
		stand(animal, potop);
		if (random_unit(game) < kind->turn_share)
		{
			float side = actor->yaw_radians + random_between(game, -1.6f, 1.6f);

			potop_actor_look_at(potop, animal->actor_id, actor->x + SDL_sinf(side) * 5.0f, actor->z + SDL_cosf(side) * 5.0f);
		}
		animal->spell_seconds = between(game, kind->stand_seconds);
		return;
	}
	animal->doing = WILD_GO;
	animal->trotting = before != WILD_FEED && random_unit(game) < kind->trot_share;
	animal->heading = wrap_radians(actor->yaw_radians + random_between(game, -0.5f, 0.5f));
	animal->spell_seconds = between(game, before == WILD_FEED ? kind->nibble_seconds : kind->go_seconds);
}

// What it does with its legs, by its state
static void act(wild_mind_t *animal, game_t *game, potop_t *potop, const potop_actor_info_t *actor, float seconds)
{
	switch (animal->state)
	{
		case WILD_ROAM:
			animal->spell_seconds -= seconds;
			if (animal->spell_seconds <= 0.0f)
			{
				next_spell(animal, game, potop, actor);
			}
			if (animal->doing != WILD_GO)
			{
				// (its last step made first, or that would go on over it; a
				// model without the clip only stands)
				if (animal->doing == WILD_FEED && animal->eat_in > 0.0f)
				{
					animal->eat_in -= seconds;
					if (animal->eat_in <= 0.0f)
					{
						potop_actor_play(potop, animal->actor_id, "eat");
					}
				}
				return;
			}
			animal->drift_in -= seconds;
			if (animal->drift_in <= 0.0f)
			{
				animal->drift_in = random_between(game, 1.0f, 2.5f);
				// (from where it goes now: round something, it does not come
				// back to the old way)
				animal->heading = wrap_radians(animal->going + random_between(game, -DRIFT_RADIANS, DRIFT_RADIANS));
			}
			go(animal, game, potop, actor, animal->heading, animal->trotting ? POTOP_PACE_TROT : POTOP_PACE_WALK, LOOK_METERS[WILD_ROAM], seconds);
			break;
		case WILD_FREEZE:
			break;
		case WILD_LEAVE:
			go(animal, game, potop, actor, animal->heading, POTOP_PACE_TROT, LOOK_METERS[WILD_LEAVE], seconds);
			break;
		case WILD_FLEE:
			animal->drift_in -= seconds;
			if (animal->drift_in <= 0.0f)
			{
				// (now to one side, now to the other, not to be guessed)
				animal->jink = random_unit(game) < 0.75f ? -animal->jink : animal->jink;
				animal->drift_in = between(game, kind_of(animal)->jink_seconds);
			}
			animal->heading = away_from_threat(animal, actor);
			if (animal->state_seconds > kind_of(animal)->jink_seconds[0])
			{
				bool near = distance_2d(actor->x, actor->z, animal->threat_x, animal->threat_z) < kind_of(animal)->jink_near_meters;

				animal->heading = wrap_radians(animal->heading + animal->jink * (near ? kind_of(animal)->jink_near_radians : kind_of(animal)->jink_radians));
			}
			go(animal, game, potop, actor, animal->heading, POTOP_PACE_RUN, LOOK_METERS[WILD_FLEE], seconds);
			break;
		case WILD_STALK:
		{
			float meters = distance_2d(actor->x, actor->z, animal->prey_x, animal->prey_z);
			const wild_mind_t *mind = mind_of(game, animal->prey_id);

			animal->heading = SDL_atan2f(animal->prey_x - actor->x, animal->prey_z - actor->z);
			// (it looks up: not a hair moves)
			if (mind != NULL && mind->state == WILD_FREEZE && mind->threat_id == animal->actor_id)
			{
				if (animal->doing == WILD_GO)
				{
					stand(animal, potop);
				}
				animal->wait_seconds += seconds;
				return;
			}
			animal->wait_seconds = 0.0f;
			animal->doing = WILD_GO;
			animal->trotting = meters > STALK_TROT_METERS;
			go(animal, game, potop, actor, animal->heading, animal->trotting ? POTOP_PACE_TROT : POTOP_PACE_WALK, SDL_min(LOOK_METERS[WILD_STALK], meters), seconds);
			break;
		}
		case WILD_CHASE:
		{
			float x = animal->prey_x;
			float z = animal->prey_z;
			float meters;
			const wild_mind_t *mind = mind_of(game, animal->prey_id);

			// Out of sight: to where it was last, then on from one to the
			// next of the places it went through since
			if (animal->unseen_seconds > PREY_SEEN_SECONDS + 0.2f && distance_2d(actor->x, actor->z, x, z) < TRAIL_REACHED_METERS && mind != NULL)
			{
				if (mind->place_count - animal->trail_next > GAME_WILD_PLACES)
				{
					animal->trail_next = mind->place_count - GAME_WILD_PLACES;
				}
				while (animal->trail_next != mind->place_count && distance_2d(actor->x, actor->z, x, z) < TRAIL_REACHED_METERS)
				{
					x = animal->prey_x = mind->places[animal->trail_next % GAME_WILD_PLACES][0];
					z = animal->prey_z = mind->places[animal->trail_next % GAME_WILD_PLACES][1];
					animal->trail_next++;
				}
			}
			meters = distance_2d(actor->x, actor->z, x, z);
			animal->doing = WILD_GO;
			animal->heading = SDL_atan2f(x - actor->x, z - actor->z);
			if (animal->unseen_seconds < 0.5f && animal->pounce_in <= 0.0f && meters > kind_of(animal)->pounce_meters[0] && meters < kind_of(animal)->pounce_meters[1]
				&& SDL_fabsf(wrap_radians(animal->heading - actor->yaw_radians)) < 0.3f)
			{
				animal->pounce_in = POUNCE_SECONDS;
				potop_actor_leap(potop, animal->actor_id);
			}
			go(animal, game, potop, actor, animal->heading, POTOP_PACE_RUN, SDL_clamp(meters, 1.0f, LOOK_METERS[WILD_CHASE]), seconds);
			break;
		}
		case WILD_EAT:
		{
			float meters = distance_2d(actor->x, actor->z, animal->prey_x, animal->prey_z);

			if (animal->state_seconds > EAT_SECONDS)
			{
				potop_actor_stop_looking(potop, animal->actor_id);
				roam(animal, game, potop, true);
			}
			// (over it: a step back, or its mouth is past it)
			else if (animal->doing == WILD_GO && meters < kind_of(animal)->eat_meters[0] && animal->state_seconds < EAT_GET_THERE_SECONDS)
			{
				potop_actor_set_pace(potop, animal->actor_id, POTOP_PACE_WALK);
				potop_actor_wander(potop, animal->actor_id, actor->yaw_radians, -0.6f);
			}
			// (past it as it caught it: back to it; not to be got to: here)
			else if (animal->doing == WILD_GO && meters > kind_of(animal)->eat_meters[1] && animal->state_seconds < EAT_GET_THERE_SECONDS)
			{
				float heading = SDL_atan2f(animal->prey_x - actor->x, animal->prey_z - actor->z);

				// (turned to it first: it is nearer than an arc of its walk is
				// wide, it would go round and round it)
				if (SDL_fabsf(wrap_radians(heading - actor->yaw_radians)) > 0.3f)
				{
					potop_actor_set_pace(potop, animal->actor_id, POTOP_PACE_WALK);
					potop_actor_wander(potop, animal->actor_id, heading, 0.0f);
				}
				else
				{
					go(animal, game, potop, actor, heading, meters > EAT_TROT_METERS ? POTOP_PACE_TROT : POTOP_PACE_WALK, SDL_clamp(meters, 0.5f, LOOK_METERS[WILD_EAT]), seconds);
				}
			}
			else if (animal->doing == WILD_GO)
			{
				stand(animal, potop);
				potop_actor_look_at(potop, animal->actor_id, animal->prey_x, animal->prey_z);
				animal->doing = WILD_FEED;
				animal->eat_in = 1.0f;
			}
			// (it only went past it, braking: back to it)
			else if (animal->doing == WILD_FEED && animal->eat_in > 0.0f && meters > kind_of(animal)->eat_meters[1] + 0.1f && animal->state_seconds < EAT_GET_THERE_SECONDS)
			{
				potop_actor_stop_looking(potop, animal->actor_id);
				animal->doing = WILD_GO;
			}
			else if (animal->doing == WILD_FEED && animal->eat_in > 0.0f)
			{
				animal->eat_in -= seconds;
				if (animal->eat_in <= 0.0f)
				{
					potop_actor_stop_looking(potop, animal->actor_id);
					potop_actor_play(potop, animal->actor_id, "eat");
				}
			}
			break;
		}
		case WILD_STATE_COUNT:
			break;
	}
}

void game_wild_hurt(game_t *game, potop_t *potop, uint32_t actor_id)
{
	potop_camera_info_t camera;

	potop_camera_get(potop, &camera);
	for (int i = 0; i < game->wild_count; i++)
	{
		if (game->wild[i].actor_id == actor_id)
		{
			flee(&game->wild[i], game, potop, camera.walker_x, camera.walker_z);
		}
	}
}

// The animals there are now: a mind for each new one, none for the dead and
// gone
static void count_wild(game_t *game, potop_t *potop, const potop_camera_info_t *camera)
{
	static uint32_t ids[2048];
	int count = potop_actors_near(potop, camera->eye_x, camera->eye_z, 2.0f * potop_world_extent_meters(potop), ids, (int)SDL_arraysize(ids));
	int kept = 0;

	for (int i = 0; i < game->wild_count; i++)
	{
		potop_actor_info_t actor;

		if (potop_actor_get(potop, game->wild[i].actor_id, &actor) && !actor.dead)
		{
			game->wild[kept++] = game->wild[i];
		}
	}
	game->wild_count = kept;
	for (int i = 0; i < count && game->wild_count < GAME_WILD_MAX; i++)
	{
		potop_actor_info_t actor;
		int kind = -1;
		wild_mind_t *animal;
		bool known = false;

		// (a named one is someone: a game's own)
		if (!potop_actor_get(potop, ids[i], &actor) || actor.dead || actor.name[0] != '\0')
		{
			continue;
		}
		for (int k = 0; k < (int)SDL_arraysize(KINDS); k++)
		{
			kind = SDL_strcmp(actor.type_name, KINDS[k].type_name) == 0 ? k : kind;
		}
		if (kind < 0)
		{
			continue;
		}
		for (int k = 0; k < kept && !known; k++)
		{
			known = game->wild[k].actor_id == ids[i];
		}
		if (known)
		{
			continue;
		}
		animal = &game->wild[game->wild_count++];
		game_wild_legs_begin(animal, &actor, KINDS[kind].slow_turn_radians);
		animal->state = WILD_ROAM;
		animal->kind = kind;
		animal->doing = WILD_STAND;
		animal->spell_seconds = random_between(game, 0.5f, 5.0f);
		animal->watch_in = random_between(game, 0.0f, WATCH_SECONDS);
		animal->hunter_meters = -1.0f;
		animal->player_meters = distance_2d(actor.x, actor.z, camera->walker_x, camera->walker_z);
		animal->think_in = random_between(game, 0.0f, THINK_SECONDS);
		animal->look_in = random_between(game, 0.0f, LOOK_SECONDS[WILD_ROAM]);
		animal->heard_until = potop_world_time(potop);
	}
}

void game_update_wild(game_t *game, potop_t *potop, float seconds)
{
	uint64_t start = SDL_GetPerformanceCounter();
	potop_camera_info_t camera;
	double now = potop_world_time(potop);
	bool can_look = potop_can_look(potop);

	potop_camera_get(potop, &camera);
	game->wild_count_seconds -= seconds;
	if (game->wild_count_seconds <= 0.0f)
	{
		game->wild_count_seconds = 1.0f;
		count_wild(game, potop, &camera);
	}
	for (int i = 0; i < game->wild_count; i++)
	{
		wild_mind_t *animal = &game->wild[i];
		float slower = animal->player_meters > FAR_METERS ? FAR_SLOWER : 1.0f;
		potop_actor_info_t actor;

		animal->state_seconds += seconds;
		animal->think_in -= seconds;
		animal->look_in -= seconds;
		animal->unthought_seconds += seconds;
		if (animal->state == WILD_CHASE)
		{
			catch_prey(animal, game, potop);
		}
		if ((animal->think_in > 0.0f && animal->look_in > 0.0f) || !potop_actor_get(potop, animal->actor_id, &actor) || actor.dead)
		{
			continue;
		}
		if (animal->think_in <= 0.0f)
		{
			think(animal, game, potop, &actor, &camera, animal->unthought_seconds, now);
			animal->think_in = (THINK_SECONDS + random_between(game, 0.0f, 0.05f)) * slower;
			animal->unthought_seconds = 0.0f;
		}
		// (not now: it goes on as it goes, and looks the next frame)
		if (animal->look_in <= 0.0f && can_look)
		{
			float every = LOOK_SECONDS[animal->state] * slower;

			note_place(animal, &actor, every);
			act(animal, game, potop, &actor, every);
			animal->look_in = every;
		}
	}
	{
		float milliseconds = 1000.0f * (float)(SDL_GetPerformanceCounter() - start) / (float)SDL_GetPerformanceFrequency();

		game->wild_milliseconds += (milliseconds - game->wild_milliseconds) * 0.05f;
	}
}

// foxes, hares, wolves: what each is about (the first twenty); run: all of them off,
// away from the player; leap: the same, and a leap as soon as they are at a
// run
static void wild_command(game_t *game, int kind, const char *arguments)
{
	bool leap = SDL_strstr(arguments, "leap") != NULL;
	bool run = leap || SDL_strstr(arguments, "run") != NULL;
	potop_camera_info_t camera;
	int cannot = 0;
	int count = 0;

	potop_camera_get(game->potop, &camera);
	for (int i = 0; i < game->wild_count; i++)
	{
		static const char *const doings[] = { "standing", "going", "feeding" };
		wild_mind_t *animal = &game->wild[i];

		if (animal->kind != kind)
		{
			continue;
		}
		count++;
		if (run)
		{
			// (already running: on, as it runs)
			if (animal->state != WILD_FLEE)
			{
				animal->threat_id = 0;
				flee(animal, game, game->potop, camera.walker_x, camera.walker_z);
			}
			if (leap && !potop_actor_leap(game->potop, animal->actor_id))
			{
				cannot++;
			}
		}
		else if (count <= 20)
		{
			SDL_Log("%s %u: %s%s%s for %.1f s, %.0f m from you, goes round by %s", KINDS[kind].type_name, animal->actor_id, game_wild_state_name(animal->state),
				animal->state == WILD_ROAM ? ", " : "", animal->state == WILD_ROAM ? doings[animal->doing] : "", animal->state_seconds, animal->player_meters,
				animal->side > 0 ? "its left" : animal->side < 0 ? "its right" : "neither side");
			if (KINDS[kind].hunts != NULL)
			{
				SDL_Log("    %s", animal->state == WILD_EAT ? "at its catch" : animal->prey_id != 0 ? "after a hare" : animal->hunts_at > potop_world_time(game->potop)
					? "getting its breath back" : "no hare within its reach, or someone too near it");
			}
		}
	}
	if (cannot > 0)
	{
		SDL_Log("%d of %d %s cannot leap: [%s] needs run_cycle_meters and leap_over_meters (all its lines: the %s.ini that "
			"tools/potop_animal writes beside the .pact)", cannot, count, KINDS[kind].plural, KINDS[kind].type_name, KINDS[kind].type_name);
	}
	SDL_Log("%d %s%s", count, KINDS[kind].plural, leap ? " off, to leap" : run ? " off" : "");
}

static void foxes_command(void *user, const char *arguments)
{
	wild_command(user, 0, arguments);
}

static void hares_command(void *user, const char *arguments)
{
	wild_command(user, 1, arguments);
}

static void wolves_command(void *user, const char *arguments)
{
	wild_command(user, 2, arguments);
}

void game_start_wild(game_t *game, potop_t *potop)
{
	game->potop = potop;
	potop_console_add_command(potop, "wolves", "wolves [run | leap]", "The same of the wolves", wolves_command, game);
	potop_console_add_command(potop, "foxes", "foxes [run | leap]", "What the foxes are about; run: off they go, away from you; leap: and they leap, over nothing", foxes_command, game);
	potop_console_add_command(potop, "hares", "hares [run | leap]", "What the hares are about; run and leap as with foxes", hares_command, game);
}

int game_wild_kind_count(void)
{
	return (int)SDL_arraysize(KINDS);
}

const char *game_wild_kind_name(int kind)
{
	return kind >= 0 && kind < (int)SDL_arraysize(KINDS) ? KINDS[kind].type_name : "?";
}

const char *game_wild_kind_plural(int kind)
{
	return kind >= 0 && kind < (int)SDL_arraysize(KINDS) ? KINDS[kind].plural : "?";
}

const char *game_wild_state_name(wild_state_t state)
{
	static const char *const names[WILD_STATE_COUNT] = { "roam", "freeze", "leave", "flee", "stalk", "chase", "eat" };

	return state >= 0 && state < WILD_STATE_COUNT ? names[state] : "?";
}
