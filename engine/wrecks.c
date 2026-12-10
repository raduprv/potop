// The breakable buildings on the map: see wrecks.h

#include "wrecks.h"

#include <SDL3/SDL.h>

#include "file_io.h"
#include "ini_parser.h"
#include "object_model.h"
#include "wreck_file.h"
#include "wreck_mesh.h"

// [looks]' keys for the atlas' columns (a building's own too): its boards'
// two woods, its beams' and logs' timber, its stones'
static bool set_column_key(int columns[WRECKS_COLUMN_ROLES], const char *key, const char *value)
{
	if (SDL_strcmp(key, "wood_columns") == 0)
	{
		char *end;
		long first = SDL_strtol(value, &end, 10);
		long second = SDL_strtol(end, NULL, 10);

		columns[WRECKS_COLUMN_WOOD] = SDL_clamp((int)first, 0, WRECK_MESH_ATLAS_COLUMNS - 1);
		// (one only: both looks the same)
		columns[WRECKS_COLUMN_WOOD_SECOND] = end != value && *end != '\0' ? SDL_clamp((int)second, 0, WRECK_MESH_ATLAS_COLUMNS - 1)
			: columns[WRECKS_COLUMN_WOOD];
		return true;
	}
	if (SDL_strcmp(key, "timber_column") == 0 || SDL_strcmp(key, "stone_column") == 0)
	{
		int role = key[0] == 't' ? WRECKS_COLUMN_TIMBER : WRECKS_COLUMN_STONE;

		columns[role] = SDL_clamp(SDL_atoi(value), 0, WRECK_MESH_ATLAS_COLUMNS - 1);
		return true;
	}
	return false;
}

// [looks]: wood_columns, timber_column, stone_column, board_gap,
// fragment_seconds (the rest, the atlas' sources, WreckingBall's); [cuts]: step_meters, vanish_meters; [plaster] and
// [tiles] (plaster.h, roof_tiles.h); [plants] impulse; every other section
// is the model's
static bool read_settings_key(void *user, const char *section, const char *key, const char *value)
{
	wrecks_t *wrecks = user;

	if (SDL_strcmp(section, "cuts") == 0)
	{
		if (SDL_strcmp(key, "step_meters") == 0)
		{
			return ini_value_to_float(value, &wrecks->cut_step_meters);
		}
		if (SDL_strcmp(key, "vanish_meters") == 0)
		{
			return ini_value_to_float(value, &wrecks->vanish_meters);
		}
		return false;
	}
	if (SDL_strcmp(section, "plaster") == 0)
	{
		return plaster_settings_set(&wrecks->plaster, key, value);
	}
	if (SDL_strcmp(section, "lamps") == 0)
	{
		bool ok = true;

		return light_source_parse(&wrecks->lamp_light, key, value, &ok) && ok;
	}
	if (SDL_strcmp(section, "tiles") == 0)
	{
		return roof_tiles_settings_set(&wrecks->tiles, key, value);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "impulse") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_impulse);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "landing_softness") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_landing_softness);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "self_softness") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_self_softness);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "landed_damping") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_landed_damping);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "airborne_damping") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_airborne_damping);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "landed_share") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_landed_share);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "landed_rolling") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_landed_rolling);
	}
	if (SDL_strcmp(section, "plants") == 0 && SDL_strcmp(key, "landed_friction") == 0)
	{
		return ini_value_to_float(value, &wrecks->plant_landed_friction);
	}
	if (SDL_strcmp(section, "death") == 0)
	{
		if (SDL_strcmp(key, "below") == 0)
		{
			return ini_value_to_float(value, &wrecks->death_below);
		}
		if (SDL_strcmp(key, "remains") == 0)
		{
			for (int r = 0; r < WRECK_FILE_REMAINS_COUNT; r++)
			{
				if (SDL_strcasecmp(value, wreck_file_remains_names[r]) == 0)
				{
					wrecks->death_remains = r;
					return true;
				}
			}
			return false;
		}
	}
	if (SDL_strcmp(section, "cleanup") == 0)
	{
		if (SDL_strcmp(key, "small_meters") == 0)
		{
			return ini_value_to_float(value, &wrecks->small_meters);
		}
		if (SDL_strcmp(key, "far_meters") == 0)
		{
			return ini_value_to_float(value, &wrecks->far_meters);
		}
		if (SDL_strcmp(key, "settle_seconds") == 0)
		{
			return ini_value_to_float(value, &wrecks->cleanup_settle_seconds);
		}
		if (SDL_strcmp(key, "effect") == 0)
		{
			SDL_strlcpy(wrecks->cleanup_effect, value, sizeof(wrecks->cleanup_effect));
			return true;
		}
		return false;
	}
	if (SDL_strcmp(section, "water") == 0)
	{
		if (SDL_strcmp(key, "minimum_depth") == 0)
		{
			return ini_value_to_float(value, &wrecks->water_minimum_depth);
		}
		if (SDL_strcmp(key, "look_steps") == 0)
		{
			float steps;

			if (!ini_value_to_float(value, &steps))
			{
				return false;
			}
			wrecks->water_look_steps = SDL_max((int)steps, 1);
			return true;
		}
		return false;
	}
	if (SDL_strcmp(section, "rest") == 0)
	{
		float *values[7] = { &wrecks->rest_seconds, &wrecks->settle_speed, &wrecks->settle_spin, &wrecks->settle_seconds, &wrecks->settle_threshold,
			&wrecks->rest_freeze, &wrecks->thaw_push };
		const char *keys[7] = { "seconds", "speed", "spin", "still_seconds", "threshold", "freeze", "thaw_push" };

		for (int k = 0; k < 7; k++)
		{
			if (SDL_strcmp(key, keys[k]) == 0)
			{
				return ini_value_to_float(value, values[k]);
			}
		}
		return false;
	}
	if (SDL_strcmp(section, "looks") == 0 && SDL_strcmp(key, "board_gap") == 0)
	{
		return ini_value_to_float(value, &wrecks->board_gap);
	}
	if (SDL_strcmp(section, "looks") == 0 && SDL_strcmp(key, "fragment_seconds") == 0)
	{
		return wrecks->fragments != NULL && ini_value_to_float(value, &wrecks->fragments->seconds);
	}
	if (SDL_strcmp(section, "looks") == 0)
	{
		set_column_key(wrecks->columns, key, value);
		return true;
	}
	if (SDL_strcmp(section, "atlas") == 0)
	{
		return true;
	}
	return wreck_settings_set(&wrecks->settings, section, key, value);
}

// A building's file's own [looks] key (over a copy of the game's columns),
// and its plaster's colour (plaster = NAME, [plaster] colors)
typedef struct
{
	const wrecks_t *wrecks;
	wrecks_building_t *building;
} looking_t;

static void building_look_key(void *user, const char *key, const char *value)
{
	looking_t *looking = user;

	if (SDL_strcmp(key, "plaster") == 0)
	{
		looking->building->plaster_color = plaster_color_find(&looking->wrecks->plaster, value);
	}
	else if (!set_column_key(looking->building->columns, key, value))
	{
		SDL_Log("Wrecks: a building's [looks]: no key %s", key);
	}
}

void wrecks_initialize(wrecks_t *wrecks)
{
	SDL_zerop(wrecks);
	wreck_settings_default(&wrecks->settings);
	// (the atlas' columns as data/wreck.ini's [atlas] lays them: carved oak,
	// hewn dark wood, the houses' timber, granite)
	wrecks->columns[WRECKS_COLUMN_WOOD] = 0;
	wrecks->columns[WRECKS_COLUMN_WOOD_SECOND] = 0;
	wrecks->columns[WRECKS_COLUMN_TIMBER] = 2;
	wrecks->columns[WRECKS_COLUMN_STONE] = 3;
	wrecks->cut_step_meters = 0.1f;
	wrecks->vanish_meters = 0.1f;
	plaster_settings_default(&wrecks->plaster);
	roof_tiles_settings_default(&wrecks->tiles);
	wrecks->plant_impulse = 60.0f;
	wrecks->plant_landing_softness = -1.0f;
	wrecks->plant_self_softness = -1.0f;
	wrecks->plant_landed_damping = 15.0f;
	wrecks->plant_landed_share = 0.15f;
	wrecks->plant_airborne_damping = 3.0f;
	wrecks->plant_landed_rolling = 1.0f;
	wrecks->plant_landed_friction = 1.0f;
	wrecks->rest_seconds = 15.0f;
	wrecks->water_minimum_depth = 0.02f;
	wrecks->water_look_steps = 8;
	wrecks->board_gap = 0.008f;
	// (a lamp's light: a lantern's, data/objects.ini, unless [lamps] says)
	light_source_reset(&wrecks->lamp_light);
	wrecks->lamp_light.color[0] = 1.0f;
	wrecks->lamp_light.color[1] = 0.75f;
	wrecks->lamp_light.color[2] = 0.45f;
	wrecks->lamp_light.intensity = 1.2f;
	wrecks->lamp_light.radius_meters = 7.0f;
	wrecks->lamp_light.flicker = 0.15f;
	wrecks->lamp_light.core_meters = 0.09f;
	wrecks->lamp_light.height_meters = 0.0f;
	// (and the room's light by day, lights.h: as much of the sky's as out
	// in the open, a room's width round)
	wrecks->lamp_light.indoor = 1.0f;
	wrecks->lamp_light.indoor_radius_meters = 9.0f;
	wrecks->small_meters = 0.6f;
	wrecks->far_meters = 3.0f;
	wrecks->cleanup_settle_seconds = 1.0f;
	SDL_strlcpy(wrecks->cleanup_effect, "wreck_cleanup", sizeof(wrecks->cleanup_effect));
	wrecks->settle_speed = 0.05f;
	wrecks->settle_spin = 0.5f;
	wrecks->settle_seconds = 2.0f;
	wrecks->settle_threshold = 2.0f;
	wrecks->rest_freeze = 1.0f;
	wrecks->death_remains = WRECK_FILE_REMAINS_SOLID;
	wrecks->death_below = 0.3f;
	wrecks->thaw_push = 20.0f;
	wrecks->physics = b3_nullWorldId;
	wrecks->fragments = SDL_calloc(1, sizeof(fragments_t));
	if (wrecks->fragments != NULL)
	{
		fragments_clear(wrecks->fragments);
		wrecks->fragments->seconds = 20.0f;
	}
	if (!ini_parse_data_file("wreck.ini", read_settings_key, wrecks))
	{
		SDL_Log("Wrecks: no data/wreck.ini, the model's own numbers");
	}
	wrecks->cut_step_meters = SDL_clamp(wrecks->cut_step_meters, 0.02f, 10.0f);
	wrecks->vanish_meters = SDL_max(wrecks->vanish_meters, 0.0f);
}

// ---------------------------------------------------------------------------
// The pieces' models

// The material a piece's model is drawn with: the wreck atlas
// (textures/wreck_atlas_*: wood and stone), or glass's plain color
static object_material_t material_of(objects_t *objects, wreck_material_t which)
{
	object_material_t material;

	SDL_zero(material);
	if (which != WRECK_MATERIAL_GLASS)
	{
		material.texture = object_texture_cache_get(&objects->textures, "textures/wreck_atlas_color.png", false);
		material.normal_texture = object_texture_cache_get(&objects->textures, "textures/wreck_atlas_normal.png", true);
		material.orm_texture = object_texture_cache_get(&objects->textures, "textures/wreck_atlas_arm.png", true);
	}
	if (material.texture == NULL)
	{
		// (glass, or no atlas baked: a plain color)
		static const uint8_t colors[WRECK_MATERIAL_COUNT][4] = { { 140, 100, 65, 255 }, { 150, 70, 50, 255 }, { 160, 190, 200, 255 } };

		material.texture = object_texture_solid(colors[which]);
	}
	if (material.normal_texture == NULL)
	{
		material.normal_texture = object_default_texture(OBJECT_DEFAULT_NORMAL);
	}
	if (material.orm_texture == NULL)
	{
		material.orm_texture = object_default_texture(OBJECT_DEFAULT_ORM);
	}
	material.emissive_texture = object_default_texture(OBJECT_DEFAULT_EMISSIVE);
	material.shaded = true;
	material.solid = true;
	// (a building's part: drawn with the buildings, in their calls, from
	// the shared buffers, objects_procedural_type)
	material.aged = true;
	return material;
}

// The details atlas' material (props/textures/house_details_*: what glows
// after dark too, the windows' glass)
static object_material_t details_material(objects_t *objects)
{
	object_material_t material;

	SDL_zero(material);
	material.texture = object_texture_cache_get(&objects->textures, "props/textures/house_details_color.png", false);
	if (material.texture == NULL)
	{
		static const uint8_t color[4] = { 120, 90, 60, 255 };

		material.texture = object_texture_solid(color);
	}
	material.normal_texture = object_texture_cache_get(&objects->textures, "props/textures/house_details_normal.png", true);
	material.orm_texture = object_texture_cache_get(&objects->textures, "props/textures/house_details_arm.png", true);
	material.emissive_texture = object_texture_cache_get(&objects->textures, "props/textures/house_details_emissive.png", false);
	material.normal_texture = material.normal_texture != NULL ? material.normal_texture : object_default_texture(OBJECT_DEFAULT_NORMAL);
	material.orm_texture = material.orm_texture != NULL ? material.orm_texture : object_default_texture(OBJECT_DEFAULT_ORM);
	material.emissive_texture = material.emissive_texture != NULL ? material.emissive_texture : object_default_texture(OBJECT_DEFAULT_EMISSIVE);
	material.shaded = true;
	material.solid = true;
	material.aged = true;
	return material;
}

// A piece's cell of the details atlas, if it has one (only as it was
// placed: a part cut off it is plain)
static const float *piece_cell(const wrecks_building_t *building, int piece)
{
	if (building->cells == NULL || piece < 0 || piece >= building->placed_piece_count || building->cells[piece][2] <= building->cells[piece][0])
	{
		return NULL;
	}
	return building->cells[piece];
}

// Half a piece's length along its long axis (a log's along its X); -1 if
// it is not long (it is not cut)
static float piece_half_length(const wreck_piece_t *piece)
{
	if (piece->shape == WRECK_PIECE_LOG)
	{
		return piece->half_length;
	}
	// (along what the whole piece was long along: a part of it cut short,
	// long no more by the model, is still drawn as a length of that piece)
	if (piece->whole_axis < 0)
	{
		return -1.0f;
	}
	return (&piece->half_extents.x)[piece->whole_axis];
}

// Half of steps cut steps' length (the one sum, made and looked for alike)
static float step_half_length(const wrecks_t *wrecks, int steps)
{
	return 0.5f * wrecks->cut_step_meters * (float)steps;
}

// Half the length a piece is drawn at: a whole one's own (half_whole 0,
// or it is not shorter), a cut one's rounded to the nearest [cuts]
// step_meters (at most the whole one's: its own model), drawn flush with
// the end it is held by (piece_draw_offset: what it lacks or has over at
// its broken end); one shorter than half a step as it is
static float drawn_half_length(const wrecks_t *wrecks, float half_length, float half_whole)
{
	int steps;

	if (half_whole <= 0.0f || half_length >= half_whole - 0.0005f)
	{
		return half_length;
	}
	steps = (int)SDL_floorf(2.0f * half_length / wrecks->cut_step_meters + 0.5f);
	if (steps >= 1 && step_half_length(wrecks, steps) >= half_whole - 0.0005f)
	{
		return half_whole;
	}
	return steps >= 1 ? step_half_length(wrecks, steps) : half_length;
}

// How far along its length a cut piece's model is moved off its middle
// (meters, along its own whole_axis): flush with the end its whole links
// hold it by, what it is drawn short or long by at its broken end (0: a
// whole piece, or one held by nothing)
static float piece_draw_offset(const wrecks_t *wrecks, const wrecks_building_t *building, int piece_index)
{
	const wreck_model_t *model = building->model;
	const wreck_piece_t *piece = &model->pieces[piece_index];
	float half_length = piece_half_length(piece);
	float half_whole = building->piece_whole[piece_index];
	float lacking;
	float toward = 0.0f;
	b3Vec3 axis = { 0.0f, 0.0f, 0.0f };

	if (half_length <= 0.0f || half_whole <= 0.0f || piece->whole_axis < 0 || piece->whole_axis > 2)
	{
		return 0.0f;
	}
	lacking = half_length - drawn_half_length(wrecks, half_length, half_whole);
	if (SDL_fabsf(lacking) < 0.0005f)
	{
		return 0.0f;
	}
	(&axis.x)[piece->whole_axis] = 1.0f;
	axis = b3RotateVector(piece->local.q, axis);
	// (which end its whole links are at)
	for (int l = 0; l < model->link_count; l++)
	{
		const wreck_link_t *link = &model->links[l];

		if (!link->broken && (link->piece_a == piece_index || link->piece_b == piece_index))
		{
			toward += b3Dot(b3Sub(link->local_point, piece->local.p), axis);
		}
	}
	if (SDL_fabsf(toward) < 1e-4f)
	{
		return 0.0f;
	}
	return toward > 0.0f ? lacking : -lacking;
}

static uint32_t key_hash(const char *key)
{
	uint32_t hash = 2166136261u;

	for (const char *c = key; *c != '\0'; c++)
	{
		hash = (hash ^ (uint8_t)*c) * 16777619u;
	}
	return hash != 0u ? hash : 1u;
}

// The procedural type made for a key, from wrecks_t's lookup (checked: the
// type's model still is that key's); -1 if none
static int cached_type(const wrecks_t *wrecks, const objects_t *objects, const char *key)
{
	uint32_t hash = key_hash(key);

	for (uint32_t probe = 0; probe < WRECKS_TYPE_CACHE; probe++)
	{
		uint32_t place = (hash + probe) & (WRECKS_TYPE_CACHE - 1);
		int type = wrecks->type_cache_types[place];

		if (wrecks->type_cache_hashes[place] == 0u)
		{
			return -1;
		}
		if (wrecks->type_cache_hashes[place] == hash && type >= 0 && type < objects->types.type_count)
		{
			int model = objects->types.types[type].model;

			if (model >= 0 && model < objects->model_count && SDL_strcmp(objects->models[model].name, key) == 0)
			{
				return type;
			}
		}
	}
	return -1;
}

static void cache_type(wrecks_t *wrecks, const char *key, int type)
{
	uint32_t hash = key_hash(key);

	if (type < 0)
	{
		return;
	}
	for (uint32_t probe = 0; probe < WRECKS_TYPE_CACHE; probe++)
	{
		uint32_t place = (hash + probe) & (WRECKS_TYPE_CACHE - 1);

		if (wrecks->type_cache_hashes[place] == 0u)
		{
			wrecks->type_cache_hashes[place] = hash;
			wrecks->type_cache_types[place] = type;
			return;
		}
	}
}

