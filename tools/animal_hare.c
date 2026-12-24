// The brown hare, for the animal maker (animal_kind.h): sitting as it does,
// its long hind feet flat on the ground, its back round, its ears up. Its
// clips are in animal_move.c (hare_moves).

#include "animal_kind.h"

static void hare_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	static const float tail[6][2] = { { 0.196f, -0.196f }, { 0.200f, -0.210f }, { 0.207f, -0.223f }, { 0.216f, -0.234f }, { 0.226f, -0.243f }, { 0.236f, -0.250f } };
	// (its left legs: x, y, z of each joint)
	static const float front[LEG_BONES][3] = { { 0.020f, 0.250f, 0.066f }, { 0.034f, 0.188f, 0.116f }, { 0.037f, 0.136f, 0.062f },
		{ 0.030f, 0.038f, 0.088f }, { 0.030f, 0.011f, 0.096f } };
	static const float hind[LEG_BONES][3] = { { 0.018f, 0.206f, -0.138f }, { 0.042f, 0.184f, -0.134f }, { 0.062f, 0.113f, -0.044f },
		{ 0.052f, 0.030f, -0.172f }, { 0.050f, 0.012f, -0.058f } };

	bone_set(animal, BONE_ROOT, "root", -1, 0.0f, 0.0f, 0.0f);
	bone_set(animal, BONE_PELVIS, "pelvis", BONE_ROOT, 0.0f, 0.196f, -0.140f);
	bone_set(animal, BONE_SPINE_1, "spine_1", BONE_PELVIS, 0.0f, 0.232f, -0.082f);
	bone_set(animal, BONE_SPINE_2, "spine_2", BONE_SPINE_1, 0.0f, 0.240f, -0.012f);
	bone_set(animal, BONE_CHEST, "chest", BONE_SPINE_2, 0.0f, 0.224f, 0.058f);
	bone_set(animal, BONE_NECK_1, "neck_1", BONE_CHEST, 0.0f, 0.236f, 0.128f);
	bone_set(animal, BONE_NECK_2, "neck_2", BONE_NECK_1, 0.0f, 0.270f, 0.158f);
	bone_set(animal, BONE_HEAD, "head", BONE_NECK_2, 0.0f, 0.305f, 0.180f);
	bone_set(animal, BONE_JAW, "jaw", BONE_HEAD, 0.0f, 0.291f, 0.200f);
	bone_set(animal, BONE_EAR_LEFT, "ear_left", BONE_HEAD, 0.0130f, 0.330f, 0.166f);
	bone_set(animal, BONE_EAR_RIGHT, "ear_right", BONE_HEAD, -0.0130f, 0.330f, 0.166f);
	for (int k = 0; k < 6; k++)
	{
		bone_set(animal, BONE_TAIL_1 + k, tail_names[k], k == 0 ? BONE_PELVIS : BONE_TAIL_1 + k - 1, 0.0f, tail[k][0], tail[k][1]);
	}
	leg_bones_set(animal, front, hind);
}

static void hare_head(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	vector_t head = b[BONE_HEAD].place;
	vector_t jaw = b[BONE_JAW].place;

	// The skull, narrow; the long blunt face
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.010f, -0.004f), 0.0290f, moved(head, 0.0f, 0.011f, 0.022f), 0.0265f, 0.92f), 0.0075f, 0.0f, 0.1f, -1.0f, 0.86f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.007f, 0.026f), 0.0250f, moved(head, 0.0f, -0.004f, 0.061f), 0.0138f, 0.82f), 0.0045f, 0.0f, 0.1f, -1.0f, 0.90f);
	// Its nose, split
	cone_add(flesh, BONE_HEAD, moved(head, 0.0f, -0.0010f, 0.0725f), 0.0050f, moved(head, 0.0f, -0.0050f, 0.0735f), 0.0042f, 1.10f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;
		cone_t *cone;

		// The brow over the big eye, the cheek, the full upper lip
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.013f, 0.020f, 0.012f), 0.0110f, moved(head, x * 0.012f, 0.019f, 0.032f), 0.0100f, 1.0f), 0.0035f, x * 0.3f, 0.2f, -1.0f, 0.88f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.014f, -0.006f, 0.004f), 0.0215f, moved(head, x * 0.008f, -0.007f, 0.040f), 0.0145f, 1.0f), 0.0085f, x * 0.35f, -0.35f, -1.0f, 0.80f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.0060f, -0.007f, 0.046f), 0.0105f, moved(head, x * 0.0045f, -0.0105f, 0.0610f), 0.0078f, 1.0f), 0.0030f, 0.0f, -0.2f, -1.0f, 0.90f);
		cone = cone_add(flesh, ear, moved(b[ear].place, x * -0.001f, -0.010f, 0.002f), 0.0180f, moved(b[ear].place, x * 0.014f, 0.126f, -0.030f), 0.0062f, x);
		cone->ear = true;
		furred(cone, 0.0026f, x * 0.1f, 1.0f, -0.1f, 0.90f);
	}
	furred(cone_add(flesh, BONE_JAW, jaw, 0.0130f, moved(jaw, 0.0f, -0.0055f, 0.0360f), 0.0060f, 1.0f), 0.0040f, 0.0f, -0.3f, -1.0f, 0.86f);
}

