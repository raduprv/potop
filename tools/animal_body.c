// An animal's body: see animal_body.h

#include <stdio.h>
#include <stdlib.h>

#include "animal_kind.h"

#define FLESH_MELT_METERS 0.007f           // how far one cone melts into the next
#define SKIN_BLEND_METERS 0.013f           // how far a joint's bend spreads over the skin
#define FUR_BLEND_METERS 0.020f            // how far one part's fur eases into the next's
#define FUR_THICKNESS 0.42f                // the skin under the outline: so much of the fur's length

void bone_set(animal_t *animal, int bone, const char *name, int parent, float x, float y, float z)
{
	snprintf(animal->bones[bone].name, sizeof(animal->bones[bone].name), "%s", name);
	animal->bones[bone].parent = parent;
	animal->bones[bone].place = vector_of(x, y, z);
}

void leg_bones_set(animal_t *animal, const float front_places[LEG_BONES][3], const float hind_places[LEG_BONES][3])
{
	static const char *const legs[LEG_COUNT] = { "front_left", "front_right", "hind_left", "hind_right" };
	static const char *const front[LEG_BONES] = { "shoulder_", "upper_arm_", "forearm_", "foot_", "toe_" };
	static const char *const hind[LEG_BONES] = { "hip_", "thigh_", "shin_", "foot_", "toe_" };

	for (int leg = 0; leg < LEG_COUNT; leg++)
	{
		bool is_front = leg == LEG_FRONT_LEFT || leg == LEG_FRONT_RIGHT;
		float side = leg == LEG_FRONT_LEFT || leg == LEG_HIND_LEFT ? 1.0f : -1.0f;

		for (int k = 0; k < LEG_BONES; k++)
		{
			char name[ACTOR_FILE_NAME_LENGTH];
			const float *joint = is_front ? front_places[k] : hind_places[k];

			snprintf(name, sizeof(name), "%s%s", is_front ? front[k] : hind[k], legs[leg]);
			bone_set(animal, leg_bone(leg, k), name, k == 0 ? (is_front ? BONE_CHEST : BONE_PELVIS) : leg_bone(leg, k - 1), side * joint[0], joint[1], joint[2]);
		}
	}
}

static void fox_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	static const float tail[6][2] = { { 0.372f, -0.255f }, { 0.354f, -0.310f }, { 0.323f, -0.362f }, { 0.289f, -0.410f }, { 0.258f, -0.460f }, { 0.234f, -0.513f } };
	// (its left legs, standing: x, y, z of each joint)
	static const float front_joints[LEG_BONES][3] = { { 0.030f, 0.415f, 0.130f }, { 0.050f, 0.300f, 0.185f }, { 0.052f, 0.208f, 0.118f },
		{ 0.048f, 0.080f, 0.128f }, { 0.048f, 0.021f, 0.142f } };
	static const float hind_joints[LEG_BONES][3] = { { 0.020f, 0.385f, -0.200f }, { 0.044f, 0.350f, -0.205f }, { 0.056f, 0.232f, -0.140f },
		{ 0.048f, 0.118f, -0.252f }, { 0.048f, 0.021f, -0.226f } };

	bone_set(animal, BONE_ROOT, "root", -1, 0.0f, 0.0f, 0.0f);
	bone_set(animal, BONE_PELVIS, "pelvis", BONE_ROOT, 0.0f, 0.370f, -0.195f);
	bone_set(animal, BONE_SPINE_1, "spine_1", BONE_PELVIS, 0.0f, 0.386f, -0.120f);
	bone_set(animal, BONE_SPINE_2, "spine_2", BONE_SPINE_1, 0.0f, 0.390f, -0.035f);
	bone_set(animal, BONE_CHEST, "chest", BONE_SPINE_2, 0.0f, 0.383f, 0.050f);
	bone_set(animal, BONE_NECK_1, "neck_1", BONE_CHEST, 0.0f, 0.392f, 0.175f);
	bone_set(animal, BONE_NECK_2, "neck_2", BONE_NECK_1, 0.0f, 0.437f, 0.232f);
	bone_set(animal, BONE_HEAD, "head", BONE_NECK_2, 0.0f, 0.483f, 0.282f);
	bone_set(animal, BONE_JAW, "jaw", BONE_HEAD, 0.0f, 0.468f, 0.312f);
	bone_set(animal, BONE_EAR_LEFT, "ear_left", BONE_HEAD, 0.030f, 0.530f, 0.292f);
	bone_set(animal, BONE_EAR_RIGHT, "ear_right", BONE_HEAD, -0.030f, 0.530f, 0.292f);
	for (int k = 0; k < 6; k++)
	{
		bone_set(animal, BONE_TAIL_1 + k, tail_names[k], k == 0 ? BONE_PELVIS : BONE_TAIL_1 + k - 1, 0.0f, tail[k][0], tail[k][1]);
	}
	leg_bones_set(animal, front_joints, hind_joints);
}

cone_t *cone_add(flesh_t *flesh, int bone, vector_t from, float from_radius, vector_t to, float to_radius, float narrow)
{
	cone_t *cone = &flesh->cones[flesh->count < ANIMAL_CONES_MOST ? flesh->count++ : ANIMAL_CONES_MOST - 1];

	memset(cone, 0, sizeof(*cone));
	cone->bone = bone;
	cone->from = from;
	cone->to = to;
	cone->from_radius = from_radius;
	cone->to_radius = to_radius;
	cone->narrow = narrow;
	return cone;
}

// Its fur: how long, which way it lies, how far over (0: standing, 1: flat)
void furred(cone_t *cone, float length, float x, float y, float z, float lean)
{
	cone->fur_length = length;
	cone->combed = vector_scale(vector_unit(vector_of(x, y, z)), lean);
}

vector_t moved(vector_t place, float x, float y, float z)
{
	return vector_add(place, vector_of(x, y, z));
}

