// What is left along an old road: worn out tires, and the road itself in
// pieces. Two sheets, one for each.
//
//   sheet tires
//   litter tire|tire_pile_3|tire_pile_5 [seed N]
//
//   sheet road
//   litter road_slab|road_slab_line|road_slabs_heaved|road_chunks|road_stretch|road_stretch_line [seed N]
//   litter road_way|road_way_holed|road_way_worn [seed N]
//
// The ways are a whole road's, side to side, WAY_METERS of it along z: any
// of them goes on into any other. The cracks run from one into the next
// (each keeps the pieces whose middles are on its own side), so that no
// seam runs across the road where they meet
//
// The slabs' feet are in the ground: their tops stand some centimeters over
// it. A painted line runs along z

#ifndef ROCK_ROADSIDE_H
#define ROCK_ROADSIDE_H

#include <stdbool.h>
#include <stdint.h>

#include "rock_bake.h"
#include "rock_planks.h"

#define ROCK_MAX_LITTER 16
#define LITTER_REACH 2.8f                  // none reaches farther from its middle (meters)
#define WAY_METERS 3.2f                    // how long a way's piece is
#define WAY_HALF_WIDE 2.35f

typedef enum
{
	LITTER_TIRE,
	LITTER_TIRE_PILE_3,
	LITTER_TIRE_PILE_5,
	LITTER_ROAD_SLAB,                      // (from here on, the road sheet's)
	LITTER_ROAD_SLAB_LINE,
	LITTER_ROAD_SLABS_HEAVED,
	LITTER_ROAD_CHUNKS,
	LITTER_ROAD_STRETCH,
	LITTER_ROAD_STRETCH_LINE,
	LITTER_ROAD_WAY,
	LITTER_ROAD_WAY_HOLED,
	LITTER_ROAD_WAY_WORN,
	LITTER_KIND_COUNT,
} litter_kind_t;

typedef struct
{
	litter_kind_t kind;
	float at[2];                           // x, z
	uint32_t seed;
} rock_litter_t;

// By its name in a plan. False: there is none
bool litter_kind(const char *name, litter_kind_t *kind);
// Whether it is cut from the road's sheet (else the tires')
bool litter_of_road(litter_kind_t kind);
// road: the road's sheet. triangles, errors: each level's. False: out of memory
bool roadside_grow(bool road, const rock_litter_t *litter, int count, int size, prop_mesh_t *mesh, rock_textures_t *textures, size_t triangles[PLANKS_LEVELS], float errors[PLANKS_LEVELS]);

#endif
