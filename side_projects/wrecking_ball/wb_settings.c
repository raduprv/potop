// The world's numbers, to change while playing: see wb_settings.h

#include "wb_settings.h"

#include <SDL3/SDL.h>

#include "wb_ini.h"

static char *trim(char *text)
{
	size_t length;

	while (*text == ' ' || *text == '\t')
	{
		text++;
	}
	length = SDL_strlen(text);
	while (length > 0 && (text[length - 1] == ' ' || text[length - 1] == '\t' || text[length - 1] == '\r'))
	{
		text[--length] = '\0';
	}
	return text;
}

// A number written as the file had it: whole if it was, else as short as
// keeps it
static void format_value(const wb_setting_t *entry, char *text, size_t text_size);

// What is shown in its field, from its value
static void show_value(wb_setting_t *entry)
{
	format_value(entry, entry->text, sizeof(entry->text));
	entry->text_length = (int)SDL_strlen(entry->text);
}

// One's own changes over the defaults read: each number the local file
// has, in the same section, taken from it
static void read_local(wb_settings_t *settings)
{
	size_t size = 0;
	char *contents = SDL_LoadFile(settings->local_path, &size);
	char section[32] = "";
	char *line;
	char *next;

	if (contents == NULL)
	{
		return;
	}
	for (line = contents; line != NULL; line = next)
	{
		char *comment;
		char *equals;
		char *text;
		char *end;
		float value;

		next = SDL_strchr(line, '\n');
		if (next != NULL)
		{
			*next++ = '\0';
		}
		comment = SDL_strpbrk(line, ";#");
		if (comment != NULL)
		{
			*comment = '\0';
		}
		text = trim(line);
		if (*text == '[')
		{
			char *close = SDL_strchr(text, ']');

			if (close != NULL)
			{
				*close = '\0';
			}
			SDL_strlcpy(section, trim(text + 1), sizeof(section));
			continue;
		}
		equals = SDL_strchr(text, '=');
		if (equals == NULL)
		{
			continue;
		}
		*equals = '\0';
		value = (float)SDL_strtod(trim(equals + 1), &end);
		if (end == trim(equals + 1))
		{
			continue;
		}
		for (int i = 0; i < settings->count; i++)
		{
			wb_setting_t *entry = &settings->entries[i];

			if (SDL_strcmp(entry->section, section) == 0 && SDL_strcmp(entry->key, trim(text)) == 0)
			{
				entry->value = value;
				entry->first_value = value;
				show_value(entry);
				break;
			}
		}
	}
	SDL_free(contents);
}

bool wb_settings_load(wb_settings_t *settings, const char *path)
{
	size_t size = 0;
	char *contents = SDL_LoadFile(path, &size);
	char section[32] = "";
	char *line;
	char *next;
	int line_number = 0;

	SDL_zerop(settings);
	SDL_strlcpy(settings->path, path, sizeof(settings->path));
	wb_ini_local_path(path, settings->local_path, sizeof(settings->local_path));
	if (contents == NULL)
	{
		return false;
	}
	for (line = contents; line != NULL; line = next, line_number++)
	{
		char *comment;
		char *equals;
		char *text;
		char *end;
		float value;
		wb_setting_t *entry;

		next = SDL_strchr(line, '\n');
		if (next != NULL)
		{
			*next++ = '\0';
		}
		comment = SDL_strpbrk(line, ";#");
		if (comment != NULL)
		{
			*comment = '\0';
		}
		text = trim(line);
		if (*text == '[')
		{
			char *close = SDL_strchr(text, ']');

			if (close != NULL)
			{
				*close = '\0';
			}
			SDL_strlcpy(section, trim(text + 1), sizeof(section));
			continue;
		}
		equals = SDL_strchr(text, '=');
		if (equals == NULL || settings->count >= WB_SETTINGS_ENTRIES_MAX)
		{
			continue;
		}
		*equals = '\0';
		value = (float)SDL_strtod(trim(equals + 1), &end);
		// (only what is a single number)
		if (end == trim(equals + 1) || *trim(end) != '\0')
		{
			continue;
		}
		entry = &settings->entries[settings->count++];
		SDL_strlcpy(entry->section, section, sizeof(entry->section));
		SDL_strlcpy(entry->key, trim(text), sizeof(entry->key));
		entry->value = value;
		entry->first_value = value;
		entry->default_value = value;
		entry->whole = SDL_strchr(trim(equals + 1), '.') == NULL && SDL_strchr(trim(equals + 1), 'e') == NULL;
		entry->line = line_number;
		show_value(entry);
	}
	SDL_free(contents);
	read_local(settings);
	return true;
}

static void format_value(const wb_setting_t *entry, char *text, size_t text_size)
{
	if (entry->whole)
	{
		SDL_snprintf(text, text_size, "%d", (int)SDL_lroundf(entry->value));
	}
	else
	{
		SDL_snprintf(text, text_size, "%g", (double)entry->value);
	}
}