// The procedural type a piece is drawn with (made now if it is the first
// of its shape, size and material); -1 if it cannot be. half_whole: half
// the length of the whole piece it was cut from (0: drawn as it is)
// The atlas' column a piece is drawn from: glass none (-1), a brick its
// building's stone, a beam or a log its timber, a board the wood of its
// look (its color, wreck_file.h: a cut part's its whole's)
static int piece_column(const wrecks_building_t *building, const wreck_piece_t *piece)
{
	if (piece->material == WRECK_MATERIAL_GLASS)
	{
		return -1;
	}
	if (piece->material == WRECK_MATERIAL_BRICK)
	{
		return building->columns[WRECKS_COLUMN_STONE];
	}
	if (wreck_mesh_timber(piece))
	{
		return building->columns[WRECKS_COLUMN_TIMBER];
	}
	return building->columns[wreck_file_piece_look(piece->color) == 1 ? WRECKS_COLUMN_WOOD_SECOND : WRECKS_COLUMN_WOOD];
}

// A lamp piece's half size as drawn at most: the piece is what is hit, as
// big as its light's glowing core ([lamps] light_core), the little box drawn
// lost within it (the lights find only objects with a model)
#define LAMP_DRAWN_HALF_METERS 0.01f

// Which of a door's or a window's broad faces is outside (lit at night):
// wreck_mesh_outside; 0 for a piece without a cell
static int piece_outside(const wrecks_building_t *building, int piece)
{
	return piece_cell(building, piece) != NULL ? wreck_mesh_outside(&building->model->pieces[piece], building->detail_center) : 0;
}

static int piece_type(wrecks_t *wrecks, objects_t *objects, const wreck_piece_t *piece, float half_whole, const float *cell, int outside,
	int column, bool lamp)
{
	char key[OBJECT_MODEL_NAME_LENGTH];
	int type;
	static wreck_mesh_t mesh;
	object_material_t material;
	float log_half_length = piece->half_length;
	float half[3] = { piece->half_extents.x, piece->half_extents.y, piece->half_extents.z };
	float half_length = piece_half_length(piece);

	if (half_length > 0.0f)
	{
		float drawn = drawn_half_length(wrecks, half_length, half_whole);

		if (piece->shape == WRECK_PIECE_LOG)
		{
			log_half_length = drawn;
		}
		else
		{
			half[piece->whole_axis] = drawn;
		}
	}
	// (a lamp: hit as big as its light's glowing core, drawn hidden within it)
	if (lamp)
	{
		for (int k = 0; k < 3; k++)
		{
			half[k] = SDL_min(half[k], LAMP_DRAWN_HALF_METERS);
		}
	}
	wreck_mesh_key(piece, half, log_half_length, cell, outside, column, key, sizeof(key));
	// (a lamp: a type of its own, which gives light)
	if (lamp)
	{
		SDL_strlcat(key, ":lamp", sizeof(key));
	}
	type = cached_type(wrecks, objects, key);
	if (type >= 0)
	{
		return type;
	}
	wreck_mesh_piece(&mesh, piece, half, log_half_length, cell, outside, column, wrecks->board_gap);
	material = cell != NULL ? details_material(objects) : material_of(objects, piece->material);
	// (a log, a felled tree's, cut anywhere: a model of its own each time,
	// not in the shared buffers, which would be made again for each)
	material.aged = piece->shape != WRECK_PIECE_LOG;
	// (glass, a window's: no shadow, the sun through it onto the floor)
	material.no_shadow = piece->material == WRECK_MATERIAL_GLASS;
	type = objects_procedural_type(objects, key, mesh.vertices, mesh.tangents, (uint32_t)mesh.vertex_count, mesh.indices,
		(uint32_t)mesh.index_count, &material);
	// (its light where the piece is, as long as it lasts: lights.c finds the
	// objects whose type gives light)
	if (lamp && type >= 0)
	{
		objects->types.types[type].light = wrecks->lamp_light;
		// (its room's light by day is the building's, from where the lamp
		// hung, not the lamp's own: wrecks_indoor_lights)
		objects->types.types[type].light.indoor = 0.0f;
	}
	cache_type(wrecks, key, type);
	return type;
}

// Whether a piece is cut while the game runs, its lengths made ahead: a
// board or a beam (wood, a box long one way); not a log, a brick, glass
static bool cut_ahead(const wreck_piece_t *piece)
{
	return piece->material == WRECK_MATERIAL_WOOD && piece->shape == WRECK_PIECE_BOX && piece->long_axis >= 0;
}

// Every length a building's boards and beams can be cut to, made now
// (rounded down to [cuts] step_meters, from the shortest drawn up to the
// longest whole one of each kind): the first building with a kind makes
// its lengths, a later one only those longer than any before. A cut then
// makes no model while the game runs
static void make_cut_lengths(wrecks_t *wrecks, objects_t *objects, const wrecks_building_t *building)
{
	const wreck_model_t *model = building->model;
	int made = 0;
	uint64_t start = SDL_GetPerformanceCounter();

	for (int p = 0; p < building->placed_piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		char profile_key[96];
		uint32_t hash = 2166136261u;
		int profile = -1;
		int longest;
		int shortest;
		float half[3];

		if (!cut_ahead(piece))
		{
			continue;
		}
		half[0] = piece->half_extents.x;
		half[1] = piece->half_extents.y;
		half[2] = piece->half_extents.z;
		half[piece->long_axis] = 0.0f;
		SDL_snprintf(profile_key, sizeof(profile_key), "%d:%.3f:%.3f:%.3f@%d", piece->material, (double)half[0], (double)half[1], (double)half[2],
			piece_column(building, piece));
		for (const char *c = profile_key; *c != '\0'; c++)
		{
			hash = (hash ^ (uint8_t)*c) * 16777619u;
		}
		hash = hash != 0u ? hash : 1u;
		// (its longest length, in whole steps under the whole piece: the
		// whole piece is drawn as it is)
		longest = (int)SDL_floorf(2.0f * (&piece->half_extents.x)[piece->long_axis] / wrecks->cut_step_meters - 0.001f);
		shortest = SDL_max((int)SDL_ceilf(wrecks->vanish_meters / wrecks->cut_step_meters - 0.001f), 1);
		for (int i = 0; i < wrecks->profile_count; i++)
		{
			if (wrecks->profiles[i].hash == hash)
			{
				profile = i;
				break;
			}
		}
		// (its shortest still there? The objects' procedural models made
		// again, a map loaded: all of them made anew)
		if (profile >= 0 && wrecks->profiles[profile].steps_made >= shortest)
		{
			char key[OBJECT_MODEL_NAME_LENGTH];
			float probe[3] = { piece->half_extents.x, piece->half_extents.y, piece->half_extents.z };

			probe[piece->long_axis] = step_half_length(wrecks, shortest);
			wreck_mesh_key(piece, probe, piece->half_length, NULL, 0, piece_column(building, piece), key, sizeof(key));
			if (cached_type(wrecks, objects, key) < 0)
			{
				wrecks->profiles[profile].steps_made = shortest - 1;
			}
		}
		if (profile < 0)
		{
			if (wrecks->profile_count >= WRECKS_PROFILES_MAX)
			{
				continue;
			}
			profile = wrecks->profile_count++;
			wrecks->profiles[profile].hash = hash;
			wrecks->profiles[profile].steps_made = shortest - 1;
		}
		for (int steps = SDL_max(wrecks->profiles[profile].steps_made + 1, shortest); steps <= longest; steps++)
		{
			wreck_piece_t cut = *piece;

			(&cut.half_extents.x)[piece->long_axis] = step_half_length(wrecks, steps);
			if (piece_type(wrecks, objects, &cut, 0.0f, NULL, 0, piece_column(building, piece), false) >= 0)
			{
				made++;
			}
		}
		wrecks->profiles[profile].steps_made = SDL_max(wrecks->profiles[profile].steps_made, longest);
	}
	if (made > 0)
	{
		SDL_Log("Wrecks: %s: %d cut lengths made ahead (%d kinds of board and beam so far) in %.1f ms", building->name, made, wrecks->profile_count,
			1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency());
	}
}

// ---------------------------------------------------------------------------
// What the fragments ask of the world (fragments.h)

static float host_ground_height(void *user, float x, float z)
{
	const wrecks_t *wrecks = user;

	return wrecks->terrain != NULL ? terrain_sample_height_meters(wrecks->terrain, x, z) : 0.0f;
}

static bool host_cast_down(void *user, const float origin[3], float length, float hit[3], float normal[3])
{
	const wrecks_t *wrecks = user;
	b3RayResult result;

	if (!b3World_IsValid(wrecks->physics))
	{
		return false;
	}
	result = b3World_CastRayClosest(wrecks->physics, (b3Vec3){ origin[0], origin[1], origin[2] }, (b3Vec3){ 0.0f, -length, 0.0f },
		b3DefaultQueryFilter());
	if (!result.hit)
	{
		return false;
	}
	hit[0] = result.point.x;
	hit[1] = result.point.y;
	hit[2] = result.point.z;
	normal[0] = result.normal.x;
	normal[1] = result.normal.y;
	normal[2] = result.normal.z;
	return true;
}

static void make_host(const wrecks_t *wrecks, fragments_host_t *host)
{
	host->user = (void *)wrecks;
	host->ground_height = host_ground_height;
	host->cast_down = host_cast_down;
	host->dust = NULL;
}

// ---------------------------------------------------------------------------
// The buildings

static void take_objects(wrecks_building_t *building, objects_t *objects)
{
	for (int p = 0; p < WRECK_PIECES_MAX; p++)
	{
		if (building->piece_objects[p] != 0)
		{
			int index = objects_find_id(objects, building->piece_objects[p]);

			if (index >= 0)
			{
				objects_kill(objects, index);
			}
			building->piece_objects[p] = 0;
		}
	}
}

// Whether a building is resting: long enough since it was last hit
// ([rest] seconds), its core not run and its pieces put to sleep
static bool resting(const wrecks_t *wrecks, const wrecks_building_t *building)
{
	return wrecks->rest_seconds > 0.0f && wrecks->seconds - building->impact_seconds >= (double)wrecks->rest_seconds;
}

// As it comes to rest: its loose wood no longer than [cleanup]
// small_meters taken away at once, a puff of dust where each was; then
// it is left awake a little ([cleanup] settle_seconds), for what lay on
// that to settle
static void clear_small(wrecks_t *wrecks, wrecks_building_t *building)
{
	wreck_model_t *model = building->model;
	bool puffs = wrecks->particles != NULL && wrecks->cleanup_effect[0] != '\0';
	static int group_counts[WRECK_PIECES_MAX];
	static bool group_has_other[WRECK_PIECES_MAX];
	static bool group_is_small[WRECK_PIECES_MAX];
	static bool group_is_near[WRECK_PIECES_MAX];
	// (a plant's lies where it fell: a felled tree is outside where it stood)
	float far_meters = building->skin.vertex_count == 0 ? wrecks->far_meters : 0.0f;
	int cleared = 0;
	int cleared_far = 0;

	building->cleared = true;
	if (wrecks->small_meters <= 0.0f && far_meters <= 0.0f)
	{
		return;
	}
	// (all its pieces wood, short, and few: each group's count and whether
	// any piece of it is not such, in one go over the pieces; a go over
	// them for every group was a million looks for a fallen house)
	SDL_memset(group_counts, 0, sizeof(group_counts));
	SDL_memset(group_has_other, 0, sizeof(group_has_other));
	SDL_memset(group_is_near, 0, sizeof(group_is_near));
	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		float longest;

		if (piece->group == WRECK_GONE)
		{
			continue;
		}
		// (far: every piece of the group further than far_meters outside
		// where the building stood)
		if (far_meters > 0.0f && !group_is_near[piece->group] && !model->groups[piece->group].anchored)
		{
			b3Transform place = wreck_model_piece_transform(model, p);

			group_is_near[piece->group] = place.p.x >= building->footprint_low[0] - far_meters && place.p.x <= building->footprint_high[0] + far_meters
				&& place.p.z >= building->footprint_low[1] - far_meters && place.p.z <= building->footprint_high[1] + far_meters;
		}
		longest = piece->shape == WRECK_PIECE_LOG ? 2.0f * piece->half_length
			: 2.0f * SDL_max(piece->half_extents.x, SDL_max(piece->half_extents.y, piece->half_extents.z));
		group_counts[piece->group]++;
		if (piece->material != WRECK_MATERIAL_WOOD || longest > wrecks->small_meters || wrecks->small_meters <= 0.0f)
		{
			group_has_other[piece->group] = true;
		}
	}
	for (int g = 0; g < WRECK_PIECES_MAX; g++)
	{
		const wreck_group_t *group = &model->groups[g];

		group_is_small[g] = group->used && !group->anchored && b3Body_IsValid(group->body) && !group_has_other[g] && group_counts[g] > 0
			&& group_counts[g] <= WRECKS_SMALL_GROUP_PIECES;
		// (the far ones go the same way, small or not)
		if (far_meters > 0.0f && group->used && !group->anchored && b3Body_IsValid(group->body) && group_counts[g] > 0 && !group_is_near[g])
		{
			cleared_far += group_is_small[g] ? 0 : group_counts[g];
			group_is_small[g] = true;
		}
	}
	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		b3Transform place;

		if (piece->group == WRECK_GONE || !group_is_small[piece->group])
		{
			continue;
		}
		place = wreck_model_piece_transform(model, p);
		if (puffs && wrecks->cleanup_puff_count == wrecks->cleanup_puff_capacity)
		{
			int capacity = SDL_max(wrecks->cleanup_puff_capacity * 2, 256);
			float (*grown)[10] = SDL_realloc(wrecks->cleanup_puffs, sizeof(*grown) * (size_t)capacity);

			if (grown != NULL)
			{
				wrecks->cleanup_puffs = grown;
				wrecks->cleanup_puff_capacity = capacity;
			}
		}
		if (puffs && wrecks->cleanup_puff_count < wrecks->cleanup_puff_capacity)
		{
			float *puff = wrecks->cleanup_puffs[wrecks->cleanup_puff_count++];
			float position[3] = { place.p.x, place.p.y, place.p.z };
			float rotation[4] = { place.q.v.x, place.q.v.y, place.q.v.z, place.q.s };
			float extents[3];

			if (piece->shape == WRECK_PIECE_LOG)
			{
				extents[0] = piece->half_length;
				extents[1] = SDL_max(piece->radius_start, piece->radius_end);
				extents[2] = extents[1];
			}
			else
			{
				extents[0] = piece->half_extents.x;
				extents[1] = piece->half_extents.y;
				extents[2] = piece->half_extents.z;
			}
			SDL_memcpy(&puff[0], position, sizeof(position));
			SDL_memcpy(&puff[3], rotation, sizeof(rotation));
			SDL_memcpy(&puff[7], extents, sizeof(extents));
		}
		// (tidied away, not broken: no shards)
		fragments_forget(wrecks->fragments, (int)(building - wrecks->buildings), p);
		wreck_model_drop_piece(model, p);
		cleared++;
	}
	if (cleared == 0)
	{
		return;
	}
	// (what is left awake, all of it, for a moment)
	for (int g = 0; g < WRECK_PIECES_MAX; g++)
	{
		const wreck_group_t *group = &model->groups[g];

		if (group->used && !group->anchored && b3Body_IsValid(group->body))
		{
			b3Body_SetAwake(group->body, true);
		}
	}
	building->settle_until = wrecks->seconds + (double)wrecks->cleanup_settle_seconds;
	// (put to sleep again as soon as that is over)
	building->rested_seconds = building->settle_until - (double)wrecks->rest_seconds;
	// (its looks following it meanwhile: plaster, tiles, its shadow)
	building->looks_steps = 0;
	wrecks->looks_generation++;
	SDL_Log("Wrecks: %s at rest: %d small pieces of wood and %d pieces far from it cleared away, %.1f s to settle", building->name,
		cleared - cleared_far, cleared_far, (double)wrecks->cleanup_settle_seconds);
}

// Its loose pieces put to sleep, however they still shake; again every
// [rest] seconds while it rests (one nudged since, by a walker, sleeps
// again then)
static void put_to_rest(wrecks_t *wrecks, wrecks_building_t *building)
{
	wreck_model_t *model = building->model;
	int slept = 0;

	if (wrecks->seconds - building->rested_seconds < (double)wrecks->rest_seconds)
	{
		return;
	}
	building->rested_seconds = wrecks->seconds;
	for (int g = 0; g < WRECK_PIECES_MAX; g++)
	{
		const wreck_group_t *group = &model->groups[g];

		if (group->used && !group->anchored && b3Body_IsValid(group->body) && b3Body_IsAwake(group->body))
		{
			b3Body_SetAwake(group->body, false);
			slept++;
		}
	}
	if (slept > 0)
	{
		SDL_Log("Wrecks: %s: %d loose groups still awake %.0f s after its last hit, put to sleep", building->name, slept, (double)wrecks->rest_seconds);
	}
}

// A building hit from outside, blown at or put up: awake again for a while
static void wake_building(wrecks_t *wrecks, wrecks_building_t *building)
{
	building->impact_seconds = wrecks->seconds;
	building->rested_seconds = wrecks->seconds;
	building->cleared = false;
	building->settle_until = 0.0;
}

// How much of a building still stands, of its mass as it was put up (1 to
// 0); asked of its pieces only when a link broke or a piece changed since
static float standing_share(wrecks_building_t *building)
{
	const wreck_model_t *model = building->model;

	if (building->placed_mass <= 0.0f)
	{
		return 0.0f;
	}
	if (building->standing < 0.0f || building->standing_links != model->broken_link_count || building->standing_changes != model->piece_changes)
	{
		building->standing = SDL_clamp(wreck_model_standing_mass(model) / building->placed_mass, 0.0f, 1.0f);
		building->standing_links = model->broken_link_count;
		building->standing_changes = model->piece_changes;
	}
	return building->standing;
}

float wrecks_standing_share(wrecks_t *wrecks, int building_index)
{
	if (building_index < 0 || building_index >= WRECKS_MAX || !wrecks->buildings[building_index].used)
	{
		return -1.0f;
	}
	return standing_share(&wrecks->buildings[building_index]);
}

// Whether a place is where the building stood, seen from above
static bool on_footprint(const wrecks_building_t *building, float x, float z, float margin)
{
	return x >= building->footprint_low[0] - margin && x <= building->footprint_high[0] + margin
		&& z >= building->footprint_low[1] - margin && z <= building->footprint_high[1] + margin;
}

