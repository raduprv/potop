// Grass, blades made on the GPU every frame. See grass.h.

#include "grass.h"

#include <SDL3/SDL.h>

#include "lights.h"
#include "math3d.h"

// grass.comp's modes, and its blades
#define GRASS_CLEAR 1
#define GRASS_SCATTER 2
#define GRASS_ARGUMENTS 3
#define GRASS_BLADE_FLOATS 8
#define GRASS_THREADS 256
#define GRASS_MAXIMUM_GROUPS 65535u
// The rings: at most this many (each twice as far as the one before)
#define GRASS_MAXIMUM_LEVELS 10
// Out to here (of the distance, within these bounds) every blade of the
// fine grid shows; farther, they thin out with the square of the distance
#define GRASS_FULL_SHARE 0.25f
#define GRASS_FULL_MINIMUM_METERS 6.0f
#define GRASS_FULL_MAXIMUM_METERS 20.0f
// The blades a frame may write at most, whatever the settings ask
#define GRASS_MAXIMUM_BLADES (4u * 1024u * 1024u)
// Blades bow this far (radians) in a gale
#define GRASS_GALE_BOW 0.9f

// grass.comp's block (std140)
typedef struct
{
	float planes[24];
	float eye[4];
	float grid[4];
	float grid_origin[4];
	float map[4];
	float slopes[4];
	float terrain[4];
	float blade[4];
	int32_t control[4];
	float material_patches[MATERIAL_COUNT][4];
	float view_projection[16];             // the camera's the pyramid was made with (depth 0..1)
	float hiz_size[4];                     // level 0's width and height, the level count, 1 if it is there
	float look[4];                         // the blades' color: the grass material's first layer, its macro repeats per meter, the variation's strength, its hue's
	float tint[4];                         // rgb: multiplies the ground's grass color; w: the share of dry blades
	float coarse[4];                       // from how far off a blade is one triangle (the far list), how much wider then
	float mask_window[4];                  // the grass mask's (grass_mask_window)
	float density[4];                      // the full radius (m), how much denser nearest the eye, out to how far (m), the falloff past the full radius
	int32_t hiz_levels[HIZ_MAX_LEVELS][4]; // the pyramid's levels (hiz_level_table)
} grass_scatter_uniforms_t;

SDL_COMPILE_TIME_ASSERT(grass_scatter_uniforms_size, sizeof(grass_scatter_uniforms_t) == 224 + 16 * MATERIAL_COUNT + 160 + 16 * HIZ_MAX_LEVELS);

// grass.vert's block (std140, vertex slot 1)
typedef struct
{
	float wind[4];
	float gusts[4];
	float coarse[4];
} grass_draw_uniforms_t;

// The watch (render.debug_grass_watch): the blades are made anew each
// frame from what the scatter is given and nothing else, so the same eye
// over the same ground gives the same blades; when they come out otherwise
// (all the blades' own leans and shades changed at once), something it was
// given changed. Each frame, what it is given is held against the frame
// before's and what differs told in the log: its numbers that have nothing
// to do with where the eye is (the grid's spacing, the densities, the
// map's, the look's, the mask's window, the buffer's size) whenever they
// change; those that follow the eye (the rings' squares, the pyramid's
// matrix) only while the eye is still. And the textures and buffers it
// reads, by which they are (one made anew, another in its place); what is
// in them it cannot see: if the grass changes and the log says nothing, it
// is that.
#define WATCH_LEVELS 16
#define WATCH_RESOURCES 20

typedef struct
{
	bool valid;
	grass_scatter_uniforms_t uniforms;
	float levels[WATCH_LEVELS][7];         // each ring's spacing, level, columns, ring radius, first x, first z, rows
	int level_count;
	const void *resources[WATCH_RESOURCES];
	uint32_t blade_capacity;
	bool use_subgroups;
} grass_watch_t;

static void watch_floats(const char *name, const float *now, const float *before, int count)
{
	if (SDL_memcmp(now, before, sizeof(float) * (size_t)count) == 0)
	{
		return;
	}
	for (int i = 0; i < count; i++)
	{
		if (SDL_memcmp(&now[i], &before[i], sizeof(float)) != 0)
		{
			SDL_Log("Grass watch: %s[%d] changed: %.9g -> %.9g", name, i, (double)before[i], (double)now[i]);
		}
	}
}

