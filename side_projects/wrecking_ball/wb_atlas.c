// wb_atlas.c - the wreck atlas baked (see wb_atlas.h)

#include "wb_atlas.h"

#include <SDL3/SDL.h>
#include <math.h>

#include "stb_image.h"
#include "stb_image_write.h"
#include "wb_ini.h"
#include "wreck_mesh.h"

const char *const wb_atlas_names[3] = { "textures/wreck_atlas_color.png", "textures/wreck_atlas_normal.png", "textures/wreck_atlas_arm.png" };

static const char *const SUFFIXES[3] = { "_color.png", "_normal.png", "_arm.png" };

// What a column with no pictures is: grey, flat, rough
static const unsigned char PLAIN[3][4] = { { 128, 128, 128, 255 }, { 128, 128, 255, 255 }, { 255, 230, 0, 255 } };

typedef struct
{
	unsigned char *pixels;
	int width;
	int height;
} source_t;

static bool read_atlas_key(void *user, const char *section, const char *key, const char *value)
{
	wb_atlas_column_t *columns = user;
	const char *comma;
	int column;
	size_t length;

	if (SDL_strcmp(section, "atlas") != 0 || SDL_strncmp(key, "column_", 7) != 0)
	{
		return true;
	}
	column = SDL_atoi(key + 7);
	if (column < 0 || column >= WRECK_MESH_ATLAS_COLUMNS)
	{
		return true;
	}
	comma = SDL_strchr(value, ',');
	length = comma != NULL ? (size_t)(comma - value) : SDL_strlen(value);
	while (length > 0 && (value[length - 1] == ' ' || value[length - 1] == '\t'))
	{
		length--;
	}
	length = SDL_min(length, sizeof(columns[column].name) - 1);
	SDL_memcpy(columns[column].name, value, length);
	columns[column].name[length] = '\0';
	columns[column].turned = comma != NULL && SDL_atoi(comma + 1) != 0;
	return true;
}

void wb_atlas_read_columns(const char *game_ini_path, wb_atlas_column_t *columns)
{
	static const char *const defaults[4] = { "props/textures/carved_oak", "props/textures/hewn_log_dark", "props/textures/house_timber",
		"props/textures/granite" };
	static const bool turned[4] = { false, true, true, false };

	SDL_memset(columns, 0, sizeof(wb_atlas_column_t) * WRECK_MESH_ATLAS_COLUMNS);
	for (int c = 0; c < 4; c++)
	{
		SDL_strlcpy(columns[c].name, defaults[c], sizeof(columns[c].name));
		columns[c].turned = turned[c];
	}
	if (game_ini_path != NULL)
	{
		wb_ini_parse_file(game_ini_path, read_atlas_key, columns);
	}
}

// When a file was last changed (0: it is not there)
static SDL_Time changed_at(const char *path)
{
	SDL_PathInfo info;

	return SDL_GetPathInfo(path, &info) ? info.modify_time : 0;
}

// Nearest texel of a source, repeating (u, v in repeats)
static const unsigned char *texel(const source_t *source, float u, float v)
{
	int x = (int)floorf((u - floorf(u)) * (float)source->width);
	int y = (int)floorf((v - floorf(v)) * (float)source->height);

	x = SDL_clamp(x, 0, source->width - 1);
	y = SDL_clamp(y, 0, source->height - 1);
	return &source->pixels[((size_t)y * (size_t)source->width + (size_t)x) * 4];
}

