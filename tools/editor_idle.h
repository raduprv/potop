// The editors' windows behind another (tools/plant_editor.c, prop_editor.c,
// house_editor.c): they do not go on drawing as fast as they can for nobody

#ifndef EDITOR_IDLE_H
#define EDITOR_IDLE_H

#include <SDL3/SDL.h>
#include <stdbool.h>

#define EDITOR_IDLE_SEEN_MS 200        // not the one used, maybe seen beside it: five frames a second
#define EDITOR_IDLE_HIDDEN_MS 500      // how often one not seen at all looks up

// At a frame's start: a window that has the keyboard goes on at once; one
// that has not sleeps until something happens to it (the mouse over it, it
// comes to the front) or its time is up. False: not seen at all, nothing
// to draw this time (its events are still to be read)
static inline bool editor_wait_turn(SDL_Window *window)
{
	SDL_WindowFlags flags = SDL_GetWindowFlags(window);
	bool hidden;

	if (flags & SDL_WINDOW_INPUT_FOCUS)
	{
		return true;
	}
	hidden = (flags & (SDL_WINDOW_MINIMIZED | SDL_WINDOW_HIDDEN | SDL_WINDOW_OCCLUDED)) != 0;
	SDL_WaitEventTimeout(NULL, hidden ? EDITOR_IDLE_HIDDEN_MS : EDITOR_IDLE_SEEN_MS);
	return !hidden;
}

#endif
