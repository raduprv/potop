// The picture atlas (picture_atlas.h)

#define _DEFAULT_SOURCE

#include "picture_atlas.h"

#include <SDL3/SDL.h>

#include <math.h>
#include <pthread.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bc7enc/bc7enc.h"
#include "plant_atlas_file.h"
#include "stb_image.h"
#include "tool_files.h"

#define ATLAS_SIZE 8192
// Its places are looked for on a grid this fine
#define GRID_STEP PICTURE_CELL_LEAST
// The parts it is compressed again by: each a whole number of blocks down to
// the level where it is one block (level 6)
#define TILE_SIZE 256
#define TILE_LEVELS 7
// After the levels in the file: the parts' hashes
#define TILE_TAG 0x4c495450u                    // "PTIL"

static char error_text[1024];

static void atlas_error(const char *format, ...)
{
	va_list arguments;

	va_start(arguments, format);
	vsnprintf(error_text, sizeof(error_text), format, arguments);
	va_end(arguments);
}

const char *picture_atlas_last_error(void)
{
	return error_text;
}

// ---------------------------------------------------------------------------
// Pictures

static uint8_t *read_whole_file(const char *path, size_t *size_out)
{
	FILE *file = fopen(path, "rb");
	uint8_t *data;
	long size;

	if (file == NULL)
	{
		return NULL;
	}
	fseek(file, 0, SEEK_END);
	size = ftell(file);
	fseek(file, 0, SEEK_SET);
	data = size >= 0 ? malloc((size_t)size + 1) : NULL;
	if (data == NULL || fread(data, 1, (size_t)size, file) != (size_t)size)
	{
		free(data);
		fclose(file);
		return NULL;
	}
	fclose(file);
	data[size] = 0;
	*size_out = (size_t)size;
	return data;
}

uint8_t *picture_load(const char *path, int *width_out, int *height_out)
{
	size_t size = 0;
	uint8_t *bytes = read_whole_file(path, &size);
	int channels = 0;
	uint8_t *pixels;

	if (bytes == NULL)
	{
		atlas_error("Cannot read '%s'", path);
		return NULL;
	}
	pixels = stbi_load_from_memory(bytes, (int)size, width_out, height_out, &channels, 4);
	free(bytes);
	if (pixels == NULL)
	{
		atlas_error("Cannot decode '%s' (PNG and JPEG are read): %s", path, stbi_failure_reason());
	}
	return pixels;
}

void picture_box(const uint8_t *picture, int width, int height, int box_out[4])
{
	const uint8_t threshold = 8;
	int left = width;
	int right = -1;
	int top = height;
	int bottom = -1;

	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			if (picture[((size_t)y * (size_t)width + (size_t)x) * 4 + 3] > threshold)
			{
				left = x < left ? x : left;
				right = x > right ? x : right;
				top = y < top ? y : top;
				bottom = y > bottom ? y : bottom;
			}
		}
	}
	box_out[0] = right < 0 ? 0 : left;
	box_out[1] = right < 0 ? 0 : top;
	box_out[2] = right < 0 ? width : right - left + 1;
	box_out[3] = right < 0 ? height : bottom - top + 1;
}

// Where a picture's stem is across a box of it (0..1 from the box's left):
// the middle of what is there in the box's bottom few rows
static float stem_anchor(const uint8_t *picture, int width, const int box[4])
{
	int bottom_rows = box[3] * 3 / 100 > 2 ? box[3] * 3 / 100 : 2;
	int first_row = box[1] + box[3] - bottom_rows > box[1] ? box[1] + box[3] - bottom_rows : box[1];
	double stem_sum = 0.0;
	double stem_weight = 0.0;

	for (int y = first_row; y < box[1] + box[3]; y++)
	{
		for (int x = box[0]; x < box[0] + box[2]; x++)
		{
			float alpha = (float)picture[((size_t)y * (size_t)width + (size_t)x) * 4 + 3];

			stem_sum += ((double)(x - box[0]) + 0.5) * alpha;
			stem_weight += alpha;
		}
	}
	return stem_weight > 0.0 ? (float)(stem_sum / stem_weight / (double)box[2]) : 0.5f;
}

// A month (1..12) written as at the end of a picture's name: "_m3" (0 if
// it is not one)
static int month_of_suffix(const char *suffix)
{
	int month;

	if (suffix[0] != '_' || suffix[1] != 'm' || suffix[2] < '0' || suffix[2] > '9')
	{
		return 0;
	}
	if (suffix[3] != '\0' && (suffix[3] < '0' || suffix[3] > '9' || suffix[4] != '\0'))
	{
		return 0;
	}
	month = atoi(suffix + 2);
	return month >= 1 && month <= 12 ? month : 0;
}

void picture_stem(const char *path, char *stem_out, size_t stem_size, char *extension_out, size_t extension_size)
{
	const char *slash = strrchr(path, '/');
	const char *dot = strrchr(path, '.');
	size_t length;
	char *underscore;

	if (dot == NULL || (slash != NULL && dot < slash))
	{
		dot = path + strlen(path);
	}
	length = (size_t)(dot - path);
	length = length < stem_size ? length : stem_size - 1;
	memcpy(stem_out, path, length);
	stem_out[length] = '\0';
	snprintf(extension_out, extension_size, "%s", dot);
	underscore = strrchr(stem_out, '_');
	if (underscore != NULL && month_of_suffix(underscore) > 0)
	{
		*underscore = '\0';
	}
}

