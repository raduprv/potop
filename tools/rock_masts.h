// What stands along old lines, dead for years: high voltage pylons, their
// wires snapped, some of their bars gone or bent; telecommunication towers,
// their antennas half taken down. Of angle iron, tubes, plates, all from
// one sheet.
//
//   sheet masts
//   mast pylon_danube|pylon_bent|pylon_portal [seed N]
//   mast tower_lattice|tower_guyed|tower_pole [seed N]
//
//   pylon_danube    44 m, two pairs of arms, the lower longer (220 kV); an arm of it hangs
//   pylon_bent      40 m, three pairs of arms, its top bent over
//   pylon_portal    37 m, a window under a bridge (400 kV, wires in pairs)
//   tower_lattice   62 m, four legs, red and white once, platforms, dishes, sector antennas
//   tower_guyed     90 m, a thin mast of three legs held by cables, its anchors up to 38 m away; one cable has snapped
//   tower_pole      48 m, a steel tube, antennas at its top
//
// A pylon's line runs along z, its arms along x. The feet go into the
// ground, deep enough for some slope. What is in the way is a coarse mesh of
// the iron alone: no wires

#ifndef ROCK_MASTS_H
#define ROCK_MASTS_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"
#include "rock_planks.h"

#define ROCK_MAX_MASTS 16
#define MAST_REACH 46.0f                   // none reaches farther from its middle (meters)

typedef enum
{
	MAST_PYLON_DANUBE,
	MAST_PYLON_BENT,
	MAST_PYLON_PORTAL,
	MAST_TOWER_LATTICE,
	MAST_TOWER_GUYED,
	MAST_TOWER_POLE,
	MAST_KIND_COUNT,
} mast_kind_t;

typedef struct
{
	mast_kind_t kind;
	float at[2];                           // x, z
	uint32_t seed;
} rock_mast_t;

// By its name in a plan. False: there is none
bool mast_kind(const char *name, mast_kind_t *kind);
// triangles, errors: each level's. False: out of memory
bool masts_grow(const rock_mast_t *masts, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
