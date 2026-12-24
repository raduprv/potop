// The brown hare, for the animal maker (animal_kind.h): sitting as it does,
// its long hind feet flat on the ground, its back round, its ears up. Its
// clips are in animal_move.c (hare_moves).

#include "animal_kind.h"

static void hare_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	static const float tail[6][2] = { { 0.180f, -0.192f }, { 0.176f, -0.206f }, { 0.172f, -0.219f }, { 0.169f, -0.232f }, { 0.167f, -0.244f }, { 0.166f, -0.255f } };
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
	bone_set(animal, BONE_NECK_1, "neck_1", BONE_CHEST, 0.0f, 0.232f, 0.112f);
	bone_set(animal, BONE_NECK_2, "neck_2", BONE_NECK_1, 0.0f, 0.254f, 0.136f);
	bone_set(animal, BONE_HEAD, "head", BONE_NECK_2, 0.0f, 0.278f, 0.160f);
	bone_set(animal, BONE_JAW, "jaw", BONE_HEAD, 0.0f, 0.262f, 0.180f);
	bone_set(animal, BONE_EAR_LEFT, "ear_left", BONE_HEAD, 0.0120f, 0.306f, 0.142f);
	bone_set(animal, BONE_EAR_RIGHT, "ear_right", BONE_HEAD, -0.0120f, 0.306f, 0.142f);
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

	// The skull, high and narrow; the long face, bowed, its end deep and blunt
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.009f, -0.006f), 0.0310f, moved(head, 0.0f, 0.011f, 0.020f), 0.0290f, 0.86f), 0.0075f, 0.0f, 0.1f, -1.0f, 0.86f);
	furred(cone_add(flesh, BONE_HEAD, moved(head, 0.0f, 0.007f, 0.024f), 0.0275f, moved(head, 0.0f, -0.0090f, 0.0580f), 0.0175f, 0.78f), 0.0045f, 0.0f, 0.1f, -1.0f, 0.90f);
	// Its nose, small, between the lips
	cone_add(flesh, BONE_HEAD, moved(head, 0.0f, -0.0085f, 0.0725f), 0.0042f, moved(head, 0.0f, -0.0130f, 0.0725f), 0.0034f, 1.10f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;
		cone_t *cone;

		// The brow over the big eye, the cheek, the full upper lip
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.013f, 0.023f, 0.010f), 0.0110f, moved(head, x * 0.012f, 0.020f, 0.032f), 0.0095f, 1.0f), 0.0035f, x * 0.3f, 0.2f, -1.0f, 0.88f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.012f, -0.009f, 0.000f), 0.0245f, moved(head, x * 0.007f, -0.013f, 0.038f), 0.0165f, 1.0f), 0.0090f, x * 0.35f, -0.35f, -1.0f, 0.80f);
		furred(cone_add(flesh, BONE_HEAD, moved(head, x * 0.0065f, -0.015f, 0.046f), 0.0125f, moved(head, x * 0.0052f, -0.0175f, 0.0615f), 0.0100f, 1.0f), 0.0034f, 0.0f, -0.2f, -1.0f, 0.90f);
		cone = cone_add(flesh, ear, moved(b[ear].place, x * -0.001f, -0.012f, 0.002f), 0.0215f, moved(b[ear].place, x * 0.020f, 0.106f, -0.016f), 0.0060f, x);
		cone->ear = true;
		furred(cone, 0.0026f, x * 0.1f, 1.0f, -0.1f, 0.90f);
	}
	furred(cone_add(flesh, BONE_JAW, jaw, 0.0140f, moved(jaw, 0.0f, -0.0060f, 0.0360f), 0.0080f, 1.0f), 0.0040f, 0.0f, -0.3f, -1.0f, 0.86f);
}

