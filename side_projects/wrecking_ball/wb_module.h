// wb_module.h - constructions made by code, into the builder's draft
//
// Each is built piece by piece as if put down by hand, at the origin on the
// ground; the builder then saves it (constructions/NAME.wreck) and Play
// links it as it links anything built: by what touches what.
//
//   inn: a two storey inn. A stone ground floor (staggered courses,
//        wooden lintels over a door and glazed windows), an upper floor
//        of notched logs on joists, a balcony with a railing and a
//        glass door, stone steps up to it, a tiled gable roof on rafters
//        and boards, board gables, a stone chimney up the side, a
//        woodpile and a flagpole.
//   mill: a windmill. An eight sided stone tower (a door, windows), a
//        cap on it (a floor, posts, a board roof), the windshaft out
//        through its front, four sails on its hub; sacks by the door, a
//        wooden fence round it all, its gate open.
//   watchtower: four tall logs, crossed braces, a floor high up with a
//        railing, a ladder, a board roof, a barrel.
//   greenhouse: glass walls between wooden posts on a stone plinth, a
//        glass roof on rafters, a door, benches inside.
//   keep: a square stone tower, a door, arrow slits, battlements, a flag.
//   church: a wooden church as in Maramures. Notched log walls on a stone
//        plinth, a steep board roof, a cross; in front a tall timber bell
//        tower, the bell on a beam, a spire with four pinnacles; graves
//        with wooden crosses, a fence round it all.
//   palisade: a square of sharpened stakes, rails inside, a gate of two
//        leaves between thick posts under a log, the watchtower in a
//        corner.
//   cottage: half-timbered: a timber frame on a stone plinth (sills,
//        posts, rails, head beams, braces), daub panels, glazed windows, a
//        door, a tiled roof, a chimney, a bench by the door.
//   farmhouse: a Romanian one: log walls on a stone plinth, a porch along
//        the front (posts, a parapet, steps), a high board roof over both.
//   townhouse: two storeys of brick, the upper floor on joists, windows,
//        a door, a tiled roof, a chimney, a shop's sign.
//   barn: a timber frame on a stone plinth clad in upright boards, big
//        doors of two leaves, a loft over the back half, hay bales, a
//        steep board roof, a cart in front.
//   logcabin: a small log cabin, a board roof running out far front and
//        back (a porch on two posts; the woodpile behind), a stone chimney,
//        a chopping block with an axe.
//   stilthouse: a board-clad hut on a deck on nine braced stilts, a
//        railing, a ladder up, a little boat beside.
//   woodshed: an open shed on posts, a lean-to board roof, its back
//        boarded, a stack of logs inside, a sawhorse and a chopping block.
//   postmill: a wooden windmill whose whole body stands on one post: a
//        trestle, a crown tree, the board-clad body, a ladder up to its
//        back door, the windshaft and four sails.
//   longhouse: a Viking longhouse: a long board-clad frame, low walls, two
//        doors, a steep board roof coming down low, crossed boards over
//        the ridge's ends, a stone hearth and benches inside.
//   plastered_longhouse: the longhouse, its walls plastered outside over
//        the boards and inside over the frame (wb_plaster.h), beaver tail
//        tiles over its roof's boards (wb_tiles.h).
//   bridge: a covered timber bridge: stone abutments and a pier, a long
//        beam each side, trusses on them holding a board roof, a plank
//        deck, stone steps up at both ends.
//   skyscraper: twelve storeys: stone columns on a grid, concrete slabs in
//        panels meeting over them, a glass curtain wall on the slabs'
//        edges; a parapet, a lift's motor room and a mast on the roof.
//   plaster_cube: a three meter cube, walls of square beams laid one on
//        another, joists on top; plaster over its walls outside and in and
//        under its joists: a test of plaster (wb_plaster.h).
//   tile_test: four posts, a gable roof of boards on rafters, beaver tail
//        tiles over the boards: a test of roof tiles (wb_tiles.h).
//   test_quarters: not a building: a test for the core's support pass
//        (the skyscraper's first shape; see the comment over it).

#ifndef WB_MODULE_H
#define WB_MODULE_H

#include <stdbool.h>

#include "wb_build.h"
#include "wb_world.h"

// The construction of that name made as the draft (what was there is
// kept for undo); false if there is none of that name
bool wb_module_make(wb_build_t *build, const wb_world_t *world, const char *name);

// The modules, by number
int wb_module_count(void);
const char *wb_module_name(int index);

// The buildings window, laid out this frame: a button a module, whether it
// replaces what is there, a button that clears the world. The module
// picked, WB_MODULE_WINDOW_CLEAR, or -1
#define WB_MODULE_WINDOW_CLEAR -2
int wb_module_window(struct nk_context *context, float picture_height, bool *replace);

#endif