static void hare_flesh(const animal_t *animal, flesh_t *flesh)
{
	static const float tail_radius[7] = { 0.010f, 0.012f, 0.0135f, 0.014f, 0.0135f, 0.011f, 0.006f };
	const animal_bone_t *b = animal->bones;

	// The trunk: deep and round behind, slim before
	furred(cone_add(flesh, BONE_PELVIS, moved(b[BONE_PELVIS].place, 0.0f, -0.014f, -0.018f), 0.053f, moved(b[BONE_PELVIS].place, 0.0f, 0.004f, 0.030f), 0.060f, 0.88f), 0.017f, 0.0f, -0.35f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_1, moved(b[BONE_SPINE_1].place, 0.0f, -0.028f, 0.000f), 0.063f, moved(b[BONE_SPINE_1].place, 0.0f, -0.028f, 0.050f), 0.063f, 0.88f), 0.018f, 0.0f, -0.30f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_2, moved(b[BONE_SPINE_2].place, 0.0f, -0.034f, 0.000f), 0.061f, moved(b[BONE_SPINE_2].place, 0.0f, -0.040f, 0.050f), 0.058f, 0.86f), 0.018f, 0.0f, -0.35f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.030f, 0.000f), 0.055f, moved(b[BONE_CHEST].place, 0.0f, -0.024f, 0.060f), 0.046f, 0.82f), 0.016f, 0.0f, -0.10f, -1.0f, 0.86f);
	furred(cone_add(flesh, BONE_NECK_1, moved(b[BONE_NECK_1].place, 0.0f, -0.012f, -0.010f), 0.043f, moved(b[BONE_NECK_2].place, 0.0f, -0.006f, 0.0f), 0.034f, 0.90f), 0.015f, 0.0f, -0.05f, -1.0f, 0.86f);
	furred(cone_add(flesh, BONE_NECK_2, moved(b[BONE_NECK_2].place, 0.0f, -0.006f, 0.0f), 0.034f, moved(b[BONE_HEAD].place, 0.0f, -0.004f, -0.004f), 0.028f, 0.95f), 0.014f, 0.0f, -0.40f, -1.0f, 0.80f);
	hare_head(animal, flesh);
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, 0.012f, -0.006f);
		vector_t along = vector_subtract(end, b[BONE_TAIL_1 + k].place);

		furred(cone_add(flesh, BONE_TAIL_1 + k, b[BONE_TAIL_1 + k].place, tail_radius[k], end, tail_radius[k + 1], 0.95f), 0.016f, along.x, along.y, along.z, 0.60f);
	}
	for (int leg = 0; leg < LEG_COUNT; leg++)
	{
		bool front = leg == LEG_FRONT_LEFT || leg == LEG_FRONT_RIGHT;
		float x = leg == LEG_FRONT_LEFT || leg == LEG_HIND_LEFT ? 1.0f : -1.0f;
		int blade_bone = leg_bone(leg, LEG_BLADE);
		int upper_bone = leg_bone(leg, LEG_UPPER);
		int lower_bone = leg_bone(leg, LEG_LOWER);
		int foot_bone = leg_bone(leg, LEG_FOOT);
		int toe_bone = leg_bone(leg, LEG_TOES);
		vector_t blade = b[blade_bone].place;
		vector_t upper = b[upper_bone].place;
		vector_t lower = b[lower_bone].place;
		vector_t foot = b[foot_bone].place;
		vector_t toes = b[toe_bone].place;

		if (front)
		{
			furred(cone_add(flesh, blade_bone, moved(blade, 0.0f, -0.020f, 0.0f), 0.018f, moved(upper, x * -0.004f, 0.004f, -0.006f), 0.026f, 0.72f), 0.016f, 0.0f, -0.8f, -1.0f, 0.80f);
			furred(cone_add(flesh, upper_bone, moved(upper, x * -0.003f, 0.0f, -0.005f), 0.026f, moved(lower, 0.0f, 0.006f, 0.003f), 0.0185f, 0.75f), 0.012f, 0.0f, -1.0f, -0.5f, 0.82f);
			furred(cone_add(flesh, lower_bone, moved(lower, 0.0f, 0.0f, 0.003f), 0.0165f, foot, 0.0100f, 0.88f), 0.0055f, 0.0f, -1.0f, -0.2f, 0.88f);
			furred(cone_add(flesh, foot_bone, foot, 0.0102f, moved(toes, 0.0f, 0.001f, 0.0f), 0.0100f, 1.0f), 0.0045f, 0.0f, -1.0f, 0.2f, 0.88f);
		}
		else
		{
			// Its haunch, the great muscle of it
			furred(cone_add(flesh, upper_bone, moved(upper, x * -0.006f, -0.010f, 0.002f), 0.051f, moved(lower, x * -0.006f, 0.014f, -0.014f), 0.034f, 0.60f), 0.016f, 0.0f, -0.8f, -1.0f, 0.80f);
			furred(cone_add(flesh, lower_bone, moved(lower, x * -0.002f, 0.0f, -0.008f), 0.0265f, vector_mix(lower, foot, 0.60f), 0.0165f, 0.78f), 0.011f, 0.0f, -0.6f, -1.0f, 0.84f);
			furred(cone_add(flesh, lower_bone, vector_mix(lower, foot, 0.55f), 0.0165f, foot, 0.0120f, 0.9f), 0.0065f, 0.0f, -0.6f, -1.0f, 0.86f);
			furred(cone_add(flesh, foot_bone, moved(foot, 0.0f, -0.010f, 0.000f), 0.0130f, moved(toes, 0.0f, 0.001f, -0.004f), 0.0110f, 1.15f), 0.0060f, 0.0f, -0.3f, 1.0f, 0.86f);
		}
		// Its toes, long and furred, the middle ones ahead
		for (int k = 0; k < 4; k++)
		{
			float out = ((float)k - 1.5f) * (front ? 0.0056f : 0.0066f);
			float ahead = (k == 1 || k == 2 ? 0.024f : 0.017f) * (front ? 0.80f : 1.15f);

			furred(cone_add(flesh, toe_bone, moved(toes, out * 0.7f, -0.002f, 0.000f), 0.0068f, moved(toes, out, -0.0050f, ahead), 0.0056f, 0.9f), 0.0040f, 0.0f, -0.3f, 1.0f, 0.86f);
		}
	}
}

