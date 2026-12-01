// The world WreckingBall simulates: see wb_world.h

#include "wb_world.h"

#include <SDL3/SDL.h>
#include <stdio.h>

#include "stb_image.h"
#include "wb_ini.h"
#include "wb_tree.h"
#include "wb_plaster.h"
#include "wb_tiles.h"
#include "wreck_file.h"


float wb_world_terrain_half_size(void)
{
	return 0.5f * (float)WB_TERRAIN_CELLS * WB_TERRAIN_CELL_METERS;
}

float wb_world_terrain_height(const wb_world_t *world, float x, float z)
{
	float half = wb_world_terrain_half_size();
	float cell_x = (x + half) / WB_TERRAIN_CELL_METERS;
	float cell_z = (z + half) / WB_TERRAIN_CELL_METERS;
	int column;
	int row;
	float u;
	float v;
	const float *heights = world->terrain_heights;
	int stride = WB_TERRAIN_CELLS + 1;

	cell_x = SDL_clamp(cell_x, 0.0f, (float)WB_TERRAIN_CELLS - 0.001f);
	cell_z = SDL_clamp(cell_z, 0.0f, (float)WB_TERRAIN_CELLS - 0.001f);
	column = (int)cell_x;
	row = (int)cell_z;
	u = cell_x - (float)column;
	v = cell_z - (float)row;
	return (heights[row * stride + column] * (1.0f - u) + heights[row * stride + column + 1] * u) * (1.0f - v)
		+ (heights[(row + 1) * stride + column] * (1.0f - u) + heights[(row + 1) * stride + column + 1] * u) * v;
}

// The ground's body in the physics, made anew from its heights (a height
// field cannot be changed in place)
static void build_terrain_physics(wb_world_t *world)
{
	int count = WB_TERRAIN_CELLS + 1;
	float half = wb_world_terrain_half_size();
	float lowest = world->terrain_heights[0];
	float highest = world->terrain_heights[0];
	b3HeightFieldDef definition;
	b3BodyDef body_definition = b3DefaultBodyDef();
	b3ShapeDef shape_definition = b3DefaultShapeDef();

	if (B3_IS_NON_NULL(world->terrain_body))
	{
		b3DestroyBody(world->terrain_body);
		world->terrain_body = b3_nullBodyId;
	}
	if (world->terrain_field != NULL)
	{
		b3DestroyHeightField(world->terrain_field);
		world->terrain_field = NULL;
	}
	for (int i = 0; i < count * count; i++)
	{
		lowest = SDL_min(lowest, world->terrain_heights[i]);
		highest = SDL_max(highest, world->terrain_heights[i]);
	}
	SDL_zero(definition);
	definition.heights = world->terrain_heights;
	definition.scale = (b3Vec3){ WB_TERRAIN_CELL_METERS, 1.0f, WB_TERRAIN_CELL_METERS };
	definition.countX = count;
	definition.countZ = count;
	definition.globalMinimumHeight = lowest - 1.0f;
	definition.globalMaximumHeight = highest + 1.0f;
	world->terrain_field = b3CreateHeightField(&definition);
	if (world->terrain_field == NULL)
	{
		SDL_Log("World: the ground's height field could not be made");
		return;
	}
	body_definition.type = b3_staticBody;
	body_definition.position = (b3Vec3){ -half, 0.0f, -half };
	world->terrain_body = b3CreateBody(world->world, &body_definition);
	shape_definition.baseMaterial.friction = 0.8f;
	b3CreateHeightFieldShape(world->terrain_body, &shape_definition, world->terrain_field);
}

static void make_terrain(wb_world_t *world)
{
	int count = WB_TERRAIN_CELLS + 1;

	// Flat to begin with (shaped with wb_world_sculpt)
	for (int i = 0; i < count * count; i++)
	{
		world->terrain_heights[i] = 0.0f;
	}
	world->terrain_body = b3_nullBodyId;
	build_terrain_physics(world);
}

void wb_world_sculpt(wb_world_t *world, float x, float z, float radius, float meters)
{
	int count = WB_TERRAIN_CELLS + 1;
	float half = wb_world_terrain_half_size();
	int first_column = (int)SDL_floorf((x - radius + half) / WB_TERRAIN_CELL_METERS);
	int last_column = (int)SDL_ceilf((x + radius + half) / WB_TERRAIN_CELL_METERS);
	int first_row = (int)SDL_floorf((z - radius + half) / WB_TERRAIN_CELL_METERS);
	int last_row = (int)SDL_ceilf((z + radius + half) / WB_TERRAIN_CELL_METERS);

	for (int row = SDL_max(first_row, 0); row <= SDL_min(last_row, count - 1); row++)
	{
		for (int column = SDL_max(first_column, 0); column <= SDL_min(last_column, count - 1); column++)
		{
			float offset_x = (float)column * WB_TERRAIN_CELL_METERS - half - x;
			float offset_z = (float)row * WB_TERRAIN_CELL_METERS - half - z;
			float distance = SDL_sqrtf(offset_x * offset_x + offset_z * offset_z) / radius;
			float weight;
			float *height = &world->terrain_heights[row * count + column];

			if (distance >= 1.0f)
			{
				continue;
			}
			// (most in the middle, none at the edge: a cosine bump)
			weight = 0.5f + 0.5f * SDL_cosf(distance * SDL_PI_F);
			*height = SDL_clamp(*height + meters * weight, -WB_TERRAIN_DEPTH_MAX, WB_TERRAIN_HEIGHT_MAX);
		}
	}
}

void wb_world_terrain_changed(wb_world_t *world)
{
	build_terrain_physics(world);
	shallow_water_set_floor(&world->water, world->terrain_heights);
}

// The model's numbers; the engine's own sections of the same file (how
// Potop draws the pieces) are not ours
bool wb_world_set_setting(void *user, const char *section, const char *key, const char *value)
{
	wb_world_t *world = user;

	// (ours: how soft what trees alone fall on is)
	if (SDL_strcmp(section, "trees") == 0 && SDL_strcmp(key, "fallen_seconds") == 0)
	{
		world->tree_fallen_seconds = (float)SDL_atof(value);
		return true;
	}
	if (SDL_strcmp(section, "trees") == 0 && SDL_strcmp(key, "fallen_volume") == 0)
	{
		world->tree_fallen_volume = (float)SDL_atof(value);
		return true;
	}
	if (SDL_strcmp(section, "trees") == 0 && (SDL_strcmp(key, "landing_softness") == 0 || SDL_strcmp(key, "self_softness") == 0))
	{
		float softness = (float)SDL_atof(value);

		softness = softness < 0.0f ? 0.0f : (softness > 1.0f ? 1.0f : softness);
		if (SDL_strcmp(key, "landing_softness") == 0)
		{
			world->tree_landing_softness = softness;
		}
		else
		{
			world->tree_self_softness = softness;
		}
		return true;
	}
	if (SDL_strcmp(section, "plaster") == 0)
	{
		float number = (float)SDL_atof(value);

		if (SDL_strcmp(key, "cell_size") == 0)
		{
			world->plaster_cell_size = number > 0.02f ? number : 0.02f;
		}
		else if (SDL_strcmp(key, "crack_meters") == 0)
		{
			world->plaster_crack_meters = number;
		}
		else if (SDL_strcmp(key, "blast_reach") == 0)
		{
			world->plaster_blast_reach = number;
		}
		else if (SDL_strcmp(key, "hole_scale") == 0)
		{
			world->plaster_hole_scale = number;
		}
		else if (SDL_strcmp(key, "fire_reach") == 0)
		{
			world->plaster_fire_reach = number;
		}
		else if (SDL_strcmp(key, "texture_meters") == 0)
		{
			world->plaster_texture_meters = number > 0.05f ? number : 0.05f;
		}
		else
		{
			return false;
		}
		return true;
	}
	if (SDL_strcmp(section, "tiles") == 0)
	{
		float number = (float)SDL_atof(value);

		if (SDL_strcmp(key, "texture_meters") == 0)
		{
			world->tiles_texture_meters = number > 0.05f ? number : 0.05f;
		}
		else if (SDL_strcmp(key, "blast_reach") == 0)
		{
			world->tiles_blast_reach = number;
		}
		else if (SDL_strcmp(key, "hole_scale") == 0)
		{
			world->tiles_hole_scale = number;
		}
		else if (SDL_strcmp(key, "shatter_speed") == 0)
		{
			world->tiles_shatter_speed = number;
		}
		else if (SDL_strcmp(key, "moved_meters") == 0)
		{
			world->tiles_moved_meters = number;
		}
		else if (SDL_strcmp(key, "loose_most") == 0)
		{
			world->tiles_loose_most = (int)number;
		}
		else if (SDL_strcmp(key, "linger_seconds") == 0)
		{
			world->tiles_linger_seconds = number;
		}
		else
		{
			return false;
		}
		return true;
	}
	if (SDL_strcmp(section, "looks") == 0 && SDL_strcmp(key, "wood_texture_meters") == 0)
	{
		float meters = (float)SDL_atof(value);

		world->wood_texture_meters = meters > 0.05f ? meters : 0.05f;
		return true;
	}
	if (SDL_strcmp(section, "looks") == 0 && SDL_strcmp(key, "debris_seconds") == 0)
	{
		world->debris_seconds = (float)SDL_atof(value);
		return true;
	}
	if (SDL_strcmp(section, "looks") == 0 || SDL_strcmp(section, "cuts") == 0 || SDL_strcmp(section, "interface") == 0)
	{
		return true;
	}
	return wreck_settings_set(&world->settings, section, key, value);
}

