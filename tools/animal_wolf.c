// The wolf: its bones, flesh and coat (its clips: animal_move.c). After two
// films: a grown one walking, its head carried low, and a young one running.
// Drawn as big as the fox, as all the maker's small numbers (melting, tufts)
// are; made WOLF_SIZE times that at the end.

#include <stdio.h>

#include "animal_kind.h"

#define WOLF_SIZE 1.75f                    // about 0.8 m at the shoulders
#define HEAD_SIZE 1.12f                    // its head and ears against the numbers below

static void wolf_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	static const float tail[6][2] = { { 0.390f, -0.250f }, { 0.365f, -0.283f }, { 0.328f, -0.303f }, { 0.288f, -0.315f }, { 0.248f, -0.323f }, { 0.208f, -0.330f } };
	static const float front_joints[LEG_BONES][3] = { { 0.028f, 0.428f, 0.120f }, { 0.046f, 0.318f, 0.180f }, { 0.046f, 0.236f, 0.112f },
		{ 0.042f, 0.092f, 0.124f }, { 0.043f, 0.024f, 0.140f } };
	static const float hind_joints[LEG_BONES][3] = { { 0.020f, 0.398f, -0.196f }, { 0.043f, 0.366f, -0.202f }, { 0.054f, 0.252f, -0.138f },
		{ 0.045f, 0.134f, -0.254f }, { 0.045f, 0.024f, -0.226f } };

	bone_set(animal, BONE_ROOT, "root", -1, 0.0f, 0.0f, 0.0f);
	bone_set(animal, BONE_PELVIS, "pelvis", BONE_ROOT, 0.0f, 0.386f, -0.192f);
	bone_set(animal, BONE_SPINE_1, "spine_1", BONE_PELVIS, 0.0f, 0.400f, -0.118f);
	bone_set(animal, BONE_SPINE_2, "spine_2", BONE_SPINE_1, 0.0f, 0.402f, -0.034f);
	bone_set(animal, BONE_CHEST, "chest", BONE_SPINE_2, 0.0f, 0.398f, 0.048f);
	bone_set(animal, BONE_NECK_1, "neck_1", BONE_CHEST, 0.0f, 0.402f, 0.168f);
	bone_set(animal, BONE_NECK_2, "neck_2", BONE_NECK_1, 0.0f, 0.440f, 0.232f);
	bone_set(animal, BONE_HEAD, "head", BONE_NECK_2, 0.0f, 0.476f, 0.292f);
	bone_set(animal, BONE_JAW, "jaw", BONE_HEAD, 0.0f, 0.476f - 0.017f * HEAD_SIZE, 0.292f + 0.030f * HEAD_SIZE);
	bone_set(animal, BONE_EAR_LEFT, "ear_left", BONE_HEAD, 0.033f * HEAD_SIZE, 0.476f + 0.047f * HEAD_SIZE, 0.292f + 0.008f * HEAD_SIZE);
	bone_set(animal, BONE_EAR_RIGHT, "ear_right", BONE_HEAD, -0.033f * HEAD_SIZE, 0.476f + 0.047f * HEAD_SIZE, 0.292f + 0.008f * HEAD_SIZE);
	for (int k = 0; k < 6; k++)
	{
		bone_set(animal, BONE_TAIL_1 + k, tail_names[k], k == 0 ? BONE_PELVIS : BONE_TAIL_1 + k - 1, 0.0f, tail[k][0], tail[k][1]);
	}
	leg_bones_set(animal, front_joints, hind_joints);
}

