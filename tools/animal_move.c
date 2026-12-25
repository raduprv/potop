// How an animal moves: see animal_move.h

#include <stdio.h>
#include <stdlib.h>

#include "animal_kind.h"

#define FULL_TURN (2.0f * ANIMAL_PI)
#define TURN_DEGREES 90.0f                 // turning on the spot, a cycle of its steps
#define LEG_STRETCH_MOST 0.995f            // of its bones' lengths: never quite straight
#define LEAN_SAMPLES 240                   // of a cycle: how far its feet can lean, and so many
#define LEAN_EASED 16                      // to either side eased into one

// A way of going: its steps, and what the body does over them. Phases are
// of its cycle; pairs are the front legs' and the hind legs'
typedef struct
{
	const char *name;
	float seconds;
	float meters;                          // gone in a cycle
	float turn_degrees;                    // turned in a cycle (to its left)
	bool still;                            // its feet stay where they are
	float shut;                            // its eyes: 1: closed
	bool blinks;                           // still: now and then
	bool intent;                           // still, and no looking about of its own (an act's, asleep)
	float touch[LEG_COUNT];                // when each foot comes down
	float duty[2];                         // how much of the cycle it is on the ground
	float ahead[2];                        // its place on the ground, ahead of where it stands
	float inward[2];                       // and nearer the middle line
	float lift[2];                         // how high it swings
	float late[2];                         // above 0: it hangs behind longer, then comes under quicker
	// The foot from the wrist (the hock) down, leaning over its toes
	// (radians): as it lands, half way, as it leaves, swinging, reaching
	float lean[2][5];
	float blade_swing[2];                  // the shoulder blade's part of the leg's swing (radians a meter)
	float height;                          // the body's, against standing
	float bob;                             // up and down, twice a cycle (once for a run)
	float bob_phase;
	int bob_times;
	float sway;                            // to the sides, once a cycle
	float roll;
	float twist;                           // the hips' turn against the shoulders', once a cycle
	float pitch;                           // nose up
	float rock;                            // nose up and down, once a cycle (a run's)
	float rock_phase;
	float arch;                            // the back's: rounded above 0
	float flex;                            // rounding and stretching, once a cycle (a run's)
	float flex_phase;
	float bend;                            // the back's, into its turn
	float neck_up;
	float head_up;
	float head_nod;                        // twice a cycle
	float tail_up;
	float tail_wave;
	int tail_times;                        // it swings to the sides so many times a cycle (0: once)
	float tail_loose;                      // up and down with the steps, so many times the fox's (0: as the fox's)
	float ears_back;
	float jaw;                             // open
	bool graze;                            // still: it nibbles, its mouth at the ground, up once a cycle to chew
} way_t;

// What a jump adds to it
typedef struct
{
	float height;
	float ahead;
	float pitch;
	float arch;
	float neck_up;
	float tail_up;
	float tuck[LEG_COUNT];                 // 1: the foot not on its step but drawn up to tuck_place
	vector_t tuck_place[LEG_COUNT];
	float tuck_lean[LEG_COUNT];
	bool led;                              // the feet lean as told, not as their steps (add_way)
	float leans[LEG_COUNT];
	float tail_lies;                       // 1: its end not hanging but along the ground, round to its left
	float look;                            // its neck and head round to its left, the body still
	bool folds;                            // its hooves go with the feet as those lie down, front ones back, hind ones ahead (tuck)
} extra_t;

// The bones in the model's space
typedef struct
{
	vector_t places[ANIMAL_BONES];
	turn_t turns[ANIMAL_BONES];
	float leans[LEG_COUNT];                // the feet's, as there was room for
	float overreach;
} posture_t;

static float to_radians(float degrees)
{
	return degrees * ANIMAL_PI / 180.0f;
}

static float wave(float phase)
{
	return sinf(phase * FULL_TURN);
}

static float wrapped(float phase)
{
	return phase - floorf(phase);
}

// A curve through points spread over 0 .. 1 at the places given, level at
// its ends' neighbors (Catmull-Rom's slopes)
static float curve_through(const float *at, const float *values, int count, float t)
{
	int k = 0;
	float width;
	float u;
	float slope_low;
	float slope_high;

	if (t <= at[0])
	{
		return values[0];
	}
	if (t >= at[count - 1])
	{
		return values[count - 1];
	}
	while (k < count - 2 && t > at[k + 1])
	{
		k++;
	}
	width = at[k + 1] - at[k];
	u = (t - at[k]) / width;
	slope_low = k > 0 ? (values[k + 1] - values[k - 1]) / (at[k + 1] - at[k - 1]) * width : 0.0f;
	slope_high = k + 2 < count ? (values[k + 2] - values[k]) / (at[k + 2] - at[k]) * width : 0.0f;
	return values[k] * (1.0f + 2.0f * u) * (1.0f - u) * (1.0f - u) + slope_low * u * (1.0f - u) * (1.0f - u)
		+ values[k + 1] * u * u * (3.0f - 2.0f * u) - slope_high * u * u * (1.0f - u);
}

// Where the body has got to after so many cycles: its place and its turn
static void body_way(const way_t *way, float cycles, vector_t *place_out, float *yaw_out)
{
	float yaw = to_radians(way->turn_degrees) * cycles;

	*yaw_out = yaw;
	if (fabsf(way->turn_degrees) < 0.01f)
	{
		*place_out = vector_of(0.0f, 0.0f, way->meters * cycles);
	}
	else
	{
		float radius = way->meters / to_radians(way->turn_degrees);

		*place_out = vector_of(radius * (1.0f - cosf(yaw)), 0.0f, radius * sinf(yaw));
	}
}

static bool is_front(int leg)
{
	return leg == LEG_FRONT_LEFT || leg == LEG_FRONT_RIGHT;
}

static float side_of(int leg)
{
	return leg == LEG_FRONT_LEFT || leg == LEG_HIND_LEFT ? 1.0f : -1.0f;
}

// A foot (its toes' joint) at a time of the cycle, from the body's root:
// on its place on the ground, or on the way from one to the next
static void step_foot(const animal_t *animal, const way_t *way, int leg, float phase, vector_t *place_out, float *yaw_out, float *lean_out,
	float *curl_out)
{
	int pair = is_front(leg) ? 0 : 1;
	vector_t home = animal->bones[leg_bone(leg, LEG_TOES)].place;
	const float *lean = way->lean[pair];
	float duty = way->duty[pair];
	float since;
	float landed;
	vector_t body;
	float body_yaw;
	vector_t from;
	float from_yaw;
	vector_t spot;

	*curl_out = 0.0f;
	if (way->still)
	{
		home.z += way->ahead[pair];
		*place_out = home;
		*yaw_out = 0.0f;
		*lean_out = 0.0f;
		return;
	}
	home.z += way->ahead[pair];
	home.x -= side_of(leg) * way->inward[pair];
	since = wrapped(phase - way->touch[leg]);
	landed = phase - since;
	body_way(way, phase, &body, &body_yaw);
	// Its place is under it half way through its time on the ground
	body_way(way, landed + 0.5f * duty, &from, &from_yaw);
	spot = vector_add(from, turn_vector(turn_about(0.0f, 1.0f, 0.0f, from_yaw), home));
	if (since < duty)
	{
		static const float at[3] = { 0.0f, 0.45f, 1.0f };
		const float values[3] = { lean[0], lean[1], lean[2] };

		*lean_out = curve_through(at, values, 3, since / duty);
	}
	else
	{
		static const float at[5] = { 0.0f, 0.35f, 0.70f, 0.90f, 1.0f };
		const float values[5] = { lean[2], lean[3], 0.45f * lean[3] + 0.55f * lean[4], lean[4], lean[0] };
		float t = (since - duty) / (1.0f - duty);
		vector_t to;
		float to_yaw;
		vector_t next;
		float amount = number_ease(powf(t, 1.0f + way->late[pair]));

		body_way(way, landed + 1.0f + 0.5f * duty, &to, &to_yaw);
		next = vector_add(to, turn_vector(turn_about(0.0f, 1.0f, 0.0f, to_yaw), home));
		spot = vector_mix(spot, next, amount);
		from_yaw += (to_yaw - from_yaw) * amount;
		// (highest a little before half way: snatched up, then reaching)
		spot.y += way->lift[pair] * powf(sinf(ANIMAL_PI * powf(t, 0.85f)), 1.1f);
		*lean_out = curve_through(at, values, 5, t);
		*curl_out = 0.9f * sinf(ANIMAL_PI * powf(t, 0.7f));
	}
	*place_out = turn_vector(turn_about(0.0f, 1.0f, 0.0f, -body_yaw), vector_subtract(spot, body));
	*yaw_out = from_yaw - body_yaw;
}

// A bone put where its parent takes it, turned as asked
static void hang(const animal_t *animal, posture_t *posture, int bone, turn_t turn)
{
	int parent = animal->bones[bone].parent;

	posture->places[bone] = vector_add(posture->places[parent],
		turn_vector(posture->turns[parent], vector_subtract(animal->bones[bone].place, animal->bones[parent].place)));
	posture->turns[bone] = turn;
}

// From one direction to another as a hinge goes: round the axis first, what
// is left the shortest way (the shortest way alone, half round and more,
// turns the bone about itself: its inside out)
static turn_t turn_hinged(vector_t from, vector_t to, vector_t axis)
{
	vector_t a = vector_subtract(from, vector_scale(axis, vector_dot(from, axis)));
	vector_t b = vector_subtract(to, vector_scale(axis, vector_dot(to, axis)));
	turn_t first = turn_about(axis.x, axis.y, axis.z, atan2f(vector_dot(vector_cross(a, b), axis), vector_dot(a, b)));

	return turn_multiply(turn_between(turn_vector(first, from), to), first);
}

// A leg bent so its foot is there, its elbow back (its knee ahead)
static void bend_leg(const animal_t *animal, posture_t *posture, int leg, float blade_swing, vector_t toes, float yaw, float lean, float curl, bool led)
{
	const animal_bone_t *bones = animal->bones;
	int blade = leg_bone(leg, LEG_BLADE);
	int upper = leg_bone(leg, LEG_UPPER);
	int lower = leg_bone(leg, LEG_LOWER);
	int foot = leg_bone(leg, LEG_FOOT);
	int toe = leg_bone(leg, LEG_TOES);
	turn_t foot_turn = turn_of(yaw, -lean, 0.0f);
	vector_t foot_place = vector_add(toes, turn_vector(foot_turn, vector_subtract(bones[foot].place, bones[toe].place)));
	vector_t upper_bone = vector_subtract(bones[lower].place, bones[upper].place);
	vector_t lower_bone = vector_subtract(bones[foot].place, bones[lower].place);
	float upper_length = vector_size(upper_bone);
	float lower_length = vector_size(lower_bone);
	float most = LEG_STRETCH_MOST * (upper_length + lower_length);
	float swing = number_clamp((foot_place.z - bones[foot].place.z) * blade_swing, -0.55f, 0.55f);
	turn_t parent_turn = posture->turns[bones[blade].parent];
	vector_t reach;
	vector_t direction;
	vector_t side;
	vector_t joint;
	turn_t turn;
	float distance;
	float along;

	hang(animal, posture, blade, turn_multiply(parent_turn, turn_about(1.0f, 0.0f, 0.0f, -swing)));
	hang(animal, posture, upper, posture->turns[blade]);
	reach = vector_subtract(foot_place, posture->places[upper]);
	distance = vector_size(reach);
	// (its foot tipped up less, till the leg has room and the hock is under
	// the hip; not through the ground)
	for (int step = 0; step < 60 && !led && !is_front(leg) && animal->kind->fold_least > 0.0f && lean > (toes.y > bones[toe].place.y + 0.015f ? -0.3f : 0.03f)
		&& (distance < animal->kind->fold_least * (upper_length + lower_length) || foot_place.y > posture->places[upper].y - 0.005f); step++)
	{
		lean -= 0.04f;
		foot_turn = turn_of(yaw, -lean, 0.0f);
		foot_place = vector_add(toes, turn_vector(foot_turn, vector_subtract(bones[foot].place, bones[toe].place)));
		reach = vector_subtract(foot_place, posture->places[upper]);
		distance = vector_size(reach);
	}
	// (still too high: the whole foot lower, down to the ground at most)
	if (!is_front(leg) && animal->kind->fold_least > 0.0f && foot_place.y > posture->places[upper].y - 0.05f)
	{
		foot_place.y = fmaxf(posture->places[upper].y - 0.05f, foot_place.y - fmaxf(toes.y - bones[toe].place.y, 0.0f));
		reach = vector_subtract(foot_place, posture->places[upper]);
		distance = vector_size(reach);
	}
	if (distance > most)
	{
		posture->overreach = fmaxf(posture->overreach, distance - most);
		foot_place = vector_add(posture->places[upper], vector_scale(reach, most / distance));
		reach = vector_subtract(foot_place, posture->places[upper]);
		distance = most;
	}
	direction = vector_unit(reach);
	along = (upper_length * upper_length + distance * distance - lower_length * lower_length) / (2.0f * distance);
	// (long legs stretched out behind: the knee down and ahead, ahead alone is
	// neither then)
	side = vector_of(0.0f, 0.0f, is_front(leg) ? -1.0f : 1.0f);
	if (!is_front(leg) && animal->kind->fold_least > 0.0f)
	{
		side.y = -0.55f * number_clamp(-2.0f * direction.z, 0.0f, 1.0f);
	}
	side = turn_vector(parent_turn, side);
	side = vector_unit(vector_subtract(side, vector_scale(direction, vector_dot(side, direction))));
	joint = vector_add(posture->places[upper], vector_add(vector_scale(direction, along),
		vector_scale(side, sqrtf(fmaxf(upper_length * upper_length - along * along, 0.0f)))));
	turn = posture->turns[blade];
	posture->turns[upper] = turn_multiply(animal->kind->fold_least > 0.0f
		? turn_hinged(turn_vector(turn, upper_bone), vector_subtract(joint, posture->places[upper]), turn_vector(parent_turn, vector_of(1.0f, 0.0f, 0.0f)))
		: turn_between(turn_vector(turn, upper_bone), vector_subtract(joint, posture->places[upper])), turn);
	turn = posture->turns[upper];
	hang(animal, posture, lower, turn);
	posture->turns[lower] = turn_multiply(turn_between(turn_vector(turn, lower_bone), vector_subtract(foot_place, posture->places[lower])), turn);
	posture->leans[leg] = lean;
	hang(animal, posture, foot, foot_turn);
	hang(animal, posture, toe, turn_of(yaw, -curl, 0.0f));
}

