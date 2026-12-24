// Chain link: a net of wire on flat pieces with holes cut in their picture
// (a material of its own beside the sheet's: OBJECT_MATERIAL_ALPHA_TESTED),
// and what keeps one from walking through it: boxes that are never drawn
// (OBJECT_MATERIAL_COLLISION_ONLY: what is cut out is never solid).
//
// Far off a mesh would be finer than a pixel, and the game's levels of the
// picture then all wall or all air: the coarser levels of detail have a
// coarser net. The two farthest have a picture of their own: small (the
// game makes what is cut out thicker with every level of its picture), its
// wire thinner, and its meshes not a whole number of texels, which keeps
// holes in it down to some three pixels a mesh.

#ifndef ROCK_NET_H
#define ROCK_NET_H

#include <stdbool.h>

#include "rock_bake.h"
#include "rock_parts.h"

#define NET_FAR_LEVEL 2                    // the first one with the far picture
#define NET_METERS 0.24f                   // the near picture's side: four meshes
#define NET_FAR_METERS 0.30f               // the far one's: five
#define NET_FAR_SIZE 128
#define NET_MESH 0.06f                     // from corner to corner, both ways
// How much wider its meshes are at each level of detail, and how far off the
// levels are said to be (meters: object_file_header_t's lod_errors, by which
// the game picks one): so that a mesh is some four pixels at the least where the next takes over
#define NET_COARSER 1.0f, 2.0f, 10.0f / 3.0f, 5.0f
#define NET_ERRORS 0.006f, 0.012f, 0.024f

// A piece of it in the plane z = 0, its front +z
typedef struct
{
	float from[2];                         // x, y
	float to[2];
	float bulge;                           // how far its middle stands out (meters; its sides held)
	float hollow;                          // and dents beside it
	// Torn loose at a corner (0: none): the triangle from corner, so wide and
	// so high (signed: to its other two corners), curls round so tight a
	// roll, towards +z (under 0: towards -z)
	float corner[2];
	float torn[2];
	float roll;
	int columns;
	int rows;
} net_t;

// Its pictures into the textures' nets, the near one so large. False: out of memory
bool net_paint(rock_textures_t *textures, int size);
void net_piece(assembly_t *assembly, const net_t *net);
// A box in the way, never drawn
void net_wall(assembly_t *assembly, float left, float foot, float right, float head);
// Next to nothing, under the ground: at the levels of detail a material is
// not seen at (none of a model's may be empty)
void net_crumb(assembly_t *assembly);
// The next material of a mesh of a sheet's: what is added from now on
// (then its levels: net_level)
void net_begin(prop_mesh_t *mesh, bool far);
void wall_begin(prop_mesh_t *mesh);
void net_level(prop_mesh_t *mesh, int level, size_t before);

#endif
