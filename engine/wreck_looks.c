// What the breakable buildings wear and shed, drawn: see wreck_looks.h

#include "wreck_looks.h"

#include <stddef.h>

#include "clouds.h"
#include "file_io.h"
#include "gpu.h"
#include "lights.h"
#include "scene_uniforms.h"

#define INSTANCE_FLOATS 24              // position, rotation, half sizes, placing; where it was a step before: position, rotation
#define PLANT_INSTANCE_FLOATS 16        // a standing tree's own mesh as the plant it was (plant.vert's instance)
#define WRECK_LOOKS_SAMPLERS 13         // object.frag's (OBJECT_FRAGMENT_SAMPLERS)

// object.frag's material block (as objects.c's material_uniforms_t)
typedef struct
{
	float highlight_parameters[4];
	int32_t alpha_tested;
	int32_t pbr;
	int32_t lighting_normals;
	int32_t triplanar;
	float weathering[4];
	float show[4];
	float relief[4];
	float look[8];
	float burns[OBJECTS_BURN_SLOTS * OBJECTS_BURN_FLOATS];
} material_block_t;

static const SDL_GPUVertexBufferDescription vertex_buffers[2] =
{
	{ 0, sizeof(float) * 6, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },  // position, normal
	{ 1, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
};
static const SDL_GPUVertexAttribute vertex_attributes[8] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 8 },
	{ 6, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 12 },
	{ 7, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 16 },
	{ 8, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 20 },
};

static const SDL_GPUVertexBufferDescription skin_vertex_buffers[1] =
{
	{ 0, sizeof(wreck_skin_vertex_t), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
};
static const SDL_GPUVertexAttribute skin_vertex_attributes[5] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 6 },
	{ 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 8 },
	{ 4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 8 + sizeof(uint32_t) },
};

// What stands of a tree's own mesh, as the plant it was (plant.vert's
// WRECK_SKIN: the plants' locations, and the piece holding each vertex);
// the shadows' leave the normal and the tangent out
static const SDL_GPUVertexBufferDescription plant_vertex_buffers[2] =
{
	{ 0, sizeof(wreck_skin_vertex_t), SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 1, sizeof(float) * PLANT_INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
};
static const SDL_GPUVertexAttribute plant_vertex_attributes[11] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(wreck_skin_vertex_t, position) },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(wreck_skin_vertex_t, normal) },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(wreck_skin_vertex_t, uv) },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
	{ 6, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(wreck_skin_vertex_t, tangent) },
	{ 7, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(wreck_skin_vertex_t, plant) },
	{ 8, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(wreck_skin_vertex_t, snow) },
	{ 9, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, offsetof(wreck_skin_vertex_t, piece) },
	{ 10, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, offsetof(wreck_skin_vertex_t, partner) },
};
static const SDL_GPUVertexAttribute plant_shadow_vertex_attributes[8] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, offsetof(wreck_skin_vertex_t, position) },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, offsetof(wreck_skin_vertex_t, uv) },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 7, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(wreck_skin_vertex_t, plant) },
	{ 8, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, offsetof(wreck_skin_vertex_t, snow) },
	{ 9, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, offsetof(wreck_skin_vertex_t, piece) },
	{ 10, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, offsetof(wreck_skin_vertex_t, partner) },
};

static bool make_shapes(wreck_looks_t *looks)
{
	for (int s = 0; s < FRAGMENT_SHAPE_COUNT; s++)
	{
		float positions[FRAGMENT_MESH_VERTICES_MAX][3];
		float normals[FRAGMENT_MESH_VERTICES_MAX][3];
		float vertices[FRAGMENT_MESH_VERTICES_MAX * 6];
		uint16_t indices[FRAGMENT_MESH_INDICES_MAX];
		int vertex_count = 0;
		int index_count = fragment_shape_mesh((fragment_shape_t)s, positions, normals, &vertex_count, indices);

		if (index_count == 0)
		{
			return false;
		}
		for (int v = 0; v < vertex_count; v++)
		{
			SDL_memcpy(&vertices[v * 6], positions[v], sizeof(float) * 3);
			SDL_memcpy(&vertices[v * 6 + 3], normals[v], sizeof(float) * 3);
		}
		looks->vertex_buffers[s] = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)(sizeof(float) * 6 * (size_t)vertex_count));
		looks->index_buffers[s] = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, (uint32_t)(sizeof(uint16_t) * (size_t)index_count));
		if (looks->vertex_buffers[s] == NULL || looks->index_buffers[s] == NULL)
		{
			return false;
		}
		gpu_upload_buffer(looks->vertex_buffers[s], 0, vertices, sizeof(float) * 6 * (size_t)vertex_count);
		gpu_upload_buffer(looks->index_buffers[s], 0, indices, sizeof(uint16_t) * (size_t)index_count);
		looks->index_counts[s] = (uint32_t)index_count;
	}
	return true;
}

// A set of pictures from the objects' texture cache; false (plain) if its
// color one is not there
static bool load_pictures(objects_t *objects, wreck_looks_material_t *material, const char *const paths[3])
{
	material->albedo = file_io_data_file_exists(paths[0]) ? object_texture_cache_get(&objects->textures, paths[0], false) : NULL;
	material->normal = file_io_data_file_exists(paths[1]) ? object_texture_cache_get(&objects->textures, paths[1], true) : NULL;
	material->orm = file_io_data_file_exists(paths[2]) ? object_texture_cache_get(&objects->textures, paths[2], true) : NULL;
	if (material->albedo == NULL)
	{
		SDL_Log("Wreck looks: no data/%s: drawn plain", paths[0]);
		return false;
	}
	return true;
}

