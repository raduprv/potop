// The woods: the new populator's trees (the console's populate trees). Every
// tree and piece of dead wood on the map is taken away first; then woods are
// laid out (some 0.4 of the map: whole woods with edges and clearings, open
// land between them), well mixed, most of the kinds that belong there:
// willows and poplars by the water, oaks and hornbeams low, beeches higher,
// spruces under the mountains, palms on sand. Birches and cherries at the
// edges, a big tree alone here and there in the open, logs and stumps only
// in the woods. On the mountains only a few dwarf pines, junipers and small
// spruces, where they have earth. None in a rock, a road, a house, the
// water or another's crown.

#ifndef PLACE_TREES_H
#define PLACE_TREES_H

#include <stdbool.h>

#include "objects.h"
#include "terrain.h"
#include "water.h"

typedef struct
{
	int removed;
	int by_water;
	int low;                       // oaks, hornbeams, lindens..
	int beech;
	int spruce;
	int edge;                      // birches, cherries
	int alone;
	int groves;                    // in small groups in the open
	int palms;
	int brush;                     // dwarf pines, junipers, a few spruces up the mountains
	int dead_wood;
	float share;                   // of the map under woods (0..1)
	int no_models;
} place_trees_result_t;

// After place_cliffs and place_boulders, before place_rocks (its stones go
// by where the woods are). water: as it stands now, may be NULL. False: no
// memory
bool place_trees(objects_t *objects, terrain_t *terrain, const water_t *water, place_trees_result_t *result);

#endif
