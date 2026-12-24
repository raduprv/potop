// Machines and what goes with them, old and left outside: drums, cans, solar
// panels, a diesel generator, a small reactor on its skid. Of painted sheet
// metal, tubes, rubber, all from one sheet.
//
//   sheet machines
//   machine drum|red_drum|jerrycan|red_jerrycan|solar_panel|diesel_generator|reactor [seed N]
//
// Every one's front looks along +z

#ifndef ROCK_MACHINES_H
#define ROCK_MACHINES_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"
#include "rock_planks.h"

#define ROCK_MAX_MACHINES 16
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
