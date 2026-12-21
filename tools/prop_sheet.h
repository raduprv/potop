// Prop sheet: a software renderer for looking at props (rocks above all)
// without a graphics card: a picture of several seeds, each from several
// sides and from above, shaded by their normals, the sun's shadow and
// their weathering (how open to the sky, crevices), standing on a
// checkered ground of one meter squares. No textures, no moss: it shows
// the shape, fast (a picture in a second or so, against lavapipe's ten),
// for iterating on a generator. potop_prop --sheet makes one.
//
// For looking closer: POTOP_SHEET_ZOOM (how much nearer the camera, 1:
// the whole prop) and POTOP_SHEET_CULL (back faces left out, as the game
// draws them: a triangle turned the wrong way shows as a hole). For its
// triangles: POTOP_SHEET_WIRE (their edges drawn dark over it).

#ifndef PROP_SHEET_H
#define PROP_SHEET_H

#include <stdbool.h>
#include <stdint.h>

#include "prop_grow.h"

typedef struct
{
	int width;                             // the whole picture's
	int height;
	uint8_t *pixels;                       // RGBA, the top row first
} prop_sheet_t;

#define PROP_SHEET_MAX_VIEWS 8

typedef struct
{
	int cell_width;                        // a view's (pixels)
	int cell_height;
	int view_count;                        // from the sides, around it (and one from above, with top_view)
	float yaws[PROP_SHEET_MAX_VIEWS];      // degrees: 0 looks along -z (at its +z side)
	float pitch;                           // degrees down onto it
	bool top_view;                         // one more, from straight above
	int level;                             // which level of detail (0: its own)
	float sun_yaw;                         // degrees: where the sun is
	float sun_height;                      // degrees above the horizon
} prop_sheet_settings_t;

void prop_sheet_defaults(prop_sheet_settings_t *settings);

// A picture of rows of the settings' views (a row a mesh)
bool prop_sheet_create(prop_sheet_t *sheet, const prop_sheet_settings_t *settings, int rows);
void prop_sheet_destroy(prop_sheet_t *sheet);

// Draws the mesh's views into a row, its label (a seed, its triangles...)
// at the row's left
void prop_sheet_row(prop_sheet_t *sheet, const prop_sheet_settings_t *settings, int row, const prop_mesh_t *mesh, const char *label);

bool prop_sheet_save(const prop_sheet_t *sheet, const char *path);

#endif
