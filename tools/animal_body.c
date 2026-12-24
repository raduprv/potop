// An animal's body: see animal_body.h

#include <stdio.h>
#include <stdlib.h>

#include "animal_body.h"

#define MOST_CONES 96
#define FLESH_MELT_METERS 0.007f           // how far one cone melts into the next
#define SKIN_BLEND_METERS 0.013f           // how far a joint's bend spreads over the skin
#define PICTURE_WIDTH 1024
#define PICTURE_HEIGHT 512

// A rounded cone of flesh on a bone, from one point to the other
typedef struct
{
	int bone;
	vector_t from;
	vector_t to;
	float from_radius;
	float to_radius;
	float narrow;                          // across against its height (1: round)
} cone_t;

typedef struct
{
	cone_t cones[MOST_CONES];
	int count;
} flesh_t;

// Where the picture lies on its side: z across, y up
static const float picture_back = -0.80f;
static const float picture_front = 0.56f;
static const float picture_low = -0.03f;
static const float picture_high = 0.65f;

static void bone_set(animal_t *animal, int bone, const char *name, int parent, float x, float y, float z)
{
	snprintf(animal->bones[bone].name, sizeof(animal->bones[bone].name), "%s", name);
	animal->bones[bone].parent = parent;
	animal->bones[bone].place = vector_of(x, y, z);
}

static void fox_bones(animal_t *animal)
{
	static const char *const tail_names[6] = { "tail_1", "tail_2", "tail_3", "tail_4", "tail_5", "tail_6" };
	static const float tail[6][2] = { { 0.372f, -0.255f }, { 0.352f, -0.315f }, { 0.318f, -0.372f }, { 0.280f, -0.425f }, { 0.246f, -0.480f }, { 0.220f, -0.538f } };
	static const char *const legs[LEG_COUNT] = { "front_left", "front_right", "hind_left", "hind_right" };
	static const char *const front[LEG_BONES] = { "shoulder_", "upper_arm_", "forearm_", "foot_", "toe_" };
	static const char *const hind[LEG_BONES] = { "hip_", "thigh_", "shin_", "foot_", "toe_" };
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
	for (int leg = 0; leg < LEG_COUNT; leg++)
	{
		bool is_front = leg == LEG_FRONT_LEFT || leg == LEG_FRONT_RIGHT;
		float side = leg == LEG_FRONT_LEFT || leg == LEG_HIND_LEFT ? 1.0f : -1.0f;

		for (int k = 0; k < LEG_BONES; k++)
		{
			char name[ACTOR_FILE_NAME_LENGTH];
			const float *joint = is_front ? front_joints[k] : hind_joints[k];

			snprintf(name, sizeof(name), "%s%s", is_front ? front[k] : hind[k], legs[leg]);
			bone_set(animal, leg_bone(leg, k), name, k == 0 ? (is_front ? BONE_CHEST : BONE_PELVIS) : leg_bone(leg, k - 1), side * joint[0], joint[1], joint[2]);
		}
	}
}

static void cone_add(flesh_t *flesh, int bone, vector_t from, float from_radius, vector_t to, float to_radius, float narrow)
{
	cone_t *cone = &flesh->cones[flesh->count];

	if (flesh->count >= MOST_CONES)
	{
		return;
	}
	flesh->count++;
	cone->bone = bone;
	cone->from = from;
	cone->to = to;
	cone->from_radius = from_radius;
	cone->to_radius = to_radius;
	cone->narrow = narrow;
}

static vector_t moved(vector_t place, float x, float y, float z)
{
	return vector_add(place, vector_of(x, y, z));
}