// (the scatter's block as the first ring was sent it, each ring's own
// numbers, and what it reads)
static void watch_scatter(grass_t *grass, const grass_scatter_uniforms_t *uniforms, const float levels[][7], int level_count,
	const grass_world_t *world)
{
	static const char *const resource_names[WATCH_RESOURCES] =
	{
		"height_texture", "water_texture", "flow_texture", "soil_weight_texture", "normal_texture", "surface_texture", "material_texture",
		"overlay_texture", "variation_texture", "material_color_array", "cloud_shadow_texture", "sky_occlusion_texture", "sky_layers_texture",
		"sky_bounce_texture", "mask_buffer", "near_shadow_texture", "the depth pyramid's buffer", "blade_buffer", "-", "-"
	};
	const void *resources[WATCH_RESOURCES] =
	{
		world->height_texture, world->water_texture, world->flow_texture, world->soil_weight_texture, world->normal_texture,
		world->surface_texture, world->material_texture, world->overlay_texture, world->variation_texture, world->material_color_array,
		world->cloud_shadow_texture, world->sky_occlusion_texture, world->sky_layers_texture, world->sky_bounce_texture, world->mask_buffer,
		// (not the far shadow map: it is drawn into a second texture and the
		// two swapped, every few seconds)
		world->near_shadow_texture,
		world->occlusion != NULL && world->occlusion->ready ? (const void *)hiz_buffer(world->occlusion) : NULL, grass->blade_buffer, NULL, NULL
	};
	grass_watch_t *watch = grass->watch;
	bool eye_still;

	if (watch == NULL)
	{
		watch = SDL_calloc(1, sizeof(*watch));
		grass->watch = watch;
		if (watch == NULL)
		{
			return;
		}
	}
	level_count = SDL_min(level_count, WATCH_LEVELS);
	if (watch->valid)
	{
		eye_still = SDL_memcmp(uniforms->eye, watch->uniforms.eye, sizeof(uniforms->eye)) == 0
			&& SDL_memcmp(uniforms->planes, watch->uniforms.planes, sizeof(uniforms->planes)) == 0;
		// (whatever the eye does)
		watch_floats("grid_origin (2: the fine grid's spacing, 3: the buffer's blades)", &uniforms->grid_origin[2], &watch->uniforms.grid_origin[2], 2);
		watch_floats("map", uniforms->map, watch->uniforms.map, 4);
		watch_floats("slopes", uniforms->slopes, watch->uniforms.slopes, 4);
		watch_floats("terrain", uniforms->terrain, watch->uniforms.terrain, 4);
		// (blade's 2 and 3 are the sun's way: it moves all day)
		watch_floats("blade (height, width)", uniforms->blade, watch->uniforms.blade, 2);
		watch_floats("material_patches", &uniforms->material_patches[0][0], &watch->uniforms.material_patches[0][0], MATERIAL_COUNT * 4);
		watch_floats("look", uniforms->look, watch->uniforms.look, 4);
		watch_floats("tint", uniforms->tint, watch->uniforms.tint, 4);
		watch_floats("coarse", uniforms->coarse, watch->uniforms.coarse, 4);
		watch_floats("mask_window", uniforms->mask_window, watch->uniforms.mask_window, 4);
		watch_floats("density", uniforms->density, watch->uniforms.density, 4);
		watch_floats("the eye's reach (eye[3])", &uniforms->eye[3], &watch->uniforms.eye[3], 1);
		if (uniforms->control[1] != watch->uniforms.control[1] || uniforms->control[2] != watch->uniforms.control[2])
		{
			SDL_Log("Grass watch: control changed: the material map %d -> %d, the overlay %d -> %d", watch->uniforms.control[1],
				uniforms->control[1], watch->uniforms.control[2], uniforms->control[2]);
		}
		if (grass->use_subgroups != watch->use_subgroups)
		{
			SDL_Log("Grass watch: the subgroups' shader %s", grass->use_subgroups ? "taken" : "left");
		}
		if (grass->blade_capacity != watch->blade_capacity)
		{
			SDL_Log("Grass watch: the blades' buffer %u -> %u blades", watch->blade_capacity, grass->blade_capacity);
		}
		for (int i = 0; i < WATCH_RESOURCES; i++)
		{
			if (resources[i] != watch->resources[i])
			{
				SDL_Log("Grass watch: %s is another (%p -> %p)", resource_names[i], watch->resources[i], resources[i]);
			}
		}
		// (what follows the eye: only while it is still)
		if (eye_still)
		{
			watch_floats("view_projection (the depth pyramid's)", uniforms->view_projection, watch->uniforms.view_projection, 16);
			watch_floats("hiz_size", uniforms->hiz_size, watch->uniforms.hiz_size, 4);
			if (level_count != watch->level_count)
			{
				SDL_Log("Grass watch: the rings %d -> %d (the eye still)", watch->level_count, level_count);
			}
			for (int level = 0; level < SDL_min(level_count, watch->level_count); level++)
			{
				char name[96];

				SDL_snprintf(name, sizeof(name), "ring %d (spacing, level, columns, ring radius, first x, first z, rows; the eye still)", level);
				watch_floats(name, levels[level], watch->levels[level], 7);
			}
		}
	}
	watch->valid = true;
	watch->uniforms = *uniforms;
	SDL_memcpy(watch->levels, levels, sizeof(float) * 7 * (size_t)level_count);
	watch->level_count = level_count;
	SDL_memcpy(watch->resources, resources, sizeof(resources));
	watch->blade_capacity = grass->blade_capacity;
	watch->use_subgroups = grass->use_subgroups;
}