// Its coat: yellow brown ticked with black, russet at the neck, the chest
// and the legs, white under, black tips to its ears, its tail black over
// white
static vector_t hare_color(const animal_t *animal, vector_t p, vector_t n, int bone)
{
	vector_t color = vector_of(166.0f, 124.0f, 80.0f);
	float ragged = (noise_at(p, 120.0f) - 0.5f) + 0.6f * (noise_at(p, 300.0f) - 0.5f);
	float ticked = noise_at(vector_of(p.x, p.y, p.z * 0.45f), 330.0f);
	float broad = noise_at(p, 30.0f) - 0.5f;
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	bool of_tail = bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6;
	bool of_head = bone == BONE_HEAD || bone == BONE_JAW;
	bool of_ear = bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT;
	float side = fabsf(p.x);

	color = vector_scale(color, 1.0f + 0.14f * broad + 0.10f * ragged);
	if (of_tail)
	{
		// (it stands up: its back is ahead)
		toward(&color, 238.0f, 233.0f, 222.0f, above(-n.z + 0.7f * side / 0.014f + 0.2f * ragged, -0.10f, 0.35f));
		toward(&color, 34.0f, 28.0f, 25.0f, above(n.y + n.z - 1.2f * side / 0.014f + 0.2f * ragged, 0.05f, 0.35f));
		return color;
	}
	if (!of_leg && !of_head && !of_ear)
	{
		float over = above(n.y + 0.3f * ragged, 0.30f, 0.9f);

		// Darker along the back, ticked; greyer on the rump; russet flanks
		toward(&color, 118.0f, 86.0f, 56.0f, 0.55f * over);
		toward(&color, 134.0f, 118.0f, 98.0f, 0.45f * over * above(-0.10f - p.z, 0.0f, 0.08f));
		toward(&color, 184.0f, 132.0f, 82.0f, 0.55f * above(0.205f - p.y + 0.02f * ragged, 0.0f, 0.05f));
		toward(&color, 176.0f, 116.0f, 70.0f, 0.75f * above(p.z, 0.105f, 0.05f) * above(0.70f - n.y, 0.0f, 0.6f));
		toward(&color, 44.0f, 34.0f, 27.0f, 0.75f * over * above(ticked, 0.60f, 0.20f));
		toward(&color, 214.0f, 178.0f, 130.0f, 0.40f * above(0.36f - ticked, 0.0f, 0.18f));
		toward(&color, 240.0f, 235.0f, 224.0f, above(-n.y + 0.25f * ragged, 0.62f, 0.25f) * above(0.115f - p.z, 0.0f, 0.03f));
		return color;
	}
	if (of_leg)
	{
		float inside = -n.x * (p.x > 0.0f ? 1.0f : -1.0f);

		toward(&color, 182.0f, 128.0f, 78.0f, 0.70f * above(0.20f - p.y, 0.0f, 0.06f));
		toward(&color, 60.0f, 46.0f, 36.0f, 0.55f * above(p.y, 0.13f, 0.05f) * above(ticked, 0.62f, 0.2f));
		toward(&color, 228.0f, 212.0f, 188.0f, 0.70f * above(inside + 0.25f * ragged, 0.55f, 0.4f) * (front ? 0.55f : above(p.y, 0.060f, 0.03f)));
		// (the soles, worn brown)
		toward(&color, 120.0f, 88.0f, 62.0f, 0.8f * above(-n.y, 0.6f, 0.3f) * above(0.012f - p.y, 0.0f, 0.008f));
		return color;
	}
	if (of_ear)
	{
		vector_t root = animal->bones[bone].place;
		float out = root.x > 0.0f ? 1.0f : -1.0f;
		float opening = vector_dot(n, vector_unit(vector_of(out * 0.50f, 0.0f, 0.87f)));
		float up = (p.y - root.y) / 0.126f;

		// Brown ahead, grey white behind, bare rose deep inside, the tip black
		toward(&color, 178.0f, 160.0f, 138.0f, 0.70f * above(-opening, 0.0f, 0.5f));
		toward(&color, 206.0f, 168.0f, 142.0f, 0.80f * above(opening, 0.35f, 0.3f));
		toward(&color, 60.0f, 46.0f, 36.0f, 0.30f * above(ticked, 0.62f, 0.2f));
		toward(&color, 26.0f, 21.0f, 20.0f, above(up + 0.06f * ragged - 0.05f * above(opening, 0.2f, 0.4f), 0.80f, 0.07f));
		return color;
	}
	{
		vector_t head = animal->bones[BONE_HEAD].place;
		float ahead = p.z - head.z;
		float over = p.y - head.y;
		float eye = 1e9f;

		toward(&color, 172.0f, 128.0f, 84.0f, 0.6f);
		toward(&color, 128.0f, 92.0f, 60.0f, 0.55f * above(n.y, 0.55f, 0.5f));
		toward(&color, 52.0f, 40.0f, 32.0f, 0.45f * above(n.y, 0.2f, 0.7f) * above(ticked, 0.58f, 0.2f));
		// The chin and the throat white, the lips pale
		toward(&color, 238.0f, 231.0f, 218.0f, above(-0.0185f - over + 0.006f * ragged - 0.10f * fmaxf(0.020f - ahead, 0.0f), 0.0f, 0.006f));
		toward(&color, 226.0f, 208.0f, 182.0f, 0.7f * above(ahead, 0.052f, 0.012f) * above(-0.004f - over, 0.0f, 0.006f));
		for (int k = 0; k < 2; k++)
		{
			eye = fminf(eye, vector_size(vector_subtract(p, animal->eyes[k])));
		}
		// The pale ring round the eye, its dark lids
		toward(&color, 214.0f, 186.0f, 146.0f, 0.60f * above(0.0175f - eye + 0.004f * ragged, 0.0f, 0.005f));
		toward(&color, 34.0f, 26.0f, 22.0f, 0.75f * above(0.0118f - eye, 0.0f, 0.0018f));
		// The mouth's line, the nose
		if (ahead > 0.040f)
		{
			toward(&color, 60.0f, 40.0f, 34.0f, 0.55f * above(0.0008f - fabsf(over + 0.0150f - 0.10f * (0.070f - ahead)), 0.0f, 0.0009f) * above(side, 0.001f, 0.002f) * above(ahead, 0.052f, 0.006f));
			toward(&color, 70.0f, 46.0f, 40.0f, 0.8f * above(0.0006f - side, 0.0f, 0.0006f) * above(-0.004f - over, 0.0f, 0.001f) * above(ahead, 0.070f, 0.003f));
		}
		toward(&color, 104.0f, 76.0f, 66.0f, 0.90f * above(ahead, 0.0735f, 0.0020f) * above(over, -0.0085f, 0.003f));
		toward(&color, 24.0f, 16.0f, 15.0f, above(ahead, 0.0745f, 0.002f) * above(0.0016f - vector_size(vector_of(side - 0.0042f, (over + 0.0015f) * 1.8f, 0.0f)), 0.0f, 0.0009f));
	}
	return color;
}

