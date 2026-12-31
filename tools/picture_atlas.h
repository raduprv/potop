// The picture atlas: every picture on alpha the game's things are painted
// with and that needs no maps of its own (leaves, sprigs, flowers, log
// ends...) in one texture, data/textures/pictures.dds (BC7, its levels in it:
// engine/plant_atlas_file.h), so that what stands side by side reads the same
// one. For the tools that make things (tools/plant_grow.c); potop_atlas puts
// the picture itself together.
//
// data/textures/pictures.ini lists what is in it, a cell a line: where it is,
// how large, its picture. A cell is any power of two wide and high and lies
// at a multiple of its own size (so that it stays apart from the others down
// to its smallest levels); a new one goes in the first place that is free,
// and one that is there stays where it is: what was made with it before
// still shows the right picture. The list is made by the tools as they need
// it and is not kept in git: without it all is made again (make_assets).
//
// Making something takes the list alone and its own pictures (place them,
// build, save the list); the texture is put together from all of them after
// (picture_atlas_compose): once, however many were made, and only the parts
// that changed compressed again.
//
// Another way is an atlas alone (picture_atlas_open_alone): only the pictures
// of one thing, as small as they fit in, never written: to look at it in an
// editor, or for a file that carries its own picture.

#ifndef PICTURE_ATLAS_H
#define PICTURE_ATLAS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define PICTURE_ATLAS_NAME "pictures"
#define PICTURE_PATH_LENGTH 512
#define PICTURE_CELL_LEAST 64               // pixels
#define PICTURE_CELL_MOST 2048

typedef struct
{
	char path[PICTURE_PATH_LENGTH];
	char months[12][PICTURE_PATH_LENGTH];   // a month's own, chosen by hand (empty: found beside it by name)
	int x;                                  // where it is (pixels in the atlas)
	int y;
	int width;
	int height;
	bool wanted;                            // placed (or found) since the atlas was opened: whoever opened it uses it
	bool absent;                            // its picture is not there: left empty
	// Once built:
	int placed[4];                          // where the picture itself went in it (pixels in the atlas): x, y, width, height
	float anchor;                           // where its stem is across it (0..1 of its width, from the left)
	int month_cells[12];                    // the cell shown each month (January first): its months' own pictures, or itself
} picture_cell_t;

typedef struct
{
	char name[64];
	char ini_path[PICTURE_PATH_LENGTH];
	char data_directory[PICTURE_PATH_LENGTH];
	char file_name[PICTURE_PATH_LENGTH];    // relative to data/
	int size;                               // pixels a side
	bool alone;
	picture_cell_t *cells;
	int cell_count;
	int cell_capacity;
	uint8_t *pixels;                        // once built: RGBA8, size x size
} picture_atlas_t;

// What went wrong last
const char *picture_atlas_last_error(void);

// The atlas as its list has it (none yet: empty)
bool picture_atlas_open(picture_atlas_t *atlas, const char *name, const char *data_directory);
void picture_atlas_open_alone(picture_atlas_t *atlas, const char *data_directory);
void picture_atlas_close(picture_atlas_t *atlas);

// The cell of that size with this picture, or a new one (months: 12 paths
// chosen by hand, empty ones found by name; NULL: all by name). -1: full
int picture_atlas_place(picture_atlas_t *atlas, const char *path, const char (*months)[PICTURE_PATH_LENGTH], int width, int height);
// Among the wanted ones; -1: none
int picture_atlas_find(const picture_atlas_t *atlas, const char *path);
// The pixels, the wanted cells' pictures in them (an atlas alone: its cells
// get their places now)
bool picture_atlas_build(picture_atlas_t *atlas);
// The list (written if it changed)
bool picture_atlas_save(const picture_atlas_t *atlas);
// The texture put together from every picture on the list, what changed
// compressed again (nothing did: the file is left alone)
bool picture_atlas_compose(const char *name, const char *data_directory);

// What a picture shows each month (January first): a month's own (chosen by
// hand, or found beside it by name: twig_m3.png); a month without: the
// picture itself if it is a plain one (twig.png), else the latest one before
// it round the year
void picture_months(const char *path, const char (*chosen)[PICTURE_PATH_LENGTH], char sources_out[12][PICTURE_PATH_LENGTH], bool own_out[12]);
// A picture's name without its extension and its month, and its extension
void picture_stem(const char *path, char *stem_out, size_t stem_size, char *extension_out, size_t extension_size);
// An image as RGBA8 (freed with stbi_image_free); NULL: picture_atlas_last_error
uint8_t *picture_load(const char *path, int *width_out, int *height_out);
// What of a picture is there (alpha above a trace): x, y, width, height (all
// of it if nothing is)
void picture_box(const uint8_t *picture, int width, int height, int box_out[4]);

#endif
