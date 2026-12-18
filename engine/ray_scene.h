// The scene as the rays see it (a trial; docs/claude/05_vulkan_plan.md,
// stage 4): the structure the fragment shaders' ray queries read
// (gpu_table_rays), made of the objects within reach of the eye
// (objects_ray_instances: every model, at its finest detail, solid: a
// leaf's card is a whole card) and of the ground there, a patch of its
// heights. Made again when the eye goes into another of the objects'
// cells, when the objects' cells change, while models' structures are
// still being made, and every couple of seconds for what moved since.
// Off until asked for (the console's rays); nothing where the card or the
// backend has no rays (gpu_rays_available).
#ifndef RAY_SCENE_H
#define RAY_SCENE_H

#include <stdbool.h>
#include <stdint.h>

#include "gpu.h"
#include "math3d.h"
#include "objects.h"
#include "terrain.h"

// The kinds of instance, for a ray's mask: the ground's patch, the objects
#define RAY_SCENE_GROUND 0x01u
#define RAY_SCENE_OBJECTS 0x02u

typedef struct
{
	bool on;
	float reach_meters;                // of the eye: the objects and the ground that are in
	// Made round another place than the eye, for who works a part of the
	// map out by rays far from it (sky_fill.h's whole map): the place (x,
	// z) and how far round it. made_reach, made_round: what it was last
	// made with (the eye's or these)
	bool anchored;
	float anchor[2];
	float anchor_reach;
	float made_reach;
	float made_round[2];
	gpu_ray_structure_t *top;
	uint32_t top_room;                 // instances it was made for
	// The ground: its patch's vertices and indices on the card, its
	// structure, how many vertices a side, where it was made round
	gpu_ray_structure_t *ground;
	gpu_buffer_t *ground_vertices;
	gpu_buffer_t *ground_indices;
	int ground_side;
	// When it was last made: the eye's cell, the objects' cells' stamp,
	// frames since; whether models' structures were still to be made
	bool made;
	int eye_cell[2];
	uint32_t grid_stamp;
	int frames_since;
	bool more_to_make;
	// What is in it, for the console
	int instance_count;
	int ground_triangles;
	int makings;                       // how often it was made since the console last asked
} ray_scene_t;

// Once a frame, where the frame's commands are and not inside a pass
void ray_scene_update(ray_scene_t *scene, objects_t *objects, const terrain_t *terrain, vec3_t eye);
void ray_scene_destroy(ray_scene_t *scene);

#endif
