// WreckingBall's renderer: see wb_render.h

#include "wb_render.h"

#include <math.h>

#include "stb_image_write.h"
#include "fragments.h"
#include "wb_math.h"

#define SHADOW_MAP_SIZE 2048
#define PRISM_SIDES 12
#define SPHERE_STACKS 12
#define SPHERE_SLICES 16
#define INSTANCES_MAX 65536            // (the pieces and the debris)
#define SHOCK_WAVES_MAX 4
#define UI_VERTICES_MAX 4096
#define PARTICLES_MAX 16384               // of each kind
#define OVERLAY_VERTICES_MAX 65536
#define OVERLAY_INDICES_MAX 196608
#define OVERLAY_COMMANDS_MAX 1024
// The instance lists: one a mesh, then the effects (drawn with the sphere)
#define LIST_FIRE WB_MESH_COUNT
#define LIST_SMOKE (WB_MESH_COUNT + 1)
#define LIST_TEXTURED (WB_MESH_COUNT + 2)   // the textured shapes' (wb_render_add_textured): plaster's flakes and box, a roof tile
#define TEXTURED_BASE_SHAPES 26        // wb_textured_t's
#define TEXTURED_PLASTER_MESHES 7      // and for each of the plaster's other colours its flakes, box and shards (made when first drawn)
#define TEXTURED_SHAPES (TEXTURED_BASE_SHAPES + (WB_PICTURES_PLASTERS_END - WB_PICTURES_PLASTERS) * TEXTURED_PLASTER_MESHES)
#define LIST_COUNT (WB_MESH_COUNT + 2 + TEXTURED_SHAPES)

static void fill_plaster_shapes(void);

typedef struct
{
	float position[3];
	float normal[3];
} vertex_t;

// A corner of the water's surface (water.vert's inputs)
typedef struct
{
	float position[3];
	float normal[3];
	float depth;
	float unused;
} water_vertex_t;

// Thinner than this the water is not drawn (shallow_water.c's dry depth)
#define WATER_DRY_DEPTH 0.002f

// What the shaders read of an instance (solid.vert's inputs 2 to 5)
typedef struct
{
	float position[4];
	float rotation[4];
	float scale[4];
	float color[4];                    // linear; alpha 0 marks the ground (drawn with a grid)
} instance_t;

typedef struct
{
	SDL_GPUBuffer *vertex_buffer;
	SDL_GPUBuffer *index_buffer;
	uint32_t index_count;
	instance_t *instances;             // this frame's
	int instance_count;
} mesh_slot_t;

typedef struct
{
	float view_projection[16];
	float light_view_projection[16];
} frame_uniforms_t;

typedef struct
{
	float sun_direction[4];
	float sun_color[4];
	float sky_color[4];
	float ground_color[4];
	float fog_color[4];                // (not used now)
	float eye[4];
	float shadow_texel[4];             // x: one texel of the shadow map, in its coordinates
	float flash_position[4];           // w: 1 while there is a flash
	float flash_color[4];
} light_uniforms_t;

// post.frag's
typedef struct
{
	float rings[SHOCK_WAVES_MAX][4];   // pixels: middle x, y, radius, how far it bends
	float info[4];                     // count, ring width in pixels, 1 / width, 1 / height
} shock_uniforms_t;

typedef struct
{
	float position[3];
	float radius;
	float strength;
} shock_wave_t;

// particle.vert's inputs
typedef struct
{
	float position_size[4];
	float color[4];
} particle_t;

// A skinned mesh: its vertices and triangles (the wood's, then the
// foliage's), its two pictures, and where its pieces are this frame
typedef struct
{
	bool used;
	SDL_GPUBuffer *vertex_buffer;
	SDL_GPUBuffer *index_buffer;
	SDL_GPUBuffer *piece_buffer;
	SDL_GPUTransferBuffer *piece_transfer;
	uint32_t vertex_count;
	int material_count;
	uint32_t index_counts[WB_SKIN_MATERIALS_MAX];
	uint32_t index_total;
	SDL_GPUTexture *pictures[WB_SKIN_MATERIALS_MAX];
	float pieces[WB_SKIN_PIECES_MAX][8];
	int piece_count;
	bool pieces_dirty;
} skin_slot_t;

// Where the eye is, for sorting smoke from the furthest in
static float smoke_sort_eye[3];

typedef struct
{
	float view_projection[16];
	float camera_right[4];
	float camera_up[4];
} particle_frame_t;

struct wb_render_s
{
	bool skins_hidden;                 // the buildings' own meshes not drawn (their pieces are, by the caller)
	SDL_GPUDevice *device;
	int most_height;                   // the picture's (wb_render_set_most_height); 0: the window's
	SDL_Window *window;
	int width;
	int height;
	SDL_GPUTextureFormat color_format;
	SDL_GPUTextureFormat depth_format;
	SDL_GPUTextureFormat shadow_format;
	SDL_GPUTexture *color_texture;
	SDL_GPUTexture *depth_texture;
	SDL_GPUTexture *shadow_texture;
	SDL_GPUSampler *shadow_sampler;
	SDL_GPUGraphicsPipeline *scene_pipeline;
	SDL_GPUGraphicsPipeline *shadow_pipeline;
	SDL_GPUGraphicsPipeline *water_pipeline;
	SDL_GPUGraphicsPipeline *fire_pipeline;
	SDL_GPUGraphicsPipeline *smoke_pipeline;
	SDL_GPUGraphicsPipeline *post_pipeline;
	SDL_GPUGraphicsPipeline *ui_pipeline;
	SDL_GPUGraphicsPipeline *glow_particle_pipeline;
	SDL_GPUGraphicsPipeline *smoke_particle_pipeline;
	SDL_GPUBuffer *particle_buffer;    // the glowing ones, then the smoke
	SDL_GPUTransferBuffer *particle_transfer;
	particle_t *glow_particles;        // this frame's
	particle_t *smoke_particles;
	int glow_particle_count;
	int smoke_particle_count;
	SDL_GPUTexture *ui_texture;
	SDL_GPUBuffer *ui_vertex_buffer;
	SDL_GPUTransferBuffer *ui_transfer;
	wb_ui_vertex_t *ui_vertices;       // this frame's
	int ui_vertex_count;
	// The overlay (Nuklear's windows): its font, this frame's triangles
	SDL_GPUTexture *overlay_font;
	SDL_GPUBuffer *overlay_vertex_buffer;
	SDL_GPUBuffer *overlay_index_buffer;
	SDL_GPUTransferBuffer *overlay_transfer;
	wb_ui_vertex_t *overlay_vertices;
	uint32_t *overlay_indices;
	wb_overlay_command_t *overlay_commands;
	int overlay_vertex_count;
	int overlay_index_count;
	int overlay_command_count;
	// The picture bent by shock waves goes here (the scene is read from
	// color_texture)
	SDL_GPUTexture *post_texture;
	SDL_GPUSampler *post_sampler;
	shock_wave_t shock_waves[SHOCK_WAVES_MAX];
	int shock_wave_count;
	float flash_position[3];
	float flash_color[3];
	bool flash;
	// The water's surface: a grid of corners like the ground's, written
	// anew each frame it changes
	SDL_GPUBuffer *water_vertex_buffer;
	SDL_GPUBuffer *water_index_buffer;
	SDL_GPUTransferBuffer *water_transfer;
	water_vertex_t *water_vertices;
	float *water_surface;              // a corner's height of surface (scratch)
	int water_cells;
	uint32_t water_index_count;
	bool water_dirty;                  // written since the last frame: to upload
	bool water_any;                    // anything wet to draw
	mesh_slot_t meshes[LIST_COUNT];    // the meshes', then the effects' (LIST_FIRE, LIST_SMOKE), then the textured shapes' (LIST_TEXTURED on)
	// The textured shapes (wb_render_add_textured): their pipeline and each
	// set's pictures (none till wb_render_set_pictures gives them)
	SDL_GPUGraphicsPipeline *plaster_pipeline;
	SDL_GPUTexture *pictures[WB_PICTURE_SETS][3]; // color, normal, ARM
	SDL_GPUBuffer *instance_buffer;
	SDL_GPUTransferBuffer *instance_transfer;
	SDL_GPUTransferBuffer *download_transfer;
	uint32_t download_size;
	float shadow_center[3];
	float shadow_radius;
	instance_t *all_instances;
	// Skinned meshes (wb_render_add_skin)
	SDL_GPUGraphicsPipeline *skin_pipeline;
	SDL_GPUGraphicsPipeline *skin_shadow_pipeline;
	SDL_GPUSampler *picture_sampler;
	skin_slot_t skins[WB_SKINS_MAX];
};

// ---------------------------------------------------------------------------
// Colors and helpers

static float srgb_to_linear(float value)
{
	return value <= 0.04045f ? value / 12.92f : powf((value + 0.055f) / 1.055f, 2.4f);
}

static void color_to_linear(uint32_t color, float out[4])
{
	out[0] = srgb_to_linear((float)((color >> 16) & 0xff) / 255.0f);
	out[1] = srgb_to_linear((float)((color >> 8) & 0xff) / 255.0f);
	out[2] = srgb_to_linear((float)(color & 0xff) / 255.0f);
	out[3] = 1.0f;
}

static SDL_GPUShader *load_shader_with_storage(SDL_GPUDevice *device, const char *directory, const char *name, SDL_GPUShaderStage stage,
	uint32_t sampler_count, uint32_t uniform_buffer_count, uint32_t storage_buffer_count);

static SDL_GPUShader *load_shader(SDL_GPUDevice *device, const char *directory, const char *name, SDL_GPUShaderStage stage,
	uint32_t sampler_count, uint32_t uniform_buffer_count)
{
	return load_shader_with_storage(device, directory, name, stage, sampler_count, uniform_buffer_count, 0);
}

static SDL_GPUShader *load_shader_with_storage(SDL_GPUDevice *device, const char *directory, const char *name, SDL_GPUShaderStage stage,
	uint32_t sampler_count, uint32_t uniform_buffer_count, uint32_t storage_buffer_count)
{
	char path[512];
	size_t size = 0;
	void *code;
	SDL_GPUShaderCreateInfo info;
	SDL_GPUShader *shader;

	SDL_snprintf(path, sizeof(path), "%s/%s.spv", directory, name);
	code = SDL_LoadFile(path, &size);
	if (code == NULL)
	{
		SDL_Log("Render: no shader %s: %s", path, SDL_GetError());
		return NULL;
	}
	SDL_zero(info);
	info.code = code;
	info.code_size = size;
	info.entrypoint = "main";
	info.format = SDL_GPU_SHADERFORMAT_SPIRV;
	info.stage = stage;
	info.num_samplers = sampler_count;
	info.num_uniform_buffers = uniform_buffer_count;
	info.num_storage_buffers = storage_buffer_count;
	shader = SDL_CreateGPUShader(device, &info);
	SDL_free(code);
	if (shader == NULL)
	{
		SDL_Log("Render: shader %s: %s", path, SDL_GetError());
	}
	return shader;
}

// A buffer with these bytes in it, uploaded now (waits for the upload)
static SDL_GPUBuffer *make_buffer(SDL_GPUDevice *device, SDL_GPUBufferUsageFlags usage, const void *data, uint32_t size)
{
	SDL_GPUBufferCreateInfo buffer_info;
	SDL_GPUTransferBufferCreateInfo transfer_info;
	SDL_GPUBuffer *buffer;
	SDL_GPUTransferBuffer *transfer;
	SDL_GPUCommandBuffer *command_buffer;
	SDL_GPUCopyPass *copy_pass;
	SDL_GPUTransferBufferLocation source;
	SDL_GPUBufferRegion destination;
	void *mapped;

	SDL_zero(buffer_info);
	buffer_info.usage = usage;
	buffer_info.size = size;
	buffer = SDL_CreateGPUBuffer(device, &buffer_info);
	if (buffer == NULL)
	{
		return NULL;
	}
	SDL_zero(transfer_info);
	transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	transfer_info.size = size;
	transfer = SDL_CreateGPUTransferBuffer(device, &transfer_info);
	if (transfer == NULL)
	{
		SDL_ReleaseGPUBuffer(device, buffer);
		return NULL;
	}
	mapped = SDL_MapGPUTransferBuffer(device, transfer, false);
	SDL_memcpy(mapped, data, size);
	SDL_UnmapGPUTransferBuffer(device, transfer);
	command_buffer = SDL_AcquireGPUCommandBuffer(device);
	copy_pass = SDL_BeginGPUCopyPass(command_buffer);
	SDL_zero(source);
	source.transfer_buffer = transfer;
	SDL_zero(destination);
	destination.buffer = buffer;
	destination.size = size;
	SDL_UploadToGPUBuffer(copy_pass, &source, &destination, false);
	SDL_EndGPUCopyPass(copy_pass);
	SDL_SubmitGPUCommandBuffer(command_buffer);
	SDL_ReleaseGPUTransferBuffer(device, transfer);
	return buffer;
}

static bool set_mesh(wb_render_t *render, wb_mesh_t which, const vertex_t *vertices, int vertex_count, const uint16_t *indices, int index_count)
{
	mesh_slot_t *mesh = &render->meshes[which];

	if (mesh->vertex_buffer != NULL)
	{
		SDL_ReleaseGPUBuffer(render->device, mesh->vertex_buffer);
		mesh->vertex_buffer = NULL;
	}
	if (mesh->index_buffer != NULL)
	{
		SDL_ReleaseGPUBuffer(render->device, mesh->index_buffer);
		mesh->index_buffer = NULL;
	}
	mesh->vertex_buffer = make_buffer(render->device, SDL_GPU_BUFFERUSAGE_VERTEX, vertices, (uint32_t)(sizeof(vertex_t) * (size_t)vertex_count));
	mesh->index_buffer = make_buffer(render->device, SDL_GPU_BUFFERUSAGE_INDEX, indices, (uint32_t)(sizeof(uint16_t) * (size_t)index_count));
	mesh->index_count = (uint32_t)index_count;
	return mesh->vertex_buffer != NULL && mesh->index_buffer != NULL;
}

// ---------------------------------------------------------------------------
// The unit meshes

static void put_vertex(vertex_t *vertex, float x, float y, float z, float normal_x, float normal_y, float normal_z)
{
	vertex->position[0] = x;
	vertex->position[1] = y;
	vertex->position[2] = z;
	vertex->normal[0] = normal_x;
	vertex->normal[1] = normal_y;
	vertex->normal[2] = normal_z;
}

static bool make_box_mesh(wb_render_t *render)
{
	vertex_t vertices[24];
	uint16_t indices[36];
	int vertex_count = 0;
	int index_count = 0;

	// Each face: its normal along one axis, its corners counter clockwise
	// seen from outside (the other two axes, in the order that gives that)
	for (int axis = 0; axis < 3; axis++)
	{
		for (int side = 0; side < 2; side++)
		{
			float sign = side == 0 ? -1.0f : 1.0f;
			int first_axis = (axis + 1) % 3;
			int second_axis = (axis + 2) % 3;
			const float corners[4][2] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
			int base = vertex_count;

			for (int c = 0; c < 4; c++)
			{
				float position[3];
				float normal[3] = { 0.0f, 0.0f, 0.0f };

				position[axis] = sign;
				position[first_axis] = corners[c][0] * sign;
				position[second_axis] = corners[c][1];
				normal[axis] = sign;
				put_vertex(&vertices[vertex_count++], position[0], position[1], position[2], normal[0], normal[1], normal[2]);
			}
			indices[index_count++] = (uint16_t)base;
			indices[index_count++] = (uint16_t)(base + 1);
			indices[index_count++] = (uint16_t)(base + 2);
			indices[index_count++] = (uint16_t)base;
			indices[index_count++] = (uint16_t)(base + 2);
			indices[index_count++] = (uint16_t)(base + 3);
		}
	}
	return set_mesh(render, WB_MESH_BOX, vertices, vertex_count, indices, index_count);
}