static void fox_head(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	vector_t head = b[BONE_HEAD].place;

	// The skull, broad between the ears
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.016f, 0.006f), 0.041f, moved(head, 0.0f, 0.016f, 0.036f), 0.036f, 1.12f), 0.009f, 0.0f, 0.1f, -1.0f, 0.88f);
	// The forehead down to the nose
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.020f, 0.046f), 0.024f, moved(head, 0.0f, 0.004f, 0.084f), 0.0165f, 0.95f), 0.004f, 0.0f, 0.1f, -1.0f, 0.92f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.002f, 0.080f), 0.0165f, moved(head, 0.0f, -0.008f, 0.130f), 0.0098f, 0.95f), 0.0022f, 0.0f, 0.1f, -1.0f, 0.94f);
	// Its nose
	cone_add(flesh, BONE_HEAD, moved(head, 0.0f, -0.0040f, 0.1330f), 0.0062f, moved(head, 0.0f, -0.0050f, 0.1365f), 0.0052f, 1.25f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;
		cone_t *cone;

		// The brow over the eye, the cheekbone, the cheek's ruff
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.017f, 0.031f, 0.044f), 0.011f, moved(head, x * 0.013f, 0.025f, 0.064f), 0.009f, 1.0f), 0.004f, x * 0.3f, 0.2f, -1.0f, 0.90f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.029f, -0.002f, 0.016f), 0.026f, moved(head, x * 0.014f, -0.002f, 0.070f), 0.0145f, 1.0f), 0.010f, x * 0.35f, -0.35f, -1.0f, 0.80f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.034f, -0.014f, -0.004f), 0.024f, moved(head, x * 0.030f, -0.012f, 0.020f), 0.022f, 1.0f), 0.020f, x * 0.55f, -0.55f, -1.0f, 0.70f);
		// The upper lip
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.0085f, -0.009f, 0.086f), 0.0095f, moved(head, x * 0.0045f, -0.0125f, 0.126f), 0.0072f, 1.0f), 0.0022f, 0.0f, -0.2f, -1.0f, 0.92f);
		cone = cone_add(flesh, ear, moved(b[ear].place, x * -0.002f, -0.012f, 0.002f), 0.0255f, moved(b[ear].place, x * 0.016f, 0.070f, -0.002f), 0.0045f, x);
		cone->ear = true;
		furred(cone, 0.0035f, x * 0.1f, 1.0f, -0.1f, 0.90f);
	}
	furred(cone_add(flesh, BONE_JAW, moved(b[BONE_JAW].place, 0.0f, -0.002f, 0.0f), 0.0165f, moved(b[BONE_JAW].place, 0.0f, -0.0065f, 0.086f), 0.0066f, 1.0f), 0.0035f, 0.0f, -0.3f, -1.0f, 0.88f);
}

static void fox_flesh(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	static const float tail_radius[7] = { 0.021f, 0.027f, 0.035f, 0.040f, 0.039f, 0.032f, 0.010f };
	static const float tail_fur[6] = { 0.021f, 0.025f, 0.029f, 0.031f, 0.030f, 0.027f };

	// The trunk: deep at the chest, tucked up at the loins
	furred(cone_add(flesh, BONE_PELVIS, moved(b[BONE_PELVIS].place, 0.0f, -0.012f, -0.035f), 0.058f, moved(b[BONE_PELVIS].place, 0.0f, -0.012f, 0.030f), 0.062f, 0.86f), 0.022f, 0.0f, -0.25f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_1, moved(b[BONE_SPINE_1].place, 0.0f, -0.032f, 0.000f), 0.062f, moved(b[BONE_SPINE_1].place, 0.0f, -0.038f, 0.060f), 0.068f, 0.86f), 0.023f, 0.0f, -0.30f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_2, moved(b[BONE_SPINE_2].place, 0.0f, -0.045f, 0.000f), 0.071f, moved(b[BONE_SPINE_2].place, 0.0f, -0.050f, 0.060f), 0.077f, 0.82f), 0.023f, 0.0f, -0.35f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.050f, 0.010f), 0.081f, moved(b[BONE_CHEST].place, 0.0f, -0.052f, 0.085f), 0.079f, 0.78f), 0.024f, 0.0f, -0.40f, -1.0f, 0.78f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.040f, 0.085f), 0.074f, moved(b[BONE_CHEST].place, 0.0f, -0.045f, 0.140f), 0.060f, 0.82f), 0.028f, 0.0f, -1.0f, -0.55f, 0.72f);
	// Its neck, with the ruff
	furred(cone_add(flesh, BONE_NECK_1, moved(b[BONE_NECK_1].place, 0.0f, -0.020f, -0.020f), 0.066f, moved(b[BONE_NECK_2].place, 0.0f, -0.016f, 0.0f), 0.058f, 0.92f), 0.032f, 0.0f, -0.80f, -1.0f, 0.70f);
	furred(cone_add(flesh, BONE_NECK_2, moved(b[BONE_NECK_2].place, 0.0f, -0.014f, 0.0f), 0.057f, moved(b[BONE_HEAD].place, 0.0f, -0.004f, -0.006f), 0.047f, 0.98f), 0.028f, 0.0f, -0.70f, -1.0f, 0.72f);
	fox_head(animal, flesh);
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, -0.022f, -0.072f);
		vector_t along = vector_subtract(end, b[BONE_TAIL_1 + k].place);

		furred(cone_add(flesh, BONE_TAIL_1 + k, b[BONE_TAIL_1 + k].place, tail_radius[k], end, tail_radius[k + 1], 0.95f), tail_fur[k], along.x, along.y, along.z, 0.72f);
	}
	for (int leg = 0; leg < LEG_COUNT; leg++)
	{
		bool is_front = leg == LEG_FRONT_LEFT || leg == LEG_FRONT_RIGHT;
		float x = leg == LEG_FRONT_LEFT || leg == LEG_HIND_LEFT ? 1.0f : -1.0f;
		vector_t blade = b[leg_bone(leg, LEG_BLADE)].place;
		vector_t upper = b[leg_bone(leg, LEG_UPPER)].place;
		vector_t lower = b[leg_bone(leg, LEG_LOWER)].place;
		vector_t foot = b[leg_bone(leg, LEG_FOOT)].place;
		vector_t toes = b[leg_bone(leg, LEG_TOES)].place;

		if (is_front)
		{
			furred(cone_add(flesh, leg_bone(leg, LEG_BLADE), moved(blade, 0.0f, -0.026f, 0.0f), 0.022f, moved(upper, x * -0.006f, 0.006f, -0.010f), 0.035f, 0.7f), 0.022f, 0.0f, -0.8f, -1.0f, 0.80f);
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.004f, 0.0f, -0.008f), 0.037f, moved(lower, 0.0f, 0.008f, 0.004f), 0.026f, 0.72f), 0.016f, 0.0f, -1.0f, -0.5f, 0.82f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, 0.004f), 0.0235f, foot, 0.0130f, 0.85f), 0.0055f, 0.0f, -1.0f, -0.25f, 0.88f);
			furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), foot, 0.0135f, moved(toes, 0.0f, 0.002f, 0.0f), 0.0145f, 1.0f), 0.0045f, 0.0f, -1.0f, 0.1f, 0.90f);
		}
		else
		{
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.006f, -0.012f, -0.004f), 0.055f, moved(lower, x * -0.002f, 0.016f, -0.008f), 0.036f, 0.64f), 0.021f, 0.0f, -1.0f, -0.8f, 0.80f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, -0.008f), 0.0305f, vector_mix(lower, foot, 0.62f), 0.0165f, 0.75f), 0.012f, 0.0f, -1.0f, -0.6f, 0.85f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), vector_mix(lower, foot, 0.55f), 0.0165f, foot, 0.0120f, 0.9f), 0.0055f, 0.0f, -1.0f, -0.5f, 0.88f);
			furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), moved(foot, 0.0f, 0.004f, -0.003f), 0.0130f, moved(toes, 0.0f, 0.002f, 0.0f), 0.0138f, 0.95f), 0.0050f, 0.0f, -1.0f, 0.2f, 0.90f);
		}
		// Its paw: the pad, four toes side by side, the middle ones ahead
		furred(cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, 0.0f, -0.006f, 0.000f), 0.0145f, moved(toes, 0.0f, -0.008f, 0.010f), 0.0120f, 1.15f), 0.0035f, 0.0f, -0.4f, 1.0f, 0.90f);
		for (int k = 0; k < 4; k++)
		{
			float out = ((float)k - 1.5f) * 0.0078f;
			float ahead = k == 1 || k == 2 ? 0.030f : 0.023f;

			furred(cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.7f, -0.006f, 0.008f), 0.0072f, moved(toes, out, -0.0125f, ahead), 0.0068f, 0.9f), 0.0030f, 0.0f, -0.4f, 1.0f, 0.90f);
		}
	}
}

