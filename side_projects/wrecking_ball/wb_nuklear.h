// Nuklear for WreckingBall: its context, its built in font, the SDL
// events fed to it, and what it draws turned into the interface pass'
// triangles (wb_render_set_overlay). Laid out in the picture's pixels.
//
// Which events are Nuklear's is decided from the last frame: a click or
// a wheel turn over one of its windows, or anything while one of its
// widgets is held; keys only while a text field is typed into.

#ifndef WB_NUKLEAR_H
#define WB_NUKLEAR_H

#include <stdbool.h>
#include <SDL3/SDL.h>

#include "ui_nuklear.h"
#include "wb_render.h"

typedef struct
{
	struct nk_context context;
	struct nk_font_atlas atlas;
	struct nk_font *font;
	struct nk_draw_null_texture null_texture;
	struct nk_buffer commands;
	struct nk_buffer vertices;
	struct nk_buffer elements;
	float pixels_per_point;            // the mouse comes in window points
	bool ready;
} wb_nuklear_t;

// The context and its font (its texture given to the renderer); false if
// it cannot be made
bool wb_nuklear_create(wb_nuklear_t *nuklear, wb_render_t *render, float font_pixels);
void wb_nuklear_destroy(wb_nuklear_t *nuklear);

// Between the frame's events: wb_nuklear_begin_input, each event to
// wb_nuklear_event (true: it was Nuklear's, keep it from the world), then
// wb_nuklear_end_input
void wb_nuklear_begin_input(wb_nuklear_t *nuklear, float pixels_per_point);
bool wb_nuklear_event(wb_nuklear_t *nuklear, const SDL_Event *event);
void wb_nuklear_end_input(wb_nuklear_t *nuklear);

// After the windows of the frame were laid out: their triangles to the
// renderer (between wb_render_begin_frame and wb_render_end_frame); then
// the context cleared for the next frame
void wb_nuklear_draw(wb_nuklear_t *nuklear, wb_render_t *render);

#endif
