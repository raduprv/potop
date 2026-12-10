// The sky's occlusion by rays on the GPU (sky_rays_gpu.h): what the compute
// shader reads (data/shaders/sky_rays.comp), put together here on the CPU
// with nothing of the GPU's in it (so that it can be tried on its own).
//
// The models' trees of boxes (mesh_bvh.h) go into three lists, one model
// after the other: the nodes as they are (32 bytes each, two vec4 to the
// shader), the triangles in the tree's order (three corners and the
// triangle's number: a leaf's lie together), the vertices. A model is then
// SKY_RAYS_MODEL_WORDS words that tell where its own begin; an object,
// four vec4: where it stands, how it is turned, the ball it is in, its
// model and the grid's cells it lies in.

#ifndef SKY_RAYS_PACK_H
#define SKY_RAYS_PACK_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "mesh_bvh.h"

// A model as the shader reads it: where its nodes, its triangles and its
// vertices begin in the lists, how many nodes, how many of its triangles
// are solid (the first ones), where its ranges begin (the word's number in
// the same list: the ranges come after all the models) and how many are
// veils and how many faces, its mean colour (three floats), a word unused
#define SKY_RAYS_MODEL_WORDS 12
// A range of a model's triangles: the first, how many, three floats (a
// veil's: what of the light it lets through; a face's: the colour it
// sends back), a word unused
#define SKY_RAYS_RANGE_WORDS 6
#define SKY_RAYS_OBJECT_FLOATS 16
#define SKY_RAYS_QUERY_FLOATS 8
#define SKY_RAYS_RESULT_FLOATS 8

// Where a model's tree is in the lists
typedef struct
{
	uint32_t node_first;
	uint32_t triangle_first;
	uint32_t vertex_first;
	uint32_t node_count;
} sky_rays_tree_t;

// The lists (they grow as models are added)
typedef struct
{
	float *node_words;                 // 8 a node
	size_t node_count;
	size_t node_capacity;
	uint32_t *triangle_words;          // 4 a triangle
	size_t triangle_count;
	size_t triangle_capacity;
	float *positions;                  // 3 a vertex
	size_t vertex_count;
	size_t vertex_capacity;
} sky_rays_geometry_t;

// rays_block in sky_rays.comp
typedef struct
{
	int32_t first_query;
	int32_t query_count;
	int32_t direction_count;
	int32_t grid_columns;
	int32_t grid_rows;
	int32_t grid_items;
	int32_t map_size;
	int32_t padding_0;
	float grid_x;
	float grid_z;
	float grid_cell;
	float ray_meters;
	float cell_size;
	float highest;
	float terrain_step_cells;
	float terrain_step_growth;
	float plain_colour[4];
} sky_rays_uniforms_t;

// A model's tree added to the lists (its mesh: positions of vertex_count
// vertices, indices): where it is (tree_out). False if out of memory or
// there is no tree: nothing added
bool sky_rays_geometry_add(sky_rays_geometry_t *geometry, const mesh_bvh_t *bvh, const float *positions, int vertex_count,
	const uint32_t *indices, sky_rays_tree_t *tree_out);
void sky_rays_geometry_free(sky_rays_geometry_t *geometry);

void sky_rays_pack_model(uint32_t words[SKY_RAYS_MODEL_WORDS], const sky_rays_tree_t *tree, uint32_t solid_triangles, uint32_t range_first,
	uint32_t veil_count, uint32_t face_count, const float mean_colour[3]);
void sky_rays_pack_range(uint32_t words[SKY_RAYS_RANGE_WORDS], uint32_t first_triangle, uint32_t triangle_count, const float colour[3]);
// An object: where it stands, one over its scale, how it is turned (a
// quaternion), the middle and the radius of the ball it is in, its model
// (in the models' list), and the cells of the grid it lies in (worked out
// here as sky_occlusion_refresh.c's gather_objects lists it: the grid's
// corner, a cell's side, its columns and rows)
void sky_rays_pack_object(float words[SKY_RAYS_OBJECT_FLOATS], const float place[3], float inverse_scale, const float rotation[4],
	const float middle[3], float radius, uint32_t model, float grid_x, float grid_z, float grid_cell, int grid_columns, int grid_rows);
// A point: where, the object it is buried in (-1: none), the way its
// surface faces
void sky_rays_pack_query(float words[SKY_RAYS_QUERY_FLOATS], const float origin[3], int32_t own, const float normal[3]);

#endif