static void take_posture(const animal_t *animal, const way_t *way, const extra_t *extra, float phase, posture_t *posture)
{
	static const int spine[4] = { BONE_PELVIS, BONE_SPINE_1, BONE_SPINE_2, BONE_CHEST };
	static const float parts[4] = { 0.5f, 0.17f, -0.17f, -0.5f };
	const vector_t middle = animal->bones[BONE_SPINE_2].place;
	float pitch = way->pitch + way->rock * wave(phase + way->rock_phase) + extra->pitch;
	float arch = way->arch + way->flex * wave(phase + way->flex_phase) + extra->arch;
	float roll = way->roll * wave(phase + 0.10f);
	float twist = way->twist * wave(phase);
	vector_t shift = vector_of(way->sway * wave(phase + 0.10f), way->height + way->bob * wave((float)way->bob_times * phase + way->bob_phase) + extra->height,
		extra->ahead);
	float breath = way->still ? wave(phase * 2.0f) : 0.0f;
	float look = way->still && !way->intent ? 0.35f * (number_ease((phase - 0.18f) / 0.07f) - number_ease((phase - 0.40f) / 0.08f))
		- 0.25f * (number_ease((phase - 0.62f) / 0.07f) - number_ease((phase - 0.85f) / 0.08f)) : 0.0f;
	float neck_yaw = 0.5f * way->bend;
	float neck_up = way->neck_up + extra->neck_up;
	float head_up = way->head_up;
	float jaw = way->jaw;

	if (way->graze)
	{
		float up = number_ease((phase - 0.68f) / 0.07f) - number_ease((phase - 0.93f) / 0.07f);
		float bite = 0.5f + 0.5f * wave(18.0f * phase);

		look = 0.22f * wave(2.0f * phase) * (1.0f - up) + 0.15f * up;
		neck_up += 0.80f * up;
		head_up += 0.70f * up + 0.05f * bite * (1.0f - up);
		pitch += 0.16f * up;
		jaw += 0.12f * bite;
	}
	memset(posture, 0, sizeof(*posture));
	posture->turns[BONE_ROOT] = turn_none();
	posture->places[BONE_PELVIS] = animal->bones[BONE_PELVIS].place;
	for (int k = 0; k < 4; k++)
	{
		turn_t turn = turn_of(-parts[k] * (way->bend + 2.0f * twist), pitch + parts[k] * arch, roll * (0.5f + parts[k]) + (k == 3 ? 0.0f : 0.0f));

		if (k == 0)
		{
			posture->turns[BONE_PELVIS] = turn;
		}
		else
		{
			hang(animal, posture, spine[k], turn);
		}
	}
	// (its middle goes where it should; the rest hangs from that)
	shift = vector_add(shift, vector_subtract(middle, posture->places[BONE_SPINE_2]));
	for (int k = 0; k < 4; k++)
	{
		posture->places[spine[k]] = vector_add(posture->places[spine[k]], shift);
	}
	posture->places[BONE_CHEST].y += 0.0012f * breath;
	// Its neck and head: the eyes held level whatever the back does
	hang(animal, posture, BONE_NECK_1, turn_of(neck_yaw + 0.35f * way->bend + 0.3f * look + 0.40f * extra->look, 0.5f * pitch + neck_up, 0.0f));
	hang(animal, posture, BONE_NECK_2, turn_of(neck_yaw + 0.65f * way->bend + 0.65f * look + 0.85f * extra->look, 0.3f * pitch + neck_up, 0.0f));
	hang(animal, posture, BONE_HEAD, turn_of(neck_yaw + 0.9f * way->bend + look + 1.30f * extra->look, head_up + 0.2f * extra->pitch
		+ way->head_nod * wave((float)way->bob_times * phase + way->bob_phase + 0.2f), 0.12f * look));
	hang(animal, posture, BONE_JAW, turn_multiply(posture->turns[BONE_HEAD], turn_about(1.0f, 0.0f, 0.0f, jaw)));
	for (int k = 0; k < 2; k++)
	{
		float flick = way->still ? 0.5f * expf(-powf((phase - (k == 0 ? 0.52f : 0.93f)) / 0.012f, 2.0f)) : 0.0f;

		hang(animal, posture, BONE_EAR_LEFT + k, turn_multiply(posture->turns[BONE_HEAD], turn_of((k == 0 ? 1.0f : -1.0f) * (0.4f * way->ears_back + flick),
			way->ears_back, 0.0f)));
	}
	// Its eyes: closed, they are rolled down until their lids' color shows
	for (int k = 0; k < 2; k++)
	{
		float blink = way->blinks ? expf(-powf((phase - 0.17f) / 0.010f, 2.0f)) + expf(-powf((phase - 0.58f) / 0.010f, 2.0f)) + expf(-powf((phase - 0.615f) / 0.010f, 2.0f)) : 0.0f;
		vector_t out = animal->eyes_out[k];
		vector_t across = vector_unit(vector_cross(vector_of(0.0f, 1.0f, 0.0f), out));

		hang(animal, posture, BONE_EYE_LEFT + k, turn_multiply(posture->turns[BONE_HEAD],
			turn_about(across.x, across.y, across.z, 1.62f * number_clamp(way->shut + blink, 0.0f, 1.0f))));
	}
	for (int k = 0; k < 6; k++)
	{
		float out = (float)(k + 1) / 6.0f;
		float lag = 0.09f * (float)k;
		float up = (way->tail_up + extra->tail_up) * (0.55f + 0.45f * out) - 0.35f * pitch;
		float beat = way->bob_times == 1 ? 0.16f * out * wave(phase + way->flex_phase + 0.35f - lag) : 0.05f * out * wave(2.0f * phase + way->bob_phase - lag);

		float swing = way->tail_wave * out * wave((float)(way->tail_times > 0 ? way->tail_times : 1) * phase - lag);

		beat *= way->tail_loose > 0.0f ? way->tail_loose : 1.0f;
		// (standing: now more, now less, not a pendulum)
		swing *= way->still && way->tail_times > 1 ? 0.55f + 0.45f * wave(phase + 0.2f) : 1.0f;
		up += extra->tail_lies * 1.46f * number_ease((out - 0.52f) / 0.38f);
		swing -= extra->tail_lies * 1.9f * number_ease((out - 0.50f) / 0.40f);
		hang(animal, posture, BONE_TAIL_1 + k, turn_of(0.5f * way->bend * (1.0f - 1.4f * out) + swing,
			-up + beat, 0.0f));
	}
	for (int leg = 0; leg < LEG_COUNT; leg++)
	{
		vector_t place;
		float yaw;
		float lean;
		float curl;
		float tuck = extra->tuck[leg];

		step_foot(animal, way, leg, phase, &place, &yaw, &lean, &curl);
		place = vector_mix(place, extra->tuck_place[leg], tuck);
		yaw *= 1.0f - tuck;
		lean += (extra->tuck_lean[leg] - lean) * tuck;
		curl += ((extra->folds ? (extra->tuck_lean[leg] > 0.0f ? 0.92f : 0.35f) * extra->tuck_lean[leg] : 0.7f) - curl) * tuck;
		if (extra->led)
		{
			lean = extra->leans[leg];
		}
		bend_leg(animal, posture, leg, way->blade_swing[is_front(leg) ? 0 : 1], place, yaw, lean, curl, extra->led);
	}
}

// Against their parents, as the file has them
static void pose_of(const animal_t *animal, const posture_t *posture, animal_pose_t *pose)
{
	for (int bone = 0; bone < ANIMAL_BONES; bone++)
	{
		int parent = animal->bones[bone].parent;
		turn_t back = parent >= 0 ? turn_back(posture->turns[parent]) : turn_none();
		vector_t from = parent >= 0 ? posture->places[parent] : vector_of(0.0f, 0.0f, 0.0f);
		vector_t place = turn_vector(back, vector_subtract(posture->places[bone], from));
		turn_t turn = turn_unit(turn_multiply(back, posture->turns[bone]));
		actor_file_key_t *key = &pose->keys[bone];

		key->translation[0] = place.x;
		key->translation[1] = place.y;
		key->translation[2] = place.z;
		key->rotation[0] = turn.x;
		key->rotation[1] = turn.y;
		key->rotation[2] = turn.z;
		key->rotation[3] = turn.w;
	}
}

static turn_t key_turn(const actor_file_key_t *key)
{
	turn_t q = { key->rotation[0], key->rotation[1], key->rotation[2], key->rotation[3] };

	return q;
}

static void mix_pose(const animal_pose_t *a, const animal_pose_t *b, float amount, animal_pose_t *out)
{
	for (int bone = 0; bone < ANIMAL_BONES; bone++)
	{
		turn_t q = turn_mix(key_turn(&a->keys[bone]), key_turn(&b->keys[bone]), amount);

		for (int k = 0; k < 3; k++)
		{
			out->keys[bone].translation[k] = a->keys[bone].translation[k] + (b->keys[bone].translation[k] - a->keys[bone].translation[k]) * amount;
		}
		out->keys[bone].rotation[0] = q.x;
		out->keys[bone].rotation[1] = q.y;
		out->keys[bone].rotation[2] = q.z;
		out->keys[bone].rotation[3] = q.w;
	}
}

static animal_clip_t *clip_add(animal_moves_t *moves, const char *name, float seconds, bool loop, float frames_per_second)
{
	animal_clip_t *clip = &moves->clips[moves->count];

	if (moves->count >= ANIMAL_CLIPS_MOST)
	{
		return NULL;
	}
	snprintf(clip->name, sizeof(clip->name), "%s", name);
	clip->seconds = seconds;
	clip->loop = loop;
	clip->frame_count = (uint32_t)fmaxf(roundf(seconds * frames_per_second), 4.0f) + 1;
	clip->overreach_meters = 0.0f;
	clip->frames = malloc(clip->frame_count * sizeof(animal_pose_t));
	if (clip->frames == NULL)
	{
		return NULL;
	}
	moves->count++;
	return clip;
}

static bool add_way(const animal_t *animal, animal_moves_t *moves, const way_t *way)
{
	extra_t extra = { 0 };
	animal_clip_t *clip = clip_add(moves, way->name, way->seconds, true, way->still ? 30.0f : (way->seconds < 0.5f ? 120.0f : 60.0f));
	float leans[LEAN_SAMPLES][LEG_COUNT];

	if (clip == NULL)
	{
		return false;
	}
	// How far its feet can lean (bend_leg), eased over the cycle: there are
	// ways a leg has room and ways it has not, and from one to the next its
	// hock would jump
	for (int k = 0; k < LEAN_SAMPLES && animal->kind->fold_least > 0.0f; k++)
	{
		posture_t posture;

		take_posture(animal, way, &extra, (float)k / (float)LEAN_SAMPLES, &posture);
		memcpy(leans[k], posture.leans, sizeof(leans[k]));
	}
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		posture_t posture;

		// (its last frame is its first again)
		float phase = (float)(frame % (clip->frame_count - 1)) / (float)(clip->frame_count - 1);

		extra.led = animal->kind->fold_least > 0.0f;
		for (int leg = 0; leg < LEG_COUNT && extra.led; leg++)
		{
			float sum = 0.0f;
			float weight = 0.0f;

			for (int k = -LEAN_EASED; k <= LEAN_EASED; k++)
			{
				float share = 1.0f + cosf(ANIMAL_PI * (float)k / (float)(LEAN_EASED + 1));

				sum += share * leans[((int)(phase * (float)LEAN_SAMPLES + 0.5f) + k + LEAN_SAMPLES) % LEAN_SAMPLES][leg];
				weight += share;
			}
			extra.leans[leg] = sum / weight;
		}
		take_posture(animal, way, &extra, phase, &posture);
		pose_of(animal, &posture, &clip->frames[frame]);
		clip->overreach_meters = fmaxf(clip->overreach_meters, posture.overreach);
	}
	return true;
}

// The feet drawn up in the air, from the root
static void tuck_places(const animal_moves_t *moves, extra_t *extra)
{
	for (int leg = 0; leg < LEG_COUNT; leg++)
	{
		int pair = is_front(leg) ? 0 : 1;

		extra->tuck_place[leg] = moves->tuck_place[pair];
		extra->tuck_place[leg].x *= side_of(leg);
		extra->tuck_lean[leg] = moves->tuck_lean[pair];
	}
}

