// The rockator's textures: a rock's own, made from its formula (not from a
// finer mesh). Its levels of detail are cut into charts (each seen straight
// from one of the six sides, so all at one scale and none turned) and laid
// on one atlas, the nearest level at its full scale, each farther one at half
// the last's; then every texel looks for the formula's own surface where the
// mesh lies, and takes from it which way it faces (the normal map: tangent
// space, what the mesh is too coarse for), how hidden it is, how rough, and
// its color.

#ifndef ROCK_BAKE_H
#define ROCK_BAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "prop_grow.h"

// The rock as the bake asks about it
typedef struct
{
	const void *context;
	float (*distance)(const void *context, const float at[3]);   // from its surface (meters; under 0: in it)
	bool (*solid)(const void *context, const float at[3]);       // roughly, and fast (the light's rays)
	float step;                                                  // solid's cells (meters)
} rock_surface_t;

typedef struct
{
	int size;                              // square
	uint8_t *color;                        // RGBA: sRGB
	uint8_t *normal;                       // tangent space, XYZ * 0.5 + 0.5
	uint8_t *orm;                          // occlusion, roughness, metal (none)
	int charts;
	float texels_per_meter;                // the nearest level's
	float used;                            // how much of the atlas the charts cover (0..1)
} rock_textures_t;

// Gives the mesh its texture coordinates and tangents (its vertices split
// where charts meet) and makes its textures. levels: how many it has;
// errors: how far each is from the surface (meters)
bool rock_bake(prop_mesh_t *mesh, int levels, const float *errors, const rock_surface_t *surface, int size, rock_textures_t *textures);
void rock_textures_free(rock_textures_t *textures);

#endif
