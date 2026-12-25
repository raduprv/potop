// The fallow deer: the doe ("deer") and the buck with his palmed antlers
// ("stag"), one body: its bones, flesh and coat (its clips: animal_move.c).
// After pictures of both, and films of other deer walking and running.
// Drawn as big as the fox (animal_kind.h, size).

#include <stdio.h>

#include "animal_kind.h"

#define DEER_SIZE 1.78f                    // about 0.8 m at the shoulders
#define STAG_SIZE 2.00f                    // and 0.9 m

static void deer_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	static const float tail[6][2] = { { 0.424f, -0.252f }, { 0.412f, -0.268f }, { 0.396f, -0.277f }, { 0.379f, -0.283f }, { 0.362f, -0.287f }, { 0.345f, -0.290f } };
	static const float front_joints[LEG_BONES][3] = { { 0.026f, 0.424f, 0.098f }, { 0.042f, 0.328f, 0.156f }, { 0.040f, 0.258f, 0.094f },
		{ 0.036f, 0.148f, 0.106f }, { 0.036f, 0.040f, 0.104f } };
	static const float hind_joints[LEG_BONES][3] = { { 0.020f, 0.418f, -0.180f }, { 0.040f, 0.388f, -0.190f }, { 0.048f, 0.280f, -0.122f },
		{ 0.038f, 0.176f, -0.238f }, { 0.038f, 0.040f, -0.216f } };

	bone_set(animal, BONE_ROOT, "root", -1, 0.0f, 0.0f, 0.0f);
	bone_set(animal, BONE_PELVIS, "pelvis", BONE_ROOT, 0.0f, 0.412f, -0.182f);
	bone_set(animal, BONE_SPINE_1, "spine_1", BONE_PELVIS, 0.0f, 0.414f, -0.110f);
	bone_set(animal, BONE_SPINE_2, "spine_2", BONE_SPINE_1, 0.0f, 0.406f, -0.032f);
	bone_set(animal, BONE_CHEST, "chest", BONE_SPINE_2, 0.0f, 0.402f, 0.044f);
	bone_set(animal, BONE_NECK_1, "neck_1", BONE_CHEST, 0.0f, 0.402f, 0.132f);
	bone_set(animal, BONE_NECK_2, "neck_2", BONE_NECK_1, 0.0f, 0.490f, 0.190f);
	bone_set(animal, BONE_HEAD, "head", BONE_NECK_2, 0.0f, 0.586f, 0.226f);
	bone_set(animal, BONE_JAW, "jaw", BONE_HEAD, 0.0f, 0.572f, 0.246f);
	bone_set(animal, BONE_EAR_LEFT, "ear_left", BONE_HEAD, 0.027f, 0.612f, 0.218f);
	bone_set(animal, BONE_EAR_RIGHT, "ear_right", BONE_HEAD, -0.027f, 0.612f, 0.218f);
	for (int k = 0; k < 6; k++)
	{
		bone_set(animal, BONE_TAIL_1 + k, tail_names[k], k == 0 ? BONE_PELVIS : BONE_TAIL_1 + k - 1, 0.0f, tail[k][0], tail[k][1]);
	}
	leg_bones_set(animal, front_joints, hind_joints);
}

static void deer_head(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	vector_t head = b[BONE_HEAD].place;

	// A small skull, a long face narrowing to the muzzle
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.010f, 0.002f), 0.033f, moved(head, 0.0f, 0.010f, 0.034f), 0.0275f, 1.04f), 0.006f, 0.0f, 0.1f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.009f, 0.040f), 0.0245f, moved(head, 0.0f, -0.001f, 0.092f), 0.0145f, 0.90f), 0.004f, 0.0f, 0.1f, -1.0f, 0.92f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, -0.001f, 0.090f), 0.0145f, moved(head, 0.0f, -0.006f, 0.127f), 0.0120f, 1.10f), 0.0026f, 0.0f, 0.1f, -1.0f, 0.94f);
	cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.0000f, 0.1320f), 0.0064f, moved(head, 0.0f, -0.0040f, 0.1345f), 0.0050f, 1.30f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;
		cone_t *cone;

		// The brow's edge over the eye, the cheek, the lip
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.018f, 0.024f, 0.024f), 0.0120f, moved(head, x * 0.017f, 0.020f, 0.046f), 0.0100f, 1.0f), 0.004f, x * 0.3f, 0.2f, -1.0f, 0.90f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.015f, -0.010f, 0.012f), 0.0230f, moved(head, x * 0.005f, -0.008f, 0.078f), 0.0115f, 1.0f), 0.005f, x * 0.2f, -0.3f, -1.0f, 0.90f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.0055f, -0.008f, 0.096f), 0.0085f, moved(head, x * 0.0058f, -0.0095f, 0.126f), 0.0082f, 1.0f), 0.0024f, 0.0f, -0.2f, -1.0f, 0.92f);
		// Its ears: long, out to the sides
		cone = cone_add(flesh, ear, moved(b[ear].place, x * -0.006f, -0.006f, 0.002f), 0.0190f, moved(b[ear].place, x * 0.058f, 0.033f, -0.010f), 0.0012f, x * 1.35f);
		cone->ear = true;
		furred(cone, 0.0035f, x * 0.8f, 0.5f, -0.1f, 0.90f);
	}
	furred(cone_add(flesh, BONE_JAW, moved(b[BONE_JAW].place, 0.0f, -0.002f, 0.0f), 0.0150f, moved(b[BONE_JAW].place, 0.0f, -0.0025f, 0.099f), 0.0066f, 1.0f), 0.0030f, 0.0f, -0.3f, -1.0f, 0.90f);
}

