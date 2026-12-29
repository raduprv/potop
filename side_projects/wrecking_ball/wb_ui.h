// WreckingBall's interface: a row of square buttons from the top left,
// spaced over a see through strip, each with an icon drawn at start
// (no image files: the icons are drawn in code into one texture).
//
// Each frame: wb_ui_build gives the quads to draw (wb_render_set_ui); a
// click is first offered to wb_ui_button_at.

#ifndef WB_UI_H
#define WB_UI_H

#include <stdbool.h>
#include <stdint.h>

#include "wb_render.h"

#define WB_UI_BUTTONS_MAX 16

typedef enum
{
	WB_ICON_BALL,
	WB_ICON_BOMB_BALL,
	WB_ICON_FIRE,
	WB_ICON_WATER,
	WB_ICON_RAISE,
	WB_ICON_LOWER,
	WB_ICON_BUILD,
	WB_ICON_SETTINGS,
	WB_ICON_CHARGE,
	WB_ICON_DETONATE,
	WB_ICON_MODULES,
	WB_ICON_PREVIOUS,
	WB_ICON_NEXT,
	WB_ICON_AGAIN,
	WB_ICON_COUNT
} wb_icon_t;

typedef struct
{
	float x;                           // its corner, in the picture's pixels
	float y;
	float size;
	wb_icon_t icon;
	int id;                            // what the caller knows it by
} wb_ui_button_t;

typedef struct
{
	uint8_t *atlas;                    // RGBA: the button's shape, the icons, a white square
	int atlas_width;
	int atlas_height;
	wb_ui_button_t buttons[WB_UI_BUTTONS_MAX];
	int button_count;
	float strip[4];                    // the see through strip under them: x, y, width, height
} wb_ui_t;

// The icons drawn; false without memory
bool wb_ui_create(wb_ui_t *ui);
void wb_ui_destroy(wb_ui_t *ui);

// The buttons laid out for a picture's size, in this order
void wb_ui_layout(wb_ui_t *ui, int width, int height, const int *ids, const wb_icon_t *icons, int count);
// The buttons put where the caller says instead, no strip under them
void wb_ui_place(wb_ui_t *ui, const wb_ui_button_t *buttons, int count);
// The id of the button at a point of the picture, -1 if none
int wb_ui_button_at(const wb_ui_t *ui, float x, float y);
// Whether a point is on the interface at all (a click there is not the world's)
bool wb_ui_covers(const wb_ui_t *ui, float x, float y);
// The quads to draw: the buttons with selected_id and also_selected_id
// marked (-1: none), the one under (pointer_x, pointer_y) lit; how many
// vertices were written
int wb_ui_build(const wb_ui_t *ui, int selected_id, int also_selected_id, float pointer_x, float pointer_y, wb_ui_vertex_t *vertices, int most);

#endif
