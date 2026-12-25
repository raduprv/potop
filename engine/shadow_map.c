// Sun shadows. See shadow_map.h.

#include "shadow_map.h"
#include "scene_group.h"

#include <SDL3/SDL.h>

// The chunk mesh's vertex: its cell offset in the chunk (terrain_renderer.c)
static const SDL_GPUVertexBufferDescription chunk_buffer = { 0, sizeof(float) * 2, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 };
static const SDL_GPUVertexAttribute chunk_attribute = { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0 };

bool shadow_map_create(shadow_map_t *shadow, int size)
{
	gpu_pipeline_info_t pipeline;

	SDL_zerop(shadow);
	shadow->needs_render = true;
	shadow->light_view_projection = mat4_identity();
	if (size <= 0)
	{
		SDL_Log("Shadows disabled (render.shadow_map_size = 0)");
		// The lit shaders still bind a map; this one is never read
		shadow->depth_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.shadow_depth_format, 1, 1, 1, 1,
			SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		return shadow->depth_texture != NULL;
	}

	shadow->depth_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.shadow_depth_format, (uint32_t)size, (uint32_t)size, 1, 1,
		SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	SDL_zero(pipeline);
	pipeline.vertex_shader = gpu_load_shader("shadow.vert", 1, 0, 2);
	pipeline.fragment_shader = gpu_load_shader("shadow.frag", 0, 0, 0);
	pipeline.vertex_buffers = &chunk_buffer;
	pipeline.vertex_buffer_count = 1;
	pipeline.vertex_attributes = &chunk_attribute;
	pipeline.vertex_attribute_count = 1;
	// The terrain is a single sheet, not a closed solid, and leaves are
	// single sided cards: both sides cast shadows. The slope scaled depth
	// bias keeps lit slopes from shadowing themselves ("shadow acne")
	pipeline.cull = SDL_GPU_CULLMODE_NONE;
	pipeline.depth_test = true;
	pipeline.depth_write = true;
	pipeline.depth_bias_constant = 4.0f;
	pipeline.depth_bias_slope = 2.0f;
	pipeline.depth_only = true;
	shadow->terrain_pipeline = gpu_make_pipeline(&pipeline, "terrain shadow");
	gpu_release_shader(pipeline.vertex_shader);
	gpu_release_shader(pipeline.fragment_shader);
	if (shadow->depth_texture == NULL || shadow->terrain_pipeline == NULL)
	{
		shadow_map_destroy(shadow);
		return false;
	}
	shadow->size = size;
	SDL_Log("Shadow map: %dx%d", size, size);
	return true;
}

void shadow_map_destroy(shadow_map_t *shadow)
{
	if (shadow->depth_texture != NULL)
	{
		gpu_release_texture(shadow->depth_texture);
	}
	if (shadow->still_texture != NULL)
	{
		gpu_release_texture(shadow->still_texture);
	}
	if (shadow->next_still_texture != NULL)
	{
		gpu_release_texture(shadow->next_still_texture);
	}
	if (shadow->next_depth_texture != NULL)
	{
		gpu_release_texture(shadow->next_depth_texture);
	}
	if (shadow->terrain_pipeline != NULL)
	{
		gpu_release_pipeline(shadow->terrain_pipeline);
	}
	SDL_zerop(shadow);
}

void shadow_map_update_projection(shadow_map_t *shadow, const terrain_t *terrain, vec3_t sun_direction)
{
	shadow_map_update_projection_around(shadow, terrain, sun_direction, 0.0f, 0.0f, 0.0f);
}