bool wb_world_create(wb_world_t *world, const char *settings_path)
{
	b3WorldDef definition = b3DefaultWorldDef();

	// (pieces put up a little in one another, as a casator cabin's logs are,
	// each sunk into the one under it and crossing at the corners, part
	// slowly once their links are gone, not springing apart at Box3D's 3 m/s)
	definition.contactSpeed = WB_CONTACT_SPEED;
	SDL_zerop(world);
	wreck_settings_default(&world->settings);
	world->tree_landing_softness = -1.0f;
	world->tree_self_softness = -1.0f;
	world->debris_seconds = 20.0f;
	world->wood_texture_meters = 1.0f;
	world->tree_fallen_seconds = 20.0f;
	world->tree_fallen_volume = 0.3f;
	world->plaster_cell_size = 0.2f;
	world->plaster_crack_meters = 0.01f;
	world->plaster_blast_reach = 2.5f;
	world->plaster_hole_scale = 1.3f;
	world->plaster_fire_reach = 0.5f;
	world->plaster_texture_meters = 2.6f;
	world->plaster_shard_color = 0xe6e0d4u;
	world->tiles_texture_meters = 0.6f;
	world->tiles_blast_reach = 3.0f;
	world->tiles_hole_scale = 1.4f;
	world->tiles_shatter_speed = 3.0f;
	world->tiles_moved_meters = 0.03f;
	world->tiles_loose_most = 0;
	world->tiles_linger_seconds = 3.0f;
	world->tiles_shard_color = 0xa8502eu;
	if (settings_path != NULL && !wb_ini_parse_file(settings_path, wb_world_set_setting, world))
	{
		SDL_Log("World: no %s, the model's own numbers", settings_path);
	}
	// (and one's own changes over them, if any: wb_ini_local_path)
	if (settings_path != NULL)
	{
		char local_path[300];

		wb_ini_local_path(settings_path, local_path, sizeof(local_path));
		if (wb_ini_parse_file(local_path, wb_world_set_setting, world))
		{
			SDL_Log("World: %s over it", local_path);
		}
	}
	definition.gravity = (b3Vec3){ 0.0f, -9.81f, 0.0f };
	definition.hitEventThreshold = world->settings.hit_speed;
	world->world = b3CreateWorld(&definition);
	make_terrain(world);
	if (!shallow_water_create(&world->water, world->terrain_heights, WB_TERRAIN_CELLS, WB_TERRAIN_CELL_METERS, -wb_world_terrain_half_size(),
		-wb_world_terrain_half_size()))
	{
		return false;
	}
	return true;
}

static void clear_balls(wb_world_t *world)
{
	for (int i = 0; i < WB_BALLS_MAX; i++)
	{
		wb_ball_t *ball = &world->balls[i];

		if (!ball->used)
		{
			continue;
		}
		for (int b = 0; b < WB_BUILDINGS_MAX; b++)
		{
			if (world->buildings[b].used)
			{
				wreck_model_remove_projectile(world->buildings[b].model, ball->body);
			}
		}
		b3DestroyBody(ball->body);
		ball->used = false;
	}
}

static void free_building(wb_building_t *building)
{
	wb_plaster_free(building->plaster);
	building->plaster = NULL;
	wb_tiles_free(building->tiles);
	building->tiles = NULL;
	SDL_free(building->lying_seconds);
	building->lying_seconds = NULL;
	SDL_free(building->skin_vertices);
	SDL_free(building->skin_indices);
	SDL_free(building->skin_anchors);
	building->skin_anchors = NULL;
	for (int m = 0; m < WB_SKIN_MATERIALS_MAX; m++)
	{
		stbi_image_free(building->skin_pictures[m]);
	}
	building->skin_vertices = NULL;
	building->skin_indices = NULL;
	building->skin_vertex_count = 0;
	SDL_memset(building->skin_pictures, 0, sizeof(building->skin_pictures));
	SDL_free(building->leaves);
	building->leaves = NULL;
	building->leaf_count = 0;
	if (building->model != NULL)
	{
		wreck_model_destroy(building->model);
		SDL_free(building->model);
		building->model = NULL;
	}
	building->used = false;
}

void wb_world_clear(wb_world_t *world)
{
	clear_balls(world);
	SDL_memset(world->charges, 0, sizeof(world->charges));
	SDL_memset(world->fellings, 0, sizeof(world->fellings));
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		free_building(&world->buildings[b]);
	}
}

void wb_world_destroy(wb_world_t *world)
{
	wb_world_clear(world);
	if (B3_IS_NON_NULL(world->world))
	{
		b3DestroyWorld(world->world);
	}
	if (world->terrain_field != NULL)
	{
		b3DestroyHeightField(world->terrain_field);
	}
	shallow_water_destroy(&world->water);
	SDL_zerop(world);
}

// ---------------------------------------------------------------------------
// Reading a building

static void measure_building(wb_building_t *building)
{
	const wreck_model_t *model = building->model;

	for (int k = 0; k < 3; k++)
	{
		building->minimum[k] = 1e9f;
		building->maximum[k] = -1e9f;
	}
	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		float reach = piece->shape == WRECK_PIECE_LOG ? SDL_max(piece->radius, piece->half_length) : b3Length(piece->half_extents);
		const float center[3] = { piece->local.p.x, piece->local.p.y, piece->local.p.z };

		for (int k = 0; k < 3; k++)
		{
			building->minimum[k] = SDL_min(building->minimum[k], center[k] - reach);
			building->maximum[k] = SDL_max(building->maximum[k], center[k] + reach);
		}
	}
}

// A free building slot with an empty model in it; NULL when all are used
static wb_building_t *start_building(wb_world_t *world, int *number)
{
	wb_building_t *building = NULL;

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		if (!world->buildings[b].used)
		{
			building = &world->buildings[b];
			*number = b;
			break;
		}
	}
	if (building == NULL)
	{
		SDL_Log("World: there are %d buildings already", WB_BUILDINGS_MAX);
		return NULL;
	}
	SDL_zerop(building);
	building->model = SDL_calloc(1, sizeof(*building->model));
	if (building->model == NULL)
	{
		return NULL;
	}
	wreck_model_create(building->model, world->world, &world->settings);
	building->used = true;
	return building;
}

// A building's model done: its bodies made, its box measured, the balls
// in the air known to it
static void finish_building(wb_world_t *world, wb_building_t *building)
{
	// (a tree, grown or from a file with leaves, falls on softer ground
	// than a house's stones: its crown and the soil take the landing; and
	// its branches, springy, give under the trunk that falls on them)
	if (building->leaves != NULL && world->tree_landing_softness >= 0.0f)
	{
		building->model->settings.landing_softness = world->tree_landing_softness;
	}
	if (building->leaves != NULL && world->tree_self_softness >= 0.0f)
	{
		building->model->settings.self_softness = world->tree_self_softness;
	}
	wreck_model_finish(building->model);
	measure_building(building);
	for (int i = 0; i < WB_BALLS_MAX; i++)
	{
		if (world->balls[i].used)
		{
			wreck_model_add_projectile(building->model, world->balls[i].body, world->balls[i].radius);
		}
	}
}

wreck_model_t *wb_world_begin_building(wb_world_t *world, const char *path, int *number)
{
	wb_building_t *building = start_building(world, number);

	if (building == NULL)
	{
		return NULL;
	}
	SDL_strlcpy(building->path, path, sizeof(building->path));
	return building->model;
}

void wb_world_end_building(wb_world_t *world, int number)
{
	wb_building_t *building = &world->buildings[number];

	if (building->model->piece_count == 0)
	{
		free_building(building);
		return;
	}
	finish_building(world, building);
}

void wb_world_plaster_building(wb_world_t *world, int number, const wreck_file_plaster_t *panels, int count)
{
	wb_building_t *building;

	if (number < 0 || number >= WB_BUILDINGS_MAX || !world->buildings[number].used)
	{
		return;
	}
	building = &world->buildings[number];
	wb_plaster_free(building->plaster);
	building->plaster = count > 0 ? wb_plaster_create(world, building->model, panels, count) : NULL;
}

