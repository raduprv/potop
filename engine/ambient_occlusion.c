// Ambient occlusion from the scene's depth (ambient_occlusion.h)

#include "ambient_occlusion.h"

#include "gpu.h"
#include "gpu_timer.h"

// The shaders' own block (the same in both)
typedef struct
{
	float parameters[4];           // x: radius (m), y: the distance it is gone at (m), z: strength, w: 1 if the shadow maps are bound
	float size[4];                 // the scene's width and height, the half size target's
	float frame[4];                // x: the frame (the pattern's turn), y: 1 if there is a history, z: the contact march's reach (m), w: the contact shadows' strength
	float quick[4];                // x: 1 if it is put on the scene the quick way (render.ambient_occlusion_quick); z, w: the rays' reach and far share
} occlusion_uniforms_t;

// Step 1b's own block
typedef struct
{
	float previous_view_projection[16];   // last frame's view_projection_relative
	float eye_moved[4];                   // this frame's eye minus last frame's
	float size[4];                        // the scene's width and height, the half size target's
	float history[4];                     // x: the history's weight, y: 1 if there is a history
} temporal_uniforms_t;

// The history's share each frame where it holds (an eighth new: the
// flicker averaged over about eight frames)
#define OCCLUSION_HISTORY_WEIGHT 0.875f
// The eye moved more than this in a frame (a jump): no history
#define OCCLUSION_HISTORY_JUMP_METERS 4.0f

static gpu_pipeline_t *make_pass(const char *fragment_name, uint32_t samplers, uint32_t storage_buffers, SDL_GPUTextureFormat format,
	gpu_blend_t blend, const char *name)
{
	gpu_pipeline_info_t info;
	gpu_pipeline_t *pipeline = NULL;

	SDL_zero(info);
	// (the clouds' full screen triangle)
	info.vertex_shader = gpu_load_shader("clouds.vert", 0, 0, 1);
	info.fragment_shader = gpu_load_shader(fragment_name, samplers, storage_buffers, 2);
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.no_depth = true;
	info.blend = blend;
	info.color_format = format;
	if (info.vertex_shader != NULL && info.fragment_shader != NULL)
	{
		pipeline = gpu_make_pipeline(&info, name);
	}
	if (info.vertex_shader != NULL)
	{
		gpu_release_shader(info.vertex_shader);
	}
	if (info.fragment_shader != NULL)
	{
		gpu_release_shader(info.fragment_shader);
	}
	return pipeline;
}

static void create(ambient_occlusion_t *occlusion)
{
	occlusion->tried = true;
	occlusion->occlusion_pipeline = make_pass("ambient_occlusion.frag", 1, 0, SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT, GPU_BLEND_NONE,
		"ambient occlusion");
	occlusion->temporal_pipeline = make_pass("ambient_occlusion_temporal.frag", 3, 0, SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT, GPU_BLEND_NONE,
		"ambient occlusion (over the frames)");
	occlusion->apply_pipeline = make_pass("ambient_occlusion_apply.frag", 4, 0, 0, GPU_BLEND_MULTIPLY, "ambient occlusion (applied)");
	if (occlusion->occlusion_pipeline == NULL || occlusion->temporal_pipeline == NULL || occlusion->apply_pipeline == NULL)
	{
		SDL_LogWarn(SDL_LOG_CATEGORY_RENDER, "Ambient occlusion: its pipelines were refused (%s); none drawn", SDL_GetError());
	}
}

void ambient_occlusion_destroy(ambient_occlusion_t *occlusion)
{
	if (occlusion->rays_pipeline != NULL)
	{
		gpu_release_pipeline(occlusion->rays_pipeline);
	}
	if (occlusion->copy_pipeline != NULL)
	{
		gpu_release_pipeline(occlusion->copy_pipeline);
	}
	if (occlusion->copied_pipeline != NULL)
	{
		gpu_release_pipeline(occlusion->copied_pipeline);
	}
	if (occlusion->depth_copy != NULL)
	{
		gpu_release_texture(occlusion->depth_copy);
	}
	if (occlusion->occlusion_pipeline != NULL)
	{
		gpu_release_pipeline(occlusion->occlusion_pipeline);
	}
	if (occlusion->apply_pipeline != NULL)
	{
		gpu_release_pipeline(occlusion->apply_pipeline);
	}
	if (occlusion->temporal_pipeline != NULL)
	{
		gpu_release_pipeline(occlusion->temporal_pipeline);
	}
	if (occlusion->occlusion_texture != NULL)
	{
		gpu_release_texture(occlusion->occlusion_texture);
	}
	for (int i = 0; i < 2; i++)
	{
		if (occlusion->history_textures[i] != NULL)
		{
			gpu_release_texture(occlusion->history_textures[i]);
		}
	}
	SDL_zerop(occlusion);
}

