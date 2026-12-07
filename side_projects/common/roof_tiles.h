// roof_tiles.h - roof tiles over a building's roof, in the physics only
// while knocked loose
//
// A tiled slope (a .wreck file's [tiles]: wreck_file.h; its own x along the
// eaves, y up the slope, z out of it, its middle on the boards) is laid
// with beaver tail tiles in rows, each row half a tile on from the one under
// it, each tile resting on the two under it; a shingled one ([shingles]) the
// same with wooden shingles (flat, square ended, no ridge over them), a
// slated one ([slates]) with slates (flat, square ended, as loose as the
// tiles: hung, not nailed; a ridge over them). On the roof a tile is only
// looks, held by the piece straight behind it and going with it. Knocked
// loose it is a body of its own in the physics (not a piece of the wreck):
// it slides down the roof and falls, and breaks into shards where it hits
// something hard (and soon after a blast most of those its roof throws off
// break where they are); one down on the ground and still lies there a
// while (linger_seconds) and then goes, out of the physics and the world
// (too many loose: the oldest of those at once); on a roof or a beam it
// stays in the physics. A tile comes loose when:
//
//   - a thrown thing goes through it (tiles round where it went, hole_scale
//     times its radius);
//   - a blast is near (blast_reach a cube root of a kilogram; in most of
//     that, broken where it is, its shards thrown off);
//   - what holds it is gone or crushed, or moved off where it was put up
//     (moved_meters); cut while the building settles, the part behind it
//     holds it, if one is (cut later: it comes loose);
//   - what it lies on near its top or its foot moves off as much, or goes
//     (a board sliding out from under it);
//   - a slice burns behind it;
//   - a loose tile sliding down knocks it off.
//
// Shingles are nailed: one stays on its board wherever the board goes
// (moved, fallen, a board's that slid), and none is knocked off by a loose
// one sliding over it. It comes loose only when its board is gone, crushed
// or burns behind it, when a thrown thing goes through it, near a blast
// (shingle_blast_share of a tile's reach) or near a hard knock to the
// building (roof_tiles_shock: a hit at more than shingle_shock_speed,
// those within shingle_shock_reach for each time that much more).
//
// Plain C11 and the C library, on Box3D and engine/wreck.h.

#ifndef ROOF_TILES_H
#define ROOF_TILES_H

#include <stdbool.h>
#include <stdint.h>

#include "box3d/box3d.h"
#include "fragments.h"
#include "wreck.h"
#include "wreck_file.h"

#define ROOF_TILES_PANELS_MAX 64       // read from a file at most
#define ROOF_TILE_HALF_WIDTH 0.099f    // a beaver tail tile: 19.8 by 34 cm, 1.4 thick (a tenth wider than the real 18 by 38, and shorter: fewer, touching fewer)
#define ROOF_TILE_HALF_LENGTH 0.17f
#define ROOF_TILE_HALF_THICKNESS 0.007f
#define ROOF_TILE_SPACING 0.2035f      // side by side in a row (middle to middle)
#define ROOF_TILE_GAUGE 0.165f         // a row over the one under it (each tile lies on two)
#define ROOF_SHINGLE_HALF_WIDTH 0.1f   // a wooden shingle: 20 by 50 cm, 1.2 thick (wide ones: fewer)
#define ROOF_SHINGLE_HALF_LENGTH 0.25f
#define ROOF_SHINGLE_HALF_THICKNESS 0.006f
#define ROOF_SHINGLE_SPACING 0.205f
#define ROOF_SHINGLE_GAUGE 0.2f        // (each lies on two, as a tile)
#define ROOF_SLATE_HALF_WIDTH 0.125f   // a slate: 25 by 45 cm, 1 thick (the real ones half as thick: too thin a box for the physics)
#define ROOF_SLATE_HALF_LENGTH 0.225f
#define ROOF_SLATE_HALF_THICKNESS 0.005f
#define ROOF_SLATE_SPACING 0.255f
#define ROOF_SLATE_GAUGE 0.2f          // (each lies on two, as a tile)

// A kind's sizes (roof_tile_sizes[WRECK_FILE_TILES], [WRECK_FILE_SHINGLES], [WRECK_FILE_SLATES])
typedef struct
{
	float half_width;
	float half_length;
	float half_thickness;
	float spacing;
	float gauge;
	float support_reach;               // what it lies on looked for this far up and down it from its middle
	int shape;                         // fragments.h's
	int pictures;
} roof_tile_size_t;

