// A river's bed (the console's river): from a spot it finds its own way down
// to water, the map's edge or the lowest ground it gets to, round hills,
// houses, roads and cliffs; then the ground is cut along it, winding, its
// outer banks steep and its inner ones shallow, sand on the bed, and a
// bridge is set across a straight stretch of it, a water mill by another. The bed never climbs, so
// water runs all the way. Stones and plants along its banks, water in it and
// a spring at its upper end.

#ifndef PLACE_RIVER_H
#define PLACE_RIVER_H

#include <stdbool.h>

#include "objects.h"
#include "terrain.h"
#include "water.h"

typedef enum
{
	RIVER_ENDS_IN_WATER,
	RIVER_ENDS_AT_EDGE,
	RIVER_ENDS_IN_HOLLOW           // the lowest ground it got to
} river_end_t;

typedef struct
{
	bool found;                    // a way down from there
	bool bridge_type_missing;      // objects.ini has none of that name, or no model
	bool bridge;
	bool from_lake;                // it comes out of a lake
	river_end_t end;
	float length_meters;
	float start[2];                // the upper end (x, z): where a spring goes
	float finish[2];
	float bridge_at[2];            // the bridge's middle
	bool mill;
	bool mill_type_missing;        // objects.ini has no watermill, or no model
	float mill_at[2];
	float drop_meters;             // from the first of the bed to the last
	float deepest_cut;             // (meters)
	int dressed;                   // stones and plants put along its banks
	float water_cubic_meters;
	bool spring;                   // one was put at its upper end
	int removed;                   // plants and stones that were in it
} place_river_result_t;

// bridge_type: an object type's name (bridge_stone_10), NULL: none. False:
// no memory
bool place_river(objects_t *objects, terrain_t *terrain, water_t *water, float from_x, float from_z, const char *bridge_type,
	bool with_mill, place_river_result_t *result);

#endif
