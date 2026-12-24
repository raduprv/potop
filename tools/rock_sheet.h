// What the sheets of wood have in common (rock_planks.c: boards,
// rock_poles.c: round ones): a picture worked out texel by texel, and
// meshes put together by hand with their places on it

#ifndef ROCK_SHEET_H
#define ROCK_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"

typedef struct
{
	float height;                          // meters
	float color[3];                        // encoded
	float rough;
	float metal;
} texel_t;

void mix(float color[3], const float other[3], float share);
float clamped(float value);
texel_t blended(texel_t a, texel_t b, float share);

// A place on the sheet, in meters: x across it, s up it (it repeats in s)
typedef texel_t (*sheet_texel_t)(const void *sheet, float x, float s);

// False: out of memory
bool sheet_paint(const void *sheet, sheet_texel_t made_at, float wide, float tall, int size, int charts, rock_textures_t *textures);

float dot(const float a[3], const float b[3]);
void cross(const float a[3], const float b[3], float out[3]);
void unit(float v[3]);

// An empty one of wood, its textures the sheet's. False: out of memory
bool sheet_mesh_start(prop_mesh_t *mesh, size_t most_triangles, float wide);
// (a level's triangles are all in: how many)
size_t sheet_mesh_level(prop_mesh_t *mesh, int level, size_t before, float error);
// tangent: the way u grows; the sheet's s grows along tangent x normal
uint32_t add_vertex(prop_mesh_t *mesh, const float position[3], const float normal[3], const float tangent[3], float u, float v);
// (turned to face the way its corners' normals do)
void add_triangle(prop_mesh_t *mesh, uint32_t a, uint32_t b, uint32_t c);
void add_quad(prop_mesh_t *mesh, uint32_t a, uint32_t b, uint32_t c, uint32_t d);

#endif