// A skin's GPU side let go (its pictures are the objects' cache's)
// A buffer let go. What was staged for it goes out first: the looks are
// prepared after each physics step as well as before drawing, and an
// upload staged by one may still wait when the next lets its buffer go
static void release_buffer(SDL_GPUBuffer *buffer)
{
	gpu_flush_uploads();
	SDL_ReleaseGPUBuffer(gpu.device, buffer);
}

static void release_skin(wreck_looks_skin_t *skin)
{
	if (gpu.device != NULL)
	{
		if (skin->vertices != NULL)
		{
			release_buffer(skin->vertices);
		}
		if (skin->indices != NULL)
		{
			release_buffer(skin->indices);
		}
		if (skin->poses != NULL)
		{
			release_buffer(skin->poses);
		}
		if (skin->instance != NULL)
		{
			release_buffer(skin->instance);
		}
	}
	SDL_zerop(skin);
}

// A building's skin up to the GPU: made (its pictures, beside its file in
// data/wrecks), or its mesh again (bound again: more vertices, other
// triangles); false if it cannot be drawn
static bool upload_skin(wreck_looks_t *looks, wreck_looks_skin_t *gpu_skin, const wrecks_building_t *building)
{
	const wreck_skin_t *skin = &building->skin;
	const uint32_t *indices = skin->split_once && skin->split_indices != NULL ? skin->split_indices : skin->indices;
	uint32_t vertex_bytes = (uint32_t)(sizeof(wreck_skin_vertex_t) * (size_t)skin->vertex_count);
	uint32_t index_total = wreck_skin_index_total(skin);
	uint32_t index_bytes = (uint32_t)(sizeof(uint32_t) * (size_t)index_total);

	if (gpu_skin->model != building->model)
	{
		release_skin(gpu_skin);
		gpu_skin->model = building->model;
		gpu_skin->version = -1;
		gpu_skin->poses = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, (uint32_t)(sizeof(float) * 8 * WRECK_PIECES_MAX));
		gpu_skin->material_count = skin->material_count;
		// (the plant it was: its foot, turn and size, as an object's
		// instance; plant.vert's)
		gpu_skin->plant_type = building->plant_type;
		// (a plant whose model is there, with what each vertex is on it)
		if (gpu_skin->plant_type >= 0)
		{
			const objects_t *objects = looks->objects;
			int model_index = gpu_skin->plant_type < objects->types.type_count ? objects->types.types[gpu_skin->plant_type].model : -1;

			if (model_index < 0 || model_index >= objects->model_count || objects->models[model_index].plant_buffer == NULL)
			{
				gpu_skin->plant_type = -1;
			}
		}
		if (gpu_skin->plant_type >= 0)
		{
			float instance[PLANT_INSTANCE_FLOATS];

			SDL_zeroa(instance);
			SDL_memcpy(instance, building->origin, sizeof(float) * 3);
			instance[3] = building->scale > 0.0f ? building->scale : 1.0f;
			instance[5] = SDL_sinf(0.5f * building->yaw_radians);
			instance[7] = SDL_cosf(0.5f * building->yaw_radians);
			instance[8] = 1.0f;
			gpu_skin->instance = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(instance));
			if (gpu_skin->instance != NULL)
			{
				gpu_upload_buffer(gpu_skin->instance, 0, instance, sizeof(instance));
			}
			else
			{
				gpu_skin->plant_type = -1;
			}
		}
		for (int m = 0; m < skin->material_count; m++)
		{
			char path[64 + WRECK_SKIN_PICTURE_NAME];

			// (the plants' meshes: the wood, then the foliage; else by name)
			gpu_skin->cut_out[m] = (skin->material_count == 2 && m == 1) || SDL_strstr(skin->pictures[m], "foliage") != NULL
				|| SDL_strstr(skin->pictures[m], "leaf") != NULL;
			// (a plant's wood and foliage: its own pictures, the game's, the
			// same way round; the copies beside the mesh are WreckingBall's)
			gpu_skin->pictures[m] = gpu_skin->plant_type >= 0 && (m == 0 || gpu_skin->cut_out[m])
				? objects_plant_material_texture(looks->objects, gpu_skin->plant_type, gpu_skin->cut_out[m]) : NULL;
			if (gpu_skin->pictures[m] != NULL)
			{
				continue;
			}
			SDL_snprintf(path, sizeof(path), "wrecks/%s", skin->pictures[m]);
			gpu_skin->pictures[m] = file_io_data_file_exists(path) ? object_texture_cache_get(&looks->objects->textures, path, false) : NULL;
			if (gpu_skin->pictures[m] == NULL)
			{
				SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Wreck looks: no data/%s for %s's own mesh", path, building->name);
			}
		}
	}
	if (gpu_skin->version == building->skin_version)
	{
		return gpu_skin->poses != NULL;
	}
	if (vertex_bytes > gpu_skin->vertex_capacity || gpu_skin->vertices == NULL)
	{
		if (gpu_skin->vertices != NULL)
		{
			release_buffer(gpu_skin->vertices);
		}
		gpu_skin->vertices = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, vertex_bytes + vertex_bytes / 4);
		gpu_skin->vertex_capacity = gpu_skin->vertices != NULL ? vertex_bytes + vertex_bytes / 4 : 0;
	}
	if (index_bytes > gpu_skin->index_capacity || gpu_skin->indices == NULL)
	{
		if (gpu_skin->indices != NULL)
		{
			release_buffer(gpu_skin->indices);
		}
		gpu_skin->indices = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, index_bytes + index_bytes / 4);
		gpu_skin->index_capacity = gpu_skin->indices != NULL ? index_bytes + index_bytes / 4 : 0;
	}
	if (gpu_skin->vertices == NULL || gpu_skin->indices == NULL || gpu_skin->poses == NULL)
	{
		return false;
	}
	gpu_upload_buffer(gpu_skin->vertices, 0, skin->vertices, vertex_bytes);
	gpu_upload_buffer(gpu_skin->indices, 0, indices, index_bytes);
	for (int m = 0; m < skin->material_count; m++)
	{
		gpu_skin->standing_counts[m] = skin->split_once ? skin->standing_counts[m] : 0;
		gpu_skin->loose_counts[m] = skin->split_once ? skin->loose_counts[m] : skin->index_counts[m];
	}
	gpu_skin->version = building->skin_version;
	return true;
}