extern const roof_tile_size_t roof_tile_sizes[WRECK_FILE_ROOF_KINDS];
// A kind's sizes (any other: the tiles')
const roof_tile_size_t *roof_tile_size(int kind);
// How they are laid (roof_tiles_create): a slope's row r (0 at its foot)
// has its tiles' middles ROOF_TILE_HALF_LENGTH + r * gauge up from its
// foot (the gauge a hair under ROOF_TILE_GAUGE if need be, for its top
// row's tops to be at its top edge: roof_tiles_draw_slopes tells it),
// column c at (c + 0.5) spacings from its side in the even rows, c
// spacings in the odd ones; each tile tilted its foot out by twice its
// half thickness over its length (lying on the row under it)
// Each tile's piece of the pictures (roof_tile_picture_place) repeats every
// this many rows and columns (a shell's baked roof is that patch,
// side_projects/wrecking_ball/wb_tile_rows.c: the same tiles, the same
// pictures)
#define ROOF_TILE_PICTURE_PERIOD 8
// Where two slopes meet at the top (their top edges together, facing apart,
// up), a ridge of half round tiles over them (fragments.h's
// FRAGMENT_SHAPE_RIDGE), each laid over the one before it, held and
// knocked off as the tiles are
#define ROOF_RIDGE_HALF_LENGTH 0.2f    // 40 cm long
#define ROOF_RIDGE_RADIUS 0.125f       // 25 cm across (its arch's outside), 1.9 thick (fragments.h's FRAGMENT_RIDGE_INNER)
#define ROOF_RIDGE_SPACING 0.36f       // one over the one before it by 4 cm (at most: spread to end at the slopes' sides)

typedef struct
{
	float texture_meters;              // meters their pictures cover, a repeat (each tile its own piece of them)
	float blast_reach;                 // meters a cube root of a kilogram of explosive: what a blast knocks loose
	float hole_scale;                  // a thrown thing through the roof knocks loose tiles this many times its radius round where it went
	// A thrown thing through the roof, in meters round where it went
	// instead (either over 0): the tiles within shatter_reach broken where
	// they are, those within loose_reach more knocked loose
	float shatter_reach;
	float loose_reach;
	float shatter_speed;               // a loose tile stopped short by this much (meters a second) in a step breaks
	float moved_meters;                // a tile moved this far off where it was put up, with what holds it, comes loose
	int loose_most;                    // loose at once at most (the oldest of those down and still goes; 0: no limit)
	bool hit_each_other;               // loose tiles collide with one another too (false: only with everything else)
	float linger_seconds;              // a loose tile down on the ground and still lies there this long, then goes
	bool textured;                     // their pictures can be drawn (fragments of them too)
	uint32_t shard_color;              // lying and broken, plain: the pictures' mean
	float shingle_texture_meters;      // the shingles' (FRAGMENT_PICTURES_SHINGLES: textures/shingle_wood*, made by
	                                   // tools/potop_texture --size 2048 --meters 1 old_timber shingle_wood)
	bool shingles_textured;
	uint32_t shingle_shard_color;
	float shingle_blast_share;         // a blast knocks shingles loose this share of a tile's reach round it (nailed)
	float shingle_shock_speed;         // a hit to the building faster than this (meters a second) knocks shingles loose round it
	float shingle_shock_reach;         // meters round the hit, for each time faster than shingle_shock_speed it is (at most three times)
	float slate_texture_meters;        // the slates' (FRAGMENT_PICTURES_SLATES: textures/slate*, made by
	                                   // tools/potop_texture --size 2048 slate slate)
	bool slates_textured;
	uint32_t slate_shard_color;
} roof_tiles_settings_t;

// A kind's pictures' repeat (meters)
float roof_tile_texture_meters(const roof_tiles_settings_t *settings, int kind);

// WreckingBall's numbers
void roof_tiles_settings_default(roof_tiles_settings_t *settings);
// One of an ini's [tiles] keys (texture_meters, blast_reach, hole_scale, shatter_reach, loose_reach,
// shatter_speed, moved_meters, loose_most, linger_seconds,
// shingle_texture_meters, shingle_blast_share, shingle_shock_speed,
// shingle_shock_reach, slate_texture_meters); false if it is not one
bool roof_tiles_settings_set(roof_tiles_settings_t *settings, const char *key, const char *value);