// A posture of the ground turned level round its middle, as the engine wants
// it in the air (it pitches the whole model itself); how high over the
// ground the middle was
static float level_posture(const posture_t *posture, float pitch, const float center[2], posture_t *out)
{
	vector_t middle = posture->places[BONE_SPINE_2];
	turn_t back = turn_of(0.0f, -pitch, 0.0f);

	*out = *posture;
	for (int bone = 1; bone < ANIMAL_BONES; bone++)
	{
		out->places[bone] = vector_add(vector_of(0.0f, center[0], center[1]), turn_vector(back, vector_subtract(posture->places[bone], middle)));
		out->turns[bone] = turn_multiply(back, posture->turns[bone]);
	}
	return middle.y;
}

// How far a bone leans forward (radians)
static float lean_of(turn_t turn)
{
	return 2.0f * atan2f(turn.x, turn.w);
}

// Its way through the air: from how it left the ground, gathered up, to how
// it comes down. The feet are led from one place to the next and the legs
// bent to them (mixed joint by joint, a leg goes the wrong way round).
// held_seconds: kept as it comes down so long after, for a flight longer
// than the clip (the engine plays it as made: over, it would stand in the
// air)
static bool add_air(const animal_t *animal, animal_moves_t *moves, const way_t *way, const char *name, const posture_t *off, const posture_t *over,
	const posture_t *down, float seconds, float held_seconds)
{
	animal_clip_t *clip = clip_add(moves, name, seconds + held_seconds, held_seconds > 0.0f, 60.0f);
	animal_pose_t poses[3];

	if (clip == NULL)
	{
		return false;
	}
	pose_of(animal, off, &poses[0]);
	pose_of(animal, over, &poses[1]);
	pose_of(animal, down, &poses[2]);
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		float t = fminf((float)frame / (float)(clip->frame_count - 1) * (seconds + held_seconds) / seconds, 1.0f);
		animal_pose_t first;
		animal_pose_t mixed;
		posture_t posture = { 0 };

		mix_pose(&poses[0], &poses[1], number_ease(t / 0.5f), &first);
		mix_pose(&first, &poses[2], number_ease((t - 0.5f) / 0.5f), &mixed);
		posture.turns[BONE_ROOT] = turn_none();
		for (int bone = 1; bone < BONE_LEGS; bone++)
		{
			const actor_file_key_t *key = &mixed.keys[bone];
			int parent = animal->bones[bone].parent;

			posture.places[bone] = vector_add(posture.places[parent], turn_vector(posture.turns[parent],
				vector_of(key->translation[0], key->translation[1], key->translation[2])));
			posture.turns[bone] = turn_unit(turn_multiply(posture.turns[parent], key_turn(key)));
		}
		for (int leg = 0; leg < LEG_COUNT; leg++)
		{
			int toe = leg_bone(leg, LEG_TOES);
			int foot = leg_bone(leg, LEG_FOOT);
			// (the front feet reach for the ground sooner than the hind)
			float up = number_ease(t / (is_front(leg) ? 0.35f : 0.50f));
			float reach = is_front(leg) ? number_ease((t - 0.45f) / 0.55f) : number_ease((t - 0.55f) / 0.45f);
			vector_t place = vector_mix(vector_mix(off->places[toe], over->places[toe], up), down->places[toe], reach);
			float lean = lean_of(off->turns[foot]) + (lean_of(over->turns[foot]) - lean_of(off->turns[foot])) * up;
			float curl = lean_of(off->turns[toe]) + (lean_of(over->turns[toe]) - lean_of(off->turns[toe])) * up;

			lean += (lean_of(down->turns[foot]) - lean) * reach;
			curl += (lean_of(down->turns[toe]) - curl) * reach;
			bend_leg(animal, &posture, leg, way->blade_swing[is_front(leg) ? 0 : 1], place, 0.0f, lean, curl, false);
		}
		pose_of(animal, &posture, &clip->frames[frame]);
		clip->overreach_meters = fmaxf(clip->overreach_meters, posture.overreach);
	}
	return true;
}

// The leap on the run: off as the hind feet push (the run's start, its body
// thrown up), through the air, down on the front feet and on into the run
static bool add_leap(const animal_t *animal, animal_moves_t *moves, const way_t *run)
{
	const float pitch_off = 0.36f;
	const float pitch_down = -0.30f;
	const float last_push = run->touch[LEG_HIND_RIGHT] + run->duty[1];
	const float first_touch = run->touch[LEG_FRONT_RIGHT];
	const float *center = moves->paces.leap_center;
	animal_clip_t *clip;
	posture_t off;
	posture_t over;
	posture_t down;
	posture_t posture;
	extra_t extra = { 0 };

	tuck_places(moves, &extra);
	moves->paces.leap_center[0] = animal->bones[BONE_SPINE_2].place.y;
	moves->paces.leap_center[1] = animal->bones[BONE_SPINE_2].place.z;
	moves->paces.leap_pitch[0] = pitch_off * 180.0f / ANIMAL_PI;
	moves->paces.leap_pitch[1] = pitch_down * 180.0f / ANIMAL_PI;
	moves->paces.leap_run_phase = 0.0f;
	clip = clip_add(moves, "leap_start", last_push * run->seconds, false, 120.0f);
	if (clip == NULL)
	{
		return false;
	}
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		float t = (float)frame / (float)(clip->frame_count - 1);

		extra.pitch = pitch_off * number_ease(t * 1.05f);
		extra.height = moves->jump_size * 0.055f * t * t;
		extra.neck_up = 0.15f * number_ease(t);
		extra.tuck[LEG_FRONT_LEFT] = extra.tuck[LEG_FRONT_RIGHT] = number_ease(t);
		take_posture(animal, run, &extra, t * last_push, &posture);
		pose_of(animal, &posture, &clip->frames[frame]);
		clip->overreach_meters = fmaxf(clip->overreach_meters, posture.overreach);
	}
	moves->paces.leap_ends[0] = level_posture(&posture, pitch_off, center, &off);
	{
		extra_t high = extra;
		way_t level = *run;

		level.rock = 0.0f;
		level.flex = 0.0f;
		level.arch = 0.25f;
		high.pitch = 0.0f;
		high.height = 0.0f;
		high.neck_up = 0.1f;
		high.tail_up = -0.1f;
		for (int leg = 0; leg < LEG_COUNT; leg++)
		{
			high.tuck[leg] = 1.0f;
		}
		take_posture(animal, &level, &high, 0.4f, &posture);
		level_posture(&posture, 0.0f, center, &over);
	}
	extra.neck_up = 0.0f;
	extra.tuck[LEG_FRONT_LEFT] = extra.tuck[LEG_FRONT_RIGHT] = 0.0f;
	clip = clip_add(moves, "leap_land", (1.0f - first_touch) * run->seconds, false, 120.0f);
	if (clip == NULL)
	{
		return false;
	}
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		float t = (float)frame / (float)(clip->frame_count - 1);

		extra.pitch = pitch_down * (1.0f - number_ease(t * 1.1f));
		extra.height = moves->jump_size * (0.030f * (1.0f - t) * (1.0f - t) - 0.022f * sinf(ANIMAL_PI * t));
		extra.tail_up = 0.25f * (1.0f - number_ease(t));
		extra.tuck[LEG_HIND_LEFT] = extra.tuck[LEG_HIND_RIGHT] = 1.0f - number_ease(t * 1.3f);
		take_posture(animal, run, &extra, first_touch + t * (1.0f - first_touch), &posture);
		if (frame == 0)
		{
			moves->paces.leap_ends[1] = level_posture(&posture, pitch_down, center, &down);
		}
		pose_of(animal, &posture, &clip->frames[frame]);
		clip->overreach_meters = fmaxf(clip->overreach_meters, posture.overreach);
	}
	return add_air(animal, moves, run, "leap_air", &off, &over, &down, 0.4f, 0.0f);
}

// The jump from standing: gathered down on its legs, off its hind feet;
// down on the front feet, the hind after, and up to standing
static bool add_jump(const animal_t *animal, animal_moves_t *moves, const way_t *idle)
{
	static const float at_off[5] = { 0.0f, 0.42f, 0.66f, 0.86f, 1.0f };
	static const float off_height[5] = { 0.0f, -0.075f, -0.060f, 0.000f, 0.055f };
	static const float off_ahead[5] = { 0.0f, -0.030f, -0.005f, 0.060f, 0.120f };
	static const float off_pitch[5] = { 0.0f, -0.10f, 0.12f, 0.40f, 0.45f };
	static const float off_arch[5] = { 0.0f, 0.22f, 0.20f, 0.0f, -0.12f };
	static const float at_down[5] = { 0.0f, 0.20f, 0.42f, 0.70f, 1.0f };
	static const float down_height[5] = { 0.035f, -0.020f, -0.070f, -0.030f, 0.0f };
	static const float down_ahead[5] = { -0.045f, -0.015f, 0.010f, 0.006f, 0.0f };
	static const float down_pitch[5] = { -0.42f, -0.34f, -0.06f, 0.02f, 0.0f };
	static const float down_arch[5] = { 0.05f, 0.15f, 0.22f, 0.06f, 0.0f };
	const float *center = moves->paces.jump_center;
	animal_clip_t *clip;
	posture_t off;
	posture_t over;
	posture_t down;
	posture_t posture;
	extra_t extra = { 0 };

	tuck_places(moves, &extra);
	moves->paces.jump_center[0] = animal->bones[BONE_SPINE_2].place.y;
	moves->paces.jump_center[1] = animal->bones[BONE_SPINE_2].place.z;
	moves->paces.jump_pitch[0] = off_pitch[4] * 180.0f / ANIMAL_PI;
	moves->paces.jump_pitch[1] = down_pitch[0] * 180.0f / ANIMAL_PI;
	clip = clip_add(moves, "jump_start", 0.42f, false, 60.0f);
	if (clip == NULL)
	{
		return false;
	}
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		float t = (float)frame / (float)(clip->frame_count - 1);

		extra.height = moves->jump_size * curve_through(at_off, off_height, 5, t);
		extra.ahead = moves->jump_size * curve_through(at_off, off_ahead, 5, t);
		extra.pitch = curve_through(at_off, off_pitch, 5, t);
		extra.arch = curve_through(at_off, off_arch, 5, t);
		extra.tail_up = 0.5f * number_ease(t);
		extra.tuck[LEG_FRONT_LEFT] = number_ease((t - 0.55f) / 0.42f);
		extra.tuck[LEG_FRONT_RIGHT] = number_ease((t - 0.58f) / 0.42f);
		take_posture(animal, idle, &extra, 0.0f, &posture);
		// (its hind feet up on their toes as they push)
		if (t > 0.6f)
		{
			for (int leg = LEG_HIND_LEFT; leg <= LEG_HIND_RIGHT; leg++)
			{
				vector_t toes = animal->bones[leg_bone(leg, LEG_TOES)].place;

				toes.z += idle->ahead[1];
				bend_leg(animal, &posture, leg, idle->blade_swing[1], toes, 0.0f, 0.9f * number_ease((t - 0.6f) / 0.4f), 0.0f, false);
			}
		}
		pose_of(animal, &posture, &clip->frames[frame]);
		clip->overreach_meters = fmaxf(clip->overreach_meters, posture.overreach);
	}
	moves->paces.jump_ends[0] = level_posture(&posture, extra.pitch, center, &off);
	{
		extra_t high = extra;

		high.height = 0.0f;
		high.ahead = 0.0f;
		high.pitch = 0.0f;
		high.arch = 0.2f;
		for (int leg = 0; leg < LEG_COUNT; leg++)
		{
			high.tuck[leg] = 1.0f;
		}
		take_posture(animal, idle, &high, 0.0f, &posture);
		level_posture(&posture, 0.0f, center, &over);
	}
	extra.tuck[LEG_FRONT_LEFT] = extra.tuck[LEG_FRONT_RIGHT] = 0.0f;
	clip = clip_add(moves, "jump_land", 0.46f, false, 60.0f);
	if (clip == NULL)
	{
		return false;
	}
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		float t = (float)frame / (float)(clip->frame_count - 1);

		extra.height = moves->jump_size * curve_through(at_down, down_height, 5, t);
		extra.ahead = moves->jump_size * curve_through(at_down, down_ahead, 5, t);
		extra.pitch = curve_through(at_down, down_pitch, 5, t);
		extra.arch = curve_through(at_down, down_arch, 5, t);
		extra.tail_up = 0.5f * (1.0f - number_ease(t));
		extra.tuck[LEG_HIND_LEFT] = 1.0f - number_ease(t / 0.34f);
		extra.tuck[LEG_HIND_RIGHT] = 1.0f - number_ease(t / 0.38f);
		take_posture(animal, idle, &extra, 0.0f, &posture);
		if (frame == 0)
		{
			moves->paces.jump_ends[1] = level_posture(&posture, extra.pitch, center, &down);
		}
		pose_of(animal, &posture, &clip->frames[frame]);
		clip->overreach_meters = fmaxf(clip->overreach_meters, posture.overreach);
	}
	return add_air(animal, moves, idle, "jump_air", &off, &over, &down, 0.5f, 2.5f);
}