// Where a skin's triangles of a material begin in its indices: those of
// its pieces standing, or those of the loose ones (after all of those)
static uint32_t skin_first(const wreck_looks_skin_t *gpu_skin, int material, bool standing)
{
	uint32_t first = 0;

	for (int m = 0; m < gpu_skin->material_count && !standing; m++)
	{
		first += gpu_skin->standing_counts[m];
	}
	for (int m = 0; m < material; m++)
	{
		first += standing ? gpu_skin->standing_counts[m] : gpu_skin->loose_counts[m];
	}
	return first;
}

// Whether a skin's material is drawn as the plant it was, what stands of
// it and what came loose alike (its wood, the first, and its foliage; else
// with the rest: wreck_skin.vert, object.frag: the logs' end caps); for a
// shadow map, or the camera
static bool as_plant(const wreck_looks_t *looks, const wreck_looks_skin_t *gpu_skin, int material, bool shadow)
{
	return gpu_skin->plant_type >= 0 && gpu_skin->instance != NULL && (material == 0 || gpu_skin->cut_out[material])
		&& (shadow ? looks->plant_shadow_pipeline != NULL : looks->plant_pipeline != NULL && looks->plant_alpha_pipeline != NULL);
}

// A skin's material as the plant it was: what stands of it, then what came
// loose (no wind on that: wreck_skin_poses)
static void draw_as_plant(SDL_GPURenderPass *pass, const wreck_looks_skin_t *gpu_skin, int material)
{
	if (gpu_skin->standing_counts[material] > 0)
	{
		SDL_DrawGPUIndexedPrimitives(pass, gpu_skin->standing_counts[material], 1, skin_first(gpu_skin, material, true), 0, 0);
	}
	if (gpu_skin->loose_counts[material] > 0)
	{
		SDL_DrawGPUIndexedPrimitives(pass, gpu_skin->loose_counts[material], 1, skin_first(gpu_skin, material, false), 0, 0);
	}
}

// The buildings' own meshes: made, made anew, their pieces' places; those
// gone let go
static void prepare_skins(wreck_looks_t *looks, const wrecks_t *wrecks)
{
	static float poses[WRECK_PIECES_MAX][8];

	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wrecks_building_t *building = &wrecks->buildings[b];
		wreck_looks_skin_t *gpu_skin = &looks->skins[b];

		if (!building->used || building->skin.vertex_count == 0)
		{
			if (gpu_skin->model != NULL)
			{
				release_skin(gpu_skin);
			}
			continue;
		}
		if (!upload_skin(looks, gpu_skin, building))
		{
			continue;
		}
		wreck_skin_poses(building->model, poses);
		gpu_upload_buffer(gpu_skin->poses, 0, poses, sizeof(float) * 8 * (size_t)building->model->piece_count);
	}
}