static void wolf_head(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	vector_t head = b[BONE_HEAD].place;
	int first = flesh->count;

	// A broad skull, a long heavy muzzle, hardly a step between them
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.014f, 0.004f), 0.047f, moved(head, 0.0f, 0.013f, 0.036f), 0.040f, 1.14f), 0.010f, 0.0f, 0.1f, -1.0f, 0.88f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.020f, 0.048f), 0.025f, moved(head, 0.0f, 0.004f, 0.088f), 0.0215f, 0.98f), 0.004f, 0.0f, 0.1f, -1.0f, 0.92f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.003f, 0.082f), 0.0215f, moved(head, 0.0f, -0.004f, 0.126f), 0.0152f, 0.98f), 0.0024f, 0.0f, 0.1f, -1.0f, 0.94f);
	cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.0010f, 0.1380f), 0.0076f, moved(head, 0.0f, 0.0004f, 0.1420f), 0.0064f, 1.25f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;
		cone_t *cone;

		// The brow, the cheekbone, the ruff of its cheeks
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.022f, 0.027f, 0.042f), 0.0145f, moved(head, x * 0.017f, 0.026f, 0.050f), 0.0120f, 1.0f), 0.004f, x * 0.3f, 0.2f, -1.0f, 0.90f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.031f, -0.004f, 0.014f), 0.031f, moved(head, x * 0.018f, -0.006f, 0.046f), 0.0210f, 1.0f), 0.011f, x * 0.35f, -0.35f, -1.0f, 0.80f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.036f, -0.018f, -0.010f), 0.030f, moved(head, x * 0.032f, -0.014f, 0.018f), 0.025f, 1.0f), 0.024f, x * 0.55f, -0.55f, -1.0f, 0.70f);
		// The upper lip
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.0105f, -0.010f, 0.088f), 0.0120f, moved(head, x * 0.0065f, -0.0125f, 0.122f), 0.0100f, 1.0f), 0.0024f, 0.0f, -0.2f, -1.0f, 0.92f);
		cone = cone_add(flesh, ear, moved(b[ear].place, x * -0.002f, -0.012f, 0.002f), 0.0235f, moved(b[ear].place, x * 0.013f, 0.054f, -0.002f), 0.0040f, x * 1.5f);
		cone->ear = true;
		furred(cone, 0.0040f, x * 0.1f, 1.0f, -0.1f, 0.90f);
	}
	furred(cone_add(flesh, BONE_JAW, moved(b[BONE_JAW].place, 0.0f, -0.004f, 0.0f), 0.0215f, moved(b[BONE_JAW].place, 0.0f, -0.0095f, 0.084f), 0.0108f, 1.0f), 0.0035f, 0.0f, -0.3f, -1.0f, 0.88f);
	for (int k = first; k < flesh->count; k++)
	{
		cone_t *cone = &flesh->cones[k];

		cone->from = vector_add(head, vector_scale(vector_subtract(cone->from, head), HEAD_SIZE));
		cone->to = vector_add(head, vector_scale(vector_subtract(cone->to, head), HEAD_SIZE));
		cone->from_radius *= HEAD_SIZE;
		cone->to_radius *= HEAD_SIZE;
	}
}