void shadow_map_update_projection_around(shadow_map_t *shadow, const terrain_t *terrain, vec3_t sun_direction, float center_x, float center_z,
	float half_side)
{
	float extent = (float)terrain->size * terrain->cell_size_meters;
	float minimum_height = 1e30f;
	float maximum_height = -1e30f;
	float square_minimum_x = 0.0f;
	float square_minimum_z = 0.0f;
	float square_maximum_x = extent;
	float square_maximum_z = extent;
	vec3_t center;
	vec3_t eye;
	vec3_t up;
	mat4_t view;
	float view_minimum[3] = { 1e30f, 1e30f, 1e30f };
	float view_maximum[3] = { -1e30f, -1e30f, -1e30f };
	int chunk_count = terrain->chunks_per_side * terrain->chunks_per_side;

	for (int i = 0; i < chunk_count; i++)
	{
		minimum_height = SDL_min(minimum_height, terrain->chunks[i].minimum_height_meters);
		maximum_height = SDL_max(maximum_height, terrain->chunks[i].maximum_height_meters);
	}
	// Headroom above the terrain for water and, later, objects
	maximum_height += 20.0f;
	// The square, within the map (none, or as big: all of it)
	if (half_side > 0.0f && 2.0f * half_side < extent)
	{
		square_minimum_x = SDL_max(center_x - half_side, 0.0f);
		square_minimum_z = SDL_max(center_z - half_side, 0.0f);
		square_maximum_x = SDL_min(center_x + half_side, extent);
		square_maximum_z = SDL_min(center_z + half_side, extent);
	}

	sun_direction = vec3_normalize(sun_direction);
	center = vec3_make(0.5f * (square_minimum_x + square_maximum_x), 0.5f * (minimum_height + maximum_height),
		0.5f * (square_minimum_z + square_maximum_z));
	eye = vec3_add(center, vec3_scale(sun_direction, extent));
	up = SDL_fabsf(sun_direction.y) > 0.99f ? vec3_make(0.0f, 0.0f, 1.0f) : vec3_make(0.0f, 1.0f, 0.0f);
	view = mat4_look_at(eye, center, up);

	// Fit the projection tightly around the eight corners of the square's
	// box (across: x, y) and of the map's (along the light: z)
	for (int corner = 0; corner < 16; corner++)
	{
		bool whole_map = corner >= 8;
		vec4_t world_corner =
		{
			(corner & 1) ? (whole_map ? extent : square_maximum_x) : (whole_map ? 0.0f : square_minimum_x),
			(corner & 2) ? maximum_height : minimum_height,
			(corner & 4) ? (whole_map ? extent : square_maximum_z) : (whole_map ? 0.0f : square_minimum_z),
			1.0f
		};
		vec4_t view_corner = mat4_transform(view, world_corner);
		float coordinates[3] = { view_corner.x, view_corner.y, view_corner.z };

		for (int axis = whole_map ? 2 : 0; axis < 3; axis++)
		{
			view_minimum[axis] = SDL_min(view_minimum[axis], coordinates[axis]);
			view_maximum[axis] = SDL_max(view_maximum[axis], coordinates[axis]);
		}
	}

	// The view looks down -Z, so the near plane is at -maximum z
	shadow->light_view = view;
	shadow->depth_near = -view_maximum[2] - 1.0f;
	shadow->depth_far = -view_minimum[2] + 1.0f;
	shadow->light_view_projection = mat4_multiply(
		mat4_orthographic(view_minimum[0], view_maximum[0], view_minimum[1], view_maximum[1], shadow->depth_near, shadow->depth_far),
		view);
	shadow->extent_meters = SDL_max(square_maximum_x - square_minimum_x, square_maximum_z - square_minimum_z);
	shadow->needs_render = true;
}

// The sun no lower than this over the horizon, for the slide (its sine:
// about 7 degrees): lower, the map would slide away from under the square
#define PINNED_LEAST_SUN_HEIGHT 0.12f

