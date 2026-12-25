// The cow: black and white, polled ("cow"), or brown and white, horned
// ("cow_brown"), one body: its bones, flesh and coat (its clips:
// animal_move.c). After pictures of both. Drawn nearly as small as the fox
// (animal_kind.h, size).

#include <stdio.h>

#include "animal_kind.h"

#define COW_SIZE 3.00f                     // about 1.4 m at the withers

static void cow_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	static const float tail[6][2] = { { 0.442f, -0.250f }, { 0.406f, -0.272f }, { 0.342f, -0.288f }, { 0.272f, -0.289f }, { 0.200f, -0.288f }, { 0.136f, -0.287f } };
	static const float front_joints[LEG_BONES][3] = { { 0.040f, 0.440f, 0.165f }, { 0.064f, 0.320f, 0.248f }, { 0.058f, 0.250f, 0.178f },
		{ 0.050f, 0.136f, 0.194f }, { 0.048f, 0.046f, 0.190f } };
	static const float hind_joints[LEG_BONES][3] = { { 0.030f, 0.435f, -0.150f }, { 0.060f, 0.402f, -0.172f }, { 0.068f, 0.306f, -0.098f },
		{ 0.052f, 0.184f, -0.216f }, { 0.050f, 0.046f, -0.194f } };

	bone_set(animal, BONE_ROOT, "root", -1, 0.0f, 0.0f, 0.0f);
	bone_set(animal, BONE_PELVIS, "pelvis", BONE_ROOT, 0.0f, 0.425f, -0.165f);
	bone_set(animal, BONE_SPINE_1, "spine_1", BONE_PELVIS, 0.0f, 0.425f, -0.085f);
	bone_set(animal, BONE_SPINE_2, "spine_2", BONE_SPINE_1, 0.0f, 0.418f, 0.000f);
	bone_set(animal, BONE_CHEST, "chest", BONE_SPINE_2, 0.0f, 0.412f, 0.085f);
	bone_set(animal, BONE_NECK_1, "neck_1", BONE_CHEST, 0.0f, 0.400f, 0.225f);
	bone_set(animal, BONE_NECK_2, "neck_2", BONE_NECK_1, 0.0f, 0.420f, 0.315f);
	bone_set(animal, BONE_HEAD, "head", BONE_NECK_2, 0.0f, 0.445f, 0.400f);
	bone_set(animal, BONE_JAW, "jaw", BONE_HEAD, 0.0f, 0.427f, 0.418f);
	bone_set(animal, BONE_EAR_LEFT, "ear_left", BONE_HEAD, 0.034f, 0.474f, 0.394f);
	bone_set(animal, BONE_EAR_RIGHT, "ear_right", BONE_HEAD, -0.034f, 0.474f, 0.394f);
	for (int k = 0; k < 6; k++)
	{
		bone_set(animal, BONE_TAIL_1 + k, tail_names[k], k == 0 ? BONE_PELVIS : BONE_TAIL_1 + k - 1, 0.0f, tail[k][0], tail[k][1]);
	}
	leg_bones_set(animal, front_joints, hind_joints);
}

static void cow_head(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	vector_t head = b[BONE_HEAD].place;

	// A broad flat brow, a long deep face, a wide square muzzle
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.010f, 0.006f), 0.0410f, moved(head, 0.0f, 0.011f, 0.044f), 0.0385f, 0.92f), 0.00055f, 0.0f, 0.1f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.010f, 0.048f), 0.0350f, moved(head, 0.0f, -0.001f, 0.112f), 0.0240f, 0.84f), 0.00055f, 0.0f, 0.1f, -1.0f, 0.92f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, -0.002f, 0.112f), 0.0240f, moved(head, 0.0f, -0.005f, 0.128f), 0.0222f, 1.34f), 0.00055f, 0.0f, 0.1f, -1.0f, 0.94f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.041f, -0.004f), 0.0170f, moved(head, 0.0f, 0.036f, 0.018f), 0.0160f, 1.50f), 0.0035f, 0.0f, -0.4f, 1.0f, 0.60f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;
		cone_t *cone;

		// The brow over the eye, the cheek and its jaw's corner, the nostril's
		// rim, the lip
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.025f, 0.027f, 0.026f), 0.0140f, moved(head, x * 0.023f, 0.023f, 0.050f), 0.0115f, 1.0f), 0.00055f, x * 0.3f, 0.2f, -1.0f, 0.90f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.015f, -0.022f, 0.004f), 0.0300f, moved(head, x * 0.009f, -0.012f, 0.090f), 0.0165f, 0.80f), 0.00055f, x * 0.2f, -0.3f, -1.0f, 0.90f);
		cone_add(flesh, BONE_HEAD, moved(head, x * 0.0165f, 0.0040f, 0.128f), 0.0110f, moved(head, x * 0.0168f, 0.0010f, 0.1375f), 0.0098f, 1.0f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.0155f, -0.0120f, 0.110f), 0.0130f, moved(head, x * 0.0155f, -0.0135f, 0.130f), 0.0118f, 1.0f), 0.00055f, 0.0f, -0.2f, -1.0f, 0.92f);
		// Its ears: broad, straight out to the sides
		cone = cone_add(flesh, ear, moved(b[ear].place, x * -0.010f, 0.000f, 0.002f), 0.0225f, moved(b[ear].place, x * 0.062f, -0.008f, -0.014f), 0.0100f, x * 1.6f);
		cone->ear = true;
		furred(cone, 0.0040f, x * 1.0f, -0.1f, -0.1f, 0.85f);
	}
	furred(cone_add(flesh, BONE_JAW, moved(b[BONE_JAW].place, 0.0f, -0.0060f, 0.0f), 0.0230f, moved(b[BONE_JAW].place, 0.0f, -0.0060f, 0.100f), 0.0130f, 1.02f), 0.00055f, 0.0f, -0.3f, -1.0f, 0.90f);
}

