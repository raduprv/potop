// wreck_skin.h - a wreck's own mesh drawn over its pieces (a tree's wood
// and foliage as they look), each vertex riding the piece that holds it
//
// A .wmesh beside a .wreck (tools/plant_grow.c's write_wmesh), all little
// endian: "WMSH", u32 version (1 to 4), u32 vertex count; versions 1 and 2:
// u32 index counts (the wood's, then the foliage's) and char[128] the two
// pictures' file names (beside it); 3 and 4: u32 how many materials, then
// each one's index count and picture; then the vertices (f32 position[3],
// normal[3], uv[2], u32 piece, u32 partner: version 1 has no partner;
// version 4 then f32 tangent[4], plant[4], snow[4]: the plant's own, as
// its .pobj has them, object_format.h), then the indices (u32), each
// material's in turn.
//
// The vertices are kept in the building's frame as put up, from the
// model's origin (wreck_model_set_origin) as its pieces are, which its
// pieces' bodies carry (a piece's body's place and turn put a vertex in
// the world: wreck_skin_poses). When pieces are cut, the vertices of the
// piece cut go to whichever part they lie in, and the triangles across the
// cut are cut in two there (wreck_skin_rebind).
//
// Plain C11 and the C library, on Box3D and engine/wreck.h.

#ifndef WRECK_SKIN_H
#define WRECK_SKIN_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wreck.h"

#define WRECK_SKIN_MATERIALS_MAX 16
#define WRECK_SKIN_PICTURE_NAME 128
#define WRECK_SKIN_STILL 0xfffffffeu   // a vertex's piece: none, it never moves (a house's stone footing)
#define WRECK_SKIN_NONE 0xffffffffu    // a vertex's partner: none

typedef struct
{
	float position[3];
	float normal[3];
	float uv[2];
	uint32_t piece;
	uint32_t partner;                  // a cap's: the piece on its other side; drawn only while the two are apart (WRECK_SKIN_NONE: always)
	// A plant's, to be drawn as the plant it was while it stands (version
	// 4; before: a tangent across the normal, the rest nothing):
	// object_format.h's object_file_vertex_t tangent, object_file_plant_
	// vertex_t and object_file_snow_vertex_t
	float tangent[4];
	float plant[4];
	float snow[4];
} wreck_skin_vertex_t;

typedef struct
{
	wreck_skin_vertex_t *vertices;
	int vertex_count;
	int vertex_capacity;
	uint32_t *indices;                 // each material's triangles in turn
	int material_count;
	uint32_t index_counts[WRECK_SKIN_MATERIALS_MAX];
	char pictures[WRECK_SKIN_MATERIALS_MAX][WRECK_SKIN_PICTURE_NAME]; // each material's picture, a file name beside the .wmesh
	float (*anchors)[3];               // where each vertex goes by when bound again: its own place (wood), its card's middle (foliage)
	int pieces_bound;                  // the model's pieces when the vertices were last bound to them (more: some were cut)
	// Its triangles split (wreck_skin_split): each material's of the
	// pieces still standing first, then each material's of the loose ones
	// (as many as indices); and whether each piece stood when they were
	uint32_t *split_indices;
	uint32_t standing_counts[WRECK_SKIN_MATERIALS_MAX];
	uint32_t loose_counts[WRECK_SKIN_MATERIALS_MAX];
	uint8_t standing[WRECK_PIECES_MAX];
	bool split_once;
} wreck_skin_t;

// A .wmesh's bytes into a skin for a model (put up: finished), turned
// (quaternion x y z w), scaled and moved to origin as wreck_file_read
// places its pieces; false if it cannot be read (the skin left empty)
bool wreck_skin_read(wreck_skin_t *skin, const void *data, size_t size, const wreck_model_t *model, const float origin[3], const float turn[4],
	float scale);
void wreck_skin_free(wreck_skin_t *skin);

// Its indices in all
uint32_t wreck_skin_index_total(const wreck_skin_t *skin);

// After the model's pieces were cut: its vertices bound to the parts they
// lie in, the triangles across a cut cut in two; whether it changed (its
// vertices and indices to be drawn anew)
bool wreck_skin_rebind(wreck_skin_t *skin, const wreck_model_t *model);

// Its triangles split into those of the pieces still standing (their
// group anchored, or held by nothing) and those of the loose ones (gone
// too), again only when a piece came loose or the skin was bound again
// (rebound: true); whether they were split anew
bool wreck_skin_split(wreck_skin_t *skin, const wreck_model_t *model, bool rebound);

// Each of the model's pieces' place for the skin's vertices: its body's
// position (x y z), 1 if it is there and stands, 2 if it is there come
// loose (no wind on it), 0 if not (crushed or gone: its vertices not
// drawn), then its body's turn (x y z w)
void wreck_skin_poses(const wreck_model_t *model, float (*poses)[8]);

#endif