static bool hare_tuft(vector_t p, vector_t n, int bone, vector_t color, float fur_length, uint32_t *state, tuft_t *tuft)
{
	bool front = false;
	bool of_leg = is_leg(bone, &front);
	float bright = 0.30f * color.x + 0.59f * color.y + 0.11f * color.z;
	float with = bright + 34.0f * (random_share(state) - 0.5f);

	tuft->strip = bright > 185.0f ? STRIP_WHITE : (with < 78.0f ? STRIP_DARK : (with < 112.0f ? STRIP_RUST : (with > 142.0f ? STRIP_ORANGE : STRIP_RED)));
	tuft->rise = 0.36f;
	tuft->thick = 24000.0f;
	tuft->size[0] = 0.0070f;
	tuft->size[1] = fur_length * 1.35f;
	if (bone >= BONE_TAIL_1 && bone <= BONE_TAIL_6)
	{
		tuft->thick = 60000.0f;
		tuft->size[1] = fur_length * 1.30f;
		tuft->strip = bright > 150.0f ? STRIP_TIP : STRIP_DARK;
		tuft->rise = 0.60f;
		return true;
	}
	if (of_leg)
	{
		return p.y > 0.085f;
	}
	if (bone == BONE_EAR_LEFT || bone == BONE_EAR_RIGHT)
	{
		return false;
	}
	if (bone == BONE_HEAD || bone == BONE_JAW)
	{
		// The cheeks
		tuft->thick = 40000.0f;
		tuft->size[0] = 0.0055f;
		tuft->size[1] = 0.011f;
		return p.z < 0.190f && p.y < 0.312f && p.y > 0.288f;
	}
	if (n.y < -0.4f)
	{
		tuft->thick = 30000.0f;
	}
	// (none on its nape, where its neck bends: they stood up there)
	return !(n.y > 0.35f && p.z > 0.070f && p.z < 0.165f);
}