static void fox_flesh(const animal_t *animal, flesh_t *flesh)
{
	const animal_bone_t *b = animal->bones;
	static const float tail_radius[7] = { 0.024f, 0.036f, 0.048f, 0.055f, 0.054f, 0.046f, 0.017f };

	flesh->count = 0;
	// The trunk: deep at the chest, tucked up at the loins
	cone_add(flesh, BONE_PELVIS, moved(b[BONE_PELVIS].place, 0.0f, -0.012f, -0.035f), 0.056f, moved(b[BONE_PELVIS].place, 0.0f, -0.012f, 0.030f), 0.060f, 0.86f);
	cone_add(flesh, BONE_SPINE_1, moved(b[BONE_SPINE_1].place, 0.0f, -0.032f, 0.000f), 0.060f, moved(b[BONE_SPINE_1].place, 0.0f, -0.038f, 0.060f), 0.066f, 0.86f);
	cone_add(flesh, BONE_SPINE_2, moved(b[BONE_SPINE_2].place, 0.0f, -0.045f, 0.000f), 0.069f, moved(b[BONE_SPINE_2].place, 0.0f, -0.050f, 0.060f), 0.075f, 0.82f);
	cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.050f, 0.010f), 0.079f, moved(b[BONE_CHEST].place, 0.0f, -0.052f, 0.085f), 0.077f, 0.76f);
	cone_add(flesh, BONE_CHEST, moved(b[BONE_CHEST].place, 0.0f, -0.040f, 0.085f), 0.072f, moved(b[BONE_CHEST].place, 0.0f, -0.045f, 0.135f), 0.056f, 0.80f);
	// Its neck, with the ruff
	cone_add(flesh, BONE_NECK_1, moved(b[BONE_NECK_1].place, 0.0f, -0.020f, -0.020f), 0.062f, moved(b[BONE_NECK_2].place, 0.0f, -0.016f, 0.0f), 0.053f, 0.88f);
	cone_add(flesh, BONE_NECK_2, moved(b[BONE_NECK_2].place, 0.0f, -0.014f, 0.0f), 0.052f, moved(b[BONE_HEAD].place, 0.0f, -0.004f, 0.0f), 0.044f, 0.95f);
	// Its head: the skull, the cheeks, the long thin nose
	cone_add(flesh, BONE_HEAD, moved(b[BONE_HEAD].place, 0.0f, 0.012f, 0.010f), 0.044f, moved(b[BONE_HEAD].place, 0.0f, 0.012f, 0.045f), 0.036f, 1.05f);
	cone_add(flesh, BONE_HEAD, moved(b[BONE_HEAD].place, 0.028f, -0.008f, 0.012f), 0.028f, moved(b[BONE_HEAD].place, 0.012f, -0.006f, 0.060f), 0.018f, 1.0f);
	cone_add(flesh, BONE_HEAD, moved(b[BONE_HEAD].place, -0.028f, -0.008f, 0.012f), 0.028f, moved(b[BONE_HEAD].place, -0.012f, -0.006f, 0.060f), 0.018f, 1.0f);
	cone_add(flesh, BONE_HEAD, moved(b[BONE_HEAD].place, 0.0f, 0.004f, 0.055f), 0.025f, moved(b[BONE_HEAD].place, 0.0f, -0.010f, 0.128f), 0.0115f, 0.95f);
	cone_add(flesh, BONE_HEAD, moved(b[BONE_HEAD].place, 0.0f, -0.005f, 0.134f), 0.0085f, moved(b[BONE_HEAD].place, 0.0f, -0.006f, 0.137f), 0.0085f, 1.0f);
	cone_add(flesh, BONE_JAW, b[BONE_JAW].place, 0.017f, moved(b[BONE_JAW].place, 0.0f, -0.006f, 0.088f), 0.0075f, 1.0f);
	for (int side = 0; side < 2; side++)
	{
		float x = side == 0 ? 1.0f : -1.0f;
		int ear = side == 0 ? BONE_EAR_LEFT : BONE_EAR_RIGHT;

		// (a fan of thin cones: a triangle, flat across)
		for (int k = 0; k < 4; k++)
		{
			cone_add(flesh, ear, moved(b[ear].place, x * (-0.018f + 0.013f * (float)k), -0.010f, 0.012f - 0.007f * (float)k), 0.010f,
				moved(b[ear].place, x * 0.014f, 0.058f, -0.004f), 0.004f, 1.0f);
		}
	}
	for (int k = 0; k < 6; k++)
	{
		vector_t end = k < 5 ? b[BONE_TAIL_1 + k + 1].place : moved(b[BONE_TAIL_6].place, 0.0f, -0.024f, -0.082f);

		cone_add(flesh, BONE_TAIL_1 + k, b[BONE_TAIL_1 + k].place, tail_radius[k], end, tail_radius[k + 1], 0.95f);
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
			cone_add(flesh, leg_bone(leg, LEG_BLADE), moved(blade, 0.0f, -0.026f, 0.0f), 0.022f, moved(upper, x * -0.006f, 0.006f, -0.010f), 0.034f, 0.7f);
			cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.004f, 0.0f, -0.008f), 0.036f, moved(lower, 0.0f, 0.008f, 0.004f), 0.025f, 0.72f);
			cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, 0.004f), 0.0225f, foot, 0.0125f, 0.85f);
			cone_add(flesh, leg_bone(leg, LEG_FOOT), foot, 0.0130f, moved(toes, 0.0f, 0.002f, 0.0f), 0.0140f, 1.0f);
		}
		else
		{
			cone_add(flesh, leg_bone(leg, LEG_UPPER), moved(upper, x * -0.006f, -0.012f, -0.004f), 0.052f, moved(lower, x * -0.002f, 0.016f, -0.008f), 0.034f, 0.62f);
			cone_add(flesh, leg_bone(leg, LEG_LOWER), moved(lower, 0.0f, 0.0f, -0.008f), 0.0290f, moved(vector_mix(lower, foot, 0.62f), 0.0f, 0.0f, 0.0f), 0.0155f, 0.75f);
			cone_add(flesh, leg_bone(leg, LEG_LOWER), vector_mix(lower, foot, 0.55f), 0.0155f, foot, 0.0115f, 0.9f);
			cone_add(flesh, leg_bone(leg, LEG_FOOT), moved(foot, 0.0f, 0.004f, -0.003f), 0.0125f, moved(toes, 0.0f, 0.002f, 0.0f), 0.0130f, 0.95f);
		}
		cone_add(flesh, leg_bone(leg, LEG_TOES), moved(toes, 0.0f, -0.005f, 0.002f), 0.0160f, moved(toes, 0.0f, -0.009f, 0.026f), 0.0115f, 1.15f);
	}
}

