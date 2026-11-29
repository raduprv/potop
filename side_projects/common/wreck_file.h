// wreck_file.h - .wreck files read into a wreck model
//
// The form (see engine/wrecks.h): ';' and '#' start comments, then
//
//   [pieces]
//   box = MATERIAL, x y z, qx qy qz qw, half_x half_y half_z
//   log = MATERIAL, x y z, qx qy qz qw, radius half_length
//   log = MATERIAL, x y z, qx qy qz qw, radius_start radius_end half_length
//   [links]
//   link = PIECE_A, PIECE_B (-1: the ground), TYPE, x y z
//
// MATERIAL: wood, brick, glass; TYPE: nails, mortar, foundation, glazing,
// notch, fiber, knot. A log lies along its own x; a tapering one has
// radius_start at its -x end. Pieces are numbered from 0 in the order
// they come.
//
// Plain C11 and the C library (the damage bench's headless damage_shot
// builds without SDL), on engine/wreck.h.

#ifndef WRECK_FILE_H
#define WRECK_FILE_H

#include <stdbool.h>

#include "wreck.h"

// The names the files use
extern const char *const wreck_file_material_names[WRECK_MATERIAL_COUNT];
extern const char *const wreck_file_link_names[WRECK_LINK_TYPE_COUNT];

// A file's pieces and links added to a model (not finished: the caller
// finishes it), turned by a rotation (a quaternion: x y z w) and moved to
// an origin (the file's origin goes there: a building's foot's middle).
// False if the file cannot be opened; lines that cannot be read are
// counted in unread_lines (may be NULL) and skipped
bool wreck_file_read(const char *path, wreck_model_t *model, const float origin[3], const float turn[4], int *unread_lines);

#endif
