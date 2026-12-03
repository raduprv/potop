// wb_shell.c - a breakable building whole, for looks: see wb_shell.h

#include "wb_shell.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#include "box3d/box3d.h"
#include "fragments.h"
#include "object_format.h"
#include "plaster.h"
#include "roof_tiles.h"
#include "wb_ini.h"
#include "wreck.h"
#include "wreck_file.h"
#include "wreck_mesh.h"

// [looks]' prefixes, as the game's (wrecks.c): the materials', the timber's
#define LOOK_TIMBER 3
#define LOOK_COUNT 4
static const char *const LOOK_NAMES[LOOK_COUNT] = { "wood", "brick", "glass", "timber" };

// The shell's materials, in the order written
typedef enum
{
	SHELL_BOARDS,
	SHELL_TIMBER,
	SHELL_BRICK,
	SHELL_GLASS,
	SHELL_DETAILS,
	SHELL_PLASTER,
	SHELL_TILES,
	SHELL_COLLISION,
	SHELL_MATERIALS
} shell_material_t;

static const char *const SHELL_MATERIAL_NAMES[SHELL_MATERIALS] = { "boards", "timber", "brick", "glass", "details", "plaster", "tiles",
	"collision" };

// The pictures the game puts on its plaster and tiles (wreck_looks.c), and
// its doors' and windows' cells (wrecks.c's details material)
static const char *const PLASTER_TEXTURES[4] = { "props/textures/house_plaster_sage_color.png", "props/textures/house_plaster_sage_normal.png",
	"props/textures/house_plaster_sage_arm.png", "" };
static const char *const TILE_TEXTURES[4] = { "textures/terracotta.png", "textures/terracotta_normal.png", "textures/terracotta_arm.png", "" };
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
#define SHELL_MIN_PIXELS 3               // a triangle with fewer pixels in all the views is not seen
#define SHELL_MINOR_SHARE 0.5f           // a tile's side (candidate_t's minor) kept only if this much of it is seen in some view (not a sliver between two tiles)
#define SHELL_TILE_PANELS_MAX 256
#define SHELL_TILE_ARC_SEGMENTS 6        // a tile's round foot in this many sides (the game's: 8; 3 read as square in the game)
// The tiles far off (a level of detail of their own: a strip a row, its
// round feet a straight edge): how far that is from them (meters; the game
// draws it once that is under objects.prop_lod_pixels on screen)
#define SHELL_ROWS_ERROR 0.03f
#define SHELL_PLASTER_PANELS_MAX 1024

typedef struct
{
	char albedo[SHELL_PATH_LENGTH];
	char normal[SHELL_PATH_LENGTH];
	char orm[SHELL_PATH_LENGTH];
	float texture_meters;
} shell_look_t;

typedef struct
{
	shell_look_t looks[LOOK_COUNT];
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
	// 0: the shell's own; 1: the tiles' rows, its levels of detail
	// (drawn far off only, not looked for in the views)
	int level;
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
	int adding_level;
} shell_t;

// ---------------------------------------------------------------------------
// The game's looks