bool wreck_looks_create(wreck_looks_t *looks, objects_t *objects, wrecks_t *wrecks)
{
	static const char *const tiles[3] = { "textures/terracotta.png", "textures/terracotta_normal.png", "textures/terracotta_arm.png" };
	static const char *const shingles[3] = { "textures/shingle_wood.png", "textures/shingle_wood_normal.png", "textures/shingle_wood_arm.png" };
	static const char *const slates[3] = { "textures/slate.png", "textures/slate_normal.png", "textures/slate_arm.png" };
	static const char *const details[3] = { "props/textures/house_details_color.png", "props/textures/house_details_normal.png",
		"props/textures/house_details_arm.png" };
	SDL_GPUShader *vertex = gpu_load_shader("wreck_looks.vert", 0, 0, 2);
	SDL_GPUShader *skin_vertex = gpu_load_shader("wreck_skin.vert", 0, 1, 1);
	SDL_GPUShader *fragment = gpu_load_shader("object.frag", WRECK_LOOKS_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	SDL_GPUShader *shadow_vertex = gpu_load_shader("wreck_skin_shadow.vert", 0, 1, 1);
	SDL_GPUShader *shadow_fragment = gpu_load_shader("object_shadow.frag", 1, 0, 2);
	SDL_GPUShader *plant_vertex = gpu_load_shader("wreck_plant.vert", 4, 1, 2);
	SDL_GPUShader *plant_fragment = gpu_load_shader("plant.frag", WRECK_LOOKS_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	SDL_GPUShader *plant_shadow_vertex = gpu_load_shader("wreck_plant_shadow.vert", 0, 1, 2);
	gpu_pipeline_info_t info;

	SDL_zerop(looks);
	looks->objects = objects;
	if (vertex != NULL && fragment != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = vertex_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = vertex_attributes;
		info.vertex_attribute_count = 8;
		// (the flakes are faces alone, but each a slab's two: culled as the
		// rest)
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		looks->pipeline = gpu_make_pipeline(&info, "wreck looks");
		// (the skins: a tree's foliage is cards, lit from both sides)
		if (skin_vertex != NULL)
		{
			info.vertex_shader = skin_vertex;
			info.vertex_buffers = skin_vertex_buffers;
			info.vertex_buffer_count = 1;
			info.vertex_attributes = skin_vertex_attributes;
			info.vertex_attribute_count = 5;
			info.cull = SDL_GPU_CULLMODE_NONE;
			looks->skin_pipeline = gpu_make_pipeline(&info, "wreck skins");
			if (shadow_vertex != NULL && shadow_fragment != NULL)
			{
				info.vertex_shader = shadow_vertex;
				info.fragment_shader = shadow_fragment;
				info.depth_only = true;
				info.multisampled = false;
				info.alpha_to_coverage = false;
				info.depth_bias_constant = 4.0f;
				info.depth_bias_slope = 2.0f;
				looks->skin_shadow_pipeline = gpu_make_pipeline(&info, "wreck skin shadows");
			}
		}
	}
	// (what stands of a tree, as the plant it was: objects.c's plant
	// pipelines, on the skins' vertices)
	if (plant_vertex != NULL && plant_fragment != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = plant_vertex;
		info.fragment_shader = plant_fragment;
		info.vertex_buffers = plant_vertex_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = plant_vertex_attributes;
		info.vertex_attribute_count = 11;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		looks->plant_pipeline = gpu_make_pipeline(&info, "wreck plants");
		info.cull = SDL_GPU_CULLMODE_NONE;
		looks->plant_alpha_pipeline = gpu_make_pipeline(&info, "wreck plants (alpha tested)");
		if (plant_shadow_vertex != NULL && shadow_fragment != NULL)
		{
			info.vertex_shader = plant_shadow_vertex;
			info.fragment_shader = shadow_fragment;
			info.vertex_attributes = plant_shadow_vertex_attributes;
			info.vertex_attribute_count = 8;
			info.depth_only = true;
			info.multisampled = false;
			info.alpha_to_coverage = false;
			info.depth_bias_constant = 4.0f;
			info.depth_bias_slope = 2.0f;
			looks->plant_shadow_pipeline = gpu_make_pipeline(&info, "wreck plant shadows");
		}
	}
	{
		SDL_GPUShader *plant_shaders[3] = { plant_vertex, plant_fragment, plant_shadow_vertex };

		for (int k = 0; k < 3; k++)
		{
			if (plant_shaders[k] != NULL)
			{
				SDL_ReleaseGPUShader(gpu.device, plant_shaders[k]);
			}
		}
	}
	if (vertex != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, vertex);
	}
	if (skin_vertex != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, skin_vertex);
	}
	if (shadow_vertex != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, shadow_vertex);
	}
	if (shadow_fragment != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, shadow_fragment);
	}
	if (fragment != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, fragment);
	}
	if (looks->pipeline == NULL || !make_shapes(looks))
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Wreck looks: cannot be drawn (%s): no plaster, tiles or fragments to see", SDL_GetError());
		wreck_looks_destroy(looks);
		return false;
	}
	// (the plaster's colours: data/wreck.ini's [plaster] colors, the first
	// the buildings' that say none)
	for (int c = 0; c < wrecks->plaster.color_count; c++)
	{
		char paths[3][128];
		const char *names[3] = { paths[0], paths[1], paths[2] };
		bool loaded;

		plaster_color_paths(&wrecks->plaster, c, paths);
		loaded = load_pictures(objects, &looks->materials[plaster_color_pictures(c)], names);
		if (c == 0)
		{
			wrecks->plaster.textured = loaded;
		}
	}
	wrecks->tiles.textured = load_pictures(objects, &looks->materials[FRAGMENT_PICTURES_TILES], tiles);
	wrecks->tiles.shingles_textured = load_pictures(objects, &looks->materials[FRAGMENT_PICTURES_SHINGLES], shingles);
	wrecks->tiles.slates_textured = load_pictures(objects, &looks->materials[FRAGMENT_PICTURES_SLATES], slates);
	// (a window's glass shards: bits of its picture)
	load_pictures(objects, &looks->materials[FRAGMENT_PICTURES_DETAILS], details);
	looks->gathered_generation = -1;
	looks->created = true;
	return true;
}

void wreck_looks_destroy(wreck_looks_t *looks)
{
	if (gpu.device != NULL)
	{
		if (looks->pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(gpu.device, looks->pipeline);
		}
		if (looks->skin_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(gpu.device, looks->skin_pipeline);
		}
		if (looks->skin_shadow_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(gpu.device, looks->skin_shadow_pipeline);
		}
		{
			SDL_GPUGraphicsPipeline *plant_pipelines[3] = { looks->plant_pipeline, looks->plant_alpha_pipeline, looks->plant_shadow_pipeline };

			for (int k = 0; k < 3; k++)
			{
				if (plant_pipelines[k] != NULL)
				{
					SDL_ReleaseGPUGraphicsPipeline(gpu.device, plant_pipelines[k]);
				}
			}
		}
		for (int b = 0; b < WRECKS_MAX; b++)
		{
			release_skin(&looks->skins[b]);
		}
		for (int s = 0; s < FRAGMENT_SHAPE_COUNT; s++)
		{
			if (looks->vertex_buffers[s] != NULL)
			{
				SDL_ReleaseGPUBuffer(gpu.device, looks->vertex_buffers[s]);
			}
			if (looks->index_buffers[s] != NULL)
			{
				SDL_ReleaseGPUBuffer(gpu.device, looks->index_buffers[s]);
			}
		}
		if (looks->instance_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(gpu.device, looks->instance_buffer);
		}
		// (the pictures are the objects' cache's; the plain colors our own)
		for (int c = 0; c < looks->color_count; c++)
		{
			if (looks->materials[WRECK_LOOKS_PICTURE_SETS + c].albedo != NULL)
			{
				SDL_ReleaseGPUTexture(gpu.device, looks->materials[WRECK_LOOKS_PICTURE_SETS + c].albedo);
			}
		}
	}
	SDL_free(looks->gathered);
	SDL_free(looks->gathered_keys);
	SDL_free(looks->sorted);
	SDL_zerop(looks);
}