// The brown one's horns, from the head's bone (the left one's): out, up and
// forward
static const float HORN[4][4] = { { 0.022f, 0.043f, 0.000f, 0.0092f }, { 0.044f, 0.052f, 0.004f, 0.0085f }, { 0.060f, 0.070f, 0.012f, 0.0064f }, { 0.063f, 0.098f, 0.016f, 0.0020f } };

static float horn_distance(const animal_t *animal, vector_t p)
{
	vector_t at = vector_subtract(p, animal->bones[BONE_HEAD].place);
	float nearest = 1e9f;

	at.x = fabsf(at.x);
	for (int k = 0; k < 3; k++)
	{
		vector_t from = vector_of(HORN[k][0], HORN[k][1], HORN[k][2]);
		vector_t along = vector_subtract(vector_of(HORN[k + 1][0], HORN[k + 1][1], HORN[k + 1][2]), from);
		float t = number_clamp(vector_dot(vector_subtract(at, from), along) / vector_dot(along, along), 0.0f, 1.0f);

		nearest = fminf(nearest, vector_size(vector_subtract(at, vector_add(from, vector_scale(along, t)))) - HORN[k][3] - (HORN[k + 1][3] - HORN[k][3]) * t);
	}
	return nearest;
}

static bool cow_horn_at(const animal_t *animal, vector_t p)
{
	return animal->kind == &animal_cow_brown && p.y > 0.40f && p.z > 0.36f && fabsf(p.x) > 0.034f && p.y - animal->bones[BONE_HEAD].place.y > 0.040f
		&& horn_distance(animal, p) < 0.0022f;
}

// (between the hind legs, narrow enough that they pass it by)
#define UDDER_X 0.0100f
#define UDDER_Y 0.236f
#define UDDER_BACK_Z -0.140f
#define UDDER_FRONT_Z -0.074f

