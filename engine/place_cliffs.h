// The cliffs where the mountains meet the plain: the first piece of the new
// populator (the console's populate cliffs). Every cliff and outcrop there
// is on the map is taken away first; then the mountains' feet are looked
// for (steep above, near level below), and cliff_1.. set along them in
// runs, side by side, facing out, with gaps between the runs, an outcrop
// at a run's end. The ground is fitted to each: level at its foot, up to
// its top behind it, the step between hidden in the rock. No water is
// touched, nothing that was built or laid out.

#ifndef PLACE_CLIFFS_H
#define PLACE_CLIFFS_H

#include <stdbool.h>

#include "objects.h"
#include "terrain.h"
#include "water.h"

typedef struct
{
	int removed;                   // cliffs and outcrops that were on the map
	int cliffs;
	int outcrops;
	int runs;
	int cleared;                   // plants and stones that stood where they came
	int no_models;                 // kinds objects.ini has not, or whose model does not load
	float nearest_x;               // the one nearest to where was asked
	float nearest_z;
	float nearest_meters;          // below 0: none placed
} place_cliffs_result_t;

// water: as it stands now (water_gpu_sync first), may be NULL. from_x,
// from_z: where the nearest one is told from. False: no memory
bool place_cliffs(objects_t *objects, terrain_t *terrain, const water_t *water, float from_x, float from_z, place_cliffs_result_t *result);

typedef struct
{
	int removed;                   // boulders (fallen_1..8) that were on the map
	int boulders;
	int falls;                     // in so many heaps
	int cleared;                   // plants and stones that lay where they came
	int no_models;
} place_boulders_result_t;

// The boulders that came down the mountains (populate boulders): fallen_1..8
// strewn along their feet, a big one and some lesser round it, most where the
// cliffs are, leaning, sunk in a little. The old ones away first. The ground
// stays as it is: after place_cliffs
bool place_boulders(objects_t *objects, terrain_t *terrain, const water_t *water, place_boulders_result_t *result);

typedef struct
{
	int removed;
	int river;
	int woods;
	int loose;
	int outcrops;
	int crags;                     // all round crags_x, crags_z (below 0: there are none)
	int hoodoos;                   // the same
	float crags_x;
	float crags_z;
	float hoodoos_x;
	float hoodoos_z;
	int standing;
	int tors;
	int arches;
	int cleared;                   // plants and stones that stood where they came
	int no_models;
} place_rocks_result_t;

// All the other rocks (populate rocks), each where it belongs: river stones
// in the shallows and on the banks, small ones in the woods and, with a few
// of the river's, all over the plain, boulder_1..4 out from the mountains'
// feet, outcrops in the meadows, a tor on a hilltop, standing stones in the
// open, two of each arch; the hoodoos all in one place, the crags in
// another. The old ones away first; cliffs and fallen boulders stay, the
// ground too
bool place_rocks(objects_t *objects, terrain_t *terrain, const water_t *water, place_rocks_result_t *result);

#endif
