// wb_shell.c - a breakable building whole, for looks: see wb_shell.h

#include "wb_shell.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#include "box3d/box3d.h"
#include "fragments.h"
#include "object_format.h"
#include "plaster.h"
#include "roof_tiles.h"
#include "wb_atlas.h"
#include "wb_ini.h"
#include "wb_tile_rows.h"
#include "wreck.h"
#include "wreck_file.h"
#include "wreck_mesh.h"

// The atlas' columns a building's pieces are drawn from, as the game's
// (wrecks.h: WRECKS_COLUMN_*)
#define COLUMN_WOOD 0
#define COLUMN_WOOD_SECOND 1
#define COLUMN_TIMBER 2
#define COLUMN_STONE 3
#define COLUMN_ROLES 4

// The shell's materials, in the order written
typedef enum
{
	SHELL_WOOD,
	SHELL_STONE,
	SHELL_GLASS,
	SHELL_DETAILS,
	SHELL_WINDOWS,                     // the details' pictures on glass: casting no shadow (the sun through them onto the floor)
	SHELL_PLASTER,
	SHELL_TILES,
	SHELL_SHINGLES,
	SHELL_SLATES,
	SHELL_RIDGE,
	SHELL_COLLISION,
	SHELL_MATERIALS
} shell_material_t;

static const char *const SHELL_MATERIAL_NAMES[SHELL_MATERIALS] = { "wood", "stone", "glass", "details", "windows", "plaster", "tiles", "shingles", "slates", "ridge",
	"collision" };

// The pictures the game puts on its plaster and tiles (wreck_looks.c), and
// its doors' and windows' cells (wrecks.c's details material)
// (the tiles' and the shingles' sheets: their baked pictures, wb_tile_rows.c)
// (the ridge's tiles: the terracotta pictures themselves, as the game's)
static const char *const RIDGE_TEXTURES[4] = { "textures/terracotta.png", "textures/terracotta_normal.png", "textures/terracotta_arm.png", "" };
// (wood and stone: the wreck atlas, wb_atlas.c)
static const char *const ATLAS_TEXTURES[4] = { "textures/wreck_atlas_color.png", "textures/wreck_atlas_normal.png", "textures/wreck_atlas_arm.png", "" };
static const char *const DETAIL_TEXTURES[4] = { "props/textures/house_details_color.png", "props/textures/house_details_normal.png",
	"props/textures/house_details_arm.png", "props/textures/house_details_emissive.png" };

#define SHELL_PATH_LENGTH 160
#define SHELL_PIXEL_METERS 0.02f         // a pixel's size in the far views (finer: more cracks seen through)
#define SHELL_VIEW_PIXELS 2048           // the views' most pixels a side
#define SHELL_FAR_ELEVATIONS 13          // the far views: from level to straight down, in this many steps
#define SHELL_FAR_AROUND 36              // and this many round (level; fewer higher up)
#define SHELL_NEAR_RINGS 3               // the views from near it: this many distances round it
#define SHELL_NEAR_HEIGHTS 2             // at this many heights (a man's on the ground, up a slope)
#define SHELL_NEAR_AROUND 24             // and this many round each
#define SHELL_INSIDE_SPACING 1.0f        // the views from inside it (now it can be broken into): eyes this far apart over its box
#define SHELL_INSIDE_RISE 0.9f           // ...and this far one over the other (each floor's rooms seen, whatever their height)
#define SHELL_DIRT_MARGIN 0.6f          // its trodden dirt this far round its foot (the casator's)
#define SHELL_INSIDE_CLEAR 0.15f         // none this near a piece (in a wall, a beam)
#define SHELL_MIN_PIXELS 3               // a triangle with fewer pixels in all the views is not seen
#define SHELL_MINOR_SHARE 0.5f           // a tile's side (candidate_t's minor) kept only if this much of it is seen in some view (not a sliver between two tiles)
#define SHELL_TILE_PANELS_MAX 256
#define SHELL_PLASTER_PANELS_MAX 1024

typedef struct
{
	int columns[COLUMN_ROLES];         // the game's, then the building's own ([looks])
	char plaster_color[PLASTER_COLOR_NAME_LENGTH]; // the building's plaster's ([looks] plaster; empty: [plaster] colors' first)
	float board_gap;
	plaster_settings_t plaster;
	roof_tiles_settings_t tiles;
} shell_settings_t;

// A box (a piece, a plaster bit, a tile): what the building's box is
// grown by, and the pieces' its collision shape; its axes its turn's
typedef struct
{
	float center[3];
	float rotation[4];
	float axes[3][3];
	float half[3];
	float low[3];
	float high[3];
} box_t;

// A triangle that may go in
typedef struct
{
	object_file_vertex_t corners[3];
	int material;
	// A tile's side, back or bottom: kept only with SHELL_MINOR_SHARE (not
	// a sliver seen down the hair between two tiles; the verge's outer
	// sides are)
	bool minor;
	// A plaster bit's face out: its panel's up (across is its vertices'
	// tangent), merged with its like (merge_plaster)
	bool sheet;
	float up[3];
} candidate_t;

typedef struct
{
	shell_settings_t settings;
	candidate_t *candidates;
	int candidate_count;
	int candidate_capacity;
	float low[3];                      // the building's box
	float high[3];
	float ground;                      // the lowest of it (eyes stand on it)
	// The collision boxes (all the pieces')
	box_t *collision;
	int collision_count;
	// What is being added: its material, whether it is a tile's side, a
	// plaster bit's face out (its panel's up)
	int adding_material;
	bool adding_minor;
	bool adding_sheet;
	float adding_up[3];
} shell_t;

// ---------------------------------------------------------------------------
// The game's looks

static void default_settings(shell_settings_t *settings)
{
	// (as the game's wrecks.c)
	SDL_zerop(settings);
	settings->columns[COLUMN_WOOD] = 0;
	settings->columns[COLUMN_WOOD_SECOND] = 0;
	settings->columns[COLUMN_TIMBER] = 2;
	settings->columns[COLUMN_STONE] = 3;
	settings->board_gap = 0.008f;
	plaster_settings_default(&settings->plaster);
	roof_tiles_settings_default(&settings->tiles);
}

// One [looks] key for the atlas' columns (data/wreck.ini's, or a
// building's own in its .wreck): wood_columns, timber_column, stone_column
static void set_look_key(shell_settings_t *settings, const char *key, const char *value)
{
	if (SDL_strcmp(key, "wood_columns") == 0)
	{
		char *end;
		long first = SDL_strtol(value, &end, 10);
		long second = SDL_strtol(end, NULL, 10);

		settings->columns[COLUMN_WOOD] = SDL_clamp((int)first, 0, WRECK_MESH_ATLAS_COLUMNS - 1);
		settings->columns[COLUMN_WOOD_SECOND] = end != value && *end != '\0' ? SDL_clamp((int)second, 0, WRECK_MESH_ATLAS_COLUMNS - 1)
			: settings->columns[COLUMN_WOOD];
	}
	else if (SDL_strcmp(key, "timber_column") == 0)
	{
		settings->columns[COLUMN_TIMBER] = SDL_clamp(SDL_atoi(value), 0, WRECK_MESH_ATLAS_COLUMNS - 1);
	}
	else if (SDL_strcmp(key, "stone_column") == 0)
	{
		settings->columns[COLUMN_STONE] = SDL_clamp(SDL_atoi(value), 0, WRECK_MESH_ATLAS_COLUMNS - 1);
	}
	else if (SDL_strcmp(key, "plaster") == 0)
	{
		SDL_strlcpy(settings->plaster_color, value, sizeof(settings->plaster_color));
	}
}

static void building_look_key(void *user, const char *key, const char *value)
{
	set_look_key(user, key, value);
}

// data/wreck.ini's [looks], [plaster] and [tiles] (every other key the
// game's model's or its own: let be, as known)
static bool read_game_setting(void *user, const char *section, const char *key, const char *value)
{
	shell_settings_t *settings = user;

	if (SDL_strcmp(section, "plaster") == 0)
	{
		plaster_settings_set(&settings->plaster, key, value);
	}
	else if (SDL_strcmp(section, "tiles") == 0)
	{
		roof_tiles_settings_set(&settings->tiles, key, value);
	}
	else if (SDL_strcmp(section, "looks") == 0)
	{
		if (SDL_strcmp(key, "board_gap") == 0)
		{
			settings->board_gap = (float)SDL_atof(value);
			return true;
		}
		set_look_key(settings, key, value);
	}
	return true;
}

// ---------------------------------------------------------------------------
// Small sums

static void rotate_vector(const float rotation[4], const float vector[3], float out[3])
{
	float twice_cross[3] = { 2.0f * (rotation[1] * vector[2] - rotation[2] * vector[1]), 2.0f * (rotation[2] * vector[0] - rotation[0] * vector[2]),
		2.0f * (rotation[0] * vector[1] - rotation[1] * vector[0]) };

	out[0] = vector[0] + rotation[3] * twice_cross[0] + (rotation[1] * twice_cross[2] - rotation[2] * twice_cross[1]);
	out[1] = vector[1] + rotation[3] * twice_cross[1] + (rotation[2] * twice_cross[0] - rotation[0] * twice_cross[2]);
	out[2] = vector[2] + rotation[3] * twice_cross[2] + (rotation[0] * twice_cross[1] - rotation[1] * twice_cross[0]);
}

static void multiply_quaternions(const float a[4], const float b[4], float out[4])
{
	float result[4];

	result[0] = a[3] * b[0] + b[3] * a[0] + (a[1] * b[2] - a[2] * b[1]);
	result[1] = a[3] * b[1] + b[3] * a[1] + (a[2] * b[0] - a[0] * b[2]);
	result[2] = a[3] * b[2] + b[3] * a[2] + (a[0] * b[1] - a[1] * b[0]);
	result[3] = a[3] * b[3] - (a[0] * b[0] + a[1] * b[1] + a[2] * b[2]);
	SDL_memcpy(out, result, sizeof(result));
}