static void cow_flesh(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	static const float tail_radius[7] = { 0.0170f, 0.0120f, 0.0092f, 0.0080f, 0.0080f, 0.0125f, 0.0050f };

	// The trunk: long, deep in the belly, a straight back, square hips
	furred(cone_add(flesh, BONE_PELVIS, vector_of(0.0f, 0.384f, -0.160f), 0.084f, vector_of(0.0f, 0.374f, -0.095f), 0.098f, 0.84f), 0.00055f, 0.0f, -0.35f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_SPINE_1, vector_of(0.0f, 0.358f, -0.080f), 0.111f, vector_of(0.0f, 0.337f, -0.020f), 0.132f, 0.80f), 0.00055f, 0.0f, -0.40f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_SPINE_2, vector_of(0.0f, 0.335f, 0.000f), 0.134f, vector_of(0.0f, 0.336f, 0.070f), 0.132f, 0.79f), 0.00055f, 0.0f, -0.40f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_CHEST, vector_of(0.0f, 0.340f, 0.085f), 0.128f, vector_of(0.0f, 0.345f, 0.160f), 0.121f, 0.70f), 0.00055f, 0.0f, -0.40f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_CHEST, vector_of(0.0f, 0.340f, 0.165f), 0.114f, vector_of(0.0f, 0.325f, 0.212f), 0.096f, 0.76f), 0.00055f, 0.0f, -0.60f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_CHEST, vector_of(0.0f, 0.436f, 0.095f), 0.0320f, vector_of(0.0f, 0.440f, 0.165f), 0.0330f, 0.90f), 0.00055f, 0.0f, -0.20f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_PELVIS, vector_of(0.0f, 0.446f, -0.190f), 0.0260f, vector_of(0.0f, 0.450f, -0.120f), 0.0260f, 1.10f), 0.00055f, 0.0f, -0.20f, -1.0f, 0.90f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;

		// The hip's bone, the seat's; the udder's halves, two teats each
		furred(cone_add(flesh, BONE_PELVIS, vector_of(x * 0.036f, 0.430f, -0.128f), 0.0300f, vector_of(x * 0.068f, 0.420f, -0.118f), 0.0220f, 1.0f), 0.00055f, x * 0.3f, -0.6f, -1.0f, 0.90f);
		furred(cone_add(flesh, BONE_PELVIS, vector_of(x * 0.030f, 0.420f, -0.200f), 0.0310f, vector_of(x * 0.040f, 0.385f, -0.208f), 0.0330f, 0.90f), 0.00055f, x * 0.2f, -1.0f, -0.4f, 0.90f);
		cone_add(flesh, BONE_PELVIS, vector_of(x * UDDER_X, UDDER_Y, UDDER_BACK_Z), 0.0460f, vector_of(x * UDDER_X, UDDER_Y + 0.003f, UDDER_FRONT_Z), 0.0420f, 0.70f)->hangs = true;
		// (up into the belly and between the thighs, it hangs from there)
		cone_add(flesh, BONE_PELVIS, vector_of(x * 0.0060f, 0.282f, -0.150f), 0.0440f, vector_of(x * 0.0060f, 0.276f, -0.066f), 0.0420f, 0.66f)->hangs = true;
		for (int k = 0; k < 2; k++)
		{
			float z = k == 0 ? UDDER_BACK_Z - 0.002f : UDDER_FRONT_Z - 0.004f;

			cone_t *teat = cone_add(flesh, BONE_PELVIS, vector_of(x * 0.0150f, 0.1960f, z), 0.0064f, vector_of(x * 0.0172f, 0.1700f, z + 0.002f), 0.0048f, 1.0f);

			teat->chained = true;
			teat->hangs = true;
		}
	}
	// The neck: deep, flat; under it the dewlap down to the brisket
	furred(cone_add(flesh, BONE_NECK_1, vector_of(0.0f, 0.352f, 0.215f), 0.106f, vector_of(0.0f, 0.374f, 0.275f), 0.090f, 0.64f), 0.00055f, 0.0f, -1.0f, -0.5f, 0.90f);
	furred(cone_add(flesh, BONE_NECK_1, vector_of(0.0f, 0.374f, 0.275f), 0.090f, vector_of(0.0f, 0.396f, 0.325f), 0.074f, 0.60f), 0.00055f, 0.0f, -1.0f, -0.5f, 0.90f);
	furred(cone_add(flesh, BONE_NECK_2, vector_of(0.0f, 0.396f, 0.325f), 0.074f, vector_of(0.0f, 0.428f, 0.368f), 0.056f, 0.66f), 0.00055f, 0.0f, -1.0f, -0.5f, 0.90f);
	furred(cone_add(flesh, BONE_CHEST, vector_of(0.0f, 0.246f, 0.205f), 0.0400f, vector_of(0.0f, 0.246f, 0.262f), 0.0360f, 0.72f), 0.00055f, 0.0f, -1.0f, -0.4f, 0.90f);
	furred(cone_add(flesh, BONE_NECK_1, vector_of(0.0f, 0.246f, 0.262f), 0.0350f, vector_of(0.0f, 0.320f, 0.330f), 0.0230f, 0.46f), 0.00055f, 0.0f, -1.0f, -0.4f, 0.90f);
	furred(cone_add(flesh, BONE_NECK_2, vector_of(0.0f, 0.320f, 0.330f), 0.0230f, vector_of(0.0f, 0.374f, 0.372f), 0.0170f, 0.50f), 0.00055f, 0.0f, -1.0f, -0.4f, 0.90f);
	cow_head(animal, flesh);
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, -0.046f, 0.002f);
		vector_t along = vector_subtract(end, b[BONE_TAIL_1 + k].place);
		cone_t *cone = cone_add(flesh, BONE_TAIL_1 + k, b[BONE_TAIL_1 + k].place, tail_radius[k], end, tail_radius[k + 1], 1.0f);

		cone->chained = true;
		furred(cone, k >= 4 ? 0.0070f : 0.0020f, along.x, along.y, along.z, 0.88f);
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
			furred(cone_add(flesh, leg_bone(leg, LEG_BLADE), moved(blade, x * 0.004f, -0.045f, 0.0f), 0.046f, moved(upper, x * -0.010f, 0.004f, -0.036f), 0.064f, 0.56f), 0.00055f, 0.0f, -0.8f, -1.0f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.008f, -0.004f, -0.036f), 0.064f, moved(lower, 0.0f, 0.004f, 0.006f), 0.0420f, 0.62f), 0.00055f, 0.0f, -1.0f, -0.5f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, 0.006f), 0.0370f, vector_mix(lower, foot, 0.72f), 0.0198f, 0.76f), 0.00055f, 0.0f, -1.0f, -0.2f, 0.92f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), vector_mix(lower, foot, 0.72f), 0.0198f, moved(foot, 0.0f, 0.0f, 0.002f), 0.0222f, 0.92f), 0.00055f, 0.0f, -1.0f, -0.2f, 0.92f);
		}
		else
		{
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.012f, -0.022f, -0.004f), 0.090f, moved(lower, x * -0.006f, 0.010f, -0.018f), 0.054f, 0.52f), 0.00055f, 0.0f, -1.0f, -0.6f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), vector_of(x * 0.044f, 0.360f, -0.200f), 0.0420f, vector_of(x * 0.048f, 0.286f, -0.178f), 0.0440f, 0.72f), 0.00055f, 0.0f, -1.0f, -0.3f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, x * -0.004f, -0.002f, -0.016f), 0.0470f, vector_mix(lower, foot, 0.62f), 0.0250f, 0.64f), 0.00055f, 0.0f, -1.0f, -0.6f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), vector_mix(lower, foot, 0.62f), 0.0250f, foot, 0.0232f, 0.74f), 0.00055f, 0.0f, -1.0f, -0.5f, 0.92f);
		}
		// The cannon bone, the fetlock, the pastern, the dewclaws, the two halves
		// of the hoof
		furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), foot, is_front ? 0.0200f : 0.0208f, vector_mix(foot, toes, 0.42f), 0.0138f, 0.90f), 0.00055f, 0.0f, -1.0f, 0.0f, 0.93f);
		furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), vector_mix(foot, toes, 0.42f), 0.0138f, toes, 0.0176f, 0.98f), 0.00055f, 0.0f, -1.0f, 0.0f, 0.93f);
		furred(cone_add(flesh, leg_bone(leg, LEG_TOES), toes, 0.0172f, moved(toes, 0.0f, -0.018f, 0.010f), 0.0160f, 1.10f), 0.00055f, 0.0f, -1.0f, 0.3f, 0.93f);
		for (int k = 0; k < 2; k++)
		{
			float out = k == 0 ? 1.0f : -1.0f;

			cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.0095f, -0.010f, -0.014f), 0.0046f, moved(toes, out * 0.0098f, -0.017f, -0.017f), 0.0036f, 1.0f);
			cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.0102f, -0.0245f, 0.010f), 0.0145f, moved(toes, out * 0.0096f, -0.0360f, 0.032f), 0.0092f, 0.72f);
			cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.0102f, -0.0325f, 0.002f), 0.0135f, moved(toes, out * 0.0096f, -0.0365f, 0.026f), 0.0095f, 0.80f);
		}
	}
	if (animal->kind == &animal_cow_brown)
	{
		vector_t head = b[BONE_HEAD].place;

		for (int side = 0; side < 2; side++)
		{
			float x = side == 0 ? 1.0f : -1.0f;

			for (int k = 0; k < 3; k++)
			{
				cone_add(flesh, BONE_HEAD, moved(head, x * HORN[k][0], HORN[k][1], HORN[k][2]), HORN[k][3], moved(head, x * HORN[k + 1][0], HORN[k + 1][1], HORN[k + 1][2]), HORN[k + 1][3],
					1.0f)->chained = true;
			}
		}
	}
}