bool wb_atlas_bake(const char *data_directory, bool always, char *message, size_t message_size)
{
	wb_atlas_column_t columns[WRECK_MESH_ATLAS_COLUMNS];
	char ini_path[512];
	char path[512];
	const int width = WRECK_MESH_ATLAS_COLUMNS * WRECK_MESH_ATLAS_COLUMN_PIXELS;
	const int height = WRECK_MESH_ATLAS_PIXELS;
	SDL_Time newest = 0;
	SDL_Time oldest_out = 0;
	bool all_there = true;
	unsigned char *atlas[3] = { NULL, NULL, NULL };
	bool written = true;
	uint64_t start = SDL_GetPerformanceCounter();

	SDL_snprintf(ini_path, sizeof(ini_path), "%s/wreck.ini", data_directory);
	wb_atlas_read_columns(ini_path, columns);
	// (made already, after all it is made of?)
	newest = changed_at(ini_path);
	for (int c = 0; c < WRECK_MESH_ATLAS_COLUMNS; c++)
	{
		for (int k = 0; k < 3 && columns[c].name[0] != '\0'; k++)
		{
			SDL_snprintf(path, sizeof(path), "%s/%s%s", data_directory, columns[c].name, SUFFIXES[k]);
			newest = SDL_max(newest, changed_at(path));
		}
	}
	for (int k = 0; k < 3; k++)
	{
		SDL_Time out;

		SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, wb_atlas_names[k]);
		out = changed_at(path);
		all_there = all_there && out != 0;
		oldest_out = k == 0 ? out : SDL_min(oldest_out, out);
	}
	if (!always && all_there && oldest_out >= newest)
	{
		SDL_snprintf(message, message_size, "Atlas: %s/textures/wreck_atlas_* up to date", data_directory);
		return true;
	}
	for (int k = 0; k < 3; k++)
	{
		atlas[k] = SDL_malloc((size_t)width * (size_t)height * 4);
		if (atlas[k] == NULL)
		{
			for (int j = 0; j < k; j++)
			{
				SDL_free(atlas[j]);
			}
			SDL_snprintf(message, message_size, "Atlas: out of memory");
			return false;
		}
	}
	for (int c = 0; c < WRECK_MESH_ATLAS_COLUMNS; c++)
	{
		for (int k = 0; k < 3; k++)
		{
			source_t source = { NULL, 0, 0 };
			int channels = 0;

			if (columns[c].name[0] != '\0')
			{
				SDL_snprintf(path, sizeof(path), "%s/%s%s", data_directory, columns[c].name, SUFFIXES[k]);
				source.pixels = stbi_load(path, &source.width, &source.height, &channels, 4);
				if (source.pixels == NULL)
				{
					SDL_Log("Atlas: no %s: column %d plain", path, c);
				}
			}
			for (int y = 0; y < height; y++)
			{
				for (int x = 0; x < WRECK_MESH_ATLAS_COLUMN_PIXELS; x++)
				{
					unsigned char *out = &atlas[k][((size_t)y * (size_t)width + (size_t)(c * WRECK_MESH_ATLAS_COLUMN_PIXELS + x)) * 4];
					// (where on the column, in meters: across, down; a
					// source covers a meter each way)
					float across = ((float)x + 0.5f) / (float)WRECK_MESH_ATLAS_PIXELS * WRECK_MESH_ATLAS_METERS;
					float down = ((float)y + 0.5f) / (float)WRECK_MESH_ATLAS_PIXELS * WRECK_MESH_ATLAS_METERS;
					const unsigned char *in;

					if (source.pixels == NULL)
					{
						SDL_memcpy(out, PLAIN[k], 4);
						continue;
					}
					// (turned: its grain, across it, laid down the column;
					// a normal's x and y turned with it)
					in = columns[c].turned ? texel(&source, -down, across) : texel(&source, across, down);
					SDL_memcpy(out, in, 4);
					if (columns[c].turned && k == 1)
					{
						out[0] = in[1];
						out[1] = (unsigned char)(255 - in[0]);
					}
					out[3] = 255;
				}
			}
			stbi_image_free(source.pixels);
		}
	}
	for (int k = 0; k < 3; k++)
	{
		SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, wb_atlas_names[k]);
		written = written && stbi_write_png(path, width, height, 4, atlas[k], width * 4) != 0;
		SDL_free(atlas[k]);
	}
	SDL_snprintf(message, message_size, written ? "Atlas: %s/textures/wreck_atlas_* baked in %.1f s" : "Atlas: %s/textures/wreck_atlas_* could not be written",
		data_directory, (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency());
	return written;
}
