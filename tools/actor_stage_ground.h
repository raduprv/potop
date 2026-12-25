// The ground of the actors' stage (tools/actor_stage.c): flat, sloped, or
// with stones, logs or a ledge on it. Nothing in it stops anyone.

#ifndef ACTOR_STAGE_GROUND_H
#define ACTOR_STAGE_GROUND_H

#include <stdbool.h>
#include <stdint.h>

#include "actor_stage_farm.h"
#include "terrain.h"

#define STAGE_START_X 32.0f                // where the actor begins, facing +Z
#define STAGE_START_Z 12.0f
#define STAGE_GROUND_METERS 1.0f           // the flat ground's height
#define STAGE_LEDGE_Z 14.6f                // (its near edge)
#define STAGE_LEDGE_METERS 0.55f
#define STAGE_THINGS_MOST 200

typedef enum
{
	STAGE_FLAT,
	STAGE_SLOPE,
	STAGE_STONES,
	STAGE_CURBS,                           // blocks under the feet of one side, then of the other
	STAGE_LOGS,
	STAGE_LEDGE,
	STAGE_WILD,                            // twice as wide: trunks, logs, rocks, a fence with one side open
	STAGE_FARM                             // a building's module in the middle (stage_ground_t.farm)
} stage_scene_t;

typedef enum
{
	STAGE_STONE,                           // the top of an egg shaped one
	STAGE_LOG,                             // lying across the way
	STAGE_BLOCK
} stage_thing_kind_t;

typedef struct
{
	stage_thing_kind_t kind;
	float x;
	float z;
	float reach_x;                         // half its size
	float reach_z;
	float height;                          // over the ground
	float turn;                            // radians
} stage_thing_t;

typedef struct
{
	stage_scene_t scene;
	stage_thing_t things[STAGE_THINGS_MOST];
	int thing_count;
	const terrain_t *terrain;
	const stage_farm_t *farm;              // STAGE_FARM's
	// All of it as triangles, for drawing
	float (*places)[3];
	float (*normals)[3];
	uint8_t (*colors)[3];                  // 0 0 0: the ground's own (its marks)
	uint32_t vertex_count;
	uint32_t *indices;
	uint32_t index_count;
} stage_ground_t;

bool stage_ground_create(stage_ground_t *ground, terrain_t *terrain, stage_scene_t scene, const stage_farm_t *farm);
void stage_ground_destroy(stage_ground_t *ground, terrain_t *terrain);

// The highest of what is there: the ground (its height given) or a thing on it
float stage_ground_top(const stage_ground_t *ground, float x, float z, float ground_height);

// The next log ahead, within ten meters: how far, how high
bool stage_ground_obstacle(const stage_ground_t *ground, float x, float z, float yaw, float *ahead_out, float *height_out);

#endif
