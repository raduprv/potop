// Fewer triangles for a mesh's levels of detail, of the vertices it has:
// edges collapsed onto one of their two ends where that changes the shape
// the least (quadric error metrics, Garland and Heckbert), so a level is
// only a list of indices. Its textures stay where they are: a vertex goes
// along the seams of its texture coordinates and materials, not across
// them; and each of its pieces (what hangs together) stays about as big as
// it was

#ifndef MESH_SIMPLIFY_H
#define MESH_SIMPLIFY_H

#include <stddef.h>
#include <stdint.h>

#include "object_format.h"

// indices: three a triangle; materials: one a triangle, any numbers. Both
// left as the simpler mesh's. most_off_meters: how far the surface may go
// from where it was, about. most_texture_slip: how far a corner's texture may be
// off what its triangle's own would be there, of the way it went (0.3 near
// by; far away, where a texture is next to one colour, 1 and more). The
// triangles left
size_t mesh_simplify(const object_file_vertex_t *vertices, size_t vertex_count, uint32_t *indices, uint8_t *materials, size_t triangle_count,
	float most_off_meters, float most_texture_slip);

#endif
