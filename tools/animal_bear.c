// The brown bear: its bones, flesh and coat (its clips: animal_move.c).
// After two pictures and films of bears walking, running and standing up.
// Drawn as high as the fox (animal_kind.h, size).

#include <stdio.h>

#include "animal_kind.h"

#define BEAR_SIZE 2.35f                    // about 1.05 m at the hump
#define HEAD_SIZE 1.12f                    // its head and ears against the numbers below

static void bear_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	// (on its soles: its wrists and heels near the ground)
	static const float front_joints[LEG_BONES][3] = { { 0.045f, 0.350f, 0.100f }, { 0.066f, 0.268f, 0.142f }, { 0.070f, 0.190f, 0.090f },
		{ 0.068f, 0.062f, 0.100f }, { 0.068f, 0.024f, 0.126f } };
	static const float hind_joints[LEG_BONES][3] = { { 0.040f, 0.325f, -0.180f }, { 0.062f, 0.285f, -0.190f }, { 0.074f, 0.176f, -0.134f },
		{ 0.064f, 0.060f, -0.216f }, { 0.066f, 0.022f, -0.152f } };

	bone_set(animal, BONE_ROOT, "root", -1, 0.0f, 0.0f, 0.0f);
	bone_set(animal, BONE_PELVIS, "pelvis", BONE_ROOT, 0.0f, 0.340f, -0.178f);
	bone_set(animal, BONE_SPINE_1, "spine_1", BONE_PELVIS, 0.0f, 0.348f, -0.108f);
	bone_set(animal, BONE_SPINE_2, "spine_2", BONE_SPINE_1, 0.0f, 0.348f, -0.032f);
	bone_set(animal, BONE_CHEST, "chest", BONE_SPINE_2, 0.0f, 0.348f, 0.042f);
	bone_set(animal, BONE_NECK_1, "neck_1", BONE_CHEST, 0.0f, 0.346f, 0.138f);
	bone_set(animal, BONE_NECK_2, "neck_2", BONE_NECK_1, 0.0f, 0.348f, 0.200f);
	bone_set(animal, BONE_HEAD, "head", BONE_NECK_2, 0.0f, 0.346f, 0.262f);
	bone_set(animal, BONE_JAW, "jaw", BONE_HEAD, 0.0f, 0.346f - 0.018f * HEAD_SIZE, 0.262f + 0.024f * HEAD_SIZE);
	bone_set(animal, BONE_EAR_LEFT, "ear_left", BONE_HEAD, 0.045f * HEAD_SIZE, 0.346f + 0.053f * HEAD_SIZE, 0.256f);
	bone_set(animal, BONE_EAR_RIGHT, "ear_right", BONE_HEAD, -0.045f * HEAD_SIZE, 0.346f + 0.053f * HEAD_SIZE, 0.256f);
	for (int k = 0; k < 6; k++)
	{
		bone_set(animal, BONE_TAIL_1 + k, tail_names[k], k == 0 ? BONE_PELVIS : BONE_TAIL_1 + k - 1, 0.0f, 0.345f - 0.009f * (float)k, -0.296f - 0.004f * (float)k);
	}
	leg_bones_set(animal, front_joints, hind_joints);
}