// The half size targets, made again when the scene's size changed (the
// history then gone)
static bool ensure_target(ambient_occlusion_t *occlusion, uint32_t width, uint32_t height)
{
	uint32_t half_width = SDL_max((width + 1) / 2, 1u);
	uint32_t half_height = SDL_max((height + 1) / 2, 1u);
	gpu_texture_t **textures[3] = { &occlusion->occlusion_texture, &occlusion->history_textures[0], &occlusion->history_textures[1] };
	bool made = true;

	if (occlusion->history_textures[1] != NULL && occlusion->width == half_width && occlusion->height == half_height)
	{
		return true;
	}
	for (int i = 0; i < 3; i++)
	{
		if (*textures[i] != NULL)
		{
			gpu_release_texture(*textures[i]);
		}
		*textures[i] = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT, half_width, half_height, 1, 1,
			SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
		made = made && *textures[i] != NULL;
	}
	// (the depth's copy: made again at the new size by copy_ready)
	if (occlusion->depth_copy != NULL)
	{
		gpu_release_texture(occlusion->depth_copy);
		occlusion->depth_copy = NULL;
	}
	occlusion->history_valid = false;
	occlusion->width = made ? half_width : 0;
	occlusion->height = made ? half_height : 0;
	return made;
}

// The depth's small copy, all its levels in one picture (occlusion_depth.glsl):
// its width and height
static uint32_t copy_width(const ambient_occlusion_t *occlusion)
{
	return occlusion->width + (occlusion->width + 1) / 2;
}

static uint32_t copy_height(const ambient_occlusion_t *occlusion)
{
	return (occlusion->height + 7) & ~7u;
}

// Whether step 1 searches the depth's copy this frame: not asked for the
// depth itself, and its pipelines and its picture there (made here the
// first time; refused: the depth itself, as it was)
static bool copy_ready(ambient_occlusion_t *occlusion)
{
	if (occlusion->from_full)
	{
		return false;
	}
	if (!occlusion->copy_tried)
	{
		occlusion->copy_tried = true;
		occlusion->copy_pipeline = make_pass("occlusion_depth.frag", 1, 0, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, GPU_BLEND_NONE,
			"ambient occlusion (the depth's copy)");
		occlusion->copied_pipeline = make_pass("ambient_occlusion.frag.copy", 2, 0, SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT, GPU_BLEND_NONE,
			"ambient occlusion (from the copy)");
		if (occlusion->copy_pipeline == NULL || occlusion->copied_pipeline == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Ambient occlusion: no pipelines for the depth's copy (make shaders?)");
		}
	}
	if (occlusion->copy_pipeline == NULL || occlusion->copied_pipeline == NULL)
	{
		return false;
	}
	if (occlusion->depth_copy == NULL)
	{
		occlusion->depth_copy = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R32_FLOAT, copy_width(occlusion),
			copy_height(occlusion), 1, 1, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	}
	return occlusion->depth_copy != NULL;
}

// A pass over the whole of a target width by height, with the scene's block
// and one of its own
static bool whole_pass(gpu_texture_t *target, uint32_t width, uint32_t height, gpu_pipeline_t *pipeline,
	const scene_uniforms_t *scene, const void *uniforms, uint32_t uniforms_size, const gpu_sampled_texture_t *textures, uint32_t texture_count,
	gpu_buffer_t *storage_buffer)
{
	SDL_GPUViewport viewport = { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };
	SDL_GPUColorTargetInfo color;
	gpu_render_pass_t *pass;

	SDL_zero(color);
	color.texture = target;
	color.load_op = SDL_GPU_LOADOP_DONT_CARE;
	color.store_op = SDL_GPU_STOREOP_STORE;
	pass = (gpu.command_buffer != NULL ? gpu_pass_begin_described(&color, 1, NULL) : NULL);
	if (pass == NULL)
	{
		return false;
	}
	gpu_pass_viewport_of(pass, &viewport);
	gpu_pass_pipeline(pass, pipeline);
	gpu_push_block(GPU_STAGE_VERTEX, 0, scene, sizeof(*scene));
	gpu_push_block(GPU_STAGE_FRAGMENT, 0, scene, sizeof(*scene));
	gpu_push_block(GPU_STAGE_FRAGMENT, 1, uniforms, uniforms_size);
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, textures, texture_count);
	if (storage_buffer != NULL)
	{
		gpu_pass_storage_buffers(pass, GPU_STAGE_FRAGMENT, 0, &storage_buffer, 1);
	}
	gpu_draw(pass, 3, 1, 0, 0);
	gpu_pass_end(pass);
	return true;
}