// An ear: a leaf from its root to its tip, cupped forward and a little out
static float ear_distance(const cone_t *cone, vector_t p)
{
	float x = cone->narrow > 0.0f ? 1.0f : -1.0f;
	float thick = fabsf(cone->narrow);
	vector_t along = vector_subtract(cone->to, cone->from);
	float length = vector_size(along);
	vector_t up = vector_scale(along, 1.0f / length);
	vector_t ahead = vector_unit(vector_of(x * 0.50f, 0.0f, 0.87f));
	vector_t across = vector_unit(vector_cross(up, ahead));
	vector_t to = vector_subtract(p, cone->from);
	float t = vector_dot(to, up) / length;
	float side = vector_dot(to, across);
	float depth;
	float clamped = number_clamp(t, 0.0f, 1.0f);
	float width = cone->from_radius * powf(1.0f - clamped * clamped, 0.62f) * (0.80f + 0.35f * sinf(ANIMAL_PI * number_clamp(clamped * 0.9f + 0.1f, 0.0f, 1.0f))) + cone->to_radius * clamped;
	float bent = side / fmaxf(width, 0.004f);
	float past;

	ahead = vector_cross(across, up);
	depth = vector_dot(to, ahead);
	// (its middle lies back, its edges come forward)
	depth -= 0.62f * width * fminf(bent * bent, 1.6f) - 0.30f * width;
	past = fmaxf(fabsf(side) - width, fmaxf(t - 1.0f, -t - 0.1f) * length);
	if (past < 0.0f)
	{
		return fmaxf(fabsf(depth) - 0.0050f * thick, past) * 0.8f;
	}
	depth = fmaxf(fabsf(depth) - 0.0030f * thick, 0.0f);
	return sqrtf(past * past + depth * depth) * 0.8f - 0.0012f;
}

static float cone_distance(const cone_t *cone, vector_t p)
{
	vector_t along = vector_subtract(cone->to, cone->from);
	vector_t to = vector_subtract(p, cone->from);
	float t;
	float size;

	if (cone->ear)
	{
		return ear_distance(cone, p);
	}
	to.x /= cone->narrow;
	along.x /= cone->narrow;
	size = vector_dot(along, along);
	t = size > 1e-12f ? number_clamp(vector_dot(to, along) / size, 0.0f, 1.0f) : 0.0f;
	return (vector_size(vector_subtract(to, vector_scale(along, t))) - (cone->from_radius + (cone->to_radius - cone->from_radius) * t)) * fminf(cone->narrow, 1.0f);
}

// The fur at a point: the parts' round it, eased from one to the next
static void fur_at(const flesh_t *flesh, vector_t p, const vector_t eyes[2], float *length_out, vector_t *combed_out)
{
	float distances[ANIMAL_CONES_MOST];
	float nearest = 1e9f;
	float whole = 0.0f;
	float length = 0.0f;
	vector_t combed = { 0.0f, 0.0f, 0.0f };

	for (int k = 0; k < flesh->count; k++)
	{
		distances[k] = cone_distance(&flesh->cones[k], p);
		nearest = fminf(nearest, distances[k]);
	}
	for (int k = 0; k < flesh->count; k++)
	{
		const cone_t *cone = &flesh->cones[k];
		// (the short fur's parts keep it out of theirs: the ears, the nose)
		float share = expf(-(distances[k] - nearest) / fminf(FUR_BLEND_METERS, 0.004f + cone->fur_length));

		whole += share;
		length += share * cone->fur_length;
		combed = vector_add(combed, vector_scale(cone->combed, share));
	}
	length /= whole;
	// Round the eyes none
	for (int k = 0; k < 2; k++)
	{
		length *= number_ease((vector_size(vector_subtract(p, eyes[k])) - flesh->eye_bare) / flesh->eye_ease);
	}
	// Nor on its nose, nor under its paws
	length *= number_ease((flesh->nose_z + 0.0012f - p.z) / 0.004f);
	length *= number_ease((p.y - 0.002f) / 0.006f);
	*length_out = length < flesh->fur_least ? 0.0f : length;
	*combed_out = vector_scale(combed, 1.0f / whole);
}