// His antlers, from the head's bone (the left one's): a beam out and up, a
// tine over the brow, one half way, then the palm, its points along its
// back edge
typedef struct
{
	float from[3];
	float from_radius;
	float to[3];
	float to_radius;
} antler_part_t;

static const antler_part_t ANTLER[] = {
	{ { 0.018f, 0.036f, 0.010f }, 0.0085f, { 0.024f, 0.050f, 0.004f }, 0.0105f },
	{ { 0.024f, 0.050f, 0.004f }, 0.0088f, { 0.052f, 0.070f, -0.020f }, 0.0078f },
	{ { 0.052f, 0.070f, -0.020f }, 0.0078f, { 0.086f, 0.098f, -0.030f }, 0.0076f },
	{ { 0.086f, 0.098f, -0.030f }, 0.0076f, { 0.104f, 0.142f, -0.026f }, 0.0086f },
	// The brow's tine, the middle one
	{ { 0.025f, 0.052f, 0.008f }, 0.0070f, { 0.032f, 0.078f, 0.030f }, 0.0056f },
	{ { 0.032f, 0.078f, 0.030f }, 0.0056f, { 0.034f, 0.108f, 0.040f }, 0.0030f },
	{ { 0.085f, 0.096f, -0.028f }, 0.0068f, { 0.090f, 0.116f, 0.002f }, 0.0052f },
	{ { 0.090f, 0.116f, 0.002f }, 0.0052f, { 0.090f, 0.142f, 0.014f }, 0.0030f },
	// The palm
	{ { 0.104f, 0.140f, -0.026f }, 0.0086f, { 0.106f, 0.190f, -0.004f }, 0.0068f },
	{ { 0.104f, 0.140f, -0.028f }, 0.0080f, { 0.108f, 0.194f, -0.020f }, 0.0070f },
	{ { 0.104f, 0.140f, -0.030f }, 0.0076f, { 0.109f, 0.188f, -0.036f }, 0.0066f },
	{ { 0.104f, 0.140f, -0.027f }, 0.0084f, { 0.107f, 0.194f, -0.012f }, 0.0070f },
	{ { 0.104f, 0.140f, -0.029f }, 0.0080f, { 0.1085f, 0.193f, -0.028f }, 0.0070f },
	// Its points
	{ { 0.106f, 0.188f, -0.004f }, 0.0064f, { 0.095f, 0.230f, 0.014f }, 0.0030f },
	{ { 0.108f, 0.192f, -0.018f }, 0.0062f, { 0.098f, 0.230f, -0.016f }, 0.0032f },
	{ { 0.109f, 0.188f, -0.036f }, 0.0058f, { 0.103f, 0.216f, -0.048f }, 0.0030f },
	{ { 0.107f, 0.160f, -0.034f }, 0.0056f, { 0.108f, 0.174f, -0.057f }, 0.0030f }
};

static void stag_antlers(const animal_t *animal, flesh_t *flesh)
{
	vector_t head = animal->bones[BONE_HEAD].place;

	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;

		for (size_t k = 0; k < sizeof(ANTLER) / sizeof(ANTLER[0]); k++)
		{
			cone_add(flesh, BONE_HEAD, moved(head, x * ANTLER[k].from[0], ANTLER[k].from[1], ANTLER[k].from[2]), ANTLER[k].from_radius,
				moved(head, x * ANTLER[k].to[0], ANTLER[k].to[1], ANTLER[k].to[2]), ANTLER[k].to_radius, 1.0f)->chained = true;
		}
	}
}