static void wolf_flesh(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	static const float tail_radius[7] = { 0.021f, 0.0235f, 0.0260f, 0.0270f, 0.0255f, 0.0205f, 0.007f };
	static const float tail_fur[6] = { 0.018f, 0.019f, 0.020f, 0.021f, 0.020f, 0.018f };

	// The trunk: narrow, the chest deep, down to the elbows
	furred(cone_add(flesh, BONE_PELVIS, moved(b[BONE_PELVIS].place, 0.0f, -0.014f, -0.032f), 0.064f, moved(b[BONE_PELVIS].place, 0.0f, -0.018f, 0.030f), 0.074f, 0.86f), 0.030f, 0.0f, -0.25f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_1, moved(b[BONE_SPINE_1].place, 0.0f, -0.036f, 0.000f), 0.078f, moved(b[BONE_SPINE_1].place, 0.0f, -0.046f, 0.060f), 0.089f, 0.82f), 0.031f, 0.0f, -0.30f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_2, moved(b[BONE_SPINE_2].place, 0.0f, -0.050f, 0.000f), 0.092f, moved(b[BONE_SPINE_2].place, 0.0f, -0.060f, 0.060f), 0.100f, 0.78f), 0.032f, 0.0f, -0.35f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.063f, 0.010f), 0.103f, moved(b[BONE_CHEST].place, 0.0f, -0.063f, 0.080f), 0.102f, 0.72f), 0.034f, 0.0f, -0.40f, -1.0f, 0.78f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.044f, 0.080f), 0.088f, moved(b[BONE_CHEST].place, 0.0f, -0.052f, 0.138f), 0.072f, 0.80f), 0.037f, 0.0f, -1.0f, -0.55f, 0.72f);
	// (the shoulders' tops, over the back)
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.002f, -0.030f), 0.032f, moved(b[BONE_CHEST].place, 0.0f, 0.004f, 0.095f), 0.043f, 0.80f), 0.030f, 0.0f, -0.12f, -1.0f, 0.86f);
	// Its neck, thick with the ruff
	furred(cone_add(flesh, BONE_NECK_1, moved(b[BONE_NECK_1].place, 0.0f, -0.024f, -0.022f), 0.092f, moved(b[BONE_NECK_2].place, 0.0f, -0.022f, 0.0f), 0.085f, 0.90f), 0.042f, 0.0f, -0.80f, -1.0f, 0.70f);
	furred(cone_add(flesh, BONE_NECK_2, moved(b[BONE_NECK_2].place, 0.0f, -0.020f, 0.0f), 0.084f, moved(b[BONE_HEAD].place, 0.0f, -0.008f, -0.012f), 0.066f, 0.98f), 0.038f, 0.0f, -0.70f, -1.0f, 0.72f);
	wolf_head(animal, flesh);
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, -0.046f, -0.012f);
		vector_t along = vector_subtract(end, b[BONE_TAIL_1 + k].place);
		cone_t *cone;

		cone = cone_add(flesh, BONE_TAIL_1 + k, b[BONE_TAIL_1 + k].place, tail_radius[k], end, tail_radius[k + 1], 0.92f);
		cone->chained = true;
		furred(cone, tail_fur[k], along.x, along.y, along.z, 0.76f);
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
			furred(cone_add(flesh, leg_bone(leg, LEG_BLADE), moved(blade, 0.0f, -0.052f, 0.004f), 0.027f, moved(upper, x * -0.006f, 0.006f, -0.010f), 0.040f, 0.7f), 0.025f, 0.0f, -0.8f, -1.0f, 0.80f);
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.004f, 0.0f, -0.008f), 0.041f, moved(lower, 0.0f, 0.006f, 0.004f), 0.028f, 0.76f), 0.022f, 0.0f, -1.0f, -0.5f, 0.82f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, 0.004f), 0.0255f, foot, 0.0160f, 0.84f), 0.0085f, 0.0f, -1.0f, -0.25f, 0.88f);
			furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), foot, 0.0162f, moved(toes, 0.0f, 0.002f, 0.0f), 0.0170f, 0.98f), 0.0045f, 0.0f, -1.0f, 0.1f, 0.90f);
		}
		else
		{
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.006f, -0.012f, -0.004f), 0.064f, moved(lower, x * -0.002f, 0.014f, -0.008f), 0.041f, 0.66f), 0.028f, 0.0f, -1.0f, -0.8f, 0.80f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, -0.008f), 0.0345f, vector_mix(lower, foot, 0.62f), 0.0185f, 0.75f), 0.017f, 0.0f, -1.0f, -0.6f, 0.85f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), vector_mix(lower, foot, 0.55f), 0.0185f, foot, 0.0140f, 0.9f), 0.0085f, 0.0f, -1.0f, -0.5f, 0.88f);
			furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), moved(foot, 0.0f, 0.004f, -0.003f), 0.0152f, moved(toes, 0.0f, 0.002f, 0.0f), 0.0160f, 0.95f), 0.0050f, 0.0f, -1.0f, 0.2f, 0.90f);
		}
		// Big paws, the toes apart
		furred(cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, 0.0f, -0.007f, 0.000f), 0.0172f, moved(toes, 0.0f, -0.009f, 0.012f), 0.0145f, 1.15f), 0.0035f, 0.0f, -0.4f, 1.0f, 0.90f);
		for (int k = 0; k < 4; k++)
		{
			float out = ((float)k - 1.5f) * 0.0096f;
			float ahead = k == 1 || k == 2 ? 0.037f : 0.028f;

			furred(cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.7f, -0.007f, 0.010f), 0.0088f, moved(toes, out, -0.0145f, ahead), 0.0084f, 0.9f), 0.0030f, 0.0f, -0.4f, 1.0f, 0.90f);
		}
	}
}