// Its patches: where its dark coat is, seen from a side (z, y), how far
// each goes along and up; one side not as the other. Above 0: dark
static float patch_at(vector_t p, bool brown)
{
	static const float patches[2][7][4] = {
		{ { 0.225f, 0.385f, 0.088f, 0.135f }, { 0.335f, 0.415f, 0.085f, 0.080f }, { 0.020f, 0.390f, 0.085f, 0.118f }, { -0.062f, 0.420f, 0.055f, 0.062f },
			{ -0.205f, 0.405f, 0.036f, 0.050f }, { -0.232f, 0.295f, 0.022f, 0.052f }, { 0.215f, 0.205f, 0.018f, 0.034f } },
		{ { 0.250f, 0.375f, 0.080f, 0.120f }, { 0.340f, 0.420f, 0.080f, 0.085f }, { 0.085f, 0.405f, 0.060f, 0.080f }, { -0.045f, 0.365f, 0.080f, 0.092f },
			{ -0.160f, 0.440f, 0.060f, 0.040f }, { -0.205f, 0.330f, 0.040f, 0.050f }, { 0.175f, 0.262f, 0.024f, 0.036f } }
	};
	const float (*side)[4] = patches[(p.x > 0.0f) != brown ? 0 : 1];
	float most = -9.0f;
	vector_t at = vector_of(p.x * 1.3f + (brown ? 5.0f : 0.0f), p.y, p.z);
	// (hairs over the edge, down and back)
	float hairs = noise_at(vector_of(p.x * 300.0f, p.y * 90.0f, p.z * 420.0f), 1.0f) - 0.5f;

	for (int k = 0; k < 7; k++)
	{
		float along = (p.z - side[k][0]) / side[k][2];
		float up = (p.y - side[k][1]) / side[k][3];
		// (a superellipse: broad, with corners)
		float off = powf(powf(fabsf(along), 2.6f) + powf(fabsf(up), 2.6f), 1.0f / 2.6f);

		most = fmaxf(most, (1.0f - off) * fminf(side[k][2], side[k][3]) / 0.08f);
	}
	return most + 0.95f * (noise_at(at, 24.0f) - 0.5f) + 0.42f * (noise_at(at, 62.0f) - 0.5f) + 0.16f * (noise_at(at, 150.0f) - 0.5f) + 0.10f * hairs;
}

