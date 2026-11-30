// The world's numbers, to change while playing: every number of the
// settings file (wrecking_ball.ini), section by section, in a Nuklear
// window: typed in, or made a tenth smaller or bigger with - and +
// (Nuklear's own number fields show two decimals: too few for these).
// A change goes to the world's settings at once; the buildings take it
// when they are put up again (R), the balls with the next throw.
//
// The settings file is the defaults (in git: new numbers are added there);
// one's own changes are saved next to it, in x.local.ini (kept out of git),
// only those that differ from the defaults, and read over them.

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
	float default_value;               // as the defaults have it
	bool whole;                        // written without a fraction
	int line;                          // its line in the file
	char text[32];                     // as it is shown and typed into
	int text_length;
} wb_setting_t;

typedef struct
{
	char path[256];                    // the defaults
	char local_path[300];              // one's own changes
	wb_setting_t entries[WB_SETTINGS_ENTRIES_MAX];
	int count;
	bool open;                         // the window shown
	bool changed;                      // since the buildings were last put up
	char message[128];                 // the last save's outcome
} wb_settings_t;

// The numbers of a settings file, one's own changes over them; false when
// it cannot be read
bool wb_settings_load(wb_settings_t *settings, const char *path);
// Where a changed number goes: section, key and its text (the world's
// settings_set); false when it is not known there
typedef bool (*wb_settings_set_t)(void *user, const char *section, const char *key, const char *value);

// The window, laid out this frame (if open); changes go to set_number(user, ...).
// true when its "put the buildings up again" button was pressed
bool wb_settings_window(wb_settings_t *settings, struct nk_context *context, wb_settings_set_t set_number, void *user, float picture_width,
	float picture_height);
// One's own changes (what differs from the defaults) into the local file
bool wb_settings_save(wb_settings_t *settings);

#endif
