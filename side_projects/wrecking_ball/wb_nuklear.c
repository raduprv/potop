// Nuklear for WreckingBall: see wb_nuklear.h

#include "wb_nuklear.h"

#include <stddef.h>

#define OVERLAY_VERTICES_MAX 65536
#define OVERLAY_INDICES_MAX 196608
#define OVERLAY_COMMANDS_MAX 1024

bool wb_nuklear_create(wb_nuklear_t *nuklear, wb_render_t *render, float font_pixels)
{
	const void *pixels;
	int width;
	int height;
	struct nk_font_config config;

	SDL_zerop(nuklear);
	nk_font_atlas_init_default(&nuklear->atlas);
	nk_font_atlas_begin(&nuklear->atlas);
	config = nk_font_config(font_pixels);
	config.oversample_h = 2;
	config.oversample_v = 1;
	config.range = nk_font_default_glyph_ranges();
	nuklear->font = nk_font_atlas_add_default(&nuklear->atlas, font_pixels, &config);
	pixels = nk_font_atlas_bake(&nuklear->atlas, &width, &height, NK_FONT_ATLAS_RGBA32);
	if (pixels == NULL || !wb_render_set_overlay_font(render, pixels, width, height))
	{
		nk_font_atlas_clear(&nuklear->atlas);
		return false;
	}
	// (the font's texture is the renderer's: its handle is only told apart
	// from the icons' by being 1)
	nk_font_atlas_end(&nuklear->atlas, nk_handle_id(1), &nuklear->null_texture);
	nk_font_atlas_cleanup(&nuklear->atlas);
	if (!nk_init_default(&nuklear->context, &nuklear->font->handle))
	{
		nk_font_atlas_clear(&nuklear->atlas);
		return false;
	}
	nk_buffer_init_default(&nuklear->commands);
	nk_buffer_init_default(&nuklear->vertices);
	nk_buffer_init_default(&nuklear->elements);
	nuklear->pixels_per_point = 1.0f;
	nuklear->ready = true;
	return true;
}

void wb_nuklear_destroy(wb_nuklear_t *nuklear)
{
	if (!nuklear->ready)
	{
		return;
	}
	nk_buffer_free(&nuklear->commands);
	nk_buffer_free(&nuklear->vertices);
	nk_buffer_free(&nuklear->elements);
	nk_free(&nuklear->context);
	nk_font_atlas_clear(&nuklear->atlas);
	SDL_zerop(nuklear);
}

void wb_nuklear_begin_input(wb_nuklear_t *nuklear, float pixels_per_point)
{
	nuklear->pixels_per_point = pixels_per_point;
	nk_input_begin(&nuklear->context);
}

void wb_nuklear_end_input(wb_nuklear_t *nuklear)
{
	nk_input_end(&nuklear->context);
}

static void key_to_nuklear(struct nk_context *context, SDL_Keycode key, bool down, bool control)
{
	switch (key)
	{
	case SDLK_LSHIFT:
	case SDLK_RSHIFT:
		nk_input_key(context, NK_KEY_SHIFT, down);
		break;
	case SDLK_LCTRL:
	case SDLK_RCTRL:
		nk_input_key(context, NK_KEY_CTRL, down);
		break;
	case SDLK_DELETE:
		nk_input_key(context, NK_KEY_DEL, down);
		break;
	case SDLK_RETURN:
	case SDLK_KP_ENTER:
		nk_input_key(context, NK_KEY_ENTER, down);
		break;
	case SDLK_TAB:
		nk_input_key(context, NK_KEY_TAB, down);
		break;
	case SDLK_BACKSPACE:
		nk_input_key(context, NK_KEY_BACKSPACE, down);
		break;
	case SDLK_HOME:
		nk_input_key(context, NK_KEY_TEXT_START, down);
		break;
	case SDLK_END:
		nk_input_key(context, NK_KEY_TEXT_END, down);
		break;
	case SDLK_LEFT:
		nk_input_key(context, control ? NK_KEY_TEXT_WORD_LEFT : NK_KEY_LEFT, down);
		break;
	case SDLK_RIGHT:
		nk_input_key(context, control ? NK_KEY_TEXT_WORD_RIGHT : NK_KEY_RIGHT, down);
		break;
	case SDLK_UP:
		nk_input_key(context, NK_KEY_UP, down);
		break;
	case SDLK_DOWN:
		nk_input_key(context, NK_KEY_DOWN, down);
		break;
	case SDLK_A:
		nk_input_key(context, NK_KEY_TEXT_SELECT_ALL, down && control);
		break;
	case SDLK_C:
		nk_input_key(context, NK_KEY_COPY, down && control);
		break;
	case SDLK_V:
		nk_input_key(context, NK_KEY_PASTE, down && control);
		break;
	case SDLK_X:
		nk_input_key(context, NK_KEY_CUT, down && control);
		break;
	case SDLK_Z:
		nk_input_key(context, NK_KEY_TEXT_UNDO, down && control);
		break;
	default:
		break;
	}
}