// A frozen building's loose pieces let move again ([rest] freeze), and it
// awake for a while
static void thaw_building(wrecks_t *wrecks, wrecks_building_t *building, const char *why)
{
	if (!building->model->frozen)
	{
		return;
	}
	wreck_model_thaw(building->model);
	wake_building(wrecks, building);
	SDL_Log("Wrecks: %s thawed (%s), %.0f%% of it standing", building->name, why, 100.0 * (double)standing_share(building));
}

// Whether a hit is let through to a building's model. One on a frozen
// building's loose piece, from outside, is not, unless it thaws it: where
// the building stood, hard enough ([rest] thaw_push), and with something
// of the building still standing to bring down. A boot on a board, a
// pebble, or a boulder on a plank flung across the yard move nothing
static bool hit_reaches(wrecks_t *wrecks, wrecks_building_t *building, const b3ContactHitEvent *event, bool is_first, bool from_outside)
{
	wreck_model_t *model = building->model;
	b3ShapeId own_shape = is_first ? event->shapeIdA : event->shapeIdB;
	b3ShapeId other_shape = is_first ? event->shapeIdB : event->shapeIdA;
	int piece_index;
	float push;

	if (!model->frozen)
	{
		return true;
	}
	// (a piece of its own come down on it: the heap moves)
	if (!from_outside)
	{
		thaw_building(wrecks, building, "a piece of it fell");
		return true;
	}
	piece_index = wreck_model_shape_piece(model, own_shape);
	// (on what still stands: taken as ever; if that brings a piece down,
	// the heap is thawed then)
	if (piece_index < 0 || model->pieces[piece_index].group == WRECK_GONE || model->groups[model->pieces[piece_index].group].anchored)
	{
		return true;
	}
	push = b3Body_GetMass(b3Shape_GetBody(other_shape)) * event->approachSpeed;
	if (push < wrecks->thaw_push || !on_footprint(building, event->point.x, event->point.z, WRECKS_FOOTPRINT_MARGIN_METERS)
		|| standing_share(building) < SDL_max(WRECKS_STANDING_NONE_SHARE, building->death_below))
	{
		return false;
	}
	thaw_building(wrecks, building, "hit");
	return true;
}

#define WRECKS_WATER_FLOW_MAX 10.0f     // the water's flow felt at most this fast (meters a second; as the physics' bodies feel it)

// The water at a point, for the model (wreck_water_function_t): its surface
// the ground's height and the depth between the four nearest cells (a
// piece drifting from cell to cell does not bob on their steps), the
// nearest cell's flow; none where shallower than [water] minimum_depth
static bool water_at(void *user, b3Vec3 point, float *surface_height, b3Vec3 *flow)
{
	const wrecks_t *wrecks = user;
	const water_t *water = wrecks->water;
	float nearest_depth;
	float flow_x;
	float flow_z;
	float grid_x;
	float grid_z;
	int32_t x0;
	int32_t z0;
	int32_t x1;
	int32_t z1;
	int32_t last;
	float u;
	float v;
	float depth;
	float speed;

	if (water == NULL || water->depth == NULL || wrecks->terrain == NULL
		|| !water_sample(water, point.x, point.z, &nearest_depth, &flow_x, &flow_z) || nearest_depth < wrecks->water_minimum_depth)
	{
		return false;
	}
	grid_x = point.x / water->cell_size_meters;
	grid_z = point.z / water->cell_size_meters;
	x0 = (int32_t)SDL_floorf(grid_x);
	z0 = (int32_t)SDL_floorf(grid_z);
	u = grid_x - (float)x0;
	v = grid_z - (float)z0;
	last = water->size - 1;
	x1 = SDL_clamp(x0 + 1, 0, last);
	z1 = SDL_clamp(z0 + 1, 0, last);
	x0 = SDL_clamp(x0, 0, last);
	z0 = SDL_clamp(z0, 0, last);
	depth = ((1.0f - u) * (1.0f - v) * (float)water->depth[z0 * water->size + x0] + u * (1.0f - v) * (float)water->depth[z0 * water->size + x1]
		+ (1.0f - u) * v * (float)water->depth[z1 * water->size + x0] + u * v * (float)water->depth[z1 * water->size + x1])
		* TERRAIN_METERS_PER_HEIGHT_UNIT;
	if (depth < wrecks->water_minimum_depth)
	{
		return false;
	}
	speed = SDL_sqrtf(flow_x * flow_x + flow_z * flow_z);
	if (speed > WRECKS_WATER_FLOW_MAX)
	{
		flow_x *= WRECKS_WATER_FLOW_MAX / speed;
		flow_z *= WRECKS_WATER_FLOW_MAX / speed;
	}
	*surface_height = terrain_sample_height_meters(wrecks->terrain, point.x, point.z) + depth;
	*flow = (b3Vec3){ flow_x, 0.0f, flow_z };
	return true;
}

// How far a building reaches from its foot, level (its pieces' middles,
// and a meter more for their sizes and what falls off them)
static float building_reach(const wrecks_building_t *building)
{
	const wreck_model_t *model = building->model;
	float farthest = 0.0f;

	for (int p = 0; p < model->piece_count; p++)
	{
		float dx = model->pieces[p].local.p.x + model->origin.x - building->origin[0];
		float dz = model->pieces[p].local.p.z + model->origin.z - building->origin[2];

		farthest = SDL_max(farthest, dx * dx + dz * dz);
	}
	return SDL_sqrtf(farthest) + 1.0f;
}

static void wake_building(wrecks_t *wrecks, wrecks_building_t *building);

#define WRECKS_WATER_WAKE_DRAG_SHARE 0.25f  // a piece the water drags on with this share of what holds it down wakes its building (as the physics' bodies: sliding takes about half its weight)
#define WRECKS_WATER_AFLOAT_SHARE 1.1f      // or one it bears up more than its weight by this many times (it floats off)

// Whether the water would move a piece, as it would one of the physics'
// bodies: its flow dragging on what of it is under water with a share of
// what holds it down (half what it weighs less what the water bears), or
// the water bearing it up (it floats off). Only the water that touches
// it counts, its depth there against how high the piece is
static bool water_moves_piece(const wrecks_t *wrecks, const wreck_model_t *model, int piece_index, bool *touched)
{
	const wreck_piece_t *piece = &model->pieces[piece_index];
	b3Transform place = wreck_model_piece_transform(model, piece_index);
	b3Vec3 half;
	float rows[3][3];
	float half_height = 0.0f;
	float half_level = 0.0f;
	float surface;
	b3Vec3 flow;
	float under;
	float volume;
	float area;
	float speed;
	float weight;
	float buoyancy;
	float drag;

	if (piece->shape == WRECK_PIECE_LOG)
	{
		float radius = SDL_max(piece->radius_start, piece->radius_end);

		half = (b3Vec3){ piece->half_length, radius, radius };
		volume = SDL_PI_F * radius * radius * 2.0f * piece->half_length;
	}
	else
	{
		half = piece->half_extents;
		volume = 8.0f * half.x * half.y * half.z;
	}
	// (how far it reaches up and down, and level, turned as it is)
	{
		b3Vec3 axes[3] = { b3RotateVector(place.q, (b3Vec3){ 1.0f, 0.0f, 0.0f }), b3RotateVector(place.q, (b3Vec3){ 0.0f, 1.0f, 0.0f }),
			b3RotateVector(place.q, (b3Vec3){ 0.0f, 0.0f, 1.0f }) };
		float halves[3] = { half.x, half.y, half.z };

		for (int k = 0; k < 3; k++)
		{
			rows[k][0] = axes[k].x;
			rows[k][1] = axes[k].y;
			rows[k][2] = axes[k].z;
			half_height += SDL_fabsf(rows[k][1]) * halves[k];
			half_level = SDL_max(half_level, halves[k] * SDL_sqrtf(rows[k][0] * rows[k][0] + rows[k][2] * rows[k][2]));
		}
	}
	if (!water_at((void *)wrecks, place.p, &surface, &flow))
	{
		return false;
	}
	under = SDL_clamp((surface - (place.p.y - half_height)) / SDL_max(2.0f * half_height, 1e-3f), 0.0f, 1.0f);
	if (under <= 0.0f)
	{
		return false;
	}
	*touched = true;
	speed = SDL_sqrtf(flow.x * flow.x + flow.z * flow.z);
	weight = piece->mass * 9.81f;
	buoyancy = wrecks->settings.water_density * volume * under * 9.81f;
	area = under * 2.0f * half_height * 2.0f * half_level;
	drag = wrecks->settings.air_drag * wrecks->settings.water_density / SDL_max(wrecks->settings.air_density, 1e-3f) * area * speed * speed;
	return drag > WRECKS_WATER_WAKE_DRAG_SHARE * 0.5f * SDL_max(weight - buoyancy, 0.0f) || buoyancy > WRECKS_WATER_AFLOAT_SHARE * weight;
}

// The water at a building, looked at now and then (only if there is any
// round it at all: a few cells, before its pieces): the model is told of
// the water the first time it touches it, and the building woken when the
// water would move a piece of it as it would a thing of the physics' (it
// is then stepped every step while it touches it, wreck.h); still water,
// or slow, lets it rest
static void look_at_water(wrecks_t *wrecks, wrecks_building_t *building)
{
	const water_t *water = wrecks->water;
	wreck_model_t *model = building->model;
	float cell = water->cell_size_meters;
	bool any = false;
	bool touched = false;
	bool moves = false;
	int32_t first_x;
	int32_t first_z;
	int32_t last_x;
	int32_t last_z;
	int32_t minimum_units;

	if (building->water_reach <= 0.0f)
	{
		building->water_reach = building_reach(building);
	}
	first_x = SDL_clamp((int32_t)SDL_floorf((building->origin[0] - building->water_reach) / cell), 0, water->size - 1);
	first_z = SDL_clamp((int32_t)SDL_floorf((building->origin[2] - building->water_reach) / cell), 0, water->size - 1);
	last_x = SDL_clamp((int32_t)SDL_ceilf((building->origin[0] + building->water_reach) / cell), 0, water->size - 1);
	last_z = SDL_clamp((int32_t)SDL_ceilf((building->origin[2] + building->water_reach) / cell), 0, water->size - 1);
	minimum_units = (int32_t)SDL_ceilf(wrecks->water_minimum_depth / TERRAIN_METERS_PER_HEIGHT_UNIT);
	for (int32_t z = first_z; z <= last_z && !any; z++)
	{
		for (int32_t x = first_x; x <= last_x && !any; x++)
		{
			any = water->depth[z * water->size + x] >= minimum_units;
		}
	}
	if (any)
	{
		for (int p = 0; p < model->piece_count && !moves; p++)
		{
			if (!model->pieces[p].crushed && model->pieces[p].group != WRECK_GONE)
			{
				moves = water_moves_piece(wrecks, model, p, &touched);
			}
		}
	}
	building->wet = touched;
	if (touched && model->water_function == NULL)
	{
		// (and kept from then on: what floats off is still borne up, far
		// from where the building stood)
		wreck_model_set_water(model, water_at, wrecks);
	}
	if (moves)
	{
		thaw_building(wrecks, building, "water");
		wake_building(wrecks, building);
	}
}

// A building's floor ([floor]: stone slabs, placed): one static body of
// their boxes at its foot (no user data: met as the ground is), and an
// object of each, from the atlas' stone
static void make_floor(wrecks_t *wrecks, wrecks_building_t *building, b3WorldId world, objects_t *objects, const terrain_t *terrain,
	const wreck_file_slab_t *slabs, int slab_count)
{
	b3BodyDef body_definition = b3DefaultBodyDef();
	b3ShapeDef shape_definition = b3DefaultShapeDef();
	float map_meters = terrain != NULL ? (float)terrain->size * terrain->cell_size_meters : 0.0f;

	building->floor_body = b3_nullBodyId;
	building->floor_count = 0;
	if (slab_count <= 0)
	{
		return;
	}
	body_definition.type = b3_staticBody;
	body_definition.position = (b3Vec3){ building->origin[0], building->origin[1], building->origin[2] };
	building->floor_body = b3CreateBody(world, &body_definition);
	shape_definition.baseMaterial.friction = 0.8f;
	for (int s = 0; s < slab_count && s < WRECKS_FLOOR_SLABS_MAX; s++)
	{
		const wreck_file_slab_t *slab = &slabs[s];
		b3Transform place;
		b3BoxHull hull = b3MakeBoxHull(slab->half_size[0], slab->half_size[1], slab->half_size[2]);
		char key[OBJECT_MODEL_NAME_LENGTH];
		int type;
		int index;
		int column = building->columns[WRECKS_COLUMN_STONE];

		place.p = (b3Vec3){ slab->position[0] - building->origin[0], slab->position[1] - building->origin[1], slab->position[2] - building->origin[2] };
		place.q = (b3Quat){ { slab->rotation[0], slab->rotation[1], slab->rotation[2] }, slab->rotation[3] };
		b3CreateTransformedHullShape(building->floor_body, &shape_definition, &hull.base, place, b3Vec3_one);
		if (objects == NULL || slab->position[0] < 0.0f || slab->position[2] < 0.0f || slab->position[0] >= map_meters
			|| slab->position[2] >= map_meters)
		{
			continue;
		}
		// (its model: one of its size and stone, made the first time)
		SDL_snprintf(key, sizeof(key), "wreck:slab:%.3f:%.3f:%.3f:c%d", (double)slab->half_size[0], (double)slab->half_size[1],
			(double)slab->half_size[2], column);
		type = cached_type(wrecks, objects, key);
		if (type < 0)
		{
			static wreck_mesh_slab_t mesh;
			object_material_t material = material_of(objects, WRECK_MATERIAL_BRICK);

			wreck_mesh_slab(&mesh, slab->half_size, column);
			type = objects_procedural_type(objects, key, mesh.vertices, mesh.tangents, (uint32_t)mesh.vertex_count, mesh.indices,
				(uint32_t)mesh.index_count, &material);
			cache_type(wrecks, key, type);
		}
		if (type < 0 || !objects_add(objects, terrain, type, slab->position[0], slab->position[2], 0.0f, 1.0f, -1))
		{
			continue;
		}
		index = objects->instance_count - 1;
		objects_set_free(objects, index, true);
		objects->instances[index].navigation_ignores = 1;
		objects->instances[index].x = slab->position[0];
		objects->instances[index].y = slab->position[1];
		objects->instances[index].z = slab->position[2];
		SDL_memcpy(objects->instances[index].rotation, slab->rotation, sizeof(float) * 4);
		objects_touch(objects, index);
		building->floor_objects[building->floor_count++] = objects->instances[index].id;
	}
}

// A building's floor taken away: its slabs' objects and its body
static void free_floor(wrecks_building_t *building, objects_t *objects)
{
	for (int s = 0; s < building->floor_count && objects != NULL; s++)
	{
		int index = objects_find_id(objects, building->floor_objects[s]);

		if (index >= 0)
		{
			objects_kill(objects, index);
		}
	}
	building->floor_count = 0;
	if (b3Body_IsValid(building->floor_body))
	{
		b3DestroyBody(building->floor_body);
	}
	building->floor_body = b3_nullBodyId;
}

static void free_building(wrecks_building_t *building, objects_t *objects)
{
	free_floor(building, objects);
	if (objects != NULL)
	{
		take_objects(building, objects);
	}
	plaster_free(building->plaster);
	roof_tiles_free(building->tiles);
	wreck_skin_free(&building->skin);
	SDL_free(building->cells);
	building->cells = NULL;
	if (building->model != NULL)
	{
		wreck_model_destroy(building->model);
		SDL_free(building->model);
	}
	SDL_zerop(building);
}

// What was left of the buildings that died taken away: their pieces'
// objects, their bodies, their plaster and tiles
static void free_remains(wrecks_t *wrecks, objects_t *objects)
{
	for (int r = 0; r < wrecks->remains_count; r++)
	{
		wrecks_remains_t *remains = &wrecks->remains[r];

		for (int n = 0; n < remains->object_count && objects != NULL; n++)
		{
			int index = objects_find_id(objects, remains->objects[n]);

			if (index >= 0)
			{
				objects_kill(objects, index);
			}
		}
		for (int n = 0; n < remains->body_count; n++)
		{
			if (b3Body_IsValid(remains->bodies[n]))
			{
				b3DestroyBody(remains->bodies[n]);
			}
		}
		if (b3Body_IsValid(remains->floor_body))
		{
			b3DestroyBody(remains->floor_body);
		}
		plaster_free(remains->plaster);
		roof_tiles_free(remains->tiles);
		SDL_free(remains->objects);
		SDL_free(remains->bodies);
	}
	SDL_free(wrecks->remains);
	wrecks->remains = NULL;
	wrecks->remains_count = 0;
	wrecks->remains_capacity = 0;
}

// A building dead: its model destroyed and its place among the live ones
// free. What is left of it as its file says ([death] remains): nothing;
// or its pieces' objects where they lie, with its plaster and tiles as
// they were, and (solid) its bodies, all static. It does not come back
static void bury_building(wrecks_t *wrecks, wrecks_building_t *building, objects_t *objects, const char *why)
{
	wrecks_remains_t *remains = NULL;
	float standing = standing_share(building);
	char name[sizeof(building->name)];
	int kind = building->death_remains;

	SDL_strlcpy(name, building->name, sizeof(name));
	if (kind != WRECK_FILE_REMAINS_GONE)
	{
		if (wrecks->remains_count >= wrecks->remains_capacity)
		{
			int capacity = SDL_max(2 * wrecks->remains_capacity, 16);
			wrecks_remains_t *grown = SDL_realloc(wrecks->remains, sizeof(wrecks_remains_t) * (size_t)capacity);

			if (grown != NULL)
			{
				wrecks->remains = grown;
				wrecks->remains_capacity = capacity;
			}
		}
		if (wrecks->remains_count < wrecks->remains_capacity)
		{
			remains = &wrecks->remains[wrecks->remains_count];
			SDL_zerop(remains);
			remains->objects = SDL_malloc(sizeof(int) * (WRECK_PIECES_MAX + WRECKS_FLOOR_SLABS_MAX));
			remains->bodies = kind == WRECK_FILE_REMAINS_SOLID ? SDL_malloc(sizeof(b3BodyId) * WRECK_PIECES_MAX) : NULL;
			if (remains->objects == NULL || (kind == WRECK_FILE_REMAINS_SOLID && remains->bodies == NULL))
			{
				SDL_free(remains->objects);
				SDL_free(remains->bodies);
				remains = NULL;
			}
		}
	}
	// (with no memory for what is left, nothing is)
	if (remains != NULL)
	{
		int *objects_kept;
		b3BodyId *bodies_kept;

		wrecks->remains_count++;
		SDL_strlcpy(remains->name, name, sizeof(remains->name));
		for (int p = 0; p < WRECK_PIECES_MAX; p++)
		{
			if (building->piece_objects[p] != 0)
			{
				remains->objects[remains->object_count++] = building->piece_objects[p];
				// (not taken with the building)
				building->piece_objects[p] = 0;
			}
		}
		if (remains->bodies != NULL)
		{
			remains->body_count = wreck_model_release_bodies(building->model, remains->bodies, WRECK_PIECES_MAX);
		}
		// (its floor stays as it was, solid: it never broke)
		for (int f = 0; f < building->floor_count; f++)
		{
			remains->objects[remains->object_count++] = (int)building->floor_objects[f];
		}
		building->floor_count = 0;
		remains->floor_body = building->floor_body;
		building->floor_body = b3_nullBodyId;
		remains->plaster = building->plaster;
		remains->tiles = building->tiles;
		building->plaster = NULL;
		building->tiles = NULL;
		objects_kept = SDL_realloc(remains->objects, sizeof(int) * (size_t)SDL_max(remains->object_count, 1));
		remains->objects = objects_kept != NULL ? objects_kept : remains->objects;
		if (remains->bodies != NULL)
		{
			bodies_kept = SDL_realloc(remains->bodies, sizeof(b3BodyId) * (size_t)SDL_max(remains->body_count, 1));
			remains->bodies = bodies_kept != NULL ? bodies_kept : remains->bodies;
		}
	}
	SDL_Log("Wrecks: %s dead (%s), %.0f%% of it standing: %s; %d live buildings left", name, why, 100.0 * (double)standing,
		remains == NULL ? "nothing left of it" : remains->bodies != NULL ? "its pieces left, solid" : "its pieces left, seen only",
		wrecks_count(wrecks) - 1);
	free_building(building, objects);
	wrecks->looks_generation++;
}