bool grass_create(grass_t *grass)
{
	gpu_compute_layout_t layout;
	gpu_pipeline_info_t info;
	static const SDL_GPUVertexBufferDescription buffers[1] =
	{
		{ 0, sizeof(float) * GRASS_BLADE_FLOATS, SDL_GPU_VERTEXINPUTRATE_INSTANCE, 0 },
	};
	static const SDL_GPUVertexAttribute attributes[2] =
	{
		{ 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT4, 0 },
		{ 1, 0, SDL_GPU_VERTEXELEMENTFORMAT_UINT4, sizeof(uint32_t) * 4 },
	};

	SDL_zerop(grass);
	SDL_zero(layout);
	layout.samplers = 16;
	layout.readonly_storage_buffers = 2;
	layout.readwrite_storage_buffers = 2;
	layout.uniform_buffers = 2;
	layout.threads_x = GRASS_THREADS;
	grass->scatter_pipeline = gpu_load_compute("grass.comp", &layout);
	grass->map_scatter_pipeline = gpu_load_compute("grass_map.comp", &layout);
	if (gpu.vulkan_11)
	{
		grass->scatter_subgroups_pipeline = gpu_load_compute("grass.comp.subgroups", &layout);
		grass->map_scatter_subgroups_pipeline = gpu_load_compute("grass_map.comp.subgroups", &layout);
	}
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("grass.vert", 0, 0, 2);
	info.fragment_shader = gpu_load_shader("grass.frag", 3, LIGHTS_STORAGE_BUFFERS, 1);
	info.vertex_buffers = buffers;
	info.vertex_buffer_count = 1;
	info.vertex_attributes = attributes;
	info.vertex_attribute_count = 2;
	info.primitive = SDL_GPU_PRIMITIVETYPE_TRIANGLESTRIP;
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.depth_test = true;
	info.depth_write = true;
	if (info.vertex_shader != NULL && info.fragment_shader != NULL)
	{
		info.multisampled = true;
		grass->pipeline = gpu_make_pipeline(&info, "grass");
	}
	if (info.vertex_shader != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, info.vertex_shader);
	}
	if (info.fragment_shader != NULL)
	{
		SDL_ReleaseGPUShader(gpu.device, info.fragment_shader);
	}
	grass->count_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
		sizeof(uint32_t) * 16);
	// (two draws: the near blades', the far ones')
	grass->argument_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDIRECT, sizeof(uint32_t) * 8);
	grass->no_occlusion_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, sizeof(float) * 4);
	grass->failed = grass->scatter_pipeline == NULL || grass->pipeline == NULL || grass->count_buffer == NULL || grass->argument_buffer == NULL
		|| grass->no_occlusion_buffer == NULL;
	if (grass->failed)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Grass: its shaders or buffers are not there; no grass");
	}
	return !grass->failed;
}