// Standing and its gaits, and the walk round a curve either way
// Its death: a start, its legs giving way, over onto its right side, a few
// kicks that die down, still
static bool add_die(const animal_t *animal, animal_moves_t *moves, const way_t *idle)
{
	const float seconds = 1.6f;
	const float over_most = 1.50f;
	way_t way = *idle;
	animal_clip_t *clip = clip_add(moves, "die", seconds, false, 60.0f);

	if (clip == NULL)
	{
		return false;
	}
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		float time = seconds * (float)frame / (float)(clip->frame_count - 1);
		float start = sinf(ANIMAL_PI * number_clamp(time / 0.22f, 0.0f, 1.0f));
		float gives = number_ease((time - 0.08f) / 0.34f);
		// (quicker the farther over)
		float over = powf(number_clamp((time - 0.12f) / 0.46f, 0.0f, 1.0f), 1.7f);
		float kicks = number_ease((time - 0.55f) / 0.10f) * (1.0f - number_ease((time - 0.70f) / 0.75f));
		extra_t extra = { 0 };
		posture_t posture;
		vector_t middle;
		vector_t place;
		turn_t tip = turn_about(0.0f, 0.0f, 1.0f, over_most * over);

		way.bend = idle->bend - 0.06f * over;
		way.ears_back = idle->ears_back + 0.5f * over;
		extra.height = 0.010f * start - 0.30f * animal->bones[BONE_SPINE_2].place.y * gives * (1.0f - over);
		extra.pitch = 0.10f * start - idle->pitch * over;
		extra.arch = -0.25f * start - 0.8f * idle->arch * over + 0.10f * kicks;
		extra.neck_up = 0.25f * start - (0.15f + idle->neck_up) * over;
		for (int leg = 0; leg < LEG_COUNT; leg++)
		{
			int pair = is_front(leg) ? 0 : 1;
			bool up = side_of(leg) > 0.0f;
			float beat = sinf(FULL_TURN * 3.6f * time + (float)leg * 1.7f);

			extra.tuck[leg] = number_ease((time - (up ? 0.10f : 0.18f)) / 0.36f);
			extra.tuck_place[leg] = moves->die_place[pair];
			// (on its side: the upper ones sunk down onto the others)
			extra.tuck_place[leg].x *= up ? -0.35f : -1.0f;
			extra.tuck_place[leg].z += (up ? 0.030f : -0.015f) * (is_front(leg) ? 1.0f : -1.0f) + 0.18f * moves->die_place[pair].z * beat * kicks * (is_front(leg) ? 1.0f : 1.3f);
			extra.tuck_place[leg].y += 0.03f * beat * kicks;
			extra.tuck_lean[leg] = moves->die_lean[pair] + 0.35f * beat * kicks;
		}
		take_posture(animal, &way, &extra, 0.0f, &posture);
		// The whole of it tipped over round its middle, that let down till
		// its side lies on the ground
		middle = vector_add(posture.places[BONE_SPINE_2], vector_of(0.0f, -moves->die_middle, 0.0f));
		place = middle;
		place.y += (moves->die_half_width - middle.y) * number_ease(over);
		place.x -= 0.6f * moves->die_half_width * over;
		for (int bone = 1; bone < ANIMAL_BONES; bone++)
		{
			posture.places[bone] = vector_add(place, turn_vector(tip, vector_subtract(posture.places[bone], middle)));
			posture.turns[bone] = turn_multiply(tip, posture.turns[bone]);
		}
		pose_of(animal, &posture, &clip->frames[frame]);
	}
	return true;
}

static bool add_ways(const animal_t *animal, animal_moves_t *moves, const way_t *idle, const way_t *walk, const way_t *trot, const way_t *run)
{
	way_t bent = *walk;
	bool ok;

	moves->paces.walk_cycle_meters = walk->meters;
	moves->paces.walk_meters_per_second = walk->meters / walk->seconds;
	moves->paces.walk_turn_degrees = 34.0f;
	moves->paces.trot_cycle_meters = trot->meters;
	moves->paces.trot_meters_per_second = trot->meters / trot->seconds;
	moves->paces.run_cycle_meters = run->meters;
	moves->paces.run_meters_per_second = run->meters / run->seconds;
	ok = add_way(animal, moves, idle) && add_way(animal, moves, walk) && add_way(animal, moves, trot) && add_way(animal, moves, run);
	// Walking round a curve
	for (int side = 0; side < 2 && ok; side++)
	{
		float way = side == 0 ? 1.0f : -1.0f;

		bent.name = side == 0 ? "walk_left" : "walk_right";
		bent.turn_degrees = way * moves->paces.walk_turn_degrees;
		bent.bend = way * 0.30f;
		ok = add_way(animal, moves, &bent);
	}
	return ok;
}

bool fox_moves(const animal_t *animal, animal_moves_t *moves)
{
	way_t idle = {
		.name = "idle", .seconds = 6.0f, .still = true, .blade_swing = { 1.0f, 0.0f }, .bob = 0.0010f, .bob_times = 2, .jaw = 0.02f, .tail_wave = 0.16f, .tail_up = -0.10f
	};
	way_t walk = {
		.name = "walk", .seconds = 0.64f, .meters = 0.54f,
		// (hind left, front left, hind right, front right)
		.touch = { 0.23f, 0.73f, 0.0f, 0.5f }, .duty = { 0.62f, 0.62f }, .ahead = { 0.004f, 0.020f }, .inward = { 0.022f, 0.022f }, .lift = { 0.066f, 0.050f },
		.lean = { { -0.24f, 0.12f, 0.90f, 1.50f, -0.28f }, { -0.20f, 0.05f, 0.75f, 0.95f, -0.25f } }, .blade_swing = { 2.8f, 0.0f },
		.height = -0.018f, .bob = 0.0045f, .bob_phase = 0.10f, .bob_times = 2, .sway = 0.007f, .roll = 0.030f, .twist = 0.045f,
		.jaw = 0.02f, .neck_up = -0.36f, .head_up = -0.06f, .head_nod = 0.025f, .tail_up = 0.02f, .tail_wave = 0.07f
	};
	way_t trot = {
		.name = "trot", .seconds = 0.40f, .meters = 0.92f,
		.touch = { 0.0f, 0.5f, 0.5f, 0.0f }, .duty = { 0.37f, 0.37f }, .ahead = { 0.004f, 0.028f }, .inward = { 0.030f, 0.030f }, .lift = { 0.070f, 0.060f },
		.lean = { { -0.25f, 0.15f, 1.00f, 1.55f, -0.30f }, { -0.25f, 0.05f, 0.85f, 0.95f, -0.30f } }, .blade_swing = { 3.0f, 0.0f },
		.height = -0.020f, .bob = 0.0085f, .bob_phase = -0.42f, .bob_times = 2, .sway = 0.002f, .roll = 0.012f, .twist = 0.035f,
		.jaw = 0.02f, .neck_up = -0.32f, .head_up = -0.03f, .head_nod = 0.012f, .tail_up = 0.52f, .tail_wave = 0.03f, .ears_back = 0.10f
	};
	way_t run = {
		.name = "run", .seconds = 0.33f, .meters = 1.90f,
		// (hind left, hind right, then front right, front left: round, as foxes and dogs do)
		.touch = { 0.58f, 0.47f, 0.0f, 0.10f }, .duty = { 0.19f, 0.20f }, .ahead = { 0.015f, 0.085f }, .inward = { 0.030f, 0.024f }, .lift = { 0.115f, 0.085f },
		.lean = { { -0.30f, 0.20f, 1.15f, 1.85f, -0.35f }, { -0.30f, 0.10f, 1.10f, 1.45f, -0.35f } }, .blade_swing = { 2.6f, 0.0f },
		.height = -0.030f, .bob = 0.018f, .bob_phase = 0.76f, .bob_times = 1, .rock = 0.085f, .rock_phase = 0.10f, .arch = 0.08f, .flex = 0.36f, .flex_phase = 0.33f,
		.jaw = 0.16f, .neck_up = -0.48f, .head_up = -0.03f, .head_nod = 0.03f, .tail_up = 0.58f, .tail_wave = 0.03f, .ears_back = 0.45f
	};
	// (what it caught: tearing at it, its feet as it stands)
	way_t eat = {
		.name = "eat", .seconds = 5.0f, .still = true, .graze = true, .blade_swing = { 1.0f, 0.0f }, .ahead = { 0.030f, 0.000f },
		.height = -0.070f, .pitch = -0.24f, .arch = 0.14f, .neck_up = -1.05f, .head_up = -0.75f, .tail_up = -0.10f, .tail_wave = 0.05f, .ears_back = 0.15f
	};
	way_t bent = walk;
	bool ok;

	memset(moves, 0, sizeof(*moves));
	moves->jump_size = 1.0f;
	moves->tuck_place[0] = vector_of(0.040f, 0.190f, 0.215f);
	moves->tuck_place[1] = vector_of(0.046f, 0.150f, -0.265f);
	moves->tuck_lean[0] = 1.75f;
	moves->tuck_lean[1] = 1.30f;
	moves->die_middle = 0.045f;
	moves->die_half_width = 0.066f;
	moves->die_place[0] = vector_of(0.045f, 0.075f, 0.235f);
	moves->die_place[1] = vector_of(0.045f, 0.065f, -0.205f);
	moves->die_lean[0] = 0.70f;
	moves->die_lean[1] = 0.55f;
	ok = add_ways(animal, moves, &idle, &walk, &trot, &run);
	// Turning on the spot, step by step: no way gained, the body going
	// round over its planted feet
	// (as a fox filmed going round and round: low on its legs, its back
	// rounded, its head down and far into the turn; slower than that one,
	// which was in a hurry)
	bent = walk;
	bent.seconds = 0.56f;
	bent.meters = 0.0f;
	bent.duty[0] = bent.duty[1] = 0.60f;
	bent.inward[0] = bent.inward[1] = 0.004f;
	bent.ahead[0] = bent.ahead[1] = 0.0f;
	bent.lift[0] = 0.058f;
	bent.lift[1] = 0.048f;
	bent.lean[0][2] = 0.45f;
	bent.lean[1][2] = 0.40f;
	bent.lean[0][0] = bent.lean[1][0] = -0.10f;
	bent.height = -0.040f;
	bent.arch = 0.22f;
	bent.neck_up = -0.62f;
	bent.head_up = -0.16f;
	bent.tail_up = 0.10f;
	moves->paces.turn_degrees_per_second = TURN_DEGREES / bent.seconds;
	for (int side = 0; side < 2 && ok; side++)
	{
		float way = side == 0 ? 1.0f : -1.0f;

		bent.name = side == 0 ? "turn_left" : "turn_right";
		bent.turn_degrees = way * TURN_DEGREES;
		bent.bend = way * 0.80f;
		ok = add_way(animal, moves, &bent);
	}
	ok = ok && add_jump(animal, moves, &idle) && add_leap(animal, moves, &run) && add_way(animal, moves, &eat) && add_die(animal, moves, &idle);
	if (!ok)
	{
		animal_moves_destroy(moves);
	}
	return ok;
}

