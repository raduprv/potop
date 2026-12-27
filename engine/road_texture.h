// The map's roads (roads.h) as the shaders read them: a small texture of
// four floats a texel, read by its texels, never filtered. First a texel
// per terrain chunk (where its segments begin, in segments; how many),
// then every chunk's segments, ROAD_SEGMENT_TEXELS each
// (terrain_materials.glsl, road_find):
//   0  its ends: x, z of the one, x, z of the other
//   1  how far from the road's start it begins, how far before its end it
//      ends, its kind and what its ends are (ROAD_BIT_*), nothing
//   2  at its first end, what the ground there multiplies the road's own
//      earth's color by; which way the road runs there (radians)
//   3  the same at its other end

#ifndef ROAD_TEXTURE_H
#define ROAD_TEXTURE_H

#include <stdint.h>

#include "gpu.h"
#include "materials.h"
#include "terrain.h"

// (terrain_materials.glsl has the same)
#define ROAD_TEXTURE_WIDE 1024
#define ROAD_SEGMENT_TEXELS 4
#define ROAD_BIT_OPEN_START 4
#define ROAD_BIT_OPEN_END 8

typedef struct
{
	gpu_texture_t *texture;        // NULL: there was no road yet
	// For the shaders: the first segment's texel, chunks a side, nothing, 1
	// if there are roads
	float window[4];
	int rows;
	float *texels;                 // what the texture has
	uint32_t serial;               // of the roads it was made of
} road_texture_t;

// Makes it follow the terrain's roads; ground_changed: the ground's
// materials changed by one of them (they color it)
void road_texture_update(road_texture_t *road_texture, const terrain_t *terrain, const material_set_t *materials, bool ground_changed);
void road_texture_destroy(road_texture_t *road_texture);

#endif