void wb_world_tile_building(wb_world_t *world, int number, const wreck_file_plaster_t *panels, int count)
{
	wb_building_t *building;

	if (number < 0 || number >= WB_BUILDINGS_MAX || !world->buildings[number].used)
	{
		return;
	}
	building = &world->buildings[number];
	wb_tiles_free(building->tiles);
	building->tiles = count > 0 ? wb_tiles_create(world, building->model, panels, count) : NULL;
}

void wb_world_remove_building(wb_world_t *world, int number)
{
	if (number < 0 || number >= WB_BUILDINGS_MAX || !world->buildings[number].used)
	{
		return;
	}
	// (the balls forget it first: their bodies are known to it)
	for (int i = 0; i < WB_BALLS_MAX; i++)
	{
		if (world->balls[i].used)
		{
			wreck_model_remove_projectile(world->buildings[number].model, world->balls[i].body);
		}
	}
	// (and the charges on it)
	for (int i = 0; i < WB_CHARGES_MAX; i++)
	{
		if (world->charges[i].used && world->charges[i].building == number)
		{
			world->charges[i].used = false;
		}
	}
	free_building(&world->buildings[number]);
}

int wb_world_add_tree(wb_world_t *world, float x, float z, uint32_t seed)
{
	int number = -1;
	wb_building_t *building = start_building(world, &number);

	if (building == NULL)
	{
		return -1;
	}
	SDL_snprintf(building->path, sizeof(building->path), "tree:%u", (unsigned int)seed);
	building->x = x;
	building->z = z;
	building->leaves = SDL_malloc(sizeof(wb_leaf_t) * WB_TREE_LEAVES_MAX);
	if (building->leaves == NULL)
	{
		free_building(building);
		return -1;
	}
	wb_tree_build(building->model, x, wb_world_terrain_height(world, x, z), z, seed, building->leaves, &building->leaf_count);
	finish_building(world, building);
	SDL_Log("World: a tree (%u) at (%.1f, %.1f): %d pieces, %d links", (unsigned int)seed, (double)x, (double)z, building->model->piece_count,
		building->model->link_count);
	return number;
}

#define FILE_LEAVES_MAX 4096

// A file's leaves (a tree's), each held in the frame of its piece (read
// before the model is finished: the pieces' frames are still the world's)
static void read_leaves(wb_building_t *building, const char *path, const float origin[3], const float turn[4])
{
	wreck_file_leaf_t *read = SDL_malloc(sizeof(wreck_file_leaf_t) * FILE_LEAVES_MAX);
	int count = read != NULL ? wreck_file_read_leaves(path, origin, turn, read, FILE_LEAVES_MAX) : 0;

	if (count > 0)
	{
		building->leaves = SDL_malloc(sizeof(wb_leaf_t) * (size_t)count);
	}
	for (int i = 0; i < count && building->leaves != NULL; i++)
	{
		const wreck_file_leaf_t *from = &read[i];
		wb_leaf_t *leaf = &building->leaves[building->leaf_count];
		const wreck_piece_t *piece;
		b3Quat back;
		b3Vec3 local;
		uint32_t hash = (uint32_t)i * 2654435761u;
		b3Quat spin;

		if (from->piece < 0 || from->piece >= building->model->piece_count)
		{
			continue;
		}
		piece = &building->model->pieces[from->piece];
		back = b3Conjugate(piece->local.q);
		local = b3RotateVector(back, b3Sub((b3Vec3){ from->position[0], from->position[1], from->position[2] }, piece->local.p));
		spin = b3NormalizeQuat((b3Quat){ { (float)(hash & 0xff) / 255.0f - 0.5f, (float)((hash >> 8) & 0xff) / 255.0f - 0.5f,
			(float)((hash >> 16) & 0xff) / 255.0f - 0.5f }, 1.0f });
		leaf->piece = from->piece;
		leaf->offset[0] = local.x;
		leaf->offset[1] = local.y;
		leaf->offset[2] = local.z;
		leaf->rotation[0] = spin.v.x;
		leaf->rotation[1] = spin.v.y;
		leaf->rotation[2] = spin.v.z;
		leaf->rotation[3] = spin.s;
		leaf->size = from->size;
		leaf->color = from->color;
		building->leaf_count++;
	}
	SDL_free(read);
}

// How far a point is from a piece's long axis (its middle if it is not
// long), in the building's frame
static float distance_to_piece(const wreck_piece_t *piece, const float point[3])
{
	b3Vec3 local = b3InvTransformPoint(piece->local, (b3Vec3){ point[0], point[1], point[2] });
	b3Vec3 nearest;

	// (a log: to its line, end to end; a box: to the box itself, so that a
	// board cut off-middle, as a burnt slice cuts it, gives each part what
	// lies in it, not what lies nearer its middle)
	if (piece->shape == WRECK_PIECE_LOG)
	{
		nearest = (b3Vec3){ SDL_clamp(local.x, -piece->half_length, piece->half_length), 0.0f, 0.0f };
	}
	else
	{
		nearest.x = SDL_clamp(local.x, -piece->half_extents.x, piece->half_extents.x);
		nearest.y = SDL_clamp(local.y, -piece->half_extents.y, piece->half_extents.y);
		nearest.z = SDL_clamp(local.z, -piece->half_extents.z, piece->half_extents.z);
	}
	return b3Length(b3Sub(local, nearest));
}