// How far from its outline (inside below 0), all its cones melted together
static float outline_distance(const flesh_t *flesh, vector_t p)
{
	float distances[ANIMAL_CONES_MOST];
	float nearest = 1e9f;
	float sum = 0.0f;
	float chain = 0.0f;

	for (int k = 0; k < flesh->count; k++)
	{
		distances[k] = cone_distance(&flesh->cones[k], p);
		nearest = fminf(nearest, distances[k]);
	}
	for (int k = 0; k < flesh->count; k++)
	{
		// (the small parts melt less: toes, ears, lips)
		float melt = fminf(flesh->melt, 0.0018f + 0.25f * fmaxf(flesh->cones[k].from_radius - 0.004f, 0.0f));
		float over = (distances[k] - nearest) / melt;

		float share = over < 12.0f ? expf(-over) * melt : 0.0f;

		// (a row's count as one)
		if (flesh->cones[k].chained)
		{
			chain = fmaxf(chain, share);
		}
		else
		{
			sum += share;
		}
	}
	sum += chain;
	// (many over one another, a heavy shoulder's: no more than two's swelling)
	if (flesh->melt > FLESH_MELT_METERS)
	{
		sum = 1.6f * flesh->melt * (1.0f - expf(-sum / (1.6f * flesh->melt)));
	}
	return nearest - 0.55f * sum * logf(1.0f + sum / flesh->melt);
}

// From its skin: under the outline by the thickness of the fur
static float flesh_distance(const flesh_t *flesh, vector_t p)
{
	float distance = outline_distance(flesh, p);
	float length;
	vector_t combed;

	if (fabsf(distance) > 0.05f)
	{
		return distance;
	}
	fur_at(flesh, p, (const vector_t[2]){ { 9.0f, 9.0f, 9.0f }, { 9.0f, 9.0f, 9.0f } }, &length, &combed);
	return distance + FUR_THICKNESS * length;
}

// The bones a vertex moves with: those whose flesh is nearest, eased from
// one to the next over the joint
// How much a bone may move the skin at a point, its distances to all of
// them known: a leg's lower bones nothing of the trunk or the udder by
// them, a tail that hangs nothing of the rump and the legs, nor they of it
static float bone_reach(const float *nearest, int bone)
{
	const float over = 0.012f;
	float trunk = 1e9f;
	float tail = 1e9f;
	float rest = 1e9f;
	float of_tail;

	for (int k = 0; k < ANIMAL_BONES; k++)
	{
		if (k > BONE_TAIL_1 && k <= BONE_TAIL_6)
		{
			tail = fminf(tail, nearest[k]);
		}
		else if (k != BONE_TAIL_1)
		{
			rest = fminf(rest, nearest[k]);
			trunk = k < BONE_LEGS ? fminf(trunk, nearest[k]) : trunk;
		}
	}
	of_tail = number_ease((rest - tail) / 0.024f + 0.5f);
	if (bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6)
	{
		return bone == BONE_TAIL_1 ? 1.0f : of_tail;
	}
	if (bone >= BONE_LEGS && (bone - BONE_LEGS) % LEG_BONES >= LEG_LOWER)
	{
		int first = bone - (bone - BONE_LEGS) % LEG_BONES;
		float thigh = fminf(nearest[first + LEG_BLADE], nearest[first + LEG_UPPER]);

		return (1.0f - of_tail) * fmaxf(number_ease((trunk - thigh) / over + 0.5f), number_ease((trunk - nearest[bone]) / over));
	}
	return 1.0f - of_tail;
}

static void vertex_bones(const flesh_t *flesh, actor_file_vertex_t *vertex)
{
	float nearest[ANIMAL_BONES];
	float least = 1e9f;
	float shares[ACTOR_FILE_INFLUENCES] = { 0.0f, 0.0f, 0.0f, 0.0f };
	int bones[ACTOR_FILE_INFLUENCES] = { 0, 0, 0, 0 };
	float whole = 0.0f;
	int left = 255;
	vector_t p = vector_of(vertex->position[0], vertex->position[1], vertex->position[2]);

	for (int bone = 0; bone < ANIMAL_BONES; bone++)
	{
		nearest[bone] = 1e9f;
	}
	for (int k = 0; k < flesh->count; k++)
	{
		const cone_t *cone = &flesh->cones[k];

		nearest[cone->bone] = fminf(nearest[cone->bone], cone_distance(cone, p));
		least = fminf(least, nearest[cone->bone]);
	}
	for (int bone = 0; bone < ANIMAL_BONES; bone++)
	{
		float share = expf(-(nearest[bone] - least) / flesh->blend);
		int leg = (bone - BONE_LEGS) / LEG_BONES;

		// (a leg on the other side is not its own, however near)
		if (bone >= BONE_LEGS && ((leg == LEG_FRONT_LEFT || leg == LEG_HIND_LEFT) ? p.x < -0.004f : p.x > 0.004f))
		{
			continue;
		}
		share *= flesh->heavy ? bone_reach(nearest, bone) : 1.0f;
		if (share < 0.03f)
		{
			continue;
		}
		for (int k = 0; k < ACTOR_FILE_INFLUENCES; k++)
		{
			if (share > shares[k])
			{
				for (int j = ACTOR_FILE_INFLUENCES - 1; j > k; j--)
				{
					shares[j] = shares[j - 1];
					bones[j] = bones[j - 1];
				}
				shares[k] = share;
				bones[k] = bone;
				break;
			}
		}
	}
	for (int k = 0; k < ACTOR_FILE_INFLUENCES; k++)
	{
		whole += shares[k];
	}
	for (int k = ACTOR_FILE_INFLUENCES - 1; k >= 0; k--)
	{
		int weight = k == 0 ? left : (int)(shares[k] / whole * 255.0f + 0.5f);

		vertex->bones[k] = (uint8_t)bones[k];
		vertex->weights[k] = (uint8_t)weight;
		left -= weight;
	}
}

