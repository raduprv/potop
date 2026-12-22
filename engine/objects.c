// Placed objects. See objects.h.

#include "lights.h"
#include "objects.h"
#include "texture_cache.h"

#include <float.h>
#include "profile.h"
#include "clouds.h"
#include "gpu.h"
#include "gpu_timer.h"
#include "season.h"
#include "scene_group.h"
#include "scene_uniforms.h"
#include "terrain_renderer.h"

#include "math3d.h"
#include <SDL3/SDL.h>

// Floats per instance in the instance buffer: x, y, z, scale, rotation
// (quaternion x, y, z, w), fade
#define INSTANCE_FLOATS 16
// A material's textures in the texture table, side by side: color, normal,
// occlusion-roughness-metal, emissive (common.glsl, MATERIAL_TABLE)
#define MATERIAL_TABLE_TEXTURES 4
// A draw's record's words (common.glsl, DRAW_RECORD_WORDS)
#define DRAW_RECORD_WORDS 40
// A plant's draw's own words in its record: plant.vert's plant and
// cut_out, plant.frag's parameters and more (four words each)
#define DRAW_RECORD_PLANT_VERTEX 1
#define DRAW_RECORD_PLANT_FRAGMENT 9
// Any other draw's: object.vert's plant and cut_out (the wind); then what
// object.frag and prop_body.glsl took from the block pushed for each draw:
// the switches (pbr, lighting normals, triplanar), the weathering (the
// plain objects' season), the show, the relief (four words each)
#define DRAW_RECORD_WIND 1
#define DRAW_RECORD_SWITCHES 9
#define DRAW_RECORD_WEATHERING 13
#define DRAW_RECORD_SHOW 17
#define DRAW_RECORD_RELIEF 21
// (every kind's: what unpacks its model's packed vertices, object_model.h's
// unpack_place and unpack_uv)
#define DRAW_RECORD_UNPACK 32
// Floating objects can rise this far above the ground in a cell's bounds
#define FLOATING_HEADROOM_METERS 20.0f
// Floating objects sit this far above the water surface, so the water does
// not cover them
#define FLOATING_CLEARANCE_METERS 0.03f
// A building's moss and lichen at age 1, unless its file says (the
// header's moss, lichen)
#define BUILDING_MOSS 0.7f
#define BUILDING_LICHEN 0.6f
// The occlusion culling's debug view: the boxes the camera's culling hid
// (objects_cull.comp's occlusion_buffer, occlusion_debug.frag): a count
// (and three words unused), then seven vec4s each, at most this many
#define OCCLUSION_DEBUG_RECORDS 4096
// How deep a thatch's relief goes (m)
#define THATCH_RELIEF_METERS 0.08f
#define OCCLUSION_DEBUG_BYTES (16 + OCCLUSION_DEBUG_RECORDS * 112)

// ---------------------------------------------------------------------------
// GPU slots (see objects_t)

static void touch_slot(objects_t *objects, int slot)
{
	if (slot < 0 || slot >= objects->slot_count || objects->slot_dirty[slot])
	{
		return;
	}
	objects->slot_dirty[slot] = 1;
	objects->dirty_slots[objects->dirty_count++] = slot;
}

static bool grow_slot_arrays(objects_t *objects, int needed)
{
	int capacity;
	int *grown_instance;
	int *grown_free;
	uint8_t *grown_dirty;
	int *grown_dirty_list;

	if (needed <= objects->slot_array_capacity)
	{
		return true;
	}
	capacity = SDL_max(needed, SDL_max(1024, objects->slot_array_capacity * 2));
	grown_instance = SDL_realloc(objects->slot_instance, sizeof(int) * (size_t)capacity);
	if (grown_instance == NULL)
	{
		return false;
	}
	objects->slot_instance = grown_instance;
	grown_free = SDL_realloc(objects->free_slots, sizeof(int) * (size_t)capacity);
	if (grown_free == NULL)
	{
		return false;
	}
	objects->free_slots = grown_free;
	grown_dirty = SDL_realloc(objects->slot_dirty, (size_t)capacity);
	if (grown_dirty == NULL)
	{
		return false;
	}
	SDL_memset(grown_dirty + objects->slot_array_capacity, 0, (size_t)(capacity - objects->slot_array_capacity));
	objects->slot_dirty = grown_dirty;
	grown_dirty_list = SDL_realloc(objects->dirty_slots, sizeof(int) * (size_t)capacity);
	if (grown_dirty_list == NULL)
	{
		return false;
	}
	objects->dirty_slots = grown_dirty_list;
	objects->slot_array_capacity = capacity;
	return true;
}

// A slot for a new object (-1 if out of memory)
static int take_slot(objects_t *objects)
{
	int slot;

	if (objects->free_slot_count > 0)
	{
		return objects->free_slots[--objects->free_slot_count];
	}
	if (!grow_slot_arrays(objects, objects->slot_count + 1))
	{
		return -1;
	}
	slot = objects->slot_count++;
	objects->slot_instance[slot] = -1;
	return slot;
}

// The object of a slot is gone: the slot is emptied on the GPU and reused
static void release_slot(objects_t *objects, int slot)
{
	if (slot < 0 || slot >= objects->slot_count)
	{
		return;
	}
	objects->slot_instance[slot] = -1;
	objects->free_slots[objects->free_slot_count++] = slot;
	touch_slot(objects, slot);
}

// Every object is gone (a new map): no slot is looked at any more
static void release_all_slots(objects_t *objects)
{
	for (int k = 0; k < objects->dirty_count; k++)
	{
		objects->slot_dirty[objects->dirty_slots[k]] = 0;
	}
	objects->dirty_count = 0;
	objects->slot_count = 0;
	objects->free_slot_count = 0;
}

void objects_set_owner_touches(objects_t *objects, int instance_index, bool owner_touches)
{
	if (instance_index >= 0 && instance_index < objects->instance_count)
	{
		objects->instances[instance_index].owner_touches = owner_touches ? 1 : 0;
		objects->loose_serial++;
		touch_slot(objects, objects->instances[instance_index].gpu_slot);
	}
}

void objects_touch(objects_t *objects, int instance_index)
{
	if (instance_index >= 0 && instance_index < objects->instance_count)
	{
		touch_slot(objects, objects->instances[instance_index].gpu_slot);
	}
}

// The model loaded from path (relative to data/), loading it if it is new;
// -1 if it cannot be loaded
static int model_for_path(objects_t *objects, const char *path, int *failed)
{
	for (int m = 0; m < objects->model_count; m++)
	{
		if (SDL_strcmp(objects->models[m].name, path) == 0)
		{
			return m;
		}
	}
	uint64_t start = SDL_GetPerformanceCounter();

	if (object_model_load(&objects->models[objects->model_count], path, &objects->textures))
	{
		double milliseconds = 1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency();

		// (the slow ones, for the start's log: a big texture, an atlas)
		if (milliseconds >= 20.0)
		{
			SDL_Log("Objects: '%s' took %.0f ms (with its textures)", path, milliseconds);
		}
		return objects->model_count++;
	}
	(*failed)++;
	return -1;
}

// The types' ages (objects.ini: age, age_random, dirt_meters) on their
// models (and their damaged and destroyed looks'), for the buildings' shader
static void apply_type_ages(objects_t *objects)
{
	const object_types_t *types = &objects->types;

	for (int t = 0; t < types->type_count; t++)
	{
		const object_type_t *type = &types->types[t];
		int models[3] = { type->model, type->damaged_model, type->destroyed_model };

		for (int k = 0; k < 3; k++)
		{
			if (models[k] >= 0 && models[k] < objects->model_count)
			{
				objects->models[models[k]].age = type->age;
				objects->models[models[k]].age_random = type->age_random;
				objects->models[models[k]].dirt_meters = type->dirt_meters;
			}
		}
	}
}

// Room in the table of the materials' groups for every model there is room
// for (objects.h, material_groups)
static void grow_material_groups(objects_t *objects)
{
	size_t groups_a_model = (size_t)OBJECT_MODEL_MAX_MATERIALS * 2;
	gpu_group_t **grown;
	uint32_t *grown_slots;

	if (objects->material_group_models >= objects->model_capacity)
	{
		return;
	}
	grown_slots = SDL_realloc(objects->material_slots, sizeof(uint32_t) * groups_a_model * (size_t)objects->model_capacity);
	if (grown_slots == NULL)
	{
		return;
	}
	objects->material_slots = grown_slots;
	for (size_t i = groups_a_model * (size_t)objects->material_group_models; i < groups_a_model * (size_t)objects->model_capacity; i++)
	{
		grown_slots[i] = GPU_TABLE_NONE;
	}
	grown = SDL_realloc(objects->material_groups, sizeof(gpu_group_t *) * groups_a_model * (size_t)objects->model_capacity);
	if (grown == NULL)
	{
		return;
	}
	SDL_memset(grown + groups_a_model * (size_t)objects->material_group_models, 0,
		sizeof(gpu_group_t *) * groups_a_model * (size_t)(objects->model_capacity - objects->material_group_models));
	objects->material_groups = grown;
	objects->material_group_models = objects->model_capacity;
}

static void refresh_draw_records(objects_t *objects);

// A shader of the draws that read a material's textures: the one compiled
// to read them from the texture table where there is one (the Makefile's
// TABLE_SHADERS; the vertex shaders too, which pass the draw's number
// on), drawn by draw_models and draw_moss_shells alone
static gpu_shader_t *load_material_shader(const char *name, uint32_t samplers, uint32_t storage_buffers, uint32_t uniform_buffers)
{
	char table_name[96];

	if (!gpu_table_available())
	{
		return gpu_load_shader(name, samplers, storage_buffers, uniform_buffers);
	}
	SDL_snprintf(table_name, sizeof(table_name), "%s.table", name);
	// (a vertex shader's: the draws' order buffer besides, common.glsl)
	return gpu_load_shader(table_name, samplers, storage_buffers + (SDL_strstr(name, ".vert") != NULL ? 1u : 0u), uniform_buffers);
}

// Loads the models of all types (and their damaged and destroyed looks),
// sharing one model between types that use the same file
static void load_models(objects_t *objects)
{
	object_types_t *types = &objects->types;
	size_t capacity = (size_t)SDL_max(3 * types->type_count, 1);
	int failed = 0;

	objects->models = SDL_calloc(capacity, sizeof(object_model_t));
	if (objects->models == NULL)
	{
		return;
	}
	objects->model_capacity = (int)capacity;
	grow_material_groups(objects);
	// (the types' models all found anew: what was kept by type is stale)
	objects->type_reaches_capacity = -1;
	for (int t = 0; t < types->type_count; t++)
	{
		object_type_t *type = &types->types[t];

		// (a procedural type's model is made while the game runs)
		if (type->procedural)
		{
			type->model = -1;
			type->damaged_model = -1;
			type->destroyed_model = -1;
			continue;
		}
		type->model = model_for_path(objects, type->model_path, &failed);
		type->damaged_model = type->damaged_model_path[0] != '\0' ? model_for_path(objects, type->damaged_model_path, &failed) : -1;
		type->destroyed_model = type->destroyed_model_path[0] != '\0' ? model_for_path(objects, type->destroyed_model_path, &failed) : -1;
	}
	apply_type_ages(objects);
	SDL_Log("Objects: %d types in %d categories, %d models, %d textures%s", types->type_count, types->category_count,
		objects->model_count, objects->textures.count, failed > 0 ? " (some models failed to load, see above)" : "");
}

// The vertex layout every object pipeline shares: the model's vertices,
// then the instances (placement, rotation, fade)
// (the camera's pipelines also take the tangents, as a third buffer: the
// shadows have no use for them)
static const SDL_GPUVertexBufferDescription object_vertex_buffers[3] =
{
	{ 0, sizeof(float) * 8, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 }, // position, normal, uv (object_model.c)
	{ 1, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	{ 2, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },  // tangent
};
static const SDL_GPUVertexAttribute object_vertex_attributes[8] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 6 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
	{ 6, 2, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 7, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT2, sizeof(float) * 9 },   // the emissive groups put out (the camera's only)
};

// The plants' (object_format.h, OBJECT_FILE_PLANT): the same, and what each
// vertex is on the plant as a fourth buffer (the shadows' too, which leave
// the tangents out)
static const SDL_GPUVertexBufferDescription plant_vertex_buffers[4] =
{
	{ 0, sizeof(float) * 8, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 1, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	{ 2, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 3, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },  // OBJECT_PLANT_VERTEX_FLOATS: object_file_plant_vertex_t
};
static const SDL_GPUVertexAttribute plant_vertex_attributes[8] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 6 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
	{ 6, 2, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 7, 3, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
};
static const SDL_GPUVertexAttribute plant_shadow_vertex_attributes[5] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 6 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 7, 3, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
};

// The buildings' (object_format.h, OBJECT_MATERIAL_AGED): the camera's
// object layout, and the vertices' weathering as a fourth buffer
static const SDL_GPUVertexBufferDescription building_vertex_buffers[4] =
{
	{ 0, sizeof(float) * 8, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 1, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	{ 2, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 3, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },  // object_file_weathering_vertex_t
};
static const SDL_GPUVertexAttribute building_vertex_attributes[11] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 6 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
	{ 6, 2, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 7, 3, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 8, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 11 }, // its model's look: age, its spread, lichen, moss (objects_cull.comp)
	{ 9, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 15 },   // a breakable building piece's place on the wreck atlas (objects_cull.comp)
	{ 10, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 9 },   // its emissive groups put out, the first word (objects_put_out)
};

// The buildings' pipeline (building.vert, building.frag: the props' shaders
// with BUILDING); NULL if it cannot be made (their aged materials are drawn
// as other objects then)
static gpu_pipeline_t *create_building_pipeline(void)
{
	gpu_shader_t *vertex = load_material_shader("building.vert", 0, 0, 1);
	gpu_shader_t *fragment = load_material_shader("building.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_pipeline_t *pipeline = NULL;

	if (vertex != NULL && fragment != NULL)
	{
		gpu_pipeline_info_t info;

		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = building_vertex_buffers;
		info.vertex_buffer_count = 4;
		info.vertex_attributes = building_vertex_attributes;
		info.vertex_attribute_count = SDL_arraysize(building_vertex_attributes);
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		pipeline = gpu_make_pipeline(&info, "buildings");
	}
	if (vertex != NULL)
	{
		gpu_release_shader(vertex);
	}
	if (fragment != NULL)
	{
		gpu_release_shader(fragment);
	}
	if (pipeline == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Objects: no building shaders (%s): the buildings are drawn unweathered", SDL_GetError());
	}
	return pipeline;
}

// The occlusion culling's debug view (objects_draw_occlusion_debug): one
// triangle over the scene (post.vert), blended over it, no depth test; its
// fragment shader reads the hidden boxes and the pyramid (two storage
// buffers)
static gpu_pipeline_t *create_occlusion_debug_pipeline(void)
{
	gpu_shader_t *vertex = gpu_load_shader("post.vert", 0, 0, 0);
	gpu_shader_t *fragment = gpu_load_shader("occlusion_debug.frag", 0, 2, 1);
	gpu_pipeline_t *pipeline = NULL;

	if (vertex != NULL && fragment != NULL)
	{
		gpu_pipeline_info_t info;

		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.cull = SDL_GPU_CULLMODE_NONE;
		info.blend = GPU_BLEND_ALPHA;
		pipeline = gpu_make_pipeline(&info, "occlusion debug");
	}
	if (vertex != NULL)
	{
		gpu_release_shader(vertex);
	}
	if (fragment != NULL)
	{
		gpu_release_shader(fragment);
	}
	return pipeline;
}

// The occlusion culling's boxes in the world (occlusion_boxes.vert,
// occlusion_boxes.frag: the console's check_hiz): lines over the scene,
// through whatever stands in front, the vertex shader reading the boxes
static gpu_pipeline_t *create_occlusion_boxes_pipeline(void)
{
	gpu_shader_t *vertex = gpu_load_shader("occlusion_boxes.vert", 0, 1, 2);
	gpu_shader_t *fragment = gpu_load_shader("occlusion_boxes.frag", 0, 0, 0);
	gpu_pipeline_t *pipeline = NULL;

	if (vertex != NULL && fragment != NULL)
	{
		gpu_pipeline_info_t info;

		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.primitive = SDL_GPU_PRIMITIVETYPE_LINELIST;
		info.cull = SDL_GPU_CULLMODE_NONE;
		info.blend = GPU_BLEND_ALPHA;
		// (hidden by what is in front of them, as their objects are: there
		// are far too many to see them all through the hills)
		info.depth_test = true;
		info.depth_write = false;
		pipeline = gpu_make_pipeline(&info, "occlusion boxes");
	}
	if (vertex != NULL)
	{
		gpu_release_shader(vertex);
	}
	if (fragment != NULL)
	{
		gpu_release_shader(fragment);
	}
	return pipeline;
}

// The packed vertices' layout (object_model.h, OBJECT_MODEL_PACKED_BYTES):
// all of a vertex in the one buffer, its tangent too, then the instances
static const SDL_GPUVertexBufferDescription packed_vertex_buffers[2] =
{
	{ 0, OBJECT_MODEL_PACKED_BYTES, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 1, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
};
static const SDL_GPUVertexAttribute packed_vertex_attributes[8] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 8 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM, 12 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
	{ 6, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 16 },
	{ 7, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT2, sizeof(float) * 9 },   // (the objects' alone: object_vertex_attributes')
};
// (the plants': their data as it is, the fourth buffer; the buildings':
// their weathering there, and what comes with their instances)
static const SDL_GPUVertexBufferDescription packed_plant_vertex_buffers[3] =
{
	{ 0, OBJECT_MODEL_PACKED_BYTES, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 1, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	{ 3, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
};
static const SDL_GPUVertexAttribute packed_plant_vertex_attributes[8] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 8 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM, 12 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
	{ 6, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 16 },
	{ 7, 3, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
};
// (their shadows': plant_shadow_vertex_attributes')
static const SDL_GPUVertexAttribute packed_plant_shadow_vertex_attributes[5] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, 0 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM, 12 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 7, 3, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
};
static const SDL_GPUVertexBufferDescription packed_building_vertex_buffers[3] =
{
	{ 0, OBJECT_MODEL_PACKED_BYTES, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
	{ 1, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	{ 3, sizeof(float) * 4, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 },
};
static const SDL_GPUVertexAttribute packed_building_vertex_attributes[11] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_SHORT4_NORM, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 8 },
	{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_USHORT2_NORM, 12 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
	{ 6, 0, SDL_GPU_VERTEXELEMENTFORMAT_BYTE4_NORM, 16 },
	{ 7, 3, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 8, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 11 },
	{ 9, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 15 },
	{ 10, 1, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 9 },
};

// The rocks' pipeline (prop.vert, rock.frag); NULL if it cannot be made
// (they are drawn as the other props then). Or (packed) the one for the
// packed vertices (prop_packed.vert; with the texture table alone: what
// unpacks them is in the draws' records)
static gpu_pipeline_t *create_rock_pipeline(bool packed)
{
	gpu_shader_t *vertex = load_material_shader(packed ? "prop_packed.vert" : "prop.vert", 0, 0, 1);
	gpu_shader_t *fragment = load_material_shader("rock.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_pipeline_t *pipeline = NULL;

	if (vertex != NULL && fragment != NULL)
	{
		gpu_pipeline_info_t info;

		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = packed ? packed_vertex_buffers : object_vertex_buffers;
		info.vertex_buffer_count = packed ? 2 : 3;
		info.vertex_attributes = packed ? packed_vertex_attributes : object_vertex_attributes;
		info.vertex_attribute_count = 7;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		pipeline = gpu_make_pipeline(&info, packed ? "rocks, packed vertices" : "rocks");
	}
	if (vertex != NULL)
	{
		gpu_release_shader(vertex);
	}
	if (fragment != NULL)
	{
		gpu_release_shader(fragment);
	}
	if (pipeline == NULL && !packed)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Objects: no rock shaders (%s): the rocks are drawn as the other props", SDL_GetError());
	}
	return pipeline;
}

// The props' pipeline (prop.vert, prop.frag): the objects' vertices; NULL
// if it cannot be made (the props are drawn as other objects then). Or
// (shell) the moss's shells' (prop_shell.vert, prop_shell.frag: a block of
// their own for the vertices)
static gpu_pipeline_t *create_prop_pipeline(bool shell)
{
	gpu_shader_t *vertex = load_material_shader(shell ? "prop_shell.vert" : "prop.vert", 0, 0, shell ? 2 : 1);
	gpu_shader_t *fragment = load_material_shader(shell ? "prop_shell.frag" : "prop.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_pipeline_t *pipeline = NULL;

	if (vertex != NULL && fragment != NULL)
	{
		gpu_pipeline_info_t info;

		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = object_vertex_buffers;
		info.vertex_buffer_count = 3;
		info.vertex_attributes = object_vertex_attributes;
		info.vertex_attribute_count = 7;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		pipeline = gpu_make_pipeline(&info, shell ? "moss shells" : "props");
	}
	if (vertex != NULL)
	{
		gpu_release_shader(vertex);
	}
	if (fragment != NULL)
	{
		gpu_release_shader(fragment);
	}
	if (pipeline == NULL)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, shell ? "Objects: no moss shell shaders (%s): the moss under water painted on alone"
			: "Objects: no prop shaders (%s): the props are drawn plain", SDL_GetError());
	}
	return pipeline;
}

// The plants' pipelines (plant.vert, plant.frag, plant_shadow.vert); false
// if they cannot be made (the plants are not drawn then)
static bool create_plant_pipelines(objects_t *objects)
{
	gpu_shader_t *vertex = load_material_shader("plant.vert", 4, 0, 2);
	gpu_shader_t *fragment = load_material_shader("plant.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_shader_t *bark_fragment = load_material_shader("plant_bark.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_shader_t *shadow_vertex = load_material_shader("plant_shadow.vert", 0, 0, 2);
	gpu_shader_t *shadow_fragment = load_material_shader("object_shadow.frag", 1, 0, 2);
	gpu_pipeline_info_t info;
	bool ok = vertex != NULL && fragment != NULL && bark_fragment != NULL && shadow_vertex != NULL && shadow_fragment != NULL;

	if (ok)
	{
		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = plant_vertex_buffers;
		info.vertex_buffer_count = 4;
		info.vertex_attributes = plant_vertex_attributes;
		info.vertex_attribute_count = 8;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		// (the wood: its own shader, which discards nothing, and no alpha
		// to coverage, so the depth is tested before it runs; the snow
		// lying on the boughs is drawn with the cut out ones)
		info.fragment_shader = bark_fragment;
		info.alpha_to_coverage = false;
		objects->plant_pipeline = gpu_make_pipeline(&info, "plants");
		info.fragment_shader = fragment;
		info.alpha_to_coverage = true;
		info.cull = SDL_GPU_CULLMODE_NONE;
		objects->plant_alpha_pipeline = gpu_make_pipeline(&info, "plants (alpha tested)");
		// (the leaves lit after their depth: only where it is equal, the
		// depth tested before the shader, nothing written to it, nothing
		// discarded; without multisampling alone)
		{
			gpu_shader_t *lit_fragment = load_material_shader("plant_leaves_lit.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);

			if (lit_fragment != NULL)
			{
				gpu_pipeline_info_t lit = info;

				lit.fragment_shader = lit_fragment;
				lit.alpha_to_coverage = false;
				lit.depth_write = false;
				lit.depth_compare = SDL_GPU_COMPAREOP_EQUAL;
				objects->plant_leaves_lit_pipeline = gpu_make_pipeline(&lit, "plants' leaves (lit after their depth)");
				gpu_release_shader(lit_fragment);
			}
		}
		info.vertex_shader = shadow_vertex;
		info.fragment_shader = shadow_fragment;
		info.vertex_attributes = plant_shadow_vertex_attributes;
		info.vertex_attribute_count = 5;
		info.depth_only = true;
		info.depth_bias_constant = 4.0f;
		info.depth_bias_slope = 2.0f;
		objects->plant_shadow_pipeline = gpu_make_pipeline(&info, "plant shadows");
		ok = objects->plant_pipeline != NULL && objects->plant_alpha_pipeline != NULL && objects->plant_shadow_pipeline != NULL;
	}
	// The plants' depth alone, cut out and not lit (the console's
	// render_skip plant_light: what their lighting costs)
	if (ok)
	{
		gpu_shader_t *depth_fragment = load_material_shader("plant_depth.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);

		for (int cut_out = 0; cut_out < 2 && depth_fragment != NULL; cut_out++)
		{
			SDL_zero(info);
			info.vertex_shader = vertex;
			info.vertex_buffers = plant_vertex_buffers;
			info.vertex_buffer_count = 4;
			info.vertex_attributes = plant_vertex_attributes;
			info.vertex_attribute_count = 8;
			info.cull = cut_out != 0 ? SDL_GPU_CULLMODE_NONE : SDL_GPU_CULLMODE_BACK;
			info.depth_test = true;
			info.multisampled = true;
			info.alpha_to_coverage = true;
			info.fragment_shader = depth_fragment;
			info.depth_write = true;
			info.no_color_write = true;
			objects->plant_depth_pipelines[cut_out] = gpu_make_pipeline(&info, cut_out != 0 ? "plants' depth (alpha tested)" : "plants' depth");
		}
		if (depth_fragment != NULL)
		{
			gpu_release_shader(depth_fragment);
		}
	}

	gpu_shader_t *shaders[5] = { vertex, fragment, bark_fragment, shadow_vertex, shadow_fragment };

	for (int i = 0; i < 5; i++)
	{
		if (shaders[i] != NULL)
		{
			gpu_release_shader(shaders[i]);
		}
	}
	if (!ok)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Objects: no plant shaders (%s): the plants are not drawn", SDL_GetError());
	}
	return ok;
}

// The camera's pipelines for the packed vertices (objects.h,
// packed_pipelines), each as its twin for the floats is made above, with
// the packed vertices' shader and layout. With the texture table alone
// (what unpacks a model's vertices is in its draws' records), and all of
// them or none: packed_ready
static void create_packed_pipelines(objects_t *objects)
{
	gpu_shader_t *shaders[16] = { NULL };
	gpu_pipeline_info_t info;
	bool ready = true;

	objects->packed_ready = false;
	if (!gpu_table_available())
	{
		return;
	}
	shaders[0] = load_material_shader("object_packed.vert", 0, 0, 2);
	shaders[1] = load_material_shader("object.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	shaders[2] = load_material_shader("prop_packed.vert", 0, 0, 1);
	shaders[3] = load_material_shader("prop.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	shaders[4] = load_material_shader("rock.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	shaders[5] = load_material_shader("building_packed.vert", 0, 0, 1);
	shaders[6] = load_material_shader("building.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	shaders[7] = load_material_shader("plant_packed.vert", 4, 0, 2);
	shaders[8] = load_material_shader("plant.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	shaders[9] = load_material_shader("plant_bark.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	shaders[10] = load_material_shader("plant_depth.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	shaders[11] = load_material_shader("object_shadow_packed.vert", 0, 0, 1);
	shaders[12] = load_material_shader("object_shadow.frag", 1, 0, 2);
	shaders[13] = load_material_shader("plant_shadow_packed.vert", 0, 0, 2);
	shaders[14] = load_material_shader("prop_shell_packed.vert", 0, 0, 2);
	shaders[15] = load_material_shader("prop_shell.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	// The shadow maps' (create_pipelines, create_plant_pipelines: as theirs)
	if (shaders[11] != NULL && shaders[12] != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = shaders[11];
		info.fragment_shader = shaders[12];
		info.vertex_buffers = packed_vertex_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = packed_vertex_attributes;
		info.vertex_attribute_count = 6;
		info.cull = SDL_GPU_CULLMODE_NONE;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		info.depth_only = true;
		info.depth_bias_constant = 4.0f;
		info.depth_bias_slope = 2.0f;
		objects->packed_pipelines[OBJECTS_PACKED_SHADOWS] = gpu_make_pipeline(&info, "object shadows, packed vertices");
	}
	if (shaders[13] != NULL && shaders[12] != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = shaders[13];
		info.fragment_shader = shaders[12];
		info.vertex_buffers = packed_plant_vertex_buffers;
		info.vertex_buffer_count = 3;
		info.vertex_attributes = packed_plant_shadow_vertex_attributes;
		info.vertex_attribute_count = 5;
		info.cull = SDL_GPU_CULLMODE_NONE;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		info.depth_only = true;
		info.depth_bias_constant = 4.0f;
		info.depth_bias_slope = 2.0f;
		objects->packed_pipelines[OBJECTS_PACKED_PLANT_SHADOWS] = gpu_make_pipeline(&info, "plant shadows, packed vertices");
	}
	// The moss's shells' (create_prop_pipeline)
	if (shaders[14] != NULL && shaders[15] != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = shaders[14];
		info.fragment_shader = shaders[15];
		info.vertex_buffers = packed_vertex_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = packed_vertex_attributes;
		info.vertex_attribute_count = 7;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		objects->packed_pipelines[OBJECTS_PACKED_MOSS_SHELLS] = gpu_make_pipeline(&info, "moss shells, packed vertices");
	}
	// The objects' (create_pipelines)
	if (shaders[0] != NULL && shaders[1] != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = shaders[0];
		info.fragment_shader = shaders[1];
		info.vertex_buffers = packed_vertex_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = packed_vertex_attributes;
		info.vertex_attribute_count = 8;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		objects->packed_pipelines[OBJECTS_PACKED_OTHERS] = gpu_make_pipeline(&info, "objects, packed vertices");
		objects->packed_pipelines[OBJECTS_PACKED_OTHERS_ALPHA_CULLED] = gpu_make_pipeline(&info, "objects (alpha tested, one sided), packed vertices");
		info.cull = SDL_GPU_CULLMODE_NONE;
		objects->packed_pipelines[OBJECTS_PACKED_OTHERS_ALPHA] = gpu_make_pipeline(&info, "objects (alpha tested), packed vertices");
	}
	// The props' and the stone's (create_prop_pipeline, create_rock_pipeline)
	for (int rock = 0; rock < 2; rock++)
	{
		if (shaders[2] != NULL && shaders[3 + rock] != NULL)
		{
			SDL_zero(info);
			info.vertex_shader = shaders[2];
			info.fragment_shader = shaders[3 + rock];
			info.vertex_buffers = packed_vertex_buffers;
			info.vertex_buffer_count = 2;
			info.vertex_attributes = packed_vertex_attributes;
			info.vertex_attribute_count = 7;
			info.cull = SDL_GPU_CULLMODE_BACK;
			info.depth_test = true;
			info.depth_write = true;
			info.multisampled = true;
			info.alpha_to_coverage = true;
			objects->packed_pipelines[rock != 0 ? OBJECTS_PACKED_ROCKS : OBJECTS_PACKED_PROPS]
				= gpu_make_pipeline(&info, rock != 0 ? "rocks, packed vertices" : "props, packed vertices");
		}
	}
	// The buildings' (create_building_pipeline)
	if (shaders[5] != NULL && shaders[6] != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = shaders[5];
		info.fragment_shader = shaders[6];
		info.vertex_buffers = packed_building_vertex_buffers;
		info.vertex_buffer_count = 3;
		info.vertex_attributes = packed_building_vertex_attributes;
		info.vertex_attribute_count = SDL_arraysize(packed_building_vertex_attributes);
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		objects->packed_pipelines[OBJECTS_PACKED_BUILDINGS] = gpu_make_pipeline(&info, "buildings, packed vertices");
	}
	// The plants' (create_plant_pipelines)
	if (shaders[7] != NULL && shaders[8] != NULL && shaders[9] != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = shaders[7];
		info.vertex_buffers = packed_plant_vertex_buffers;
		info.vertex_buffer_count = 3;
		info.vertex_attributes = packed_plant_vertex_attributes;
		info.vertex_attribute_count = 8;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.fragment_shader = shaders[9];
		info.alpha_to_coverage = false;
		objects->packed_pipelines[OBJECTS_PACKED_PLANTS] = gpu_make_pipeline(&info, "plants, packed vertices");
		info.fragment_shader = shaders[8];
		info.alpha_to_coverage = true;
		info.cull = SDL_GPU_CULLMODE_NONE;
		objects->packed_pipelines[OBJECTS_PACKED_PLANTS_ALPHA] = gpu_make_pipeline(&info, "plants (alpha tested), packed vertices");
		{
			gpu_shader_t *lit_fragment = load_material_shader("plant_leaves_lit.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);

			if (lit_fragment != NULL)
			{
				gpu_pipeline_info_t lit = info;

				lit.fragment_shader = lit_fragment;
				lit.alpha_to_coverage = false;
				lit.depth_write = false;
				lit.depth_compare = SDL_GPU_COMPAREOP_EQUAL;
				objects->packed_pipelines[OBJECTS_PACKED_PLANTS_LEAVES_LIT] = gpu_make_pipeline(&lit, "plants' leaves (lit after their depth), packed vertices");
				gpu_release_shader(lit_fragment);
			}
		}
		for (int cut_out = 0; cut_out < 2 && shaders[10] != NULL; cut_out++)
		{
			SDL_zero(info);
			info.vertex_shader = shaders[7];
			info.vertex_buffers = packed_plant_vertex_buffers;
			info.vertex_buffer_count = 3;
			info.vertex_attributes = packed_plant_vertex_attributes;
			info.vertex_attribute_count = 8;
			info.cull = cut_out != 0 ? SDL_GPU_CULLMODE_NONE : SDL_GPU_CULLMODE_BACK;
			info.depth_test = true;
			info.multisampled = true;
			info.alpha_to_coverage = true;
			info.fragment_shader = shaders[10];
			info.depth_write = true;
			info.no_color_write = true;
			objects->packed_pipelines[cut_out != 0 ? OBJECTS_PACKED_PLANTS_DEPTH_ALPHA : OBJECTS_PACKED_PLANTS_DEPTH]
				= gpu_make_pipeline(&info, cut_out != 0 ? "plants' depth (alpha tested), packed vertices" : "plants' depth, packed vertices");
		}
	}
	for (int i = 0; i < 16; i++)
	{
		if (shaders[i] != NULL)
		{
			gpu_release_shader(shaders[i]);
		}
	}
	// (ready: a twin for each of the floats' pipelines that is there)
	{
		gpu_pipeline_t *floats[OBJECTS_PACKED_PIPELINES] =
		{
			objects->pipeline, objects->alpha_pipeline, objects->alpha_culled_pipeline, objects->prop_pipeline, objects->rock_pipeline,
			objects->building_pipeline, objects->plant_pipeline, objects->plant_alpha_pipeline, objects->plant_leaves_lit_pipeline,
			objects->plant_depth_pipelines[0], objects->plant_depth_pipelines[1], objects->shadow_pipeline, objects->plant_shadow_pipeline,
			objects->prop_shell_pipeline,
		};

		for (int i = 0; i < OBJECTS_PACKED_PIPELINES; i++)
		{
			ready = ready && (floats[i] == NULL || objects->packed_pipelines[i] != NULL);
		}
	}
	objects->packed_ready = ready;
	if (!ready)
	{
		SDL_Log("Objects: no packed vertices (some of their pipelines could not be made: %s): the floats alone", SDL_GetError());
	}
}

static bool create_pipelines(objects_t *objects)
{
	gpu_shader_t *vertex = load_material_shader("object.vert", 0, 0, 2);
	gpu_shader_t *fragment = load_material_shader("object.frag", OBJECT_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_shader_t *shadow_vertex = load_material_shader("object_shadow.vert", 0, 0, 1);
	gpu_shader_t *shadow_fragment = load_material_shader("object_shadow.frag", 1, 0, 2);
	gpu_pipeline_info_t info;
	bool ok = vertex != NULL && fragment != NULL && shadow_vertex != NULL && shadow_fragment != NULL;

	if (ok)
	{
		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = object_vertex_buffers;
		info.vertex_buffer_count = 3;
		info.vertex_attributes = object_vertex_attributes;
		info.vertex_attribute_count = 8;
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		objects->pipeline = gpu_make_pipeline(&info, "objects");
		objects->alpha_culled_pipeline = gpu_make_pipeline(&info, "objects (alpha tested, one sided)");
		info.cull = SDL_GPU_CULLMODE_NONE;
		objects->alpha_pipeline = gpu_make_pipeline(&info, "objects (alpha tested)");

		info.vertex_shader = shadow_vertex;
		info.fragment_shader = shadow_fragment;
		info.vertex_buffer_count = 2;
		info.vertex_attribute_count = 6;
		info.depth_only = true;
		info.depth_bias_constant = 4.0f;
		info.depth_bias_slope = 2.0f;
		objects->shadow_pipeline = gpu_make_pipeline(&info, "object shadows");
		objects->shadow_alpha_pipeline = objects->shadow_pipeline;
		ok = objects->pipeline != NULL && objects->alpha_pipeline != NULL && objects->shadow_pipeline != NULL;
	}
	gpu_release_shader(vertex);
	gpu_release_shader(fragment);
	gpu_release_shader(shadow_vertex);
	gpu_release_shader(shadow_fragment);
	// The impostors (impostors.h): a square per instance, from the
	// instance buffer alone (its corners from the vertex index)
	if (ok)
	{
		static const SDL_GPUVertexBufferDescription impostor_buffers[1] =
		{
			{ 0, sizeof(float) * INSTANCE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
		};
		// (an impostor's instance: placement, rotation, fade; then its
		// model's sphere and its layer and look, objects_cull.comp)
		static const SDL_GPUVertexAttribute impostor_attributes[5] =
		{
			{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
			{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
			{ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 8 },
			{ 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 9 },
			{ 4, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 13 },
		};
		static const uint16_t square[6] = { 0, 1, 2, 2, 1, 3 };
		gpu_shader_t *impostor_vertex = gpu_load_shader("impostor.vert", 4, 0, 2);
		gpu_shader_t *impostor_fragment = gpu_load_shader("impostor.frag", IMPOSTOR_FRAGMENT_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);

		if (impostor_vertex != NULL && impostor_fragment != NULL)
		{
			SDL_zero(info);
			info.vertex_shader = impostor_vertex;
			info.fragment_shader = impostor_fragment;
			info.vertex_buffers = impostor_buffers;
			info.vertex_buffer_count = 1;
			info.vertex_attributes = impostor_attributes;
			info.vertex_attribute_count = 5;
			info.cull = SDL_GPU_CULLMODE_NONE;
			info.depth_test = true;
			info.depth_write = true;
			info.multisampled = true;
			info.alpha_to_coverage = true;
			objects->impostor_pipeline = gpu_make_pipeline(&info, "impostors");
		}
		// Their shadows in the far shadow map: the same instances, the
		// depth alone
		{
			gpu_shader_t *shadow_vertex = gpu_load_shader("impostor_shadow.vert", 0, 0, 1);
			gpu_shader_t *shadow_fragment = gpu_load_shader("impostor_shadow.frag", 2, 0, 0);

			if (shadow_vertex != NULL && shadow_fragment != NULL)
			{
				SDL_zero(info);
				info.vertex_shader = shadow_vertex;
				info.fragment_shader = shadow_fragment;
				info.vertex_buffers = impostor_buffers;
				info.vertex_buffer_count = 1;
				info.vertex_attributes = impostor_attributes;
				info.vertex_attribute_count = 5;
				info.cull = SDL_GPU_CULLMODE_NONE;
				info.depth_test = true;
				info.depth_write = true;
				info.depth_only = true;
				info.depth_bias_constant = 4.0f;
				info.depth_bias_slope = 2.0f;
				objects->impostor_shadow_pipeline = gpu_make_pipeline(&info, "impostor shadows");
			}
			if (shadow_vertex != NULL)
			{
				gpu_release_shader(shadow_vertex);
			}
			if (shadow_fragment != NULL)
			{
				gpu_release_shader(shadow_fragment);
			}
		}
		if (impostor_vertex != NULL)
		{
			gpu_release_shader(impostor_vertex);
		}
		if (impostor_fragment != NULL)
		{
			gpu_release_shader(impostor_fragment);
		}
		objects->impostor_group = gpu_group_create(GPU_LEVEL_MATERIAL, "impostors");
		objects->impostor_shadow_group = gpu_group_create(GPU_LEVEL_MATERIAL, "impostors, shadow");
		objects->occlusion_debug_group = gpu_group_create(GPU_LEVEL_DRAW, "occlusion debug");
		objects->impostor_index_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, sizeof(square));
		if (objects->impostor_index_buffer != NULL)
		{
			gpu_upload_buffer(objects->impostor_index_buffer, 0, square, sizeof(square));
		}
		// Without them, the objects are drawn whole at every distance
		if (objects->impostor_pipeline == NULL || objects->impostor_index_buffer == NULL)
		{
			SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Objects: no impostors (%s)", SDL_GetError());
		}
	}
	if (ok)
	{
		// (two samplers: the ground's heights and the water on it)
		gpu_compute_layout_t cull_layout = { 2, 8, 7, 1, 256, 0, 0 };
		gpu_compute_layout_t update_layout = { 0, 1, 2, 1, 256, 0, 0 };

		create_plant_pipelines(objects);
		objects->prop_pipeline = create_prop_pipeline(false);
		objects->prop_shell_pipeline = objects->prop_pipeline != NULL ? create_prop_pipeline(true) : NULL;
		objects->rock_pipeline = objects->prop_pipeline != NULL ? create_rock_pipeline(false) : NULL;
		objects->building_pipeline = create_building_pipeline();
		create_packed_pipelines(objects);
		objects->cull_pipeline = gpu_load_compute("objects_cull.comp", &cull_layout);
		objects->cull_subgroups_pipeline = gpu.vulkan_11 ? gpu_load_compute("objects_cull.comp.subgroups", &cull_layout) : NULL;
		objects->update_pipeline = gpu_load_compute("objects_update.comp", &update_layout);
		// (the debug view's: the culling always has a buffer to bind; the
		// view itself may be missing)
		// (bound where the ground's heights or the water are not there: never read)
		objects->no_water_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		objects->occlusion_debug_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE
			| SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, OCCLUSION_DEBUG_BYTES);
		objects->occlusion_debug_pipeline = create_occlusion_debug_pipeline();
		objects->occlusion_boxes_pipeline = create_occlusion_boxes_pipeline();
		ok = objects->cull_pipeline != NULL && objects->update_pipeline != NULL && objects->occlusion_debug_buffer != NULL;
	}
	return ok;
}

bool objects_create(objects_t *objects, const terrain_t *terrain, const settings_t *settings)
{
	SDL_zerop(objects);
	objects->windows_by_hour = true;
	objects->windows_minute = -1;
	objects->draw_distance_scale = SDL_max(settings->objects.draw_distance_scale, 0.01f);
	if (!create_pipelines(objects))
	{
		return false;
	}
	trace_mark("pipelines (their shaders)");

	if (!objects_resize_map(objects, terrain))
	{
		return false;
	}
	trace_mark("the map's grid");

	// (before any texture of theirs is loaded)
	texture_cache_set_halvings(settings->render.object_texture_halvings);
	object_texture_cache_initialize(&objects->textures, settings->render.anisotropy);
	objects->textures.streaming = settings->render.texture_streaming;
	objects->texture_full_meters = settings->render.texture_full_meters;
	object_types_load(&objects->types);
	trace_mark("objects.ini");
	load_models(objects);
	trace_mark("models and textures");
	objects->impostors_enabled = settings->objects.impostors;
	objects->plant_impostors = settings->objects.plant_impostors;
	objects->lod_enabled = settings->objects.lod;
	objects->lod_distance_scale = settings->objects.lod_distance_scale;
	objects->lod_foliage_kept = settings->objects.lod_foliage_kept;
	objects->leaves_prepass = settings->objects.leaves_prepass;
	objects->leaves_before_bark = settings->objects.leaves_before_bark;
	objects->impostor_least_meters = settings->objects.impostor_least_meters;
	objects->lod_full_detail_meters = settings->objects.lod_full_detail_meters;
	objects->prop_lod_pixels = settings->objects.prop_lod_pixels;
	objects->cull_shrink = settings->objects.cull_shrink;
	objects->occlusion_shrink = settings->objects.occlusion_shrink;
	objects->underwater_hide_meters = settings->objects.underwater_hide_meters;
	if (objects->impostor_pipeline != NULL)
	{
		impostor_baker_create(&objects->impostor_baker);
	}
	trace_mark("impostor baker");
	objects->impostors_pending = true;
	// Types ranked by draw distance, farthest first
	objects->type_rank = SDL_calloc((size_t)SDL_max(objects->types.type_count, 1), sizeof(int));
	if (objects->type_rank == NULL)
	{
		return false;
	}
	for (int t = 0; t < objects->types.type_count; t++)
	{
		int rank = 0;

		for (int other = 0; other < objects->types.type_count; other++)
		{
			float mine = objects->types.types[t].draw_distance_meters;
			float theirs = objects->types.types[other].draw_distance_meters;

			if (theirs > mine || (theirs == mine && other < t))
			{
				rank++;
			}
		}
		objects->type_rank[t] = rank;
	}
	return true;
}

bool objects_resize_map(objects_t *objects, const terrain_t *terrain)
{
	float map_meters = (float)terrain->size * terrain->cell_size_meters;
	int cell_count;

	SDL_free(objects->grid_first);
	SDL_free(objects->ray_cell_stamps);
	objects->ray_cell_stamps = NULL;
	SDL_free(objects->grid_minimum_y);
	SDL_free(objects->grid_maximum_y);
	SDL_free(objects->grid_draw_distance);
	objects->grid_size = SDL_max(1, (int)SDL_ceilf(map_meters / OBJECTS_GRID_CELL_METERS));
	cell_count = objects->grid_size * objects->grid_size;
	// One more for the free objects after the cells
	objects->grid_first = SDL_calloc((size_t)cell_count + 2, sizeof(int));
	objects->grid_minimum_y = SDL_calloc((size_t)cell_count, sizeof(float));
	objects->grid_maximum_y = SDL_calloc((size_t)cell_count, sizeof(float));
	objects->grid_draw_distance = SDL_calloc((size_t)cell_count, sizeof(float));
	objects->instance_count = 0;
	objects->window_id_count = 0;
	objects->floating_count = 0;
	release_all_slots(objects);
	objects->generation++;
	objects->grid_dirty = true;
	objects->far_shadow_dirty = true;
	objects->near_shadow_dirty = true;
	return objects->grid_first != NULL && objects->grid_minimum_y != NULL && objects->grid_maximum_y != NULL
		&& objects->grid_draw_distance != NULL;
}

// The shared buffers put aside (objects.h, old_pool_buffers) for the ones
// made anew to copy from, with their models' bases; let go outright if
// some are aside already (none made since: those are the ones the bases
// kept there tell of)
static void retire_pool(objects_t *objects)
{
	gpu_buffer_t **buffers[8] = { &objects->pool_vertex_buffer, &objects->pool_index_buffer, &objects->pool_tangent_buffer,
		&objects->pool_weathering_buffer, &objects->plant_pool_vertex_buffer, &objects->plant_pool_tangent_buffer,
		&objects->plant_pool_data_buffer, &objects->plant_pool_index_buffer };
	bool aside = false;

	for (int i = 0; i < 8; i++)
	{
		aside = aside || objects->old_pool_buffers[i] != NULL;
	}
	for (int i = 0; i < 8; i++)
	{
		if (*buffers[i] == NULL)
		{
			continue;
		}
		if (aside || objects->pool_kept_bases == NULL)
		{
			gpu_release_buffer(*buffers[i]);
		}
		else
		{
			objects->old_pool_buffers[i] = *buffers[i];
		}
		*buffers[i] = NULL;
	}
	if (!aside && objects->pool_kept_bases != NULL)
	{
		SDL_free(objects->old_pool_bases);
		objects->old_pool_bases = objects->pool_kept_bases;
		objects->old_pool_model_count = objects->pool_kept_model_count;
		objects->pool_kept_bases = NULL;
		objects->pool_kept_model_count = 0;
	}
	objects->plant_pool_models = 0;
}

// The buffers put aside let go (the new ones have copied from them, or
// none could be made)
static void release_old_pool(objects_t *objects)
{
	for (int i = 0; i < 8; i++)
	{
		if (objects->old_pool_buffers[i] != NULL)
		{
			gpu_release_buffer(objects->old_pool_buffers[i]);
			objects->old_pool_buffers[i] = NULL;
		}
	}
	SDL_free(objects->old_pool_bases);
	objects->old_pool_bases = NULL;
	objects->old_pool_model_count = 0;
}

// (while the tables are made: in them, but a draw of its is still made
// from its own buffers)
#define MODEL_IN_POOL_AND_OWN 2
// Whether a model's geometry is in the shared buffers (objects.h,
// model_in_pool), and that told of it
static bool model_in_pool(const objects_t *objects, int model)
{
	return model >= 0 && model < objects->model_in_pool_capacity && objects->model_in_pool[model] != 0;
}

static void set_model_in_pool(objects_t *objects, int model, bool in_pool)
{
	if (model < 0)
	{
		return;
	}
	// (another model's geometry: the rays' structure of the one before goes)
	if (!in_pool && model < objects->ray_bottom_capacity)
	{
		if (objects->ray_bottoms[model] != NULL)
		{
			gpu_ray_structure_release(objects->ray_bottoms[model]);
			objects->ray_bottoms[model] = NULL;
			objects->ray_bottom_count--;
			objects->ray_bottom_triangles -= objects->ray_bottom_triangle_counts[model];
			objects->ray_bottom_triangle_counts[model] = 0;
			// (the scene's structure still tells of it: made again, which
			// the cells' stamp asks for, ray_scene.c)
			objects->grid_stamp++;
		}
		objects->ray_bottom_tried[model] = 0;
	}
	if (model >= objects->model_in_pool_capacity)
	{
		int capacity = SDL_max(objects->model_count, model + 1) + 64;
		uint8_t *grown = in_pool ? SDL_realloc(objects->model_in_pool, (size_t)capacity) : NULL;

		if (grown == NULL)
		{
			return;
		}
		SDL_memset(grown + objects->model_in_pool_capacity, 0, (size_t)(capacity - objects->model_in_pool_capacity));
		objects->model_in_pool = grown;
		objects->model_in_pool_capacity = capacity;
	}
	objects->model_in_pool[model] = in_pool ? 1 : 0;
}

// Whether the shared buffers made anew take a model's geometry from the
// ones put aside: it was in them, and they and its bases there are kept
// (plants: the plants' four)
static bool model_from_old_pool(const objects_t *objects, int model, bool plants)
{
	return model_in_pool(objects, model) && objects->old_pool_bases != NULL && model < objects->old_pool_model_count
		&& objects->old_pool_buffers[plants ? 4 : 0] != NULL && objects->old_pool_buffers[plants ? 7 : 1] != NULL;
}

// Where a model's geometry is in the shared buffers, for the impostors'
// baker (impostors.h), its own buffers let go: in the ones there are, or,
// the tables let go and not made again yet, in the ones put aside. False:
// in neither
static bool model_card_geometry(const objects_t *objects, int m, impostor_geometry_t *geometry)
{
	const object_model_t *model = &objects->models[m];
	bool plants = model->plant;
	gpu_buffer_t *buffers[4] = { NULL, NULL, NULL, NULL };   // vertices, tangents, a plant's data, indices
	const uint32_t *bases = NULL;

	if (!model_in_pool(objects, m))
	{
		return false;
	}
	if (objects->pool_kept_bases != NULL && m < objects->pool_kept_model_count
		&& (plants ? objects->plant_pool_vertex_buffer != NULL && m < objects->plant_pool_models : objects->pool_vertex_buffer != NULL))
	{
		bases = objects->pool_kept_bases;
		buffers[0] = plants ? objects->plant_pool_vertex_buffer : objects->pool_vertex_buffer;
		buffers[1] = plants ? objects->plant_pool_tangent_buffer : objects->pool_tangent_buffer;
		buffers[2] = plants ? objects->plant_pool_data_buffer : NULL;
		buffers[3] = plants ? objects->plant_pool_index_buffer : objects->pool_index_buffer;
	}
	else if (model_from_old_pool(objects, m, plants))
	{
		bases = objects->old_pool_bases;
		buffers[0] = objects->old_pool_buffers[plants ? 4 : 0];
		buffers[1] = objects->old_pool_buffers[plants ? 5 : 2];
		buffers[2] = plants ? objects->old_pool_buffers[6] : NULL;
		buffers[3] = objects->old_pool_buffers[plants ? 7 : 1];
	}
	if (bases == NULL || buffers[0] == NULL || buffers[1] == NULL || buffers[3] == NULL || (plants && buffers[2] == NULL))
	{
		return false;
	}
	geometry->vertex_buffer = buffers[0];
	geometry->vertex_offset = (uint32_t)OBJECT_MODEL_VERTEX_BYTES * bases[2 * m + 1];
	geometry->tangent_buffer = buffers[1];
	geometry->tangent_offset = (uint32_t)sizeof(float) * 4 * bases[2 * m + 1];
	geometry->plant_buffer = buffers[2];
	geometry->plant_offset = (uint32_t)sizeof(float) * (uint32_t)OBJECT_PLANT_VERTEX_FLOATS * bases[2 * m + 1];
	geometry->index_buffer = buffers[3];
	geometry->index_offset = (uint32_t)sizeof(uint32_t) * bases[2 * m];
	return true;
}

// The baker told where a model's geometry is (its own buffers, or the
// shared ones if those are let go). False: nowhere now
static bool baker_takes_model(objects_t *objects, int m, impostor_geometry_t *geometry)
{
	objects->impostor_baker.geometry = NULL;
	if (objects->models[m].vertex_buffer != NULL)
	{
		return true;
	}
	if (!model_card_geometry(objects, m, geometry))
	{
		return false;
	}
	objects->impostor_baker.geometry = geometry;
	return true;
}

// The tables built from the models (upload_tables): let go, to be built
// again before the next draw
static void release_tables_keeping(objects_t *objects, bool keep_pool);

static void release_tables(objects_t *objects)
{
	release_tables_keeping(objects, false);
}

// The draw tables let go (made again before the next draw); keep_pool:
// the shadows' shared buffers kept as they are (only procedural models,
// which are never in them, came since)
static void release_tables_keeping(objects_t *objects, bool keep_pool)
{
	gpu_buffer_t **buffers[] = { &objects->nearest_buffer, &objects->type_buffer, &objects->model_buffer, &objects->draw_buffer };

	// (the shared buffers, the plants' with them: kept as they are, or put
	// aside for the ones made anew to copy from)
	objects->pool_kept = keep_pool && objects->pool_vertex_buffer != NULL && objects->pool_kept_bases != NULL;
	if (!objects->pool_kept)
	{
		retire_pool(objects);
	}
	for (size_t i = 0; i < SDL_arraysize(buffers); i++)
	{
		if (*buffers[i] != NULL)
		{
			gpu_release_buffer(*buffers[i]);
			*buffers[i] = NULL;
		}
	}
	for (int p = 0; p < OBJECTS_PASSES; p++)
	{
		gpu_buffer_t **pass_buffers[] = { &objects->count_buffers[p], &objects->argument_storage[p], &objects->argument_buffers[p] };

		for (size_t k = 0; k < SDL_arraysize(pass_buffers); k++)
		{
			if (*pass_buffers[k] != NULL)
			{
				gpu_release_buffer(*pass_buffers[k]);
				*pass_buffers[k] = NULL;
			}
		}
	}
	SDL_free(objects->draw_models);
	SDL_free(objects->draw_materials);
	SDL_free(objects->draw_classes);
	SDL_free(objects->draw_levels);
	SDL_free(objects->draw_flags);
	objects->draw_flags = NULL;
	objects->classes_ready = false;
	objects->draw_models = NULL;
	objects->draw_materials = NULL;
	objects->draw_classes = NULL;
	objects->draw_class_capacity = 0;
	objects->draw_levels = NULL;
	objects->draw_count = 0;
	objects->draw_table_stamp++;
	objects->shadow_batch_count = 0;
	objects->building_batch_count = 0;
	objects->farthest_draw_type_count = -1;
	objects->loose_valid = false;
	objects->gpu_tables_ready = false;
	objects->tables_serial++;
}

static void swap_material_texture(object_material_t *material, gpu_texture_t *old_texture, gpu_texture_t *new_texture)
{
	gpu_texture_t **slots[4] = { &material->texture, &material->normal_texture, &material->orm_texture, &material->emissive_texture };

	for (int i = 0; i < 4; i++)
	{
		if (*slots[i] == old_texture)
		{
			*slots[i] = new_texture;
		}
	}
}

// Whether a model gets an impostor: the model of a type that wants one
// (not a damaged or destroyed look), and worth one
static bool wants_impostor(const objects_t *objects, int model)
{
	// The plants only if asked (objects.plant_impostors): theirs are still,
	// in no season, where their levels of detail sway and turn
	if (!objects->plant_impostors && model >= 0 && model < objects->model_count && objects->models[model].plant)
	{
		return false;
	}
	for (int t = 0; t < objects->types.type_count; t++)
	{
		const object_type_t *type = &objects->types.types[t];

		if (type->model == model && type->impostor)
		{
			return impostor_worth_one(&objects->models[model]);
		}
	}
	return false;
}

// Every impostor into its kind's arrays (objects_t.impostor_arrays), a layer
// each: the newly made from their own atlases (let go after), the rest from
// the arrays before. Outside a frame. False if the arrays could not be made
// (none drawn then)
static bool build_impostor_arrays(objects_t *objects)
{
	gpu_texture_t *arrays[2][2] = { { NULL, NULL }, { NULL, NULL } };
	int counts[2] = { 0, 0 };
	int sizes[2][2] = { { IMPOSTOR_ATLAS_PIXELS, IMPOSTOR_ATLAS_PIXELS },
		{ IMPOSTOR_PLANT_AZIMUTHS * IMPOSTOR_PLANT_CELL_PIXELS, IMPOSTOR_PLANT_ELEVATIONS * IMPOSTOR_PLANT_CELL_PIXELS } };
	bool ok = true;

	for (int m = 0; m < objects->impostor_capacity; m++)
	{
		const impostor_t *impostor = &objects->impostors[m];

		if (impostor->albedo_blocks != NULL || impostor->in_array)
		{
			counts[impostor->month_index >= 0 ? 1 : 0]++;
		}
	}
	for (int kind = 0; kind < 2 && ok; kind++)
	{
		for (int k = 0; k < 2 && counts[kind] > 0; k++)
		{
			// (compressed, the levels impostor.frag reads)
			arrays[kind][k] = texture_cache_create_array((uint32_t)sizes[kind][0], (uint32_t)sizes[kind][1], (uint32_t)counts[kind],
				IMPOSTOR_ATLAS_LEVELS);
			ok = ok && arrays[kind][k] != NULL;
		}
	}
	// (the newly made's atlases and their mipmaps are still on their way up)
	gpu_flush_uploads();
	gpu_submit_work(NULL);
	counts[0] = 0;
	counts[1] = 0;
	for (int m = 0; m < objects->impostor_capacity && ok; m++)
	{
		impostor_t *impostor = &objects->impostors[m];
		int kind = impostor->month_index >= 0 ? 1 : 0;
		int levels = (int)gpu_mip_count((uint32_t)sizes[kind][0], (uint32_t)sizes[kind][1]);

		if (impostor->albedo_blocks == NULL && !impostor->in_array)
		{
			continue;
		}
		for (int k = 0; k < 2; k++)
		{
			// (a newly made's: its blocks sent up below, none copied)
			gpu_texture_t *from = impostor->albedo_blocks != NULL ? NULL : objects->impostor_arrays[kind][k];
			int copied_levels = SDL_min(levels, IMPOSTOR_ATLAS_LEVELS);

			for (int level = 0; level < copied_levels && from != NULL && ok; level++)
			{
				ok = gpu_copy_texture(from, (uint32_t)level, (uint32_t)impostor->layer, arrays[kind][k], (uint32_t)level, (uint32_t)counts[kind],
					SDL_max((uint32_t)sizes[kind][0] >> level, 1u), SDL_max((uint32_t)sizes[kind][1] >> level, 1u));
			}
		}
		impostor->layer = counts[kind]++;
	}
	// (the copies sent before the old arrays are let go below)
	gpu_submit_work(NULL);
	// The newly made's atlases: their blocks up into their layers
	for (int m = 0; m < objects->impostor_capacity && ok; m++)
	{
		const impostor_t *impostor = &objects->impostors[m];
		int kind = impostor->month_index >= 0 ? 1 : 0;

		if (impostor->albedo_blocks != NULL)
		{
			texture_cache_upload_layer(arrays[kind][0], (uint32_t)impostor->layer, (uint32_t)sizes[kind][0], (uint32_t)sizes[kind][1],
				IMPOSTOR_ATLAS_LEVELS, impostor->albedo_blocks);
			texture_cache_upload_layer(arrays[kind][1], (uint32_t)impostor->layer, (uint32_t)sizes[kind][0], (uint32_t)sizes[kind][1],
				IMPOSTOR_ATLAS_LEVELS, impostor->normal_blocks);
		}
	}
	if (ok)
	{
		gpu_flush_uploads();
		gpu_submit_work(NULL);
	}
	// The newly made let go (now in the arrays), the arrays before too
	for (int m = 0; m < objects->impostor_capacity; m++)
	{
		impostor_t *impostor = &objects->impostors[m];

		if (impostor->albedo_blocks == NULL && !impostor->in_array)
		{
			continue;
		}
		if (impostor->albedo_blocks != NULL)
		{
			SDL_free(impostor->albedo_blocks);
			SDL_free(impostor->normal_blocks);
			impostor->albedo_blocks = NULL;
			impostor->normal_blocks = NULL;
		}
		impostor->in_array = ok;
	}
	for (int kind = 0; kind < 2; kind++)
	{
		for (int k = 0; k < 2; k++)
		{
			if (objects->impostor_arrays[kind][k] != NULL)
			{
				gpu_release_texture(objects->impostor_arrays[kind][k]);
			}
			objects->impostor_arrays[kind][k] = ok ? arrays[kind][k] : NULL;
			if (!ok && arrays[kind][k] != NULL)
			{
				gpu_release_texture(arrays[kind][k]);
			}
		}
	}
	if (!ok)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Impostors: cannot gather them in arrays (%s); far objects are drawn whole", SDL_GetError());
	}
	return ok;
}

// Whether every texture of a model has all its levels (object_model.h's
// streaming): a picture baked of it is of the textures themselves
static bool model_textures_whole(objects_t *objects, int m)
{
	const object_model_t *model = &objects->models[m];

	for (int k = 0; k < model->material_count; k++)
	{
		const object_material_t *material = &model->materials[k];
		gpu_texture_t *textures[4] = { material->texture, material->normal_texture, material->orm_texture, material->emissive_texture };

		for (int t = 0; t < 4; t++)
		{
			if (textures[t] != NULL && !object_texture_cache_whole(&objects->textures, textures[t]))
			{
				return false;
			}
		}
	}
	return true;
}

// A model's textures wanted whole, or no longer, for reason (1 its
// impostor, 2 its thumbnail; 4: bound for someone else's drawing since the
// wants were last told, objects_bind_plant_material; 0: the table only
// made as long as the models)
static void want_model_whole(objects_t *objects, int m, uint8_t reason, bool wanted)
{
	if (objects->textures_whole_wanted_capacity < objects->model_count)
	{
		uint8_t *grown = SDL_realloc(objects->textures_whole_wanted, (size_t)objects->model_count);

		if (grown == NULL)
		{
			return;
		}
		SDL_memset(grown + objects->textures_whole_wanted_capacity, 0, (size_t)(objects->model_count - objects->textures_whole_wanted_capacity));
		objects->textures_whole_wanted = grown;
		objects->textures_whole_wanted_capacity = objects->model_count;
	}
	if (wanted)
	{
		objects->textures_whole_wanted[m] |= reason;
	}
	else
	{
		objects->textures_whole_wanted[m] &= (uint8_t)~reason;
	}
}

// The wants are told again every this many frames (a few thousand lookups)
#define TEXTURE_WANT_FRAMES 8

void objects_stream_textures(objects_t *objects)
{
	double seconds = (double)SDL_GetTicksNS() * 1e-9;
	gpu_texture_t *old_texture = NULL;
	gpu_texture_t *new_texture = NULL;

	if (gpu.device == NULL || gpu.command_buffer != NULL || objects->model_count <= 0)
	{
		return;
	}
	// (those made whole for someone who asked for one by name)
	while (object_texture_cache_take_change(&objects->textures, &old_texture, &new_texture))
	{
		for (int m = 0; m < objects->model_count; m++)
		{
			for (int k = 0; k < objects->models[m].material_count; k++)
			{
				swap_material_texture(&objects->models[m].materials[k], old_texture, new_texture);
			}
		}
		gpu_release_texture(old_texture);
	}
	want_model_whole(objects, 0, 0u, false);
	if (++objects->texture_want_frames >= TEXTURE_WANT_FRAMES)
	{
		float full = SDL_max(objects->texture_full_meters, 1.0f);
		// (nothing measured, no grid: all of them whole, as without
		// streaming)
		bool measured = objects->model_distance_measured && objects->model_distance != NULL;

		objects->texture_want_frames = 0;
		object_texture_cache_want_none(&objects->textures);
		for (int m = 0; m < objects->model_count; m++)
		{
			const object_model_t *model = &objects->models[m];
			float distance = measured && m < objects->model_distance_capacity ? objects->model_distance[m] : 0.0f;
			uint32_t left_out = 0;

			// (the loose ones are in no cell: taken for near; so is one a
			// picture waits for)
			if (objects->loose_valid && objects->loose_models != NULL && m < objects->loose_model_count && objects->loose_models[m] != 0)
			{
				distance = 0.0f;
			}
			if (m < objects->textures_whole_wanted_capacity && objects->textures_whole_wanted[m] != 0)
			{
				distance = 0.0f;
				// (bound elsewhere: told again each frame it is)
				objects->textures_whole_wanted[m] &= (uint8_t)~4u;
			}
			if (distance == FLT_MAX)
			{
				continue;
			}
			if (distance > full)
			{
				left_out = (uint32_t)SDL_min(SDL_floorf(SDL_log(distance / full) / SDL_log(2.0f)), 15.0f);
			}
			for (int k = 0; k < model->material_count; k++)
			{
				const object_material_t *material = &model->materials[k];

				object_texture_cache_want(&objects->textures, material->texture, left_out);
				object_texture_cache_want(&objects->textures, material->normal_texture, left_out);
				object_texture_cache_want(&objects->textures, material->orm_texture, left_out);
				object_texture_cache_want(&objects->textures, material->emissive_texture, left_out);
			}
		}
	}
	if (object_texture_cache_stream(&objects->textures, seconds, &old_texture, &new_texture))
	{
		for (int m = 0; m < objects->model_count; m++)
		{
			for (int k = 0; k < objects->models[m].material_count; k++)
			{
				swap_material_texture(&objects->models[m].materials[k], old_texture, new_texture);
			}
		}
		gpu_release_texture(old_texture);
	}
	// (what was released since the last frame out of the draws' records
	// before anything is drawn)
	refresh_draw_records(objects);
}

void objects_update_impostors(objects_t *objects)
{
	bool changed = false;
	int made = 0;
	int baked_before = objects->impostor_baker.baked;
	int loaded_before = objects->impostor_baker.loaded;
	double seconds_before = objects->impostor_baker.seconds;

	if (!objects->impostors_pending || gpu.command_buffer != NULL || gpu.device == NULL)
	{
		return;
	}
	objects->impostors_pending = false;
	if (objects->impostor_baker.bake_pipeline == NULL)
	{
		return;
	}
	if (objects->impostor_capacity < objects->model_count)
	{
		impostor_t *grown = SDL_realloc(objects->impostors, sizeof(impostor_t) * (size_t)objects->model_count);

		if (grown == NULL)
		{
			return;
		}
		SDL_memset(grown + objects->impostor_capacity, 0, sizeof(impostor_t) * (size_t)(objects->model_count - objects->impostor_capacity));
		objects->impostors = grown;
		objects->impostor_capacity = objects->model_count;
	}
	for (int m = 0; m < objects->model_count; m++)
	{
		impostor_t *impostor = &objects->impostors[m];
		bool wanted = wants_impostor(objects, m);
		// (a plant's pictures are of no month, the seasons taken out: what
		// is held stays; impostor_t.month_index only tells a plant's)
		bool held = impostor->albedo_blocks != NULL || impostor->in_array;

		if (wanted && !held)
		{
			// Baked only of textures that are whole (streamed, they may
			// be small now): from the cache if it is there, else its
			// textures are asked for whole and it waits for them
			bool whole = model_textures_whole(objects, m);
			bool waiting = m < objects->textures_whole_wanted_capacity && (objects->textures_whole_wanted[m] & 1u) != 0;
			int held_back_before = objects->impostor_baker.held_back;

			if (waiting && !whole)
			{
				objects->impostors_pending = true;
				continue;
			}
			// (its geometry in the shared buffers alone, and those between
			// two makings of them: tried again)
			impostor_geometry_t geometry;
			bool taken = baker_takes_model(objects, m, &geometry);

			if (!taken)
			{
				objects->impostors_pending = true;
				continue;
			}
			bool made_now = impostor_make(&objects->impostor_baker, impostor, &objects->models[m], &objects->textures, objects->month, whole);

			objects->impostor_baker.geometry = NULL;
			if (made_now)
			{
				made++;
			}
			else if (objects->impostor_baker.held_back != held_back_before)
			{
				want_model_whole(objects, m, 1u, true);
				objects->impostors_pending = true;
				continue;
			}
			want_model_whole(objects, m, 1u, false);
			changed = true;
		}
		else if (!wanted && held)
		{
			impostor_release(impostor);
			changed = true;
		}
	}
	if (changed)
	{
		int total = 0;
		double texels = 0.0;

		// (all of them in the arrays, to be drawn in one call)
		build_impostor_arrays(objects);
		for (int m = 0; m < objects->model_count; m++)
		{
			total += objects->impostors[m].in_array ? 1 : 0;
			texels += objects->impostors[m].in_array ? (double)objects->impostors[m].atlas_width * objects->impostors[m].atlas_height : 0.0;
		}
		SDL_Log("Impostors: %d made (%d baked, %d from the cache) in %.2f s; %d models have one (%.0f MB)", made,
			objects->impostor_baker.baked - baked_before, objects->impostor_baker.loaded - loaded_before,
			objects->impostor_baker.seconds - seconds_before, total,
			// (both atlases' blocks, a byte a texel, their four levels)
			texels * 2.0 * 85.0 / 64.0 / (1024.0 * 1024.0));
		// The culling's tables know which models have one
		release_tables(objects);
	}
}

#define THUMBNAILS_PER_FRAME 12

void objects_update_thumbnails(objects_t *objects)
{
	uint8_t *picture;
	int made = 0;

	if (!objects->thumbnails_wanted || objects->thumbnails_made >= objects->model_count || gpu.device == NULL)
	{
		return;
	}
	if (objects->thumbnail_capacity < objects->model_count)
	{
		gpu_texture_t **grown = SDL_realloc(objects->thumbnails, sizeof(gpu_texture_t *) * (size_t)objects->model_count);

		if (grown == NULL)
		{
			return;
		}
		SDL_memset(grown + objects->thumbnail_capacity, 0, sizeof(gpu_texture_t *) * (size_t)(objects->model_count - objects->thumbnail_capacity));
		objects->thumbnails = grown;
		objects->thumbnail_capacity = objects->model_count;
	}
	picture = SDL_malloc((size_t)IMPOSTOR_THUMBNAIL_PIXELS * IMPOSTOR_THUMBNAIL_PIXELS * 4);
	if (picture == NULL)
	{
		return;
	}
	while (objects->thumbnails_made < objects->model_count && made < THUMBNAILS_PER_FRAME)
	{
		int m = objects->thumbnails_made;

		// (of its textures whole: asked for, and it waits for them)
		if (objects->thumbnails[m] == NULL && objects->models[m].geometry && !model_textures_whole(objects, m))
		{
			want_model_whole(objects, m, 2u, true);
			break;
		}
		want_model_whole(objects, m, 2u, false);
		objects->thumbnails_made++;
		impostor_geometry_t geometry;

		if (objects->thumbnails[m] == NULL && objects->models[m].geometry && baker_takes_model(objects, m, &geometry)
			&& impostor_make_thumbnail(&objects->impostor_baker, &objects->models[m], objects->month, picture))
		{
			objects->thumbnails[m] = object_texture_upload(picture, IMPOSTOR_THUMBNAIL_PIXELS, IMPOSTOR_THUMBNAIL_PIXELS);
		}
		objects->impostor_baker.geometry = NULL;
		made++;
	}
	SDL_free(picture);
}

int objects_procedural_type(objects_t *objects, const char *key, const float *vertices, const float *tangents, uint32_t vertex_count,
	const uint16_t *indices, uint32_t index_count, const object_material_t *material)
{
	object_types_t *types = &objects->types;
	int free_type = -1;

	for (int t = types->type_count - 1; t >= 0 && types->types[t].procedural; t--)
	{
		const object_type_t *type = &types->types[t];

		if (type->model < 0)
		{
			free_type = t;
		}
		else if (type->model < objects->model_count && SDL_strcmp(objects->models[type->model].name, key) == 0)
		{
			return t;
		}
	}
	if (vertices == NULL)
	{
		return -1;
	}
	if (free_type < 0)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Objects: all %d procedural types are taken, '%s' is not made", OBJECT_PROCEDURAL_TYPES, key);
		return -1;
	}
	if (objects->model_count >= objects->model_capacity)
	{
		int capacity = objects->model_capacity + 64;
		object_model_t *grown = SDL_realloc(objects->models, sizeof(object_model_t) * (size_t)capacity);

		if (grown == NULL)
		{
			return -1;
		}
		SDL_memset(grown + objects->model_capacity, 0, sizeof(object_model_t) * 64);
		objects->models = grown;
		objects->model_capacity = capacity;
		grow_material_groups(objects);
	}
	if (!object_model_make(&objects->models[objects->model_count], key, vertices, tangents, vertex_count, indices, index_count, material))
	{
		return -1;
	}
	types->types[free_type].model = objects->model_count++;
	// (the draw tables made again with it, before the next draw; the
	// shared buffers kept: a building's part is copied into the room left
	// in them, alone or with the others made since that draw
	// (append_to_pool; all of them made anew only once that room is full),
	// another's is not in them)
	release_tables_keeping(objects, true);
	// (the grid as it was: no object has the type yet, and its objects
	// come as strays. Marked dirty, every model a cut piece made sorted all
	// the map's objects again, and the physics matched every body again)
	return free_type;
}

bool objects_reload_changed(objects_t *objects)
{
	gpu_texture_t *old_textures[16];
	gpu_texture_t *new_textures[16];
	int swapped = object_texture_cache_reload_changed(&objects->textures, old_textures, new_textures, (int)SDL_arraysize(old_textures));
	bool models_changed = false;

	// Textures of their own files (.e3d models share them): every model
	// that uses one is pointed at the new one
	for (int i = 0; i < swapped; i++)
	{
		for (int m = 0; m < objects->model_count; m++)
		{
			for (int k = 0; k < objects->models[m].material_count; k++)
			{
				if (objects->models[m].materials[k].texture == old_textures[i] && m < objects->impostor_capacity
					&& (objects->impostors[m].albedo_blocks != NULL || objects->impostors[m].in_array))
				{
					// Its pictures, taken again with the new texture
					impostor_release(&objects->impostors[m]);
					objects->impostors_pending = true;
					models_changed = true;
				}
				swap_material_texture(&objects->models[m].materials[k], old_textures[i], new_textures[i]);
			}
		}
		gpu_release_texture(old_textures[i]);
	}
	for (int m = 0; m < objects->model_count; m++)
	{
		object_model_t *model = &objects->models[m];
		object_model_t fresh;
		char name[OBJECT_MODEL_NAME_LENGTH];

		if (!object_model_file_changed(model))
		{
			continue;
		}
		SDL_strlcpy(name, model->name, sizeof(name));
		SDL_zero(fresh);
		if (!object_model_load(&fresh, name, &objects->textures))
		{
			// Half written, or broken: tried again when written again
			model->file_time = 0;
			SDL_LogWarn(SDL_LOG_CATEGORY_APPLICATION, "Objects: '%s' changed but does not load; the old one stays", name);
			continue;
		}
		// A .pobj's textures are its own: gone with the old model
		if (model->own_textures)
		{
			for (int k = 0; k < model->material_count; k++)
			{
				object_material_t *material = &model->materials[k];
				gpu_texture_t *textures[4] = { material->texture, material->normal_texture, material->orm_texture, material->emissive_texture };

				for (int t = 0; t < 4; t++)
				{
					if (textures[t] != NULL)
					{
						object_texture_cache_drop(&objects->textures, textures[t]);
					}
				}
			}
		}
		// The collision shape stays: physics and navigation were built from it
		SDL_free(fresh.collision_positions);
		SDL_free(fresh.collision_indices);
		mesh_bvh_destroy(&fresh.bvh);
		fresh.collision_positions = model->collision_positions;
		fresh.collision_vertex_count = model->collision_vertex_count;
		fresh.collision_indices = model->collision_indices;
		fresh.collision_index_count = model->collision_index_count;
		fresh.pick_index_count = model->pick_index_count;
		fresh.bvh = model->bvh;
		model->collision_positions = NULL;
		model->collision_indices = NULL;
		SDL_zero(model->bvh);
		object_model_destroy(model);
		*model = fresh;
		// (another model's geometry now: not the one in the shared buffers)
		set_model_in_pool(objects, m, false);
		models_changed = true;
		// Its pictures, taken again
		if (m < objects->impostor_capacity)
		{
			impostor_release(&objects->impostors[m]);
		}
		objects->impostors_pending = true;
		SDL_Log("Reloaded the model '%s' (%s)", name, model->file_path);
	}
	if (models_changed)
	{
		// (their boxes may be others now)
		objects->type_reaches_capacity = -1;
		apply_type_ages(objects);
		release_tables(objects);
		objects->grid_dirty = true;
	}
	if (models_changed || swapped > 0)
	{
		objects->far_shadow_dirty = true;
		objects->near_shadow_dirty = true;
	}
	return models_changed || swapped > 0;
}

void objects_destroy(objects_t *objects)
{
	SDL_free(objects->strays);
	objects->strays = NULL;
	SDL_free(objects->stray_slots);
	objects->stray_slots = NULL;
	SDL_free(objects->stray_marks);
	objects->stray_marks = NULL;
	objects->stray_count = 0;
	objects->stray_capacity = 0;
	SDL_free(objects->order_staging);
	objects->order_staging = NULL;
	SDL_free(objects->range_staging);
	SDL_free(objects->near_cells);
	objects->near_cells = NULL;
	objects->near_cell_capacity = 0;
	objects->range_staging = NULL;
	SDL_free(objects->changes);
	objects->changes = NULL;
	objects->change_count = 0;
	objects->change_capacity = 0;
	SDL_free(objects->regrow_ids);
	objects->regrow_ids = NULL;
	objects->regrow_count = 0;
	objects->regrow_capacity = 0;
	objects->regrow_known = false;
	SDL_free(objects->spin_instances);
	objects->spin_instances = NULL;
	objects->spin_count = 0;
	objects->spin_capacity = 0;
	objects->spin_known = false;
	for (int i = 0; i < objects->model_count; i++)
	{
		object_model_destroy(&objects->models[i]);
	}
	object_texture_cache_destroy(&objects->textures);
	SDL_free(objects->type_table);
	SDL_free(objects->model_table);
	objects->model_table = NULL;
	SDL_free(objects->models);
	SDL_free(objects->module_entries);
	SDL_free(objects->module_indices);
	object_types_free(&objects->types);
	SDL_free(objects->instances);
	SDL_free(objects->sort_scratch);
	SDL_free(objects->id_slots);
	SDL_free(objects->grid_first);
	SDL_free(objects->run_first);
	SDL_free(objects->run_start);
	SDL_free(objects->run_type);
	SDL_free(objects->run_distance);
	SDL_free(objects->model_distance);
	SDL_free(objects->textures_whole_wanted);
	SDL_free(objects->type_marked_distance);
	SDL_free(objects->block_minimum_y);
	SDL_free(objects->block_maximum_y);
	SDL_free(objects->block_draw_distance);
	SDL_free(objects->near_cell_counts);
	SDL_free(objects->near_cell_order);
	SDL_free(objects->draw_order);
	SDL_free(objects->draw_order_keys);
	SDL_free(objects->ray_cell_stamps);
	objects->ray_cell_stamps = NULL;
	SDL_free(objects->grid_minimum_y);
	SDL_free(objects->grid_maximum_y);
	SDL_free(objects->grid_draw_distance);
	SDL_free(objects->type_rank);
	SDL_free(objects->pool_kept_bases);
	objects->pool_kept_bases = NULL;
	SDL_free(objects->old_pool_bases);
	objects->old_pool_bases = NULL;
	SDL_free(objects->model_in_pool);
	objects->model_in_pool = NULL;
	objects->model_in_pool_capacity = 0;
	SDL_free(objects->follow_cell_bits);
	SDL_free(objects->floating);
	SDL_free(objects->draw_models);
	SDL_free(objects->draw_materials);
	SDL_free(objects->draw_classes);
	SDL_free(objects->slot_instance);
	SDL_free(objects->free_slots);
	SDL_free(objects->slot_dirty);
	SDL_free(objects->dirty_slots);
	SDL_free(objects->update_staging);
	SDL_free(objects->cell_visible_staging);
	SDL_free(objects->cell_dry_bits);
	SDL_free(objects->shell_models);
	SDL_free(objects->cell_table_staging);
	SDL_free(objects->model_wind);
	SDL_free(objects->model_used);
	SDL_free(objects->window_types);
	SDL_free(objects->type_reaches);
	SDL_free(objects->loose_models);
	SDL_free(objects->loose_blanket);
	SDL_free(objects->window_ids);
	for (int p = 0; p < OBJECTS_PASSES; p++)
	{
		SDL_free(objects->model_in_view[p]);
	}
	if (gpu.device != NULL)
	{
		gpu_buffer_t *buffers[] = { objects->record_buffer, objects->slot_cell_buffer, objects->type_buffer, objects->model_buffer,
			objects->draw_buffer, objects->update_buffer, objects->pool_vertex_buffer, objects->pool_index_buffer, objects->pool_tangent_buffer,
			objects->pool_weathering_buffer, objects->plant_pool_vertex_buffer, objects->plant_pool_tangent_buffer, objects->plant_pool_data_buffer,
			objects->plant_pool_index_buffer, objects->order_buffer, objects->nearest_buffer, objects->cell_table_buffer, objects->pool_packed_buffer,
			objects->plant_pool_packed_buffer };

		release_old_pool(objects);
		objects_ray_release(objects);
		for (int p = 0; p < OBJECTS_PASSES; p++)
		{
			if (objects->cell_work_buffers[p] != NULL)
			{
				gpu_release_buffer(objects->cell_work_buffers[p]);
			}
			if (objects->card_readbacks[p] != NULL)
			{
				gpu_readback_release(objects->card_readbacks[p]);
			}
		}

		for (size_t i = 0; i < SDL_arraysize(buffers); i++)
		{
			if (buffers[i] != NULL)
			{
				gpu_release_buffer(buffers[i]);
			}
		}
		for (int i = 0; i < OBJECTS_PASSES; i++)
		{
			gpu_buffer_t *pass_buffers[] = { objects->cell_visible_buffers[i], objects->count_buffers[i], objects->instance_buffers[i],
				objects->argument_storage[i], objects->argument_buffers[i], objects->decision_buffers[i] };

			for (size_t k = 0; k < SDL_arraysize(pass_buffers); k++)
			{
				if (pass_buffers[k] != NULL)
				{
					gpu_release_buffer(pass_buffers[k]);
				}
			}
		}
		if (objects->cull_subgroups_pipeline != NULL)
		{
			gpu_release_compute_pipeline(objects->cull_subgroups_pipeline);
		}
		if (objects->cull_pipeline != NULL)
		{
			gpu_release_compute_pipeline(objects->cull_pipeline);
		}
		if (objects->update_pipeline != NULL)
		{
			gpu_release_compute_pipeline(objects->update_pipeline);
		}
		if (objects->occlusion_debug_buffer != NULL)
		{
			gpu_release_buffer(objects->occlusion_debug_buffer);
		}
		if (objects->no_water_texture != NULL)
		{
			gpu_release_texture(objects->no_water_texture);
		}
		if (objects->occlusion_debug_pipeline != NULL)
		{
			gpu_release_pipeline(objects->occlusion_debug_pipeline);
		}
		if (objects->occlusion_boxes_pipeline != NULL)
		{
			gpu_release_pipeline(objects->occlusion_boxes_pipeline);
		}
	}
	if (objects->pipeline != NULL)
	{
		gpu_release_pipeline(objects->pipeline);
	}
	if (objects->alpha_culled_pipeline != NULL)
	{
		gpu_release_pipeline(objects->alpha_culled_pipeline);
		objects->alpha_culled_pipeline = NULL;
	}
	if (objects->alpha_pipeline != NULL)
	{
		gpu_release_pipeline(objects->alpha_pipeline);
	}
	if (objects->building_pipeline != NULL)
	{
		gpu_release_pipeline(objects->building_pipeline);
	}
	if (objects->prop_pipeline != NULL)
	{
		gpu_release_pipeline(objects->prop_pipeline);
	}
	for (int i = 0; i < OBJECTS_PACKED_PIPELINES; i++)
	{
		if (objects->packed_pipelines[i] != NULL)
		{
			gpu_release_pipeline(objects->packed_pipelines[i]);
			objects->packed_pipelines[i] = NULL;
		}
	}
	objects->packed_ready = false;
	if (objects->rock_pipeline != NULL)
	{
		gpu_release_pipeline(objects->rock_pipeline);
	}
	if (objects->prop_shell_pipeline != NULL)
	{
		gpu_release_pipeline(objects->prop_shell_pipeline);
	}
	if (objects->shadow_pipeline != NULL)
	{
		gpu_release_pipeline(objects->shadow_pipeline);
	}
	{
		gpu_pipeline_t *plant_pipelines[6] = { objects->plant_pipeline, objects->plant_alpha_pipeline, objects->plant_shadow_pipeline,
			objects->plant_depth_pipelines[0], objects->plant_depth_pipelines[1], objects->plant_leaves_lit_pipeline };

		for (int i = 0; i < 6; i++)
		{
			if (plant_pipelines[i] != NULL)
			{
				gpu_release_pipeline(plant_pipelines[i]);
			}
		}
	}
	if (objects->impostors != NULL)
	{
		for (int m = 0; m < objects->impostor_capacity; m++)
		{
			impostor_release(&objects->impostors[m]);
		}
		SDL_free(objects->impostors);
	}
	impostor_baker_destroy(&objects->impostor_baker);
	if (gpu.device != NULL)
	{
		for (int m = 0; m < objects->thumbnail_capacity; m++)
		{
			if (objects->thumbnails[m] != NULL)
			{
				gpu_release_texture(objects->thumbnails[m]);
			}
		}
		for (int kind = 0; kind < 2; kind++)
		{
			for (int k = 0; k < 2; k++)
			{
				if (objects->impostor_arrays[kind][k] != NULL)
				{
					gpu_release_texture(objects->impostor_arrays[kind][k]);
				}
			}
		}
		if (objects->impostor_pipeline != NULL)
		{
			gpu_release_pipeline(objects->impostor_pipeline);
		}
		if (objects->impostor_shadow_pipeline != NULL)
		{
			gpu_release_pipeline(objects->impostor_shadow_pipeline);
		}
		if (objects->impostor_index_buffer != NULL)
		{
			gpu_release_buffer(objects->impostor_index_buffer);
		}
	}
	for (size_t i = 0; i < (size_t)objects->material_group_models * OBJECT_MODEL_MAX_MATERIALS * 2; i++)
	{
		gpu_group_release(objects->material_groups[i]);
		if (objects->material_slots != NULL && objects->material_slots[i] != GPU_TABLE_NONE)
		{
			gpu_table_give_back(objects->material_slots[i], MATERIAL_TABLE_TEXTURES);
		}
	}
	SDL_free(objects->material_groups);
	SDL_free(objects->material_slots);
	SDL_free(objects->unclassed[0]);
	SDL_free(objects->unclassed[1]);
	if (objects->draw_record_buffer != NULL)
	{
		gpu_release_buffer(objects->draw_record_buffer);
	}
	SDL_free(objects->draw_record_staging);
	gpu_group_release(objects->impostor_group);
	gpu_group_release(objects->impostor_shadow_group);
	gpu_group_release(objects->occlusion_debug_group);
	SDL_free(objects->thumbnails);

	SDL_zerop(objects);
}

static const object_model_t *model_of(const objects_t *objects, const object_instance_t *instance)
{
	return &objects->models[objects->types.types[instance->type].model];
}

// Where the object's origin sits: on the lowest ground under its trunk, so
// it never floats on a slope (sinking a little into the uphill side looks
// natural; hovering over the downhill side does not)
static float ground_height_under(const terrain_t *terrain, float x, float z, float footprint)
{
	float height = terrain_sample_height_meters(terrain, x, z);

	height = SDL_min(height, terrain_sample_height_meters(terrain, x + footprint, z));
	height = SDL_min(height, terrain_sample_height_meters(terrain, x - footprint, z));
	height = SDL_min(height, terrain_sample_height_meters(terrain, x, z + footprint));
	height = SDL_min(height, terrain_sample_height_meters(terrain, x, z - footprint));
	return height;
}

// How deep an object is set into the ground: loose bodies (a barrel, a
// stone) not at all, they would jump out of it once awake
static float sink_of(const objects_t *objects, const object_instance_t *instance)
{
	const object_type_t *type = &objects->types.types[instance->type];

	return type->physics == OBJECT_PHYSICS_BODY && type->anchor_newtons <= 0.0f ? 0.0f : OBJECTS_SINK_METERS;
}

static float footprint_of(const objects_t *objects, const object_instance_t *instance)
{
	return SDL_min(0.3f * instance->scale, model_of(objects, instance)->horizontal_radius * instance->scale);
}

static void mark_shadows_dirty(objects_t *objects, int type)
{
	object_shadow_t shadow = objects->types.types[type].shadow;

	// (a procedural type's objects are free, always: only in the near map's
	// moving layer, not the whole of both maps drawn again for a piece of
	// a breakable building cut or gone)
	if (objects->types.types[type].procedural)
	{
		objects->wreck_shadows = true;
		return;
	}

	if (shadow == OBJECT_SHADOW_ALL)
	{
		objects->far_shadow_dirty = true;
	}
	else if (shadow == OBJECT_SHADOW_NEAR)
	{
		objects->near_shadow_dirty = true;
	}
}

static bool ensure_capacity(objects_t *objects, int needed)
{
	int capacity;
	object_instance_t *grown;
	object_instance_t *grown_scratch;

	if (needed <= objects->instance_capacity)
	{
		return true;
	}
	capacity = SDL_max(needed, SDL_max(256, objects->instance_capacity * 2));
	grown = SDL_realloc(objects->instances, sizeof(object_instance_t) * (size_t)capacity);
	if (grown == NULL)
	{
		return false;
	}
	objects->instances = grown;
	grown_scratch = SDL_realloc(objects->sort_scratch, sizeof(object_instance_t) * (size_t)capacity);
	if (grown_scratch == NULL)
	{
		return false;
	}
	objects->sort_scratch = grown_scratch;
	{
		uint8_t *grown_marks = SDL_realloc(objects->stray_marks, (size_t)capacity);

		if (grown_marks == NULL)
		{
			return false;
		}
		SDL_memset(grown_marks + objects->instance_capacity, 0, (size_t)(capacity - objects->instance_capacity));
		objects->stray_marks = grown_marks;
	}
	objects->instance_capacity = capacity;
	return true;
}

void objects_random_placement(const objects_t *objects, int type, float random_a, float random_b, float *yaw_out, float *scale_out)
{
	const object_type_t *definition = &objects->types.types[type];

	// (a plant facing the light: only a little either way of its front)
	if (definition->random_yaw && definition->yaw_spread_degrees > 0.0f && definition->yaw_spread_degrees < 180.0f)
	{
		*yaw_out = (random_a * 2.0f - 1.0f) * definition->yaw_spread_degrees * MATH3D_PI / 180.0f;
	}
	else
	{
		*yaw_out = definition->random_yaw ? random_a * 2.0f * MATH3D_PI : 0.0f;
	}
	*scale_out = definition->scale_minimum + (definition->scale_maximum - definition->scale_minimum) * random_b;
}

// ---------------------------------------------------------------------------
// Ids

static uint32_t id_hash(uint32_t id)
{
	id ^= id >> 16;
	id *= 0x7feb352du;
	id ^= id >> 15;
	return id;
}

// The table made anew for the instances there are, with room to grow
static void rebuild_id_slots(objects_t *objects)
{
	int wanted = 1024;

	while (wanted < objects->instance_count * 4 + 64)
	{
		wanted *= 2;
	}
	if (wanted != objects->id_slot_capacity)
	{
		int *grown = SDL_realloc(objects->id_slots, sizeof(int) * (size_t)wanted);

		if (grown == NULL)
		{
			return;
		}
		objects->id_slots = grown;
		objects->id_slot_capacity = wanted;
	}
	SDL_memset(objects->id_slots, 0, sizeof(int) * (size_t)objects->id_slot_capacity);
	for (int i = 0; i < objects->instance_count; i++)
	{
		uint32_t mask = (uint32_t)objects->id_slot_capacity - 1;
		uint32_t slot = id_hash(objects->instances[i].id) & mask;

		while (objects->id_slots[slot] != 0)
		{
			slot = (slot + 1) & mask;
		}
		objects->id_slots[slot] = i + 1;
	}
	objects->id_slot_used = objects->instance_count;
	objects->id_slots_stale = false;
}

int objects_find_id(objects_t *objects, uint32_t id)
{
	uint32_t mask;
	uint32_t slot;

	if (id == 0)
	{
		return -1;
	}
	if (objects->id_slots_stale || objects->id_slots == NULL || objects->id_slot_used * 2 + 64 > objects->id_slot_capacity)
	{
		rebuild_id_slots(objects);
		if (objects->id_slots == NULL)
		{
			return -1;
		}
	}
	mask = (uint32_t)objects->id_slot_capacity - 1;
	slot = id_hash(id) & mask;
	while (objects->id_slots[slot] != 0)
	{
		int index = objects->id_slots[slot] - 1;

		if (index < objects->instance_count && objects->instances[index].id == id)
		{
			// (gone: as good as none)
			return (objects->instances[index].state & OBJECT_STATE_DEAD) != 0 ? -1 : index;
		}
		slot = (slot + 1) & mask;
	}
	return -1;
}

// Puts a new instance (its id set) into the table, if the table is good
static void add_id_slot(objects_t *objects, int index)
{
	uint32_t mask;
	uint32_t slot;

	if (objects->id_slots_stale || objects->id_slots == NULL || (objects->id_slot_used + 1) * 2 + 64 > objects->id_slot_capacity)
	{
		objects->id_slots_stale = true;
		return;
	}
	objects->id_slot_used++;
	mask = (uint32_t)objects->id_slot_capacity - 1;
	slot = id_hash(objects->instances[index].id) & mask;
	while (objects->id_slots[slot] != 0)
	{
		slot = (slot + 1) & mask;
	}
	objects->id_slots[slot] = index + 1;
}

// A random id no instance has (xorshift: never 0)
static uint32_t new_id(objects_t *objects)
{
	if (objects->id_random == 0)
	{
		objects->id_random = (uint32_t)SDL_GetPerformanceCounter() | 1u;
	}
	for (;;)
	{
		uint32_t value = objects->id_random;

		value ^= value << 13;
		value ^= value >> 17;
		value ^= value << 5;
		objects->id_random = value;
		if (objects_find_id(objects, value) < 0)
		{
			return value;
		}
	}
}

bool objects_set_owner(objects_t *objects, uint32_t id, uint32_t owner)
{
	int index = objects_find_id(objects, id);

	if (index < 0)
	{
		return false;
	}
	objects->instances[index].owner = owner;
	return true;
}

static void spin_rotate(const float q[4], const float v[3], float out[3]);

int objects_spot_count(const objects_t *objects, int instance_index)
{
	int model;

	if (instance_index < 0 || instance_index >= objects->instance_count)
	{
		return 0;
	}
	model = objects_instance_model(objects, &objects->instances[instance_index]);
	return model >= 0 ? objects->models[model].spot_count : 0;
}

const object_file_spot_t *objects_spot_world(const objects_t *objects, int instance_index, int spot, float position_out[3], float *yaw_radians_out,
	float extents_out[2])
{
	const object_instance_t *instance;
	const object_file_spot_t *found;
	float scaled[3];
	float turned[3];
	int model;

	if (spot < 0 || spot >= objects_spot_count(objects, instance_index))
	{
		return NULL;
	}
	instance = &objects->instances[instance_index];
	model = objects_instance_model(objects, instance);
	found = &objects->models[model].spots[spot];
	scaled[0] = found->position[0] * instance->scale;
	scaled[1] = found->position[1] * instance->scale;
	scaled[2] = found->position[2] * instance->scale;
	spin_rotate(instance->rotation, scaled, turned);
	position_out[0] = instance->x + turned[0];
	position_out[1] = objects_instance_base_y(instance) + turned[1];
	position_out[2] = instance->z + turned[2];
	// (its facing turned with the object: yaw round Y, 0 down +Z)
	*yaw_radians_out = found->yaw_degrees * (SDL_PI_F / 180.0f) + instance->yaw_radians;
	extents_out[0] = found->extents[0] * instance->scale;
	extents_out[1] = found->extents[1] * instance->scale;
	return found;
}

int objects_emissive_group_count(const objects_t *objects, int instance_index)
{
	int model;

	if (instance_index < 0 || instance_index >= objects->instance_count)
	{
		return 0;
	}
	model = objects_instance_model(objects, &objects->instances[instance_index]);
	return model >= 0 ? objects->models[model].emissive_group_count : 0;
}

const object_file_emissive_group_t *objects_emissive_group(const objects_t *objects, int instance_index, int group)
{
	int model;

	if (group < 1 || group > objects_emissive_group_count(objects, instance_index))
	{
		return NULL;
	}
	model = objects_instance_model(objects, &objects->instances[instance_index]);
	return &objects->models[model].emissive_groups[group - 1];
}

bool objects_set_emissive(objects_t *objects, int instance_index, int group, bool lit)
{
	int count = objects_emissive_group_count(objects, instance_index);
	object_instance_t *instance;
	uint32_t before[2];

	if (count == 0 || group < 0 || group > count)
	{
		return false;
	}
	instance = &objects->instances[instance_index];
	before[0] = instance->emissive_off[0];
	before[1] = instance->emissive_off[1];
	for (int g = group == 0 ? 1 : group; g <= (group == 0 ? count : group); g++)
	{
		uint32_t bit = 1u << ((g - 1) & 31);

		if (lit)
		{
			instance->emissive_off[(g - 1) >> 5] &= ~bit;
		}
		else
		{
			instance->emissive_off[(g - 1) >> 5] |= bit;
		}
	}
	if (before[0] != instance->emissive_off[0] || before[1] != instance->emissive_off[1])
	{
		touch_slot(objects, instance->gpu_slot);
	}
	return true;
}

void objects_put_out(objects_t *objects, int instance_index, bool out)
{
	object_instance_t *instance;
	uint32_t word = out ? 0xffffffffu : 0u;

	if (instance_index < 0 || instance_index >= objects->instance_count)
	{
		return;
	}
	instance = &objects->instances[instance_index];
	if (instance->emissive_off[0] != word || instance->emissive_off[1] != word)
	{
		instance->emissive_off[0] = word;
		instance->emissive_off[1] = word;
		touch_slot(objects, instance->gpu_slot);
	}
}

bool objects_emissive_lit(const objects_t *objects, int instance_index, int group)
{
	if (group < 1 || group > objects_emissive_group_count(objects, instance_index))
	{
		return false;
	}
	return (objects->instances[instance_index].emissive_off[(group - 1) >> 5] & (1u << ((group - 1) & 31))) == 0;
}

// A number 0..1 from two (the same for the same two)
static float window_hash(uint32_t a, uint32_t b)
{
	uint32_t h = a * 2654435761u ^ (b + 0x9e3779b9u) * 2246822519u;

	h ^= h >> 15;
	h *= 2246822519u;
	h ^= h >> 13;
	h *= 3266489917u;
	h ^= h >> 16;
	return (float)(h & 0xFFFFFFu) / 16777216.0f;
}

// Whether any of a type's models has a window to light (its emissive
// groups named window...). Kept by type, worked out when first asked and
// again when a type or a model has come since: the windows' pass asks it
// of every object on the map, and nearly all of them are trees, stones
// and grass
static bool type_has_windows(objects_t *objects, int type_index)
{
	const object_type_t *type;
	int models[3];
	bool found = false;

	if (objects->window_types_capacity != objects->types.type_count || objects->window_types_model_count != objects->model_count)
	{
		uint8_t *grown = SDL_realloc(objects->window_types, (size_t)SDL_max(objects->types.type_count, 1));

		if (grown == NULL)
		{
			return true;
		}
		objects->window_types = grown;
		objects->window_types_capacity = objects->types.type_count;
		objects->window_types_model_count = objects->model_count;
		SDL_memset(objects->window_types, 0, (size_t)SDL_max(objects->types.type_count, 1));
	}
	if (type_index < 0 || type_index >= objects->window_types_capacity)
	{
		return true;
	}
	// (0: not known yet, 1: none, 2: some)
	if (objects->window_types[type_index] != 0)
	{
		return objects->window_types[type_index] == 2;
	}
	type = &objects->types.types[type_index];
	models[0] = type->model;
	models[1] = type->damaged_model;
	models[2] = type->destroyed_model;
	for (int m = 0; m < 3 && !found; m++)
	{
		if (models[m] < 0 || models[m] >= objects->model_count)
		{
			continue;
		}
		for (int g = 0; g < objects->models[models[m]].emissive_group_count; g++)
		{
			if (SDL_strncmp(objects->models[models[m]].emissive_groups[g].name, "window", 6) == 0)
			{
				found = true;
				break;
			}
		}
	}
	objects->window_types[type_index] = found ? 2 : 1;
	return found;
}

// An object has come, or has a new id: if its type has windows it is
// among those the windows' pass goes over, and the pass begins again so
// that its windows are lit as the hour has them
static void note_windows(objects_t *objects, int instance_index)
{
	if (!type_has_windows(objects, objects->instances[instance_index].type))
	{
		return;
	}
	if (objects->window_id_count >= objects->window_id_capacity)
	{
		int capacity = SDL_max(2 * objects->window_id_capacity, 256);
		uint32_t *grown = SDL_realloc(objects->window_ids, (size_t)capacity * sizeof(uint32_t));

		if (grown == NULL)
		{
			return;
		}
		objects->window_ids = grown;
		objects->window_id_capacity = capacity;
	}
	objects->window_ids[objects->window_id_count++] = objects->instances[instance_index].id;
	objects->windows_minute = -1;
}

void objects_light_windows(objects_t *objects, double hour, float night_amount)
{
	int minute = (int)SDL_floor(hour * 60.0);
	int end;

	if (!objects->windows_by_hour)
	{
		return;
	}
	// (a new minute: a pass over the objects begun, a slice a frame: not a
	// big map's millions in one frame; a minute that comes meanwhile
	// begins it again)
	if (minute != objects->windows_minute)
	{
		objects->windows_minute = minute;
		objects->windows_cursor = 0;
		objects->windows_pass = true;
	}
	if (!objects->windows_pass)
	{
		return;
	}
	// Over the objects that have windows, kept as they come
	// (note_windows): not over all the map's objects, nearly all of them
	// trees, stones and grass. One that is gone since leaves the list here
	end = SDL_min(objects->windows_cursor + OBJECTS_WINDOWS_PER_FRAME, objects->window_id_count);
	for (int n = objects->windows_cursor; n < end; n++)
	{
		uint32_t id = objects->window_ids[n];
		int i = objects_find_id(objects, id);
		int count;

		if (i < 0)
		{
			objects->window_ids[n] = objects->window_ids[--objects->window_id_count];
			end = SDL_min(end, objects->window_id_count);
			n--;
			continue;
		}
		count = objects_emissive_group_count(objects, i);
		// (a house nobody is in: dark all night)
		bool empty = window_hash(id, 0u) < 0.12f;

		for (int g = 1; g <= count; g++)
		{
			const object_file_emissive_group_t *group = objects_emissive_group(objects, i, g);
			// (dark enough for this window's people to want a light: each
			// its own, so they go out one by one as the day comes, and come
			// on one by one at dusk)
			float wants_light = 0.05f + 0.35f * window_hash(id, (uint32_t)g * 3u + 4u);
			bool lit = false;

			if (SDL_strncmp(group->name, "window", 6) != 0)
			{
				continue;
			}
			// At night: each window from its own hour in the evening (19 to
			// 21) to its own late hour (21:30 to 2), and again from its own
			// hour before dawn (4:30 to 6) on; dark between, and all day
			// (out as the sun comes up)
			if (night_amount > wants_light)
			{
				// (the hours from noon: the evening and the night one stretch)
				double from_noon = SDL_fmod(hour + 12.0, 24.0);
				float on = 7.0f + 2.0f * window_hash(id, (uint32_t)g * 3u + 1u);
				float off = 9.5f + 4.5f * window_hash(id, (uint32_t)g * 3u + 2u);
				float morning = 16.5f + 1.5f * window_hash(id, (uint32_t)g * 3u + 3u);

				lit = !empty && ((from_noon >= (double)on && from_noon < (double)off) || from_noon >= (double)morning);
			}
			objects_set_emissive(objects, i, g, lit);
		}
	}
	objects->windows_cursor = end;
	objects->windows_pass = end < objects->window_id_count;
}

bool objects_set_interactive(objects_t *objects, uint32_t id, bool interactive)
{
	int index = objects_find_id(objects, id);

	if (index < 0)
	{
		return false;
	}
	if (interactive)
	{
		objects->instances[index].state |= OBJECT_STATE_INTERACTIVE;
	}
	else
	{
		objects->instances[index].state &= (uint8_t)~OBJECT_STATE_INTERACTIVE;
	}
	return true;
}

void objects_clear_interactive(objects_t *objects)
{
	for (int i = 0; i < objects->instance_count; i++)
	{
		objects->instances[i].state &= (uint8_t)~OBJECT_STATE_INTERACTIVE;
	}
}

bool objects_set_id(objects_t *objects, int index, uint32_t id)
{
	int other;

	if (index < 0 || index >= objects->instance_count || id == 0)
	{
		return false;
	}
	other = objects_find_id(objects, id);
	if (other >= 0 && other != index)
	{
		return false;
	}
	// (its old slot stays behind: it no longer matches, a look up passes it)
	if (objects->types.types[objects->instances[index].type].module >= 0)
	{
		object_modules_renumber(objects, objects->instances[index].id, id);
	}
	objects->instances[index].id = id;
	add_id_slot(objects, index);
	// (under its new id for the windows' pass; the old one is dropped there)
	note_windows(objects, index);
	return true;
}

// A change the physics and the navigation hear of (objects_changes_since)
static void note_change(objects_t *objects, int index, object_change_kind_t kind)
{
	object_change_t *change;

	if (objects->change_count >= objects->change_capacity)
	{
		int capacity = SDL_max(objects->change_capacity * 2, 256);
		object_change_t *grown = SDL_realloc(objects->changes, sizeof(object_change_t) * (size_t)capacity);

		if (grown == NULL)
		{
			// (no room to say what: everything again)
			objects->grid_dirty = true;
			return;
		}
		objects->changes = grown;
		objects->change_capacity = capacity;
	}
	change = &objects->changes[objects->change_count++];
	frame_profile_count(FRAME_OBJECT_CHANGES, 1);
	change->index = index;
	change->kind = kind;
	change->x = objects->instances[index].x;
	change->z = objects->instances[index].z;
}

// One no longer where the sort put it (come loose, another type now): the
// cells' readers go through it too
static void add_stray(objects_t *objects, int index)
{
	if (index >= objects->sorted_count || objects->stray_marks == NULL || objects->stray_marks[index])
	{
		return;
	}
	if (objects->stray_count >= objects->stray_capacity)
	{
		int capacity = SDL_max(objects->stray_capacity * 2, 256);
		int *grown = SDL_realloc(objects->strays, sizeof(int) * (size_t)capacity);
		int *grown_slots;

		if (grown == NULL)
		{
			objects->grid_dirty = true;
			return;
		}
		objects->strays = grown;
		grown_slots = SDL_realloc(objects->stray_slots, sizeof(int) * (size_t)capacity);
		if (grown_slots == NULL)
		{
			objects->grid_dirty = true;
			return;
		}
		objects->stray_slots = grown_slots;
		objects->stray_capacity = capacity;
	}
	objects->stray_marks[index] = 1;
	objects->strays[objects->stray_count] = index;
	objects->stray_slots[objects->stray_count] = objects->instances[index].gpu_slot;
	objects->stray_count++;
	// (its slot's cell word says so: the culling looks at it in the order's
	// tail, not where the sort left it)
	touch_slot(objects, objects->instances[index].gpu_slot);
}

// No strays any more (sorted, or the list compacted): their slots go up
// again without the stray flag; the marks cleared (by the strays' indices
// while they are still valid, or all of them)
static void clear_strays(objects_t *objects, bool indices_valid)
{
	for (int n = 0; n < objects->stray_count; n++)
	{
		touch_slot(objects, objects->stray_slots[n]);
		if (indices_valid && objects->stray_marks != NULL && objects->strays[n] < objects->instance_capacity)
		{
			objects->stray_marks[objects->strays[n]] = 0;
		}
	}
	if (!indices_valid && objects->stray_marks != NULL)
	{
		SDL_memset(objects->stray_marks, 0, (size_t)objects->instance_capacity);
	}
	objects->stray_count = 0;
	objects->sort_serial++;
}

// The list compacted or cleared (indices moved): no strays to go by, the
// changes forgotten (a new generation: everyone goes through it all)
static void forget_strays(objects_t *objects)
{
	clear_strays(objects, false);
	objects->sorted_count = 0;
	objects->change_base += (uint32_t)objects->change_count;
	objects->change_count = 0;
}

const object_change_t *objects_changes_since(const objects_t *objects, uint32_t serial, int *count_out, uint32_t *next_out)
{
	uint32_t end = objects->change_base + (uint32_t)objects->change_count;

	*next_out = end;
	if (serial < objects->change_base || serial >= end)
	{
		*count_out = 0;
		return NULL;
	}
	*count_out = (int)(end - serial);
	return &objects->changes[serial - objects->change_base];
}

bool objects_add(objects_t *objects, const terrain_t *terrain, int type, float x, float z, float yaw_radians, float scale, int group)
{
	return objects_add_lifted(objects, terrain, type, x, z, yaw_radians, scale, group, 0.0f);
}

bool objects_add_lifted(objects_t *objects, const terrain_t *terrain, int type, float x, float z, float yaw_radians, float scale,
	int group, float lift_meters)
{
	object_instance_t *instance;
	float map_meters = (float)terrain->size * terrain->cell_size_meters;

	if (type < 0 || type >= objects->types.type_count || objects->types.types[type].model < 0)
	{
		return false;
	}
	if (x < 0.0f || z < 0.0f || x >= map_meters || z >= map_meters)
	{
		return false;
	}
	if (!ensure_capacity(objects, objects->instance_count + 1))
	{
		return false;
	}
	{
		uint32_t id = new_id(objects);

		instance = &objects->instances[objects->instance_count++];
		instance->id = id;
		add_id_slot(objects, objects->instance_count - 1);
	}
	instance->type = type;
	instance->group = group;
	instance->x = x;
	instance->z = z;
	instance->yaw_radians = yaw_radians;
	// (interactive only once the game says so: objects_set_interactive)
	instance->state = 0;
	instance->damage = OBJECT_DAMAGE_INTACT;
	instance->harvested = 0;
	instance->regrow_hours = 0.0f;
	instance->harvest_original_type = -1;
	instance->owner = 0;
	instance->emissive_off[0] = 0u;
	instance->emissive_off[1] = 0u;
	instance->module_state = 0;
	instance->module_target = 0;
	instance->module_progress = 1.0f;
	instance->module_held_seconds = 0.0f;
	instance->module_turns = 0.0;
	instance->module_id = 0;
	instance->module_part = 0;
	instance->burn_slot = 0;
	instance->uv_shift = 0;
	instance->owner_touches = 0;
	instance->navigation_ignores = 0;
	{
		const object_type_t *type_of = &objects->types.types[type];
		const object_model_t *model = &objects->models[type_of->model];

		for (int g = 0; g < model->emissive_group_count; g++)
		{
			if ((model->emissive_groups[g].flags & OBJECT_EMISSIVE_OFF_AT_FIRST) != 0)
			{
				instance->emissive_off[g >> 5] |= 1u << (g & 31);
			}
		}
	}
	// (among those with windows, if it has any: lit as the hour has them)
	note_windows(objects, objects->instance_count - 1);
	instance->flatten = 0.0f;
	instance->flatten_yaw = 0.0f;
	instance->body = -1;
	objects_update_rotation(instance);
	instance->scale = scale;
	instance->lift_meters = lift_meters;
	instance->ground_height = ground_height_under(terrain, x, z, footprint_of(objects, instance)) - sink_of(objects, instance);
	instance->y = instance->ground_height + lift_meters;
	instance->gpu_slot = take_slot(objects);
	// (put at the end, outside the cells, found by its own position until
	// the next sort: objects_sort sorts again only when many have come; a
	// module's parts come with it and it changes places with the last:
	// sorted again)
	if (objects->types.types[type].module >= 0)
	{
		objects->grid_dirty = true;
		objects->generation++;
	}
	else
	{
		note_change(objects, objects->instance_count - 1, OBJECT_CHANGE_ADDED);
	}
	if (instance->gpu_slot >= 0)
	{
		// Its index is valid until the next sort: this frame's flush finds it
		objects->slot_instance[instance->gpu_slot] = objects->instance_count - 1;
		touch_slot(objects, instance->gpu_slot);
	}
	mark_shadows_dirty(objects, type);
	// A module: its parts after it, then it last again (what added it finds
	// it at the end of the list, as any other)
	if (objects->types.types[type].module >= 0)
	{
		int body = objects->instance_count - 1;
		int last;

		object_modules_place_parts(objects, terrain, body);
		last = objects->instance_count - 1;
		if (last != body)
		{
			object_instance_t swap = objects->instances[body];

			objects->instances[body] = objects->instances[last];
			objects->instances[last] = swap;
			if (objects->instances[body].gpu_slot >= 0)
			{
				objects->slot_instance[objects->instances[body].gpu_slot] = body;
			}
			if (objects->instances[last].gpu_slot >= 0)
			{
				objects->slot_instance[objects->instances[last].gpu_slot] = last;
			}
			objects->id_slots_stale = true;
		}
		objects->module_list_valid = false;
	}
	return true;
}

// Removes the instances flagged in 'remove' (one byte per instance),
// keeping the order of the rest
static int compact(objects_t *objects, const uint8_t *remove_given)
{
	int kept = 0;
	uint8_t *widened = NULL;
	const uint8_t *remove = remove_given;

	// (a module goes whole: its parts with it, it with any of its parts)
	if (objects->types.module_count > 0 && objects->instance_count > 0)
	{
		widened = SDL_malloc((size_t)objects->instance_count);
		if (widened != NULL)
		{
			SDL_memcpy(widened, remove_given, (size_t)objects->instance_count);
			object_modules_widen_removal(objects, widened);
			remove = widened;
		}
	}

	for (int i = 0; i < objects->instance_count; i++)
	{
		if (remove[i])
		{
			mark_shadows_dirty(objects, objects->instances[i].type);
			release_slot(objects, objects->instances[i].gpu_slot);
			continue;
		}
		objects->instances[kept++] = objects->instances[i];
	}
	SDL_free(widened);
	{
		int removed = objects->instance_count - kept;

		objects->instance_count = kept;
		if (removed > 0)
		{
			objects->id_slots_stale = true;
			objects->grid_dirty = true;
			objects->generation++;
			forget_strays(objects);
		}
		return removed;
	}
}

int objects_remove_flagged(objects_t *objects, const uint8_t *remove)
{
	return compact(objects, remove);
}

void objects_kill(objects_t *objects, int index)
{
	object_instance_t *instance;

	if (index < 0 || index >= objects->instance_count)
	{
		return;
	}
	instance = &objects->instances[index];
	if ((instance->state & OBJECT_STATE_DEAD) != 0)
	{
		return;
	}
	// (a module whole: its parts with it; rare in the game, the list gone
	// through then)
	if (objects->types.module_count > 0 && (objects->types.types[instance->type].module >= 0 || (instance->state & OBJECT_STATE_PART) != 0))
	{
		uint8_t *remove = SDL_calloc((size_t)objects->instance_count, 1);

		if (remove != NULL)
		{
			remove[index] = 1;
			object_modules_widen_removal(objects, remove);
			for (int i = 0; i < objects->instance_count; i++)
			{
				if (remove[i] && (objects->instances[i].state & OBJECT_STATE_DEAD) == 0)
				{
					objects->instances[i].state = (uint8_t)((objects->instances[i].state | OBJECT_STATE_DEAD) & ~OBJECT_STATE_INTERACTIVE);
					mark_shadows_dirty(objects, objects->instances[i].type);
					touch_slot(objects, objects->instances[i].gpu_slot);
					note_change(objects, i, OBJECT_CHANGE_KILLED);
				}
			}
			SDL_free(remove);
			return;
		}
	}
	instance->state = (uint8_t)((instance->state | OBJECT_STATE_DEAD) & ~OBJECT_STATE_INTERACTIVE);
	mark_shadows_dirty(objects, instance->type);
	// (its slot drawn as nothing: objects_instance_model says none)
	touch_slot(objects, instance->gpu_slot);
	note_change(objects, index, OBJECT_CHANGE_KILLED);
}

int objects_kill_flagged(objects_t *objects, const uint8_t *remove)
{
	int killed = 0;

	for (int i = 0; i < objects->instance_count; i++)
	{
		if (remove[i] && (objects->instances[i].state & OBJECT_STATE_DEAD) == 0)
		{
			objects_kill(objects, i);
			killed++;
		}
	}
	return killed;
}

int objects_kill_group(objects_t *objects, int group)
{
	int killed = 0;

	if (group <= 0)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		if (objects->instances[i].group == group && (objects->instances[i].state & OBJECT_STATE_DEAD) == 0)
		{
			objects_kill(objects, i);
			killed++;
		}
	}
	return killed;
}

int objects_compact_dead(objects_t *objects)
{
	uint8_t *remove;
	bool any = false;
	int removed;

	for (int i = 0; i < objects->instance_count && !any; i++)
	{
		any = (objects->instances[i].state & OBJECT_STATE_DEAD) != 0;
	}
	if (!any)
	{
		return 0;
	}
	remove = SDL_calloc((size_t)objects->instance_count, 1);
	if (remove == NULL)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		remove[i] = (objects->instances[i].state & OBJECT_STATE_DEAD) != 0 ? 1 : 0;
	}
	removed = compact(objects, remove);
	SDL_free(remove);
	return removed;
}

bool objects_retype(objects_t *objects, int index, int type)
{
	object_instance_t *instance;

	if (index < 0 || index >= objects->instance_count || type < 0 || type >= objects->types.type_count || objects->types.types[type].model < 0)
	{
		return false;
	}
	instance = &objects->instances[index];
	if (instance->type == type)
	{
		return true;
	}
	{
		bool had_windows = type_has_windows(objects, instance->type);

		mark_shadows_dirty(objects, instance->type);
		instance->type = type;
		objects->loose_serial++;
		// (its new type has windows and its old had none: among those
		// with windows now)
		if (!had_windows)
		{
			note_windows(objects, index);
		}
	}
	mark_shadows_dirty(objects, type);
	touch_slot(objects, instance->gpu_slot);
	// (out of its cell's order by draw distance now: a stray till the sort)
	add_stray(objects, index);
	note_change(objects, index, OBJECT_CHANGE_RETYPED);
	return true;
}

int objects_remove_in_radius(objects_t *objects, float x, float z, float radius, int category)
{
	uint8_t *remove;
	int removed;
	bool any = false;

	if (objects->instance_count == 0)
	{
		return 0;
	}
	remove = SDL_calloc((size_t)objects->instance_count, 1);
	if (remove == NULL)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		float offset_x = instance->x - x;
		float offset_z = instance->z - z;

		if (offset_x * offset_x + offset_z * offset_z <= radius * radius
			&& (category < 0 || objects->types.types[instance->type].category == category))
		{
			remove[i] = 1;
			any = true;
		}
	}
	removed = any ? compact(objects, remove) : 0;
	SDL_free(remove);
	return removed;
}

int objects_remove_categories(objects_t *objects, float x, float z, float radius, const bool *categories)
{
	uint8_t *remove;
	int removed;
	bool any = false;

	if (objects->instance_count == 0)
	{
		return 0;
	}
	remove = SDL_calloc((size_t)objects->instance_count, 1);
	if (remove == NULL)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		int category = objects->types.types[instance->type].category;
		float offset_x = instance->x - x;
		float offset_z = instance->z - z;

		if (category >= 0 && category < objects->types.category_count && categories[category]
			&& (radius < 0.0f || offset_x * offset_x + offset_z * offset_z <= radius * radius))
		{
			remove[i] = 1;
			any = true;
		}
	}
	removed = any ? compact(objects, remove) : 0;
	SDL_free(remove);
	return removed;
}

bool objects_remove_nearest(objects_t *objects, float x, float z, float radius)
{
	int nearest = -1;
	float nearest_distance_squared = radius * radius;

	for (int i = 0; i < objects->instance_count; i++)
	{
		float offset_x = objects->instances[i].x - x;
		float offset_z = objects->instances[i].z - z;
		float distance_squared = offset_x * offset_x + offset_z * offset_z;

		if (distance_squared <= nearest_distance_squared && (objects->instances[i].state & OBJECT_STATE_DEAD) == 0)
		{
			nearest = i;
			nearest_distance_squared = distance_squared;
		}
	}
	if (nearest < 0)
	{
		return false;
	}
	// (a module, or a part of one: all of it)
	if (objects->types.types[objects->instances[nearest].type].module >= 0 || (objects->instances[nearest].state & OBJECT_STATE_PART) != 0)
	{
		uint8_t *remove = SDL_calloc((size_t)objects->instance_count, 1);

		if (remove == NULL)
		{
			return false;
		}
		remove[nearest] = 1;
		compact(objects, remove);
		SDL_free(remove);
		return true;
	}
	mark_shadows_dirty(objects, objects->instances[nearest].type);
	release_slot(objects, objects->instances[nearest].gpu_slot);
	SDL_memmove(&objects->instances[nearest], &objects->instances[nearest + 1],
		sizeof(object_instance_t) * (size_t)(objects->instance_count - nearest - 1));
	objects->instance_count--;
	objects->id_slots_stale = true;
	objects->grid_dirty = true;
	objects->generation++;
	forget_strays(objects);
	return true;
}

void objects_clear(objects_t *objects, bool only_spawned)
{
	objects->regrow_known = false;
	if (!only_spawned)
	{
		objects->instance_count = 0;
		objects->window_id_count = 0;
		objects->id_slots_stale = true;
		release_all_slots(objects);
		forget_strays(objects);
		objects->generation++;
		objects->grid_dirty = true;
		objects->far_shadow_dirty = true;
		objects->near_shadow_dirty = true;
		return;
	}
	objects_clear_spawned(objects, UINT32_MAX);
}

void objects_clear_spawned(objects_t *objects, uint32_t category_mask)
{
	uint8_t *remove;

	objects->regrow_known = false;
	if (objects->instance_count == 0)
	{
		return;
	}
	remove = SDL_calloc((size_t)objects->instance_count, 1);
	if (remove == NULL)
	{
		return;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_type_t *type = &objects->types.types[objects->instances[i].type];

		remove[i] = type->spawn_per_hectare > 0.0f && objects->instances[i].group == 0 && type->category >= 0 && type->category < 32
			&& (category_mask & (1u << type->category)) != 0 ? 1 : 0;
	}
	compact(objects, remove);
	SDL_free(remove);
}

int objects_new_group(objects_t *objects)
{
	objects->next_group = SDL_max(objects->next_group, 0) + 1;
	return objects->next_group;
}

int objects_remove_group(objects_t *objects, int group)
{
	uint8_t *remove;
	int removed;

	if (group == 0 || objects->instance_count == 0)
	{
		return 0;
	}
	remove = SDL_calloc((size_t)objects->instance_count, 1);
	if (remove == NULL)
	{
		return 0;
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		remove[i] = objects->instances[i].group == group ? 1 : 0;
	}
	removed = compact(objects, remove);
	SDL_free(remove);
	return removed;
}

int objects_nearest_group(const objects_t *objects, float x, float z, float radius)
{
	int group = 0;
	float nearest = radius * radius;

	for (int i = 0; i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		float offset_x = instance->x - x;
		float offset_z = instance->z - z;
		float distance_squared = offset_x * offset_x + offset_z * offset_z;

		if (instance->group != 0 && distance_squared <= nearest && (instance->state & OBJECT_STATE_DEAD) == 0)
		{
			nearest = distance_squared;
			group = instance->group;
		}
	}
	return group;
}

static int grid_cell_of(const objects_t *objects, float x, float z);

int objects_clear_vegetation(objects_t *objects, const objects_clear_circle_t *circles, int circle_count)
{
	uint8_t *remove;
	int removed = 0;
	bool any = false;

	if (objects->instance_count == 0 || circle_count == 0)
	{
		return 0;
	}
	objects_sort(objects);
	remove = SDL_calloc((size_t)objects->instance_count, 1);
	if (remove == NULL)
	{
		return 0;
	}
	for (int c = 0; c < circle_count; c++)
	{
		const objects_clear_circle_t *circle = &circles[c];
		// The widest plant reaches this far past its center
		float reach = circle->radius + 6.0f;
		int last = objects->grid_size - 1;
		int first_x = SDL_clamp((int)((circle->x - reach) / OBJECTS_GRID_CELL_METERS), 0, last);
		int first_z = SDL_clamp((int)((circle->z - reach) / OBJECTS_GRID_CELL_METERS), 0, last);
		int last_x = SDL_clamp((int)((circle->x + reach) / OBJECTS_GRID_CELL_METERS), 0, last);
		int last_z = SDL_clamp((int)((circle->z + reach) / OBJECTS_GRID_CELL_METERS), 0, last);

		for (int j = first_z; j <= last_z; j++)
		{
			for (int i = first_x; i <= last_x; i++)
			{
				int cell = j * objects->grid_size + i;

				for (int k = objects->grid_first[cell]; k < objects->grid_first[cell + 1]; k++)
				{
					const object_instance_t *instance = &objects->instances[k];
					const object_type_t *type = &objects->types.types[instance->type];
					float limit;
					float offset_x;
					float offset_z;

					if (remove[k] || instance->group != 0 || type->spawn_per_hectare <= 0.0f)
					{
						continue;
					}
					limit = circle->radius + 0.5f * objects->models[type->model].horizontal_radius * instance->scale;
					offset_x = instance->x - circle->x;
					offset_z = instance->z - circle->z;
					if (offset_x * offset_x + offset_z * offset_z < limit * limit)
					{
						remove[k] = 1;
						any = true;
					}
				}
			}
		}
	}
	if (any)
	{
		removed = compact(objects, remove);
	}
	SDL_free(remove);
	return removed;
}

static int grid_cell_of(const objects_t *objects, float x, float z)
{
	int i = SDL_clamp((int)(x / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
	int j = SDL_clamp((int)(z / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);

	return j * objects->grid_size + i;
}

// Vertical extent and farthest draw distance of one grid cell's objects
static void update_cell_bounds(objects_t *objects, int cell)
{
	float minimum = 1e30f;
	float maximum = -1e30f;
	float distance = 0.0f;

	for (int k = objects->grid_first[cell]; k < objects->grid_first[cell + 1]; k++)
	{
		const object_instance_t *instance = &objects->instances[k];
		const object_type_t *type = &objects->types.types[instance->type];
		const object_model_t *model = &objects->models[type->model];
		float top = instance->ground_height + model->bounds_maximum.y * instance->scale;

		if (type->floats)
		{
			top += FLOATING_HEADROOM_METERS;
		}
		minimum = SDL_min(minimum, instance->ground_height + model->bounds_minimum.y * instance->scale);
		maximum = SDL_max(maximum, top);
		distance = SDL_max(distance, type->draw_distance_meters);
	}
	objects->grid_minimum_y[cell] = minimum;
	objects->grid_maximum_y[cell] = maximum;
	objects->grid_draw_distance[cell] = distance;
	objects->grid_stamp++;
	objects->block_stale = true;
}

// The blocks' bounds from their cells' (objects_t.block_draw_distance);
// false: no memory, the passes walk every cell
static bool update_block_bounds(objects_t *objects)
{
	int blocks_per_side = (objects->grid_size + OBJECTS_GRID_BLOCK_CELLS - 1) / OBJECTS_GRID_BLOCK_CELLS;

	if (objects->block_grid_size != objects->grid_size || objects->block_draw_distance == NULL)
	{
		size_t bytes = sizeof(float) * (size_t)blocks_per_side * (size_t)blocks_per_side;
		float *minimum = SDL_realloc(objects->block_minimum_y, SDL_max(bytes, 1));
		float *maximum;
		float *distance;

		objects->block_grid_size = 0;
		if (minimum == NULL)
		{
			return false;
		}
		objects->block_minimum_y = minimum;
		maximum = SDL_realloc(objects->block_maximum_y, SDL_max(bytes, 1));
		if (maximum == NULL)
		{
			return false;
		}
		objects->block_maximum_y = maximum;
		distance = SDL_realloc(objects->block_draw_distance, SDL_max(bytes, 1));
		if (distance == NULL)
		{
			return false;
		}
		objects->block_draw_distance = distance;
		objects->block_grid_size = objects->grid_size;
		objects->block_stale = true;
	}
	if (!objects->block_stale)
	{
		return true;
	}
	for (int block_j = 0; block_j < blocks_per_side; block_j++)
	{
		for (int block_i = 0; block_i < blocks_per_side; block_i++)
		{
			float minimum = 1e30f;
			float maximum = -1e30f;
			float distance = 0.0f;

			for (int j = block_j * OBJECTS_GRID_BLOCK_CELLS; j < SDL_min((block_j + 1) * OBJECTS_GRID_BLOCK_CELLS, objects->grid_size); j++)
			{
				for (int i = block_i * OBJECTS_GRID_BLOCK_CELLS; i < SDL_min((block_i + 1) * OBJECTS_GRID_BLOCK_CELLS, objects->grid_size); i++)
				{
					int cell = j * objects->grid_size + i;

					if (objects->grid_first[cell] == objects->grid_first[cell + 1])
					{
						continue;
					}
					minimum = SDL_min(minimum, objects->grid_minimum_y[cell]);
					maximum = SDL_max(maximum, objects->grid_maximum_y[cell]);
					distance = SDL_max(distance, objects->grid_draw_distance[cell]);
				}
			}
			objects->block_minimum_y[block_j * blocks_per_side + block_i] = minimum;
			objects->block_maximum_y[block_j * blocks_per_side + block_i] = maximum;
			objects->block_draw_distance[block_j * blocks_per_side + block_i] = distance;
		}
	}
	objects->block_stale = false;
	return true;
}

// The grid cell an object is sorted into; free objects go after the cells
static int sort_cell_of(const objects_t *objects, const object_instance_t *instance)
{
	if (instance->state & OBJECT_STATE_FREE)
	{
		return objects->grid_size * objects->grid_size;
	}
	return grid_cell_of(objects, instance->x, instance->z);
}

// Follows the water surface as a drawn object (lily pads); bodies float by
// the physics instead
static bool follows_water(const objects_t *objects, const object_instance_t *instance)
{
	const object_type_t *type = &objects->types.types[instance->type];

	return type->floats && type->physics != OBJECT_PHYSICS_BODY && !(instance->state & OBJECT_STATE_FREE);
}

// Each cell's runs of one type (see objects_t.run_first); left unmade
// (run_cells 0: the models in view then marked object by object) if memory
// runs out
static void make_type_runs(objects_t *objects, int cell_count)
{
	int *first = SDL_realloc(objects->run_first, sizeof(int) * ((size_t)cell_count + 1));

	objects->run_cells = 0;
	objects->grid_stamp++;
	if (first == NULL)
	{
		return;
	}
	objects->run_first = first;
	objects->run_count = 0;
	for (int c = 0; c < cell_count; c++)
	{
		objects->run_first[c] = objects->run_count;
		for (int k = objects->grid_first[c]; k < objects->grid_first[c + 1]; k++)
		{
			int type = objects->instances[k].type;

			if (k > objects->grid_first[c] && objects->instances[k - 1].type == type)
			{
				continue;
			}
			if (objects->run_count == objects->run_capacity)
			{
				int capacity = SDL_max(objects->run_capacity * 2, 1024);
				int *starts = SDL_realloc(objects->run_start, sizeof(int) * (size_t)capacity);
				int *types;
				float *distances;

				if (starts == NULL)
				{
					return;
				}
				objects->run_start = starts;
				types = SDL_realloc(objects->run_type, sizeof(int) * (size_t)capacity);
				if (types == NULL)
				{
					return;
				}
				objects->run_type = types;
				distances = SDL_realloc(objects->run_distance, sizeof(float) * (size_t)capacity);
				if (distances == NULL)
				{
					return;
				}
				objects->run_distance = distances;
				objects->run_capacity = capacity;
			}
			objects->run_start[objects->run_count] = k;
			objects->run_type[objects->run_count] = type;
			objects->run_distance[objects->run_count] = objects->types.types[type].draw_distance_meters;
			objects->run_count++;
		}
	}
	objects->run_first[cell_count] = objects->run_count;
	objects->run_cells = cell_count;
	objects->grid_stamp++;
}

void objects_sort(objects_t *objects)
{
	int cell_count = objects->grid_size * objects->grid_size;
	int type_count = SDL_max(objects->types.type_count, 1);
	int instance_count = objects->instance_count;
	// (the cells, then the free objects: one more than the cells)
	int count_slots = SDL_max(type_count, cell_count + 1) + 1;
	int *memory;
	int *order;
	int *cells;
	int *starts;
	object_instance_t *swap;

	// (sorted again when something was taken out, or when many were added
	// (a map loaded, populated, a village laid out); a few added in the
	// game, come loose or turned into another type stay strays meanwhile)
	if (!objects->grid_dirty && objects->instance_count - objects->sorted_count <= OBJECTS_ADDED_BEFORE_SORT
		&& objects->stray_count <= OBJECTS_STRAYS_BEFORE_SORT)
	{
		return;
	}
	// Sorted by (cell, draw distance rank) with two counting sorts, each
	// stable: by rank first, then by cell, which leaves each cell's by rank
	// and objects of a type in the order they were. (One sort with a count
	// for each cell and type together took cells times types of memory,
	// tens of megabytes cleared and summed at every sort)
	memory = SDL_malloc(sizeof(int) * ((size_t)SDL_max(instance_count, 1) * 2 + (size_t)count_slots));
	if (memory == NULL)
	{
		return;
	}
	order = memory;
	cells = memory + SDL_max(instance_count, 1);
	starts = cells + SDL_max(instance_count, 1);
	// (all where they belong after it: no strays; by their indices before
	// they move)
	frame_profile_count(FRAME_OBJECT_SORTS, 1);
	clear_strays(objects, true);
	// By rank: the instances' indices in that order
	SDL_memset(starts, 0, sizeof(int) * (size_t)count_slots);
	for (int i = 0; i < instance_count; i++)
	{
		starts[objects->type_rank[objects->instances[i].type] + 1]++;
	}
	for (int r = 0; r < type_count; r++)
	{
		starts[r + 1] += starts[r];
	}
	for (int i = 0; i < instance_count; i++)
	{
		order[starts[objects->type_rank[objects->instances[i].type]]++] = i;
	}
	// Then by cell (the free ones' after the last): where each cell's
	// begin, and the instances themselves moved there, in that order
	SDL_memset(starts, 0, sizeof(int) * (size_t)count_slots);
	for (int i = 0; i < instance_count; i++)
	{
		cells[i] = sort_cell_of(objects, &objects->instances[i]);
		starts[cells[i] + 1]++;
	}
	for (int c = 0; c <= cell_count; c++)
	{
		starts[c + 1] += starts[c];
	}
	for (int c = 0; c <= cell_count + 1; c++)
	{
		objects->grid_first[c] = starts[c];
	}
	objects->grid_stamp++;
	for (int n = 0; n < instance_count; n++)
	{
		int i = order[n];

		objects->sort_scratch[starts[cells[i]]++] = objects->instances[i];
	}
	SDL_free(memory);
	swap = objects->instances;
	objects->instances = objects->sort_scratch;
	objects->sort_scratch = swap;
	// The order changed: indices kept elsewhere (the physics, the ids'
	// table) are stale
	objects->generation++;
	objects->id_slots_stale = true;
	for (int c = 0; c < cell_count; c++)
	{
		update_cell_bounds(objects, c);
	}
	make_type_runs(objects, cell_count);

	// The floating ones, which follow the water every frame
	objects->floating_count = 0;
	SDL_free(objects->floating);
	objects->floating = NULL;
	for (int i = 0; i < objects->instance_count; i++)
	{
		objects->floating_count += follows_water(objects, &objects->instances[i]) ? 1 : 0;
	}
	if (objects->floating_count > 0)
	{
		objects->floating = SDL_malloc(sizeof(int) * (size_t)objects->floating_count);
		objects->floating_count = 0;
		for (int i = 0; objects->floating != NULL && i < objects->instance_count; i++)
		{
			if (follows_water(objects, &objects->instances[i]))
			{
				objects->floating[objects->floating_count++] = i;
			}
		}
	}
	objects->grid_dirty = false;
	// (all where they belong now: no strays, nothing changed since)
	objects->sorted_count = objects->instance_count;
	objects->change_base += (uint32_t)objects->change_count;
	objects->change_count = 0;
}

// True if any chunk overlapping the rectangle had its shape changed since
// the last upload
// Whether the chunk a point is on was edited (not only the water's work)
// when the current pass began
static bool chunk_pass_edited(const terrain_t *terrain, float x, float z)
{
	float chunk_meters = terrain->cell_size_meters * (float)TERRAIN_CHUNK_SIZE;
	int chunk_x = SDL_clamp((int)(x / chunk_meters), 0, terrain->chunks_per_side - 1);
	int chunk_y = SDL_clamp((int)(z / chunk_meters), 0, terrain->chunks_per_side - 1);

	return terrain->chunks[chunk_y * terrain->chunks_per_side + chunk_x].objects_pass_edited;
}

// Whether a chunk in the rectangle is in the current pass
static bool chunks_in_pass(const terrain_t *terrain, float minimum_x, float minimum_z, float maximum_x, float maximum_z)
{
	float chunk_meters = terrain->cell_size_meters * (float)TERRAIN_CHUNK_SIZE;
	int first_x = SDL_clamp((int)(minimum_x / chunk_meters), 0, terrain->chunks_per_side - 1);
	int first_y = SDL_clamp((int)(minimum_z / chunk_meters), 0, terrain->chunks_per_side - 1);
	int last_x = SDL_clamp((int)(maximum_x / chunk_meters), 0, terrain->chunks_per_side - 1);
	int last_y = SDL_clamp((int)(maximum_z / chunk_meters), 0, terrain->chunks_per_side - 1);

	for (int y = first_y; y <= last_y; y++)
	{
		for (int x = first_x; x <= last_x; x++)
		{
			if (terrain->chunks[y * terrain->chunks_per_side + x].objects_pass)
			{
				return true;
			}
		}
	}
	return false;
}

// The grid cells the chunks of the pass beginning reach (by the margin
// too, and a cell more: chunks_in_pass tells exactly), a bit each. The
// pass went through every cell of the map asking for the chunks over it,
// each frame water wore the ground somewhere: most of its time
static void mark_follow_cells(objects_t *objects, const terrain_t *terrain, float margin)
{
	int grid_cells = objects->grid_size * objects->grid_size;
	int words = (grid_cells + 31) / 32;
	float chunk_meters = terrain->cell_size_meters * (float)TERRAIN_CHUNK_SIZE;

	objects->follow_cell_count = 0;
	if (grid_cells <= 0 || objects->follow_pass_everything)
	{
		return;
	}
	if (objects->follow_cell_capacity < words)
	{
		uint32_t *grown = SDL_realloc(objects->follow_cell_bits, sizeof(uint32_t) * (size_t)words);

		if (grown == NULL)
		{
			return;
		}
		objects->follow_cell_bits = grown;
		objects->follow_cell_capacity = words;
	}
	SDL_memset(objects->follow_cell_bits, 0, sizeof(uint32_t) * (size_t)words);
	for (int chunk_y = 0; chunk_y < terrain->chunks_per_side; chunk_y++)
	{
		for (int chunk_x = 0; chunk_x < terrain->chunks_per_side; chunk_x++)
		{
			int first_i;
			int first_j;
			int last_i;
			int last_j;

			if (!terrain->chunks[chunk_y * terrain->chunks_per_side + chunk_x].objects_pass)
			{
				continue;
			}
			first_i = SDL_clamp(floor_to_int(((float)chunk_x * chunk_meters - margin) / OBJECTS_GRID_CELL_METERS) - 1, 0, objects->grid_size - 1);
			first_j = SDL_clamp(floor_to_int(((float)chunk_y * chunk_meters - margin) / OBJECTS_GRID_CELL_METERS) - 1, 0, objects->grid_size - 1);
			last_i = SDL_clamp(floor_to_int(((float)(chunk_x + 1) * chunk_meters + margin) / OBJECTS_GRID_CELL_METERS) + 1, 0, objects->grid_size - 1);
			last_j = SDL_clamp(floor_to_int(((float)(chunk_y + 1) * chunk_meters + margin) / OBJECTS_GRID_CELL_METERS) + 1, 0, objects->grid_size - 1);
			// (chunks_in_pass clamps a cell off the terrain's edge to its
			// last chunks: those cells with them)
			if (chunk_x == terrain->chunks_per_side - 1)
			{
				last_i = objects->grid_size - 1;
			}
			if (chunk_y == terrain->chunks_per_side - 1)
			{
				last_j = objects->grid_size - 1;
			}
			for (int j = first_j; j <= last_j; j++)
			{
				for (int i = first_i; i <= last_i; i++)
				{
					int cell = j * objects->grid_size + i;

					objects->follow_cell_bits[cell >> 5] |= 1u << (cell & 31);
				}
			}
		}
	}
	objects->follow_cell_count = grid_cells;
}

void objects_follow_terrain(objects_t *objects, terrain_t *terrain)
{
	// Footprints reach a little over the cell's edge
	const float margin = 2.0f;
	int chunk_count = terrain->chunks_per_side * terrain->chunks_per_side;
	int grid_cells = objects->grid_size * objects->grid_size;
	int budget;
	int done = 0;
	const uint32_t *cell_bits;

	if (!objects->follow_pass_active)
	{
		int in_pass = 0;

		if (!terrain->any_chunk_objects_dirty)
		{
			return;
		}
		// A pass goes through the chunks changed so far; what changes
		// meanwhile waits for the next one
		for (int chunk = 0; chunk < chunk_count; chunk++)
		{
			terrain->chunks[chunk].objects_pass = terrain->chunks[chunk].objects_dirty;
			terrain->chunks[chunk].objects_dirty = false;
			terrain->chunks[chunk].objects_pass_edited = terrain->chunks[chunk].objects_edited;
			terrain->chunks[chunk].objects_edited = false;
			in_pass += terrain->chunks[chunk].objects_pass ? 1 : 0;
		}
		terrain->any_chunk_objects_dirty = false;
		objects->follow_pass_active = true;
		objects->follow_pass_everything = in_pass == chunk_count;
		objects->follow_cursor = 0;
		mark_follow_cells(objects, terrain, margin);
	}
	if (objects->instance_count > 0)
	{
		objects_sort(objects);
	}
	budget = objects->follow_pass_everything ? INT32_MAX : OBJECTS_FOLLOW_BUDGET;
	cell_bits = !objects->follow_pass_everything && objects->follow_cell_count == grid_cells ? objects->follow_cell_bits : NULL;
	while (objects->follow_cursor < grid_cells && done < budget && objects->instance_count > 0)
	{
		int cell = objects->follow_cursor++;
		int i;
		int j;
		float minimum_x;
		float minimum_z;

		// (the cells no chunk of the pass reaches: 32 at a time, then one)
		if (cell_bits != NULL)
		{
			if ((cell & 31) == 0 && cell + 32 <= grid_cells && cell_bits[cell >> 5] == 0)
			{
				objects->follow_cursor = cell + 32;
				continue;
			}
			if ((cell_bits[cell >> 5] & (1u << (cell & 31))) == 0)
			{
				continue;
			}
		}
		i = cell % objects->grid_size;
		j = cell / objects->grid_size;
		minimum_x = (float)i * OBJECTS_GRID_CELL_METERS;
		minimum_z = (float)j * OBJECTS_GRID_CELL_METERS;

		if (objects->grid_first[cell] == objects->grid_first[cell + 1]
			|| !chunks_in_pass(terrain, minimum_x - margin, minimum_z - margin, minimum_x + OBJECTS_GRID_CELL_METERS + margin,
				minimum_z + OBJECTS_GRID_CELL_METERS + margin))
		{
			continue;
		}
		{
			int moved = 0;

			for (int k = objects->grid_first[cell]; k < objects->grid_first[cell + 1]; k++)
			{
				object_instance_t *instance = &objects->instances[k];
				float ground;

				// (a module's parts stand on its ground: objects_update_modules;
				// a loose one is the physics', a dead one nowhere)
				if ((instance->state & (OBJECT_STATE_PART | OBJECT_STATE_FREE | OBJECT_STATE_DEAD)) != 0)
				{
					continue;
				}
				ground = ground_height_under(terrain, instance->x, instance->z, footprint_of(objects, instance)) - sink_of(objects, instance);

				// Only those whose ground really moved go up to the GPU again
				// (most of a changed chunk is as it was: a few millimeters
				// of erosion somewhere in it)
				if (SDL_fabsf(ground - instance->ground_height) <= OBJECTS_FOLLOW_METERS)
				{
					continue;
				}
				// Ground risen under it: with a tool's edit it goes up
				// with it, under the water's silt it stays and is buried
				// (and goes down again only once worn lower than it stands)
				// (what follows the water's surface is never under the silt:
				// objects_follow_water keeps its ground)
				if (ground > instance->ground_height && !follows_water(objects, instance)
					&& !chunk_pass_edited(terrain, instance->x, instance->z))
				{
					continue;
				}
				instance->ground_height = ground;
				objects_touch(objects, k);
				moved++;
			}
			done += objects->grid_first[cell + 1] - objects->grid_first[cell];
			frame_profile_count(FRAME_OBJECTS_CHECKED, objects->grid_first[cell + 1] - objects->grid_first[cell]);
			frame_profile_count(FRAME_OBJECTS_MOVED, moved);
			if (moved > 0)
			{
				update_cell_bounds(objects, cell);
			}
		}
	}
	if (objects->follow_cursor >= grid_cells || objects->instance_count == 0)
	{
		for (int chunk = 0; chunk < chunk_count; chunk++)
		{
			terrain->chunks[chunk].objects_pass = false;
		}
		objects->follow_pass_active = false;
	}
}

void objects_follow_water(objects_t *objects, const terrain_t *terrain, const water_t *water)
{
	objects_sort(objects);
	objects->dry_water = water;
	if (water == NULL || water->depth == NULL)
	{
		return;
	}
	for (int k = 0; k < objects->floating_count; k++)
	{
		object_instance_t *instance = &objects->instances[objects->floating[k]];
		int32_t cell_x = clamp_int((int32_t)(instance->x / water->cell_size_meters + 0.5f), 0, water->size - 1);
		int32_t cell_y = clamp_int((int32_t)(instance->z / water->cell_size_meters + 0.5f), 0, water->size - 1);

		float depth = (float)water->depth[cell_y * water->size + cell_x] * TERRAIN_METERS_PER_HEIGHT_UNIT;
		float lift = depth > 0.01f ? depth + FLOATING_CLEARANCE_METERS : 0.0f;

		if (lift != instance->lift_meters)
		{
			instance->lift_meters = lift;
			// Its ground with it: silt laid under it asks for no pass of
			// objects_follow_terrain's, and the depth is over the ground
			// as it is now
			if (terrain != NULL)
			{
				instance->ground_height = ground_height_under(terrain, instance->x, instance->z, footprint_of(objects, instance))
					- sink_of(objects, instance);
			}
			objects_touch(objects, objects->floating[k]);
		}
	}
}

typedef enum
{
	PASS_CAMERA = 0,               // what the camera sees, with fading
	PASS_FAR_SHADOW,               // every object casting shadows into the far map
	PASS_NEAR_SHADOW,              // the near map: culled, and only what the camera draws
	PASS_NEAR_STILL,               // the same, its still layer drawn over several frames: its buffers kept meanwhile
	PASS_MIRROR                    // what the big water's mirror sees (water_mirror.h): chosen and drawn as the camera's, for the mirrored camera
} pass_t;

// The cull's kind for a pass (objects_cull.comp knows three)
static pass_t pass_kind(pass_t pass)
{
	return pass == PASS_NEAR_STILL ? PASS_NEAR_SHADOW : (pass == PASS_MIRROR ? PASS_CAMERA : pass);
}

// Whether a pass is drawn with the camera's pipelines and looks (not a
// shadow map's): the camera's own, the mirror's
static bool camera_drawn(int pass)
{
	return pass == PASS_CAMERA || pass == PASS_MIRROR;
}

// The draws the next draw_models are to make, of all they would (the near
// map's still layer, a part a frame: objects_render_shadow_still): those
// numbered from first on, count of them, as they come. Off: all of them.
// kinds: 0 the plants and the others, 1 no plants, 2 the plants alone
// tell: none made, each written to the log with its number (tell_draw: to
// know which of them a frame's long wait was)
static struct
{
	int kinds;
	bool on;
	bool tell;
	int first;
	int count;
	int next;                          // the number of the next draw met
} draw_window;

// Whether the draw met now is to be made (and it is counted)
static bool draw_wanted(void)
{
	int number = draw_window.next++;

	if (draw_window.tell)
	{
		return false;
	}
	return !draw_window.on || (number >= draw_window.first && number < draw_window.first + draw_window.count);
}

// The draw just met (and not made), written to the log
static void tell_draw(const char *kind, const char *name, int level, int triangles)
{
	if (draw_window.tell)
	{
		SDL_Log("  %4d: %s %s, level %d, %d triangles each", draw_window.next - 1, kind, name, level, triangles);
	}
}

// objects_cull.comp's modes, its slot record and the uniform block
#define CULL_CLEAR 1
#define CULL_COUNT 2
#define CULL_OFFSETS 3
#define CULL_SCATTER 4
// (the cells chosen on the card: objects_cull.comp's MODE_CELLS, its
// cells' table, its cell_work's first words and its units' size)
#define CULL_CELLS 6
#define CELL_TABLE_WORDS 6
#define CELL_WORK_HEADER 8
#define UNIT_OBJECTS 8
#define RECORD_WORDS 10
// A record's word 7: flags (objects_cull.comp's); 8 and 9: the emissive groups put out
#define UPDATE_WORDS 12
#define DRAW_ARGUMENT_WORDS 5
#define CELL_NONE 0x00FFFFFFu
#define FLAG_TUMBLES 0x01000000u
#define FLAG_SPINS 0x02000000u     // turning all the time: kept out of the far shadow map and the sky's occlusion, drawn once and kept
#define FLAG_STRAY 0x04000000u     // a stray (objects_t.strays): looked at in the order's tail, not where the sort left it
#define ORDER_NONE 0xFFFFFFFFu     // the order's: no slot there
#define MODEL_NONE 0xFFFFu
// Updates sent up at once (more go in several batches)
#define UPDATE_BATCH 65536
// Room left in the shared buffers for the buildings' models that come after they are made (append_to_pool): a
// box is 24 vertices and 36 indices, so a few thousand broken pieces' worth
#define POOL_SPARE_VERTICES 65536
#define POOL_SPARE_INDICES 131072
// The largest dispatch along x the GPU must allow; more work loops
#define MAXIMUM_GROUPS 65535

typedef struct
{
	float planes[24];
	float eye[4];
	int32_t mode;
	int32_t pass_kind;
	int32_t slot_count;
	int32_t model_count;
	int32_t draw_count;
	int32_t capacity;
	int32_t highlight_slot;
	int32_t has_frustum;
	float not_used;                    // (the block's layout: the matrix below starts on a multiple of 16)
	float impostor_factor;
	float least_height;
	int32_t free_filter;               // the near shadow map's layers: objects_shadow_layer_t
	float view_projection[16];
	float hiz_size[4];
	float lod[4];
	float lod_pixels[4];
	float debug[4];                    // x: 1 the camera's culling keeps the boxes it hid (objects_t.occlusion_shown); y: impostor_factor for the plants'; z: the far shadow map's plants as impostors from z - 1 meters on
	float least[4];                    // x: no impostor nearer than this (m); y: the least height (m) a level of detail is judged by; z: the view asked of a box this much smaller (objects.cull_shrink); w: the occlusion of one this much smaller (objects.occlusion_shrink)
	int32_t work[4];                   // objects to look at (the ranges' total), the ranges, where the strays start in the order, where the ranges start in the cells' buffer (words)
	int32_t water[4];                  // where the cells' dry bits start in the cells' buffer (words), 1 if they are there
	int32_t hiz_levels[HIZ_MAX_LEVELS][4]; // the pyramid's levels (hiz_level_table)
	float view_corners[4][4];          // the camera's view's four corners on its far plane (the world's; w: 1 given: the camera's pass)
	int32_t cells[4];                  // x: 1 the cells are chosen on the card; y: how many objects are sorted into cells
	int32_t grid[4];                   // the grid's cells a side; where the cells' table starts in the cells' buffer, where the runs' does; 1 if the runs are there
	int32_t box[4];                    // the pass's reach in cells: its first column and row, its columns, its rows
	int32_t extra_ranges[4];           // the loose objects' range of the order, the tail's
	float view_reach[4];               // the view's middle (x, z) and its distance (0: none), the camera's passes
	int32_t class_first[8];            // where each class's draws start among the ordered ones (the pass's kind's)
	float under_water[4];              // x: what lies wholly under the water farther than this (m) is not drawn (0: all is); y: the map's cell (m); z: its cells a side; w: the mirror's plane's height (m)
} cull_uniforms_t;

SDL_COMPILE_TIME_ASSERT(cull_uniforms_size, sizeof(cull_uniforms_t) == 336 + 16 * HIZ_MAX_LEVELS + 64 + 80 + 32 + 16);

// Levels of detail (objects_cull.comp): each model's objects counted per
// level, its impostors after; a model's four vec4s in the model table
#define LOD_LEVELS 4
#define MODEL_FLOATS 28
// A model's height on screen (pixels) below which it is drawn at levels 1,
// 2 and 3 (objects.lod_distance_scale moves them)
static const float lod_base_pixels[3] = { 300.0f, 120.0f, 50.0f };
// The draw table's last word: the level, and whether the material is
// shuffled (its foliage thinned out at levels 2 and 3, objects.lod_foliage_kept)
#define DRAW_SHUFFLED 0x100u
// ...and whether its arguments are for the shared buffers in the shadows'
// passes (its first index and vertex offset the model's place in them)
#define DRAW_POOLED 0x200u
// ...and in the camera's pass (a building's opaque material)
#define DRAW_POOLED_CAMERA 0x400u
// ...casting no shadow (OBJECT_MATERIAL_NO_SHADOW): none of it drawn in the
// shadow passes (objects_cull.comp gives it no instances there)
#define DRAW_NO_SHADOW 0x800u
// (the CPU's own, not looked at by the culling: a draw of the camera's
// buildings' calls, one a material; a draw of the shadows' one call)
#define DRAW_BUILDING_BATCH 0x1000u
#define DRAW_SHADOW_BATCH 0x2000u
// A draw's class (objects.h, class_first; objects_cull.comp): the call it
// is drawn in with the texture table, one a pipeline; for the camera in
// bits 16 to 19 of its flags, for the shadow maps in bits 20 to 23. A
// draw not of the shared buffers is in none, and drawn alone
#define DRAW_CLASSES 8
#define DRAW_IN_NO_CLASS 15u
#define DRAW_CLASS_CAMERA_SHIFT 16
#define DRAW_CLASS_SHADOW_SHIFT 20
// (the top bit of a call's word: its draws' numbers are in the pass's
// order buffer from the rest of the word on, common.glsl)
#define DRAW_WORD_ORDERED 0x80000000u

// The bytes of a pass's arguments: every draw's in the table's order, the
// same again put in order by class, the classes' counts, and which draw is
// at each ordered place (objects_cull.comp, MODE_OFFSETS)
static uint32_t argument_bytes(int draw_count)
{
	size_t draws = (size_t)SDL_max(draw_count, 1);

	return (uint32_t)(sizeof(uint32_t) * (2 * DRAW_ARGUMENT_WORDS * draws + DRAW_CLASSES + draws));
}

static void assign_draw_classes(objects_t *objects, uint32_t *draws);
// How far apart the trees are in the autumn (plant.glsl)

// Shortest distance from a point to a box, squared
static float distance_to_box_squared(vec3_t point, vec3_t box_minimum, vec3_t box_maximum)
{
	float dx = SDL_max(SDL_max(box_minimum.x - point.x, 0.0f), point.x - box_maximum.x);
	float dy = SDL_max(SDL_max(box_minimum.y - point.y, 0.0f), point.y - box_maximum.y);
	float dz = SDL_max(SDL_max(box_minimum.z - point.z, 0.0f), point.z - box_maximum.z);

	return dx * dx + dy * dy + dz * dz;
}

static gpu_buffer_t *grow_buffer(gpu_buffer_t *buffer, SDL_GPUBufferUsageFlags usage, uint32_t *capacity_bytes, uint32_t needed_bytes)
{
	uint32_t capacity;

	if (buffer != NULL && *capacity_bytes >= needed_bytes)
	{
		return buffer;
	}
	if (buffer != NULL)
	{
		gpu_release_buffer(buffer);
	}
	capacity = SDL_max(needed_bytes + needed_bytes / 2, 4096u);
	buffer = gpu_create_buffer(usage, capacity);
	*capacity_bytes = buffer != NULL ? capacity : 0;
	return buffer;
}

// Whether a model has an impostor to draw
static bool has_impostor(const objects_t *objects, int model)
{
	return model < objects->impostor_capacity && objects->impostors[model].in_array && objects->impostor_pipeline != NULL;
}

// Whether a model goes in the shadows' shared buffers (see objects.h): one
// with buffers of its own, not a plant (each plant's shadow is drawn with
// its own wind and season)
static bool model_pooled(const object_model_t *model)
{
	return model->geometry && model->index_size == SDL_GPU_INDEXELEMENTSIZE_32BIT
		&& !model->plant && model->vertex_total > 0 && model->index_total > 0;
}

// Whether a plant's model goes in the plants' shared buffers (objects.h)
static bool model_plant_pooled(const object_model_t *model)
{
	return model->geometry && model->index_size == SDL_GPU_INDEXELEMENTSIZE_32BIT
		&& model->plant && model->tangents && model->vertex_total > 0 && model->index_total > 0;
}

// Whether a pooled model is a building's (its tangents and weathering in
// the shared buffers too, for the camera)
static bool model_pooled_building(const object_model_t *model)
{
	return model_pooled(model) && model->tangents && model->weathering;
}

// Whether a draw of the table can go in the shadows' one call: an opaque
// material of a pooled model (nothing of it per draw in the shadow's shaders)
static bool draw_batched_in_shadows(const object_model_t *model, const object_material_t *material)
{
	return model_pooled(model) && !material->alpha_tested && !material->deciduous && material->texture != NULL;
}

// The plants' shared buffers made (objects.h): every plant's vertices,
// tangents, plant data and indices copied in on the GPU, each model's
// first index and vertex there into bases, as build_pool's. None made, and
// the plants drawn each from its own buffers, if the GPU refused
static void build_plant_pool(objects_t *objects, uint32_t *bases)
{
	const uint32_t plant_bytes = (uint32_t)sizeof(float) * (uint32_t)OBJECT_PLANT_VERTEX_FLOATS;   // object_file_plant_vertex_t
	uint64_t vertex_total = 0;
	uint64_t index_total = 0;
	int from_old_count = 0;

	objects->plant_pool_models = 0;
	for (int m = 0; m < objects->model_count; m++)
	{
		const object_model_t *model = &objects->models[m];

		if (!model_plant_pooled(model))
		{
			continue;
		}
		bases[2 * m] = (uint32_t)index_total;
		bases[2 * m + 1] = (uint32_t)vertex_total;
		index_total += model->index_total;
		vertex_total += model->vertex_total;
	}
	if (vertex_total == 0 || (size_t)OBJECT_MODEL_VERTEX_BYTES * vertex_total > 0x7FFFFFFFu || sizeof(uint32_t) * index_total > 0x7FFFFFFFu)
	{
		return;
	}
	// (the same vertices packed, the trial's)
	if (objects->plant_pool_packed_buffer != NULL)
	{
		gpu_release_buffer(objects->plant_pool_packed_buffer);
	}
	objects->plant_pool_packed_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)((size_t)OBJECT_MODEL_PACKED_BYTES * vertex_total));
	objects->plant_pool_packed_vertices = (uint32_t)vertex_total;
	objects->plant_pool_vertex_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)((size_t)OBJECT_MODEL_VERTEX_BYTES * vertex_total));
	objects->plant_pool_tangent_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)(sizeof(float) * 4 * vertex_total));
	objects->plant_pool_data_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)(plant_bytes * vertex_total));
	objects->plant_pool_index_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, (uint32_t)(sizeof(uint32_t) * index_total));
	if (objects->plant_pool_vertex_buffer == NULL || objects->plant_pool_tangent_buffer == NULL || objects->plant_pool_data_buffer == NULL
		|| objects->plant_pool_index_buffer == NULL || gpu_commands() == NULL)
	{
		gpu_buffer_t **buffers[] = { &objects->plant_pool_vertex_buffer, &objects->plant_pool_tangent_buffer, &objects->plant_pool_data_buffer,
			&objects->plant_pool_index_buffer };

		for (size_t i = 0; i < SDL_arraysize(buffers); i++)
		{
			if (*buffers[i] != NULL)
			{
				gpu_release_buffer(*buffers[i]);
				*buffers[i] = NULL;
			}
		}
		return;
	}
	for (int m = 0; m < objects->model_count; m++)
	{
		const object_model_t *model = &objects->models[m];

		if (!model_plant_pooled(model))
		{
			continue;
		}
		// (from the buffers put aside where it was in them, at its bases
		// there; else from its own)
		bool from_old = model_from_old_pool(objects, m, true);
		gpu_buffer_t *sources[4] =
		{
			from_old ? objects->old_pool_buffers[4] : model->vertex_buffer, from_old ? objects->old_pool_buffers[5] : model->tangent_buffer,
			from_old ? objects->old_pool_buffers[6] : model->plant_buffer, from_old ? objects->old_pool_buffers[7] : model->index_buffer,
		};
		gpu_buffer_t *targets[4] = { objects->plant_pool_vertex_buffer, objects->plant_pool_tangent_buffer, objects->plant_pool_data_buffer,
			objects->plant_pool_index_buffer };
		uint32_t strides[4] = { (uint32_t)OBJECT_MODEL_VERTEX_BYTES, (uint32_t)sizeof(float) * 4, plant_bytes, (uint32_t)sizeof(uint32_t) };
		uint32_t counts[4] = { model->vertex_total, model->vertex_total, model->vertex_total, model->index_total };
		bool copied = true;

		for (int k = 0; k < 4; k++)
		{
			uint32_t first = bases[2 * m + (k == 3 ? 0 : 1)];
			uint32_t old_first = from_old ? objects->old_pool_bases[2 * m + (k == 3 ? 0 : 1)] : 0u;

			if (sources[k] == NULL)
			{
				copied = false;
				continue;
			}
			gpu_copy_buffer(sources[k], strides[k] * old_first, targets[k], strides[k] * first, strides[k] * counts[k]);
		}
		// (its packed vertices, which it keeps: never from the buffers before)
		if (objects->plant_pool_packed_buffer != NULL && model->packed_buffer != NULL
			&& bases[2 * m + 1] + model->vertex_total <= objects->plant_pool_packed_vertices)
		{
			gpu_copy_buffer(model->packed_buffer, 0, objects->plant_pool_packed_buffer, (uint32_t)OBJECT_MODEL_PACKED_BYTES * bases[2 * m + 1],
				(uint32_t)OBJECT_MODEL_PACKED_BYTES * model->vertex_total);
		}
		if (!copied)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Objects: the plant '%s' has no geometry to put in the shared buffers", model->name);
		}
		set_model_in_pool(objects, m, copied);
		from_old_count += from_old ? 1 : 0;
	}
	objects->plant_pool_models = objects->model_count;
	SDL_Log("Objects: the plants' shared buffers: %.1f MB of vertices, %.1f MB of their tangents, %.1f MB of plant data, %.1f MB of indices "
		"(%.1f MB in all; %d models' copied from the buffers before); the vertices and tangents packed, a trial beside them: %.1f MB for those %.1f",
		(double)((size_t)OBJECT_MODEL_VERTEX_BYTES * vertex_total) / 1048576.0, (double)(16 * vertex_total) / 1048576.0,
		(double)(plant_bytes * vertex_total) / 1048576.0, (double)(sizeof(uint32_t) * index_total) / 1048576.0,
		(double)(((size_t)OBJECT_MODEL_VERTEX_BYTES + 16 + plant_bytes) * vertex_total + sizeof(uint32_t) * index_total) / 1048576.0, from_old_count,
		objects->plant_pool_packed_buffer != NULL ? (double)((size_t)OBJECT_MODEL_PACKED_BYTES * vertex_total) / 1048576.0 : 0.0,
		(double)((size_t)(OBJECT_MODEL_VERTEX_BYTES + 16) * vertex_total) / 1048576.0);
}

// The shadows' shared buffers made (again): every pooled model's vertices
// and indices copied in on the GPU, each model's first vertex and index
// there into bases (two per model; 0 for the others). False if the GPU
// refused (the shadows are then drawn a draw at a time)
static bool build_pool(objects_t *objects, uint32_t *bases)
{
	uint64_t vertex_total = 0;
	uint64_t index_total = 0;
	uint64_t building_vertex_total = 0;
	int from_old_count = 0;

	// (the buildings' models first: their tangents and weathering then make
	// buffers of their own as long as their part, the same vertex numbers)
	for (int round = 0; round < 2; round++)
	{
		for (int m = 0; m < objects->model_count; m++)
		{
			const object_model_t *model = &objects->models[m];

			if (round == 0)
			{
				bases[2 * m] = 0;
				bases[2 * m + 1] = 0;
			}
			if (!model_pooled(model) || model_pooled_building(model) != (round == 0))
			{
				continue;
			}
			bases[2 * m] = (uint32_t)index_total;
			bases[2 * m + 1] = (uint32_t)vertex_total;
			index_total += model->index_total;
			vertex_total += model->vertex_total;
		}
		if (round == 0)
		{
			// (and room after them for the buildings' models that come
			// later, append_to_pool)
			objects->pool_building_vertices_used = (uint32_t)vertex_total;
			vertex_total += vertex_total > 0 ? POOL_SPARE_VERTICES : 0;
			building_vertex_total = vertex_total;
			objects->pool_building_vertices_room = (uint32_t)vertex_total;
		}
	}
	objects->pool_indices_used = (uint32_t)index_total;
	index_total += building_vertex_total > 0 ? POOL_SPARE_INDICES : 0;
	objects->pool_indices_room = (uint32_t)index_total;
	if (vertex_total == 0 || (size_t)OBJECT_MODEL_VERTEX_BYTES * vertex_total > 0x7FFFFFFFu || sizeof(uint32_t) * index_total > 0x7FFFFFFFu)
	{
		return false;
	}
	objects->pool_vertex_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)((size_t)OBJECT_MODEL_VERTEX_BYTES * vertex_total));
	objects->pool_index_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, (uint32_t)(sizeof(uint32_t) * index_total));
	if (objects->pool_vertex_buffer == NULL || objects->pool_index_buffer == NULL)
	{
		return false;
	}
	// (the same vertices packed, the trial's: not there, the stone is drawn
	// from the floats alone)
	if (objects->pool_packed_buffer != NULL)
	{
		gpu_release_buffer(objects->pool_packed_buffer);
	}
	objects->pool_packed_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)((size_t)OBJECT_MODEL_PACKED_BYTES * vertex_total));
	objects->pool_packed_vertices = (uint32_t)vertex_total;
	// (the tangents of all of them, for the camera to draw any of them
	// from here; the weathering the buildings' part alone)
	objects->pool_tangent_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)(sizeof(float) * 4 * vertex_total));
	objects->pool_tangents_all = objects->pool_tangent_buffer != NULL;
	if (building_vertex_total > 0)
	{
		objects->pool_weathering_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, (uint32_t)(sizeof(float) * 4 * building_vertex_total));
	}
	// (the models' own uploads first: they may still be waiting)
	gpu_flush_uploads();
	if (gpu_commands() == NULL)
	{
		return false;
	}
	for (int m = 0; m < objects->model_count; m++)
	{
		const object_model_t *model = &objects->models[m];
		// (what each buffer of it takes: the vertices, the indices; a
		// building's tangents and weathering)
		// (from the buffers put aside where it was in them, at its bases
		// there; else from its own)
		bool from_old = model_from_old_pool(objects, m, false);
		gpu_buffer_t *sources[4] =
		{
			from_old ? objects->old_pool_buffers[0] : model->vertex_buffer, from_old ? objects->old_pool_buffers[1] : model->index_buffer,
			from_old ? objects->old_pool_buffers[2] : model->tangent_buffer, from_old ? objects->old_pool_buffers[3] : model->weathering_buffer,
		};
		gpu_buffer_t *targets[4] = { objects->pool_vertex_buffer, objects->pool_index_buffer, objects->pool_tangent_buffer, objects->pool_weathering_buffer };
		uint32_t strides[4] = { (uint32_t)OBJECT_MODEL_VERTEX_BYTES, (uint32_t)sizeof(uint32_t), (uint32_t)sizeof(float) * 4, (uint32_t)sizeof(float) * 4 };
		uint32_t firsts[4] = { bases[2 * m + 1], bases[2 * m], bases[2 * m + 1], bases[2 * m + 1] };
		uint32_t counts[4] = { model->vertex_total, model->index_total, model->vertex_total, model->vertex_total };
		bool copied = true;

		if (!model_pooled(model))
		{
			continue;
		}
		for (int k = 0; k < 4; k++)
		{
			uint32_t old_first = from_old ? objects->old_pool_bases[2 * m + (k == 1 ? 0 : 1)] : 0u;

			// (its tangents if it has any, its weathering if it is a
			// building's)
			if ((k == 2 && !model->tangents) || (k == 3 && !model_pooled_building(model)) || targets[k] == NULL)
			{
				continue;
			}
			if (sources[k] == NULL)
			{
				copied = false;
				continue;
			}
			gpu_copy_buffer(sources[k], strides[k] * old_first, targets[k], strides[k] * firsts[k], strides[k] * counts[k]);
		}
		// (its packed vertices, which it keeps: never from the buffers before)
		if (objects->pool_packed_buffer != NULL && model->packed_buffer != NULL && bases[2 * m + 1] + model->vertex_total <= objects->pool_packed_vertices)
		{
			gpu_copy_buffer(model->packed_buffer, 0, objects->pool_packed_buffer, (uint32_t)OBJECT_MODEL_PACKED_BYTES * bases[2 * m + 1],
				(uint32_t)OBJECT_MODEL_PACKED_BYTES * model->vertex_total);
		}
		if (!copied)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Objects: the model '%s' has no geometry to put in the shared buffers", model->name);
		}
		// (all of it there: with the tangents of every model, and its
		// weathering if it is a building's)
		set_model_in_pool(objects, m, copied && objects->pool_tangents_all && (!model_pooled_building(model) || objects->pool_weathering_buffer != NULL));
		from_old_count += from_old ? 1 : 0;
	}
	SDL_Log("Objects: the shared buffers: %.1f MB of vertices, %.1f MB of their tangents, %.1f MB of the buildings' weathering, %.1f MB of indices "
		"(%d models' copied from the buffers before); the vertices and tangents packed, a trial beside them: %.1f MB for those %.1f",
		(double)((size_t)OBJECT_MODEL_VERTEX_BYTES * vertex_total) / 1048576.0, (double)(16 * vertex_total) / 1048576.0,
		(double)(16 * building_vertex_total) / 1048576.0, (double)(sizeof(uint32_t) * index_total) / 1048576.0, from_old_count,
		objects->pool_packed_buffer != NULL ? (double)((size_t)OBJECT_MODEL_PACKED_BYTES * vertex_total) / 1048576.0 : 0.0,
		(double)((size_t)(OBJECT_MODEL_VERTEX_BYTES + 16) * vertex_total) / 1048576.0);
	build_plant_pool(objects, bases);
	return true;
}

// The models come since the shared buffers were made (from first_model on)
// copied into the room left there, the rest of the buffers as they are:
// their first index and vertex into bases. False, and nothing copied, if
// one of them does not go there (not a building's) or they do not fit: the
// buffers are then to be made anew
static bool append_to_pool(objects_t *objects, uint32_t *bases, int first_model)
{
	uint32_t vertices_used = objects->pool_building_vertices_used;
	uint32_t indices_used = objects->pool_indices_used;
	bool any = false;

	if (objects->pool_tangent_buffer == NULL || objects->pool_weathering_buffer == NULL)
	{
		return false;
	}
	for (int m = first_model; m < objects->model_count; m++)
	{
		const object_model_t *model = &objects->models[m];

		bases[2 * m] = 0;
		bases[2 * m + 1] = 0;
		if (!model_pooled(model))
		{
			continue;
		}
		if (!model_pooled_building(model) || model->vertex_total > objects->pool_building_vertices_room - vertices_used
			|| model->index_total > objects->pool_indices_room - indices_used)
		{
			return false;
		}
		bases[2 * m] = indices_used;
		bases[2 * m + 1] = vertices_used;
		indices_used += model->index_total;
		vertices_used += model->vertex_total;
		any = true;
	}
	if (!any)
	{
		return true;
	}
	// (the models' own uploads first: they may still be waiting)
	gpu_flush_uploads();
	if (gpu_commands() == NULL)
	{
		return false;
	}
	for (int m = first_model; m < objects->model_count; m++)
	{
		const object_model_t *model = &objects->models[m];
		gpu_buffer_t *sources[4] = { model->vertex_buffer, model->index_buffer, model->tangent_buffer, model->weathering_buffer };
		gpu_buffer_t *targets[4] = { objects->pool_vertex_buffer, objects->pool_index_buffer, objects->pool_tangent_buffer, objects->pool_weathering_buffer };
		uint32_t strides[4] = { (uint32_t)OBJECT_MODEL_VERTEX_BYTES, (uint32_t)sizeof(uint32_t), (uint32_t)sizeof(float) * 4, (uint32_t)sizeof(float) * 4 };
		uint32_t firsts[4] = { bases[2 * m + 1], bases[2 * m], bases[2 * m + 1], bases[2 * m + 1] };
		uint32_t counts[4] = { model->vertex_total, model->index_total, model->vertex_total, model->vertex_total };

		if (!model_pooled(model))
		{
			continue;
		}
		for (int k = 0; k < 4; k++)
		{
			gpu_copy_buffer(sources[k], 0, targets[k], strides[k] * firsts[k], strides[k] * counts[k]);
		}
		if (objects->pool_packed_buffer != NULL && model->packed_buffer != NULL && bases[2 * m + 1] + model->vertex_total <= objects->pool_packed_vertices)
		{
			gpu_copy_buffer(model->packed_buffer, 0, objects->pool_packed_buffer, (uint32_t)OBJECT_MODEL_PACKED_BYTES * bases[2 * m + 1],
				(uint32_t)OBJECT_MODEL_PACKED_BYTES * model->vertex_total);
		}
		set_model_in_pool(objects, m, true);
	}
	objects->pool_building_vertices_used = vertices_used;
	objects->pool_indices_used = indices_used;
	return true;
}

static bool building_material(const objects_t *objects, const object_model_t *model, const object_material_t *material);

// A draw of the table, while it is sorted (upload_tables)
typedef struct
{
	uint32_t words[4];
	int model;
	int material;
	int level;
	int group;                         // 0 the camera's buildings, 1 the rest of the shadows' one call, 2 the others
	int order;                         // where it was
} table_draw_t;

// Two materials alike for the camera's buildings' one call: the same
// textures, laid the same way, the same look (building_material_uniforms)
static int compare_building_materials(const object_material_t *a, const object_material_t *b)
{
	const void *a_keys[4] = { a->texture, a->normal_texture, a->orm_texture, a->emissive_texture };
	const void *b_keys[4] = { b->texture, b->normal_texture, b->orm_texture, b->emissive_texture };

	for (int k = 0; k < 4; k++)
	{
		if (a_keys[k] != b_keys[k])
		{
			return (uintptr_t)a_keys[k] < (uintptr_t)b_keys[k] ? -1 : 1;
		}
	}
	if (a->triplanar != b->triplanar)
	{
		return a->triplanar ? 1 : -1;
	}
	if (a->triplanar_meters != b->triplanar_meters)
	{
		return a->triplanar_meters < b->triplanar_meters ? -1 : 1;
	}
	if (a->thatch != b->thatch)
	{
		return a->thatch ? 1 : -1;
	}
	if (a->shaded != b->shaded)
	{
		return a->shaded ? 1 : -1;
	}
	return 0;
}

// The table's order: by group; the camera's buildings by material, then as
// they came; the rest as they came (by model)
static int compare_table_draws(void *context, const void *left, const void *right)
{
	const objects_t *objects = context;
	const table_draw_t *a = left;
	const table_draw_t *b = right;

	if (a->group != b->group)
	{
		return a->group < b->group ? -1 : 1;
	}
	if (a->group == 0)
	{
		int by_material = compare_building_materials(&objects->models[a->model].materials[a->material],
			&objects->models[b->model].materials[b->material]);

		if (by_material != 0)
		{
			return by_material;
		}
	}
	// The others: a model's levels of one material together (draw_models
	// sends them in one call: a tree seen at level 0 only still had a draw
	// for each of the others, of no objects, each bound and pushed)
	if (a->group == 2)
	{
		if (a->model != b->model)
		{
			return a->model < b->model ? -1 : 1;
		}
		if (a->material != b->material)
		{
			return a->material < b->material ? -1 : 1;
		}
		if (a->level != b->level)
		{
			return a->level < b->level ? -1 : 1;
		}
	}
	return a->order < b->order ? -1 : (a->order > b->order ? 1 : 0);
}

// The tables that do not change while the game runs: per type, per model,
// and the draws (every material of every model)

// Whether a type is a plant (its category: trees, bushes, grass, flowers,
// crops, cacti, water plants), for the far shadow map left without them
// (render.debug_far_shadow_no_plants)
static bool type_is_plant(const objects_t *objects, const object_type_t *type)
{
	static const char *const plants[] = { "trees", "bushes", "grass", "flowers", "crops", "cacti", "water plants" };
	const char *category;

	if (type->category < 0 || type->category >= objects->types.category_count)
	{
		return false;
	}
	category = objects->types.categories[type->category];
	for (size_t i = 0; i < SDL_arraysize(plants); i++)
	{
		if (SDL_strcmp(category, plants[i]) == 0)
		{
			return true;
		}
	}
	return false;
}

static bool upload_tables(objects_t *objects)
{
	int type_count = SDL_max(objects->types.type_count, 1);
	int model_count = SDL_max(objects->model_count, 1);
	float *types = SDL_calloc((size_t)type_count * 4, sizeof(float));
	// Per model: its box (see objects_cull.comp), then its impostor's
	// bounding sphere (radius 0: none)
	float *models = SDL_calloc((size_t)model_count * MODEL_FLOATS, sizeof(float));
	uint32_t *draws;
	int draw_count = 0;
	bool ok = types != NULL && models != NULL;

	for (int m = 0; m < objects->model_count; m++)
	{
		draw_count += objects->models[m].material_count * (objects->models[m].lods ? LOD_LEVELS : 1) + (has_impostor(objects, m) ? 1 : 0);
	}
	draws = SDL_calloc((size_t)SDL_max(draw_count, 1) * 4, sizeof(uint32_t));
	objects->draw_models = SDL_calloc((size_t)SDL_max(draw_count, 1), sizeof(int));
	objects->draw_materials = SDL_calloc((size_t)SDL_max(draw_count, 1), sizeof(int));
	objects->draw_levels = SDL_calloc((size_t)SDL_max(draw_count, 1), sizeof(int));
	objects->draw_flags = SDL_calloc((size_t)SDL_max(draw_count, 1), sizeof(uint32_t));
	ok = ok && draws != NULL && objects->draw_models != NULL && objects->draw_materials != NULL && objects->draw_levels != NULL
		&& objects->draw_flags != NULL;
	// (the shadows' shared buffers: each model's first index and vertex there)
	uint32_t *pool_bases = SDL_calloc((size_t)model_count * 2, sizeof(uint32_t));
	bool pooled = false;

	// (kept as they were if only procedural models came: those that go in
	// them copied into the room left there, the others' at 0; else, or with
	// no room left, made anew and their bases kept for next time)
	if (ok && pool_bases != NULL && objects->pool_kept && objects->pool_vertex_buffer != NULL && objects->pool_kept_bases != NULL)
	{
		int kept_count = SDL_min(objects->pool_kept_model_count, model_count);

		SDL_memcpy(pool_bases, objects->pool_kept_bases, sizeof(uint32_t) * 2 * (size_t)kept_count);
		pooled = append_to_pool(objects, pool_bases, kept_count);
		if (pooled && model_count > objects->pool_kept_model_count)
		{
			uint32_t *kept = SDL_realloc(objects->pool_kept_bases, sizeof(uint32_t) * 2 * (size_t)model_count);

			if (kept != NULL)
			{
				SDL_memcpy(kept, pool_bases, sizeof(uint32_t) * 2 * (size_t)model_count);
				objects->pool_kept_bases = kept;
				objects->pool_kept_model_count = model_count;
			}
			else
			{
				pooled = false;
			}
		}
		// (no room left: put aside, for the ones made anew just below to
		// copy from)
		if (!pooled)
		{
			retire_pool(objects);
		}
	}
	if (ok && pool_bases != NULL && !pooled)
	{
		pooled = build_pool(objects, pool_bases);
		if (pooled)
		{
			uint32_t *kept = SDL_realloc(objects->pool_kept_bases, sizeof(uint32_t) * 2 * (size_t)model_count);

			if (kept != NULL)
			{
				SDL_memcpy(kept, pool_bases, sizeof(uint32_t) * 2 * (size_t)model_count);
				objects->pool_kept_bases = kept;
				objects->pool_kept_model_count = model_count;
			}
		}
	}
	objects->pool_kept = false;
	// The buffers put aside have been copied from (or none could be made):
	// let go; and no model told to be in the shared buffers that is not in
	// the ones there are now
	release_old_pool(objects);
	for (int m = 0; m < objects->model_in_pool_capacity && m < objects->model_count; m++)
	{
		const object_model_t *model = &objects->models[m];
		bool there = pooled && (model->plant ? m < objects->plant_pool_models && objects->plant_pool_vertex_buffer != NULL && model_plant_pooled(model)
			: objects->pool_vertex_buffer != NULL && model_pooled(model));

		if (objects->model_in_pool[m] != 0 && !there)
		{
			objects->model_in_pool[m] = 0;
			if (model->vertex_buffer == NULL)
			{
				SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Objects: the geometry of '%s' was in the shared buffers alone, and those could not be made again",
					model->name);
			}
		}
	}

	if (!pooled && ok)
	{
		SDL_Log("Objects: no shared buffers for the shadows; drawn a material at a time");
	}
	objects->shadow_batch_count = 0;
	if (ok)
	{
		objects->farthest_draw_distance = 0.0f;
		objects->farthest_draw_type_count = objects->types.type_count;
		for (int t = 0; t < objects->types.type_count; t++)
		{
			const object_type_t *type = &objects->types.types[t];

			objects->farthest_draw_distance = SDL_max(objects->farthest_draw_distance, type->draw_distance_meters);
			types[4 * t] = type->draw_distance_meters;
			types[4 * t + 1] = (type->shadow == OBJECT_SHADOW_ALL ? 2.0f : type->shadow == OBJECT_SHADOW_NEAR ? 1.0f : 0.0f)
				+ (type_is_plant(objects, type) ? 8.0f : 0.0f);
			// The box comes from the type's own model, whatever it looks like now
			types[4 * t + 2] = (float)SDL_max(type->model, 0);
			// (all of them there, until objects_update_seasons says)
			types[4 * t + 3] = 1.0f;
		}
		// What each model's types say of it (whole at every distance, the
		// largest lod_distance_scale), in one go over the types: a go over
		// them for every model was models times types, millions of looks
		// once the breakable buildings' procedural models (a type each)
		// came, every time one came
		bool *model_whole = SDL_calloc((size_t)model_count, sizeof(bool));
		float *model_scale = SDL_calloc((size_t)model_count, sizeof(float));
		// (and a type's own distances for its levels, objects.ini's
		// lod_meters: the first type of a model that gives them)
		float *model_meters = SDL_calloc((size_t)model_count * 3, sizeof(float));

		if (model_whole != NULL && model_scale != NULL)
		{
			for (int t = 0; t < objects->types.type_count; t++)
			{
				const object_type_t *type = &objects->types.types[t];
				int used[3] = { type->model, type->damaged_model, type->destroyed_model };

				for (int k = 0; k < 3; k++)
				{
					// (the same model twice in a type: counted once)
					if (used[k] < 0 || used[k] >= objects->model_count || (k > 0 && used[k] == used[0]) || (k > 1 && used[k] == used[1]))
					{
						continue;
					}
					model_whole[used[k]] = model_whole[used[k]] || type->no_lod;
					model_scale[used[k]] = SDL_max(model_scale[used[k]], type->lod_distance_scale);
					if (model_meters != NULL && type->lod_meters[0] > 0.0f && model_meters[3 * used[k]] <= 0.0f)
					{
						SDL_memcpy(&model_meters[3 * used[k]], type->lod_meters, sizeof(float) * 3);
					}
				}
			}
		}
		for (int m = 0; m < objects->model_count; m++)
		{
			const object_model_t *model = &objects->models[m];

			models[MODEL_FLOATS * m] = model->horizontal_radius;
			models[MODEL_FLOATS * m + 1] = model->bounds_minimum.y;
			models[MODEL_FLOATS * m + 2] = model->bounds_maximum.y;
			models[MODEL_FLOATS * m + 3] = SDL_max(SDL_fabsf(model->bounds_maximum.y), SDL_fabsf(model->bounds_minimum.y));
			if (has_impostor(objects, m))
			{
				SDL_memcpy(&models[MODEL_FLOATS * m + 4], objects->impostors[m].sphere, sizeof(float) * 4);
			}
			// (a type of it with no_lod: whole at every distance, its levels
			// not drawn; the largest say, as lod_distance_scale's)
			bool whole = model_whole != NULL && model_whole[m];

			models[MODEL_FLOATS * m + 8] = model->lods && !whole ? 1.0f : 0.0f;
			// Its levels (objects_cull.comp): a tree's by its height on
			// screen (they leave out its finest branches); a prop's (meshes
			// of their own, tools/potop_prop) by how far off each is: 2 and
			// the three errors
			// (its size on screen the larger of its height and its width:
			// a low wide one, a yard of sheds, piles and tools 4 m high and
			// 14 across, went coarse a few meters off, judged by its
			// height alone)
			models[MODEL_FLOATS * m + 9] = SDL_max(model->bounds_maximum.y - model->bounds_minimum.y, 1.6f * model->horizontal_radius);
			for (int k = 0; k < model->material_count; k++)
			{
				if (model->materials[k].lod_meshes && !whole)
				{
					models[MODEL_FLOATS * m + 8] = 2.0f;
					SDL_memcpy(&models[MODEL_FLOATS * m + 9], model->lod_errors, sizeof(float) * 3);
					// (a plant's whose recipe gave each level its distance:
					// 3 and the meters, exactly, whatever the settings)
					if (model->lod_meters[0] > 0.0f)
					{
						models[MODEL_FLOATS * m + 8] = 3.0f;
						SDL_memcpy(&models[MODEL_FLOATS * m + 9], model->lod_meters, sizeof(float) * 3);
					}
					break;
				}
			}
			// (its type's own distances, objects.ini's lod_meters: those,
			// exactly, whatever its kind of levels and the settings)
			if (models[MODEL_FLOATS * m + 8] > 0.5f && model_meters != NULL && model_meters[3 * m] > 0.0f)
			{
				models[MODEL_FLOATS * m + 8] = 3.0f;
				SDL_memcpy(&models[MODEL_FLOATS * m + 9], &model_meters[3 * m], sizeof(float) * 3);
			}
			// (its type's lod_distance_scale: the houses' finer farther off,
			// the forests' as they were; the largest of the types using it)
			{
				float scale = model_scale != NULL ? model_scale[m] : 0.0f;
				// (by height: the height on screen it is judged by; a
				// generated house's or a prop's own levels: each one's error
				// in meters, the same: farther before it is small enough)
				for (int k = 0; k < (models[MODEL_FLOATS * m + 8] > 2.5f ? 0 : (models[MODEL_FLOATS * m + 8] > 1.5f ? 3 : 1)); k++)
				{
					models[MODEL_FLOATS * m + 9 + k] *= scale > 0.0f ? SDL_clamp(scale, 0.1f, 20.0f) : 1.0f;
				}
			}
			// Its box across (x and z, least and most): the occlusion test's
			// box turned as the object stands (a long house's outline, not a
			// square round its farthest corner)
			models[MODEL_FLOATS * m + 12] = model->bounds_minimum.x;
			models[MODEL_FLOATS * m + 13] = model->bounds_minimum.z;
			models[MODEL_FLOATS * m + 14] = model->bounds_maximum.x;
			models[MODEL_FLOATS * m + 15] = model->bounds_maximum.z;
			// Its place in the shared buffers (bits, objects_cull.comp)
			if (pooled)
			{
				SDL_memcpy(&models[MODEL_FLOATS * m + 16], &pool_bases[2 * m], sizeof(uint32_t) * 2);
			}
			// Its impostor's layer in its kind's arrays, and how leafy (a
			// plant's -1: told a texel at a time), into its impostors'
			// instances (objects_cull.comp, impostor.vert)
			if (has_impostor(objects, m))
			{
				// (with how wide its pictures are covered after the point:
				// 0.9 of it, 0 not known; impostor.vert takes them apart)
				models[MODEL_FLOATS * m + 18] = (float)objects->impostors[m].layer + 0.9f * SDL_clamp(objects->impostors[m].across, 0.0f, 1.0f);
				models[MODEL_FLOATS * m + 19] = objects->impostors[m].look[1] > 0.5f ? -1.0f : objects->impostors[m].look[0];
			}
			// A building's look (its type's age, its spread, its lichen and
			// moss): into each of its instances, for prop_body.glsl, so that
			// the buildings of many models share one draw
			models[MODEL_FLOATS * m + 20] = model->age;
			models[MODEL_FLOATS * m + 21] = model->age_random;
			models[MODEL_FLOATS * m + 22] = model->lichen > 0.0f ? model->lichen : BUILDING_LICHEN;
			models[MODEL_FLOATS * m + 23] = model->moss > 0.0f ? model->moss : BUILDING_MOSS;
			// Its impostor from so many meters on, exactly (its recipe's;
			// 0: by the settings, objects_cull.comp)
			models[MODEL_FLOATS * m + 24] = model->impostor_meters;
			// Each material at each of the model's levels of detail (one if it
			// has none), of that level's count (level * model_count + m)
			for (int level = 0; level < (model->lods && !whole ? LOD_LEVELS : 1); level++)
			{
				for (int k = 0; k < model->material_count; k++)
				{
					const object_material_t *material = &model->materials[k];
					int index_count = level > 0 && material->lods ? material->lod_index_count[level - 1] : material->index_count;

					if (index_count <= 0)
					{
						continue;
					}
					draws[4 * objects->draw_count] = (uint32_t)(level * objects->model_count + m);
					draws[4 * objects->draw_count + 1] = (uint32_t)index_count;
					// (its own mesh at that level, or the first part of its own)
					draws[4 * objects->draw_count + 2] = (uint32_t)(level > 0 && material->lod_meshes ? material->lod_index_offset[level - 1]
						: material->index_offset);
					// Its arguments of the shared buffers: in the shadows for
					// every material of a model that is in them; for the
					// camera where its tangents are there too (and, a
					// building's material, its weathering). Of those, the
					// ones that go in a call of many: the shadows' opaque
					// ones, the camera's buildings'
					// (a plant's: of the plants' shared buffers, if it was there
					// when they were made)
					bool plant_pooled = pooled && m < objects->plant_pool_models && objects->plant_pool_vertex_buffer != NULL
						&& model_plant_pooled(model) && material->texture != NULL;
					bool in_pool = pooled && model_pooled(model) && material->texture != NULL;
					bool shadow_batched = pooled && draw_batched_in_shadows(model, material);
					bool building = building_material(objects, model, material);
					bool building_pooled = model_pooled_building(model) && objects->pool_weathering_buffer != NULL;
					bool building_batched = shadow_batched && building_pooled && building;
					bool camera_pooled = in_pool && objects->pool_tangent_buffer != NULL && objects->pool_tangents_all && model->tangents
						&& (!building || building_pooled);

					draws[4 * objects->draw_count + 3] = (uint32_t)level | (material->shuffled ? DRAW_SHUFFLED : 0u)
						| (in_pool || plant_pooled ? DRAW_POOLED : 0u) | (camera_pooled || plant_pooled ? DRAW_POOLED_CAMERA : 0u)
						| (shadow_batched ? DRAW_SHADOW_BATCH : 0u) | (building_batched ? DRAW_BUILDING_BATCH : 0u)
						| (material->no_shadow ? DRAW_NO_SHADOW : 0u);
					// (a draw of its that is not made from the shared
					// buffers, by the shadows or by the camera: its own
					// buffers are still drawn from, and stay)
					if (material->texture != NULL && !((in_pool && camera_pooled) || plant_pooled) && m < objects->model_in_pool_capacity
						&& objects->model_in_pool[m] != 0)
					{
						objects->model_in_pool[m] = MODEL_IN_POOL_AND_OWN;
					}
					objects->draw_models[objects->draw_count] = m;
					objects->draw_materials[objects->draw_count] = k;
					objects->draw_levels[objects->draw_count] = level;
					objects->draw_count++;
				}
			}
		}
		SDL_free(model_whole);
		SDL_free(model_scale);
		SDL_free(model_meters);
		// The models' own buffers let go where the shared ones hold all
		// that is drawn of them: their geometry on the card once, not twice
		// (the impostors' baker takes it from the shared buffers then)
		{
			int let_go = 0;
			uint64_t bytes = 0;

			for (int m = 0; m < objects->model_in_pool_capacity && m < objects->model_count; m++)
			{
				object_model_t *model = &objects->models[m];

				if (objects->model_in_pool[m] == MODEL_IN_POOL_AND_OWN)
				{
					objects->model_in_pool[m] = 1;
					continue;
				}
				if (objects->model_in_pool[m] == 0 || model->vertex_buffer == NULL)
				{
					continue;
				}
				bytes += (uint64_t)model->vertex_total * ((uint64_t)OBJECT_MODEL_VERTEX_BYTES + (model->tangent_buffer != NULL ? 16u : 0u)
					+ (model->plant_buffer != NULL ? 16u : 0u) + (model->weathering_buffer != NULL ? 16u : 0u))
					+ (uint64_t)model->index_total * sizeof(uint32_t);
				object_model_release_buffers(model);
				let_go++;
			}
			if (let_go > 0)
			{
				SDL_Log("Objects: %d models' own buffers let go (%.1f MB): their geometry is in the shared buffers alone", let_go,
					(double)bytes / 1048576.0);
			}
		}
		// The camera's buildings' draws first (by material), the rest of the
		// shadows' one call next, the others after them (as they came)
		{
			int material_draws = objects->draw_count;
			table_draw_t *sorted = SDL_malloc(sizeof(table_draw_t) * (size_t)SDL_max(material_draws, 1));

			if (sorted != NULL)
			{
				for (int d = 0; d < material_draws; d++)
				{
					SDL_memcpy(sorted[d].words, &draws[4 * d], sizeof(uint32_t) * 4);
					sorted[d].model = objects->draw_models[d];
					sorted[d].material = objects->draw_materials[d];
					sorted[d].level = objects->draw_levels[d];
					sorted[d].group = (draws[4 * d + 3] & DRAW_BUILDING_BATCH) != 0u ? 0 : ((draws[4 * d + 3] & DRAW_SHADOW_BATCH) != 0u ? 1 : 2);
					sorted[d].order = d;
				}
				SDL_qsort_r(sorted, (size_t)material_draws, sizeof(table_draw_t), compare_table_draws, objects);
				objects->building_batch_count = 0;
				objects->shadow_batch_count = 0;
				for (int d = 0; d < material_draws; d++)
				{
					SDL_memcpy(&draws[4 * d], sorted[d].words, sizeof(uint32_t) * 4);
					objects->draw_models[d] = sorted[d].model;
					objects->draw_materials[d] = sorted[d].material;
					objects->draw_levels[d] = sorted[d].level;
					objects->building_batch_count += sorted[d].group == 0 ? 1 : 0;
					objects->shadow_batch_count += sorted[d].group <= 1 ? 1 : 0;
				}
				{
					int runs = 0;

					for (int d = 0; d < objects->building_batch_count; d++)
					{
						runs += d == 0 || compare_building_materials(&objects->models[objects->draw_models[d - 1]].materials[objects->draw_materials[d - 1]],
							&objects->models[objects->draw_models[d]].materials[objects->draw_materials[d]]) != 0 ? 1 : 0;
					}
					// (once: made again for every procedural model that comes,
					// ten times a second while a building breaks, it filled the log)
					if (!objects->draws_told)
					{
						SDL_Log("Objects: %d of %d draws go into the shadows in one call; the buildings' %d in %d calls (one a material) for the camera",
							objects->shadow_batch_count, material_draws, objects->building_batch_count, runs);
						objects->draws_told = true;
					}
				}
			}
			else
			{
				// (no room to sort them: none batched, each drawn as it was)
				for (int d = 0; d < material_draws; d++)
				{
					draws[4 * d + 3] &= ~(DRAW_POOLED | DRAW_POOLED_CAMERA | DRAW_BUILDING_BATCH | DRAW_SHADOW_BATCH);
				}
			}
			SDL_free(sorted);
		}
		// The impostors' draws, after every material's: one per model that
		// has one, of the model's second set of counts (model_count + m)
		objects->impostor_first_draw = objects->draw_count;
		for (int m = 0; m < objects->model_count; m++)
		{
			if (has_impostor(objects, m))
			{
				draws[4 * objects->draw_count] = (uint32_t)(LOD_LEVELS * objects->model_count + m);
				draws[4 * objects->draw_count + 1] = 6;
				draws[4 * objects->draw_count + 2] = 0;
				objects->draw_models[objects->draw_count] = m;
				objects->draw_materials[objects->draw_count] = -1;
				objects->draw_levels[objects->draw_count] = 0;
				objects->draw_count++;
			}
		}
		objects->impostor_draw_count = objects->draw_count - objects->impostor_first_draw;
		objects->draw_table_stamp++;
		assign_draw_classes(objects, draws);
		// (each draw's flags kept: draw_models binds the shared buffers or
		// the model's own by them)
		for (int d = 0; d < objects->draw_count; d++)
		{
			objects->draw_flags[d] = draws[4 * d + 3];
		}
		// Each model's sway and flutter in the wind: from the type it is the
		// model of (the first, if several)
		SDL_free(objects->model_wind);
		objects->model_wind = SDL_calloc((size_t)model_count * 3, sizeof(float));
		objects->model_wind_count = objects->model_wind != NULL ? objects->model_count : 0;
		for (int t = objects->types.type_count - 1; t >= 0 && objects->model_wind != NULL; t--)
		{
			const object_type_t *type = &objects->types.types[t];

			// (a still one, a mushroom, none whatever its type says)
			if (type->model >= 0 && type->model < objects->model_count && !objects->models[type->model].still)
			{
				const object_model_t *model = &objects->models[type->model];

				// (a plant's own, from its pobj, where its type does not say)
				objects->model_wind[3 * type->model] = model->wind_given && !type->sway_own ? model->sway : type->sway_meters;
				objects->model_wind[3 * type->model + 1] = model->wind_given && !type->flutter_own ? model->flutter : type->flutter_meters;
				objects->model_wind[3 * type->model + 2] = model->wind_given && !type->stiffness_own ? model->stiffness : type->stiffness;
			}
		}
		objects->type_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, (uint32_t)(sizeof(float) * 4 * (size_t)type_count));
		objects->model_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ,
			(uint32_t)(sizeof(float) * MODEL_FLOATS * (size_t)model_count));
		objects->draw_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ,
			(uint32_t)(sizeof(uint32_t) * 4 * (size_t)SDL_max(draw_count, 1)));
		ok = objects->type_buffer != NULL && objects->model_buffer != NULL && objects->draw_buffer != NULL;
	}
	if (ok)
	{
		// (each model's nearest instance: the culling's own, one pass's
		// after another's)
		objects->nearest_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			(uint32_t)(sizeof(uint32_t) * (size_t)SDL_max(model_count, 1)));
		ok = objects->nearest_buffer != NULL;
	}
	for (int p = 0; p < OBJECTS_PASSES && ok; p++)
	{
		// Per model at each level of detail, then per model's impostor:
		// count, next place, first place
		objects->count_buffers[p] = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			(uint32_t)(sizeof(uint32_t) * 3 * (LOD_LEVELS + 1) * (size_t)model_count));
		objects->argument_storage[p] = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			argument_bytes(draw_count));
		// Only the indirect draws read this one (see particles.h on why the
		// arguments are written elsewhere and copied), and with the texture
		// table the vertex shaders, the draws' order in it
		objects->argument_buffers[p] = gpu_create_buffer(
			SDL_GPU_BUFFERUSAGE_INDIRECT | (gpu_table_available() ? SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ : 0), argument_bytes(draw_count));
		ok = objects->count_buffers[p] != NULL && objects->argument_storage[p] != NULL && objects->argument_buffers[p] != NULL;
	}
	if (ok)
	{
		gpu_upload_buffer(objects->type_buffer, 0, types, sizeof(float) * 4 * (size_t)type_count);
		gpu_upload_buffer(objects->model_buffer, 0, models, sizeof(float) * MODEL_FLOATS * (size_t)model_count);
		gpu_upload_buffer(objects->draw_buffer, 0, draws, sizeof(uint32_t) * 4 * (size_t)SDL_max(draw_count, 1));
	}
	SDL_free(objects->type_table);
	objects->type_table = types;
	// (its shares are the new table's own: objects_update_seasons' again)
	objects->type_table_generation++;
	// (kept: objects_instance_level reads it)
	SDL_free(objects->model_table);
	objects->model_table = models;
	objects->model_table_count = model_count;
	SDL_free(draws);
	SDL_free(pool_bases);
	objects->gpu_tables_ready = ok;
	if (!ok)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Objects: the GPU refused the culling tables; no objects drawn");
	}
	return ok;
}

// A slot's record and cell word, as objects_cull.comp reads them
// A quaternion (x, y, z, w) turning a vector
static void spin_rotate(const float q[4], const float v[3], float out[3])
{
	// v + 2 q.xyz x (q.xyz x v + w v)
	float c[3] = { q[1] * v[2] - q[2] * v[1] + q[3] * v[0], q[2] * v[0] - q[0] * v[2] + q[3] * v[1], q[0] * v[1] - q[1] * v[0] + q[3] * v[2] };

	out[0] = v[0] + 2.0f * (q[1] * c[2] - q[2] * c[1]);
	out[1] = v[1] + 2.0f * (q[2] * c[0] - q[0] * c[2]);
	out[2] = v[2] + 2.0f * (q[0] * c[1] - q[1] * c[0]);
}

// A turning one where the clock has it: its model's origin is what it turns
// round (a windmill's sails' hub), standing spin_pivot from the spot it was
// placed on, turned as it stands; its own turn round the type's axis first.
// (Its placement stays put as it turns: its distance, its level of detail,
// its fade never jump.) Each from its own start (by where it stands), not
// all in step
static void spin_placement(const objects_t *objects, const object_instance_t *instance, const object_type_t *type, float placement[4],
	float rotation[4])
{
	uint32_t spot = (uint32_t)SDL_lroundf(instance->x * 7.0f) * 73856093u ^ (uint32_t)SDL_lroundf(instance->z * 7.0f) * 19349663u;
	double turns = objects->spin_seconds * (double)type->spin_rpm / 60.0 + (double)(spot % 1000u) / 1000.0;
	float angle = (float)((turns - SDL_floor(turns)) * 2.0 * 3.14159265358979);
	float half_sine = SDL_sinf(0.5f * angle);
	float spin[4] = { type->spin_axis[0] * half_sine, type->spin_axis[1] * half_sine, type->spin_axis[2] * half_sine, SDL_cosf(0.5f * angle) };
	const float *q = instance->rotation;
	float total[4];
	float pivot[3];

	// total = q * spin (the spin first)
	total[0] = q[3] * spin[0] + q[0] * spin[3] + q[1] * spin[2] - q[2] * spin[1];
	total[1] = q[3] * spin[1] - q[0] * spin[2] + q[1] * spin[3] + q[2] * spin[0];
	total[2] = q[3] * spin[2] + q[0] * spin[1] - q[1] * spin[0] + q[2] * spin[3];
	total[3] = q[3] * spin[3] - q[0] * spin[0] - q[1] * spin[1] - q[2] * spin[2];
	spin_rotate(q, type->spin_pivot, pivot);
	for (int k = 0; k < 3; k++)
	{
		placement[k] += pivot[k] * placement[3];
	}
	SDL_memcpy(rotation, total, sizeof(total));
}

static void pack_slot(const objects_t *objects, int slot, uint32_t *out)
{
	int k = objects->slot_instance[slot];

	out[0] = (uint32_t)slot;
	SDL_memset(&out[1], 0, sizeof(uint32_t) * (RECORD_WORDS + 1));
	out[1 + 6] = MODEL_NONE;
	out[1 + RECORD_WORDS] = CELL_NONE;
	if (k < 0 || k >= objects->instance_count)
	{
		return;
	}
	{
		const object_instance_t *instance = &objects->instances[k];
		const object_type_t *type = &objects->types.types[instance->type];
		int model = objects_instance_model(objects, instance);
		float placement[4] = { instance->x, objects_instance_base_y(instance), instance->z, instance->scale };
		float turned[4] = { instance->rotation[0], instance->rotation[1], instance->rotation[2], instance->rotation[3] };
		int16_t rotation[4];
		// (a turning one moves every frame: no grid cell, as a loose one,
		// drawn in the near map's moving layer and culled round its sphere)
		bool moving = type->spins || (instance->state & OBJECT_STATE_MOVING) != 0;
		bool free = (instance->state & OBJECT_STATE_FREE) != 0 || moving;

		if (type->spins)
		{
			spin_placement(objects, instance, type, placement, turned);
		}
		SDL_memcpy(&out[1], placement, sizeof(placement));
		for (int i = 0; i < 4; i++)
		{
			rotation[i] = (int16_t)SDL_lroundf(SDL_clamp(turned[i], -1.0f, 1.0f) * 32767.0f);
		}
		out[1 + 4] = (uint32_t)(uint16_t)rotation[0] | ((uint32_t)(uint16_t)rotation[1] << 16);
		out[1 + 5] = (uint32_t)(uint16_t)rotation[2] | ((uint32_t)(uint16_t)rotation[3] << 16);
		out[1 + 6] = (model < 0 ? MODEL_NONE : (uint32_t)model) | ((uint32_t)instance->type << 16);
		// (its fire's slot + 1, 0: not burning: burning.h; over it a
		// building piece's place on the wreck atlas, 24 bits)
		out[1 + 7] = instance->burn_slot | (instance->uv_shift << 8);
		out[1 + 8] = instance->emissive_off[0];
		out[1 + 9] = instance->emissive_off[1];
		out[1 + RECORD_WORDS] = (free ? CELL_NONE : (uint32_t)grid_cell_of(objects, instance->x, instance->z))
			| (free || instance->flatten > 0.0f ? FLAG_TUMBLES : 0u) | (moving ? FLAG_SPINS : 0u)
			| (k < objects->sorted_count && objects->stray_marks != NULL && objects->stray_marks[k] ? FLAG_STRAY : 0u);
	}
}

// (groups: how many work groups; or, counted is the pass's dispatch
// buffer: as many as the card itself found, MODE_RANGES)
static void dispatch_cull(objects_t *objects, pass_t pass, cull_uniforms_t *uniforms, int mode, uint32_t groups, gpu_buffer_t *counted)
{
	gpu_buffer_t *written[7] = { objects->count_buffers[pass], objects->instance_buffers[pass], objects->argument_storage[pass],
		objects->decision_buffers[pass], objects->occlusion_debug_buffer, objects->nearest_buffer, objects->cell_work_buffers[pass] };
	// (SDL_GPU allows 8 read-only storage buffers a stage: the pass's ranges
	// are in its visible cells' buffer, after the bits; with the cells
	// chosen on the card, the cells' table in its place)
	gpu_buffer_t *read_only[8] = { objects->record_buffer, objects->slot_cell_buffer, objects->type_buffer, objects->model_buffer,
		objects->draw_buffer, uniforms->cells[0] != 0 ? objects->cell_table_buffer : objects->cell_visible_buffers[pass],
		hiz_buffer(objects->occlusion), objects->order_buffer };
	gpu_compute_pass_t *compute = gpu_compute_begin(NULL, 0, written, 7);

	if (compute == NULL)
	{
		return;
	}
	gpu_compute_pipeline(compute, objects->use_subgroups && objects->cull_subgroups_pipeline != NULL ? objects->cull_subgroups_pipeline
		: objects->cull_pipeline);
	{
		// (the ground's heights and the water on it: for what lies wholly
		// under the water; without either, something never read)
		bool given = objects->ground_height_texture != NULL && objects->ground_water_texture != NULL;
		gpu_sampled_texture_t ground[2] =
		{
			{ given ? objects->ground_height_texture : objects->no_water_texture, gpu.nearest_clamp },
			{ given ? objects->ground_water_texture : objects->no_water_texture, gpu.nearest_clamp },
		};

		gpu_compute_textures(compute, 0, ground, 2);
	}
	gpu_compute_read_buffers(compute, 0, read_only, 8);
	uniforms->mode = mode;
	gpu_compute_push_block(0, uniforms, sizeof(*uniforms));
	if (counted != NULL)
	{
		gpu_compute_dispatch_indirect(compute, counted, 0);
	}
	else
	{
		gpu_compute_dispatch(compute, SDL_clamp(groups, 1u, (uint32_t)MAXIMUM_GROUPS), 1, 1);
	}
	gpu_compute_end(compute);
}

// The slots of the objects that changed go up (in batches), and the
// record buffers grow with the slots
static void mark_type_models(const objects_t *objects, uint8_t *table, int type_index);

// What is kept of the loose objects after the cells (objects.h), made
// again if they, a type of theirs or the models changed. False: not kept
// (no grid, no memory); they are then gone over one by one as before
static bool refresh_loose(objects_t *objects)
{
	int cell_count = objects->grid_size * objects->grid_size;
	int first;
	int last;

	if (objects->grid_first == NULL || objects->grid_dirty || objects->model_count <= 0)
	{
		return false;
	}
	if (objects->loose_valid && objects->loose_generation == objects->generation && objects->loose_serial_kept == objects->loose_serial
		&& objects->loose_model_count == objects->model_count && objects->loose_type_count == objects->types.type_count)
	{
		return true;
	}
	first = objects->grid_first[cell_count];
	last = objects->grid_first[cell_count + 1];
	objects->loose_valid = false;
	if (objects->loose_model_count != objects->model_count || objects->loose_models == NULL)
	{
		uint8_t *grown = SDL_realloc(objects->loose_models, (size_t)objects->model_count);

		if (grown == NULL)
		{
			return false;
		}
		objects->loose_models = grown;
	}
	if (objects->loose_capacity < last - first || objects->loose_blanket == NULL)
	{
		int *grown = SDL_realloc(objects->loose_blanket, sizeof(int) * (size_t)SDL_max(last - first, 1));

		if (grown == NULL)
		{
			return false;
		}
		objects->loose_blanket = grown;
		objects->loose_capacity = SDL_max(last - first, 1);
	}
	SDL_memset(objects->loose_models, 0, (size_t)objects->model_count);
	objects->loose_blanket_count = 0;
	for (int k = first; k < last; k++)
	{
		mark_type_models(objects, objects->loose_models, objects->instances[k].type);
		if (!objects->instances[k].owner_touches)
		{
			objects->loose_blanket[objects->loose_blanket_count++] = k;
		}
	}
	objects->loose_generation = objects->generation;
	objects->loose_serial_kept = objects->loose_serial;
	objects->loose_model_count = objects->model_count;
	objects->loose_type_count = objects->types.type_count;
	objects->loose_valid = true;
	return true;
}

static bool flush_slots(objects_t *objects)
{
	if (objects->slot_count == 0)
	{
		return true;
	}
	// Free objects move with the physics every frame; their slots follow
	// (those after the cells, and the strays come loose since the sort),
	// but for the ones whose owner tells of each move itself
	{
		int cell_count = objects->grid_size * objects->grid_size;

		// (those after the cells from what is kept of them: thousands of a
		// broken building's pieces not gone over to find the few others)
		if (refresh_loose(objects))
		{
			for (int n = 0; n < objects->loose_blanket_count; n++)
			{
				touch_slot(objects, objects->instances[objects->loose_blanket[n]].gpu_slot);
			}
		}
		else
		{
			for (int k = objects->grid_first[cell_count]; k < objects->grid_first[cell_count + 1]; k++)
			{
				if (!objects->instances[k].owner_touches)
				{
					touch_slot(objects, objects->instances[k].gpu_slot);
				}
			}
		}
		for (int n = 0; n < objects->stray_count; n++)
		{
			int k = objects->strays[n];

			if (k < objects->instance_count && (objects->instances[k].state & OBJECT_STATE_FREE) != 0 && !objects->instances[k].owner_touches)
			{
				touch_slot(objects, objects->instances[k].gpu_slot);
			}
		}
		for (int k = objects->sorted_count; k < objects->instance_count; k++)
		{
			if ((objects->instances[k].state & OBJECT_STATE_FREE) != 0 && !objects->instances[k].owner_touches)
			{
				touch_slot(objects, objects->instances[k].gpu_slot);
			}
		}
	}
	if ((uint32_t)objects->slot_count > objects->slot_capacity)
	{
		uint32_t capacity = (uint32_t)objects->slot_count + (uint32_t)objects->slot_count / 2 + 1024;
		uint32_t record_bytes = 0;
		uint32_t cell_bytes = 0;

		// New buffers: everything goes up again
		if (objects->record_buffer != NULL)
		{
			gpu_release_buffer(objects->record_buffer);
			objects->record_buffer = NULL;
		}
		if (objects->slot_cell_buffer != NULL)
		{
			gpu_release_buffer(objects->slot_cell_buffer);
			objects->slot_cell_buffer = NULL;
		}
		objects->record_buffer = grow_buffer(NULL, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			&record_bytes, capacity * sizeof(uint32_t) * RECORD_WORDS);
		objects->slot_cell_buffer = grow_buffer(NULL, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			&cell_bytes, capacity * sizeof(uint32_t));
		if (objects->record_buffer == NULL || objects->slot_cell_buffer == NULL)
		{
			objects->slot_capacity = 0;
			return false;
		}
		objects->slot_capacity = SDL_min(record_bytes / (uint32_t)(sizeof(uint32_t) * RECORD_WORDS), cell_bytes / (uint32_t)sizeof(uint32_t));
		for (int slot = 0; slot < objects->slot_count; slot++)
		{
			touch_slot(objects, slot);
		}
	}
	if (objects->dirty_count == 0)
	{
		return true;
	}
	// Which instance is in which slot: the sorting moved them
	if (objects->slot_map_generation != objects->generation)
	{
		for (int slot = 0; slot < objects->slot_count; slot++)
		{
			objects->slot_instance[slot] = -1;
		}
		for (int k = 0; k < objects->instance_count; k++)
		{
			int slot = objects->instances[k].gpu_slot;

			if (slot >= 0 && slot < objects->slot_count)
			{
				objects->slot_instance[slot] = k;
			}
		}
		objects->slot_map_generation = objects->generation;
	}
	if (objects->update_staging == NULL)
	{
		objects->update_staging = SDL_malloc(sizeof(uint32_t) * UPDATE_WORDS * UPDATE_BATCH);
		if (objects->update_staging == NULL)
		{
			return false;
		}
	}
	objects->update_buffer = grow_buffer(objects->update_buffer, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, &objects->update_capacity,
		sizeof(uint32_t) * UPDATE_WORDS * UPDATE_BATCH);
	if (objects->update_buffer == NULL)
	{
		return false;
	}
	for (int first = 0; first < objects->dirty_count; first += UPDATE_BATCH)
	{
		int count = SDL_min(UPDATE_BATCH, objects->dirty_count - first);
		gpu_buffer_t *written[2] = { objects->record_buffer, objects->slot_cell_buffer };
		gpu_compute_pass_t *compute;
		int32_t uniforms[4] = { count, 0, 0, 0 };

		for (int i = 0; i < count; i++)
		{
			int slot = objects->dirty_slots[first + i];

			pack_slot(objects, slot, &objects->update_staging[(size_t)i * UPDATE_WORDS]);
			objects->slot_dirty[slot] = 0;
		}
		gpu_upload_buffer(objects->update_buffer, 0, objects->update_staging, sizeof(uint32_t) * UPDATE_WORDS * (size_t)count);
		gpu_flush_uploads();
		compute = gpu_compute_begin(NULL, 0, written, 2);
		if (compute == NULL)
		{
			return false;
		}
		gpu_compute_pipeline(compute, objects->update_pipeline);
		gpu_compute_read_buffers(compute, 0, &objects->update_buffer, 1);
		gpu_compute_push_block(0, uniforms, sizeof(uniforms));
		gpu_compute_dispatch(compute, (uint32_t)(count + 255) / 256, 1, 1);
		gpu_compute_end(compute);
	}
	objects->dirty_count = 0;
	return true;
}

// The grid cells the pass may see (a bit each, for the GPU), and how many
// objects it can draw at most: for each cell, those whose type is drawn
// at least as far as the cell is (within a cell they are sorted by draw
// distance, the farthest first), and every free object
// A type's models (its own, damaged, destroyed) marked in a per-model table
static void mark_type_models(const objects_t *objects, uint8_t *table, int type_index)
{
	const object_type_t *type = &objects->types.types[type_index];

	if (type->model >= 0 && type->model < objects->model_count)
	{
		table[type->model] = 1;
	}
	if (type->damaged_model >= 0 && type->damaged_model < objects->model_count)
	{
		table[type->damaged_model] = 1;
	}
	if (type->destroyed_model >= 0 && type->destroyed_model < objects->model_count)
	{
		table[type->destroyed_model] = 1;
	}
}

// A type's models seen this near (the nearest kept)
static void mark_type_distance(objects_t *objects, int type_index, float distance)
{
	const object_type_t *type = &objects->types.types[type_index];
	const int models[3] = { type->model, type->damaged_model, type->destroyed_model };

	for (int m = 0; m < 3; m++)
	{
		if (models[m] >= 0 && models[m] < objects->model_count && distance < objects->model_distance[models[m]])
		{
			objects->model_distance[models[m]] = distance;
		}
	}
}

// The pass's table of models in view made ready (empty); NULL: none kept
// (the draws then go by model_used)
static uint8_t *begin_models_in_view(objects_t *objects, pass_t pass)
{
	objects->model_in_view_valid[pass] = false;
	if (pass == PASS_FAR_SHADOW || objects->model_count <= 0)
	{
		return NULL;
	}
	if (objects->model_in_view_capacity[pass] < objects->model_count)
	{
		uint8_t *grown = SDL_realloc(objects->model_in_view[pass], (size_t)objects->model_count);

		if (grown == NULL)
		{
			return NULL;
		}
		objects->model_in_view[pass] = grown;
		objects->model_in_view_capacity[pass] = objects->model_count;
	}
	SDL_memset(objects->model_in_view[pass], 0, (size_t)objects->model_count);
	return objects->model_in_view[pass];
}

// The culling's order on the GPU brought up to date (see objects_t.order_buffer):
// whole after a sort, its tail when those added since or the strays changed
static bool update_order(objects_t *objects)
{
	uint32_t entries = (uint32_t)objects->instance_count + (uint32_t)objects->stray_count;
	uint32_t first = 0;
	bool whole = !objects->order_valid || objects->order_sort_serial != objects->sort_serial
		|| objects->order_sorted_count != objects->sorted_count;

	if (!whole && objects->order_instance_count == objects->instance_count && objects->order_stray_count == objects->stray_count)
	{
		return objects->order_buffer != NULL;
	}
	if (objects->order_staging == NULL || objects->order_staging_capacity < SDL_max(entries, 1u))
	{
		uint32_t capacity = SDL_max(entries + entries / 2, 4096u);
		uint32_t *grown = SDL_realloc(objects->order_staging, sizeof(uint32_t) * capacity);

		if (grown == NULL)
		{
			objects->order_valid = false;
			return false;
		}
		objects->order_staging = grown;
		objects->order_staging_capacity = capacity;
	}
	if (objects->order_buffer == NULL || objects->order_capacity_bytes < sizeof(uint32_t) * SDL_max(entries, 1u))
	{
		objects->order_buffer = grow_buffer(objects->order_buffer, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, &objects->order_capacity_bytes,
			(uint32_t)sizeof(uint32_t) * SDL_max(entries, 1u));
		if (objects->order_buffer == NULL)
		{
			objects->order_valid = false;
			return false;
		}
		// (a new buffer: all of it goes up)
		whole = true;
	}
	if (!whole)
	{
		first = (uint32_t)objects->sorted_count;
	}
	// The instances' slots (the strays' none where the sort left them),
	// then the strays'
	for (uint32_t k = first; k < (uint32_t)objects->instance_count; k++)
	{
		int slot = objects->instances[k].gpu_slot;
		bool stray = (int)k < objects->sorted_count && objects->stray_marks != NULL && objects->stray_marks[k];

		objects->order_staging[k] = slot < 0 || stray ? ORDER_NONE : (uint32_t)slot;
	}
	for (int n = 0; n < objects->stray_count; n++)
	{
		int k = objects->strays[n];
		int slot = k < objects->instance_count ? objects->instances[k].gpu_slot : -1;

		objects->order_staging[objects->instance_count + n] = slot < 0 ? ORDER_NONE : (uint32_t)slot;
	}
	// (a stray come since the whole order went up is still there where the
	// sort left it: its slot's cell word has FLAG_STRAY, and the GPU skips
	// it there; only the tail goes up again)
	if (entries > first)
	{
		gpu_upload_buffer(objects->order_buffer, first * (uint32_t)sizeof(uint32_t), &objects->order_staging[first],
			sizeof(uint32_t) * (size_t)(entries - first));
	}
	objects->order_valid = true;
	objects->order_sort_serial = objects->sort_serial;
	objects->order_sorted_count = objects->sorted_count;
	objects->order_instance_count = objects->instance_count;
	objects->order_stray_count = objects->stray_count;
	return true;
}

// A range of the order for the pass to look at (joined to the one before
// when it goes on from it)
static void add_order_range(objects_t *objects, uint32_t order_first, uint32_t order_last, uint32_t *range_count, uint32_t *work_total)
{
	uint32_t count = *range_count;

	if (order_last <= order_first)
	{
		return;
	}
	if (count > 0)
	{
		uint32_t previous_first = objects->range_staging[2u * (count - 1u)];
		uint32_t previous_work = objects->range_staging[2u * (count - 1u) + 1u];

		if (previous_first + (*work_total - previous_work) == order_first)
		{
			*work_total += order_last - order_first;
			return;
		}
	}
	if (objects->range_staging == NULL || objects->range_staging_capacity <= count)
	{
		uint32_t capacity = SDL_max(objects->range_staging_capacity * 2u, 1024u);
		uint32_t *grown = SDL_realloc(objects->range_staging, sizeof(uint32_t) * 2u * capacity);

		if (grown == NULL)
		{
			return;
		}
		objects->range_staging = grown;
		objects->range_staging_capacity = capacity;
	}
	objects->range_staging[2u * count] = order_first;
	objects->range_staging[2u * count + 1u] = *work_total;
	*work_total += order_last - order_first;
	*range_count = count + 1u;
}

// Whether no water is anywhere near grid cell (i, j)'s objects (they reach
// over its edge by their radius, the water's surface is taken from the four
// cells round a point: a cell more): all the water's tiles there dry
static bool cell_dry(const objects_t *objects, int i, int j)
{
	const water_t *water = objects->dry_water;
	float tile_meters;
	float reach = 12.0f;
	int32_t first_x;
	int32_t first_y;
	int32_t last_x;
	int32_t last_y;

	if (water == NULL || water->tile_state == NULL || water->tile_total_depth == NULL || water->tiles_per_side <= 0)
	{
		return false;
	}
	tile_meters = (float)WATER_TILE_SIZE * water->cell_size_meters;
	reach += 2.0f * water->cell_size_meters;
	first_x = clamp_int(floor_to_int(((float)i * OBJECTS_GRID_CELL_METERS - reach) / tile_meters), 0, water->tiles_per_side - 1);
	first_y = clamp_int(floor_to_int(((float)j * OBJECTS_GRID_CELL_METERS - reach) / tile_meters), 0, water->tiles_per_side - 1);
	last_x = clamp_int(floor_to_int(((float)(i + 1) * OBJECTS_GRID_CELL_METERS + reach) / tile_meters), 0, water->tiles_per_side - 1);
	last_y = clamp_int(floor_to_int(((float)(j + 1) * OBJECTS_GRID_CELL_METERS + reach) / tile_meters), 0, water->tiles_per_side - 1);
	for (int32_t y = first_y; y <= last_y; y++)
	{
		for (int32_t x = first_x; x <= last_x; x++)
		{
			int32_t tile = y * water->tiles_per_side + x;

			if (water->tile_state[tile] != WATER_TILE_DRY || water->tile_total_depth[tile] > 0)
			{
				return false;
			}
		}
	}
	return true;
}

// The cells' dry bits (objects.h, cell_dry_bits) asked of the water again
// for some rows of the camera's reach, rows first_j to last_j of the grid,
// columns first_i to last_i: so many a frame that all of them are asked
// within DRY_REFRESH_FRAMES frames. Once a frame, by the camera's pass
#define DRY_REFRESH_FRAMES 8
static void refresh_dry_cells(objects_t *objects, int first_i, int first_j, int last_i, int last_j)
{
	int cell_count = objects->grid_size * objects->grid_size;
	int rows = last_j - first_j + 1;
	int rows_now = (rows + DRY_REFRESH_FRAMES - 1) / DRY_REFRESH_FRAMES;

	if (objects->cell_dry_bits == NULL || objects->cell_dry_cells != cell_count)
	{
		uint32_t *grown = SDL_realloc(objects->cell_dry_bits, sizeof(uint32_t) * (size_t)((cell_count + 31) / 32 + 1));

		if (grown == NULL)
		{
			return;
		}
		// (none dry until asked: an object in one is drawn with the water's
		// part of its shader, which is only slower)
		SDL_memset(grown, 0, sizeof(uint32_t) * (size_t)((cell_count + 31) / 32 + 1));
		objects->cell_dry_bits = grown;
		objects->cell_dry_cells = cell_count;
		objects->cell_dry_row = first_j;
	}
	if (rows <= 0)
	{
		return;
	}
	for (int n = 0; n < rows_now; n++)
	{
		int j;

		if (objects->cell_dry_row < first_j || objects->cell_dry_row > last_j)
		{
			objects->cell_dry_row = first_j;
		}
		j = objects->cell_dry_row++;
		for (int i = first_i; i <= last_i; i++)
		{
			int cell = j * objects->grid_size + i;

			if (cell_dry(objects, i, j))
			{
				objects->cell_dry_bits[cell >> 5] |= 1u << (cell & 31);
			}
			else
			{
				objects->cell_dry_bits[cell >> 5] &= ~(1u << (cell & 31));
			}
		}
	}
}

// The pass's visible cells (a bit each, for the GPU) and the ranges of the
// order it looks at (work_out: their total, range_count_out: how many);
// returns how many objects it may draw at most.
// marks_only (the cells are chosen on the card, objects.h): the models in
// view and how near each is alone, nothing made for the card
// A visible cell's range of the order, by how far it is (find_cells, the
// camera's pass)
typedef struct objects_near_cell_s
{
	float distance;
	uint32_t first;
	uint32_t last;
} objects_near_cell_t;

static int compare_near_cells(const void *a, const void *b)
{
	float distance_a = ((const objects_near_cell_t *)a)->distance;
	float distance_b = ((const objects_near_cell_t *)b)->distance;

	return distance_a < distance_b ? -1 : (distance_a > distance_b ? 1 : 0);
}

#define NEAR_STEP_METERS 16.0f         // the camera's cells are put in order by distance this coarsely
#define NEAR_STEPS 512                 // (8 km: further ones together, last)

static int near_step(float distance)
{
	return SDL_clamp((int)(distance / NEAR_STEP_METERS), 0, NEAR_STEPS - 1);
}

// Whether the water has none anywhere (no tile of it wet or holding any)
static bool water_all_dry(const water_t *water)
{
	int32_t tile_count;

	if (water == NULL || water->tile_state == NULL || water->tile_total_depth == NULL || water->tiles_per_side <= 0)
	{
		return false;
	}
	tile_count = water->tiles_per_side * water->tiles_per_side;
	for (int32_t tile = 0; tile < tile_count; tile++)
	{
		if (water->tile_state[tile] != WATER_TILE_DRY || water->tile_total_depth[tile] > 0)
		{
			return false;
		}
	}
	return true;
}

// True if a box lies wholly past the camera's view distance, across the
// ground (the camera's pass only)
static bool beyond_view(const objects_t *objects, pass_t pass, vec3_t box_minimum, vec3_t box_maximum)
{
	float outside_x;
	float outside_z;

	if (pass_kind(pass) != PASS_CAMERA || objects->view_distance_meters <= 0.0f)
	{
		return false;
	}
	outside_x = SDL_max(SDL_max(box_minimum.x - objects->view_center_x, objects->view_center_x - box_maximum.x), 0.0f);
	outside_z = SDL_max(SDL_max(box_minimum.z - objects->view_center_z, objects->view_center_z - box_maximum.z), 0.0f);
	return outside_x * outside_x + outside_z * outside_z > objects->view_distance_meters * objects->view_distance_meters;
}

static uint32_t find_cells(objects_t *objects, pass_t pass, const frustum_t *frustum, vec3_t eye, uint32_t *work_out, uint32_t *range_count_out,
	bool marks_only)
{
	uint32_t work_total = 0;
	uint32_t range_count = 0;
	uint8_t *in_view = begin_models_in_view(objects, pass);
	int cell_count = objects->grid_size * objects->grid_size;
	uint32_t words = (uint32_t)(cell_count + 31) / 32;
	uint32_t bound = 0;

	if (objects->cell_visible_staging == NULL || objects->cell_visible_words < words)
	{
		// (the visible bits, then the dry ones)
		uint32_t *grown = SDL_realloc(objects->cell_visible_staging, sizeof(uint32_t) * 2u * words);

		if (grown == NULL)
		{
			return 0;
		}
		objects->cell_visible_staging = grown;
		objects->cell_visible_words = words;
		for (int p = 0; p < OBJECTS_PASSES; p++)
		{
			if (objects->cell_visible_buffers[p] != NULL)
			{
				gpu_release_buffer(objects->cell_visible_buffers[p]);
			}
			objects->cell_visible_buffers[p] = NULL;
			objects->cell_visible_capacity_bytes[p] = 0;
		}
	}
	// (the camera's: each model's nearest visible cell, for the draws' order;
	// the mirror's pass, after it in the frame, leaves those as they are)
	bool distances_kept = pass == PASS_MIRROR && objects->model_distance_valid;

	objects->model_distance_valid = false;
	if (pass == PASS_CAMERA && in_view != NULL && objects->model_count > 0)
	{
		if (objects->model_distance_capacity < objects->model_count)
		{
			float *grown = SDL_realloc(objects->model_distance, sizeof(float) * (size_t)objects->model_count);

			if (grown != NULL)
			{
				objects->model_distance = grown;
				objects->model_distance_capacity = objects->model_count;
			}
		}
		if (objects->model_distance_capacity >= objects->model_count)
		{
			for (int m = 0; m < objects->model_count; m++)
			{
				objects->model_distance[m] = FLT_MAX;
			}
			objects->model_distance_valid = true;
			objects->model_distance_measured = true;
		}
	}
	// (a map with no water anywhere: every cell is dry, none asked)
	bool all_dry = !marks_only && pass_kind(pass) == PASS_CAMERA && water_all_dry(objects->dry_water);
	// (a type's models are marked for the nearest cell it is seen in: once
	// it has been marked this near, the cells further off have nothing to
	// add. The passes that keep no distance mark it once)
	bool types_marked = false;

	if (in_view != NULL)
	{
		if (objects->type_marked_capacity < objects->types.type_count)
		{
			float *grown = SDL_realloc(objects->type_marked_distance, sizeof(float) * (size_t)objects->types.type_count);

			if (grown != NULL)
			{
				objects->type_marked_distance = grown;
				objects->type_marked_capacity = objects->types.type_count;
			}
		}
		if (objects->type_marked_capacity >= objects->types.type_count)
		{
			for (int t = 0; t < objects->types.type_count; t++)
			{
				objects->type_marked_distance[t] = FLT_MAX;
			}
			types_marked = true;
		}
	}
	objects->cell_words_used = words;
	SDL_memset(objects->cell_visible_staging, 0, sizeof(uint32_t) * 2u * words);
	// (the camera's cells' ranges nearest first: each model's instances come
	// out of the cull roughly front to back, the early depth test spares
	// what is behind; the shadows' as they come)
	bool sorting_cells = !marks_only && pass_kind(pass) == PASS_CAMERA;
	int near_count = 0;
	// (only the cells within the farthest any type is drawn, where the
	// pass has a distance: the rest of a big map not walked at all)
	int first_i = 0;
	int first_j = 0;
	int last_i = objects->grid_size - 1;
	int last_j = objects->grid_size - 1;

	if (pass != PASS_FAR_SHADOW)
	{
		float farthest = objects->farthest_draw_distance;

		// (kept from when the draw tables were made, which every change
		// of the types has made again; asked of each type only if not: a
		// type is over a kilobyte, thousands of them walked at every pass)
		if (objects->farthest_draw_type_count != objects->types.type_count)
		{
			farthest = 0.0f;
			for (int t = 0; t < objects->types.type_count; t++)
			{
				farthest = SDL_max(farthest, objects->types.types[t].draw_distance_meters);
			}
		}
		farthest = farthest * objects->draw_distance_scale + 12.0f;
		first_i = clamp_int(floor_to_int((eye.x - farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		first_j = clamp_int(floor_to_int((eye.z - farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		last_i = clamp_int(floor_to_int((eye.x + farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		last_j = clamp_int(floor_to_int((eye.z + farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
	}
	// By blocks of cells first: one with nothing in it, too far for
	// anything of its to be drawn, or out of view is thrown out whole (on
	// a big map walking every cell, for every pass, was most of this)
	// The dry cells (the camera's kind of pass): every cell's bit as it is
	// kept, some rows of the camera's reach asked of the water again first
	// (once a frame); or all of them dry, on a map with no water
	if (!marks_only && pass_kind(pass) == PASS_CAMERA)
	{
		if (all_dry)
		{
			SDL_memset(&objects->cell_visible_staging[words], 0xFF, sizeof(uint32_t) * words);
		}
		else
		{
			if (pass == PASS_CAMERA)
			{
				refresh_dry_cells(objects, first_i, first_j, last_i, last_j);
			}
			if (objects->cell_dry_bits != NULL && objects->cell_dry_cells == cell_count)
			{
				SDL_memcpy(&objects->cell_visible_staging[words], objects->cell_dry_bits, sizeof(uint32_t) * words);
			}
		}
	}
	bool by_blocks = update_block_bounds(objects);
	int blocks_per_side = (objects->grid_size + OBJECTS_GRID_BLOCK_CELLS - 1) / OBJECTS_GRID_BLOCK_CELLS;

	for (int block_j = first_j / OBJECTS_GRID_BLOCK_CELLS; block_j <= last_j / OBJECTS_GRID_BLOCK_CELLS; block_j++)
	{
	for (int block_i = first_i / OBJECTS_GRID_BLOCK_CELLS; block_i <= last_i / OBJECTS_GRID_BLOCK_CELLS; block_i++)
	{
	// (a block wholly in view: its cells are, with no test of their own)
	bool block_in_view = frustum == NULL;

	if (by_blocks)
	{
		int block = block_j * blocks_per_side + block_i;
		float block_distance = objects->block_draw_distance[block];
		vec3_t block_minimum = vec3_make((float)(block_i * OBJECTS_GRID_BLOCK_CELLS) * OBJECTS_GRID_CELL_METERS - 12.0f,
			objects->block_minimum_y[block], (float)(block_j * OBJECTS_GRID_BLOCK_CELLS) * OBJECTS_GRID_CELL_METERS - 12.0f);
		vec3_t block_maximum = vec3_make((float)((block_i + 1) * OBJECTS_GRID_BLOCK_CELLS) * OBJECTS_GRID_CELL_METERS + 12.0f,
			objects->block_maximum_y[block], (float)((block_j + 1) * OBJECTS_GRID_BLOCK_CELLS) * OBJECTS_GRID_CELL_METERS + 12.0f);

		if (block_distance <= 0.0f || beyond_view(objects, pass, block_minimum, block_maximum)
			|| (pass != PASS_FAR_SHADOW && distance_to_box_squared(eye, block_minimum, block_maximum) > block_distance * objects->draw_distance_scale * block_distance * objects->draw_distance_scale)
			|| (frustum != NULL && !frustum_contains_box(frustum, block_minimum, block_maximum)))
		{
			continue;
		}
		block_in_view = frustum == NULL || frustum_box_inside(frustum, block_minimum, block_maximum);
	}
	for (int j = SDL_max(first_j, block_j * OBJECTS_GRID_BLOCK_CELLS); j <= SDL_min(last_j, (block_j + 1) * OBJECTS_GRID_BLOCK_CELLS - 1); j++)
	{
		for (int i = SDL_max(first_i, block_i * OBJECTS_GRID_BLOCK_CELLS); i <= SDL_min(last_i, (block_i + 1) * OBJECTS_GRID_BLOCK_CELLS - 1); i++)
		{
			int cell = j * objects->grid_size + i;
			int first = objects->grid_first[cell];
			int last = objects->grid_first[cell + 1];
			vec3_t cell_minimum;
			vec3_t cell_maximum;
			float cell_distance = 0.0f;

			if (first == last)
			{
				continue;
			}
			// Objects reach over the cell's edge by their radius
			cell_minimum = vec3_make((float)i * OBJECTS_GRID_CELL_METERS - 12.0f, objects->grid_minimum_y[cell],
				(float)j * OBJECTS_GRID_CELL_METERS - 12.0f);
			cell_maximum = vec3_make((float)(i + 1) * OBJECTS_GRID_CELL_METERS + 12.0f, objects->grid_maximum_y[cell],
				(float)(j + 1) * OBJECTS_GRID_CELL_METERS + 12.0f);
			// (too far first: on a big map that is most cells, and cheaper
			// to tell than the six planes)
			if (beyond_view(objects, pass, cell_minimum, cell_maximum))
			{
				continue;
			}
			if (pass != PASS_FAR_SHADOW)
			{
				// (by the squares: the root only for a cell kept, most on a
				// big map being left here)
				float farthest_drawn = objects->grid_draw_distance[cell] * objects->draw_distance_scale;
				float cell_distance_squared = distance_to_box_squared(eye, cell_minimum, cell_maximum);

				if (cell_distance_squared > farthest_drawn * farthest_drawn)
				{
					continue;
				}
				cell_distance = SDL_sqrtf(cell_distance_squared);
			}
			if (!block_in_view && !frustum_contains_box(frustum, cell_minimum, cell_maximum))
			{
				continue;
			}
			if (pass != PASS_FAR_SHADOW)
			{
				int low = first;
				int high = last;

				// The first object drawn less far than the cell is: by the
				// cell's runs of one type where they are made (a few
				// numbers side by side; the objects themselves are big and
				// far apart in memory, each one looked at a miss)
				if (objects->run_cells == cell_count)
				{
					low = last;
					for (int r = objects->run_first[cell]; r < objects->run_first[cell + 1]; r++)
					{
						if (objects->run_distance[r] * objects->draw_distance_scale < cell_distance)
						{
							low = objects->run_start[r];
							break;
						}
					}
					high = low;
				}
				while (low < high)
				{
					int middle = (low + high) / 2;

					if (objects->types.types[objects->instances[middle].type].draw_distance_meters * objects->draw_distance_scale >= cell_distance)
					{
						low = middle + 1;
					}
					else
					{
						high = middle;
					}
				}
				last = low;
			}
			bound += (uint32_t)(last - first);
			objects->cell_visible_staging[cell >> 5] |= 1u << (cell & 31);
			// (the cells hold what was sorted: those added since are in the
			// tail; the camera's kept to go up nearest first, below)
			if (sorting_cells)
			{
				if (near_count >= objects->near_cell_capacity)
				{
					int capacity = SDL_max(objects->near_cell_capacity * 2, 1024);
					objects_near_cell_t *grown = SDL_realloc(objects->near_cells, sizeof(objects_near_cell_t) * (size_t)capacity);

					if (grown != NULL)
					{
						objects->near_cells = grown;
						objects->near_cell_capacity = capacity;
					}
				}
				if (near_count < objects->near_cell_capacity)
				{
					objects->near_cells[near_count].distance = cell_distance;
					objects->near_cells[near_count].first = (uint32_t)first;
					objects->near_cells[near_count].last = (uint32_t)SDL_min(last, objects->sorted_count);
					near_count++;
				}
				else
				{
					add_order_range(objects, (uint32_t)first, (uint32_t)SDL_min(last, objects->sorted_count), &range_count, &work_total);
				}
			}
			else if (!marks_only)
			{
				add_order_range(objects, (uint32_t)first, (uint32_t)SDL_min(last, objects->sorted_count), &range_count, &work_total);
			}
			// (the cell's objects the GPU may draw: what is past its draw
			// distance is not among them)
			// By its runs of one type (a type turned into another since
			// the sort is a stray: marked below), not object by object
			if (in_view != NULL && objects->run_cells == cell_count)
			{
				for (int r = objects->run_first[cell]; r < objects->run_first[cell + 1] && objects->run_start[r] < last; r++)
				{
					int run_type = objects->run_type[r];

					if (types_marked)
					{
						if (objects->type_marked_distance[run_type] <= cell_distance)
						{
							continue;
						}
						objects->type_marked_distance[run_type] = cell_distance;
					}
					mark_type_models(objects, in_view, run_type);
					if (objects->model_distance_valid)
					{
						mark_type_distance(objects, run_type, cell_distance);
					}
				}
			}
			else if (in_view != NULL)
			{
				for (int k = first; k < last; k++)
				{
					mark_type_models(objects, in_view, objects->instances[k].type);
					if (objects->model_distance_valid)
					{
						mark_type_distance(objects, objects->instances[k].type, cell_distance);
					}
				}
			}
		}
	}
	}
	}
	if (near_count > 0)
	{
		// Nearest first, by counting them per NEAR_STEP_METERS of distance
		// (roughly front to back is all that is asked: no sort of a few
		// thousand cells every frame)
		bool counted = false;

		if (objects->near_cell_order_capacity < near_count || objects->near_cell_counts == NULL)
		{
			uint32_t *counts = objects->near_cell_counts != NULL ? objects->near_cell_counts
				: SDL_malloc(sizeof(uint32_t) * (NEAR_STEPS + 1));
			uint32_t *order = SDL_realloc(objects->near_cell_order, sizeof(uint32_t) * (size_t)near_count);

			objects->near_cell_counts = counts;
			if (order != NULL)
			{
				objects->near_cell_order = order;
				objects->near_cell_order_capacity = near_count;
			}
		}
		if (objects->near_cell_counts != NULL && objects->near_cell_order_capacity >= near_count)
		{
			uint32_t *counts = objects->near_cell_counts;

			SDL_memset(counts, 0, sizeof(uint32_t) * (NEAR_STEPS + 1));
			for (int n = 0; n < near_count; n++)
			{
				counts[near_step(objects->near_cells[n].distance) + 1]++;
			}
			for (int step = 0; step < NEAR_STEPS; step++)
			{
				counts[step + 1] += counts[step];
			}
			for (int n = 0; n < near_count; n++)
			{
				objects->near_cell_order[counts[near_step(objects->near_cells[n].distance)]++] = (uint32_t)n;
			}
			for (int n = 0; n < near_count; n++)
			{
				const objects_near_cell_t *near = &objects->near_cells[objects->near_cell_order[n]];

				add_order_range(objects, near->first, near->last, &range_count, &work_total);
			}
			counted = true;
		}
		if (!counted)
		{
			SDL_qsort(objects->near_cells, (size_t)near_count, sizeof(objects_near_cell_t), compare_near_cells);
			for (int n = 0; n < near_count; n++)
			{
				add_order_range(objects, objects->near_cells[n].first, objects->near_cells[n].last, &range_count, &work_total);
			}
		}
	}
	bound += (uint32_t)(objects->grid_first[cell_count + 1] - objects->grid_first[cell_count]);
	// (and the strays and those added since the sort: wherever they are)
	bound += (uint32_t)objects->stray_count + (uint32_t)SDL_max(objects->instance_count - objects->sorted_count, 0);
	// The free objects (culled one by one on the GPU) all counted in view
	if (in_view != NULL)
	{
		// (those after the cells from what is kept of them)
		if (refresh_loose(objects))
		{
			for (int m = 0; m < objects->model_count; m++)
			{
				in_view[m] |= objects->loose_models[m];
			}
		}
		else
		{
			for (int k = objects->grid_first[cell_count]; k < objects->grid_first[cell_count + 1]; k++)
			{
				mark_type_models(objects, in_view, objects->instances[k].type);
			}
		}
		for (int n = 0; n < objects->stray_count; n++)
		{
			if (objects->strays[n] < objects->instance_count)
			{
				mark_type_models(objects, in_view, objects->instances[objects->strays[n]].type);
			}
		}
		for (int k = objects->sorted_count; k < objects->instance_count; k++)
		{
			mark_type_models(objects, in_view, objects->instances[k].type);
		}
		objects->model_in_view_valid[pass] = true;
	}
	if (pass == PASS_FAR_SHADOW)
	{
		// Everything is in view there, but only what casts far shadows is
		// drawn (not the grass): count those (this pass is rare)
		bound = 0;
		for (int k = 0; k < objects->instance_count; k++)
		{
			bound += objects->types.types[objects->instances[k].type].shadow == OBJECT_SHADOW_ALL ? 1u : 0u;
		}
	}
	if (marks_only)
	{
		*work_out = 0;
		*range_count_out = 0;
		return bound;
	}
	// The loose ones (after the cells), then the order's tail: those added
	// since the sort and the strays
	add_order_range(objects, (uint32_t)objects->grid_first[cell_count],
		(uint32_t)SDL_min(objects->grid_first[cell_count + 1], objects->sorted_count), &range_count, &work_total);
	add_order_range(objects, (uint32_t)objects->sorted_count, (uint32_t)objects->instance_count + (uint32_t)objects->stray_count,
		&range_count, &work_total);
	// The visible bits and, after them, the ranges, in one buffer (grown
	// first: what goes up goes into the buffer as it is then)
	{
		uint32_t needed = (uint32_t)sizeof(uint32_t) * (2u * words + 2u * SDL_max(range_count, 1u));

		objects->cell_visible_buffers[pass] = grow_buffer(objects->cell_visible_buffers[pass], SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ,
			&objects->cell_visible_capacity_bytes[pass], needed);
		if (objects->cell_visible_buffers[pass] == NULL)
		{
			range_count = 0;
			work_total = 0;
		}
		else
		{
			gpu_upload_buffer(objects->cell_visible_buffers[pass], 0, objects->cell_visible_staging, sizeof(uint32_t) * 2u * words);
			if (range_count > 0)
			{
				gpu_upload_buffer(objects->cell_visible_buffers[pass], 2u * words * (uint32_t)sizeof(uint32_t), objects->range_staging,
					sizeof(uint32_t) * 2u * range_count);
			}
		}
	}
	if (distances_kept)
	{
		objects->model_distance_valid = true;
	}
	*work_out = work_total;
	*range_count_out = range_count;
	return bound;
}

// The pass's reach in cells, as find_cells has it: every cell within the
// farthest any type is drawn of the eye, or the whole grid for the far
// shadow map (its first column and row, its columns, its rows)
static void pass_cell_box(objects_t *objects, pass_t pass, vec3_t eye, int box[4])
{
	int first_i = 0;
	int first_j = 0;
	int last_i = objects->grid_size - 1;
	int last_j = objects->grid_size - 1;

	if (pass != PASS_FAR_SHADOW)
	{
		float farthest = objects->farthest_draw_distance;

		if (objects->farthest_draw_type_count != objects->types.type_count)
		{
			farthest = 0.0f;
			for (int t = 0; t < objects->types.type_count; t++)
			{
				farthest = SDL_max(farthest, objects->types.types[t].draw_distance_meters);
			}
		}
		farthest = farthest * objects->draw_distance_scale + 12.0f;
		first_i = clamp_int(floor_to_int((eye.x - farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		first_j = clamp_int(floor_to_int((eye.z - farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		last_i = clamp_int(floor_to_int((eye.x + farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		last_j = clamp_int(floor_to_int((eye.z + farthest) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
	}
	box[0] = first_i;
	box[1] = first_j;
	box[2] = last_i - first_i + 1;
	box[3] = last_j - first_j + 1;
}

// The cells' table on the card (objects.h, cell_table_buffer) as the grid
// is now: sent again whole when the grid changed since, the dry bits at
// its start with the camera's pass (once a frame). False: no room for it
static bool upload_cell_table(objects_t *objects, pass_t pass)
{
	int cell_count = objects->grid_size * objects->grid_size;
	uint32_t words = (uint32_t)(cell_count + 31) / 32;
	bool runs = objects->run_cells == cell_count && objects->run_first != NULL;
	uint32_t run_count = runs ? (uint32_t)objects->run_first[cell_count] : 0u;
	uint32_t total = words + CELL_TABLE_WORDS * ((uint32_t)cell_count + 1u) + 2u * run_count;
	gpu_buffer_t *before = objects->cell_table_buffer;
	bool whole;

	if (cell_count <= 0 || objects->grid_first == NULL)
	{
		return false;
	}
	if (objects->cell_table_staging == NULL || objects->cell_table_words < total)
	{
		uint32_t *grown = SDL_realloc(objects->cell_table_staging, sizeof(uint32_t) * (size_t)total);

		if (grown == NULL)
		{
			return false;
		}
		objects->cell_table_staging = grown;
		objects->cell_table_words = total;
	}
	objects->cell_table_buffer = grow_buffer(objects->cell_table_buffer, SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ,
		&objects->cell_table_capacity_bytes, total * (uint32_t)sizeof(uint32_t));
	if (objects->cell_table_buffer == NULL)
	{
		return false;
	}
	whole = objects->cell_table_buffer != before || objects->cell_table_stamp != objects->grid_stamp;
	if (whole)
	{
		uint32_t *cells = &objects->cell_table_staging[words];
		uint32_t *run_words = &cells[CELL_TABLE_WORDS * ((size_t)cell_count + 1)];

		for (int c = 0; c <= cell_count; c++)
		{
			uint32_t *cell = &cells[CELL_TABLE_WORDS * (size_t)c];
			float heights[3] = { 0.0f, 0.0f, 0.0f };

			if (c < cell_count)
			{
				heights[0] = objects->grid_minimum_y[c];
				heights[1] = objects->grid_maximum_y[c];
				heights[2] = objects->grid_draw_distance[c];
			}
			cell[0] = (uint32_t)objects->grid_first[c];
			cell[1] = (uint32_t)objects->grid_first[c + 1];
			SDL_memcpy(&cell[2], heights, sizeof(heights));
			cell[5] = runs ? (uint32_t)objects->run_first[c] : 0u;
		}
		for (uint32_t r = 0; r < run_count; r++)
		{
			SDL_memcpy(&run_words[2 * r], &objects->run_distance[r], sizeof(float));
			run_words[2 * r + 1] = (uint32_t)objects->run_start[r];
		}
		gpu_upload_buffer(objects->cell_table_buffer, words * (uint32_t)sizeof(uint32_t), cells, sizeof(uint32_t) * (size_t)(total - words));
		objects->cell_table_stamp = objects->grid_stamp;
	}
	if (pass == PASS_CAMERA || whole)
	{
		// (the dry bits: all dry on a map with no water, else the bitmap
		// kept, cull_pass having asked the water for some rows of it again;
		// none dry while there is none)
		if (objects->water_all_dry_now)
		{
			SDL_memset(objects->cell_table_staging, 0xFF, sizeof(uint32_t) * words);
		}
		else if (objects->cell_dry_bits != NULL && objects->cell_dry_cells == cell_count)
		{
			SDL_memcpy(objects->cell_table_staging, objects->cell_dry_bits, sizeof(uint32_t) * words);
		}
		else
		{
			SDL_memset(objects->cell_table_staging, 0, sizeof(uint32_t) * words);
		}
		gpu_upload_buffer(objects->cell_table_buffer, 0, objects->cell_table_staging, sizeof(uint32_t) * words);
	}
	return true;
}

// What the card told of the pass some frames ago (objects.h): how many
// units of objects it went through, how many instances it wanted (none of
// either until enough frames of them were recorded: the memory read holds
// nothing before)
#define CARD_TRUSTED_FRAMES 8
#define CARD_FIRST_INSTANCES 65536u    // a pass's instance buffer until the card has told
#define CELLS_WALK_FRAMES 8            // the camera's models in view: walked so often
static void read_card_counts(objects_t *objects, pass_t pass, uint32_t entries)
{
	const uint32_t *mapped;

	if (objects->card_readbacks[pass] == NULL)
	{
		objects->card_readbacks[pass] = gpu_readback_create((uint32_t)sizeof(uint32_t) * CELL_WORK_HEADER);
		objects->card_frames[pass] = 0;
		objects->card_units[pass] = 0;
		objects->card_wanted[pass] = 0;
	}
	if (objects->card_readbacks[pass] == NULL || objects->card_frames[pass] < CARD_TRUSTED_FRAMES)
	{
		return;
	}
	mapped = gpu_readback_map(objects->card_readbacks[pass]);
	if (mapped == NULL)
	{
		return;
	}
	// (no more of either than there are objects: whatever was read)
	objects->card_units[pass] = SDL_min(mapped[1], entries);
	objects->card_wanted[pass] = SDL_min(mapped[2], entries);
	gpu_readback_unmap(objects->card_readbacks[pass]);
}

// How many of the map's objects cast far shadows (the far shadow map's
// pass draws no more; it is rare)
static uint32_t far_shadow_casters(const objects_t *objects)
{
	uint32_t casters = 0;

	for (int k = 0; k < objects->instance_count; k++)
	{
		casters += objects->types.types[objects->instances[k].type].shadow == OBJECT_SHADOW_ALL ? 1u : 0u;
	}
	return casters;
}

// Fills the pass's instance buffer and draw arguments on the GPU
static void cull_pass(objects_t *objects, pass_t pass, const frustum_t *frustum, vec3_t eye)
{
	// (the CPU's walk of the cells where the card would choose them, asked
	// for in the environment: to measure the one against the other)
	static int walk_asked = -1;

	if (walk_asked < 0)
	{
		walk_asked = SDL_getenv("POTOP_CPU_CELLS") != NULL ? 1 : 0;
		if (walk_asked)
		{
			SDL_Log("Objects: the cells in view chosen by the CPU's walk (POTOP_CPU_CELLS)");
		}
	}
	cull_uniforms_t uniforms;
	uint32_t bound;
	uint32_t work_count = 0;
	uint32_t range_count = 0;
	uint32_t work_groups;

	objects->prepared_pass = -1;
	if (objects->cull_pipeline == NULL || gpu.device == NULL || objects->occlusion == NULL || hiz_buffer(objects->occlusion) == NULL)
	{
		return;
	}
	if (!objects->gpu_tables_ready)
	{
		uint64_t start = SDL_GetPerformanceCounter();
		bool made = upload_tables(objects);

		double milliseconds = 1000.0 * (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency();

		// (made again while the game runs: a procedural model came)
		if (milliseconds >= 2.0)
		{
			SDL_Log("Objects: the draw tables made in %.1f ms", milliseconds);
		}
		if (!made)
		{
			return;
		}
	}
	// (the draws' table made again within the frame, or the buildings'
	// sampler made for another bias: the records before any draw of it)
	refresh_draw_records(objects);
	objects_sort(objects);
	if (!flush_slots(objects) || objects->slot_count == 0 || objects->record_buffer == NULL)
	{
		return;
	}
	if (!update_order(objects))
	{
		return;
	}
	// The cells chosen on the card (objects.h, pass_on_card) where the
	// draws go by the texture table: the pass's reach in cells, the cells'
	// table as it is now (the camera's pass asks the water about some rows
	// of its dry bits again first), room for what the card finds
	uint32_t entries = (uint32_t)objects->instance_count + (uint32_t)objects->stray_count;
	bool on_card = walk_asked == 0 && gpu_table_available() && objects->classes_ready && objects->grid_size > 0;
	int box[4] = { 0, 0, 0, 0 };

	if (on_card)
	{
		pass_cell_box(objects, pass, eye, box);
		if (pass == PASS_CAMERA)
		{
			objects->water_all_dry_now = water_all_dry(objects->dry_water);
			if (!objects->water_all_dry_now)
			{
				refresh_dry_cells(objects, box[0], box[1], box[0] + box[2] - 1, box[1] + box[3] - 1);
			}
		}
		on_card = box[2] > 0 && box[3] > 0 && upload_cell_table(objects, pass);
	}
	objects->pass_on_card[pass] = on_card;
	// (a word a cell of the box, then room for the units: every object
	// there is in units of UNIT_OBJECTS, a cell's last one not full. The
	// buffer is bound either way: a few words of it where the CPU chose)
	uint32_t cells_in_box = on_card ? (uint32_t)(box[2] * box[3]) : 0u;
	uint32_t unit_room = on_card ? entries / UNIT_OBJECTS + cells_in_box + 16u : 0u;

	{
		uint32_t needed = (uint32_t)sizeof(uint32_t) * (CELL_WORK_HEADER + cells_in_box + 2u * unit_room);
		gpu_buffer_t *before = objects->cell_work_buffers[pass];

		objects->cell_work_buffers[pass] = grow_buffer(objects->cell_work_buffers[pass],
			SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, &objects->cell_work_capacity_bytes[pass], needed);
		if (objects->cell_work_buffers[pass] == NULL)
		{
			return;
		}
		// (another buffer: no units in it yet; after that the culling
		// itself sets the count back, objects_cull.comp's MODE_OFFSETS)
		if (objects->cell_work_buffers[pass] != before)
		{
			const uint32_t none[CELL_WORK_HEADER] = { 0 };

			gpu_upload_buffer(objects->cell_work_buffers[pass], 0, none, sizeof(none));
		}
	}
	if (on_card)
	{
		read_card_counts(objects, pass, entries);
		// (the camera's models in view and how near each is, for the
		// textures wanted and the moss shells: walked every few frames, not
		// for the card. No pass's draws are left out by such a late table)
		if (pass == PASS_CAMERA
			&& (!objects->camera_seen_valid || ++objects->camera_walk_frames >= CELLS_WALK_FRAMES
				|| objects->model_in_view_capacity[PASS_CAMERA] < objects->model_count))
		{
			objects->camera_walk_frames = 0;
			find_cells(objects, pass, frustum, eye, &work_count, &range_count, true);
			objects->camera_seen_valid = objects->model_in_view_valid[PASS_CAMERA];
		}
		objects->model_in_view_valid[pass] = false;
		// What the pass may draw at most: every far shadow's caster; or
		// what the card last wanted and a quarter more, a first guess
		// until it has told. The buffer only grows
		if (pass == PASS_FAR_SHADOW)
		{
			bound = far_shadow_casters(objects);
		}
		else
		{
			uint32_t wanted = objects->card_wanted[pass];

			bound = SDL_min(entries, SDL_max(CARD_FIRST_INSTANCES, wanted + wanted / 4u + 1024u));
			if (objects->instance_buffers[pass] != NULL && wanted > objects->instance_capacity_per_pass[pass])
			{
				SDL_Log("Objects: pass %d wanted %u instances, its buffer held %u: the rest not drawn for some frames, the buffer grown",
					(int)pass, wanted, objects->instance_capacity_per_pass[pass]);
			}
		}
	}
	else
	{
		if (pass == PASS_CAMERA)
		{
			objects->camera_seen_valid = false;
		}
		bound = find_cells(objects, pass, frustum, eye, &work_count, &range_count, false);
		if (objects->cell_visible_buffers[pass] == NULL)
		{
			return;
		}
	}
	{
		uint32_t bytes = 0;
		uint32_t needed = SDL_max(bound, 1024u);

		if (objects->instance_buffers[pass] == NULL || objects->instance_capacity_per_pass[pass] < needed)
		{
			bytes = objects->instance_capacity_per_pass[pass] * (uint32_t)sizeof(float) * INSTANCE_FLOATS;
			objects->instance_buffers[pass] = grow_buffer(objects->instance_buffers[pass],
				SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, &bytes, needed * (uint32_t)sizeof(float) * INSTANCE_FLOATS);
			objects->instance_capacity_per_pass[pass] = bytes / ((uint32_t)sizeof(float) * INSTANCE_FLOATS);
			if (objects->instance_buffers[pass] == NULL)
			{
				return;
			}
		}
		// Two per slot: the fade, the level of detail; then one per object
		// looked at: its slot (counting finds it, scattering reads it back)
		// (with the cells chosen on the card that part is not used: the
		// card's units tell)
		uint32_t decision_words = (uint32_t)objects->slot_count * 2u + (on_card ? 0u : work_count);

		if (objects->decision_buffers[pass] == NULL || objects->decision_capacity[pass] < decision_words)
		{
			bytes = objects->decision_capacity[pass] * (uint32_t)sizeof(float);
			objects->decision_buffers[pass] = grow_buffer(objects->decision_buffers[pass],
				SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, &bytes,
				decision_words * (uint32_t)sizeof(float));
			objects->decision_capacity[pass] = bytes / (uint32_t)sizeof(float);
			if (objects->decision_buffers[pass] == NULL)
			{
				return;
			}
		}
	}

	SDL_zero(uniforms);
	uniforms.least_height = pass == PASS_FAR_SHADOW ? SDL_max(objects->far_shadow_least_height, objects->far_shadow_small_meters) : 0.0f;
	uniforms.free_filter = pass_kind(pass) == PASS_NEAR_SHADOW ? objects->shadow_free_filter : OBJECTS_SHADOW_ALL;
	if (frustum != NULL)
	{
		for (int i = 0; i < 6; i++)
		{
			uniforms.planes[4 * i] = frustum->planes[i].a;
			uniforms.planes[4 * i + 1] = frustum->planes[i].b;
			uniforms.planes[4 * i + 2] = frustum->planes[i].c;
			uniforms.planes[4 * i + 3] = frustum->planes[i].d;
		}
		uniforms.has_frustum = 1;
	}
	uniforms.eye[0] = eye.x;
	uniforms.eye[1] = eye.y;
	uniforms.eye[2] = eye.z;
	uniforms.eye[3] = objects->draw_distance_scale;
	uniforms.pass_kind = (int32_t)pass_kind(pass);
	uniforms.slot_count = objects->slot_count;
	uniforms.work[0] = (int32_t)work_count;
	uniforms.work[1] = (int32_t)range_count;
	uniforms.work[2] = objects->instance_count;
	uniforms.work[3] = (int32_t)(2u * objects->cell_words_used);
	uniforms.water[0] = (int32_t)objects->cell_words_used;
	uniforms.water[1] = pass_kind(pass) == PASS_CAMERA && objects->dry_water != NULL && objects->dry_water->tile_state != NULL ? 1 : 0;
	uniforms.water[2] = pass == PASS_FAR_SHADOW && objects->far_shadow_no_plants ? 1 : 0;
	uniforms.model_count = objects->model_count;
	uniforms.draw_count = objects->draw_count;
	for (int c = 0; c < DRAW_CLASSES; c++)
	{
		uniforms.class_first[c] = objects->class_first[pass_kind(pass) == PASS_CAMERA ? 0 : 1][c];
	}
	uniforms.capacity = (int32_t)objects->instance_capacity_per_pass[pass];
	uniforms.highlight_slot = objects->highlight_valid && objects->highlight_generation == objects->generation
		&& objects->highlight_instance >= 0 && objects->highlight_instance < objects->instance_count && pass == PASS_CAMERA
		? objects->instances[objects->highlight_instance].gpu_slot : -1;
	// (no fade: a band too thin to stand in)
	// (the mirror's picture is smaller than the scene's: its objects as
	// many pixels smaller, their impostors and coarser levels nearer)
	float detail = pass == PASS_MIRROR ? SDL_clamp(objects->mirror_detail, 0.05f, 1.0f) : 1.0f;

	uniforms.impostor_factor = pass_kind(pass) == PASS_CAMERA && objects->impostors_enabled ? objects->impostor_factor * detail : 0.0f;
	uniforms.debug[1] = pass_kind(pass) == PASS_CAMERA && objects->impostors_enabled ? objects->plant_impostor_factor * detail : 0.0f;
	// (the far shadow map's plants as their impostors, from so far on:
	// objects_cull.comp, objects_render_shadow)
	if (pass == PASS_FAR_SHADOW)
	{
		objects->far_shadow_impostors_drawn = objects->far_shadow_impostor_meters >= 0.0f && objects->impostor_shadow_pipeline != NULL
			&& objects->impostor_index_buffer != NULL && objects->impostor_arrays[1][0] != NULL && objects->impostor_draw_count > 0;
		uniforms.debug[2] = objects->far_shadow_impostors_drawn ? objects->far_shadow_impostor_meters + 1.0f : 0.0f;
	}
	// Levels of detail: the camera's by size on screen; the near shadow map
	// at least level 1 (the finest branches' shadows are lost in the
	// leaves'), the far one at level 2
	uniforms.lod[0] = objects->lod_enabled ? objects->lod_factor * detail : 0.0f;
	uniforms.lod[1] = 0.0f;
	uniforms.lod[2] = !objects->lod_enabled ? 0.0f : (pass == PASS_FAR_SHADOW ? 2.0f : (pass_kind(pass) == PASS_NEAR_SHADOW ? 1.0f : 0.0f));
	uniforms.lod[3] = SDL_clamp(objects->lod_foliage_kept, 0.05f, 1.0f);
	for (int k = 0; k < 3; k++)
	{
		uniforms.lod_pixels[k] = lod_base_pixels[k] / SDL_max(objects->lod_distance_scale, 0.05f);
	}
	uniforms.lod_pixels[3] = SDL_clamp(objects->prop_lod_pixels, 0.05f, 50.0f);
	// The least height a model is judged by (the camera's pass): that of one
	// whose level 1 starts objects.lod_full_detail_meters away, so nothing
	// smaller leaves its full detail nearer than that, and its later levels
	// come as far apart as a taller one's
	if (pass == PASS_CAMERA && objects->lod_enabled && objects->lod_factor > 0.0f && objects->lod_full_detail_meters > 0.0f)
	{
		uniforms.least[1] = objects->lod_full_detail_meters * uniforms.lod_pixels[0] / objects->lod_factor;
	}
	// (objects.impostor_least_meters: however small, a mesh up to there)
	uniforms.least[0] = SDL_max(objects->impostor_least_meters, 0.0f);
	// (the camera's view alone: a shadow's or the mirror's box whole)
	uniforms.least[2] = pass == PASS_CAMERA ? SDL_clamp(objects->cull_shrink, 0.0f, 0.5f) : 0.0f;
	uniforms.least[3] = pass == PASS_CAMERA ? SDL_clamp(objects->occlusion_shrink, 0.0f, 0.8f) : 0.0f;
	// What lies wholly under the water: not drawn far from the eye (the
	// camera's pass, the eye out of the water, the ground's heights and the
	// water's given), nor under the mirror's plane (its pass)
	if (pass == PASS_CAMERA && !objects->eye_under_water && objects->underwater_hide_meters > 0.0f && objects->dry_water != NULL
		&& objects->ground_height_texture != NULL && objects->ground_water_texture != NULL && objects->no_water_texture != NULL)
	{
		uniforms.under_water[0] = objects->underwater_hide_meters;
		uniforms.under_water[1] = objects->dry_water->cell_size_meters;
		uniforms.under_water[2] = (float)objects->dry_water->size;
	}
	uniforms.under_water[3] = objects->mirror_plane_height;
	// (the mirror's, impostors only: whatever has one as it, from the eye
	// on; what has none keeps its mesh)
	if (pass == PASS_MIRROR && objects->mirror_impostors_only && objects->impostors_enabled)
	{
		uniforms.impostor_factor = 1e-6f;
		uniforms.debug[1] = 1e-6f;
		uniforms.least[0] = 0.0f;
	}
	if (pass == PASS_CAMERA && objects->occlusion->ready && !objects->no_terrain_occlusion)
	{
		// The matrix the pyramid was made with (last frame's camera), as
		// the shaders draw with it (depth 0..1)
		gpu_clip_matrix(objects->occlusion->view_projection, uniforms.view_projection);
		uniforms.hiz_size[0] = (float)objects->occlusion->width;
		uniforms.hiz_size[1] = (float)objects->occlusion->height;
		uniforms.hiz_size[2] = (float)objects->occlusion->level_count;
		hiz_level_table(objects->occlusion, uniforms.hiz_levels);
		uniforms.hiz_size[3] = 1.0f;
		uniforms.debug[3] = objects->occlusion_drawn_meters;
		uniforms.debug[0] = !objects->occlusion_shown ? 0.0f : (objects->occlusion_drawn_only ? 3.0f : (objects->occlusion_all_shown ? 2.0f : 1.0f));
	}
	else if (pass == PASS_MIRROR)
	{
		// (no pyramid for the mirrored camera; below 0: the boxes the
		// camera's pass kept, for the occlusion seen, are left alone)
		uniforms.hiz_size[3] = -1.0f;
	}

	// (the camera's view's far corners, for a box beside or behind the eye:
	// objects_cull.comp's own_box_in_view)
	if (pass == PASS_CAMERA && objects->view_corners_given)
	{
		SDL_memcpy(uniforms.view_corners, objects->view_corners, sizeof(uniforms.view_corners));
	}
	gpu_flush_uploads();
	if (gpu_commands() == NULL)
	{
		return;
	}
	// One thread per object in the pass's ranges (not per slot: most are
	// in cells nobody sees); more than the dispatch allows loop
	work_groups = (work_count + 255u) / 256u;
	// (the cells chosen on the card: a thread an item of its units, as
	// many as it last told and an eighth more; a thread an object there is
	// until it has. Whatever is over is gone through all the same)
	if (on_card)
	{
		uint32_t items = objects->card_frames[pass] >= CARD_TRUSTED_FRAMES
			? objects->card_units[pass] * UNIT_OBJECTS + objects->card_units[pass] : entries;

		work_groups = (items + 4096u + 255u) / 256u;
	}
	int center_i = clamp_int(floor_to_int(eye.x / OBJECTS_GRID_CELL_METERS), 0, SDL_max(objects->grid_size - 1, 0));
	int center_j = clamp_int(floor_to_int(eye.z / OBJECTS_GRID_CELL_METERS), 0, SDL_max(objects->grid_size - 1, 0));

	SDL_zeroa(uniforms.cells);
	SDL_zeroa(uniforms.grid);
	SDL_zeroa(uniforms.box);
	SDL_zeroa(uniforms.extra_ranges);
	SDL_zeroa(uniforms.view_reach);
	if (on_card)
	{
		int cell_count = objects->grid_size * objects->grid_size;
		int32_t words = (int32_t)((cell_count + 31) / 32);

		uniforms.cells[0] = 1;
		uniforms.cells[1] = objects->sorted_count;
		uniforms.cells[2] = (int32_t)unit_room;
		// (the eye's cell: the cells are gone through in rings round it)
		uniforms.cells[3] = (center_j << 16) | center_i;
		uniforms.grid[0] = objects->grid_size;
		uniforms.grid[1] = words;
		uniforms.grid[2] = words + CELL_TABLE_WORDS * (cell_count + 1);
		uniforms.grid[3] = objects->run_cells == cell_count ? 1 : 0;
		SDL_memcpy(uniforms.box, box, sizeof(uniforms.box));
		// (the loose objects, after the cells; then the order's tail: those
		// added since the sort and the strays)
		uniforms.extra_ranges[0] = objects->grid_first[cell_count];
		uniforms.extra_ranges[1] = SDL_min(objects->grid_first[cell_count + 1], objects->sorted_count);
		uniforms.extra_ranges[2] = objects->sorted_count;
		uniforms.extra_ranges[3] = objects->instance_count + objects->stray_count;
		uniforms.view_reach[0] = objects->view_center_x;
		uniforms.view_reach[1] = objects->view_center_z;
		uniforms.view_reach[2] = pass_kind(pass) == PASS_CAMERA ? objects->view_distance_meters : 0.0f;
		// (the dry bits are the table's first words)
		uniforms.water[0] = 0;
	}
	// (the camera's: the card's time for the tests and for the ordering,
	// each told by the console's gpu_times)
	if (pass == PASS_CAMERA)
	{
		gpu_timer_mark_begin(GPU_PASS_CULL_TESTS);
	}
	// (the cells chosen on the card, in the clearing's place, which it
	// does too: a thread a cell of the box, the far shadow map's as they
	// come, the others' in rings round the eye's cell, as many rings as
	// reach the box's farthest side. COUNT and SCATTER go through every
	// unit whatever the work groups they are given)
	if (on_card)
	{
		int rings = SDL_max(SDL_max(center_i - box[0], box[0] + box[2] - 1 - center_i), SDL_max(center_j - box[1], box[1] + box[3] - 1 - center_j));
		uint32_t threads = pass == PASS_FAR_SHADOW ? cells_in_box : (uint32_t)((2 * SDL_max(rings, 0) + 1) * (2 * SDL_max(rings, 0) + 1));

		dispatch_cull(objects, pass, &uniforms, CULL_CELLS, (threads + 255u) / 256u, NULL);
	}
	else
	{
		dispatch_cull(objects, pass, &uniforms, CULL_CLEAR, ((uint32_t)objects->model_count + 255) / 256, NULL);
	}
	dispatch_cull(objects, pass, &uniforms, CULL_COUNT, work_groups, NULL);
	if (pass == PASS_CAMERA)
	{
		gpu_timer_mark_end(GPU_PASS_CULL_TESTS);
		gpu_timer_mark_begin(GPU_PASS_CULL_ORDER);
	}
	dispatch_cull(objects, pass, &uniforms, CULL_OFFSETS, 1, NULL);
	dispatch_cull(objects, pass, &uniforms, CULL_SCATTER, work_groups, NULL);
	gpu_copy_buffer(objects->argument_storage[pass], 0, objects->argument_buffers[pass], 0, argument_bytes(objects->draw_count));
	if (pass == PASS_CAMERA)
	{
		gpu_timer_mark_end(GPU_PASS_CULL_ORDER);
	}
	// (what the card found, for the frames to come: objects.h)
	if (on_card && objects->card_readbacks[pass] != NULL
		&& gpu_readback_buffer(objects->card_readbacks[pass], 0, objects->cell_work_buffers[pass], 0, (uint32_t)sizeof(uint32_t) * CELL_WORK_HEADER)
		&& objects->card_frames[pass] < CARD_TRUSTED_FRAMES)
	{
		objects->card_frames[pass]++;
	}
	// (the card's own count of what it drew, some frames ago, where it
	// chose the cells: never none, which would leave the pass undrawn)
	if (on_card && pass != PASS_FAR_SHADOW)
	{
		bound = SDL_max(objects->card_wanted[pass], 1u);
	}
	objects->prepared_pass = (int)pass;
	if (pass == PASS_CAMERA)
	{
		// What the GPU may draw at most (it culls the rest one by one)
		objects->drawn_instance_count = (int)bound;
	}
	if (pass == PASS_MIRROR)
	{
		objects->mirror_instance_bound = (int)bound;
	}
}

// Draws every material of every model whose alpha testing matches, from
// the instances and arguments the GPU wrote for the pass: the plants'
// (plants: with the plants' pipeline bound) or the rest
// Which of them a draw takes
typedef enum
{
	DRAW_OTHERS,                      // all but the plants (the camera's: and the props)
	DRAW_PLANTS,
	DRAW_PROPS,                       // the camera's only (the shadows draw them with the others)
	DRAW_BUILDINGS,                   // the same
	DRAW_CUT_OUT_ONE_SIDED,           // the camera's alpha tested: a building's, not double sided (its details)
	DRAW_ROCKS,                       // the camera's only: the props that are stone
} draw_kind_t;

// A material the buildings' pipeline draws (for the camera)
static bool building_material(const objects_t *objects, const object_model_t *model, const object_material_t *material)
{
	return objects->building_pipeline != NULL && material->aged && model->weathering && !material->alpha_tested;
}

// A material the props' pipeline draws (for the camera; the stone ones the
// rocks', where there is one: camera_draw_kind)
static bool prop_material(const objects_t *objects, const object_model_t *model, const object_material_t *material)
{
	return objects->prop_pipeline != NULL && (material->triplanar || material->weathered) && !material->alpha_tested
		&& !building_material(objects, model, material);
}

// A building's part drawn by the objects' own pipeline (its cut out details,
// the dark behind its slits and boards): shifted and marked with the
// building for the temporal anti-aliasing (a building alone has a
// weathering buffer)
static bool building_detail(draw_kind_t kind, const object_model_t *model)
{
	return kind == DRAW_CUT_OUT_ONE_SIDED || (kind == DRAW_OTHERS && model->weathering);
}

// The wind's block (object.vert, plant.vert's first four): the model's
// plant, for this material; detail: 1 a building's cut out details (they
// shift with its walls for the temporal anti-aliasing: else the walls move
// under them and they flicker where they lie close), 2 a plant's fruit
// (each shaking as one, plant.vert), else 0
static void wind_block(const objects_t *objects, int model_index, const object_material_t *material, float detail, float out[16])
{
	const object_model_t *model = &objects->models[model_index];

	SDL_memcpy(out, objects->wind_uniform, sizeof(float) * 8);
	out[8] = model_index < objects->model_wind_count ? objects->model_wind[3 * model_index] : 0.0f;
	out[9] = model_index < objects->model_wind_count ? objects->model_wind[3 * model_index + 1] : 0.0f;
	out[10] = model->bounds_minimum.y;
	out[11] = model->bounds_maximum.y - model->bounds_minimum.y;
	out[12] = material->alpha_tested ? 1.0f : 0.0f;
	out[13] = 0.0f;
	out[14] = model_index < objects->model_wind_count ? objects->model_wind[3 * model_index + 2] : 0.0f;
	out[15] = detail;
}

// A plant's material's blocks pushed: for the camera plant.vert's (the
// wind) and plant.frag's (the material); a shadow map's shaders take none.
// The seasons are taken out (to be made again another way): no autumn, no
// month's pictures, no new growth by the month, no snow on the plants
static void push_plant_uniforms(const objects_t *objects, int model_index, const object_material_t *material, bool camera)
{
	float plant_uniforms[20];
	float wind_uniforms[16];

	if (!camera)
	{
		return;
	}
	// plant.frag's block (the autumn's colors and how much it turns or
	// falls still told, and not looked at: nothing turns)
	SDL_memcpy(plant_uniforms, objects->highlight_uniform, sizeof(float) * 4);
	SDL_memcpy(&plant_uniforms[4], material->autumn_colors[0], sizeof(float) * 3);
	plant_uniforms[7] = material->autumn;
	SDL_memcpy(&plant_uniforms[8], material->autumn_colors[1], sizeof(float) * 3);
	plant_uniforms[11] = material->falls;
	plant_uniforms[12] = material->moss;
	// (the lighter tips of the new growth: none)
	plant_uniforms[13] = 0.0f;
	plant_uniforms[14] = material->alpha_tested ? 1.0f : 0.0f;
	plant_uniforms[15] = material->lighting_normals ? 1.0f : 0.0f;
	// (the bark physically based: its normal map and its orm, plant.frag)
	plant_uniforms[16] = objects->pbr_shading && material->shaded ? 1.0f : 0.0f;
	// (the snow on the bark: none)
	plant_uniforms[17] = 0.0f;
	plant_uniforms[18] = material->snow_cover ? 1.0f : 0.0f;
	plant_uniforms[19] = 0.0f;
	gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, plant_uniforms, sizeof(plant_uniforms));
	// The wind (plant.vert): this model's plant, for this material
	wind_block(objects, model_index, material, material->fruit ? 2.0f : 0.0f, wind_uniforms);
	gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, wind_uniforms, sizeof(wind_uniforms));
}

// Which kind of the camera's draws a material is in (not the plants')
static draw_kind_t camera_draw_kind(const objects_t *objects, const object_model_t *model, const object_material_t *material)
{
	if (building_material(objects, model, material))
	{
		return DRAW_BUILDINGS;
	}
	if (material->alpha_tested && !material->double_sided && model->weathering && objects->alpha_culled_pipeline != NULL)
	{
		return DRAW_CUT_OUT_ONE_SIDED;
	}
	if (!prop_material(objects, model, material))
	{
		return DRAW_OTHERS;
	}
	return material->rock && objects->rock_pipeline != NULL ? DRAW_ROCKS : DRAW_PROPS;
}

// object.frag's and prop.frag's material block
typedef struct
{
	float highlight_parameters[4];
	int32_t alpha_tested;
	int32_t pbr;
	int32_t lighting_normals;
	int32_t triplanar;
	float weathering[4];
	float show[4];                    // (the prop editor's)
	float relief[4];                  // a building's thatch (prop_body.glsl): x 1 its relief marched into, y how deep (m)
	float look[8];                    // the buildings' look (prop_body.glsl, objects_t.look)
	float burns[OBJECTS_BURN_SLOTS * OBJECTS_BURN_FLOATS];  // the fires (object.frag; burning.h)
} material_uniforms_t;

// prop.frag's block for a prop's material
static void prop_material_uniforms(const objects_t *objects, const object_model_t *model, const object_material_t *material,
	material_uniforms_t *uniforms)
{
	uniforms->pbr = objects->pbr_shading && material->shaded ? 1 : 0;
	uniforms->lighting_normals = 0;
	uniforms->triplanar = material->triplanar ? 1 : 0;
	uniforms->weathering[0] = material->triplanar_meters;
	uniforms->weathering[1] = material->weathered ? model->lichen : -1.0f;
	uniforms->weathering[2] = objects->snow_amount;
	uniforms->weathering[3] = model->moss;
}

// building.frag's block for a building's aged material: the weathering as
// much as its age says (moss and lichen at age 1), the age (show: y its
// type's, z its spread, w the dirt's height at its foot)
static void building_material_uniforms(const objects_t *objects, const object_model_t *model, const object_material_t *material,
	material_uniforms_t *uniforms)
{
	uniforms->pbr = objects->pbr_shading && material->shaded ? 1 : 0;
	uniforms->lighting_normals = 0;
	// (a building's hard stone may be laid on from the sides: no seams on
	// its boulders)
	uniforms->triplanar = material->triplanar ? 1 : 0;
	// (the model's own look comes with each instance: building_look in
	// prop_body.glsl; here only whether it is weathered at all, and the age
	// the debug settings force on every building, -1: none)
	(void)model;
	uniforms->weathering[0] = material->triplanar_meters;
	uniforms->weathering[1] = 0.0f;
	uniforms->weathering[2] = objects->snow_amount;
	uniforms->weathering[3] = 0.0f;
	uniforms->show[0] = 0.0f;
	uniforms->show[1] = objects->age_overridden ? objects->age_override : -1.0f;
	uniforms->show[2] = 0.0f;
	uniforms->show[3] = 0.0f;
	uniforms->relief[0] = material->thatch && !objects->relief_off ? 1.0f : 0.0f;
	uniforms->relief[1] = THATCH_RELIEF_METERS;
}

// Which models any object on the map may show: made again when the
// instance list changed (adds, removals: a harvest or a type change is one
// of each); a type's damaged and destroyed models counted with it, so a
// blow needs no update
static void refresh_models_used(objects_t *objects)
{
	bool known = objects->model_used_valid && objects->model_used_generation == objects->generation;

	if (known && objects->model_used_capacity >= objects->model_count)
	{
		return;
	}
	if (objects->model_used_capacity < objects->model_count)
	{
		uint8_t *grown = SDL_realloc(objects->model_used, (size_t)objects->model_count);

		if (grown == NULL)
		{
			objects->model_used_valid = false;
			return;
		}
		// (models that came since: used, as model_on_map already takes
		// them while the table is short)
		SDL_memset(grown + objects->model_used_capacity, 1, (size_t)(objects->model_count - objects->model_used_capacity));
		objects->model_used = grown;
		objects->model_used_capacity = objects->model_count;
	}
	// Only models came, and the objects are the ones gone over last time:
	// not gone over again. Every piece a breaking building's beam is cut
	// into is a model of its own, and going over all the map's objects for
	// each (by their types, all over the memory) was the costliest single
	// thing in a collapse, twelve milliseconds a time.
	if (known)
	{
		return;
	}
	if (objects->model_count > 0)
	{
		SDL_memset(objects->model_used, 0, (size_t)objects->model_count);
	}
	for (int i = 0; i < objects->instance_count; i++)
	{
		mark_type_models(objects, objects->model_used, objects->instances[i].type);
	}
	objects->model_used_generation = objects->generation;
	objects->model_used_valid = true;
}

// Whether a model's draws are worth recording in the pass prepared: an
// object of it in a grid cell in view, or (the far shadow map) anywhere on
// the map (true while unknown)
static bool model_on_map(const objects_t *objects, int model)
{
	int pass = objects->prepared_pass;

	if (pass >= 0 && pass < OBJECTS_PASSES && objects->model_in_view_valid[pass])
	{
		return model >= objects->model_in_view_capacity[pass] || objects->model_in_view[pass][model] != 0;
	}
	return !objects->model_used_valid || model >= objects->model_used_capacity || objects->model_used[model] != 0;
}

// A deciduous climber through the year (object.frag's season, the
// material block's weathering): x how red its leaves (0 green .. 1 crimson),
// y how many of them are gone (0 .. 1: bare vines), z 1 (it is one).
// Reddening from mid September to mid October, falling from late October
// to late November, bare till mid April, its leaves back by mid May
static void deciduous_season(float month, float season_out[4])
{
	float m = SDL_fmodf(month - 1.0f + 12.0f, 12.0f) + 1.0f;
	float red = 0.0f;
	float gone = 0.0f;

	// (season.h: 1 the start of January, 9.5 the middle of September)
	if (m >= 9.5f && m < 11.8f)
	{
		red = SDL_clamp(m - 9.5f, 0.0f, 1.0f);
		gone = SDL_clamp(m - 10.8f, 0.0f, 1.0f);
	}
	else if (m >= 11.8f || m < 4.5f)
	{
		red = 1.0f;
		gone = 1.0f;
	}
	else if (m < 5.5f)
	{
		// (the new leaves come in reddish, then green)
		red = SDL_clamp(1.0f - (m - 4.5f), 0.0f, 1.0f) * 0.5f;
		gone = SDL_clamp(1.0f - (m - 4.5f), 0.0f, 1.0f);
	}
	season_out[0] = red;
	season_out[1] = gone;
	season_out[2] = 1.0f;
	season_out[3] = 0.0f;
}

typedef struct
{
	float distance;
	int draw;
} draw_order_key_t;

static int by_draw_distance(const void *left, const void *right)
{
	const draw_order_key_t *a = left;
	const draw_order_key_t *b = right;

	if (a->distance != b->distance)
	{
		return a->distance < b->distance ? -1 : 1;
	}
	return a->draw - b->draw;
}

// The camera's draws, their models' nearest first (a model's draws stay
// together, in their order); false: none made (memory), the list's order
static bool order_draws(objects_t *objects)
{
	draw_order_key_t *keys;

	if (!objects->model_distance_valid || objects->draw_count <= 0)
	{
		return false;
	}
	if (objects->draw_order_capacity < objects->draw_count)
	{
		int *order = SDL_realloc(objects->draw_order, sizeof(int) * (size_t)objects->draw_count);
		void *grown_keys;

		if (order == NULL)
		{
			return false;
		}
		objects->draw_order = order;
		grown_keys = SDL_realloc(objects->draw_order_keys, sizeof(draw_order_key_t) * (size_t)objects->draw_count);
		if (grown_keys == NULL)
		{
			return false;
		}
		objects->draw_order_keys = grown_keys;
		objects->draw_order_capacity = objects->draw_count;
	}
	keys = objects->draw_order_keys;
	// From the last frame's order where there is one for as many draws
	// (it is nearly this frame's: each key moved a few places up, most
	// none), else as they come
	{
		bool from_last = objects->draw_order_count == objects->draw_count;
		int moves = 0;
		int budget = 8 * objects->draw_count;
		int d;

		for (d = 0; d < objects->draw_count; d++)
		{
			int draw = from_last ? objects->draw_order[d] : d;
			int model;

			if (draw < 0 || draw >= objects->draw_count)
			{
				break;
			}
			model = objects->draw_models[draw];
			keys[d].distance = model >= 0 && model < objects->model_count ? objects->model_distance[model] : FLT_MAX;
			keys[d].draw = draw;
		}
		if (d < objects->draw_count)
		{
			// (not an order of these draws after all)
			for (d = 0; d < objects->draw_count; d++)
			{
				int model = objects->draw_models[d];

				keys[d].distance = model >= 0 && model < objects->model_count ? objects->model_distance[model] : FLT_MAX;
				keys[d].draw = d;
			}
			from_last = false;
		}
		for (d = 1; from_last && d < objects->draw_count && moves <= budget; d++)
		{
			draw_order_key_t key = keys[d];
			int at = d;

			while (at > 0 && by_draw_distance(&keys[at - 1], &key) > 0)
			{
				keys[at] = keys[at - 1];
				at--;
				moves++;
			}
			keys[at] = key;
		}
		// (the view turned and the order with it, or there was none: sorted outright)
		if (!from_last || moves > budget)
		{
			SDL_qsort(keys, (size_t)objects->draw_count, sizeof(draw_order_key_t), by_draw_distance);
		}
	}
	for (int d = 0; d < objects->draw_count; d++)
	{
		objects->draw_order[d] = keys[d].draw;
	}
	objects->draw_order_count = objects->draw_count;
	return true;
}

// A draw none of draw_models' passes takes (draw_classes)
#define DRAW_CLASS_NONE 0xffu

// What draw_models asks for, as one number: alpha tested, a plant's, and
// for the camera's pass which pipeline's (a plant's: its own, no kind)
// Whether the camera's (and the mirror's) draws take a material with the
// cut out ones: the snow lying on a plant's boughs too, whose ragged edge
// discards (the plants' wood is drawn by a shader that discards nothing)
static bool camera_cut_out(const object_material_t *material)
{
	return material->alpha_tested || material->snow_cover;
}

static uint8_t draw_class(bool camera, bool alpha_tested, bool plants, draw_kind_t kind)
{
	return (uint8_t)((alpha_tested ? 1u : 0u) | (plants ? 2u : 0u) | (camera && !plants ? (uint32_t)kind << 2 : 0u));
}

// Each draw's class for the pass prepared, once before its draw_models
// (which go through all the draws, eight times for the camera: a draw's
// model and material, far apart in memory, looked at here only)
static void classify_draws(objects_t *objects)
{
	bool camera = camera_drawn(objects->prepared_pass);

	if (objects->draw_class_capacity < objects->draw_count)
	{
		uint8_t *grown = SDL_realloc(objects->draw_classes, (size_t)objects->draw_count);

		if (grown == NULL)
		{
			// (draw_models tells without them)
			SDL_free(objects->draw_classes);
			objects->draw_classes = NULL;
			objects->draw_class_capacity = 0;
			return;
		}
		objects->draw_classes = grown;
		objects->draw_class_capacity = objects->draw_count;
	}
	for (int d = 0; d < objects->draw_count; d++)
	{
		const object_model_t *model = &objects->models[objects->draw_models[d]];
		const object_material_t *material;
		bool plants = model->plant;

		objects->draw_classes[d] = DRAW_CLASS_NONE;
		if (objects->draw_materials[d] < 0 || !model_on_map(objects, objects->draw_models[d]))
		{
			continue;
		}
		material = &model->materials[objects->draw_materials[d]];
		if (material->texture == NULL)
		{
			continue;
		}
		objects->draw_classes[d] = draw_class(camera, camera ? camera_cut_out(material) : material->alpha_tested, plants,
			camera && !plants ? camera_draw_kind(objects, model, material) : DRAW_OTHERS);
	}
}

// Where the groups its draws bind sit in the objects' shaders (gpu.h:
// SDL_GPU's slots). The scene's (scene_group.h), in every lit shader of
// theirs: the shadow maps 0 and 1, the variation 2, the clouds' shadows 4,
// the ground's from 8, the vertex stage's four from 0 (the plants' and the
// impostors'), the lights' buffers. A material's four textures for the
// camera: its color 3, its maps 5 to 7 (the impostors' four atlases sit at
// the same), and each of the two parts alone, for a draw whose material
// differs from the one before in one of them only (many models share their
// maps, or their color); for a shadow map its color alone, at 0
static gpu_group_map_t scene_map;
static gpu_group_map_t material_map;
static gpu_group_map_t material_color_map;
static gpu_group_map_t material_maps_map;
static gpu_group_map_t material_shadow_map;
static bool group_maps_made;

static void make_group_maps(void)
{
	if (group_maps_made)
	{
		return;
	}
	gpu_group_map_clear(&scene_map);
	scene_group_map_shadows(&scene_map, 0);
	scene_group_map_texture(&scene_map, SCENE_TEXTURE_VARIATION, 2);
	scene_group_map_texture(&scene_map, SCENE_TEXTURE_CLOUD_SHADOW, 4);
	scene_group_map_ground(&scene_map, 8);
	scene_group_map_sky_vertex(&scene_map, 0);
	scene_group_map_lights(&scene_map);
	gpu_group_map_clear(&material_map);
	gpu_group_map_texture(&material_map, GPU_STAGE_FRAGMENT, 0, 3);
	gpu_group_map_texture(&material_map, GPU_STAGE_FRAGMENT, 1, 5);
	gpu_group_map_texture(&material_map, GPU_STAGE_FRAGMENT, 2, 6);
	gpu_group_map_texture(&material_map, GPU_STAGE_FRAGMENT, 3, 7);
	gpu_group_map_clear(&material_color_map);
	gpu_group_map_texture(&material_color_map, GPU_STAGE_FRAGMENT, 0, 3);
	gpu_group_map_clear(&material_maps_map);
	gpu_group_map_texture(&material_maps_map, GPU_STAGE_FRAGMENT, 1, 5);
	gpu_group_map_texture(&material_maps_map, GPU_STAGE_FRAGMENT, 2, 6);
	gpu_group_map_texture(&material_maps_map, GPU_STAGE_FRAGMENT, 3, 7);
	gpu_group_map_clear(&material_shadow_map);
	gpu_group_map_texture(&material_shadow_map, GPU_STAGE_FRAGMENT, 0, 0);
	group_maps_made = true;
}

// A model's material's group, holding its four textures as they are now
// (the streaming changes them for larger or smaller ones: set again here
// at every asking, which costs four compares) with a sampler: the plain
// one (gpu.linear_repeat) or the buildings' sharper one, a group each.
// Made at the first asking; NULL: none could be made
static gpu_group_t *material_group(const objects_t *objects, int model_index, int material_index, gpu_sampler_t *sampler)
{
	const object_material_t *material;
	gpu_group_t **held;

	if (model_index < 0 || model_index >= objects->material_group_models || model_index >= objects->model_count || material_index < 0
		|| material_index >= OBJECT_MODEL_MAX_MATERIALS)
	{
		return NULL;
	}
	material = &objects->models[model_index].materials[material_index];
	held = &objects->material_groups[((size_t)model_index * OBJECT_MODEL_MAX_MATERIALS + (size_t)material_index) * 2 + (sampler != gpu.linear_repeat ? 1 : 0)];
	if (*held == NULL)
	{
		*held = gpu_group_create(GPU_LEVEL_MATERIAL, objects->models[model_index].name);
		if (*held == NULL)
		{
			return NULL;
		}
	}
	gpu_group_set_texture(*held, GPU_STAGE_FRAGMENT, 0, material->texture, sampler);
	gpu_group_set_texture(*held, GPU_STAGE_FRAGMENT, 1,
		material->normal_texture != NULL ? material->normal_texture : object_default_texture(OBJECT_DEFAULT_NORMAL), sampler);
	gpu_group_set_texture(*held, GPU_STAGE_FRAGMENT, 2, material->orm_texture != NULL ? material->orm_texture : object_default_texture(OBJECT_DEFAULT_ORM),
		sampler);
	gpu_group_set_texture(*held, GPU_STAGE_FRAGMENT, 3,
		material->emissive_texture != NULL ? material->emissive_texture : object_default_texture(OBJECT_DEFAULT_EMISSIVE), sampler);
	return *held;
}

// The same material in the texture table, where there is one (objects.h,
// material_slots): the first of its four slots, side by side in the order
// the shaders read them (common.glsl, MATERIAL_TABLE). Put there at the
// first asking, and again in new slots when one of its textures is no
// longer the one the table holds (the streaming's, a model loaded again, a
// sampler made for another bias): four compares at every asking, as the
// group's. GPU_TABLE_NONE: no table, or no room left in it
static uint32_t material_slots(const objects_t *objects, int model_index, int material_index, gpu_sampler_t *sampler)
{
	static bool told_full;
	const object_material_t *material;
	gpu_texture_t *textures[MATERIAL_TABLE_TEXTURES];
	uint32_t *held;
	bool holds = true;

	if (objects->material_slots == NULL || model_index < 0 || model_index >= objects->material_group_models || model_index >= objects->model_count
		|| material_index < 0 || material_index >= OBJECT_MODEL_MAX_MATERIALS)
	{
		return GPU_TABLE_NONE;
	}
	material = &objects->models[model_index].materials[material_index];
	if (material->texture == NULL)
	{
		return GPU_TABLE_NONE;
	}
	textures[0] = material->texture;
	textures[1] = material->normal_texture != NULL ? material->normal_texture : object_default_texture(OBJECT_DEFAULT_NORMAL);
	textures[2] = material->orm_texture != NULL ? material->orm_texture : object_default_texture(OBJECT_DEFAULT_ORM);
	textures[3] = material->emissive_texture != NULL ? material->emissive_texture : object_default_texture(OBJECT_DEFAULT_EMISSIVE);
	held = &objects->material_slots[((size_t)model_index * OBJECT_MODEL_MAX_MATERIALS + (size_t)material_index) * 2 + (sampler != gpu.linear_repeat ? 1 : 0)];
	if (*held != GPU_TABLE_NONE)
	{
		for (uint32_t i = 0; i < MATERIAL_TABLE_TEXTURES; i++)
		{
			holds = holds && gpu_table_holds(*held + i, textures[i], sampler);
		}
		if (holds)
		{
			return *held;
		}
		// (the draws recorded with the old slots still read them: given
		// out again only once those have run)
		gpu_table_give_back(*held, MATERIAL_TABLE_TEXTURES);
	}
	*held = gpu_table_take(MATERIAL_TABLE_TEXTURES);
	for (uint32_t i = 0; *held != GPU_TABLE_NONE && i < MATERIAL_TABLE_TEXTURES; i++)
	{
		if (!gpu_table_put(*held + i, textures[i], sampler))
		{
			gpu_table_give_back(*held, MATERIAL_TABLE_TEXTURES);
			*held = GPU_TABLE_NONE;
		}
	}
	if (*held == GPU_TABLE_NONE && !told_full)
	{
		told_full = true;
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Objects: no room in the texture table for the textures of %s; not drawn (told once)",
			objects->models[model_index].name);
	}
	return *held;
}

// Whether a draw of the table has a record the shaders can draw it by: its
// material's textures in the texture table
static bool draw_recorded(const objects_t *objects, int draw)
{
	return objects->draw_record_buffer != NULL && draw >= 0 && draw < objects->draw_record_capacity
		&& objects->draw_record_staging[DRAW_RECORD_WORDS * (size_t)draw] != GPU_TABLE_NONE;
}

// The draws' records made again where something they hold has changed
// (objects.h, draw_record_buffer): every draw's material's slots, with the
// sampler the camera draws it with (the buildings' sharper one for theirs
// and their details; the shadow maps read the same). Called before the
// frame (objects_stream_textures: what was released since the last one is
// then out of every record before anything is drawn) and before each
// culling (the draws' table made again within the frame)
static void refresh_draw_records(objects_t *objects)
{
	gpu_sampler_t *sharp;
	int first_changed = -1;
	int last_changed = -1;
	// (what the records hold of the settings: objects.h)
	float inputs[5] =
	{
		objects->pbr_shading ? 1.0f : 0.0f, objects->age_overridden ? 1.0f : 0.0f, objects->age_override, objects->relief_off ? 1.0f : 0.0f,
		objects->snow_amount,
	};

	if (!gpu_table_available() || objects->draw_count <= 0 || objects->draw_models == NULL || objects->draw_materials == NULL)
	{
		return;
	}
	// (as it is now: another bias makes another, and the table forgets the
	// one before)
	sharp = gpu_biased_sampler(objects->texture_bias);
	if (objects->draw_record_buffer != NULL && objects->draw_record_capacity >= objects->draw_count
		&& objects->draw_record_changes == gpu_table_changes() && objects->draw_record_stamp == objects->draw_table_stamp
		&& objects->draw_record_sampler == sharp && SDL_memcmp(objects->draw_record_inputs, inputs, sizeof(inputs)) == 0)
	{
		return;
	}
	if (objects->draw_record_buffer == NULL || objects->draw_record_capacity < objects->draw_count)
	{
		int capacity = SDL_max(objects->draw_count * 2, 1024);
		uint32_t *staging = SDL_realloc(objects->draw_record_staging, sizeof(uint32_t) * DRAW_RECORD_WORDS * (size_t)capacity);
		gpu_buffer_t *buffer;

		if (staging == NULL)
		{
			return;
		}
		objects->draw_record_staging = staging;
		buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, (uint32_t)(sizeof(uint32_t) * DRAW_RECORD_WORDS * (size_t)capacity));
		if (buffer == NULL)
		{
			objects->draw_record_capacity = 0;
			return;
		}
		if (objects->draw_record_buffer != NULL)
		{
			gpu_release_buffer(objects->draw_record_buffer);
		}
		objects->draw_record_buffer = buffer;
		objects->draw_record_capacity = capacity;
		gpu_table_records(buffer);
		// (all of them up, below: nothing of the new buffer is as it was)
		SDL_memset(staging, 0xFF, sizeof(uint32_t) * DRAW_RECORD_WORDS * (size_t)capacity);
		first_changed = 0;
		last_changed = capacity - 1;
	}
	for (int d = 0; d < objects->draw_record_capacity; d++)
	{
		uint32_t record[DRAW_RECORD_WORDS];
		uint32_t slots = GPU_TABLE_NONE;

		SDL_zeroa(record);

		if (d < objects->draw_count && objects->draw_materials[d] >= 0 && objects->draw_models[d] >= 0 && objects->draw_models[d] < objects->model_count)
		{
			const object_model_t *model = &objects->models[objects->draw_models[d]];
			const object_material_t *material = &model->materials[objects->draw_materials[d]];
			draw_kind_t kind = model->plant ? DRAW_PLANTS : camera_draw_kind(objects, model, material);

			slots = material_slots(objects, objects->draw_models[d], objects->draw_materials[d],
				kind == DRAW_BUILDINGS || building_detail(kind, model) ? sharp : gpu.linear_repeat);
			// A plant's own: what its shaders took from the blocks pushed
			// for each draw (push_plant_uniforms), all of it the model's and
			// the material's
			if (kind == DRAW_PLANTS)
			{
				float wind_uniforms[16];
				float fragment_words[8] =
				{
					material->moss, 0.0f, material->alpha_tested ? 1.0f : 0.0f, material->lighting_normals ? 1.0f : 0.0f,
					objects->pbr_shading && material->shaded ? 1.0f : 0.0f, 0.0f, material->snow_cover ? 1.0f : 0.0f, 0.0f,
				};

				wind_block(objects, objects->draw_models[d], material, material->fruit ? 2.0f : 0.0f, wind_uniforms);
				SDL_memcpy(&record[DRAW_RECORD_PLANT_VERTEX], &wind_uniforms[8], sizeof(float) * 8);
				SDL_memcpy(&record[DRAW_RECORD_PLANT_FRAGMENT], fragment_words, sizeof(fragment_words));
			}
			else
			{
				// Any other's: as draw_models pushed them for each draw,
				// by its kind (the camera's values: a shadow map's shader
				// reads none of them)
				float wind_uniforms[16];
				float switches[4];
				material_uniforms_t uniforms;

				SDL_zero(uniforms);
				if (kind == DRAW_PROPS || kind == DRAW_ROCKS)
				{
					prop_material_uniforms(objects, model, material, &uniforms);
				}
				else if (kind == DRAW_BUILDINGS)
				{
					building_material_uniforms(objects, model, material, &uniforms);
				}
				else
				{
					uniforms.pbr = objects->pbr_shading && material->shaded ? 1 : 0;
					uniforms.lighting_normals = material->lighting_normals ? 1 : 0;
					if (material->deciduous)
					{
						deciduous_season(objects->month, uniforms.weathering);
					}
					uniforms.weathering[3] = building_detail(kind, model) ? 1.0f : 0.0f;
				}
				switches[0] = (float)uniforms.pbr;
				switches[1] = (float)uniforms.lighting_normals;
				switches[2] = (float)uniforms.triplanar;
				switches[3] = 0.0f;
				wind_block(objects, objects->draw_models[d], material, building_detail(kind, model) ? 1.0f : (material->fruit ? 2.0f : 0.0f), wind_uniforms);
				SDL_memcpy(&record[DRAW_RECORD_WIND], &wind_uniforms[8], sizeof(float) * 8);
				SDL_memcpy(&record[DRAW_RECORD_SWITCHES], switches, sizeof(switches));
				SDL_memcpy(&record[DRAW_RECORD_WEATHERING], uniforms.weathering, sizeof(uniforms.weathering));
				SDL_memcpy(&record[DRAW_RECORD_SHOW], uniforms.show, sizeof(uniforms.show));
				SDL_memcpy(&record[DRAW_RECORD_RELIEF], uniforms.relief, sizeof(uniforms.relief));
			}
		}
		if (d < objects->draw_count && objects->draw_models[d] >= 0 && objects->draw_models[d] < objects->model_count)
		{
			SDL_memcpy(&record[DRAW_RECORD_UNPACK], objects->models[objects->draw_models[d]].unpack_place, sizeof(float) * 4);
			SDL_memcpy(&record[DRAW_RECORD_UNPACK + 4], objects->models[objects->draw_models[d]].unpack_uv, sizeof(float) * 4);
		}
		record[0] = slots;
		// (only what is another goes up: a texture streamed in changes a
		// few records of thousands)
		if (SDL_memcmp(&objects->draw_record_staging[DRAW_RECORD_WORDS * (size_t)d], record, sizeof(record)) != 0)
		{
			SDL_memcpy(&objects->draw_record_staging[DRAW_RECORD_WORDS * (size_t)d], record, sizeof(record));
			first_changed = first_changed < 0 ? d : first_changed;
			last_changed = d;
		}
	}
	if (first_changed >= 0)
	{
		gpu_upload_buffer(objects->draw_record_buffer, (uint32_t)(sizeof(uint32_t) * DRAW_RECORD_WORDS * (size_t)first_changed),
			&objects->draw_record_staging[DRAW_RECORD_WORDS * (size_t)first_changed],
			sizeof(uint32_t) * DRAW_RECORD_WORDS * (size_t)(last_changed - first_changed + 1));
	}
	SDL_memcpy(objects->draw_record_inputs, inputs, sizeof(inputs));
	// (the sampler asked again: making the slots cannot have changed it,
	// but what was released while they were made is counted from here)
	objects->draw_record_changes = gpu_table_changes();
	objects->draw_record_stamp = objects->draw_table_stamp;
	objects->draw_record_sampler = sharp;
}

// A material for the pass's next call, whose first draw of the table is
// draw: where there is a texture table that draw's number told (the
// shaders read each draw's record, its material's slots), its group bound
// by the map otherwise. False: neither could be, and the call is left out
static bool bind_material(const objects_t *objects, gpu_render_pass_t *pass, int draw, gpu_sampler_t *sampler, const gpu_group_map_t *map)
{
	if (gpu_table_available())
	{
		if (!draw_recorded(objects, draw))
		{
			return false;
		}
		gpu_pass_draw_word(pass, (uint32_t)draw);
		return true;
	}
	return gpu_group_bind_mapped(pass, material_group(objects, objects->draw_models[draw], objects->draw_materials[draw], sampler), map);
}

// The class of the camera's draws of a kind (which draw_models call draws
// them), and of a shadow map's
static uint32_t camera_class(bool alpha_tested, bool plants, draw_kind_t kind)
{
	if (plants)
	{
		return alpha_tested ? 6u : 3u;
	}
	if (!alpha_tested)
	{
		if (kind == DRAW_ROCKS)
		{
			return 7u;
		}
		return kind == DRAW_BUILDINGS ? 0u : (kind == DRAW_OTHERS ? 1u : (kind == DRAW_PROPS ? 2u : DRAW_IN_NO_CLASS));
	}
	return kind == DRAW_OTHERS ? 4u : (kind == DRAW_CUT_OUT_ONE_SIDED ? 5u : DRAW_IN_NO_CLASS);
}

static uint32_t shadow_class(bool alpha_tested, bool plants)
{
	return (alpha_tested ? 1u : 0u) | (plants ? 2u : 0u);
}

// Every draw's classes into its flags (the table's fourth words, before
// they go up), and where each class's draws start among the ordered ones:
// a draw whose arguments are of the shared buffers for the camera has the
// camera's class of its kind, one of them in the shadows the shadows'
static void assign_draw_classes(objects_t *objects, uint32_t *draws)
{
	int classed_draws[2] = { 0, 0 };

	SDL_zeroa(objects->class_first);
	SDL_zeroa(objects->class_most);
	SDL_zeroa(objects->unclassed_count);
	objects->classes_ready = false;
	if (objects->unclassed_capacity < objects->draw_count)
	{
		for (int k = 0; k < 2; k++)
		{
			int *grown = SDL_realloc(objects->unclassed[k], sizeof(int) * (size_t)objects->draw_count);

			if (grown == NULL)
			{
				// (no room for the lists: every draw in no class, drawn one
				// by one as without them)
				objects->unclassed_capacity = 0;
				return;
			}
			objects->unclassed[k] = grown;
		}
		objects->unclassed_capacity = objects->draw_count;
	}
	for (int d = 0; d < objects->draw_count; d++)
	{
		uint32_t camera = DRAW_IN_NO_CLASS;
		uint32_t shadow = DRAW_IN_NO_CLASS;

		if (objects->draw_materials[d] >= 0)
		{
			const object_model_t *model = &objects->models[objects->draw_models[d]];
			const object_material_t *material = &model->materials[objects->draw_materials[d]];
			bool plants = model->plant;

			if ((draws[4 * d + 3] & DRAW_POOLED_CAMERA) != 0u)
			{
				camera = camera_class(camera_cut_out(material), plants, plants ? DRAW_PLANTS : camera_draw_kind(objects, model, material));
			}
			if ((draws[4 * d + 3] & DRAW_POOLED) != 0u)
			{
				shadow = shadow_class(material->alpha_tested, plants);
			}
		}
		draws[4 * d + 3] = (draws[4 * d + 3] & 0xFFFFu) | (camera << DRAW_CLASS_CAMERA_SHIFT) | (shadow << DRAW_CLASS_SHADOW_SHIFT);
		if (camera < DRAW_CLASSES)
		{
			objects->class_most[0][camera]++;
			classed_draws[0]++;
		}
		else if (objects->draw_materials[d] >= 0)
		{
			objects->unclassed[0][objects->unclassed_count[0]++] = d;
		}
		if (shadow < DRAW_CLASSES)
		{
			objects->class_most[1][shadow]++;
			classed_draws[1]++;
		}
		else if (objects->draw_materials[d] >= 0)
		{
			objects->unclassed[1][objects->unclassed_count[1]++] = d;
		}
	}
	if (!objects->classes_told)
	{
		SDL_Log("Objects: of %d draws, %d go into the camera's eight calls and %d are made one by one; %d into a shadow map's four calls, %d one by one",
			objects->draw_count, classed_draws[0], objects->unclassed_count[0], classed_draws[1], objects->unclassed_count[1]);
		objects->classes_told = true;
	}
	for (int k = 0; k < 2; k++)
	{
		for (int c = 1; c < DRAW_CLASSES; c++)
		{
			objects->class_first[k][c] = objects->class_first[k][c - 1] + objects->class_most[k][c - 1];
		}
	}
	objects->classes_ready = true;
}

// Whether a draw's arguments, in the pass prepared, are of the shared
// buffers (objects.h; the culling writes them so by the draw's flags): it
// is then drawn with those bound, not its model's own
#define BOUND_POOL -2
#define BOUND_PLANT_POOL -3
static bool draw_from_pool(const objects_t *objects, int draw)
{
	uint32_t flag = camera_drawn(objects->prepared_pass) ? DRAW_POOLED_CAMERA : DRAW_POOLED;

	return objects->draw_flags != NULL && (objects->draw_flags[draw] & flag) != 0u && objects->pool_vertex_buffer != NULL
		&& objects->pool_index_buffer != NULL;
}

// Whether a call's draws go all in one, by the culling's classes
// (draw_models), and whether the camera's stone is then drawn from the
// packed vertices (the console's vertices 16)
static bool draws_classed(const objects_t *objects)
{
	return gpu_table_available() && objects->classes_ready && objects->draw_flags != NULL && !draw_window.on && !draw_window.tell
		&& objects->argument_buffers[objects->prepared_pass] != NULL;
}

static bool packed_drawn(const objects_t *objects)
{
	// (the camera's and the mirror's: where their draws go by the classes,
	// a pipeline a class. The shadow maps': two pipelines, every way their
	// draws are made takes the packed buffers)
	return objects->packed_shown && objects->packed_ready && objects->prepared_pass >= PASS_CAMERA && objects->pool_packed_buffer != NULL
		&& (objects->plant_pool_vertex_buffer == NULL || objects->plant_pool_packed_buffer != NULL)
		&& (!camera_drawn(objects->prepared_pass) || draws_classed(objects));
}

// The pipeline for a call (the camera's, the mirror's, a shadow map's):
// the one for the floats, or its twin for the packed vertices where the
// call is drawn from those
static gpu_pipeline_t *camera_pipeline(const objects_t *objects, gpu_pipeline_t *floats, objects_packed_pipeline_t packed)
{
	return packed_drawn(objects) && objects->packed_pipelines[packed] != NULL ? objects->packed_pipelines[packed] : floats;
}

static int draw_models(const objects_t *objects, gpu_render_pass_t *pass, bool alpha_pass, draw_kind_t kind)
{
	int draw_calls = 0;
	int bound_model = -1;
	bool table = gpu_table_available();
	bool plants = kind == DRAW_PLANTS;
	bool props = kind == DRAW_PROPS || kind == DRAW_ROCKS;
	bool buildings = kind == DRAW_BUILDINGS;
	material_uniforms_t material_uniforms;

	SDL_zero(material_uniforms);
	SDL_memcpy(material_uniforms.highlight_parameters, objects->highlight_uniform, sizeof(material_uniforms.highlight_parameters));
	SDL_memcpy(material_uniforms.look, objects->look, sizeof(material_uniforms.look));
	SDL_memcpy(material_uniforms.burns, objects->burn_uniforms, sizeof(material_uniforms.burns));
	material_uniforms.alpha_tested = alpha_pass ? 1 : 0;
	// The physically based shading for the materials with maps of their
	// own; pushed again only where that changes from one draw to the next
	material_uniforms.pbr = -1;
	material_uniforms.lighting_normals = -1;
	// With the texture table: what every draw of the call shares, once
	// (the wind for the vertex shaders; for the fragment shaders the
	// plants' highlight, the others' block: the highlight, the buildings'
	// look, the fires, whether it is the cut out pass); what is a draw's
	// own is in its record
	if (table)
	{
		if (camera_drawn(objects->prepared_pass))
		{
			gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, objects->wind_uniform, sizeof(float) * 8);
		}
		if (plants && camera_drawn(objects->prepared_pass))
		{
			gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, objects->highlight_uniform, sizeof(float) * 4);
		}
		else
		{
			material_uniforms.pbr = 0;
			material_uniforms.lighting_normals = 0;
			gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, &material_uniforms, sizeof(material_uniforms));
		}
	}
	// With the texture table, every draw of the call's class in one call
	// (objects.h, class_first): the culling put those that have instances
	// together, the camera's nearest models first, and counted them. Not
	// while the draws are made a part a frame or told to the log: those go
	// one by one, below
	bool classed = draws_classed(objects);
	int class_shift = camera_drawn(objects->prepared_pass) ? DRAW_CLASS_CAMERA_SHIFT : DRAW_CLASS_SHADOW_SHIFT;

	if (classed)
	{
		int of = camera_drawn(objects->prepared_pass) ? 0 : 1;
		uint32_t drawn_class = of == 0 ? camera_class(alpha_pass, plants, kind) : shadow_class(alpha_pass, plants);
		gpu_buffer_t *arguments = objects->argument_buffers[objects->prepared_pass];
		gpu_buffer_t *vertex_buffers[4] =
		{
			plants ? objects->plant_pool_vertex_buffer : objects->pool_vertex_buffer, objects->instance_buffers[objects->prepared_pass],
			plants ? objects->plant_pool_tangent_buffer : objects->pool_tangent_buffer,
			plants ? objects->plant_pool_data_buffer : objects->pool_weathering_buffer,
		};
		gpu_buffer_t *index_buffer = plants ? objects->plant_pool_index_buffer : objects->pool_index_buffer;

		// (from the packed vertices: the pipeline bound for the call is theirs, camera_pipeline)
		if (packed_drawn(objects))
		{
			vertex_buffers[0] = plants ? objects->plant_pool_packed_buffer : objects->pool_packed_buffer;
		}
		if (drawn_class < DRAW_CLASSES && objects->class_most[of][drawn_class] > 0 && vertex_buffers[0] != NULL && index_buffer != NULL)
		{
			uint32_t first = (uint32_t)objects->class_first[of][drawn_class];
			uint32_t draws = (uint32_t)SDL_max(objects->draw_count, 1);

			gpu_pass_vertex_buffers(pass, 0, vertex_buffers, plants || buildings ? 4 : (camera_drawn(objects->prepared_pass) ? 3 : 2));
			gpu_pass_index_buffer(pass, index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
			gpu_pass_storage_buffers(pass, GPU_STAGE_VERTEX, 0, &arguments, 1);
			gpu_pass_draw_word(pass, DRAW_WORD_ORDERED | (2u * DRAW_ARGUMENT_WORDS * draws + DRAW_CLASSES + first));
			gpu_draw_indexed_indirect_count(pass, arguments, (uint32_t)sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * (draws + first), arguments,
				(uint32_t)sizeof(uint32_t) * (2u * DRAW_ARGUMENT_WORDS * draws + drawn_class), (uint32_t)objects->class_most[of][drawn_class]);
			draw_calls++;
		}
	}
	// The shadows: every opaque material of every pooled model in one call,
	// from the shared buffers (objects.h; the ones whose objects are out of
	// the map's view have no instances: nothing drawn of them)
	int first_draw = 0;

	if (!classed && objects->prepared_pass > PASS_CAMERA && !camera_drawn(objects->prepared_pass) && !plants && !alpha_pass
		&& objects->shadow_batch_count > 0 && objects->pool_vertex_buffer != NULL && objects->pool_index_buffer != NULL)
	{
		// (those of the batches the window wants: one run of them)
		int batch_first = -1;
		int batch_count = 0;

		for (int batch = 0; batch < objects->shadow_batch_count; batch++)
		{
			if (draw_wanted())
			{
				batch_first = batch_first < 0 ? batch : batch_first;
				batch_count++;
			}
			// (the batch's draw is the table's of that number)
			if (draw_window.tell && objects->draw_materials[batch] >= 0)
			{
				const object_model_t *told = &objects->models[objects->draw_models[batch]];
				const object_material_t *told_material = &told->materials[objects->draw_materials[batch]];
				int level = objects->draw_levels != NULL ? objects->draw_levels[batch] : 0;

				tell_draw(model_on_map(objects, objects->draw_models[batch]) ? "pooled, opaque," : "pooled, opaque, not on the map,", told->name, level,
					(level >= 1 && level <= 3 ? told_material->lod_index_count[level - 1] : told_material->index_count) / 3);
			}
		}
		gpu_buffer_t *vertex_buffers[2] =
		{
			packed_drawn(objects) ? objects->pool_packed_buffer : objects->pool_vertex_buffer, objects->instance_buffers[objects->prepared_pass],
		};
		// (opaque: the texture is not looked at, but one is bound: the first
		// draw's material's)
		bool bound = bind_material(objects, pass, SDL_max(batch_first, 0), gpu.linear_repeat, &material_shadow_map);

		gpu_pass_vertex_buffers(pass, 0, vertex_buffers, 2);
		gpu_pass_index_buffer(pass, objects->pool_index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
		material_uniforms.pbr = 0;
		material_uniforms.lighting_normals = 0;
		SDL_zeroa(material_uniforms.weathering);
		gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, &material_uniforms, sizeof(material_uniforms));
		if (batch_count > 0 && bound)
		{
			gpu_draw_indexed_indirect(pass, objects->argument_buffers[objects->prepared_pass],
				(uint32_t)(sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * (size_t)batch_first), (uint32_t)batch_count);
			draw_calls++;
		}
		first_draw = objects->shadow_batch_count;
	}
	// The camera's buildings: each material (its textures, its look) of
	// every pooled building in one call, from the shared buffers (objects.h;
	// a model's own look comes with its instances)
	if (!classed && camera_drawn(objects->prepared_pass) && buildings && !alpha_pass && objects->building_batch_count > 0 && objects->pool_vertex_buffer != NULL
		&& objects->pool_index_buffer != NULL && objects->pool_tangent_buffer != NULL && objects->pool_weathering_buffer != NULL)
	{
		gpu_buffer_t *vertex_buffers[4] =
		{
			objects->pool_vertex_buffer, objects->instance_buffers[objects->prepared_pass], objects->pool_tangent_buffer,
			objects->pool_weathering_buffer,
		};
		gpu_sampler_t *sampler = gpu_biased_sampler(objects->texture_bias);
		int count = objects->building_batch_count;

		gpu_pass_vertex_buffers(pass, 0, vertex_buffers, 4);
		gpu_pass_index_buffer(pass, objects->pool_index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
		for (int d = 0; d < count;)
		{
			const object_model_t *model = &objects->models[objects->draw_models[d]];
			const object_material_t *material = &model->materials[objects->draw_materials[d]];
			int end = d + 1;

			while (end < count && compare_building_materials(material, &objects->models[objects->draw_models[end]].materials[objects->draw_materials[end]]) == 0)
			{
				end++;
			}
			if (!table)
			{
				building_material_uniforms(objects, model, material, &material_uniforms);
				gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, &material_uniforms, sizeof(material_uniforms));
			}
			if (bind_material(objects, pass, d, sampler, &material_map))
			{
				gpu_draw_indexed_indirect(pass, objects->argument_buffers[objects->prepared_pass],
					(uint32_t)(sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * (size_t)d), (uint32_t)(end - d));
				draw_calls++;
			}
			d = end;
		}
		first_draw = count;
	}
	// (the camera's: nearest models first, objects_draw's order)
	bool ordered = camera_drawn(objects->prepared_pass) && objects->draw_order_ready;
	// What is bound now (models sharing an atlas, a set's props: not bound
	// again; the batches above left theirs, so none known yet)
	gpu_texture_t *bound_texture = NULL;
	gpu_sampler_t *bound_sampler = NULL;
	gpu_texture_t *bound_maps[3] = { NULL, NULL, NULL };
	// The draws of another kind left by their class, where those are known
	// for all of them (the tests below tell the same, by the model)
	// (not where the card chose the cells: nobody made them for the pass)
	const uint8_t *classes = !objects->pass_on_card[objects->prepared_pass] && objects->draw_class_capacity >= objects->draw_count
		? objects->draw_classes : NULL;
	uint8_t wanted_class = draw_class(camera_drawn(objects->prepared_pass), alpha_pass, plants, kind);

	// (with the classes' calls made above: only the draws in no class are
	// gone through, not the whole table for each call)
	const int *sequence = classed ? objects->unclassed[camera_drawn(objects->prepared_pass) ? 0 : 1] : (ordered ? objects->draw_order : NULL);
	int sequence_count = classed ? objects->unclassed_count[camera_drawn(objects->prepared_pass) ? 0 : 1] : objects->draw_count;

	for (int n = sequence != NULL ? 0 : first_draw; n < sequence_count; n++)
	{
		int d = sequence != NULL ? sequence[n] : n;

		if (d < first_draw || (classes != NULL && classes[d] != wanted_class))
		{
			continue;
		}
		// (drawn above, in its class's one call)
		if (classed && ((objects->draw_flags[d] >> class_shift) & 15u) < DRAW_CLASSES)
		{
			continue;
		}
		const object_model_t *model = &objects->models[objects->draw_models[d]];
		const object_material_t *material;

		// The impostors' draws: see draw_impostors; models no object shows
		if (objects->draw_materials[d] < 0 || !model_on_map(objects, objects->draw_models[d]))
		{
			continue;
		}
		material = &model->materials[objects->draw_materials[d]];
		if ((camera_drawn(objects->prepared_pass) ? camera_cut_out(material) : material->alpha_tested) != alpha_pass
			|| material->texture == NULL || model->plant != plants)
		{
			continue;
		}
		if (camera_drawn(objects->prepared_pass) && !plants && camera_draw_kind(objects, model, material) != kind)
		{
			continue;
		}
		// (its geometry in the shared buffers alone, and this draw not of
		// those: nothing to draw it from)
		if (model->vertex_buffer == NULL && !draw_from_pool(objects, d))
		{
			continue;
		}
		// (the still shadows a part a frame: not this one now)
		if (!draw_wanted())
		{
			if (draw_window.tell)
			{
				int level = objects->draw_levels != NULL ? objects->draw_levels[d] : 0;

				tell_draw(plants ? (alpha_pass ? "plant, cut out," : "plant") : (alpha_pass ? "mesh, cut out," : "mesh"), model->name, level,
					(level >= 1 && level <= 3 ? material->lod_index_count[level - 1] : material->index_count) / 3);
			}
			continue;
		}
		// (its arguments are of the shared buffers, for this pass: those
		// bound, once for all such draws; or of its model's own)
		if (draw_from_pool(objects, d))
		{
			if (plants && bound_model != BOUND_PLANT_POOL)
			{
				gpu_buffer_t *vertex_buffers[4] =
				{
					packed_drawn(objects) ? objects->plant_pool_packed_buffer : objects->plant_pool_vertex_buffer,
					objects->instance_buffers[objects->prepared_pass], objects->plant_pool_tangent_buffer, objects->plant_pool_data_buffer,
				};

				gpu_pass_vertex_buffers(pass, 0, vertex_buffers, 4);
				gpu_pass_index_buffer(pass, objects->plant_pool_index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
				bound_model = BOUND_PLANT_POOL;
			}
			else if (!plants && bound_model != BOUND_POOL)
			{
				gpu_buffer_t *vertex_buffers[4] =
				{
					packed_drawn(objects) ? objects->pool_packed_buffer : objects->pool_vertex_buffer,
					objects->instance_buffers[objects->prepared_pass], objects->pool_tangent_buffer, objects->pool_weathering_buffer,
				};

				gpu_pass_vertex_buffers(pass, 0, vertex_buffers, buildings ? 4 : (camera_drawn(objects->prepared_pass) ? 3 : 2));
				gpu_pass_index_buffer(pass, objects->pool_index_buffer, SDL_GPU_INDEXELEMENTSIZE_32BIT);
				bound_model = BOUND_POOL;
			}
		}
		else if (packed_drawn(objects) && model->packed_buffer == NULL)
		{
			// (the pipeline bound is the packed vertices': it has none)
			continue;
		}
		else if (bound_model != objects->draw_models[d])
		{
			gpu_buffer_t *vertex_buffers[4] =
			{
				packed_drawn(objects) ? model->packed_buffer : model->vertex_buffer, objects->instance_buffers[objects->prepared_pass],
				model->tangent_buffer, buildings ? model->weathering_buffer : model->plant_buffer,
			};

			gpu_pass_vertex_buffers(pass, 0, vertex_buffers, plants || buildings ? 4 : (camera_drawn(objects->prepared_pass) ? 3 : 2));
			gpu_pass_index_buffer(pass, model->index_buffer, model->index_size);
			bound_model = objects->draw_models[d];
		}
		if (table)
		{
			// (the texture table's: the draw's record holds what is its
			// own, what the call's draws share was pushed once, above)
		}
		else if (plants && camera_drawn(objects->prepared_pass))
		{
			// plant.vert's block and plant.frag's
			push_plant_uniforms(objects, objects->draw_models[d], material, true);
			// (the next object's draw pushes its own again)
			material_uniforms.pbr = -1;
		}
		else if (props)
		{
			// prop.frag's block: every draw its own
			prop_material_uniforms(objects, model, material, &material_uniforms);
			gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, &material_uniforms, sizeof(material_uniforms));
		}
		else if (buildings)
		{
			// building.frag's block: every draw its own
			building_material_uniforms(objects, model, material, &material_uniforms);
			gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, &material_uniforms, sizeof(material_uniforms));
		}
		else
		{
			int32_t pbr = objects->pbr_shading && material->shaded && camera_drawn(objects->prepared_pass) ? 1 : 0;
			int32_t lighting_normals = material->lighting_normals ? 1 : 0;
			float season[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

			if (material->deciduous)
			{
				deciduous_season(objects->month, season);
			}
			// (a building's cut out details: their pixels marked for the
			// temporal anti-aliasing, as the building's own are)
			season[3] = building_detail(kind, model) && camera_drawn(objects->prepared_pass) ? 1.0f : 0.0f;
			if (pbr != material_uniforms.pbr || lighting_normals != material_uniforms.lighting_normals
				|| SDL_memcmp(season, material_uniforms.weathering, sizeof(season)) != 0)
			{
				material_uniforms.pbr = pbr;
				material_uniforms.lighting_normals = lighting_normals;
				SDL_memcpy(material_uniforms.weathering, season, sizeof(season));
				gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, &material_uniforms, sizeof(material_uniforms));
			}
		}
		// (a shadow map's: plant_shadow.vert's block)
		if (plants && !camera_drawn(objects->prepared_pass))
		{
			push_plant_uniforms(objects, objects->draw_models[d], material, false);
		}
		if (camera_drawn(objects->prepared_pass) && !props && !plants && !table)
		{
			// The wind (object.vert): this model's, for this material
			float wind_uniforms[16];

			wind_block(objects, objects->draw_models[d], material, building_detail(kind, model) ? 1.0f : (material->fruit ? 2.0f : 0.0f),
				wind_uniforms);
			gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, wind_uniforms, sizeof(wind_uniforms));
		}
		// (a building's, under the TAA: sharper, its averaging softens them)
		gpu_sampler_t *sampler = camera_drawn(objects->prepared_pass) && (buildings || building_detail(kind, model))
			? gpu_biased_sampler(objects->texture_bias) : gpu.linear_repeat;
		// (a shadow map's draws read the color alone: the maps not looked at)
		gpu_texture_t *maps[3] = { NULL, NULL, NULL };

		if (camera_drawn(objects->prepared_pass))
		{
			maps[0] = material->normal_texture != NULL ? material->normal_texture : object_default_texture(OBJECT_DEFAULT_NORMAL);
			maps[1] = material->orm_texture != NULL ? material->orm_texture : object_default_texture(OBJECT_DEFAULT_ORM);
			maps[2] = material->emissive_texture != NULL ? material->emissive_texture : object_default_texture(OBJECT_DEFAULT_EMISSIVE);
		}
		// The material's group, the part of it that what is bound does not
		// hold already (models sharing an atlas, or the neutral maps): its
		// color, its maps
		bool color_changed = material->texture != bound_texture || sampler != bound_sampler;
		bool maps_changed = camera_drawn(objects->prepared_pass)
			&& (maps[0] != bound_maps[0] || maps[1] != bound_maps[1] || maps[2] != bound_maps[2] || sampler != bound_sampler);

		if (table)
		{
			// (the texture table's: nothing bound, the draw's record tells
			// its material; the call's first draw's number told below)
			if (!draw_recorded(objects, d))
			{
				continue;
			}
		}
		else if (color_changed || maps_changed)
		{
			gpu_group_t *group = material_group(objects, objects->draw_models[d], objects->draw_materials[d], sampler);
			const gpu_group_map_t *map = !camera_drawn(objects->prepared_pass) ? &material_shadow_map
				: (color_changed && maps_changed ? &material_map : (color_changed ? &material_color_map : &material_maps_map));

			if (!gpu_group_bind_mapped(pass, group, map))
			{
				continue;
			}
			bound_texture = material->texture;
			bound_sampler = sampler;
			bound_maps[0] = maps[0];
			bound_maps[1] = maps[1];
			bound_maps[2] = maps[2];
		}
		// The same material's other levels right after it, in one call:
		// all the same to the shaders
		int run = 1;

		while (n + run < sequence_count)
		{
			int next = sequence != NULL ? sequence[n + run] : n + run;

			if (next != d + run || objects->draw_models[next] != objects->draw_models[d] || objects->draw_materials[next] != objects->draw_materials[d])
			{
				break;
			}
			run++;
		}
		if (table)
		{
			gpu_pass_draw_word(pass, (uint32_t)d);
		}
		gpu_draw_indexed_indirect(pass, objects->argument_buffers[objects->prepared_pass],
			(uint32_t)(sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * (size_t)d), (uint32_t)run);
		draw_calls++;
		n += run - 1;
	}
	return draw_calls;
}

// The impostors the camera's culling picked: a square each (see impostors.h)
static int draw_impostors(const objects_t *objects, gpu_render_pass_t *pass)
{
	gpu_buffer_t *instance_buffer = objects->instance_buffers[objects->prepared_pass];
	gpu_texture_t *empty = objects->impostor_arrays[0][0] != NULL ? objects->impostor_arrays[0][0] : objects->impostor_arrays[1][0];

	if (objects->impostor_pipeline == NULL || objects->impostor_index_buffer == NULL || objects->impostor_draw_count <= 0 || empty == NULL)
	{
		return 0;
	}
	gpu_pass_pipeline(pass, objects->impostor_pipeline);
	{
		// A tint to tell them from the models (rgb, how much)
		float tint[4] = { 1.0f, 0.2f, 0.9f, objects->impostors_tinted ? 0.6f : 0.0f };

		gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, tint, sizeof(tint));
	}
	// Every impostor's atlases, by kind (a kind with none: the other's
	// arrays in its place, never read): where a material's four textures
	// are (albedo 3, normal 5, the plants' 6 and 7)
	gpu_group_set_texture(objects->impostor_group, GPU_STAGE_FRAGMENT, 0, objects->impostor_arrays[0][0] != NULL ? objects->impostor_arrays[0][0] : empty,
		gpu.linear_clamp);
	gpu_group_set_texture(objects->impostor_group, GPU_STAGE_FRAGMENT, 1, objects->impostor_arrays[0][1] != NULL ? objects->impostor_arrays[0][1] : empty,
		gpu.linear_clamp);
	gpu_group_set_texture(objects->impostor_group, GPU_STAGE_FRAGMENT, 2, objects->impostor_arrays[1][0] != NULL ? objects->impostor_arrays[1][0] : empty,
		gpu.linear_clamp);
	gpu_group_set_texture(objects->impostor_group, GPU_STAGE_FRAGMENT, 3, objects->impostor_arrays[1][1] != NULL ? objects->impostor_arrays[1][1] : empty,
		gpu.linear_clamp);
	if (!gpu_group_bind_mapped(pass, objects->impostor_group, &material_map))
	{
		return 0;
	}
	gpu_pass_vertex_buffers(pass, 0, &instance_buffer, 1);
	gpu_pass_index_buffer(pass, objects->impostor_index_buffer, SDL_GPU_INDEXELEMENTSIZE_16BIT);
	// One call for them all: each model's instances know its layer
	gpu_draw_indexed_indirect(pass, objects->argument_buffers[objects->prepared_pass],
		(uint32_t)(sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * (size_t)objects->impostor_first_draw), (uint32_t)objects->impostor_draw_count);
	return 1;
}

void objects_prepare(objects_t *objects, const camera_t *camera)
{
	frustum_t frustum = frustum_from_matrix(camera->view_projection);

	objects->drawn_instance_count = 0;
	// (once a frame: the shadow maps' draw calls since the one before)
	objects->shadow_draw_call_count = objects->shadow_draw_calls_counted;
	objects->shadow_draw_calls_counted = 0;
	if (objects->instance_count == 0 || objects->hidden)
	{
		objects->prepared_pass = -1;
		return;
	}
	objects->view_distance_meters = camera->view_distance_meters;
	objects->camera_eye = camera->eye_position;
	objects->view_center_x = camera->first_person ? camera->eye_position.x : camera->target_x;
	objects->view_center_z = camera->first_person ? camera->eye_position.z : camera->target_z;
	// Held (objects.h, cull_held): drawn from what the last cull left on
	// the GPU, while the tables it was made with stand
	if (objects->cull_held && objects->camera_cull_made && objects->gpu_tables_ready)
	{
		objects->prepared_pass = PASS_CAMERA;
		objects->drawn_instance_count = objects->camera_cull_bound;
		return;
	}
	// (the view's four corners on its far plane, for the cull)
	objects->view_corners_given = true;
	for (int corner = 0; corner < 4; corner++)
	{
		vec4_t far_corner = mat4_transform(camera->inverse_view_projection,
			(vec4_t){ (corner & 1) != 0 ? 1.0f : -1.0f, (corner & 2) != 0 ? 1.0f : -1.0f, 1.0f, 1.0f });

		if (SDL_fabsf(far_corner.w) < 1e-12f)
		{
			objects->view_corners_given = false;
			break;
		}
		objects->view_corners[corner][0] = far_corner.x / far_corner.w;
		objects->view_corners[corner][1] = far_corner.y / far_corner.w;
		objects->view_corners[corner][2] = far_corner.z / far_corner.w;
		objects->view_corners[corner][3] = 1.0f;
	}
	cull_pass(objects, PASS_CAMERA, &frustum, camera->eye_position);
	objects->camera_cull_made = objects->prepared_pass == PASS_CAMERA;
	objects->camera_cull_bound = objects->drawn_instance_count;
}

// Whether there is water anywhere under a circle of the map (by the water's
// tiles, as cell_dry: coarse, never dry where it is wet). True where the
// water is not known
static bool water_under_circle(const objects_t *objects, float x, float z, float radius)
{
	const water_t *water = objects->dry_water;
	float tile_meters;
	float reach;
	int32_t first_x;
	int32_t first_y;
	int32_t last_x;
	int32_t last_y;

	if (water == NULL || water->tile_state == NULL || water->tile_total_depth == NULL || water->tiles_per_side <= 0)
	{
		return true;
	}
	tile_meters = (float)WATER_TILE_SIZE * water->cell_size_meters;
	reach = radius + 2.0f * water->cell_size_meters;
	first_x = clamp_int(floor_to_int((x - reach) / tile_meters), 0, water->tiles_per_side - 1);
	first_y = clamp_int(floor_to_int((z - reach) / tile_meters), 0, water->tiles_per_side - 1);
	last_x = clamp_int(floor_to_int((x + reach) / tile_meters), 0, water->tiles_per_side - 1);
	last_y = clamp_int(floor_to_int((z + reach) / tile_meters), 0, water->tiles_per_side - 1);
	for (int32_t y = first_y; y <= last_y; y++)
	{
		for (int32_t tile_x = first_x; tile_x <= last_x; tile_x++)
		{
			int32_t tile = y * water->tiles_per_side + tile_x;

			if (water->tile_state[tile] != WATER_TILE_DRY || water->tile_total_depth[tile] > 0)
			{
				return true;
			}
		}
	}
	return false;
}

// An object near the camera's eye (find_shell_models' visit): its model's
// shells are drawn if it is within their reach of the eye, as
// prop_shell.vert has it, and stands where there is water
typedef struct
{
	float reach_meters;
	int found;
} shell_search_t;

static bool visit_for_shells(const objects_t *objects, int index, void *user)
{
	shell_search_t *search = user;
	const object_instance_t *object = &objects->instances[index];
	int model_index = objects->types.types[object->type].model;
	float height = (object->state & OBJECT_STATE_FREE) != 0 ? object->y : object->ground_height + object->lift_meters;
	float dx = object->x - objects->camera_eye.x;
	float dy = height - objects->camera_eye.y;
	float dz = object->z - objects->camera_eye.z;
	float reach = search->reach_meters + object->scale * 2.0f;
	float radius;

	if ((object->state & OBJECT_STATE_DEAD) != 0 || model_index < 0 || model_index >= objects->shell_model_capacity
		|| objects->shell_models[model_index] != 0 || dx * dx + dy * dy + dz * dz > reach * reach)
	{
		return true;
	}
	// (its sphere on the ground, objects_cull.comp's row of the model)
	radius = objects->model_table != NULL && model_index < objects->model_table_count
		? objects->model_table[MODEL_FLOATS * model_index + 7] * object->scale : 4.0f * object->scale;
	if (water_under_circle(objects, object->x, object->z, radius))
	{
		objects->shell_models[model_index] = 1;
		search->found++;
	}
	return true;
}

// The models whose shells of moss are drawn this frame (objects.h,
// shell_models): by the objects round the camera's eye, a few cells of the
// grid. Before this every prop in view went through the vertex shader once
// a layer, to be put out of view there or cut out pixel by pixel: 12
// million triangles a frame for nothing, in a scene with no water
static void find_shell_models(objects_t *objects, float reach_meters)
{
	shell_search_t search = { reach_meters, 0 };

	objects->shell_model_count = 0;
	if (objects->shell_model_capacity < objects->model_count)
	{
		uint8_t *grown = SDL_realloc(objects->shell_models, (size_t)objects->model_count);

		if (grown == NULL)
		{
			return;
		}
		objects->shell_models = grown;
		objects->shell_model_capacity = objects->model_count;
	}
	if (objects->shell_models == NULL)
	{
		return;
	}
	SDL_memset(objects->shell_models, 0, (size_t)objects->shell_model_capacity);
	// (the shader's reach is from the object's origin by twice its size)
	objects_visit_circle(objects, objects->camera_eye.x, objects->camera_eye.z, reach_meters + 16.0f, visit_for_shells, &search);
	objects->shell_model_count = search.found;
}

// The moss under water's shells (prop_shell.vert): over every weathered
// prop drawn at its finest level of detail (the near ones; the shader puts
// those past the shells' distance out of view), a draw a layer
static int draw_moss_shells(const objects_t *objects, gpu_render_pass_t *pass, const render_settings_t *settings, float time_seconds)
{
	int draw_calls = 0;
	int layers = SDL_min(settings->moss_shells, 32);
	material_uniforms_t material_uniforms;

	SDL_zero(material_uniforms);
	SDL_memcpy(material_uniforms.highlight_parameters, objects->highlight_uniform, sizeof(material_uniforms.highlight_parameters));
	for (int d = 0; d < objects->draw_count; d++)
	{
		const object_model_t *model;
		const object_material_t *material;

		if (objects->draw_materials[d] < 0 || objects->draw_levels[d] != 0 || !model_on_map(objects, objects->draw_models[d]))
		{
			continue;
		}
		// (none of its objects stands in water near the eye: find_shell_models)
		if (objects->shell_models == NULL || objects->draw_models[d] >= objects->shell_model_capacity
			|| objects->shell_models[objects->draw_models[d]] == 0)
		{
			continue;
		}
		// (where the card chose the cells: by the camera's models in view
		// as they were last walked, a few frames ago, objects.h. A prop
		// that has just come into view gets its shells those frames late)
		if (objects->camera_seen_valid && objects->draw_models[d] < objects->model_in_view_capacity[PASS_CAMERA]
			&& objects->model_in_view[PASS_CAMERA][objects->draw_models[d]] == 0)
		{
			continue;
		}
		model = &objects->models[objects->draw_models[d]];
		material = &model->materials[objects->draw_materials[d]];
		if (material->alpha_tested || material->texture == NULL || model->plant || !material->weathered
			|| !prop_material(objects, model, material))
		{
			continue;
		}
		{
			// (of the shared buffers or its model's own, as its arguments
			// are: draw_from_pool)
			bool from_pool = draw_from_pool(objects, d);

			bool packed = packed_drawn(objects);

			if (!from_pool && (packed ? model->packed_buffer : model->vertex_buffer) == NULL)
			{
				continue;
			}
			gpu_buffer_t *vertex_buffers[3] =
			{
				from_pool ? (packed ? objects->pool_packed_buffer : objects->pool_vertex_buffer) : (packed ? model->packed_buffer : model->vertex_buffer),
				objects->instance_buffers[objects->prepared_pass], from_pool ? objects->pool_tangent_buffer : model->tangent_buffer,
			};

			if (!bind_material(objects, pass, d, gpu.linear_repeat, &material_map))
			{
				continue;
			}
			gpu_pass_vertex_buffers(pass, 0, vertex_buffers, 3);
			gpu_pass_index_buffer(pass, from_pool ? objects->pool_index_buffer : model->index_buffer,
				from_pool ? SDL_GPU_INDEXELEMENTSIZE_32BIT : model->index_size);
		}
		prop_material_uniforms(objects, model, material, &material_uniforms);
		gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, &material_uniforms, sizeof(material_uniforms));
		for (int layer = 1; layer <= layers; layer++)
		{
			float shell[4] =
			{
				(float)layer / (float)layers, SDL_max(settings->moss_shell_meters, 0.001f), settings->moss_shell_distance_meters,
				SDL_fmodf(time_seconds, 3600.0f),
			};

			gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, shell, sizeof(shell));
			gpu_draw_indexed_indirect(pass, objects->argument_buffers[objects->prepared_pass],
				(uint32_t)(sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * (size_t)d), 1);
			draw_calls++;
		}
	}
	return draw_calls;
}

// A plant type's material: its foliage (cut_out) or its wood; NULL if it
// is no plant or has no such material
static const object_material_t *plant_material(const objects_t *objects, int type, bool cut_out, int *model_out)
{
	const object_model_t *model;
	const object_material_t *material = NULL;
	int model_index;

	if (type < 0 || type >= objects->types.type_count)
	{
		return NULL;
	}
	model_index = objects->types.types[type].model;
	if (model_index < 0 || model_index >= objects->model_count || !objects->models[model_index].plant)
	{
		return NULL;
	}
	model = &objects->models[model_index];
	// (the foliage: the first cut out that is no fruit; the wood: the bark,
	// which is not solid as the trunk is, else the first not cut out)
	for (int k = 0; k < model->material_count && material == NULL; k++)
	{
		if (model->materials[k].alpha_tested == cut_out && model->materials[k].texture != NULL && !model->materials[k].fruit
			&& !model->materials[k].snow_cover && (cut_out || !model->materials[k].solid))
		{
			material = &model->materials[k];
		}
	}
	for (int k = 0; k < model->material_count && material == NULL; k++)
	{
		if (model->materials[k].alpha_tested == cut_out && model->materials[k].texture != NULL && !model->materials[k].snow_cover)
		{
			material = &model->materials[k];
		}
	}
	*model_out = model_index;
	return material;
}

gpu_texture_t *objects_plant_material_texture(objects_t *objects, int type, bool cut_out)
{
	int model_index;
	const object_material_t *material = plant_material(objects, type, cut_out, &model_index);

	// (the caller keeps the pointer: the texture is never changed for a
	// larger or a smaller one from now on, and is whole. Made whole just
	// now, it is another texture: the models are pointed at it by
	// objects_stream_textures, and the caller gets it)
	return material != NULL ? object_texture_cache_pin(&objects->textures, material->texture) : NULL;
}

bool objects_bind_plant_material(const objects_t *objects, gpu_render_pass_t *pass, int type, bool cut_out, bool camera)
{
	int model_index = -1;
	const object_material_t *material = plant_material(objects, type, cut_out, &model_index);

	if (material == NULL)
	{
		return false;
	}
	// (drawn by someone else, a house's climbers: none of its own objects
	// may be near, and its textures are wanted whole all the same)
	if (model_index >= 0 && model_index < objects->textures_whole_wanted_capacity)
	{
		objects->textures_whole_wanted[model_index] |= 4u;
	}
	push_plant_uniforms(objects, model_index, material, camera);
	make_group_maps();
	// (its color and its maps where the plants' shaders have them, or its
	// color alone for a shadow map: see material_map)
	return gpu_group_bind_mapped(pass, material_group(objects, model_index, (int)(material - objects->models[model_index].materials), gpu.linear_repeat),
		camera ? &material_map : &material_shadow_map);
}


// A part of the camera's objects told apart by the console's gpu_times
// (gpu_timer.h): its time and its counts begun and ended round its draws.
// The camera's own alone: the mirror's are not told apart
static void part_begin(const objects_t *objects, gpu_pass_t part)
{
	if (objects->prepared_pass == PASS_CAMERA)
	{
		gpu_timer_mark_begin(part);
		gpu_timer_count_begin(part);
	}
}

static void part_end(const objects_t *objects, gpu_pass_t part)
{
	if (objects->prepared_pass == PASS_CAMERA)
	{
		gpu_timer_count_end(part);
		gpu_timer_mark_end(part);
	}
}

// The plants' leaves: lit and cut out, or (after their depth, the
// leaves' prepass) lit only where they are the nearest; or their depth
// alone (the console's render_skip plant_light)
static void draw_plant_leaves(objects_t *objects, gpu_render_pass_t *pass, bool timed, bool plants_unlit, bool after_depth)
{
	if (objects->plant_alpha_pipeline == NULL)
	{
		return;
	}
	if (timed)
	{
		gpu_timer_mark_begin(GPU_PASS_PLANT_LEAVES);
		gpu_timer_count_begin(GPU_PASS_PLANT_LEAVES);
	}
	gpu_pass_pipeline(pass, plants_unlit ? camera_pipeline(objects, objects->plant_depth_pipelines[1], OBJECTS_PACKED_PLANTS_DEPTH_ALPHA)
		: (after_depth ? camera_pipeline(objects, objects->plant_leaves_lit_pipeline, OBJECTS_PACKED_PLANTS_LEAVES_LIT)
			: camera_pipeline(objects, objects->plant_alpha_pipeline, OBJECTS_PACKED_PLANTS_ALPHA)));
	objects->draw_call_count += draw_models(objects, pass, true, DRAW_PLANTS);
	if (timed)
	{
		gpu_timer_count_end(GPU_PASS_PLANT_LEAVES);
		gpu_timer_mark_end(GPU_PASS_PLANT_LEAVES);
	}
}

void objects_draw(objects_t *objects, gpu_render_pass_t *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, gpu_texture_t *variation_texture, float time_seconds)
{
	gpu_texture_t *cloud_shadows = clouds_shadow_texture();
	gpu_group_t *scene;

	objects->use_subgroups = settings->gpu_subgroups;
	// The buildings' look, as the settings have it now (live)
	objects->look[0] = settings->roof_lightness;
	objects->look[1] = settings->roof_fade;
	objects->look[2] = settings->roof_warmth;
	objects->look[3] = settings->roof_patches;
	objects->look[4] = settings->roof_runs;
	objects->look[5] = settings->roof_mended;
	objects->look[6] = settings->wood_dulled;
	objects->look[7] = 0.0f;

	objects->texture_bias = settings->taa ? SDL_clamp(settings->taa_mip_bias, -3.0f, 0.0f) : 0.0f;
	objects->pbr_shading = settings->pbr_shading;
	objects->draw_call_count = 0;
	refresh_models_used(objects);
	if (!camera_drawn(objects->prepared_pass)
		|| (objects->prepared_pass == PASS_MIRROR ? objects->mirror_instance_bound : objects->drawn_instance_count) == 0)
	{
		return;
	}
	objects->highlight_uniform[0] = objects->highlight_color[0];
	objects->highlight_uniform[1] = objects->highlight_color[1];
	objects->highlight_uniform[2] = objects->highlight_color[2];
	objects->highlight_uniform[3] = time_seconds;
	{
		float strength = SDL_clamp(settings->plant_wind_strength, 0.0f, 1.0f);
		float direction = settings->plant_wind_direction_degrees * SDL_PI_F / 180.0f;
		float spacing = SDL_max(settings->plant_wind_gust_meters, 1.0f);

		objects->wind_uniform[0] = SDL_cosf(direction);
		objects->wind_uniform[1] = SDL_sinf(direction);
		objects->wind_uniform[2] = strength;
		// The clock kept small (the shaders' floats)
		objects->wind_uniform[3] = SDL_fmodf(time_seconds, 3600.0f);
		objects->wind_uniform[4] = 2.0f * SDL_PI_F / spacing;
		// The gusts roll faster in a stronger wind
		objects->wind_uniform[5] = 2.0f + 10.0f * strength;
		objects->wind_uniform[6] = 0.0f;
		objects->wind_uniform[7] = 0.0f;
	}
	// What all of them read of the scene, bound once: it stays through the
	// pipelines below (scene_group.h; the vertex stage's for the plants' and
	// the impostors' shaders, sky_vertex.glsl)
	make_group_maps();
	grow_material_groups(objects);
	scene = scene_group(objects->prepared_pass == PASS_MIRROR ? SCENE_VIEW_MIRROR : SCENE_VIEW_CAMERA);
	shadow_map_fill_scene_group(scene, shadow, near_shadow);
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_VARIATION, variation_texture, gpu.linear_repeat);
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_CLOUD_SHADOW, cloud_shadows != NULL ? cloud_shadows : variation_texture,
		gpu.linear_repeat);
	scene_ground_fill_scene_group(scene);
	lights_fill_scene_group(scene);
	if (!gpu_group_bind_mapped(pass, scene, &scene_map))
	{
		return;
	}
	// Near first (by each model's nearest visible cell), and the big
	// ones that hide most first of all: the buildings, then the rest
	// (neither where the card chose the cells: it orders the draws, and
	// draw_models tells a draw's kind by its model)
	objects->draw_order_ready = !objects->pass_on_card[objects->prepared_pass] && order_draws(objects);
	if (!objects->pass_on_card[objects->prepared_pass])
	{
		classify_draws(objects);
	}
	bool others = (objects->draw_skip & OBJECTS_SKIP_OTHERS) == 0;
	bool plants = (objects->draw_skip & OBJECTS_SKIP_PLANTS) == 0;

	// (their lighting left out, to see what it costs: the depth alone, by
	// the shader that only cuts them out)
	bool plants_unlit = (objects->draw_skip & OBJECTS_SKIP_PLANT_LIGHT) != 0 && objects->plant_depth_pipelines[0] != NULL
		&& objects->plant_depth_pipelines[1] != NULL;

	if (objects->building_pipeline != NULL && others)
	{
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->building_pipeline, OBJECTS_PACKED_BUILDINGS));
		part_begin(objects, GPU_PASS_BUILDINGS);
		objects->draw_call_count += draw_models(objects, pass, false, DRAW_BUILDINGS);
		part_end(objects, GPU_PASS_BUILDINGS);
	}
	if (others)
	{
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->pipeline, OBJECTS_PACKED_OTHERS));
		part_begin(objects, GPU_PASS_OTHERS);
		objects->draw_call_count += draw_models(objects, pass, false, DRAW_OTHERS);
		part_end(objects, GPU_PASS_OTHERS);
	}
	if (objects->prop_pipeline != NULL && others)
	{
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->prop_pipeline, OBJECTS_PACKED_PROPS));
		part_begin(objects, GPU_PASS_PROPS);
		objects->draw_call_count += draw_models(objects, pass, false, DRAW_PROPS);
		part_end(objects, GPU_PASS_PROPS);
	}
	if (objects->rock_pipeline != NULL && others)
	{
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->rock_pipeline, OBJECTS_PACKED_ROCKS));
		part_begin(objects, GPU_PASS_ROCKS);
		objects->draw_call_count += draw_models(objects, pass, false, DRAW_ROCKS);
		part_end(objects, GPU_PASS_ROCKS);
	}
	// (not in the mirror: they are under the water)
	if (objects->prop_shell_pipeline != NULL && objects->prepared_pass == PASS_CAMERA && others && settings->moss_shells > 0
		&& settings->moss_shell_distance_meters > 0.0f && !objects->no_water_near)
	{
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->prop_shell_pipeline, OBJECTS_PACKED_MOSS_SHELLS));
		find_shell_models(objects, settings->moss_shell_distance_meters);
		if (objects->shell_model_count > 0)
		{
			part_begin(objects, GPU_PASS_MOSS_SHELLS);
			objects->draw_call_count += draw_moss_shells(objects, pass, settings, time_seconds);
			part_end(objects, GPU_PASS_MOSS_SHELLS);
		}
	}
	// (the camera's: the card's time for the plants' bark, their leaves
	// and the impostors, each told by the console's gpu_times apart from
	// the rest of the objects)
	bool timed = objects->prepared_pass == PASS_CAMERA;
	// The leaves' depth first, alone (objects.leaves_prepass: the camera's,
	// without multisampling): then they are lit only where they are the
	// nearest, each pixel once, not once a leaf over it; and the bark,
	// drawn after it, is left out where they hide it before it is shaded
	bool leaves_prepass = objects->leaves_prepass && timed && plants && !plants_unlit && gpu.scene_samples <= 1
		&& objects->plant_depth_pipelines[1] != NULL && objects->plant_leaves_lit_pipeline != NULL && objects->plant_alpha_pipeline != NULL;
	// (without it: the leaves drawn before the bark, objects.leaves_before_bark,
	// so the bark they hide is left out before it is shaded, their own
	// overdraw as it was)
	bool leaves_first = objects->leaves_before_bark && plants && !leaves_prepass;

	if (leaves_prepass)
	{
		gpu_timer_mark_begin(GPU_PASS_PLANT_LEAVES_DEPTH);
		gpu_timer_count_begin(GPU_PASS_PLANT_LEAVES_DEPTH);
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->plant_depth_pipelines[1], OBJECTS_PACKED_PLANTS_DEPTH_ALPHA));
		objects->draw_call_count += draw_models(objects, pass, true, DRAW_PLANTS);
		gpu_timer_count_end(GPU_PASS_PLANT_LEAVES_DEPTH);
		gpu_timer_mark_end(GPU_PASS_PLANT_LEAVES_DEPTH);
	}
	if (leaves_first)
	{
		draw_plant_leaves(objects, pass, timed, plants_unlit, false);
	}
	if (objects->plant_pipeline != NULL && plants)
	{
		if (timed)
		{
			gpu_timer_mark_begin(GPU_PASS_PLANT_BARK);
			gpu_timer_count_begin(GPU_PASS_PLANT_BARK);
		}
		gpu_pass_pipeline(pass, plants_unlit ? camera_pipeline(objects, objects->plant_depth_pipelines[0], OBJECTS_PACKED_PLANTS_DEPTH)
			: camera_pipeline(objects, objects->plant_pipeline, OBJECTS_PACKED_PLANTS));
		objects->draw_call_count += draw_models(objects, pass, false, DRAW_PLANTS);
		if (timed)
		{
			gpu_timer_count_end(GPU_PASS_PLANT_BARK);
			gpu_timer_mark_end(GPU_PASS_PLANT_BARK);
		}
	}
	if (others)
	{
		part_begin(objects, GPU_PASS_OTHERS_CUT_OUT);
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->alpha_pipeline, OBJECTS_PACKED_OTHERS_ALPHA));
		objects->draw_call_count += draw_models(objects, pass, true, DRAW_OTHERS);
		if (objects->alpha_culled_pipeline != NULL)
		{
			gpu_pass_pipeline(pass, camera_pipeline(objects, objects->alpha_culled_pipeline, OBJECTS_PACKED_OTHERS_ALPHA_CULLED));
			objects->draw_call_count += draw_models(objects, pass, true, DRAW_CUT_OUT_ONE_SIDED);
		}
		part_end(objects, GPU_PASS_OTHERS_CUT_OUT);
	}
	if (plants && !leaves_first)
	{
		draw_plant_leaves(objects, pass, timed, plants_unlit, leaves_prepass);
	}
	if ((objects->draw_skip & OBJECTS_SKIP_IMPOSTORS) == 0)
	{
		if (timed)
		{
			gpu_timer_mark_begin(GPU_PASS_IMPOSTORS);
			gpu_timer_count_begin(GPU_PASS_IMPOSTORS);
		}
		objects->draw_call_count += draw_impostors(objects, pass);
		if (timed)
		{
			gpu_timer_count_end(GPU_PASS_IMPOSTORS);
			gpu_timer_mark_end(GPU_PASS_IMPOSTORS);
		}
	}
}

bool objects_prepare_mirror(objects_t *objects, const camera_t *mirrored, float detail, bool impostors_only)
{
	frustum_t frustum = frustum_from_matrix(mirrored->view_projection);
	int prepared = objects->prepared_pass;

	objects->mirror_prepared = false;
	objects->mirror_instance_bound = 0;
	if (objects->instance_count == 0 || objects->hidden)
	{
		return false;
	}
	objects->mirror_detail = detail;
	objects->mirror_impostors_only = impostors_only;
	cull_pass(objects, PASS_MIRROR, &frustum, mirrored->eye_position);
	objects->mirror_prepared = objects->prepared_pass == PASS_MIRROR;
	// (the camera's stays the pass prepared: its draw comes later)
	objects->prepared_pass = prepared;
	return objects->mirror_prepared;
}

int objects_draw_mirror(objects_t *objects, gpu_render_pass_t *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, gpu_texture_t *variation_texture, float time_seconds)
{
	int prepared = objects->prepared_pass;
	int draw_calls = objects->draw_call_count;
	int mirror_draw_calls;

	if (!objects->mirror_prepared)
	{
		return 0;
	}
	objects->prepared_pass = PASS_MIRROR;
	objects_draw(objects, pass, settings, shadow, near_shadow, variation_texture, time_seconds);
	mirror_draw_calls = objects->draw_call_count;
	objects->prepared_pass = prepared;
	objects->draw_call_count = draw_calls;
	return mirror_draw_calls;
}

void objects_prepare_shadow(objects_t *objects, const shadow_map_t *shadow, const camera_t *camera)
{
	frustum_t frustum = frustum_from_matrix(shadow->light_view_projection);
	int drawn = objects->drawn_instance_count;

	if (objects->instance_count == 0 || objects->hidden)
	{
		objects->prepared_pass = -1;
		return;
	}
	if (camera != NULL)
	{
		cull_pass(objects, PASS_NEAR_SHADOW, &frustum, camera->eye_position);
	}
	else
	{
		// (the light's box: the whole map, or a square of it round the
		// camera with all that may shade it)
		// (the eye: for what is far enough to cast its impostor's shadow)
		cull_pass(objects, PASS_FAR_SHADOW, &frustum, objects->far_shadow_eye);
	}
	// The statistics are about what the camera sees
	objects->drawn_instance_count = drawn;
}

void objects_prepare_shadow_layer(objects_t *objects, const shadow_map_t *shadow, const camera_t *camera, objects_shadow_layer_t layer)
{
	objects->shadow_free_filter = layer;
	objects_prepare_shadow(objects, shadow, camera);
	objects->shadow_free_filter = OBJECTS_SHADOW_ALL;
}

void objects_prepare_sky_occlusion(objects_t *objects, const shadow_map_t *shadow, float least_height)
{
	// (the far shadow map's own are not the sky's: its plants as their
	// impostors, a flat picture through a crown's middle, where the sky's
	// layers in the air want the crown itself; and its debugging's none)
	float impostor_meters = objects->far_shadow_impostor_meters;
	bool no_plants = objects->far_shadow_no_plants;

	objects->far_shadow_impostor_meters = -1.0f;
	objects->far_shadow_no_plants = false;
	objects->far_shadow_least_height = SDL_max(least_height, 0.0f);
	objects_prepare_shadow(objects, shadow, NULL);
	objects->far_shadow_least_height = 0.0f;
	objects->far_shadow_impostor_meters = impostor_meters;
	objects->far_shadow_no_plants = no_plants;
}

bool objects_prepare_shadow_still(objects_t *objects, const shadow_map_t *shadow, const camera_t *camera)
{
	frustum_t frustum = frustum_from_matrix(shadow->light_view_projection);
	int drawn = objects->drawn_instance_count;
	bool prepared;

	// (no objects: nothing to draw of them, and that is prepared)
	if (objects->instance_count == 0 || objects->hidden || camera == NULL)
	{
		objects->prepared_pass = -1;
		return true;
	}
	objects->shadow_free_filter = OBJECTS_SHADOW_STILL;
	cull_pass(objects, PASS_NEAR_STILL, &frustum, camera->eye_position);
	objects->shadow_free_filter = OBJECTS_SHADOW_ALL;
	objects->drawn_instance_count = drawn;
	prepared = objects->prepared_pass == PASS_NEAR_STILL;
	// (drawn later, a part at a time: objects_render_shadow_still)
	objects->prepared_pass = -1;
	return prepared;
}

uint32_t objects_shadow_still_serial(const objects_t *objects)
{
	return objects->tables_serial;
}

int objects_render_shadow_still(objects_t *objects, gpu_render_pass_t *pass, int first, int count)
{
	int total;

	if (!objects->gpu_tables_ready || objects->instance_buffers[PASS_NEAR_STILL] == NULL || objects->argument_buffers[PASS_NEAR_STILL] == NULL
		|| objects->instance_count == 0 || objects->hidden)
	{
		return 0;
	}
	objects->prepared_pass = PASS_NEAR_STILL;
	draw_window.on = true;
	draw_window.first = first;
	draw_window.count = count;
	draw_window.next = 0;
	draw_window.kinds = 1;
	objects_render_shadow(objects, pass);
	total = draw_window.next;
	draw_window.on = false;
	draw_window.kinds = 0;
	return total;
}

bool objects_prepare_shadow_far(objects_t *objects, const shadow_map_t *shadow)
{
	bool prepared;

	if (objects->instance_count == 0 || objects->hidden)
	{
		objects->prepared_pass = -1;
		return true;
	}
	objects_prepare_shadow(objects, shadow, NULL);
	prepared = objects->prepared_pass == PASS_FAR_SHADOW;
	// (drawn later, a part at a time: objects_render_shadow_far)
	objects->prepared_pass = -1;
	return prepared;
}

int objects_render_shadow_far(objects_t *objects, gpu_render_pass_t *pass, int first, int count)
{
	int total;

	if (!objects->gpu_tables_ready || objects->instance_buffers[PASS_FAR_SHADOW] == NULL || objects->argument_buffers[PASS_FAR_SHADOW] == NULL
		|| objects->instance_count == 0 || objects->hidden)
	{
		return 0;
	}
	// (asked to tell them, the console's farshadow: once, none made)
	if (objects->far_shadow_tell && first == 0)
	{
		objects->far_shadow_tell = false;
		objects->prepared_pass = PASS_FAR_SHADOW;
		draw_window.on = false;
		draw_window.tell = true;
		draw_window.kinds = 0;
		SDL_Log("The far shadow map's draws, as they are made (their instances are the GPU's to know):");
		objects_render_shadow(objects, pass);
		SDL_Log("  %d draws in all", draw_window.next);
		draw_window.tell = false;
	}
	objects->prepared_pass = PASS_FAR_SHADOW;
	draw_window.on = true;
	draw_window.first = first;
	draw_window.count = count;
	draw_window.next = 0;
	draw_window.kinds = 0;
	objects_render_shadow(objects, pass);
	total = draw_window.next;
	draw_window.on = false;
	return total;
}

int objects_render_shadow_still_plants(objects_t *objects, gpu_render_pass_t *pass)
{
	int total;

	if (!objects->gpu_tables_ready || objects->instance_buffers[PASS_NEAR_STILL] == NULL || objects->argument_buffers[PASS_NEAR_STILL] == NULL
		|| objects->instance_count == 0 || objects->hidden)
	{
		return 0;
	}
	objects->prepared_pass = PASS_NEAR_STILL;
	draw_window.on = false;
	draw_window.kinds = 2;
	objects_render_shadow(objects, pass);
	total = draw_window.next;
	draw_window.kinds = 0;
	return total;
}

void objects_render_shadow(objects_t *objects, gpu_render_pass_t *pass)
{
	if (objects->prepared_pass <= PASS_CAMERA || camera_drawn(objects->prepared_pass))
	{
		return;
	}
	// (all of them, unless a window was set: objects_render_shadow_still)
	draw_window.next = 0;
	int draw_calls = 0;

	refresh_models_used(objects);
	if (!objects->pass_on_card[objects->prepared_pass])
	{
		classify_draws(objects);
	}
	make_group_maps();
	grow_material_groups(objects);
	if (draw_window.kinds != 2)
	{
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->shadow_pipeline, OBJECTS_PACKED_SHADOWS));
		draw_calls += draw_models(objects, pass, false, DRAW_OTHERS);
		draw_calls += draw_models(objects, pass, true, DRAW_OTHERS);
	}
	if (objects->plant_shadow_pipeline != NULL && draw_window.kinds != 1)
	{
		gpu_pass_pipeline(pass, camera_pipeline(objects, objects->plant_shadow_pipeline, OBJECTS_PACKED_PLANT_SHADOWS));
		draw_calls += draw_models(objects, pass, false, DRAW_PLANTS);
		draw_calls += draw_models(objects, pass, true, DRAW_PLANTS);
	}
	// The far map's plants told apart as impostors: their pictures from the
	// sun's side, one call for them all
	if (objects->prepared_pass == PASS_FAR_SHADOW && objects->far_shadow_impostors_drawn)
	{
		gpu_buffer_t *instance_buffer = objects->instance_buffers[PASS_FAR_SHADOW];
		gpu_texture_t *plants = objects->impostor_arrays[1][0];
		// (a draw a model, for the window: those wanted are next to each
		// other)
		int first_wanted = -1;
		int wanted = 0;

		for (int i = 0; i < objects->impostor_draw_count; i++)
		{
			if (draw_wanted())
			{
				first_wanted = first_wanted < 0 ? i : first_wanted;
				wanted++;
			}
			tell_draw("impostors of", objects->models[objects->draw_models[objects->impostor_first_draw + i]].name, 0, 2);
		}
		if (wanted > 0)
		{
			// (impostor_shadow.frag's two atlases, 0 and 1: the hemisphere's
			// grids', the plants' again where there are none, and the plants')
			gpu_group_set_texture(objects->impostor_shadow_group, GPU_STAGE_FRAGMENT, 0,
				objects->impostor_arrays[0][0] != NULL ? objects->impostor_arrays[0][0] : plants, gpu.linear_clamp);
			gpu_group_set_texture(objects->impostor_shadow_group, GPU_STAGE_FRAGMENT, 1, plants, gpu.linear_clamp);
			gpu_pass_pipeline(pass, objects->impostor_shadow_pipeline);
			if (gpu_group_bind(pass, objects->impostor_shadow_group))
			{
				gpu_pass_vertex_buffers(pass, 0, &instance_buffer, 1);
				gpu_pass_index_buffer(pass, objects->impostor_index_buffer, SDL_GPU_INDEXELEMENTSIZE_16BIT);
				gpu_draw_indexed_indirect(pass, objects->argument_buffers[PASS_FAR_SHADOW],
					(uint32_t)(sizeof(uint32_t) * DRAW_ARGUMENT_WORDS * (size_t)(objects->impostor_first_draw + first_wanted)), (uint32_t)wanted);
				draw_calls++;
			}
		}
	}
	frame_profile_count(FRAME_SHADOW_DRAW_CALLS, draw_calls);
	objects->shadow_draw_calls_counted += draw_calls;
	objects->prepared_pass = -1;
}

int objects_instance_model(const objects_t *objects, const object_instance_t *instance)
{
	const object_type_t *type = &objects->types.types[instance->type];

	if ((instance->state & (OBJECT_STATE_HIDDEN | OBJECT_STATE_DEAD)) != 0)
	{
		return -1;
	}
	if (instance->damage == OBJECT_DAMAGE_DESTROYED)
	{
		return type->destroyed_model;
	}
	if (instance->damage == OBJECT_DAMAGE_DAMAGED && type->damaged_model >= 0)
	{
		return type->damaged_model;
	}
	return type->model;
}

void objects_update_rotation(object_instance_t *instance)
{
	// Turned by its yaw around Y; laid down by tipping it around the
	// horizontal axis across flatten_yaw, so its top goes that way
	float half_yaw = 0.5f * instance->yaw_radians;
	float yaw[4] = { 0.0f, SDL_sinf(half_yaw), 0.0f, SDL_cosf(half_yaw) };

	if (instance->flatten <= 0.0f)
	{
		SDL_memcpy(instance->rotation, yaw, sizeof(yaw));
		return;
	}
	{
		// Tipping towards direction (sin d, 0, cos d): around the axis
		// (cos d, 0, -sin d) by the tip angle (up to about 80 degrees)
		float angle = SDL_min(instance->flatten, 1.0f) * 1.4f;
		float axis_x = SDL_cosf(instance->flatten_yaw);
		float axis_z = -SDL_sinf(instance->flatten_yaw);
		float half_sine = SDL_sinf(0.5f * angle);
		float tip[4] = { axis_x * half_sine, 0.0f, axis_z * half_sine, SDL_cosf(0.5f * angle) };

		// rotation = tip * yaw (the yaw first, then the tip)
		instance->rotation[0] = tip[3] * yaw[0] + tip[0] * yaw[3] + tip[1] * yaw[2] - tip[2] * yaw[1];
		instance->rotation[1] = tip[3] * yaw[1] - tip[0] * yaw[2] + tip[1] * yaw[3] + tip[2] * yaw[0];
		instance->rotation[2] = tip[3] * yaw[2] + tip[0] * yaw[1] - tip[1] * yaw[0] + tip[2] * yaw[3];
		instance->rotation[3] = tip[3] * yaw[3] - tip[0] * yaw[0] - tip[1] * yaw[1] - tip[2] * yaw[2];
	}
}

void objects_set_free(objects_t *objects, int instance_index, bool free)
{
	object_instance_t *instance = &objects->instances[instance_index];
	bool is_free = (instance->state & OBJECT_STATE_FREE) != 0;

	if (is_free == free)
	{
		return;
	}
	if (free)
	{
		instance->y = objects_instance_base_y(instance);
		instance->state |= OBJECT_STATE_FREE;
		// (left where it is in the list, a stray: not the whole map sorted
		// again for a barrel the water took)
		add_stray(objects, instance_index);
		note_change(objects, instance_index, OBJECT_CHANGE_FREED);
	}
	else
	{
		instance->state &= (uint8_t)~OBJECT_STATE_FREE;
		objects->grid_dirty = true;
	}
	objects_touch(objects, instance_index);
	mark_shadows_dirty(objects, instance->type);
}

void objects_set_awake(objects_t *objects, int instance_index, bool awake)
{
	object_instance_t *instance = &objects->instances[instance_index];

	if (((instance->state & OBJECT_STATE_AWAKE) != 0) == awake)
	{
		return;
	}
	instance->state = (uint8_t)(awake ? instance->state | OBJECT_STATE_AWAKE : instance->state & ~OBJECT_STATE_AWAKE);
	note_change(objects, instance_index, OBJECT_CHANGE_STIRRED);
}

void objects_refresh_ground(objects_t *objects, const terrain_t *terrain, int instance_index)
{
	object_instance_t *instance = &objects->instances[instance_index];

	instance->ground_height = ground_height_under(terrain, instance->x, instance->z, footprint_of(objects, instance)) - sink_of(objects, instance);
	objects_touch(objects, instance_index);
}

int objects_instance_level(const objects_t *objects, int instance, vec3_t eye, bool *impostor_out, int *triangles_out, int *finest_triangles_out,
	int *levels_out)
{
	const object_instance_t *object;
	const object_model_t *model;
	const float *row;
	int model_index;
	int level = 0;
	int triangles = 0;
	int finest = 0;
	float distance;
	float dx;
	float dy;
	float dz;

	*impostor_out = false;
	*triangles_out = 0;
	*finest_triangles_out = 0;
	*levels_out = 1;
	if (instance < 0 || instance >= objects->instance_count || objects->model_table == NULL)
	{
		return -1;
	}
	object = &objects->instances[instance];
	model_index = objects->types.types[object->type].model;
	if (model_index < 0 || model_index >= objects->model_table_count || model_index >= objects->model_count)
	{
		return -1;
	}
	model = &objects->models[model_index];
	row = &objects->model_table[MODEL_FLOATS * model_index];
	dx = object->x - eye.x;
	dy = object->ground_height + object->lift_meters - eye.y;
	dz = object->z - eye.z;
	distance = SDL_max(SDL_sqrtf(dx * dx + dy * dy + dz * dz), 0.01f);
	// Its impostor (the camera's pass: objects_cull.comp, visible)
	if (objects->impostors_enabled)
	{
		float radius = row[7] * object->scale;
		float factor = row[19] < 0.0f ? objects->plant_impostor_factor : objects->impostor_factor;
		float own_meters = row[24];

		if (factor > 0.0f)
		{
			*impostor_out = radius > 0.0f && radius * factor < distance && distance >= SDL_max(objects->impostor_least_meters, 0.0f);
			if (own_meters > 0.0f)
			{
				*impostor_out = radius > 0.0f && distance >= own_meters;
			}
		}
	}
	// Its level of detail (the same shader's)
	if (row[8] > 0.5f)
	{
		*levels_out = LOD_LEVELS;
		if (objects->lod_enabled && objects->lod_factor > 0.0f)
		{
			float prop_pixels = SDL_clamp(objects->prop_lod_pixels, 0.05f, 50.0f);
			float first_pixels = lod_base_pixels[0] / SDL_max(objects->lod_distance_scale, 0.05f);
			float least_height = objects->lod_full_detail_meters > 0.0f ? objects->lod_full_detail_meters * first_pixels / objects->lod_factor : 0.0f;

			for (int k = 0; k < 3; k++)
			{
				if (row[8] > 2.5f)
				{
					level += distance >= row[9 + k] ? 1 : 0;
				}
				else if (row[8] > 1.5f)
				{
					level += row[9 + k] * object->scale * objects->lod_factor / distance < prop_pixels ? 1 : 0;
				}
				else
				{
					float height = SDL_max(row[9] * object->scale, least_height);

					level += height * objects->lod_factor / distance < lod_base_pixels[k] / SDL_max(objects->lod_distance_scale, 0.05f) ? 1 : 0;
				}
			}
		}
	}
	for (int k = 0; k < model->material_count; k++)
	{
		const object_material_t *material = &model->materials[k];

		finest += material->index_count / 3;
		triangles += (level > 0 && material->lods ? material->lod_index_count[level - 1] : material->index_count) / 3;
	}
	*triangles_out = triangles;
	*finest_triangles_out = finest;
	return level;
}

void objects_set_highlight(objects_t *objects, int instance, const float color[3])
{
	objects->highlight_valid = instance >= 0 && instance < objects->instance_count;
	objects->highlight_instance = instance;
	objects->highlight_generation = objects->generation;
	if (color != NULL)
	{
		SDL_memcpy(objects->highlight_color, color, sizeof(objects->highlight_color));
	}
}

// v turned by the quaternion q (x, y, z, w), or back with inverse
static vec3_t turn_vector(const float q[4], vec3_t v, bool inverse)
{
	float x = inverse ? -q[0] : q[0];
	float y = inverse ? -q[1] : q[1];
	float z = inverse ? -q[2] : q[2];
	vec3_t cross_1 = vec3_make(2.0f * (y * v.z - z * v.y), 2.0f * (z * v.x - x * v.z), 2.0f * (x * v.y - y * v.x));
	vec3_t cross_2 = vec3_make(y * cross_1.z - z * cross_1.y, z * cross_1.x - x * cross_1.z, x * cross_1.y - y * cross_1.x);

	return vec3_add(v, vec3_add(vec3_scale(cross_1, q[3]), cross_2));
}

// Where a ray enters a box (slabs), -1 if it misses it before far
static float ray_box(vec3_t origin, vec3_t direction, vec3_t minimum, vec3_t maximum, float far)
{
	float near = 0.0f;
	const float o[3] = { origin.x, origin.y, origin.z };
	const float d[3] = { direction.x, direction.y, direction.z };
	const float low[3] = { minimum.x, minimum.y, minimum.z };
	const float high[3] = { maximum.x, maximum.y, maximum.z };

	for (int axis = 0; axis < 3; axis++)
	{
		if (SDL_fabsf(d[axis]) < 1e-9f)
		{
			if (o[axis] < low[axis] || o[axis] > high[axis])
			{
				return -1.0f;
			}
			continue;
		}
		{
			float t1 = (low[axis] - o[axis]) / d[axis];
			float t2 = (high[axis] - o[axis]) / d[axis];

			near = SDL_max(near, SDL_min(t1, t2));
			far = SDL_min(far, SDL_max(t1, t2));
		}
		if (near > far)
		{
			return -1.0f;
		}
	}
	return near;
}

// The nearest triangle of the model the ray (in model space) goes
// through, before far; -1 if none (both sides count)
static float ray_triangles(const object_model_t *model, vec3_t origin, vec3_t direction, float far)
{
	float nearest = -1.0f;

	if (model->bvh.nodes != NULL)
	{
		return mesh_bvh_ray(&model->bvh, model->collision_positions, model->collision_indices, origin, direction, far, SDL_MAX_UINT32, NULL);
	}
	// No tree (no memory for it): each triangle
	for (int i = 0; i + 2 < model->pick_index_count; i += 3)
	{
		const float *a = &model->collision_positions[(size_t)model->collision_indices[i] * 3];
		const float *b = &model->collision_positions[(size_t)model->collision_indices[i + 1] * 3];
		const float *c = &model->collision_positions[(size_t)model->collision_indices[i + 2] * 3];
		vec3_t edge_1 = vec3_make(b[0] - a[0], b[1] - a[1], b[2] - a[2]);
		vec3_t edge_2 = vec3_make(c[0] - a[0], c[1] - a[1], c[2] - a[2]);
		vec3_t p = vec3_cross(direction, edge_2);
		float determinant = vec3_dot(edge_1, p);
		vec3_t to_origin;
		vec3_t q;
		float inverse;
		float u;
		float v;
		float t;

		if (SDL_fabsf(determinant) < 1e-12f)
		{
			continue;
		}
		inverse = 1.0f / determinant;
		to_origin = vec3_make(origin.x - a[0], origin.y - a[1], origin.z - a[2]);
		u = vec3_dot(to_origin, p) * inverse;
		if (u < 0.0f || u > 1.0f)
		{
			continue;
		}
		q = vec3_cross(to_origin, edge_1);
		v = vec3_dot(direction, q) * inverse;
		if (v < 0.0f || u + v > 1.0f)
		{
			continue;
		}
		t = vec3_dot(edge_2, q) * inverse;
		if (t > 0.0f && t < far && (nearest < 0.0f || t < nearest))
		{
			nearest = t;
		}
	}
	return nearest;
}

// One object against the ray; false if it misses. distance in, the far
// limit; out, where it hits
static bool ray_object(const objects_t *objects, const object_instance_t *instance, vec3_t origin, vec3_t direction, float *distance)
{
	const object_type_t *type = &objects->types.types[instance->type];
	const object_model_t *model;
	vec3_t placement;
	vec3_t local_origin;
	vec3_t local_direction;
	vec3_t middle;
	vec3_t to_middle;
	float radius;
	float scale;
	float along;
	float closest;
	float hit;

	if (type->model < 0 || (instance->state & (OBJECT_STATE_HIDDEN | OBJECT_STATE_DEAD)) != 0)
	{
		return false;
	}
	model = &objects->models[type->model];
	scale = SDL_max(instance->scale, 1e-4f);
	placement = vec3_make(instance->x, objects_instance_base_y(instance), instance->z);
	// A ball around it first: most objects are nowhere near the ray
	middle = vec3_add(placement, turn_vector(instance->rotation,
		vec3_scale(vec3_add(model->bounds_minimum, model->bounds_maximum), 0.5f * scale), false));
	radius = 0.5f * scale * vec3_length(vec3_subtract(model->bounds_maximum, model->bounds_minimum));
	to_middle = vec3_subtract(middle, origin);
	along = vec3_dot(to_middle, direction);
	closest = vec3_dot(to_middle, to_middle) - along * along;
	if (along < -radius || along - radius > *distance || closest > radius * radius)
	{
		return false;
	}
	// In the model's own space the ray keeps its length unit (meters of
	// the world, divided by the scale)
	local_origin = vec3_scale(turn_vector(instance->rotation, vec3_subtract(origin, placement), true), 1.0f / scale);
	local_direction = vec3_scale(turn_vector(instance->rotation, direction, true), 1.0f / scale);
	hit = ray_box(local_origin, local_direction, model->bounds_minimum, model->bounds_maximum, *distance);
	if (hit < 0.0f)
	{
		return false;
	}
	if (model->pick_index_count >= 3)
	{
		hit = ray_triangles(model, local_origin, local_direction, *distance);
		if (hit < 0.0f)
		{
			return false;
		}
	}
	*distance = hit;
	return true;
}

// Into the list, nearest first; returns the new count
static int insert_hit(object_ray_hit_t *hits, int count, int maximum_hits, int instance, float distance, vec3_t origin, vec3_t direction)
{
	int place = count < maximum_hits ? count : maximum_hits - 1;

	if (count == maximum_hits && distance >= hits[maximum_hits - 1].distance)
	{
		return count;
	}
	while (place > 0 && hits[place - 1].distance > distance)
	{
		hits[place] = hits[place - 1];
		place--;
	}
	hits[place].instance = instance;
	hits[place].distance = distance;
	hits[place].point = vec3_add(origin, vec3_scale(direction, distance));
	return SDL_min(count + 1, maximum_hits);
}

// How far a type's model's box goes from its foot (-1: it has no model),
// kept by type: asked for every loose object at every ray, each a piece of
// a broken building of a type of its own, it was two tables looked up and
// a root taken for each
static float type_reach(objects_t *objects, int type_index)
{
	const object_type_t *type;
	float reach = -1.0f;

	if (type_index < 0 || type_index >= objects->types.type_count)
	{
		return -1.0f;
	}
	if (objects->type_reaches_capacity != objects->types.type_count || objects->type_reaches_model_count != objects->model_count)
	{
		int count = SDL_max(objects->types.type_count, 1);
		float *grown = SDL_realloc(objects->type_reaches, sizeof(float) * (size_t)count);

		if (grown != NULL)
		{
			objects->type_reaches = grown;
			objects->type_reaches_capacity = objects->types.type_count;
			objects->type_reaches_model_count = objects->model_count;
			for (int t = 0; t < count; t++)
			{
				objects->type_reaches[t] = -2.0f;
			}
		}
		else
		{
			objects->type_reaches_capacity = -1;
		}
	}
	if (type_index >= 0 && type_index < objects->type_reaches_capacity && objects->type_reaches[type_index] > -2.0f)
	{
		return objects->type_reaches[type_index];
	}
	type = &objects->types.types[type_index];
	if (type->model >= 0)
	{
		const object_model_t *model = &objects->models[type->model];
		vec3_t farthest = vec3_make(SDL_max(SDL_fabsf(model->bounds_minimum.x), SDL_fabsf(model->bounds_maximum.x)),
			SDL_max(SDL_fabsf(model->bounds_minimum.y), SDL_fabsf(model->bounds_maximum.y)),
			SDL_max(SDL_fabsf(model->bounds_minimum.z), SDL_fabsf(model->bounds_maximum.z)));

		reach = vec3_length(farthest);
	}
	if (type_index >= 0 && type_index < objects->type_reaches_capacity)
	{
		objects->type_reaches[type_index] = reach;
	}
	return reach;
}

static int ray_instances(objects_t *objects, int first, int last, vec3_t origin, vec3_t direction, float maximum_distance,
	objects_ray_mode_t mode, object_ray_hit_t *hits, int count, int maximum_hits)
{
	int reach_type = -1;
	float reach = 0.0f;

	for (int i = first; i < last; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		float distance = maximum_distance;
		vec3_t to_foot;
		float along;
		float radius;

		if (mode == OBJECTS_RAY_INTERACTIVE && !(instance->state & OBJECT_STATE_INTERACTIVE))
		{
			continue;
		}
		// A ball around its foot first, as far as its model's box goes from
		// there: no turning it, and the reach asked once for a run of one
		// type (a cell's objects are sorted by it). Nearly every object of
		// the cells looked at is left here, a short ray being in few of them
		if ((int)instance->type != reach_type)
		{
			reach_type = (int)instance->type;
			reach = type_reach(objects, reach_type);
		}
		if (reach < 0.0f)
		{
			continue;
		}
		radius = reach * SDL_max(instance->scale, 1e-4f);
		to_foot = vec3_make(instance->x - origin.x, objects_instance_base_y(instance) - origin.y, instance->z - origin.z);
		along = vec3_dot(to_foot, direction);
		if (along < -radius || along - radius > maximum_distance || vec3_dot(to_foot, to_foot) - along * along > radius * radius)
		{
			continue;
		}
		// (a cell's own: one come loose since the sort is elsewhere, looked
		// at with the strays)
		if (!objects->grid_dirty && objects->grid_first != NULL && (instance->state & OBJECT_STATE_FREE) != 0 && i < objects->sorted_count
			&& i < objects->grid_first[objects->grid_size * objects->grid_size])
		{
			continue;
		}
		if (ray_object(objects, instance, origin, direction, &distance))
		{
			count = insert_hit(hits, count, maximum_hits, i, distance, origin, direction);
		}
	}
	return count;
}

int objects_raycast(objects_t *objects, vec3_t origin, vec3_t direction, float maximum_distance, objects_ray_mode_t mode,
	object_ray_hit_t *hits, int maximum_hits)
{
	int count = 0;
	int cells = objects->grid_size * objects->grid_size;
	float horizontal;
	int steps;

	if (maximum_hits <= 0 || objects->instance_count == 0)
	{
		return 0;
	}
	if (objects->grid_dirty || objects->grid_first == NULL || objects->grid_size <= 0)
	{
		// Not sorted into the grid (just changed): every object
		return ray_instances(objects, 0, objects->instance_count, origin, direction, maximum_distance, mode, hits, 0, maximum_hits);
	}
	if (objects->ray_cell_stamps == NULL)
	{
		objects->ray_cell_stamps = SDL_calloc((size_t)cells, sizeof(uint32_t));
		if (objects->ray_cell_stamps == NULL)
		{
			return ray_instances(objects, 0, objects->instance_count, origin, direction, maximum_distance, mode, hits, 0, maximum_hits);
		}
	}
	objects->ray_stamp++;
	if (objects->ray_stamp == 0)
	{
		SDL_memset(objects->ray_cell_stamps, 0, sizeof(uint32_t) * (size_t)cells);
		objects->ray_stamp = 1;
	}
	// Along the ray, seen from above, every half cell: the cell there and
	// the ones around it (an object belongs to the cell of its foot, but a
	// house or a tree reaches into the next one)
	horizontal = maximum_distance * SDL_sqrtf(direction.x * direction.x + direction.z * direction.z);
	steps = (int)SDL_ceilf(horizontal / (0.5f * OBJECTS_GRID_CELL_METERS)) + 1;
	for (int step = 0; step <= steps; step++)
	{
		float along = maximum_distance * (float)step / (float)steps;
		int cell_x = floor_to_int((origin.x + direction.x * along) / OBJECTS_GRID_CELL_METERS);
		int cell_z = floor_to_int((origin.z + direction.z * along) / OBJECTS_GRID_CELL_METERS);

		for (int j = cell_z - 1; j <= cell_z + 1; j++)
		{
			for (int i = cell_x - 1; i <= cell_x + 1; i++)
			{
				int cell;

				if (i < 0 || j < 0 || i >= objects->grid_size || j >= objects->grid_size)
				{
					continue;
				}
				cell = j * objects->grid_size + i;
				if (objects->ray_cell_stamps[cell] == objects->ray_stamp)
				{
					continue;
				}
				objects->ray_cell_stamps[cell] = objects->ray_stamp;
				count = ray_instances(objects, objects->grid_first[cell], objects->grid_first[cell + 1], origin, direction, maximum_distance,
					mode, hits, count, maximum_hits);
			}
		}
	}
	// The loose ones, kept after the last cell, and those added since the sort
	count = ray_instances(objects, objects->grid_first[cells], objects->instance_count, origin, direction, maximum_distance, mode, hits,
		count, maximum_hits);
	// The strays come loose since the sort, wherever they are now
	for (int n = 0; n < objects->stray_count; n++)
	{
		int k = objects->strays[n];
		float distance = maximum_distance;

		if (k >= objects->instance_count || (objects->instances[k].state & OBJECT_STATE_FREE) == 0)
		{
			continue;
		}
		if (mode == OBJECTS_RAY_INTERACTIVE && !(objects->instances[k].state & OBJECT_STATE_INTERACTIVE))
		{
			continue;
		}
		if (ray_object(objects, &objects->instances[k], origin, direction, &distance))
		{
			count = insert_hit(hits, count, maximum_hits, k, distance, origin, direction);
		}
	}
	return count;
}

void objects_update_spin(objects_t *objects, double seconds)
{
	bool any = false;

	objects->spin_seconds = seconds;
	for (int t = 0; t < objects->types.type_count && !any; t++)
	{
		any = objects->types.types[t].spins;
	}
	objects->any_spins = any;
	if (!any)
	{
		return;
	}
	if (!objects->spin_known || objects->spin_generation != objects->generation)
	{
		objects->spin_count = 0;
		for (int k = 0; k < objects->instance_count; k++)
		{
			if (!objects->types.types[objects->instances[k].type].spins)
			{
				continue;
			}
			if (objects->spin_count >= objects->spin_capacity)
			{
				int capacity = SDL_max(objects->spin_capacity * 2, 64);
				int *grown = SDL_realloc(objects->spin_instances, sizeof(int) * (size_t)capacity);

				if (grown == NULL)
				{
					break;
				}
				objects->spin_instances = grown;
				objects->spin_capacity = capacity;
			}
			objects->spin_instances[objects->spin_count++] = k;
		}
		objects->spin_generation = objects->generation;
		objects->spin_known = true;
	}
	for (int n = 0; n < objects->spin_count; n++)
	{
		int k = objects->spin_instances[n];

		if (k < objects->instance_count)
		{
			touch_slot(objects, objects->instances[k].gpu_slot);
			objects_note_moved(objects, k);
		}
	}
}

void objects_note_replaced(objects_t *objects, int k)
{
	if (k >= 0 && k < objects->instance_count)
	{
		note_change(objects, k, OBJECT_CHANGE_RETYPED);
		mark_shadows_dirty(objects, objects->instances[k].type);
	}
}

// A box of what moved, for the near shadow map's moving layer: into the
// list, or, the list full, into the one box round all that did not fit
static void add_moved_box(objects_t *objects, vec3_t minimum, vec3_t maximum)
{
	objects->marked_shadows = true;
	if (objects->moved_box_count < OBJECTS_MOVED_BOXES_MAX)
	{
		objects->moved_boxes[2 * objects->moved_box_count] = minimum;
		objects->moved_boxes[2 * objects->moved_box_count + 1] = maximum;
		objects->moved_box_count++;
		return;
	}
	if (!objects->moved_overflow)
	{
		objects->moved_overflow = true;
		objects->moved_overflow_minimum = minimum;
		objects->moved_overflow_maximum = maximum;
		return;
	}
	objects->moved_overflow_minimum = vec3_make(SDL_min(objects->moved_overflow_minimum.x, minimum.x),
		SDL_min(objects->moved_overflow_minimum.y, minimum.y), SDL_min(objects->moved_overflow_minimum.z, minimum.z));
	objects->moved_overflow_maximum = vec3_make(SDL_max(objects->moved_overflow_maximum.x, maximum.x),
		SDL_max(objects->moved_overflow_maximum.y, maximum.y), SDL_max(objects->moved_overflow_maximum.z, maximum.z));
}

void objects_note_moved(objects_t *objects, int k)
{
	const object_instance_t *instance;
	const object_type_t *type;
	const object_model_t *model;
	int model_index;
	vec3_t far_corner;
	vec3_t center;
	float reach;

	if (k < 0 || k >= objects->instance_count)
	{
		return;
	}
	instance = &objects->instances[k];
	type = &objects->types.types[instance->type];
	model_index = objects_instance_model(objects, instance);
	if (model_index < 0 || model_index >= objects->model_count)
	{
		return;
	}
	model = &objects->models[model_index];
	// Whichever way it is turned round its model's origin: within its
	// farthest corner's reach of it (a turning one's origin is its hub,
	// spin_placement)
	far_corner = vec3_make(SDL_max(SDL_fabsf(model->bounds_minimum.x), SDL_fabsf(model->bounds_maximum.x)),
		SDL_max(SDL_fabsf(model->bounds_minimum.y), SDL_fabsf(model->bounds_maximum.y)),
		SDL_max(SDL_fabsf(model->bounds_minimum.z), SDL_fabsf(model->bounds_maximum.z)));
	reach = SDL_sqrtf(vec3_dot(far_corner, far_corner)) * instance->scale + 0.05f;
	center = vec3_make(instance->x, objects_instance_base_y(instance), instance->z);
	if (type->spins)
	{
		float pivot[3];

		spin_rotate(instance->rotation, type->spin_pivot, pivot);
		center = vec3_make(center.x + pivot[0] * instance->scale, center.y + pivot[1] * instance->scale, center.z + pivot[2] * instance->scale);
	}
	objects->moved_told_others++;
	add_moved_box(objects, vec3_make(center.x - reach, center.y - reach, center.z - reach),
		vec3_make(center.x + reach, center.y + reach, center.z + reach));
}

// A part of a model's bottom structure as the rays' shader reads it
// (ambient_occlusion.frag, ray_part_t: two addresses and two words, the
// part's place OBJECTS_RAY_PARTS_A_MODEL times the model's number plus the
// part's own): where its indices and the model's vertices are in the
// card's memory, and its picture's slot in the texture table (GPU_TABLE_NONE:
// none, taken as all there)
typedef struct
{
	uint64_t indices;
	uint64_t vertices;
	uint32_t slot;
	uint32_t look;
	// (its vertices packed, RAY_LOOK_PACKED: what takes a uv out of its two
	// 16 bit numbers, the model's: the least, then the range)
	float unpack_uv[4];
} ray_part_record_t;

// A part's look for a ray that only asks what it met (sky_fill.comp): its
// picture's mean colour, a byte each of red, green and blue from the low
// end (linear), and above them what it is
#define RAY_LOOK_LEAF 0x01000000u       // a plant's cut out part: light comes through it, of its colour
#define RAY_LOOK_CLOSED 0x02000000u     // one sided and not cut out: met from behind, the ray began inside the thing
#define RAY_LOOK_PLANT 0x04000000u      // a plant's (a point in its trunk is not taken up to its top)
#define RAY_LOOK_UNKNOWN 0x08000000u    // its picture could not be read: no colour of its own
#define RAY_LOOK_PACKED 0x10000000u     // its vertices are the packed ones (object_model.h, OBJECT_MODEL_PACKED_BYTES each), not the floats

static uint32_t ray_part_look(const object_model_t *model, const object_material_t *material)
{
	uint32_t look = 0;

	for (int k = 0; k < 3; k++)
	{
		look |= (uint32_t)(SDL_clamp(material->ray_colour[k], 0.0f, 1.0f) * 255.0f + 0.5f) << (8 * k);
	}
	if (material->alpha_tested && (material->plant || model->plant))
	{
		look |= RAY_LOOK_LEAF;
	}
	if (!material->alpha_tested && !material->double_sided)
	{
		look |= RAY_LOOK_CLOSED;
	}
	if (material->plant || model->plant)
	{
		look |= RAY_LOOK_PLANT;
	}
	if (!material->ray_colour_known)
	{
		look |= RAY_LOOK_UNKNOWN;
	}
	return look;
}

// The level of detail the rays see a plant at, where it has levels (the
// coarsest): a soft shade does not tell a crown's every twig, and a ray is
// asked of every leaf's card it meets. Everything else at its finest: a
// solid thing's triangles cost a ray nothing, and a coarser wall or roof
// is not where the one drawn is (a pixel under it would be hidden by it)
#define RAY_DETAIL_LEVEL 3

// A model's bottom structure for the rays, made now if it was never asked
// for and the call's count of makings allows (NULL: none, or not yet)
#define RAY_BOTTOMS_A_CALL 24
static gpu_ray_structure_t *model_ray_bottom(objects_t *objects, int m, int *makings_left, bool *more_to_make)
{
	const object_model_t *model = &objects->models[m];
	impostor_geometry_t geometry;
	gpu_ray_part_t parts[OBJECTS_RAY_PARTS_A_MODEL];
	int part_materials[OBJECTS_RAY_PARTS_A_MODEL];
	uint32_t part_looks[OBJECTS_RAY_PARTS_A_MODEL];
	uint32_t part_count = 0;
	uint32_t triangles = 0;
	uint64_t index_address;
	uint64_t vertex_address;
	uint64_t packed_address = 0;
	bool packed = false;

	if (m >= objects->ray_bottom_capacity)
	{
		int capacity = objects->model_count + 64;
		gpu_ray_structure_t **bottoms = SDL_realloc(objects->ray_bottoms, sizeof(*bottoms) * (size_t)capacity);
		uint8_t *tried = bottoms != NULL ? SDL_realloc(objects->ray_bottom_tried, (size_t)capacity) : NULL;
		uint32_t *counts = tried != NULL ? SDL_realloc(objects->ray_bottom_triangle_counts, sizeof(*counts) * (size_t)capacity) : NULL;
		void *records = counts != NULL ? SDL_realloc(objects->ray_part_staging,
			sizeof(ray_part_record_t) * OBJECTS_RAY_PARTS_A_MODEL * (size_t)capacity) : NULL;
		int8_t *materials = records != NULL ? SDL_realloc(objects->ray_part_materials, OBJECTS_RAY_PARTS_A_MODEL * (size_t)capacity) : NULL;

		if (bottoms != NULL)
		{
			objects->ray_bottoms = bottoms;
		}
		if (tried != NULL)
		{
			objects->ray_bottom_tried = tried;
		}
		if (counts != NULL)
		{
			objects->ray_bottom_triangle_counts = counts;
		}
		if (records != NULL)
		{
			objects->ray_part_staging = records;
		}
		if (materials == NULL)
		{
			return NULL;
		}
		objects->ray_part_materials = materials;
		for (int i = objects->ray_bottom_capacity; i < capacity; i++)
		{
			objects->ray_bottoms[i] = NULL;
			objects->ray_bottom_tried[i] = 0;
			objects->ray_bottom_triangle_counts[i] = 0;
		}
		SDL_memset((ray_part_record_t *)objects->ray_part_staging + OBJECTS_RAY_PARTS_A_MODEL * (size_t)objects->ray_bottom_capacity, 0,
			sizeof(ray_part_record_t) * OBJECTS_RAY_PARTS_A_MODEL * (size_t)(capacity - objects->ray_bottom_capacity));
		SDL_memset(objects->ray_part_materials + OBJECTS_RAY_PARTS_A_MODEL * (size_t)objects->ray_bottom_capacity, -1,
			OBJECTS_RAY_PARTS_A_MODEL * (size_t)(capacity - objects->ray_bottom_capacity));
		objects->ray_bottom_capacity = capacity;
	}
	if (objects->ray_bottoms[m] != NULL || objects->ray_bottom_tried[m] != 0)
	{
		return objects->ray_bottoms[m];
	}
	if (*makings_left <= 0)
	{
		*more_to_make = true;
		return NULL;
	}
	// (its geometry in the shared buffers, as the impostors' baker takes
	// it; a model not there yet is asked for again)
	if (!model_card_geometry(objects, m, &geometry))
	{
		return NULL;
	}
	// A part a material, as it is drawn at the rays' level of detail (the
	// first part of its indices, or a mesh of its own; a material without
	// levels whole): the nearest level to it that draws anything at all.
	// What is cut out by its picture's alpha is not solid: the rays'
	// shader looks at the picture where a ray meets it
	for (int level = model->plant && model->lods ? RAY_DETAIL_LEVEL : 0; level >= 0 && part_count == 0; level--)
	{
		triangles = 0;
		for (int i = 0; i < model->material_count && i < OBJECTS_RAY_PARTS_A_MODEL; i++)
		{
			const object_material_t *material = &model->materials[i];
			int index_count = level > 0 && material->lods ? material->lod_index_count[level - 1] : material->index_count;
			int index_offset = level > 0 && material->lod_meshes ? material->lod_index_offset[level - 1] : material->index_offset;

			if (index_count < 3 || material->collision_only)
			{
				continue;
			}
			parts[part_count].index_offset = geometry.index_offset + (uint32_t)sizeof(uint32_t) * (uint32_t)index_offset;
			parts[part_count].triangle_count = (uint32_t)index_count / 3u;
			parts[part_count].solid = !material->alpha_tested || material->texture == NULL;
			part_materials[part_count] = parts[part_count].solid ? -1 : i;
			part_looks[part_count] = ray_part_look(model, material);
			triangles += parts[part_count].triangle_count;
			part_count++;
		}
	}
	objects->ray_bottom_tried[m] = 1;
	if (part_count == 0 || model->vertex_total == 0)
	{
		return NULL;
	}
	(*makings_left)--;
	// From the packed vertices where the objects are drawn from them (the
	// console's vertices 16), the card builds from such and the model's
	// are in the shared buffers as they are now (not the ones before: no
	// packed twin kept of those). Its instances' matrices then carry what
	// unpacks them (add_ray_instance), its parts' records what unpacks a
	// uv: ray_bottom_tried 2
	{
		gpu_buffer_t *floats = model->plant ? objects->plant_pool_vertex_buffer : objects->pool_vertex_buffer;
		gpu_buffer_t *packed_buffer = model->plant ? objects->plant_pool_packed_buffer : objects->pool_packed_buffer;
		uint32_t base = geometry.vertex_offset / (uint32_t)OBJECT_MODEL_VERTEX_BYTES;
		uint32_t packed_vertices = model->plant ? objects->plant_pool_packed_vertices : objects->pool_packed_vertices;

		packed = objects->packed_shown && gpu_rays_packed_available() && packed_buffer != NULL && geometry.vertex_buffer == floats
			&& base + (uint32_t)model->vertex_total <= packed_vertices && model->unpack_place[3] > 0.0f;
		if (packed)
		{
			packed_address = gpu_buffer_address(packed_buffer) + (uint64_t)OBJECT_MODEL_PACKED_BYTES * base;
			objects->ray_bottoms[m] = gpu_ray_bottom_create_packed(packed_buffer, (uint32_t)OBJECT_MODEL_PACKED_BYTES * base,
				(uint32_t)OBJECT_MODEL_PACKED_BYTES, (uint32_t)model->vertex_total, geometry.index_buffer, parts, part_count);
			packed = objects->ray_bottoms[m] != NULL;
		}
	}
	if (!packed)
	{
		objects->ray_bottoms[m] = gpu_ray_bottom_create(geometry.vertex_buffer, geometry.vertex_offset, (uint32_t)OBJECT_MODEL_VERTEX_BYTES,
			(uint32_t)model->vertex_total, geometry.index_buffer, parts, part_count);
	}
	if (objects->ray_bottoms[m] == NULL)
	{
		return NULL;
	}
	objects->ray_bottom_tried[m] = packed ? 2 : 1;
	objects->ray_bottom_count++;
	objects->ray_bottom_triangle_counts[m] = triangles;
	objects->ray_bottom_triangles += triangles;
	// Its parts' records (their pictures' slots: refresh_ray_parts)
	index_address = gpu_buffer_address(geometry.index_buffer);
	vertex_address = gpu_buffer_address(geometry.vertex_buffer) + geometry.vertex_offset;
	for (uint32_t i = 0; i < OBJECTS_RAY_PARTS_A_MODEL; i++)
	{
		ray_part_record_t *record = (ray_part_record_t *)objects->ray_part_staging + OBJECTS_RAY_PARTS_A_MODEL * (size_t)m + i;

		SDL_zerop(record);
		record->slot = GPU_TABLE_NONE;
		objects->ray_part_materials[OBJECTS_RAY_PARTS_A_MODEL * (size_t)m + i] = -1;
		if (i < part_count)
		{
			record->indices = index_address + parts[i].index_offset;
			record->vertices = packed ? packed_address : vertex_address;
			record->look = part_looks[i] | (packed ? RAY_LOOK_PACKED : 0u);
			if (packed)
			{
				SDL_memcpy(record->unpack_uv, model->unpack_uv, sizeof(record->unpack_uv));
			}
			objects->ray_part_materials[OBJECTS_RAY_PARTS_A_MODEL * (size_t)m + i] = (int8_t)part_materials[i];
		}
	}
	objects->ray_parts_dirty = true;
	return objects->ray_bottoms[m];
}

void objects_ray_parts_refresh(objects_t *objects)
{
	ray_part_record_t *records = objects->ray_part_staging;
	bool changed = objects->ray_parts_dirty;

	if (records == NULL || objects->ray_bottom_capacity <= 0 || (!objects->ray_parts_dirty && objects->ray_part_changes == gpu_table_changes()))
	{
		return;
	}
	// (each cut out part's picture where it is in the table now: another
	// slot once it was streamed in sharper, as the draws' records)
	for (int m = 0; m < objects->ray_bottom_capacity && m < objects->model_count; m++)
	{
		if (objects->ray_bottoms[m] == NULL)
		{
			continue;
		}
		for (int i = 0; i < OBJECTS_RAY_PARTS_A_MODEL; i++)
		{
			size_t at = OBJECTS_RAY_PARTS_A_MODEL * (size_t)m + (size_t)i;
			uint32_t slot = objects->ray_part_materials[at] >= 0 ? material_slots(objects, m, objects->ray_part_materials[at], gpu.linear_repeat)
				: GPU_TABLE_NONE;

			changed = changed || records[at].slot != slot;
			records[at].slot = slot;
		}
	}
	// (after the slots were asked for: asking may take new ones)
	objects->ray_part_changes = gpu_table_changes();
	objects->ray_parts_dirty = false;
	if (objects->ray_part_buffer == NULL || objects->ray_part_buffer_models < objects->ray_bottom_capacity)
	{
		gpu_buffer_t *buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ,
			(uint32_t)(sizeof(ray_part_record_t) * OBJECTS_RAY_PARTS_A_MODEL * (size_t)objects->ray_bottom_capacity));

		if (buffer == NULL)
		{
			objects->ray_parts_dirty = true;
			return;
		}
		if (objects->ray_part_buffer != NULL)
		{
			gpu_release_buffer(objects->ray_part_buffer);
		}
		objects->ray_part_buffer = buffer;
		objects->ray_part_buffer_models = objects->ray_bottom_capacity;
		changed = true;
	}
	if (changed)
	{
		gpu_upload_buffer(objects->ray_part_buffer, 0, records,
			(uint32_t)(sizeof(ray_part_record_t) * OBJECTS_RAY_PARTS_A_MODEL * (size_t)objects->ray_bottom_capacity));
	}
}

// An object as an instance for the rays, if it has a model with a bottom
// structure and stands within reach of the eye
static void add_ray_instance(objects_t *objects, int k, vec3_t eye, float reach_meters, int *count, int *makings_left, bool *more_to_make)
{
	const object_instance_t *instance = &objects->instances[k];
	int m = objects_instance_model(objects, instance);
	float dx = instance->x - eye.x;
	float dz = instance->z - eye.z;
	gpu_ray_structure_t *bottom;
	gpu_ray_instance_t *out;
	float x = instance->rotation[0];
	float y = instance->rotation[1];
	float z = instance->rotation[2];
	float w = instance->rotation[3];
	float scale = instance->scale;

	if (m < 0 || m >= objects->model_count || dx * dx + dz * dz > reach_meters * reach_meters)
	{
		return;
	}
	bottom = model_ray_bottom(objects, m, makings_left, more_to_make);
	if (bottom == NULL)
	{
		return;
	}
	// (room for this one and the caller's one after the last)
	if (*count + 2 > objects->ray_instance_capacity)
	{
		int capacity = objects->ray_instance_capacity * 2 + 4096;
		gpu_ray_instance_t *grown = SDL_realloc(objects->ray_instances, sizeof(*grown) * (size_t)capacity);

		if (grown == NULL)
		{
			return;
		}
		objects->ray_instances = grown;
		objects->ray_instance_capacity = capacity;
	}
	// Where it stands, turned and scaled as it is drawn (not laid down by
	// a flood, nor a module's part as it has turned: the trial's)
	out = &objects->ray_instances[*count];
	out->transform[0] = (1.0f - 2.0f * (y * y + z * z)) * scale;
	out->transform[1] = (2.0f * (x * y - z * w)) * scale;
	out->transform[2] = (2.0f * (x * z + y * w)) * scale;
	out->transform[3] = instance->x;
	out->transform[4] = (2.0f * (x * y + z * w)) * scale;
	out->transform[5] = (1.0f - 2.0f * (x * x + z * z)) * scale;
	out->transform[6] = (2.0f * (y * z - x * w)) * scale;
	out->transform[7] = instance->y;
	out->transform[8] = (2.0f * (x * z - y * w)) * scale;
	out->transform[9] = (2.0f * (y * z + x * w)) * scale;
	out->transform[10] = (1.0f - 2.0f * (x * x + y * y)) * scale;
	out->transform[11] = instance->z;
	out->bottom = bottom;
	// (its structure of the packed vertices, -1..1 of the model's box:
	// what unpacks them first, then the placing above. The middle goes
	// through the turn and the size, the half side scales them)
	if (m < objects->ray_bottom_capacity && objects->ray_bottom_tried[m] == 2)
	{
		const float *unpack = objects->models[m].unpack_place;

		for (int row = 0; row < 3; row++)
		{
			float *line = &out->transform[4 * row];

			line[3] += line[0] * unpack[0] + line[1] * unpack[1] + line[2] * unpack[2];
			line[0] *= unpack[3];
			line[1] *= unpack[3];
			line[2] *= unpack[3];
		}
	}
	// (its model's number: where its parts' records are, for the rays'
	// shader to look at a cut out part's picture)
	out->number = (uint32_t)m & 0xFFFFFFu;
	out->one_sided = false;
	// (ray_scene.h's RAY_SCENE_OBJECTS)
	out->mask = 0x02u;
	(*count)++;
}

void objects_rays_forget(objects_t *objects)
{
	// (as a model taken out of the shared buffers: set_model_in_pool)
	for (int m = 0; m < objects->ray_bottom_capacity; m++)
	{
		if (objects->ray_bottoms[m] != NULL)
		{
			gpu_ray_structure_release(objects->ray_bottoms[m]);
			objects->ray_bottoms[m] = NULL;
		}
		objects->ray_bottom_tried[m] = 0;
		objects->ray_bottom_triangle_counts[m] = 0;
	}
	objects->ray_bottom_count = 0;
	objects->ray_bottom_triangles = 0;
	// (the scene's structure still tells of them: made again, ray_scene.c)
	objects->grid_stamp++;
}

int objects_ray_instances(objects_t *objects, vec3_t eye, float reach_meters, gpu_ray_instance_t **instances_out, bool *more_to_make)
{
	int makings_left = RAY_BOTTOMS_A_CALL;
	int count = 0;
	int cell_count = objects->grid_size * objects->grid_size;

	*more_to_make = false;
	*instances_out = NULL;
	if (!gpu_rays_available() || objects->grid_first == NULL || objects->grid_size <= 0 || objects->instance_count == 0)
	{
		return 0;
	}
	// (room for the caller's one even where no object is near)
	if (objects->ray_instance_capacity < 2)
	{
		gpu_ray_instance_t *first = SDL_realloc(objects->ray_instances, sizeof(*first) * 4096);

		if (first == NULL)
		{
			return 0;
		}
		objects->ray_instances = first;
		objects->ray_instance_capacity = 4096;
	}
	// The cells the reach touches; then the free objects (after the last
	// cell) and those added since the objects were last sorted
	{
		int first_i = clamp_int(floor_to_int((eye.x - reach_meters) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		int first_j = clamp_int(floor_to_int((eye.z - reach_meters) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		int last_i = clamp_int(floor_to_int((eye.x + reach_meters) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);
		int last_j = clamp_int(floor_to_int((eye.z + reach_meters) / OBJECTS_GRID_CELL_METERS), 0, objects->grid_size - 1);

		for (int j = first_j; j <= last_j; j++)
		{
			int first = objects->grid_first[j * objects->grid_size + first_i];
			int last = SDL_min(objects->grid_first[j * objects->grid_size + last_i + 1], objects->instance_count);

			for (int k = first; k < last; k++)
			{
				add_ray_instance(objects, k, eye, reach_meters, &count, &makings_left, more_to_make);
			}
		}
	}
	for (int k = objects->grid_first[cell_count]; k < objects->grid_first[cell_count + 1] && k < objects->instance_count; k++)
	{
		add_ray_instance(objects, k, eye, reach_meters, &count, &makings_left, more_to_make);
	}
	for (int k = SDL_max(objects->sorted_count, objects->grid_first[cell_count + 1]); k < objects->instance_count; k++)
	{
		add_ray_instance(objects, k, eye, reach_meters, &count, &makings_left, more_to_make);
	}
	*instances_out = objects->ray_instances;
	return count;
}

void objects_ray_release(objects_t *objects)
{
	for (int m = 0; m < objects->ray_bottom_capacity; m++)
	{
		if (objects->ray_bottoms[m] != NULL)
		{
			gpu_ray_structure_release(objects->ray_bottoms[m]);
		}
	}
	if (objects->ray_part_buffer != NULL)
	{
		gpu_release_buffer(objects->ray_part_buffer);
	}
	SDL_free(objects->ray_bottoms);
	SDL_free(objects->ray_bottom_tried);
	SDL_free(objects->ray_bottom_triangle_counts);
	SDL_free(objects->ray_part_staging);
	SDL_free(objects->ray_part_materials);
	SDL_free(objects->ray_instances);
	objects->ray_bottoms = NULL;
	objects->ray_bottom_tried = NULL;
	objects->ray_bottom_triangle_counts = NULL;
	objects->ray_part_staging = NULL;
	objects->ray_part_materials = NULL;
	objects->ray_part_buffer = NULL;
	objects->ray_part_buffer_models = 0;
	objects->ray_parts_dirty = false;
	objects->ray_bottom_capacity = 0;
	objects->ray_instances = NULL;
	objects->ray_instance_capacity = 0;
	objects->ray_bottom_count = 0;
	objects->ray_bottom_triangles = 0;
}

void objects_note_body_moved(objects_t *objects, int k, const float place_before[3])
{
	const object_instance_t *instance;
	const object_model_t *model;
	int model_index;
	vec3_t far_corner;
	float reach;

	if (k < 0 || k >= objects->instance_count)
	{
		return;
	}
	instance = &objects->instances[k];
	model_index = objects_instance_model(objects, instance);
	// (no model: nothing of it is drawn, no shadow to move)
	if (model_index < 0 || model_index >= objects->model_count)
	{
		return;
	}
	// However it is turned: within its farthest corner's reach of where it
	// stands (as objects_note_moved's); one box round where its shadow was
	// and where it is now, so that the old one is cleared with the still
	// layer copied back there
	model = &objects->models[model_index];
	far_corner = vec3_make(SDL_max(SDL_fabsf(model->bounds_minimum.x), SDL_fabsf(model->bounds_maximum.x)),
		SDL_max(SDL_fabsf(model->bounds_minimum.y), SDL_fabsf(model->bounds_maximum.y)),
		SDL_max(SDL_fabsf(model->bounds_minimum.z), SDL_fabsf(model->bounds_maximum.z)));
	reach = SDL_sqrtf(vec3_dot(far_corner, far_corner)) * instance->scale + 0.05f;
	objects->moved_told_bodies++;
	add_moved_box(objects, vec3_make(SDL_min(instance->x, place_before[0]) - reach, SDL_min(instance->y, place_before[1]) - reach,
		SDL_min(instance->z, place_before[2]) - reach), vec3_make(SDL_max(instance->x, place_before[0]) + reach,
		SDL_max(instance->y, place_before[1]) + reach, SDL_max(instance->z, place_before[2]) + reach));
}

void objects_moved_shadows_on_map(objects_t *objects, const shadow_map_t *shadow, float eye_x, float eye_z, float most_meters)
{
	int kept = 0;

	for (int i = 0; i < objects->moved_box_count; i++)
	{
		// (how far the box is from the eye, over the ground: none inside it)
		float outside_x = SDL_max(SDL_max(objects->moved_boxes[2 * i].x - eye_x, eye_x - objects->moved_boxes[2 * i + 1].x), 0.0f);
		float outside_z = SDL_max(SDL_max(objects->moved_boxes[2 * i].z - eye_z, eye_z - objects->moved_boxes[2 * i + 1].z), 0.0f);

		if (outside_x * outside_x + outside_z * outside_z <= most_meters * most_meters
			&& shadow_map_box_on_map(shadow, objects->moved_boxes[2 * i], objects->moved_boxes[2 * i + 1]))
		{
			objects->moved_boxes[2 * kept] = objects->moved_boxes[2 * i];
			objects->moved_boxes[2 * kept + 1] = objects->moved_boxes[2 * i + 1];
			kept++;
		}
	}
	objects->moved_box_count = kept;
	objects->marked_shadows = kept > 0;
	// (more moved than the list holds: the whole layer, if their one box
	// touches the map)
	if (objects->moved_overflow && shadow_map_box_on_map(shadow, objects->moved_overflow_minimum, objects->moved_overflow_maximum))
	{
		objects->moving_shadows = true;
	}
	objects->moved_overflow = false;
}

void objects_mark_moved_shadows(objects_t *objects, shadow_map_t *shadow)
{
	for (int i = 0; i < objects->moved_box_count; i++)
	{
		shadow_map_mark_moving(shadow, objects->moved_boxes[2 * i], objects->moved_boxes[2 * i + 1]);
	}
	objects->moved_box_count = 0;
	objects->marked_shadows = false;
}

void objects_update_seasons(objects_t *objects)
{
	int type_count = objects->types.type_count;
	bool changed = false;

	if (objects->type_table == NULL || type_count <= 0)
	{
		return;
	}
	// Asked every frame (world_follow_settings), and a type is over a
	// kilobyte, thousands of them: walked only when what the shares come
	// from is another, the month, the types' table (made again at every
	// change of the types), a category hidden or shown
	if (objects->seasons_known && objects->seasons_month == objects->month && objects->seasons_type_count == type_count
		&& objects->seasons_table_generation == objects->type_table_generation)
	{
		return;
	}
	objects->seasons_known = true;
	objects->seasons_month = objects->month;
	objects->seasons_type_count = type_count;
	objects->seasons_table_generation = objects->type_table_generation;
	for (int t = 0; t < type_count; t++)
	{
		const object_type_t *type = &objects->types.types[t];
		float share = 1.0f;

		// (the seasons taken out: a type of some months only is there all
		// year)
		// (in fiftieths: the GPU's table and the shadows follow a step at a
		// time, not every frame the snow grows; a category hidden: none)
		share = SDL_roundf(share * 50.0f) / 50.0f;
		if (type->category >= 0 && type->category < OBJECT_CATEGORIES_MAX && objects->category_hidden[type->category])
		{
			share = 0.0f;
		}
		if (SDL_fabsf(objects->type_table[4 * t + 3] - share) > 0.001f)
		{
			objects->type_table[4 * t + 3] = share;
			changed = true;
		}
	}
	if (changed && objects->type_buffer != NULL)
	{
		gpu_upload_buffer(objects->type_buffer, 0, objects->type_table, sizeof(float) * 4 * (size_t)type_count);
		objects->far_shadow_dirty = true;
		objects->near_shadow_dirty = true;
		objects->season_shadow_dirty = true;
	}
}

void objects_set_category_hidden(objects_t *objects, int category, bool hidden)
{
	if (category < 0 || category >= OBJECT_CATEGORIES_MAX || objects->category_hidden[category] == hidden)
	{
		return;
	}
	objects->category_hidden[category] = hidden;
	objects->seasons_known = false;
	objects_update_seasons(objects);
}

void objects_draw_occlusion_debug(objects_t *objects, gpu_render_pass_t *pass, float near_distance, float far_distance)
{
	float uniforms[8];

	if (!objects->occlusion_shown || pass == NULL || objects->occlusion_debug_pipeline == NULL || objects->occlusion == NULL
		|| hiz_buffer(objects->occlusion) == NULL || gpu.command_buffer == NULL)
	{
		return;
	}
	// The records for the boxes' vertex shader; the records and the pyramid
	// for the screen's fragment shader
	gpu_group_set_buffer(objects->occlusion_debug_group, GPU_STAGE_VERTEX, 0, objects->occlusion_debug_buffer);
	gpu_group_set_buffer(objects->occlusion_debug_group, GPU_STAGE_FRAGMENT, 0, objects->occlusion_debug_buffer);
	gpu_group_set_buffer(objects->occlusion_debug_group, GPU_STAGE_FRAGMENT, 1, hiz_buffer(objects->occlusion));
	// (the console's check_hiz: the boxes where they stand, for an eye gone
	// elsewhere; their outlines on the screen are the held camera's)
	if (objects->occlusion_in_world)
	{
		float limits[4] = { (float)OCCLUSION_DEBUG_RECORDS, 0.0f, 0.0f, 0.0f };

		if (objects->occlusion_boxes_pipeline == NULL)
		{
			return;
		}
		gpu_pass_pipeline(pass, objects->occlusion_boxes_pipeline);
		gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, limits, sizeof(limits));
		// (a box's twelve edges and the line from its object's origin)
		if (gpu_group_bind(pass, objects->occlusion_debug_group))
		{
			gpu_draw(pass, 26, OCCLUSION_DEBUG_RECORDS, 0, 0);
		}
		return;
	}
	// The pyramid's level 0 size, whether it is drawn, the records' limit;
	// the camera's near and far (its depth made linear)
	uniforms[0] = (float)objects->occlusion->width;
	uniforms[1] = (float)objects->occlusion->height;
	uniforms[2] = objects->occlusion_depth_shown && objects->occlusion->ready ? 1.0f : 0.0f;
	uniforms[3] = (float)OCCLUSION_DEBUG_RECORDS;
	uniforms[4] = near_distance;
	uniforms[5] = far_distance;
	uniforms[6] = 0.0f;
	uniforms[7] = 0.0f;
	gpu_pass_pipeline(pass, objects->occlusion_debug_pipeline);
	// (in the scene's place: this shader has no scene block)
	gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_SCENE, uniforms, sizeof(uniforms));
	if (gpu_group_bind(pass, objects->occlusion_debug_group))
	{
		gpu_draw(pass, 3, 1, 0, 0);
	}
}

// The instances within radius of (x, z), each to visit (index, user):
// by the objects' grid (only its cells round the circle, and the loose
// objects after them) when it is sorted, else all of them. A big map holds
// millions: a pass over every one was tens of milliseconds, a frame
void objects_visit_circle(const objects_t *objects, float x, float z, float radius, objects_visit_t visit, void *user)
{
	int cells = objects->grid_size * objects->grid_size;
	float radius_squared = radius * radius;

	if (objects->grid_dirty || objects->grid_first == NULL || cells <= 0)
	{
		for (int i = 0; i < objects->instance_count; i++)
		{
			float dx = objects->instances[i].x - x;
			float dz = objects->instances[i].z - z;

			if ((objects->instances[i].state & OBJECT_STATE_DEAD) != 0)
			{
				continue;
			}
			if (dx * dx + dz * dz <= radius_squared && !visit(objects, i, user))
			{
				return;
			}
		}
		return;
	}
	{
		int last = objects->grid_size - 1;
		int first_x = SDL_clamp((int)((x - radius) / OBJECTS_GRID_CELL_METERS), 0, last);
		int first_z = SDL_clamp((int)((z - radius) / OBJECTS_GRID_CELL_METERS), 0, last);
		int last_x = SDL_clamp((int)((x + radius) / OBJECTS_GRID_CELL_METERS), 0, last);
		int last_z = SDL_clamp((int)((z + radius) / OBJECTS_GRID_CELL_METERS), 0, last);

		for (int j = first_z; j <= last_z; j++)
		{
			for (int i = first_x; i <= last_x; i++)
			{
				int cell = j * objects->grid_size + i;

				for (int k = objects->grid_first[cell]; k < objects->grid_first[cell + 1]; k++)
				{
					float dx = objects->instances[k].x - x;
					float dz = objects->instances[k].z - z;

					// (gone, or come loose and elsewhere now: not here)
					if ((objects->instances[k].state & (OBJECT_STATE_FREE | OBJECT_STATE_DEAD)) != 0)
					{
						continue;
					}
					if (dx * dx + dz * dz <= radius_squared && !visit(objects, k, user))
					{
						return;
					}
				}
			}
		}
		// (the loose ones, after the cells, and those added since the sort)
		for (int k = objects->grid_first[cells]; k < objects->instance_count; k++)
		{
			float dx = objects->instances[k].x - x;
			float dz = objects->instances[k].z - z;

			if ((objects->instances[k].state & OBJECT_STATE_DEAD) != 0)
			{
				continue;
			}
			if (dx * dx + dz * dz <= radius_squared && !visit(objects, k, user))
			{
				return;
			}
		}
		// (the strays come loose since: wherever they are now)
		for (int n = 0; n < objects->stray_count; n++)
		{
			int k = objects->strays[n];
			float dx;
			float dz;

			if (k >= objects->instance_count || (objects->instances[k].state & (OBJECT_STATE_FREE | OBJECT_STATE_DEAD)) != OBJECT_STATE_FREE)
			{
				continue;
			}
			dx = objects->instances[k].x - x;
			dz = objects->instances[k].z - z;
			if (dx * dx + dz * dz <= radius_squared && !visit(objects, k, user))
			{
				return;
			}
		}
	}
}