static void bear_head(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	vector_t head = b[BONE_HEAD].place;
	int first = flesh->count;

	// A wide round skull, a step down to a long muzzle
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.018f, 0.000f), 0.056f, moved(head, 0.0f, 0.019f, 0.030f), 0.049f, 1.10f), 0.015f, 0.0f, 0.1f, -1.0f, 0.86f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.014f, 0.044f), 0.0350f, moved(head, 0.0f, 0.000f, 0.088f), 0.0265f, 0.96f), 0.006f, 0.0f, 0.1f, -1.0f, 0.92f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.000f, 0.084f), 0.0265f, moved(head, 0.0f, -0.007f, 0.124f), 0.0195f, 1.00f), 0.0032f, 0.0f, 0.1f, -1.0f, 0.94f);
	cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.0025f, 0.1370f), 0.0098f, moved(head, 0.0f, -0.0015f, 0.1410f), 0.0084f, 1.35f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;
		cone_t *cone;

		// The brow, the cheek, the ruff round its face, the lip
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.025f, 0.033f, 0.034f), 0.0160f, moved(head, x * 0.018f, 0.030f, 0.050f), 0.0125f, 1.0f), 0.007f, x * 0.3f, 0.2f, -1.0f, 0.90f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.034f, -0.006f, 0.008f), 0.0380f, moved(head, x * 0.012f, -0.006f, 0.082f), 0.0210f, 1.0f), 0.013f, x * 0.35f, -0.35f, -1.0f, 0.82f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.040f, -0.012f, -0.014f), 0.0390f, moved(head, x * 0.038f, -0.008f, 0.012f), 0.0330f, 1.0f), 0.026f, x * 0.55f, -0.50f, -1.0f, 0.72f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.0105f, -0.011f, 0.088f), 0.0150f, moved(head, x * 0.0070f, -0.0150f, 0.124f), 0.0120f, 1.0f), 0.0034f, 0.0f, -0.2f, -1.0f, 0.92f);
		// Its ears: small, round, thick
		cone = cone_add(flesh, ear, moved(b[ear].place, x * -0.004f, -0.014f, 0.002f), 0.0215f, moved(b[ear].place, x * 0.010f, 0.026f, -0.002f), 0.0110f, x * 2.2f);
		cone->ear = true;
		furred(cone, 0.0100f, x * 0.2f, 1.0f, -0.2f, 0.80f);
	}
	furred(cone_add(flesh, BONE_JAW, moved(b[BONE_JAW].place, 0.0f, -0.004f, 0.0f), 0.0260f, moved(b[BONE_JAW].place, 0.0f, -0.0105f, 0.090f), 0.0120f, 0.95f), 0.0050f, 0.0f, -0.4f, -1.0f, 0.88f);
	for (int k = first; k < flesh->count; k++)
	{
		cone_t *cone = &flesh->cones[k];

		cone->from = vector_add(head, vector_scale(vector_subtract(cone->from, head), HEAD_SIZE));
		cone->to = vector_add(head, vector_scale(vector_subtract(cone->to, head), HEAD_SIZE));
		cone->from_radius *= HEAD_SIZE;
		cone->to_radius *= HEAD_SIZE;
	}
}

