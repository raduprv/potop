// The world's numbers, to change while playing: every number of the
// settings file (wrecking_ball.ini), section by section, in a Nuklear
// window: typed in, or made a tenth smaller or bigger with - and +
// (Nuklear's own number fields show two decimals: too few for these). A change goes to the world's settings at once; the buildings
// take it when they are put up again (R), the balls with the next throw.
// Saved back into the same file, its comments kept.

#ifndef WB_SETTINGS_H
#define WB_SETTINGS_H

#include <stdbool.h>

#include "wb_nuklear.h"
#include "wreck.h"

#define WB_SETTINGS_ENTRIES_MAX 256

typedef struct
{
	char section[32];
	char key[48];
	float value;
	float first_value;                 // as read (to know what changed, and to go back)
	bool whole;                        // written without a fraction
	int line;                          // its line in the file
	char text[32];                     // as it is shown and typed into
	int text_length;
} wb_setting_t;

typedef struct
{
	char path[256];
	wb_setting_t entries[WB_SETTINGS_ENTRIES_MAX];
	int count;
	bool open;                         // the window shown
	bool changed;                      // since the buildings were last put up
	char message[128];                 // the last save's outcome
} wb_settings_t;

// The numbers of a settings file; false when it cannot be read
bool wb_settings_load(wb_settings_t *settings, const char *path);
// The window, laid out this frame (if open); changes go into model_settings.
// true when its "put the buildings up again" button was pressed
bool wb_settings_window(wb_settings_t *settings, struct nk_context *context, wreck_settings_t *model_settings, float picture_height);
// Into the file again, each changed number on its own line, the rest as it was
bool wb_settings_save(wb_settings_t *settings);

#endif