// How far its flesh goes some way (it is the same on both sides)
static float flesh_reach(const flesh_t *flesh, vector_t way)
{
	float reach = 0.0f;

	for (int k = 0; k < flesh->count; k++)
	{
		const cone_t *cone = &flesh->cones[k];

		reach = fmaxf(reach, fmaxf(vector_dot(cone->from, way) + cone->from_radius, vector_dot(cone->to, way) + cone->to_radius) + 0.02f);
	}
	return reach;
}

// The skin cut into triangles: a vertex in each cell it goes through (the
// mean of where it crosses the cell's edges), four of them round each edge
static bool skin_flesh(animal_t *animal, const flesh_t *flesh, float cell)
{
	// (room for the fox; more above and to the sides for antlers)
	const float half = fmaxf(0.14f, flesh_reach(flesh, vector_of(1.0f, 0.0f, 0.0f)));
	const vector_t low = vector_of(-0.14f - cell * ceilf((half - 0.14f) / cell), -0.02f, -0.72f);
	const int across = (int)(-2.0f * low.x / cell) + 1;
	const int up = (int)((0.02f + fmaxf(0.64f, flesh_reach(flesh, vector_of(0.0f, 1.0f, 0.0f)))) / cell) + 1;
	const int along = (int)((0.72f + fmaxf(0.50f, flesh_reach(flesh, vector_of(0.0f, 0.0f, 1.0f)))) / cell) + 1;
	size_t cells = (size_t)across * (size_t)up * (size_t)along;
	float *distances = malloc(cells * sizeof(float));
	uint32_t *numbers = malloc(cells * sizeof(uint32_t));
	const size_t steps[3] = { 1, (size_t)across, (size_t)across * (size_t)up };
	uint32_t vertex_count = 0;
	uint32_t index_count = 0;

	if (distances == NULL || numbers == NULL)
	{
		free(distances);
		free(numbers);
		return false;
	}
	#pragma omp parallel for schedule(dynamic, 4)
	for (int k = 0; k < along; k++)
	{
		for (int j = 0; j < up; j++)
		{
			for (int i = 0; i < across; i++)
			{
				distances[(size_t)k * steps[2] + (size_t)j * steps[1] + (size_t)i] =
					flesh_distance(flesh, vector_of(low.x + (float)i * cell, low.y + (float)j * cell, low.z + (float)k * cell));
			}
		}
	}
	for (int pass = 0; pass < 2; pass++)
	{
		vertex_count = 0;
		index_count = 0;
		for (int k = 0; k < along - 1; k++)
		{
			for (int j = 0; j < up - 1; j++)
			{
				for (int i = 0; i < across - 1; i++)
				{
					size_t at = (size_t)k * steps[2] + (size_t)j * steps[1] + (size_t)i;
					vector_t sum = { 0.0f, 0.0f, 0.0f };
					int crossings = 0;

					for (int axis = 0; axis < 3; axis++)
					{
						for (int corner = 0; corner < 4; corner++)
						{
							int second = (axis + 1) % 3;
							int third = (axis + 2) % 3;
							size_t start = at + (corner & 1) * steps[second] + (corner >> 1) * steps[third];
							float a = distances[start];
							float b = distances[start + steps[axis]];
							float spot[3] = { (float)i, (float)j, (float)k };

							if ((a < 0.0f) == (b < 0.0f))
							{
								continue;
							}
							spot[second] += (float)(corner & 1);
							spot[third] += (float)(corner >> 1);
							spot[axis] += a / (a - b);
							sum = vector_add(sum, vector_of(spot[0], spot[1], spot[2]));
							crossings++;
						}
					}
					numbers[at] = UINT32_MAX;
					if (crossings == 0)
					{
						continue;
					}
					numbers[at] = vertex_count;
					if (pass == 1)
					{
						actor_file_vertex_t *vertex = &animal->vertices[vertex_count];
						vector_t p = vector_add(low, vector_scale(sum, cell / (float)crossings));
						float h = 0.5f * cell;
						vector_t normal = vector_unit(vector_of(
							flesh_distance(flesh, moved(p, h, 0.0f, 0.0f)) - flesh_distance(flesh, moved(p, -h, 0.0f, 0.0f)),
							flesh_distance(flesh, moved(p, 0.0f, h, 0.0f)) - flesh_distance(flesh, moved(p, 0.0f, -h, 0.0f)),
							flesh_distance(flesh, moved(p, 0.0f, 0.0f, h)) - flesh_distance(flesh, moved(p, 0.0f, 0.0f, -h))));

						vertex->position[0] = p.x;
						vertex->position[1] = fmaxf(p.y, 0.0f);
						vertex->position[2] = p.z;
						vertex->normal[0] = normal.x;
						vertex->normal[1] = normal.y;
						vertex->normal[2] = normal.z;
						vertex_bones(flesh, vertex);
					}
					vertex_count++;
				}
			}
		}
		for (int k = 1; k < along - 1; k++)
		{
			for (int j = 1; j < up - 1; j++)
			{
				for (int i = 1; i < across - 1; i++)
				{
					size_t at = (size_t)k * steps[2] + (size_t)j * steps[1] + (size_t)i;

					for (int axis = 0; axis < 3; axis++)
					{
						bool inside = distances[at] < 0.0f;
						size_t second = steps[(axis + 1) % 3];
						size_t third = steps[(axis + 2) % 3];

						if (inside == (distances[at + steps[axis]] < 0.0f))
						{
							continue;
						}
						if (pass == 1)
						{
							uint32_t around[4] = { numbers[at], numbers[at - second], numbers[at - second - third], numbers[at - third] };
							uint32_t *out = &animal->indices[index_count];

							// (its outside to the right way round)
							out[0] = around[0];
							out[1] = around[inside ? 1 : 2];
							out[2] = around[inside ? 2 : 1];
							out[3] = around[0];
							out[4] = around[inside ? 2 : 3];
							out[5] = around[inside ? 3 : 2];
						}
						index_count += 6;
					}
				}
			}
		}
		if (pass == 0)
		{
			animal->vertices = calloc(vertex_count, sizeof(actor_file_vertex_t));
			animal->fur = calloc(vertex_count, sizeof(*animal->fur));
			animal->indices = calloc(index_count, sizeof(uint32_t));
			if (animal->vertices == NULL || animal->indices == NULL || animal->fur == NULL)
			{
				break;
			}
		}
	}
	animal->vertex_count = vertex_count;
	animal->index_count = index_count;
	free(distances);
	free(numbers);
	animal->skin_index_count = index_count;
	return animal->vertices != NULL && animal->indices != NULL && animal->fur != NULL;
}

