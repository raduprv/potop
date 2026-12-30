// The files and folders the tools ask the system for, by SDL, so that it is
// the same on every system.
//
// (realpath is POSIX: who includes this defines _DEFAULT_SOURCE or
// _XOPEN_SOURCE first)

#ifndef TOOL_FILES_H
#define TOOL_FILES_H

#include <SDL3/SDL.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static inline bool tool_file_exists(const char *path)
{
	return SDL_GetPathInfo(path, NULL);
}

// The folders a file is in, made where they are missing
static inline void tool_make_folders(const char *path)
{
	const char *slash = strrchr(path, '/');
	char folder[2048];

	if (slash == NULL || slash == path)
	{
		return;
	}
	snprintf(folder, sizeof(folder), "%.*s", (int)(slash - path), path);
	if (!SDL_CreateDirectory(folder))
	{
		fprintf(stderr, "cannot make the folder '%s': %s\n", folder, SDL_GetError());
	}
}

// The whole path of what is there already, with / between its folders
// (false: there is no such thing)
static inline bool tool_real_path(const char *path, char *out, size_t out_size)
{
	char *whole;

#ifdef _WIN32
	// (_fullpath does not look whether it is there)
	whole = tool_file_exists(path) ? _fullpath(NULL, path, 0) : NULL;
#else
	whole = realpath(path, NULL);
#endif
	if (whole == NULL)
	{
		return false;
	}
	snprintf(out, out_size, "%s", whole);
	free(whole);
#ifdef _WIN32
	for (char *at = out; *at != '\0'; at++)
	{
		if (*at == '\\')
		{
			*at = '/';
		}
	}
#endif
	return true;
}

#endif
