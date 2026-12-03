// wb_shell.h - a breakable building whole, for looks: its shell
//
// A .wreck's building as the game first shows it, put up and untouched,
// written as one plain object (.pobj) the game draws as it draws its
// other buildings: what of it is seen from outside, nothing inside (the
// frame behind the plaster, the boards under the tiles, the benches by
// the hearth). Hit, the game puts the breakable building in its place;
// the two look the same, so the change is not seen:
//
//   - its pieces drawn as the game draws them (engine/wreck_mesh.c: the
//     same boards, the same knots, the doors' and windows' cells), with
//     the game's looks (data/wreck.ini's [looks]);
//   - its plaster an even sheet of its bits, its roof every tile, their
//     pictures laid as the game lays them (wreck_looks.vert), with
//     [plaster]'s and [tiles]' numbers;
//   - each triangle kept only if it is seen from outside: the building
//     drawn from all round (from far off, level to straight down, and from
//     near it at a man's height and up a slope), a triangle with a few
//     pixels in those pictures kept (through a crack too, as in the game;
//     a tile's side only if much of it is seen once: not a sliver between
//     two tiles); glass and doors hide what is behind them;
//   - its pieces' boxes, all of them, as its collision shape (its seen
//     triangles let things through), its foot's outline a footprint (no
//     grass under it, the water's wall).
//
// Its materials are the buildings' (aged, weathered as the game's pieces
// are: open to the sky, no edge, no shelter, barely any moss), its plaster
// and tiles plain ones (as the game draws them). Model space: the
// .wreck's own (its foot at the origin).

#ifndef WB_SHELL_H
#define WB_SHELL_H

#include <stdbool.h>
#include <stddef.h>

// The shell of the building in wreck_path written to pobj_path, with the
// game's looks from game_ini_path (data/wreck.ini; NULL or not there: the
// game's own defaults). everything: no triangle left out (to compare the
// shell with). False with a message if it could not be made
bool wb_shell_write(const char *wreck_path, const char *pobj_path, const char *game_ini_path, bool everything, char *message,
	size_t message_size);

#endif