static void bear_flesh(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;

	// The trunk: a barrel, as deep behind as before, the belly low
	furred(cone_add(flesh, BONE_PELVIS, moved(b[BONE_PELVIS].place, 0.0f, -0.052f, -0.018f), 0.116f, moved(b[BONE_PELVIS].place, 0.0f, -0.050f, 0.040f), 0.126f, 0.94f), 0.034f, 0.0f, -0.35f, -1.0f, 0.78f);
	furred(cone_add(flesh, BONE_SPINE_1, moved(b[BONE_SPINE_1].place, 0.0f, -0.052f, 0.000f), 0.129f, moved(b[BONE_SPINE_1].place, 0.0f, -0.056f, 0.056f), 0.132f, 0.97f), 0.034f, 0.0f, -0.45f, -1.0f, 0.78f);
	furred(cone_add(flesh, BONE_SPINE_2, moved(b[BONE_SPINE_2].place, 0.0f, -0.056f, 0.000f), 0.132f, moved(b[BONE_SPINE_2].place, 0.0f, -0.054f, 0.052f), 0.129f, 0.93f), 0.034f, 0.0f, -0.50f, -1.0f, 0.78f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.052f, 0.002f), 0.127f, moved(b[BONE_CHEST].place, 0.0f, -0.050f, 0.062f), 0.116f, 0.90f), 0.034f, 0.0f, -0.50f, -1.0f, 0.78f);
	// The hump over its shoulders
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, 0.022f, 0.026f), 0.072f, moved(b[BONE_CHEST].place, 0.0f, 0.034f, 0.072f), 0.070f, 0.92f), 0.036f, 0.0f, 0.0f, -1.0f, 0.76f);
	// Its neck, as thick as its head
	furred(cone_add(flesh, BONE_NECK_1, moved(b[BONE_NECK_1].place, 0.0f, -0.026f, -0.026f), 0.105f, moved(b[BONE_NECK_2].place, 0.0f, -0.018f, -0.006f), 0.087f, 0.92f), 0.036f, 0.0f, -0.60f, -1.0f, 0.74f);
	furred(cone_add(flesh, BONE_NECK_2, moved(b[BONE_NECK_2].place, 0.0f, -0.016f, -0.004f), 0.086f, moved(b[BONE_HEAD].place, 0.0f, -0.002f, -0.016f), 0.068f, 0.98f), 0.032f, 0.0f, -0.55f, -1.0f, 0.76f);
	bear_head(animal, flesh);
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, -0.010f, -0.004f);
		cone_t *cone = cone_add(flesh, BONE_TAIL_1 + k, b[BONE_TAIL_1 + k].place, 0.0170f - 0.0014f * (float)k, end, 0.0156f - 0.0014f * (float)k, 1.1f);

		cone->chained = true;
		furred(cone, 0.020f, 0.0f, -1.0f, -0.4f, 0.80f);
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
			furred(cone_add(flesh, leg_bone(leg, LEG_BLADE), moved(blade, x * 0.006f, -0.030f, 0.0f), 0.060f, moved(upper, x * -0.004f, 0.006f, -0.016f), 0.074f, 0.72f), 0.032f, 0.0f, -0.9f, -0.8f, 0.78f);
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.003f, 0.0f, -0.016f), 0.073f, moved(lower, 0.0f, 0.004f, 0.006f), 0.057f, 0.80f), 0.028f, 0.0f, -1.0f, -0.4f, 0.80f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, 0.006f), 0.0550f, foot, 0.0400f, 0.88f), 0.022f, 0.0f, -1.0f, -0.35f, 0.82f);
		}
		else
		{
			furred(cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.006f, -0.014f, 0.004f), 0.098f, moved(lower, x * -0.003f, 0.014f, -0.012f), 0.070f, 0.72f), 0.032f, 0.0f, -1.0f, -0.6f, 0.80f);
			furred(cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, -0.012f), 0.0640f, moved(foot, 0.0f, 0.006f, 0.008f), 0.0410f, 0.82f), 0.023f, 0.0f, -1.0f, -0.4f, 0.82f);
		}
		// Its foot, flat on the ground from the heel on, five toes, their claws
		furred(cone_add(flesh, leg_bone(leg, LEG_FOOT), moved(foot, 0.0f, is_front ? 0.000f : -0.020f, is_front ? 0.004f : 0.002f), is_front ? 0.0385f : 0.0360f, moved(toes, 0.0f, 0.010f, 0.0f), 0.0310f, 1.08f), 0.012f, 0.0f, -0.6f, 0.8f, 0.86f);
		furred(cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, 0.0f, 0.003f, -0.004f), 0.0265f, moved(toes, 0.0f, -0.001f, 0.012f), 0.0220f, 1.55f), 0.007f, 0.0f, -0.4f, 1.0f, 0.88f);
		for (int k = 0; k < 5; k++)
		{
			float out = ((float)k - 2.0f) * 0.0148f;
			float ahead = 0.034f - 0.0022f * (float)((k - 2) * (k - 2));

			furred(cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out * 0.85f, -0.006f, 0.012f), 0.0120f, moved(toes, out, -0.0095f, ahead), 0.0108f, 0.95f), 0.0050f, 0.0f, -0.3f, 1.0f, 0.88f);
			cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, out, -0.0050f, ahead + 0.006f), 0.0068f, moved(toes, out * 1.04f, -0.0175f, ahead + (is_front ? 0.030f : 0.023f)), 0.0042f, 0.85f);
		}
	}
}