// The coat (sRGB, 0 to 255): grizzled grey above, the long hairs tipped
// black in uneven bands, buff down the flanks, pale legs and cheeks
static vector_t wolf_color(const animal_t *animal, vector_t p, vector_t n, int bone)
{
	vector_t color = vector_of(142.0f, 134.0f, 127.0f);
	float ragged = (noise_at(p, 90.0f) - 0.5f) + 0.6f * (noise_at(p, 230.0f) - 0.5f);
	float broad = noise_at(p, 22.0f) - 0.5f;
	// (the bands lie across the way its hair does)
	float banded = noise_at(vector_of(p.x * 0.6f, p.y * 0.55f + p.z * 0.35f, p.z * 1.6f), 105.0f) - 0.5f + 0.55f * ragged;
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	bool of_tail = bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6;
	bool of_head = bone == BONE_HEAD || bone == BONE_JAW;
	bool of_ear = bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT;
	float side = fabsf(p.x);

	if (of_tail)
	{
		float down = 0.392f - p.y;

		toward(&color, 186.0f, 166.0f, 144.0f, 0.75f * above(-n.z - 0.3f * n.y + 0.4f * ragged, -0.25f, 0.8f) * 0.4f + 0.55f * above(n.z, 0.1f, 0.8f));
		toward(&color, 66.0f, 58.0f, 54.0f, 0.55f * above(banded, 0.08f, 0.30f));
		toward(&color, 58.0f, 51.0f, 48.0f, 0.6f * above(0.014f - fabsf(down - 0.055f) + 0.012f * ragged, 0.0f, 0.02f) * above(-n.z, 0.1f, 0.5f));
		toward(&color, 38.0f, 34.0f, 33.0f, 0.95f * above(down - 0.184f + 0.030f * ragged, 0.0f, 0.040f));
		return color;
	}
	if (!of_head && !of_ear)
	{
		// (how far down its side: 0 on the back, 1 under)
		float down = number_clamp((0.420f - p.y + 0.030f * broad + 0.020f * ragged) / 0.150f, 0.0f, 1.0f);
		float saddle = above(0.42f - down, 0.0f, 0.34f);
		float collar;

		// Buff on the flanks, cream under
		toward(&color, 178.0f, 163.0f, 146.0f, 0.90f * above(down, 0.40f, 0.36f));
		toward(&color, 208.0f, 197.0f, 181.0f, 0.90f * above(down, 0.86f, 0.30f));
		// The dark tips on the back and over the shoulders, pale between
		toward(&color, 52.0f, 47.0f, 46.0f, saddle * (0.42f + 0.42f * above(banded + 0.35f * broad, 0.0f, 0.55f)));
		toward(&color, 196.0f, 186.0f, 174.0f, 0.42f * saddle * above(-banded, 0.10f, 0.40f));
		// The dark of the shoulder comes farther down, a pale band behind it
		{
			float back_edge = p.z - 0.052f - 0.25f * (p.y - 0.36f) + 0.018f * broad;

			toward(&color, 74.0f, 67.0f, 64.0f, 0.62f * above(back_edge, 0.012f, 0.030f) * above(0.215f - p.z, 0.0f, 0.05f) * above(p.y, 0.325f, 0.05f)
				* above(banded, -0.10f, 0.30f));
			toward(&color, 206.0f, 194.0f, 178.0f, 0.62f * above(0.013f - fabsf(back_edge + 0.012f), 0.0f, 0.014f) * above(p.y, 0.290f, 0.04f) * above(0.430f - p.y, 0.0f, 0.04f));
		}
		// The pale collar behind the cheeks, the throat
		collar = above(p.z, 0.222f, 0.030f) * above(0.452f - p.y + 0.02f * ragged, 0.0f, 0.040f);
		toward(&color, 214.0f, 204.0f, 190.0f, 0.80f * collar);
		toward(&color, 92.0f, 83.0f, 78.0f, 0.55f * collar * above(banded, 0.10f, 0.16f) * above(side, 0.030f, 0.02f));
		toward(&color, 214.0f, 200.0f, 182.0f, 0.75f * above(-n.y + 0.30f * ragged, 0.50f, 0.35f));
	}
	color = vector_scale(color, 1.0f + 0.12f * broad + 0.12f * ragged);
	if (of_leg)
	{
		float inside = -n.x * (p.x > 0.0f ? 1.0f : -1.0f);
		float low = above(0.290f - p.y + 0.02f * ragged, 0.0f, 0.07f);

		toward(&color, 196.0f, 180.0f, 161.0f, 0.85f * low);
		toward(&color, 216.0f, 205.0f, 189.0f, 0.70f * above(inside + 0.2f * ragged, 0.35f, 0.5f) * low);
		// A darker streak down the front of the forelegs, dusty feet
		if (front)
		{
			toward(&color, 116.0f, 98.0f, 84.0f, 0.55f * above(n.z + 0.3f * ragged, 0.70f, 0.4f) * above(0.225f - p.y, 0.0f, 0.04f) * above(p.y, 0.060f, 0.04f));
		}
		toward(&color, 158.0f, 140.0f, 123.0f, 0.55f * above(0.070f - p.y + 0.03f * ragged, 0.0f, 0.06f));
		// (dark between its toes, and its claws)
		if ((bone - BONE_LEGS) % LEG_BONES == LEG_TOES)
		{
			vector_t toes = animal->bones[bone].place;
			float across = fabsf(p.x - toes.x) / 0.0096f;
			float ahead = p.z - toes.z;
			float gap = fminf(across, fabsf(across - 1.0f));

			toward(&color, 58.0f, 47.0f, 41.0f, 0.75f * above(0.20f - gap, 0.0f, 0.20f) * above(ahead, 0.016f, 0.010f));
			toward(&color, 36.0f, 31.0f, 29.0f, 0.90f * above(ahead - (across < 1.0f ? 0.0425f : 0.0335f), 0.0f, 0.0020f) * above(0.020f - p.y, 0.0f, 0.006f));
		}
		toward(&color, 34.0f, 30.0f, 29.0f, above(-n.y, 0.75f, 0.2f) * above(0.012f - p.y, 0.0f, 0.006f));
		return vector_scale(color, 0.97f + 0.12f * ragged);
	}
	if (of_ear)
	{
		vector_t root = animal->bones[bone].place;
		float out = root.x > 0.0f ? 1.0f : -1.0f;
		float opening = vector_dot(n, vector_unit(vector_of(out * 0.50f, 0.0f, 0.87f)));
		float up = (p.y - root.y) / 0.052f;

		// Brown grey behind, darker to the edge, pale hair inside
		color = vector_of(132.0f, 112.0f, 96.0f);
		toward(&color, 66.0f, 56.0f, 50.0f, 0.75f * above(up + 0.2f * ragged, 0.60f, 0.50f));
		toward(&color, 196.0f, 180.0f, 162.0f, 0.85f * above(opening, 0.25f, 0.3f));
		toward(&color, 96.0f, 78.0f, 70.0f, 0.65f * above(opening, 0.80f, 0.2f) * above(0.55f - up, 0.0f, 0.4f));
		return color;
	}
	if (of_head)
	{
		vector_t head = animal->bones[BONE_HEAD].place;
		float y = (p.y - head.y) / HEAD_SIZE;
		float z = (p.z - head.z) / HEAD_SIZE;
		float muzzle = above(z, 0.092f, 0.030f);
		float eye = 1e9f;
		// (the edge of the grey mask: under the eye, up again to the ear)
		float mask = 0.0040f + 0.10f * fmaxf(z - 0.060f, 0.0f) + 0.16f * fmaxf(0.040f - z, 0.0f);

		// The forehead: grey, a little brown in its middle
		color = vector_scale(vector_of(128.0f, 118.0f, 111.0f), 1.0f + 0.16f * broad + 0.30f * ragged);
		toward(&color, 140.0f, 116.0f, 100.0f, 0.45f * above(0.012f - side, 0.0f, 0.012f) * above(n.y, 0.4f, 0.4f));
		// The nose's bridge buff
		toward(&color, 176.0f, 157.0f, 139.0f, 0.80f * muzzle);
		toward(&color, 132.0f, 112.0f, 98.0f, 0.45f * muzzle * above(0.007f - side, 0.0f, 0.006f) * above(n.y, 0.5f, 0.3f));
		// White cheeks, lips and chin
		toward(&color, 228.0f, 218.0f, 206.0f, 0.95f * above(mask - y + 0.007f * ragged, 0.0f, 0.009f));
		toward(&color, 224.0f, 214.0f, 202.0f, bone == BONE_JAW ? 0.9f : 0.0f);
		// A grey streak back from the eye's outer corner, down the cheek
		{
			vector_t from = vector_of(0.0f, 0.010f, 0.044f);
			vector_t to = vector_of(0.0f, -0.012f, 0.012f);
			vector_t at = vector_of(0.0f, y, z);
			vector_t along = vector_subtract(to, from);
			float t = number_clamp(vector_dot(vector_subtract(at, from), along) / vector_dot(along, along), 0.0f, 1.0f);
			float streak = vector_size(vector_subtract(at, vector_add(from, vector_scale(along, t))));

			toward(&color, 118.0f, 106.0f, 99.0f, 0.70f * above(0.0060f - streak + 0.005f * ragged, 0.0f, 0.007f) * above(side, 0.020f, 0.006f));
		}
		// The mouth's line, dark lips
		if (z > 0.060f)
		{
			float mouth = fabsf(y - (-0.0225f - 0.008f * (z - 0.056f)));

			toward(&color, 36.0f, 29.0f, 28.0f, 0.95f * above(0.0018f - mouth, 0.0f, 0.0014f));
		}
		for (int k = 0; k < 2; k++)
		{
			eye = fminf(eye, vector_size(vector_subtract(p, animal->eyes[k])));
		}
		// Pale over the brow, black lids
		toward(&color, 204.0f, 184.0f, 162.0f, 0.55f * above(0.0170f - eye, 0.0f, 0.006f) * above(n.y, 0.35f, 0.4f));
		toward(&color, 26.0f, 21.0f, 20.0f, 0.85f * above(0.0088f - eye, 0.0f, 0.0018f));
		// Its nose
		toward(&color, 34.0f, 30.0f, 31.0f, above(z, 0.1375f, 0.0020f) * above(y, -0.0065f, 0.002f));
		{
			float hole = vector_size(vector_of(side - 0.0054f, (y - 0.0005f) * 1.4f, 0.0f));

			toward(&color, 6.0f, 5.0f, 5.0f, above(z, 0.1415f, 0.002f) * fmaxf(above(0.0028f - hole, 0.0f, 0.0012f),
				0.7f * above(0.0005f - side, 0.0f, 0.0006f) * above(0.0f - y, 0.0f, 0.001f)));
		}
	}
	return color;
}