static float dot_3(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void normalize_3(float vector[3])
{
	float length = SDL_sqrtf(dot_3(vector, vector));

	if (length > 1e-12f)
	{
		vector[0] /= length;
		vector[1] /= length;
		vector[2] /= length;
	}
}

// ---------------------------------------------------------------------------
// What goes in

static bool add_candidate(shell_t *shell, const object_file_vertex_t corners[3])
{
	if (shell->candidate_count >= shell->candidate_capacity)
	{
		int capacity = shell->candidate_capacity > 0 ? shell->candidate_capacity * 2 : 4096;
		candidate_t *grown = SDL_realloc(shell->candidates, sizeof(candidate_t) * (size_t)capacity);

		if (grown == NULL)
		{
			return false;
		}
		shell->candidates = grown;
		shell->candidate_capacity = capacity;
	}
	SDL_memcpy(shell->candidates[shell->candidate_count].corners, corners, sizeof(object_file_vertex_t) * 3);
	shell->candidates[shell->candidate_count].material = shell->adding_material;
	shell->candidates[shell->candidate_count].minor = shell->adding_minor;
	shell->candidates[shell->candidate_count].sheet = shell->adding_sheet;
	SDL_memcpy(shell->candidates[shell->candidate_count].up, shell->adding_up, sizeof(float) * 3);
	shell->candidate_count++;
	return true;
}

// A box: the building's box grown to hold it (and, collision, in the
// collision shape)
static void add_box(shell_t *shell, const float center[3], const float rotation[4], const float half[3], bool collision)
{
	box_t box;

	SDL_memcpy(box.center, center, sizeof(box.center));
	SDL_memcpy(box.rotation, rotation, sizeof(box.rotation));
	SDL_memcpy(box.half, half, sizeof(box.half));
	for (int k = 0; k < 3; k++)
	{
		float axis[3] = { 0.0f, 0.0f, 0.0f };

		axis[k] = 1.0f;
		rotate_vector(rotation, axis, box.axes[k]);
	}
	for (int k = 0; k < 3; k++)
	{
		float reach = SDL_fabsf(box.axes[0][k]) * half[0] + SDL_fabsf(box.axes[1][k]) * half[1] + SDL_fabsf(box.axes[2][k]) * half[2];

		box.low[k] = center[k] - reach;
		box.high[k] = center[k] + reach;
		shell->low[k] = SDL_min(shell->low[k], box.low[k]);
		shell->high[k] = SDL_max(shell->high[k], box.high[k]);
	}
	if (collision)
	{
		box_t *grown = SDL_realloc(shell->collision, sizeof(box_t) * (size_t)(shell->collision_count + 1));

		if (grown == NULL)
		{
			return;
		}
		shell->collision = grown;
		shell->collision[shell->collision_count++] = box;
	}
}

// A piece as the game draws it, put where it stands
static void add_piece(shell_t *shell, const wreck_model_t *model, int piece_index, const float *cell)
{
	const wreck_piece_t *piece = &model->pieces[piece_index];
	b3Transform place = wreck_model_piece_transform(model, piece_index);
	float rotation[4] = { place.q.v.x, place.q.v.y, place.q.v.z, place.q.s };
	float center[3] = { place.p.x, place.p.y, place.p.z };
	float half[3] = { piece->half_extents.x, piece->half_extents.y, piece->half_extents.z };
	bool timber = wreck_mesh_timber(piece);
	// (its column, as the game's wrecks.c piece_column)
	int column = piece->material == WRECK_MATERIAL_GLASS ? -1
		: piece->material == WRECK_MATERIAL_BRICK ? shell->settings.columns[COLUMN_STONE]
		: timber ? shell->settings.columns[COLUMN_TIMBER]
		: shell->settings.columns[wreck_file_piece_look(piece->color) == 1 ? COLUMN_WOOD_SECOND : COLUMN_WOOD];
	static wreck_mesh_t mesh;
	float shift[2] = { 0.0f, 0.0f };
	int outside = 0;

	shell->adding_minor = false;
	shell->adding_sheet = false;
	if (piece->shape == WRECK_PIECE_LOG)
	{
		float radius = SDL_max(piece->radius_start, piece->radius_end);
		float log_half[3] = { piece->half_length, radius, radius };

		add_box(shell, center, rotation, log_half, true);
	}
	else
	{
		add_box(shell, center, rotation, half, true);
	}
	if (cell != NULL)
	{
		shell->adding_material = piece->material == WRECK_MATERIAL_GLASS ? SHELL_WINDOWS : SHELL_DETAILS;
	}
	else if (piece->material == WRECK_MATERIAL_WOOD)
	{
		shell->adding_material = SHELL_WOOD;
	}
	else
	{
		shell->adding_material = piece->material == WRECK_MATERIAL_BRICK ? SHELL_STONE : SHELL_GLASS;
	}
	// (a door's or a window's face looking in not glowing at night, as the
	// game's: wrecks.c's piece_outside)
	if (cell != NULL)
	{
		float center[3];

		wreck_mesh_center(model->pieces, model->piece_count, center);
		outside = wreck_mesh_outside(piece, center);
	}
	wreck_mesh_piece(&mesh, piece, half, piece->half_length, cell, outside, column, shell->settings.board_gap);
	// (its own place on the atlas, as the game moves it there: its number's)
	if (cell == NULL)
	{
		wreck_mesh_unpack_shift(wreck_mesh_piece_shift(piece, half, column, (uint32_t)piece_index), shift);
	}
	for (int i = 0; i + 2 < mesh.index_count; i += 3)
	{
		object_file_vertex_t corners[3];

		for (int c = 0; c < 3; c++)
		{
			const float *source = &mesh.vertices[mesh.indices[i + c] * 8];
			const float *tangent = &mesh.tangents[mesh.indices[i + c] * 4];
			float moved[3];

			rotate_vector(rotation, source, moved);
			corners[c].position[0] = center[0] + moved[0];
			corners[c].position[1] = center[1] + moved[1];
			corners[c].position[2] = center[2] + moved[2];
			rotate_vector(rotation, source + 3, corners[c].normal);
			rotate_vector(rotation, tangent, corners[c].tangent);
			corners[c].tangent[3] = tangent[3];
			corners[c].uv[0] = source[6] + shift[0];
			corners[c].uv[1] = source[7] + shift[1];
		}
		add_candidate(shell, corners);
	}
}

// A floor slab as the game draws it (wrecks.c: its stone column, its mesh
// in strips), its box in the collision
static void add_slab(shell_t *shell, const wreck_file_slab_t *slab)
{
	static wreck_mesh_slab_t mesh;

	shell->adding_minor = false;
	shell->adding_sheet = false;
	add_box(shell, slab->position, slab->rotation, slab->half_size, true);
	shell->adding_material = SHELL_STONE;
	wreck_mesh_slab(&mesh, slab->half_size, shell->settings.columns[COLUMN_STONE]);
	for (int i = 0; i + 2 < mesh.index_count; i += 3)
	{
		object_file_vertex_t corners[3];

		for (int c = 0; c < 3; c++)
		{
			const float *source = &mesh.vertices[mesh.indices[i + c] * 8];
			const float *tangent = &mesh.tangents[mesh.indices[i + c] * 4];
			float moved[3];

			rotate_vector(slab->rotation, source, moved);
			corners[c].position[0] = slab->position[0] + moved[0];
			corners[c].position[1] = slab->position[1] + moved[1];
			corners[c].position[2] = slab->position[2] + moved[2];
			rotate_vector(slab->rotation, source + 3, corners[c].normal);
			rotate_vector(slab->rotation, tangent, corners[c].tangent);
			corners[c].tangent[3] = tangent[3];
			corners[c].uv[0] = source[6];
			corners[c].uv[1] = source[7];
		}
		add_candidate(shell, corners);
	}
}

// A unit mesh as the game draws a plaster bit or a tile (wreck_looks.vert:
// scaled, turned and placed, its pictures laid flat over the face its
// panel looks out of); without_back: not its -z side (a row's, under the
// row above)
static void add_mesh(shell_t *shell, const fragment_instance_t *instance, const float positions[][3], const float normals[][3],
	const uint16_t *indices, int index_count, bool without_back)
{
	float panel[4];
	float across[3];
	float up[3];
	const float x_axis[3] = { 1.0f, 0.0f, 0.0f };
	const float y_axis[3] = { 0.0f, 1.0f, 0.0f };

	SDL_memcpy(panel, instance->rotation, sizeof(panel));
	// (a flake's, a tile's: undone back to its panel's axes)
	if (instance->placing[3] >= 0.0f)
	{
		float half_turn = 0.5f * instance->placing[3];
		const float undo_spin[4] = { 0.0f, -SDL_sinf(half_turn), 0.0f, SDL_cosf(half_turn) };
		const float undo_quarter[4] = { -0.70710678f, 0.0f, 0.0f, 0.70710678f };

		multiply_quaternions(panel, undo_spin, panel);
		multiply_quaternions(panel, undo_quarter, panel);
	}
	rotate_vector(panel, x_axis, across);
	rotate_vector(panel, y_axis, up);
	for (int i = 0; i + 2 < index_count; i += 3)
	{
		object_file_vertex_t corners[3];
		const float *face = normals[indices[i]];

		if (without_back && face[2] < -0.5f)
		{
			continue;
		}
		// (a tile's face up and its foot, down the slope, are what is seen
		// of it; its other sides only past the verges)
		shell->adding_minor = instance->pictures == FRAGMENT_PICTURES_TILES && !(face[1] > 0.5f) && !(face[2] > 0.3f);
		// (a plaster bit's face out, its panel's z: one with the sheet)
		shell->adding_sheet = plaster_pictures_are_plaster(instance->pictures) && face[2] > 0.5f;
		SDL_memcpy(shell->adding_up, up, sizeof(up));
		for (int c = 0; c < 3; c++)
		{
			int v = indices[i + c];
			float local[3] = { positions[v][0] * instance->scale[0], positions[v][1] * instance->scale[1], positions[v][2] * instance->scale[2] };
			float scaled_normal[3] = { normals[v][0] / instance->scale[0], normals[v][1] / instance->scale[1], normals[v][2] / instance->scale[2] };
			float from_middle[3];

			rotate_vector(instance->rotation, local, from_middle);
			for (int k = 0; k < 3; k++)
			{
				corners[c].position[k] = instance->position[k] + from_middle[k];
			}
			rotate_vector(instance->rotation, scaled_normal, corners[c].normal);
			normalize_3(corners[c].normal);
			// (the pictures' rows run down: v the other way from up)
			corners[c].uv[0] = (instance->placing[0] + dot_3(from_middle, across)) * instance->placing[2];
			corners[c].uv[1] = -(instance->placing[1] + dot_3(from_middle, up)) * instance->placing[2];
			corners[c].tangent[0] = across[0];
			corners[c].tangent[1] = across[1];
			corners[c].tangent[2] = across[2];
			corners[c].tangent[3] = 1.0f;
		}
		add_candidate(shell, corners);
	}
}

// A plaster bit (a box) or a ridge tile (as itself); a tile only grows the
// building's box (the tiles are drawn as their slopes' sheets, add_slope)
static void add_instance(void *user, const fragment_instance_t *instance)
{
	shell_t *shell = user;
	static float positions[FRAGMENT_MESH_VERTICES_MAX][3];
	static float normals[FRAGMENT_MESH_VERTICES_MAX][3];
	static uint16_t indices[256];
	int vertex_count = 0;
	int index_count;

	add_box(shell, instance->position, instance->rotation, instance->scale, false);
	// (a tile's or a shingle's: its slope's sheet draws it)
	if (instance->shape != FRAGMENT_SHAPE_RIDGE && !plaster_pictures_are_plaster(instance->pictures))
	{
		return;
	}
	// (a ridge tile as itself, real triangles)
	index_count = fragment_shape_mesh(instance->shape == FRAGMENT_SHAPE_RIDGE ? FRAGMENT_SHAPE_RIDGE : FRAGMENT_SHAPE_BOX, positions, normals, &vertex_count,
		indices);
	shell->adding_material = instance->shape == FRAGMENT_SHAPE_RIDGE ? SHELL_RIDGE : SHELL_PLASTER;
	add_mesh(shell, instance, (const float (*)[3])positions, (const float (*)[3])normals, indices, index_count, false);
}

// A box of a slope's sheet (add_slope): across x0..x1 and up y0..y1 of
// the slope's frame (from its middle), out back..face; its pictures by
// the slope's frame (u across from its side, v down from its foot row's
// middle, a patch's rows its gauge each: the same on every face)
static void add_sheet_box(shell_t *shell, const roof_tile_size_t *tile, const float slope_middle[3], const float rotation[4], float half_width,
	float half_height, float gauge, const float low[3], const float high[3])
{
	static float positions[FRAGMENT_MESH_VERTICES_MAX][3];
	static float normals[FRAGMENT_MESH_VERTICES_MAX][3];
	static uint16_t indices[256];
	int vertex_count = 0;
	int index_count = fragment_shape_mesh(FRAGMENT_SHAPE_BOX, positions, normals, &vertex_count, indices);
	const float x_axis[3] = { 1.0f, 0.0f, 0.0f };
	const float y_axis[3] = { 0.0f, 1.0f, 0.0f };
	const float z_axis[3] = { 0.0f, 0.0f, 1.0f };
	float half[3];
	float local_middle[3];
	float across[3];
	float up[3];
	float out[3];

	for (int k = 0; k < 3; k++)
	{
		half[k] = 0.5f * (high[k] - low[k]);
		local_middle[k] = 0.5f * (high[k] + low[k]);
	}
	rotate_vector(rotation, x_axis, across);
	rotate_vector(rotation, y_axis, up);
	rotate_vector(rotation, z_axis, out);
	for (int i = 0; i + 2 < index_count; i += 3)
	{
		object_file_vertex_t corners[3];

		for (int c = 0; c < 3; c++)
		{
			int v = indices[i + c];
			float local[3] = { local_middle[0] + positions[v][0] * half[0], local_middle[1] + positions[v][1] * half[1],
				local_middle[2] + positions[v][2] * half[2] };
			float scaled_normal[3] = { normals[v][0] / half[0], normals[v][1] / half[1], normals[v][2] / half[2] };

			for (int k = 0; k < 3; k++)
			{
				corners[c].position[k] = slope_middle[k] + local[0] * across[k] + local[1] * up[k] + local[2] * out[k];
			}
			rotate_vector(rotation, scaled_normal, corners[c].normal);
			normalize_3(corners[c].normal);
			// (an end's pictures from a hair inside it: its edge in them is
			// the rift between two tiles, the row under showing)
			corners[c].uv[0] = (local[0] - (normals[v][0] > 0.5f ? 0.5f : (normals[v][0] < -0.5f ? -0.5f : 0.0f)) * tile->half_width + half_width)
				/ ((float)WB_TILE_ROWS_COLUMNS * tile->spacing);
			corners[c].uv[1] = -(local[1] - (-half_height + tile->half_length)) / ((float)WB_TILE_ROWS_ROWS * gauge);
			corners[c].tangent[0] = across[0];
			corners[c].tangent[1] = across[1];
			corners[c].tangent[2] = across[2];
			corners[c].tangent[3] = 1.0f;
		}
		SDL_memcpy(shell->adding_up, up, sizeof(up));
		add_candidate(shell, corners);
	}
}

// A slope's tiles as one flat sheet, the tiles themselves only in its
// pictures (wb_tile_rows.c: their steps in its normals): a box a row, from
// its feet's tips to the next row's (the top row's to its tops), as far
// across as its tiles or the row under's reach (that one's tops show
// beside it: over the slope's sides as the real ones), its face at the
// tiles' faces' middle height (what of each the others hide left to the
// views)
static void add_slope(void *user, int kind, const float slope_middle[3], const float rotation[4], float half_width, float half_height, int rows,
	float gauge, const float (*row_reach)[2])
{
	shell_t *shell = user;
	// (roof_tiles.h's laying: the foot row's middle a half length up from
	// the foot, each row a gauge over it; a tile's middle 2.5 half
	// thicknesses out, its face one more, its foot's one more again)
	const roof_tile_size_t *tile = roof_tile_size(kind);
	float face = 4.5f * tile->half_thickness + 0.002f;
	float back = 0.5f * tile->half_thickness + 0.002f;

	shell->adding_material = kind == WRECK_FILE_SHINGLES ? SHELL_SHINGLES : (kind == WRECK_FILE_SLATES ? SHELL_SLATES : SHELL_TILES);
	shell->adding_minor = false;
	shell->adding_sheet = false;
	for (int row = 0; row < rows; row++)
	{
		float foot = -half_height + (float)row * gauge;
		// (the row under reaches up over it too: as far as either)
		float low[3] = { row > 0 ? SDL_min(row_reach[row][0], row_reach[row - 1][0]) : row_reach[row][0], foot, back };
		float high[3] = { row > 0 ? SDL_max(row_reach[row][1], row_reach[row - 1][1]) : row_reach[row][1],
			row + 1 < rows ? foot + gauge : foot + 2.0f * tile->half_length, face };

		if (low[0] >= high[0])
		{
			continue;
		}
		add_sheet_box(shell, tile, slope_middle, rotation, half_width, half_height, gauge, low, high);
	}
}

// ---------------------------------------------------------------------------
// Seen from outside: the building drawn from all round (each pixel the
// triangle nearest there), from far off every way from level to straight
// down and from where one stands round it, eyes up at the eaves; a
// triangle that has enough pixels in all those pictures is kept (a crack
// it is seen through counts, as in the game; a sliver of it down the hair
// between two tiles does not)

typedef struct
{
	bool perspective;
	float eye[3];                      // perspective: where it looks from; else the middle it looks at
	float right[3];
	float up[3];
	float forward[3];
	float scale;                       // perspective: pixels at a meter's distance per meter; else pixels a meter
	int width;
	int height;
} view_t;

static void view_axes(view_t *view, const float forward[3])
{
	float world_up[3] = { 0.0f, 1.0f, 0.0f };

	SDL_memcpy(view->forward, forward, sizeof(float) * 3);
	normalize_3(view->forward);
	if (SDL_fabsf(view->forward[1]) > 0.99f)
	{
		world_up[1] = 0.0f;
		world_up[2] = 1.0f;
	}
	view->right[0] = view->forward[1] * world_up[2] - view->forward[2] * world_up[1];
	view->right[1] = view->forward[2] * world_up[0] - view->forward[0] * world_up[2];
	view->right[2] = view->forward[0] * world_up[1] - view->forward[1] * world_up[0];
	normalize_3(view->right);
	view->up[0] = view->right[1] * view->forward[2] - view->right[2] * view->forward[1];
	view->up[1] = view->right[2] * view->forward[0] - view->right[0] * view->forward[2];
	view->up[2] = view->right[0] * view->forward[1] - view->right[1] * view->forward[0];
}

// A point in a view: x, y in pixels, depth along it; false behind the eye
static bool project(const view_t *view, const float point[3], float out[3])
{
	float offset[3] = { point[0] - view->eye[0], point[1] - view->eye[1], point[2] - view->eye[2] };
	float depth = dot_3(offset, view->forward);

	if (view->perspective)
	{
		if (depth < 0.05f)
		{
			return false;
		}
		out[0] = 0.5f * (float)view->width + view->scale * dot_3(offset, view->right) / depth;
		out[1] = 0.5f * (float)view->height - view->scale * dot_3(offset, view->up) / depth;
		// (1 / depth: what goes evenly across the screen)
		out[2] = 1.0f / depth;
		return true;
	}
	out[0] = 0.5f * (float)view->width + view->scale * dot_3(offset, view->right);
	out[1] = 0.5f * (float)view->height - view->scale * dot_3(offset, view->up);
	out[2] = -depth;
	return true;
}

// The candidates in runs of SHELL_CHUNK (added piece by piece: near each
// other), each run's sphere round it: a view skips a run wholly out of it
#define SHELL_CHUNK 64
#define SHELL_DRAWERS_MAX 32             // threads drawing the views at most

typedef struct
{
	float center[3];
	float radius;
} chunk_t;

static chunk_t *make_chunks(const shell_t *shell, int *chunk_count)
{
	int count = (shell->candidate_count + SHELL_CHUNK - 1) / SHELL_CHUNK;
	chunk_t *chunks = SDL_calloc((size_t)SDL_max(count, 1), sizeof(chunk_t));

	*chunk_count = chunks != NULL ? count : 0;
	for (int k = 0; k < *chunk_count; k++)
	{
		float low[3] = { 1e30f, 1e30f, 1e30f };
		float high[3] = { -1e30f, -1e30f, -1e30f };
		float radius = 0.0f;
		int last = SDL_min((k + 1) * SHELL_CHUNK, shell->candidate_count);

		for (int c = k * SHELL_CHUNK; c < last; c++)
		{
			for (int corner = 0; corner < 3; corner++)
			{
				for (int i = 0; i < 3; i++)
				{
					low[i] = SDL_min(low[i], shell->candidates[c].corners[corner].position[i]);
					high[i] = SDL_max(high[i], shell->candidates[c].corners[corner].position[i]);
				}
			}
		}
		for (int i = 0; i < 3; i++)
		{
			chunks[k].center[i] = 0.5f * (low[i] + high[i]);
		}
		for (int c = k * SHELL_CHUNK; c < last; c++)
		{
			for (int corner = 0; corner < 3; corner++)
			{
				const float *position = shell->candidates[c].corners[corner].position;
				float offset[3] = { position[0] - chunks[k].center[0], position[1] - chunks[k].center[1], position[2] - chunks[k].center[2] };

				radius = SDL_max(radius, dot_3(offset, offset));
			}
		}
		chunks[k].radius = SDL_sqrtf(radius) + 0.01f;
	}
	return chunks;
}

// Whether a sphere may show in a view (false: wholly outside its sides, or
// behind the eye)
static bool sphere_in_view(const view_t *view, const float center[3], float radius)
{
	float offset[3] = { center[0] - view->eye[0], center[1] - view->eye[1], center[2] - view->eye[2] };
	float depth = dot_3(offset, view->forward);
	float across = dot_3(offset, view->right);
	float upward = dot_3(offset, view->up);

	if (view->perspective)
	{
		// (the sides' planes through the eye: tangent half the width or
		// height over the scale; a point's way out past one, over that
		// plane's normal's length)
		float half_x = 0.5f * (float)view->width / view->scale;
		float half_y = 0.5f * (float)view->height / view->scale;

		if (depth < 0.05f - radius)
		{
			return false;
		}
		if (SDL_fabsf(across) - half_x * depth > radius * SDL_sqrtf(1.0f + half_x * half_x))
		{
			return false;
		}
		return SDL_fabsf(upward) - half_y * depth <= radius * SDL_sqrtf(1.0f + half_y * half_y);
	}
	return SDL_fabsf(across) <= 0.5f * (float)view->width / view->scale + radius
		&& SDL_fabsf(upward) <= 0.5f * (float)view->height / view->scale + radius;
}

// What one drawing thread draws with and counts into
typedef struct
{
	const shell_t *shell;
	const chunk_t *chunks;
	int chunk_count;
	const view_t *views;
	int view_count;
	int first;                         // its views: from this one, every stride-th
	int stride;
	float *depth;
	int *ids;
	int *view_pixels;
	float *drawn;
	int *pixels;                       // its counts, added together after
	float *best_share;
} drawer_t;

// One view drawn: each pixel the nearest triangle facing it; then each
// triangle's pixels counted into pixels
static void draw_view(const drawer_t *drawer, const view_t *view)
{
	const shell_t *shell = drawer->shell;
	float *depth = drawer->depth;
	int *ids = drawer->ids;
	int *pixels = drawer->pixels;
	int *view_pixels = drawer->view_pixels;
	float *drawn = drawer->drawn;
	float *best_share = drawer->best_share;
	int size = view->width * view->height;

	for (int i = 0; i < size; i++)
	{
		// (nearer: more; behind everything: the lowest)
		depth[i] = -1e30f;
		ids[i] = -1;
	}
	for (int k = 0; k < drawer->chunk_count; k++)
	{
		int last = SDL_min((k + 1) * SHELL_CHUNK, shell->candidate_count);

		if (!sphere_in_view(view, drawer->chunks[k].center, drawer->chunks[k].radius))
		{
			continue;
		}
		for (int c = k * SHELL_CHUNK; c < last; c++)
		{
			const candidate_t *candidate = &shell->candidates[c];
			float corners[3][3];
			float area;

			int low_x;
			int low_y;
			int high_x;
			int high_y;

			if (!project(view, candidate->corners[0].position, corners[0]) || !project(view, candidate->corners[1].position, corners[1])
				|| !project(view, candidate->corners[2].position, corners[2]))
			{
				continue;
			}
			area = (corners[1][0] - corners[0][0]) * (corners[2][1] - corners[0][1]) - (corners[2][0] - corners[0][0]) * (corners[1][1] - corners[0][1]);
			// (counter clockwise in the world, y down on the screen: facing it,
			// the area is negative)
			if (area > -1e-9f)
			{
				continue;
			}
			// (how many pixels it would have, nothing in front of it)
			drawn[c] = -0.5f * area;
			low_x = SDL_max((int)SDL_floorf(SDL_min(corners[0][0], SDL_min(corners[1][0], corners[2][0]))), 0);
			low_y = SDL_max((int)SDL_floorf(SDL_min(corners[0][1], SDL_min(corners[1][1], corners[2][1]))), 0);
			high_x = SDL_min((int)SDL_ceilf(SDL_max(corners[0][0], SDL_max(corners[1][0], corners[2][0]))), view->width - 1);
			high_y = SDL_min((int)SDL_ceilf(SDL_max(corners[0][1], SDL_max(corners[1][1], corners[2][1]))), view->height - 1);
			for (int y = low_y; y <= high_y; y++)
			{
				float pixel_y = (float)y + 0.5f;
				// (the row's pixels narrowed to where the triangle may be:
				// each corner's weight is straight along the row, a + b x
				// at a pixel's middle x, not below 0 from where it crosses
				// it; a pixel to spare each side, the test below the same)
				float slope_0 = (corners[1][1] - corners[2][1]) / area;
				float slope_1 = (corners[2][1] - corners[0][1]) / area;
				float start_0 = (corners[1][0] * (corners[2][1] - pixel_y) - corners[2][0] * (corners[1][1] - pixel_y)) / area;
				float start_1 = (corners[2][0] * (corners[0][1] - pixel_y) - corners[0][0] * (corners[2][1] - pixel_y)) / area;
				const float starts[3] = { start_0, start_1, 1.0f - start_0 - start_1 };
				const float slopes[3] = { slope_0, slope_1, -slope_0 - slope_1 };
				int row_low = low_x;
				int row_high = high_x;

				for (int w = 0; w < 3; w++)
				{
					float crossing;

					if (SDL_fabsf(slopes[w]) < 1e-12f)
					{
						if (starts[w] < -1e-4f)
						{
							row_high = row_low - 1;
						}
						continue;
					}
					// (kept within the box before made a whole number: a
					// nearly flat weight crosses 0 far off)
					crossing = SDL_clamp(-starts[w] / slopes[w] - 0.5f, (float)low_x - 2.0f, (float)high_x + 2.0f);
					if (slopes[w] > 0.0f)
					{
						row_low = SDL_max(row_low, (int)SDL_floorf(crossing) - 1);
					}
					else
					{
						row_high = SDL_min(row_high, (int)SDL_ceilf(crossing) + 1);
					}
				}
				for (int x = row_low; x <= row_high; x++)
				{
					float pixel_x = (float)x + 0.5f;
					float weight_0 = ((corners[1][0] - pixel_x) * (corners[2][1] - pixel_y) - (corners[2][0] - pixel_x) * (corners[1][1] - pixel_y)) / area;
					float weight_1 = ((corners[2][0] - pixel_x) * (corners[0][1] - pixel_y) - (corners[0][0] - pixel_x) * (corners[2][1] - pixel_y)) / area;
					float weight_2 = 1.0f - weight_0 - weight_1;
					float nearness;
					int at;

					if (weight_0 < 0.0f || weight_1 < 0.0f || weight_2 < 0.0f)
					{
						continue;
					}
					nearness = weight_0 * corners[0][2] + weight_1 * corners[1][2] + weight_2 * corners[2][2];
					at = y * view->width + x;
					if (nearness > depth[at])
					{
						depth[at] = nearness;
						ids[at] = c;
					}
				}
			}
		}
	}
	for (int i = 0; i < size; i++)
	{
		if (ids[i] >= 0)
		{
			pixels[ids[i]]++;
			view_pixels[ids[i]]++;
		}
	}
	// (the most of it seen in one view: a tile's side down the hair
	// between two tiles is mostly hidden in every one)
	for (int i = 0; i < size; i++)
	{
		int c = ids[i];

		if (c >= 0 && view_pixels[c] > 0)
		{
			best_share[c] = SDL_max(best_share[c], (float)view_pixels[c] / SDL_max(drawn[c], 1.0f));
			view_pixels[c] = 0;
		}
	}
}

// Every view: from far off (level to straight down, all round), from
// where one stands round it (near and farther, eyes level and up) and from
// inside it
static void add_view(view_t **views, int *count, int *capacity, const view_t *view)
{
	if (*count == *capacity)
	{
		int grown = SDL_max(*capacity * 2, 256);
		view_t *more = SDL_realloc(*views, sizeof(view_t) * (size_t)grown);

		if (more == NULL)
		{
			return;
		}
		*views = more;
		*capacity = grown;
	}
	(*views)[(*count)++] = *view;
}

static int SDLCALL drawer_run(void *data)
{
	drawer_t *drawer = data;

	for (int v = drawer->first; v < drawer->view_count; v += drawer->stride)
	{
		draw_view(drawer, &drawer->views[v]);
	}
	return 0;
}

// The views drawn on a thread per core, each with its own buffers and
// counts; the counts added (pixels) and the shares' best kept after
static void draw_views(const shell_t *shell, const view_t *views, int view_count, int *pixels, float *best_share)
{
	int candidates = SDL_max(shell->candidate_count, 1);
	int most = SHELL_VIEW_PIXELS * SHELL_VIEW_PIXELS;
	int drawer_count = SDL_clamp(SDL_GetNumLogicalCPUCores(), 1, SHELL_DRAWERS_MAX);
	drawer_t drawers[SHELL_DRAWERS_MAX];
	SDL_Thread *threads[SHELL_DRAWERS_MAX];
	int chunk_count;
	chunk_t *chunks = make_chunks(shell, &chunk_count);

	SDL_zeroa(drawers);
	SDL_zeroa(threads);
	for (int t = 0; t < drawer_count; t++)
	{
		drawer_t *drawer = &drawers[t];

		drawer->shell = shell;
		drawer->chunks = chunks;
		drawer->chunk_count = chunk_count;
		drawer->views = views;
		drawer->view_count = view_count;
		drawer->first = t;
		drawer->stride = drawer_count;
		drawer->depth = SDL_malloc(sizeof(float) * (size_t)most);
		drawer->ids = SDL_malloc(sizeof(int) * (size_t)most);
		drawer->view_pixels = SDL_calloc((size_t)candidates, sizeof(int));
		drawer->drawn = SDL_calloc((size_t)candidates, sizeof(float));
		drawer->pixels = SDL_calloc((size_t)candidates, sizeof(int));
		drawer->best_share = SDL_calloc((size_t)candidates, sizeof(float));
		if (chunks == NULL || drawer->depth == NULL || drawer->ids == NULL || drawer->view_pixels == NULL || drawer->drawn == NULL
			|| drawer->pixels == NULL || drawer->best_share == NULL)
		{
			drawer->view_count = 0;
			continue;
		}
		// (the first on this thread, the rest each on its own)
		if (t > 0)
		{
			threads[t] = SDL_CreateThread(drawer_run, "shell drawer", drawer);
			if (threads[t] == NULL)
			{
				drawer_run(drawer);
			}
		}
	}
	drawer_run(&drawers[0]);
	for (int t = 0; t < drawer_count; t++)
	{
		if (threads[t] != NULL)
		{
			SDL_WaitThread(threads[t], NULL);
		}
		for (int c = 0; c < shell->candidate_count && drawers[t].pixels != NULL && drawers[t].best_share != NULL; c++)
		{
			pixels[c] += drawers[t].pixels[c];
			best_share[c] = SDL_max(best_share[c], drawers[t].best_share[c]);
		}
		SDL_free(drawers[t].depth);
		SDL_free(drawers[t].ids);
		SDL_free(drawers[t].view_pixels);
		SDL_free(drawers[t].drawn);
		SDL_free(drawers[t].pixels);
		SDL_free(drawers[t].best_share);
	}
	SDL_free(chunks);
}

static void count_pixels(const shell_t *shell, int *pixels, float *best_share)
{
	float middle[3];
	float extent = 0.0f;
	view_t *views = NULL;
	int view_count = 0;
	int view_capacity = 0;
	view_t view;

	for (int k = 0; k < 3; k++)
	{
		middle[k] = 0.5f * (shell->low[k] + shell->high[k]);
		extent = SDL_max(extent, shell->high[k] - shell->low[k]);
	}
	// From far off: straight lines, a pixel SHELL_PIXEL_METERS
	SDL_zero(view);
	view.scale = 1.0f / SHELL_PIXEL_METERS;
	view.width = view.height = SDL_min((int)SDL_ceilf(1.8f * extent * view.scale), SHELL_VIEW_PIXELS);
	view.scale = SDL_min(view.scale, (float)view.width / (1.8f * extent));
	SDL_memcpy(view.eye, middle, sizeof(middle));
	for (int e = 0; e < SHELL_FAR_ELEVATIONS; e++)
	{
		float elevation = 0.5f * SDL_PI_F * (float)e / (float)(SHELL_FAR_ELEVATIONS - 1);
		int around = e == SHELL_FAR_ELEVATIONS - 1 ? 1 : SDL_max((int)SDL_ceilf(SHELL_FAR_AROUND * SDL_cosf(elevation)), 4);

		for (int a = 0; a < around; a++)
		{
			float azimuth = 2.0f * SDL_PI_F * ((float)a + 0.5f * (float)(e & 1)) / (float)around;
			float forward[3] = { -SDL_cosf(elevation) * SDL_sinf(azimuth), -SDL_sinf(elevation), -SDL_cosf(elevation) * SDL_cosf(azimuth) };

			view_axes(&view, forward);
			add_view(&views, &view_count, &view_capacity, &view);
		}
	}
	// From where one stands: round its foot's box, eyes at a man's height,
	// a wide view, level and up
	SDL_zero(view);
	view.perspective = true;
	view.width = view.height = SHELL_VIEW_PIXELS / 2;
	// (90 degrees across)
	view.scale = 0.5f * (float)view.width;
	for (int r = 0; r < SHELL_NEAR_RINGS * SHELL_NEAR_HEIGHTS; r++)
	{
		static const float distances[SHELL_NEAR_RINGS] = { 1.5f, 4.0f, 10.0f };
		static const float heights[SHELL_NEAR_HEIGHTS] = { 1.7f, 4.0f };

		for (int a = 0; a < SHELL_NEAR_AROUND; a++)
		{
			float azimuth = 2.0f * SDL_PI_F * (float)a / (float)SHELL_NEAR_AROUND;
			float out[2] = { SDL_sinf(azimuth), SDL_cosf(azimuth) };
			float half_x = 0.5f * (shell->high[0] - shell->low[0]);
			float half_z = 0.5f * (shell->high[2] - shell->low[2]);
			// (the box's edge that way, then out)
			float reach = SDL_min(SDL_fabsf(out[0]) > 1e-4f ? half_x / SDL_fabsf(out[0]) : 1e30f,
				SDL_fabsf(out[1]) > 1e-4f ? half_z / SDL_fabsf(out[1]) : 1e30f);

			view.eye[0] = middle[0] + out[0] * (reach + distances[r % SHELL_NEAR_RINGS]);
			view.eye[1] = shell->ground + heights[r / SHELL_NEAR_RINGS];
			view.eye[2] = middle[2] + out[1] * (reach + distances[r % SHELL_NEAR_RINGS]);
			for (int pitch = 0; pitch < 4; pitch++)
			{
				static const float pitches[4] = { -0.5f, 0.0f, 0.6f, 1.1f };
				float forward[3] = { -out[0] * SDL_cosf(pitches[pitch]), SDL_sinf(pitches[pitch]), -out[1] * SDL_cosf(pitches[pitch]) };

				view_axes(&view, forward);
				add_view(&views, &view_count, &view_capacity, &view);
			}
		}
	}
	// From inside it: eyes over its box from a man's knee up, a level every
	// SHELL_INSIDE_RISE to its top (each floor's rooms and its roof's
	// inside), none in a piece; all round, up and down (a cube's six faces)
	view.width = view.height = SHELL_VIEW_PIXELS / 4;
	view.scale = 0.5f * (float)view.width;
	for (float x = shell->low[0] + 0.5f * SHELL_INSIDE_SPACING; x < shell->high[0]; x += SHELL_INSIDE_SPACING)
	{
		for (float z = shell->low[2] + 0.5f * SHELL_INSIDE_SPACING; z < shell->high[2]; z += SHELL_INSIDE_SPACING)
		{
			for (float height = 0.8f; shell->ground + height <= shell->high[1]; height += SHELL_INSIDE_RISE)
			{
				bool clear = true;

				view.eye[0] = x;
				view.eye[1] = shell->ground + height;
				view.eye[2] = z;
				for (int b = 0; b < shell->collision_count && clear; b++)
				{
					const box_t *box = &shell->collision[b];
					float offset[3] = { view.eye[0] - box->center[0], view.eye[1] - box->center[1], view.eye[2] - box->center[2] };

					clear = SDL_fabsf(dot_3(offset, box->axes[0])) > box->half[0] + SHELL_INSIDE_CLEAR
						|| SDL_fabsf(dot_3(offset, box->axes[1])) > box->half[1] + SHELL_INSIDE_CLEAR
						|| SDL_fabsf(dot_3(offset, box->axes[2])) > box->half[2] + SHELL_INSIDE_CLEAR;
				}
				if (!clear)
				{
					continue;
				}
				for (int face = 0; face < 6; face++)
				{
					static const float forwards[6][3] = { { 1.0f, 0.0f, 0.0f }, { -1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, -1.0f },
						{ 0.0f, 1.0f, 0.0f }, { 0.0f, -1.0f, 0.0f } };

					view_axes(&view, forwards[face]);
					add_view(&views, &view_count, &view_capacity, &view);
				}
			}
		}
	}
	draw_views(shell, views, view_count, pixels, best_share);
	SDL_free(views);
}

// ---------------------------------------------------------------------------
// The file

typedef struct
{
	object_file_vertex_t *vertices;
	object_file_weathering_vertex_t *weathering;
	uint32_t *indices;
	int vertex_count;
	int index_count;
	int first_index[SHELL_MATERIALS];
	int index_counts[SHELL_MATERIALS];
	int *lookup;                       // the vertices by their bytes' hash (open addressing; -1: free)
	int lookup_size;                   // a power of two
	int lookup_material;               // vertices are shared only within a material
} written_mesh_t;

static float weathering_kind(int material)
{
	switch (material)
	{
	case SHELL_STONE:
		return OBJECT_WEATHERING_STONE;
	case SHELL_PLASTER:
		return OBJECT_WEATHERING_PLASTER;
	case SHELL_TILES:
	case SHELL_SHINGLES:
	case SHELL_SLATES:
	case SHELL_RIDGE:
		return OBJECT_WEATHERING_ROOF;
	default:
		return OBJECT_WEATHERING_WOOD;
	}
}

static void put_vertex(written_mesh_t *mesh, const object_file_vertex_t *vertex, int material)
{
	mesh->vertices[mesh->vertex_count] = *vertex;
	// (as the game's pieces are: open to the sky, no edge, no shelter)
	mesh->weathering[mesh->vertex_count].sky_open = 1.0f;
	mesh->weathering[mesh->vertex_count].edge = 0.0f;
	mesh->weathering[mesh->vertex_count].shelter = 0.0f;
	mesh->weathering[mesh->vertex_count].kind = weathering_kind(material);
	mesh->vertex_count++;
}

// A vertex, the one already written with the same bytes in this material
// if there is one (a box's face's corners shared by its two triangles)
static int shared_vertex(written_mesh_t *mesh, const object_file_vertex_t *vertex, int material)
{
	const uint8_t *bytes = (const uint8_t *)vertex;
	uint32_t hash = 2166136261u;

	if (material != mesh->lookup_material)
	{
		SDL_memset(mesh->lookup, 0xff, sizeof(int) * (size_t)mesh->lookup_size);
		mesh->lookup_material = material;
	}
	for (size_t i = 0; i < sizeof(*vertex); i++)
	{
		hash = (hash ^ bytes[i]) * 16777619u;
	}
	for (int probe = 0; probe < mesh->lookup_size; probe++)
	{
		int place = (int)((hash + (uint32_t)probe) & (uint32_t)(mesh->lookup_size - 1));
		int found = mesh->lookup[place];

		if (found < 0)
		{
			mesh->lookup[place] = mesh->vertex_count;
			put_vertex(mesh, vertex, material);
			return mesh->vertex_count - 1;
		}
		if (SDL_memcmp(&mesh->vertices[found], vertex, sizeof(*vertex)) == 0)
		{
			return found;
		}
	}
	put_vertex(mesh, vertex, material);
	return mesh->vertex_count - 1;
}

// The collision boxes: the unit box (as the fragments') scaled, turned
// and placed, 12 triangles each
static void put_collision(written_mesh_t *mesh, const shell_t *shell)
{
	float positions[64][3];
	float normals[64][3];
	uint16_t indices[256];
	int vertex_count = 0;
	int index_count = fragment_shape_mesh(FRAGMENT_SHAPE_BOX, positions, normals, &vertex_count, indices);

	for (int b = 0; b < shell->collision_count; b++)
	{
		const box_t *box = &shell->collision[b];
		int first = mesh->vertex_count;

		for (int v = 0; v < vertex_count; v++)
		{
			object_file_vertex_t vertex;
			float local[3] = { positions[v][0] * box->half[0], positions[v][1] * box->half[1], positions[v][2] * box->half[2] };
			float moved[3];

			SDL_zero(vertex);
			rotate_vector(box->rotation, local, moved);
			rotate_vector(box->rotation, normals[v], vertex.normal);
			for (int k = 0; k < 3; k++)
			{
				vertex.position[k] = box->center[k] + moved[k];
			}
			SDL_memcpy(vertex.tangent, box->axes[0], sizeof(float) * 3);
			vertex.tangent[3] = 1.0f;
			put_vertex(mesh, &vertex, SHELL_COLLISION);
		}
		for (int i = 0; i < index_count; i++)
		{
			mesh->indices[mesh->index_count++] = (uint32_t)(first + indices[i]);
		}
	}
}

// One material's textures, by the material (the looks, the plaster's,
// the tiles', the details')
static void material_textures(const shell_settings_t *settings, int material, const char *textures[4])
{
	textures[0] = textures[1] = textures[2] = textures[3] = "";
	switch (material)
	{
	case SHELL_WOOD:
	case SHELL_STONE:
		SDL_memcpy(textures, ATLAS_TEXTURES, sizeof(ATLAS_TEXTURES));
		return;
	case SHELL_GLASS:
		return;
	case SHELL_DETAILS:
	case SHELL_WINDOWS:
		SDL_memcpy(textures, DETAIL_TEXTURES, sizeof(DETAIL_TEXTURES));
		return;
	case SHELL_PLASTER:
	{
		// (the building's colour, [looks] plaster: its pictures' paths)
		static char paths[3][128];

		plaster_color_paths(&settings->plaster, plaster_color_find(&settings->plaster, settings->plaster_color), paths);
		textures[0] = paths[0];
		textures[1] = paths[1];
		textures[2] = paths[2];
		return;
	}
	case SHELL_TILES:
	case SHELL_SHINGLES:
	case SHELL_SLATES:
		for (int k = 0; k < 3; k++)
		{
			textures[k] = wb_tile_rows_names[material == SHELL_SHINGLES ? WRECK_FILE_SHINGLES : (material == SHELL_SLATES ? WRECK_FILE_SLATES : WRECK_FILE_TILES)][k];
		}
		textures[3] = "";
		return;
	case SHELL_RIDGE:
		SDL_memcpy(textures, RIDGE_TEXTURES, sizeof(RIDGE_TEXTURES));
		return;
	default:
		return;
	}
}

static bool write_file(const char *path, const shell_settings_t *settings, const written_mesh_t *mesh, const float low[3], const float high[3],
	const float footprint_low[2], const float footprint_high[2])
{
	FILE *file = fopen(path, "wb");
	object_file_header_t header;
	object_file_footprint_t footprint;
	int32_t texture_indices[SHELL_MATERIALS][4];
	int texture_count = 0;
	int material_count = 0;
	uint32_t footprint_count = 2;

	if (file == NULL)
	{
		return false;
	}
	for (int m = 0; m < SHELL_MATERIALS; m++)
	{
		const char *textures[4];

		material_textures(settings, m, textures);
		for (int t = 0; t < 4; t++)
		{
			texture_indices[m][t] = mesh->index_counts[m] > 0 && textures[t][0] != '\0' ? texture_count++ : -1;
		}
		material_count += mesh->index_counts[m] > 0 ? 1 : 0;
	}
	SDL_zero(header);
	SDL_memcpy(header.magic, OBJECT_FILE_MAGIC, 4);
	header.version = 11u;
	header.vertex_count = (uint32_t)mesh->vertex_count;
	header.index_count = (uint32_t)mesh->index_count;
	header.material_count = (uint32_t)material_count;
	header.texture_count = (uint32_t)texture_count;
	header.flags = OBJECT_FILE_STILL | OBJECT_FILE_WEATHERING | OBJECT_FILE_FOOTPRINT;
	SDL_memcpy(header.bounds_minimum, low, sizeof(float) * 3);
	SDL_memcpy(header.bounds_maximum, high, sizeof(float) * 3);
	// (as the game's pieces: barely any; 0 would be the buildings' own)
	header.moss = 0.0001f;
	header.lichen = 0.0001f;
	fwrite(&header, sizeof(header), 1, file);
	fwrite(mesh->vertices, sizeof(object_file_vertex_t), (size_t)mesh->vertex_count, file);
	fwrite(mesh->weathering, sizeof(object_file_weathering_vertex_t), (size_t)mesh->vertex_count, file);
	fwrite(mesh->indices, sizeof(uint32_t), (size_t)mesh->index_count, file);
	for (int m = 0; m < SHELL_MATERIALS; m++)
	{
		object_file_material_t material;

		if (mesh->index_counts[m] == 0)
		{
			continue;
		}
		SDL_zero(material);
		SDL_strlcpy(material.name, SHELL_MATERIAL_NAMES[m], sizeof(material.name));
		material.index_offset = (uint32_t)mesh->first_index[m];
		material.index_count = (uint32_t)mesh->index_counts[m];
		// (the pieces' a building's parts, as the game's; the plaster and the
		// tiles plain, as the game draws them; all seen, none in the way:
		// the collision boxes are)
		if (m == SHELL_COLLISION)
		{
			material.flags = OBJECT_MATERIAL_COLLISION_ONLY;
		}
		else if (m == SHELL_PLASTER || m == SHELL_TILES || m == SHELL_SHINGLES || m == SHELL_SLATES || m == SHELL_RIDGE)
		{
			material.flags = OBJECT_MATERIAL_PASSABLE;
		}
		else
		{
			material.flags = OBJECT_MATERIAL_PASSABLE | OBJECT_MATERIAL_AGED;
		}
		// (glass, a window's: no shadow, the sun through it onto the floor,
		// as the game's pieces)
		if (m == SHELL_GLASS || m == SHELL_WINDOWS)
		{
			material.flags |= OBJECT_MATERIAL_NO_SHADOW;
		}
		// (a factor on white where there is no picture: the game's glass,
		// as its pieces' plain color)
		if (m == SHELL_GLASS && texture_indices[m][0] < 0)
		{
			material.base_color[0] = 160.0f / 255.0f;
			material.base_color[1] = 190.0f / 255.0f;
			material.base_color[2] = 200.0f / 255.0f;
		}
		else
		{
			material.base_color[0] = material.base_color[1] = material.base_color[2] = 1.0f;
		}
		material.base_color[3] = 1.0f;
		material.metallic = texture_indices[m][2] >= 0 ? 1.0f : 0.0f;
		material.roughness = texture_indices[m][2] >= 0 ? 1.0f : 0.9f;
		material.normal_scale = 1.0f;
		material.occlusion_strength = 1.0f;
		material.alpha_cutoff = 0.5f;
		material.base_color_texture = texture_indices[m][0];
		material.normal_texture = texture_indices[m][1];
		material.orm_texture = texture_indices[m][2];
		material.emissive_texture = texture_indices[m][3];
		fwrite(&material, sizeof(material), 1, file);
	}
	for (int m = 0; m < SHELL_MATERIALS; m++)
	{
		const char *textures[4];

		material_textures(settings, m, textures);
		for (int t = 0; t < 4; t++)
		{
			object_file_texture_t texture;
			size_t length;
			size_t padded;
			char name[SHELL_PATH_LENGTH + 4];

			if (texture_indices[m][t] < 0)
			{
				continue;
			}
			length = SDL_strlen(textures[t]) + 1;
			padded = (length + 3) & ~(size_t)3;
			SDL_zero(texture);
			texture.kind = OBJECT_TEXTURE_REFERENCE | (t == 0 || t == 3 ? OBJECT_TEXTURE_COLOR : OBJECT_TEXTURE_DATA);
			texture.compressed_size = (uint32_t)padded;
			SDL_zeroa(name);
			SDL_memcpy(name, textures[t], SDL_min(length, sizeof(name)));
			fwrite(&texture, sizeof(texture), 1, file);
			fwrite(name, 1, padded, file);
		}
	}
	// Its foot's outline: no grass under it, the water's wall (not its eaves)
	SDL_zero(footprint);
	footprint.flags = OBJECT_FOOTPRINT_NO_GRASS | OBJECT_FOOTPRINT_WATER_WALL;
	footprint.point_count = 4;
	footprint.points[0][0] = footprint_low[0];
	footprint.points[0][1] = footprint_low[1];
	footprint.points[1][0] = footprint_high[0];
	footprint.points[1][1] = footprint_low[1];
	footprint.points[2][0] = footprint_high[0];
	footprint.points[2][1] = footprint_high[1];
	footprint.points[3][0] = footprint_low[0];
	footprint.points[3][1] = footprint_high[1];
	fwrite(&footprint_count, sizeof(footprint_count), 1, file);
	fwrite(&footprint, sizeof(footprint), 1, file);
	// And trodden dirt on the ground under it and a little round it (as
	// the casator's buildings: its floor, and what the wreck stands on)
	footprint.flags = OBJECT_FOOTPRINT_NO_GRASS | OBJECT_FOOTPRINT_COVER;
	footprint.points[0][0] = footprint_low[0] - SHELL_DIRT_MARGIN;
	footprint.points[0][1] = footprint_low[1] - SHELL_DIRT_MARGIN;
	footprint.points[1][0] = footprint_high[0] + SHELL_DIRT_MARGIN;
	footprint.points[1][1] = footprint_low[1] - SHELL_DIRT_MARGIN;
	footprint.points[2][0] = footprint_high[0] + SHELL_DIRT_MARGIN;
	footprint.points[2][1] = footprint_high[1] + SHELL_DIRT_MARGIN;
	footprint.points[3][0] = footprint_low[0] - SHELL_DIRT_MARGIN;
	footprint.points[3][1] = footprint_high[1] + SHELL_DIRT_MARGIN;
	SDL_strlcpy(footprint.cover, "trampled_dirt", sizeof(footprint.cover));
	fwrite(&footprint, sizeof(footprint), 1, file);
	fclose(file);
	return true;
}

// ---------------------------------------------------------------------------

// ---------------------------------------------------------------------------
// The plaster's bits merged: their faces out, side by side on one panel (one
// plane, one laying of the pictures), drawn as a few big rectangles, not
// two triangles a bit

typedef struct
{
	int candidate;
	float normal[3];
	float across[3];
	float up[3];
	float distance;                    // along the normal
	float u0;                          // u = u0 + s / meters (s along across)
	float v0;                          // v = v0 - t / meters (t along up)
	float low[2];                      // its rectangle (s, t)
	float high[2];
	int group;
} sheet_triangle_t;

static bool same_sheet(const sheet_triangle_t *a, const sheet_triangle_t *b)
{
	float u_apart = a->u0 - b->u0;
	float v_apart = a->v0 - b->v0;

	u_apart -= SDL_roundf(u_apart);
	v_apart -= SDL_roundf(v_apart);
	return dot_3(a->normal, b->normal) > 0.9999f && dot_3(a->across, b->across) > 0.9999f && SDL_fabsf(a->distance - b->distance) < 0.001f
		&& SDL_fabsf(u_apart) < 0.001f && SDL_fabsf(v_apart) < 0.001f;
}

static int compare_floats(const void *a, const void *b)
{
	float x = *(const float *)a;
	float y = *(const float *)b;

	return x < y ? -1 : (x > y ? 1 : 0);
}

// The index of a value among sorted boundaries (within a millimetre)
static int boundary_index(const float *boundaries, int count, float value)
{
	int low = 0;
	int high = count - 1;

	while (low < high)
	{
		int middle = (low + high) / 2;

		if (boundaries[middle] < value - 0.0005f)
		{
			low = middle + 1;
		}
		else
		{
			high = middle;
		}
	}
	return low;
}

// A rectangle of a sheet as two triangles, its pictures laid as its bits'
static void put_sheet_rectangle(shell_t *shell, const sheet_triangle_t *sheet, float meters, float s0, float t0, float s1, float t1)
{
	const float corners_st[4][2] = { { s0, t0 }, { s1, t0 }, { s1, t1 }, { s0, t1 } };
	object_file_vertex_t corners[4];
	object_file_vertex_t triangle[3];

	for (int c = 0; c < 4; c++)
	{
		for (int k = 0; k < 3; k++)
		{
			corners[c].position[k] = sheet->distance * sheet->normal[k] + corners_st[c][0] * sheet->across[k] + corners_st[c][1] * sheet->up[k];
			corners[c].normal[k] = sheet->normal[k];
			corners[c].tangent[k] = sheet->across[k];
		}
		corners[c].tangent[3] = 1.0f;
		corners[c].uv[0] = sheet->u0 + corners_st[c][0] / meters;
		corners[c].uv[1] = sheet->v0 - corners_st[c][1] / meters;
	}
	triangle[0] = corners[0];
	triangle[1] = corners[1];
	triangle[2] = corners[2];
	add_candidate(shell, triangle);
	triangle[1] = corners[2];
	triangle[2] = corners[3];
	add_candidate(shell, triangle);
}

// The seen plaster faces out merged into rectangles: added as new
// candidates (seen), the bits' own no longer seen
static void merge_plaster(shell_t *shell, bool **seen_pointer)
{
	float meters = shell->settings.plaster.texture_meters;
	sheet_triangle_t *sheets = SDL_malloc(sizeof(sheet_triangle_t) * (size_t)SDL_max(shell->candidate_count, 1));
	int sheet_count = 0;
	int group_count = 0;
	int first_new = shell->candidate_count;
	bool *seen = *seen_pointer;

	if (sheets == NULL)
	{
		return;
	}
	// (what the rectangles go in as)
	shell->adding_material = SHELL_PLASTER;
	shell->adding_minor = false;
	shell->adding_sheet = false;
	for (int c = 0; c < shell->candidate_count; c++)
	{
		const candidate_t *candidate = &shell->candidates[c];
		sheet_triangle_t *sheet;

		if (!seen[c] || !candidate->sheet)
		{
			continue;
		}
		sheet = &sheets[sheet_count++];
		sheet->candidate = c;
		SDL_memcpy(sheet->normal, candidate->corners[0].normal, sizeof(float) * 3);
		SDL_memcpy(sheet->across, candidate->corners[0].tangent, sizeof(float) * 3);
		SDL_memcpy(sheet->up, candidate->up, sizeof(float) * 3);
		sheet->distance = dot_3(candidate->corners[0].position, sheet->normal);
		sheet->low[0] = sheet->low[1] = 1e30f;
		sheet->high[0] = sheet->high[1] = -1e30f;
		for (int k = 0; k < 3; k++)
		{
			float s_value = dot_3(candidate->corners[k].position, sheet->across);
			float t_value = dot_3(candidate->corners[k].position, sheet->up);

			sheet->low[0] = SDL_min(sheet->low[0], s_value);
			sheet->low[1] = SDL_min(sheet->low[1], t_value);
			sheet->high[0] = SDL_max(sheet->high[0], s_value);
			sheet->high[1] = SDL_max(sheet->high[1], t_value);
			if (k == 0)
			{
				sheet->u0 = candidate->corners[0].uv[0] - s_value / meters;
				sheet->v0 = candidate->corners[0].uv[1] + t_value / meters;
			}
		}
		sheet->group = -1;
		for (int other = 0; other < sheet_count - 1 && sheet->group < 0; other++)
		{
			if (sheets[other].candidate >= 0 && same_sheet(&sheets[other], sheet))
			{
				sheet->group = sheets[other].group;
			}
		}
		if (sheet->group < 0)
		{
			sheet->group = group_count++;
		}
	}
	// Each sheet: its bits' rectangles (both triangles of one seen) on a
	// grid of their edges, merged greedily (rows, then down)
	for (int g = 0; g < group_count; g++)
	{
		float *s_edges = SDL_malloc(sizeof(float) * (size_t)(2 * sheet_count + 2));
		float *t_edges = SDL_malloc(sizeof(float) * (size_t)(2 * sheet_count + 2));
		int s_count = 0;
		int t_count = 0;
		int whole = 0;
		const sheet_triangle_t *any = NULL;
		uint8_t *cover = NULL;

		if (s_edges == NULL || t_edges == NULL)
		{
			SDL_free(s_edges);
			SDL_free(t_edges);
			continue;
		}
		// (a rectangle seen whole: two triangles of the group with it)
		for (int i = 0; i < sheet_count; i++)
		{
			if (sheets[i].group != g)
			{
				continue;
			}
			any = &sheets[i];
			for (int j = i + 1; j < sheet_count; j++)
			{
				if (sheets[j].group == g && sheets[i].candidate >= 0 && sheets[j].candidate >= 0
					&& SDL_fabsf(sheets[i].low[0] - sheets[j].low[0]) < 0.0005f && SDL_fabsf(sheets[i].low[1] - sheets[j].low[1]) < 0.0005f
					&& SDL_fabsf(sheets[i].high[0] - sheets[j].high[0]) < 0.0005f && SDL_fabsf(sheets[i].high[1] - sheets[j].high[1]) < 0.0005f)
				{
					s_edges[s_count++] = sheets[i].low[0];
					s_edges[s_count++] = sheets[i].high[0];
					t_edges[t_count++] = sheets[i].low[1];
					t_edges[t_count++] = sheets[i].high[1];
					// (marked: the pair's whole; -2 the first, -3 its other)
					sheets[i].group = -2 - g * 2;
					sheets[j].group = -3 - g * 2;
					whole++;
					break;
				}
			}
		}
		if (whole > 0)
		{
			int unique_s = 0;
			int unique_t = 0;

			SDL_qsort(s_edges, (size_t)s_count, sizeof(float), compare_floats);
			SDL_qsort(t_edges, (size_t)t_count, sizeof(float), compare_floats);
			for (int i = 0; i < s_count; i++)
			{
				if (unique_s == 0 || s_edges[i] > s_edges[unique_s - 1] + 0.0005f)
				{
					s_edges[unique_s++] = s_edges[i];
				}
			}
			for (int i = 0; i < t_count; i++)
			{
				if (unique_t == 0 || t_edges[i] > t_edges[unique_t - 1] + 0.0005f)
				{
					t_edges[unique_t++] = t_edges[i];
				}
			}
			cover = SDL_calloc((size_t)unique_s * (size_t)unique_t, 1);
			for (int i = 0; i < sheet_count && cover != NULL; i++)
			{
				if (sheets[i].group != -2 - g * 2)
				{
					continue;
				}
				{
					int s0 = boundary_index(s_edges, unique_s, sheets[i].low[0]);
					int s1 = boundary_index(s_edges, unique_s, sheets[i].high[0]);
					int t0 = boundary_index(t_edges, unique_t, sheets[i].low[1]);
					int t1 = boundary_index(t_edges, unique_t, sheets[i].high[1]);

					for (int t = t0; t < t1; t++)
					{
						for (int s_index = s0; s_index < s1; s_index++)
						{
							cover[t * unique_s + s_index] = 1;
						}
					}
				}
			}
			for (int t = 0; t + 1 < unique_t && cover != NULL; t++)
			{
				for (int s_index = 0; s_index + 1 < unique_s; s_index++)
				{
					int run_end = s_index;
					int rows = 1;

					if (cover[t * unique_s + s_index] != 1)
					{
						continue;
					}
					while (run_end + 1 < unique_s - 1 && cover[t * unique_s + run_end + 1] == 1)
					{
						run_end++;
					}
					// (down while the next row has the whole run free)
					for (;;)
					{
						bool full = t + rows < unique_t - 1;

						for (int x = s_index; x <= run_end && full; x++)
						{
							full = cover[(t + rows) * unique_s + x] == 1;
						}
						if (!full)
						{
							break;
						}
						rows++;
					}
					for (int y = t; y < t + rows; y++)
					{
						for (int x = s_index; x <= run_end; x++)
						{
							cover[y * unique_s + x] = 2;
						}
					}
					put_sheet_rectangle(shell, any, meters, s_edges[s_index], t_edges[t], s_edges[run_end + 1], t_edges[t + rows]);
				}
			}
			// (the bits' own triangles, now in the rectangles, not seen)
			for (int i = 0; i < sheet_count && cover != NULL; i++)
			{
				if (sheets[i].group == -2 - g * 2 || sheets[i].group == -3 - g * 2)
				{
					seen[sheets[i].candidate] = false;
				}
			}
		}
		SDL_free(cover);
		SDL_free(s_edges);
		SDL_free(t_edges);
	}
	// The new triangles seen (the list grown: seen grown with it)
	if (shell->candidate_count > first_new)
	{
		bool *grown = SDL_realloc(seen, sizeof(bool) * (size_t)shell->candidate_count);

		if (grown != NULL)
		{
			for (int c = first_new; c < shell->candidate_count; c++)
			{
				grown[c] = true;
			}
			*seen_pointer = grown;
		}
	}
	SDL_free(sheets);
}

static void free_shell(shell_t *shell)
{
	SDL_free(shell->candidates);
	SDL_free(shell->collision);
}

bool wb_shell_write(const char *wreck_path, const char *pobj_path, const char *game_ini_path, bool everything, char *message,
	size_t message_size)
{
	static const float origin[3] = { 0.0f, 0.0f, 0.0f };
	static const float no_turn[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	shell_t *shell = SDL_calloc(1, sizeof(shell_t));
	wreck_model_t *model = SDL_calloc(1, sizeof(wreck_model_t));
	wreck_file_plaster_t *panels = SDL_malloc(sizeof(wreck_file_plaster_t) * SHELL_PLASTER_PANELS_MAX);
	wreck_file_detail_t *details = SDL_malloc(sizeof(wreck_file_detail_t) * WRECK_PIECES_MAX);
	float (*cells)[4] = SDL_calloc(WRECK_PIECES_MAX, sizeof(float[4]));
	static bool lamps[WRECK_PIECES_MAX];
	wreck_settings_t model_settings;
	b3WorldDef world_definition = b3DefaultWorldDef();
	b3WorldId world;
	plaster_t *plaster = NULL;
	roof_tiles_t *tiles = NULL;
	written_mesh_t mesh;
	int unread_lines = 0;
	int kept = 0;
	int detail_count;
	int panel_count;
	uint64_t start = SDL_GetPerformanceCounter();
	float footprint_low[2] = { 1e30f, 1e30f };
	float footprint_high[2] = { -1e30f, -1e30f };
	bool written;

	SDL_zero(mesh);
	if (shell == NULL || model == NULL || panels == NULL || details == NULL || cells == NULL)
	{
		SDL_snprintf(message, message_size, "Shell: out of memory");
		SDL_free(shell);
		SDL_free(model);
		SDL_free(panels);
		SDL_free(details);
		SDL_free(cells);
		return false;
	}
	default_settings(&shell->settings);
	if (game_ini_path != NULL && !wb_ini_parse_file(game_ini_path, read_game_setting, &shell->settings))
	{
		SDL_Log("Shell: no %s, the game's own looks", game_ini_path);
	}
	// (the building's own looks over the game's: its .wreck's [looks])
	wreck_file_read_looks(wreck_path, building_look_key, &shell->settings);
	// The tiles' pictures (baked anew every time, into the game's data/, by
	// its wreck.ini: a few seconds, never stale)
	if (game_ini_path != NULL)
	{
		char data_directory[512];
		char bake_message[256];
		char *slash;

		SDL_strlcpy(data_directory, game_ini_path, sizeof(data_directory));
		slash = SDL_strrchr(data_directory, '/');
		if (slash != NULL)
		{
			*slash = '\0';
		}
		else
		{
			SDL_strlcpy(data_directory, ".", sizeof(data_directory));
		}
		for (int kind = 0; kind < WRECK_FILE_ROOF_KINDS; kind++)
		{
			wb_tile_rows_bake(data_directory, &shell->settings.tiles, kind, true, bake_message, sizeof(bake_message));
			SDL_Log("%s", bake_message);
		}
		// (and the wreck atlas, its wood and stone, if it is not up to date)
		wb_atlas_bake(data_directory, false, bake_message, sizeof(bake_message));
		SDL_Log("%s", bake_message);
	}
	for (int k = 0; k < 3; k++)
	{
		shell->low[k] = 1e30f;
		shell->high[k] = -1e30f;
	}
	// The building put up, untouched (a world of its own)
	world_definition.gravity = (b3Vec3){ 0.0f, -9.81f, 0.0f };
	world = b3CreateWorld(&world_definition);
	wreck_settings_default(&model_settings);
	wreck_model_create(model, world, &model_settings);
	if (!wreck_file_read(wreck_path, model, origin, no_turn, &unread_lines) || model->piece_count == 0)
	{
		SDL_snprintf(message, message_size, "Shell: no %s, or nothing in it", wreck_path);
		wreck_model_destroy(model);
		b3DestroyWorld(world);
		free_shell(shell);
		SDL_free(shell);
		SDL_free(model);
		SDL_free(panels);
		SDL_free(details);
		SDL_free(cells);
		return false;
	}
	wreck_model_finish(model);
	SDL_zeroa(lamps);
	detail_count = wreck_file_read_details(wreck_path, details, WRECK_PIECES_MAX);
	for (int d = 0; d < detail_count; d++)
	{
		if (details[d].piece >= 0 && details[d].piece < WRECK_PIECES_MAX)
		{
			SDL_memcpy(cells[details[d].piece], details[d].cell, sizeof(float[4]));
			lamps[details[d].piece] = details[d].lamp;
		}
	}
	// Its pieces (their boxes its collision shape)
	for (int p = 0; p < model->piece_count; p++)
	{
		const float *cell = cells[p][2] > cells[p][0] ? cells[p] : NULL;

		// (a lamp: left out, the game drawing its glow there, its glass
		// hidden within it: engine/wrecks.c)
		if (lamps[p])
		{
			continue;
		}
		add_piece(shell, model, p, cell);
	}
	// (its floor: stone slabs)
	{
		wreck_file_slab_t slabs[WRECK_FILE_SLABS_MAX];
		int slab_count = wreck_file_read_floor(wreck_path, origin, no_turn, slabs, WRECK_FILE_SLABS_MAX);

		for (int s = 0; s < slab_count; s++)
		{
			add_slab(shell, &slabs[s]);
		}
	}
	shell->ground = shell->low[1];
	// (its foot: what of it is near the ground)
	for (int b = 0; b < shell->collision_count; b++)
	{
		const box_t *box = &shell->collision[b];

		if (box->low[1] < shell->ground + 0.05f)
		{
			footprint_low[0] = SDL_min(footprint_low[0], box->low[0]);
			footprint_low[1] = SDL_min(footprint_low[1], box->low[2]);
			footprint_high[0] = SDL_max(footprint_high[0], box->high[0]);
			footprint_high[1] = SDL_max(footprint_high[1], box->high[2]);
		}
	}
	// Its plaster, an even sheet of its bits; its roof's tiles
	panel_count = wreck_file_read_plaster(wreck_path, origin, no_turn, panels, SHELL_PLASTER_PANELS_MAX);
	if (panel_count > 0)
	{
		plaster = plaster_create(&shell->settings.plaster, model, panels, panel_count);
		plaster_set_pictures(plaster, plaster_color_pictures(plaster_color_find(&shell->settings.plaster, shell->settings.plaster_color)));
		plaster_draw_cells(plaster, &shell->settings.plaster, add_instance, shell);
	}
	panel_count = wreck_file_read_tiles(wreck_path, origin, no_turn, panels, SHELL_TILE_PANELS_MAX);
	if (panel_count > 0)
	{
		tiles = roof_tiles_create(&shell->settings.tiles, world, model, panels, panel_count);
		roof_tiles_draw(tiles, &shell->settings.tiles, add_instance, shell);
		roof_tiles_draw_slopes(tiles, add_slope, shell);
	}
	// What of it is seen from outside
	{
		bool *seen = SDL_calloc((size_t)SDL_max(shell->candidate_count, 1), sizeof(bool));
		int *pixels = SDL_calloc((size_t)SDL_max(shell->candidate_count, 1), sizeof(int));
		float *best_share = SDL_calloc((size_t)SDL_max(shell->candidate_count, 1), sizeof(float));
		float low[3] = { 1e30f, 1e30f, 1e30f };
		float high[3] = { -1e30f, -1e30f, -1e30f };

		if (pixels == NULL || best_share == NULL)
		{
			SDL_free(seen);
			seen = NULL;
		}
		else if (!everything)
		{
			count_pixels(shell, pixels, best_share);
		}
		for (int c = 0; c < shell->candidate_count && seen != NULL; c++)
		{
			seen[c] = everything || (pixels[c] >= SHELL_MIN_PIXELS && (!shell->candidates[c].minor || best_share[c] >= SHELL_MINOR_SHARE));
		}
		SDL_free(pixels);
		SDL_free(best_share);
		if (!everything && seen != NULL)
		{
			merge_plaster(shell, &seen);
		}
		kept = 0;
		for (int c = 0; c < shell->candidate_count && seen != NULL; c++)
		{
			kept += seen[c] ? 1 : 0;
		}
		mesh.vertices = SDL_malloc(sizeof(object_file_vertex_t) * (size_t)(kept * 3 + shell->collision_count * 24 + 1));
		mesh.weathering = SDL_malloc(sizeof(object_file_weathering_vertex_t) * (size_t)(kept * 3 + shell->collision_count * 24 + 1));
		mesh.indices = SDL_malloc(sizeof(uint32_t) * (size_t)(kept * 3 + shell->collision_count * 36 + 1));
		mesh.lookup_size = 1;
		while (mesh.lookup_size < 2 * (kept * 3 + shell->collision_count * 24 + 1))
		{
			mesh.lookup_size *= 2;
		}
		mesh.lookup = SDL_malloc(sizeof(int) * (size_t)mesh.lookup_size);
		if (mesh.vertices == NULL || mesh.weathering == NULL || mesh.indices == NULL || mesh.lookup == NULL)
		{
			SDL_free(seen);
			seen = NULL;
		}
		else
		{
			SDL_memset(mesh.lookup, 0xff, sizeof(int) * (size_t)mesh.lookup_size);
		}
		// The kept triangles, by material, then the collision boxes
		for (int m = 0; m < SHELL_MATERIALS && seen != NULL; m++)
		{
			mesh.first_index[m] = mesh.index_count;
			if (m == SHELL_COLLISION)
			{
				put_collision(&mesh, shell);
			}
			for (int c = 0; c < shell->candidate_count; c++)
			{
				if (!seen[c] || shell->candidates[c].material != m)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					mesh.indices[mesh.index_count++] = (uint32_t)shared_vertex(&mesh, &shell->candidates[c].corners[k], m);
				}
			}
			mesh.index_counts[m] = mesh.index_count - mesh.first_index[m];
		}
		for (int v = 0; v < mesh.vertex_count; v++)
		{
			for (int k = 0; k < 3; k++)
			{
				low[k] = SDL_min(low[k], mesh.vertices[v].position[k]);
				high[k] = SDL_max(high[k], mesh.vertices[v].position[k]);
			}
		}
		written = seen != NULL && write_file(pobj_path, &shell->settings, &mesh, low, high, footprint_low, footprint_high);
		if (written)
		{
			SDL_snprintf(message, message_size, "Shell: %s, %d of %d triangles seen from outside (the tiles' sheets %d), %d collision boxes, in %.1f s",
				pobj_path, kept, shell->candidate_count, (mesh.index_counts[SHELL_TILES] + mesh.index_counts[SHELL_SHINGLES] + mesh.index_counts[SHELL_SLATES]) / 3, shell->collision_count,
				(double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency());
		}
		else
		{
			SDL_snprintf(message, message_size, "Shell: cannot write %s", pobj_path);
		}
		SDL_free(seen);
	}
	SDL_free(mesh.vertices);
	SDL_free(mesh.weathering);
	SDL_free(mesh.indices);
	SDL_free(mesh.lookup);
	roof_tiles_free(tiles);
	plaster_free(plaster);
	wreck_model_destroy(model);
	b3DestroyWorld(world);
	free_shell(shell);
	SDL_free(shell);
	SDL_free(model);
	SDL_free(panels);
	SDL_free(details);
	SDL_free(cells);
	return written;
}