int wrecks_place_at(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const char *name, const float foot[3],
	float yaw_radians, float scale)
{
	wrecks_building_t *building = NULL;
	int number = -1;
	float origin[3] = { foot[0], foot[1], foot[2] };
	float turn[4] = { 0.0f, SDL_sinf(0.5f * yaw_radians), 0.0f, SDL_cosf(0.5f * yaw_radians) };
	int unread_lines = 0;
	char relative_path[160];
	char *text;
	bool read;
	// (what putting it up took, part by part: told below)
	uint64_t ticks[7];
	double milliseconds[6];

	ticks[0] = SDL_GetPerformanceCounter();
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		if (!wrecks->buildings[b].used)
		{
			building = &wrecks->buildings[b];
			number = b;
			break;
		}
	}
	// No room: the building frozen longest dies to make some (not a plant:
	// those are not frozen)
	if (building == NULL)
	{
		for (int b = 0; b < WRECKS_MAX; b++)
		{
			const wrecks_building_t *other = &wrecks->buildings[b];

			if (other->model->frozen && other->model->freeze_next >= WRECK_PIECES_MAX
				&& (number < 0 || other->frozen_seconds < wrecks->buildings[number].frozen_seconds))
			{
				number = b;
			}
		}
		if (number >= 0)
		{
			building = &wrecks->buildings[number];
			bury_building(wrecks, building, objects, "to make room");
		}
	}
	if (building == NULL)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Wrecks: %d buildings already, none of them frozen, no room for %s", WRECKS_MAX, name);
		return -1;
	}
	SDL_zerop(building);
	building->model = SDL_calloc(1, sizeof(wreck_model_t));
	if (building->model == NULL)
	{
		return -1;
	}
	building->scale = scale;
	SDL_memcpy(building->origin, foot, sizeof(building->origin));
	building->yaw_radians = yaw_radians;
	SDL_strlcpy(building->name, name, sizeof(building->name));
	wreck_model_create(building->model, world, &wrecks->settings);
	// (its bodies made at its foot, not at the world's origin kilometres off,
	// where single precision shakes the rubble and it never sleeps)
	wreck_model_set_origin(building->model, (b3Vec3){ foot[0], foot[1], foot[2] });
	SDL_snprintf(relative_path, sizeof(relative_path), "wrecks/%s.wreck", name);
	text = file_io_load_data_file(relative_path, NULL);
	read = text != NULL && wreck_file_read_text(text, building->model, origin, turn, scale, &unread_lines);
	// (its own columns of the atlas, if its file gives any: else the game's)
	SDL_memcpy(building->columns, wrecks->columns, sizeof(building->columns));
	building->plaster_color = 0;
	if (read)
	{
		looking_t looking = { wrecks, building };

		wreck_file_read_looks_text(text, building_look_key, &looking);
	}
	if (!read || building->model->piece_count == 0)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Wrecks: no data/%s, or nothing in it", relative_path);
		SDL_free(text);
		free_building(building, NULL);
		return -1;
	}
	// (a plant's: what it falls on as soft as [plants] says, the ground and
	// its own fallen wood, as WreckingBall's trees)
	{
		wreck_file_leaf_t leaf;

		if (wreck_file_read_leaves_text(text, origin, turn, scale, &leaf, 1) > 0)
		{
			if (wrecks->plant_landing_softness >= 0.0f)
			{
				building->model->settings.landing_softness = SDL_min(wrecks->plant_landing_softness, 1.0f);
			}
			if (wrecks->plant_self_softness >= 0.0f)
			{
				building->model->settings.self_softness = SDL_min(wrecks->plant_self_softness, 1.0f);
			}
		}
	}
	// (how it dies: as its file says, else as wreck.ini does)
	{
		wreck_file_death_t death;

		wreck_file_read_death_text(text, &death);
		building->death_remains = death.has_remains ? death.remains : wrecks->death_remains;
		building->death_below = death.has_below ? death.below : wrecks->death_below;
	}
	wreck_model_finish(building->model);
	ticks[1] = SDL_GetPerformanceCounter();
	wrecks->physics = world;
	wrecks->terrain = terrain;
	// What it wears: its plaster and roof tiles, given to the pieces as they
	// were put up
	{
		wreck_file_plaster_t *panels = SDL_malloc(sizeof(wreck_file_plaster_t) * PLASTER_PANELS_MAX);
		int panel_count = panels != NULL ? wreck_file_read_plaster_text(text, origin, turn, scale, panels, PLASTER_PANELS_MAX) : 0;

		if (panel_count > 0)
		{
			building->plaster = plaster_create(&wrecks->plaster, building->model, panels, panel_count);
			plaster_set_pictures(building->plaster, plaster_color_pictures(building->plaster_color));
		}
		ticks[2] = SDL_GetPerformanceCounter();
		panel_count = panels != NULL ? wreck_file_read_tiles_text(text, origin, turn, scale, panels, ROOF_TILES_PANELS_MAX) : 0;
		if (panel_count > 0)
		{
			building->tiles = roof_tiles_create(&wrecks->tiles, world, building->model, panels, panel_count);
		}
		SDL_free(panels);
		ticks[3] = SDL_GetPerformanceCounter();
	}
	// Its doors' and windows' cells of the details atlas
	{
		wreck_file_detail_t *details = SDL_malloc(sizeof(wreck_file_detail_t) * WRECK_PIECES_MAX);
		int detail_count = details != NULL ? wreck_file_read_details_text(text, details, WRECK_PIECES_MAX) : 0;

		building->cells = detail_count > 0 ? SDL_calloc(WRECK_PIECES_MAX, sizeof(float[4])) : NULL;
		for (int d = 0; d < detail_count && building->cells != NULL; d++)
		{
			if (details[d].piece >= 0 && details[d].piece < WRECK_PIECES_MAX)
			{
				SDL_memcpy(building->cells[details[d].piece], details[d].cell, sizeof(float[4]));
				building->piece_lamp[details[d].piece] = details[d].lamp;
			}
		}
		// (where its lamps hang, the world's: its rooms' light by day)
		building->lamp_place_count = 0;
		for (int d = 0; d < detail_count && building->lamp_place_count < OBJECT_TYPE_LAMPS_MAX; d++)
		{
			if (details[d].lamp)
			{
				b3Vec3 turned = b3RotateVector((b3Quat){ { turn[0], turn[1], turn[2] }, turn[3] },
					(b3Vec3){ details[d].position[0] * scale, details[d].position[1] * scale, details[d].position[2] * scale });
				float *place = building->lamp_places[building->lamp_place_count++];

				place[0] = origin[0] + turned.x;
				place[1] = origin[1] + turned.y;
				place[2] = origin[2] + turned.z;
			}
		}
		SDL_free(details);
		wreck_mesh_center(building->model->pieces, building->model->piece_count, building->detail_center);
	}
	// Its floor: stone slabs, a static body of them
	{
		wreck_file_slab_t slabs[WRECKS_FLOOR_SLABS_MAX];
		int slab_count = wreck_file_read_floor_text(text, origin, turn, scale, slabs, WRECKS_FLOOR_SLABS_MAX);

		make_floor(wrecks, building, world, objects, terrain, slabs, slab_count);
	}
	SDL_free(text);
	// Its own mesh, if it has one beside it: drawn instead of its pieces
	{
		size_t size = 0;
		void *mesh;

		SDL_snprintf(relative_path, sizeof(relative_path), "wrecks/%s.wmesh", name);
		mesh = file_io_data_file_exists(relative_path) ? file_io_load_data_file(relative_path, &size) : NULL;
		if (mesh != NULL && !wreck_skin_read(&building->skin, mesh, size, building->model, origin, turn, scale))
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Wrecks: data/%s could not be read: its pieces are drawn", relative_path);
		}
		SDL_free(mesh);
	}
	building->used = true;
	building->placed_piece_count = building->model->piece_count;
	building->placed_mass = 0.0f;
	building->standing = -1.0f;
	for (int p = 0; p < building->model->piece_count; p++)
	{
		building->placed_mass += building->model->pieces[p].mass;
	}
	for (int p = 0; p < building->model->piece_count; p++)
	{
		b3Transform place = wreck_model_piece_transform(building->model, p);

		building->footprint_low[0] = p == 0 ? place.p.x : SDL_min(building->footprint_low[0], place.p.x);
		building->footprint_low[1] = p == 0 ? place.p.z : SDL_min(building->footprint_low[1], place.p.z);
		building->footprint_high[0] = p == 0 ? place.p.x : SDL_max(building->footprint_high[0], place.p.x);
		building->footprint_high[1] = p == 0 ? place.p.z : SDL_max(building->footprint_high[1], place.p.z);
	}
	building->plant_type = -1;
	for (int t = 0; objects != NULL && t < objects->types.type_count && building->plant_type < 0; t++)
	{
		if (SDL_strcmp(objects->types.types[t].wreck, name) == 0 && objects->types.types[t].model >= 0)
		{
			building->plant_type = t;
		}
	}
	building->placed_plaster = plaster_left(building->plaster);
	building->placed_tiles = roof_tiles_on_roof(building->tiles);
	wake_building(wrecks, building);
	for (int p = 0; p < building->placed_piece_count; p++)
	{
		building->piece_whole[p] = piece_half_length(&building->model->pieces[p]);
	}
	ticks[4] = SDL_GetPerformanceCounter();
	// (its boards' and beams' cut lengths, those not made yet; a plant's
	// pieces are its skin's)
	if (objects != NULL && building->skin.vertex_count == 0)
	{
		make_cut_lengths(wrecks, objects, building);
	}
	ticks[5] = SDL_GetPerformanceCounter();
	SDL_Log("Wrecks: %s placed at (%.1f, %.1f, %.1f), scale %.2f: %d pieces, %d links, %d plaster bits, %d roof tiles, %d vertices of its own%s", name,
		(double)origin[0], (double)origin[1], (double)origin[2], (double)scale, building->model->piece_count, building->model->link_count,
		plaster_left(building->plaster), roof_tiles_on_roof(building->tiles), building->skin.vertex_count,
		unread_lines > 0 ? " (some lines could not be read)" : "");
	wrecks->looks_generation++;
	wrecks_update_objects(wrecks, objects, terrain);
	ticks[6] = SDL_GetPerformanceCounter();
	for (int k = 0; k < 6; k++)
	{
		milliseconds[k] = 1000.0 * (double)(ticks[k + 1] - ticks[k]) / (double)SDL_GetPerformanceFrequency();
	}
	SDL_Log("Wrecks: %s put up in %.1f ms: its file and model %.1f, plaster %.1f, tiles %.1f, details and its own mesh %.1f, cut lengths %.1f, "
		"its pieces' objects %.1f", name, 1000.0 * (double)(ticks[6] - ticks[0]) / (double)SDL_GetPerformanceFrequency(), milliseconds[0],
		milliseconds[1], milliseconds[2], milliseconds[3], milliseconds[4], milliseconds[5]);
	return number;
}

void wrecks_place(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const char *name, float x, float z,
	float yaw_radians)
{
	const float foot[3] = { x, terrain_sample_height_meters(terrain, x, z), z };

	wrecks_place_at(wrecks, world, objects, terrain, name, foot, yaw_radians, 1.0f);
}

void wrecks_clear(wrecks_t *wrecks, objects_t *objects)
{
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		if (wrecks->buildings[b].used)
		{
			free_building(&wrecks->buildings[b], objects);
		}
	}
	free_remains(wrecks, objects);
	if (wrecks->fragments != NULL)
	{
		fragments_clear(wrecks->fragments);
	}
	wrecks->blast_count = 0;
	wrecks->cleanup_puff_count = 0;
	SDL_zeroa(wrecks->fellings);
	wrecks->looks_generation++;
}

int wrecks_indoor_lights(const wrecks_t *wrecks, float (*places)[3], int capacity)
{
	int count = 0;

	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wrecks_building_t *building = &wrecks->buildings[b];

		for (int l = 0; building->used && l < building->lamp_place_count && count < capacity; l++)
		{
			SDL_memcpy(places[count++], building->lamp_places[l], sizeof(float[3]));
		}
	}
	return count;
}

void wrecks_shutdown(wrecks_t *wrecks, objects_t *objects)
{
	wrecks_clear(wrecks, objects);
	SDL_free(wrecks->fragments);
	wrecks->fragments = NULL;
	SDL_free(wrecks->cleanup_puffs);
	wrecks->cleanup_puffs = NULL;
	wrecks->cleanup_puff_capacity = 0;
}

int wrecks_count(const wrecks_t *wrecks)
{
	int count = 0;

	for (int b = 0; b < WRECKS_MAX; b++)
	{
		count += wrecks->buildings[b].used ? 1 : 0;
	}
	return count;
}

void wrecks_before_step(wrecks_t *wrecks)
{
	// (the plaster, the tiles, the shards: what moves in this step is
	// drawn from where it is now, fragments.h)
	fragments_next_step();
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		if (wrecks->buildings[b].used)
		{
			wreck_model_before_step(wrecks->buildings[b].model);
		}
	}
}

void wrecks_take_hits(wrecks_t *wrecks, b3WorldId world)
{
	b3ContactEvents events;

	if (wrecks_count(wrecks) == 0)
	{
		return;
	}
	events = b3World_GetContactEvents(world);
	for (int e = 0; e < events.hitCount; e++)
	{
		const b3ContactHitEvent *event = &events.hitEvents[e];
		wreck_model_t *models[2] = { wreck_shape_model(event->shapeIdA), wreck_shape_model(event->shapeIdB) };

		for (int side = 0; side < 2; side++)
		{
			wrecks_building_t *building = NULL;

			if (models[side] == NULL || (side == 1 && models[1] == models[0]))
			{
				continue;
			}
			for (int b = 0; b < WRECKS_MAX && building == NULL; b++)
			{
				if (wrecks->buildings[b].used && wrecks->buildings[b].model == models[side])
				{
					building = &wrecks->buildings[b];
				}
			}
			// (a frozen building's heap takes only what thaws it)
			if (building != NULL && !hit_reaches(wrecks, building, event, side == 0, models[0] != models[1]))
			{
				continue;
			}
			wreck_model_take_hit(models[side], event, wrecks->frame_index);
			// (a hard knock: its nailed shingles near it shaken loose)
			if (building != NULL && building->tiles != NULL)
			{
				const float point[3] = { event->point.x, event->point.y, event->point.z };

				roof_tiles_shock(building->tiles, &wrecks->tiles, point, event->approachSpeed);
			}
			// (hit from outside, the ground too: awake for a while again;
			// its own pieces knocking each other are not a new hit)
			if (building != NULL && models[0] != models[1])
			{
				wake_building(wrecks, building);
			}
		}
	}
}

// What the buildings wear and shed, after a step: the blasts since the last
// one shaking plaster and tiles off, the pieces shattered to fragments,
// plaster and tiles following what holds them (only where something
// moves, or is thrown, or the building still settles: thousands of bits
// on a building left alone cost nothing), the fragments falling and lying
static void update_looks(wrecks_t *wrecks, float step_seconds)
{
	fragments_host_t host;
	const float (*blasts)[4] = (const float (*)[4])wrecks->blasts;

	if (wrecks->fragments == NULL)
	{
		return;
	}
	make_host(wrecks, &host);
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		wrecks_building_t *building = &wrecks->buildings[b];
		bool lively;
		bool busy;

		if (!building->used)
		{
			fragments_watch(wrecks->fragments, b, NULL, blasts, 0, NULL, 0, &host);
			continue;
		}
		plaster_blasts(building->plaster, &wrecks->plaster, blasts, wrecks->blast_count, wrecks->fragments);
		roof_tiles_blasts(building->tiles, &wrecks->tiles, blasts, wrecks->blast_count, wrecks->fragments);
		// (where every piece is, for the shards of one that goes: not asked
		// again of a building where nothing has moved or changed since it
		// was last asked, which is every fallen house at rest)
		busy = wreck_model_is_busy(building->model);
		if (busy || wrecks->blast_count > 0 || !building->watched_still)
		{
			// (a lamp broken: gone, no shards, its glass hidden within its glow)
			for (int p = 0; p < building->placed_piece_count; p++)
			{
				if (building->piece_lamp[p])
				{
					fragments_forget(wrecks->fragments, b, p);
				}
			}
			fragments_watch(wrecks->fragments, b, building->model, blasts, wrecks->blast_count, (const float (*)[4])building->cells,
				building->placed_piece_count, &host);
		}
		building->watched_still = !busy && wrecks->blast_count == 0;
		// (only while something moves, is thrown or blows up, or the
		// building still settles; loose tiles asleep on a roof need nothing)
		lively = (busy && !resting(wrecks, building)) || building->looks_steps < WRECKS_SETTLE_STEPS
			|| wrecks->projectile_count > 0 || wrecks->blast_count > 0 || roof_tiles_moving(building->tiles, &host);
		building->looks_steps++;
		if (lively && (building->plaster != NULL || building->tiles != NULL))
		{
			plaster_update(building->plaster, &wrecks->plaster, building->model, wrecks->projectiles, wrecks->projectile_count, wrecks->fragments,
				&host);
			roof_tiles_update(building->tiles, &wrecks->tiles, building->model, wrecks->projectiles, wrecks->projectile_count, wrecks->fragments,
				&host, step_seconds);
			wrecks->looks_generation++;
		}
	}
	wrecks->blast_count = 0;
	if (fragments_update(wrecks->fragments, &host, step_seconds))
	{
		wrecks->looks_generation++;
	}
}