// The mesh beside a building's file (NAME.wmesh: tools/plant_grow.c's
// write_wmesh), placed as its pieces are, and its pictures
static void read_skin(wb_building_t *building, const char *path, const float origin[3], const float turn[4])
{
	char mesh_path[300];
	char picture_path[400];
	char names[WB_SKIN_MATERIALS_MAX][128];
	char magic[4];
	uint32_t header[2];
	uint32_t index_counts[WB_SKIN_MATERIALS_MAX];
	uint32_t material_count = 2;
	const char *dot = SDL_strrchr(path, '.');
	const char *slash = SDL_strrchr(path, '/');
	int folder_length = slash != NULL ? (int)(slash - path) + 1 : 0;
	b3Quat rotation = { { turn[0], turn[1], turn[2] }, turn[3] };
	FILE *file;
	bool read = false;

	SDL_snprintf(mesh_path, sizeof(mesh_path), "%.*s.wmesh", dot != NULL ? (int)(dot - path) : (int)SDL_strlen(path), path);
	file = fopen(mesh_path, "rb");
	if (file == NULL)
	{
		return;
	}
	// (versions 1 and 2: two materials, their counts then their pictures;
	// 3: how many, then each one's count and picture)
	if (fread(magic, 1, 4, file) == 4 && SDL_memcmp(magic, "WMSH", 4) == 0 && fread(header, sizeof(uint32_t), 2, file) == 2 && header[0] >= 1
		&& header[0] <= 3)
	{
		if (header[0] < 3)
		{
			read = fread(index_counts, sizeof(uint32_t), 2, file) == 2 && fread(names, 128, 2, file) == 2;
		}
		else
		{
			read = fread(&material_count, sizeof(uint32_t), 1, file) == 1 && material_count >= 1 && material_count <= WB_SKIN_MATERIALS_MAX;
			for (uint32_t m = 0; m < material_count && read; m++)
			{
				read = fread(&index_counts[m], sizeof(uint32_t), 1, file) == 1 && fread(names[m], 1, 128, file) == 128;
			}
		}
	}
	if (read)
	{
		size_t index_total = 0;
		// (version 1's vertices had no partner)
		size_t vertex_size = header[0] == 1 ? sizeof(wb_skin_vertex_t) - sizeof(uint32_t) : sizeof(wb_skin_vertex_t);

		for (uint32_t m = 0; m < material_count; m++)
		{
			names[m][127] = '\0';
			index_total += index_counts[m];
		}
		building->skin_vertices = SDL_malloc(sizeof(wb_skin_vertex_t) * header[1]);
		building->skin_indices = SDL_malloc(sizeof(uint32_t) * index_total);
		read = building->skin_vertices != NULL && building->skin_indices != NULL;
		for (uint32_t v = 0; v < header[1] && read; v++)
		{
			building->skin_vertices[v].partner = WB_SKIN_NONE;
			read = fread(&building->skin_vertices[v], vertex_size, 1, file) == 1;
		}
		read = read && fread(building->skin_indices, sizeof(uint32_t), index_total, file) == index_total;
	}
	fclose(file);
	for (uint32_t m = 0; m < material_count && read; m++)
	{
		int channels = 0;

		SDL_snprintf(picture_path, sizeof(picture_path), "%.*s%s", folder_length, path, names[m]);
		building->skin_pictures[m] = stbi_load(picture_path, &building->skin_picture_sizes[m][0], &building->skin_picture_sizes[m][1], &channels, 4);
		if (building->skin_pictures[m] == NULL)
		{
			SDL_Log("World: no picture %s for %s", picture_path, mesh_path);
			read = false;
		}
	}
	if (!read)
	{
		SDL_Log("World: %s could not be read", mesh_path);
		SDL_free(building->skin_vertices);
		SDL_free(building->skin_indices);
		for (int m = 0; m < WB_SKIN_MATERIALS_MAX; m++)
		{
			stbi_image_free(building->skin_pictures[m]);
			building->skin_pictures[m] = NULL;
		}
		building->skin_vertices = NULL;
		building->skin_indices = NULL;
		return;
	}
	building->skin_vertex_count = (int)header[1];
	building->skin_vertex_capacity = (int)header[1];
	building->skin_material_count = (int)material_count;
	for (uint32_t m = 0; m < material_count; m++)
	{
		building->skin_index_counts[m] = index_counts[m];
	}
	// (into the building's frame as put up: turned, moved; a vertex of a
	// piece the file does not have to the first)
	for (int v = 0; v < building->skin_vertex_count; v++)
	{
		wb_skin_vertex_t *vertex = &building->skin_vertices[v];
		b3Vec3 place = b3RotateVector(rotation, (b3Vec3){ vertex->position[0], vertex->position[1], vertex->position[2] });
		b3Vec3 normal = b3RotateVector(rotation, (b3Vec3){ vertex->normal[0], vertex->normal[1], vertex->normal[2] });

		vertex->position[0] = place.x + origin[0];
		vertex->position[1] = place.y + origin[1];
		vertex->position[2] = place.z + origin[2];
		vertex->normal[0] = normal.x;
		vertex->normal[1] = normal.y;
		vertex->normal[2] = normal.z;
		if (vertex->piece >= (uint32_t)building->model->piece_count && vertex->piece != WB_SKIN_STILL)
		{
			vertex->piece = 0;
		}
		if (vertex->partner != WB_SKIN_NONE && vertex->partner >= (uint32_t)building->model->piece_count)
		{
			vertex->partner = WB_SKIN_NONE;
		}
	}
	// Where each vertex is bound again by (pieces cut): the foliage's by
	// its card's middle (the corners its triangles share, joined), so a
	// card goes whole with one piece
	building->skin_anchors = SDL_malloc(sizeof(float) * 3 * (size_t)building->skin_vertex_count);
	{
		int *parents = SDL_malloc(sizeof(int) * (size_t)building->skin_vertex_count);
		float (*sums)[4] = SDL_calloc((size_t)building->skin_vertex_count, sizeof(float) * 4);
		const uint32_t *foliage = building->skin_indices + index_counts[0];
		uint32_t foliage_count = header[0] < 3 ? index_counts[1] : 0;

		for (int v = 0; v < building->skin_vertex_count && building->skin_anchors != NULL; v++)
		{
			SDL_memcpy(building->skin_anchors[v], building->skin_vertices[v].position, sizeof(float) * 3);
		}
		if (parents != NULL && sums != NULL && building->skin_anchors != NULL)
		{
			for (int v = 0; v < building->skin_vertex_count; v++)
			{
				parents[v] = v;
			}
			for (uint32_t i = 0; i + 2 < foliage_count; i += 3)
			{
				int roots[3];

				for (int c = 0; c < 3; c++)
				{
					int v = (int)foliage[i + (uint32_t)c];

					while (parents[v] != v)
					{
						v = parents[v] = parents[parents[v]];
					}
					roots[c] = v;
				}
				parents[roots[1]] = roots[0];
				parents[roots[2]] = roots[0];
			}
			for (int pass = 0; pass < 2; pass++)
			{
				for (uint32_t i = 0; i < foliage_count; i++)
				{
					int v = (int)foliage[i];
					int root = v;

					while (parents[root] != root)
					{
						root = parents[root];
					}
					for (int k = 0; k < 3 && pass == 0; k++)
					{
						sums[root][k] += building->skin_vertices[v].position[k];
					}
					if (pass == 0)
					{
						sums[root][3] += 1.0f;
					}
					for (int k = 0; k < 3 && pass == 1; k++)
					{
						building->skin_anchors[v][k] = sums[root][k] / sums[root][3];
					}
				}
			}
		}
		SDL_free(parents);
		SDL_free(sums);
	}
	building->skin_pieces_bound = building->model->piece_count;
	SDL_Log("World: %s: %d vertices, %d materials", mesh_path, building->skin_vertex_count, building->skin_material_count);
}

void wb_world_release_skin_pictures(wb_world_t *world, int number)
{
	wb_building_t *building = &world->buildings[number];

	for (int m = 0; m < WB_SKIN_MATERIALS_MAX; m++)
	{
		stbi_image_free(building->skin_pictures[m]);
		building->skin_pictures[m] = NULL;
	}
}

static uint32_t index_total_of(const wb_building_t *building)
{
	uint32_t total = 0;

	for (int m = 0; m < building->skin_material_count; m++)
	{
		total += building->skin_index_counts[m];
	}
	return total;
}

// Whether piece cut is a part cut off piece whole: lying along the same
// line (a piece is cut across its length)
static bool cut_from(const wreck_piece_t *whole, const wreck_piece_t *cut)
{
	b3Vec3 whole_axis = b3RotateVector(whole->local.q, (b3Vec3){ 1.0f, 0.0f, 0.0f });
	b3Vec3 cut_axis = b3RotateVector(cut->local.q, (b3Vec3){ 1.0f, 0.0f, 0.0f });
	b3Vec3 apart = b3Sub(cut->local.p, whole->local.p);
	b3Vec3 off_line = b3Sub(apart, b3MulSV(b3Dot(apart, whole_axis), whole_axis));
	float radius = whole->shape == WRECK_PIECE_LOG ? whole->radius : SDL_min(whole->half_extents.y, whole->half_extents.z);

	return whole->shape == cut->shape && whole->material == cut->material && SDL_fabsf(b3Dot(whole_axis, cut_axis)) > 0.98f
		&& b3Length(off_line) < SDL_max(0.5f * radius, 0.02f);
}

// A vertex more for a building's mesh (its anchor its own place); its
// index, -1 out of memory
static int add_skin_vertex(wb_building_t *building, const wb_skin_vertex_t *vertex)
{
	if (building->skin_vertex_count == building->skin_vertex_capacity)
	{
		int capacity = SDL_max(1024, building->skin_vertex_capacity * 2);
		wb_skin_vertex_t *vertices = SDL_realloc(building->skin_vertices, sizeof(wb_skin_vertex_t) * (size_t)capacity);
		float (*anchors)[3] = vertices != NULL ? SDL_realloc(building->skin_anchors, sizeof(float) * 3 * (size_t)capacity) : NULL;

		if (vertices != NULL)
		{
			building->skin_vertices = vertices;
		}
		if (anchors == NULL)
		{
			return -1;
		}
		building->skin_anchors = anchors;
		building->skin_vertex_capacity = capacity;
	}
	building->skin_vertices[building->skin_vertex_count] = *vertex;
	SDL_memcpy(building->skin_anchors[building->skin_vertex_count], vertex->position, sizeof(float) * 3);
	return building->skin_vertex_count++;
}

// A vertex as held by a piece: itself if it is, else a copy that is
static int vertex_held_by(wb_building_t *building, int vertex, uint32_t piece)
{
	wb_skin_vertex_t copy;

	if (building->skin_vertices[vertex].piece == piece)
	{
		return vertex;
	}
	copy = building->skin_vertices[vertex];
	copy.piece = piece;
	return add_skin_vertex(building, &copy);
}

// Where a cut between two parts of one piece is: along the line both lie
// on (axis, in the building's frame), the middle between their facing ends;
// whether first lies on the lower side of it
static void cut_between(const wreck_piece_t *first, const wreck_piece_t *second, b3Vec3 *axis, float *place, bool *first_lower)
{
	float first_middle;
	float second_middle;
	float first_half = first->shape == WRECK_PIECE_LOG ? first->half_length : first->half_extents.x;
	float second_half = second->shape == WRECK_PIECE_LOG ? second->half_length : second->half_extents.x;

	*axis = b3RotateVector(first->local.q, (b3Vec3){ 1.0f, 0.0f, 0.0f });
	first_middle = b3Dot(first->local.p, *axis);
	second_middle = b3Dot(second->local.p, *axis);
	*first_lower = first_middle < second_middle;
	*place = *first_lower ? 0.5f * ((first_middle + first_half) + (second_middle - second_half))
		: 0.5f * ((first_middle - first_half) + (second_middle + second_half));
}

