// Offscreen scene target. See render_target.h.

#include "render_target.h"
#include "profile.h"

#include <SDL3/SDL.h>

static void release_texture(gpu_texture_t **texture)
{
	if (*texture != NULL)
	{
		gpu_release_texture(*texture);
		*texture = NULL;
	}
}

static void release(render_target_t *target)
{
	release_texture(&target->color_texture);
	release_texture(&target->depth_texture);
	release_texture(&target->multisampled_color_texture);
	release_texture(&target->multisampled_depth_value_texture);
	release_texture(&target->multisampled_depth_texture);
	release_texture(&target->depth_value_texture);
	target->width = 0;
	target->height = 0;
	target->samples = 0;
}

// Its samples a pixel: the device's for the world's scene, else 1
static uint32_t wanted_samples(const render_target_t *target)
{
	return target->world_scene ? gpu.scene_samples : 1u;
}

static bool create(render_target_t *target, int width, int height)
{
	bool made;

	release(target);
	target->color_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, GPU_SCENE_COLOR_FORMAT, (uint32_t)width, (uint32_t)height, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	target->depth_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.depth_format, (uint32_t)width, (uint32_t)height, 1, 1,
		SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	made = target->color_texture != NULL && target->depth_texture != NULL;
	if (made && wanted_samples(target) > 1)
	{
		target->multisampled_color_texture = gpu_create_multisampled_texture(GPU_SCENE_COLOR_FORMAT, (uint32_t)width, (uint32_t)height, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
		target->multisampled_depth_value_texture = gpu_create_multisampled_texture(GPU_SCENE_DEPTH_VALUE_FORMAT, (uint32_t)width, (uint32_t)height,
			SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
		target->multisampled_depth_texture = gpu_create_multisampled_texture(gpu.depth_format, (uint32_t)width, (uint32_t)height, SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET);
		target->depth_value_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, GPU_SCENE_DEPTH_VALUE_FORMAT, (uint32_t)width,
			(uint32_t)height, 1, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		made = target->multisampled_color_texture != NULL && target->multisampled_depth_value_texture != NULL
			&& target->multisampled_depth_texture != NULL && target->depth_value_texture != NULL;
	}
	if (!made)
	{
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Cannot make the scene's %d x %d target: %s", width, height, SDL_GetError());
		release(target);
		return false;
	}
	target->width = width;
	target->height = height;
	target->samples = wanted_samples(target);
	SDL_Log("Rendering the scene at %d x %d (%u samples a pixel)", width, height, target->samples);
	return true;
}

// The pass that writes the resolved depth values into the plain depth:
// one triangle over it all, always passing, no color
static void create_depth_copy(render_target_t *target)
{
	gpu_pipeline_info_t info;

	target->depth_copy_tried = true;
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("post.vert", 0, 0, 0);
	info.fragment_shader = gpu_load_shader("depth_copy.frag", 1, 0, 0);
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.depth_test = true;
	info.depth_write = true;
	info.depth_compare = SDL_GPU_COMPAREOP_ALWAYS;
	info.depth_only = true;
	info.depth_format = gpu.depth_format;
	if (info.vertex_shader != NULL && info.fragment_shader != NULL)
	{
		target->depth_copy_pipeline = gpu_make_pipeline(&info, "scene depth copy");
	}
	gpu_release_shader(info.vertex_shader);
	gpu_release_shader(info.fragment_shader);
	// (depth_copy.frag's one texture: the resolved depth values)
	target->depth_copy_group = gpu_group_create(GPU_LEVEL_DRAW, "scene depth copy");
}

// The multisampled pass ended (its color and depth values resolved): the
// depth values into the plain depth, for what comes after
static void finish_multisampled(render_target_t *target)
{
	gpu_depth_target_t depth = { target->depth_texture, SDL_GPU_LOADOP_DONT_CARE, SDL_GPU_STOREOP_STORE, 0.0f };
	gpu_render_pass_t *pass;

	target->multisampled_open = false;
	if (!target->depth_copy_tried)
	{
		create_depth_copy(target);
	}
	if (target->depth_copy_pipeline == NULL || gpu.command_buffer == NULL)
	{
		return;
	}
	pass = gpu_pass_begin(NULL, 0, &depth);
	if (pass != NULL)
	{
		gpu_pass_viewport(pass, 0.0f, 0.0f, (float)target->width, (float)target->height);
		gpu_pass_pipeline(pass, target->depth_copy_pipeline);
		gpu_group_set_texture(target->depth_copy_group, GPU_STAGE_FRAGMENT, 0, target->depth_value_texture, gpu.nearest_clamp);
		if (gpu_group_bind(pass, target->depth_copy_group))
		{
			gpu_draw(pass, 3, 1, 0, 0);
		}
		gpu_pass_end(pass);
	}
}

gpu_render_pass_t *render_target_begin(render_target_t *target, int window_width, int window_height, float render_scale,
	const float clear_color[4], int *scene_width_out, int *scene_height_out)
{
	// (past 1: drawn larger than the window and averaged down in the post
	// pass, its bilinear tap at 2 the mean of each 2 x 2: anti-aliasing)
	float scale = SDL_clamp(render_scale, 0.25f, 2.0f);
	int width = SDL_max((int)SDL_lroundf((float)window_width * scale), 1);
	int height = SDL_max((int)SDL_lroundf((float)window_height * scale), 1);
	gpu_color_target_t colors[2];
	gpu_depth_target_t depth;

	*scene_width_out = width;
	*scene_height_out = height;
	if (gpu.command_buffer == NULL || gpu.final_texture == NULL)
	{
		return NULL;
	}
	if ((target->width != width || target->height != height || target->samples != wanted_samples(target)) && !create(target, width, height))
	{
		return NULL;
	}
	gpu_flush_uploads();
	SDL_zeroa(colors);
	colors[0].texture = target->color_texture;
	SDL_memcpy(colors[0].clear, clear_color, sizeof(colors[0].clear));
	colors[0].load = SDL_GPU_LOADOP_CLEAR;
	colors[0].store = SDL_GPU_STOREOP_STORE;
	depth.texture = target->depth_texture;
	depth.clear = 1.0f;
	depth.load = SDL_GPU_LOADOP_CLEAR;
	// Kept: the pass pauses for the depth pyramid (render_target_pause)
	depth.store = SDL_GPU_STOREOP_STORE;
	if (target->samples > 1)
	{
		// Multisampled: resolved as the pass ends, the samples themselves
		// not kept (the pass is never opened again on them)
		colors[0].texture = target->multisampled_color_texture;
		colors[0].store = SDL_GPU_STOREOP_RESOLVE;
		colors[0].resolve_texture = target->color_texture;
		colors[1].texture = target->multisampled_depth_value_texture;
		colors[1].clear[0] = 1.0f;
		colors[1].clear[3] = 1.0f;
		colors[1].load = SDL_GPU_LOADOP_CLEAR;
		colors[1].store = SDL_GPU_STOREOP_RESOLVE;
		colors[1].resolve_texture = target->depth_value_texture;
		depth.texture = target->multisampled_depth_texture;
		depth.store = SDL_GPU_STOREOP_DONT_CARE;
		target->multisampled_open = true;
		return gpu_pass_begin(colors, 2, &depth);
	}
	return gpu_pass_begin(colors, 1, &depth);
}

void render_target_pause(render_target_t *target, gpu_render_pass_t *pass)
{
	gpu_pass_end(pass);
	if (target->multisampled_open)
	{
		finish_multisampled(target);
	}
}

gpu_render_pass_t *render_target_resume(render_target_t *target)
{
	gpu_color_target_t color;
	// Kept again: the volumetric clouds read it after the pass
	gpu_depth_target_t depth = { target->depth_texture, SDL_GPU_LOADOP_LOAD, SDL_GPU_STOREOP_STORE, 0.0f };
	gpu_render_pass_t *pass;

	if (gpu.command_buffer == NULL || target->color_texture == NULL)
	{
		return NULL;
	}
	SDL_zero(color);
	color.texture = target->color_texture;
	color.load = SDL_GPU_LOADOP_LOAD;
	color.store = SDL_GPU_STOREOP_STORE;
	pass = gpu_pass_begin(&color, 1, &depth);
	if (pass != NULL)
	{
		gpu_pass_viewport(pass, 0.0f, 0.0f, (float)target->width, (float)target->height);
	}
	return pass;
}

void render_target_end(render_target_t *target, gpu_render_pass_t *pass)
{
	gpu_pass_end(pass);
	if (target->multisampled_open)
	{
		finish_multisampled(target);
	}
}

void render_target_destroy(render_target_t *target)
{
	release(target);
	gpu_release_pipeline(target->depth_copy_pipeline);
	gpu_group_release(target->depth_copy_group);
	SDL_zerop(target);
}