void grass_destroy(grass_t *grass)
{
	SDL_GPUBuffer *buffers[4] = { grass->blade_buffer, grass->count_buffer, grass->argument_buffer, grass->no_occlusion_buffer };

	SDL_free(grass->watch);
	grass->watch = NULL;
	for (int i = 0; i < 4; i++)
	{
		if (buffers[i] != NULL)
		{
			gpu_release_buffer(buffers[i]);
		}
	}
	if (grass->scatter_subgroups_pipeline != NULL)
	{
		SDL_ReleaseGPUComputePipeline(gpu.device, grass->scatter_subgroups_pipeline);
	}
	if (grass->map_scatter_subgroups_pipeline != NULL)
	{
		SDL_ReleaseGPUComputePipeline(gpu.device, grass->map_scatter_subgroups_pipeline);
	}
	if (grass->map_scatter_pipeline != NULL)
	{
		SDL_ReleaseGPUComputePipeline(gpu.device, grass->map_scatter_pipeline);
	}
	if (grass->scatter_pipeline != NULL)
	{
		SDL_ReleaseGPUComputePipeline(gpu.device, grass->scatter_pipeline);
	}
	if (grass->pipeline != NULL)
	{
		SDL_ReleaseGPUGraphicsPipeline(gpu.device, grass->pipeline);
	}
	SDL_zerop(grass);
}

// Out to where every blade of the fine grid shows
static float full_radius_of(float distance)
{
	return SDL_clamp(distance * GRASS_FULL_SHARE, GRASS_FULL_MINIMUM_METERS, GRASS_FULL_MAXIMUM_METERS);
}

static void dispatch(grass_t *grass, SDL_GPUCommandBuffer *command_buffer, const grass_world_t *world, grass_scatter_uniforms_t *uniforms,
	int mode, uint32_t threads)
{
	SDL_GPUStorageBufferReadWriteBinding read_write[2];
	// (the shadow maps first: shadows.glsl's; the sky's occlusion, its
	// layers, the bounce texture none: anything stands in, not read, the
	// scene's sky_occlusion.y 0; the clouds' shadows none: the sheet's)
	SDL_GPUTextureSamplerBinding samplers[16] =
	{
		{ world->far_shadow_texture, gpu.shadow_compare },
		{ world->near_shadow_texture, gpu.shadow_compare },
		{ world->height_texture, gpu.nearest_clamp },
		{ world->water_texture, gpu.nearest_clamp },
		{ world->flow_texture, gpu.nearest_clamp },
		{ world->soil_weight_texture, gpu.linear_clamp },
		{ world->normal_texture, gpu.linear_clamp },
		{ world->surface_texture, gpu.linear_clamp },
		{ world->variation_texture, gpu.linear_repeat },
		{ world->material_texture, gpu.nearest_clamp },
		{ world->overlay_texture != NULL ? world->overlay_texture : world->material_texture, gpu.nearest_clamp },
		{ world->material_color_array, gpu.linear_repeat },
		{ world->sky_occlusion_texture != NULL ? world->sky_occlusion_texture : world->variation_texture, gpu.linear_clamp },
		{ world->sky_layers_texture != NULL ? world->sky_layers_texture : world->variation_texture, gpu.linear_clamp },
		{ world->sky_bounce_texture != NULL ? world->sky_bounce_texture : world->variation_texture, gpu.linear_clamp },
		{ world->cloud_shadow_texture != NULL ? world->cloud_shadow_texture : world->variation_texture, gpu.linear_repeat },
	};
	SDL_GPUComputePass *compute;
	uint32_t groups = (threads + GRASS_THREADS - 1) / GRASS_THREADS;

	SDL_zeroa(read_write);
	read_write[0].buffer = grass->blade_buffer;
	read_write[1].buffer = grass->count_buffer;
	compute = SDL_BeginGPUComputePass(command_buffer, NULL, 0, read_write, 2);
	if (compute == NULL)
	{
		return;
	}
	{
		bool subgroups = grass->use_subgroups && grass->scatter_subgroups_pipeline != NULL && grass->map_scatter_subgroups_pipeline != NULL;
		SDL_GPUComputePipeline *plain = world->material_map && grass->map_scatter_pipeline != NULL ? grass->map_scatter_pipeline
			: grass->scatter_pipeline;
		SDL_GPUComputePipeline *grouped = world->material_map ? grass->map_scatter_subgroups_pipeline : grass->scatter_subgroups_pipeline;

		SDL_BindGPUComputePipeline(compute, subgroups ? grouped : plain);
	}
	SDL_BindGPUComputeSamplers(compute, 0, samplers, 16);
	{
		// (the pyramid, the mask: the placeholder where there is none)
		SDL_GPUBuffer *read_only[2] =
		{
			world->occlusion != NULL && uniforms->hiz_size[3] > 0.5f ? hiz_buffer(world->occlusion) : grass->no_occlusion_buffer,
			world->mask_buffer != NULL && uniforms->mask_window[3] > 0.5f ? world->mask_buffer : grass->no_occlusion_buffer,
		};

		SDL_BindGPUComputeStorageBuffers(compute, 0, read_only, 2);
	}
	uniforms->control[0] = mode;
	SDL_PushGPUComputeUniformData(command_buffer, 0, world->scene, sizeof(*world->scene));
	SDL_PushGPUComputeUniformData(command_buffer, 1, uniforms, sizeof(*uniforms));
	SDL_DispatchGPUCompute(compute, SDL_clamp(groups, 1u, GRASS_MAXIMUM_GROUPS), 1, 1);
	SDL_EndGPUComputePass(compute);
}