// Whether any loose group of a model is awake
static bool any_loose_awake(const wreck_model_t *model)
{
	// (nothing awake in the whole world: none of this model either)
	if (b3World_GetAwakeBodyCount(model->world) == 0)
	{
		return false;
	}
	for (int g = 0; g < WRECK_PIECES_MAX; g++)
	{
		const wreck_group_t *group = &model->groups[g];

		if (group->used && !group->anchored && b3Body_IsValid(group->body) && b3Body_IsAwake(group->body))
		{
			return true;
		}
	}
	return false;
}

// Loose pieces fallen through the ground (or off the map's edge) out of
// the model: one falling for ever kept the whole rubble awake (Box3D splits
// an island, and puts it to sleep, only when all of it is still)
static void drop_fallen(wrecks_t *wrecks)
{
	if (wrecks->terrain == NULL)
	{
		return;
	}
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		wreck_model_t *model = wrecks->buildings[b].model;
		int dropped = 0;

		if (!wrecks->buildings[b].used)
		{
			continue;
		}
		// (only what is loose and awake can fall: a building all asleep, as
		// most of a fallen village is, is not gone over piece by piece)
		if (!any_loose_awake(model))
		{
			continue;
		}
		for (int p = 0; p < model->piece_count; p++)
		{
			int g = model->pieces[p].group;
			const wreck_group_t *group;
			b3Vec3 place;

			if (g == WRECK_GONE)
			{
				continue;
			}
			group = &model->groups[g];
			if (group->anchored || !b3Body_IsValid(group->body) || !b3Body_IsAwake(group->body))
			{
				continue;
			}
			// (where the piece is: a group's body has its origin where the
			// building's frame had it, not at the pieces)
			place = wreck_model_piece_transform(model, p).p;
			if (place.y > terrain_sample_height_meters(wrecks->terrain, place.x, place.z) - WRECKS_FALLEN_METERS)
			{
				continue;
			}
			// (what the physics has for the ground there: missing, or where)
			if (dropped < 3 && b3World_IsValid(wrecks->physics))
			{
				float ground = terrain_sample_height_meters(wrecks->terrain, place.x, place.z);
				b3RayResult result = b3World_CastRayClosest(wrecks->physics, (b3Vec3){ place.x, ground + 5.0f, place.z }, (b3Vec3){ 0.0f, -20.0f, 0.0f },
					b3DefaultQueryFilter());

				SDL_Log("Wrecks: a piece fell through at (%.2f, %.2f): the ground at %.2f, the physics' ground %s %.2f", (double)place.x, (double)place.z,
					(double)ground, result.hit ? "at" : "not found down to", result.hit ? (double)result.point.y : (double)(ground - 15.0f));
			}
			for (int q = p; q < model->piece_count; q++)
			{
				if (model->pieces[q].group == g)
				{
					// (under the ground: no shards nobody would see)
					fragments_forget(wrecks->fragments, b, q);
					wreck_model_drop_piece(model, q);
					dropped++;
				}
			}
		}
		if (dropped > 0)
		{
			SDL_Log("Wrecks: %s: %d pieces fell through the ground, taken out", wrecks->buildings[b].name, dropped);
		}
	}
}

// The loose groups that barely move, jittering where they lie (contacts
// that never quite settle), let sleep sooner: Box3D puts a heap to sleep
// only when all of it is still, so one such board keeps hundreds awake
static void let_settle(wrecks_t *wrecks, wrecks_building_t *building, float step_seconds)
{
	wreck_model_t *model = building->model;

	if (wrecks->settle_seconds <= 0.0f)
	{
		return;
	}
	for (int g = 0; g < WRECK_PIECES_MAX; g++)
	{
		const wreck_group_t *group = &model->groups[g];
		float speed;
		float spin;

		if (!group->used || group->anchored || !b3Body_IsValid(group->body))
		{
			continue;
		}
		// (a group made anew under this number: a body of its own)
		if (!B3_ID_EQUALS(group->body, building->group_still_body[g]))
		{
			building->group_still_body[g] = group->body;
			building->group_still_seconds[g] = 0.0f;
			building->group_sleep_threshold[g] = 0.0f;
		}
		if (!b3Body_IsAwake(group->body))
		{
			continue;
		}
		speed = b3Length(b3Body_GetLinearVelocity(group->body));
		spin = b3Length(b3Body_GetAngularVelocity(group->body));
		if (speed < wrecks->settle_speed && spin < wrecks->settle_spin)
		{
			building->group_still_seconds[g] += step_seconds;
			if (building->group_still_seconds[g] >= wrecks->settle_seconds && building->group_sleep_threshold[g] <= 0.0f)
			{
				building->group_sleep_threshold[g] = b3Body_GetSleepThreshold(group->body);
				b3Body_SetSleepThreshold(group->body, wrecks->settle_threshold);
			}
			continue;
		}
		building->group_still_seconds[g] = 0.0f;
		// (moving again for real: its own threshold back, so that it does
		// not fall asleep halfway down)
		if (building->group_sleep_threshold[g] > 0.0f && (speed > 2.0f * wrecks->settle_speed || spin > 2.0f * wrecks->settle_spin))
		{
			b3Body_SetSleepThreshold(group->body, building->group_sleep_threshold[g]);
			building->group_sleep_threshold[g] = 0.0f;
		}
	}
}

// The trees cut, once what stood on the cut came loose: set turning about
// the cut, the top away (WreckingBall's)
static void fell_trees(wrecks_t *wrecks)
{
	for (int f = 0; f < WRECKS_FELLINGS_MAX; f++)
	{
		const wreck_model_t *model;
		bool tipped = false;
		float *cut = wrecks->fellings[f].cut;
		float *away = wrecks->fellings[f].away;

		if (wrecks->fellings[f].steps_left <= 0)
		{
			continue;
		}
		wrecks->fellings[f].steps_left--;
		if (!wrecks->buildings[wrecks->fellings[f].building].used)
		{
			wrecks->fellings[f].steps_left = 0;
			continue;
		}
		model = wrecks->buildings[wrecks->fellings[f].building].model;
		for (int g = 0; g < WRECK_PIECES_MAX; g++)
		{
			const wreck_group_t *group = &model->groups[g];
			b3Vec3 center;
			b3Vec3 spin;

			if (!group->used || group->anchored || !b3Body_IsValid(group->body))
			{
				continue;
			}
			center = b3ToVec3(b3Body_GetWorldCenter(group->body));
			if (center.y < cut[1] + 1.0f)
			{
				continue;
			}
			spin = b3MulSV(WRECKS_FELLING_SPIN, b3Cross((b3Vec3){ 0.0f, 1.0f, 0.0f }, (b3Vec3){ away[0], away[1], away[2] }));
			b3Body_SetAngularVelocity(group->body, b3Add(b3Body_GetAngularVelocity(group->body), spin));
			b3Body_SetLinearVelocity(group->body, b3Add(b3Body_GetLinearVelocity(group->body),
				b3Cross(spin, b3Sub(center, (b3Vec3){ cut[0], cut[1], cut[2] }))));
			tipped = true;
		}
		if (tipped)
		{
			wrecks->fellings[f].steps_left = 0;
		}
	}
}

// A landed branch's logs: rolling resisted, friction no less than [plants] says
static void grip_branch(const wrecks_t *wrecks, b3BodyId body)
{
	b3ShapeId shapes[64];
	int shape_count = b3Body_GetShapes(body, shapes, (int)SDL_arraysize(shapes));

	for (int i = 0; i < shape_count; i++)
	{
		b3SurfaceMaterial material = b3Shape_GetSurfaceMaterial(shapes[i]);

		material.rollingResistance = SDL_max(material.rollingResistance, wrecks->plant_landed_rolling);
		material.friction = SDL_max(material.friction, wrecks->plant_landed_friction);
		b3Shape_SetSurfaceMaterial(shapes[i], material);
	}
}

// A tree's branch just broken off turns slowed at once ([plants]
// airborne_damping), not spinning through the air as if in a vacuum;
// a tree's branches fallen to the ground: once one touches it (a static
// body not the tree's own: the ground, a floor, a frozen heap, a standing
// object) its turning and sliding slowed hard ([plants] landed_damping),
// its logs made to resist rolling and to grip ([plants] landed_rolling,
// landed_friction), so it lies down where it fell rather than roll on its
// round collision, its foliage through the ground; a branch only, a small
// share of its tree's wood ([plants] landed_share): a felled trunk falls on
// as it fell. Here on the step's thread, with the world's bodies
static void land_branches(wrecks_t *wrecks)
{
	b3ContactData contacts[16];

	if (wrecks->plant_landed_damping <= 0.0f)
	{
		return;
	}
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		wrecks_building_t *building = &wrecks->buildings[b];
		wreck_model_t *model = building->model;
		float tree_mass = 0.0f;

		if (!building->used || building->skin.vertex_count == 0 || model->frozen)
		{
			continue;
		}
		for (int p = 0; p < model->piece_count; p++)
		{
			tree_mass += model->pieces[p].mass;
		}
		for (int g = 0; g < WRECK_PIECES_MAX; g++)
		{
			const wreck_group_t *group = &model->groups[g];
			int contact_count;

			if (!group->used || group->anchored || !b3Body_IsValid(group->body) || b3Body_GetType(group->body) != b3_dynamicBody
				|| b3Body_GetAngularDamping(group->body) >= wrecks->plant_landed_damping || b3Body_GetMass(group->body) > wrecks->plant_landed_share * tree_mass)
			{
				continue;
			}
			// (still in the air: its turning slowed as the air would its
			// foliage, short of what the ground does)
			if (b3Body_GetAngularDamping(group->body) < SDL_min(wrecks->plant_airborne_damping, 0.5f * wrecks->plant_landed_damping))
			{
				b3Body_SetAngularDamping(group->body, SDL_min(wrecks->plant_airborne_damping, 0.5f * wrecks->plant_landed_damping));
			}
			contact_count = b3Body_GetContactData(group->body, contacts, (int)SDL_arraysize(contacts));
			for (int c = 0; c < contact_count; c++)
			{
				b3BodyId body_a = b3Shape_GetBody(contacts[c].shapeIdA);
				b3BodyId other = B3_ID_EQUALS(body_a, group->body) ? b3Shape_GetBody(contacts[c].shapeIdB) : body_a;
				bool touching = false;

				for (int m = 0; m < contacts[c].manifoldCount && !touching; m++)
				{
					touching = contacts[c].manifolds[m].pointCount > 0;
				}
				if (touching && b3Body_GetType(other) == b3_staticBody && b3Body_GetUserData(other) != (void *)model)
				{
					b3Body_SetAngularDamping(group->body, wrecks->plant_landed_damping);
					b3Body_SetLinearDamping(group->body, 0.1f * wrecks->plant_landed_damping);
					grip_branch(wrecks, group->body);
					break;
				}
			}
		}
	}
}

void wrecks_after_step(wrecks_t *wrecks, float step_seconds)
{
	// (the debug overlay's boxes gathered again each step: the pieces'
	// states and places change without the looks being told)
	if (wrecks->overlay)
	{
		wrecks->looks_generation++;
	}
	drop_fallen(wrecks);
	fell_trees(wrecks);
	land_branches(wrecks);
	wrecks->seconds += (double)step_seconds;
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		// (the water round it, now and then: each building on its own step)
		if (wrecks->buildings[b].used && wrecks->water != NULL && wrecks->water->depth != NULL && wrecks->terrain != NULL
			&& (wrecks->frame_index + b) % wrecks->water_look_steps == 0)
		{
			look_at_water(wrecks, &wrecks->buildings[b]);
		}
		// (a frozen one thawed as soon as a piece of it comes down, burns
		// or changes: its heap would not move under what falls on it)
		if (wrecks->buildings[b].used && wrecks->buildings[b].model->frozen)
		{
			wrecks_building_t *building = &wrecks->buildings[b];

			if (building->model->any_fire)
			{
				thaw_building(wrecks, building, "fire");
			}
			// (while it is still being frozen its heap is awake again for a
			// moment: making a sleeping body static wakes those asleep with it)
			else if (building->frozen_changes != building->model->piece_changes || building->frozen_links != building->model->broken_link_count
				|| (building->model->freeze_next >= WRECK_PIECES_MAX && any_loose_awake(building->model)))
			{
				thaw_building(wrecks, building, "a piece of it came loose");
			}
		}
		if (wrecks->buildings[b].used && resting(wrecks, &wrecks->buildings[b]))
		{
			wrecks_building_t *building = &wrecks->buildings[b];

			if (!building->cleared)
			{
				clear_small(wrecks, building);
			}
			if (wrecks->seconds >= building->settle_until)
			{
				// (put up for an object and nothing of it touched since: the
				// object again, at the next wrecks_update_objects)
				if (building->replaced_object && !building->wet && !building->model->any_fire && building->model->piece_changes == 0
					&& building->model->broken_link_count == 0 && building->model->cut_count == 0
					&& plaster_left(building->plaster) == building->placed_plaster && roof_tiles_on_roof(building->tiles) == building->placed_tiles)
				{
					building->reverting = true;
					continue;
				}
				put_to_rest(wrecks, building);
				// (and frozen where it lies, a few bodies a step; not in
				// water, which may go from under what floats without
				// moving it; not a plant, felled outside where it stood)
				if (wrecks->rest_freeze > 0.0f && !building->wet && building->skin.vertex_count == 0 && !building->model->any_fire
					&& (!building->model->frozen || building->model->freeze_next < WRECK_PIECES_MAX))
				{
					building->frozen_changes = building->model->piece_changes;
					building->frozen_links = building->model->broken_link_count;
					// (told once, at the step its last body is made static)
					if (wreck_model_freeze(building->model, WRECKS_FREEZE_BODIES_A_STEP))
					{
						building->frozen_seconds = wrecks->seconds;
						// (too little of it standing: dead, at the next
						// wrecks_update_objects, which has the objects)
						building->dying = building->death_below > 0.0f && standing_share(building) < building->death_below;
						SDL_Log("Wrecks: %s at rest: frozen, %.0f%% of it standing", building->name, 100.0 * (double)standing_share(building));
					}
				}
			}
			continue;
		}
		if (wrecks->buildings[b].used)
		{
			let_settle(wrecks, &wrecks->buildings[b], step_seconds);
		}
		// (in the water, stepped even when not busy: the model does not know
		// the water is there, wreck.h)
		if (wrecks->buildings[b].used && (wreck_model_is_busy(wrecks->buildings[b].model) || wrecks->buildings[b].wet))
		{
			uint64_t start = SDL_GetPerformanceCounter();
			double milliseconds;

			wreck_model_after_step(wrecks->buildings[b].model, wrecks->frame_index, step_seconds);
			milliseconds = 1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency();
			// (the slow steps, to see what a collapse costs)
			if (milliseconds >= 4.0)
			{
				// TEMPORARY (measuring a collapse's step; to be taken out)
				extern double wreck_debug_milliseconds[9];
				extern double wreck_debug_regroup[10];
				const double *part = wreck_debug_milliseconds;
				const double *regroup = wreck_debug_regroup;

				SDL_Log("Wrecks: %s's step: %.1f ms (support pass %d rounds) | bend+shock %.2f, cuts+groups %.2f, fire+water watch %.2f,"
					" support rounds %.2f, support rest %.2f, give way %.2f, cuts+groups again %.2f, crushed %.2f, fluids %.2f",
					wrecks->buildings[b].name, milliseconds, wrecks->buildings[b].model->support_iterations, part[0], part[1], part[2], part[8],
					part[3], part[4], part[5], part[6], part[7]);
				SDL_Log("Wrecks:   its regrouping (cuts and groups, both times): cutting %.2f, %d regroupings: finding parts %.2f, %d shapes off kept bodies %.2f,"
					" shapes onto them %.2f, %d bodies destroyed %.2f, new bodies of %d shapes %.2f",
					regroup[0], (int)regroup[6], regroup[1], (int)regroup[7], regroup[2], regroup[3], (int)regroup[8], regroup[4], (int)regroup[9], regroup[5]);
			}
		}
	}
	wrecks->frame_index++;
	update_looks(wrecks, step_seconds);
}

// A place that is a number (a piece thrown by a solve gone wrong would
// put an object nowhere: the objects' grid does not take that)
static bool finite_pose(const b3Transform *transform)
{
	const float numbers[7] = { transform->p.x, transform->p.y, transform->p.z, transform->q.v.x, transform->q.v.y, transform->q.v.z, transform->q.s };

	for (int k = 0; k < 7; k++)
	{
		if (SDL_isnan(numbers[k]) || SDL_isinf(numbers[k]))
		{
			return false;
		}
	}
	return true;
}

// The types standing for a breakable building (object_type_t.wreck) told
// where its lamps are (its file's pieces marked ", lamp") and the light
// they give: the lights light them while it stands whole, its wreck's
// pieces once it is one. Done again when the types change.
static void lamp_types(wrecks_t *wrecks, objects_t *objects)
{
	wreck_file_detail_t *details = SDL_malloc(sizeof(wreck_file_detail_t) * WRECK_PIECES_MAX);

	wrecks->lamped_type_count = objects->types.type_count;
	for (int t = 0; t < objects->types.type_count && details != NULL; t++)
	{
		object_type_t *type = &objects->types.types[t];
		char relative_path[OBJECT_TYPE_PATH_LENGTH];
		char *text;
		int detail_count;

		type->lamp_count = 0;
		if (type->wreck[0] == '\0')
		{
			continue;
		}
		SDL_snprintf(relative_path, sizeof(relative_path), "wrecks/%s.wreck", type->wreck);
		text = file_io_load_data_file(relative_path, NULL);
		detail_count = text != NULL ? wreck_file_read_details_text(text, details, WRECK_PIECES_MAX) : 0;
		for (int d = 0; d < detail_count && type->lamp_count < OBJECT_TYPE_LAMPS_MAX; d++)
		{
			if (details[d].lamp)
			{
				SDL_memcpy(type->lamps[type->lamp_count++], details[d].position, sizeof(float[3]));
			}
		}
		type->lamp_light = wrecks->lamp_light;
		SDL_free(text);
	}
	SDL_free(details);
}