static float cone_distance(const cone_t *cone, vector_t p)
{
	vector_t along = vector_subtract(cone->to, cone->from);
	vector_t to = vector_subtract(p, cone->from);
	float t;
	float size;

	to.x /= cone->narrow;
	along.x /= cone->narrow;
	size = vector_dot(along, along);
	t = size > 1e-12f ? number_clamp(vector_dot(to, along) / size, 0.0f, 1.0f) : 0.0f;
	return (vector_size(vector_subtract(to, vector_scale(along, t))) - (cone->from_radius + (cone->to_radius - cone->from_radius) * t)) * fminf(cone->narrow, 1.0f);
}

// How far from its skin (inside below 0), all its cones melted together
static float flesh_distance(const flesh_t *flesh, vector_t p)
{
	float distances[MOST_CONES];
	float nearest = 1e9f;
	float sum = 0.0f;

	for (int k = 0; k < flesh->count; k++)
	{
		distances[k] = cone_distance(&flesh->cones[k], p);
		nearest = fminf(nearest, distances[k]);
	}
	for (int k = 0; k < flesh->count; k++)
	{
		float over = (distances[k] - nearest) / FLESH_MELT_METERS;

		sum += over < 12.0f ? expf(-over) : 0.0f;
	}
	return nearest - FLESH_MELT_METERS * logf(sum);
}

// The bones a vertex moves with: those whose flesh is nearest, eased from
// one to the next over the joint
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
		float share = expf(-(nearest[bone] - least) / SKIN_BLEND_METERS);
		int leg = (bone - BONE_LEGS) / LEG_BONES;

		// (a leg on the other side is not its own, however near)
		if (bone >= BONE_LEGS && ((leg == LEG_FRONT_LEFT || leg == LEG_HIND_LEFT) ? p.x < -0.004f : p.x > 0.004f))
		{
			continue;
		}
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

// The skin cut into triangles: a vertex in each cell it goes through (the
// mean of where it crosses the cell's edges), four of them round each edge
static bool skin_flesh(animal_t *animal, const flesh_t *flesh, float cell)
{
	const vector_t low = vector_of(-0.14f, -0.02f, -0.72f);
	const int across = (int)(0.28f / cell) + 1;
	const int up = (int)(0.66f / cell) + 1;
	const int along = (int)(1.22f / cell) + 1;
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
						vertex->uv[0] = (p.z - picture_back) / (picture_front - picture_back);
						vertex->uv[1] = 1.0f - (p.y - picture_low) / (picture_high - picture_low);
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
			animal->indices = calloc(index_count, sizeof(uint32_t));
			if (animal->vertices == NULL || animal->indices == NULL)
			{
				break;
			}
		}
	}
	animal->vertex_count = vertex_count;
	animal->index_count = index_count;
	free(distances);
	free(numbers);
	return animal->vertices != NULL && animal->indices != NULL;
}

static float hashed(int x, int y)
{
	uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u;

	h = (h ^ (h >> 13)) * 1274126177u;
	return (float)((h ^ (h >> 16)) & 0xFFFFu) / 65535.0f;
}