void picture_months(const char *path, const char (*chosen)[PICTURE_PATH_LENGTH], char sources_out[12][PICTURE_PATH_LENGTH], bool own_out[12])
{
	char stem[PICTURE_PATH_LENGTH];
	char extension[32];
	int own_count = 0;
	bool plain;

	picture_stem(path, stem, sizeof(stem), extension, sizeof(extension));
	// (no month at the end of its name)
	plain = strlen(path) == strlen(stem) + strlen(extension);
	for (int m = 0; m < 12; m++)
	{
		char candidate[PICTURE_PATH_LENGTH + 48];

		own_out[m] = false;
		sources_out[m][0] = '\0';
		if (chosen != NULL && chosen[m][0] != '\0')
		{
			snprintf(sources_out[m], PICTURE_PATH_LENGTH, "%s", chosen[m]);
			own_out[m] = true;
		}
		else
		{
			snprintf(candidate, sizeof(candidate), "%s_m%d%s", stem, m + 1, extension);
			if (tool_file_exists(candidate))
			{
				snprintf(sources_out[m], PICTURE_PATH_LENGTH, "%s", candidate);
				own_out[m] = true;
			}
		}
		own_count += own_out[m] ? 1 : 0;
	}
	for (int m = 0; m < 12; m++)
	{
		if (own_out[m])
		{
			continue;
		}
		if (own_count == 0 || plain)
		{
			snprintf(sources_out[m], PICTURE_PATH_LENGTH, "%s", path);
			continue;
		}
		for (int back = 1; back < 12; back++)
		{
			int before = (m - back + 12) % 12;

			if (own_out[before])
			{
				snprintf(sources_out[m], PICTURE_PATH_LENGTH, "%s", sources_out[before]);
				break;
			}
		}
	}
}

// ---------------------------------------------------------------------------
// The list

