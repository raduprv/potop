// wreck_file.h - .wreck files read into a wreck model
//
// The form (see engine/wrecks.h): ';' and '#' start comments, then
//
//   [pieces]
//   box = MATERIAL, x y z, qx qy qz qw, half_x half_y half_z
//   box = MATERIAL, x y z, qx qy qz qw, half_x half_y half_z, detail u0 v0 u1 v1
//   log = MATERIAL, x y z, qx qy qz qw, radius half_length
//   log = MATERIAL, x y z, qx qy qz qw, radius_start radius_end half_length
//   [links]
//   link = PIECE_A, PIECE_B (-1: the ground), TYPE, x y z
//   [leaves]
//   leaf = PIECE, x y z, half_size, RRGGBB
//   [plaster]
//   panel = x y z, qx qy qz qw, half_width half_height, thickness
//   [tiles]
//   panel = x y z, qx qy qz qw, half_width half_height, thickness
//   [floor]
//   slab = x y z, qx qy qz qw, half_x half_y half_z
//
// A piece's line may end ", look N" (0 or 1, none 0): which of its
// building's two woods a board wears ([looks] wood_columns: two columns of
// the game's wreck atlas). A floor slab is stone, never moves nor breaks:
// the building's floor and plinth in one, what its walls stand on.
//
// MATERIAL: wood, brick, glass; TYPE: nails, mortar, foundation, glazing,
// notch, fiber, knot. A log lies along its own x; a tapering one has
// radius_start at its -x end. Pieces are numbered from 0 in the order
// they come. Leaves (a tree's, tools/potop_plant --wreck) are only looks:
// a small cube held by a piece, going with it. Plaster panels are only
// looks too: a flat panel (its own x across, y up, z out of its face) over
// what stands behind it, which holds it and breaks it. Tile panels the
// same: a roof's slope (its own y up it), laid with roof tiles. A box with
// a detail (a door's leaf, a window's glass) is drawn with a cell of the
// houses' details atlas (props/textures/house_details_*: u0 v0 to u1 v1,
// 0..1, v down) on its two broad faces, the picture's top up the box's
// own y (or, a box thinnest along y, its longer side).
//
// Plain C11 and the C library (the damage bench's headless damage_shot
// builds without SDL), on engine/wreck.h.

#ifndef WRECK_FILE_H
#define WRECK_FILE_H

#include <stdbool.h>
#include <stdint.h>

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
// The same from a file's text already in memory (zero terminated: the
// game reads its files through its own layer, engine/file_io.h), scaled
// (the file's meters times scale: a tree placed bigger or smaller)
bool wreck_file_read_text(const char *text, wreck_model_t *model, const float origin[3], const float turn[4], float scale, int *unread_lines);

// A leaf of the file, placed as its pieces are
typedef struct
{
	int piece;                         // the piece holding it (numbered as in the file)
	float position[3];
	float size;                        // half its side
	uint32_t color;                    // 0xRRGGBB
} wreck_file_leaf_t;

// The file's leaves (at most most), turned and moved as wreck_file_read
// places its pieces; how many (0 if none or it cannot be opened)
int wreck_file_read_leaves(const char *path, const float origin[3], const float turn[4], wreck_file_leaf_t *leaves, int most);
int wreck_file_read_leaves_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_leaf_t *leaves, int most);

// A plaster panel of the file, placed as its pieces are
typedef struct
{
	float position[3];                 // its middle
	float rotation[4];                 // x y z w: its own x across, y up, z out of its face
	float half_size[2];                // across, up
	float thickness;
	int kind;                          // a roof's: WRECK_FILE_TILES (clay tiles, [tiles]), WRECK_FILE_SHINGLES (wooden shingles, [shingles]) or WRECK_FILE_SLATES (slates, [slates])
} wreck_file_plaster_t;

#define WRECK_FILE_TILES 0
#define WRECK_FILE_SHINGLES 1
#define WRECK_FILE_SLATES 2
#define WRECK_FILE_ROOF_KINDS 3

// The file's plaster panels (at most most), turned and moved as
// wreck_file_read places its pieces; how many (0 if none or it cannot be
// opened)
int wreck_file_read_plaster(const char *path, const float origin[3], const float turn[4], wreck_file_plaster_t *panels, int most);
// The same for the file's roof panels: its tiles' ([tiles]) and its
// shingles' ([shingles]), each its kind
int wreck_file_read_tiles(const char *path, const float origin[3], const float turn[4], wreck_file_plaster_t *panels, int most);
// The same two from a file's text already in memory, scaled
int wreck_file_read_plaster_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_plaster_t *panels, int most);
int wreck_file_read_tiles_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_plaster_t *panels, int most);

// A piece's look (", look N"), kept in its color (wreck_piece_t's color:
// a cut part copies it): the color for a look, the look of a color
#define WRECK_FILE_LOOKS 2
uint32_t wreck_file_look_color(int look);
int wreck_file_piece_look(uint32_t color);

// A floor slab of the file ([floor]), placed as its pieces are
typedef struct
{
	float position[3];                 // its middle
	float rotation[4];                 // x y z w
	float half_size[3];
} wreck_file_slab_t;

#define WRECK_FILE_SLABS_MAX 8

// The file's floor slabs (at most most); how many (0 if none, or no file)
int wreck_file_read_floor(const char *path, const float origin[3], const float turn[4], wreck_file_slab_t *slabs, int most);
int wreck_file_read_floor_text(const char *text, const float origin[3], const float turn[4], float scale, wreck_file_slab_t *slabs, int most);

// A piece of the file drawn with a cell of the details atlas
typedef struct
{
	int piece;                         // numbered as in the file
	float cell[4];                     // u0 v0 u1 v1 (all 0: none, a lamp without one)
	bool lamp;                         // ", lamp": it gives light (engine/wrecks.c: [lamps] in wreck.ini), while it lasts
	float position[3];                 // where it is in the file (meters from the foot, before any turn or scale)
} wreck_file_detail_t;

// What is left of the thing once it is dead ([death] remains; who uses
// the model says what dead is, and makes it so): nothing; its pieces seen
// where they lie but met by nothing; or seen and solid, never to move
#define WRECK_FILE_REMAINS_GONE 0
#define WRECK_FILE_REMAINS_SEEN 1
#define WRECK_FILE_REMAINS_SOLID 2
#define WRECK_FILE_REMAINS_COUNT 3
extern const char *const wreck_file_remains_names[WRECK_FILE_REMAINS_COUNT];

// The file's [death], each as far as it says:
//   remains = gone | seen | solid
//   below = 0.3      (dead once less than this share of it still stands; 0: never of itself)
typedef struct
{
	bool has_remains;
	int remains;                       // WRECK_FILE_REMAINS_
	bool has_below;
	float below;
} wreck_file_death_t;

void wreck_file_read_death_text(const char *text, wreck_file_death_t *death);

// The file's own looks ([looks]: which of the game's wreck atlas' columns
// its pieces are drawn from, over data/wreck.ini's: wood_columns = A B (its
// boards' two woods), timber_column, stone_column): each key said, in order
typedef void (*wreck_file_look_key_t)(void *user, const char *key, const char *value);
void wreck_file_read_looks_text(const char *text, wreck_file_look_key_t look_key, void *user);
void wreck_file_read_looks(const char *path, wreck_file_look_key_t look_key, void *user);

// The file's pieces with a detail or a lamp (at most most); how many (0 if
// none or it cannot be opened)
int wreck_file_read_details(const char *path, wreck_file_detail_t *details, int most);
int wreck_file_read_details_text(const char *text, wreck_file_detail_t *details, int most);

#endif