// Whether a point is on them
static bool stag_antler_at(const animal_t *animal, vector_t p)
{
	vector_t head = animal->bones[BONE_HEAD].place;
	float y = p.y - head.y;

	return animal->kind == &animal_stag && p.z > 0.12f && fabsf(p.x) > 0.010f && y > 0.0445f
		&& vector_size(vector_of(p.x, y - 0.010f, p.z - head.z - 0.010f)) > 0.0405f;
}

// Their horn: furrows along each part, dark in them, worn pale between
static vector_t antler_color(const animal_t *animal, vector_t p)
{
	vector_t at = vector_subtract(p, animal->bones[BONE_HEAD].place);
	vector_t color = vector_of(142.0f, 117.0f, 95.0f);
	vector_t way = vector_of(0.0f, 1.0f, 0.0f);
	float nearest = 1e9f;
	float furrows;
	float fine;
	float pores;
	float height = at.y;

	at.x = fabsf(at.x);
	for (size_t k = 0; k < sizeof(ANTLER) / sizeof(ANTLER[0]); k++)
	{
		vector_t from = vector_of(ANTLER[k].from[0], ANTLER[k].from[1], ANTLER[k].from[2]);
		vector_t along = vector_subtract(vector_of(ANTLER[k].to[0], ANTLER[k].to[1], ANTLER[k].to[2]), from);
		float t = number_clamp(vector_dot(vector_subtract(at, from), along) / vector_dot(along, along), 0.0f, 1.0f);
		float distance = vector_size(vector_subtract(at, vector_add(from, vector_scale(along, t)))) - ANTLER[k].from_radius + (ANTLER[k].from_radius - ANTLER[k].to_radius) * t;

		if (distance < nearest)
		{
			nearest = distance;
			way = vector_unit(along);
		}
	}
	// (drawn out along the part it is on)
	at = vector_subtract(at, vector_scale(way, 0.90f * vector_dot(at, way)));
	furrows = noise_at(at, 820.0f) - 0.5f;
	fine = noise_at(at, 1900.0f) - 0.5f;
	pores = noise_at(p, 1300.0f);
	color = vector_scale(color, 1.0f + 0.30f * (noise_at(p, 40.0f) - 0.5f) + 0.30f * fine);
	toward(&color, 80.0f, 61.0f, 48.0f, 0.62f * above(-furrows - 0.35f * fine, 0.08f, 0.16f));
	toward(&color, 184.0f, 163.0f, 137.0f, 0.55f * above(furrows + 0.45f * fine, 0.12f, 0.20f));
	toward(&color, 58.0f, 44.0f, 35.0f, 0.45f * above(pores, 0.80f, 0.10f));
	toward(&color, 206.0f, 188.0f, 163.0f, 0.60f * above(height, 0.205f, 0.045f));
	toward(&color, 66.0f, 48.0f, 38.0f, 0.55f * above(0.066f - height, 0.0f, 0.024f));
	return color;
}

