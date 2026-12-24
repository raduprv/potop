// How an animal moves: its clips worked out from its steps. Each foot is
// put down at a place on the ground and stays there while the body goes
// over it (straight on, round a curve, or turning on the spot), then swings
// to its next place; the legs are bent to where the feet are. So a foot on
// the ground does not slide, played at the pace it was made for.

#ifndef ANIMAL_MOVE_H
#define ANIMAL_MOVE_H

#include "animal_body.h"

#define ANIMAL_CLIPS_MOST 24

// A pose: each bone against its parent
typedef struct
{
	actor_file_key_t keys[ANIMAL_BONES];
} animal_pose_t;

typedef struct
{
	char name[ACTOR_FILE_NAME_LENGTH];
	float seconds;
	bool loop;
	uint32_t frame_count;
	animal_pose_t *frames;
	float overreach_meters;            // the farthest a foot was past its leg's reach (0: never)
} animal_clip_t;

// What the clips were made for: actors.ini's numbers, and those of the
// gaits the engine does not have yet (trot, run, a leap on the run)
typedef struct
{
	float walk_cycle_meters;
	float walk_meters_per_second;
	float walk_turn_degrees;
	float turn_degrees_per_second;
	float trot_cycle_meters;
	float trot_meters_per_second;
	float run_cycle_meters;
	float run_meters_per_second;
	// The jump from standing, and the leap from the run: how the body is
	// pitched as it leaves the ground and as it lands (degrees, nose up),
	// its middle over the root and ahead of it in the air, and over the
	// ground at either end (as actors.ini's jump_...)
	float jump_pitch[2];
	float jump_center[2];
	float jump_ends[2];
	float leap_pitch[2];
	float leap_center[2];
	float leap_ends[2];
	float leap_run_phase;              // of the run, where the leap goes off (and comes back at the same)
} animal_paces_t;

typedef struct
{
	animal_clip_t clips[ANIMAL_CLIPS_MOST];
	int count;
	animal_paces_t paces;
	// Its jump and leap, against the fox's they were made for: how big, and
	// where its feet are drawn up to in the air (left; front, hind), their
	// lean there
	float jump_size;
	vector_t tuck_place[2];
	float tuck_lean[2];
	// Dead, on its side: its middle under the spine, half its width, its
	// feet (left; front, hind, from the root as it stands), how they lean
	float die_middle;
	float die_half_width;
	vector_t die_place[2];
	float die_lean[2];
} animal_moves_t;

// For an animal so many times bigger: as animal_resize
void animal_moves_resize(animal_moves_t *moves, float size);
void animal_moves_destroy(animal_moves_t *moves);

#endif
