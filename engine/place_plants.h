// What lies and grows low: two of the new populator's pieces (the console's
// populate wood, populate plants). Both look first at what sort of place a
// spot is: under broadleaved crowns, under conifers, the woods' edge and
// their clearings, a meadow, cracked clay, its border to the grass, sand,
// arid ground, grass high up. Each kind of plant belongs to some of them
// and grows in patches of its own kind, never in a rock, a log, a trunk, on
// a road or in a house; by the water reeds and such, on lakes water lilies;
// weeds and a bush at the foot of the big rocks.

#ifndef PLACE_PLANTS_H
#define PLACE_PLANTS_H

#include <stdbool.h>

#include "objects.h"
#include "terrain.h"
#include "water.h"

typedef enum
{
	PLACE_LEAFY,                   // under broadleaved trees
	PLACE_NEEDLES,                 // under conifers
	PLACE_EDGE,                    // the woods' edges, clearings
	PLACE_MEADOW,
	PLACE_CLAY,
	PLACE_CLAY_EDGE,               // clay with grass a few meters off
	PLACE_SAND,
	PLACE_ARID,
	PLACE_HEIGHTS,                 // earth and grass far up
	PLACE_SORTS
} place_sort_t;

typedef struct
{
	int removed;
	int logs;
	int stumps;
	int branches;
	int by_water;                  // branches washed up
} place_wood_result_t;

typedef struct
{
	int removed;
	int added[PLACE_SORTS];
	int shore;
	int lilies;
	int feet;                      // at the foot of rocks
	int no_models;
} place_plants_result_t;

// After place_trees and place_rocks. Every piece of dead wood away first.
// water: as it stands now, may be NULL. False: no memory
bool place_wood(objects_t *objects, terrain_t *terrain, const water_t *water, place_wood_result_t *result);

// Last of all. Every small plant of the kinds it knows away first (a
// garden's own, a layout's, stay)
bool place_plants(objects_t *objects, terrain_t *terrain, const water_t *water, place_plants_result_t *result);

typedef struct
{
	int removed;
	int belts;                     // along the woods' edges
	int in_thickets;
	int thickets;
	int no_models;                 // kinds objects.ini has not, or without a model
} place_shrubs_result_t;

// The shrubs (hazel, hawthorn, dog rose, juniper): a belt with gaps along the
// woods' edges, thickets in the open. After place_trees and place_rocks,
// before the two above. Every one of those kinds away first
bool place_shrubs(objects_t *objects, terrain_t *terrain, const water_t *water, place_shrubs_result_t *result);

#endif