static bool make_prism_mesh(wb_render_t *render)
{
	vertex_t vertices[(PRISM_SIDES + 1) * 2 + 2 * (PRISM_SIDES + 1)];
	uint16_t indices[PRISM_SIDES * 6 + 2 * PRISM_SIDES * 3];
	int vertex_count = 0;
	int index_count = 0;

	// The sides, smooth: a ring at each end
	for (int s = 0; s <= PRISM_SIDES; s++)
	{
		float angle = 2.0f * SDL_PI_F * (float)s / (float)PRISM_SIDES;
		float normal_y = cosf(angle);
		float normal_z = sinf(angle);

		put_vertex(&vertices[vertex_count++], -1.0f, normal_y, normal_z, 0.0f, normal_y, normal_z);
		put_vertex(&vertices[vertex_count++], 1.0f, normal_y, normal_z, 0.0f, normal_y, normal_z);
	}
	for (int s = 0; s < PRISM_SIDES; s++)
	{
		int a = s * 2;

		indices[index_count++] = (uint16_t)a;
		indices[index_count++] = (uint16_t)(a + 2);
		indices[index_count++] = (uint16_t)(a + 1);
		indices[index_count++] = (uint16_t)(a + 1);
		indices[index_count++] = (uint16_t)(a + 2);
		indices[index_count++] = (uint16_t)(a + 3);
	}
	// The ends: a fan each
	for (int end = 0; end < 2; end++)
	{
		float sign = end == 0 ? -1.0f : 1.0f;
		int middle = vertex_count;

		put_vertex(&vertices[vertex_count++], sign, 0.0f, 0.0f, sign, 0.0f, 0.0f);
		for (int s = 0; s < PRISM_SIDES; s++)
		{
			float angle = 2.0f * SDL_PI_F * (float)s / (float)PRISM_SIDES;

			put_vertex(&vertices[vertex_count++], sign, cosf(angle), sinf(angle), sign, 0.0f, 0.0f);
		}
		for (int s = 0; s < PRISM_SIDES; s++)
		{
			int a = middle + 1 + s;
			int b = middle + 1 + (s + 1) % PRISM_SIDES;

			indices[index_count++] = (uint16_t)middle;
			indices[index_count++] = (uint16_t)(end == 0 ? b : a);
			indices[index_count++] = (uint16_t)(end == 0 ? a : b);
		}
	}
	return set_mesh(render, WB_MESH_PRISM, vertices, vertex_count, indices, index_count);
}

#define SLAB_CORNERS_MAX 16

// A flat slab: a polygon in x and z (its corners going round from +x
// towards +z, none hidden from its middle), faces up and down (y -1..1),
// each side its own flat face; and, if faces_only is a mesh, its faces
// alone as that one too
static bool make_slab_mesh(wb_render_t *render, const float points[][2], int count, wb_mesh_t whole, int faces_only)
{
	vertex_t vertices[SLAB_CORNERS_MAX * 2 + 2 + SLAB_CORNERS_MAX * 4];
	uint16_t indices[SLAB_CORNERS_MAX * 6 + SLAB_CORNERS_MAX * 6];
	int vertex_count = 0;
	int index_count = 0;

	// The faces up and down: a fan each (counter clockwise seen from
	// outside: going round from +x towards +z is clockwise seen from above)
	for (int face = 0; face < 2; face++)
	{
		float y = face == 0 ? 1.0f : -1.0f;
		int middle = vertex_count;

		put_vertex(&vertices[vertex_count++], 0.0f, y, 0.0f, 0.0f, y, 0.0f);
		for (int c = 0; c < count; c++)
		{
			put_vertex(&vertices[vertex_count++], points[c][0], y, points[c][1], 0.0f, y, 0.0f);
		}
		for (int c = 0; c < count; c++)
		{
			int a = middle + 1 + c;
			int b = middle + 1 + (c + 1) % count;

			indices[index_count++] = (uint16_t)middle;
			indices[index_count++] = (uint16_t)(face == 0 ? b : a);
			indices[index_count++] = (uint16_t)(face == 0 ? a : b);
		}
	}
	if (faces_only >= 0 && !set_mesh(render, (wb_mesh_t)faces_only, vertices, vertex_count, indices, index_count))
	{
		return false;
	}
	// The sides: a flat quad each, facing out
	for (int c = 0; c < count; c++)
	{
		const float *a = points[c];
		const float *b = points[(c + 1) % count];
		float normal_x = b[1] - a[1];
		float normal_z = -(b[0] - a[0]);
		float length = sqrtf(normal_x * normal_x + normal_z * normal_z);
		int base = vertex_count;

		normal_x /= length;
		normal_z /= length;
		put_vertex(&vertices[vertex_count++], a[0], -1.0f, a[1], normal_x, 0.0f, normal_z);
		put_vertex(&vertices[vertex_count++], b[0], -1.0f, b[1], normal_x, 0.0f, normal_z);
		put_vertex(&vertices[vertex_count++], b[0], 1.0f, b[1], normal_x, 0.0f, normal_z);
		put_vertex(&vertices[vertex_count++], a[0], 1.0f, a[1], normal_x, 0.0f, normal_z);
		indices[index_count++] = (uint16_t)base;
		indices[index_count++] = (uint16_t)(base + 2);
		indices[index_count++] = (uint16_t)(base + 1);
		indices[index_count++] = (uint16_t)base;
		indices[index_count++] = (uint16_t)(base + 3);
		indices[index_count++] = (uint16_t)(base + 2);
	}
	return set_mesh(render, whole, vertices, vertex_count, indices, index_count);
}

// The shard slabs (uneven polygons) and their faces alone, the flakes; and
// the beaver tail tile. The shards' corners: how far out, at how far
// round (a turn is 1), the same every run
static bool make_shard_meshes(wb_render_t *render)
{
	static const int corner_counts[3] = { 5, 7, 6 };
	static const float corners[3][8][2] = {
		{ { 0.95f, 0.00f }, { 0.80f, 0.23f }, { 1.00f, 0.41f }, { 0.78f, 0.62f }, { 0.90f, 0.81f } },
		{ { 1.00f, 0.03f }, { 0.76f, 0.15f }, { 0.92f, 0.30f }, { 0.84f, 0.45f }, { 0.98f, 0.60f }, { 0.75f, 0.74f }, { 0.88f, 0.88f } },
		{ { 0.86f, 0.05f }, { 1.00f, 0.19f }, { 0.77f, 0.37f }, { 0.94f, 0.52f }, { 0.80f, 0.70f }, { 0.97f, 0.85f } },
	};
	float tail[SLAB_CORNERS_MAX][2];
	int tail_count = 0;

	for (int variant = 0; variant < 3; variant++)
	{
		float points[SLAB_CORNERS_MAX][2];
		int count = corner_counts[variant];
		float nearest = 1e9f;

		for (int c = 0; c < count; c++)
		{
			float angle = 2.0f * SDL_PI_F * corners[variant][c][1];

			points[c][0] = corners[variant][c][0] * cosf(angle);
			points[c][1] = corners[variant][c][0] * sinf(angle);
		}
		// (made just big enough that no side comes nearer the middle than
		// WB_SHARD_INNER, a hair over it: what is drawn to cover a square
		// counts on it)
		for (int c = 0; c < count; c++)
		{
			const float *a = points[c];
			const float *b = points[(c + 1) % count];
			float edge = sqrtf((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]));
			float distance = fabsf(a[0] * b[1] - a[1] * b[0]) / edge;

			nearest = distance < nearest ? distance : nearest;
		}
		for (int c = 0; c < count; c++)
		{
			points[c][0] *= 1.02f * WB_SHARD_INNER / nearest;
			points[c][1] *= 1.02f * WB_SHARD_INNER / nearest;
		}
		if (!make_slab_mesh(render, (const float (*)[2])points, count, (wb_mesh_t)(WB_MESH_SHARD_0 + variant), WB_MESH_FLAKE_0 + variant))
		{
			return false;
		}
	}
	// The tile: its foot (+z) round from where its sides end, square at its
	// top (-z)
	for (int i = 0; i <= 8; i++)
	{
		float angle = SDL_PI_F * (float)i / 8.0f;

		tail[tail_count][0] = cosf(angle);
		tail[tail_count][1] = 0.4f + 0.6f * sinf(angle);
		tail_count++;
	}
	tail[tail_count][0] = -1.0f;
	tail[tail_count][1] = -1.0f;
	tail_count++;
	tail[tail_count][0] = 1.0f;
	tail[tail_count][1] = -1.0f;
	tail_count++;
	return make_slab_mesh(render, (const float (*)[2])tail, tail_count, WB_MESH_TILE, -1);
}

// The ridge tile: fragments.c's, as the game draws it
static bool make_ridge_mesh(wb_render_t *render)
{
	float positions[FRAGMENT_MESH_VERTICES_MAX][3];
	float normals[FRAGMENT_MESH_VERTICES_MAX][3];
	vertex_t vertices[FRAGMENT_MESH_VERTICES_MAX];
	uint16_t indices[FRAGMENT_MESH_INDICES_MAX];
	int vertex_count = 0;
	int index_count = fragment_shape_mesh(FRAGMENT_SHAPE_RIDGE, positions, normals, &vertex_count, indices);

	for (int v = 0; v < vertex_count; v++)
	{
		put_vertex(&vertices[v], positions[v][0], positions[v][1], positions[v][2], normals[v][0], normals[v][1], normals[v][2]);
	}
	return set_mesh(render, WB_MESH_RIDGE, vertices, vertex_count, indices, index_count);
}

static bool make_sphere_mesh(wb_render_t *render)
{
	vertex_t vertices[(SPHERE_STACKS + 1) * (SPHERE_SLICES + 1)];
	uint16_t indices[SPHERE_STACKS * SPHERE_SLICES * 6];
	int vertex_count = 0;
	int index_count = 0;

	for (int stack = 0; stack <= SPHERE_STACKS; stack++)
	{
		float polar = SDL_PI_F * (float)stack / (float)SPHERE_STACKS;

		for (int slice = 0; slice <= SPHERE_SLICES; slice++)
		{
			float around = 2.0f * SDL_PI_F * (float)slice / (float)SPHERE_SLICES;
			float x = sinf(polar) * cosf(around);
			float y = cosf(polar);
			float z = sinf(polar) * sinf(around);

			put_vertex(&vertices[vertex_count++], x, y, z, x, y, z);
		}
	}
	for (int stack = 0; stack < SPHERE_STACKS; stack++)
	{
		for (int slice = 0; slice < SPHERE_SLICES; slice++)
		{
			int a = stack * (SPHERE_SLICES + 1) + slice;
			int b = a + SPHERE_SLICES + 1;

			indices[index_count++] = (uint16_t)a;
			indices[index_count++] = (uint16_t)(a + 1);
			indices[index_count++] = (uint16_t)b;
			indices[index_count++] = (uint16_t)(a + 1);
			indices[index_count++] = (uint16_t)(b + 1);
			indices[index_count++] = (uint16_t)b;
		}
	}
	return set_mesh(render, WB_MESH_SPHERE, vertices, vertex_count, indices, index_count);
}

bool wb_render_set_terrain(wb_render_t *render, const float *heights, int cells, float cell_meters, float origin_x, float origin_z)
{
	int count = cells + 1;
	int vertex_count = count * count;
	int index_count = cells * cells * 6;
	vertex_t *vertices;
	uint16_t *indices;
	bool made;

	if (vertex_count > 65536)
	{
		SDL_Log("Render: a ground of %d cells a side is too big for 16 bit indices", cells);
		return false;
	}
	vertices = SDL_malloc(sizeof(vertex_t) * (size_t)vertex_count);
	indices = SDL_malloc(sizeof(uint16_t) * (size_t)index_count);
	if (vertices == NULL || indices == NULL)
	{
		SDL_free(vertices);
		SDL_free(indices);
		return false;
	}
	for (int row = 0; row < count; row++)
	{
		for (int column = 0; column < count; column++)
		{
			int left = SDL_max(column - 1, 0);
			int right = SDL_min(column + 1, cells);
			int down = SDL_max(row - 1, 0);
			int up = SDL_min(row + 1, cells);
			float slope_x = (heights[row * count + right] - heights[row * count + left]) / ((float)(right - left) * cell_meters);
			float slope_z = (heights[up * count + column] - heights[down * count + column]) / ((float)(up - down) * cell_meters);
			float normal[3] = { -slope_x, 1.0f, -slope_z };

			wb_vector_normalize(normal);
			put_vertex(&vertices[row * count + column], origin_x + (float)column * cell_meters, heights[row * count + column],
				origin_z + (float)row * cell_meters, normal[0], normal[1], normal[2]);
		}
	}
	index_count = 0;
	for (int row = 0; row < cells; row++)
	{
		for (int column = 0; column < cells; column++)
		{
			int a = row * count + column;
			int b = a + count;

			indices[index_count++] = (uint16_t)a;
			indices[index_count++] = (uint16_t)b;
			indices[index_count++] = (uint16_t)(a + 1);
			indices[index_count++] = (uint16_t)(a + 1);
			indices[index_count++] = (uint16_t)b;
			indices[index_count++] = (uint16_t)(b + 1);
		}
	}
	made = set_mesh(render, WB_MESH_TERRAIN, vertices, vertex_count, indices, index_count);
	SDL_free(vertices);
	SDL_free(indices);
	return made;
}

// ---------------------------------------------------------------------------
// Targets and pipelines

static void release_targets(wb_render_t *render)
{
	if (render->color_texture != NULL)
	{
		SDL_ReleaseGPUTexture(render->device, render->color_texture);
		render->color_texture = NULL;
	}
	if (render->depth_texture != NULL)
	{
		SDL_ReleaseGPUTexture(render->device, render->depth_texture);
		render->depth_texture = NULL;
	}
	if (render->post_texture != NULL)
	{
		SDL_ReleaseGPUTexture(render->device, render->post_texture);
		render->post_texture = NULL;
	}
	if (render->download_transfer != NULL)
	{
		SDL_ReleaseGPUTransferBuffer(render->device, render->download_transfer);
		render->download_transfer = NULL;
	}
}

static SDL_GPUTexture *make_texture(SDL_GPUDevice *device, SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, int width, int height)
{
	SDL_GPUTextureCreateInfo info;

	SDL_zero(info);
	info.type = SDL_GPU_TEXTURETYPE_2D;
	info.format = format;
	info.usage = usage;
	info.width = (uint32_t)width;
	info.height = (uint32_t)height;
	info.layer_count_or_depth = 1;
	info.num_levels = 1;
	info.sample_count = SDL_GPU_SAMPLECOUNT_1;
	return SDL_CreateGPUTexture(device, &info);
}

static bool make_targets(wb_render_t *render, int width, int height)
{
	SDL_GPUTransferBufferCreateInfo download_info;

	release_targets(render);
	render->width = width;
	render->height = height;
	render->color_texture = make_texture(render->device, render->color_format, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
		width, height);
	render->depth_texture = make_texture(render->device, render->depth_format, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET, width, height);
	render->post_texture = make_texture(render->device, render->color_format, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER,
		width, height);
	SDL_zero(download_info);
	download_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
	download_info.size = (uint32_t)(width * height * 4);
	render->download_transfer = SDL_CreateGPUTransferBuffer(render->device, &download_info);
	render->download_size = download_info.size;
	return render->color_texture != NULL && render->depth_texture != NULL && render->post_texture != NULL && render->download_transfer != NULL;
}

