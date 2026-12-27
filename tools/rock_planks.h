// Things of boards (fences), from one sheet of boards: a picture of a dozen
// and more of them side by side, worked out at a millimeter and less a texel,
// and every board of the plan cut from one of them. Many times the detail
// that a baking of each board by itself has, and one small set of textures
// however many things are made of it.
//
// A plan with the line "sheet planks" (or "sheet tall_planks": wider ones, up
// to 2 m, three nails) and board lines alone (rock_wood.h) is
// made so. What a board has besides, here:
//
//   nails A [B [C]]              where along it (meters) it is nailed to what is behind it: it is cut from
//                                a board with its nails there, and the rust under them (it stands upright)

#ifndef ROCK_PLANKS_H
#define ROCK_PLANKS_H

#include <stdbool.h>

#include "rock_bake.h"
#include "rock_sheet.h"
#include "rock_wood.h"

#define PLANKS_LEVELS 4

typedef enum
{
	PLANKS_LOW,
	PLANKS_TALL,
	PLANKS_POLES,                          // round ones: rock_poles.h's, not planks_grow's
	PLANKS_WATTLE,                         // and twigs
	PLANKS_CANVAS,                         // tents' cloth, and their poles and ropes: rock_tent.h's
	PLANKS_TARP,
	PLANKS_STRIPED,
	PLANKS_STRIPED_BLUE,
	PLANKS_OLIVE,
	PLANKS_NYLON,
	PLANKS_GOODS,                          // things of a camp's or a yard's: rock_goods.h's
	PLANKS_MACHINES,                       // of painted metal: rock_machines.h's
	PLANKS_HOUSEHOLD,                      // wicker, sackcloth, firewood: rock_household.h's
	PLANKS_TIRES,                          // rock_roadside.h's
	PLANKS_ROAD,
	PLANKS_MASTS,                          // rock_masts.h's
	PLANKS_COUNT,
} planks_t;

// triangles, errors: each level's. False: out of memory
// A board without nails, for other sheets as high as poles': its half width,
// a place on it (meters; it repeats in s); a sawn end, x and y from its middle
#define PLAIN_BOARD_TALL 2.56f
#define BOARD_END_KINDS 11
texel_t plain_board_texel(uint32_t seed, float half, float x, float s);
texel_t board_end_texel(int which, float x, float y);

bool planks_grow(planks_t which, const rock_wood_t *boards, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