const animal_kind_t animal_hare = {
	.name = "hare",
	// (all its gaits begin as its hind left foot comes down)
	.settings = "trot_phase = 0\nrun_phase = 0\nstep_meters = 0.2\nmaximum_slope_degrees = 45\nsight_meters = 60\njump_up_meters = 0.7\njump_down_meters = 1.5\n"
		"leap_over_meters = 0.6\nacceleration = 9\n",
	.bones = hare_bones, .flesh = hare_flesh, .color = hare_color, .tuft = hare_tuft, .moves = hare_moves,
	.fold_least = 0.56f, .cell_meters = 0.0044f,
	// (big and to the sides: it sees all round)
	.eye_meters = 0.0106f, .eye_from = { 0.006f, 0.0095f, 0.0220f }, .eye_out = { 0.93f, 0.20f, 0.30f }, .eye_tilt = 0.10f, .pupil = { 0.27f, 0.27f },
	.iris = { { 142.0f, 88.0f, 30.0f }, { 206.0f, 146.0f, 66.0f } }, .lids = { 104.0f, 78.0f, 54.0f },
	.nose_z = 0.2545f, .nose_y = 0.2965f, .whiskers = { 0.0105f, 0.2985f, 0.2420f }, .whiskers_meters = 0.055f,
	.strips = {
		{ { 128.0f, 92.0f, 58.0f }, { 184.0f, 142.0f, 96.0f } }, { { 92.0f, 66.0f, 44.0f }, { 146.0f, 108.0f, 72.0f } },
		{ { 40.0f, 32.0f, 27.0f }, { 84.0f, 64.0f, 48.0f } }, { { 208.0f, 200.0f, 186.0f }, { 246.0f, 242.0f, 234.0f } },
		{ { 200.0f, 172.0f, 134.0f }, { 232.0f, 212.0f, 180.0f } }, { { 158.0f, 114.0f, 72.0f }, { 208.0f, 166.0f, 116.0f } },
		{ { 214.0f, 206.0f, 192.0f }, { 250.0f, 247.0f, 240.0f } }, { { 40.0f, 34.0f, 30.0f }, { 150.0f, 140.0f, 128.0f } } }
};
