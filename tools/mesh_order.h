// The order of a mesh's triangles and vertices, for the graphics card: it
// keeps the last few vertices it worked out, and a triangle whose corners
// are among them costs next to nothing. The mesh stays what it was, the same
// triangles of the same vertices: each material's own and each of its levels
// of detail keep their ranges of the indices, only the order in them changes.

#ifndef MESH_ORDER_H
#define MESH_ORDER_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "prop_grow.h"

#define MESH_ORDER_MEASURED_CACHE 32       // vertices kept, first in first out, in mesh_order_measure

// One range of the indices, measured
typedef struct
{
	size_t triangles;
	size_t vertices;                       // different ones in it: no order works out fewer
	size_t places;                         // of them, at different positions: the fewest had none been split (by the charts, by hard edges)
	size_t misses;                         // vertices worked out, all its triangles in a row
} mesh_order_measure_t;

// A material's range of the indices at a level of detail (0: its own).
// False: it has none
bool mesh_order_range(const prop_mesh_t *mesh, int material, int level, size_t *first_out, size_t *count_out);
bool mesh_order_measure(const prop_mesh_t *mesh, int material, int level, mesh_order_measure_t *measure_out);
// Puts the triangles of every range in an order good for such a cache of any
// size (Tom Forsyth's "Linear-Speed Vertex Cache Optimisation"), then the
// vertices in the order they are first used. False: out of memory (the mesh
// is whole, as it was or partly ordered)
bool mesh_order(prop_mesh_t *mesh);

#endif