void grass_prepare(grass_t *grass, const camera_t *camera, const render_settings_t *render, const objects_settings_t *settings,
	const grass_world_t *world)
{
	float distance = SDL_clamp(settings->grass_distance_meters, 5.0f, 500.0f);
	float density = SDL_clamp(settings->grass_density, 1.0f, 2000.0f);
	float near_density = SDL_clamp(settings->grass_near_density, 1.0f, 8.0f);
	float falloff = SDL_clamp(settings->grass_falloff, 2.0f, 4.0f);
	float near_meters = SDL_clamp(settings->grass_near_meters, 0.1f, 10.0f);
	// The fine grid as dense as nearest the eye (density times
	// near_density, out to near_meters, then density alone out to the full
	// radius, thinning past it with the falloff); the rings round the eye
	// from the full radius over the square root of near_density, so that
	// the fine grid holds the share kept (it is 1 / near_density at most
	// past near_meters) and each coarser ring its own share (grass_body.glsl)
	float spacing = 1.0f / SDL_sqrtf(density * near_density);
	float full_radius = full_radius_of(distance);
	float ring_radius = full_radius / SDL_sqrtf(near_density);
	grass_scatter_uniforms_t uniforms;
	frustum_t frustum = frustum_from_matrix(camera->view_projection);
	SDL_GPUCommandBuffer *command_buffer;
	float estimate;
	uint32_t capacity;
	int level_count;
	float view_minimum_x;
	float view_maximum_x;
	float view_minimum_z;
	float view_maximum_z;
	float watched_levels[WATCH_LEVELS][7];

	// (debugging, what the scatter costs: the blades of the last frame it
	// ran kept as they are, drawn again; only the wind still moves them)
	grass->use_subgroups = render->gpu_subgroups;
	if ((render->debug_grass_freeze || world->scatter_frozen) && grass->prepared && settings->grass)
	{
		return;
	}
	grass->prepared = false;
	if (grass->failed || !settings->grass || world->height_texture == NULL || world->water_texture == NULL || world->flow_texture == NULL
		|| world->soil_weight_texture == NULL || world->normal_texture == NULL || world->surface_texture == NULL
		|| world->variation_texture == NULL || world->material_color_array == NULL || world->scene == NULL
		|| world->far_shadow_texture == NULL || world->near_shadow_texture == NULL)
	{
		return;
	}
	// The blades out to the distance, at most (before the view and the
	// ground leave most out): the full disc near, then thinning with the
	// square of the distance, its integral a logarithm
	// (the disc, the more near the eye, the falloff past the full radius:
	// a logarithm at 2)
	{
		float out_to = SDL_max(distance / full_radius, 1.0f);
		float beyond = falloff - 2.0f < 1e-3f ? 2.0f * SDL_logf(out_to)
			: 2.0f / (falloff - 2.0f) * (1.0f - SDL_powf(out_to, 2.0f - falloff));

		estimate = density * SDL_PI_F * (full_radius * full_radius * (1.0f + beyond) + 0.5f * (near_density - 1.0f) * near_meters * near_meters);
		// (the slopes get more, up to twice: grass_body.glsl, GRASS_MOST_STRETCH)
		estimate *= 1.25f;
	}
	capacity = (uint32_t)SDL_min(estimate + 4096.0f, (float)GRASS_MAXIMUM_BLADES);
	if (grass->blade_buffer == NULL || grass->blade_capacity < capacity)
	{
		uint32_t wanted = SDL_min(capacity + capacity / 2, GRASS_MAXIMUM_BLADES);

		if (grass->blade_buffer != NULL)
		{
			gpu_release_buffer(grass->blade_buffer);
		}
		grass->blade_buffer = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			wanted * (uint32_t)sizeof(float) * GRASS_BLADE_FLOATS);
		grass->blade_capacity = grass->blade_buffer != NULL ? wanted : 0;
		if (grass->blade_buffer == NULL)
		{
			return;
		}
	}
	grass->blade_estimate = (uint32_t)estimate;

	SDL_zero(uniforms);
	for (int i = 0; i < 6; i++)
	{
		uniforms.planes[4 * i] = frustum.planes[i].a;
		uniforms.planes[4 * i + 1] = frustum.planes[i].b;
		uniforms.planes[4 * i + 2] = frustum.planes[i].c;
		uniforms.planes[4 * i + 3] = frustum.planes[i].d;
	}
	uniforms.eye[0] = camera->eye_position.x;
	uniforms.eye[1] = camera->eye_position.y;
	uniforms.eye[2] = camera->eye_position.z;
	uniforms.eye[3] = distance;
	uniforms.grid_origin[2] = spacing;
	uniforms.grid_origin[3] = (float)grass->blade_capacity;
	uniforms.map[0] = (float)world->map_size;
	uniforms.map[1] = world->cell_size_meters;
	uniforms.map[2] = world->soil_blend_cells;
	SDL_memcpy(uniforms.material_patches, world->material_patches, sizeof(uniforms.material_patches));
	uniforms.control[1] = world->material_map ? 1 : 0;
	uniforms.control[2] = world->material_map && world->overlay_texture != NULL ? 1 : 0;
	uniforms.slopes[0] = render->grass_slope_start;
	uniforms.slopes[1] = SDL_max(render->grass_slope_end, render->grass_slope_start + 0.01f);
	uniforms.slopes[2] = render->cliff_slope_start;
	uniforms.slopes[3] = SDL_max(render->cliff_slope_end, render->cliff_slope_start + 0.01f);
	uniforms.terrain[0] = render->snow_height_fraction;
	uniforms.terrain[1] = render->snow_aspect_shift;
	uniforms.terrain[2] = world->max_height_meters;
	uniforms.terrain[3] = 1.0f / SDL_max(render->variation_tiling_meters, 1.0f);
	uniforms.blade[0] = SDL_clamp(settings->grass_height_meters, 0.02f, 3.0f);
	uniforms.blade[1] = SDL_clamp(settings->grass_width_meters, 0.001f, 0.2f);
	uniforms.blade[2] = world->sun_direction[0];
	uniforms.blade[3] = world->sun_direction[2];
	uniforms.look[0] = (float)world->grass_layer;
	uniforms.look[1] = world->grass_macro_repeats_per_meter;
	uniforms.look[2] = render->variation_strength;
	uniforms.look[3] = render->variation_hue_strength;
	uniforms.tint[0] = settings->grass_tint[0];
	uniforms.tint[1] = settings->grass_tint[1];
	uniforms.tint[2] = settings->grass_tint[2];
	uniforms.tint[3] = SDL_clamp(settings->grass_dry_share, 0.0f, 1.0f);
	uniforms.coarse[0] = SDL_max(settings->grass_coarse_meters, 0.0f);
	uniforms.coarse[1] = SDL_clamp(settings->grass_coarse_width, 0.5f, 3.0f);
	uniforms.coarse[2] = (float)SDL_clamp(settings->grass_debug, 0, 511);
	uniforms.density[0] = full_radius;
	uniforms.density[1] = near_density;
	uniforms.density[2] = near_meters;
	uniforms.density[3] = falloff;
	SDL_memcpy(uniforms.mask_window, world->mask_window, sizeof(uniforms.mask_window));
	if (world->mask_buffer == NULL)
	{
		uniforms.mask_window[3] = 0.0f;
	}
	if (world->occlusion != NULL && world->occlusion->ready && hiz_buffer(world->occlusion) != NULL)
	{
		gpu_clip_matrix(world->occlusion->view_projection, uniforms.view_projection);
		uniforms.hiz_size[0] = (float)world->occlusion->width;
		uniforms.hiz_size[1] = (float)world->occlusion->height;
		uniforms.hiz_size[2] = (float)world->occlusion->level_count;
		hiz_level_table(world->occlusion, uniforms.hiz_levels);
		uniforms.hiz_size[3] = 1.0f;
	}

	command_buffer = gpu_commands();
	if (command_buffer == NULL)
	{
		return;
	}
	dispatch(grass, command_buffer, world, &uniforms, GRASS_CLEAR, 1);
	// What the view can reach: every spot a blade can be seen at is within
	// distance (across) and between the lowest ground and the highest (up
	// and down), so within reach of the eye, so in the view's pyramid cut
	// at that depth: its corners' x, z bound it (a level looks only at
	// that part of its square)
	{
		float rise = SDL_max(camera->eye_position.y, world->max_height_meters - camera->eye_position.y) + 2.0f;
		float reach = SDL_sqrtf(distance * distance + rise * rise);
		vec4_t middle_near = mat4_transform(camera->inverse_view_projection, (vec4_t){ 0.0f, 0.0f, -1.0f, 1.0f });
		vec4_t middle_far = mat4_transform(camera->inverse_view_projection, (vec4_t){ 0.0f, 0.0f, 1.0f, 1.0f });
		vec3_t forward = vec3_normalize(vec3_subtract(vec3_scale(vec3_make(middle_far.x, middle_far.y, middle_far.z), 1.0f / middle_far.w),
			vec3_scale(vec3_make(middle_near.x, middle_near.y, middle_near.z), 1.0f / middle_near.w)));

		view_minimum_x = view_maximum_x = camera->eye_position.x;
		view_minimum_z = view_maximum_z = camera->eye_position.z;
		for (int corner = 0; corner < 4; corner++)
		{
			float ndc_x = (corner & 1) != 0 ? 1.0f : -1.0f;
			float ndc_y = (corner & 2) != 0 ? 1.0f : -1.0f;
			vec4_t near_point = mat4_transform(camera->inverse_view_projection, (vec4_t){ ndc_x, ndc_y, -1.0f, 1.0f });
			vec4_t far_point = mat4_transform(camera->inverse_view_projection, (vec4_t){ ndc_x, ndc_y, 1.0f, 1.0f });
			vec3_t way = vec3_normalize(vec3_subtract(vec3_scale(vec3_make(far_point.x, far_point.y, far_point.z), 1.0f / far_point.w),
				vec3_scale(vec3_make(near_point.x, near_point.y, near_point.z), 1.0f / near_point.w)));
			float along = SDL_max(vec3_dot(way, forward), 0.05f);
			float x = camera->eye_position.x + way.x * reach / along;
			float z = camera->eye_position.z + way.z * reach / along;

			view_minimum_x = SDL_min(view_minimum_x, x);
			view_maximum_x = SDL_max(view_maximum_x, x);
			view_minimum_z = SDL_min(view_minimum_z, z);
			view_maximum_z = SDL_max(view_maximum_z, z);
		}
		// (a blade's lean, its cell, the near plane's own corners)
		view_minimum_x -= 3.0f;
		view_minimum_z -= 3.0f;
		view_maximum_x += 3.0f;
		view_maximum_z += 3.0f;
	}
	// Ring by ring: level 0 out to the full radius on the fine grid, level
	// L >= 1 from full_radius * 2^(L-1) to twice that, on a grid 2^(L-1)
	// times as coarse
	level_count = 1;
	while (level_count < GRASS_MAXIMUM_LEVELS && ring_radius * SDL_powf(2.0f, (float)level_count - 1.0f) < distance)
	{
		level_count++;
	}
	grass->candidate_count = 0;
	SDL_zero(watched_levels);
	for (int level = 0; level < level_count; level++)
	{
		float level_spacing = level == 0 ? spacing : spacing * SDL_powf(2.0f, (float)level - 1.0f);
		float outer = SDL_min(level == 0 ? ring_radius : ring_radius * SDL_powf(2.0f, (float)level), distance);
		// Its square round the eye, cut to what the view can reach
		float first_x = SDL_max(camera->eye_position.x - outer, view_minimum_x);
		float first_z = SDL_max(camera->eye_position.z - outer, view_minimum_z);
		float last_x = SDL_min(camera->eye_position.x + outer, view_maximum_x);
		float last_z = SDL_min(camera->eye_position.z + outer, view_maximum_z);
		uint32_t largest_side = (uint32_t)SDL_sqrtf((float)GRASS_MAXIMUM_GROUPS * (float)GRASS_THREADS);
		uint32_t columns;
		uint32_t rows;
		uint32_t threads;

		if (last_x <= first_x || last_z <= first_z)
		{
			continue;
		}
		columns = (uint32_t)SDL_ceilf((last_x - first_x) / level_spacing) + 1;
		rows = (uint32_t)SDL_ceilf((last_z - first_z) / level_spacing) + 1;
		// A level too big to look at in one go (a huge density far out):
		// what fits
		columns = SDL_min(columns, largest_side);
		rows = SDL_min(rows, largest_side);
		threads = columns * rows;
		uniforms.grid[0] = level_spacing;
		uniforms.grid[1] = (float)level;
		uniforms.grid[2] = (float)columns;
		uniforms.grid[3] = ring_radius;
		uniforms.grid_origin[0] = first_x;
		uniforms.grid_origin[1] = first_z;
		uniforms.control[3] = (int32_t)rows;
		if (level < WATCH_LEVELS)
		{
			watched_levels[level][0] = level_spacing;
			watched_levels[level][1] = (float)level;
			watched_levels[level][2] = (float)columns;
			watched_levels[level][3] = ring_radius;
			watched_levels[level][4] = first_x;
			watched_levels[level][5] = first_z;
			watched_levels[level][6] = (float)rows;
		}
		dispatch(grass, command_buffer, world, &uniforms, GRASS_SCATTER, threads);
		grass->candidate_count += threads;
	}
	if (render->debug_grass_watch)
	{
		watch_scatter(grass, &uniforms, watched_levels, level_count, world);
	}
	dispatch(grass, command_buffer, world, &uniforms, GRASS_ARGUMENTS, 1);
	{
		SDL_GPUCopyPass *copy = SDL_BeginGPUCopyPass(command_buffer);
		SDL_GPUBufferLocation source = { grass->count_buffer, sizeof(uint32_t) };
		SDL_GPUBufferLocation destination = { grass->argument_buffer, 0 };

		if (copy == NULL)
		{
			return;
		}
		SDL_CopyGPUBufferToBuffer(copy, &source, &destination, sizeof(uint32_t) * 4, false);
		// (the far list's draw: counts 8 .. 11)
		source.offset = sizeof(uint32_t) * 8;
		destination.offset = sizeof(uint32_t) * 4;
		SDL_CopyGPUBufferToBuffer(copy, &source, &destination, sizeof(uint32_t) * 4, false);
		SDL_EndGPUCopyPass(copy);
	}
	grass->prepared = true;
}