static void hare_flesh(const animal_t *animal, flesh_t *flesh)
{
	static const float tail_radius[7] = { 0.011f, 0.013f, 0.0145f, 0.015f, 0.0145f, 0.012f, 0.007f };
	const animal_bone_t *b = animal->bones;

	// The trunk, one mass: round behind, the chest deeper yet, hardly a neck
	furred(cone_add(flesh, BONE_PELVIS, moved(b[BONE_PELVIS].place, 0.0f, -0.014f, -0.016f), 0.057f, moved(b[BONE_PELVIS].place, 0.0f, 0.002f, 0.030f), 0.064f, 0.88f), 0.017f, 0.0f, -0.35f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_1, moved(b[BONE_SPINE_1].place, 0.0f, -0.030f, 0.000f), 0.067f, moved(b[BONE_SPINE_1].place, 0.0f, -0.030f, 0.050f), 0.067f, 0.88f), 0.018f, 0.0f, -0.30f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_SPINE_2, moved(b[BONE_SPINE_2].place, 0.0f, -0.036f, 0.000f), 0.066f, moved(b[BONE_SPINE_2].place, 0.0f, -0.040f, 0.050f), 0.067f, 0.86f), 0.018f, 0.0f, -0.35f, -1.0f, 0.80f);
	furred(cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.030f, 0.000f), 0.067f, moved(b[BONE_CHEST].place, 0.0f, -0.024f, 0.044f), 0.060f, 0.82f), 0.017f, 0.0f, -0.20f, -1.0f, 0.84f);
	furred(cone_add(flesh, BONE_NECK_1, moved(b[BONE_NECK_1].place, 0.0f, -0.026f, -0.006f), 0.056f, moved(b[BONE_NECK_2].place, 0.0f, -0.016f, 0.0f), 0.044f, 0.84f), 0.017f, 0.0f, -0.25f, -1.0f, 0.84f);
	furred(cone_add(flesh, BONE_NECK_2, moved(b[BONE_NECK_2].place, 0.0f, -0.016f, 0.0f), 0.044f, moved(b[BONE_HEAD].place, 0.0f, -0.008f, -0.008f), 0.032f, 0.88f), 0.015f, 0.0f, -0.40f, -1.0f, 0.80f);
	hare_head(animal, flesh);
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, 0.001f, -0.013f);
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
			furred(cone_add(flesh, blade_bone, moved(blade, 0.0f, -0.020f, 0.0f), 0.022f, moved(upper, x * -0.002f, 0.004f, -0.010f), 0.032f, 0.72f), 0.016f, 0.0f, -0.8f, -1.0f, 0.80f);
			furred(cone_add(flesh, upper_bone, moved(upper, x * -0.002f, 0.0f, -0.008f), 0.031f, moved(lower, 0.0f, 0.006f, 0.003f), 0.0215f, 0.75f), 0.012f, 0.0f, -1.0f, -0.5f, 0.82f);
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