// A hare does not walk: it hops, the front feet put down one after the
// other, then both hind ones ahead past them; faster, the same in bounds,
// its back bent double and stretched out again
bool hare_moves(const animal_t *animal, animal_moves_t *moves)
{
	way_t idle = {
		.name = "idle", .seconds = 6.0f, .still = true, .blade_swing = { 1.0f, 0.0f }, .bob = 0.0010f, .bob_times = 2,
		// (sat down on its haunches)
		.ahead = { -0.022f, 0.036f }, .height = -0.060f, .pitch = 0.24f, .arch = 0.22f, .neck_up = 0.06f, .head_up = -0.16f
	};
	// (its feet where they are as it sits)
	way_t eat = {
		.name = "eat", .seconds = 5.0f, .still = true, .graze = true, .blade_swing = { 1.0f, 0.0f }, .ahead = { -0.022f, 0.036f },
		.height = -0.074f, .pitch = -0.27f, .arch = 0.42f, .neck_up = -0.62f, .head_up = -0.92f, .tail_up = -0.2f, .ears_back = 0.10f
	};
	// (its slow lope, after a film of one: always a foot on the ground; the
	// hind feet stay down till they trail stretched out behind, the back
	// humps, the rump up, as they are drawn in under it, close behind the
	// front ones)
	way_t walk = {
		.name = "walk", .seconds = 0.50f, .meters = 0.42f,
		.touch = { 0.58f, 0.40f, 0.0f, 0.08f }, .duty = { 0.53f, 0.61f }, .ahead = { 0.040f, -0.105f }, .inward = { 0.008f, 0.0f }, .lift = { 0.035f, 0.040f }, .late = { 0.0f, 0.15f },
		.lean = { { -0.20f, 0.10f, 0.80f, 1.40f, -0.25f }, { 0.45f, 0.95f, 2.50f, 1.55f, 0.45f } }, .blade_swing = { 3.6f, 0.0f },
		.height = 0.046f, .bob = 0.006f, .bob_phase = -0.05f, .bob_times = 1, .pitch = -0.27f, .rock = 0.22f, .rock_phase = -0.03f, .arch = 0.28f, .flex = 0.36f, .flex_phase = 0.30f,
		.neck_up = 0.02f, .head_up = -0.20f, .head_nod = 0.02f, .tail_up = -0.45f, .ears_back = 0.05f
	};
	// (its gallop, after a film of a mountain hare: the feet down one after
	// the other, hind, hind, front, front, then all of them off the ground,
	// gathered under it)
	way_t trot = {
		.name = "trot", .seconds = 0.29f, .meters = 1.20f,
		.touch = { 0.51f, 0.31f, 0.0f, 0.17f }, .duty = { 0.28f, 0.30f }, .ahead = { -0.010f, -0.055f }, .inward = { 0.010f, 0.0f }, .lift = { 0.055f, 0.055f }, .late = { 0.0f, 0.22f },
		.lean = { { -0.25f, 0.15f, 1.00f, 1.60f, -0.30f }, { 0.30f, 0.80f, 2.25f, 1.60f, 0.35f } }, .blade_swing = { 3.8f, 0.0f },
		.height = 0.038f, .bob = 0.012f, .bob_phase = 0.40f, .bob_times = 1, .pitch = -0.26f, .rock = 0.22f, .rock_phase = -0.03f, .arch = 0.28f, .flex = 0.40f, .flex_phase = 0.35f,
		.neck_up = -0.06f, .head_up = -0.16f, .head_nod = 0.02f, .tail_up = -0.35f, .ears_back = 0.12f
	};
	// (the same, flat out: off the ground a second time, stretched, between
	// the hind feet and the front ones)
	way_t run = {
		.name = "run", .seconds = 0.23f, .meters = 2.20f,
		.touch = { 0.55f, 0.42f, 0.0f, 0.10f }, .duty = { 0.110f, 0.145f }, .ahead = { 0.000f, -0.040f }, .inward = { 0.014f, 0.0f }, .lift = { 0.070f, 0.075f }, .late = { 0.0f, 0.06f },
		.lean = { { -0.30f, 0.20f, 1.15f, 1.85f, -0.35f }, { 0.40f, 0.70f, 2.30f, 1.80f, 0.20f } }, .blade_swing = { 3.4f, 0.0f },
		.height = 0.016f, .bob = 0.014f, .bob_phase = 0.00f, .bob_times = 1, .pitch = -0.10f, .rock = 0.16f, .rock_phase = 0.00f, .arch = 0.08f, .flex = 0.62f, .flex_phase = 0.31f,
		.neck_up = -0.26f, .head_up = -0.12f, .head_nod = 0.03f, .tail_up = -0.2f, .ears_back = 0.70f
	};
	way_t bent = walk;
	bool ok;

	memset(moves, 0, sizeof(*moves));
	moves->jump_size = 0.62f;
	moves->tuck_place[0] = vector_of(0.026f, 0.115f, 0.150f);
	moves->tuck_place[1] = vector_of(0.044f, 0.110f, -0.185f);
	moves->tuck_lean[0] = 1.70f;
	moves->tuck_lean[1] = 1.75f;
	moves->die_middle = 0.036f;
	moves->die_half_width = 0.052f;
	moves->die_place[0] = vector_of(0.034f, 0.070f, 0.170f);
	moves->die_place[1] = vector_of(0.046f, 0.050f, -0.215f);
	moves->die_lean[0] = 0.80f;
	moves->die_lean[1] = 1.90f;
	ok = add_ways(animal, moves, &idle, &walk, &trot, &run);
	// Turning on the spot: little hops round
	bent.seconds = 0.34f;
	bent.meters = 0.0f;
	bent.duty[0] = bent.duty[1] = 0.55f;
	bent.ahead[0] = bent.ahead[1] = 0.0f;
	bent.pitch = 0.0f;
	bent.height = 0.010f;
	bent.rock = 0.06f;
	bent.flex = 0.10f;
	bent.arch = 0.12f;
	bent.lean[0][2] = 0.40f;
	bent.lean[1][0] = 0.10f;
	bent.lean[1][1] = 0.05f;
	bent.lean[1][2] = 0.35f;
	bent.lean[1][3] = 1.15f;
	bent.lean[1][4] = 0.15f;
	moves->paces.turn_degrees_per_second = TURN_DEGREES / bent.seconds;
	for (int side = 0; side < 2 && ok; side++)
	{
		float way = side == 0 ? 1.0f : -1.0f;

		bent.name = side == 0 ? "turn_left" : "turn_right";
		bent.turn_degrees = way * TURN_DEGREES;
		bent.bend = way * 0.45f;
		ok = add_way(animal, moves, &bent);
	}
	ok = ok && add_jump(animal, moves, &idle) && add_leap(animal, moves, &run) && add_way(animal, moves, &eat) && add_die(animal, moves, &idle);
	if (!ok)
	{
		animal_moves_destroy(moves);
	}
	return ok;
}

void animal_moves_destroy(animal_moves_t *moves)
{
	for (int k = 0; k < ANIMAL_CLIPS_MOST; k++)
	{
		free(moves->clips[k].frames);
		moves->clips[k].frames = NULL;
	}
	moves->count = 0;
}

// The wolf's, after two films: the walk of a grown one, its head low, and a
// young one's gallop; the trot between them is the fox's, slower. (Lengths
// as big as the fox: animal_kind.h, size)
bool wolf_moves(const animal_t *animal, animal_moves_t *moves)
{
	way_t idle = {
		.name = "idle", .seconds = 7.0f, .still = true, .blade_swing = { 1.0f, 0.0f }, .bob = 0.0010f, .bob_times = 2, .neck_up = -0.26f, .head_up = 0.00f,
		.tail_wave = 0.30f, .tail_times = 3, .tail_loose = 2.0f, .tail_up = -0.06f
	};
	way_t walk = {
		.name = "walk", .seconds = 0.94f, .meters = 0.60f,
		// (hind left, front left, hind right, front right)
		.touch = { 0.21f, 0.71f, 0.0f, 0.5f }, .duty = { 0.67f, 0.66f }, .ahead = { 0.000f, 0.022f }, .inward = { 0.026f, 0.026f }, .lift = { 0.062f, 0.046f },
		.lean = { { -0.26f, 0.12f, 0.80f, 1.55f, -0.30f }, { -0.20f, 0.05f, 0.75f, 0.90f, -0.25f } }, .blade_swing = { 2.6f, 0.0f },
		.height = -0.014f, .bob = 0.0045f, .bob_phase = 0.10f, .bob_times = 2, .sway = 0.006f, .roll = 0.028f, .twist = 0.040f,
		.neck_up = -0.52f, .head_up = -0.04f, .head_nod = 0.022f, .tail_up = -0.04f, .tail_wave = 0.26f, .tail_loose = 2.6f
	};
	way_t trot = {
		.name = "trot", .seconds = 0.50f, .meters = 0.84f,
		.touch = { 0.0f, 0.5f, 0.5f, 0.0f }, .duty = { 0.41f, 0.41f }, .ahead = { 0.000f, 0.028f }, .inward = { 0.028f, 0.028f }, .lift = { 0.066f, 0.056f },
		.lean = { { -0.25f, 0.15f, 0.95f, 1.60f, -0.30f }, { -0.25f, 0.05f, 0.85f, 0.95f, -0.30f } }, .blade_swing = { 3.0f, 0.0f },
		.height = -0.016f, .bob = 0.0070f, .bob_phase = -0.42f, .bob_times = 2, .sway = 0.002f, .roll = 0.012f, .twist = 0.032f,
		.neck_up = -0.42f, .head_up = -0.03f, .head_nod = 0.012f, .tail_up = 0.20f, .tail_wave = 0.16f, .tail_loose = 4.0f, .ears_back = 0.08f
	};
	way_t run = {
		.name = "run", .seconds = 0.39f, .meters = 1.80f,
		// (as the hind feet come down one after the other, then the front
		// ones, then all four gathered under it: the film's, 11.6 of its
		// frames a cycle; each on the ground shorter, as it goes faster)
		.touch = { 0.54f, 0.40f, 0.0f, 0.14f }, .duty = { 0.22f, 0.22f }, .ahead = { 0.010f, 0.070f }, .inward = { 0.026f, 0.022f }, .lift = { 0.120f, 0.085f },
		.lean = { { -0.30f, 0.20f, 1.15f, 1.85f, -0.35f }, { -0.30f, 0.10f, 1.10f, 1.45f, -0.35f } }, .blade_swing = { 2.6f, 0.0f },
		.height = -0.026f, .bob = 0.014f, .bob_phase = 0.72f, .bob_times = 1, .rock = 0.085f, .rock_phase = 0.10f, .arch = 0.06f, .flex = 0.28f, .flex_phase = 0.31f,
		.jaw = 0.12f, .neck_up = -0.30f, .head_up = -0.05f, .head_nod = 0.03f, .tail_up = 0.70f, .tail_wave = 0.12f, .tail_loose = 2.4f, .ears_back = 0.30f
	};
	way_t eat = {
		.name = "eat", .seconds = 5.0f, .still = true, .graze = true, .blade_swing = { 1.0f, 0.0f }, .ahead = { 0.034f, 0.000f },
		.height = -0.070f, .pitch = -0.30f, .arch = 0.16f, .neck_up = -1.36f, .head_up = -0.95f, .tail_up = 0.0f, .tail_wave = 0.30f, .tail_times = 3, .ears_back = 0.15f
	};
	way_t bent = walk;
	bool ok;

	memset(moves, 0, sizeof(*moves));
	moves->jump_size = 1.0f;
	moves->tuck_place[0] = vector_of(0.036f, 0.200f, 0.215f);
	moves->tuck_place[1] = vector_of(0.042f, 0.160f, -0.262f);
	moves->tuck_lean[0] = 1.75f;
	moves->tuck_lean[1] = 1.30f;
	moves->die_middle = 0.050f;
	moves->die_half_width = 0.064f;
	moves->die_place[0] = vector_of(0.042f, 0.070f, 0.240f);
	moves->die_place[1] = vector_of(0.042f, 0.062f, -0.210f);
	moves->die_lean[0] = 0.70f;
	moves->die_lean[1] = 0.55f;
	ok = add_ways(animal, moves, &idle, &walk, &trot, &run);
	// Turning on the spot, step by step
	bent.seconds = 0.80f;
	bent.meters = 0.0f;
	bent.duty[0] = bent.duty[1] = 0.62f;
	bent.inward[0] = bent.inward[1] = 0.004f;
	bent.ahead[0] = bent.ahead[1] = 0.0f;
	bent.lift[0] = 0.054f;
	bent.lift[1] = 0.044f;
	bent.lean[0][2] = 0.45f;
	bent.lean[1][2] = 0.40f;
	bent.lean[0][0] = bent.lean[1][0] = -0.10f;
	bent.height = -0.034f;
	bent.arch = 0.16f;
	bent.neck_up = -0.56f;
	bent.head_up = -0.08f;
	moves->paces.turn_degrees_per_second = TURN_DEGREES / bent.seconds;
	for (int side = 0; side < 2 && ok; side++)
	{
		float way = side == 0 ? 1.0f : -1.0f;

		bent.name = side == 0 ? "turn_left" : "turn_right";
		bent.turn_degrees = way * TURN_DEGREES;
		bent.bend = way * 0.75f;
		ok = add_way(animal, moves, &bent);
	}
	ok = ok && add_jump(animal, moves, &idle) && add_leap(animal, moves, &run) && add_way(animal, moves, &eat) && add_die(animal, moves, &idle);
	if (!ok)
	{
		animal_moves_destroy(moves);
	}
	return ok;
}

