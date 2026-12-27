// Laying a road on the map (roads.h): the ground smoothed under it, once,
// its line kept, an asphalt road's pieces put on it as objects. The console
// lays them now (road); whoever draws a map's roads calls the same.

#ifndef ROAD_LAY_H
#define ROAD_LAY_H

#include <stdbool.h>

#include "objects.h"
#include "roads.h"
#include "terrain.h"

typedef struct
{
	float x;
	float z;
} road_line_point_t;

// Lays a road along a line (any points, in order; it runs straight from one
// to the next and gets points of its own). An end that comes within some
// meters of a road there is already runs into that one. A dirt road and an
// asphalt one smooth the ground under them, along and across (not on a
// baked map: its ground stays), a path follows it. Asphalt: objects of the
// types road_way_1.. laid end to end, tilted with the ground, some gone
// here and there and where the ground is too uneven, something of them left
// there (road_slab_1, road_chunks.. if objects.ini has them); pieces_out
// (may be NULL): how many, 0: no such types. seed: which gaps, which
// pieces. False: too short, off the map, no memory
bool road_lay(terrain_t *terrain, objects_t *objects, road_kind_t kind, const road_line_point_t *line, int line_count, uint32_t seed,
	int *pieces_out);

// Takes the last road away, its asphalt with it; the ground back as it was
// where nothing else changed it since, if it was laid since the map was
// made or loaded. False: there is none
bool road_undo(terrain_t *terrain, objects_t *objects);
// Every road away, the ground left as it is
void road_remove_all(terrain_t *terrain, objects_t *objects);
// A new map, another one: what road_undo knew forgotten
void road_lay_forget(void);

#endif
