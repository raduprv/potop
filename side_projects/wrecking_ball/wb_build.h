// The builder: a draft of pieces put together by hand, drawn only (no
// physics) while it is built, then put up as a building of the world on
// Play, its links made where pieces touch (by their materials), and taken
// down again for more building.
//
// Pieces come from presets (wrecking_ball_pieces.ini) or are made up in
// its window (any box or log of any size and material). The piece to put
// down follows the cursor as a ghost: on the ground it keeps to a grid; on
// a piece of the draft it lies on the face the cursor is on, turned as
// that piece is, its edges caught by that piece's edges or middle when
// they are near, else kept to the grid along the face.

#ifndef WB_BUILD_H
#define WB_BUILD_H

#include <stdbool.h>
#include <stdint.h>

#include "wb_nuklear.h"
#include "wb_render.h"
#include "wb_world.h"
#include "wreck_file.h"

#define WB_DRAFT_PIECES_MAX 1024
#define WB_DRAFT_PLASTER_MAX 256         // plaster panels a draft (only looks: wb_plaster.h)
#define WB_DRAFT_TILES_MAX 32           // tiled roof slopes a draft (wb_tiles.h)
#define WB_PRESETS_MAX 64
#define WB_UNDO_STEPS 64
#define WB_BUILD_GRID_METERS 0.05f
#define WB_CONSTRUCTIONS_LISTED 64
#define WB_CONSTRUCTIONS_FOLDER "constructions"

typedef enum
{
	WB_SHAPE_BOX,
	WB_SHAPE_LOG                       // along its own x; tapering if its two diameters differ
} wb_shape_t;

// What a piece is: its shape, material and size. A box: its full size
// along its own x, y, z. A log: x its length, y its diameter at -x, z at +x
typedef struct
{
	wb_shape_t shape;
	wreck_material_t material;
	float size[3];
} wb_piece_kind_t;

typedef struct
{
	char name[48];
	wb_piece_kind_t kind;
} wb_preset_t;

typedef struct
{
	wb_piece_kind_t kind;
	float position[3];
	float rotation[4];                 // a quaternion: x, y, z, w
	float detail[4];                   // a box drawn with a cell of the details atlas: u0 v0 u1 v1 (wreck_file.h); all 0: none
	int look;                          // a board's: which of its building's two woods (wreck_file.h: ", look N")
	bool lamp;                         // it gives light in the game (", lamp": engine/wrecks.c)
} wb_draft_piece_t;

typedef struct
{
	wb_draft_piece_t pieces[WB_DRAFT_PIECES_MAX];
	int count;
	wreck_file_plaster_t plaster[WB_DRAFT_PLASTER_MAX]; // in the world, as the pieces
	int plaster_count;
	wreck_file_plaster_t tiles[WB_DRAFT_TILES_MAX]; // tiled slopes, the same
	int tile_count;
	wreck_file_slab_t floor[WRECK_FILE_SLABS_MAX]; // its floor's stone slabs ([floor]), in the world
	int floor_count;
	char looks[512]; // its own looks ([looks]: "key = value" lines, as the game's data/wreck.ini; empty: the game's)
} wb_draft_t;

typedef struct
{
	char presets_path[256];
	wb_preset_t presets[WB_PRESETS_MAX];
	int preset_count;
	int selected_preset;               // -1: the made up piece
	wb_piece_kind_t made_up;           // the window's own piece
	char new_preset_name[48];
	int new_preset_name_length;

	wb_draft_t draft;
	wb_draft_t *undo_steps;            // WB_UNDO_STEPS drafts, a ring
	int undo_first;                    // the oldest kept
	int undo_count;                    // how many can be gone back to
	int redo_count;                    // how many undone can be done again

	float turn[4];                     // the user's turn of the piece to put down
	float turn_degrees;                // how far a turn goes (R, the window's buttons)
	bool holding;                      // a piece in hand (else the cursor only points)
	bool pinned;                       // the ghost moved by hand: it stays, the cursor no longer moves it
	bool ghost_shown;
	wb_draft_piece_t ghost;
	int hovered;                       // the draft piece under the cursor, -1 if none
	bool selected[WB_DRAFT_PIECES_MAX]; // the draft's pieces picked out (to turn, move, take away together)
	int selected_count;

	char construction_name[64];        // the window's: the file in constructions/, without .wreck
	int construction_name_length;
	char constructions[WB_CONSTRUCTIONS_LISTED][64]; // what is in constructions/, looked at now and then
	int construction_count;
	uint64_t constructions_looked_at;  // when (milliseconds)
	char message[96];
} wb_build_t;

bool wb_build_create(wb_build_t *build, const char *presets_path);
void wb_build_destroy(wb_build_t *build);

// Where the piece to put down goes, from the cursor's ray (eye, direction
// of unit length): the ghost, and the draft piece under the cursor
void wb_build_aim(wb_build_t *build, const wb_world_t *world, const float eye[3], const float direction[3]);
// The ghost put down as a piece of the draft
void wb_build_place(wb_build_t *build);
// The piece under the cursor taken away
void wb_build_remove_hovered(wb_build_t *build);
// The piece under the cursor's kind and turn taken for the next ones
void wb_build_pick_hovered(wb_build_t *build);
// The piece to put down turned by turn_degrees (negative: back): round
// the vertical (axis 1), round its own length (0), round its own width (2)
void wb_build_turn(wb_build_t *build, int axis, float sign);
// The ghost moved by hand, by a distance in the world (pinned from then on)
void wb_build_nudge(wb_build_t *build, const float delta[3]);
// The right button: a pinned ghost let follow the cursor again, else the
// piece in hand put away
void wb_build_let_go(wb_build_t *build);
// The selection: all of the draft, none, or the piece under the cursor
// (alone, or added or taken out of it)
void wb_build_select_all(wb_build_t *build);
void wb_build_select_none(wb_build_t *build);
void wb_build_select_hovered(wb_build_t *build, bool adding);
// The piece under the cursor and all that hangs together with it (what
// it touches, what those touch...: what would be linked on Play)
void wb_build_select_connected(wb_build_t *build, bool adding);
// The selected pieces turned together by turn_degrees round a world axis
// (0: x, 1: the vertical, 2: z) through their middle, their foot kept at
// the height it was; moved together by a distance; taken away
void wb_build_turn_selection(wb_build_t *build, int axis, float sign);
void wb_build_move_selection(wb_build_t *build, const float delta[3]);
void wb_build_remove_selection(wb_build_t *build);
void wb_build_undo(wb_build_t *build);
void wb_build_redo(wb_build_t *build);
void wb_build_clear(wb_build_t *build);

// The draft and the ghost, between wb_render_begin_frame and wb_render_end_frame
void wb_build_draw(const wb_build_t *build, wb_render_t *render);
// The pieces window, laid out this frame. look_point: where a construction
// loaded or inserted from it goes (its foot's middle)
void wb_build_window(wb_build_t *build, struct nk_context *context, float picture_height, const wb_world_t *world, const float look_point[3]);

// The draft written as a .wreck (constructions/NAME.wreck): its pieces and
// the links Play would make, its foot's middle at the origin
bool wb_build_save(wb_build_t *build, const wb_world_t *world, const char *name);
// A .wreck read as the draft (inserting: added to it, selected), its foot's
// middle at a point of the ground; its links are not read: Play makes them
bool wb_build_load(wb_build_t *build, const wb_world_t *world, const char *path, bool inserting, const float point[3]);

// The draft put up as a building of the world, its links made where pieces
// touch: its number, -1 if empty or there is no room
int wb_build_put_up(const wb_build_t *build, wb_world_t *world);

#endif
