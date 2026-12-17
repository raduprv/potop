// The GPU layer's targets (engine/gpu.h), without the engine: a
// multisampled color target with a depth target, resolved into a plain
// texture; the depth test between two draws; an array texture's layers
// uploaded apart and its mipmaps made; a storage buffer read by the
// fragment shader; many blocks pushed in a row (past one chunk of the
// backend's uniform memory). Run by run.sh.
#include "gpu.h"
#include <stdio.h>

#define SIZE 16

static void read_texel(gpu_texture_t *texture, uint32_t x, uint32_t y, uint8_t out[4])
{
	gpu_readback_t *readback = gpu_readback_create(4);
	gpu_fence_t *fence = NULL;
	const uint8_t *mapped;

	gpu_readback_texture(readback, 0, texture, 0, 0, x, y, 1, 1);
	gpu_submit_work(&fence);
	gpu_fence_wait(fence);
	gpu_fence_release(fence);
	mapped = gpu_readback_map(readback);
	SDL_memcpy(out, mapped, 4);
	gpu_readback_unmap(readback);
	gpu_readback_release(readback);
}

int main(void)
{
	gpu_pipeline_info_t info;
	gpu_pipeline_t *pipeline;
	gpu_texture_t *multisampled;
	gpu_texture_t *depth_texture;
	gpu_texture_t *resolved;
	gpu_texture_t *layers;
	gpu_buffer_t *numbers;
	gpu_group_t *group;
	gpu_color_target_t color;
	gpu_depth_target_t depth;
	gpu_render_pass_t *pass;
	uint8_t first_layer[4 * 4 * 4];
	uint8_t second_layer[4 * 4 * 4];
	const float number[4] = { 0.25f, 0.0f, 0.0f, 0.0f };
	uint8_t inside[4];
	uint8_t outside[4];
	int failed = 0;

	if (!SDL_Init(SDL_INIT_VIDEO) || !gpu_create(NULL, false, 1.0f))
	{
		printf("no device: %s\n", SDL_GetError());
		return 2;
	}
	gpu_set_scene_samples(4);
	printf("samples a pixel: %u\n", gpu.scene_samples);
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("target_test.vert", 0, 0, 2);
	info.fragment_shader = gpu_load_shader("target_test.frag", 1, 1, 2);
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.depth_test = true;
	info.depth_write = true;
	info.depth_compare = SDL_GPU_COMPAREOP_LESS;
	info.color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	info.multisampled = false;
	pipeline = gpu_make_pipeline(&info, "target test");
	gpu_release_shader(info.vertex_shader);
	gpu_release_shader(info.fragment_shader);
	// (the pipeline above is for one sample a pixel: the targets too, unless
	// the layer's multisampled kind of pipeline is asked for, which needs the
	// scene's second target; the resolve is tried apart below)
	multisampled = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SIZE, SIZE, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	depth_texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, gpu.depth_format, SIZE, SIZE, 1, 1,
		SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	resolved = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SIZE, SIZE, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	layers = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D_ARRAY, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 4, 4, 2, 0,
		SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
	numbers = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ, sizeof(number));
	group = gpu_group_create(GPU_LEVEL_DRAW, "target test");
	if (pipeline == NULL || multisampled == NULL || depth_texture == NULL || resolved == NULL || layers == NULL || numbers == NULL || group == NULL)
	{
		printf("could not make the pipeline, a texture, the buffer or the group: %s\n", SDL_GetError());
		return 2;
	}
	// The first layer: half its texels 255 in the red (a mean of 127 or
	// 128), the second: all 255 in the green
	for (int i = 0; i < 16; i++)
	{
		first_layer[4 * i + 0] = (i & 1) != 0 ? 255 : 0;
		first_layer[4 * i + 1] = 255;
		first_layer[4 * i + 2] = 0;
		first_layer[4 * i + 3] = 255;
		second_layer[4 * i + 0] = 255;
		second_layer[4 * i + 1] = 255;
		second_layer[4 * i + 2] = 0;
		second_layer[4 * i + 3] = 255;
	}
	gpu_upload_texture(layers, 0, 0, 0, 0, 4, 4, first_layer, sizeof(first_layer));
	gpu_upload_texture(layers, 0, 1, 0, 0, 4, 4, second_layer, sizeof(second_layer));
	gpu_generate_mipmaps(layers);
	gpu_upload_buffer(numbers, 0, number, sizeof(number));
	gpu_flush_uploads();
	gpu_group_set_texture(group, GPU_STAGE_FRAGMENT, 0, layers, gpu.linear_clamp);
	gpu_group_set_buffer(group, GPU_STAGE_FRAGMENT, 0, numbers);
	SDL_zero(color);
	color.texture = multisampled;
	color.load = SDL_GPU_LOADOP_CLEAR;
	color.store = SDL_GPU_STOREOP_STORE;
	depth.texture = depth_texture;
	depth.load = SDL_GPU_LOADOP_CLEAR;
	depth.store = SDL_GPU_STOREOP_DONT_CARE;
	depth.clear = 1.0f;
	pass = gpu_pass_begin(&color, 1, &depth);
	gpu_pass_pipeline(pass, pipeline);
	failed |= !gpu_group_bind(pass, group);
	{
		// The half, near, from the first layer; then the whole, farther,
		// from the second: the depth test keeps the half's texels. Before
		// them 600 blocks pushed and not drawn with (two megabytes: past a
		// chunk of the backend's uniform memory)
		float near_shape[4] = { 1.0f, 0.25f, 0.0f, 0.0f };
		float near_color[4] = { 1.0f, 0.5f, 0.0f, 0.0f };
		float far_shape[4] = { 0.0f, 0.75f, 0.0f, 0.0f };
		float far_color[4] = { 0.5f, 1.0f, 0.0f, 1.0f };
		static uint8_t filler[4000];

		for (int i = 0; i < 600; i++)
		{
			gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_SCENE, filler, sizeof(filler));
		}
		gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, near_shape, sizeof(near_shape));
		gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, near_color, sizeof(near_color));
		gpu_draw(pass, 3, 1, 0, 0);
		gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, far_shape, sizeof(far_shape));
		gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, far_color, sizeof(far_color));
		gpu_draw(pass, 3, 1, 0, 0);
	}
	gpu_pass_end(pass);
	// (the half is the lower left: rows from the top, so low rows are far)
	read_texel(multisampled, 2, SIZE - 3, inside);
	read_texel(multisampled, SIZE - 3, 2, outside);
	printf("in the near half:  %3d %3d %3d %3d (expected 127 or 128, 128, 64, 255)\n", inside[0], inside[1], inside[2], inside[3]);
	printf("outside of it:     %3d %3d %3d %3d (expected 128, 255, 64, 255)\n", outside[0], outside[1], outside[2], outside[3]);
	failed |= inside[0] < 126 || inside[0] > 129 || inside[1] < 127 || inside[1] > 129 || inside[2] < 63 || inside[2] > 65 || inside[3] != 255;
	failed |= outside[0] < 127 || outside[0] > 129 || outside[1] != 255 || outside[2] < 63 || outside[2] > 65 || outside[3] != 255;
	// A multisampled target cleared and resolved into the plain one
	if (gpu.scene_samples > 1)
	{
		gpu_texture_t *samples = gpu_create_multisampled_texture(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, SIZE, SIZE, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET);
		uint8_t texel[4];

		SDL_zero(color);
		color.texture = samples;
		color.load = SDL_GPU_LOADOP_CLEAR;
		color.store = SDL_GPU_STOREOP_RESOLVE;
		color.resolve_texture = resolved;
		color.clear[0] = 0.2f;
		color.clear[1] = 0.4f;
		color.clear[2] = 0.6f;
		color.clear[3] = 1.0f;
		gpu_pass_end(gpu_pass_begin(&color, 1, NULL));
		read_texel(resolved, 5, 5, texel);
		printf("resolved:          %3d %3d %3d %3d (expected 51 102 153 255)\n", texel[0], texel[1], texel[2], texel[3]);
		failed |= texel[0] != 51 || texel[1] != 102 || texel[2] != 153 || texel[3] != 255;
		gpu_release_texture(samples);
	}
	gpu_group_release(group);
	gpu_release_pipeline(pipeline);
	gpu_release_texture(multisampled);
	gpu_release_texture(depth_texture);
	gpu_release_texture(resolved);
	gpu_release_texture(layers);
	gpu_release_buffer(numbers);
	gpu_destroy();
	SDL_Quit();
	printf(failed ? "FAILED\n" : "passed\n");
	return failed;
}
