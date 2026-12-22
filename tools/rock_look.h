// A look at a rock with its own textures, without a graphics card: the sun,
// its shadows and the sky's light through its baked occlusion, its normal
// map read as the game's prop shader reads it (prop_body.glsl). For judging
// the bake; how the game lights things is the game's (simpler here).

#ifndef ROCK_LOOK_H
#define ROCK_LOOK_H

#include <stdbool.h>

#include "prop_grow.h"
#include "rock_bake.h"

typedef struct
{
	int width;
	int height;
	float eye[3];
	float at[3];
	float view_degrees;                    // up and down
	float sun_yaw;                         // degrees, as the sheet's
	float sun_height;
	int level;
	bool bare;                             // the shape alone: gray, the mesh's own normals
	bool gray;                             // its normal map, no color
} rock_look_t;

bool rock_look(const rock_look_t *look, const prop_mesh_t *mesh, const rock_textures_t *textures, const char *path);

#endif