// Its eyes set into the head: out from inside it until they show enough
static void place_eyes(animal_t *animal, const flesh_t *flesh)
{
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		const animal_kind_t *kind = animal->kind;
		vector_t out = vector_unit(vector_of(x * kind->eye_out.x, kind->eye_out.y, kind->eye_out.z));
		vector_t spot = moved(animal->bones[BONE_HEAD].place, x * kind->eye_from.x, kind->eye_from.y, kind->eye_from.z);

		for (int step = 0; step < 200 && flesh_distance(flesh, spot) < 0.0f; step++)
		{
			spot = vector_add(spot, vector_scale(out, 0.0003f));
		}
		animal->eyes_out[side] = out;
		animal->eyes[side] = vector_subtract(spot, vector_scale(out, kind->eye_meters - (kind->eye_shown > 0.0f ? kind->eye_shown : 0.0019f)));
	}
}

// A head's vertex's bones by its mouth's cut: what is above goes with the
// head, what is below with the jaw, from its corners on
static float mouth_share(const animal_t *animal, float z, float jaw, bool above_cut)
{
	float open = number_ease((z - animal->bones[BONE_HEAD].place.z - animal->kind->mouth_z) / 0.022f);

	return above_cut ? jaw * (1.0f - open) : jaw + (1.0f - jaw) * open;
}

static float jaw_share(const actor_file_vertex_t *vertex)
{
	float jaw = 0.0f;

	for (int k = 0; k < ACTOR_FILE_INFLUENCES; k++)
	{
		jaw += vertex->bones[k] == BONE_JAW ? (float)vertex->weights[k] / 255.0f : 0.0f;
	}
	return jaw;
}

static void jaw_share_set(actor_file_vertex_t *vertex, float jaw)
{
	memset(vertex->bones, 0, sizeof(vertex->bones));
	memset(vertex->weights, 0, sizeof(vertex->weights));
	vertex->bones[0] = BONE_HEAD;
	vertex->bones[1] = BONE_JAW;
	vertex->weights[1] = (uint8_t)(number_clamp(jaw, 0.0f, 1.0f) * 255.0f + 0.5f);
	vertex->weights[0] = (uint8_t)(255 - vertex->weights[1]);
}

typedef struct
{
	uint32_t low;
	uint32_t high;
	uint32_t above;                        // its two new vertices, one for each lip
	uint32_t below;
} lip_t;

#define LIPS_MOST 4096

