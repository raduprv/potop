// What a household has lying about: wicker baskets, sacks of flour, wood for
// the fire. All from one sheet.
//
//   sheet household
//   item round_basket|long_basket|sack|tied_sack|open_sack|sack_pile|fire_logs|firewood [seed N]

#ifndef ROCK_HOUSEHOLD_H
#define ROCK_HOUSEHOLD_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"
#include "rock_planks.h"

#define ROCK_MAX_ITEMS 16
#define ITEM_REACH 1.0f                    // none reaches farther from its middle (meters)

typedef enum
{
	ITEM_ROUND_BASKET,
	ITEM_LONG_BASKET,
	ITEM_SACK,
	ITEM_TIED_SACK,
	ITEM_OPEN_SACK,
	ITEM_SACK_PILE,
	ITEM_FIRE_LOGS,
	ITEM_FIREWOOD,
	ITEM_KIND_COUNT,
} item_kind_t;

typedef struct
{
	item_kind_t kind;
	float at[2];                           // x, z
	uint32_t seed;
} rock_item_t;

// By its name in a plan. False: there is none
bool item_kind(const char *name, item_kind_t *kind);
// triangles, errors: each level's. False: out of memory
bool household_grow(const rock_item_t *items, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