void shadow_map_update_projection_pinned(shadow_map_t *shadow, const terrain_t *terrain, vec3_t sun_direction, float center_x, float center_z,
	float half_side)
{
	float extent = (float)terrain->size * terrain->cell_size_meters;
	float minimum_height = 1e30f;
	float maximum_height = -1e30f;
	float square_minimum_x = 0.0f;
	float square_minimum_z = 0.0f;
	float square_maximum_x = extent;
	float square_maximum_z = extent;
	int chunk_count = terrain->chunks_per_side * terrain->chunks_per_side;
	float middle_x;
	float middle_z;
	float half_x;
	float half_z;
	float level;
	float slide_x;
	float slide_z;
	float heights;
	mat4_t matrix = mat4_identity();

	// (the view, the depths, the extent: as the other way's, for what goes
	// by them, the near map's own view among them)
	shadow_map_update_projection_around(shadow, terrain, sun_direction, center_x, center_z, half_side);
	for (int i = 0; i < chunk_count; i++)
	{
		minimum_height = SDL_min(minimum_height, terrain->chunks[i].minimum_height_meters);
		maximum_height = SDL_max(maximum_height, terrain->chunks[i].maximum_height_meters);
	}
	maximum_height += 20.0f;
	if (half_side > 0.0f && 2.0f * half_side < extent)
	{
		square_minimum_x = SDL_max(center_x - half_side, 0.0f);
		square_minimum_z = SDL_max(center_z - half_side, 0.0f);
		square_maximum_x = SDL_min(center_x + half_side, extent);
		square_maximum_z = SDL_min(center_z + half_side, extent);
	}
	middle_x = 0.5f * (square_minimum_x + square_maximum_x);
	middle_z = 0.5f * (square_minimum_z + square_maximum_z);
	half_x = SDL_max(0.5f * (square_maximum_x - square_minimum_x), 1.0f);
	half_z = SDL_max(0.5f * (square_maximum_z - square_minimum_z), 1.0f);
	heights = SDL_max(maximum_height - minimum_height, 1.0f);
	level = terrain_sample_height_meters(terrain, middle_x, middle_z);
	sun_direction = vec3_normalize(sun_direction);
	// A point slides, a meter of height, this far against the sun's way
	slide_x = sun_direction.x / SDL_max(sun_direction.y, PINNED_LEAST_SUN_HEIGHT);
	slide_z = sun_direction.z / SDL_max(sun_direction.y, PINNED_LEAST_SUN_HEIGHT);
	// Across: x - slide_x * (y - level), about the middle, over half the
	// side; z likewise, turned over (the triangles wound as the other
	// way's, for the pipelines' culling). Along: the height, the top -1
	matrix.m[0] = 1.0f / half_x;
	matrix.m[4] = -slide_x / half_x;
	matrix.m[12] = (slide_x * level - middle_x) / half_x;
	matrix.m[5] = slide_z / half_z;
	matrix.m[9] = -1.0f / half_z;
	matrix.m[13] = -(slide_z * level - middle_z) / half_z;
	matrix.m[6] = -2.0f / heights;
	matrix.m[10] = 0.0f;
	matrix.m[14] = 1.0f + 2.0f * minimum_height / heights;
	shadow->light_view_projection = matrix;
}

void shadow_map_update_near_projection(shadow_map_t *near_shadow, const shadow_map_t *far_shadow, vec3_t center, float extent_meters)
{
	vec4_t world_center = { center.x, center.y, center.z, 1.0f };
	vec4_t view_center = mat4_transform(far_shadow->light_view, world_center);
	float half_extent = extent_meters * 0.5f;
	float texel_size = extent_meters / (float)SDL_max(near_shadow->size, 1);
	// Snapped to whole texels: when the square moves, the texels of the
	// map land on the same spots of the ground as before, so shadow edges
	// do not crawl
	float snapped_x = SDL_floorf(view_center.x / texel_size + 0.5f) * texel_size;
	float snapped_y = SDL_floorf(view_center.y / texel_size + 0.5f) * texel_size;

	// Same view and depth range as the far map: everything between the sun
	// and the square casts into it
	near_shadow->light_view = far_shadow->light_view;
	near_shadow->depth_near = far_shadow->depth_near;
	near_shadow->depth_far = far_shadow->depth_far;
	near_shadow->light_view_projection = mat4_multiply(
		mat4_orthographic(snapped_x - half_extent, snapped_x + half_extent, snapped_y - half_extent, snapped_y + half_extent,
			far_shadow->depth_near, far_shadow->depth_far),
		far_shadow->light_view);
	near_shadow->center = center;
	near_shadow->extent_meters = extent_meters;
	near_shadow->needs_render = true;
	near_shadow->fine = true;
}

// How far from the sun the near map's things are pushed at most, against
// shading themselves (meters). By their slope alone, two texels of it, a
// face the sun grazes went back by many centimeters: a thin thing's shadow
// began that far behind it, a low stone had none. What they are looked up
// at is 5 cm off them already (object_vertex.glsl), which does for the rest
#define NEAR_BIAS_MOST_METERS 0.015f

// The near map's bias for what is drawn into it from here on
static void bias_objects(const shadow_map_t *shadow, gpu_render_pass_t *pass)
{
	if (shadow->fine && pass != NULL)
	{
		gpu_pass_depth_bias(pass, 4.0f, NEAR_BIAS_MOST_METERS / SDL_max(shadow->depth_far - shadow->depth_near, 1.0f), 2.0f);
	}
}