// Brown (sRGB, 0 to 255): the long hairs' tips pale over the back and the
// hump, the legs near black, the muzzle tan
static vector_t bear_color(const animal_t *animal, vector_t p, vector_t n, int bone)
{
	vector_t color = vector_of(108.0f, 78.0f, 53.0f);
	float ragged = (noise_at(p, 90.0f) - 0.5f) + 0.6f * (noise_at(p, 230.0f) - 0.5f);
	float broad = noise_at(p, 16.0f) - 0.5f;
	// (its coat parts in folds down its sides)
	float folds = noise_at(vector_of(p.x * 0.5f, p.y * 0.30f, p.z * 1.4f), 42.0f) - 0.5f + 0.4f * ragged;
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	bool of_head = bone == BONE_HEAD || bone == BONE_JAW;
	bool of_ear = bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT;
	int part = of_leg ? (bone - BONE_LEGS) % LEG_BONES : -1;
	float side = fabsf(p.x);

	if (of_ear)
	{
		float out = animal->bones[bone].place.x > 0.0f ? 1.0f : -1.0f;
		float opening = vector_dot(n, vector_unit(vector_of(out * 0.50f, 0.0f, 0.87f)));

		color = vector_scale(vector_of(84.0f, 56.0f, 36.0f), 1.0f + 0.20f * ragged);
		toward(&color, 128.0f, 94.0f, 62.0f, 0.55f * above(p.y - animal->bones[bone].place.y, 0.018f, 0.012f));
		toward(&color, 58.0f, 40.0f, 29.0f, 0.70f * above(opening, 0.45f, 0.3f));
		return color;
	}
	if (of_head)
	{
		vector_t head = animal->bones[BONE_HEAD].place;
		float y = (p.y - head.y) / HEAD_SIZE;
		float z = (p.z - head.z) / HEAD_SIZE;
		float muzzle = above(z + 0.35f * fmaxf(-y, 0.0f) + 0.006f * ragged, 0.072f, 0.030f);
		float eye = 1e9f;

		color = vector_scale(vector_of(118.0f, 88.0f, 61.0f), 1.0f + 0.14f * broad + 0.26f * ragged);
		toward(&color, 142.0f, 110.0f, 77.0f, 0.55f * above(n.y + 0.3f * ragged, 0.45f, 0.5f) * (1.0f - muzzle));
		// Darker round its eyes and under them
		for (int k = 0; k < 2; k++)
		{
			eye = fminf(eye, vector_size(vector_subtract(p, animal->eyes[k])));
		}
		toward(&color, 74.0f, 49.0f, 33.0f, 0.50f * above(0.024f - eye + 0.006f * ragged, 0.0f, 0.016f));
		toward(&color, 158.0f, 122.0f, 84.0f, 0.90f * muzzle);
		toward(&color, 128.0f, 94.0f, 64.0f, 0.50f * muzzle * above(n.y, 0.55f, 0.3f));
		toward(&color, 86.0f, 60.0f, 42.0f, bone == BONE_JAW ? 0.55f * above(0.070f - z, 0.0f, 0.03f) : 0.0f);
		toward(&color, 30.0f, 23.0f, 20.0f, 0.90f * above(0.0098f - eye + 0.0006f * ragged, 0.0f, 0.0020f));
		// The mouth's line, dark lips
		if (z > 0.060f)
		{
			float mouth = fabsf(y - (-0.0225f - 0.020f * (z - 0.060f)));

			toward(&color, 42.0f, 32.0f, 28.0f, 0.85f * above(0.0019f - mouth, 0.0f, 0.0018f));
		}
		// Its nose
		toward(&color, 34.0f, 30.0f, 30.0f, above(z, 0.1335f, 0.0030f) * above(1.0f - vector_size(vector_of(side / HEAD_SIZE / 0.0170f, (y + 0.0010f) / 0.0130f, 0.0f)), 0.0f, 0.16f));
		{
			float hole = vector_size(vector_of(side / HEAD_SIZE - 0.0076f, (y + 0.0010f) * 1.3f, 0.0f));

			toward(&color, 7.0f, 6.0f, 6.0f, above(z, 0.1370f, 0.002f) * above(0.0038f - hole, 0.0f, 0.0014f));
		}
		return color;
	}
	{
		float high = above(p.y + 0.030f * broad + 0.016f * ragged, 0.325f, 0.14f);
		float low = above(0.215f - p.y + 0.030f * ragged, 0.0f, 0.13f);

		toward(&color, 138.0f, 106.0f, 73.0f, 0.75f * high);
		toward(&color, 180.0f, 147.0f, 107.0f, 0.42f * high * above(folds, 0.02f, 0.35f));
		toward(&color, 72.0f, 47.0f, 30.0f, 0.55f * above(-folds, 0.06f, 0.30f));
		toward(&color, 76.0f, 50.0f, 33.0f, 0.75f * low);
		// The chest, under the neck, the belly: dark
		toward(&color, 66.0f, 44.0f, 30.0f, 0.60f * above(-n.y + 0.3f * ragged, 0.35f, 0.5f));
	}
	color = vector_scale(color, 1.0f + 0.14f * broad + 0.16f * ragged);
	if (of_leg)
	{
		toward(&color, 58.0f, 39.0f, 27.0f, 0.88f * above(0.235f - p.y + 0.02f * ragged, 0.0f, 0.11f));
		if (part == LEG_TOES && p.z - animal->bones[bone].place.z > 0.0480f - 0.009f * number_clamp(fabsf(p.x - animal->bones[bone].place.x) / 0.03f, 0.0f, 1.0f))
		{
			// (claws: horn, paler to their ends)
			color = vector_of(66.0f, 54.0f, 45.0f);
			toward(&color, 138.0f, 120.0f, 100.0f, above(0.014f - p.y, 0.0f, 0.016f));
			return color;
		}
		toward(&color, 36.0f, 30.0f, 28.0f, above(-n.y, 0.75f, 0.2f) * above(0.012f - p.y, 0.0f, 0.006f));
	}
	return color;
}