// The deer's, after films of three kinds of deer: a walk, a gallop with a
// flight stretched out and one gathered, a leap with the forelegs folded
// under the chest and the hind ones trailing; the trot high on its legs.
// (Lengths as big as the fox: animal_kind.h, size)
bool deer_moves(const animal_t *animal, animal_moves_t *moves)
{
	way_t idle = {
		.name = "idle", .seconds = 7.0f, .still = true, .blade_swing = { 1.0f, 0.0f }, .bob = 0.0008f, .bob_times = 2, .neck_up = -0.10f, .head_up = -0.22f,
		.tail_wave = 0.20f, .tail_times = 5
	};
	way_t walk = {
		.name = "walk", .seconds = 0.86f, .meters = 0.52f,
		// (hind left, front left, hind right, front right)
		.touch = { 0.24f, 0.74f, 0.0f, 0.5f }, .duty = { 0.62f, 0.62f }, .ahead = { 0.012f, 0.004f }, .inward = { 0.018f, 0.018f }, .lift = { 0.062f, 0.046f },
		.lean = { { -0.16f, 0.02f, 0.55f, 1.35f, -0.10f }, { -0.12f, 0.00f, 0.50f, 0.75f, -0.10f } }, .blade_swing = { 2.2f, 0.0f },
		.height = -0.010f, .bob = 0.0045f, .bob_phase = 0.10f, .bob_times = 2, .sway = 0.004f, .roll = 0.018f, .twist = 0.025f,
		.neck_up = -0.30f, .head_up = -0.20f, .head_nod = 0.035f, .tail_wave = 0.10f
	};
	way_t trot = {
		.name = "trot", .seconds = 0.50f, .meters = 0.94f,
		.touch = { 0.0f, 0.5f, 0.5f, 0.0f }, .duty = { 0.36f, 0.36f }, .ahead = { 0.012f, 0.010f }, .inward = { 0.020f, 0.020f }, .lift = { 0.095f, 0.075f },
		.lean = { { -0.18f, 0.02f, 0.70f, 1.65f, -0.15f }, { -0.15f, 0.00f, 0.60f, 1.00f, -0.15f } }, .blade_swing = { 2.4f, 0.0f },
		.height = -0.012f, .bob = 0.0110f, .bob_phase = -0.42f, .bob_times = 2, .roll = 0.008f, .twist = 0.020f,
		.neck_up = -0.18f, .head_up = -0.14f, .head_nod = 0.012f, .tail_up = 0.45f, .tail_wave = 0.06f
	};
	way_t run = {
		.name = "run", .seconds = 0.43f, .meters = 2.50f,
		.touch = { 0.65f, 0.53f, 0.0f, 0.09f }, .duty = { 0.140f, 0.150f }, .ahead = { 0.010f, 0.045f }, .inward = { 0.022f, 0.018f }, .lift = { 0.130f, 0.110f },
		.lean = { { -0.22f, 0.05f, 0.95f, 1.95f, -0.20f }, { -0.20f, 0.05f, 0.90f, 1.35f, -0.25f } }, .blade_swing = { 2.4f, 0.0f },
		.height = -0.018f, .bob = 0.024f, .bob_phase = 0.76f, .bob_times = 1, .rock = 0.110f, .rock_phase = 0.10f, .arch = 0.05f, .flex = 0.20f, .flex_phase = 0.31f,
		.neck_up = -0.48f, .head_up = -0.10f, .head_nod = 0.04f, .tail_up = 1.60f, .tail_wave = 0.05f, .ears_back = 0.35f
	};
	// (grazing)
	way_t eat = {
		.name = "eat", .seconds = 6.0f, .still = true, .graze = true, .blade_swing = { 1.0f, 0.0f }, .ahead = { 0.050f, 0.000f },
		.height = -0.026f, .pitch = -0.17f, .arch = 0.06f, .neck_up = -2.16f, .head_up = -1.30f, .tail_wave = 0.25f, .tail_times = 5
	};
	way_t bent = walk;
	bool ok;

	memset(moves, 0, sizeof(*moves));
	moves->jump_size = 1.2f;
	moves->tuck_place[0] = vector_of(0.034f, 0.235f, 0.135f);
	moves->tuck_place[1] = vector_of(0.038f, 0.170f, -0.300f);
	moves->tuck_lean[0] = 2.10f;
	moves->tuck_lean[1] = 1.15f;
	moves->die_middle = 0.050f;
	moves->die_half_width = 0.062f;
	moves->die_place[0] = vector_of(0.040f, 0.090f, 0.235f);
	moves->die_place[1] = vector_of(0.040f, 0.080f, -0.235f);
	moves->die_lean[0] = 0.45f;
	moves->die_lean[1] = 0.35f;
	ok = add_ways(animal, moves, &idle, &walk, &trot, &run);
	// Turning on the spot, step by step
	bent.seconds = 0.74f;
	bent.meters = 0.0f;
	bent.duty[0] = bent.duty[1] = 0.62f;
	bent.inward[0] = bent.inward[1] = 0.004f;
	bent.lift[0] = 0.052f;
	bent.lift[1] = 0.042f;
	bent.lean[0][2] = 0.30f;
	bent.lean[1][2] = 0.28f;
	bent.height = -0.028f;
	bent.neck_up = -0.10f;
	moves->paces.turn_degrees_per_second = TURN_DEGREES / bent.seconds;
	for (int side = 0; side < 2 && ok; side++)
	{
		float way = side == 0 ? 1.0f : -1.0f;

		bent.name = side == 0 ? "turn_left" : "turn_right";
		bent.turn_degrees = way * TURN_DEGREES;
		bent.bend = way * 0.55f;
		ok = add_way(animal, moves, &bent);
	}
	ok = ok && add_jump(animal, moves, &idle) && add_leap(animal, moves, &run) && add_way(animal, moves, &eat) && add_die(animal, moves, &idle);
	if (!ok)
	{
		animal_moves_destroy(moves);
	}
	return ok;
}

// An act: something it does where it stands (lies down, rears up, strikes),
// told by a few moments of it, eased from one to the next
#define ACT_KEYS_MOST 32

typedef struct
{
	float at;                              // seconds
	float pitch;                           // the body's, nose up
	float hip_up;                          // its hips, against standing
	float hip_ahead;
	float arch;
	float bend;                            // to its left
	float neck_up;
	float head_up;
	float jaw;
	float ears_back;
	float shut;                            // its eyes
	// Its feet against where they stand (left, then right): out, up, ahead;
	// how they lean
	float front[2][4];
	float hind[4];                         // both the same
	// 1: the front paws not on their places but held before its chest: from
	// the shoulder, as the chest lies (out, up, ahead)
	float held[2];
	float paw[2][3];
	float roll;                            // its hips', over to its right (the chest stays)
	float hind_aside;                      // both hind feet to its left
	// More for each hind foot alone (left, then right): up, ahead, leaning
	float hind_more[2][3];
	float tail_up;
	float tail_lies;                       // 1: along the ground, round to its left
	float look;                            // its neck alone, to its left
} act_key_t;

static float act_value(const act_key_t *keys, int count, size_t offset, float time)
{
	float at[ACT_KEYS_MOST];
	float values[ACT_KEYS_MOST];

	for (int k = 0; k < count; k++)
	{
		at[k] = keys[k].at;
		values[k] = *(const float *)((const char *)&keys[k] + offset);
	}
	return curve_through(at, values, count, time);
}

static bool add_act(const animal_t *animal, animal_moves_t *moves, const way_t *idle, const char *name, const act_key_t *keys, int count, bool loop, float breath)
{
	const float seconds = keys[count - 1].at;
	const animal_bone_t *bones = animal->bones;
	animal_clip_t *clip = clip_add(moves, name, seconds, loop, 60.0f);

	if (clip == NULL)
	{
		return false;
	}
	for (uint32_t frame = 0; frame < clip->frame_count; frame++)
	{
		float phase = (float)frame / (float)(clip->frame_count - 1);
		act_key_t now;
		way_t way = *idle;
		extra_t extra = { 0 };
		posture_t posture;
		vector_t hips = vector_subtract(bones[leg_bone(LEG_HIND_LEFT, LEG_UPPER)].place, bones[BONE_SPINE_2].place);
		vector_t turned;

		for (size_t offset = 0; offset < sizeof(now); offset += sizeof(float))
		{
			*(float *)((char *)&now + offset) = act_value(keys, count, offset, phase * seconds);
		}
		way.intent = true;
		way.pitch = now.pitch;
		way.arch = now.arch + breath * 0.5f * wave(phase * 2.0f);
		way.bend = now.bend;
		way.neck_up = now.neck_up;
		way.head_up = now.head_up;
		way.jaw = now.jaw;
		way.shut = now.shut;
		way.ears_back = now.ears_back;
		// (at phase 0)
		way.roll = now.roll / wave(0.10f);
		way.tail_up = now.tail_up;
		extra.tail_lies = now.tail_lies;
		extra.look = now.look;
		extra.folds = animal->kind->softer > 0.0f;
		// (the body turns about its hips, those go where told)
		hips.x = 0.0f;
		turned = turn_vector(turn_of(0.0f, now.pitch, 0.0f), hips);
		way.height = now.hip_up + hips.y - turned.y + breath * 0.06f * wave(phase * 2.0f);
		extra.ahead = now.hip_ahead + hips.z - turned.z;
		for (int pass = 0; pass < 2; pass++)
		{
			for (int leg = 0; leg < LEG_COUNT; leg++)
			{
				int side = side_of(leg) > 0.0f ? 0 : 1;
				const float *foot = is_front(leg) ? now.front[side] : now.hind;
				vector_t place = vector_add(bones[leg_bone(leg, LEG_TOES)].place, vector_of(side_of(leg) * foot[0], foot[1], foot[2]));

				if (is_front(leg) && pass == 1)
				{
					vector_t paw = vector_of(side_of(leg) * now.paw[side][0], now.paw[side][1], now.paw[side][2]);

					place = vector_mix(place, vector_add(posture.places[leg_bone(leg, LEG_UPPER)], turn_vector(posture.turns[BONE_CHEST], paw)), number_clamp(now.held[side], 0.0f, 1.0f));
				}
				extra.tuck[leg] = 1.0f;
				extra.tuck_lean[leg] = foot[3];
				if (!is_front(leg))
				{
					place = vector_add(place, vector_of(now.hind_aside, now.hind_more[side][0], now.hind_more[side][1]));
					extra.tuck_lean[leg] += now.hind_more[side][2];
				}
				extra.tuck_place[leg] = place;
			}
			take_posture(animal, &way, &extra, 0.0f, &posture);
		}
		pose_of(animal, &posture, &clip->frames[frame]);
		clip->overreach_meters = fmaxf(clip->overreach_meters, posture.overreach);
	}
	return true;
}