// ...and for the ground, which may go back as far as it likes (nothing is
// under it): four texels of its slope, as far as the softest shadow's reads
// reach, so it is looked up right at its surface (terrain.vert)
static void bias_terrain(const shadow_map_t *shadow, gpu_render_pass_t *pass)
{
	if (shadow->fine && pass != NULL)
	{
		gpu_pass_depth_bias(pass, 4.0f, 0.0f, 4.5f);
	}
}

// A pass into target (the map's depth or its still layer), cleared or
// loaded as it is, the light's matrix pushed
static gpu_render_pass_t *begin_into(shadow_map_t *shadow, gpu_texture_t *target, bool clear)
{
	SDL_GPUDepthStencilTargetInfo depth;
	gpu_render_pass_t *pass;
	float light_view_projection[16];

	SDL_zero(depth);
	depth.texture = target;
	depth.clear_depth = 1.0f;
	depth.load_op = clear ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
	depth.store_op = SDL_GPU_STOREOP_STORE;
	depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
	depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
	pass = (gpu.command_buffer != NULL ? gpu_pass_begin_described(NULL, 0, &depth) : NULL);
	gpu_clip_matrix(shadow->light_view_projection.m, light_view_projection);
	gpu_push_block(GPU_STAGE_VERTEX, 0, light_view_projection, sizeof(light_view_projection));
	bias_objects(shadow, pass);
	return pass;
}

gpu_render_pass_t *shadow_map_begin(shadow_map_t *shadow)
{
	if (shadow->size <= 0 || gpu.command_buffer == NULL)
	{
		shadow->needs_render = false;
		return NULL;
	}
	gpu_flush_uploads();
	return begin_into(shadow, shadow->depth_texture, true);
}

gpu_render_pass_t *shadow_map_begin_still(shadow_map_t *shadow)
{
	if (shadow->size <= 0 || gpu.command_buffer == NULL)
	{
		shadow->needs_render = false;
		return NULL;
	}
	if (shadow->still_texture == NULL)
	{
		shadow->still_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.shadow_depth_format, (uint32_t)shadow->size, (uint32_t)shadow->size,
			1, 1, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (shadow->still_texture == NULL)
		{
			return NULL;
		}
	}
	gpu_flush_uploads();
	return begin_into(shadow, shadow->still_texture, true);
}

gpu_render_pass_t *shadow_map_begin_next_still(shadow_map_t *shadow, const shadow_map_t *view, bool clear)
{
	shadow_map_t seen = *view;

	if (shadow->size <= 0 || gpu.command_buffer == NULL)
	{
		return NULL;
	}
	if (shadow->next_still_texture == NULL)
	{
		shadow->next_still_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.shadow_depth_format, (uint32_t)shadow->size,
			(uint32_t)shadow->size, 1, 1, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (shadow->next_still_texture == NULL)
		{
			return NULL;
		}
		// (never drawn into: whatever was asked, cleared)
		clear = true;
	}
	gpu_flush_uploads();
	return begin_into(&seen, shadow->next_still_texture, clear);
}

gpu_render_pass_t *shadow_map_begin_next_map(shadow_map_t *shadow, const shadow_map_t *view, bool clear)
{
	shadow_map_t seen = *view;

	if (shadow->size <= 0 || gpu.command_buffer == NULL)
	{
		return NULL;
	}
	if (shadow->next_depth_texture == NULL)
	{
		shadow->next_depth_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.shadow_depth_format, (uint32_t)shadow->size,
			(uint32_t)shadow->size, 1, 1, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		if (shadow->next_depth_texture == NULL)
		{
			return NULL;
		}
		// (never drawn into: whatever was asked, cleared)
		clear = true;
	}
	gpu_flush_uploads();
	return begin_into(&seen, shadow->next_depth_texture, clear);
}

void shadow_map_take_next_map(shadow_map_t *shadow, const shadow_map_t *view)
{
	gpu_texture_t *was = shadow->depth_texture;

	if (shadow->next_depth_texture == NULL)
	{
		return;
	}
	shadow->depth_texture = shadow->next_depth_texture;
	shadow->next_depth_texture = was;
	shadow->light_view_projection = view->light_view_projection;
	shadow->light_view = view->light_view;
	shadow->depth_near = view->depth_near;
	shadow->depth_far = view->depth_far;
	shadow->center = view->center;
	shadow->extent_meters = view->extent_meters;
	shadow->needs_render = false;
}