// The mesh's triangles whose corners went to two parts of a cut piece, cut
// in two along the cut (each side's corners, and new ones on the cut, with
// their part); a triangle across anything else is left out
static void clip_skin_at_cuts(wb_building_t *building)
{
	const wreck_model_t *model = building->model;
	uint32_t total = index_total_of(building);
	uint32_t *indices = SDL_malloc(sizeof(uint32_t) * (size_t)(total * 3 + 3));
	uint32_t capacity = total * 3 + 3;
	uint32_t count = 0;
	uint32_t first = 0;

	if (indices == NULL)
	{
		return;
	}
	for (int m = 0; m < building->skin_material_count; m++)
	{
		uint32_t material_start = count;

		for (uint32_t i = first; i + 2 < first + building->skin_index_counts[m]; i += 3)
		{
			int corner[3] = { (int)building->skin_indices[i], (int)building->skin_indices[i + 1], (int)building->skin_indices[i + 2] };
			uint32_t piece_a = building->skin_vertices[corner[0]].piece;
			uint32_t piece_b = piece_a;
			int polygons[2][5];
			int sizes[2] = { 0, 0 };
			float sides[3];
			b3Vec3 axis;
			float place;
			bool a_lower;
			bool across = true;

			for (int k = 1; k < 3; k++)
			{
				uint32_t piece = building->skin_vertices[corner[k]].piece;

				if (piece != piece_a && piece_b == piece_a)
				{
					piece_b = piece;
				}
				else if (piece != piece_a && piece != piece_b)
				{
					across = false;
				}
			}
			if (count + 12 > capacity)
			{
				uint32_t *grown = SDL_realloc(indices, sizeof(uint32_t) * (size_t)(capacity * 2));

				if (grown == NULL)
				{
					SDL_free(indices);
					return;
				}
				indices = grown;
				capacity *= 2;
			}
			if (piece_a == piece_b)
			{
				indices[count++] = (uint32_t)corner[0];
				indices[count++] = (uint32_t)corner[1];
				indices[count++] = (uint32_t)corner[2];
				continue;
			}
			if (!across || piece_a == WB_SKIN_STILL || piece_b == WB_SKIN_STILL || !cut_from(&model->pieces[piece_a], &model->pieces[piece_b]))
			{
				// (not two parts of one piece: left out)
				continue;
			}
			cut_between(&model->pieces[piece_a], &model->pieces[piece_b], &axis, &place, &a_lower);
			for (int k = 0; k < 3; k++)
			{
				const float *at = building->skin_vertices[corner[k]].position;

				sides[k] = (at[0] * axis.x + at[1] * axis.y + at[2] * axis.z - place) * (a_lower ? 1.0f : -1.0f);
			}
			// (round its corners: each into the polygon of its side, the A
			// side's part a's, the other b's; where an edge crosses, the
			// point there into both)
			for (int k = 0; k < 3; k++)
			{
				int next = (k + 1) % 3;
				int side = sides[k] <= 0.0f ? 0 : 1;
				int held = vertex_held_by(building, corner[k], side == 0 ? piece_a : piece_b);

				if (held < 0)
				{
					SDL_free(indices);
					return;
				}
				polygons[side][sizes[side]++] = held;
				if ((sides[k] <= 0.0f) != (sides[next] <= 0.0f))
				{
					float t = sides[k] / (sides[k] - sides[next]);
					const wb_skin_vertex_t *from = &building->skin_vertices[corner[k]];
					const wb_skin_vertex_t *to = &building->skin_vertices[corner[next]];
					wb_skin_vertex_t middle = *from;
					float length;

					for (int c = 0; c < 3; c++)
					{
						middle.position[c] = from->position[c] + (to->position[c] - from->position[c]) * t;
						middle.normal[c] = from->normal[c] + (to->normal[c] - from->normal[c]) * t;
					}
					length = SDL_sqrtf(middle.normal[0] * middle.normal[0] + middle.normal[1] * middle.normal[1] + middle.normal[2] * middle.normal[2]);
					for (int c = 0; c < 3 && length > 1e-6f; c++)
					{
						middle.normal[c] /= length;
					}
					middle.uv[0] = from->uv[0] + (to->uv[0] - from->uv[0]) * t;
					middle.uv[1] = from->uv[1] + (to->uv[1] - from->uv[1]) * t;
					middle.piece = piece_a;
					polygons[0][sizes[0]++] = add_skin_vertex(building, &middle);
					middle.piece = piece_b;
					polygons[1][sizes[1]++] = add_skin_vertex(building, &middle);
					if (polygons[0][sizes[0] - 1] < 0 || polygons[1][sizes[1] - 1] < 0)
					{
						SDL_free(indices);
						return;
					}
				}
			}
			// (each side's polygon as a fan: the same way round)
			for (int side = 0; side < 2; side++)
			{
				for (int k = 1; k + 1 < sizes[side]; k++)
				{
					indices[count++] = (uint32_t)polygons[side][0];
					indices[count++] = (uint32_t)polygons[side][k];
					indices[count++] = (uint32_t)polygons[side][k + 1];
				}
			}
		}
		first += building->skin_index_counts[m];
		building->skin_index_counts[m] = count - material_start;
	}
	SDL_free(building->skin_indices);
	building->skin_indices = indices;
}

bool wb_world_rebind_skin(wb_world_t *world, int number)
{
	wb_building_t *building = &world->buildings[number];
	const wreck_model_t *model = building->model;
	bool changed = false;

	if (!building->used || building->skin_vertex_count == 0 || model->piece_count <= building->skin_pieces_bound)
	{
		return false;
	}
	if (building->skin_anchors == NULL)
	{
		return false;
	}
	for (int v = 0; v < building->skin_vertex_count; v++)
	{
		wb_skin_vertex_t *vertex = &building->skin_vertices[v];
		const wreck_piece_t *holder;
		float nearest;

		if (vertex->piece == WB_SKIN_STILL)
		{
			continue;
		}
		holder = &model->pieces[vertex->piece];
		nearest = distance_to_piece(holder, building->skin_anchors[v]);

		for (int p = building->skin_pieces_bound; p < model->piece_count; p++)
		{
			float apart;

			// (only to a part cut off the piece holding it: a thin piece
			// cut nearby is not nearer to the bark of a thick one than its
			// own)
			if (!cut_from(holder, &model->pieces[p]))
			{
				continue;
			}
			apart = distance_to_piece(&model->pieces[p], building->skin_anchors[v]);

			if (apart < nearest)
			{
				nearest = apart;
				vertex->piece = (uint32_t)p;
				changed = true;
			}
		}
	}
	// (a triangle now across the cut, its corners on both sides: cut in two
	// at the cut, each side with its piece)
	if (changed)
	{
		clip_skin_at_cuts(building);
	}
	building->skin_pieces_bound = model->piece_count;
	return changed;
}

int wb_world_add_building(wb_world_t *world, const char *path, float x, float z, float yaw_radians)
{
	int number = -1;
	wb_building_t *building;
	float origin[3];
	float turn[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
	int unread_lines = 0;

	if (SDL_strncmp(path, "tree:", 5) == 0)
	{
		return wb_world_add_tree(world, x, z, (uint32_t)SDL_strtoul(path + 5, NULL, 10));
	}
	building = start_building(world, &number);
	if (building == NULL)
	{
		return -1;
	}
	SDL_strlcpy(building->path, path, sizeof(building->path));
	building->x = x;
	building->z = z;
	building->yaw_radians = yaw_radians;
	// (its foot's middle on the ground there, turned round the vertical)
	origin[0] = x;
	origin[1] = wb_world_terrain_height(world, x, z);
	origin[2] = z;
	turn[1] = SDL_sinf(0.5f * yaw_radians);
	turn[3] = SDL_cosf(0.5f * yaw_radians);
	if (!wreck_file_read(path, building->model, origin, turn, &unread_lines) || building->model->piece_count == 0)
	{
		SDL_Log("World: no %s, or nothing in it", path);
		free_building(building);
		return -1;
	}
	read_leaves(building, path, origin, turn);
	read_skin(building, path, origin, turn);
	finish_building(world, building);
	{
		static wreck_file_plaster_t panels[WB_PLASTER_PANELS_MAX];
		int panel_count = wreck_file_read_plaster(path, origin, turn, panels, WB_PLASTER_PANELS_MAX);

		if (panel_count > 0)
		{
			building->plaster = wb_plaster_create(world, building->model, panels, panel_count);
		}
		panel_count = wreck_file_read_tiles(path, origin, turn, panels, WB_TILE_PANELS_MAX);
		if (panel_count > 0)
		{
			building->tiles = wb_tiles_create(world, building->model, panels, panel_count);
		}
	}
	SDL_Log("World: %s at (%.1f, %.1f): %d pieces, %d links", path, (double)x, (double)z, building->model->piece_count,
		building->model->link_count);
	if (unread_lines > 0)
	{
		SDL_Log("World: %s: %d lines I could not read", path, unread_lines);
	}
	return number;
}

#define APART_METERS 1.0f             // kept between buildings, and from the ground's edge

// Whether a box (on the ground, x and z) would stand in a building other than
// one, or off the ground
static bool box_taken(const wb_world_t *world, int skipped, float minimum_x, float maximum_x, float minimum_z, float maximum_z)
{
	float half = wb_world_terrain_half_size() - APART_METERS;

	if (minimum_x < -half || maximum_x > half || minimum_z < -half || maximum_z > half)
	{
		return true;
	}
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *other = &world->buildings[b];

		if (b == skipped || !other->used)
		{
			continue;
		}
		if (minimum_x < other->maximum[0] + APART_METERS && maximum_x > other->minimum[0] - APART_METERS
			&& minimum_z < other->maximum[2] + APART_METERS && maximum_z > other->minimum[2] - APART_METERS)
		{
			return true;
		}
	}
	return false;
}

