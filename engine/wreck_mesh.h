// wreck_mesh.h - a breakable building's piece as it is drawn: its mesh
// (model space, round its middle) and its texture coordinates, the same in
// the game (wrecks.c: a procedural model each shape) and in WreckingBall's
// shells (wb_shell.c: the building whole, for looks), so the one drawn in
// place of the other shows the same boards, the same knots.
//
// Wood and stone are drawn from one picture, the wreck atlas
// (textures/wreck_atlas_*: WreckingBall bakes it from data/wreck.ini's
// [atlas]): WRECK_MESH_ATLAS_COLUMNS columns side by side, each a material
// WRECK_MESH_ATLAS_COLUMN_METERS wide, its grain down it, repeating down
// (v) every WRECK_MESH_ATLAS_METERS but not across. A face lies in its
// column with its longer side down it (a board's, a beam's grain along
// it), at a place of its own across and down; one wider than the column
// (less a margin each side) is squeezed into it. Which column a piece is
// drawn from is its caller's (a board: one of its building's two woods; a
// beam or a log: its timber; a brick: its stone). A board (wood thinner
// than WRECK_MESH_BEAM_HALF_THICKNESS somewhere) is drawn a board_gap
// smaller. A door's leaf or a window's glass: a cell of the details atlas
// over its broad faces; glass: column -1, plain. Each shape's place on its
// column is its key's (wreck_mesh_key).

#ifndef WRECK_MESH_H
#define WRECK_MESH_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "wreck.h"

#define WRECK_MESH_LOG_SIDES 12          // a log's sides (wreck.h: a prism of 12 sides)
#define WRECK_MESH_VERTICES_MAX 64
#define WRECK_MESH_INDICES_MAX 160
#define WRECK_MESH_KEY_LENGTH 96
#define WRECK_MESH_BEAM_HALF_THICKNESS 0.035f // a wooden box at least 7 cm thick every way is a beam (the timber's look), thinner a board
#define WRECK_MESH_ATLAS_COLUMNS 8
#define WRECK_MESH_ATLAS_COLUMN_PIXELS 512
#define WRECK_MESH_ATLAS_PIXELS 1024           // its height
#define WRECK_MESH_ATLAS_METERS 1.0f           // what its height covers
#define WRECK_MESH_ATLAS_COLUMN_METERS 0.5f    // and a column's width
#define WRECK_MESH_ATLAS_MARGIN_METERS 0.008f  // kept clear each side of a column (its smaller mipmaps bleed into the next)
#define WRECK_MESH_SLAB_VERTICES_MAX 1024
#define WRECK_MESH_SLAB_INDICES_MAX 1536

extern const char *const WRECK_MESH_MATERIAL_NAMES[WRECK_MATERIAL_COUNT];

typedef struct
{
	float vertices[WRECK_MESH_VERTICES_MAX * 8]; // position, normal, u, v
	float tangents[WRECK_MESH_VERTICES_MAX * 4]; // xyz along u, w 1
	uint16_t indices[WRECK_MESH_INDICES_MAX];    // counter clockwise seen from outside
	int vertex_count;
	int index_count;
} wreck_mesh_t;

// A floor slab's mesh (a box, its faces cut in strips no wider than a
// column, so its stone repeats across it as down it)
typedef struct
{
	float vertices[WRECK_MESH_SLAB_VERTICES_MAX * 8];
	float tangents[WRECK_MESH_SLAB_VERTICES_MAX * 4];
	uint16_t indices[WRECK_MESH_SLAB_INDICES_MAX];
	int vertex_count;
	int index_count;
} wreck_mesh_slab_t;

// Where a place on a column is on the atlas: across (meters from the
// column's left edge) and down (meters, repeating)
void wreck_mesh_atlas_uv(int column, float across_meters, float down_meters, float uv[2]);

// Whether a piece wears the timber's look (wood thick every way: a beam, a log)
bool wreck_mesh_timber(const wreck_piece_t *piece);

// The name of the model a piece is drawn with: its shape, material and
// size as drawn (half, log_half_length), a door's or a window's cell and
// which of its broad faces is outside (wreck_mesh_outside)
void wreck_mesh_key(const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell, int outside, int column, char *key,
	size_t key_size);

// How far across a detail's face lies that does not glow at night: a
// whole number of the details atlas' widths (wreck_mesh_piece; the
// buildings' vertex shader moves a loose one's texture as far again)
#define WRECK_MESH_UNLIT 2.0f

// A piece's mesh at these half sizes (a box's, as drawn: a cut one's rounded
// length in) or this half length (a log's), with its cell (NULL: none), its
// column of the atlas (-1: none, glass) and the boards' gap. With a cell,
// outside (wreck_mesh_outside) says which broad face glows at night: the
// other's texture coordinates are WRECK_MESH_UNLIT further across (the
// same picture, the atlas repeating), which the buildings' fragment shader
// takes for no glow (prop_body.glsl); 0 both glow
void wreck_mesh_piece(wreck_mesh_t *mesh, const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell, int outside,
	int column, float board_gap);

// Which of a box's broad faces (along its thinnest axis: +1 or -1) looks
// away from the middle of the building it is in (center, in the building's
// frame, as the piece's local place: wreck_mesh_center); 0 for a log
int wreck_mesh_outside(const wreck_piece_t *piece, const float center[3]);

// The middle of a building's pieces (of their places in its frame: the
// middle of the box round them), for wreck_mesh_outside
void wreck_mesh_center(const wreck_piece_t *pieces, int count, float center[3]);

// A piece's own place on its column, from a number of its own (like pieces
// share a model, not their knots): down anywhere, across within the room
// its widest face leaves (none for a log, squeezed round), packed (12
// bits across, a share of the column's room; 12 down, a share of the
// atlas' height); 0 none. Its model's faces lie at the left of that room
// (wreck_mesh_piece), the game's buildings' vertex shader moving them by it
uint32_t wreck_mesh_piece_shift(const wreck_piece_t *piece, const float half[3], int column, uint32_t number);
// The same unpacked, an offset on the atlas (u, v)
void wreck_mesh_unpack_shift(uint32_t shift, float uv[2]);

// A floor slab's mesh, round its middle, its stone from a column (its
// bottom left out: it lies on the ground)
void wreck_mesh_slab(wreck_mesh_slab_t *mesh, const float half[3], int column);

#endif