// Its coat: grey brown ticked with black and cream, the haunches smooth and
// grey, the chest and the legs russet, white under, black tips to its ears,
// its tail black over white
static vector_t hare_color(const animal_t *animal, vector_t p, vector_t n, int bone)
{
	vector_t color = vector_of(136.0f, 106.0f, 84.0f);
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
		// (carried behind it: a black stripe along its top)
		color = vector_of(240.0f, 236.0f, 228.0f);
		toward(&color, 36.0f, 30.0f, 28.0f, above(n.y - 1.1f * side / 0.014f + 0.25f * ragged, 0.10f, 0.35f));
		return color;
	}
	if (!of_leg && !of_head && !of_ear)
	{
		float over = above(n.y + 0.3f * ragged, 0.30f, 0.9f);

		// Dark along the back, black and cream ticked; the rump smooth and
		// grey; the chest and the flanks russet
		toward(&color, 112.0f, 86.0f, 64.0f, 0.60f * over);
		toward(&color, 142.0f, 124.0f, 110.0f, 0.65f * above(-0.09f - p.z, 0.0f, 0.07f));
		toward(&color, 156.0f, 110.0f, 80.0f, 0.60f * above(0.195f - p.y + 0.02f * ragged, 0.0f, 0.05f) * above(p.z + 0.09f, 0.0f, 0.06f));
		toward(&color, 150.0f, 100.0f, 70.0f, 0.75f * above(p.z, 0.085f, 0.05f) * above(0.70f - n.y, 0.0f, 0.6f));
		toward(&color, 40.0f, 32.0f, 28.0f, 0.80f * over * above(ticked, 0.56f, 0.18f));
		toward(&color, 184.0f, 156.0f, 130.0f, 0.60f * (0.35f + 0.65f * over) * above(0.40f - ticked, 0.0f, 0.16f));
		toward(&color, 240.0f, 235.0f, 224.0f, above(-n.y + 0.25f * ragged, 0.62f, 0.25f) * above(0.115f - p.z, 0.0f, 0.03f));
		return color;
	}
	if (of_leg)
	{
		float inside = -n.x * (p.x > 0.0f ? 1.0f : -1.0f);

		toward(&color, front ? 162.0f : 156.0f, front ? 116.0f : 122.0f, front ? 80.0f : 94.0f, 0.75f * above(0.20f - p.y, 0.0f, 0.06f));
		// (the haunch smooth and grey, as the rump)
		toward(&color, 142.0f, 122.0f, 108.0f, front ? 0.0f : 0.60f * above(p.y, 0.095f, 0.05f));
		toward(&color, 60.0f, 46.0f, 36.0f, (front ? 0.55f : 0.15f) * above(p.y, 0.13f, 0.05f) * above(ticked, 0.62f, 0.2f));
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
		float up = (p.y - root.y) / 0.106f;
		float outward = out * (p.x - root.x) - 0.020f * up;

		// Brown, the half by the other ear dark, the outer edge pale, the
		// inside bare and dusky; the tip black
		toward(&color, 124.0f, 102.0f, 84.0f, 0.8f);
		toward(&color, 78.0f, 61.0f, 51.0f, 0.75f * above(-outward, -0.004f, 0.010f));
		toward(&color, 120.0f, 88.0f, 74.0f, 0.70f * above(opening, 0.45f, 0.3f) * above(0.012f - fabsf(outward), 0.0f, 0.006f));
		toward(&color, 200.0f, 180.0f, 154.0f, 0.75f * above(outward, 0.0150f, 0.004f) * above(up, 0.15f, 0.25f));
		toward(&color, 26.0f, 21.0f, 20.0f, above(up + 0.06f * ragged - 0.05f * above(opening, 0.2f, 0.4f), 0.80f, 0.07f));
		return color;
	}
	{
		vector_t head = animal->bones[BONE_HEAD].place;
		float ahead = p.z - head.z;
		float over = p.y - head.y;
		float eye = 1e9f;

		toward(&color, 146.0f, 112.0f, 82.0f, 0.8f);
		toward(&color, 98.0f, 76.0f, 60.0f, 0.65f * above(n.y, 0.40f, 0.5f));
		toward(&color, 46.0f, 37.0f, 32.0f, 0.55f * above(n.y, 0.2f, 0.7f) * above(ticked, 0.55f, 0.2f));
		// Paler before the eye and on the cheek behind it
		toward(&color, 178.0f, 156.0f, 134.0f, 0.55f * above(0.012f - fabsf(ahead - 0.040f), 0.0f, 0.008f) * above(0.008f - fabsf(over - 0.002f), 0.0f, 0.006f));
		toward(&color, 196.0f, 174.0f, 150.0f, 0.60f * above(0.012f - fabsf(ahead + 0.010f), 0.0f, 0.010f) * above(0.012f - fabsf(over + 0.012f), 0.0f, 0.010f));
		// The muzzle russet; the chin and the throat white
		toward(&color, 142.0f, 105.0f, 74.0f, 0.65f * above(ahead, 0.052f, 0.012f) * above(-0.002f - over, -0.004f, 0.010f));
		toward(&color, 232.0f, 224.0f, 210.0f, 0.85f * above(-0.0305f - over + 0.005f * ragged, 0.0f, 0.004f) * above(ahead, 0.000f, 0.02f));
		for (int k = 0; k < 2; k++)
		{
			eye = fminf(eye, vector_size(vector_subtract(p, animal->eyes[k])));
		}
		// The pale ring round the eye, its dark lids
		toward(&color, 198.0f, 174.0f, 142.0f, 0.65f * above(0.0155f - eye + 0.003f * ragged, 0.0f, 0.003f));
		toward(&color, 34.0f, 26.0f, 22.0f, 0.85f * above(0.0120f - eye, 0.0f, 0.0018f));
		// The nostrils' slits, slanting down to the split lip; the mouth
		if (ahead > 0.040f)
		{
			float slit = fabsf(side - 0.0020f - 0.55f * (over + 0.0135f));

			toward(&color, 58.0f, 40.0f, 34.0f, 0.55f * above(0.0008f - fabsf(over + 0.0235f - 0.10f * (0.070f - ahead)), 0.0f, 0.0009f) * above(ahead, 0.052f, 0.006f));
			toward(&color, 116.0f, 82.0f, 66.0f, 0.70f * above(ahead, 0.0715f, 0.0025f) * above(over, -0.0155f, 0.003f) * above(0.0065f - side, 0.0f, 0.003f));
			toward(&color, 40.0f, 27.0f, 24.0f, above(0.0010f - slit, 0.0f, 0.0009f) * above(ahead, 0.066f, 0.003f) * above(0.0055f - fabsf(over + 0.0090f), 0.0f, 0.0015f));
			toward(&color, 56.0f, 38.0f, 33.0f, 0.8f * above(0.0007f - side, 0.0f, 0.0006f) * above(-0.0125f - over, 0.0f, 0.001f) * above(ahead, 0.066f, 0.003f));
		}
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
		return p.z < 0.170f && p.y < 0.284f && p.y > 0.258f;
	}
	if (n.y < -0.4f)
	{
		tuft->thick = 30000.0f;
	}
	// (none on its nape, where its neck bends: they stood up there)
	return !(n.y > 0.35f && p.z > 0.085f && p.z < 0.150f);
}