int wb_world_add_building_apart(wb_world_t *world, const char *path, float x, float z, float yaw_radians)
{
	int number = wb_world_add_building(world, path, x, z, yaw_radians);
	const wb_building_t *building;
	float reach;

	if (number < 0)
	{
		return number;
	}
	building = &world->buildings[number];
	if (!box_taken(world, number, building->minimum[0], building->maximum[0], building->minimum[2], building->maximum[2]))
	{
		return number;
	}
	// Rings round the point, a meter apart, until a free place (the box moved
	// there; taken up again there, on the ground's height)
	reach = 2.0f * wb_world_terrain_half_size();
	for (float distance = 1.0f; distance < reach; distance += 1.0f)
	{
		int directions = SDL_max(8, (int)(2.0f * SDL_PI_F * distance));

		for (int d = 0; d < directions; d++)
		{
			float angle = 2.0f * SDL_PI_F * (float)d / (float)directions;
			float offset_x = distance * SDL_cosf(angle);
			float offset_z = distance * SDL_sinf(angle);

			if (!box_taken(world, number, building->minimum[0] + offset_x, building->maximum[0] + offset_x,
				building->minimum[2] + offset_z, building->maximum[2] + offset_z))
			{
				char kept_path[sizeof(building->path)];

				SDL_strlcpy(kept_path, path, sizeof(kept_path));
				wb_world_remove_building(world, number);
				return wb_world_add_building(world, kept_path, x + offset_x, z + offset_z, yaw_radians);
			}
		}
	}
	SDL_Log("World: no free place for %s; it stands in another", path);
	return number;
}

void wb_world_reset_buildings(wb_world_t *world)
{
	wb_building_t placed[WB_BUILDINGS_MAX];

	SDL_memcpy(placed, world->buildings, sizeof(placed));
	wb_world_clear(world);
	// (what was built in code, the builder's, is the caller's to put up again)
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		if (placed[b].used && SDL_strncmp(placed[b].path, "built:", 6) != 0)
		{
			wb_world_add_building(world, placed[b].path, placed[b].x, placed[b].z, placed[b].yaw_radians);
		}
	}
}

int wb_world_building_count(const wb_world_t *world)
{
	int count = 0;

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		count += world->buildings[b].used ? 1 : 0;
	}
	return count;
}

bool wb_world_buildings_bounds(const wb_world_t *world, float minimum[3], float maximum[3])
{
	bool any = false;

	for (int k = 0; k < 3; k++)
	{
		minimum[k] = 1e9f;
		maximum[k] = -1e9f;
	}
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];

		if (!building->used)
		{
			continue;
		}
		any = true;
		for (int k = 0; k < 3; k++)
		{
			minimum[k] = SDL_min(minimum[k], building->minimum[k]);
			maximum[k] = SDL_max(maximum[k], building->maximum[k]);
		}
	}
	return any;
}

int wb_world_piece_count(const wb_world_t *world)
{
	int count = 0;

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		count += world->buildings[b].used ? world->buildings[b].model->piece_count : 0;
	}
	return count;
}

int wb_world_broken_link_count(const wb_world_t *world)
{
	int count = 0;

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		count += world->buildings[b].used ? world->buildings[b].model->broken_link_count : 0;
	}
	return count;
}

static void remove_ball(wb_world_t *world, wb_ball_t *ball)
{
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		if (world->buildings[b].used)
		{
			wreck_model_remove_projectile(world->buildings[b].model, ball->body);
		}
	}
	b3DestroyBody(ball->body);
	ball->used = false;
}

// The water at a point, for the model (wreck_water_function_t)
static bool water_at(void *user, b3Vec3 point, float *surface_height, b3Vec3 *flow)
{
	const shallow_water_t *water = user;
	float depth;
	float velocity[2];

	if (!shallow_water_sample(water, point.x, point.z, &depth, surface_height, velocity))
	{
		return false;
	}
	*flow = (b3Vec3){ velocity[0], 0.0f, velocity[1] };
	return true;
}

// Whether any water lies within a meter of where a building stood
static bool water_reaches(const wb_world_t *world, const wb_building_t *building)
{
	const shallow_water_t *water = &world->water;
	int first_column = (int)SDL_floorf((building->minimum[0] - 1.0f - water->origin_x) / water->cell_meters);
	int last_column = (int)SDL_floorf((building->maximum[0] + 1.0f - water->origin_x) / water->cell_meters);
	int first_row = (int)SDL_floorf((building->minimum[2] - 1.0f - water->origin_z) / water->cell_meters);
	int last_row = (int)SDL_floorf((building->maximum[2] + 1.0f - water->origin_z) / water->cell_meters);

	first_column = SDL_max(first_column, 0);
	first_row = SDL_max(first_row, 0);
	last_column = SDL_min(last_column, water->cells - 1);
	last_row = SDL_min(last_row, water->cells - 1);
	for (int row = first_row; row <= last_row; row++)
	{
		for (int column = first_column; column <= last_column; column++)
		{
			if (water->depth[row * water->cells + column] > 0.002f)
			{
				return true;
			}
		}
	}
	return false;
}

// The models told of the water only while there is some: with it set, a
// model counts as busy (stepped every step) for as long as anything of
// it is loose
static void tell_models_of_water(wb_world_t *world)
{
	bool has_water = world->water.total_volume > 0.0;

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wb_building_t *building = &world->buildings[b];

		if (building->used && building->knows_water != has_water)
		{
			wreck_model_set_water(building->model, has_water ? water_at : NULL, &world->water);
			building->knows_water = has_water;
		}
	}
}

// A piece's volume (cubic meters)
static float piece_volume(const wreck_piece_t *piece)
{
	if (piece->shape == WRECK_PIECE_LOG)
	{
		float radius = 0.5f * (piece->radius_start + piece->radius_end);

		return SDL_PI_F * radius * radius * 2.0f * piece->half_length;
	}
	return 8.0f * piece->half_extents.x * piece->half_extents.y * piece->half_extents.z;
}

// A tree's loose bits: each lying still counts its time (its pieces do);
// a small one lain fallen_seconds out of the model for good
static void put_away_fallen(wb_world_t *world, wb_building_t *building, float step_seconds)
{
	static float volumes[WRECK_PIECES_MAX];
	static bool still[WRECK_PIECES_MAX];
	wreck_model_t *model = building->model;

	if (building->lying_seconds == NULL)
	{
		building->lying_seconds = SDL_calloc(WRECK_PIECES_MAX, sizeof(float));
		if (building->lying_seconds == NULL)
		{
			return;
		}
	}
	for (int g = 0; g < model->piece_count; g++)
	{
		volumes[g] = 0.0f;
	}
	for (int p = 0; p < model->piece_count; p++)
	{
		int g = model->pieces[p].group;

		if (g != WRECK_GONE && g >= 0 && g < model->piece_count)
		{
			volumes[g] += piece_volume(&model->pieces[p]);
		}
	}
	for (int g = 0; g < model->piece_count; g++)
	{
		const wreck_group_t *group = &model->groups[g];

		still[g] = volumes[g] > 0.0f && !group->anchored && b3Body_IsValid(group->body)
			&& (!b3Body_IsAwake(group->body)
				|| (b3Length(b3Body_GetLinearVelocity(group->body)) < 0.1f && b3Length(b3Body_GetAngularVelocity(group->body)) < 0.3f));
	}
	for (int p = 0; p < model->piece_count; p++)
	{
		int g = model->pieces[p].group;

		if (g == WRECK_GONE || g < 0 || g >= model->piece_count || !still[g])
		{
			building->lying_seconds[p] = 0.0f;
			continue;
		}
		building->lying_seconds[p] += step_seconds;
		if (building->lying_seconds[p] > world->tree_fallen_seconds && volumes[g] < world->tree_fallen_volume)
		{
			// (the whole bit, every piece of it)
			for (int q = p; q < model->piece_count; q++)
			{
				if (model->pieces[q].group == g)
				{
					wreck_model_drop_piece(model, q);
					building->lying_seconds[q] = 0.0f;
				}
			}
			still[g] = false;
		}
	}
}

