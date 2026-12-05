// plaster.h - plaster over a building's frame, only looks
//
// A panel of plaster (a .wreck file's [plaster]: wreck_file.h) is not in
// the physics: it is cut into small bits (plaster_settings_t's cell_size)
// and each bit is held by the piece straight behind it (a wall's
// thickness deep at most; nothing there: it falls at once), going with it.
// A bit falls off, to fragments, when:
//
//   - a thrown thing goes through it (bits round where it went, hole_scale
//     times its radius);
//   - a blast is near (blast_reach a cube root of a kilogram: the nearer,
//     the surer);
//   - what holds it is gone or crushed, or moved off where it was put up
//     (a few crack_meters); cut while the building settles, the part behind
//     it holds it, if one is (cut later: it falls);
//   - the frame under it is bent: two bits beside each other held by
//     different pieces, pulled apart or pushed together by more than
//     crack_meters;
//   - a slice burns behind it (within fire_reach).
//
// Plain C11 and the C library, on Box3D and engine/wreck.h.

#ifndef PLASTER_H
#define PLASTER_H

#include <stdbool.h>
#include <stdint.h>

#include "fragments.h"
#include "wreck.h"
#include "wreck_file.h"

#define PLASTER_PANELS_MAX 512         // read from a file at most
#define PLASTER_COLORS_MAX 6           // its colours (the first FRAGMENT_PICTURES_PLASTER's, the rest FRAGMENT_PICTURES_PLASTERS on)
#define PLASTER_COLOR_NAME_LENGTH 24

typedef struct
{
	float cell_size;                   // meters: a panel's bits, each falling by itself
	float crack_meters;                // two bits held by different pieces pulled this much apart: both fall
	float blast_reach;                 // meters a cube root of a kilogram of explosive: what a blast shakes off
	float hole_scale;                  // a thrown thing through it takes out bits this many times its radius round where it went
	float fire_reach;                  // meters from a burning slice behind it: it falls
	float texture_meters;              // meters its pictures cover, a repeat
	bool textured;                     // its pictures can be drawn (what falls off has them too)
	uint32_t shard_color;              // what falls off, plain: the pictures' mean
	// Its colours ([plaster] colors = sage ochre ...: each
	// props/textures/house_plaster_NAME_color.png, _normal, _arm): a
	// building's [looks] plaster = NAME picks one, none the first
	char colors[PLASTER_COLORS_MAX][PLASTER_COLOR_NAME_LENGTH];
	int color_count;
} plaster_settings_t;

// WreckingBall's numbers
void plaster_settings_default(plaster_settings_t *settings);
// One of an ini's [plaster] keys (cell_size, crack_meters, blast_reach,
// hole_scale, fire_reach, texture_meters, colors); false if it is not one
bool plaster_settings_set(plaster_settings_t *settings, const char *key, const char *value);

// A colour's number by its name (0, the first, if it is none of them), the
// set of pictures it is drawn with (fragments.h), its pictures' paths
// (under data/: color, normal, ARM)
int plaster_color_find(const plaster_settings_t *settings, const char *name);
int plaster_color_pictures(int color);
void plaster_color_paths(const plaster_settings_t *settings, int color, char paths[3][128]);
// Whether a set of pictures is one of the plaster's colours
bool plaster_pictures_are_plaster(int pictures);

typedef struct plaster_s plaster_t;

// Plaster panels (in the world) over a model put up (finished): each bit
// given to what stands behind it, as it stands now. NULL out of memory
plaster_t *plaster_create(const plaster_settings_t *settings, const wreck_model_t *model, const wreck_file_plaster_t *panels, int count);
void plaster_free(plaster_t *plaster);
// Its colour (plaster_color_pictures: what it and what falls off it are
// drawn with; FRAGMENT_PICTURES_PLASTER till told)
void plaster_set_pictures(plaster_t *plaster, int pictures);

// Bits not fallen yet
int plaster_left(const plaster_t *plaster);

// After a step of the model's physics: bits moved with what holds them,
// and those that fall off to fragments (a puff of dust now and then);
// projectiles: what is thrown about now
void plaster_update(plaster_t *plaster, const plaster_settings_t *settings, const wreck_model_t *model, const fragments_projectile_t *projectiles,
	int projectile_count, fragments_t *fragments, const fragments_host_t *host);
// Blasts (x, y, z, kilograms) shaking bits off
void plaster_blasts(plaster_t *plaster, const plaster_settings_t *settings, const float blasts[][4], int blast_count, fragments_t *fragments);
void plaster_draw(const plaster_t *plaster, const plaster_settings_t *settings, fragment_draw_t draw, void *user);
// Its bits still up, each a square box of its own size (not an uneven
// flake over it), its pictures as plaster_draw lays them: a wall's plaster
// as one even sheet (WreckingBall's shells); a bit nothing holds (over a
// door, a window: it falls at the first update) left out
void plaster_draw_cells(const plaster_t *plaster, const plaster_settings_t *settings, fragment_draw_t draw, void *user);

#endif