static vector_t cow_color(const animal_t *animal, vector_t p, vector_t n, int bone)
{
	const bool brown = animal->kind == &animal_cow_brown;
	const vector_t dark = brown ? vector_of(120.0f, 66.0f, 41.0f) : vector_of(31.0f, 29.0f, 30.0f);
	const vector_t white = vector_of(228.0f, 218.0f, 201.0f);
	float ragged = (noise_at(p, 90.0f) - 0.5f) + 0.6f * (noise_at(p, 230.0f) - 0.5f);
	float fine = noise_at(p, 700.0f) - 0.5f;
	float broad = noise_at(p, 18.0f) - 0.5f;
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	bool of_tail = bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6;
	bool of_head = bone == BONE_HEAD || bone == BONE_JAW;
	bool of_ear = bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT;
	int part = of_leg ? (bone - BONE_LEGS) % LEG_BONES : -1;
	float side = fabsf(p.x);
	vector_t dark_here = vector_scale(dark, 1.0f + 0.16f * broad + 0.22f * ragged + 0.25f * fine);
	vector_t white_here = vector_scale(white, 1.0f + 0.05f * broad + 0.04f * ragged + 0.02f * fine);
	vector_t color;

	if (of_tail)
	{
		float low = above(0.335f + 0.02f * ragged - p.y, 0.0f, 0.020f);

		color = vector_mix(dark_here, white_here, low);
		toward(&color, 190.0f, 164.0f, 128.0f, 0.65f * above(0.200f - p.y, 0.0f, 0.06f));
		return color;
	}
	if (of_ear)
	{
		float out = animal->bones[bone].place.x > 0.0f ? 1.0f : -1.0f;
		float opening = vector_dot(n, vector_unit(vector_of(out * 0.05f, -0.10f, 1.0f)));
		float along = (side - 0.034f) / 0.064f;

		color = dark_here;
		toward(&color, brown ? 176.0f : 96.0f, brown ? 112.0f : 66.0f, brown ? 78.0f : 56.0f, 0.75f * above(opening, 0.25f, 0.3f) * above(0.92f - along, 0.0f, 0.15f));
		toward(&color, 176.0f, 112.0f, 92.0f, 0.70f * above(opening, 0.60f, 0.3f) * above(0.70f - along + 0.3f * ragged, 0.0f, 0.3f));
		return color;
	}
	if (of_head)
	{
		vector_t head = animal->bones[BONE_HEAD].place;
		float y = p.y - head.y;
		float z = p.z - head.z;
		float eye = 1e9f;
		float muzzle = above(z + 0.004f * ragged, 0.104f, 0.008f);
		float blaze;

		if (cow_horn_at(animal, p))
		{
			float up = number_clamp((y - 0.046f) / 0.050f, 0.0f, 1.0f);
			float rings = sinf(up * 46.0f + 2.0f * broad) * (1.0f - up);

			color = vector_scale(vector_of(196.0f, 178.0f, 146.0f), 1.0f + 0.07f * rings + 0.12f * ragged + 0.10f * fine);
			toward(&color, 54.0f, 48.0f, 45.0f, 0.90f * above(up + 0.1f * ragged, 0.62f, 0.30f));
			return color;
		}
		// The black one's white blaze, wide on the brow and over the muzzle;
		// the brown one's all white, but its poll and cheeks' backs
		blaze = 0.0150f + 0.012f * above(z, 0.080f, 0.04f) + 0.008f * above(0.040f - z, 0.0f, 0.03f) + 0.004f * ragged - side + 0.010f * (noise_at(p, 46.0f) - 0.5f);
		if (brown)
		{
			color = vector_mix(dark_here, white_here, above(z + 0.012f * (noise_at(p, 60.0f) - 0.5f) + 0.006f * ragged - 0.35f * side + 0.25f * y, 0.003f, 0.0035f));
		}
		else
		{
			color = vector_mix(dark_here, white_here, above(blaze, 0.0f, 0.0030f) * above(y, -0.004f, 0.006f));
			color = vector_mix(color, white_here, above(z + 0.006f * ragged - 0.25f * (y + 0.01f), 0.098f, 0.006f));
			color = vector_mix(color, white_here, above(-n.y + 0.25f * ragged, 0.55f, 0.2f) * above(0.016f - side, 0.0f, 0.006f));
		}
		for (int k = 0; k < 2; k++)
		{
			eye = fminf(eye, vector_size(vector_subtract(p, animal->eyes[k])));
		}
		toward(&color, brown ? 176.0f : 58.0f, brown ? 128.0f : 46.0f, brown ? 108.0f : 42.0f, 0.75f * above(0.0128f - eye + 0.0010f * ragged, 0.0f, 0.0030f));
		toward(&color, 40.0f, 30.0f, 28.0f, 0.85f * above(0.0098f - eye + 0.0005f * ragged, 0.0f, 0.0016f));
		// The muzzle: short hair, the skin pink through it, the nose bare, pink,
		// the black one's grey in blots
		toward(&color, 214.0f, 176.0f, 160.0f, 0.55f * muzzle);
		{
			float bare = above(z - 0.60f * fmaxf(y - 0.004f, 0.0f) + 0.30f * fminf(y + 0.010f, 0.0f), 0.1290f, 0.0030f);
			float blots = noise_at(p, 105.0f) + 0.5f * noise_at(p, 260.0f) - 0.75f;
			float hole = vector_size(vector_of((side - 0.0185f) * 0.9f, (y - 0.0030f) - 0.55f * (side - 0.0185f), 0.0f));

			toward(&color, 202.0f, 146.0f, 134.0f, bare);
			toward(&color, 92.0f, 78.0f, 78.0f, brown ? 0.0f : 0.85f * bare * above(blots, 0.02f, 0.12f));
			color = vector_scale(color, 1.0f + 0.16f * bare * (noise_at(p, 900.0f) - 0.5f));
			toward(&color, 34.0f, 20.0f, 20.0f, above(z, 0.1330f, 0.004f) * above(0.0056f - hole, 0.0f, 0.0020f));
			if (z > 0.088f)
			{
				float mouth = fabsf(y - (-0.0185f - 0.010f * (z - 0.088f)));

				toward(&color, 96.0f, 66.0f, 60.0f, 0.80f * above(0.0014f - mouth, 0.0f, 0.0016f));
			}
		}
		return color;
	}
	{
		float patch = patch_at(p, brown);
		float udder = 1e9f;

		// (white under, whatever the patches; the head's color goes on over
		// the neck's front)
		patch = fminf(patch, 14.0f * (p.y - 0.232f) + 0.6f * broad + 0.35f * ragged + (of_leg && front && patch > 0.0f ? 9.0f : 0.0f));
		if (of_leg && part >= LEG_LOWER && !(front && p.y > 0.165f))
		{
			patch = -1.0f;
		}
		color = vector_mix(white_here, dark_here, above(patch, 0.0f, 0.045f));
		// Warm in the white low down and between the legs
		toward(&color, 206.0f, 180.0f, 146.0f, 0.45f * above(0.255f - p.y + 0.03f * broad, 0.0f, 0.09f) * above(-patch, 0.0f, 0.1f));
		for (int k = 0; k < 2; k++)
		{
			vector_t from = vector_of(k == 0 ? UDDER_X : -UDDER_X, UDDER_Y, UDDER_BACK_Z);
			vector_t along = vector_of(0.0f, 0.003f, UDDER_FRONT_Z - UDDER_BACK_Z);
			float t = number_clamp(vector_dot(vector_subtract(p, from), along) / vector_dot(along, along), 0.0f, 1.0f);

			vector_t off = vector_subtract(p, vector_add(from, vector_scale(along, t)));

			off.x /= 0.70f;
			udder = fminf(udder, vector_size(off) - 0.046f + 0.004f * t);
		}
		// (its root, a little of it)
		if (p.y > UDDER_Y)
		{
			float along = fmaxf(fmaxf(-0.150f - p.z, p.z + 0.066f), 0.0f);

			udder = fminf(udder, sqrtf(along * along + side * side / 0.44f) - 0.044f - 0.030f * above(-0.066f - p.z, 0.0f, 0.010f) * above(0.056f - side, 0.0f, 0.004f));
		}
		// (its own skin and a little of the belly round it, not the legs)
		if (!of_leg && p.z < 0.0f && p.y < (p.z > -0.160f ? 0.345f : 0.305f) && (udder < 0.0150f || (side < 0.040f && p.z < -0.058f && (p.y < 0.200f || p.z < -0.150f))))
		{
			float veins = fabsf(noise_at(p, 34.0f) - 0.5f);
			float bare = side < 0.040f && p.z < -0.058f && (p.y < 0.200f || p.z < -0.150f) ? 1.0f : above(0.0130f - udder + 0.0020f * ragged, 0.0f, 0.0060f);

			toward(&color, 218.0f, 166.0f, 150.0f, 0.95f * bare);
			toward(&color, 194.0f, 134.0f, 124.0f, 0.45f * bare * above(0.035f - veins, 0.0f, 0.03f));
			toward(&color, 200.0f, 142.0f, 128.0f, 0.60f * bare * above(0.190f - p.y, 0.0f, 0.012f));
		}
	}
	if (of_leg)
	{
		vector_t joint = animal->bones[bone].place;

		// The knees and hocks rubbed buff, the hooves horn brown
		if (part == LEG_FOOT || part == LEG_LOWER)
		{
			vector_t knee = animal->bones[bone - part + LEG_FOOT].place;

			toward(&color, 176.0f, 146.0f, 110.0f, 0.60f * above(0.020f - fabsf(p.y - knee.y + 0.004f) + 0.012f * ragged, 0.0f, 0.016f) * above((front ? 1.0f : -1.0f) * n.z + 0.3f * ragged, 0.25f, 0.4f));
		}
		if (part == LEG_TOES)
		{
			float across = p.x - joint.x;
			float hoof = above(0.0285f - p.y + 0.16f * (p.z - joint.z) + 0.0010f * ragged, 0.0f, 0.0022f);
			float claw = above(0.0070f - vector_size(vector_of(fabsf(across) - 0.0097f, p.y - joint.y + 0.0145f, p.z - joint.z + 0.0165f)), 0.0f, 0.0015f);
			vector_t horn = vector_scale(vector_of(94.0f, 74.0f, 62.0f), 1.0f + 0.30f * (noise_at(vector_of(p.x * 0.3f, p.y * 2.2f, p.z * 0.3f), 420.0f) - 0.5f) + 0.25f * ragged);

			toward(&color, 196.0f, 156.0f, 134.0f, 0.55f * above(0.0065f - fabsf(0.0305f - p.y + 0.16f * (p.z - joint.z)), 0.0f, 0.004f));
			color = vector_mix(color, horn, fmaxf(hoof, claw));
			toward(&color, 24.0f, 18.0f, 16.0f, above(0.0022f - fabsf(across), 0.0f, 0.0018f) * above(0.036f - p.y, 0.0f, 0.006f) * above(p.z - joint.z, -0.004f, 0.006f));
		}
	}
	return color;
}