static float noise_at(float x, float y)
{
	int i = (int)floorf(x);
	int j = (int)floorf(y);
	float u = number_ease(x - (float)i);
	float v = number_ease(y - (float)j);
	float low = hashed(i, j) + (hashed(i + 1, j) - hashed(i, j)) * u;
	float high = hashed(i, j + 1) + (hashed(i + 1, j + 1) - hashed(i, j + 1)) * u;

	return low + (high - low) * v;
}

static float blob(float z, float y, float middle_z, float middle_y, float reach_z, float reach_y)
{
	float a = (z - middle_z) / reach_z;
	float b = (y - middle_y) / reach_y;

	return 1.0f - number_ease((sqrtf(a * a + b * b) - 0.8f) / 0.4f);
}

// Its coat, seen from the side: red, white under, black socks
static bool fox_picture(animal_t *animal)
{
	static const float red[3] = { 176.0f, 88.0f, 36.0f };
	static const float back[3] = { 138.0f, 62.0f, 26.0f };
	static const float white[3] = { 222.0f, 212.0f, 196.0f };
	static const float black[3] = { 34.0f, 28.0f, 26.0f };

	animal->picture_width = PICTURE_WIDTH;
	animal->picture_height = PICTURE_HEIGHT;
	animal->picture = malloc((size_t)PICTURE_WIDTH * PICTURE_HEIGHT * 4);
	if (animal->picture == NULL)
	{
		return false;
	}
	for (int row = 0; row < PICTURE_HEIGHT; row++)
	{
		for (int column = 0; column < PICTURE_WIDTH; column++)
		{
			float z = picture_back + (picture_front - picture_back) * ((float)column + 0.5f) / (float)PICTURE_WIDTH;
			float y = picture_low + (picture_high - picture_low) * (1.0f - ((float)row + 0.5f) / (float)PICTURE_HEIGHT);
			float hair = noise_at(z * 90.0f + y * 60.0f, (y - 0.4f * z) * 420.0f) - 0.5f;
			float ragged = 0.018f * (noise_at(z * 60.0f, y * 60.0f) - 0.5f) + 0.010f * hair;
			float dark = number_ease((y + ragged - 0.375f) / 0.05f) * (z < 0.20f && z > -0.30f ? 1.0f : 0.0f);
			// Under the chest and the belly, the throat, the cheeks
			float under = z > -0.10f && z < 0.09f ? number_ease((0.272f + 0.12f * fmaxf(-z, 0.0f) - y + ragged) / 0.02f) : 0.0f;
			float throat = fmaxf(blob(z + ragged, y, 0.235f, 0.350f, 0.050f, 0.070f), blob(z, y + ragged, 0.335f, 0.452f, 0.085f, 0.022f));
			float socks = z > -0.31f && z < 0.24f ? number_ease((0.128f + (z < -0.05f ? 0.015f : 0.0f) - y + ragged) / 0.03f) : 0.0f;
			float tip = number_ease((-0.565f - z + ragged) / 0.02f);
			float ear = z > 0.24f && z < 0.33f ? number_ease((y - 0.553f + ragged) / 0.02f) : 0.0f;
			float face = fmaxf(blob(z, y, 0.352f, 0.503f, 0.0105f, 0.0085f), blob(z, y, 0.424f, 0.476f, 0.014f, 0.013f));
			float color[3];
			uint8_t *out = &animal->picture[((size_t)row * PICTURE_WIDTH + (size_t)column) * 4];

			for (int c = 0; c < 3; c++)
			{
				color[c] = red[c] + (back[c] - red[c]) * dark;
				color[c] += (white[c] - color[c]) * fmaxf(fmaxf(under, throat), tip);
				color[c] += (black[c] - color[c]) * fmaxf(fmaxf(socks, ear), face);
				color[c] *= 1.0f + 0.30f * hair * (1.0f - face);
				out[c] = (uint8_t)number_clamp(color[c], 0.0f, 255.0f);
			}
			out[3] = 255;
		}
	}
	return true;
}

bool animal_fox(animal_t *animal, float cell_meters)
{
	flesh_t *flesh = calloc(1, sizeof(flesh_t));
	bool ok;

	memset(animal, 0, sizeof(*animal));
	if (flesh == NULL)
	{
		return false;
	}
	fox_bones(animal);
	fox_flesh(animal, flesh);
	ok = skin_flesh(animal, flesh, cell_meters) && fox_picture(animal);
	free(flesh);
	if (!ok)
	{
		animal_destroy(animal);
	}
	return ok;
}

void animal_destroy(animal_t *animal)
{
	free(animal->vertices);
	free(animal->indices);
	free(animal->picture);
	memset(animal, 0, sizeof(*animal));
}