bool wb_nuklear_event(wb_nuklear_t *nuklear, const SDL_Event *event)
{
	struct nk_context *context = &nuklear->context;
	float scale = nuklear->pixels_per_point;
	// (from the last frame: is the pointer over a window, is a widget
	// held, is a text field being typed into)
	bool over = nk_window_is_any_hovered(context) != 0;
	bool held = nk_item_is_any_active(context) != 0;
	bool typing = context->text_edit.active != 0 || held;

	switch (event->type)
	{
	case SDL_EVENT_MOUSE_MOTION:
		nk_input_motion(context, (int)(event->motion.x * scale), (int)(event->motion.y * scale));
		return held;
	case SDL_EVENT_MOUSE_BUTTON_DOWN:
	case SDL_EVENT_MOUSE_BUTTON_UP:
	{
		bool down = event->type == SDL_EVENT_MOUSE_BUTTON_DOWN;
		int x = (int)(event->button.x * scale);
		int y = (int)(event->button.y * scale);
		enum nk_buttons button = event->button.button == SDL_BUTTON_LEFT ? NK_BUTTON_LEFT
			: (event->button.button == SDL_BUTTON_RIGHT ? NK_BUTTON_RIGHT : NK_BUTTON_MIDDLE);

		if (down && event->button.clicks > 1 && button == NK_BUTTON_LEFT)
		{
			nk_input_button(context, NK_BUTTON_DOUBLE, x, y, true);
		}
		nk_input_button(context, button, x, y, down);
		if (!down)
		{
			nk_input_button(context, NK_BUTTON_DOUBLE, x, y, false);
		}
		// (a release goes to both, so nothing stays held)
		return down && (over || held);
	}
	case SDL_EVENT_MOUSE_WHEEL:
		if (over)
		{
			nk_input_scroll(context, nk_vec2(event->wheel.x, event->wheel.y));
			return true;
		}
		return false;
	case SDL_EVENT_TEXT_INPUT:
		if (typing)
		{
			nk_glyph glyph;

			SDL_strlcpy(glyph, event->text.text, sizeof(glyph));
			nk_input_glyph(context, glyph);
			return true;
		}
		return false;
	case SDL_EVENT_KEY_DOWN:
	case SDL_EVENT_KEY_UP:
		key_to_nuklear(context, event->key.key, event->type == SDL_EVENT_KEY_DOWN, (event->key.mod & SDL_KMOD_CTRL) != 0);
		return context->text_edit.active != 0;
	default:
		return false;
	}
}

void wb_nuklear_draw(wb_nuklear_t *nuklear, wb_render_t *render)
{
	static const struct nk_draw_vertex_layout_element layout[] = {
		{ NK_VERTEX_POSITION, NK_FORMAT_FLOAT, offsetof(wb_ui_vertex_t, x) },
		{ NK_VERTEX_TEXCOORD, NK_FORMAT_FLOAT, offsetof(wb_ui_vertex_t, u) },
		{ NK_VERTEX_COLOR, NK_FORMAT_R32G32B32A32_FLOAT, offsetof(wb_ui_vertex_t, color) },
		{ NK_VERTEX_LAYOUT_END }
	};
	static wb_overlay_command_t commands[OVERLAY_COMMANDS_MAX];
	struct nk_convert_config config;
	const struct nk_draw_command *command;
	int command_count = 0;
	uint32_t first_index = 0;

	SDL_zero(config);
	config.vertex_layout = layout;
	config.vertex_size = sizeof(wb_ui_vertex_t);
	config.vertex_alignment = NK_ALIGNOF(wb_ui_vertex_t);
	config.tex_null = nuklear->null_texture;
	config.circle_segment_count = 22;
	config.curve_segment_count = 22;
	config.arc_segment_count = 22;
	config.global_alpha = 1.0f;
	config.shape_AA = NK_ANTI_ALIASING_ON;
	config.line_AA = NK_ANTI_ALIASING_ON;
	nk_buffer_clear(&nuklear->vertices);
	nk_buffer_clear(&nuklear->elements);
	nk_buffer_clear(&nuklear->commands);
	nk_convert(&nuklear->context, &nuklear->commands, &nuklear->vertices, &nuklear->elements, &config);
	nk_draw_foreach(command, &nuklear->context, &nuklear->commands)
	{
		wb_overlay_command_t *out;

		if (command->elem_count == 0)
		{
			continue;
		}
		if (command_count >= OVERLAY_COMMANDS_MAX)
		{
			break;
		}
		out = &commands[command_count++];
		out->first_index = first_index;
		out->index_count = command->elem_count;
		out->clip[0] = command->clip_rect.x;
		out->clip[1] = command->clip_rect.y;
		out->clip[2] = command->clip_rect.w;
		out->clip[3] = command->clip_rect.h;
		first_index += command->elem_count;
	}
	{
		int vertex_count = (int)(nk_buffer_total(&nuklear->vertices) / sizeof(wb_ui_vertex_t));
		int index_count = (int)(nk_buffer_total(&nuklear->elements) / sizeof(uint32_t));

		if (vertex_count <= OVERLAY_VERTICES_MAX && index_count <= OVERLAY_INDICES_MAX)
		{
			wb_render_set_overlay(render, nk_buffer_memory_const(&nuklear->vertices), vertex_count, nk_buffer_memory_const(&nuklear->elements),
				index_count, commands, command_count);
		}
	}
	nk_clear(&nuklear->context);
}