// The material of a plain color: one kept (its channels to 5 bits, so the
// shards' little differences share them), made, or the nearest kept
static int color_material(wreck_looks_t *looks, uint32_t color)
{
	uint32_t rounded = color & 0xf8f8f8u;
	int nearest = 0;
	int nearest_distance = 1 << 30;

	for (int c = 0; c < looks->color_count; c++)
	{
		if (looks->colors[c] == rounded)
		{
			return WRECK_LOOKS_PICTURE_SETS + c;
		}
	}
	if (looks->color_count < WRECK_LOOKS_COLORS_MAX)
	{
		uint8_t pixel[4] = { (uint8_t)((rounded >> 16) & 0xff), (uint8_t)((rounded >> 8) & 0xff), (uint8_t)(rounded & 0xff), 255 };
		SDL_GPUTexture *texture = object_texture_solid(pixel);

		if (texture != NULL)
		{
			looks->colors[looks->color_count] = rounded;
			looks->materials[WRECK_LOOKS_PICTURE_SETS + looks->color_count].albedo = texture;
			return WRECK_LOOKS_PICTURE_SETS + looks->color_count++;
		}
	}
	for (int c = 0; c < looks->color_count; c++)
	{
		int distance = 0;

		for (int shift = 0; shift <= 16; shift += 8)
		{
			int difference = (int)((looks->colors[c] >> shift) & 0xff) - (int)((rounded >> shift) & 0xff);

			distance += difference * difference;
		}
		if (distance < nearest_distance)
		{
			nearest_distance = distance;
			nearest = c;
		}
	}
	return looks->color_count > 0 ? WRECK_LOOKS_PICTURE_SETS + nearest : -1;
}

static void gather(void *user, const fragment_instance_t *instance)
{
	wreck_looks_t *looks = user;
	int material;
	float *out;

	if ((int)instance->shape < 0 || instance->shape >= FRAGMENT_SHAPE_COUNT)
	{
		return;
	}
	if (instance->pictures >= 0 && instance->pictures < WRECK_LOOKS_PICTURE_SETS && looks->materials[instance->pictures].albedo != NULL)
	{
		material = instance->pictures;
	}
	else
	{
		material = color_material(looks, instance->color);
	}
	if (material < 0)
	{
		return;
	}
	if (looks->gathered_count == looks->gathered_capacity)
	{
		int capacity = SDL_max(4096, looks->gathered_capacity * 2);
		float *gathered = SDL_realloc(looks->gathered, sizeof(float) * INSTANCE_FLOATS * (size_t)capacity);
		uint16_t *keys;

		if (gathered == NULL)
		{
			return;
		}
		looks->gathered = gathered;
		keys = SDL_realloc(looks->gathered_keys, sizeof(uint16_t) * (size_t)capacity);
		if (keys == NULL)
		{
			return;
		}
		looks->gathered_keys = keys;
		looks->gathered_capacity = capacity;
	}
	out = &looks->gathered[INSTANCE_FLOATS * looks->gathered_count];
	out[0] = instance->position[0];
	out[1] = instance->position[1];
	out[2] = instance->position[2];
	out[3] = 1.0f;
	SDL_memcpy(&out[4], instance->rotation, sizeof(float) * 4);
	out[8] = instance->scale[0];
	out[9] = instance->scale[1];
	out[10] = instance->scale[2];
	out[11] = 1.0f;
	SDL_memcpy(&out[12], instance->placing, sizeof(float) * 4);
	// (where it was a step before; not given: where it is)
	if (instance->previous_rotation[0] == 0.0f && instance->previous_rotation[1] == 0.0f && instance->previous_rotation[2] == 0.0f
		&& instance->previous_rotation[3] == 0.0f)
	{
		SDL_memcpy(&out[16], &out[0], sizeof(float) * 8);
	}
	else
	{
		out[16] = instance->previous_position[0];
		out[17] = instance->previous_position[1];
		out[18] = instance->previous_position[2];
		out[19] = 1.0f;
		SDL_memcpy(&out[20], instance->previous_rotation, sizeof(float) * 4);
		looks->gathered_moving = looks->gathered_moving || SDL_memcmp(&out[16], &out[0], sizeof(float) * 3) != 0
			|| SDL_memcmp(&out[20], &out[4], sizeof(float) * 4) != 0;
	}
	looks->gathered_keys[looks->gathered_count] = (uint16_t)(material * FRAGMENT_SHAPE_COUNT + (int)instance->shape);
	looks->gathered_count++;
}

