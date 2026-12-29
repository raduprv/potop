// WreckingBall's renderer, on SDL_GPU: flat colored solids (no textures),
// lit by one sun with a shadow map and a sky/ground ambient, meant to run
// passably even on a software Vulkan (lavapipe).
//
// Everything is drawn from a few unit meshes (a box, a 12 sided prism, a
// sphere) and the ground's mesh, instanced: each instance is a place, a
// rotation, a scale along its own axes and a color. A frame:
//
//   wb_render_begin_frame       the instances emptied
//   wb_render_add_*             the frame's solids
//   wb_render_end_frame         the shadow pass, the scene pass, then the
//                               picture to the window (if there is one)
//                               and to a PNG (if asked)
//
// The picture is drawn into a texture of its own at the size given, and
// only then copied to the window: so the same pictures come out with no
// window at all (wb_render_create with window NULL), for checking from
// the command line.

#ifndef WB_RENDER_H
#define WB_RENDER_H

#include <stdbool.h>
#include <stdint.h>
#include <SDL3/SDL.h>

#include "wreck_skin.h"

typedef enum
{
	WB_MESH_BOX,                       // -1..1 on each axis: scale it by the half sizes
	WB_MESH_PRISM,                     // along X, -1..1, radius 1, 12 sides: scale by (half length, radius, radius)
	WB_MESH_SPHERE,                    // radius 1
	WB_MESH_SHARD_0,                   // a flat slab, an uneven polygon in x and z (no nearer its middle than WB_SHARD_INNER), y -1..1:
	WB_MESH_SHARD_1,                   // scale by (half across, half thickness, half across); three of them, each its own
	WB_MESH_SHARD_2,
	WB_MESH_FLAKE_0,                   // the shards' faces up and down only, no sides
	WB_MESH_FLAKE_1,
	WB_MESH_FLAKE_2,
	WB_MESH_TILE,                      // a beaver tail roof tile: flat, square at its top (-z), round at its foot (+z), in x and z -1..1, y -1..1
	WB_MESH_RIDGE,                     // a half round ridge tile (fragments.h's FRAGMENT_SHAPE_RIDGE)
	WB_MESH_TERRAIN,                   // the ground, in world space (wb_render_set_terrain)
	WB_MESH_COUNT
} wb_mesh_t;

#define WB_SHARD_INNER 0.68f           // a shard mesh's edge is nowhere nearer its middle than this

typedef struct
{
	float eye[3];
	float target[3];
	float vertical_field_of_view_degrees;
} wb_camera_t;

typedef struct wb_render_s wb_render_t;

// A corner of the interface's quads: the picture's pixels (from its top
// left), the atlas' coordinates, a tint (as it shows, not lit)
typedef struct
{
	float x;
	float y;
	float u;
	float v;
	float color[4];
} wb_ui_vertex_t;

// shader_directory: where the .spv files are. window NULL: no window, the
// pictures only saved
wb_render_t *wb_render_create(SDL_Window *window, int width, int height, const char *shader_directory);
void wb_render_destroy(wb_render_t *render);

// Skinned meshes: a model's own mesh drawn over its pieces, each vertex
// riding the piece that holds it (a tree's wood and foliage as they look).
// The vertices are in the building's frame as it was put up, which its
// pieces' bodies carry; each frame the caller gives each piece's body's
// place. Its materials, each a picture (RGBA8, sRGB, cut out where clear)
// and the next index_counts[m] of the indices. A handle, -1 if it cannot be
// made
#define WB_SKINS_MAX 16
#define WB_SKIN_PIECES_MAX 2048
#define WB_SKIN_MATERIALS_MAX 16
#define WB_SKIN_STILL WRECK_SKIN_STILL   // a vertex's piece: none, it never moves (a house's stone footing)
// (side_projects/common's: wreck_skin.h)
typedef wreck_skin_vertex_t wb_skin_vertex_t;

#define WB_SKIN_NONE WRECK_SKIN_NONE

int wb_render_add_skin(wb_render_t *render, const wb_skin_vertex_t *vertices, int vertex_count, const uint32_t *indices, int material_count,
	const uint32_t *index_counts, const uint8_t *const *pictures, const int (*picture_sizes)[2]);
void wb_render_remove_skin(wb_render_t *render, int skin);
// Its vertices and triangles again (which piece holds each vertex changed,
// triangles cut where pieces were cut: more of both)
void wb_render_set_skin_mesh(wb_render_t *render, int skin, const wb_skin_vertex_t *vertices, int vertex_count, const uint32_t *indices,
	const uint32_t *index_counts);