void shadow_map_take_next_still(shadow_map_t *shadow, const shadow_map_t *view)
{
	gpu_texture_t *was = shadow->still_texture;

	if (shadow->next_still_texture == NULL)
	{
		return;
	}
	shadow->still_texture = shadow->next_still_texture;
	shadow->next_still_texture = was;
	shadow->light_view_projection = view->light_view_projection;
	shadow->light_view = view->light_view;
	shadow->depth_near = view->depth_near;
	shadow->depth_far = view->depth_far;
	shadow->center = view->center;
	shadow->extent_meters = view->extent_meters;
	// (what was drawn of the moving layer was on the other still layer,
	// with other matrices: all of it again)
	shadow->drawn_known = false;
}

// A box's rectangle on the map, in texels (lowest, highest: its corners);
// false: none of it on the map
static bool box_rectangle(const shadow_map_t *shadow, vec3_t minimum, vec3_t maximum, float lowest[2], float highest[2])
{
	float size = (float)shadow->size;

	lowest[0] = 1e30f;
	lowest[1] = 1e30f;
	highest[0] = -1e30f;
	highest[1] = -1e30f;
	if (shadow->size <= 0)
	{
		return false;
	}
	// Its corners on the map (orthographic: the box's outline holds it)
	for (int corner = 0; corner < 8; corner++)
	{
		vec3_t point = vec3_make((corner & 1) ? maximum.x : minimum.x, (corner & 2) ? maximum.y : minimum.y, (corner & 4) ? maximum.z : minimum.z);
		const float *m = shadow->light_view_projection.m;
		float clip_x = m[0] * point.x + m[4] * point.y + m[8] * point.z + m[12];
		float clip_y = m[1] * point.x + m[5] * point.y + m[9] * point.z + m[13];
		// (texels from the top left, as the map is drawn: y down)
		float texel_x = (clip_x * 0.5f + 0.5f) * size;
		float texel_y = (0.5f - clip_y * 0.5f) * size;

		lowest[0] = SDL_min(lowest[0], texel_x);
		lowest[1] = SDL_min(lowest[1], texel_y);
		highest[0] = SDL_max(highest[0], texel_x);
		highest[1] = SDL_max(highest[1], texel_y);
	}
	// (a texel more each way: rounding; off the map: nothing)
	lowest[0] = SDL_max(SDL_floorf(lowest[0]) - 1.0f, 0.0f);
	lowest[1] = SDL_max(SDL_floorf(lowest[1]) - 1.0f, 0.0f);
	highest[0] = SDL_min(SDL_ceilf(highest[0]) + 1.0f, size);
	highest[1] = SDL_min(SDL_ceilf(highest[1]) + 1.0f, size);
	return highest[0] > lowest[0] && highest[1] > lowest[1];
}

bool shadow_map_box_on_map(const shadow_map_t *shadow, vec3_t minimum, vec3_t maximum)
{
	float lowest[2];
	float highest[2];

	return box_rectangle(shadow, minimum, maximum, lowest, highest);
}

void shadow_map_mark_moving(shadow_map_t *shadow, vec3_t minimum, vec3_t maximum)
{
	float lowest[2];
	float highest[2];
	shadow_rectangle_t *rectangle;

	if (!box_rectangle(shadow, minimum, maximum, lowest, highest))
	{
		return;
	}
	if (shadow->marked_count >= SHADOW_MAP_MARKS_MAX)
	{
		shadow->marked_overflow = true;
		return;
	}
	rectangle = &shadow->marked[shadow->marked_count++];
	rectangle->x = (uint32_t)lowest[0];
	rectangle->y = (uint32_t)lowest[1];
	rectangle->width = (uint32_t)(highest[0] - lowest[0]);
	rectangle->height = (uint32_t)(highest[1] - lowest[1]);
}

// The still layer copied into the map over a rectangle
static void copy_still(gpu_copy_pass_t *copy, const shadow_map_t *shadow, const shadow_rectangle_t *rectangle)
{
	SDL_GPUTextureLocation source;
	SDL_GPUTextureLocation destination;

	SDL_zero(source);
	SDL_zero(destination);
	source.texture = shadow->still_texture;
	source.x = rectangle->x;
	source.y = rectangle->y;
	destination.texture = shadow->depth_texture;
	destination.x = rectangle->x;
	destination.y = rectangle->y;
	gpu_copy_texture_at(copy, &source, &destination, rectangle->width, rectangle->height);
}

