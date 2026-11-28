// The world's numbers, to change while playing: see wb_settings.h

#include "wb_settings.h"

#include <SDL3/SDL.h>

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
		entry->whole = SDL_strchr(trim(equals + 1), '.') == NULL && SDL_strchr(trim(equals + 1), 'e') == NULL;
		entry->line = line_number;
		show_value(entry);
	}
	SDL_free(contents);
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

bool wb_settings_window(wb_settings_t *settings, struct nk_context *context, wreck_settings_t *model_settings, float picture_height)
{
	bool rebuild = false;
	char last_section[32] = "";
	bool section_open = false;

	if (!settings->open)
	{
		return false;
	}
	if (nk_begin(context, "World settings", nk_rect(10.0f, 90.0f, 380.0f, SDL_max(picture_height - 110.0f, 200.0f)),
		NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_TITLE | NK_WINDOW_CLOSABLE | NK_WINDOW_MINIMIZABLE))
	{
		nk_layout_row_dynamic(context, 26.0f, 3);
		if (nk_button_label(context, "Rebuild (R)"))
		{
			rebuild = true;
		}
		if (nk_button_label(context, "Save"))
		{
			wb_settings_save(settings);
		}
		if (nk_button_label(context, "Undo all"))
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
		nk_layout_row_dynamic(context, 18.0f, 1);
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
			nk_layout_row_begin(context, NK_DYNAMIC, 22.0f, 4);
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
	size_t size = 0;
	char *contents = SDL_LoadFile(settings->path, &size);
	SDL_IOStream *out;
	char *line;
	char *next;
	int line_number = 0;
	int saved = 0;

	if (contents == NULL)
	{
		SDL_snprintf(settings->message, sizeof(settings->message), "Could not read %s", settings->path);
		return false;
	}
	out = SDL_IOFromFile(settings->path, "wb");
	if (out == NULL)
	{
		SDL_free(contents);
		SDL_snprintf(settings->message, sizeof(settings->message), "Could not write %s", settings->path);
		return false;
	}
	for (line = contents; line != NULL; line = next, line_number++)
	{
		const wb_setting_t *entry = NULL;

		next = SDL_strchr(line, '\n');
		if (next != NULL)
		{
			*next++ = '\0';
		}
		for (int i = 0; i < settings->count; i++)
		{
			if (settings->entries[i].line == line_number)
			{
				entry = &settings->entries[i];
				break;
			}
		}
		if (entry != NULL && entry->value != entry->first_value)
		{
			// key = value, and the comment after it if it had one
			char text[32];
			const char *comment = SDL_strpbrk(line, ";#");

			format_value(entry, text, sizeof(text));
			SDL_IOprintf(out, "%s = %s%s%s", entry->key, text, comment != NULL ? " " : "", comment != NULL ? comment : "");
			saved++;
		}
		else
		{
			SDL_IOprintf(out, "%s", line);
		}
		if (next != NULL)
		{
			SDL_IOprintf(out, "\n");
		}
	}
	SDL_CloseIO(out);
	SDL_free(contents);
	for (int i = 0; i < settings->count; i++)
	{
		settings->entries[i].first_value = settings->entries[i].value;
	}
	SDL_snprintf(settings->message, sizeof(settings->message), "Saved %d into %s", saved, settings->path);
	return true;
}