static void deer_flesh(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	static const float tail_radius[7] = { 0.0110f, 0.0112f, 0.0110f, 0.0105f, 0.0098f, 0.0086f, 0.0050f };

	// The trunk: narrow, deep at the chest, the croup as high as the withers
	furred(cone_add(flesh, BONE_PELVIS, moved(b[BONE_PELVIS].place, 0.0f, -0.034f, -0.032f), 0.061f, moved(b[BONE_PELVIS].place, 0.0f, -0.033f, 0.030f), 0.072f, 0.80f), 0.0100f, 0.0f, -0.25f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_SPINE_1, moved(b[BONE_SPINE_1].place, 0.0f, -0.040f, 0.000f), 0.075f, moved(b[BONE_SPINE_1].place, 0.0f, -0.047f, 0.060f), 0.083f, 0.80f), 0.0100f, 0.0f, -0.30f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_SPINE_2, moved(b[BONE_SPINE_2].place, 0.0f, -0.047f, 0.000f), 0.086f, moved(b[BONE_SPINE_2].place, 0.0f, -0.051f, 0.058f), 0.091f, 0.76f), 0.0100f, 0.0f, -0.35f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.052f, 0.004f), 0.092f, moved(b[BONE_CHEST].place, 0.0f, -0.054f, 0.060f), 0.088f, 0.70f), 0.0100f, 0.0f, -0.40f, -1.0f, 0.90f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.052f, 0.060f), 0.082f, moved(b[BONE_CHEST].place, 0.0f, -0.066f, 0.070f), 0.062f, 0.84f), 0.0110f, 0.0f, -1.0f, -0.55f, 0.88f);
	// The neck: deep where it leaves the chest, slim under the head
	furred(cone_add(flesh, BONE_NECK_1, moved(b[BONE_NECK_1].place, 0.0f, -0.056f, -0.018f), 0.074f, vector_mix(b[BONE_NECK_1].place, b[BONE_NECK_2].place, 0.55f), 0.053f, 0.72f), 0.0110f, 0.0f, -1.0f, -0.5f, 0.90f);
	furred(cone_add(flesh, BONE_NECK_1, vector_mix(b[BONE_NECK_1].place, b[BONE_NECK_2].place, 0.55f), 0.053f, b[BONE_NECK_2].place, 0.043f, 0.76f), 0.0100f, 0.0f, -1.0f, -0.5f, 0.90f);
	furred(cone_add(flesh, BONE_NECK_2, b[BONE_NECK_2].place, 0.043f, moved(b[BONE_HEAD].place, 0.0f, -0.010f, -0.004f), 0.0335f, 0.84f), 0.0090f, 0.0f, -1.0f, -0.4f, 0.90f);
	deer_head(animal, flesh);
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, -0.022f, -0.003f);
		vector_t along = vector_subtract(end, b[BONE_TAIL_1 + k].place);
		cone_t *cone = cone_add(flesh, BONE_TAIL_1 + k, b[BONE_TAIL_1 + k].place, tail_radius[k], end, tail_radius[k + 1], 1.0f);

		cone->chained = true;
		furred(cone, 0.012f, along.x, along.y, along.z, 0.86f);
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
			furred(cone_add(flesh, leg_bone(leg, LEG_BLADE), moved(blade, 0.0f, -0.045f, 0.0f), 0.028f, moved(upper, x * -0.010f, 0.004f, -0.030f), 0.040f, 0.62f), 0.0090f, 0.0f, -0.8f, -1.0f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.009f, -0.006f, -0.030f), 0.041f, moved(lower, 0.0f, 0.004f, 0.004f), 0.0290f, 0.66f), 0.0080f, 0.0f, -1.0f, -0.5f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, 0.004f), 0.0260f, vector_mix(lower, foot, 0.70f), 0.0130f, 0.78f), 0.0055f, 0.0f, -1.0f, -0.2f, 0.92f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), vector_mix(lower, foot, 0.70f), 0.0130f, foot, 0.0136f, 0.86f), 0.0040f, 0.0f, -1.0f, -0.2f, 0.92f);
		}
		else
		{
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.006f, -0.014f, 0.000f), 0.062f, moved(lower, x * -0.002f, 0.018f, -0.012f), 0.042f, 0.58f), 0.0090f, 0.0f, -1.0f, -0.6f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.002f, -0.012f), 0.0370f, vector_mix(lower, foot, 0.60f), 0.0170f, 0.66f), 0.0070f, 0.0f, -1.0f, -0.6f, 0.90f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), vector_mix(lower, foot, 0.60f), 0.0170f, foot, 0.0145f, 0.76f), 0.0045f, 0.0f, -1.0f, -0.5f, 0.92f);
		}
		// The long bone under the knee (the hock), the pastern, the two halves of the hoof
		furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), foot, is_front ? 0.0130f : 0.0140f, vector_mix(foot, toes, 0.35f), 0.0102f, 0.90f), 0.0035f, 0.0f, -1.0f, 0.0f, 0.93f);
		furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), vector_mix(foot, toes, 0.35f), 0.0102f, toes, 0.0118f, 0.96f), 0.0035f, 0.0f, -1.0f, 0.0f, 0.93f);
		furred(cone_add(flesh, leg_bone(leg, LEG_TOES), toes, 0.0114f, moved(toes, 0.0f, -0.018f, 0.010f), 0.0100f, 1.10f), 0.0030f, 0.0f, -1.0f, 0.3f, 0.93f);
		for (int k = 0; k < 2; k++)
		{
			float out = k == 0 ? 1.0f : -1.0f;

			cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.0052f, -0.0225f, 0.010f), 0.0088f, moved(toes, out * 0.0050f, -0.0335f, 0.027f), 0.0052f, 0.85f);
			cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.0052f, -0.0310f, 0.006f), 0.0078f, moved(toes, out * 0.0050f, -0.0340f, 0.020f), 0.0058f, 0.85f);
		}
	}
}

static void stag_flesh(const animal_t *animal, flesh_t *flesh)
{
	deer_flesh(animal, flesh);
	stag_antlers(animal, flesh);
}