const animal_kind_t animal_hare = {
	.name = "hare",
	// (all its gaits begin as its hind left foot comes down)
	.settings = "trot_phase = 0\nrun_phase = 0\nstep_meters = 0.2\nmaximum_slope_degrees = 45\nsight_meters = 60\njump_up_meters = 0.7\njump_down_meters = 1.5\n"
		"leap_over_meters = 0.6\nacceleration = 9\nsight_degrees = 320\n",
	.bones = hare_bones, .flesh = hare_flesh, .color = hare_color, .tuft = hare_tuft, .moves = hare_moves,
	.fold_least = 0.54f, .cell_meters = 0.0044f,
	// (big and to the sides: it sees all round)
	.eye_meters = 0.0106f, .eye_from = { 0.006f, 0.0120f, 0.0190f }, .eye_out = { 0.93f, 0.20f, 0.30f }, .eye_tilt = 0.10f, .pupil = { 0.33f, 0.33f },
	.iris = { { 120.0f, 80.0f, 36.0f }, { 184.0f, 140.0f, 78.0f } }, .lids = { 84.0f, 64.0f, 48.0f },
	.nose_z = 0.2368f, .nose_y = 0.2640f, .whiskers = { 0.0125f, 0.2650f, 0.2150f }, .whiskers_meters = 0.065f,
	.strips = {
		{ { 100.0f, 77.0f, 60.0f }, { 150.0f, 121.0f, 98.0f } }, { { 82.0f, 63.0f, 48.0f }, { 132.0f, 104.0f, 78.0f } },
		{ { 34.0f, 28.0f, 25.0f }, { 78.0f, 62.0f, 50.0f } }, { { 208.0f, 200.0f, 186.0f }, { 246.0f, 242.0f, 234.0f } },
		{ { 184.0f, 160.0f, 130.0f }, { 224.0f, 204.0f, 174.0f } }, { { 128.0f, 100.0f, 76.0f }, { 180.0f, 152.0f, 126.0f } },
		{ { 214.0f, 206.0f, 192.0f }, { 250.0f, 247.0f, 240.0f } }, { { 90.0f, 84.0f, 76.0f }, { 224.0f, 216.0f, 204.0f } }
	}
};
