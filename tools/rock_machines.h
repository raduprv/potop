// Machines and what goes with them, old and left outside: drums, cans, solar
// panels, a diesel generator, a small reactor on its skid. Of painted sheet
// metal, tubes, rubber, all from one sheet.
//
//   sheet machines
//   machine drum|red_drum|jerrycan|red_jerrycan|solar_panel|diesel_generator|reactor [seed N]
//   machine chain_plain|chain_slack|chain_sign|chain_torn|chain_cut|chain_post|chain_old_post [seed N]
//   machine barbed_plain|barbed_sign|barbed_broken|barbed_post|chain_gate [seed N]
//   machine tin_bucket|old_bucket|white_bucket|storm_lantern|old_lantern|box_lantern|lantern_hook [seed N]
//
// The chain link fences' pieces (rock_net.h) are 2.4 m, their posts apart
// (a layout's posts): the line they stand in is z = 0, the posts behind it
//
// Every one's front looks along +z

#ifndef ROCK_MACHINES_H
#define ROCK_MACHINES_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"
#include "rock_planks.h"

#define ROCK_MAX_MACHINES 32
#define MACHINE_REACH 3.2f                 // none reaches farther from its middle (meters)

typedef enum
{
	MACHINE_DRUM,
	MACHINE_RED_DRUM,
	MACHINE_JERRYCAN,
	MACHINE_RED_JERRYCAN,
	MACHINE_SOLAR_PANEL,
	MACHINE_DIESEL_GENERATOR,
	MACHINE_REACTOR,
	MACHINE_CHAIN_PLAIN,
	MACHINE_CHAIN_SLACK,
	MACHINE_CHAIN_SIGN,
	MACHINE_CHAIN_TORN,
	MACHINE_CHAIN_CUT,
	MACHINE_CHAIN_POST,
	MACHINE_CHAIN_OLD_POST,
	MACHINE_BARBED_PLAIN,
	MACHINE_BARBED_SIGN,
	MACHINE_BARBED_BROKEN,
	MACHINE_BARBED_POST,
	MACHINE_CHAIN_GATE,
	MACHINE_TIN_BUCKET,
	MACHINE_OLD_BUCKET,
	MACHINE_WHITE_BUCKET,
	MACHINE_STORM_LANTERN,
	MACHINE_OLD_LANTERN,
	MACHINE_BOX_LANTERN,
	MACHINE_LANTERN_HOOK,
	MACHINE_KIND_COUNT,
} machine_kind_t;

typedef struct
{
	machine_kind_t kind;
	float at[2];                           // x, z
	uint32_t seed;
} rock_machine_t;

// By its name in a plan. False: there is none
bool machine_kind(const char *name, machine_kind_t *kind);
// triangles, errors: each level's. False: out of memory
bool machines_grow(const rock_machine_t *machines, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