// Sleek: long hairs in the tail's switch, some in its ears and on its poll
static bool cow_tuft(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft)
{
	float bright = 0.30f * color.x + 0.59f * color.y + 0.11f * color.z;

	(void)state;
	(void)fur_length;
	tuft->strip = bright > 150.0f ? STRIP_WHITE : (bright > 60.0f ? STRIP_RED : STRIP_DARK);
	if (bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6)
	{
		tuft->thick = 150000.0f;
		tuft->size[0] = 0.0085f;
		tuft->size[1] = 0.055f;
		tuft->rise = 0.10f;
		tuft->strip = bright > 120.0f ? STRIP_CREAM : tuft->strip;
		return p.y < 0.205f;
	}
	if (bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT)
	{
		tuft->thick = 16000.0f;
		tuft->size[0] = 0.0040f;
		tuft->size[1] = 0.013f;
		tuft->rise = 0.18f;
		return fabsf(p.x) < 0.095f;
	}
	if (bone == BONE_HEAD)
	{
		tuft->thick = 42000.0f;
		tuft->size[0] = 0.0050f;
		tuft->size[1] = 0.014f;
		tuft->rise = 0.30f;
		return p.y > 0.478f && p.z < 0.428f && fabsf(p.x) < 0.026f && n.y > 0.1f;
	}
	return false;
}