void wreck_looks_prepare(wreck_looks_t *looks, const wrecks_t *wrecks)
{
	uint32_t starts[WRECK_LOOKS_MATERIALS * FRAGMENT_SHAPE_COUNT];
	uint32_t counts[WRECK_LOOKS_MATERIALS * FRAGMENT_SHAPE_COUNT];
	uint32_t total = 0;

	if (!looks->created)
	{
		return;
	}
	prepare_skins(looks, wrecks);
	// (nothing changed since: the instances up there already, as they
	// were. Unless some were moving, a step ago: at rest now, where they
	// are)
	if (wrecks->looks_generation == looks->gathered_generation && !(looks->gathered_moving && looks->gathered_step != fragments_step()))
	{
		return;
	}
	looks->instance_count = 0;
	SDL_zeroa(looks->draw_count);
	looks->gathered_count = 0;
	looks->gathered_moving = false;
	looks->gathered_step = fragments_step();
	wrecks_draw_looks(wrecks, gather, looks);
	if (looks->gathered_count == 0)
	{
		looks->gathered_generation = wrecks->looks_generation;
		return;
	}
	// By material, then shape: one draw each
	SDL_zeroa(counts);
	for (int i = 0; i < looks->gathered_count; i++)
	{
		counts[looks->gathered_keys[i]]++;
	}
	for (int k = 0; k < WRECK_LOOKS_MATERIALS * FRAGMENT_SHAPE_COUNT; k++)
	{
		starts[k] = total;
		looks->draw_first[k / FRAGMENT_SHAPE_COUNT][k % FRAGMENT_SHAPE_COUNT] = total;
		looks->draw_count[k / FRAGMENT_SHAPE_COUNT][k % FRAGMENT_SHAPE_COUNT] = counts[k];
		total += counts[k];
	}
	if ((uint32_t)looks->gathered_capacity > looks->instance_capacity || looks->instance_buffer == NULL)
	{
		float *sorted = SDL_realloc(looks->sorted, sizeof(float) * INSTANCE_FLOATS * (size_t)looks->gathered_capacity);

		if (sorted == NULL)
		{
			return;
		}
		looks->sorted = sorted;
		if (looks->instance_buffer != NULL)
		{
			release_buffer(looks->instance_buffer);
		}
		looks->instance_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)(sizeof(float) * INSTANCE_FLOATS * (size_t)looks->gathered_capacity));
		looks->instance_capacity = looks->instance_buffer != NULL ? (uint32_t)looks->gathered_capacity : 0;
		if (looks->instance_buffer == NULL)
		{
			return;
		}
	}
	for (int i = 0; i < looks->gathered_count; i++)
	{
		SDL_memcpy(&looks->sorted[INSTANCE_FLOATS * starts[looks->gathered_keys[i]]++], &looks->gathered[INSTANCE_FLOATS * i],
			sizeof(float) * INSTANCE_FLOATS);
	}
	gpu_upload_buffer(looks->instance_buffer, 0, looks->sorted, sizeof(float) * INSTANCE_FLOATS * (size_t)looks->gathered_count);
	looks->instance_count = looks->gathered_count;
	looks->gathered_generation = wrecks->looks_generation;
}

void wreck_looks_render_shadow(const wreck_looks_t *looks, SDL_GPURenderPass *pass)
{
	material_block_t material_block;
	bool bound = false;

	if (!looks->created || looks->skin_shadow_pipeline == NULL || pass == NULL)
	{
		return;
	}
	SDL_zero(material_block);
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wreck_looks_skin_t *gpu_skin = &looks->skins[b];
		SDL_GPUBufferBinding vertex_binding;
		SDL_GPUBufferBinding index_binding;

		if (gpu_skin->model == NULL || gpu_skin->version < 0)
		{
			continue;
		}
		if (!bound)
		{
			SDL_BindGPUGraphicsPipeline(pass, looks->skin_shadow_pipeline);
			bound = true;
		}
		vertex_binding = (SDL_GPUBufferBinding){ gpu_skin->vertices, 0 };
		index_binding = (SDL_GPUBufferBinding){ gpu_skin->indices, 0 };
		SDL_BindGPUVertexBuffers(pass, 0, &vertex_binding, 1);
		SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_32BIT);
		SDL_BindGPUVertexStorageBuffers(pass, 0, &gpu_skin->poses, 1);
		for (int m = 0; m < gpu_skin->material_count; m++)
		{
			SDL_GPUTextureSamplerBinding color_binding = { gpu_skin->pictures[m], gpu.linear_repeat };

			if (gpu_skin->pictures[m] == NULL)
			{
				continue;
			}
			material_block.alpha_tested = gpu_skin->cut_out[m] ? 1 : 0;
			SDL_PushGPUFragmentUniformData(gpu.command_buffer, 1, &material_block, sizeof(material_block));
			SDL_BindGPUFragmentSamplers(pass, 0, &color_binding, 1);
			if (gpu_skin->loose_counts[m] > 0 && !as_plant(looks, gpu_skin, m, true))
			{
				SDL_DrawGPUIndexedPrimitives(pass, gpu_skin->loose_counts[m], 1, skin_first(gpu_skin, m, false), 0, 0);
			}
			if (gpu_skin->standing_counts[m] > 0 && !as_plant(looks, gpu_skin, m, true))
			{
				SDL_DrawGPUIndexedPrimitives(pass, gpu_skin->standing_counts[m], 1, skin_first(gpu_skin, m, true), 0, 0);
			}
		}
	}
	// What stands of the trees, as the plants they were (plant_shadow.vert's
	// WRECK_SKIN)
	bound = false;
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wreck_looks_skin_t *gpu_skin = &looks->skins[b];
		SDL_GPUBufferBinding vertex_bindings[2];
		SDL_GPUBufferBinding index_binding;

		if (gpu_skin->model == NULL || gpu_skin->version < 0 || !as_plant(looks, gpu_skin, 0, true))
		{
			continue;
		}
		if (!bound)
		{
			SDL_BindGPUGraphicsPipeline(pass, looks->plant_shadow_pipeline);
			bound = true;
		}
		vertex_bindings[0] = (SDL_GPUBufferBinding){ gpu_skin->vertices, 0 };
		vertex_bindings[1] = (SDL_GPUBufferBinding){ gpu_skin->instance, 0 };
		index_binding = (SDL_GPUBufferBinding){ gpu_skin->indices, 0 };
		SDL_BindGPUVertexBuffers(pass, 0, vertex_bindings, 2);
		SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_32BIT);
		SDL_BindGPUVertexStorageBuffers(pass, 0, &gpu_skin->poses, 1);
		for (int m = 0; m < gpu_skin->material_count; m++)
		{
			if (gpu_skin->standing_counts[m] + gpu_skin->loose_counts[m] == 0 || !as_plant(looks, gpu_skin, m, true))
			{
				continue;
			}
			material_block.alpha_tested = gpu_skin->cut_out[m] ? 1 : 0;
			SDL_PushGPUFragmentUniformData(gpu.command_buffer, 1, &material_block, sizeof(material_block));
			if (objects_bind_plant_material(looks->objects, pass, gpu_skin->plant_type, gpu_skin->cut_out[m], false))
			{
				draw_as_plant(pass, gpu_skin, m);
			}
		}
	}
}