typedef struct roof_tiles_s roof_tiles_t;

// Tiled slopes (in the world) over a model put up (finished): each tile
// given to what is behind it; loose ones go into physics. NULL out of
// memory
roof_tiles_t *roof_tiles_create(const roof_tiles_settings_t *settings, b3WorldId physics, const wreck_model_t *model,
	const wreck_file_plaster_t *panels, int count);
// (its loose tiles' bodies out of the physics too)
void roof_tiles_free(roof_tiles_t *tiles);

// Tiles still on the roof, and loose (bodies in the physics)
int roof_tiles_on_roof(const roof_tiles_t *tiles);
int roof_tiles_loose(const roof_tiles_t *tiles);
// Loose tiles awake in the physics
int roof_tiles_awake(const roof_tiles_t *tiles);
// The bodies of the loose tiles awake (at most most of them); how many
int roof_tiles_awake_bodies(const roof_tiles_t *tiles, b3BodyId *bodies, int most);
// Whether any loose tile still needs its updates: awake in the physics,
// waiting its turn to become a body, or down on the ground (lingering);
// those asleep on a roof or a beam need none
bool roof_tiles_moving(const roof_tiles_t *tiles, const fragments_host_t *host);

// After a step of seconds of the model's physics; projectiles: what is
// thrown about now
void roof_tiles_update(roof_tiles_t *tiles, const roof_tiles_settings_t *settings, const wreck_model_t *model,
	const fragments_projectile_t *projectiles, int projectile_count, fragments_t *fragments, const fragments_host_t *host, float seconds);
// A hard knock to the building (a hit between its pieces, or by something
// else, at a speed, meters a second): the shingles near it knocked loose
void roof_tiles_shock(roof_tiles_t *tiles, const roof_tiles_settings_t *settings, const float point[3], float speed);
// Blasts (x, y, z, kilograms) knocking tiles loose (those right by one
// broken where they are, to fragments)
void roof_tiles_blasts(roof_tiles_t *tiles, const roof_tiles_settings_t *settings, const float blasts[][4], int blast_count, fragments_t *fragments);
// Each tile on the roof or loose (FRAGMENT_SHAPE_TILE, its pictures
// FRAGMENT_PICTURES_TILES)
// Where on the pictures (meters, within a repeat of texture_meters) the
// tile in a slope's row and column is cut from: the same for the same row
// and column modulo ROOF_TILE_PICTURE_PERIOD
void roof_tile_picture_place(int row, int column, float texture_meters, float place[2]);
void roof_tiles_draw(const roof_tiles_t *tiles, const roof_tiles_settings_t *settings, fragment_draw_t draw, void *user);
// Each row's tiles on the roof, side by side with none missing between
// them: its first tile and its last as roof_tiles_draw has them, how many,
// its row (0 at its slope's foot) and its first tile's column (from its
// slope's side; see roof_tiles.h's laying) (a simplified roof: one strip a
// run)
typedef void (*roof_tiles_run_draw_t)(void *user, const fragment_instance_t *first, const fragment_instance_t *last, int count, int row,
	int first_column);
// Each slope with tiles on it: its kind (WRECK_FILE_TILES, _SHINGLES, _SLATES), its
// middle and turn (x across, y up it, z
// out), its half width and height, as put up, its rows and their gauge
// (at most ROOF_TILE_GAUGE: its top row's tops at its top edge), and how
// far each row's tiles on the roof reach across it (their sides, from its
// middle; the first over the second: none) (a roof drawn as its slopes
// alone)
typedef void (*roof_tiles_slope_draw_t)(void *user, int kind, const float middle[3], const float rotation[4], float half_width, float half_height,
	int rows, float gauge, const float (*row_reach)[2]);
void roof_tiles_draw_slopes(const roof_tiles_t *tiles, roof_tiles_slope_draw_t draw, void *user);
void roof_tiles_draw_rows(const roof_tiles_t *tiles, const roof_tiles_settings_t *settings, roof_tiles_run_draw_t draw, void *user);

#endif
