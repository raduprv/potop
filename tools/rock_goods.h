// Things of a camp's or a yard's: benches, a privy, a fire and its spit,
// chests, crates. Put together of sawn boards, round poles, iron, stones,
// each with its place on one sheet, so that all of them share its textures.
//
//   sheet goods
//   thing bench|log_bench|outhouse|fire_spit|fire_pit|chest|open_chest|crate|long_crate|slatted_crate|open_crate|
//         table|pallet|fire_cauldron|bucket|pail [seed N]
//
// Every one's front looks along +z

#ifndef ROCK_GOODS_H
#define ROCK_GOODS_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"
#include "rock_planks.h"

#define ROCK_MAX_THINGS 32
#define THING_REACH 1.4f                   // none reaches farther from its middle (meters)

typedef enum
{
	THING_BENCH,
	THING_LOG_BENCH,
	THING_OUTHOUSE,
	THING_FIRE_SPIT,
	THING_FIRE_PIT,
	THING_CHEST,
	THING_OPEN_CHEST,
	THING_CRATE,
	THING_LONG_CRATE,
	THING_SLATTED_CRATE,
	THING_OPEN_CRATE,
	THING_TABLE,
	THING_PALLET,
	THING_FIRE_CAULDRON,
	THING_BUCKET,
	THING_PAIL,
	THING_KIND_COUNT,
} thing_kind_t;

typedef struct
{
	thing_kind_t kind;
	float at[2];                           // x, z
	uint32_t seed;
} rock_thing_t;

// By its name in a plan. False: there is none
bool goods_kind(const char *name, thing_kind_t *kind);
// triangles, errors: each level's. False: out of memory
bool goods_grow(const rock_thing_t *things, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