static bool bear_tuft(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft)
{
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	float bright = 0.30f * color.x + 0.59f * color.y + 0.11f * color.z + 14.0f * (random_share(state) - 0.5f);

	tuft->strip = bright > 134.0f ? STRIP_WHITE : (bright > 108.0f ? STRIP_ORANGE : (bright > 80.0f ? STRIP_RED : (bright > 56.0f ? STRIP_RUST : STRIP_DARK)));
	tuft->rise = n.y > 0.5f ? 0.20f : 0.34f;
	tuft->size[0] = 0.0085f;
	tuft->size[1] = fur_length * 1.35f;
	if (of_leg)
	{
		tuft->thick = p.y > 0.12f ? 17000.0f : 12000.0f;
		return p.y > 0.065f;
	}
	if (bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT)
	{
		tuft->thick = 26000.0f;
		tuft->size[0] = 0.006f;
		tuft->size[1] = 0.014f;
		return true;
	}
	if (bone == BONE_HEAD || bone == BONE_JAW)
	{
		tuft->thick = 30000.0f;
		tuft->size[0] = 0.0075f;
		tuft->size[1] = fur_length * 1.25f;
		return p.z < 0.290f && fur_length > 0.012f;
	}
	tuft->thick = 17000.0f;
	return true;
}

const animal_kind_t animal_bear = {
	.name = "bear",
	.settings = "step_meters = 0.45\nmaximum_slope_degrees = 45\nsight_meters = 40\nsight_degrees = 220\njump_up_meters = 0.9\njump_down_meters = 2.0\nleap_over_meters = 0.8\nacceleration = 5\n",
	.bones = bear_bones, .flesh = bear_flesh, .color = bear_color, .tuft = bear_tuft, .moves = bear_moves,
	.cell_meters = 0.0056f, .size = BEAR_SIZE,
	.eye_meters = 0.0082f, .eye_shown = 0.0023f, .eye_from = { 0.010f, 0.020f, 0.048f }, .eye_out = { 0.58f, 0.14f, 0.80f }, .eye_tilt = 0.25f, .eye_open = 0.88f, .pupil = { 0.17f, 0.17f },
	.iris = { { 58.0f, 36.0f, 20.0f }, { 116.0f, 74.0f, 38.0f } }, .lids = { 70.0f, 48.0f, 34.0f },
	.mouth_z = 0.060f * HEAD_SIZE, .mouth_y = -0.0225f * HEAD_SIZE, .mouth_slope = -0.020f, .teeth_meters = 0.0125f,
	.nose_z = 0.4180f, .nose_y = 0.3340f, .whiskers = { 0.0195f, 0.3280f, 0.385f }, .whiskers_meters = 0.026f,
	.strips = {
		{ { 90.0f, 65.0f, 45.0f }, { 132.0f, 98.0f, 68.0f } }, { { 66.0f, 44.0f, 29.0f }, { 104.0f, 71.0f, 46.0f } },
		{ { 40.0f, 27.0f, 20.0f }, { 70.0f, 47.0f, 32.0f } }, { { 152.0f, 120.0f, 85.0f }, { 198.0f, 165.0f, 123.0f } },
		{ { 122.0f, 90.0f, 58.0f }, { 166.0f, 128.0f, 88.0f } }, { { 120.0f, 90.0f, 61.0f }, { 164.0f, 129.0f, 91.0f } },
		{ { 40.0f, 27.0f, 20.0f }, { 70.0f, 47.0f, 32.0f } }, { { 40.0f, 32.0f, 28.0f }, { 66.0f, 54.0f, 46.0f } } }
};