// Its lips cut apart: each edge over the cut in two, a vertex there for
// either side
static bool cut_mouth(animal_t *animal, const flesh_t *flesh)
{
	const animal_kind_t *kind = animal->kind;
	vector_t head = animal->bones[BONE_HEAD].place;
	vector_t corner = moved(head, 0.0f, kind->mouth_y, kind->mouth_z);
	uint32_t old_count = animal->vertex_count;
	uint32_t old_indices = animal->index_count;
	lip_t *lips = malloc(LIPS_MOST * sizeof(lip_t));
	actor_file_vertex_t *vertices = realloc(animal->vertices, (old_count + 2 * LIPS_MOST) * sizeof(*vertices));
	float (*fur)[4] = realloc(animal->fur, (old_count + 2 * LIPS_MOST) * sizeof(*fur));
	uint32_t *indices = realloc(animal->indices, (old_indices + 6 * LIPS_MOST) * sizeof(*indices));
	int lip_count = 0;
	float tip = 0.0f;

	animal->vertices = vertices != NULL ? vertices : animal->vertices;
	animal->fur = fur != NULL ? fur : animal->fur;
	animal->indices = indices != NULL ? indices : animal->indices;
	if (lips == NULL || vertices == NULL || fur == NULL || indices == NULL)
	{
		free(lips);
		return false;
	}
	memset(fur[old_count], 0, 2 * LIPS_MOST * sizeof(*fur));
	for (uint32_t t = 0; t < old_indices / 3; t++)
	{
		uint32_t at[3] = { indices[t * 3], indices[t * 3 + 1], indices[t * 3 + 2] };
		float over[3];
		int cut[3] = { -1, -1, -1 };
		int cuts = 0;

		for (int k = 0; k < 3; k++)
		{
			const float *p = vertices[at[k]].position;

			over[k] = p[1] - corner.y - kind->mouth_slope * (p[2] - corner.z);
		}
		for (int k = 0; k < 3; k++)
		{
			int next = (k + 1) % 3;
			uint32_t low = at[k] < at[next] ? at[k] : at[next];
			uint32_t high = at[k] < at[next] ? at[next] : at[k];
			float share;

			if ((over[k] >= 0.0f) == (over[next] >= 0.0f))
			{
				continue;
			}
			share = over[k] / (over[k] - over[next]);
			if (vertices[at[k]].position[2] + (vertices[at[next]].position[2] - vertices[at[k]].position[2]) * share <= corner.z)
			{
				continue;
			}
			for (int j = lip_count - 1; j >= 0 && cut[k] < 0; j--)
			{
				cut[k] = lips[j].low == low && lips[j].high == high ? j : -1;
			}
			if (cut[k] < 0 && lip_count < LIPS_MOST)
			{
				actor_file_vertex_t made = vertices[at[k]];
				const actor_file_vertex_t *other = &vertices[at[next]];
				vector_t n;
				float jaw = jaw_share(&made) * (1.0f - share) + jaw_share(other) * share;

				for (int c = 0; c < 3; c++)
				{
					made.position[c] += (other->position[c] - made.position[c]) * share;
					made.normal[c] += (other->normal[c] - made.normal[c]) * share;
				}
				n = vector_unit(vector_of(made.normal[0], made.normal[1], made.normal[2]));
				made.normal[0] = n.x;
				made.normal[1] = n.y;
				made.normal[2] = n.z;
				cut[k] = lip_count;
				lips[lip_count] = (lip_t){ low, high, animal->vertex_count, animal->vertex_count + 1 };
				for (int side = 0; side < 2; side++)
				{
					vertices[animal->vertex_count] = made;
					jaw_share_set(&vertices[animal->vertex_count], mouth_share(animal, made.position[2], jaw, side == 0));
					animal->vertex_count++;
				}
				lip_count++;
			}
			cuts += cut[k] >= 0 ? 1 : 0;
		}
		for (int k = 0; k < 3 && cuts > 0; k++)
		{
			// (from the edge that is cut, or from the corner between two)
			int next = (k + 1) % 3;
			int last = (k + 2) % 3;
			uint32_t *more = &indices[animal->index_count];

			if (cuts == 1 && cut[k] >= 0)
			{
				bool up = over[k] >= 0.0f;

				indices[t * 3] = at[k];
				indices[t * 3 + 1] = up ? lips[cut[k]].above : lips[cut[k]].below;
				indices[t * 3 + 2] = at[last];
				more[0] = up ? lips[cut[k]].below : lips[cut[k]].above;
				more[1] = at[next];
				more[2] = at[last];
				animal->index_count += 3;
				break;
			}
			if (cuts == 2 && cut[k] >= 0 && cut[last] >= 0)
			{
				bool up = over[k] >= 0.0f;
				uint32_t to_next = up ? lips[cut[k]].below : lips[cut[k]].above;
				uint32_t to_last = up ? lips[cut[last]].below : lips[cut[last]].above;

				indices[t * 3] = at[k];
				indices[t * 3 + 1] = up ? lips[cut[k]].above : lips[cut[k]].below;
				indices[t * 3 + 2] = up ? lips[cut[last]].above : lips[cut[last]].below;
				more[0] = to_next;
				more[1] = at[next];
				more[2] = at[last];
				more[3] = to_next;
				more[4] = at[last];
				more[5] = to_last;
				animal->index_count += 6;
				break;
			}
		}
	}
	for (uint32_t v = 0; v < old_count; v++)
	{
		const float *p = vertices[v].position;

		if (p[2] > corner.z)
		{
			jaw_share_set(&vertices[v], mouth_share(animal, p[2], jaw_share(&vertices[v]), p[1] - corner.y - kind->mouth_slope * (p[2] - corner.z) >= 0.0f));
		}
	}
	animal->skin_index_count = animal->index_count;
	// The cut's outline, for what is inside
	while (tip < 0.2f && flesh_distance(flesh, moved(corner, 0.0f, kind->mouth_slope * tip, tip)) < 0.0f)
	{
		tip += 0.0002f;
	}
	for (int row = 0; row < MOUTH_ROWS; row++)
	{
		float ahead = tip * sinf(0.5f * ANIMAL_PI * (float)row / (float)(MOUTH_ROWS - 1));
		vector_t middle = moved(corner, 0.0f, kind->mouth_slope * ahead, ahead);
		actor_file_vertex_t lip = { 0 };
		float half = 0.0f;

		while (half < 0.1f && flesh_distance(flesh, moved(middle, half, 0.0f, 0.0f)) < 0.0f)
		{
			half += 0.0002f;
		}
		lip.position[0] = half;
		lip.position[1] = middle.y;
		lip.position[2] = middle.z;
		vertex_bones(flesh, &lip);
		animal->mouth[row] = middle;
		animal->mouth_half[row] = half;
		animal->mouth_jaw[row][0] = mouth_share(animal, middle.z, jaw_share(&lip), true);
		animal->mouth_jaw[row][1] = mouth_share(animal, middle.z, jaw_share(&lip), false);
	}
	free(lips);
	return lip_count < LIPS_MOST;
}

// What hangs from it (cone_t.hangs), out of its flesh: a skin of its own,
// put after the rest of it. false: no memory
static bool hang_flesh(animal_t *animal, const flesh_t *hung, float cell)
{
	animal_t apart;
	actor_file_vertex_t *vertices;
	uint32_t *indices;
	float (*fur)[4];
	bool ok;

	if (hung->count == 0)
	{
		return true;
	}
	memset(&apart, 0, sizeof(apart));
	ok = skin_flesh(&apart, hung, cell);
	vertices = ok ? realloc(animal->vertices, (animal->vertex_count + apart.vertex_count) * sizeof(*vertices)) : NULL;
	animal->vertices = vertices != NULL ? vertices : animal->vertices;
	fur = vertices != NULL ? realloc(animal->fur, (animal->vertex_count + apart.vertex_count) * sizeof(*fur)) : NULL;
	animal->fur = fur != NULL ? fur : animal->fur;
	indices = fur != NULL ? realloc(animal->indices, (animal->index_count + apart.index_count) * sizeof(*indices)) : NULL;
	animal->indices = indices != NULL ? indices : animal->indices;
	if (indices != NULL)
	{
		memcpy(vertices + animal->vertex_count, apart.vertices, apart.vertex_count * sizeof(*vertices));
		memset(fur + animal->vertex_count, 0, apart.vertex_count * sizeof(*fur));
		for (uint32_t k = 0; k < apart.index_count; k++)
		{
			indices[animal->index_count + k] = animal->vertex_count + apart.indices[k];
		}
		animal->vertex_count += apart.vertex_count;
		animal->index_count += apart.index_count;
		animal->skin_index_count = animal->index_count;
	}
	free(apart.vertices);
	free(apart.fur);
	free(apart.indices);
	return indices != NULL;
}

