// Tents: cloth hung on poles and pegged down, let hang by its own weight in
// a small simulation (once, here: in the game it does not move), with its
// poles, ropes and pegs. The cloth is sewn of widths 64 cm wide, each from
// one of three on the sheet, seen from both sides.
//
//   sheet canvas|tarp|striped|striped_blue|olive|nylon     which cloth (the last two: with metal poles, pegs and thin cords)
//   tent ridge [seed N]            3.2 m long, over a pole, open in front, its two flaps tied aside
//   tent low_ridge [seed N]        2.6 m long and low, to sleep in, one of its flaps shut
//   tent fly [seed N]              over a pole on two uprights, open all round
//   tent lean_to [seed N]          a cloth on a bar and two uprights, low at its back, open
//   tent pavilion [seed N]         round, 4 m across, a pole in its middle, a door with curtains
//   tent long [seed N]             7.4 m by 3.8 m, round at its ends, two poles
//   tent square [seed N]           3.9 m, a pole in its middle
//   tent bell [seed N]             a cone to the ground, 4.2 m across, its door's two flaps folded back
//   tent stall [seed N]            a market's: an awning on four poles, a counter with a cloth over it
//   tent dome [seed N]             a camper's, 2 m, two bent poles crossed
//   tent tunnel [seed N]           a camper's, on three hoops, 4 m long
//   tent army [seed N]             4.5 m by 3.5 m, on a frame, with walls
//
// Every one's opening looks along +z

#ifndef ROCK_TENT_H
#define ROCK_TENT_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"
#include "rock_planks.h"

#define ROCK_MAX_TENTS 8
#define TENT_REACH 5.5f                    // none has a peg farther from its middle (meters)

typedef enum
{
	TENT_RIDGE,
	TENT_LOW_RIDGE,
	TENT_FLY,
	TENT_LEAN_TO,
	TENT_PAVILION,
	TENT_LONG,
	TENT_SQUARE,
	TENT_BELL,
	TENT_STALL,
	TENT_DOME,
	TENT_TUNNEL,
	TENT_ARMY,
	TENT_KIND_COUNT,
} tent_kind_t;

typedef struct
{
	tent_kind_t kind;
	float at[2];                           // x, z
	uint32_t seed;
} rock_tent_t;

// triangles, errors: each level's. False: out of memory
bool tents_grow(planks_t cloth, const rock_tent_t *tents, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