void wb_world_step(wb_world_t *world)
{
	const float step_seconds = 1.0f / (float)WB_WORLD_STEPS_PER_SECOND;
	b3ContactEvents events;

	shallow_water_step(&world->water, step_seconds);
	tell_models_of_water(world);

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		if (world->buildings[b].used)
		{
			wreck_model_before_step(world->buildings[b].model);
		}
	}
	b3World_Step(world->world, step_seconds, 4);
	// Each hit to the buildings whose pieces it touches (both, for a hit
	// between pieces of two)
	events = b3World_GetContactEvents(world->world);
	for (int e = 0; e < events.hitCount; e++)
	{
		const b3ContactHitEvent *event = &events.hitEvents[e];
		wreck_model_t *model_a = wreck_shape_model(event->shapeIdA);
		wreck_model_t *model_b = wreck_shape_model(event->shapeIdB);

		if (model_a != NULL)
		{
			wreck_model_take_hit(model_a, event, world->frame_index);
		}
		if (model_b != NULL && model_b != model_a)
		{
			wreck_model_take_hit(model_b, event, world->frame_index);
		}
	}
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];

		// (a building the water reaches is stepped even when it is not
		// busy: the model does not know the water is there, wreck.h)
		if (building->used && (wreck_model_is_busy(building->model) || (building->knows_water && water_reaches(world, building))))
		{
			wreck_model_after_step(world->buildings[b].model, world->frame_index, step_seconds);
		}
	}
	// Trees cut by a charge: what stood on the cut, once loose, set turning
	// about the cut away from the charge
	for (int i = 0; i < WB_CHARGES_MAX; i++)
	{
		wb_felling_t *felling = &world->fellings[i];
		const wreck_model_t *model;
		bool tipped = false;

		if (felling->frames_left <= 0)
		{
			continue;
		}
		felling->frames_left--;
		if (!world->buildings[felling->building].used)
		{
			felling->frames_left = 0;
			continue;
		}
		model = world->buildings[felling->building].model;
		for (int g = 0; g < WRECK_PIECES_MAX; g++)
		{
			const wreck_group_t *group = &model->groups[g];
			b3Vec3 center;
			b3Vec3 axis;
			b3Vec3 spin;

			if (!group->used || group->anchored)
			{
				continue;
			}
			center = b3Body_GetWorldCenter(group->body);
			if (center.y < felling->cut[1] + 1.0f)
			{
				continue;
			}
			// (turning about the cut: the top goes away from the charge)
			axis = b3Cross((b3Vec3){ 0.0f, 1.0f, 0.0f }, (b3Vec3){ felling->away[0], felling->away[1], felling->away[2] });
			spin = b3MulSV(WB_FELLING_SPIN, axis);
			b3Body_SetAngularVelocity(group->body, b3Add(b3Body_GetAngularVelocity(group->body), spin));
			b3Body_SetLinearVelocity(group->body, b3Add(b3Body_GetLinearVelocity(group->body),
				b3Cross(spin, b3Sub(center, (b3Vec3){ felling->cut[0], felling->cut[1], felling->cut[2] }))));
			tipped = true;
		}
		if (tipped)
		{
			felling->frames_left = 0;
		}
	}
	// The air and the water on the balls (the models do their own pieces)
	for (int i = 0; i < WB_BALLS_MAX; i++)
	{
		const wb_ball_t *ball = &world->balls[i];

		if (ball->used)
		{
			wreck_push_ball_by_fluids(&world->settings, world->water.total_volume > 0.0 ? water_at : NULL, &world->water, ball->body, ball->radius,
				step_seconds);
		}
	}
	// Bombs that knocked into something go off
	for (int i = 0; i < WB_BALLS_MAX; i++)
	{
		wb_ball_t *ball = &world->balls[i];
		b3Vec3 velocity;
		b3Vec3 change;

		if (!ball->used || !ball->explosive)
		{
			continue;
		}
		velocity = b3Body_GetLinearVelocity(ball->body);
		change = b3Sub(velocity, ball->last_velocity);
		ball->last_velocity = velocity;
		ball->age_seconds += step_seconds;
		if (ball->age_seconds >= WB_BOMB_ARM_SECONDS && b3Length(change) > WB_BOMB_KNOCK_SPEED)
		{
			b3Vec3 at = b3Body_GetPosition(ball->body);
			const float position[3] = { at.x, at.y, at.z };
			float kilograms = ball->kilograms;

			remove_ball(world, ball);
			wb_world_blast(world, position, kilograms);
		}
	}
	// What fell off the world is taken out of its model for good: every
	// piece of a loose group that fell below WB_FALLEN_HEIGHT (all of the
	// group at once, so nothing of it is left to fall on)
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		wreck_model_t *model = world->buildings[b].model;

		if (!world->buildings[b].used)
		{
			continue;
		}
		for (int p = 0; p < model->piece_count; p++)
		{
			int g = model->pieces[p].group;
			const wreck_group_t *group;

			if (g == WRECK_GONE)
			{
				continue;
			}
			group = &model->groups[g];
			if (!group->anchored && b3Body_IsValid(group->body) && b3Body_GetPosition(group->body).y < WB_FALLEN_HEIGHT)
			{
				for (int q = p; q < model->piece_count; q++)
				{
					if (model->pieces[q].group == g)
					{
						wreck_model_drop_piece(model, q);
					}
				}
			}
		}
	}
	// Trees' fallen bits (small ones), lying still a while, go
	for (int b = 0; b < WB_BUILDINGS_MAX && world->tree_fallen_seconds > 0.0f; b++)
	{
		wb_building_t *building = &world->buildings[b];

		if (building->used && building->leaves != NULL)
		{
			put_away_fallen(world, building, step_seconds);
		}
	}
	// Balls fallen off the world go
	for (int i = 0; i < WB_BALLS_MAX; i++)
	{
		if (world->balls[i].used && b3Body_GetPosition(world->balls[i].body).y < WB_FALLEN_HEIGHT)
		{
			remove_ball(world, &world->balls[i]);
		}
	}
	world->frame_index++;
}

static wb_ball_t *throw_round_thing(wb_world_t *world, const float origin[3], const float direction[3], float speed, float radius, float density);

void wb_world_throw_ball(wb_world_t *world, const float origin[3], const float direction[3], float speed)
{
	throw_round_thing(world, origin, direction, speed, world->settings.ball_radius, world->settings.ball_density);
}

void wb_world_throw_bomb(wb_world_t *world, const float origin[3], const float direction[3], float speed, float kilograms)
{
	wb_ball_t *ball = throw_round_thing(world, origin, direction, speed, WB_BOMB_RADIUS, WB_BOMB_DENSITY);

	ball->explosive = true;
	ball->kilograms = kilograms;
	ball->last_velocity = b3Body_GetLinearVelocity(ball->body);
}

static wb_ball_t *throw_round_thing(wb_world_t *world, const float origin[3], const float direction[3], float speed, float radius, float density)
{
	wb_ball_t *ball = &world->balls[world->next_ball];
	b3BodyDef body_definition = b3DefaultBodyDef();
	b3ShapeDef shape_definition = b3DefaultShapeDef();
	b3Sphere sphere;

	world->next_ball = (world->next_ball + 1) % WB_BALLS_MAX;
	if (ball->used)
	{
		remove_ball(world, ball);
	}
	body_definition.type = b3_dynamicBody;
	body_definition.position = (b3Vec3){ origin[0], origin[1], origin[2] };
	body_definition.linearVelocity = (b3Vec3){ direction[0] * speed, direction[1] * speed, direction[2] * speed };
	body_definition.isBullet = true;
	ball->body = b3CreateBody(world->world, &body_definition);
	ball->radius = radius;
	ball->explosive = false;
	ball->kilograms = 0.0f;
	ball->age_seconds = 0.0f;
	sphere.center = (b3Vec3){ 0.0f, 0.0f, 0.0f };
	sphere.radius = ball->radius;
	shape_definition.density = density;
	shape_definition.enableHitEvents = true;
	b3CreateSphereShape(ball->body, &shape_definition, &sphere);
	ball->used = true;
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		if (world->buildings[b].used)
		{
			wreck_model_add_projectile(world->buildings[b].model, ball->body, ball->radius);
		}
	}
	return ball;
}