static bool wolf_tuft(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft)
{
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	float bright = 0.30f * color.x + 0.59f * color.y + 0.11f * color.z + 18.0f * (random_share(state) - 0.5f);

	tuft->strip = bright > 196.0f ? STRIP_WHITE : (bright > 160.0f ? STRIP_ORANGE : (bright > 122.0f ? STRIP_RED : (bright > 86.0f ? STRIP_RUST : STRIP_DARK)));
	// (flat along the back)
	tuft->rise = n.y > 0.5f ? 0.20f : 0.40f;
	tuft->size[0] = 0.0075f;
	tuft->size[1] = fur_length * 1.45f;
	if (bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6)
	{
		tuft->thick = bone == BONE_TAIL_1 ? 20000.0f : 34000.0f;
		tuft->size[1] = fur_length * 1.30f;
		tuft->rise = 0.34f;
		tuft->strip = p.y < 0.205f ? STRIP_TIP : tuft->strip;
		return true;
	}
	if (of_leg)
	{
		bool feathers = n.z < -0.25f && p.y > 0.21f;

		tuft->thick = feathers ? 20000.0f : 10000.0f;
		tuft->size[0] = 0.009f;
		return p.y > 0.225f;
	}
	if (bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT)
	{
		float out = bone == BONE_EAR_LEFT ? 1.0f : -1.0f;

		tuft->thick = 30000.0f;
		tuft->size[0] = 0.008f;
		tuft->size[1] = 0.017f;
		tuft->rise = 0.5f;
		tuft->strip = STRIP_CREAM;
		return vector_dot(n, vector_of(out * 0.50f, 0.0f, 0.87f)) > 0.45f && p.y < 0.546f && p.x * out < 0.036f;
	}
	if (bone == BONE_HEAD || bone == BONE_JAW)
	{
		tuft->thick = 42000.0f;
		tuft->size[0] = 0.013f;
		tuft->size[1] = 0.030f;
		tuft->rise = 0.42f;
		return p.z < 0.306f && p.y < 0.492f && fabsf(p.x) > 0.022f;
	}
	if (bone == BONE_NECK_1 || bone == BONE_NECK_2 || p.z > 0.12f)
	{
		tuft->thick = 34000.0f;
		return true;
	}
	tuft->thick = 24000.0f;
	return true;
}

