// wreck_mesh.h - a breakable building's piece as it is drawn: its mesh
// (model space, round its middle) and its texture coordinates, the same in
// the game (wrecks.c: a procedural model each shape) and in WreckingBall's
// shells (wb_shell.c: the building whole, for looks), so the one drawn in
// place of the other shows the same boards, the same knots.
//
// A board (wood thinner than WRECK_MESH_BEAM_HALF_THICKNESS somewhere): the
// wood's look, its grain down its pictures, drawn a board_gap smaller; a
// beam or a log: the timber's, its grain across; a door's leaf or a window's
// glass with a cell of the details atlas over its broad faces. Each shape's
// place on its pictures is its key's (wreck_mesh_key).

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

extern const char *const WRECK_MESH_MATERIAL_NAMES[WRECK_MATERIAL_COUNT];

typedef struct
{
	float vertices[WRECK_MESH_VERTICES_MAX * 8]; // position, normal, u, v
	float tangents[WRECK_MESH_VERTICES_MAX * 4]; // xyz along u, w 1
	uint16_t indices[WRECK_MESH_INDICES_MAX];    // counter clockwise seen from outside
	int vertex_count;
	int index_count;
} wreck_mesh_t;

// Whether a piece wears the timber's look (wood thick every way: a beam, a log)
bool wreck_mesh_timber(const wreck_piece_t *piece);

// The name of the model a piece is drawn with: its shape, material and
// size as drawn (half, log_half_length), a door's or a window's cell
void wreck_mesh_key(const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell, char *key, size_t key_size);

// A piece's mesh at these half sizes (a box's, as drawn: a cut one's rounded
// length in) or this half length (a log's), with its cell (NULL: none), its
// look's texture_meters and the boards' gap
void wreck_mesh_piece(wreck_mesh_t *mesh, const wreck_piece_t *piece, const float half[3], float log_half_length, const float *cell,
	float texture_meters, bool turned, float board_gap);

#endif