void wrecks_update_objects(wrecks_t *wrecks, objects_t *objects, const terrain_t *terrain)
{
	float map_meters = (float)terrain->size * terrain->cell_size_meters;

	if (wrecks->lamped_type_count != objects->types.type_count)
	{
		lamp_types(wrecks, objects);
	}
	// (the puffs of what the step cleared away)
	if (wrecks->cleanup_puff_count > 0)
	{
		int effect = wrecks->particles != NULL ? particles_find_effect(wrecks->particles, wrecks->cleanup_effect) : -1;

		for (int k = 0; k < wrecks->cleanup_puff_count && effect >= 0; k++)
		{
			const float *puff = wrecks->cleanup_puffs[k];

			particles_play_on(wrecks->particles, effect, &puff[0], &puff[3], &puff[7]);
		}
		wrecks->cleanup_puff_count = 0;
	}

	for (int b = 0; b < WRECKS_MAX; b++)
	{
		wrecks_building_t *building = &wrecks->buildings[b];
		wreck_model_t *model = building->model;

		if (!building->used)
		{
			continue;
		}
		// (put up for an object, at rest with nothing of it touched: the
		// object back in its place)
		if (building->reverting)
		{
			int type = building->plant_type;
			char name[sizeof(building->name)];
			float x = building->origin[0];
			float z = building->origin[2];
			float yaw = building->yaw_radians;
			float scale = building->scale;
			int group = building->replaced_group;
			float lift = building->replaced_lift;

			SDL_strlcpy(name, building->name, sizeof(name));
			free_building(building, objects);
			wrecks->looks_generation++;
			if (type >= 0 && type < objects->types.type_count)
			{
				// (back where the navigation's map still has it, if nothing
				// built its region meanwhile: nothing built for its coming)
				if (objects_add_lifted(objects, terrain, type, x, z, yaw, scale, group, lift))
				{
					objects->instances[objects->instance_count - 1].navigation_ignores = 1;
				}
			}
			SDL_Log("Wrecks: %s untouched: the %s it replaced put back", name, type >= 0 && type < objects->types.type_count
				? objects->types.types[type].name : "object");
			continue;
		}
		// (frozen with too little of it standing: dead. Its pieces'
		// objects are where they lie already, their last move told)
		if (building->dying)
		{
			building->dying = false;
			// (its loose tiles first come to rest: they are followed
			// only while it lives)
			if (model->frozen && building->objects_still && roof_tiles_loose(building->tiles) == 0)
			{
				bury_building(wrecks, building, objects, "little of it stands");
				continue;
			}
			// (not yet: its objects once more, then again)
			building->dying = model->frozen;
		}
		// (its own mesh drawn: no objects for its pieces; bound again to the
		// parts of what was cut)
		if (building->skin.vertex_count > 0)
		{
			bool rebound = wreck_skin_rebind(&building->skin, model);

			// (and split anew into what stands, drawn as the plant it was,
			// and what came loose, when a piece did)
			if (wreck_skin_split(&building->skin, model, rebound) || rebound)
			{
				building->skin_version++;
			}
			// (its shadow, in the near map's moving layer: drawn again while
			// it moves, and once when it is new)
			if ((wreck_model_is_busy(model) && !resting(wrecks, building)) || building->looks_steps < 2 || wrecks->seconds < building->settle_until)
			{
				objects->wreck_shadows = true;
			}
			continue;
		}
		// Nothing moving, and no piece cut, crushed or gone since its
		// objects were last all looked at and found in place: nothing to
		// do (every fallen house at rest)
		int piece_changes = model->piece_changes;
		bool any_busy = wreck_model_is_busy(model);

		if (building->objects_still && building->objects_changes == piece_changes && !any_busy)
		{
			continue;
		}
		for (int p = 0; p < model->piece_count; p++)
		{
			const wreck_piece_t *piece = &model->pieces[p];
			int index;
			b3Transform transform;
			object_instance_t *instance;
			bool moving;
			bool moving_forced = false;
			float half_length = piece_half_length(piece);

			if (building->piece_gone[p])
			{
				continue;
			}
			// Cut off another piece this step: of the whole piece the model
			// says it came from
			if (p >= building->placed_piece_count && building->piece_whole[p] <= 0.0f && building->piece_objects[p] == 0)
			{
				building->piece_whole[p] = piece->whole_half_length > 0.0f ? piece->whole_half_length : half_length;
			}
			// Gone (crushed, broken by hits, or a cut piece too short to
			// draw): its object with it
			if (piece->group == WRECK_GONE || piece->crushed
				|| (half_length > 0.0f && half_length < building->piece_whole[p] && 2.0f * half_length < wrecks->vanish_meters))
			{
				if (building->piece_objects[p] != 0 && (index = objects_find_id(objects, building->piece_objects[p])) >= 0)
				{
					objects_kill(objects, index);
				}
				building->piece_objects[p] = 0;
				building->piece_gone[p] = true;
				building->piece_moving[p] = false;
				continue;
			}
			transform = wreck_model_piece_transform(model, p);
			index = building->piece_objects[p] != 0 ? objects_find_id(objects, building->piece_objects[p]) : -1;
			{
				float size[3] = { piece->shape == WRECK_PIECE_LOG ? piece->radius_start : piece->half_extents.x,
					piece->shape == WRECK_PIECE_LOG ? piece->half_length : piece->half_extents.y,
					piece->shape == WRECK_PIECE_LOG ? piece->radius_end : piece->half_extents.z };
				bool resized = SDL_memcmp(size, building->piece_sizes[p], sizeof(size)) != 0;

				SDL_memcpy(building->piece_sizes[p], size, sizeof(size));
				// (cut, or new: its model flush with the end it is held by)
				if (resized || index < 0)
				{
					building->piece_offset[p] = piece_draw_offset(wrecks, building, p);
				}
				if (building->piece_offset[p] != 0.0f && piece->whole_axis >= 0 && piece->whole_axis <= 2)
				{
					b3Vec3 along = { 0.0f, 0.0f, 0.0f };

					(&along.x)[piece->whole_axis] = building->piece_offset[p];
					transform.p = b3Add(transform.p, b3RotateVector(transform.q, along));
				}
				// Cut in two: the part that kept its number is shorter, and
				// somewhere else in its body (its object of its new size)
				if (resized && index >= 0)
				{
					int type = piece_type(wrecks, objects, piece, building->piece_whole[p], piece_cell(building, p), piece_outside(building, p),
					piece_column(building, piece), p < building->placed_piece_count && building->piece_lamp[p]);

					// (drawn at one of a few lengths: often still the same)
					if (type >= 0 && type != objects->instances[index].type)
					{
						objects_retype(objects, index, type);
					}
					moving_forced = true;
				}
			}
			// New (the building just placed, or a piece cut in two): an
			// object for it, of its size's procedural type
			if (index < 0)
			{
				uint64_t start = SDL_GetPerformanceCounter();
				int type = piece_type(wrecks, objects, piece, building->piece_whole[p], piece_cell(building, p), piece_outside(building, p),
					piece_column(building, piece), p < building->placed_piece_count && building->piece_lamp[p]);
				double milliseconds = 1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency();

				if (milliseconds >= 2.0)
				{
					SDL_Log("Wrecks: a piece's model made in %.1f ms", milliseconds);
				}

				if (type < 0 || !finite_pose(&transform) || transform.p.x < 0.0f || transform.p.z < 0.0f || transform.p.x >= map_meters || transform.p.z >= map_meters
					|| !objects_add(objects, terrain, type, transform.p.x, transform.p.z, 0.0f, 1.0f, -1))
				{
					building->piece_gone[p] = true;
					continue;
				}
				index = objects->instance_count - 1;
				any_busy = true;
				building->piece_objects[p] = objects->instances[index].id;
				// (its own place on the atlas: its number's, as its shell's)
				if (piece_cell(building, p) == NULL)
				{
					const float half[3] = { piece->half_extents.x, piece->half_extents.y, piece->half_extents.z };

					objects->instances[index].uv_shift = wreck_mesh_piece_shift(piece, half, piece_column(building, piece), (uint32_t)p);
				}
				objects_set_free(objects, index, true);
				// (each move of it told with objects_touch, here and where
				// it is drawn between two steps: not sent up every frame)
				objects_set_owner_touches(objects, index, true);
				objects->instances[index].navigation_ignores = 1;
				// (where it stands, at once)
				objects->instances[index].x = transform.p.x;
				objects->instances[index].y = transform.p.y;
				objects->instances[index].z = transform.p.z;
				objects->instances[index].rotation[0] = transform.q.v.x;
				objects->instances[index].rotation[1] = transform.q.v.y;
				objects->instances[index].rotation[2] = transform.q.v.z;
				objects->instances[index].rotation[3] = transform.q.s;
				objects_touch(objects, index);
				building->piece_moving[p] = false;
				{
					float pose[7] = { transform.p.x, transform.p.y, transform.p.z, transform.q.v.x, transform.q.v.y, transform.q.v.z, transform.q.s };

					SDL_memcpy(building->pose_to[p], pose, sizeof(pose));
				}
				moving = false;
				{
					const wreck_group_t *group = &model->groups[piece->group];

					moving = !group->anchored && b3Body_IsValid(group->body) && b3Body_IsAwake(group->body);
				}
			}
			else
			{
				const wreck_group_t *group = &model->groups[piece->group];

				// (only what the physics moves: a standing building stays put)
				moving = moving_forced || (!group->anchored && b3Body_IsValid(group->body) && b3Body_IsAwake(group->body));
			}
			instance = &objects->instances[index];
			// A door or a window come loose (its group no longer held to the
			// ground): its glow out for good, standing again or not
			if (piece_cell(building, p) != NULL && (building->piece_glow_out[p] || !model->groups[piece->group].anchored))
			{
				building->piece_glow_out[p] = true;
				objects_put_out(objects, index, true);
			}
			if (!moving)
			{
				// (come to rest: drawn where it lies, no longer between steps)
				if (building->piece_moving[p])
				{
					any_busy = true;
					building->piece_moving[p] = false;
					instance->x = building->pose_to[p][0];
					instance->y = building->pose_to[p][1];
					instance->z = building->pose_to[p][2];
					SDL_memcpy(instance->rotation, &building->pose_to[p][3], sizeof(float) * 4);
					objects_touch(objects, index);
					objects->wreck_shadows = true;
				}
				continue;
			}
			// Off the map, or thrown to nowhere: gone
			if (finite_pose(&transform) && transform.p.x >= 0.0f && transform.p.z >= 0.0f && transform.p.x < map_meters && transform.p.z < map_meters
				&& transform.p.y > -1000.0f && transform.p.y < 10000.0f)
			{
				float pose[7] = { transform.p.x, transform.p.y, transform.p.z, transform.q.v.x, transform.q.v.y, transform.q.v.z, transform.q.s };

				// (from where it is drawn now if it was still, to where it is)
				if (!building->piece_moving[p])
				{
					building->pose_from[p][0] = instance->x;
					building->pose_from[p][1] = instance->y;
					building->pose_from[p][2] = instance->z;
					SDL_memcpy(&building->pose_from[p][3], instance->rotation, sizeof(float) * 4);
				}
				else
				{
					SDL_memcpy(building->pose_from[p], building->pose_to[p], sizeof(pose));
				}
				SDL_memcpy(building->pose_to[p], pose, sizeof(pose));
				building->piece_moving[p] = true;
				any_busy = true;
				continue;
			}
			objects_kill(objects, index);
			building->piece_objects[p] = 0;
			building->piece_gone[p] = true;
			building->piece_moving[p] = false;
		}
		// (a step with anything moved, made or settled is followed by one
		// more look at them all)
		building->objects_still = !any_busy;
		building->objects_changes = piece_changes;

	}
}

void wrecks_interpolate(wrecks_t *wrecks, objects_t *objects, float blend)
{
	blend = SDL_clamp(blend, 0.0f, 1.0f);
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		wrecks_building_t *building = &wrecks->buildings[b];

		if (!building->used)
		{
			continue;
		}
		for (int p = 0; p < building->model->piece_count; p++)
		{
			const float *from = building->pose_from[p];
			const float *to = building->pose_to[p];
			object_instance_t *instance;
			float sign;
			float length = 0.0f;
			int index;

			if (!building->piece_moving[p] || building->piece_objects[p] == 0
				|| (index = objects_find_id(objects, building->piece_objects[p])) < 0)
			{
				continue;
			}
			instance = &objects->instances[index];
			instance->x = from[0] + (to[0] - from[0]) * blend;
			instance->y = from[1] + (to[1] - from[1]) * blend;
			instance->z = from[2] + (to[2] - from[2]) * blend;
			// (the shorter way round, normalized)
			sign = from[3] * to[3] + from[4] * to[4] + from[5] * to[5] + from[6] * to[6] < 0.0f ? -1.0f : 1.0f;
			for (int k = 0; k < 4; k++)
			{
				instance->rotation[k] = from[3 + k] + (sign * to[3 + k] - from[3 + k]) * blend;
				length += instance->rotation[k] * instance->rotation[k];
			}
			length = SDL_max(SDL_sqrtf(length), 1e-6f);
			for (int k = 0; k < 4; k++)
			{
				instance->rotation[k] /= length;
			}
			objects_touch(objects, index);
			// (the near map's moving layer drawn again, once, as for the
			// physics' own bodies: not a patch round each piece)
			objects->wreck_shadows = true;
		}
	}
}

// How many of a building's loose groups are awake
static int awake_groups(const wreck_model_t *model)
{
	int awake = 0;

	for (int g = 0; g < WRECK_PIECES_MAX; g++)
	{
		const wreck_group_t *group = &model->groups[g];

		awake += group->used && !group->anchored && b3Body_IsValid(group->body) && b3Body_IsAwake(group->body) ? 1 : 0;
	}
	return awake;
}

void wrecks_blast(wrecks_t *wrecks, const float position[3], float kilograms)
{
	if (kilograms <= 0.0f)
	{
		return;
	}
	// (for the plaster, the tiles and the fragments, after the next step)
	if (wrecks->blast_count < FRAGMENTS_TRACKED_MAX)
	{
		float *blast = wrecks->blasts[wrecks->blast_count++];

		blast[0] = position[0];
		blast[1] = position[1];
		blast[2] = position[2];
		blast[3] = kilograms;
	}
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		if (wrecks->buildings[b].used)
		{
			uint64_t start = SDL_GetPerformanceCounter();
			int broken = wrecks->buildings[b].model->broken_link_count;
			float dx = wrecks->buildings[b].origin[0] - position[0];
			float dz = wrecks->buildings[b].origin[2] - position[2];
			int awake = awake_groups(wrecks->buildings[b].model);

			// (a frozen one's heap free to be thrown, if the blast is
			// where it stood, or near enough to push there in full: not
			// by a grenade across the village)
			if (on_footprint(&wrecks->buildings[b], position[0], position[2],
					SDL_min(wreck_model_blast_full_meters(wrecks->buildings[b].model, kilograms), WRECKS_BLAST_WAKE_METERS)))
			{
				thaw_building(wrecks, &wrecks->buildings[b], "blast");
			}
			// (how far it reaches the core says: blast_least_push)
			wreck_model_blast_kilograms(wrecks->buildings[b].model, (b3Vec3){ position[0], position[1], position[2] }, kilograms,
				wrecks->frame_index);
			// (near, or it broke or woke something there: awake for a while
			// again, not put back to sleep in mid air)
			if (dx * dx + dz * dz >= WRECKS_BLAST_WAKE_METERS * WRECKS_BLAST_WAKE_METERS
				&& wrecks->buildings[b].model->broken_link_count == broken && awake_groups(wrecks->buildings[b].model) <= awake)
			{
				continue;
			}
			wake_building(wrecks, &wrecks->buildings[b]);
			SDL_Log("Wrecks: %.1f kg on %s: %d links broken, %.1f ms", (double)kilograms, wrecks->buildings[b].name,
				wrecks->buildings[b].model->broken_link_count - broken,
				1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency());
		}
	}
}

void wrecks_add_projectile(wrecks_t *wrecks, b3BodyId body, float radius)
{
	if (wrecks->projectile_count < FRAGMENTS_TRACKED_MAX)
	{
		wrecks->projectiles[wrecks->projectile_count].body = body;
		wrecks->projectiles[wrecks->projectile_count].radius = radius;
		wrecks->projectile_count++;
	}
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		if (wrecks->buildings[b].used)
		{
			wreck_model_add_projectile(wrecks->buildings[b].model, body, radius);
		}
	}
}

void wrecks_remove_projectile(wrecks_t *wrecks, b3BodyId body)
{
	for (int i = 0; i < wrecks->projectile_count; i++)
	{
		if (B3_ID_EQUALS(wrecks->projectiles[i].body, body))
		{
			wrecks->projectiles[i] = wrecks->projectiles[--wrecks->projectile_count];
			break;
		}
	}
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		if (wrecks->buildings[b].used)
		{
			wreck_model_remove_projectile(wrecks->buildings[b].model, body);
		}
	}
}

#define WRECKS_OVERLAY_STANDING 0x30d040 // the debug overlay's colors: held to the ground through whole links
#define WRECKS_OVERLAY_FROZEN 0x3070ff   // loose, its body made static (a building at rest, [rest] freeze)
#define WRECKS_OVERLAY_AWAKE 0xff8a20    // loose, its body moving
#define WRECKS_OVERLAY_ASLEEP 0x8a8a8a   // loose, its body asleep
#define WRECKS_OVERLAY_GROW 0.01f        // the boxes this many meters bigger each way than their pieces (not in them)
#define WRECKS_OVERLAY_OVER 0xd030ff     // the stress overlay's: over its limit (giving way)

// The stress overlay's color: green easy, yellow half way to its limit, red
// at it, purple over it
static uint32_t stress_color(float stress)
{
	float t = SDL_clamp(stress, 0.0f, 1.0f);
	float red;
	float green;

	if (stress > 1.0f)
	{
		return WRECKS_OVERLAY_OVER;
	}
	red = t < 0.5f ? 0x30 + (0xff - 0x30) * (t / 0.5f) : 0xff;
	green = t < 0.5f ? 0xd0 + (0xe0 - 0xd0) * (t / 0.5f) : 0xe0 + (0x20 - 0xe0) * ((t - 0.5f) / 0.5f);
	return ((uint32_t)red << 16) | ((uint32_t)green << 8) | 0x30u;
}