// White spots in loose rows along it: how much of one at a point
static float spots_at(vector_t p, float ragged)
{
	float along = p.z / 0.0225f;
	float down = (0.470f - p.y + 0.30f * fabsf(p.x)) / 0.0215f;
	float side = p.x > 0.0f ? 7.0f : 31.0f;
	float most = 0.0f;

	for (int k = 0; k < 9; k++)
	{
		float row = floorf(down) + (float)(k / 3 - 1);
		float shift = noise_at(vector_of(row, side, 3.0f), 1.0f);
		float column = floorf(along + shift) + (float)(k % 3 - 1);
		vector_t which = vector_of(column, row, side);
		float to_z = (column + 0.5f + 0.55f * (noise_at(vector_add(which, vector_of(0.0f, 0.0f, 100.0f)), 1.0f) - 0.5f) - shift - along) * 0.0225f;
		float to_y = (row + 0.5f + 0.45f * (noise_at(vector_add(which, vector_of(0.0f, 0.0f, 200.0f)), 1.0f) - 0.5f) - down) * 0.0215f;
		float size = 0.0034f + 0.0022f * noise_at(vector_add(which, vector_of(0.0f, 0.0f, 300.0f)), 1.0f);

		if (noise_at(which, 1.0f) < 0.24f)
		{
			continue;
		}
		most = fmaxf(most, above(size - sqrtf(to_z * to_z * 0.75f + to_y * to_y) + 0.0012f * ragged, 0.0f, 0.0022f));
	}
	return most;
}

