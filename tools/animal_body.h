// An animal's body: its bones as it stands, and the mesh round them (one
// formula, rounded cones melted together, cut into triangles), each vertex
// tied to the bones whose flesh it is. The first one is a fox, a dummy to
// try the animations on: right in its proportions, plain in its looks.

#ifndef ANIMAL_BODY_H
#define ANIMAL_BODY_H

#include <stdbool.h>
#include <stdint.h>

#include "actor_format.h"
#include "animal_math.h"

// The bones, a parent always before its children. (foot_...: the engine's
// feet by their names, the two bones above each bend: actors.c, find_legs)
enum
{
	BONE_ROOT,                         // on the ground under its middle
	BONE_PELVIS,
	BONE_SPINE_1,
	BONE_SPINE_2,
	BONE_CHEST,
	BONE_NECK_1,
	BONE_NECK_2,
	BONE_HEAD,
	BONE_JAW,
	BONE_EAR_LEFT,
	BONE_EAR_RIGHT,
	BONE_TAIL_1,
	BONE_TAIL_2,
	BONE_TAIL_3,
	BONE_TAIL_4,
	BONE_TAIL_5,
	BONE_TAIL_6,
	BONE_LEGS                          // LEG_BONES for each leg from here
};

enum
{
	LEG_FRONT_LEFT,
	LEG_FRONT_RIGHT,
	LEG_HIND_LEFT,
	LEG_HIND_RIGHT,
	LEG_COUNT
};

// A front leg: shoulder blade, upper arm, forearm, foot (the wrist down),
// toes. A hind leg the same but the blade: a thigh, shin, foot (the hock
// down), toes, its blade a bone that stays with the pelvis
enum
{
	LEG_BLADE,
	LEG_UPPER,
	LEG_LOWER,
	LEG_FOOT,
	LEG_TOES,
	LEG_BONES
};

#define ANIMAL_BONES (BONE_LEGS + LEG_COUNT * LEG_BONES)

typedef struct
{
	char name[ACTOR_FILE_NAME_LENGTH];
	int parent;
	vector_t place;                    // its joint, standing, from the root (no bone is turned as it stands)
} animal_bone_t;

typedef struct
{
	animal_bone_t bones[ANIMAL_BONES];
	actor_file_vertex_t *vertices;
	uint32_t vertex_count;
	uint32_t *indices;
	uint32_t index_count;
	uint8_t *picture;                  // RGBA, seen from its side
	int picture_width;
	int picture_height;
} animal_t;

static inline int leg_bone(int leg, int bone)
{
	return BONE_LEGS + leg * LEG_BONES + bone;
}

// cell_meters: how fine its triangles are
bool animal_fox(animal_t *animal, float cell_meters);
void animal_destroy(animal_t *animal);

#endif