// The debug overlay: a box over each piece of a building (a log's round
// its length), its state's color
static void draw_overlay(const wrecks_building_t *building, int mode, fragment_draw_t draw, void *user)
{
	const wreck_model_t *model = building->model;
	// (each piece's stress: the most over its whole links' overloads and
	// its own bending, from the last support pass)
	static float stress[WRECK_PIECES_MAX];

	if (mode == WRECKS_OVERLAY_STRESS)
	{
		for (int p = 0; p < model->piece_count; p++)
		{
			stress[p] = model->pieces[p].bent;
		}
		for (int l = 0; l < model->link_count; l++)
		{
			const wreck_link_t *link = &model->links[l];

			if (link->broken)
			{
				continue;
			}
			if (link->piece_a >= 0 && link->piece_a < model->piece_count)
			{
				stress[link->piece_a] = SDL_max(stress[link->piece_a], link->overload);
			}
			if (link->piece_b >= 0 && link->piece_b < model->piece_count)
			{
				stress[link->piece_b] = SDL_max(stress[link->piece_b], link->overload);
			}
		}
	}

	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		const wreck_group_t *group;
		fragment_instance_t box;
		b3Transform place;

		if (piece->group == WRECK_GONE || piece->group < 0 || piece->group >= WRECK_PIECES_MAX)
		{
			continue;
		}
		group = &model->groups[piece->group];
		SDL_zero(box);
		if (group->anchored)
		{
			box.color = mode == WRECKS_OVERLAY_STRESS ? stress_color(stress[p]) : WRECKS_OVERLAY_STANDING;
		}
		else if (mode == WRECKS_OVERLAY_STRESS)
		{
			box.color = WRECKS_OVERLAY_ASLEEP;
		}
		else if (!b3Body_IsValid(group->body))
		{
			continue;
		}
		else if (b3Body_GetType(group->body) == b3_staticBody)
		{
			box.color = WRECKS_OVERLAY_FROZEN;
		}
		else
		{
			box.color = b3Body_IsAwake(group->body) ? WRECKS_OVERLAY_AWAKE : WRECKS_OVERLAY_ASLEEP;
		}
		place = wreck_model_piece_transform(model, p);
		box.shape = FRAGMENT_SHAPE_BOX;
		box.pictures = FRAGMENT_PICTURES_NONE;
		box.position[0] = place.p.x;
		box.position[1] = place.p.y;
		box.position[2] = place.p.z;
		box.rotation[0] = place.q.v.x;
		box.rotation[1] = place.q.v.y;
		box.rotation[2] = place.q.v.z;
		box.rotation[3] = place.q.s;
		if (piece->shape == WRECK_PIECE_LOG)
		{
			float radius = SDL_max(piece->radius_start, piece->radius_end);

			box.scale[0] = piece->half_length + WRECKS_OVERLAY_GROW;
			box.scale[1] = radius + WRECKS_OVERLAY_GROW;
			box.scale[2] = radius + WRECKS_OVERLAY_GROW;
		}
		else
		{
			box.scale[0] = piece->half_extents.x + WRECKS_OVERLAY_GROW;
			box.scale[1] = piece->half_extents.y + WRECKS_OVERLAY_GROW;
			box.scale[2] = piece->half_extents.z + WRECKS_OVERLAY_GROW;
		}
		draw(user, &box);
	}
}

void wrecks_draw_looks(const wrecks_t *wrecks, fragment_draw_t draw, void *user)
{
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wrecks_building_t *building = &wrecks->buildings[b];

		if (b == 0)
		{
			// (the dead ones' plaster and tiles, as they were)
			for (int r = 0; r < wrecks->remains_count; r++)
			{
				plaster_draw(wrecks->remains[r].plaster, &wrecks->plaster, draw, user);
				roof_tiles_draw(wrecks->remains[r].tiles, &wrecks->tiles, draw, user);
			}
		}
		if (building->used)
		{
			plaster_draw(building->plaster, &wrecks->plaster, draw, user);
			roof_tiles_draw(building->tiles, &wrecks->tiles, draw, user);
			if (wrecks->overlay && building->model != NULL)
			{
				draw_overlay(building, wrecks->overlay, draw, user);
			}
		}
	}
	if (wrecks->fragments != NULL)
	{
		fragments_draw(wrecks->fragments, draw, user);
	}
}

int wrecks_replace_plant(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, int instance)
{
	const object_instance_t *object;
	const object_type_t *type;
	float foot[3];
	char name[OBJECT_TYPE_NAME_LENGTH];
	float yaw;
	float scale;
	int number;

	if (instance < 0 || instance >= objects->instance_count)
	{
		return -1;
	}
	object = &objects->instances[instance];
	// (a plant already replaced is only marked dead until the list is
	// compacted: hit again, it is not replaced again)
	if ((object->state & OBJECT_STATE_DEAD) != 0 || object->type < 0 || object->type >= objects->types.type_count)
	{
		return -1;
	}
	type = &objects->types.types[object->type];
	if (type->wreck[0] == '\0')
	{
		return -1;
	}
	SDL_strlcpy(name, type->wreck, sizeof(name));
	foot[0] = object->x;
	foot[1] = object->ground_height + object->lift_meters;
	foot[2] = object->z;
	yaw = object->yaw_radians;
	scale = object->scale > 0.0f ? object->scale : 1.0f;
	number = wrecks_place_at(wrecks, world, objects, terrain, name, foot, yaw, scale);
	if (number >= 0)
	{
		SDL_Log("Wrecks: a %s replaced by its wreck (%s)", type->name, name);
		wrecks->buildings[number].plant_type = object->type;
		wrecks->buildings[number].replaced_object = true;
		wrecks->buildings[number].replaced_group = object->group;
		wrecks->buildings[number].replaced_lift = object->lift_meters;
		// (its going builds no region of the navigation again: the map
		// keeps it where the building now stands in its place, until the
		// region is built for something else)
		objects->instances[instance].navigation_ignores = 1;
		objects_kill(objects, instance);
	}
	return number;
}

void wrecks_foresee(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, b3BodyId body, float kilograms)
{
	b3Vec3 position;
	b3Vec3 velocity;
	b3Vec3 gravity;
	float mass;
	float end[3];

	if (wrecks->foresee_off || !b3Body_IsValid(body))
	{
		return;
	}
	position = b3ToVec3(b3Body_GetPosition(body));
	velocity = b3Body_GetLinearVelocity(body);
	gravity = b3World_GetGravity(world);
	mass = b3Body_GetMass(body);
	for (float seconds = 0.0f; seconds < WRECKS_FORESEE_SECONDS; seconds += WRECKS_FORESEE_STEP_SECONDS)
	{
		b3Vec3 next = b3Add(position, b3Add(b3MulSV(WRECKS_FORESEE_STEP_SECONDS, velocity),
			b3MulSV(0.5f * WRECKS_FORESEE_STEP_SECONDS * WRECKS_FORESEE_STEP_SECONDS, gravity)));
		b3Vec3 along = b3Sub(next, position);
		float length = b3Length(along);
		object_ray_hit_t hits[8];
		int hit_count;
		int plant = -1;
		float plant_distance = length;

		if (length < 1e-4f)
		{
			break;
		}
		hit_count = objects_raycast(objects, vec3_make(position.x, position.y, position.z),
			vec3_make(along.x / length, along.y / length, along.z / length), length, OBJECTS_RAY_ALL, hits, 8);
		for (int k = 0; k < hit_count; k++)
		{
			const object_instance_t *object = &objects->instances[hits[k].instance];

			if (hits[k].distance < plant_distance && (object->state & OBJECT_STATE_DEAD) == 0 && object->type >= 0
				&& object->type < objects->types.type_count && objects->types.types[object->type].wreck[0] != '\0')
			{
				plant = hits[k].instance;
				plant_distance = hits[k].distance;
			}
		}
		// (struck as hard as would replace it then: replaced now)
		if (plant >= 0)
		{
			if (mass * b3Length(velocity) >= wrecks->plant_impulse)
			{
				SDL_Log("Wrecks: a thrown thing will strike a %s in %.2f s: its wreck put up ahead",
					objects->types.types[objects->instances[plant].type].name, (double)seconds);
				wrecks_replace_plant(wrecks, world, objects, terrain, plant);
			}
			position = b3Add(position, b3MulSV(plant_distance / length, along));
			break;
		}
		position = next;
		velocity = b3Add(velocity, b3MulSV(WRECKS_FORESEE_STEP_SECONDS, gravity));
		// (come down)
		if (position.y <= terrain_sample_height_meters(terrain, position.x, position.z))
		{
			break;
		}
	}
	// (a charge: what it would break where it comes down, as near as that
	// is known; what it does break is seen to again as it goes off)
	if (kilograms > 0.0f)
	{
		end[0] = position.x;
		end[1] = position.y;
		end[2] = position.z;
		wrecks_blast_plants(wrecks, world, objects, terrain, end, kilograms);
	}
}

void wrecks_hit_plant(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, int instance, float impulse)
{
	if (impulse >= wrecks->plant_impulse && instance >= 0 && instance < objects->instance_count)
	{
		wrecks_replace_plant(wrecks, world, objects, terrain, instance);
	}
}

// The nearest breakable piece along a ray (of one model, or any)
typedef struct
{
	const wreck_model_t *only;
	wreck_model_t *model;
	b3ShapeId shape;
	b3Vec3 point;
	float fraction;
} wreck_ray_t;

static float wreck_ray_hit(b3ShapeId shape, b3Pos point, b3Vec3 normal, float fraction, uint64_t user_material, int triangle, int child,
	void *context)
{
	wreck_ray_t *ray = context;
	wreck_model_t *model = wreck_shape_model(shape);

	(void)normal;
	(void)user_material;
	(void)triangle;
	(void)child;
	// (not a building's, or another's than wanted: not this one, on past it)
	if (model == NULL || (ray->only != NULL && model != ray->only) || wreck_model_shape_piece(model, shape) < 0)
	{
		return -1.0f;
	}
	if (fraction < ray->fraction)
	{
		ray->model = model;
		ray->shape = shape;
		ray->point = b3ToVec3(point);
		ray->fraction = fraction;
	}
	return fraction;
}

static bool cast_to_wreck(b3WorldId world, const wreck_model_t *only, const float origin[3], const float direction[3], float reach,
	wreck_ray_t *ray)
{
	SDL_zerop(ray);
	ray->only = only;
	ray->fraction = 2.0f;
	b3World_CastRay(world, b3ToPos((b3Vec3){ origin[0], origin[1], origin[2] }),
		(b3Vec3){ direction[0] * reach, direction[1] * reach, direction[2] * reach }, b3DefaultQueryFilter(), wreck_ray_hit, ray);
	return ray->model != NULL;
}

bool wrecks_cut(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const float origin[3], const float direction[3],
	float reach)
{
	object_ray_hit_t object_hits[8];
	int object_hit_count = objects_raycast(objects, vec3_make(origin[0], origin[1], origin[2]), vec3_make(direction[0], direction[1], direction[2]),
		reach, OBJECTS_RAY_ALL, object_hits, 8);
	int plant = -1;
	float plant_distance = reach;
	wreck_ray_t ray;
	bool hit = cast_to_wreck(world, NULL, origin, direction, reach, &ray);
	int number = -1;
	int piece;
	float level;

	// A plant with a wreck nearer than any breakable piece: its wreck first
	for (int k = 0; k < object_hit_count; k++)
	{
		const object_instance_t *object = &objects->instances[object_hits[k].instance];

		if (object_hits[k].distance < plant_distance && (object->state & OBJECT_STATE_DEAD) == 0 && object->type >= 0
			&& object->type < objects->types.type_count && objects->types.types[object->type].wreck[0] != '\0')
		{
			plant = object_hits[k].instance;
			plant_distance = object_hits[k].distance;
		}
	}
	if (plant >= 0 && (!hit || plant_distance < ray.fraction * reach))
	{
		number = wrecks_replace_plant(wrecks, world, objects, terrain, plant);
		hit = number >= 0 && cast_to_wreck(world, wrecks->buildings[number].model, origin, direction, reach, &ray);
	}
	if (!hit)
	{
		return false;
	}
	for (int b = 0; b < WRECKS_MAX && number < 0; b++)
	{
		number = wrecks->buildings[b].used && wrecks->buildings[b].model == ray.model ? b : -1;
	}
	piece = wreck_model_shape_piece(ray.model, ray.shape);
	if (number < 0 || piece < 0)
	{
		return false;
	}
	SDL_Log("Wrecks: %s cut at (%.1f, %.1f, %.1f), piece %d", wrecks->buildings[number].name, (double)ray.point.x, (double)ray.point.y,
		(double)ray.point.z, piece);
	wreck_model_drop_piece(ray.model, piece);
	// (a tree: set falling away from where the cut came from, once what
	// stood on the cut comes loose)
	level = SDL_sqrtf(direction[0] * direction[0] + direction[2] * direction[2]);
	if (wrecks->buildings[number].plant_type >= 0 && level > 0.1f)
	{
		for (int f = 0; f < WRECKS_FELLINGS_MAX; f++)
		{
			if (wrecks->fellings[f].steps_left <= 0)
			{
				wrecks->fellings[f].building = number;
				wrecks->fellings[f].cut[0] = ray.point.x;
				wrecks->fellings[f].cut[1] = ray.point.y;
				wrecks->fellings[f].cut[2] = ray.point.z;
				wrecks->fellings[f].away[0] = direction[0] / level;
				wrecks->fellings[f].away[1] = 0.0f;
				wrecks->fellings[f].away[2] = direction[2] / level;
				wrecks->fellings[f].steps_left = WRECKS_FELLING_STEPS;
				break;
			}
		}
	}
	{
		const float point[3] = { ray.point.x, ray.point.y, ray.point.z };

		wrecks_blast(wrecks, point, WRECKS_CUT_KILOGRAMS);
	}
	return true;
}

// A plant's trunk, as wide as this round its middle (a blast below its
// crown is measured to it)
#define PLANT_TRUNK_METERS 0.5f

void wrecks_blast_plants(wrecks_t *wrecks, b3WorldId world, objects_t *objects, const terrain_t *terrain, const float position[3],
	float kilograms)
{
	// A blast's push through a square meter at a distance (wreck.h's
	// blast_impulse_per_kilogram, Sadovsky's: kilograms to the 2/3, falling
	// off with the distance to blast_falloff_power): as far as it is
	// enough
	float near_impulse = wrecks->settings.blast_impulse_per_kilogram * SDL_powf(SDL_max(kilograms, 0.0f), 2.0f / 3.0f);
	float falloff = SDL_max(wrecks->settings.blast_falloff_power, 0.1f);
	float reach;
	int replaced[WRECKS_MAX];
	int replaced_count = 0;

	if (kilograms <= 0.0f || wrecks->plant_impulse <= 0.0f)
	{
		return;
	}
	reach = SDL_powf(near_impulse / wrecks->plant_impulse, 1.0f / falloff);
	for (int i = 0; i < objects->instance_count && replaced_count < WRECKS_MAX; i++)
	{
		const object_instance_t *object = &objects->instances[i];
		const object_model_t *model;
		float scale;
		float foot;
		float top;
		float radius;
		float across;
		float dy;
		float distance;

		if ((object->state & OBJECT_STATE_DEAD) != 0 || object->type < 0 || object->type >= objects->types.type_count
			|| objects->types.types[object->type].wreck[0] == '\0' || objects->types.types[object->type].model < 0)
		{
			continue;
		}
		// To the nearest of it, as a column from its foot to its top: its
		// trunk below its crown (the lowest third), its crown's width above
		model = &objects->models[objects->types.types[object->type].model];
		scale = object->scale > 0.0f ? object->scale : 1.0f;
		foot = object->ground_height + object->lift_meters;
		top = foot + (model->bounds_maximum.y - model->bounds_minimum.y) * scale;
		radius = position[1] < foot + (top - foot) / 3.0f ? PLANT_TRUNK_METERS : model->horizontal_radius * scale;
		across = SDL_sqrtf((object->x - position[0]) * (object->x - position[0]) + (object->z - position[2]) * (object->z - position[2]));
		if (across > reach + radius)
		{
			continue;
		}
		across = SDL_max(across - radius, 0.0f);
		dy = position[1] < foot ? foot - position[1] : SDL_max(position[1] - top, 0.0f);
		distance = SDL_max(SDL_sqrtf(across * across + dy * dy), 0.5f);
		if (near_impulse / SDL_powf(distance, falloff) >= wrecks->plant_impulse)
		{
			replaced[replaced_count++] = i;
		}
	}
	// (from the last: a killed object does not move the ones before it)
	for (int n = replaced_count - 1; n >= 0; n--)
	{
		wrecks_replace_plant(wrecks, world, objects, terrain, replaced[n]);
	}
}

// What a body touches, for wreck stats: the ground (static, not a
// building's), a building's standing pieces, its loose ones, anything else
// (tiles, objects); and how deep in the deepest point is (meters)
static void describe_touching(const wreck_model_t *model, b3BodyId body, int touching[4], float *deepest)
{
	b3ContactData contacts[24];
	int contact_count = b3Body_GetContactData(body, contacts, 24);

	*deepest = 0.0f;
	for (int c = 0; c < contact_count; c++)
	{
		b3ShapeId other = B3_ID_EQUALS(b3Shape_GetBody(contacts[c].shapeIdA), body) ? contacts[c].shapeIdB : contacts[c].shapeIdA;
		wreck_model_t *other_model = wreck_shape_model(other);
		int kind = 3;
		bool touching_now = false;

		for (int m = 0; m < contacts[c].manifoldCount; m++)
		{
			for (int k = 0; k < contacts[c].manifolds[m].pointCount; k++)
			{
				*deepest = SDL_min(*deepest, contacts[c].manifolds[m].points[k].separation);
				touching_now = touching_now || contacts[c].manifolds[m].points[k].separation < 0.005f;
			}
		}
		if (!touching_now)
		{
			continue;
		}
		if (other_model == model)
		{
			const wreck_piece_t *other_piece = &model->pieces[wreck_model_shape_piece(model, other)];

			kind = other_piece->group != WRECK_GONE && model->groups[other_piece->group].anchored ? 1 : 2;
		}
		else if (other_model == NULL && b3Body_GetType(b3Shape_GetBody(other)) == b3_staticBody)
		{
			kind = 0;
		}
		touching[kind]++;
	}
}