// The summer coat (sRGB, 0 to 255): chestnut with white spots, a dark line
// along the back, a pale one low on the flank, white under
static vector_t deer_color(const animal_t *animal, vector_t p, vector_t n, int bone)
{
	vector_t color = vector_of(170.0f, 107.0f, 66.0f);
	float ragged = (noise_at(p, 90.0f) - 0.5f) + 0.6f * (noise_at(p, 230.0f) - 0.5f);
	float broad = noise_at(p, 22.0f) - 0.5f;
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	bool of_tail = bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6;
	bool of_head = bone == BONE_HEAD || bone == BONE_JAW;
	bool of_ear = bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT;
	bool of_neck = bone == BONE_NECK_1 || bone == BONE_NECK_2;
	int part = of_leg ? (bone - BONE_LEGS) % LEG_BONES : -1;
	float side = fabsf(p.x);

	if (of_tail)
	{
		// Black above, white under
		toward(&color, 34.0f, 27.0f, 24.0f, above(-n.z + 0.35f * ragged, -0.10f, 0.35f));
		toward(&color, 240.0f, 234.0f, 224.0f, above(n.z + 0.35f * ragged, 0.10f, 0.35f));
		return color;
	}
	if (of_ear)
	{
		float out = animal->bones[bone].place.x > 0.0f ? 1.0f : -1.0f;
		float opening = vector_dot(n, vector_unit(vector_of(out * 0.15f, -0.15f, 1.0f)));
		float along = (fabsf(p.x) - 0.027f) / 0.056f;

		// Grey brown behind, dark at its edge, pale hair inside, pink deep in it
		color = vector_of(150.0f, 116.0f, 90.0f);
		toward(&color, 84.0f, 68.0f, 58.0f, 0.65f * above(along + 0.15f * ragged, 0.85f, 0.35f));
		toward(&color, 214.0f, 200.0f, 188.0f, 0.90f * above(opening, 0.15f, 0.3f));
		toward(&color, 158.0f, 104.0f, 84.0f, 0.75f * above(opening, 0.70f, 0.3f) * above(0.60f - along + 0.2f * ragged, 0.0f, 0.3f));
		return color;
	}
	if (of_head)
	{
		vector_t head = animal->bones[BONE_HEAD].place;
		float y = p.y - head.y;
		float z = p.z - head.z;
		float eye = 1e9f;

		// (his antlers)
		if (stag_antler_at(animal, p))
		{
			return antler_color(animal, p);
		}
		color = vector_scale(vector_of(168.0f, 126.0f, 92.0f), 1.0f + 0.10f * broad + 0.14f * ragged);
		// Rusty between the ears, a dark patch on the brow
		toward(&color, 170.0f, 100.0f, 58.0f, 0.70f * above(0.022f - z, 0.0f, 0.03f) * above(n.y, 0.1f, 0.5f));
		toward(&color, 98.0f, 66.0f, 46.0f, 0.60f * above(0.016f - vector_size(vector_of(p.x, 0.0f, (z - 0.030f) * 0.8f)) + 0.004f * ragged, 0.0f, 0.012f) * above(n.y, 0.3f, 0.4f));
		// Darker down the nose's bridge, white by the nostrils, lips, chin
		toward(&color, 142.0f, 106.0f, 80.0f, 0.55f * above(z, 0.070f, 0.03f) * above(n.y, 0.4f, 0.4f));
		toward(&color, 208.0f, 184.0f, 158.0f, 0.60f * above(-n.y + 0.2f * ragged, 0.05f, 0.5f));
		toward(&color, 238.0f, 231.0f, 221.0f, 0.92f * above(z - 0.5f * fmaxf(y + 0.004f, 0.0f), 0.1190f, 0.010f));
		// (grey over the nose, between the white of either side)
		toward(&color, 104.0f, 84.0f, 74.0f, 0.80f * above(0.0105f - side + 0.002f * ragged, 0.0f, 0.004f) * above(n.y, 0.35f, 0.3f) * above(z, 0.106f, 0.016f));
		toward(&color, 238.0f, 231.0f, 221.0f, bone == BONE_JAW ? 0.92f * above(z, 0.050f, 0.04f) : 0.0f);
		// The mouth's line
		if (z > 0.084f)
		{
			float mouth = fabsf(y - (-0.0165f - 0.006f * (z - 0.084f)));

			toward(&color, 70.0f, 55.0f, 48.0f, 0.65f * above(0.0010f - mouth, 0.0f, 0.0012f));
		}
		for (int k = 0; k < 2; k++)
		{
			eye = fminf(eye, vector_size(vector_subtract(p, animal->eyes[k])));
		}
		// A pale ring round the eye, black lids, the gland's slit before it
		toward(&color, 216.0f, 194.0f, 168.0f, 0.45f * above(0.0145f - eye + 0.003f * ragged, 0.0f, 0.007f));
		toward(&color, 32.0f, 25.0f, 23.0f, 0.35f * above(0.0088f - eye, 0.0f, 0.0016f));
		{
			// (from the eye's own front corner)
			vector_t corner = vector_of(0.0f, animal->eyes[0].y - head.y - 0.0014f, animal->eyes[0].z - head.z + 0.0062f);
			vector_t along = vector_of(0.0f, -0.0050f, 0.0085f);
			vector_t at = vector_of(0.0f, y - corner.y, z - corner.z);
			float t = number_clamp(vector_dot(at, along) / vector_dot(along, along), 0.0f, 1.0f);
			float slit = vector_size(vector_subtract(at, vector_scale(along, t)));

			toward(&color, 58.0f, 43.0f, 35.0f, 0.75f * above(0.0017f - 0.0012f * t - slit, 0.0f, 0.0014f) * above(side, 0.010f, 0.004f));
		}
		// Its nose, black
		toward(&color, 38.0f, 34.0f, 35.0f, above(z, 0.1310f, 0.0022f) * above(1.0f - vector_size(vector_of(side / 0.0105f, (y - 0.0002f + 0.25f * side) / 0.0068f, 0.0f)), 0.0f, 0.16f));
		{
			float hole = vector_size(vector_of(side - 0.0052f, (y + 0.0016f) * 1.3f, 0.0f));

			toward(&color, 7.0f, 6.0f, 6.0f, above(z, 0.1330f, 0.002f) * above(0.0026f - hole, 0.0f, 0.0012f));
		}
		return color;
	}
	if (of_neck)
	{
		// Greyer than the body, the throat white
		vector_t along = vector_unit(vector_subtract(animal->bones[BONE_HEAD].place, animal->bones[BONE_NECK_1].place));
		vector_t throat = vector_unit(vector_cross(vector_of(1.0f, 0.0f, 0.0f), along));
		float under = vector_dot(n, throat.z > 0.0f ? throat : vector_scale(throat, -1.0f));

		toward(&color, 166.0f, 122.0f, 86.0f, 0.75f * above(p.y, 0.440f, 0.07f));
		toward(&color, 112.0f, 78.0f, 54.0f, 0.55f * above(-under, 0.80f, 0.30f));
		color = vector_scale(color, 1.0f + 0.12f * broad + 0.12f * ragged);
		toward(&color, 234.0f, 226.0f, 214.0f, above(under + 0.25f * ragged, 0.42f, 0.40f) * above(0.036f - side + 0.010f * ragged, 0.0f, 0.022f));
		return color;
	}
	// The body: darker above, a black line down the spine
	{
		float middle = 1.0f - above(side + 0.004f * ragged, 0.0065f, 0.006f);
		float top = above(n.y, 0.75f, 0.35f) * (p.y > 0.40f ? 1.0f : 0.0f);
		// (the flank's pale line: from the elbow back and up a little to the thigh)
		float line = 0.3080f + 0.040f * number_clamp((0.060f - p.z) / 0.160f, 0.0f, 1.0f) + 0.005f * broad;
		float low = above(line - p.y + 0.004f * ragged, 0.0f, 0.012f);

		toward(&color, 132.0f, 78.0f, 47.0f, 0.60f * above(p.y + 0.02f * ragged, 0.425f, 0.05f));
		color = vector_scale(color, 1.0f + 0.14f * broad + 0.14f * ragged);
		if (!of_leg || part <= LEG_UPPER)
		{
			// Under the line fawn, then white
			toward(&color, 196.0f, 144.0f, 100.0f, 0.75f * low);
			toward(&color, 238.0f, 230.0f, 217.0f, 0.95f * above(0.274f - p.y + 0.10f * fmaxf(-n.y, 0.0f) + 0.005f * ragged, 0.0f, 0.030f) * (of_leg ? 0.0f : 1.0f));
			toward(&color, 240.0f, 232.0f, 218.0f, 0.90f * spots_at(p, ragged) * above(p.y - line, 0.012f, 0.010f) * above(0.135f - p.z, 0.0f, 0.03f) * (1.0f - middle));
			if (!of_leg)
			{
				toward(&color, 238.0f, 228.0f, 212.0f, 0.80f * above(0.0050f - fabsf(p.y - line) + 0.002f * ragged, 0.0f, 0.004f) * above(0.040f - p.z, 0.0f, 0.03f) * above(p.z, -0.150f, 0.03f));
			}
		}
		toward(&color, 62.0f, 40.0f, 28.0f, 0.75f * middle * top);
		// The chest white, down between the forelegs
		toward(&color, 236.0f, 228.0f, 215.0f, of_leg ? 0.0f : above(n.z + 0.4f * fabsf(n.y) + 0.20f * ragged, 0.46f, 0.40f) * above(p.z, 0.115f, 0.05f) * above(0.043f - side + 0.010f * ragged, 0.0f, 0.018f));
	}
	if (of_leg || bone == BONE_PELVIS)
	{
		// The rump: white, edged with black (the back of the thighs)
		float behind = above(-n.z + 0.10f * ragged, 0.62f, 0.14f) * above(p.y, 0.285f, 0.04f) * above(-p.z, 0.190f, 0.02f);
		float edge = above(0.065f - fabsf(-n.z - 0.55f + 0.05f * ragged), 0.0f, 0.05f) * above(p.y, 0.325f, 0.03f) * above(-p.z, 0.200f, 0.02f) * above(side, 0.018f, 0.01f);

		toward(&color, 240.0f, 234.0f, 224.0f, behind * (front ? 0.0f : 1.0f));
		toward(&color, 36.0f, 28.0f, 24.0f, 0.90f * edge * (front ? 0.0f : 1.0f));
	}
	if (of_leg)
	{
		float inside = -n.x * (p.x > 0.0f ? 1.0f : -1.0f);
		float low = above((part >= LEG_LOWER ? 0.340f : 0.262f) - p.y + 0.02f * ragged, 0.0f, 0.06f);

		// Fawn legs, paler inside and behind, a darker streak in front
		toward(&color, 200.0f, 160.0f, 122.0f, 0.88f * low);
		toward(&color, 232.0f, 218.0f, 198.0f, 0.80f * above(inside + 0.2f * ragged, 0.25f, 0.5f) * above(0.320f - p.y, 0.0f, 0.05f));
		toward(&color, 156.0f, 114.0f, 82.0f, 0.45f * above(n.z + 0.3f * ragged, 0.65f, 0.4f) * above(0.180f - p.y, 0.0f, 0.05f));
		if (part == LEG_TOES)
		{
			// Its hooves, black, the gap between their halves
			toward(&color, 38.0f, 33.0f, 31.0f, above(0.0225f - p.y + 0.10f * (p.z - animal->bones[bone].place.z), 0.0f, 0.004f));
			toward(&color, 12.0f, 10.0f, 10.0f, above(0.0016f - fabsf(p.x - animal->bones[bone].place.x), 0.0f, 0.0014f) * above(0.030f - p.y, 0.0f, 0.004f));
		}
	}
	return color;
}

