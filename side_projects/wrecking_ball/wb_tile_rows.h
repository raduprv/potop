// wb_tile_rows.h - a roof's tiles baked into pictures, for a shell's roof
//
// A shell draws its roof's tiles as one flat sheet a slope (wb_shell.c),
// the tiles themselves only in its pictures: these, baked from the real
// tiles (roof_tiles.h's, as the game draws them: their round feet, each
// its own piece of the terracotta pictures; or its shingles, square, each
// its own piece of the boards' wood) seen straight at the slope.
// A patch of WB_TILE_ROWS_COLUMNS tiles across and WB_TILE_ROWS_ROWS rows
// up, repeating: u across the slope from its side, v down it from its foot
// row's middle (as roof_tiles_create lays them, see roof_tiles.h).
//
// Plain C11, SDL3, stb_image.

#ifndef WB_TILE_ROWS_H
#define WB_TILE_ROWS_H

#include <stdbool.h>
#include <stddef.h>

#include "roof_tiles.h"

#define WB_TILE_ROWS_COLUMNS ROOF_TILE_PICTURE_PERIOD // tiles across the patch (as the real tiles' pictures repeat)
#define WB_TILE_ROWS_ROWS ROOF_TILE_PICTURE_PERIOD    // rows up it (even: the rows' offsets repeat every two)
#define WB_TILE_ROWS_PIXELS 2048       // the pictures' size (square: the patch's two sides each its own scale)

// The pictures' names, relative to data/, by kind (WRECK_FILE_TILES,
// WRECK_FILE_SHINGLES, WRECK_FILE_SLATES): color, normals, ARM
extern const char *const wb_tile_rows_names[WRECK_FILE_ROOF_KINDS][3];
// And what they are baked from (the tiles' terracotta; the shingles'
// weathered wood, textures/shingle_wood*; the slates', textures/slate*)
extern const char *const wb_tile_rows_sources[WRECK_FILE_ROOF_KINDS][3];

// A kind's pictures baked into data_directory (the game's data/), from
// its sources; only where they are not there yet unless always. False
// (and why in message) if they cannot be
bool wb_tile_rows_bake(const char *data_directory, const roof_tiles_settings_t *settings, int kind, bool always, char *message, size_t message_size);

#endif