void wreck_looks_draw(wreck_looks_t *looks, SDL_GPURenderPass *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, SDL_GPUTexture *variation_texture)
{
	SDL_GPUTexture *cloud_shadows = clouds_shadow_texture();
	SDL_GPUTextureSamplerBinding variation_binding = { variation_texture, gpu.linear_repeat };
	SDL_GPUTextureSamplerBinding cloud_shadow_binding = { cloud_shadows != NULL ? cloud_shadows : variation_texture, gpu.linear_repeat };
	material_block_t material_block;

	bool any_skin = false;

	for (int b = 0; b < WRECKS_MAX; b++)
	{
		any_skin = any_skin || (looks->skins[b].model != NULL && looks->skins[b].version >= 0);
	}
	if (!looks->created || (looks->instance_count == 0 && !any_skin) || pass == NULL)
	{
		return;
	}
	SDL_BindGPUGraphicsPipeline(pass, looks->pipeline);
	// (how far between where each was a step ago and where it is)
	{
		float blend_block[4] = { SDL_clamp(looks->blend, 0.0f, 1.0f), 0.0f, 0.0f, 0.0f };

		SDL_PushGPUVertexUniformData(gpu.command_buffer, 1, blend_block, sizeof(blend_block));
	}
	lights_bind(pass);
	shadow_map_bind_for_shading(pass, shadow, near_shadow);
	SDL_BindGPUFragmentSamplers(pass, 2, &variation_binding, 1);
	SDL_BindGPUFragmentSamplers(pass, 4, &cloud_shadow_binding, 1);
	scene_ground_bind(pass, 8);
	SDL_zero(material_block);
	material_block.pbr = settings->pbr_shading ? 1 : 0;
	SDL_PushGPUFragmentUniformData(gpu.command_buffer, 1, &material_block, sizeof(material_block));
	for (int m = 0; m < WRECK_LOOKS_MATERIALS; m++)
	{
		const wreck_looks_material_t *material = &looks->materials[m];
		SDL_GPUTextureSamplerBinding color_binding;
		SDL_GPUTextureSamplerBinding maps[3];
		bool bound = false;

		if (material->albedo == NULL)
		{
			continue;
		}
		for (int s = 0; s < FRAGMENT_SHAPE_COUNT; s++)
		{
			SDL_GPUBufferBinding buffers[2];
			SDL_GPUBufferBinding index_binding;

			if (looks->draw_count[m][s] == 0 || looks->instance_count == 0 || looks->instance_buffer == NULL)
			{
				continue;
			}
			if (!bound)
			{
				color_binding = (SDL_GPUTextureSamplerBinding){ material->albedo, gpu.linear_repeat };
				maps[0] = (SDL_GPUTextureSamplerBinding){ material->normal != NULL ? material->normal : object_default_texture(OBJECT_DEFAULT_NORMAL),
					gpu.linear_repeat };
				maps[1] = (SDL_GPUTextureSamplerBinding){ material->orm != NULL ? material->orm : object_default_texture(OBJECT_DEFAULT_ORM),
					gpu.linear_repeat };
				maps[2] = (SDL_GPUTextureSamplerBinding){ object_default_texture(OBJECT_DEFAULT_EMISSIVE), gpu.linear_repeat };
				SDL_BindGPUFragmentSamplers(pass, 3, &color_binding, 1);
				SDL_BindGPUFragmentSamplers(pass, 5, maps, 3);
				bound = true;
			}
			buffers[0] = (SDL_GPUBufferBinding){ looks->vertex_buffers[s], 0 };
			buffers[1] = (SDL_GPUBufferBinding){ looks->instance_buffer, 0 };
			index_binding = (SDL_GPUBufferBinding){ looks->index_buffers[s], 0 };
			SDL_BindGPUVertexBuffers(pass, 0, buffers, 2);
			SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
			SDL_DrawGPUIndexedPrimitives(pass, looks->index_counts[s], looks->draw_count[m][s], 0, 0, looks->draw_first[m][s]);
		}
	}
	// The buildings' own meshes
	if (looks->skin_pipeline == NULL || !any_skin)
	{
		return;
	}
	SDL_BindGPUGraphicsPipeline(pass, looks->skin_pipeline);
	lights_bind(pass);
	for (int b = 0; b < WRECKS_MAX; b++)
	{
		const wreck_looks_skin_t *gpu_skin = &looks->skins[b];
		SDL_GPUBufferBinding vertex_binding;
		SDL_GPUBufferBinding index_binding;

		if (gpu_skin->model == NULL || gpu_skin->version < 0)
		{
			continue;
		}
		vertex_binding = (SDL_GPUBufferBinding){ gpu_skin->vertices, 0 };
		index_binding = (SDL_GPUBufferBinding){ gpu_skin->indices, 0 };
		SDL_BindGPUVertexBuffers(pass, 0, &vertex_binding, 1);
		SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_32BIT);
		SDL_BindGPUVertexStorageBuffers(pass, 0, &gpu_skin->poses, 1);
		for (int m = 0; m < gpu_skin->material_count; m++)
		{
			SDL_GPUTextureSamplerBinding color_binding;
			SDL_GPUTextureSamplerBinding maps[3];
			bool standing_here = gpu_skin->standing_counts[m] > 0 && !as_plant(looks, gpu_skin, m, false);
			bool loose_here = gpu_skin->loose_counts[m] > 0 && !as_plant(looks, gpu_skin, m, false);

			if (gpu_skin->pictures[m] == NULL || (!loose_here && !standing_here))
			{
				continue;
			}
			color_binding = (SDL_GPUTextureSamplerBinding){ gpu_skin->pictures[m], gpu.linear_repeat };
			maps[0] = (SDL_GPUTextureSamplerBinding){ object_default_texture(OBJECT_DEFAULT_NORMAL), gpu.linear_repeat };
			maps[1] = (SDL_GPUTextureSamplerBinding){ object_default_texture(OBJECT_DEFAULT_ORM), gpu.linear_repeat };
			maps[2] = (SDL_GPUTextureSamplerBinding){ object_default_texture(OBJECT_DEFAULT_EMISSIVE), gpu.linear_repeat };
			material_block.alpha_tested = gpu_skin->cut_out[m] ? 1 : 0;
			material_block.lighting_normals = 0;
			SDL_PushGPUFragmentUniformData(gpu.command_buffer, 1, &material_block, sizeof(material_block));
			SDL_BindGPUFragmentSamplers(pass, 3, &color_binding, 1);
			SDL_BindGPUFragmentSamplers(pass, 5, maps, 3);
			if (loose_here)
			{
				SDL_DrawGPUIndexedPrimitives(pass, gpu_skin->loose_counts[m], 1, skin_first(gpu_skin, m, false), 0, 0);
			}
			if (standing_here)
			{
				SDL_DrawGPUIndexedPrimitives(pass, gpu_skin->standing_counts[m], 1, skin_first(gpu_skin, m, true), 0, 0);
			}
		}
	}
	// What stands of the trees, as the plants they were (plant.vert's
	// WRECK_SKIN, plant.frag): the wood culled, then the foliage both sides
	for (int kind = 0; kind < 2; kind++)
	{
		bool bound = false;

		for (int b = 0; b < WRECKS_MAX; b++)
		{
			const wreck_looks_skin_t *gpu_skin = &looks->skins[b];
			SDL_GPUBufferBinding vertex_bindings[2];
			SDL_GPUBufferBinding index_binding;

			if (gpu_skin->model == NULL || gpu_skin->version < 0 || !as_plant(looks, gpu_skin, 0, false))
			{
				continue;
			}
			if (!bound)
			{
				SDL_BindGPUGraphicsPipeline(pass, kind == 0 ? looks->plant_pipeline : looks->plant_alpha_pipeline);
				lights_bind(pass);
				shadow_map_bind_for_shading(pass, shadow, near_shadow);
				SDL_BindGPUFragmentSamplers(pass, 2, &variation_binding, 1);
				SDL_BindGPUFragmentSamplers(pass, 4, &cloud_shadow_binding, 1);
				scene_ground_bind(pass, 8);
				scene_ground_bind_sky_vertex4(pass, 0, shadow != NULL ? shadow->depth_texture : NULL);
				bound = true;
			}
			vertex_bindings[0] = (SDL_GPUBufferBinding){ gpu_skin->vertices, 0 };
			vertex_bindings[1] = (SDL_GPUBufferBinding){ gpu_skin->instance, 0 };
			index_binding = (SDL_GPUBufferBinding){ gpu_skin->indices, 0 };
			SDL_BindGPUVertexBuffers(pass, 0, vertex_bindings, 2);
			SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_32BIT);
			SDL_BindGPUVertexStorageBuffers(pass, 0, &gpu_skin->poses, 1);
			for (int m = 0; m < gpu_skin->material_count; m++)
			{
				if (gpu_skin->standing_counts[m] + gpu_skin->loose_counts[m] == 0 || gpu_skin->cut_out[m] != (kind == 1)
					|| !as_plant(looks, gpu_skin, m, false))
				{
					continue;
				}
				if (objects_bind_plant_material(looks->objects, pass, gpu_skin->plant_type, gpu_skin->cut_out[m], true))
				{
					draw_as_plant(pass, gpu_skin, m);
				}
			}
		}
	}
}