gpu_render_pass_t *shadow_map_begin_moving(shadow_map_t *shadow, bool whole)
{
	gpu_render_pass_t *pass = NULL;

	if (shadow->size <= 0 || gpu.command_buffer == NULL)
	{
		shadow->marked_count = 0;
		shadow->marked_overflow = false;
		shadow->drawn_known = false;
		return NULL;
	}
	gpu_flush_uploads();
	if (shadow->still_texture == NULL)
	{
		pass = begin_into(shadow, shadow->depth_texture, true);
		whole = true;
	}
	else
	{
		gpu_copy_pass_t *copy = (gpu.command_buffer != NULL ? gpu_copy_begin() : NULL);
		// (Direct3D 12 copies a depth texture only whole)
		bool partial = !whole && !shadow->marked_overflow && shadow->drawn_known
			&& SDL_strcmp(gpu_driver_name(), "direct3d12") != 0;

		if (partial)
		{
			// Where it was drawn the last time, where it is drawn now
			for (int i = 0; i < shadow->drawn_count; i++)
			{
				copy_still(copy, shadow, &shadow->drawn[i]);
			}
			for (int i = 0; i < shadow->marked_count; i++)
			{
				copy_still(copy, shadow, &shadow->marked[i]);
			}
		}
		else
		{
			shadow_rectangle_t all = { 0, 0, (uint32_t)shadow->size, (uint32_t)shadow->size };

			// (a copy on the GPU: a few hundred microseconds for a big map)
			copy_still(copy, shadow, &all);
		}
		gpu_copy_end(copy);
		pass = begin_into(shadow, shadow->depth_texture, false);
	}
	// This frame's marks are the last time's for the next
	SDL_memcpy(shadow->drawn, shadow->marked, sizeof(shadow_rectangle_t) * (size_t)shadow->marked_count);
	shadow->drawn_count = shadow->marked_count;
	shadow->drawn_known = !shadow->marked_overflow;
	shadow->marked_count = 0;
	shadow->marked_overflow = false;
	return pass;
}

// The chunks drawn in runs: consecutive chunks (row after row, as the map
// lays them out) that are all to be drawn go in one instanced draw, each
// instance a chunk (shadow.vert finds its origin from the run's first and
// its instance); the far map and the sky's occlusion, unculled, are one
// draw, the near map's few rows a draw or so each
static void draw_chunk_run(gpu_render_pass_t *pass, const terrain_t *terrain, int first, int count, int chunk_index_count, int first_index)
{
	struct
	{
		int32_t first_chunk;
		int32_t chunks_per_side;
		int32_t chunk_cells;
		int32_t map_size;
		float cell_size;
		float padding[3];
	} run;

	if (count <= 0)
	{
		return;
	}
	run.first_chunk = first;
	run.chunks_per_side = terrain->chunks_per_side;
	run.chunk_cells = TERRAIN_CHUNK_SIZE;
	run.map_size = terrain->size;
	run.cell_size = terrain->cell_size_meters;
	run.padding[0] = 0.0f;
	run.padding[1] = 0.0f;
	run.padding[2] = 0.0f;
	gpu_push_block(GPU_STAGE_VERTEX, 1, &run, sizeof(run));
	gpu_draw_indexed(pass, (uint32_t)chunk_index_count, (uint32_t)count, (uint32_t)first_index, 0, 0);
}

void shadow_map_render_terrain(shadow_map_t *shadow, gpu_render_pass_t *pass, const terrain_t *terrain, gpu_buffer_t *chunk_vertex_buffer,
	gpu_buffer_t *chunk_index_buffer, int chunk_index_count, int first_index, gpu_texture_t *height_texture, bool cull)
{
	shadow_map_render_terrain_part(shadow, pass, terrain, chunk_vertex_buffer, chunk_index_buffer, chunk_index_count, first_index, height_texture,
		cull, 0, terrain->chunks_per_side * terrain->chunks_per_side);
}