void wrecks_log_values(const wrecks_t *wrecks, const char *part)
{
	const wreck_settings_t *settings = &wrecks->settings;
	static const char *const material_names[WRECK_MATERIAL_COUNT] = { "wood", "brick", "glass" };
	struct
	{
		const char *name;
		const float *value;
		const int *count;
	} scalars[] = {
		{ "support_rounds_a_step", NULL, &settings->support_rounds_a_step },
		{ "support_tolerance", &settings->support_tolerance, NULL },
		{ "support_seconds", &settings->support_seconds, NULL },
		{ "collapse_seconds", &settings->collapse_seconds, NULL },
		{ "joint_arm", &settings->joint_arm, NULL },
		{ "shape_gap", &settings->shape_gap, NULL },
		{ "long_ratio", &settings->long_ratio, NULL },
		{ "hit_speed", &settings->hit_speed, NULL },
		{ "hop_falloff", &settings->hop_falloff, NULL },
		{ "rubble_pieces", NULL, &settings->rubble_pieces },
		{ "breakthrough_speed_kept", &settings->breakthrough_speed_kept, NULL },
		{ "landing_softness", &settings->landing_softness, NULL },
		{ "self_softness", &settings->self_softness, NULL },
		{ "link_elastic", &settings->link_elastic, NULL },
		{ "fiber_share", &settings->fiber_share, NULL },
		{ "knot_share", &settings->knot_share, NULL },
		{ "blast_impulse_per_kilogram", &settings->blast_impulse_per_kilogram, NULL },
		{ "blast_falloff_power", &settings->blast_falloff_power, NULL },
		{ "blast_least_push", &settings->blast_least_push, NULL },
		{ "blast_charge_density", &settings->blast_charge_density, NULL },
		{ "blast_inertia", &settings->blast_inertia, NULL },
		{ "blast_slices", NULL, &settings->blast_slices },
		{ "blast_wood_reach", &settings->blast_wood_reach, NULL },
		{ "blast_gas", &settings->blast_gas, NULL },
		{ "blast_gas_venting", &settings->blast_gas_venting, NULL },
		{ "blast_gas_rush", &settings->blast_gas_rush, NULL },
		{ "blast_shielding", &settings->blast_shielding, NULL },
		{ "air_density", &settings->air_density, NULL },
		{ "water_density", &settings->water_density, NULL },
		{ "air_drag", &settings->air_drag, NULL },
		{ "cut_min_length", &settings->cut_min_length, NULL },
		{ "cut_clearance", &settings->cut_clearance, NULL },
		{ "fire_slice_length", &settings->fire_slice_length, NULL },
		{ "fire_speed", &settings->fire_speed, NULL },
		{ "fire_blowout", &settings->fire_blowout, NULL },
		{ "fire_reach_side", &settings->fire_reach_side, NULL },
		{ "fire_reach_up", &settings->fire_reach_up, NULL },
		{ "fire_reach_down", &settings->fire_reach_down, NULL },
		{ "fire_catch_seconds", &settings->fire_catch_seconds, NULL },
		{ "fire_cool_seconds", &settings->fire_cool_seconds, NULL },
	};
	struct
	{
		const char *name;
		const float *values;
	} materials[] = {
		{ "density", settings->densities },
		{ "crush", settings->crush },
		{ "piece_threshold", settings->piece_threshold },
		{ "piece_hit_points", settings->piece_hit_points },
		{ "piece_hit_volume", settings->piece_hit_volume },
		{ "bend", settings->bend },
		{ "snap", settings->snap },
		{ "stretch", settings->stretch },
		{ "burn_speed", settings->burn_speed },
	};
	bool any = false;

	if (part != NULL && part[0] == '\0')
	{
		part = NULL;
	}
	for (size_t i = 0; i < SDL_arraysize(scalars); i++)
	{
		if (part != NULL && SDL_strstr(scalars[i].name, part) == NULL)
		{
			continue;
		}
		if (scalars[i].value != NULL)
		{
			SDL_Log("Wreck: %s = %g", scalars[i].name, (double)*scalars[i].value);
		}
		else
		{
			SDL_Log("Wreck: %s = %d", scalars[i].name, *scalars[i].count);
		}
		any = true;
	}
	for (size_t i = 0; i < SDL_arraysize(materials); i++)
	{
		if (part != NULL && SDL_strstr(materials[i].name, part) == NULL)
		{
			continue;
		}
		SDL_Log("Wreck: %s: %s %g, %s %g, %s %g", materials[i].name, material_names[0], (double)materials[i].values[0], material_names[1],
			(double)materials[i].values[1], material_names[2], (double)materials[i].values[2]);
		any = true;
	}
	if (!any)
	{
		SDL_Log("Wreck: no setting has \"%s\" in its name", part);
	}
	// (what each building placed goes by: its own copy)
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wrecks_building_t *building = &wrecks->buildings[b];

		if (!building->used || building->model == NULL)
		{
			continue;
		}
		SDL_Log("Wreck: %s goes by support_tolerance %g, support_rounds_a_step %d, support_seconds %g; its last support pass %d rounds",
			building->name, (double)building->model->settings.support_tolerance, building->model->settings.support_rounds_a_step,
			(double)building->model->settings.support_seconds, building->model->support_iterations);
	}
}

void wrecks_log_stats(const wrecks_t *wrecks)
{
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wrecks_building_t *building = &wrecks->buildings[b];
		const wreck_model_t *model = building->model;
		int groups = 0;
		int loose = 0;
		int awake = 0;
		int awake_pieces = 0;
		int slow = 0;
		float fastest = 0.0f;
		float fastest_turning = 0.0f;
		int sleepless = 0;
		float threshold = 0.0f;

		if (!building->used)
		{
			continue;
		}
		for (int g = 0; g < WRECK_PIECES_MAX; g++)
		{
			const wreck_group_t *group = &model->groups[g];

			if (!group->used)
			{
				continue;
			}
			groups++;
			if (!group->anchored)
			{
				loose++;
				if (b3Body_IsValid(group->body) && b3Body_IsAwake(group->body))
				{
					float speed = b3Length(b3Body_GetLinearVelocity(group->body));
					float turning = b3Length(b3Body_GetAngularVelocity(group->body));

					awake++;
					awake_pieces += group->piece_count;
					fastest = SDL_max(fastest, speed);
					fastest_turning = SDL_max(fastest_turning, turning);
					slow += speed < 0.05f && turning < 0.05f ? 1 : 0;
					sleepless += b3Body_IsSleepEnabled(group->body) ? 0 : 1;
					threshold = b3Body_GetSleepThreshold(group->body);
				}
			}
		}
		// The ones moving (over the sleep threshold): what they touch
		for (int g = 0, shown = 0; g < WRECK_PIECES_MAX && shown < 8; g++)
		{
			const wreck_group_t *group = &model->groups[g];
			int touching[4] = { 0, 0, 0, 0 };   // the ground, its own standing pieces, its own loose ones, anything else
			float deepest = 0.0f;
			b3Vec3 velocity;
			b3Vec3 turning;
			b3Vec3 center;
			int first_piece = -1;

			if (!group->used || group->anchored || !b3Body_IsValid(group->body) || !b3Body_IsAwake(group->body))
			{
				continue;
			}
			velocity = b3Body_GetLinearVelocity(group->body);
			turning = b3Body_GetAngularVelocity(group->body);
			if (b3Length(velocity) < 0.05f && b3Length(turning) < 0.05f)
			{
				continue;
			}
			shown++;
			center = b3ToVec3(b3Body_GetWorldCenter(group->body));
			for (int p = 0; p < model->piece_count && first_piece < 0; p++)
			{
				first_piece = model->pieces[p].group == g ? p : -1;
			}
			describe_touching(model, group->body, touching, &deepest);
			SDL_Log("Wrecks:   moving group %d: %d pieces (piece %d: %s %.2f x %.2f x %.2f), %.0f kg, at %.2f m over the ground, %.3f m/s, %.3f rad/s; "
				"touches the ground %d, standing pieces %d, loose pieces %d, other %d; deepest in %.1f mm", g, group->piece_count, first_piece,
				first_piece >= 0 && model->pieces[first_piece].shape == WRECK_PIECE_LOG ? "log" : "box",
				first_piece >= 0 ? (double)(2.0f * model->pieces[first_piece].half_extents.x) : 0.0,
				first_piece >= 0 ? (double)(2.0f * model->pieces[first_piece].half_extents.y) : 0.0,
				first_piece >= 0 ? (double)(2.0f * model->pieces[first_piece].half_extents.z) : 0.0, (double)b3Body_GetMass(group->body),
				wrecks->terrain != NULL ? (double)(center.y - terrain_sample_height_meters(wrecks->terrain, center.x, center.z)) : 0.0,
				(double)b3Length(velocity), (double)b3Length(turning), touching[0], touching[1], touching[2], touching[3], (double)(-1000.0f * deepest));
		}
		{
			b3BodyId tile_bodies[6];
			int tile_count = roof_tiles_awake_bodies(building->tiles, tile_bodies, 6);

			for (int t = 0; t < tile_count; t++)
			{
				int touching[4] = { 0, 0, 0, 0 };
				float deepest = 0.0f;
				b3Vec3 place = b3ToVec3(b3Body_GetWorldCenter(tile_bodies[t]));

				describe_touching(model, tile_bodies[t], touching, &deepest);
				SDL_Log("Wrecks:   awake tile: at %.2f m over the ground, %.3f m/s, %.3f rad/s; touches the ground %d, standing pieces %d, "
					"loose pieces %d, other (tiles...) %d; deepest in %.1f mm", wrecks->terrain != NULL
						? (double)(place.y - terrain_sample_height_meters(wrecks->terrain, place.x, place.z)) : 0.0,
					(double)b3Length(b3Body_GetLinearVelocity(tile_bodies[t])), (double)b3Length(b3Body_GetAngularVelocity(tile_bodies[t])),
					touching[0], touching[1], touching[2], touching[3], (double)(-1000.0f * deepest));
			}
		}
		if (awake > 0)
		{
			SDL_Log("Wrecks: %s: of the awake groups %d are still (under 5 cm/s and 0.05 rad/s), the fastest %.3f m/s and %.3f rad/s; "
				"%d may not sleep at all; sleep threshold %.3f m/s", building->name, slow, (double)fastest, (double)fastest_turning, sleepless,
				(double)threshold);
		}
		SDL_Log("Wrecks: %s: busy %s (shock %d, bend %d, fire %d, support dirty %d, groups dirty %d, overloaded %d, cuts waiting %d), %d groups, "
			"%d loose, %d awake (%d pieces in them); plaster bits %d; tiles on the roof %d, loose %d (%d awake)",
			building->name, wreck_model_is_busy(model) ? "yes" : "no", model->any_shock, model->any_bend, model->any_fire, model->support_dirty,
			model->any_group_dirty, model->overloaded_count, model->pending_cut_count, groups, loose, awake, awake_pieces,
			plaster_left(building->plaster), roof_tiles_on_roof(building->tiles), roof_tiles_loose(building->tiles),
			roof_tiles_awake(building->tiles));
		{
			int frozen_bodies = 0;

			for (int g = 0; g < WRECK_PIECES_MAX; g++)
			{
				const wreck_group_t *group = &model->groups[g];

				frozen_bodies += group->used && !group->anchored && b3Body_IsValid(group->body) && b3Body_GetType(group->body) == b3_staticBody ? 1 : 0;
			}
			SDL_Log("Wrecks: %s: %s (%d of its %d loose groups static), %.0f%% of it standing, %s", building->name,
				!model->frozen ? "not frozen" : model->freeze_next < WRECK_PIECES_MAX ? "being frozen" : "frozen", frozen_bodies, loose,
				building->placed_mass > 0.0f ? 100.0 * (double)(wreck_model_standing_mass(model) / building->placed_mass) : 0.0,
				building->wet ? "in water" : "dry");
		}
	}
	SDL_Log("Wrecks: %d live buildings of %d at most, the remains of %d dead ones", wrecks_count(wrecks), WRECKS_MAX, wrecks->remains_count);
	SDL_Log("Wrecks: %d fragments, looks generation %d", wrecks->fragments != NULL ? wrecks->fragments->count : 0, wrecks->looks_generation);
}

#define LEVEL_MARGIN_METERS 0.6f        // the level ground goes this far past the pieces
#define LEVEL_SLOPE_METERS 3.0f         // then back to the ground round it over this much

void wrecks_remove(wrecks_t *wrecks, int number, objects_t *objects)
{
	if (number >= 0 && number < WRECKS_MAX && wrecks->buildings[number].used)
	{
		free_building(&wrecks->buildings[number], objects);
		wrecks->looks_generation++;
	}
}

int wrecks_place_level(wrecks_t *wrecks, b3WorldId world, objects_t *objects, terrain_t *terrain, water_t *water, const char *name, float x,
	float z, float yaw_radians)
{
	const float foot[3] = { x, terrain_sample_height_meters(terrain, x, z), z };
	int number = wrecks_place_at(wrecks, world, objects, terrain, name, foot, yaw_radians, 1.0f);

	// (put up once to know where it reaches, the ground levelled there,
	// then put up again on it: its pieces' objects made on the ground as
	// it is now)
	if (number >= 0)
	{
		wrecks_level_ground(wrecks, number, objects, terrain, water);
		wrecks_remove(wrecks, number, objects);
		number = wrecks_place_at(wrecks, world, objects, terrain, name, foot, yaw_radians, 1.0f);
	}
	return number;
}

void wrecks_level_ground(wrecks_t *wrecks, int number, objects_t *objects, terrain_t *terrain, water_t *water)
{
	const wrecks_building_t *building;
	const wreck_model_t *model;
	float cosine;
	float sine;
	float low[2] = { 1e9f, 1e9f };
	float high[2] = { -1e9f, -1e9f };
	float world_low[2] = { 1e9f, 1e9f };
	float world_high[2] = { -1e9f, -1e9f };
	float cell;
	int32_t bounds[4];
	int32_t level;
	int taken = 0;

	if (number < 0 || number >= WRECKS_MAX || !wrecks->buildings[number].used)
	{
		return;
	}
	building = &wrecks->buildings[number];
	model = building->model;
	cosine = SDL_cosf(building->yaw_radians);
	sine = SDL_sinf(building->yaw_radians);
	// Its pieces' reach in its own frame (turned back), each as far as it
	// goes any way
	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		float reach = piece->shape == WRECK_PIECE_LOG ? piece->half_length + SDL_max(piece->radius_start, piece->radius_end)
			: b3Length(piece->half_extents);
		// (a piece's place is kept from the model's origin)
		float dx = piece->local.p.x + model->origin.x - building->origin[0];
		float dz = piece->local.p.z + model->origin.z - building->origin[2];
		float local_x = cosine * dx - sine * dz;
		float local_z = sine * dx + cosine * dz;

		low[0] = SDL_min(low[0], local_x - reach);
		low[1] = SDL_min(low[1], local_z - reach);
		high[0] = SDL_max(high[0], local_x + reach);
		high[1] = SDL_max(high[1], local_z + reach);
	}
	if (model->piece_count == 0)
	{
		return;
	}
	for (int k = 0; k < 2; k++)
	{
		low[k] -= LEVEL_MARGIN_METERS;
		high[k] += LEVEL_MARGIN_METERS;
	}
	// The world's square round it all, the slope too
	for (int corner = 0; corner < 4; corner++)
	{
		float local_x = (corner & 1) ? high[0] + LEVEL_SLOPE_METERS : low[0] - LEVEL_SLOPE_METERS;
		float local_z = (corner & 2) ? high[1] + LEVEL_SLOPE_METERS : low[1] - LEVEL_SLOPE_METERS;
		float x = building->origin[0] + cosine * local_x + sine * local_z;
		float z = building->origin[2] - sine * local_x + cosine * local_z;

		world_low[0] = SDL_min(world_low[0], x);
		world_low[1] = SDL_min(world_low[1], z);
		world_high[0] = SDL_max(world_high[0], x);
		world_high[1] = SDL_max(world_high[1], z);
	}
	cell = terrain->cell_size_meters;
	bounds[0] = SDL_clamp((int32_t)SDL_floorf(world_low[0] / cell), 0, terrain->size - 1);
	bounds[1] = SDL_clamp((int32_t)SDL_floorf(world_low[1] / cell), 0, terrain->size - 1);
	bounds[2] = SDL_clamp((int32_t)SDL_ceilf(world_high[0] / cell), 0, terrain->size - 1);
	bounds[3] = SDL_clamp((int32_t)SDL_ceilf(world_high[1] / cell), 0, terrain->size - 1);
	level = (int32_t)SDL_lroundf(building->origin[1] * (float)TERRAIN_HEIGHT_UNITS_PER_METER);
	for (int32_t y = bounds[1]; y <= bounds[3]; y++)
	{
		for (int32_t x = bounds[0]; x <= bounds[2]; x++)
		{
			float dx = (float)x * cell - building->origin[0];
			float dz = (float)y * cell - building->origin[2];
			float local_x = cosine * dx - sine * dz;
			float local_z = sine * dx + cosine * dz;
			float out_x = SDL_max(SDL_max(low[0] - local_x, local_x - high[0]), 0.0f);
			float out_z = SDL_max(SDL_max(low[1] - local_z, local_z - high[1]), 0.0f);
			float keep = SDL_min(SDL_sqrtf(out_x * out_x + out_z * out_z) / LEVEL_SLOPE_METERS, 1.0f);
			int32_t index = terrain_index(terrain, x, y);

			// (level under it, then smoothly back to the ground as it was)
			keep = keep * keep * (3.0f - 2.0f * keep);
			terrain->heights[index] = (int32_t)((float)level + (float)(terrain->heights[index] - level) * keep);
		}
	}
	terrain_fix_layers(terrain, bounds[0], bounds[1], bounds[2], bounds[3]);
	terrain_mark_cells_changed(terrain, bounds[0], bounds[1], bounds[2], bounds[3]);
	terrain->shadow_dirty = true;
	if (water != NULL && water->depth != NULL)
	{
		water_wake_cells(water, bounds[0], bounds[1], bounds[2], bounds[3]);
	}
	// What stood where it is goes (not its own pieces: types made while the
	// game runs), from the last so the indices before stay
	for (int i = objects->instance_count - 1; i >= 0; i--)
	{
		const object_instance_t *object = &objects->instances[i];
		float dx;
		float dz;
		float local_x;
		float local_z;

		if (object->type < 0 || object->type >= objects->types.type_count || objects->types.types[object->type].procedural)
		{
			continue;
		}
		dx = object->x - building->origin[0];
		dz = object->z - building->origin[2];
		local_x = cosine * dx - sine * dz;
		local_z = sine * dx + cosine * dz;
		if (local_x > low[0] && local_x < high[0] && local_z > low[1] && local_z < high[1])
		{
			objects_kill(objects, i);
			taken++;
		}
	}
	SDL_Log("Wrecks: the ground under %s levelled at %.2f m (%d by %d cells), %d objects that stood there taken away", building->name,
		(double)building->origin[1], bounds[2] - bounds[0] + 1, bounds[3] - bounds[1] + 1, taken);
}