// The bear's, after films: the walk on its soles, rolling, 1.47 s a cycle,
// each hind foot down a little before the front one of its side; the
// gallop, its feet down one after the other, 0.55 s in the film, quicker
// here for its speed; rearing up to look round, its forepaws hanging. And
// what the game has its bear do (game/bear.c): lie down, sleep, get up,
// roar, strike. (Lengths as big as the fox: animal_kind.h, size)
bool bear_moves(const animal_t *animal, animal_moves_t *moves)
{
	way_t idle = {
		.name = "idle", .seconds = 7.0f, .still = true, .blinks = true, .blade_swing = { 1.0f, 0.0f }, .bob = 0.0016f, .bob_times = 2, .neck_up = -0.04f, .head_up = -0.16f
	};
	way_t walk = {
		.name = "walk", .seconds = 1.46f, .meters = 0.47f,
		// (hind left, front left, hind right, front right)
		.touch = { 0.19f, 0.69f, 0.0f, 0.5f }, .duty = { 0.72f, 0.74f }, .ahead = { 0.012f, 0.016f }, .inward = { 0.020f, 0.016f }, .lift = { 0.056f, 0.042f },
		.lean = { { -0.10f, 0.02f, 0.60f, 1.15f, -0.20f }, { -0.05f, 0.00f, 0.70f, 0.85f, -0.10f } }, .blade_swing = { 2.0f, 0.0f },
		.height = -0.008f, .bob = 0.0050f, .bob_phase = 0.10f, .bob_times = 2, .sway = 0.011f, .roll = 0.050f, .twist = 0.045f,
		.neck_up = -0.26f, .head_up = -0.38f, .head_nod = 0.030f
	};
	way_t trot = {
		.name = "trot", .seconds = 0.74f, .meters = 0.86f,
		.touch = { 0.06f, 0.56f, 0.5f, 0.0f }, .duty = { 0.48f, 0.48f }, .ahead = { 0.010f, 0.018f }, .inward = { 0.022f, 0.018f }, .lift = { 0.066f, 0.052f },
		.lean = { { -0.15f, 0.05f, 0.75f, 1.30f, -0.25f }, { -0.08f, 0.02f, 0.80f, 0.95f, -0.15f } }, .blade_swing = { 2.2f, 0.0f },
		.height = -0.014f, .bob = 0.0080f, .bob_phase = -0.42f, .bob_times = 2, .sway = 0.005f, .roll = 0.030f, .twist = 0.035f,
		.neck_up = -0.18f, .head_up = -0.26f, .head_nod = 0.020f
	};
	way_t run = {
		.name = "run", .seconds = 0.48f, .meters = 1.43f,
		.touch = { 0.63f, 0.44f, 0.0f, 0.21f }, .duty = { 0.25f, 0.25f }, .ahead = { 0.004f, 0.045f }, .inward = { 0.024f, 0.016f }, .lift = { 0.085f, 0.070f },
		.lean = { { -0.25f, 0.10f, 0.95f, 1.45f, -0.30f }, { -0.15f, 0.05f, 0.95f, 1.10f, -0.25f } }, .blade_swing = { 2.2f, 0.0f },
		.height = -0.020f, .bob = 0.016f, .bob_phase = 0.72f, .bob_times = 1, .rock = 0.130f, .rock_phase = 0.08f, .arch = 0.05f, .flex = 0.30f, .flex_phase = 0.29f,
		.jaw = 0.10f, .neck_up = -0.06f, .head_up = -0.16f, .head_nod = 0.04f, .ears_back = 0.25f
	};
	way_t eat = {
		.name = "eat", .seconds = 6.0f, .still = true, .graze = true, .blade_swing = { 1.0f, 0.0f }, .ahead = { -0.020f, 0.000f },
		.height = -0.040f, .pitch = -0.20f, .arch = 0.12f, .neck_up = -1.12f, .head_up = -0.85f
	};
	const float lying[4] = { 0.028f, 0.0f, 0.052f, 0.0f };
	const float forward[4] = { 0.010f, 0.0f, 0.150f, 0.05f };
	// Down: the front first, then behind; its chin to its paws
	act_key_t down[5] = {
		{ .at = 0.0f, .neck_up = -0.04f, .head_up = -0.16f },
		{ .at = 0.60f, .pitch = -0.20f, .hip_up = -0.020f, .arch = 0.10f, .neck_up = -0.20f, .head_up = -0.30f, .front = { { 0.004f, 0.012f, 0.070f, 0.25f }, { 0.004f, 0.0f, 0.020f, 0.0f } } },
		{ .at = 1.10f, .pitch = -0.26f, .hip_up = -0.080f, .arch = 0.14f, .neck_up = -0.15f, .head_up = -0.20f },
		{ .at = 1.70f, .pitch = -0.02f, .hip_up = -0.150f, .hip_ahead = -0.004f, .arch = 0.10f, .neck_up = -0.45f, .head_up = -0.15f },
		{ .at = 2.20f, .pitch = 0.00f, .hip_up = -0.152f, .hip_ahead = -0.004f, .arch = 0.10f, .neck_up = -1.06f, .head_up = 0.02f, .shut = 1.0f }
	};
	act_key_t asleep[2];
	act_key_t up[5];
	// Up on its hind legs, a look to either side, down again
	act_key_t rear[8] = {
		{ .at = 0.0f, .neck_up = -0.04f, .head_up = -0.16f },
		{ .at = 0.35f, .pitch = -0.06f, .hip_up = -0.035f, .arch = 0.12f, .neck_up = 0.05f, .head_up = -0.05f },
		{ .at = 0.95f, .pitch = 0.75f, .hip_up = -0.030f, .hip_ahead = 0.030f, .neck_up = 0.05f, .head_up = -0.10f },
		{ .at = 1.50f, .pitch = 1.30f, .hip_up = 0.004f, .hip_ahead = 0.046f, .neck_up = 0.00f, .head_up = -0.22f, .bend = 0.12f },
		{ .at = 2.40f, .pitch = 1.32f, .hip_up = 0.006f, .hip_ahead = 0.048f, .neck_up = 0.02f, .head_up = -0.20f, .bend = 0.42f },
		{ .at = 3.40f, .pitch = 1.32f, .hip_up = 0.006f, .hip_ahead = 0.048f, .neck_up = 0.02f, .head_up = -0.20f, .bend = -0.42f },
		{ .at = 4.10f, .pitch = 0.70f, .hip_up = -0.020f, .hip_ahead = 0.030f, .neck_up = -0.05f, .head_up = -0.15f },
		{ .at = 4.90f, .neck_up = -0.04f, .head_up = -0.16f }
	};
	// Its head low and out, then up with its mouth wide, stamping
	act_key_t roar[7] = {
		{ .at = 0.0f, .neck_up = -0.04f, .head_up = -0.16f },
		{ .at = 0.35f, .pitch = -0.10f, .hip_up = -0.012f, .hip_ahead = -0.020f, .arch = 0.12f, .neck_up = -0.45f, .head_up = -0.35f, .jaw = 0.05f, .ears_back = 0.5f },
		{ .at = 0.75f, .pitch = 0.06f, .hip_up = -0.020f, .hip_ahead = 0.030f, .neck_up = 0.10f, .head_up = 0.16f, .jaw = 0.62f, .ears_back = 0.9f, .shut = 0.15f, .bend = 0.10f },
		{ .at = 1.25f, .pitch = 0.05f, .hip_up = -0.020f, .hip_ahead = 0.034f, .neck_up = 0.04f, .head_up = 0.10f, .jaw = 0.70f, .ears_back = 0.9f, .bend = -0.16f },
		{ .at = 1.75f, .pitch = 0.02f, .hip_up = -0.018f, .hip_ahead = 0.030f, .neck_up = -0.06f, .head_up = 0.02f, .jaw = 0.60f, .ears_back = 0.9f, .bend = 0.12f },
		{ .at = 2.15f, .pitch = -0.04f, .hip_up = -0.010f, .neck_up = -0.30f, .head_up = -0.25f, .jaw = 0.12f, .ears_back = 0.6f },
		{ .at = 2.60f, .neck_up = -0.04f, .head_up = -0.16f }
	};
	// A blow of its right paw: half up, round and down, its mouth after it
	act_key_t strike[7] = {
		{ .at = 0.0f, .neck_up = -0.04f, .head_up = -0.16f, .ears_back = 0.6f },
		{ .at = 0.22f, .pitch = 0.18f, .hip_up = -0.040f, .hip_ahead = -0.012f, .arch = 0.10f, .neck_up = -0.10f, .head_up = -0.05f, .jaw = 0.25f, .ears_back = 0.9f, .bend = -0.25f },
		{ .at = 0.42f, .pitch = 0.62f, .hip_up = -0.025f, .hip_ahead = 0.040f, .neck_up = -0.10f, .head_up = 0.00f, .jaw = 0.55f, .ears_back = 0.9f, .bend = -0.35f },
		{ .at = 0.58f, .pitch = 0.40f, .hip_up = -0.015f, .hip_ahead = 0.075f, .neck_up = -0.12f, .head_up = -0.05f, .jaw = 0.60f, .ears_back = 0.9f, .bend = 0.30f },
		{ .at = 0.78f, .pitch = 0.02f, .hip_up = -0.030f, .hip_ahead = 0.070f, .arch = 0.06f, .neck_up = -0.30f, .head_up = -0.20f, .jaw = 0.45f, .ears_back = 0.8f, .bend = 0.25f },
		{ .at = 1.00f, .pitch = -0.04f, .hip_up = -0.020f, .hip_ahead = 0.030f, .neck_up = -0.20f, .head_up = -0.20f, .jaw = 0.12f, .ears_back = 0.6f, .bend = 0.08f },
		{ .at = 1.30f, .neck_up = -0.04f, .head_up = -0.16f }
	};
	way_t bent = walk;
	bool ok;

	for (int k = 2; k < 5; k++)
	{
		memcpy(down[k].front[0], forward, sizeof(forward));
		memcpy(down[k].front[1], forward, sizeof(forward));
	}
	memcpy(down[3].hind, lying, sizeof(lying));
	memcpy(down[4].hind, lying, sizeof(lying));
	asleep[0] = down[4];
	asleep[1] = down[4];
	asleep[0].at = 0.0f;
	asleep[1].at = 7.0f;
	for (int k = 0; k < 5; k++)
	{
		up[k] = down[4 - k];
		up[k].at = 0.80f * (down[4].at - down[4 - k].at);
	}
	for (int k = 2; k < 7; k++)
	{
		for (int side = 0; side < 2; side++)
		{
			const float hanging[3] = { 0.000f, -0.125f, -0.078f };

			rear[k].held[side] = k == 2 || k == 6 ? 0.75f : 1.0f;
			rear[k].front[side][3] = 0.75f;
			memcpy(rear[k].paw[side], hanging, sizeof(hanging));
		}
	}
	rear[4].paw[0][1] = -0.105f;
	{
		// (the right one: back and out, over, across and down)
		const float blow[7][3] = { { 0.0f, -0.20f, 0.0f }, { 0.050f, -0.120f, 0.020f }, { 0.095f, 0.010f, 0.095f }, { 0.010f, -0.050f, 0.185f }, { -0.060f, -0.200f, 0.110f }, { -0.010f, -0.22f, 0.03f }, { 0.0f, -0.20f, 0.0f } };
		const float other[7][3] = { { 0.0f, -0.20f, 0.0f }, { 0.0f, -0.180f, 0.010f }, { 0.010f, -0.130f, 0.060f }, { 0.010f, -0.160f, 0.080f }, { 0.0f, -0.20f, 0.0f }, { 0.0f, -0.20f, 0.0f }, { 0.0f, -0.20f, 0.0f } };
		const float held[7][2] = { { 0.0f, 0.0f }, { 0.0f, 0.9f }, { 1.0f, 1.0f }, { 0.9f, 1.0f }, { 0.0f, 0.7f }, { 0.0f, 0.0f }, { 0.0f, 0.0f } };

		for (int k = 0; k < 7; k++)
		{
			memcpy(strike[k].paw[0], other[k], sizeof(other[k]));
			memcpy(strike[k].paw[1], blow[k], sizeof(blow[k]));
			memcpy(strike[k].held, held[k], sizeof(held[k]));
			strike[k].front[1][3] = k == 2 ? -0.5f : (k == 3 ? 0.4f : 0.0f);
			// (down again a step ahead of where it stood)
			strike[k].front[0][2] = strike[k].front[1][2] = k == 4 ? 0.075f : (k == 5 ? 0.045f : 0.0f);
		}
	}
	memset(moves, 0, sizeof(*moves));
	moves->jump_size = 1.0f;
	moves->tuck_place[0] = vector_of(0.060f, 0.140f, 0.190f);
	moves->tuck_place[1] = vector_of(0.062f, 0.110f, -0.235f);
	moves->tuck_lean[0] = 1.20f;
	moves->tuck_lean[1] = 1.00f;
	moves->die_middle = 0.055f;
	moves->die_half_width = 0.112f;
	moves->die_place[0] = vector_of(0.075f, 0.085f, 0.225f);
	moves->die_place[1] = vector_of(0.080f, 0.070f, -0.190f);
	moves->die_lean[0] = 0.50f;
	moves->die_lean[1] = 0.40f;
	ok = add_ways(animal, moves, &idle, &walk, &trot, &run);
	// Turning on the spot, step by step
	bent.seconds = 1.20f;
	bent.meters = 0.0f;
	bent.duty[0] = bent.duty[1] = 0.64f;
	bent.inward[0] = bent.inward[1] = 0.004f;
	bent.ahead[0] = bent.ahead[1] = 0.0f;
	bent.lean[0][2] = 0.30f;
	bent.lean[1][2] = 0.35f;
	bent.height = -0.016f;
	moves->paces.turn_degrees_per_second = TURN_DEGREES / bent.seconds;
	for (int side = 0; side < 2 && ok; side++)
	{
		float way = side == 0 ? 1.0f : -1.0f;

		bent.name = side == 0 ? "turn_left" : "turn_right";
		bent.turn_degrees = way * TURN_DEGREES;
		bent.bend = way * 0.55f;
		ok = add_way(animal, moves, &bent);
	}
	ok = ok && add_jump(animal, moves, &idle) && add_leap(animal, moves, &run) && add_way(animal, moves, &eat) && add_die(animal, moves, &idle)
		&& add_act(animal, moves, &idle, "lie_down", down, 5, false, 0.0f) && add_act(animal, moves, &idle, "sleep_idle", asleep, 2, true, 0.05f)
		&& add_act(animal, moves, &idle, "get_up", up, 5, false, 0.0f) && add_act(animal, moves, &idle, "idle_break", rear, 8, false, 0.0f)
		&& add_act(animal, moves, &idle, "roar", roar, 7, false, 0.0f) && add_act(animal, moves, &idle, "attack", strike, 7, false, 0.0f);
	if (!ok)
	{
		animal_moves_destroy(moves);
	}
	return ok;
}

// A cow's front foot when it is down on that knee: the hoof under its
// elbow, sole up (an act_key_t's front: out, up, ahead, leaning)
#define KNEELING 0.0f, -0.022f, -0.086f, 1.58f

