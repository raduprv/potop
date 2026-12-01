// What the breakable buildings wear and shed, drawn: see wreck_looks.h

#include "wreck_looks.h"

#include "clouds.h"
#include "file_io.h"
#include "gpu.h"
#include "lights.h"
#include "scene_uniforms.h"

#define INSTANCE_FLOATS 16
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
static const SDL_GPUVertexAttribute vertex_attributes[6] =
{
	{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 },
	{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 },
	{ 3, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 },
	{ 4, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 },
	{ 5, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 8 },
	{ 6, 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 12 },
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

bool wreck_looks_create(wreck_looks_t *looks, objects_t *objects, wrecks_t *wrecks)
{
	static const char *const plaster[3] = { "props/textures/house_plaster_sage_color.png", "props/textures/house_plaster_sage_normal.png",
		"props/textures/house_plaster_sage_arm.png" };
	static const char *const tiles[3] = { "textures/terracotta.png", "textures/terracotta_normal.png", "textures/terracotta_arm.png" };
	SDL_GPUShader *vertex = gpu_load_shader("wreck_looks.vert", 0, 0, 1);
	SDL_GPUShader *fragment = gpu_load_shader("object.frag", WRECK_LOOKS_SAMPLERS, LIGHTS_STORAGE_BUFFERS, 2);
	gpu_pipeline_info_t info;

	SDL_zerop(looks);
	if (vertex != NULL && fragment != NULL)
	{
		SDL_zero(info);
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.vertex_buffers = vertex_buffers;
		info.vertex_buffer_count = 2;
		info.vertex_attributes = vertex_attributes;
		info.vertex_attribute_count = 6;
		// (the flakes are faces alone, but each a slab's two: culled as the
		// rest)
		info.cull = SDL_GPU_CULLMODE_BACK;
		info.depth_test = true;
		info.depth_write = true;
		info.multisampled = true;
		info.alpha_to_coverage = true;
		looks->pipeline = gpu_make_pipeline(&info, "wreck looks");
	}
	if (vertex != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, vertex);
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
	wrecks->plaster.textured = load_pictures(objects, &looks->materials[FRAGMENT_PICTURES_PLASTER], plaster);
	wrecks->tiles.textured = load_pictures(objects, &looks->materials[FRAGMENT_PICTURES_TILES], tiles);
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
	looks->gathered_keys[looks->gathered_count] = (uint16_t)(material * FRAGMENT_SHAPE_COUNT + (int)instance->shape);
	looks->gathered_count++;
}

void wreck_looks_prepare(wreck_looks_t *looks, const wrecks_t *wrecks)
{
	uint32_t starts[WRECK_LOOKS_MATERIALS * FRAGMENT_SHAPE_COUNT];
	uint32_t counts[WRECK_LOOKS_MATERIALS * FRAGMENT_SHAPE_COUNT];
	uint32_t total = 0;

	looks->instance_count = 0;
	if (!looks->created)
	{
		return;
	}
	looks->gathered_count = 0;
	wrecks_draw_looks(wrecks, gather, looks);
	if (looks->gathered_count == 0)
	{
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
			SDL_ReleaseGPUBuffer(gpu.device, looks->instance_buffer);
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
}

void wreck_looks_draw(wreck_looks_t *looks, SDL_GPURenderPass *pass, const render_settings_t *settings, const shadow_map_t *shadow,
	const shadow_map_t *near_shadow, SDL_GPUTexture *variation_texture)
{
	SDL_GPUTexture *cloud_shadows = clouds_shadow_texture();
	SDL_GPUTextureSamplerBinding variation_binding = { variation_texture, gpu.linear_repeat };
	SDL_GPUTextureSamplerBinding cloud_shadow_binding = { cloud_shadows != NULL ? cloud_shadows : variation_texture, gpu.linear_repeat };
	material_block_t material_block;

	if (!looks->created || looks->instance_count == 0 || pass == NULL)
	{
		return;
	}
	SDL_BindGPUGraphicsPipeline(pass, looks->pipeline);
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

			if (looks->draw_count[m][s] == 0)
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
}
