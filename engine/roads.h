// The map's roads: lines (a point every two to four meters) of a kind each,
// kept with the terrain, saved with the map (map_file.c's roads.bin).
//
// Where a road runs the material map's spare byte has the number of the
// nearest segment of one, among the segments of the cell's own chunk
// (MATERIAL_NONE: no road about), some meters past the road's sides. The
// renderer sends that byte with the cells and the segments, chunk by chunk,
// in a small texture (terrain_renderer.c); the shaders look at the segments
// of the four cells round a spot and take the nearest, so a road costs
// nothing where there is none, and two of them meet halfway. What a road
// looks like is all in the shaders (terrain_materials.glsl, road_dirt).
// The scattered grass and stones ask here (roads_growth).
//
// Laying one (the ground smoothed under it, the asphalt's pieces, which are
// objects) is road_lay.h's.

#ifndef ROADS_H
#define ROADS_H

#include <stdbool.h>
#include <stdint.h>

#include "terrain.h"

// (saved with the maps: never renumbered; terrain_materials.glsl has the same)
typedef enum
{
	ROAD_DIRT,                     // a cart road: two ruts
	ROAD_PATH,                     // trodden by feet, a man wide
	ROAD_ASPHALT,                  // the bed of an old asphalt road; its pieces are objects on it
	ROAD_KIND_COUNT
} road_kind_t;

// A road's: it starts, ends in another one (it does not fade out there)
#define ROAD_STARTS_JOINED 1u
#define ROAD_ENDS_JOINED 2u
// A point's: the asphalt from here to the next point is gone
#define ROAD_POINT_GONE 1u

typedef struct
{
	float x;
	float z;
	uint32_t flags;
} road_point_t;

typedef struct
{
	road_kind_t kind;
	uint32_t flags;
	int first_point;               // in the roads' points
	int point_count;
} road_t;

// From one point of a road to its next
typedef struct
{
	float from_x;
	float from_z;
	float to_x;
	float to_z;
	float from_heading;            // which way the road runs at its ends (radians, 0: towards +x; the second within half a turn of the first)
	float to_heading;
	float from_start;              // so far along the road it begins, far away where the road starts joined
	float from_end;                // ...and so far before its end it ends
	int road;
	bool open_start;               // the road starts here, joined to none
	bool open_end;
	bool gone;                     // no asphalt on it
} road_segment_t;

// How many segments a chunk may have about it (the rest left out)
#define ROADS_MOST_IN_CHUNK 254

typedef struct roads
{
	road_t *roads;
	int road_count;
	road_point_t *points;
	int point_count;
	// Made of those
	road_segment_t *segments;
	int segment_count;
	int32_t *chunk_first;          // per chunk: where its segments begin in chunk_segments
	int32_t *chunk_count;
	int32_t *chunk_segments;
	int32_t chunk_segment_count;
	uint32_t serial;               // another whenever they change (and for another map's)
} roads_t;

// The nearest road to a spot
typedef struct
{
	road_kind_t kind;
	float across;                  // from its middle, positive to its right
	float to_end;                  // from its nearer end (negative past it; joined ends are far)
	bool gone;                     // asphalt, and none here
} road_spot_t;

// Every road replaced by these (copied). False: no memory, there are none then
bool roads_set(terrain_t *terrain, const road_t *roads, int road_count, const road_point_t *points, int point_count);
// One more (its first_point is not read)
bool roads_add(terrain_t *terrain, const road_t *road, const road_point_t *points);
void roads_remove(terrain_t *terrain, int road);
// Frees them (the terrain's end; its cells are left as they are)
void roads_free(terrain_t *terrain);

// The nearest road about (x, z), as the shaders find it. False: none there
bool roads_at(const terrain_t *terrain, float x, float z, road_spot_t *spot_out);
// The nearest line of any road within reach, however far from marked cells
// (slow: goes through all). Its number, -1: none; point_out: the nearest
// point of that line
int roads_nearest(const terrain_t *terrain, float x, float z, float reach_meters, float point_out[2]);
// How far from its middle a kind's bed reaches
float roads_bed_half_meters(road_kind_t kind);
// How well things grow, or lie, at a spot by the roads, of what they would
// without (0..1): none in the ruts nor on asphalt, right up to its sides
float roads_growth(const terrain_t *terrain, float x, float z);

#endif
