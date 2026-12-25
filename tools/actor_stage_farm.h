// A building in the actors' stage (tools/actor_stage.c): a module's .pobj
// files (tools/potop_house), what of it is solid for the rays and the
// steps, its places (spots) for the minds, all of it to draw.

#ifndef ACTOR_STAGE_FARM_H
#define ACTOR_STAGE_FARM_H

#include <stdbool.h>
#include <stdint.h>

#include "object_format.h"

typedef struct
{
	float x;                               // where it stands
	float y;
	float z;
	// Its triangles, in the world: three corners each
	float (*corners)[3];
	uint8_t (*colors)[3];                  // a triangle's
	bool *solid;                           // a triangle's: in the way (else only drawn)
	bool *shown;                           // (a collision shell is not)
	uint32_t triangle_count;
	object_file_spot_t spots[OBJECT_FILE_MAX_SPOTS];
	int spot_count;
	// The solid ones by the cells they are over
	uint32_t *cell_first;
	uint32_t *cell_triangles;
} stage_farm_t;

// The module data/modules/NAME.pmod (module_path), its parts' models in
// DIRECTORY/objects/, its byre's doors open or closed, its gates closed;
// false: why in stderr
bool stage_farm_load(stage_farm_t *farm, const char *module_path, const char *directory, float x, float y, float z, bool open);
void stage_farm_destroy(stage_farm_t *farm);

// The first solid thing from one point to another: how far (0 to 1), below
// 0: none
float stage_farm_cast(const stage_farm_t *farm, const float from[3], const float to[3]);
// The highest floor there no higher than most (base: the ground)
float stage_farm_floor(const stage_farm_t *farm, float x, float z, float most, float base);
// Whether something solid is within radius of (x, z), between two heights
bool stage_farm_blocked(const stage_farm_t *farm, float x, float z, float radius, float low, float high);
// Whether something solid is within radius of the line between two points
bool stage_farm_touches(const stage_farm_t *farm, const float from[3], const float to[3], float radius);

#endif