void shadow_map_render_terrain_part(shadow_map_t *shadow, gpu_render_pass_t *pass, const terrain_t *terrain, gpu_buffer_t *chunk_vertex_buffer,
	gpu_buffer_t *chunk_index_buffer, int chunk_index_count, int first_index, gpu_texture_t *height_texture, bool cull, int first_chunk,
	int chunks)
{
	frustum_t frustum = frustum_from_matrix(shadow->light_view_projection);
	float chunk_extent = (float)TERRAIN_CHUNK_SIZE * terrain->cell_size_meters;
	gpu_buffer_binding_t vertex_binding = { chunk_vertex_buffer, 0 };
	gpu_buffer_binding_t index_binding = { chunk_index_buffer, 0 };
	gpu_sampled_texture_t height_binding = { height_texture, gpu.nearest_clamp };
	int chunk_count = terrain->chunks_per_side * terrain->chunks_per_side;
	int run_first = 0;
	int run_count = 0;
	int last_chunk;

	if (pass == NULL || chunk_vertex_buffer == NULL || height_texture == NULL)
	{
		return;
	}
	first_chunk = SDL_clamp(first_chunk, 0, chunk_count);
	last_chunk = SDL_clamp(first_chunk + SDL_max(chunks, 0), first_chunk, chunk_count);
	if (last_chunk <= first_chunk)
	{
		return;
	}
	bias_terrain(shadow, pass);
	gpu_pass_pipeline(pass, shadow->terrain_pipeline);
	gpu_pass_vertex_bindings(pass, 0, &vertex_binding, 1);
	gpu_pass_index_binding(pass, &index_binding, SDL_GPU_INDEXELEMENTSIZE_16BIT);
	gpu_pass_textures(pass, GPU_STAGE_VERTEX, 0, &height_binding, 1);
	if (!cull)
	{
		draw_chunk_run(pass, terrain, first_chunk, last_chunk - first_chunk, chunk_index_count, first_index);
		bias_objects(shadow, pass);
		return;
	}
	for (int index = first_chunk; index < last_chunk; index++)
	{
		const terrain_chunk_t *terrain_chunk = &terrain->chunks[index];
		int chunk_x = index % terrain->chunks_per_side;
		int chunk_y = index / terrain->chunks_per_side;
		vec3_t box_minimum = vec3_make((float)chunk_x * chunk_extent, terrain_chunk->minimum_height_meters, (float)chunk_y * chunk_extent);
		vec3_t box_maximum = vec3_make(box_minimum.x + chunk_extent, terrain_chunk->maximum_height_meters, box_minimum.z + chunk_extent);

		if (frustum_contains_box(&frustum, box_minimum, box_maximum))
		{
			if (run_count == 0)
			{
				run_first = index;
			}
			run_count++;
			continue;
		}
		draw_chunk_run(pass, terrain, run_first, run_count, chunk_index_count, first_index);
		run_count = 0;
	}
	draw_chunk_run(pass, terrain, run_first, run_count, chunk_index_count, first_index);
	bias_objects(shadow, pass);
}

void shadow_map_end(shadow_map_t *shadow, gpu_render_pass_t *pass)
{
	if (pass != NULL)
	{
		gpu_pass_end(pass);
	}
	shadow->needs_render = false;
}

void shadow_map_bind_for_shading(gpu_render_pass_t *pass, const shadow_map_t *far_shadow, const shadow_map_t *near_shadow)
{
	bool near_used = near_shadow != NULL && near_shadow->size > 0 && far_shadow->size > 0;
	gpu_sampled_texture_t maps[2] =
	{
		{ far_shadow->depth_texture, gpu.shadow_compare },
		// (the near one's depths as they are: shadows.glsl compares them itself)
		{ near_used ? near_shadow->depth_texture : far_shadow->depth_texture, gpu.nearest_clamp },
	};

	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, maps, 2);
}

void shadow_map_fill_scene_group(gpu_group_t *scene, const shadow_map_t *far_shadow, const shadow_map_t *near_shadow)
{
	bool near_used = near_shadow != NULL && near_shadow->size > 0 && far_shadow->size > 0;

	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_FAR_SHADOW, far_shadow->depth_texture, gpu.shadow_compare);
	gpu_group_set_texture(scene, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_NEAR_SHADOW, near_used ? near_shadow->depth_texture : far_shadow->depth_texture,
		gpu.nearest_clamp);
	gpu_group_set_texture(scene, GPU_STAGE_VERTEX, SCENE_VERTEX_TEXTURE_FAR_SHADOW, far_shadow->depth_texture, gpu.shadow_compare);
}