const animal_kind_t animal_cow = {
	.name = "cow",
	.settings = "step_meters = 0.3\nmaximum_slope_degrees = 35\nsight_meters = 25\nacceleration = 2.5\ncan_swim = false\nwhole_body = true\ntail_swing = 1\n",
	.bones = cow_bones, .flesh = cow_flesh, .color = cow_color, .tuft = cow_tuft, .moves = cow_moves, .size = COW_SIZE,
	.cell_meters = 0.0050f, .softer = 2.0f, .fold_least = 0.50f,
	.eye_meters = 0.0086f, .eye_shown = 0.0034f, .eye_from = { 0.014f, 0.014f, 0.044f }, .eye_out = { 0.88f, 0.10f, 0.46f }, .eye_tilt = 0.22f, .eye_open = 0.86f,
	.pupil = { 0.34f, 0.20f }, .iris = { { 40.0f, 26.0f, 18.0f }, { 84.0f, 56.0f, 36.0f } },
	.mouth_z = 0.092f, .mouth_y = -0.0185f, .mouth_slope = -0.010f, .teeth_meters = 0.0060f,
	.nose_z = 0.5335f, .nose_y = 0.4260f, .whiskers = { 0.0250f, 0.4310f, 0.522f }, .whiskers_meters = 0.016f,
	.lids = { 46.0f, 38.0f, 36.0f },
	.strips = {
		{ { 60.0f, 52.0f, 48.0f }, { 104.0f, 92.0f, 84.0f } }, { { 40.0f, 34.0f, 32.0f }, { 74.0f, 64.0f, 58.0f } },
		{ { 20.0f, 18.0f, 18.0f }, { 48.0f, 44.0f, 44.0f } }, { { 214.0f, 203.0f, 184.0f }, { 246.0f, 238.0f, 224.0f } },
		{ { 168.0f, 142.0f, 108.0f }, { 220.0f, 198.0f, 164.0f } }, { { 90.0f, 78.0f, 70.0f }, { 130.0f, 116.0f, 106.0f } },
		{ { 20.0f, 18.0f, 18.0f }, { 48.0f, 44.0f, 44.0f } }, { { 170.0f, 160.0f, 148.0f }, { 210.0f, 200.0f, 188.0f } } }
};