// Where each piece's body is: x y z, then 1 if the piece is there (0: not
// drawn), then its turn x y z w
void wb_render_set_skin_pieces(wb_render_t *render, int skin, const float (*pieces)[8], int piece_count);
// The textured shapes (drawn with a set of pictures: wb_render_set_pictures)
typedef enum
{
	WB_TEXTURED_FLAKE_0,               // plaster's uneven flakes (WB_MESH_FLAKE_)
	WB_TEXTURED_FLAKE_1,
	WB_TEXTURED_FLAKE_2,
	WB_TEXTURED_BOX,                   // plaster's square bits
	WB_TEXTURED_TILE,                  // a roof tile (WB_MESH_TILE)
	WB_TEXTURED_SHARDS_RESERVED_0,     // (the shards, for wb_render_add_pictured)
	WB_TEXTURED_SHARDS_RESERVED_1,
	WB_TEXTURED_SHARDS_RESERVED_2,
	WB_TEXTURED_SHARDS_RESERVED_3,
	WB_TEXTURED_SHARDS_RESERVED_4,
	WB_TEXTURED_SHARDS_RESERVED_5,
	WB_TEXTURED_WOOD_BOX,              // a wooden box piece, with the wood's pictures (placing's w: WB_PLACING_SOLID)
	WB_TEXTURED_WOOD_LOG,              // a wooden log (WB_MESH_PRISM, tapered)
	WB_TEXTURED_TIMBER_BOX,            // a beam, with the timber's pictures (placing's w: WB_PLACING_SOLID_ACROSS)
	WB_TEXTURED_TIMBER_LOG,
	WB_TEXTURED_DETAIL_BOX,            // a box with a cell of the details atlas on its broad faces (placing: WB_PLACING_DETAIL)
	WB_TEXTURED_DETAIL_SHARDS_RESERVED_0, // (a window's glass shards, bits of its picture, for wb_render_add_pictured)
	WB_TEXTURED_DETAIL_SHARDS_RESERVED_1,
	WB_TEXTURED_DETAIL_SHARDS_RESERVED_2,
	WB_TEXTURED_BRICK_BOX,             // a brick piece (the plinth's stones), with the brick's pictures (placing's w: WB_PLACING_SOLID)
	WB_TEXTURED_RIDGE,                 // a ridge tile (WB_MESH_RIDGE), with the tiles' pictures
	WB_TEXTURED_SHINGLE,               // a shingle (WB_MESH_BOX), with the shingles' pictures
	WB_TEXTURED_SLATE,                 // a slate (WB_MESH_BOX), with the slates' pictures
	WB_TEXTURED_SLATE_SHARDS_RESERVED_0, // (its shards, for wb_render_add_pictured)
	WB_TEXTURED_SLATE_SHARDS_RESERVED_1,
	WB_TEXTURED_SLATE_SHARDS_RESERVED_2,
} wb_textured_t;

#define WB_PLACING_SOLID -2.0f         // placing's w for a solid's own pictures on each face, their grain down them (v)
#define WB_PLACING_SOLID_ACROSS -3.0f  // the same, their grain across them (u)
#define WB_PLACING_ATLAS -10.0f        // placing's w for the wreck atlas (wreck_mesh.h), less its column: each face down its column, the longer side along it; x how far across the room it leaves (0..1), y down (meters)
#define WB_PLACING_DETAIL -4.0f        // placing's w for a box's cell of the details atlas: x, y its top left corner, z its width (its height twice that: the atlas' tall cells)

#define WB_PICTURES_PLASTER 0           // the sets of pictures: the plaster's, the tiles'
#define WB_PICTURES_TILES 1
#define WB_PICTURES_WOOD 2
#define WB_PICTURES_TIMBER 3
#define WB_PICTURES_DETAILS 4           // the houses' details atlas (props/textures/house_details_*): doors, windows
#define WB_PICTURES_BRICK 5             // the brick's: the plinth's granite
#define WB_PICTURES_SHINGLES 6          // the shingles' weathered wood (fragments.h's FRAGMENT_PICTURES_SHINGLES)
#define WB_PICTURES_PLASTERS 7          // the plaster's other colours from here on (fragments.h's FRAGMENT_PICTURES_PLASTERS)
#define WB_PICTURES_PLASTERS_END 12     // (up to here)
#define WB_PICTURES_SLATES 12           // the slates' (fragments.h's FRAGMENT_PICTURES_SLATES)
#define WB_PICTURE_SETS 13

// A textured shape this frame; placing: where its middle is on its panel
// (meters across and up), one over the meters its pictures cover, and how
// a flake is turned about the face's out (radians; < 0 for the rest:
// their own z is the face's out). Its pictures: laid along its panel's x
// and y (a flake: undone back to it)
void wb_render_add_textured(wb_render_t *render, wb_textured_t shape, const float position[3], const float rotation[4], const float scale[3],
	const float placing[4]);
// A mesh drawn with a set's pictures, as wb_render_add_textured (the
// shards', the tile's, plaster's); false if that set has no pictures or the
// mesh is not among those drawn with it (draw it plain then)
bool wb_render_add_pictured(wb_render_t *render, wb_mesh_t mesh, int set, const float position[3], const float rotation[4], const float scale[3],
	const float placing[4]);
