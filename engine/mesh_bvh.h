// A bounding volume hierarchy over a mesh's triangles: a tree of boxes one
// inside the other, so that a ray looks only at the few triangles near it
// instead of at them all (a tree's crown is tens of thousands).
//
// The mesh stays where it is (positions: x, y, z per vertex; indices: three
// per triangle) and in the order it is in: the tree only keeps the
// triangles' numbers, sorted so that each leaf's lie one after the other
// (triangle_order).
//
// The tree is kept as a list a ray goes along, with no stack (the same
// walk in C and in a shader): each node is followed by all that is under
// it, its first child first. A node is 32 bytes, as a shader would read it
// (two vec4): its box, and either its triangles (a leaf: triangle_count of
// them, from first_index in triangle_order) or, triangle_count 0, in
// first_index the node after all that is under it. A ray at a node whose
// box it misses goes on from there (a leaf: from the next); at one it goes
// through, from the next, a leaf's triangles tried on the way.
//
// Built once a mesh (binned surface area heuristic: the cut that leaves
// the least box to go through), never changed: a mesh that changes is
// built again.

#ifndef MESH_BVH_H
#define MESH_BVH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "math3d.h"

// The most triangles a leaf holds (measured: 8 are as fast as 4 for a ray
// on the CPU and take 40% less memory)
#define MESH_BVH_LEAF_TRIANGLES 8
// How deep the tree may go (the building's stacks hold a node or two a level)
#define MESH_BVH_DEPTH_LIMIT 64

typedef struct
{
	float minimum[3];
	uint32_t first_index;          // the node after all under it (where a ray that misses it goes on), or a leaf's first in triangle_order
	float maximum[3];
	uint32_t triangle_count;       // 0: it has children (the first is the next node); else a leaf's triangles
} mesh_bvh_node_t;

typedef struct
{
	mesh_bvh_node_t *nodes;        // the root first (NULL: no tree)
	int node_count;
	uint32_t *triangle_order;      // triangle numbers (index / 3), a leaf's together
	int triangle_count;
} mesh_bvh_t;

// Builds the tree of the first triangle_count triangles of the mesh (any
// there was is freed first). False if out of memory or nothing to build:
// no tree then
bool mesh_bvh_build(mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, int triangle_count);

void mesh_bvh_destroy(mesh_bvh_t *bvh);

// The bytes it takes
size_t mesh_bvh_bytes(const mesh_bvh_t *bvh);

// The nearest triangle the ray goes through before far (both sides
// count), in the mesh's own space: how far along the ray (in direction's
// own lengths, which need not be 1), -1 if none. Only the triangles
// numbered under triangle_limit count (UINT32_MAX: all). triangle_out (may
// be NULL): its number
float mesh_bvh_ray(const mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, vec3_t origin, vec3_t direction, float far,
	uint32_t triangle_limit, int *triangle_out);

// How many triangles (numbered under triangle_limit) the ray goes through
// before far: an odd number from a point inside a closed mesh. nearest_out
// and nearest_triangle_out (each may be NULL): the first of them, how far
// (-1 if none) and its number
int mesh_bvh_ray_crossings(const mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, vec3_t origin, vec3_t direction, float far,
	uint32_t triangle_limit, float *nearest_out, int *nearest_triangle_out);

// Whether the ray goes through any triangle before far (for what only asks
// if something is in the way: it stops at the first found). The triangles
// numbered from solid_triangles on (a plant's leaves: cards mostly holes,
// whose pictures are not looked at) are each in the way only by chance
// (rest_chance, 0..1: about how much of a card is leaf), the same for the
// same triangle and seed; solid_triangles past them all: every one whole
bool mesh_bvh_ray_blocked(const mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, vec3_t origin, vec3_t direction, float far,
	uint32_t solid_triangles, float rest_chance, uint32_t seed);

#endif