void ambient_occlusion_draw(ambient_occlusion_t *occlusion, gpu_texture_t *color_texture, gpu_texture_t *depth_texture, uint32_t width,
	uint32_t height, const scene_uniforms_t *scene, const render_settings_t *settings, gpu_texture_t *far_shadow, gpu_texture_t *near_shadow,
	float sun_through_clouds)
{
	occlusion_uniforms_t uniforms;
	temporal_uniforms_t temporal;
	bool shadows = far_shadow != NULL && near_shadow != NULL;
	bool by_rays;
	bool by_copy;
	uint64_t now = SDL_GetTicks();
	float eye_moved[3];
	int written;
	SDL_GPUColorTargetInfo color;
	gpu_render_pass_t *pass;

	if (!occlusion->tried)
	{
		create(occlusion);
	}
	if (occlusion->occlusion_pipeline == NULL || occlusion->temporal_pipeline == NULL || occlusion->apply_pipeline == NULL
		|| !ensure_target(occlusion, width, height))
	{
		return;
	}
	// The history holds if it was drawn a moment ago and the eye did not jump
	for (int i = 0; i < 3; i++)
	{
		eye_moved[i] = scene->eye_position[i] - occlusion->previous_eye[i];
	}
	if (now - occlusion->previous_ticks > 250
		|| eye_moved[0] * eye_moved[0] + eye_moved[1] * eye_moved[1] + eye_moved[2] * eye_moved[2]
			> OCCLUSION_HISTORY_JUMP_METERS * OCCLUSION_HISTORY_JUMP_METERS)
	{
		occlusion->history_valid = false;
	}
	occlusion->frame++;
	uniforms.parameters[0] = SDL_clamp(settings->ambient_occlusion_meters, 0.1f, 4.0f);
	uniforms.parameters[1] = SDL_clamp(settings->ambient_occlusion_distance, 5.0f, 2000.0f);
	uniforms.parameters[2] = SDL_clamp(settings->ambient_occlusion_strength, 0.0f, 2.0f);
	uniforms.parameters[3] = shadows ? 1.0f : 0.0f;
	uniforms.size[0] = (float)width;
	uniforms.size[1] = (float)height;
	uniforms.size[2] = (float)occlusion->width;
	uniforms.size[3] = (float)occlusion->height;
	// (the pattern's turn is its lowest four bits; the rays' variant goes
	// on counting, for directions that do not come round again so soon)
	uniforms.frame[0] = (float)(occlusion->frame & (occlusion->rays ? 1023u : 15u));
	uniforms.frame[1] = occlusion->history_valid ? 1.0f : 0.0f;
	uniforms.frame[2] = SDL_clamp(settings->contact_shadow_meters, 0.05f, 2.0f);
	uniforms.frame[3] = shadows ? SDL_clamp(settings->contact_shadow_strength, 0.0f, 1.5f) : 0.0f;
	uniforms.quick[0] = settings->ambient_occlusion_quick ? 1.0f : 0.0f;
	uniforms.quick[1] = SDL_clamp(sun_through_clouds, 0.0f, 1.0f);
	uniforms.quick[2] = occlusion->ray_reach_meters;
	uniforms.quick[3] = occlusion->ray_far_share;
	// (the trial: by rays, where asked for and there is a structure)
	if (occlusion->rays && !occlusion->rays_tried && gpu_rays_available())
	{
		occlusion->rays_tried = true;
		occlusion->rays_pipeline = make_pass("ambient_occlusion.frag.rays", 1, 1, SDL_GPU_TEXTUREFORMAT_R16G16_FLOAT, GPU_BLEND_NONE,
			"ambient occlusion (rays)");
		if (occlusion->rays_pipeline == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Ambient occlusion: no pipeline for the rays (make shaders?)");
		}
	}
	// (by rays: asked for, with its pipeline and the objects' parts' records)
	by_rays = occlusion->rays && occlusion->rays_pipeline != NULL && occlusion->ray_parts != NULL;

	by_copy = !by_rays && copy_ready(occlusion);

	// 1. The occlusion at half size (the depth's copy before it, where it is
	// searched: its time told with it)
	{
		gpu_sampled_texture_t textures[2] = { { depth_texture, gpu.nearest_clamp }, { occlusion->depth_copy, gpu.nearest_clamp } };
		gpu_pipeline_t *first = by_rays ? occlusion->rays_pipeline : (by_copy ? occlusion->copied_pipeline : occlusion->occlusion_pipeline);

		gpu_timer_mark_begin(GPU_PASS_AMBIENT);
		if (by_copy && !whole_pass(occlusion->depth_copy, copy_width(occlusion), copy_height(occlusion), occlusion->copy_pipeline, scene,
			&uniforms, sizeof(uniforms), textures, 1, NULL))
		{
			return;
		}
		if (!whole_pass(occlusion->occlusion_texture, occlusion->width, occlusion->height, first, scene, &uniforms,
			sizeof(uniforms), textures, by_copy ? 2 : 1, by_rays ? occlusion->ray_parts : NULL))
		{
			return;
		}
		gpu_timer_mark_end(GPU_PASS_AMBIENT);
	}
	// 1b. Averaged with its history (the other history texture: last
	// frame's; without one, this frame's alone goes in)
	written = 1 - occlusion->history_written;
	{
		gpu_sampled_texture_t textures[3] =
		{
			{ depth_texture, gpu.nearest_clamp },
			{ occlusion->occlusion_texture, gpu.nearest_clamp },
			{ occlusion->history_textures[occlusion->history_written], gpu.nearest_clamp },
		};

		SDL_memcpy(temporal.previous_view_projection, occlusion->previous_view_projection, sizeof(temporal.previous_view_projection));
		temporal.eye_moved[0] = eye_moved[0];
		temporal.eye_moved[1] = eye_moved[1];
		temporal.eye_moved[2] = eye_moved[2];
		temporal.eye_moved[3] = 0.0f;
		SDL_memcpy(temporal.size, uniforms.size, sizeof(temporal.size));
		// (a ray a pixel tells hit or not: gathered over more frames than
		// the search through the depth needs)
		temporal.history[0] = by_rays ? SDL_clamp(occlusion->ray_history_weight, 0.5f, 0.99f)
			: OCCLUSION_HISTORY_WEIGHT;
		temporal.history[1] = occlusion->history_valid ? 1.0f : 0.0f;
		temporal.history[2] = by_rays ? 1.0f : 0.0f;
		temporal.history[3] = by_rays ? (float)SDL_clamp(occlusion->ray_smooth_reach, 0, 3) : 0.0f;
		gpu_timer_mark_begin(GPU_PASS_AMBIENT_HISTORY);
		if (!whole_pass(occlusion->history_textures[written], occlusion->width, occlusion->height, occlusion->temporal_pipeline,
			scene, &temporal, sizeof(temporal), textures, 3, NULL))
		{
			return;
		}
		gpu_timer_mark_end(GPU_PASS_AMBIENT_HISTORY);
	}
	occlusion->history_written = written;
	occlusion->history_valid = true;
	SDL_memcpy(occlusion->previous_view_projection, scene->view_projection_relative, sizeof(occlusion->previous_view_projection));
	SDL_memcpy(occlusion->previous_eye, scene->eye_position, sizeof(occlusion->previous_eye));
	occlusion->previous_ticks = now;
	// 2. Over the scene's color (without shadow maps the depth stands in
	// for them, never read: the sun reaches everywhere then)
	{
		gpu_sampled_texture_t textures[4] =
		{
			{ shadows ? far_shadow : depth_texture, gpu.shadow_compare },
			{ shadows ? near_shadow : depth_texture, gpu.shadow_compare },
			{ depth_texture, gpu.nearest_clamp },
			{ occlusion->history_textures[written], gpu.nearest_clamp },
		};
		SDL_GPUViewport viewport = { 0.0f, 0.0f, (float)width, (float)height, 0.0f, 1.0f };

		SDL_zero(color);
		color.texture = color_texture;
		color.load_op = SDL_GPU_LOADOP_LOAD;
		color.store_op = SDL_GPU_STOREOP_STORE;
		gpu_timer_mark_begin(GPU_PASS_AMBIENT_APPLY);
		pass = (gpu.command_buffer != NULL ? gpu_pass_begin_described(&color, 1, NULL) : NULL);
		if (pass == NULL)
		{
			return;
		}
		gpu_pass_viewport_of(pass, &viewport);
		gpu_pass_pipeline(pass, occlusion->apply_pipeline);
		gpu_push_block(GPU_STAGE_VERTEX, 0, scene, sizeof(*scene));
		gpu_push_block(GPU_STAGE_FRAGMENT, 0, scene, sizeof(*scene));
		gpu_push_block(GPU_STAGE_FRAGMENT, 1, &uniforms, sizeof(uniforms));
		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 0, textures, 4);
		gpu_draw(pass, 3, 1, 0, 0);
		gpu_pass_end(pass);
		gpu_timer_mark_end(GPU_PASS_AMBIENT_APPLY);
	}
}