// Sleek all over: long hairs in its tail and its ears alone
static bool deer_tuft(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft)
{
	float bright = 0.30f * color.x + 0.59f * color.y + 0.11f * color.z;

	(void)state;
	if (bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6)
	{
		tuft->thick = 60000.0f;
		tuft->size[0] = 0.006f;
		tuft->size[1] = fur_length * 1.5f;
		tuft->rise = 0.22f;
		tuft->strip = bright > 130.0f ? STRIP_WHITE : STRIP_TIP;
		return true;
	}
	if (bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT)
	{
		tuft->thick = 14000.0f;
		tuft->size[0] = 0.0035f;
		tuft->size[1] = 0.012f;
		tuft->rise = 0.18f;
		tuft->strip = STRIP_CREAM;
		return n.z > 0.45f && fabsf(p.x) < 0.062f;
	}
	return false;
}

// (both the same but their size and his antlers)
const animal_kind_t animal_deer = {
	.name = "deer",
	.settings = "step_meters = 0.45\nmaximum_slope_degrees = 45\nsight_meters = 70\njump_up_meters = 1.6\njump_down_meters = 2.5\nleap_over_meters = 1.4\nacceleration = 9\n",
	.bones = deer_bones, .flesh = deer_flesh, .color = deer_color, .tuft = deer_tuft, .moves = deer_moves, .size = DEER_SIZE,
	.cell_meters = 0.0048f, .fold_least = 0.50f,
	.eye_meters = 0.0086f, .eye_shown = 0.0018f, .eye_from = { 0.012f, 0.013f, 0.040f }, .eye_out = { 0.86f, 0.12f, 0.49f }, .eye_tilt = 0.30f, .eye_open = 0.89f,
	.pupil = { 0.27f, 0.15f }, .iris = { { 64.0f, 40.0f, 24.0f }, { 124.0f, 82.0f, 46.0f } }, .lids = { 150.0f, 112.0f, 82.0f },
	.nose_z = 0.3635f, .nose_y = 0.5735f, .whiskers = { 0.0100f, 0.5750f, 0.343f }, .whiskers_meters = 0.022f,
	.strips = {
		{ { 150.0f, 88.0f, 50.0f }, { 192.0f, 118.0f, 70.0f } }, { { 120.0f, 70.0f, 40.0f }, { 160.0f, 96.0f, 56.0f } },
		{ { 40.0f, 32.0f, 28.0f }, { 80.0f, 60.0f, 48.0f } }, { { 216.0f, 208.0f, 196.0f }, { 248.0f, 243.0f, 235.0f } },
		{ { 196.0f, 180.0f, 166.0f }, { 230.0f, 219.0f, 208.0f } }, { { 170.0f, 108.0f, 64.0f }, { 206.0f, 140.0f, 90.0f } },
		{ { 24.0f, 19.0f, 17.0f }, { 52.0f, 41.0f, 35.0f } }, { { 40.0f, 34.0f, 32.0f }, { 70.0f, 60.0f, 54.0f } } }
};