static void describe_vertex_input(SDL_GPUVertexBufferDescription buffers[2], SDL_GPUVertexAttribute attributes[6], SDL_GPUVertexInputState *state)
{
	SDL_memset(buffers, 0, sizeof(SDL_GPUVertexBufferDescription) * 2);
	SDL_memset(attributes, 0, sizeof(SDL_GPUVertexAttribute) * 6);
	buffers[0].slot = 0;
	buffers[0].pitch = sizeof(vertex_t);
	buffers[0].input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
	buffers[1].slot = 1;
	buffers[1].pitch = sizeof(instance_t);
	buffers[1].input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
	attributes[0] = (SDL_GPUVertexAttribute){ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 };
	attributes[1] = (SDL_GPUVertexAttribute){ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 };
	for (int k = 0; k < 4; k++)
	{
		attributes[2 + k] = (SDL_GPUVertexAttribute){ (uint32_t)(2 + k), 1, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, (uint32_t)(sizeof(float) * 4 * (size_t)k) };
	}
	SDL_zerop(state);
	state->vertex_buffer_descriptions = buffers;
	state->num_vertex_buffers = 2;
	state->vertex_attributes = attributes;
	state->num_vertex_attributes = 6;
}

// The skinned meshes' pipelines: lit and into the shadow map, both
// from both sides (the foliage's cards), cut out where the picture is clear
static bool make_skin_pipelines(wb_render_t *render, const char *shader_directory)
{
	SDL_GPUShader *vertex = load_shader_with_storage(render->device, shader_directory, "skin.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1, 1);
	SDL_GPUShader *fragment = load_shader(render->device, shader_directory, "skin.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 2, 1);
	SDL_GPUShader *shadow_vertex = load_shader_with_storage(render->device, shader_directory, "skin_shadow.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1, 1);
	SDL_GPUShader *shadow_fragment = load_shader(render->device, shader_directory, "skin_shadow.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
	SDL_GPUVertexBufferDescription buffer;
	SDL_GPUVertexAttribute attributes[5];
	SDL_GPUGraphicsPipelineCreateInfo info;
	SDL_GPUColorTargetDescription color_target;
	bool made = false;

	if (vertex != NULL && fragment != NULL && shadow_vertex != NULL && shadow_fragment != NULL)
	{
		SDL_zero(buffer);
		buffer.slot = 0;
		buffer.pitch = sizeof(wb_skin_vertex_t);
		buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
		attributes[0] = (SDL_GPUVertexAttribute){ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 };
		attributes[1] = (SDL_GPUVertexAttribute){ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 };
		attributes[2] = (SDL_GPUVertexAttribute){ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 6 };
		attributes[3] = (SDL_GPUVertexAttribute){ 3, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 8 };
		attributes[4] = (SDL_GPUVertexAttribute){ 4, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT, sizeof(float) * 9 };
		SDL_zero(info);
		info.vertex_input_state.vertex_buffer_descriptions = &buffer;
		info.vertex_input_state.num_vertex_buffers = 1;
		info.vertex_input_state.vertex_attributes = attributes;
		info.vertex_input_state.num_vertex_attributes = 5;
		info.vertex_shader = vertex;
		info.fragment_shader = fragment;
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
		info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
		info.depth_stencil_state.enable_depth_test = true;
		info.depth_stencil_state.enable_depth_write = true;
		info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
		SDL_zero(color_target);
		color_target.format = render->color_format;
		info.target_info.color_target_descriptions = &color_target;
		info.target_info.num_color_targets = 1;
		info.target_info.has_depth_stencil_target = true;
		info.target_info.depth_stencil_format = render->depth_format;
		render->skin_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
		info.vertex_shader = shadow_vertex;
		info.fragment_shader = shadow_fragment;
		info.rasterizer_state.enable_depth_bias = true;
		info.rasterizer_state.depth_bias_constant_factor = 2.0f;
		info.rasterizer_state.depth_bias_slope_factor = 2.5f;
		info.target_info.color_target_descriptions = NULL;
		info.target_info.num_color_targets = 0;
		info.target_info.depth_stencil_format = render->shadow_format;
		render->skin_shadow_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
		made = render->skin_pipeline != NULL && render->skin_shadow_pipeline != NULL;
		if (!made)
		{
			SDL_Log("Render: the skinned meshes' pipelines: %s", SDL_GetError());
		}
	}
	if (vertex != NULL)
	{
		SDL_ReleaseGPUShader(render->device, vertex);
	}
	if (fragment != NULL)
	{
		SDL_ReleaseGPUShader(render->device, fragment);
	}
	if (shadow_vertex != NULL)
	{
		SDL_ReleaseGPUShader(render->device, shadow_vertex);
	}
	if (shadow_fragment != NULL)
	{
		SDL_ReleaseGPUShader(render->device, shadow_fragment);
	}
	return made;
}

static bool make_pipelines(wb_render_t *render, const char *shader_directory)
{
	SDL_GPUShader *solid_vertex = load_shader(render->device, shader_directory, "solid.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
	SDL_GPUShader *solid_fragment = load_shader(render->device, shader_directory, "solid.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
	SDL_GPUShader *shadow_vertex = load_shader(render->device, shader_directory, "shadow.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
	SDL_GPUShader *shadow_fragment = load_shader(render->device, shader_directory, "shadow.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 0);
	SDL_GPUVertexBufferDescription buffers[2];
	SDL_GPUVertexAttribute attributes[6];
	SDL_GPUGraphicsPipelineCreateInfo info;
	SDL_GPUColorTargetDescription color_target;
	bool made = false;

	if (solid_vertex == NULL || solid_fragment == NULL || shadow_vertex == NULL || shadow_fragment == NULL)
	{
		goto done;
	}
	// The scene
	SDL_zero(info);
	describe_vertex_input(buffers, attributes, &info.vertex_input_state);
	info.vertex_shader = solid_vertex;
	info.fragment_shader = solid_fragment;
	info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
	info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
	info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
	info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
	info.depth_stencil_state.enable_depth_test = true;
	info.depth_stencil_state.enable_depth_write = true;
	info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
	SDL_zero(color_target);
	color_target.format = render->color_format;
	info.target_info.color_target_descriptions = &color_target;
	info.target_info.num_color_targets = 1;
	info.target_info.has_depth_stencil_target = true;
	info.target_info.depth_stencil_format = render->depth_format;
	render->scene_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
	if (render->scene_pipeline == NULL)
	{
		SDL_Log("Render: the scene's pipeline: %s", SDL_GetError());
		goto done;
	}
	// Plaster: as the scene, its own shaders (three pictures more)
	{
		SDL_GPUShader *plaster_vertex = load_shader(render->device, shader_directory, "plaster.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
		SDL_GPUShader *plaster_fragment = load_shader(render->device, shader_directory, "plaster.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 4, 1);

		if (plaster_vertex != NULL && plaster_fragment != NULL)
		{
			info.vertex_shader = plaster_vertex;
			info.fragment_shader = plaster_fragment;
			render->plaster_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
			if (render->plaster_pipeline == NULL)
			{
				SDL_Log("Render: plaster's pipeline: %s", SDL_GetError());
			}
		}
		if (plaster_vertex != NULL)
		{
			SDL_ReleaseGPUShader(render->device, plaster_vertex);
		}
		if (plaster_fragment != NULL)
		{
			SDL_ReleaseGPUShader(render->device, plaster_fragment);
		}
	}
	// The sun's shadow map: depth only, pushed back a little against acne
	SDL_zero(info);
	describe_vertex_input(buffers, attributes, &info.vertex_input_state);
	info.vertex_shader = shadow_vertex;
	info.fragment_shader = shadow_fragment;
	info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
	info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
	info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
	info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
	info.rasterizer_state.enable_depth_bias = true;
	info.rasterizer_state.depth_bias_constant_factor = 2.0f;
	info.rasterizer_state.depth_bias_slope_factor = 2.5f;
	info.depth_stencil_state.enable_depth_test = true;
	info.depth_stencil_state.enable_depth_write = true;
	info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
	info.target_info.num_color_targets = 0;
	info.target_info.has_depth_stencil_target = true;
	info.target_info.depth_stencil_format = render->shadow_format;
	render->shadow_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
	if (render->shadow_pipeline == NULL)
	{
		SDL_Log("Render: the shadows' pipeline: %s", SDL_GetError());
		goto done;
	}
	// The water: see through, over the solids, writing no depth
	{
		SDL_GPUShader *water_vertex = load_shader(render->device, shader_directory, "water.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
		SDL_GPUShader *water_fragment = load_shader(render->device, shader_directory, "water.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);
		SDL_GPUVertexBufferDescription water_buffer;
		SDL_GPUVertexAttribute water_attributes[3];

		if (water_vertex == NULL || water_fragment == NULL)
		{
			if (water_vertex != NULL)
			{
				SDL_ReleaseGPUShader(render->device, water_vertex);
			}
			if (water_fragment != NULL)
			{
				SDL_ReleaseGPUShader(render->device, water_fragment);
			}
			goto done;
		}
		SDL_zero(info);
		SDL_zero(water_buffer);
		water_buffer.slot = 0;
		water_buffer.pitch = sizeof(water_vertex_t);
		water_buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
		water_attributes[0] = (SDL_GPUVertexAttribute){ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, 0 };
		water_attributes[1] = (SDL_GPUVertexAttribute){ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3, sizeof(float) * 3 };
		water_attributes[2] = (SDL_GPUVertexAttribute){ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT, sizeof(float) * 6 };
		info.vertex_input_state.vertex_buffer_descriptions = &water_buffer;
		info.vertex_input_state.num_vertex_buffers = 1;
		info.vertex_input_state.vertex_attributes = water_attributes;
		info.vertex_input_state.num_vertex_attributes = 3;
		info.vertex_shader = water_vertex;
		info.fragment_shader = water_fragment;
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
		info.depth_stencil_state.enable_depth_test = true;
		info.depth_stencil_state.enable_depth_write = false;
		info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
		SDL_zero(color_target);
		color_target.format = render->color_format;
		color_target.blend_state.enable_blend = true;
		color_target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
		color_target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		color_target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
		color_target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
		color_target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		color_target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
		info.target_info.color_target_descriptions = &color_target;
		info.target_info.num_color_targets = 1;
		info.target_info.has_depth_stencil_target = true;
		info.target_info.depth_stencil_format = render->depth_format;
		render->water_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
		SDL_ReleaseGPUShader(render->device, water_vertex);
		SDL_ReleaseGPUShader(render->device, water_fragment);
		if (render->water_pipeline == NULL)
		{
			SDL_Log("Render: the water's pipeline: %s", SDL_GetError());
			goto done;
		}
	}
	// The effects: on solid.vert, over the solids, writing no depth; fire
	// added, smoke laid over
	for (int effect = 0; effect < WB_EFFECT_COUNT; effect++)
	{
		SDL_GPUShader *effect_fragment = load_shader(render->device, shader_directory, effect == WB_EFFECT_FIRE ? "fire.frag" : "smoke.frag",
			SDL_GPU_SHADERSTAGE_FRAGMENT, 0, 1);
		SDL_GPUGraphicsPipeline *pipeline;

		if (effect_fragment == NULL)
		{
			goto done;
		}
		SDL_zero(info);
		describe_vertex_input(buffers, attributes, &info.vertex_input_state);
		info.vertex_shader = solid_vertex;
		info.fragment_shader = effect_fragment;
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_BACK;
		info.rasterizer_state.front_face = SDL_GPU_FRONTFACE_COUNTER_CLOCKWISE;
		info.depth_stencil_state.enable_depth_test = true;
		info.depth_stencil_state.enable_depth_write = false;
		info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
		SDL_zero(color_target);
		color_target.format = render->color_format;
		color_target.blend_state.enable_blend = true;
		color_target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
		color_target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
		if (effect == WB_EFFECT_FIRE)
		{
			color_target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			color_target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			color_target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
			color_target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
		}
		else
		{
			color_target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
			color_target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
			color_target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			color_target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		}
		info.target_info.color_target_descriptions = &color_target;
		info.target_info.num_color_targets = 1;
		info.target_info.has_depth_stencil_target = true;
		info.target_info.depth_stencil_format = render->depth_format;
		pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
		SDL_ReleaseGPUShader(render->device, effect_fragment);
		if (pipeline == NULL)
		{
			SDL_Log("Render: an effect's pipeline: %s", SDL_GetError());
			goto done;
		}
		if (effect == WB_EFFECT_FIRE)
		{
			render->fire_pipeline = pipeline;
		}
		else
		{
			render->smoke_pipeline = pipeline;
		}
	}
	// The shock waves: the picture read again, bent
	{
		SDL_GPUShader *post_vertex = load_shader(render->device, shader_directory, "post.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 0);
		SDL_GPUShader *post_fragment = load_shader(render->device, shader_directory, "post.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 1);

		if (post_vertex == NULL || post_fragment == NULL)
		{
			if (post_vertex != NULL)
			{
				SDL_ReleaseGPUShader(render->device, post_vertex);
			}
			if (post_fragment != NULL)
			{
				SDL_ReleaseGPUShader(render->device, post_fragment);
			}
			goto done;
		}
		SDL_zero(info);
		info.vertex_shader = post_vertex;
		info.fragment_shader = post_fragment;
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
		SDL_zero(color_target);
		color_target.format = render->color_format;
		info.target_info.color_target_descriptions = &color_target;
		info.target_info.num_color_targets = 1;
		render->post_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
		SDL_ReleaseGPUShader(render->device, post_vertex);
		SDL_ReleaseGPUShader(render->device, post_fragment);
		if (render->post_pipeline == NULL)
		{
			SDL_Log("Render: the shock waves' pipeline: %s", SDL_GetError());
			goto done;
		}
	}
	// The particles: squares facing the camera, from one instance each
	for (int glow = 0; glow < 2; glow++)
	{
		SDL_GPUShader *particle_vertex = load_shader(render->device, shader_directory, "particle.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
		SDL_GPUShader *particle_fragment = load_shader(render->device, shader_directory, glow ? "particle_glow.frag" : "particle_smoke.frag",
			SDL_GPU_SHADERSTAGE_FRAGMENT, 0, glow ? 0 : 1);
		SDL_GPUVertexBufferDescription particle_buffer;
		SDL_GPUVertexAttribute particle_attributes[2];
		SDL_GPUGraphicsPipeline *pipeline;

		if (particle_vertex == NULL || particle_fragment == NULL)
		{
			if (particle_vertex != NULL)
			{
				SDL_ReleaseGPUShader(render->device, particle_vertex);
			}
			if (particle_fragment != NULL)
			{
				SDL_ReleaseGPUShader(render->device, particle_fragment);
			}
			goto done;
		}
		SDL_zero(info);
		SDL_zero(particle_buffer);
		particle_buffer.slot = 0;
		particle_buffer.pitch = sizeof(particle_t);
		particle_buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_INSTANCE;
		particle_attributes[0] = (SDL_GPUVertexAttribute){ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, 0 };
		particle_attributes[1] = (SDL_GPUVertexAttribute){ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 };
		info.vertex_input_state.vertex_buffer_descriptions = &particle_buffer;
		info.vertex_input_state.num_vertex_buffers = 1;
		info.vertex_input_state.vertex_attributes = particle_attributes;
		info.vertex_input_state.num_vertex_attributes = 2;
		info.vertex_shader = particle_vertex;
		info.fragment_shader = particle_fragment;
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
		info.depth_stencil_state.enable_depth_test = true;
		info.depth_stencil_state.enable_depth_write = false;
		info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_LESS;
		SDL_zero(color_target);
		color_target.format = render->color_format;
		color_target.blend_state.enable_blend = true;
		color_target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
		color_target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
		if (glow)
		{
			color_target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			color_target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			color_target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ZERO;
			color_target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
		}
		else
		{
			color_target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
			color_target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
			color_target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
			color_target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		}
		info.target_info.color_target_descriptions = &color_target;
		info.target_info.num_color_targets = 1;
		info.target_info.has_depth_stencil_target = true;
		info.target_info.depth_stencil_format = render->depth_format;
		pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
		SDL_ReleaseGPUShader(render->device, particle_vertex);
		SDL_ReleaseGPUShader(render->device, particle_fragment);
		if (pipeline == NULL)
		{
			SDL_Log("Render: a particles' pipeline: %s", SDL_GetError());
			goto done;
		}
		if (glow)
		{
			render->glow_particle_pipeline = pipeline;
		}
		else
		{
			render->smoke_particle_pipeline = pipeline;
		}
	}
	// The interface: see through quads over the finished picture
	{
		SDL_GPUShader *ui_vertex = load_shader(render->device, shader_directory, "ui.vert", SDL_GPU_SHADERSTAGE_VERTEX, 0, 1);
		SDL_GPUShader *ui_fragment = load_shader(render->device, shader_directory, "ui.frag", SDL_GPU_SHADERSTAGE_FRAGMENT, 1, 0);
		SDL_GPUVertexBufferDescription ui_buffer;
		SDL_GPUVertexAttribute ui_attributes[3];

		if (ui_vertex == NULL || ui_fragment == NULL)
		{
			if (ui_vertex != NULL)
			{
				SDL_ReleaseGPUShader(render->device, ui_vertex);
			}
			if (ui_fragment != NULL)
			{
				SDL_ReleaseGPUShader(render->device, ui_fragment);
			}
			goto done;
		}
		SDL_zero(info);
		SDL_zero(ui_buffer);
		ui_buffer.slot = 0;
		ui_buffer.pitch = sizeof(wb_ui_vertex_t);
		ui_buffer.input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX;
		ui_attributes[0] = (SDL_GPUVertexAttribute){ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0 };
		ui_attributes[1] = (SDL_GPUVertexAttribute){ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, sizeof(float) * 2 };
		ui_attributes[2] = (SDL_GPUVertexAttribute){ 2, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, sizeof(float) * 4 };
		info.vertex_input_state.vertex_buffer_descriptions = &ui_buffer;
		info.vertex_input_state.num_vertex_buffers = 1;
		info.vertex_input_state.vertex_attributes = ui_attributes;
		info.vertex_input_state.num_vertex_attributes = 3;
		info.vertex_shader = ui_vertex;
		info.fragment_shader = ui_fragment;
		info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
		info.rasterizer_state.fill_mode = SDL_GPU_FILLMODE_FILL;
		info.rasterizer_state.cull_mode = SDL_GPU_CULLMODE_NONE;
		SDL_zero(color_target);
		color_target.format = render->color_format;
		color_target.blend_state.enable_blend = true;
		color_target.blend_state.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
		color_target.blend_state.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		color_target.blend_state.color_blend_op = SDL_GPU_BLENDOP_ADD;
		color_target.blend_state.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
		color_target.blend_state.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
		color_target.blend_state.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
		info.target_info.color_target_descriptions = &color_target;
		info.target_info.num_color_targets = 1;
		render->ui_pipeline = SDL_CreateGPUGraphicsPipeline(render->device, &info);
		SDL_ReleaseGPUShader(render->device, ui_vertex);
		SDL_ReleaseGPUShader(render->device, ui_fragment);
		if (render->ui_pipeline == NULL)
		{
			SDL_Log("Render: the interface's pipeline: %s", SDL_GetError());
			goto done;
		}
	}
	if (!make_skin_pipelines(render, shader_directory))
	{
		goto done;
	}
	made = true;
done:
	if (solid_vertex != NULL)
	{
		SDL_ReleaseGPUShader(render->device, solid_vertex);
	}
	if (solid_fragment != NULL)
	{
		SDL_ReleaseGPUShader(render->device, solid_fragment);
	}
	if (shadow_vertex != NULL)
	{
		SDL_ReleaseGPUShader(render->device, shadow_vertex);
	}
	if (shadow_fragment != NULL)
	{
		SDL_ReleaseGPUShader(render->device, shadow_fragment);
	}
	return made;
}

static SDL_GPUTextureFormat pick_depth_format(SDL_GPUDevice *device, SDL_GPUTextureUsageFlags usage)
{
	const SDL_GPUTextureFormat candidates[3] = { SDL_GPU_TEXTUREFORMAT_D32_FLOAT, SDL_GPU_TEXTUREFORMAT_D24_UNORM, SDL_GPU_TEXTUREFORMAT_D16_UNORM };

	for (int i = 0; i < 3; i++)
	{
		if (SDL_GPUTextureSupportsFormat(device, candidates[i], SDL_GPU_TEXTURETYPE_2D, usage))
		{
			return candidates[i];
		}
	}
	return SDL_GPU_TEXTUREFORMAT_D16_UNORM;
}

wb_render_t *wb_render_create(SDL_Window *window, int width, int height, const char *shader_directory)
{
	wb_render_t *render = SDL_calloc(1, sizeof(*render));
	SDL_GPUSamplerCreateInfo sampler_info;
	SDL_GPUBufferCreateInfo buffer_info;
	SDL_GPUTransferBufferCreateInfo transfer_info;

	if (render == NULL)
	{
		return NULL;
	}
	render->window = window;
	render->device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_SPIRV, false, NULL);
	if (render->device == NULL)
	{
		SDL_Log("Render: no GPU device: %s", SDL_GetError());
		SDL_free(render);
		return NULL;
	}
	SDL_Log("Render: %s", SDL_GetGPUDeviceDriver(render->device));
	if (window != NULL)
	{
		if (!SDL_ClaimWindowForGPUDevice(render->device, window))
		{
			SDL_Log("Render: the window: %s", SDL_GetError());
			wb_render_destroy(render);
			return NULL;
		}
		SDL_GetWindowSizeInPixels(window, &width, &height);
	}
	render->color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	render->depth_format = pick_depth_format(render->device, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
	render->shadow_format = pick_depth_format(render->device, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	render->shadow_texture = make_texture(render->device, render->shadow_format,
		SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER, SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
	SDL_zero(sampler_info);
	sampler_info.min_filter = SDL_GPU_FILTER_LINEAR;
	sampler_info.mag_filter = SDL_GPU_FILTER_LINEAR;
	sampler_info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
	sampler_info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
	sampler_info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
	sampler_info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
	sampler_info.enable_compare = true;
	sampler_info.compare_op = SDL_GPU_COMPAREOP_LESS_OR_EQUAL;
	render->shadow_sampler = SDL_CreateGPUSampler(render->device, &sampler_info);
	sampler_info.enable_compare = false;
	render->post_sampler = SDL_CreateGPUSampler(render->device, &sampler_info);
	// (the skinned meshes' pictures: repeating, mipmapped)
	{
		SDL_GPUSamplerCreateInfo picture_info;

		SDL_zero(picture_info);
		picture_info.min_filter = SDL_GPU_FILTER_LINEAR;
		picture_info.mag_filter = SDL_GPU_FILTER_LINEAR;
		picture_info.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_LINEAR;
		picture_info.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
		picture_info.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
		picture_info.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_REPEAT;
		picture_info.max_lod = 16.0f;
		render->picture_sampler = SDL_CreateGPUSampler(render->device, &picture_info);
	}
	SDL_zero(buffer_info);
	buffer_info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
	buffer_info.size = sizeof(instance_t) * INSTANCES_MAX;
	render->instance_buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
	SDL_zero(transfer_info);
	transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	transfer_info.size = sizeof(instance_t) * INSTANCES_MAX;
	render->instance_transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	render->all_instances = SDL_malloc(sizeof(instance_t) * INSTANCES_MAX);
	buffer_info.size = sizeof(wb_ui_vertex_t) * UI_VERTICES_MAX;
	render->ui_vertex_buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
	transfer_info.size = sizeof(wb_ui_vertex_t) * UI_VERTICES_MAX;
	render->ui_transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	render->ui_vertices = SDL_malloc(sizeof(wb_ui_vertex_t) * UI_VERTICES_MAX);
	buffer_info.size = sizeof(particle_t) * PARTICLES_MAX * 2;
	render->particle_buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
	transfer_info.size = sizeof(particle_t) * PARTICLES_MAX * 2;
	render->particle_transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	render->glow_particles = SDL_malloc(sizeof(particle_t) * PARTICLES_MAX);
	buffer_info.size = sizeof(wb_ui_vertex_t) * OVERLAY_VERTICES_MAX;
	render->overlay_vertex_buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
	buffer_info.usage = SDL_GPU_BUFFERUSAGE_INDEX;
	buffer_info.size = sizeof(uint32_t) * OVERLAY_INDICES_MAX;
	render->overlay_index_buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
	buffer_info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
	transfer_info.size = sizeof(wb_ui_vertex_t) * OVERLAY_VERTICES_MAX + sizeof(uint32_t) * OVERLAY_INDICES_MAX;
	render->overlay_transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	render->overlay_vertices = SDL_malloc(sizeof(wb_ui_vertex_t) * OVERLAY_VERTICES_MAX);
	render->overlay_indices = SDL_malloc(sizeof(uint32_t) * OVERLAY_INDICES_MAX);
	render->overlay_commands = SDL_malloc(sizeof(wb_overlay_command_t) * OVERLAY_COMMANDS_MAX);
	render->smoke_particles = SDL_malloc(sizeof(particle_t) * PARTICLES_MAX);
	// (the plaster's other colours' lists when first drawn: most go
	// unused)
	fill_plaster_shapes();
	for (int m = 0; m < LIST_COUNT; m++)
	{
		render->meshes[m].instances = m < LIST_TEXTURED + TEXTURED_BASE_SHAPES ? SDL_malloc(sizeof(instance_t) * INSTANCES_MAX) : NULL;
	}
	render->shadow_radius = 30.0f;
	if (render->shadow_texture == NULL || render->shadow_sampler == NULL || render->instance_buffer == NULL || render->instance_transfer == NULL
		|| render->ui_vertex_buffer == NULL || render->ui_transfer == NULL || render->ui_vertices == NULL || render->particle_buffer == NULL
		|| render->particle_transfer == NULL || render->glow_particles == NULL || render->smoke_particles == NULL
		|| render->overlay_vertex_buffer == NULL || render->overlay_index_buffer == NULL || render->overlay_transfer == NULL
		|| render->overlay_vertices == NULL || render->overlay_indices == NULL || render->overlay_commands == NULL
		|| render->all_instances == NULL || !make_targets(render, width, height) || !make_pipelines(render, shader_directory)
		|| !make_box_mesh(render) || !make_prism_mesh(render) || !make_sphere_mesh(render) || !make_shard_meshes(render) || !make_ridge_mesh(render))
	{
		SDL_Log("Render: could not be made");
		wb_render_destroy(render);
		return NULL;
	}
	for (int m = 0; m < LIST_TEXTURED + TEXTURED_BASE_SHAPES; m++)
	{
		if (render->meshes[m].instances == NULL)
		{
			wb_render_destroy(render);
			return NULL;
		}
	}
	return render;
}

void wb_render_destroy(wb_render_t *render)
{
	if (render == NULL)
	{
		return;
	}
	if (render->device != NULL)
	{
		SDL_WaitForGPUIdle(render->device);
		for (int k = 0; k < WB_SKINS_MAX; k++)
		{
			wb_render_remove_skin(render, k);
		}
		if (render->plaster_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->plaster_pipeline);
		}
		for (int set = 0; set < WB_PICTURE_SETS; set++)
		{
			for (int k = 0; k < 3; k++)
			{
				if (render->pictures[set][k] != NULL)
				{
					SDL_ReleaseGPUTexture(render->device, render->pictures[set][k]);
				}
			}
		}
		if (render->skin_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->skin_pipeline);
		}
		if (render->skin_shadow_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->skin_shadow_pipeline);
		}
		if (render->picture_sampler != NULL)
		{
			SDL_ReleaseGPUSampler(render->device, render->picture_sampler);
		}
		release_targets(render);
		for (int m = 0; m < WB_MESH_COUNT; m++)
		{
			if (render->meshes[m].vertex_buffer != NULL)
			{
				SDL_ReleaseGPUBuffer(render->device, render->meshes[m].vertex_buffer);
			}
			if (render->meshes[m].index_buffer != NULL)
			{
				SDL_ReleaseGPUBuffer(render->device, render->meshes[m].index_buffer);
			}
		}
		if (render->shadow_texture != NULL)
		{
			SDL_ReleaseGPUTexture(render->device, render->shadow_texture);
		}
		if (render->shadow_sampler != NULL)
		{
			SDL_ReleaseGPUSampler(render->device, render->shadow_sampler);
		}
		if (render->instance_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(render->device, render->instance_buffer);
		}
		if (render->instance_transfer != NULL)
		{
			SDL_ReleaseGPUTransferBuffer(render->device, render->instance_transfer);
		}
		if (render->scene_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->scene_pipeline);
		}
		if (render->shadow_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->shadow_pipeline);
		}
		if (render->water_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->water_pipeline);
		}
		if (render->fire_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->fire_pipeline);
		}
		if (render->smoke_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->smoke_pipeline);
		}
		if (render->post_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->post_pipeline);
		}
		if (render->post_sampler != NULL)
		{
			SDL_ReleaseGPUSampler(render->device, render->post_sampler);
		}
		if (render->ui_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->ui_pipeline);
		}
		if (render->glow_particle_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->glow_particle_pipeline);
		}
		if (render->smoke_particle_pipeline != NULL)
		{
			SDL_ReleaseGPUGraphicsPipeline(render->device, render->smoke_particle_pipeline);
		}
		if (render->particle_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(render->device, render->particle_buffer);
		}
		if (render->overlay_font != NULL)
		{
			SDL_ReleaseGPUTexture(render->device, render->overlay_font);
		}
		if (render->overlay_vertex_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(render->device, render->overlay_vertex_buffer);
		}
		if (render->overlay_index_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(render->device, render->overlay_index_buffer);
		}
		if (render->overlay_transfer != NULL)
		{
			SDL_ReleaseGPUTransferBuffer(render->device, render->overlay_transfer);
		}
		if (render->particle_transfer != NULL)
		{
			SDL_ReleaseGPUTransferBuffer(render->device, render->particle_transfer);
		}
		if (render->ui_texture != NULL)
		{
			SDL_ReleaseGPUTexture(render->device, render->ui_texture);
		}
		if (render->ui_vertex_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(render->device, render->ui_vertex_buffer);
		}
		if (render->ui_transfer != NULL)
		{
			SDL_ReleaseGPUTransferBuffer(render->device, render->ui_transfer);
		}
		if (render->water_vertex_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(render->device, render->water_vertex_buffer);
		}
		if (render->water_index_buffer != NULL)
		{
			SDL_ReleaseGPUBuffer(render->device, render->water_index_buffer);
		}
		if (render->water_transfer != NULL)
		{
			SDL_ReleaseGPUTransferBuffer(render->device, render->water_transfer);
		}
		if (render->window != NULL)
		{
			SDL_ReleaseWindowFromGPUDevice(render->device, render->window);
		}
		SDL_DestroyGPUDevice(render->device);
	}
	for (int m = 0; m < LIST_COUNT; m++)
	{
		SDL_free(render->meshes[m].instances);
	}
	SDL_free(render->all_instances);
	SDL_free(render->water_vertices);
	SDL_free(render->ui_vertices);
	SDL_free(render->glow_particles);
	SDL_free(render->overlay_vertices);
	SDL_free(render->overlay_indices);
	SDL_free(render->overlay_commands);
	SDL_free(render->smoke_particles);
	SDL_free(render->water_surface);
	SDL_free(render);
}

void wb_render_size(const wb_render_t *render, int *width, int *height)
{
	*width = render->width;
	*height = render->height;
}

void wb_render_set_shadow_bounds(wb_render_t *render, const float center[3], float radius)
{
	SDL_memcpy(render->shadow_center, center, sizeof(render->shadow_center));
	render->shadow_radius = SDL_max(radius, 1.0f);
}

// The water's grid: its buffers and indices, made once for its size
static bool make_water_grid(wb_render_t *render, int cells)
{
	int corners = cells + 1;
	int vertex_count = corners * corners;
	int index_count = cells * cells * 6;
	uint16_t *indices;
	SDL_GPUBufferCreateInfo buffer_info;
	SDL_GPUTransferBufferCreateInfo transfer_info;

	if (vertex_count > 65536)
	{
		return false;
	}
	render->water_vertices = SDL_calloc((size_t)vertex_count, sizeof(water_vertex_t));
	render->water_surface = SDL_calloc((size_t)vertex_count, sizeof(float));
	indices = SDL_malloc(sizeof(uint16_t) * (size_t)index_count);
	if (render->water_vertices == NULL || render->water_surface == NULL || indices == NULL)
	{
		SDL_free(indices);
		return false;
	}
	index_count = 0;
	for (int row = 0; row < cells; row++)
	{
		for (int column = 0; column < cells; column++)
		{
			int a = row * corners + column;
			int b = a + corners;

			indices[index_count++] = (uint16_t)a;
			indices[index_count++] = (uint16_t)b;
			indices[index_count++] = (uint16_t)(a + 1);
			indices[index_count++] = (uint16_t)(a + 1);
			indices[index_count++] = (uint16_t)b;
			indices[index_count++] = (uint16_t)(b + 1);
		}
	}
	render->water_index_buffer = make_buffer(render->device, SDL_GPU_BUFFERUSAGE_INDEX, indices, (uint32_t)(sizeof(uint16_t) * (size_t)index_count));
	SDL_free(indices);
	render->water_index_count = (uint32_t)index_count;
	SDL_zero(buffer_info);
	buffer_info.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
	buffer_info.size = (uint32_t)(sizeof(water_vertex_t) * (size_t)vertex_count);
	render->water_vertex_buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
	SDL_zero(transfer_info);
	transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	transfer_info.size = buffer_info.size;
	render->water_transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	render->water_cells = cells;
	return render->water_index_buffer != NULL && render->water_vertex_buffer != NULL && render->water_transfer != NULL;
}

void wb_render_set_water(wb_render_t *render, const float *depths, const float *floors, const float *corner_heights, int cells, float cell_meters,
	float origin_x, float origin_z)
{
	int corners = cells + 1;
	bool any = false;

	if (render->water_cells != cells && (render->water_cells != 0 || !make_water_grid(render, cells)))
	{
		return;
	}
	// Each corner: the mean surface of the wet cells round it, and the
	// mean depth of all four; a corner with no wet cell is put under the
	// ground, so the surface meets the ground where the water ends
	for (int row = 0; row < corners; row++)
	{
		for (int column = 0; column < corners; column++)
		{
			float surface_sum = 0.0f;
			float depth_sum = 0.0f;
			int wet = 0;
			water_vertex_t *vertex = &render->water_vertices[row * corners + column];

			for (int cell_row = row - 1; cell_row <= row; cell_row++)
			{
				for (int cell_column = column - 1; cell_column <= column; cell_column++)
				{
					int index = cell_row * cells + cell_column;

					if (cell_row < 0 || cell_column < 0 || cell_row >= cells || cell_column >= cells)
					{
						continue;
					}
					depth_sum += depths[index];
					if (depths[index] > WATER_DRY_DEPTH)
					{
						surface_sum += floors[index] + depths[index];
						wet++;
					}
				}
			}
			vertex->position[0] = origin_x + (float)column * cell_meters;
			vertex->position[2] = origin_z + (float)row * cell_meters;
			if (wet > 0)
			{
				vertex->position[1] = surface_sum / (float)wet;
				vertex->depth = depth_sum * 0.25f;
				any = true;
			}
			else
			{
				vertex->position[1] = corner_heights[row * corners + column] - 0.01f;
				vertex->depth = 0.0f;
			}
			render->water_surface[row * corners + column] = vertex->position[1];
		}
	}
	// The normals, from the surface round each corner
	for (int row = 0; row < corners; row++)
	{
		for (int column = 0; column < corners; column++)
		{
			int left = SDL_max(column - 1, 0);
			int right = SDL_min(column + 1, cells);
			int up = SDL_max(row - 1, 0);
			int down = SDL_min(row + 1, cells);
			float slope_x = (render->water_surface[row * corners + right] - render->water_surface[row * corners + left]) / ((float)(right - left) * cell_meters);
			float slope_z = (render->water_surface[down * corners + column] - render->water_surface[up * corners + column]) / ((float)(down - up) * cell_meters);
			float normal[3] = { -slope_x, 1.0f, -slope_z };
			water_vertex_t *vertex = &render->water_vertices[row * corners + column];

			wb_vector_normalize(normal);
			SDL_memcpy(vertex->normal, normal, sizeof(normal));
		}
	}
	render->water_any = any;
	render->water_dirty = true;
}

// ---------------------------------------------------------------------------
// A frame

void wb_render_begin_frame(wb_render_t *render)
{
	for (int m = 0; m < LIST_COUNT; m++)
	{
		render->meshes[m].instance_count = 0;
	}
	render->shock_wave_count = 0;
	render->flash = false;
	render->ui_vertex_count = 0;
	render->overlay_command_count = 0;
	render->glow_particle_count = 0;
	render->smoke_particle_count = 0;
}

void wb_render_add_particle(wb_render_t *render, bool glow, const float position[3], float size, const float color[3], float alpha)
{
	particle_t *particle;

	if (glow ? render->glow_particle_count >= PARTICLES_MAX : render->smoke_particle_count >= PARTICLES_MAX)
	{
		return;
	}
	particle = glow ? &render->glow_particles[render->glow_particle_count++] : &render->smoke_particles[render->smoke_particle_count++];
	SDL_memcpy(particle->position_size, position, sizeof(float) * 3);
	particle->position_size[3] = size;
	SDL_memcpy(particle->color, color, sizeof(float) * 3);
	particle->color[3] = alpha;
}

// The smoke particles drawn from the furthest in
static int compare_particle_distance(const void *first, const void *second)
{
	const particle_t *a = first;
	const particle_t *b = second;
	float distance_a = 0.0f;
	float distance_b = 0.0f;

	for (int k = 0; k < 3; k++)
	{
		distance_a += (a->position_size[k] - smoke_sort_eye[k]) * (a->position_size[k] - smoke_sort_eye[k]);
		distance_b += (b->position_size[k] - smoke_sort_eye[k]) * (b->position_size[k] - smoke_sort_eye[k]);
	}
	return distance_a < distance_b ? 1 : (distance_a > distance_b ? -1 : 0);
}

void wb_render_add_effect(wb_render_t *render, wb_effect_t effect, const float position[3], float radius, const float color[3], float alpha)
{
	mesh_slot_t *slot = &render->meshes[effect == WB_EFFECT_FIRE ? LIST_FIRE : LIST_SMOKE];
	instance_t *instance;

	if (slot->instance_count >= INSTANCES_MAX)
	{
		return;
	}
	instance = &slot->instances[slot->instance_count++];
	SDL_memcpy(instance->position, position, sizeof(float) * 3);
	instance->position[3] = 1.0f;
	instance->rotation[0] = 0.0f;
	instance->rotation[1] = 0.0f;
	instance->rotation[2] = 0.0f;
	instance->rotation[3] = 1.0f;
	instance->scale[0] = radius;
	instance->scale[1] = radius;
	instance->scale[2] = radius;
	instance->scale[3] = 1.0f;
	SDL_memcpy(instance->color, color, sizeof(float) * 3);
	instance->color[3] = alpha;
}

void wb_render_set_flash(wb_render_t *render, const float position[3], const float color[3])
{
	SDL_memcpy(render->flash_position, position, sizeof(render->flash_position));
	SDL_memcpy(render->flash_color, color, sizeof(render->flash_color));
	render->flash = true;
}

void wb_render_add_shock_wave(wb_render_t *render, const float position[3], float radius, float strength)
{
	shock_wave_t *wave;

	if (render->shock_wave_count >= SHOCK_WAVES_MAX)
	{
		return;
	}
	wave = &render->shock_waves[render->shock_wave_count++];
	SDL_memcpy(wave->position, position, sizeof(wave->position));
	wave->radius = radius;
	wave->strength = strength;
}

// A texture made with these RGBA pixels in it (waits for the upload)
static SDL_GPUTexture *make_rgba_texture(wb_render_t *render, const void *pixels, int width, int height);

bool wb_render_set_ui_atlas(wb_render_t *render, const uint8_t *pixels, int width, int height)
{
	if (render->ui_texture != NULL)
	{
		SDL_ReleaseGPUTexture(render->device, render->ui_texture);
	}
	render->ui_texture = make_rgba_texture(render, pixels, width, height);
	return render->ui_texture != NULL;
}

bool wb_render_set_overlay_font(wb_render_t *render, const void *pixels, int width, int height)
{
	if (render->overlay_font != NULL)
	{
		SDL_ReleaseGPUTexture(render->device, render->overlay_font);
	}
	render->overlay_font = make_rgba_texture(render, pixels, width, height);
	return render->overlay_font != NULL;
}

void wb_render_set_overlay(wb_render_t *render, const wb_ui_vertex_t *vertices, int vertex_count, const uint32_t *indices, int index_count,
	const wb_overlay_command_t *commands, int command_count)
{
	if (vertex_count > OVERLAY_VERTICES_MAX || index_count > OVERLAY_INDICES_MAX)
	{
		render->overlay_command_count = 0;
		return;
	}
	render->overlay_vertex_count = vertex_count;
	render->overlay_index_count = index_count;
	render->overlay_command_count = SDL_min(command_count, OVERLAY_COMMANDS_MAX);
	SDL_memcpy(render->overlay_vertices, vertices, sizeof(wb_ui_vertex_t) * (size_t)vertex_count);
	SDL_memcpy(render->overlay_indices, indices, sizeof(uint32_t) * (size_t)index_count);
	SDL_memcpy(render->overlay_commands, commands, sizeof(wb_overlay_command_t) * (size_t)render->overlay_command_count);
}

static SDL_GPUTexture *make_rgba_texture(wb_render_t *render, const void *pixels, int width, int height)
{
	SDL_GPUTexture *texture;
	SDL_GPUTransferBufferCreateInfo transfer_info;
	SDL_GPUTransferBuffer *transfer;
	SDL_GPUCommandBuffer *command_buffer;
	SDL_GPUCopyPass *copy_pass;
	SDL_GPUTextureTransferInfo source;
	SDL_GPUTextureRegion destination;
	void *mapped;

	texture = make_texture(render->device, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SDL_GPU_TEXTUREUSAGE_SAMPLER, width, height);
	if (texture == NULL)
	{
		return NULL;
	}
	SDL_zero(transfer_info);
	transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	transfer_info.size = (uint32_t)(width * height * 4);
	transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	if (transfer == NULL)
	{
		SDL_ReleaseGPUTexture(render->device, texture);
		return NULL;
	}
	mapped = SDL_MapGPUTransferBuffer(render->device, transfer, false);
	SDL_memcpy(mapped, pixels, transfer_info.size);
	SDL_UnmapGPUTransferBuffer(render->device, transfer);
	command_buffer = SDL_AcquireGPUCommandBuffer(render->device);
	copy_pass = SDL_BeginGPUCopyPass(command_buffer);
	SDL_zero(source);
	source.transfer_buffer = transfer;
	source.pixels_per_row = (uint32_t)width;
	source.rows_per_layer = (uint32_t)height;
	SDL_zero(destination);
	destination.texture = texture;
	destination.w = (uint32_t)width;
	destination.h = (uint32_t)height;
	destination.d = 1;
	SDL_UploadToGPUTexture(copy_pass, &source, &destination, false);
	SDL_EndGPUCopyPass(copy_pass);
	SDL_SubmitGPUCommandBuffer(command_buffer);
	SDL_ReleaseGPUTransferBuffer(render->device, transfer);
	return texture;
}

// The next smaller level of an RGBA8 picture: each texel the mean of the
// four it covers (of two, where a side is down to one already)
static void halve_picture(const uint8_t *from, int width, int height, uint8_t *to, int next_width, int next_height)
{
	for (int y = 0; y < next_height; y++)
	{
		const uint8_t *row_0 = &from[(size_t)(y * 2) * (size_t)width * 4];
		const uint8_t *row_1 = y * 2 + 1 < height ? &row_0[(size_t)width * 4] : row_0;

		for (int x = 0; x < next_width; x++)
		{
			int left = x * 2 * 4;
			int right = x * 2 + 1 < width ? left + 4 : left;

			for (int k = 0; k < 4; k++)
			{
				*to = (uint8_t)((row_0[left + k] + row_0[right + k] + row_1[left + k] + row_1[right + k] + 2) / 4);
				to++;
			}
		}
	}
}

// A picture (RGBA8) on the GPU with its smaller levels, made here and not
// by SDL_GenerateMipmapsForGPUTexture: for a picture not square (the wreck
// atlas, 4096 x 1024) that asks for copies of no height at the last
// levels, which Vulkan does not allow (suspected of the bits of blue seen
// in it on an Adreno 640)
static SDL_GPUTexture *make_mipmapped_texture(wb_render_t *render, const uint8_t *pixels, int width, int height)
{
	SDL_GPUTextureCreateInfo info;
	SDL_GPUTransferBufferCreateInfo transfer_info;
	SDL_GPUTexture *texture;
	SDL_GPUTransferBuffer *transfer;
	SDL_GPUCommandBuffer *command_buffer;
	SDL_GPUCopyPass *copy_pass;
	uint32_t offsets[16];
	uint32_t levels = 0;
	uint32_t total_bytes = 0;
	uint8_t *all_levels;
	void *mapped;

	if (width < 1 || height < 1)
	{
		return NULL;
	}
	while (levels < SDL_arraysize(offsets) && ((width >> levels) > 0 || (height >> levels) > 0))
	{
		offsets[levels] = total_bytes;
		total_bytes += (uint32_t)SDL_max(width >> levels, 1) * (uint32_t)SDL_max(height >> levels, 1) * 4;
		levels++;
	}
	all_levels = SDL_malloc(total_bytes);
	if (all_levels == NULL)
	{
		return NULL;
	}
	SDL_memcpy(all_levels, pixels, (size_t)width * (size_t)height * 4);
	for (uint32_t level = 1; level < levels; level++)
	{
		halve_picture(&all_levels[offsets[level - 1]], SDL_max(width >> (level - 1), 1), SDL_max(height >> (level - 1), 1), &all_levels[offsets[level]],
			SDL_max(width >> level, 1), SDL_max(height >> level, 1));
	}
	SDL_zero(info);
	info.type = SDL_GPU_TEXTURETYPE_2D;
	info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	info.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
	info.width = (uint32_t)width;
	info.height = (uint32_t)height;
	info.layer_count_or_depth = 1;
	info.num_levels = levels;
	texture = SDL_CreateGPUTexture(render->device, &info);
	SDL_zero(transfer_info);
	transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	transfer_info.size = total_bytes;
	transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	mapped = transfer != NULL ? SDL_MapGPUTransferBuffer(render->device, transfer, false) : NULL;
	if (texture == NULL || mapped == NULL)
	{
		SDL_Log("Render: a picture: %s", SDL_GetError());
		SDL_ReleaseGPUTexture(render->device, texture);
		SDL_ReleaseGPUTransferBuffer(render->device, transfer);
		SDL_free(all_levels);
		return NULL;
	}
	SDL_memcpy(mapped, all_levels, total_bytes);
	SDL_UnmapGPUTransferBuffer(render->device, transfer);
	SDL_free(all_levels);
	command_buffer = SDL_AcquireGPUCommandBuffer(render->device);
	copy_pass = SDL_BeginGPUCopyPass(command_buffer);
	for (uint32_t level = 0; level < levels; level++)
	{
		SDL_GPUTextureTransferInfo source;
		SDL_GPUTextureRegion destination;

		SDL_zero(source);
		source.transfer_buffer = transfer;
		source.offset = offsets[level];
		SDL_zero(destination);
		destination.texture = texture;
		destination.mip_level = level;
		destination.w = (uint32_t)SDL_max(width >> level, 1);
		destination.h = (uint32_t)SDL_max(height >> level, 1);
		destination.d = 1;
		source.pixels_per_row = destination.w;
		source.rows_per_layer = destination.h;
		SDL_UploadToGPUTexture(copy_pass, &source, &destination, false);
	}
	SDL_EndGPUCopyPass(copy_pass);
	SDL_SubmitGPUCommandBuffer(command_buffer);
	SDL_WaitForGPUIdle(render->device);
	SDL_ReleaseGPUTransferBuffer(render->device, transfer);
	return texture;
}

int wb_render_add_skin(wb_render_t *render, const wb_skin_vertex_t *vertices, int vertex_count, const uint32_t *indices,
	int material_count, const uint32_t *index_counts, const uint8_t *const *pictures, const int (*picture_sizes)[2])
{
	skin_slot_t *skin = NULL;
	int handle = -1;
	SDL_GPUTransferBufferCreateInfo transfer_info;
	SDL_GPUBufferCreateInfo buffer_info;

	for (int k = 0; k < WB_SKINS_MAX; k++)
	{
		if (!render->skins[k].used)
		{
			skin = &render->skins[k];
			handle = k;
			break;
		}
	}
	if (skin == NULL || render->skin_pipeline == NULL || vertex_count <= 0)
	{
		return -1;
	}
	SDL_zerop(skin);
	skin->used = true;
	skin->vertex_count = (uint32_t)vertex_count;
	skin->material_count = SDL_min(material_count, WB_SKIN_MATERIALS_MAX);
	for (int m = 0; m < skin->material_count; m++)
	{
		skin->index_counts[m] = index_counts[m];
		skin->index_total += index_counts[m];
	}
	skin->vertex_buffer = make_buffer(render->device, SDL_GPU_BUFFERUSAGE_VERTEX, vertices, (uint32_t)(sizeof(wb_skin_vertex_t) * (size_t)vertex_count));
	skin->index_buffer = make_buffer(render->device, SDL_GPU_BUFFERUSAGE_INDEX, indices,
		(uint32_t)(sizeof(uint32_t) * (size_t)skin->index_total));
	SDL_zero(buffer_info);
	buffer_info.usage = SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ;
	buffer_info.size = sizeof(skin->pieces);
	skin->piece_buffer = SDL_CreateGPUBuffer(render->device, &buffer_info);
	SDL_zero(transfer_info);
	transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
	transfer_info.size = sizeof(skin->pieces);
	skin->piece_transfer = SDL_CreateGPUTransferBuffer(render->device, &transfer_info);
	{
		bool pictures_made = true;

		for (int m = 0; m < skin->material_count; m++)
		{
			skin->pictures[m] = make_mipmapped_texture(render, pictures[m], picture_sizes[m][0], picture_sizes[m][1]);
			pictures_made = pictures_made && skin->pictures[m] != NULL;
		}
		if (!pictures_made)
		{
			wb_render_remove_skin(render, handle);
			return -1;
		}
	}
	if (skin->vertex_buffer == NULL || skin->index_buffer == NULL || skin->piece_buffer == NULL || skin->piece_transfer == NULL)
	{
		wb_render_remove_skin(render, handle);
		return -1;
	}
	return handle;
}

void wb_render_remove_skin(wb_render_t *render, int handle)
{
	skin_slot_t *skin;

	if (handle < 0 || handle >= WB_SKINS_MAX || !render->skins[handle].used)
	{
		return;
	}
	skin = &render->skins[handle];
	SDL_WaitForGPUIdle(render->device);
	if (skin->vertex_buffer != NULL)
	{
		SDL_ReleaseGPUBuffer(render->device, skin->vertex_buffer);
	}
	if (skin->index_buffer != NULL)
	{
		SDL_ReleaseGPUBuffer(render->device, skin->index_buffer);
	}
	if (skin->piece_buffer != NULL)
	{
		SDL_ReleaseGPUBuffer(render->device, skin->piece_buffer);
	}
	if (skin->piece_transfer != NULL)
	{
		SDL_ReleaseGPUTransferBuffer(render->device, skin->piece_transfer);
	}
	for (int m = 0; m < WB_SKIN_MATERIALS_MAX; m++)
	{
		if (skin->pictures[m] != NULL)
		{
			SDL_ReleaseGPUTexture(render->device, skin->pictures[m]);
		}
	}
	SDL_zerop(skin);
}

void wb_render_set_skin_mesh(wb_render_t *render, int handle, const wb_skin_vertex_t *vertices, int vertex_count, const uint32_t *indices,
	const uint32_t *index_counts)
{
	skin_slot_t *skin;

	if (handle < 0 || handle >= WB_SKINS_MAX || !render->skins[handle].used)
	{
		return;
	}
	skin = &render->skins[handle];
	skin->vertex_count = (uint32_t)vertex_count;
	skin->index_total = 0;
	for (int m = 0; m < skin->material_count; m++)
	{
		skin->index_counts[m] = index_counts[m];
		skin->index_total += index_counts[m];
	}
	SDL_WaitForGPUIdle(render->device);
	SDL_ReleaseGPUBuffer(render->device, skin->vertex_buffer);
	SDL_ReleaseGPUBuffer(render->device, skin->index_buffer);
	skin->vertex_buffer = make_buffer(render->device, SDL_GPU_BUFFERUSAGE_VERTEX, vertices, (uint32_t)(sizeof(wb_skin_vertex_t) * (size_t)vertex_count));
	skin->index_buffer = make_buffer(render->device, SDL_GPU_BUFFERUSAGE_INDEX, indices,
		(uint32_t)(sizeof(uint32_t) * (size_t)skin->index_total));
}

void wb_render_set_skin_pieces(wb_render_t *render, int handle, const float (*pieces)[8], int piece_count)
{
	skin_slot_t *skin;

	if (handle < 0 || handle >= WB_SKINS_MAX || !render->skins[handle].used)
	{
		return;
	}
	skin = &render->skins[handle];
	skin->piece_count = SDL_min(piece_count, WB_SKIN_PIECES_MAX);
	SDL_memcpy(skin->pieces, pieces, sizeof(float) * 8 * (size_t)skin->piece_count);
	skin->pieces_dirty = true;
}

// The skinned meshes' pieces up, those that moved
static void upload_skins(wb_render_t *render, SDL_GPUCommandBuffer *command_buffer)
{
	for (int k = 0; k < WB_SKINS_MAX; k++)
	{
		skin_slot_t *skin = &render->skins[k];
		void *mapped;
		SDL_GPUCopyPass *copy_pass;
		SDL_GPUTransferBufferLocation source;
		SDL_GPUBufferRegion destination;
		uint32_t size;

		if (!skin->used || !skin->pieces_dirty || skin->piece_count == 0)
		{
			continue;
		}
		size = (uint32_t)(sizeof(float) * 8 * (size_t)skin->piece_count);
		mapped = SDL_MapGPUTransferBuffer(render->device, skin->piece_transfer, true);
		SDL_memcpy(mapped, skin->pieces, size);
		SDL_UnmapGPUTransferBuffer(render->device, skin->piece_transfer);
		copy_pass = SDL_BeginGPUCopyPass(command_buffer);
		SDL_zero(source);
		source.transfer_buffer = skin->piece_transfer;
		SDL_zero(destination);
		destination.buffer = skin->piece_buffer;
		destination.size = size;
		SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
		SDL_EndGPUCopyPass(copy_pass);
		skin->pieces_dirty = false;
	}
}

// The skinned meshes, lit (with the shadow map) or into the shadow map
static void draw_skins(wb_render_t *render, SDL_GPURenderPass *pass, SDL_GPUCommandBuffer *command_buffer, const frame_uniforms_t *frame,
	const light_uniforms_t *light)
{
	bool any = false;

	for (int k = 0; k < WB_SKINS_MAX; k++)
	{
		const skin_slot_t *skin = &render->skins[k];
		SDL_GPUBufferBinding vertex_binding;
		SDL_GPUBufferBinding index_binding;
		uint32_t first_index = 0;

		if (!skin->used || skin->piece_count == 0 || render->skins_hidden)
		{
			continue;
		}
		if (!any)
		{
			SDL_BindGPUGraphicsPipeline(pass, light != NULL ? render->skin_pipeline : render->skin_shadow_pipeline);
			SDL_PushGPUVertexUniformData(command_buffer, 0, frame, sizeof(*frame));
			if (light != NULL)
			{
				SDL_PushGPUFragmentUniformData(command_buffer, 0, light, sizeof(*light));
			}
			any = true;
		}
		vertex_binding = (SDL_GPUBufferBinding){ skin->vertex_buffer, 0 };
		index_binding = (SDL_GPUBufferBinding){ skin->index_buffer, 0 };
		SDL_BindGPUVertexBuffers(pass, 0, &vertex_binding, 1);
		SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_32BIT);
		SDL_BindGPUVertexStorageBuffers(pass, 0, &skin->piece_buffer, 1);
		for (int m = 0; m < skin->material_count; m++)
		{
			if (skin->index_counts[m] == 0)
			{
				continue;
			}
			if (light != NULL)
			{
				SDL_GPUTextureSamplerBinding bindings[2] = { { render->shadow_texture, render->shadow_sampler },
					{ skin->pictures[m], render->picture_sampler } };

				SDL_BindGPUFragmentSamplers(pass, 0, bindings, 2);
			}
			else
			{
				SDL_GPUTextureSamplerBinding binding = { skin->pictures[m], render->picture_sampler };

				SDL_BindGPUFragmentSamplers(pass, 0, &binding, 1);
			}
			SDL_DrawGPUIndexedPrimitives(pass, skin->index_counts[m], 1, first_index, 0, 0);
			first_index += skin->index_counts[m];
		}
	}
}

void wb_render_set_ui(wb_render_t *render, const wb_ui_vertex_t *vertices, int count)
{
	render->ui_vertex_count = SDL_min(count, UI_VERTICES_MAX);
	SDL_memcpy(render->ui_vertices, vertices, sizeof(wb_ui_vertex_t) * (size_t)render->ui_vertex_count);
}

// The smoke drawn from the furthest in (each laid over what is behind it)

static int compare_smoke_distance(const void *first, const void *second)
{
	const instance_t *a = first;
	const instance_t *b = second;
	float distance_a = 0.0f;
	float distance_b = 0.0f;

	for (int k = 0; k < 3; k++)
	{
		distance_a += (a->position[k] - smoke_sort_eye[k]) * (a->position[k] - smoke_sort_eye[k]);
		distance_b += (b->position[k] - smoke_sort_eye[k]) * (b->position[k] - smoke_sort_eye[k]);
	}
	return distance_a < distance_b ? 1 : (distance_a > distance_b ? -1 : 0);
}

static void draw_effect(wb_render_t *render, SDL_GPURenderPass *pass, SDL_GPUCommandBuffer *command_buffer, int list,
	SDL_GPUGraphicsPipeline *pipeline, const uint32_t first_instances[LIST_COUNT], const void *frame, uint32_t frame_size, const void *light,
	uint32_t light_size)
{
	const mesh_slot_t *sphere = &render->meshes[WB_MESH_SPHERE];
	SDL_GPUBufferBinding vertex_bindings[2];
	SDL_GPUBufferBinding index_binding;

	if (render->meshes[list].instance_count == 0 || pipeline == NULL)
	{
		return;
	}
	SDL_BindGPUGraphicsPipeline(pass, pipeline);
	SDL_PushGPUVertexUniformData(command_buffer, 0, frame, frame_size);
	SDL_PushGPUFragmentUniformData(command_buffer, 0, light, light_size);
	vertex_bindings[0] = (SDL_GPUBufferBinding){ sphere->vertex_buffer, 0 };
	vertex_bindings[1] = (SDL_GPUBufferBinding){ render->instance_buffer, 0 };
	index_binding = (SDL_GPUBufferBinding){ sphere->index_buffer, 0 };
	SDL_BindGPUVertexBuffers(pass, 0, vertex_bindings, 2);
	SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
	SDL_DrawGPUIndexedPrimitives(pass, sphere->index_count, (uint32_t)render->meshes[list].instance_count, 0, 0, first_instances[list]);
}

void wb_render_add(wb_render_t *render, wb_mesh_t mesh, const float position[3], const float rotation[4], const float scale[3], uint32_t color)
{
	mesh_slot_t *slot = &render->meshes[mesh];
	instance_t *instance;

	if (slot->instance_count >= INSTANCES_MAX)
	{
		return;
	}
	instance = &slot->instances[slot->instance_count++];
	SDL_memcpy(instance->position, position, sizeof(float) * 3);
	instance->position[3] = 1.0f;
	SDL_memcpy(instance->rotation, rotation, sizeof(float) * 4);
	SDL_memcpy(instance->scale, scale, sizeof(float) * 3);
	instance->scale[3] = 1.0f;
	color_to_linear(color, instance->color);
	// (the ground is drawn with its grid)
	instance->color[3] = mesh == WB_MESH_TERRAIN ? 0.0f : 1.0f;
}

void wb_render_add_tapered(wb_render_t *render, wb_mesh_t mesh, const float position[3], const float rotation[4], const float scale[3], float taper,
	uint32_t color)
{
	mesh_slot_t *slot = &render->meshes[mesh];

	wb_render_add(render, mesh, position, rotation, scale, color);
	if (slot->instance_count > 0)
	{
		slot->instances[slot->instance_count - 1].scale[3] = taper;
	}
}

// The instances of all meshes into the instance buffer, one mesh after
// another; each mesh's first instance's number
static int upload_instances(wb_render_t *render, SDL_GPUCommandBuffer *command_buffer, uint32_t first_instances[LIST_COUNT])
{
	int total = 0;
	instance_t *mapped;
	SDL_GPUCopyPass *copy_pass;
	SDL_GPUTransferBufferLocation source;
	SDL_GPUBufferRegion destination;

	for (int m = 0; m < LIST_COUNT; m++)
	{
		int count = SDL_min(render->meshes[m].instance_count, INSTANCES_MAX - total);

		first_instances[m] = (uint32_t)total;
		render->meshes[m].instance_count = count;
		total += count;
	}
	if (total == 0)
	{
		return 0;
	}
	mapped = SDL_MapGPUTransferBuffer(render->device, render->instance_transfer, true);
	for (int m = 0; m < LIST_COUNT; m++)
	{
		SDL_memcpy(mapped + first_instances[m], render->meshes[m].instances, sizeof(instance_t) * (size_t)render->meshes[m].instance_count);
	}
	SDL_UnmapGPUTransferBuffer(render->device, render->instance_transfer);
	copy_pass = SDL_BeginGPUCopyPass(command_buffer);
	SDL_zero(source);
	source.transfer_buffer = render->instance_transfer;
	SDL_zero(destination);
	destination.buffer = render->instance_buffer;
	destination.size = (uint32_t)(sizeof(instance_t) * (size_t)total);
	SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
	SDL_EndGPUCopyPass(copy_pass);
	return total;
}

static void draw_meshes(wb_render_t *render, SDL_GPURenderPass *pass, const uint32_t first_instances[LIST_COUNT])
{
	for (int m = 0; m < WB_MESH_COUNT; m++)
	{
		const mesh_slot_t *mesh = &render->meshes[m];
		SDL_GPUBufferBinding vertex_bindings[2];
		SDL_GPUBufferBinding index_binding;

		if (mesh->instance_count == 0 || mesh->vertex_buffer == NULL)
		{
			continue;
		}
		vertex_bindings[0] = (SDL_GPUBufferBinding){ mesh->vertex_buffer, 0 };
		vertex_bindings[1] = (SDL_GPUBufferBinding){ render->instance_buffer, 0 };
		index_binding = (SDL_GPUBufferBinding){ mesh->index_buffer, 0 };
		SDL_BindGPUVertexBuffers(pass, 0, vertex_bindings, 2);
		SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
		SDL_DrawGPUIndexedPrimitives(pass, mesh->index_count, (uint32_t)mesh->instance_count, 0, 0, first_instances[m]);
	}
}

// The textured shapes: the mesh each draws (its buffers are that mesh's),
// and the set of pictures it is drawn with
static wb_mesh_t textured_meshes[TEXTURED_SHAPES] = { WB_MESH_FLAKE_0, WB_MESH_FLAKE_1, WB_MESH_FLAKE_2, WB_MESH_BOX, WB_MESH_TILE,
	WB_MESH_SHARD_0, WB_MESH_SHARD_1, WB_MESH_SHARD_2, WB_MESH_SHARD_0, WB_MESH_SHARD_1, WB_MESH_SHARD_2, WB_MESH_BOX, WB_MESH_PRISM, WB_MESH_BOX, WB_MESH_PRISM,
	WB_MESH_BOX, WB_MESH_SHARD_0, WB_MESH_SHARD_1, WB_MESH_SHARD_2, WB_MESH_BOX, WB_MESH_RIDGE, WB_MESH_BOX, WB_MESH_BOX, WB_MESH_SHARD_0,
	WB_MESH_SHARD_1, WB_MESH_SHARD_2 };
static int textured_sets[TEXTURED_SHAPES] = { WB_PICTURES_PLASTER, WB_PICTURES_PLASTER, WB_PICTURES_PLASTER, WB_PICTURES_PLASTER,
	WB_PICTURES_TILES, WB_PICTURES_PLASTER, WB_PICTURES_PLASTER, WB_PICTURES_PLASTER, WB_PICTURES_TILES, WB_PICTURES_TILES, WB_PICTURES_TILES,
	WB_PICTURES_WOOD, WB_PICTURES_WOOD, WB_PICTURES_TIMBER, WB_PICTURES_TIMBER, WB_PICTURES_DETAILS, WB_PICTURES_DETAILS, WB_PICTURES_DETAILS,
	WB_PICTURES_DETAILS, WB_PICTURES_BRICK, WB_PICTURES_TILES, WB_PICTURES_SHINGLES, WB_PICTURES_SLATES, WB_PICTURES_SLATES, WB_PICTURES_SLATES,
	WB_PICTURES_SLATES };

// The plaster's other colours' shapes: each colour's flakes, box and
// shards, as the first colour's
static void fill_plaster_shapes(void)
{
	static const wb_mesh_t meshes[TEXTURED_PLASTER_MESHES] = { WB_MESH_FLAKE_0, WB_MESH_FLAKE_1, WB_MESH_FLAKE_2, WB_MESH_BOX, WB_MESH_SHARD_0,
		WB_MESH_SHARD_1, WB_MESH_SHARD_2 };

	for (int set = WB_PICTURES_PLASTERS; set < WB_PICTURES_PLASTERS_END; set++)
	{
		for (int m = 0; m < TEXTURED_PLASTER_MESHES; m++)
		{
			int k = TEXTURED_BASE_SHAPES + (set - WB_PICTURES_PLASTERS) * TEXTURED_PLASTER_MESHES + m;

			textured_meshes[k] = meshes[m];
			textured_sets[k] = set;
		}
	}
}

// The textured shapes of a set (-1: all of them), in a pass whose pipeline
// (and pictures) are bound
static void draw_textured(wb_render_t *render, SDL_GPURenderPass *pass, const uint32_t first_instances[LIST_COUNT], int set)
{
	for (int k = 0; k < TEXTURED_SHAPES; k++)
	{
		const mesh_slot_t *list = &render->meshes[LIST_TEXTURED + k];
		const mesh_slot_t *mesh = &render->meshes[textured_meshes[k]];
		SDL_GPUBufferBinding vertex_bindings[2];
		SDL_GPUBufferBinding index_binding;

		if (list->instance_count == 0 || mesh->vertex_buffer == NULL || (set >= 0 && textured_sets[k] != set))
		{
			continue;
		}
		vertex_bindings[0] = (SDL_GPUBufferBinding){ mesh->vertex_buffer, 0 };
		vertex_bindings[1] = (SDL_GPUBufferBinding){ render->instance_buffer, 0 };
		index_binding = (SDL_GPUBufferBinding){ mesh->index_buffer, 0 };
		SDL_BindGPUVertexBuffers(pass, 0, vertex_bindings, 2);
		SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
		SDL_DrawGPUIndexedPrimitives(pass, mesh->index_count, (uint32_t)list->instance_count, 0, 0, first_instances[LIST_TEXTURED + k]);
	}
}

void wb_render_add_textured(wb_render_t *render, wb_textured_t shape, const float position[3], const float rotation[4], const float scale[3],
	const float placing[4])
{
	mesh_slot_t *slot;
	instance_t *instance;

	if ((int)shape < 0 || (int)shape >= TEXTURED_SHAPES)
	{
		return;
	}
	slot = &render->meshes[LIST_TEXTURED + (int)shape];
	if (slot->instances == NULL)
	{
		slot->instances = SDL_malloc(sizeof(instance_t) * INSTANCES_MAX);
	}
	if (slot->instances == NULL || slot->instance_count >= INSTANCES_MAX)
	{
		return;
	}
	instance = &slot->instances[slot->instance_count++];
	SDL_memcpy(instance->position, position, sizeof(float) * 3);
	instance->position[3] = 1.0f;
	SDL_memcpy(instance->rotation, rotation, sizeof(float) * 4);
	SDL_memcpy(instance->scale, scale, sizeof(float) * 3);
	instance->scale[3] = 1.0f;
	SDL_memcpy(instance->color, placing, sizeof(float) * 4);
}

void wb_render_add_textured_tapered(wb_render_t *render, wb_textured_t shape, const float position[3], const float rotation[4], const float scale[3],
	float taper, const float placing[4])
{
	mesh_slot_t *slot;

	wb_render_add_textured(render, shape, position, rotation, scale, placing);
	if ((int)shape >= 0 && (int)shape < TEXTURED_SHAPES)
	{
		slot = &render->meshes[LIST_TEXTURED + (int)shape];
		if (slot->instance_count > 0)
		{
			slot->instances[slot->instance_count - 1].scale[3] = taper;
		}
	}
}

bool wb_render_add_pictured(wb_render_t *render, wb_mesh_t mesh, int set, const float position[3], const float rotation[4], const float scale[3],
	const float placing[4])
{
	if (set < 0 || set >= WB_PICTURE_SETS || render->pictures[set][0] == NULL)
	{
		return false;
	}
	for (int k = 0; k < TEXTURED_SHAPES; k++)
	{
		if (textured_meshes[k] == mesh && textured_sets[k] == set)
		{
			wb_render_add_textured(render, (wb_textured_t)k, position, rotation, scale, placing);
			return true;
		}
	}
	return false;
}

bool wb_render_set_pictures(wb_render_t *render, int set, const uint8_t *const pictures[3], const int sizes[3][2])
{
	bool all = true;

	if (set < 0 || set >= WB_PICTURE_SETS)
	{
		return false;
	}
	SDL_WaitForGPUIdle(render->device);
	for (int k = 0; k < 3; k++)
	{
		SDL_GPUTexture *texture = make_mipmapped_texture(render, pictures[k], sizes[k][0], sizes[k][1]);

		if (texture == NULL)
		{
			all = false;
			continue;
		}
		if (render->pictures[set][k] != NULL)
		{
			SDL_ReleaseGPUTexture(render->device, render->pictures[set][k]);
		}
		render->pictures[set][k] = texture;
	}
	return all;
}

static bool save_picture(wb_render_t *render, const char *png_path)
{
	uint8_t *pixels = SDL_MapGPUTransferBuffer(render->device, render->download_transfer, false);
	bool saved;

	if (pixels == NULL)
	{
		return false;
	}
	saved = stbi_write_png(png_path, render->width, render->height, 4, pixels, render->width * 4) != 0;
	SDL_UnmapGPUTransferBuffer(render->device, render->download_transfer);
	if (!saved)
	{
		SDL_Log("Render: %s could not be written", png_path);
	}
	return saved;
}

void wb_render_set_most_height(wb_render_t *render, int height)
{
	render->most_height = height;
}

bool wb_render_end_frame(wb_render_t *render, const wb_camera_t *camera, const char *png_path)
{
	const float sun_direction[3] = { 0.42f, 0.80f, 0.43f };
	SDL_GPUCommandBuffer *command_buffer;
	SDL_GPUTexture *swapchain_texture = NULL;
	uint32_t swapchain_width = 0;
	uint32_t swapchain_height = 0;
	uint32_t first_instances[LIST_COUNT];
	frame_uniforms_t frame;
	light_uniforms_t light;
	float view[16];
	float projection[16];
	float light_view[16];
	float light_projection[16];
	float light_eye[3];
	float sun[3];
	SDL_GPUDepthStencilTargetInfo depth_target;
	SDL_GPUColorTargetInfo color_target;
	SDL_GPURenderPass *pass;
	SDL_GPUTextureSamplerBinding shadow_binding;
	SDL_GPUTexture *final_texture;
	const float sky[3] = { 0.62f, 0.74f, 0.88f };

	// The window resized: the targets with it
	if (render->window != NULL)
	{
		int width;
		int height;

		SDL_GetWindowSizeInPixels(render->window, &width, &height);
		if (render->most_height > 0 && height > render->most_height)
		{
			width = (int)((int64_t)width * render->most_height / height);
			height = render->most_height;
		}
		if (width > 0 && height > 0 && (width != render->width || height != render->height))
		{
			SDL_WaitForGPUIdle(render->device);
			if (!make_targets(render, width, height))
			{
				return false;
			}
		}
	}
	command_buffer = SDL_AcquireGPUCommandBuffer(render->device);
	if (command_buffer == NULL)
	{
		return false;
	}
	SDL_memcpy(smoke_sort_eye, camera->eye, sizeof(smoke_sort_eye));
	SDL_qsort(render->meshes[LIST_SMOKE].instances, (size_t)render->meshes[LIST_SMOKE].instance_count, sizeof(instance_t), compare_smoke_distance);
	upload_instances(render, command_buffer, first_instances);
	upload_skins(render, command_buffer);
	if (render->overlay_command_count > 0)
	{
		uint8_t *mapped = SDL_MapGPUTransferBuffer(render->device, render->overlay_transfer, true);
		uint32_t vertex_bytes = (uint32_t)(sizeof(wb_ui_vertex_t) * (size_t)render->overlay_vertex_count);
		uint32_t index_bytes = (uint32_t)(sizeof(uint32_t) * (size_t)render->overlay_index_count);
		SDL_GPUCopyPass *copy_pass;
		SDL_GPUTransferBufferLocation source;
		SDL_GPUBufferRegion destination;

		SDL_memcpy(mapped, render->overlay_vertices, vertex_bytes);
		SDL_memcpy(mapped + vertex_bytes, render->overlay_indices, index_bytes);
		SDL_UnmapGPUTransferBuffer(render->device, render->overlay_transfer);
		copy_pass = SDL_BeginGPUCopyPass(command_buffer);
		SDL_zero(source);
		source.transfer_buffer = render->overlay_transfer;
		SDL_zero(destination);
		destination.buffer = render->overlay_vertex_buffer;
		destination.size = vertex_bytes;
		SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
		source.offset = vertex_bytes;
		destination.buffer = render->overlay_index_buffer;
		destination.size = index_bytes;
		SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
		SDL_EndGPUCopyPass(copy_pass);
	}
	SDL_qsort(render->smoke_particles, (size_t)render->smoke_particle_count, sizeof(particle_t), compare_particle_distance);
	if (render->glow_particle_count + render->smoke_particle_count > 0)
	{
		particle_t *mapped = SDL_MapGPUTransferBuffer(render->device, render->particle_transfer, true);
		SDL_GPUCopyPass *copy_pass;
		SDL_GPUTransferBufferLocation source;
		SDL_GPUBufferRegion destination;

		SDL_memcpy(mapped, render->glow_particles, sizeof(particle_t) * (size_t)render->glow_particle_count);
		SDL_memcpy(mapped + render->glow_particle_count, render->smoke_particles, sizeof(particle_t) * (size_t)render->smoke_particle_count);
		SDL_UnmapGPUTransferBuffer(render->device, render->particle_transfer);
		copy_pass = SDL_BeginGPUCopyPass(command_buffer);
		SDL_zero(source);
		source.transfer_buffer = render->particle_transfer;
		SDL_zero(destination);
		destination.buffer = render->particle_buffer;
		destination.size = (uint32_t)(sizeof(particle_t) * (size_t)(render->glow_particle_count + render->smoke_particle_count));
		SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
		SDL_EndGPUCopyPass(copy_pass);
	}
	if (render->ui_vertex_count > 0)
	{
		void *mapped = SDL_MapGPUTransferBuffer(render->device, render->ui_transfer, true);
		SDL_GPUCopyPass *copy_pass;
		SDL_GPUTransferBufferLocation source;
		SDL_GPUBufferRegion destination;

		SDL_memcpy(mapped, render->ui_vertices, sizeof(wb_ui_vertex_t) * (size_t)render->ui_vertex_count);
		SDL_UnmapGPUTransferBuffer(render->device, render->ui_transfer);
		copy_pass = SDL_BeginGPUCopyPass(command_buffer);
		SDL_zero(source);
		source.transfer_buffer = render->ui_transfer;
		SDL_zero(destination);
		destination.buffer = render->ui_vertex_buffer;
		destination.size = (uint32_t)(sizeof(wb_ui_vertex_t) * (size_t)render->ui_vertex_count);
		SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
		SDL_EndGPUCopyPass(copy_pass);
	}
	if (render->water_dirty && render->water_any)
	{
		uint32_t size = (uint32_t)(sizeof(water_vertex_t) * (size_t)(render->water_cells + 1) * (size_t)(render->water_cells + 1));
		void *mapped = SDL_MapGPUTransferBuffer(render->device, render->water_transfer, true);
		SDL_GPUCopyPass *copy_pass;
		SDL_GPUTransferBufferLocation source;
		SDL_GPUBufferRegion destination;

		SDL_memcpy(mapped, render->water_vertices, size);
		SDL_UnmapGPUTransferBuffer(render->device, render->water_transfer);
		copy_pass = SDL_BeginGPUCopyPass(command_buffer);
		SDL_zero(source);
		source.transfer_buffer = render->water_transfer;
		SDL_zero(destination);
		destination.buffer = render->water_vertex_buffer;
		destination.size = size;
		SDL_UploadToGPUBuffer(copy_pass, &source, &destination, true);
		SDL_EndGPUCopyPass(copy_pass);
		render->water_dirty = false;
	}

	// The matrices: the camera's, and the sun's box round the shadows' bounds
	SDL_memcpy(sun, sun_direction, sizeof(sun));
	wb_vector_normalize(sun);
	wb_matrix_look_at(camera->eye, camera->target, view);
	wb_matrix_perspective(camera->vertical_field_of_view_degrees * SDL_PI_F / 180.0f, (float)render->width / (float)render->height, 0.1f,
		500.0f, projection);
	wb_matrix_multiply(projection, view, frame.view_projection);
	for (int k = 0; k < 3; k++)
	{
		light_eye[k] = render->shadow_center[k] + sun[k] * render->shadow_radius * 2.0f;
	}
	wb_matrix_look_at(light_eye, render->shadow_center, light_view);
	wb_matrix_orthographic(-render->shadow_radius, render->shadow_radius, -render->shadow_radius, render->shadow_radius, 0.1f,
		render->shadow_radius * 4.0f, light_projection);
	wb_matrix_multiply(light_projection, light_view, frame.light_view_projection);

	// The shadow map
	SDL_zero(depth_target);
	depth_target.texture = render->shadow_texture;
	depth_target.clear_depth = 1.0f;
	depth_target.load_op = SDL_GPU_LOADOP_CLEAR;
	depth_target.store_op = SDL_GPU_STOREOP_STORE;
	pass = SDL_BeginGPURenderPass(command_buffer, NULL, 0, &depth_target);
	SDL_BindGPUGraphicsPipeline(pass, render->shadow_pipeline);
	SDL_PushGPUVertexUniformData(command_buffer, 0, &frame, sizeof(frame));
	draw_meshes(render, pass, first_instances);
	draw_textured(render, pass, first_instances, -1);
	draw_skins(render, pass, command_buffer, &frame, NULL);
	SDL_EndGPURenderPass(pass);

	// The scene
	SDL_zero(light);
	SDL_memcpy(light.sun_direction, sun, sizeof(sun));
	light.sun_color[0] = 2.6f;
	light.sun_color[1] = 2.45f;
	light.sun_color[2] = 2.2f;
	for (int k = 0; k < 3; k++)
	{
		light.sky_color[k] = srgb_to_linear(sky[k]) * 0.9f;
		light.fog_color[k] = srgb_to_linear(sky[k]);
	}
	light.ground_color[0] = 0.12f;
	light.ground_color[1] = 0.11f;
	light.ground_color[2] = 0.09f;
	SDL_memcpy(light.eye, camera->eye, sizeof(float) * 3);
	light.shadow_texel[0] = 1.0f / (float)SHADOW_MAP_SIZE;
	if (render->flash)
	{
		SDL_memcpy(light.flash_position, render->flash_position, sizeof(float) * 3);
		light.flash_position[3] = 1.0f;
		SDL_memcpy(light.flash_color, render->flash_color, sizeof(float) * 3);
	}
	SDL_zero(color_target);
	color_target.texture = render->color_texture;
	color_target.clear_color = (SDL_FColor){ sky[0], sky[1], sky[2], 1.0f };
	color_target.load_op = SDL_GPU_LOADOP_CLEAR;
	color_target.store_op = SDL_GPU_STOREOP_STORE;
	SDL_zero(depth_target);
	depth_target.texture = render->depth_texture;
	depth_target.clear_depth = 1.0f;
	depth_target.load_op = SDL_GPU_LOADOP_CLEAR;
	depth_target.store_op = SDL_GPU_STOREOP_DONT_CARE;
	pass = SDL_BeginGPURenderPass(command_buffer, &color_target, 1, &depth_target);
	SDL_BindGPUGraphicsPipeline(pass, render->scene_pipeline);
	SDL_PushGPUVertexUniformData(command_buffer, 0, &frame, sizeof(frame));
	SDL_PushGPUFragmentUniformData(command_buffer, 0, &light, sizeof(light));
	shadow_binding.texture = render->shadow_texture;
	shadow_binding.sampler = render->shadow_sampler;
	SDL_BindGPUFragmentSamplers(pass, 0, &shadow_binding, 1);
	draw_meshes(render, pass, first_instances);
	for (int set = 0; set < WB_PICTURE_SETS && render->plaster_pipeline != NULL; set++)
	{
		SDL_GPUTextureSamplerBinding picture_bindings[4] = {
			{ render->shadow_texture, render->shadow_sampler },
			{ render->pictures[set][0], render->picture_sampler },
			{ render->pictures[set][1], render->picture_sampler },
			{ render->pictures[set][2], render->picture_sampler },
		};

		if (render->pictures[set][0] == NULL || render->pictures[set][1] == NULL || render->pictures[set][2] == NULL)
		{
			continue;
		}
		SDL_BindGPUGraphicsPipeline(pass, render->plaster_pipeline);
		SDL_PushGPUVertexUniformData(command_buffer, 0, &frame, sizeof(frame));
		SDL_PushGPUFragmentUniformData(command_buffer, 0, &light, sizeof(light));
		SDL_BindGPUFragmentSamplers(pass, 0, picture_bindings, 4);
		draw_textured(render, pass, first_instances, set);
	}
	draw_skins(render, pass, command_buffer, &frame, &light);
	if (render->water_any && render->water_pipeline != NULL)
	{
		SDL_GPUBufferBinding vertex_binding = { render->water_vertex_buffer, 0 };
		SDL_GPUBufferBinding index_binding = { render->water_index_buffer, 0 };

		SDL_BindGPUGraphicsPipeline(pass, render->water_pipeline);
		SDL_PushGPUVertexUniformData(command_buffer, 0, &frame, sizeof(frame));
		SDL_PushGPUFragmentUniformData(command_buffer, 0, &light, sizeof(light));
		SDL_BindGPUFragmentSamplers(pass, 0, &shadow_binding, 1);
		SDL_BindGPUVertexBuffers(pass, 0, &vertex_binding, 1);
		SDL_BindGPUIndexBuffer(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
		SDL_DrawGPUIndexedPrimitives(pass, render->water_index_count, 1, 0, 0, 0);
	}
	draw_effect(render, pass, command_buffer, LIST_SMOKE, render->smoke_pipeline, first_instances, &frame, sizeof(frame), &light, sizeof(light));
	draw_effect(render, pass, command_buffer, LIST_FIRE, render->fire_pipeline, first_instances, &frame, sizeof(frame), &light, sizeof(light));
	if (render->glow_particle_count + render->smoke_particle_count > 0)
	{
		particle_frame_t particle_frame;
		SDL_GPUBufferBinding particle_binding = { render->particle_buffer, 0 };

		// (the camera's right and up: the view matrix' first two rows)
		SDL_memcpy(particle_frame.view_projection, frame.view_projection, sizeof(particle_frame.view_projection));
		particle_frame.camera_right[0] = view[0];
		particle_frame.camera_right[1] = view[4];
		particle_frame.camera_right[2] = view[8];
		particle_frame.camera_right[3] = 0.0f;
		particle_frame.camera_up[0] = view[1];
		particle_frame.camera_up[1] = view[5];
		particle_frame.camera_up[2] = view[9];
		particle_frame.camera_up[3] = 0.0f;
		if (render->smoke_particle_count > 0 && render->smoke_particle_pipeline != NULL)
		{
			SDL_BindGPUGraphicsPipeline(pass, render->smoke_particle_pipeline);
			SDL_PushGPUVertexUniformData(command_buffer, 0, &particle_frame, sizeof(particle_frame));
			SDL_PushGPUFragmentUniformData(command_buffer, 0, &light, sizeof(light));
			SDL_BindGPUVertexBuffers(pass, 0, &particle_binding, 1);
			SDL_DrawGPUPrimitives(pass, 6, (uint32_t)render->smoke_particle_count, 0, (uint32_t)render->glow_particle_count);
		}
		if (render->glow_particle_count > 0 && render->glow_particle_pipeline != NULL)
		{
			SDL_BindGPUGraphicsPipeline(pass, render->glow_particle_pipeline);
			SDL_PushGPUVertexUniformData(command_buffer, 0, &particle_frame, sizeof(particle_frame));
			SDL_BindGPUVertexBuffers(pass, 0, &particle_binding, 1);
			SDL_DrawGPUPrimitives(pass, 6, (uint32_t)render->glow_particle_count, 0, 0);
		}
	}
	SDL_EndGPURenderPass(pass);

	// The shock waves: the picture read again, bent round each
	final_texture = render->color_texture;
	if (render->shock_wave_count > 0 && render->post_pipeline != NULL)
	{
		shock_uniforms_t shock;
		SDL_GPUTextureSamplerBinding scene_binding;
		int count = 0;

		SDL_zero(shock);
		for (int i = 0; i < render->shock_wave_count; i++)
		{
			const shock_wave_t *wave = &render->shock_waves[i];
			float clip[4];

			for (int row = 0; row < 4; row++)
			{
				clip[row] = frame.view_projection[row] * wave->position[0] + frame.view_projection[4 + row] * wave->position[1]
					+ frame.view_projection[8 + row] * wave->position[2] + frame.view_projection[12 + row];
			}
			if (clip[3] < 0.1f)
			{
				continue;
			}
			shock.rings[count][0] = (0.5f + 0.5f * clip[0] / clip[3]) * (float)render->width;
			shock.rings[count][1] = (0.5f - 0.5f * clip[1] / clip[3]) * (float)render->height;
			// (meters to pixels at its distance: the projection's focal length)
			shock.rings[count][2] = wave->radius * projection[5] * 0.5f * (float)render->height / clip[3];
			shock.rings[count][3] = wave->strength * 22.0f * (float)render->height / 720.0f;
			count++;
		}
		shock.info[0] = (float)count;
		shock.info[1] = 10.0f * (float)render->height / 720.0f;
		shock.info[2] = 1.0f / (float)render->width;
		shock.info[3] = 1.0f / (float)render->height;
		if (count > 0)
		{
			SDL_zero(color_target);
			color_target.texture = render->post_texture;
			color_target.load_op = SDL_GPU_LOADOP_DONT_CARE;
			color_target.store_op = SDL_GPU_STOREOP_STORE;
			pass = SDL_BeginGPURenderPass(command_buffer, &color_target, 1, NULL);
			SDL_BindGPUGraphicsPipeline(pass, render->post_pipeline);
			SDL_PushGPUFragmentUniformData(command_buffer, 0, &shock, sizeof(shock));
			scene_binding.texture = render->color_texture;
			scene_binding.sampler = render->post_sampler;
			SDL_BindGPUFragmentSamplers(pass, 0, &scene_binding, 1);
			SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
			SDL_EndGPURenderPass(pass);
			final_texture = render->post_texture;
		}
	}

	// The interface, over all of it, and the overlay over that
	if ((render->ui_vertex_count > 0 || render->overlay_command_count > 0) && render->ui_pipeline != NULL && render->ui_texture != NULL)
	{
		const float pixel_to_clip[4] = { 2.0f / (float)render->width, 2.0f / (float)render->height, 0.0f, 0.0f };
		SDL_GPUBufferBinding vertex_binding = { render->ui_vertex_buffer, 0 };
		SDL_GPUTextureSamplerBinding atlas_binding = { render->ui_texture, render->post_sampler };

		SDL_zero(color_target);
		color_target.texture = final_texture;
		color_target.load_op = SDL_GPU_LOADOP_LOAD;
		color_target.store_op = SDL_GPU_STOREOP_STORE;
		pass = SDL_BeginGPURenderPass(command_buffer, &color_target, 1, NULL);
		SDL_BindGPUGraphicsPipeline(pass, render->ui_pipeline);
		SDL_PushGPUVertexUniformData(command_buffer, 0, pixel_to_clip, sizeof(pixel_to_clip));
		SDL_BindGPUFragmentSamplers(pass, 0, &atlas_binding, 1);
		if (render->ui_vertex_count > 0)
		{
			SDL_BindGPUVertexBuffers(pass, 0, &vertex_binding, 1);
			SDL_DrawGPUPrimitives(pass, (uint32_t)render->ui_vertex_count, 1, 0, 0);
		}
		if (render->overlay_command_count > 0 && render->overlay_font != NULL)
		{
			SDL_GPUBufferBinding overlay_vertices = { render->overlay_vertex_buffer, 0 };
			SDL_GPUBufferBinding overlay_indices = { render->overlay_index_buffer, 0 };
			SDL_GPUTextureSamplerBinding font_binding = { render->overlay_font, render->post_sampler };

			SDL_BindGPUFragmentSamplers(pass, 0, &font_binding, 1);
			SDL_BindGPUVertexBuffers(pass, 0, &overlay_vertices, 1);
			SDL_BindGPUIndexBuffer(pass, &overlay_indices, SDL_GPU_INDEXELEMENTSIZE_32BIT);
			for (int c = 0; c < render->overlay_command_count; c++)
			{
				const wb_overlay_command_t *command = &render->overlay_commands[c];
				int left = SDL_max((int)SDL_floorf(command->clip[0]), 0);
				int top = SDL_max((int)SDL_floorf(command->clip[1]), 0);
				int right = SDL_min((int)SDL_ceilf(command->clip[0] + command->clip[2]), render->width);
				int bottom = SDL_min((int)SDL_ceilf(command->clip[1] + command->clip[3]), render->height);
				SDL_Rect clip;

				if (right <= left || bottom <= top)
				{
					continue;
				}
				clip.x = left;
				clip.y = top;
				clip.w = right - left;
				clip.h = bottom - top;
				SDL_SetGPUScissor(pass, &clip);
				SDL_DrawGPUIndexedPrimitives(pass, command->index_count, 1, command->first_index, 0, 0);
			}
		}
		SDL_EndGPURenderPass(pass);
	}

	// To the window
	if (render->window != NULL && SDL_WaitAndAcquireGPUSwapchainTexture(command_buffer, render->window, &swapchain_texture, &swapchain_width,
		&swapchain_height) && swapchain_texture != NULL)
	{
		SDL_GPUBlitInfo blit;

		SDL_zero(blit);
		blit.source.texture = final_texture;
		blit.source.w = (uint32_t)render->width;
		blit.source.h = (uint32_t)render->height;
		blit.destination.texture = swapchain_texture;
		blit.destination.w = swapchain_width;
		blit.destination.h = swapchain_height;
		blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
		blit.filter = SDL_GPU_FILTER_LINEAR;
		SDL_BlitGPUTexture(command_buffer, &blit);
	}
	// To a file
	if (png_path != NULL)
	{
		SDL_GPUCopyPass *copy_pass = SDL_BeginGPUCopyPass(command_buffer);
		SDL_GPUTextureRegion source;
		SDL_GPUTextureTransferInfo destination;
		SDL_GPUFence *fence;

		SDL_zero(source);
		source.texture = final_texture;
		source.w = (uint32_t)render->width;
		source.h = (uint32_t)render->height;
		source.d = 1;
		SDL_zero(destination);
		destination.transfer_buffer = render->download_transfer;
		SDL_DownloadFromGPUTexture(copy_pass, &source, &destination);
		SDL_EndGPUCopyPass(copy_pass);
		fence = SDL_SubmitGPUCommandBufferAndAcquireFence(command_buffer);
		if (fence == NULL)
		{
			return false;
		}
		SDL_WaitForGPUFences(render->device, true, &fence, 1);
		SDL_ReleaseGPUFence(render->device, fence);
		return save_picture(render, png_path);
	}
	return SDL_SubmitGPUCommandBuffer(command_buffer);
}

void wb_render_hide_skins(wb_render_t *render, bool hidden)
{
	render->skins_hidden = hidden;
}
