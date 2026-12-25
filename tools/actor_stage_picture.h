// The actors' stage drawn without a graphics card: the actor and the ground
// under one sun, with its shadow (whether a foot is on the ground shows in
// it), the ground marked every ten centimeters.

#ifndef ACTOR_STAGE_PICTURE_H
#define ACTOR_STAGE_PICTURE_H

#include <stdbool.h>
#include <stdint.h>

#include "actor_format.h"
#include "actor_stage_ground.h"

#define STAGE_VIDEO_WIDTH 1280             // the side view, and three small ones under it
#define STAGE_VIDEO_HEIGHT 800
#define STAGE_CELL_WIDTH 480               // a sheet's frame
#define STAGE_CELL_HEIGHT 320

// The actor's mesh: as in its file, and as posed (the world's)
typedef struct
{
	actor_file_vertex_t *source;
	uint32_t vertex_count;
	uint32_t *indices;
	uint32_t index_count;
	uint8_t *texture[12];                  // RGBA, each level half the one before
	int texture_width;
	int texture_height;
	int texture_levels;
	float (*fur)[4];                       // how combed, how long (NULL: it has none)
	uint32_t skin_index_count;             // the first indices: the skin; the rest cut out by the alpha
	float (*combed)[3];                    // as posed
	uint8_t *strands;                      // actor_fur.h's picture
	float (*places)[3];
	float (*normals)[3];
} stage_mesh_t;

typedef struct
{
	int width;
	int height;
	uint8_t *pixels;                       // RGB
	float *depths;                         // finer than the picture
	uint32_t *triangles;
	uint8_t *layers;                       // which of the fur's shells
	float *shadows;
	int shells;                            // of the fur (0: the skin and its tufts alone)
} stage_picture_t;

typedef struct
{
	float at[3];                           // what is looked at
	float yaw;                             // which way it faces
	bool turning;                          // the eye stays where it is as it turns
	float shadow_meters;                   // shadows so far round it (0: near it)
} stage_eye_t;

typedef struct
{
	int columns;
	int rows;
	uint8_t *pixels;
} stage_sheet_t;

bool stage_mesh_load(stage_mesh_t *mesh, const char *path);
void stage_mesh_destroy(stage_mesh_t *mesh);

bool stage_picture_create(stage_picture_t *picture, int width, int height, int shells);
void stage_picture_destroy(stage_picture_t *picture);

// A video's frame: from its side, and small ones from the front, above and
// beside
void stage_picture_video(stage_picture_t *picture, const stage_mesh_t *mesh, const stage_ground_t *ground, const stage_eye_t *eye);
// One view (side, front, above, beside, or degrees round it from its front
// and meters up: 40,0.5), this many meters wide where it is
void stage_picture_view(stage_picture_t *picture, const stage_mesh_t *mesh, const stage_ground_t *ground, const stage_eye_t *eye, const char *view,
	float meters);

bool stage_picture_save(const stage_picture_t *picture, const char *path);

bool stage_sheet_create(stage_sheet_t *sheet, int frames, int columns);
void stage_sheet_put(stage_sheet_t *sheet, int frame, const stage_picture_t *picture);
bool stage_sheet_save(stage_sheet_t *sheet, const char *path);

#endif
