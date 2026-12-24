// The rockator's textures: a rock's own, made from its formula (not from a
// finer mesh). Its levels of detail are cut into charts (each seen straight
// from one of the six sides, so all at one scale and none turned) and laid
// on one atlas, the nearest level at its full scale, each farther one at half
// the last's; then every texel looks for the formula's own surface where the
// mesh lies, and takes from it which way it faces (the normal map: tangent
// space, what the mesh is too coarse for), how hidden it is, how rough, its
// color, and what the game's rock shader grows moss, lichen and snow by.
// The stone's crystals are finer than the texels: the shader's own
// (rock_crystals).

#ifndef ROCK_BAKE_H
#define ROCK_BAKE_H

#include <stdbool.h>
#include <stdint.h>

#include "prop_grow.h"

// What it is of: its colors
typedef enum
{
	ROCK_GRANITE,
	ROCK_SANDSTONE,
	ROCK_QUARTZITE,
	ROCK_LIMESTONE,
	ROCK_RIVER,                            // rolled smooth, each stone of another kind
	ROCK_WOOD,                             // no stone: rock_wood.h. Its maps are any prop's (blue metal, no edges, no lichen)
} rock_stone_t;

// What the rock tells of a point of its surface
typedef struct
{
	float tone;                            // its bed's or its block's (-1..1)
	float fresh;                           // how newly broken it is (0..1)
	float crack;                           // how much in a crack finer than solid knows (0..1)
	float stain;                           // rust on an old joint's face (0..1)
	float color[3];                        // wood's: encoded, but for the light it lacks
	float rough;                           // and its roughness
} rock_told_t;

// The rock as the bake asks about it
typedef struct
{
	const void *context;
	float (*distance)(const void *context, const float at[3]);   // from its surface (meters; under 0: in it)
	bool (*solid)(const void *context, const float at[3]);       // roughly, and fast (the light's rays)
	void (*look)(const void *context, const float at[3], rock_told_t *told);
	float step;                                                  // solid's cells (meters)
	rock_stone_t stone;
	float reach;                                                 // how far what hides the light from it may be (meters; 0: 3.5)
	float fine;                                                  // how small its forms are, by a rock's (0: 1)
	float lichen;                                                // how much of it is to grow (0..1): its round patches
} rock_surface_t;

#define ROCK_NETS 2

typedef struct
{
	int size;                              // square (0: none)
	uint8_t *color;                        // its alpha: the wire
	uint8_t *normal;
	uint8_t *orm;
} rock_net_picture_t;

typedef struct
{
	int size;                              // the normal's; square
	int slow_size;                         // the color's and the orm's (half: they change slowly over the stone)
	rock_stone_t stone;
	uint8_t *color;                        // RGBA: sRGB; the alpha how ripe the stone is for lichen (below)
	uint8_t *normal;                       // tangent space, XYZ * 0.5 + 0.5
	uint8_t *orm;                          // occlusion, roughness, edge, open sky (OBJECT_FILE_ROCK_MATERIAL: rock.frag)
	rock_net_picture_t nets[ROCK_NETS];    // a net's beside them (rock_net.h), near and far off
	int charts;
	float texels_per_meter;                // the nearest level's
	float used;                            // how much of the atlas the charts cover (0..1)
} rock_textures_t;

// How ripe for lichen: ROCK_RIPE_LEAST at an alpha of 255 (none ever grows
// there), so much more at 128. Never under that: the game takes a color with
// many texels under a half for one with holes cut in it. The same in
// data/shaders/prop_body.glsl
#define ROCK_RIPE_LEAST 0.50f
#define ROCK_RIPE_RANGE 0.85f

// The granite's crystals at a point (meters): how light (1 over many), how
// warm (0..1), how smooth (0..1). Each about 9 mm
#define ROCK_CRYSTALS_A_METER 110.0f
// How much of them a sandstone shows
#define ROCK_SANDSTONE_GRAIN 0.15f
#define ROCK_QUARTZITE_GRAIN 0.22f
#define ROCK_LIMESTONE_GRAIN 0.45f
#define ROCK_RIVER_GRAIN 0.40f
// How much of the crystals a stone shows (the granite: all)
static inline float rock_grain_of(rock_stone_t stone)
{
	return stone == ROCK_SANDSTONE ? ROCK_SANDSTONE_GRAIN : (stone == ROCK_QUARTZITE ? ROCK_QUARTZITE_GRAIN : (stone == ROCK_LIMESTONE ? ROCK_LIMESTONE_GRAIN : (stone == ROCK_RIVER ? ROCK_RIVER_GRAIN : (stone == ROCK_WOOD ? 0.0f : 1.0f))));
}

void rock_crystals(const float at[3], float *light, float *warmth, float *smooth);

// Gives the mesh its texture coordinates and tangents (its vertices split
// where charts meet) and makes its textures. levels: how many it has;
// errors: how far each is from the surface (meters)
bool rock_bake(prop_mesh_t *mesh, int levels, const float *errors, const rock_surface_t *surface, int size, rock_textures_t *textures);
void rock_textures_free(rock_textures_t *textures);

#endif