void wb_world_blast(wb_world_t *world, const float position[3], float kilograms)
{
	// (the water too: a crater and a ring of waves, if it went off in or
	// near it)
	shallow_water_blast(&world->water, position[0], position[1], position[2], kilograms);
	if (world->blast_count < WB_BLASTS_KEPT)
	{
		float *kept = world->blasts[world->blast_count++];

		kept[0] = position[0];
		kept[1] = position[1];
		kept[2] = position[2];
		kept[3] = kilograms;
	}
	// (the buildings too far to feel it left alone; the push falls off with
	// the distance as the model has it)
	float strength = wreck_blast_strength(&world->settings, kilograms);
	float reach = SDL_powf(strength / WB_BLAST_FELT_IMPULSE, 1.0f / SDL_max(world->settings.blast_falloff_power, 0.1f));

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		const wb_building_t *building = &world->buildings[b];
		float distance_squared = 0.0f;

		if (!building->used)
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			float outside = SDL_max(building->minimum[k] - position[k], position[k] - building->maximum[k]);

			if (outside > 0.0f)
			{
				distance_squared += outside * outside;
			}
		}
		if (distance_squared < reach * reach)
		{
			wreck_model_blast(building->model, (b3Vec3){ position[0], position[1], position[2] }, strength, world->frame_index);
		}
	}
}

// ---------------------------------------------------------------------------
// Cutting charges

bool wb_world_place_charge(wb_world_t *world, const float origin[3], const float direction[3])
{
	const float reach = 200.0f;
	b3Vec3 from = { origin[0], origin[1], origin[2] };
	b3RayResult result;
	wreck_model_t *model;
	int slot = -1;

	// The first piece the ray meets that is not glass (through a window,
	// onto what holds the building up)
	for (int tries = 0;; tries++)
	{
		int piece;

		result = b3World_CastRayClosest(world->world, from, (b3Vec3){ direction[0] * reach, direction[1] * reach, direction[2] * reach },
			b3DefaultQueryFilter());
		if (!result.hit)
		{
			return false;
		}
		model = wreck_shape_model(result.shapeId);
		piece = model != NULL ? wreck_model_shape_piece(model, result.shapeId) : -1;
		if (piece < 0 || model->pieces[piece].material != WRECK_MATERIAL_GLASS || tries >= 8)
		{
			break;
		}
		from = (b3Vec3){ result.point.x + direction[0] * 0.05f, result.point.y + direction[1] * 0.05f, result.point.z + direction[2] * 0.05f };
	}
	for (int i = 0; i < WB_CHARGES_MAX && slot < 0; i++)
	{
		slot = world->charges[i].used ? -1 : i;
	}
	if (model == NULL || slot < 0)
	{
		return false;
	}
	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		if (world->buildings[b].used && world->buildings[b].model == model)
		{
			int piece = wreck_model_shape_piece(model, result.shapeId);
			b3Transform transform;
			b3Vec3 local_point;
			b3Vec3 local_normal;
			wb_charge_t *charge = &world->charges[slot];

			if (piece < 0)
			{
				return false;
			}
			transform = wreck_model_piece_transform(model, piece);
			local_point = b3InvTransformPoint(transform, result.point);
			local_normal = b3InvRotateVector(transform.q, result.normal);
			charge->used = true;
			charge->building = b;
			charge->piece = piece;
			charge->local_point[0] = local_point.x;
			charge->local_point[1] = local_point.y;
			charge->local_point[2] = local_point.z;
			charge->local_normal[0] = local_normal.x;
			charge->local_normal[1] = local_normal.y;
			charge->local_normal[2] = local_normal.z;
			return true;
		}
	}
	return false;
}

int wb_world_charge_count(const wb_world_t *world)
{
	int count = 0;

	for (int i = 0; i < WB_CHARGES_MAX; i++)
	{
		count += world->charges[i].used ? 1 : 0;
	}
	return count;
}

// A charge's piece still there (not crushed, not fallen off the world)
static bool charge_piece_there(const wb_world_t *world, const wb_charge_t *charge)
{
	const wb_building_t *building = &world->buildings[charge->building];

	return charge->used && building->used && charge->piece < building->model->piece_count
		&& building->model->pieces[charge->piece].group != WRECK_GONE && !building->model->pieces[charge->piece].crushed;
}

bool wb_world_charge_place(const wb_world_t *world, int index, float position[3], float rotation[4], float local_normal[3])
{
	const wb_charge_t *charge = &world->charges[index];
	b3Transform transform;
	b3Vec3 point;

	if (index < 0 || index >= WB_CHARGES_MAX || !charge_piece_there(world, charge))
	{
		return false;
	}
	transform = wreck_model_piece_transform(world->buildings[charge->building].model, charge->piece);
	point = b3TransformPoint(transform, (b3Vec3){ charge->local_point[0], charge->local_point[1], charge->local_point[2] });
	position[0] = point.x;
	position[1] = point.y;
	position[2] = point.z;
	rotation[0] = transform.q.v.x;
	rotation[1] = transform.q.v.y;
	rotation[2] = transform.q.v.z;
	rotation[3] = transform.q.s;
	SDL_memcpy(local_normal, charge->local_normal, sizeof(charge->local_normal));
	return true;
}

int wb_world_detonate_charges(wb_world_t *world)
{
	float points[WB_CHARGES_MAX][3];
	int count = 0;

	// Their pieces shattered first (all at once, as the charges go off
	// together), then the blasts round them
	for (int i = 0; i < WB_CHARGES_MAX; i++)
	{
		wb_charge_t *charge = &world->charges[i];
		float rotation[4];
		float normal[3];

		if (wb_world_charge_place(world, i, points[count], rotation, normal))
		{
			const wb_building_t *building = &world->buildings[charge->building];
			float level = SDL_sqrtf(normal[0] * normal[0] + normal[2] * normal[2]);

			wreck_model_drop_piece(building->model, charge->piece);
			// (a tree: grown wood, its leaves or its own mesh)
			if ((building->leaf_count > 0 || building->skin_vertex_count > 0) && level > 0.1f)
			{
				wb_felling_t *felling = &world->fellings[i];

				felling->building = charge->building;
				SDL_memcpy(felling->cut, points[count], sizeof(felling->cut));
				felling->away[0] = -normal[0] / level;
				felling->away[1] = 0.0f;
				felling->away[2] = -normal[2] / level;
				felling->frames_left = WB_FELLING_FRAMES;
			}
			count++;
		}
		charge->used = false;
	}
	for (int i = 0; i < count; i++)
	{
		wb_world_blast(world, points[i], WB_CHARGE_KILOGRAMS);
	}
	return count;
}

int wb_world_ignite(wb_world_t *world, const float position[3], float radius)
{
	int caught = 0;

	for (int b = 0; b < WB_BUILDINGS_MAX; b++)
	{
		if (world->buildings[b].used)
		{
			caught += wreck_model_ignite(world->buildings[b].model, (b3Vec3){ position[0], position[1], position[2] }, radius);
		}
	}
	return caught;
}

int wb_world_take_blasts(wb_world_t *world, float blasts[WB_BLASTS_KEPT][4])
{
	int count = world->blast_count;

	SDL_memcpy(blasts, world->blasts, sizeof(float) * 4 * (size_t)count);
	world->blast_count = 0;
	return count;
}

bool wb_world_piece_fallen(const wreck_model_t *model, int piece_index)
{
	return model->pieces[piece_index].group == WRECK_GONE;
}

bool wb_world_cast_ray_normal(const wb_world_t *world, const float origin[3], const float direction[3], float distance, float hit_point[3],
	float normal[3])
{
	b3RayResult result = b3World_CastRayClosest(world->world, (b3Vec3){ origin[0], origin[1], origin[2] },
		(b3Vec3){ direction[0] * distance, direction[1] * distance, direction[2] * distance }, b3DefaultQueryFilter());

	if (!result.hit)
	{
		return false;
	}
	hit_point[0] = result.point.x;
	hit_point[1] = result.point.y;
	hit_point[2] = result.point.z;
	normal[0] = result.normal.x;
	normal[1] = result.normal.y;
	normal[2] = result.normal.z;
	return true;
}

bool wb_world_cast_ray(const wb_world_t *world, const float origin[3], const float direction[3], float distance, float hit_point[3])
{
	b3RayResult result = b3World_CastRayClosest(world->world, (b3Vec3){ origin[0], origin[1], origin[2] },
		(b3Vec3){ direction[0] * distance, direction[1] * distance, direction[2] * distance }, b3DefaultQueryFilter());

	if (!result.hit)
	{
		return false;
	}
	hit_point[0] = result.point.x;
	hit_point[1] = result.point.y;
	hit_point[2] = result.point.z;
	return true;
}