// The same, tapered (a log: its radius at +x over its radius at -x)
void wb_render_add_textured_tapered(wb_render_t *render, wb_textured_t shape, const float position[3], const float rotation[4], const float scale[3],
	float taper, const float placing[4]);
// A set's pictures: color, normal (OpenGL's, green up), ARM, RGBA. A set
// without them is not drawn (but its shadows). false if one could not be made
bool wb_render_set_pictures(wb_render_t *render, int set, const uint8_t *const pictures[3], const int sizes[3][2]);
// The buildings' own meshes left out of the picture (and its shadows), or
// drawn again
void wb_render_hide_skins(wb_render_t *render, bool hidden);

// The ground's mesh from its heights: (cells + 1) a side, row by row along
// z, the first corner at (origin_x, origin_z)
bool wb_render_set_terrain(wb_render_t *render, const float *heights, int cells, float cell_meters, float origin_x, float origin_z);

// The water's surface from its depths (shallow_water.h), every frame it
// changes; corner_heights: the ground's, as for wb_render_set_terrain
void wb_render_set_water(wb_render_t *render, const float *depths, const float *floors, const float *corner_heights, int cells, float cell_meters,
	float origin_x, float origin_z);

// The part of the world the sun's shadows cover: a box round a center
void wb_render_set_shadow_bounds(wb_render_t *render, const float center[3], float radius);

typedef enum
{
	WB_EFFECT_FIRE,                    // a glowing ball, added onto what is behind it
	WB_EFFECT_SMOKE,                   // a soft, see through ball, lit by the sky
	WB_EFFECT_COUNT
} wb_effect_t;

void wb_render_begin_frame(wb_render_t *render);
// A solid: color is 0xRRGGBB (sRGB)
void wb_render_add(wb_render_t *render, wb_mesh_t mesh, const float position[3], const float rotation[4], const float scale[3], uint32_t color);
// The same, the prism tapering: taper its radius at +x over its radius at
// -x (scale's y and z are the radius at -x)
void wb_render_add_tapered(wb_render_t *render, wb_mesh_t mesh, const float position[3], const float rotation[4], const float scale[3], float taper,
	uint32_t color);
// A ball of fire or smoke: color linear (fire's may be over 1: its
// light), alpha how strongly it shows. Effects cast no shadows
void wb_render_add_effect(wb_render_t *render, wb_effect_t effect, const float position[3], float radius, const float color[3], float alpha);
// An explosion's flash lighting the solids this frame (the last one given
// counts): color linear, falling off with the distance squared
void wb_render_set_flash(wb_render_t *render, const float position[3], const float color[3]);
// A shock wave this frame: a ring of bent air round a point, radius
// meters, strength 0 to 1 (at most 4 a frame)
void wb_render_add_shock_wave(wb_render_t *render, const float position[3], float radius, float strength);
// A particle this frame: a soft round spot facing the camera, size
// meters each way from its middle. glow: added on (color its light,
// linear, may be over 1); else smoke, laid over. alpha: how strongly it shows
void wb_render_add_particle(wb_render_t *render, bool glow, const float position[3], float size, const float color[3], float alpha);
// A run of the overlay's triangles (Nuklear's windows) drawn within a
// rectangle of the picture: x, y, width, height in pixels
typedef struct
{
	uint32_t first_index;
	uint32_t index_count;
	float clip[4];
} wb_overlay_command_t;

// The overlay's font (RGBA), once
bool wb_render_set_overlay_font(wb_render_t *render, const void *pixels, int width, int height);
// This frame's overlay, over the interface: vertices (their color as it
// shows), 32 bit indices, and the runs to draw them in
void wb_render_set_overlay(wb_render_t *render, const wb_ui_vertex_t *vertices, int vertex_count, const uint32_t *indices, int index_count,
	const wb_overlay_command_t *commands, int command_count);
// The interface's texture (RGBA, straight alpha), once
bool wb_render_set_ui_atlas(wb_render_t *render, const uint8_t *pixels, int width, int height);
// This frame's interface, drawn over everything (a list of triangles)
void wb_render_set_ui(wb_render_t *render, const wb_ui_vertex_t *vertices, int count);
// png_path NULL: none saved. False when the frame could not be drawn
bool wb_render_end_frame(wb_render_t *render, const wb_camera_t *camera, const char *png_path);

// The picture drawn no higher than this and stretched over the window (a
// phone's has more pixels than it can shade); 0: as high as the window
void wb_render_set_most_height(wb_render_t *render, int height);
// The picture's size (the window's, if it has one, unless that is higher
// than the picture may be)
void wb_render_size(const wb_render_t *render, int *width, int *height);

#endif