void grass_draw(grass_t *grass, SDL_GPURenderPass *pass, const render_settings_t *render, const objects_settings_t *settings,
	const grass_world_t *world)
{
	grass_draw_uniforms_t uniforms;

	if (!grass->prepared || pass == NULL || !settings->grass)
	{
		return;
	}
	SDL_zero(uniforms);
	if (world->wind_uniform != NULL)
	{
		SDL_memcpy(uniforms.wind, world->wind_uniform, sizeof(float) * 4);
		uniforms.gusts[0] = world->wind_uniform[4];
		uniforms.gusts[1] = world->wind_uniform[5];
	}
	uniforms.gusts[2] = GRASS_GALE_BOW;
	uniforms.gusts[3] = render->grass_gust_sheen;
	uniforms.coarse[0] = SDL_max(settings->grass_coarse_meters, 0.0f);
	uniforms.coarse[1] = SDL_clamp(settings->grass_coarse_width, 0.5f, 3.0f);
	SDL_BindGPUGraphicsPipeline(pass, grass->pipeline);
	{
		SDL_GPUBufferBinding blades = { grass->blade_buffer, 0 };
		// (the shadow maps: looked up a pixel at a time, grass.frag)
		SDL_GPUTextureSamplerBinding fragment_samplers[3] =
		{
			{ world->far_shadow_texture, gpu.shadow_compare },
			{ world->near_shadow_texture, gpu.shadow_compare },
			{ world->variation_texture, gpu.linear_repeat },
		};

		SDL_BindGPUFragmentSamplers(pass, 0, fragment_samplers, 3);
		lights_bind(pass);
		SDL_BindGPUVertexBuffers(pass, 0, &blades, 1);
	}
	// The near blades (seven vertices each), then the far ones (three: one
	// triangle, from the buffer's end, coarse.z)
	SDL_PushGPUVertexUniformData(gpu.command_buffer, 1, &uniforms, sizeof(uniforms));
	SDL_DrawGPUPrimitivesIndirect(pass, grass->argument_buffer, 0, 1);
	uniforms.coarse[2] = 1.0f;
	SDL_PushGPUVertexUniformData(gpu.command_buffer, 1, &uniforms, sizeof(uniforms));
	SDL_DrawGPUPrimitivesIndirect(pass, grass->argument_buffer, sizeof(uint32_t) * 4, 1);
}