const animal_kind_t animal_wolf = {
	.name = "wolf",
	.settings = "step_meters = 0.45\nmaximum_slope_degrees = 45\nsight_meters = 60\njump_up_meters = 1.3\njump_down_meters = 2.2\nleap_over_meters = 1.0\nacceleration = 7\n",
	.bones = wolf_bones, .flesh = wolf_flesh, .color = wolf_color, .tuft = wolf_tuft, .moves = wolf_moves,
	.cell_meters = 0.0052f, .size = WOLF_SIZE,
	.eye_meters = 0.0108f, .eye_shown = 0.0019f, .eye_from = { 0.004f, 0.012f, 0.040f }, .eye_out = { 0.66f, 0.15f, 0.735f }, .eye_tilt = 0.46f, .eye_open = 0.95f, .pupil = { 0.15f, 0.15f },
	.iris = { { 158.0f, 108.0f, 30.0f }, { 226.0f, 184.0f, 84.0f } }, .lids = { 40.0f, 33.0f, 31.0f },
	.nose_z = 0.4490f, .nose_y = 0.4685f, .whiskers = { 0.0175f, 0.4650f, 0.410f }, .whiskers_meters = 0.050f,
	.strips = {
		{ { 112.0f, 102.0f, 94.0f }, { 164.0f, 150.0f, 138.0f } }, { { 78.0f, 70.0f, 66.0f }, { 128.0f, 116.0f, 107.0f } },
		{ { 38.0f, 34.0f, 33.0f }, { 84.0f, 75.0f, 71.0f } }, { { 200.0f, 188.0f, 174.0f }, { 238.0f, 230.0f, 220.0f } },
		{ { 176.0f, 156.0f, 136.0f }, { 214.0f, 198.0f, 178.0f } }, { { 160.0f, 142.0f, 124.0f }, { 202.0f, 184.0f, 164.0f } },
		{ { 28.0f, 25.0f, 24.0f }, { 58.0f, 51.0f, 48.0f } }, { { 30.0f, 26.0f, 25.0f }, { 54.0f, 46.0f, 43.0f } } }
};