bool wb_settings_window(wb_settings_t *settings, struct nk_context *context, wreck_settings_t *model_settings, float picture_width,
	float picture_height)
{
	bool rebuild = false;
	char last_section[32] = "";
	bool section_open = false;

	// (rows as tall as the font needs, the window as wide: the font grows
	// with the picture)
	float font_height = context->style.font->height;
	float row = font_height + 8.0f;
	float scale = font_height / 15.0f;

	if (!settings->open)
	{
		return false;
	}
	if (nk_begin(context, "World settings", nk_rect(SDL_max(picture_width - 410.0f * scale, 10.0f), 85.0f * scale, 400.0f * scale, SDL_max(picture_height - 100.0f * scale, 200.0f)),
		NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_TITLE | NK_WINDOW_CLOSABLE | NK_WINDOW_MINIMIZABLE))
	{
		nk_layout_row_dynamic(context, row + 4.0f, 4);
		if (nk_button_label(context, "Rebuild (R)"))
		{
			rebuild = true;
		}
		if (nk_button_label(context, "Save"))
		{
			wb_settings_save(settings);
		}
		if (nk_button_label(context, "Defaults"))
		{
			// Every number as the defaults have it, and one's own file gone
			for (int i = 0; i < settings->count; i++)
			{
				wb_setting_t *entry = &settings->entries[i];
				char text[32];

				entry->first_value = entry->default_value;
				if (entry->value != entry->default_value)
				{
					entry->value = entry->default_value;
					show_value(entry);
					format_value(entry, text, sizeof(text));
					wreck_settings_set(model_settings, entry->section, entry->key, text);
					settings->changed = true;
				}
			}
			SDL_RemovePath(settings->local_path);
			SDL_snprintf(settings->message, sizeof(settings->message), "Defaults (%s gone)", settings->local_path);
		}
		if (nk_button_label(context, "Undo"))
		{
			for (int i = 0; i < settings->count; i++)
			{
				wb_setting_t *entry = &settings->entries[i];
				char text[32];

				if (entry->value != entry->first_value)
				{
					entry->value = entry->first_value;
					show_value(entry);
					format_value(entry, text, sizeof(text));
					wreck_settings_set(model_settings, entry->section, entry->key, text);
					settings->changed = true;
				}
			}
		}
		nk_layout_row_dynamic(context, row, 1);
		nk_label(context, settings->changed ? "Changed: press R to put the buildings up again" : (settings->message[0] != '\0' ? settings->message : " "),
			NK_TEXT_LEFT);
		for (int i = 0; i < settings->count; i++)
		{
			wb_setting_t *entry = &settings->entries[i];
			float before = entry->value;

			// A collapsible part for each section
			if (SDL_strcmp(entry->section, last_section) != 0)
			{
				if (section_open)
				{
					nk_tree_pop(context);
				}
				SDL_strlcpy(last_section, entry->section, sizeof(last_section));
				section_open = nk_tree_push_id(context, NK_TREE_TAB, entry->section[0] != '\0' ? entry->section : "(none)", NK_MINIMIZED, i) != 0;
			}
			if (!section_open)
			{
				continue;
			}
			// Its name, the number to type into, and a tenth less or more
			nk_layout_row_begin(context, NK_DYNAMIC, row, 4);
			nk_layout_row_push(context, 0.5f);
			nk_label(context, entry->key, NK_TEXT_LEFT);
			nk_layout_row_push(context, 0.3f);
			nk_edit_string(context, NK_EDIT_FIELD, entry->text, &entry->text_length, (int)sizeof(entry->text) - 1, nk_filter_float);
			nk_layout_row_push(context, 0.1f);
			if (nk_button_label(context, "-"))
			{
				entry->value = entry->whole ? entry->value - 1.0f : entry->value / 1.1f;
				show_value(entry);
			}
			nk_layout_row_push(context, 0.1f);
			if (nk_button_label(context, "+"))
			{
				entry->value = entry->whole ? entry->value + 1.0f : (entry->value == 0.0f ? 0.001f : entry->value * 1.1f);
				show_value(entry);
			}
			nk_layout_row_end(context);
			// (what was typed, once it reads as a number)
			{
				char typed[32];
				char *end;
				float value;

				SDL_memcpy(typed, entry->text, (size_t)entry->text_length);
				typed[entry->text_length] = '\0';
				value = (float)SDL_strtod(typed, &end);
				if (end != typed && *end == '\0' && value != entry->value && before == entry->value)
				{
					entry->value = value;
				}
			}
			if (entry->value != before)
			{
				char text[32];

				format_value(entry, text, sizeof(text));
				wreck_settings_set(model_settings, entry->section, entry->key, text);
				settings->changed = true;
			}
		}
		if (section_open)
		{
			nk_tree_pop(context);
		}
	}
	else
	{
		// (closed with its cross)
		settings->open = !nk_window_is_closed(context, "World settings");
	}
	nk_end(context);
	if (rebuild)
	{
		settings->changed = false;
	}
	return rebuild;
}

bool wb_settings_save(wb_settings_t *settings)
{
	SDL_IOStream *out = SDL_IOFromFile(settings->local_path, "wb");
	const char *last_section = NULL;
	int saved = 0;

	if (out == NULL)
	{
		SDL_snprintf(settings->message, sizeof(settings->message), "Could not write %s", settings->local_path);
		return false;
	}
	SDL_IOprintf(out, "; One's own changes to %s: only what differs from it, read over it.\n; Kept out of git; \"Defaults\" in the window takes it away.\n",
		settings->path);
	for (int i = 0; i < settings->count; i++)
	{
		wb_setting_t *entry = &settings->entries[i];
		char text[32];

		entry->first_value = entry->value;
		if (entry->value == entry->default_value)
		{
			continue;
		}
		if (last_section == NULL || SDL_strcmp(last_section, entry->section) != 0)
		{
			SDL_IOprintf(out, "\n[%s]\n", entry->section);
			last_section = entry->section;
		}
		format_value(entry, text, sizeof(text));
		SDL_IOprintf(out, "%s = %s\n", entry->key, text);
		saved++;
	}
	SDL_CloseIO(out);
	SDL_snprintf(settings->message, sizeof(settings->message), "Saved %d into %s", saved, settings->local_path);
	return true;
}