static void default_settings(shell_settings_t *settings)
{
	// (as the game's wrecks.c default_looks)
	static const char *const albedos[LOOK_COUNT] = { "props/textures/carved_oak_color.png", "props/textures/granite_color.png", "",
		"props/textures/house_timber_color.png" };
	static const char *const normals[LOOK_COUNT] = { "props/textures/carved_oak_normal.png", "props/textures/granite_normal.png", "",
		"props/textures/house_timber_normal.png" };
	static const char *const orms[LOOK_COUNT] = { "props/textures/carved_oak_arm.png", "props/textures/granite_arm.png", "",
		"props/textures/house_timber_arm.png" };

	SDL_zerop(settings);
	for (int l = 0; l < LOOK_COUNT; l++)
	{
		SDL_strlcpy(settings->looks[l].albedo, albedos[l], sizeof(settings->looks[l].albedo));
		SDL_strlcpy(settings->looks[l].normal, normals[l], sizeof(settings->looks[l].normal));
		SDL_strlcpy(settings->looks[l].orm, orms[l], sizeof(settings->looks[l].orm));
		settings->looks[l].texture_meters = 1.0f;
	}
	settings->board_gap = 0.008f;
	plaster_settings_default(&settings->plaster);
	roof_tiles_settings_default(&settings->tiles);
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
		for (int l = 0; l < LOOK_COUNT; l++)
		{
			size_t prefix = SDL_strlen(LOOK_NAMES[l]);
			shell_look_t *look = &settings->looks[l];
			const char *rest;

			if (SDL_strncmp(key, LOOK_NAMES[l], prefix) != 0 || key[prefix] != '_')
			{
				continue;
			}
			rest = key + prefix + 1;
			if (SDL_strcmp(rest, "albedo") == 0)
			{
				SDL_strlcpy(look->albedo, value, sizeof(look->albedo));
			}
			else if (SDL_strcmp(rest, "normal") == 0)
			{
				SDL_strlcpy(look->normal, value, sizeof(look->normal));
			}
			else if (SDL_strcmp(rest, "orm") == 0)
			{
				SDL_strlcpy(look->orm, value, sizeof(look->orm));
			}
			else if (SDL_strcmp(rest, "meters") == 0)
			{
				look->texture_meters = SDL_max((float)SDL_atof(value), 0.05f);
			}
		}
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
	shell->candidates[shell->candidate_count].level = shell->adding_level;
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
	const shell_look_t *look = &shell->settings.looks[timber ? LOOK_TIMBER : piece->material];
	static wreck_mesh_t mesh;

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
		shell->adding_material = SHELL_DETAILS;
	}
	else if (piece->material == WRECK_MATERIAL_WOOD)
	{
		shell->adding_material = timber ? SHELL_TIMBER : SHELL_BOARDS;
	}
	else
	{
		shell->adding_material = piece->material == WRECK_MATERIAL_BRICK ? SHELL_BRICK : SHELL_GLASS;
	}
	wreck_mesh_piece(&mesh, piece, half, piece->half_length, cell, look->texture_meters, shell->settings.board_gap);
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
			corners[c].uv[0] = source[6];
			corners[c].uv[1] = source[7];
		}
		add_candidate(shell, corners);
	}
}

