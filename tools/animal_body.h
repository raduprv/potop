// An animal's body: its bones as it stands, and the mesh round them (one
// formula, rounded cones melted together, cut into triangles), each vertex
// tied to the bones whose flesh it is, with the fur it grows (how long, how
// combed: engine/actor_fur.h). Its coat (animal_coat.c) then lays it out on
// a picture, paints it and adds the tufts. The kinds: animal_kind.h.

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

#define BONE_EYE_LEFT (BONE_LEGS + LEG_COUNT * LEG_BONES) // the right one's after it
#define ANIMAL_BONES (BONE_EYE_LEFT + 2)
#define MOUTH_ROWS 18                      // of its mouth's lining, from its corners to its lips' front

typedef struct
{
	char name[ACTOR_FILE_NAME_LENGTH];
	int parent;
	vector_t place;                    // its joint, standing, from the root (no bone is turned as it stands)
} animal_bone_t;

typedef struct
{
	animal_bone_t bones[ANIMAL_BONES];
	// Its mouth, where it is cut open (animal_kind.h, mouth_z): each row's
	// middle, half its width, how much of it goes with the jaw, above and
	// below the cut
	vector_t mouth[MOUTH_ROWS];
	float mouth_half[MOUTH_ROWS];
	float mouth_jaw[MOUTH_ROWS][2];
	actor_file_vertex_t *vertices;
	float (*fur)[4];                   // a vertex each: the way it is combed (as long as it leans), its length
	uint32_t vertex_count;
	uint32_t *indices;
	uint32_t index_count;
	uint32_t skin_index_count;         // the first of them: the skin; the rest its tufts
	uint8_t *picture;                  // RGBA
	int picture_width;
	int picture_height;
	vector_t eyes[2];                  // their middles, the left first
	vector_t eyes_out[2];              // and the way they look
	const struct animal_kind_s *kind;
} animal_t;

static inline int leg_bone(int leg, int bone)
{
	return BONE_LEGS + leg * LEG_BONES + bone;
}

// cell_meters: how fine its triangles are (0: as its kind has it)
bool animal_make(animal_t *animal, const struct animal_kind_s *kind, float cell_meters);
// Its coat (animal_coat.c): its skin laid out on a picture and painted, its
// tufts (animal_make does it)
bool animal_coat(animal_t *animal);
// All of it so many times bigger (after its clips are made)
void animal_resize(animal_t *animal, float size);
void animal_destroy(animal_t *animal);

#endif