const animal_kind_t animal_cow_brown = {
	.name = "cow_brown",
	.settings = "step_meters = 0.3\nmaximum_slope_degrees = 35\nsight_meters = 25\nacceleration = 2.5\ncan_swim = false\nwhole_body = true\ntail_swing = 1\n",
	.bones = cow_bones, .flesh = cow_flesh, .color = cow_color, .tuft = cow_tuft, .moves = cow_moves, .size = COW_SIZE,
	.cell_meters = 0.0050f, .softer = 2.0f, .fold_least = 0.50f,
	.eye_meters = 0.0086f, .eye_shown = 0.0034f, .eye_from = { 0.014f, 0.014f, 0.044f }, .eye_out = { 0.88f, 0.10f, 0.46f }, .eye_tilt = 0.22f, .eye_open = 0.86f,
	.pupil = { 0.34f, 0.20f }, .iris = { { 40.0f, 26.0f, 18.0f }, { 84.0f, 56.0f, 36.0f } },
	.mouth_z = 0.092f, .mouth_y = -0.0185f, .mouth_slope = -0.010f, .teeth_meters = 0.0060f,
	.nose_z = 0.5335f, .nose_y = 0.4260f, .whiskers = { 0.0250f, 0.4310f, 0.522f }, .whiskers_meters = 0.016f,
	.finer = cow_horn_at, .finer_times = 1.6f,
	.lids = { 150.0f, 104.0f, 88.0f },
	.strips = {
		{ { 116.0f, 58.0f, 31.0f }, { 160.0f, 88.0f, 50.0f } }, { { 92.0f, 46.0f, 25.0f }, { 130.0f, 68.0f, 38.0f } },
		{ { 74.0f, 38.0f, 22.0f }, { 110.0f, 58.0f, 34.0f } }, { { 214.0f, 203.0f, 184.0f }, { 246.0f, 238.0f, 224.0f } },
		{ { 168.0f, 142.0f, 108.0f }, { 220.0f, 198.0f, 164.0f } }, { { 142.0f, 78.0f, 44.0f }, { 184.0f, 110.0f, 66.0f } },
		{ { 92.0f, 46.0f, 25.0f }, { 130.0f, 68.0f, 38.0f } }, { { 170.0f, 160.0f, 148.0f }, { 210.0f, 200.0f, 188.0f } } }
};