const animal_kind_t animal_stag = {
	.name = "stag",
	.settings = "step_meters = 0.5\nmaximum_slope_degrees = 45\nsight_meters = 70\njump_up_meters = 1.8\njump_down_meters = 2.5\nleap_over_meters = 1.5\nacceleration = 9\n",
	.bones = deer_bones, .flesh = stag_flesh, .color = deer_color, .tuft = deer_tuft, .moves = deer_moves, .size = STAG_SIZE,
	.finer = stag_antler_at, .finer_times = 2.6f,
	.cell_meters = 0.0048f, .fold_least = 0.50f,
	.eye_meters = 0.0086f, .eye_shown = 0.0018f, .eye_from = { 0.012f, 0.013f, 0.040f }, .eye_out = { 0.86f, 0.12f, 0.49f }, .eye_tilt = 0.30f, .eye_open = 0.89f,
	.pupil = { 0.27f, 0.15f }, .iris = { { 64.0f, 40.0f, 24.0f }, { 124.0f, 82.0f, 46.0f } }, .lids = { 150.0f, 112.0f, 82.0f },
	.nose_z = 0.3635f, .nose_y = 0.5735f, .whiskers = { 0.0100f, 0.5750f, 0.343f }, .whiskers_meters = 0.022f,
	.strips = {
		{ { 150.0f, 88.0f, 50.0f }, { 192.0f, 118.0f, 70.0f } }, { { 120.0f, 70.0f, 40.0f }, { 160.0f, 96.0f, 56.0f } },
		{ { 40.0f, 32.0f, 28.0f }, { 80.0f, 60.0f, 48.0f } }, { { 216.0f, 208.0f, 196.0f }, { 248.0f, 243.0f, 235.0f } },
		{ { 196.0f, 180.0f, 166.0f }, { 230.0f, 219.0f, 208.0f } }, { { 170.0f, 108.0f, 64.0f }, { 206.0f, 140.0f, 90.0f } },
		{ { 24.0f, 19.0f, 17.0f }, { 52.0f, 41.0f, 35.0f } }, { { 40.0f, 34.0f, 32.0f }, { 70.0f, 60.0f, 54.0f } } }
};