// A tile simplified: the game's (fragments.c's tile_corners: a slab, its
// foot round) with its foot in SHELL_TILE_ARC_SEGMENTS sides, its faces
// up and down fans from a corner (not from the middle): some 10 triangles
// a tile seen, not 20
static int tile_mesh(float positions[][3], float normals[][3], uint16_t *indices)
{
	float points[SHELL_TILE_ARC_SEGMENTS + 3][2];
	int count = 0;
	int vertex_count = 0;
	int index_count = 0;

	// (going round from +x towards +z, as make_slab's)
	for (int i = 0; i <= SHELL_TILE_ARC_SEGMENTS; i++)
	{
		float angle = 3.14159265f * (float)i / (float)SHELL_TILE_ARC_SEGMENTS;

		points[count][0] = SDL_cosf(angle);
		points[count][1] = 0.4f + 0.6f * SDL_sinf(angle);
		count++;
	}
	points[count][0] = -1.0f;
	points[count][1] = -1.0f;
	count++;
	points[count][0] = 1.0f;
	points[count][1] = -1.0f;
	count++;
	for (int face = 0; face < 2; face++)
	{
		float y = face == 0 ? 1.0f : -1.0f;
		int first = vertex_count;

		for (int c = 0; c < count; c++)
		{
			positions[vertex_count][0] = points[c][0];
			positions[vertex_count][1] = y;
			positions[vertex_count][2] = points[c][1];
			normals[vertex_count][0] = 0.0f;
			normals[vertex_count][1] = y;
			normals[vertex_count][2] = 0.0f;
			vertex_count++;
		}
		for (int c = 1; c + 1 < count; c++)
		{
			indices[index_count++] = (uint16_t)first;
			indices[index_count++] = (uint16_t)(first + (face == 0 ? c + 1 : c));
			indices[index_count++] = (uint16_t)(first + (face == 0 ? c : c + 1));
		}
	}
	for (int c = 0; c < count; c++)
	{
		const float *a = points[c];
		const float *b = points[(c + 1) % count];
		float normal_x = b[1] - a[1];
		float normal_z = -(b[0] - a[0]);
		float length = SDL_sqrtf(normal_x * normal_x + normal_z * normal_z);
		const float corners[4][2] = { { a[0], -1.0f }, { b[0], -1.0f }, { b[0], 1.0f }, { a[0], 1.0f } };
		const float depths[4] = { a[1], b[1], b[1], a[1] };
		int first = vertex_count;

		for (int k = 0; k < 4; k++)
		{
			positions[vertex_count][0] = corners[k][0];
			positions[vertex_count][1] = corners[k][1];
			positions[vertex_count][2] = depths[k];
			normals[vertex_count][0] = normal_x / length;
			normals[vertex_count][1] = 0.0f;
			normals[vertex_count][2] = normal_z / length;
			vertex_count++;
		}
		indices[index_count++] = (uint16_t)first;
		indices[index_count++] = (uint16_t)(first + 2);
		indices[index_count++] = (uint16_t)(first + 1);
		indices[index_count++] = (uint16_t)first;
		indices[index_count++] = (uint16_t)(first + 3);
		indices[index_count++] = (uint16_t)(first + 2);
	}
	return index_count;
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
		shell->adding_sheet = instance->pictures == FRAGMENT_PICTURES_PLASTER && face[2] > 0.5f;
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

// A plaster bit (a box) or a tile (tile_mesh)
static void add_instance(void *user, const fragment_instance_t *instance)
{
	shell_t *shell = user;
	static float positions[64][3];
	static float normals[64][3];
	static uint16_t indices[256];
	int vertex_count = 0;
	bool tile = instance->pictures == FRAGMENT_PICTURES_TILES;
	int index_count = tile ? tile_mesh(positions, normals, indices) : fragment_shape_mesh(FRAGMENT_SHAPE_BOX, positions, normals, &vertex_count, indices);

	shell->adding_material = tile ? SHELL_TILES : SHELL_PLASTER;
	shell->adding_level = 0;
	add_box(shell, instance->position, instance->rotation, instance->scale, false);
	add_mesh(shell, instance, (const float (*)[3])positions, (const float (*)[3])normals, indices, index_count, false);
}

// A run of a row's tiles far off: one box over them all (its back under
// the row above left out), its pictures laid on as on its first tile
static void add_row(void *user, const fragment_instance_t *first, const fragment_instance_t *last, int count)
{
	shell_t *shell = user;
	static float positions[64][3];
	static float normals[64][3];
	static uint16_t indices[256];
	int vertex_count = 0;
	int index_count = fragment_shape_mesh(FRAGMENT_SHAPE_BOX, positions, normals, &vertex_count, indices);
	fragment_instance_t row = *first;
	float across[3];
	const float x_axis[3] = { 1.0f, 0.0f, 0.0f };
	float span[3];
	float middle[3];

	(void)count;
	rotate_vector(first->rotation, x_axis, across);
	for (int k = 0; k < 3; k++)
	{
		middle[k] = 0.5f * (first->position[k] + last->position[k]);
		span[k] = last->position[k] - first->position[k];
	}
	row.scale[0] = first->scale[0] + 0.5f * SDL_fabsf(dot_3(span, across));
	row.position[0] = middle[0];
	row.position[1] = middle[1];
	row.position[2] = middle[2];
	// (the pictures as on the first tile: from the row's middle, that far
	// along across)
	{
		float offset[3] = { middle[0] - first->position[0], middle[1] - first->position[1], middle[2] - first->position[2] };
		float panel[4];
		float panel_across[3];
		float panel_up[3];
		const float y_axis[3] = { 0.0f, 1.0f, 0.0f };
		const float undo_quarter[4] = { -0.70710678f, 0.0f, 0.0f, 0.70710678f };
		const float undo_spin[4] = { 0.0f, -SDL_sinf(0.5f * first->placing[3]), 0.0f, SDL_cosf(0.5f * first->placing[3]) };

		SDL_memcpy(panel, first->rotation, sizeof(panel));
		multiply_quaternions(panel, undo_spin, panel);
		multiply_quaternions(panel, undo_quarter, panel);
		rotate_vector(panel, x_axis, panel_across);
		rotate_vector(panel, y_axis, panel_up);
		row.placing[0] = first->placing[0] + dot_3(offset, panel_across);
		row.placing[1] = first->placing[1] + dot_3(offset, panel_up);
	}
	shell->adding_material = SHELL_TILES;
	shell->adding_level = 1;
	add_mesh(shell, &row, (const float (*)[3])positions, (const float (*)[3])normals, indices, index_count, true);
	shell->adding_level = 0;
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

// One view drawn: each pixel the nearest triangle facing it; then each
// triangle's pixels counted into pixels
static void draw_view(const shell_t *shell, const view_t *view, float *depth, int *ids, int *pixels, int *view_pixels, float *drawn,
	float *best_share)
{
	int size = view->width * view->height;

	for (int i = 0; i < size; i++)
	{
		// (nearer: more; behind everything: the lowest)
		depth[i] = -1e30f;
		ids[i] = -1;
	}
	for (int c = 0; c < shell->candidate_count; c++)
	{
		const candidate_t *candidate = &shell->candidates[c];
		float corners[3][3];
		float area;

		if (candidate->level > 0)
		{
			continue;
		}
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

			for (int x = low_x; x <= high_x; x++)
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

// Every view: from far off (level to straight down, all round) and from
// where one stands round it (near and farther, eyes level and up)
static void count_pixels(const shell_t *shell, int *pixels, float *best_share)
{
	float middle[3];
	float extent = 0.0f;
	int most = SHELL_VIEW_PIXELS * SHELL_VIEW_PIXELS;
	float *depth = SDL_malloc(sizeof(float) * (size_t)most);
	int *ids = SDL_malloc(sizeof(int) * (size_t)most);
	int *view_pixels = SDL_calloc((size_t)SDL_max(shell->candidate_count, 1), sizeof(int));
	float *drawn = SDL_calloc((size_t)SDL_max(shell->candidate_count, 1), sizeof(float));
	view_t view;

	if (depth == NULL || ids == NULL || view_pixels == NULL || drawn == NULL)
	{
		SDL_free(depth);
		SDL_free(ids);
		SDL_free(view_pixels);
		SDL_free(drawn);
		return;
	}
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
			draw_view(shell, &view, depth, ids, pixels, view_pixels, drawn, best_share);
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
				draw_view(shell, &view, depth, ids, pixels, view_pixels, drawn, best_share);
			}
		}
	}
	SDL_free(depth);
	SDL_free(ids);
	SDL_free(view_pixels);
	SDL_free(drawn);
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
	int lod_index_counts[3];           // the tiles' levels of detail (after their own)
	int *lookup;                       // the vertices by their bytes' hash (open addressing; -1: free)
	int lookup_size;                   // a power of two
	int lookup_material;               // vertices are shared only within a material
} written_mesh_t;

static float weathering_kind(int material)
{
	switch (material)
	{
	case SHELL_BRICK:
		return OBJECT_WEATHERING_STONE;
	case SHELL_PLASTER:
		return OBJECT_WEATHERING_PLASTER;
	case SHELL_TILES:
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
	const shell_look_t *look = NULL;

	textures[0] = textures[1] = textures[2] = textures[3] = "";
	switch (material)
	{
	case SHELL_BOARDS:
		look = &settings->looks[WRECK_MATERIAL_WOOD];
		break;
	case SHELL_TIMBER:
		look = &settings->looks[LOOK_TIMBER];
		break;
	case SHELL_BRICK:
		look = &settings->looks[WRECK_MATERIAL_BRICK];
		break;
	case SHELL_GLASS:
		look = &settings->looks[WRECK_MATERIAL_GLASS];
		break;
	case SHELL_DETAILS:
		SDL_memcpy(textures, DETAIL_TEXTURES, sizeof(DETAIL_TEXTURES));
		return;
	case SHELL_PLASTER:
		SDL_memcpy(textures, PLASTER_TEXTURES, sizeof(PLASTER_TEXTURES));
		return;
	case SHELL_TILES:
		SDL_memcpy(textures, TILE_TEXTURES, sizeof(TILE_TEXTURES));
		return;
	default:
		return;
	}
	textures[0] = look->albedo;
	textures[1] = look->normal;
	textures[2] = look->orm;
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
	uint32_t footprint_count = 1;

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
	// (level 1 the tiles themselves: none off; the rows SHELL_ROWS_ERROR)
	for (int k = 1; k < 3 && mesh->lod_index_counts[0] > 0; k++)
	{
		header.lod_errors[k] = SHELL_ROWS_ERROR;
	}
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
		else if (m == SHELL_PLASTER || m == SHELL_TILES)
		{
			material.flags = OBJECT_MATERIAL_PASSABLE;
		}
		else
		{
			material.flags = OBJECT_MATERIAL_PASSABLE | OBJECT_MATERIAL_AGED;
		}
		if (m == SHELL_TILES && mesh->lod_index_counts[0] > 0)
		{
			material.flags |= OBJECT_MATERIAL_LODS | OBJECT_MATERIAL_LOD_MESHES;
			for (int k = 0; k < 3; k++)
			{
				material.lod_index_count[k] = (uint32_t)mesh->lod_index_counts[k];
			}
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
	wreck_settings_t model_settings;
	b3WorldDef world_definition = b3DefaultWorldDef();
	b3WorldId world;
	plaster_t *plaster = NULL;
	roof_tiles_t *tiles = NULL;
	written_mesh_t mesh;
	int unread_lines = 0;
	int kept = 0;
	int rows_kept = 0;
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
	detail_count = wreck_file_read_details(wreck_path, details, WRECK_PIECES_MAX);
	for (int d = 0; d < detail_count; d++)
	{
		if (details[d].piece >= 0 && details[d].piece < WRECK_PIECES_MAX)
		{
			SDL_memcpy(cells[details[d].piece], details[d].cell, sizeof(float[4]));
		}
	}
	// Its pieces (their boxes its collision shape)
	for (int p = 0; p < model->piece_count; p++)
	{
		const float *cell = cells[p][2] > cells[p][0] ? cells[p] : NULL;

		add_piece(shell, model, p, cell);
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
		plaster_draw_cells(plaster, &shell->settings.plaster, add_instance, shell);
	}
	panel_count = wreck_file_read_tiles(wreck_path, origin, no_turn, panels, SHELL_TILE_PANELS_MAX);
	if (panel_count > 0)
	{
		tiles = roof_tiles_create(&shell->settings.tiles, world, model, panels, panel_count);
		roof_tiles_draw(tiles, &shell->settings.tiles, add_instance, shell);
		roof_tiles_draw_rows(tiles, &shell->settings.tiles, add_row, shell);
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
			seen[c] = everything || shell->candidates[c].level > 0 || (pixels[c] >= SHELL_MIN_PIXELS && (!shell->candidates[c].minor || best_share[c] >= SHELL_MINOR_SHARE));
		}
		SDL_free(pixels);
		SDL_free(best_share);
		if (!everything && seen != NULL)
		{
			merge_plaster(shell, &seen);
		}
		kept = 0;
		rows_kept = 0;
		for (int c = 0; c < shell->candidate_count && seen != NULL; c++)
		{
			kept += seen[c] && shell->candidates[c].level == 0 ? 1 : 0;
			rows_kept += shell->candidates[c].level > 0 ? 1 : 0;
		}
		mesh.vertices = SDL_malloc(sizeof(object_file_vertex_t) * (size_t)((kept + rows_kept) * 3 + shell->collision_count * 24 + 1));
		mesh.weathering = SDL_malloc(sizeof(object_file_weathering_vertex_t) * (size_t)((kept + rows_kept) * 3 + shell->collision_count * 24 + 1));
		mesh.indices = SDL_malloc(sizeof(uint32_t) * (size_t)((2 * kept + 2 * rows_kept) * 3 + shell->collision_count * 36 + 1));
		mesh.lookup_size = 1;
		while (mesh.lookup_size < 2 * ((kept + rows_kept) * 3 + shell->collision_count * 24 + 1))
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
				if (!seen[c] || shell->candidates[c].material != m || shell->candidates[c].level != 0)
				{
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					mesh.indices[mesh.index_count++] = (uint32_t)shared_vertex(&mesh, &shell->candidates[c].corners[k], m);
				}
			}
			mesh.index_counts[m] = mesh.index_count - mesh.first_index[m];
			// (the tiles' levels of detail right after their own: level 1
			// their own again, levels 2 and 3 the rows. The near shadow map
			// draws level 1 at least: the rows' straight feet, a hair over
			// the tiles' round ones, shaded the tiles near by in squares)
			for (int level = 0; level < 3 && m == SHELL_TILES && rows_kept > 0; level++)
			{
				int level_first = mesh.index_count;

				if (level == 0)
				{
					for (int i = mesh.first_index[m]; i < level_first; i++)
					{
						mesh.indices[mesh.index_count++] = mesh.indices[i];
					}
				}
				for (int c = 0; c < shell->candidate_count && level > 0; c++)
				{
					if (shell->candidates[c].material != m || shell->candidates[c].level == 0)
					{
						continue;
					}
					for (int k = 0; k < 3; k++)
					{
						mesh.indices[mesh.index_count++] = (uint32_t)shared_vertex(&mesh, &shell->candidates[c].corners[k], m);
					}
				}
				mesh.lod_index_counts[level] = mesh.index_count - level_first;
			}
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
			SDL_snprintf(message, message_size, "Shell: %s, %d of %d triangles seen from outside (tiles %d, far off their rows %d), %d collision boxes, in %.1f s",
				pobj_path, kept, shell->candidate_count - rows_kept, mesh.index_counts[SHELL_TILES] / 3, rows_kept, shell->collision_count,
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
