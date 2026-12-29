// The files out of the APK: see wb_files.h

#include "wb_files.h"

#include <SDL3/SDL.h>

#ifdef SDL_PLATFORM_ANDROID

#include <unistd.h>

// In the APK all are under pack/ (android/build_apk.sh), named by
// pack/files.list: its first line a stamp that changes with them, then a
// path a line, in the order they are to be written (a picture baked out
// of others after them: it is checked by their times)
static const char *const LIST_ASSET = "pack/files.list";

static bool unpack_file(const char *folder, const char *path)
{
	char asset[512];
	char target[1024];
	char *slash;
	size_t size = 0;
	void *data;
	bool written;

	SDL_snprintf(asset, sizeof(asset), "pack/%s", path);
	SDL_snprintf(target, sizeof(target), "%s/%s", folder, path);
	slash = SDL_strrchr(target, '/');
	*slash = '\0';
	SDL_CreateDirectory(target);
	*slash = '/';
	data = SDL_LoadFile(asset, &size);
	written = data != NULL && SDL_SaveFile(target, data, size);
	if (!written)
	{
		SDL_Log("Files: %s: %s", path, SDL_GetError());
	}
	SDL_free(data);
	return written;
}

bool wb_files_unpack(void)
{
	const char *folder = SDL_GetAndroidInternalStoragePath();
	char stamp_path[1024];
	char *list;
	char *stamp_there;
	char *line;
	char *rest = NULL;
	const char *stamp;
	bool all = true;
	int count = 0;

	if (folder == NULL || chdir(folder) != 0)
	{
		SDL_Log("Files: no folder of our own: %s", SDL_GetError());
		return false;
	}
	list = SDL_LoadFile(LIST_ASSET, NULL);
	if (list == NULL)
	{
		SDL_Log("Files: no %s in the APK: %s", LIST_ASSET, SDL_GetError());
		return false;
	}
	SDL_snprintf(stamp_path, sizeof(stamp_path), "%s/files.stamp", folder);
	stamp_there = SDL_LoadFile(stamp_path, NULL);
	stamp = SDL_strtok_r(list, "\r\n", &rest);
	if (stamp != NULL && (stamp_there == NULL || SDL_strcmp(stamp_there, stamp) != 0))
	{
		while ((line = SDL_strtok_r(NULL, "\r\n", &rest)) != NULL)
		{
			all = unpack_file(folder, line) && all;
			count++;
		}
		SDL_Log("Files: %d laid out in %s", count, folder);
		// (told last: cut short, it is done again)
		if (all)
		{
			SDL_SaveFile(stamp_path, stamp, SDL_strlen(stamp));
		}
	}
	SDL_free(stamp_there);
	SDL_free(list);
	return all;
}

#else

bool wb_files_unpack(void)
{
	return true;
}

#endif