static char *trimmed(char *text)
{
	char *end;

	while (*text == ' ' || *text == '\t')
	{
		text++;
	}
	end = text + strlen(text);
	while (end > text && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r' || end[-1] == '\n'))
	{
		*--end = '\0';
	}
	return text;
}

static bool power_of_two(int number)
{
	return number > 0 && (number & (number - 1)) == 0;
}

static bool cell_size_fits(int width, int height)
{
	return power_of_two(width) && power_of_two(height) && width >= PICTURE_CELL_LEAST && height >= PICTURE_CELL_LEAST
		&& width <= PICTURE_CELL_MOST && height <= PICTURE_CELL_MOST;
}

static picture_cell_t *cell_added(picture_atlas_t *atlas)
{
	picture_cell_t *cell;

	if (atlas->cell_count == atlas->cell_capacity)
	{
		int capacity = atlas->cell_capacity > 0 ? atlas->cell_capacity * 2 : 64;
		picture_cell_t *grown = realloc(atlas->cells, sizeof(picture_cell_t) * (size_t)capacity);

		if (grown == NULL)
		{
			atlas_error("Out of memory");
			return NULL;
		}
		atlas->cells = grown;
		atlas->cell_capacity = capacity;
	}
	cell = &atlas->cells[atlas->cell_count++];
	memset(cell, 0, sizeof(*cell));
	return cell;
}

static bool cells_overlap(const picture_cell_t *a, const picture_cell_t *b)
{
	return a->x < b->x + b->width && b->x < a->x + a->width && a->y < b->y + b->height && b->y < a->y + a->height;
}

// Its picture, then | m<month> = <picture> for each chosen by hand
static void read_sources(picture_cell_t *cell, char *text)
{
	bool first = true;

	for (char *part = text; part != NULL;)
	{
		char *bar = strchr(part, '|');
		char *field;

		if (bar != NULL)
		{
			*bar = '\0';
		}
		field = trimmed(part);
		if (first)
		{
			snprintf(cell->path, sizeof(cell->path), "%s", field);
		}
		else
		{
			int month = 0;
			char *equals = strchr(field, '=');

			if (equals != NULL && sscanf(field, "m%d", &month) == 1 && month >= 1 && month <= 12)
			{
				snprintf(cell->months[month - 1], PICTURE_PATH_LENGTH, "%s", trimmed(equals + 1));
			}
		}
		first = false;
		part = bar != NULL ? bar + 1 : NULL;
	}
}

bool picture_atlas_open(picture_atlas_t *atlas, const char *name, const char *data_directory)
{
	size_t length = 0;
	char *text;
	bool ok = true;
	int line_number = 0;

	memset(atlas, 0, sizeof(*atlas));
	snprintf(atlas->name, sizeof(atlas->name), "%s", name);
	snprintf(atlas->data_directory, sizeof(atlas->data_directory), "%s", data_directory);
	snprintf(atlas->ini_path, sizeof(atlas->ini_path), "%s/textures/%s.ini", data_directory, name);
	snprintf(atlas->file_name, sizeof(atlas->file_name), "textures/%s.dds", name);
	atlas->size = ATLAS_SIZE;
	text = (char *)read_whole_file(atlas->ini_path, &length);
	for (char *line = text, *next; line != NULL && ok; line = next)
	{
		char *end = strchr(line, '\n');
		char *comment;
		char *equals;
		char *key;
		picture_cell_t read;

		next = end != NULL ? end + 1 : NULL;
		if (end != NULL)
		{
			*end = '\0';
		}
		line_number++;
		comment = strchr(line, ';');
		if (comment != NULL)
		{
			*comment = '\0';
		}
		equals = strchr(line, '=');
		if (equals == NULL)
		{
			continue;
		}
		*equals = '\0';
		key = trimmed(line);
		if (strcmp(key, "size") == 0)
		{
			atlas->size = atoi(equals + 1);
			if (!power_of_two(atlas->size) || atlas->size < PICTURE_CELL_MOST || atlas->size > 16384)
			{
				atlas_error("'%s': its size is to be 2048, 4096, 8192 or 16384", atlas->ini_path);
				ok = false;
			}
			continue;
		}
		memset(&read, 0, sizeof(read));
		if (sscanf(key, "%d,%d %dx%d", &read.x, &read.y, &read.width, &read.height) != 4)
		{
			continue;
		}
		read_sources(&read, equals + 1);
		if (read.path[0] == '\0')
		{
			continue;
		}
		if (!cell_size_fits(read.width, read.height) || read.x < 0 || read.y < 0 || read.x % read.width != 0 || read.y % read.height != 0
			|| read.x + read.width > atlas->size || read.y + read.height > atlas->size)
		{
			atlas_error("'%s', line %d: no such cell ('%s')", atlas->ini_path, line_number, key);
			ok = false;
			break;
		}
		for (int i = 0; i < atlas->cell_count; i++)
		{
			if (cells_overlap(&read, &atlas->cells[i]))
			{
				atlas_error("'%s', line %d: '%s' lies over '%s'", atlas->ini_path, line_number, read.path, atlas->cells[i].path);
				ok = false;
				break;
			}
		}
		if (ok)
		{
			picture_cell_t *cell = cell_added(atlas);

			ok = cell != NULL;
			if (ok)
			{
				*cell = read;
			}
		}
	}
	free(text);
	if (!ok)
	{
		picture_atlas_close(atlas);
	}
	return ok;
}

void picture_atlas_open_alone(picture_atlas_t *atlas, const char *data_directory)
{
	memset(atlas, 0, sizeof(*atlas));
	snprintf(atlas->name, sizeof(atlas->name), "own");
	snprintf(atlas->data_directory, sizeof(atlas->data_directory), "%s", data_directory);
	atlas->alone = true;
}

void picture_atlas_close(picture_atlas_t *atlas)
{
	free(atlas->cells);
	free(atlas->pixels);
	atlas->cells = NULL;
	atlas->pixels = NULL;
	atlas->cell_count = 0;
	atlas->cell_capacity = 0;
}

static int compare_places(const void *a, const void *b)
{
	const picture_cell_t *first = *(const picture_cell_t *const *)a;
	const picture_cell_t *second = *(const picture_cell_t *const *)b;

	return first->y != second->y ? (first->y < second->y ? -1 : 1) : (first->x < second->x ? -1 : (first->x > second->x ? 1 : 0));
}

bool picture_atlas_save(const picture_atlas_t *atlas)
{
	const picture_cell_t **ordered = malloc(sizeof(*ordered) * (size_t)(atlas->cell_count + 1));
	size_t capacity = 2048 + (size_t)atlas->cell_count * (PICTURE_PATH_LENGTH * 13 + 128);
	char *text = malloc(capacity);
	size_t length = 0;
	size_t old_length = 0;
	char *old;
	bool ok = ordered != NULL && text != NULL;

	if (!ok)
	{
		atlas_error("Out of memory");
		free(ordered);
		free(text);
		return false;
	}
	for (int i = 0; i < atlas->cell_count; i++)
	{
		ordered[i] = &atlas->cells[i];
	}
	qsort(ordered, (size_t)atlas->cell_count, sizeof(*ordered), compare_places);
	length += (size_t)snprintf(text + length, capacity - length,
		"; The %s atlas, kept by the tools (tools/picture_atlas.h): where each picture is.\n"
		"; A cell: x,y widthxheight = its picture, then | m<month> = <picture> for a month's\n"
		"; own chosen by hand (those named <picture>_m1 .. _m12 beside it are found anyway).\n"
		"; Take a line out to free its place (what used it is to be made again). Without\n"
		"; this file, or with another size, all that uses the atlas is to be made again.\n\n"
		"size = %d\n\n", atlas->name, atlas->size);
	for (int i = 0; i < atlas->cell_count; i++)
	{
		const picture_cell_t *cell = ordered[i];

		length += (size_t)snprintf(text + length, capacity - length, "%d,%d %dx%d = %s", cell->x, cell->y, cell->width, cell->height, cell->path);
		for (int m = 0; m < 12; m++)
		{
			if (cell->months[m][0] != '\0')
			{
				length += (size_t)snprintf(text + length, capacity - length, " | m%d = %s", m + 1, cell->months[m]);
			}
		}
		length += (size_t)snprintf(text + length, capacity - length, "\n");
	}
	old = (char *)read_whole_file(atlas->ini_path, &old_length);
	if (old == NULL || old_length != length || memcmp(old, text, length) != 0)
	{
		FILE *file;

		tool_make_folders(atlas->ini_path);
		file = fopen(atlas->ini_path, "wb");
		ok = file != NULL && fwrite(text, 1, length, file) == length;
		ok = (file == NULL || fclose(file) == 0) && ok;
		if (!ok)
		{
			atlas_error("Cannot write '%s'", atlas->ini_path);
		}
	}
	free(old);
	free(ordered);
	free(text);
	return ok;
}

// ---------------------------------------------------------------------------
// Places

// The first free place for a cell in an atlas so large, among the first
// count cells: the rows from the top, each from the left
static bool free_place(const picture_atlas_t *atlas, int size, int count, int width, int height, int *x_out, int *y_out)
{
	int across = size / GRID_STEP;
	bool *taken = calloc((size_t)across * (size_t)across, sizeof(bool));
	bool found = false;

	if (taken == NULL)
	{
		return false;
	}
	for (int i = 0; i < count; i++)
	{
		const picture_cell_t *cell = &atlas->cells[i];

		for (int y = cell->y / GRID_STEP; y < (cell->y + cell->height) / GRID_STEP; y++)
		{
			for (int x = cell->x / GRID_STEP; x < (cell->x + cell->width) / GRID_STEP; x++)
			{
				taken[y * across + x] = true;
			}
		}
	}
	for (int y = 0; y + height <= size && !found; y += height)
	{
		for (int x = 0; x + width <= size && !found; x += width)
		{
			bool free_here = true;

			for (int v = y / GRID_STEP; v < (y + height) / GRID_STEP && free_here; v++)
			{
				for (int u = x / GRID_STEP; u < (x + width) / GRID_STEP && free_here; u++)
				{
					free_here = !taken[v * across + u];
				}
			}
			if (free_here)
			{
				*x_out = x;
				*y_out = y;
				found = true;
			}
		}
	}
	free(taken);
	return found;
}

int picture_atlas_place(picture_atlas_t *atlas, const char *path, const char (*months)[PICTURE_PATH_LENGTH], int width, int height)
{
	picture_cell_t *cell = NULL;
	int x = 0;
	int y = 0;

	if (!cell_size_fits(width, height))
	{
		atlas_error("No cells of %dx%d", width, height);
		return -1;
	}
	for (int i = 0; i < atlas->cell_count && cell == NULL; i++)
	{
		if (atlas->cells[i].width == width && atlas->cells[i].height == height && strcmp(atlas->cells[i].path, path) == 0)
		{
			cell = &atlas->cells[i];
		}
	}
	if (cell == NULL)
	{
		if (!atlas->alone && !free_place(atlas, atlas->size, atlas->cell_count, width, height, &x, &y))
		{
			atlas_error("The %s atlas is full: no place of %dx%d left for '%s' (see %s)", atlas->name, width, height, path, atlas->ini_path);
			return -1;
		}
		cell = cell_added(atlas);
		if (cell == NULL)
		{
			return -1;
		}
		snprintf(cell->path, sizeof(cell->path), "%s", path);
		cell->x = x;
		cell->y = y;
		cell->width = width;
		cell->height = height;
		if (!atlas->alone)
		{
			printf("'%s' goes in the %s atlas, %dx%d at %d,%d\n", path, atlas->name, width, height, x, y);
		}
	}
	if (months != NULL)
	{
		memcpy(cell->months, months, sizeof(cell->months));
	}
	else
	{
		memset(cell->months, 0, sizeof(cell->months));
	}
	cell->wanted = true;
	return (int)(cell - atlas->cells);
}

int picture_atlas_find(const picture_atlas_t *atlas, const char *path)
{
	for (int i = 0; i < atlas->cell_count; i++)
	{
		if (atlas->cells[i].wanted && strcmp(atlas->cells[i].path, path) == 0)
		{
			return i;
		}
	}
	return -1;
}

static int compare_heights(const void *a, const void *b)
{
	const picture_cell_t *first = a;
	const picture_cell_t *second = b;

	return first->height != second->height ? (first->height > second->height ? -1 : 1)
		: (first->width != second->width ? (first->width > second->width ? -1 : 1) : strcmp(first->path, second->path));
}

// An atlas alone: its cells put together in the smallest square they fit
static bool pack_alone(picture_atlas_t *atlas)
{
	qsort(atlas->cells, (size_t)atlas->cell_count, sizeof(picture_cell_t), compare_heights);
	for (int size = 256; size <= ATLAS_SIZE; size *= 2)
	{
		int i = 0;

		while (i < atlas->cell_count && free_place(atlas, size, i, atlas->cells[i].width, atlas->cells[i].height, &atlas->cells[i].x, &atlas->cells[i].y))
		{
			i++;
		}
		if (i == atlas->cell_count)
		{
			atlas->size = size;
			return true;
		}
	}
	atlas_error("Too many pictures for one plant");
	return false;
}

// ---------------------------------------------------------------------------
// Work shared out over the CPU

typedef struct
{
	void (*work)(void *context, int index);
	void *context;
	SDL_AtomicInt next;
	int count;
} shared_work_t;

static void *work_shared(void *argument)
{
	shared_work_t *shared = argument;

	for (int i = SDL_AddAtomicInt(&shared->next, 1); i < shared->count; i = SDL_AddAtomicInt(&shared->next, 1))
	{
		shared->work(shared->context, i);
	}
	return NULL;
}

static void share_work(void (*work)(void *context, int index), void *context, int count)
{
	enum { MOST_THREADS = 32 };
	pthread_t threads[MOST_THREADS];
	int processors = SDL_GetNumLogicalCPUCores();
	int wanted = (processors < count ? processors : count) - 1;
	int started = 0;
	shared_work_t shared;

	shared.work = work;
	shared.context = context;
	shared.count = count;
	SDL_SetAtomicInt(&shared.next, 0);
	while (started < wanted && started < MOST_THREADS && pthread_create(&threads[started], NULL, work_shared, &shared) == 0)
	{
		started++;
	}
	work_shared(&shared);
	for (int i = 0; i < started; i++)
	{
		pthread_join(threads[i], NULL);
	}
}

// ---------------------------------------------------------------------------
// The pixels

// Alpha below this in a picture is taken for none (made pictures come with a
// faint dark haze round what is in them; on the card it would darken the
// cut out edges)
static const int PICTURE_ALPHA_NOISE = 16;

// A box of a picture into a rectangle of the atlas: scaled to fit inside it
// (kept in shape, a margin round it), its bottom middle at the bottom middle
// (where the stem is), averaged down (each atlas texel the mean of the
// picture's texels it covers). Where none of them is there (alpha 0): empty
// (black, bled into later). placed_out: where it went
static void blit_scaled(uint8_t *atlas_pixels, int atlas_size, const picture_cell_t *cell, const uint8_t *picture, int picture_width,
	const int box[4], int placed_out[4])
{
	int margin = cell->width / 32 > 2 ? cell->width / 32 : 2;
	int width = box[2];
	int height = box[3];
	float fit = fminf((float)(cell->width - 2 * margin) / (float)width, (float)(cell->height - 2 * margin) / (float)height);
	int out_width = (int)((float)width * fit) > 1 ? (int)((float)width * fit) : 1;
	int out_height = (int)((float)height * fit) > 1 ? (int)((float)height * fit) : 1;
	int x0 = cell->x + (cell->width - out_width) / 2;
	int y0 = cell->y + cell->height - margin - out_height;

	for (int y = 0; y < out_height; y++)
	{
		int source_y0 = (int)((float)y / fit);
		int source_y1 = (int)((float)(y + 1) / fit);

		source_y0 = source_y0 < height ? source_y0 : height - 1;
		source_y1 = source_y1 > source_y0 ? source_y1 : source_y0 + 1;
		source_y1 = source_y1 < height ? source_y1 : height;
		for (int x = 0; x < out_width; x++)
		{
			int source_x0 = (int)((float)x / fit);
			int source_x1 = (int)((float)(x + 1) / fit);
			float sum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			float weight = 0.0f;
			float count;
			uint8_t *texel = &atlas_pixels[((size_t)(y0 + y) * (size_t)atlas_size + (size_t)(x0 + x)) * 4];

			source_x0 = source_x0 < width ? source_x0 : width - 1;
			source_x1 = source_x1 > source_x0 ? source_x1 : source_x0 + 1;
			source_x1 = source_x1 < width ? source_x1 : width;
			for (int sy = source_y0; sy < source_y1; sy++)
			{
				for (int sx = source_x0; sx < source_x1; sx++)
				{
					const uint8_t *from = &picture[((size_t)(box[1] + sy) * (size_t)picture_width + (size_t)(box[0] + sx)) * 4];
					// (a faint haze round what is there, as made pictures
					// have it: nothing; the bleeding fills it from the edge)
					float alpha = from[3] >= PICTURE_ALPHA_NOISE ? (float)from[3] / 255.0f : 0.0f;

					// Color weighed by alpha, so the edge does not take the
					// color of what is cut away
					for (int k = 0; k < 3; k++)
					{
						sum[k] += (float)from[k] * alpha;
					}
					sum[3] += alpha * 255.0f;
					weight += alpha;
				}
			}
			count = (float)((source_x1 - source_x0) * (source_y1 - source_y0));
			for (int k = 0; k < 3; k++)
			{
				texel[k] = weight > 0.0f ? (uint8_t)(sum[k] / weight + 0.5f) : 0;
			}
			texel[3] = (uint8_t)(sum[3] / count + 0.5f);
		}
	}
	placed_out[0] = x0;
	placed_out[1] = y0;
	placed_out[2] = out_width;
	placed_out[3] = out_height;
}

// Transparent texels of a cell take the color of their opaque neighbors,
// spreading out a few texels, so the mipmaps do not darken the edges
static void bleed_cell(uint8_t *pixels, int atlas_size, const picture_cell_t *cell)
{
	for (int pass = 0; pass < 8; pass++)
	{
		for (int y = cell->y; y < cell->y + cell->height; y++)
		{
			for (int x = cell->x; x < cell->x + cell->width; x++)
			{
				uint8_t *texel = &pixels[((size_t)y * (size_t)atlas_size + (size_t)x) * 4];
				int sum[3] = { 0, 0, 0 };
				int count = 0;

				if (texel[3] > 0 || (texel[0] | texel[1] | texel[2]) != 0)
				{
					continue;
				}
				for (int dy = -1; dy <= 1; dy++)
				{
					for (int dx = -1; dx <= 1; dx++)
					{
						int nx = x + dx;
						int ny = y + dy;
						const uint8_t *neighbor;

						if (nx < cell->x || ny < cell->y || nx >= cell->x + cell->width || ny >= cell->y + cell->height)
						{
							continue;
						}
						neighbor = &pixels[((size_t)ny * (size_t)atlas_size + (size_t)nx) * 4];
						if ((neighbor[0] | neighbor[1] | neighbor[2]) != 0)
						{
							sum[0] += neighbor[0];
							sum[1] += neighbor[1];
							sum[2] += neighbor[2];
							count++;
						}
					}
				}
				if (count > 0)
				{
					// 1 instead of 0, so this pass's texels are not taken for
					// empty by the next texel (they spread next pass)
					for (int k = 0; k < 3; k++)
					{
						texel[k] = (uint8_t)(sum[k] / count > 0 ? sum[k] / count : 1);
					}
				}
			}
		}
	}
}

typedef struct
{
	uint8_t *picture;
	int width;
	int height;
	int box[4];                              // what is there of its own picture
	int cut[4];                              // the box it is cut to: its own and its months'
} cell_build_t;

typedef struct
{
	picture_atlas_t *atlas;
	cell_build_t *builds;
} build_work_t;

static void load_cell(void *context, int index)
{
	build_work_t *work = context;
	picture_cell_t *cell = &work->atlas->cells[index];
	cell_build_t *build = &work->builds[index];

	cell->absent = !cell->wanted || !tool_file_exists(cell->path);
	if (!cell->absent)
	{
		build->picture = picture_load(cell->path, &build->width, &build->height);
		if (build->picture != NULL)
		{
			picture_box(build->picture, build->width, build->height, build->box);
			memcpy(build->cut, build->box, sizeof(build->cut));
		}
	}
}

static void draw_cell(void *context, int index)
{
	build_work_t *work = context;
	picture_atlas_t *atlas = work->atlas;
	picture_cell_t *cell = &atlas->cells[index];
	const cell_build_t *build = &work->builds[index];

	if (build->picture != NULL)
	{
		cell->anchor = stem_anchor(build->picture, build->width, build->cut);
		blit_scaled(atlas->pixels, atlas->size, cell, build->picture, build->width, build->cut, cell->placed);
		bleed_cell(atlas->pixels, atlas->size, cell);
	}
}

static void box_round(int box[4], const int other[4])
{
	int right = box[0] + box[2] > other[0] + other[2] ? box[0] + box[2] : other[0] + other[2];
	int bottom = box[1] + box[3] > other[1] + other[3] ? box[1] + box[3] : other[1] + other[3];

	box[0] = box[0] < other[0] ? box[0] : other[0];
	box[1] = box[1] < other[1] ? box[1] : other[1];
	box[2] = right - box[0];
	box[3] = bottom - box[1];
}

// Each cell's months: the cells that show them (of its own size), and the
// box round all of them, which each of them is cut to, so that they lie on
// one another exactly on the card
static bool join_months(picture_atlas_t *atlas, cell_build_t *builds)
{
	for (int i = 0; i < atlas->cell_count; i++)
	{
		picture_cell_t *cell = &atlas->cells[i];
		char sources[12][PICTURE_PATH_LENGTH];
		bool own[12];
		int around[4];

		if (builds[i].picture == NULL)
		{
			continue;
		}
		picture_months(cell->path, (const char (*)[PICTURE_PATH_LENGTH])cell->months, sources, own);
		memcpy(around, builds[i].box, sizeof(around));
		for (int m = 0; m < 12; m++)
		{
			cell->month_cells[m] = i;
			for (int j = 0; j < atlas->cell_count && strcmp(sources[m], cell->path) != 0; j++)
			{
				if (builds[j].picture != NULL && atlas->cells[j].width == cell->width && atlas->cells[j].height == cell->height
					&& strcmp(atlas->cells[j].path, sources[m]) == 0)
				{
					if (builds[j].width != builds[i].width || builds[j].height != builds[i].height)
					{
						atlas_error("The months' pictures of '%s' are not all of one size ('%s' is %dx%d, '%s' %dx%d)", cell->path, cell->path,
							builds[i].width, builds[i].height, sources[m], builds[j].width, builds[j].height);
						return false;
					}
					cell->month_cells[m] = j;
					box_round(around, builds[j].box);
					break;
				}
			}
		}
		for (int m = 0; m < 12; m++)
		{
			box_round(builds[cell->month_cells[m]].cut, around);
		}
	}
	return true;
}

bool picture_atlas_build(picture_atlas_t *atlas)
{
	build_work_t work = { atlas, NULL };
	bool ok = true;

	if (atlas->alone && !pack_alone(atlas))
	{
		return false;
	}
	free(atlas->pixels);
	// (from the system zeroed page by page as it is touched: a large atlas
	// with a few pictures takes little)
	atlas->pixels = calloc((size_t)atlas->size * (size_t)atlas->size, 4);
	work.builds = calloc((size_t)(atlas->cell_count + 1), sizeof(cell_build_t));
	if (atlas->pixels == NULL || work.builds == NULL)
	{
		atlas_error("Out of memory for the %s atlas", atlas->name);
		free(work.builds);
		return false;
	}
	share_work(load_cell, &work, atlas->cell_count);
	for (int i = 0; i < atlas->cell_count && ok; i++)
	{
		// (there, but not to be read: said again, whichever thread it was)
		if (!atlas->cells[i].absent && work.builds[i].picture == NULL)
		{
			atlas_error("Cannot read the picture '%s'", atlas->cells[i].path);
			ok = false;
		}
	}
	ok = ok && join_months(atlas, work.builds);
	if (ok)
	{
		share_work(draw_cell, &work, atlas->cell_count);
	}
	for (int i = 0; i < atlas->cell_count; i++)
	{
		stbi_image_free(work.builds[i].picture);
	}
	free(work.builds);
	return ok;
}

// ---------------------------------------------------------------------------
// The texture

// Eight bytes at a time (as FNV-1a, 64 bits)
static uint64_t hash_words(uint64_t hash, const uint8_t *bytes, size_t count)
{
	for (size_t i = 0; i + 8 <= count; i += 8)
	{
		uint64_t word;

		memcpy(&word, &bytes[i], 8);
		hash = (hash ^ word) * 1099511628211ull;
		hash ^= hash >> 32;
	}
	return hash;
}

// The next level down of a square: each texel the mean of four, the color
// weighed by alpha (so the cut away does not bleed in)
static void level_down(const uint8_t *pixels, int side, uint8_t *next)
{
	int half = side / 2;

	for (int y = 0; y < half; y++)
	{
		for (int x = 0; x < half; x++)
		{
			float sum[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			float weight = 0.0f;
			uint8_t *texel = &next[((size_t)y * (size_t)half + (size_t)x) * 4];

			for (int k = 0; k < 4; k++)
			{
				const uint8_t *from = &pixels[((size_t)(y * 2 + k / 2) * (size_t)side + (size_t)(x * 2 + k % 2)) * 4];
				float alpha = (float)from[3] / 255.0f + 1.0f / 1024.0f;

				for (int c = 0; c < 3; c++)
				{
					sum[c] += (float)from[c] * alpha;
				}
				sum[3] += (float)from[3];
				weight += alpha;
			}
			for (int c = 0; c < 3; c++)
			{
				texel[c] = (uint8_t)(sum[c] / weight + 0.5f);
			}
			texel[3] = (uint8_t)(sum[3] / 4.0f + 0.5f);
		}
	}
}

static size_t level_bytes(int side)
{
	return (size_t)((side + 3) / 4) * (size_t)((side + 3) / 4) * 16;
}

typedef struct
{
	const picture_atlas_t *atlas;
	bc7enc_compress_block_params parameters;
	uint8_t empty_block[16];
	uint8_t *blocks;                         // every level's, the largest first
	size_t level_offsets[16];
	const uint64_t *old_hashes;              // of the file as it is (NULL: none, all is compressed)
	uint64_t *hashes;                        // the parts', by rows
	uint8_t *small;                          // the level where a part is a block (level TILE_LEVELS - 1), whole
	SDL_AtomicInt changed;
} compress_t;

// A square of pixels' blocks into a level's, its first block at bx, by
static void compress_square(const compress_t *compress, const uint8_t *pixels, int side, int level, int bx, int by)
{
	int across = (compress->atlas->size >> level) > 4 ? (compress->atlas->size >> level) / 4 : 1;

	for (int y = 0; y < (side + 3) / 4; y++)
	{
		for (int x = 0; x < (side + 3) / 4; x++)
		{
			uint8_t texels[16 * 4];
			uint8_t any = 0;
			uint8_t *block = &compress->blocks[compress->level_offsets[level] + ((size_t)(by + y) * (size_t)across + (size_t)(bx + x)) * 16];

			for (int k = 0; k < 16; k++)
			{
				int from_x = x * 4 + k % 4 < side ? x * 4 + k % 4 : side - 1;
				int from_y = y * 4 + k / 4 < side ? y * 4 + k / 4 : side - 1;

				memcpy(&texels[k * 4], &pixels[((size_t)from_y * (size_t)side + (size_t)from_x) * 4], 4);
				any |= texels[k * 4] | texels[k * 4 + 1] | texels[k * 4 + 2] | texels[k * 4 + 3];
			}
			if (any == 0)
			{
				memcpy(block, compress->empty_block, 16);
			}
			else
			{
				bc7enc_compress_block(block, texels, &compress->parameters);
			}
		}
	}
}

static void compress_tile(void *context, int index)
{
	compress_t *compress = context;
	int size = compress->atlas->size;
	int across = size / TILE_SIZE;
	int tile_x = index % across;
	int tile_y = index / across;
	// (all its levels one after the other: less than half as much again)
	uint8_t *pixels = malloc((size_t)TILE_SIZE * TILE_SIZE * 4 * 2);
	const uint8_t *level = pixels;
	bool same;

	if (pixels == NULL)
	{
		fprintf(stderr, "Out of memory\n");
		exit(1);
	}
	for (int y = 0; y < TILE_SIZE; y++)
	{
		memcpy(&pixels[(size_t)y * TILE_SIZE * 4],
			&compress->atlas->pixels[((size_t)(tile_y * TILE_SIZE + y) * (size_t)size + (size_t)(tile_x * TILE_SIZE)) * 4], TILE_SIZE * 4);
	}
	compress->hashes[index] = hash_words(14695981039346656037ull, pixels, (size_t)TILE_SIZE * TILE_SIZE * 4);
	same = compress->old_hashes != NULL && compress->old_hashes[index] == compress->hashes[index];
	if (!same)
	{
		SDL_AddAtomicInt(&compress->changed, 1);
	}
	for (int k = 0; k < TILE_LEVELS; k++)
	{
		int side = TILE_SIZE >> k;

		if (!same)
		{
			compress_square(compress, level, side, k, tile_x * side / 4, tile_y * side / 4);
		}
		if (k + 1 < TILE_LEVELS)
		{
			uint8_t *next = (uint8_t *)level + (size_t)side * (size_t)side * 4;

			level_down(level, side, next);
			level = next;
		}
		else
		{
			for (int y = 0; y < side; y++)
			{
				memcpy(&compress->small[((size_t)(tile_y * side + y) * (size_t)(size >> k) + (size_t)(tile_x * side)) * 4],
					&level[(size_t)(y * side) * 4], (size_t)side * 4);
			}
		}
	}
	free(pixels);
}

static void fill_header(plant_atlas_file_header_t *header, int size, int level_count, uint64_t hash)
{
	memset(header, 0, sizeof(*header));
	memcpy(header->magic, "DDS ", 4);
	header->header_size = 124;
	header->flags = 0x1u | 0x2u | 0x4u | 0x1000u | 0x20000u | 0x80000u;
	header->height = (uint32_t)size;
	header->width = (uint32_t)size;
	header->linear_size = (uint32_t)level_bytes(size);
	header->level_count = (uint32_t)level_count;
	header->tag = PLANT_ATLAS_TAG;
	header->hash[0] = (uint32_t)hash;
	header->hash[1] = (uint32_t)(hash >> 32);
	header->format_size = 32;
	header->format_flags = 0x4u;
	memcpy(&header->four_cc, "DX10", 4);
	header->caps = 0x1000u | 0x400000u | 0x8u;
	header->dxgi_format = PLANT_ATLAS_DXGI_BC7_UNORM;
	header->resource_dimension = PLANT_ATLAS_DIMENSION_TEXTURE_2D;
	header->layer_count = 1;
}

// The built atlas's file: header, levels, the parts' hashes
static bool write_texture(const picture_atlas_t *atlas)
{
	static compress_t compress;
	plant_atlas_file_header_t header;
	char path[PICTURE_PATH_LENGTH * 2 + 2];
	char path_new[PICTURE_PATH_LENGTH * 2 + 8];
	int tile_count = (atlas->size / TILE_SIZE) * (atlas->size / TILE_SIZE);
	int level_count = 0;
	size_t total = 0;
	size_t whole;
	size_t old_size = 0;
	uint8_t *data;
	uint64_t *old_hashes = NULL;
	uint32_t tile_header[2] = { TILE_TAG, (uint32_t)tile_count };
	int changed;
	FILE *file;
	bool ok;

	_Static_assert(sizeof(plant_atlas_file_header_t) == 148, "the DDS header with DX10 is 148 bytes");
	memset(&compress, 0, sizeof(compress));
	compress.atlas = atlas;
	for (int side = atlas->size; side >= 1; side /= 2)
	{
		compress.level_offsets[level_count++] = total;
		total += level_bytes(side);
	}
	whole = sizeof(header) + total + sizeof(tile_header) + (size_t)tile_count * sizeof(uint64_t);
	snprintf(path, sizeof(path), "%s/%s", atlas->data_directory, atlas->file_name);
	snprintf(path_new, sizeof(path_new), "%s.new", path);
	// The file as it is, to change only what is not the same in it
	data = read_whole_file(path, &old_size);
	if (data != NULL)
	{
		uint32_t old_tiles[2] = { 0, 0 };

		memcpy(&header, data, old_size >= sizeof(header) ? sizeof(header) : 0);
		if (old_size == whole)
		{
			memcpy(old_tiles, &data[sizeof(header) + total], sizeof(old_tiles));
		}
		if (old_size == whole && header.tag == PLANT_ATLAS_TAG && (int)header.width == atlas->size && old_tiles[0] == tile_header[0]
			&& old_tiles[1] == tile_header[1])
		{
			old_hashes = malloc((size_t)tile_count * sizeof(uint64_t));
			if (old_hashes != NULL)
			{
				memcpy(old_hashes, &data[sizeof(header) + total + sizeof(tile_header)], (size_t)tile_count * sizeof(uint64_t));
			}
		}
		if (old_hashes == NULL)
		{
			free(data);
			data = NULL;
		}
	}
	data = data != NULL ? data : malloc(whole);
	compress.hashes = malloc((size_t)tile_count * sizeof(uint64_t));
	compress.small = malloc((size_t)(atlas->size >> (TILE_LEVELS - 1)) * (size_t)(atlas->size >> (TILE_LEVELS - 1)) * 4);
	if (data == NULL || compress.hashes == NULL || compress.small == NULL)
	{
		atlas_error("Out of memory for the %s atlas", atlas->name);
		free(data);
		free(compress.hashes);
		free(compress.small);
		free(old_hashes);
		return false;
	}
	compress.old_hashes = old_hashes;
	compress.blocks = &data[sizeof(header)];
	bc7enc_compress_block_init();
	compress.parameters.m_max_partitions_mode = BC7ENC_MAX_PARTITIONS1;
	compress.parameters.m_try_least_squares = BC7ENC_TRUE;
	compress.parameters.m_mode_partition_estimation_filterbank = BC7ENC_TRUE;
	compress.parameters.m_use_mode5_for_alpha = BC7ENC_TRUE;
	compress.parameters.m_use_mode7_for_alpha = BC7ENC_TRUE;
	for (int k = 0; k < 4; k++)
	{
		compress.parameters.m_weights[k] = 1;
	}
	{
		uint8_t nothing[16 * 4] = { 0 };

		bc7enc_compress_block(compress.empty_block, nothing, &compress.parameters);
	}
	share_work(compress_tile, &compress, tile_count);
	free(old_hashes);
	changed = SDL_GetAtomicInt(&compress.changed);
	if (changed == 0)
	{
		free(data);
		free(compress.hashes);
		free(compress.small);
		return true;
	}
	// The last few levels whole
	for (int k = TILE_LEVELS; k < level_count; k++)
	{
		int side = atlas->size >> k;
		uint8_t *next = malloc((size_t)side * (size_t)side * 4);

		if (next == NULL)
		{
			fprintf(stderr, "Out of memory\n");
			exit(1);
		}
		level_down(compress.small, side * 2, next);
		compress_square(&compress, next, side, k, 0, 0);
		free(compress.small);
		compress.small = next;
	}
	free(compress.small);
	fill_header(&header, atlas->size, level_count, hash_words(14695981039346656037ull, (const uint8_t *)compress.hashes, (size_t)tile_count * sizeof(uint64_t)));
	memcpy(data, &header, sizeof(header));
	memcpy(&data[sizeof(header) + total], tile_header, sizeof(tile_header));
	memcpy(&data[sizeof(header) + total + sizeof(tile_header)], compress.hashes, (size_t)tile_count * sizeof(uint64_t));
	free(compress.hashes);
	// (beside it, then in its place: the game may be reading levels of it)
	tool_make_folders(path);
	file = fopen(path_new, "wb");
	ok = file != NULL && fwrite(data, 1, whole, file) == whole;
	ok = (file == NULL || fclose(file) == 0) && ok;
	ok = ok && SDL_RenamePath(path_new, path);
	free(data);
	if (!ok)
	{
		atlas_error("Cannot write '%s'", path);
		return false;
	}
	printf("Wrote %s (%d of its %d parts changed)\n", path, changed, tile_count);
	return true;
}

bool picture_atlas_compose(const char *name, const char *data_directory)
{
	picture_atlas_t atlas;
	double used = 0.0;
	int absent_count = 0;
	bool ok;

	if (!picture_atlas_open(&atlas, name, data_directory))
	{
		return false;
	}
	for (int i = 0; i < atlas.cell_count; i++)
	{
		atlas.cells[i].wanted = true;
	}
	ok = picture_atlas_build(&atlas);
	for (int i = 0; i < atlas.cell_count && ok; i++)
	{
		absent_count += atlas.cells[i].absent ? 1 : 0;
		used += (double)atlas.cells[i].width * (double)atlas.cells[i].height;
	}
	ok = ok && write_texture(&atlas);
	if (ok)
	{
		printf("The %s atlas: %d pictures, %.0f%% of it taken\n", atlas.name, atlas.cell_count, 100.0 * used / ((double)atlas.size * (double)atlas.size));
		if (absent_count > 0)
		{
			printf("  %d of them are not there, their places left empty\n", absent_count);
		}
	}
	picture_atlas_close(&atlas);
	return ok;
}