// The cow's, after films of cows on a road and let out to grass in spring.
// (Its trot is the deer's, slower)
bool cow_moves(const animal_t *animal, animal_moves_t *moves)
{
	way_t idle = {
		.name = "idle", .seconds = 7.0f, .still = true, .blade_swing = { 1.0f, 0.0f }, .bob = 0.0008f, .bob_times = 2, .neck_up = 0.02f, .head_up = -0.62f, .blinks = true,
		.tail_wave = 0.03f, .tail_times = 2
	};
	// Its hind foot comes down in the front one's print just as that lifts;
	// the front one is folded up at the knee, its hoof thrown back, the hind
	// one hardly clears the ground. Its head low, nodding as each front foot
	// lands
	way_t walk = {
		.name = "walk", .seconds = 1.25f, .meters = 0.44f,
		// (front left, front right, hind left, hind right)
		.touch = { 0.27f, 0.77f, 0.0f, 0.5f }, .duty = { 0.67f, 0.68f }, .ahead = { 0.014f, 0.000f }, .inward = { 0.018f, -0.004f }, .lift = { 0.046f, 0.024f },
		.lean = { { -0.20f, 0.00f, 0.36f, 1.62f, -0.18f }, { -0.14f, 0.00f, 0.52f, 0.70f, -0.12f } }, .blade_swing = { 2.4f, 0.0f },
		.height = -0.013f, .bob = 0.0040f, .bob_phase = 0.10f, .bob_times = 2, .sway = 0.005f, .roll = 0.022f, .twist = 0.030f,
		.neck_up = -0.20f, .head_up = -0.66f, .head_nod = 0.055f, .tail_wave = 0.05f
	};
	way_t trot = {
		.name = "trot", .seconds = 0.76f, .meters = 0.68f,
		.touch = { 0.0f, 0.5f, 0.5f, 0.0f }, .duty = { 0.42f, 0.42f }, .ahead = { 0.012f, 0.004f }, .inward = { 0.018f, -0.004f }, .lift = { 0.062f, 0.046f },
		.lean = { { -0.18f, 0.02f, 0.65f, 1.60f, -0.15f }, { -0.15f, 0.00f, 0.55f, 0.90f, -0.15f } }, .blade_swing = { 2.4f, 0.0f },
		.height = -0.012f, .bob = 0.0080f, .bob_phase = -0.42f, .bob_times = 2, .roll = 0.010f, .twist = 0.022f,
		.neck_up = -0.14f, .head_up = -0.60f, .head_nod = 0.020f, .tail_up = 0.55f, .tail_wave = 0.08f
	};
	// Heavy, never off the ground for long: both hind feet, then both front
	// ones; the hind ones push it nose up and stay behind, the rump is thrown
	// up over the front ones. The tail up, its end whipping
	way_t run = {
		.name = "run", .seconds = 0.54f, .meters = 0.66f,
		.touch = { 0.54f, 0.64f, 0.0f, 0.09f }, .duty = { 0.37f, 0.37f }, .ahead = { 0.022f, -0.018f }, .inward = { 0.018f, -0.008f }, .lift = { 0.075f, 0.075f },
		.lean = { { -0.24f, 0.00f, 0.45f, 1.75f, -0.22f }, { -0.18f, 0.05f, 0.75f, 1.30f, -0.18f } }, .blade_swing = { 2.4f, 0.0f },
		.height = -0.016f, .bob = 0.010f, .bob_phase = 0.75f, .bob_times = 1, .rock = 0.105f, .rock_phase = 0.95f, .arch = 0.02f, .flex = 0.09f, .flex_phase = 0.30f,
		.neck_up = -0.16f, .head_up = -0.60f, .head_nod = 0.05f, .tail_up = 1.65f, .tail_wave = 0.10f, .tail_loose = 2.5f, .ears_back = 0.30f
	};
	// Down: on one knee, on the other, its rump up; the hind feet a step
	// under it, down on its right hip, then its chest up and settled
	act_key_t down[9] = {
		{ .at = 0.0f, .neck_up = 0.02f, .head_up = -0.62f },
		{ .at = 0.32f, .pitch = -0.04f, .neck_up = -0.25f, .head_up = -0.78f, .front = { { 0.0f, 0.030f, -0.040f, 0.90f } } },
		{ .at = 0.66f, .pitch = -0.19f, .hip_up = -0.010f, .arch = 0.05f, .neck_up = -0.22f, .head_up = -0.70f, .front = { { KNEELING }, { 0.0f, 0.028f, -0.045f, 0.90f } } },
		{ .at = 0.95f, .pitch = -0.29f, .hip_up = -0.018f, .arch = 0.08f, .neck_up = -0.34f, .head_up = -0.72f, .front = { { KNEELING }, { KNEELING } }, .hind_more = { { 0.022f, 0.030f, 0.25f } } },
		{ .at = 1.20f, .pitch = -0.29f, .hip_up = -0.026f, .arch = 0.11f, .neck_up = -0.36f, .head_up = -0.70f, .front = { { KNEELING }, { KNEELING } },
			.hind_more = { { 0.0f, 0.070f, 0.0f }, { 0.022f, 0.030f, 0.25f } } },
		{ .at = 1.50f, .pitch = -0.26f, .hip_up = -0.050f, .hip_ahead = -0.004f, .arch = 0.12f, .neck_up = -0.30f, .head_up = -0.68f, .roll = 0.05f, .front = { { KNEELING }, { KNEELING } },
			.hind = { 0.0f, 0.0f, 0.070f, -0.12f } },
		{ .at = 1.88f, .tail_lies = 0.40f, .pitch = -0.13f, .hip_up = -0.130f, .hip_ahead = -0.024f, .arch = 0.10f, .neck_up = -0.12f, .head_up = -0.62f, .roll = 0.30f, .front = { { KNEELING }, { KNEELING } },
			.hind = { 0.004f, -0.010f, 0.070f, -0.85f }, .hind_aside = 0.034f },
		{ .at = 2.22f, .tail_lies = 0.92f, .pitch = 0.05f, .hip_up = -0.192f, .hip_ahead = -0.050f, .arch = 0.05f, .neck_up = 0.22f, .head_up = -0.42f, .roll = 0.46f, .front = { { KNEELING }, { KNEELING } },
			.hind = { 0.008f, -0.022f, 0.070f, -1.38f }, .hind_aside = 0.058f },
		{ .at = 2.67f, .tail_lies = 1.0f, .pitch = -0.01f, .hip_up = -0.196f, .hip_ahead = -0.056f, .arch = 0.05f, .neck_up = 0.16f, .head_up = -0.52f, .roll = 0.42f, .front = { { KNEELING }, { KNEELING } },
			.hind = { 0.008f, -0.022f, 0.070f, -1.38f }, .hind_aside = 0.058f }
	};
	// Up, the other end first: it throws its head and neck ahead, that lifts
	// the rump; then one front foot, then the other
	act_key_t up[8] = {
		down[8],
		{ .at = 0.42f, .tail_lies = 0.90f, .pitch = 0.04f, .hip_up = -0.180f, .hip_ahead = -0.050f, .arch = 0.08f, .neck_up = 0.18f, .head_up = -0.40f, .roll = 0.26f, .front = { { KNEELING }, { KNEELING } },
			.hind = { 0.006f, -0.018f, 0.066f, -1.20f }, .hind_aside = 0.040f },
		{ .at = 0.86f, .tail_lies = 0.25f, .pitch = -0.19f, .hip_up = -0.095f, .hip_ahead = -0.004f, .arch = 0.10f, .neck_up = -0.42f, .head_up = -0.55f, .roll = 0.05f, .front = { { KNEELING }, { KNEELING } },
			.hind = { 0.0f, 0.0f, 0.066f, -0.45f }, .hind_aside = 0.006f },
		{ .at = 1.22f, .pitch = -0.30f, .hip_up = -0.014f, .arch = 0.05f, .neck_up = -0.30f, .head_up = -0.68f, .front = { { KNEELING }, { KNEELING } }, .hind = { 0.0f, 0.0f, 0.066f, -0.05f } },
		{ .at = 1.60f, .pitch = -0.26f, .hip_up = -0.012f, .neck_up = -0.12f, .head_up = -0.62f, .front = { { KNEELING }, { 0.0f, 0.040f, 0.020f, 0.55f } },
			.hind = { 0.0f, 0.0f, 0.066f, 0.0f }, .hind_more = { { 0.018f, -0.030f, 0.15f } } },
		{ .at = 1.92f, .pitch = -0.17f, .hip_up = -0.010f, .neck_up = 0.02f, .head_up = -0.56f, .front = { { -0.0f, 0.004f, -0.080f, 1.35f }, { 0.0f, 0.0f, 0.030f, 0.0f } },
			.hind_more = { { 0.0f, 0.0f, 0.0f }, { 0.018f, 0.036f, 0.15f } } },
		{ .at = 2.26f, .pitch = -0.04f, .hip_up = -0.006f, .neck_up = 0.06f, .head_up = -0.56f, .front = { { 0.0f, 0.040f, -0.010f, 0.60f }, { 0.0f, 0.0f, 0.016f, 0.05f } } },
		{ .at = 2.67f, .neck_up = 0.02f, .head_up = -0.62f }
	};
	// Grazing, once down and up again: it tears at the grass a little to
	// one side and the other, lifts its nose a while, goes on
	act_key_t graze[25];
	// Lying: it chews its cud, stops, swallows, goes on
	act_key_t asleep[29];
	// Its head round to its flank, licking it
	act_key_t lick[8] = {
		{ .at = 0.0f, .neck_up = 0.02f, .head_up = -0.62f },
		{ .at = 0.85f, .neck_up = -0.02f, .head_up = -0.45f, .bend = 0.36f, .look = 0.95f },
		{ .at = 1.45f, .neck_up = -0.16f, .head_up = -0.62f, .bend = 0.50f, .look = 1.42f, .hip_up = -0.004f, .jaw = 0.10f, .ears_back = 0.3f, .shut = 0.3f },
		{ .at = 1.88f, .neck_up = -0.02f, .head_up = -0.40f, .bend = 0.50f, .look = 1.42f, .hip_up = -0.004f, .jaw = 0.03f, .ears_back = 0.3f, .shut = 0.5f },
		{ .at = 2.30f, .neck_up = -0.18f, .head_up = -0.64f, .bend = 0.50f, .look = 1.45f, .hip_up = -0.004f, .jaw = 0.10f, .ears_back = 0.3f, .shut = 0.3f },
		{ .at = 2.72f, .neck_up = -0.02f, .head_up = -0.40f, .bend = 0.48f, .look = 1.40f, .hip_up = -0.004f, .jaw = 0.03f, .ears_back = 0.3f, .shut = 0.5f },
		{ .at = 3.45f, .neck_up = 0.05f, .head_up = -0.52f, .bend = 0.18f, .look = 0.50f },
		{ .at = 4.27f, .neck_up = 0.02f, .head_up = -0.62f }
	};
	// Struck: it starts up, its head thrown high
	act_key_t hurt[4] = {
		{ .at = 0.0f, .neck_up = 0.02f, .head_up = -0.62f },
		{ .at = 0.12f, .pitch = 0.03f, .hip_up = -0.022f, .arch = 0.16f, .neck_up = 0.34f, .head_up = -0.20f, .jaw = 0.22f, .ears_back = 0.9f, .bend = 0.14f, .tail_up = 0.5f },
		{ .at = 0.30f, .pitch = -0.02f, .hip_up = -0.012f, .arch = 0.05f, .neck_up = 0.16f, .head_up = -0.40f, .jaw = 0.10f, .ears_back = 0.7f, .bend = -0.06f, .tail_up = 0.3f },
		{ .at = 0.62f, .neck_up = 0.02f, .head_up = -0.62f }
	};
	way_t bent = walk;
	bool ok;

	up[0].at = 0.0f;
	for (int k = 0; k < 25; k++)
	{
		float at = 0.25f * (float)k;
		float down_now = number_ease(at / 1.10f) * (1.0f - number_ease((at - 4.95f) / 1.05f));
		float lifted = number_ease((at - 2.90f) / 0.40f) * (1.0f - number_ease((at - 3.70f) / 0.40f));
		bool tears = down_now > 0.95f && lifted < 0.1f;
		float off = down_now * (1.0f - 0.16f * lifted);

		graze[k] = down[0];
		graze[k].at = at;
		graze[k].pitch = -0.075f * down_now;
		graze[k].hip_up = -0.010f * down_now;
		graze[k].arch = 0.05f * down_now;
		graze[k].neck_up = 0.02f - 1.32f * off;
		graze[k].head_up = -0.62f - 0.60f * off + (tears ? (k % 2 == 0 ? 0.05f : -0.05f) : 0.0f);
		graze[k].look = 0.20f * down_now * wave(at / 3.6f);
		graze[k].jaw = tears ? (k % 2 == 0 ? 0.075f : 0.015f) : (lifted > 0.5f ? (k % 2 == 0 ? 0.045f : 0.010f) : 0.0f);
	}
	for (int k = 0; k < 29; k++)
	{
		bool chews = k >= 2 && k <= 23;

		asleep[k] = down[8];
		asleep[k].at = 0.25f * (float)k;
		asleep[k].jaw = chews && k % 4 == 0 ? 0.055f : (chews && k % 2 == 0 ? 0.010f : (chews ? 0.030f : 0.0f));
		asleep[k].neck_up += k == 25 || k == 26 ? 0.05f : 0.0f;
		asleep[k].head_up += k == 25 || k == 26 ? 0.06f : 0.0f;
		asleep[k].shut = 0.30f;
	}
	asleep[0].shut = asleep[28].shut = down[8].shut;

	memset(moves, 0, sizeof(*moves));
	moves->jump_size = 1.2f;
	moves->tuck_place[0] = vector_of(0.034f, 0.235f, 0.135f);
	moves->tuck_place[1] = vector_of(0.038f, 0.170f, -0.300f);
	moves->tuck_lean[0] = 2.10f;
	moves->tuck_lean[1] = 1.15f;
	moves->die_middle = 0.083f;
	moves->die_half_width = 0.112f;
	moves->die_place[0] = vector_of(0.088f, 0.090f, 0.235f);
	moves->die_place[1] = vector_of(0.088f, 0.080f, -0.235f);
	moves->die_lean[0] = 0.45f;
	moves->die_lean[1] = 0.35f;
	ok = add_ways(animal, moves, &idle, &walk, &trot, &run);
	// Turning on the spot: slowly, in small steps, its head first
	bent.seconds = 1.15f;
	bent.meters = 0.0f;
	bent.duty[0] = bent.duty[1] = 0.70f;
	bent.ahead[0] = bent.ahead[1] = 0.0f;
	bent.inward[0] = 0.010f;
	bent.inward[1] = -0.004f;
	bent.lift[0] = 0.034f;
	bent.lift[1] = 0.024f;
	bent.lean[0][2] = 0.15f;
	bent.lean[0][3] = 1.05f;
	bent.lean[1][2] = 0.20f;
	bent.lean[1][3] = 0.55f;
	bent.height = -0.008f;
	bent.neck_up = -0.10f;
	bent.head_nod = 0.02f;
	moves->paces.turn_degrees_per_second = 42.0f / bent.seconds;
	for (int side = 0; side < 2 && ok; side++)
	{
		float way = side == 0 ? 1.0f : -1.0f;

		bent.name = side == 0 ? "turn_left" : "turn_right";
		bent.turn_degrees = way * 42.0f;
		bent.bend = way * 0.42f;
		ok = add_way(animal, moves, &bent);
	}
	ok = ok && add_act(animal, moves, &idle, "eat", graze, 25, false, 0.0f) && add_die(animal, moves, &idle)
		&& add_act(animal, moves, &idle, "lie_down", down, 9, false, 0.0f) && add_act(animal, moves, &idle, "sleep_idle", asleep, 29, true, 0.05f)
		&& add_act(animal, moves, &idle, "get_up", up, 8, false, 0.0f) && add_act(animal, moves, &idle, "idle_break", lick, 8, false, 0.0f)
		&& add_act(animal, moves, &idle, "pain", hurt, 4, false, 0.0f);
	if (!ok)
	{
		animal_moves_destroy(moves);
	}
	return ok;
}

void animal_moves_resize(animal_moves_t *moves, float size)
{
	animal_paces_t *paces = &moves->paces;
	float *const lengths[] = { &paces->walk_cycle_meters, &paces->walk_meters_per_second, &paces->trot_cycle_meters, &paces->trot_meters_per_second,
		&paces->run_cycle_meters, &paces->run_meters_per_second, &paces->jump_center[0], &paces->jump_center[1], &paces->jump_ends[0], &paces->jump_ends[1],
		&paces->leap_center[0], &paces->leap_center[1], &paces->leap_ends[0], &paces->leap_ends[1] };

	for (size_t k = 0; k < sizeof(lengths) / sizeof(lengths[0]); k++)
	{
		*lengths[k] *= size;
	}
	for (int c = 0; c < moves->count; c++)
	{
		moves->clips[c].overreach_meters *= size;
		for (uint32_t frame = 0; frame < moves->clips[c].frame_count; frame++)
		{
			for (int bone = 0; bone < ANIMAL_BONES; bone++)
			{
				for (int k = 0; k < 3; k++)
				{
					moves->clips[c].frames[frame].keys[bone].translation[k] *= size;
				}
			}
		}
	}
}