bool animal_make(animal_t *animal, const animal_kind_t *kind, float cell_meters)
{
	flesh_t *flesh = calloc(1, sizeof(flesh_t));
	flesh_t *hung = calloc(1, sizeof(flesh_t));
	uint32_t body_count;
	int kept = 0;
	bool ok;

	memset(animal, 0, sizeof(*animal));
	if (flesh == NULL || hung == NULL)
	{
		free(flesh);
		free(hung);
		return false;
	}
	animal->kind = kind;
	flesh->nose_z = kind->nose_z;
	flesh->melt = FLESH_MELT_METERS * (kind->softer > 0.0f ? kind->softer : 1.0f);
	flesh->blend = SKIN_BLEND_METERS * (kind->softer > 0.0f ? 1.25f : 1.0f);
	flesh->heavy = kind->softer > 0.0f;
	flesh->fur_least = kind->softer > 0.0f ? 0.0003f : 0.0008f;
	flesh->eye_bare = kind == &animal_deer || kind == &animal_stag || kind == &animal_bear || kind == &animal_cow || kind == &animal_cow_brown ? kind->eye_meters - 0.0016f : 0.0095f;
	flesh->eye_ease = kind == &animal_deer || kind == &animal_stag || kind == &animal_bear || kind == &animal_cow || kind == &animal_cow_brown ? 0.0050f : 0.012f;
	kind->bones(animal);
	kind->flesh(animal, flesh);
	*hung = *flesh;
	hung->count = 0;
	for (int k = 0; k < flesh->count; k++)
	{
		if (flesh->cones[k].hangs)
		{
			hung->cones[hung->count++] = flesh->cones[k];
		}
		else
		{
			flesh->cones[kept++] = flesh->cones[k];
		}
	}
	flesh->count = kept;
	place_eyes(animal, flesh);
	bone_set(animal, BONE_EYE_LEFT, "eye_left", BONE_HEAD, animal->eyes[0].x, animal->eyes[0].y, animal->eyes[0].z);
	bone_set(animal, BONE_EYE_LEFT + 1, "eye_right", BONE_HEAD, animal->eyes[1].x, animal->eyes[1].y, animal->eyes[1].z);
	ok = skin_flesh(animal, flesh, cell_meters > 0.0f ? cell_meters : kind->cell_meters);
	ok = ok && (kind->mouth_z <= 0.0f || cut_mouth(animal, flesh));
	body_count = animal->vertex_count;
	ok = ok && hang_flesh(animal, hung, cell_meters > 0.0f ? cell_meters : kind->cell_meters);
	#pragma omp parallel for schedule(dynamic, 64)
	for (uint32_t v = 0; v < (ok ? body_count : 0u); v++)
	{
		const actor_file_vertex_t *vertex = &animal->vertices[v];
		vector_t normal = vector_of(vertex->normal[0], vertex->normal[1], vertex->normal[2]);
		vector_t combed;
		float length;
		float lean;

		fur_at(flesh, vector_of(vertex->position[0], vertex->position[1], vertex->position[2]), animal->eyes, &length, &combed);
		// (along the skin, as far over as it leans)
		lean = vector_size(combed);
		combed = vector_subtract(combed, vector_scale(normal, vector_dot(combed, normal)));
		// (where it is combed straight at the skin's face, it stands)
		combed = vector_scale(combed, fminf(1.0f, lean / fmaxf(vector_size(combed), 0.35f * lean + 1e-4f)));
		animal->fur[v][0] = combed.x;
		animal->fur[v][1] = combed.y;
		animal->fur[v][2] = combed.z;
		animal->fur[v][3] = length;
		// Its nose, wet
		if (vertex->position[2] > kind->nose_z && vertex->position[1] > kind->nose_y)
		{
			animal->fur[v][3] = -0.45f;
		}
	}
	free(flesh);
	free(hung);
	ok = ok && animal_coat(animal);
	if (!ok)
	{
		animal_destroy(animal);
	}
	return ok;
}

const animal_kind_t animal_fox = {
	.name = "fox",
	.settings = "step_meters = 0.3\nmaximum_slope_degrees = 45\nsight_meters = 40\njump_up_meters = 0.9\njump_down_meters = 1.5\nleap_over_meters = 0.6\nacceleration = 6\n",
	.bones = fox_bones, .flesh = fox_flesh, .color = fox_color, .tuft = fox_tuft, .moves = fox_moves,
	.cell_meters = 0.0062f,
	.eye_meters = 0.0098f, .eye_from = { 0.008f, 0.012f, 0.054f }, .eye_out = { 0.72f, 0.27f, 0.64f }, .eye_tilt = 0.36f, .pupil = { 0.15f, 0.36f },
	.iris = { { 150.0f, 84.0f, 20.0f }, { 222.0f, 156.0f, 48.0f } }, .lids = { 150.0f, 84.0f, 44.0f },
	.nose_z = 0.4148f, .nose_y = 0.462f, .whiskers = { 0.0125f, 0.4735f, 0.388f }, .whiskers_meters = 0.062f,
	.strips = {
		{ { 142.0f, 74.0f, 37.0f }, { 190.0f, 112.0f, 62.0f } }, { { 116.0f, 63.0f, 36.0f }, { 162.0f, 95.0f, 56.0f } },
		{ { 58.0f, 40.0f, 31.0f }, { 104.0f, 68.0f, 46.0f } }, { { 206.0f, 194.0f, 176.0f }, { 246.0f, 240.0f, 230.0f } },
		{ { 200.0f, 158.0f, 116.0f }, { 232.0f, 206.0f, 172.0f } }, { { 158.0f, 88.0f, 47.0f }, { 200.0f, 130.0f, 80.0f } },
		{ { 214.0f, 204.0f, 188.0f }, { 250.0f, 246.0f, 238.0f } }, { { 30.0f, 24.0f, 22.0f }, { 52.0f, 42.0f, 38.0f } } }
};

void animal_resize(animal_t *animal, float size)
{
	for (int bone = 0; bone < ANIMAL_BONES; bone++)
	{
		animal->bones[bone].place = vector_scale(animal->bones[bone].place, size);
	}
	for (uint32_t v = 0; v < animal->vertex_count; v++)
	{
		for (int k = 0; k < 3; k++)
		{
			animal->vertices[v].position[k] *= size;
		}
		// (below 0 it is not a length: how wet it is)
		animal->fur[v][3] *= animal->fur[v][3] > 0.0f ? size : 1.0f;
	}
	for (int side = 0; side < 2; side++)
	{
		animal->eyes[side] = vector_scale(animal->eyes[side], size);
	}
}

void animal_destroy(animal_t *animal)
{
	free(animal->vertices);
	free(animal->fur);
	free(animal->indices);
	free(animal->picture);
	memset(animal, 0, sizeof(*animal));
}
