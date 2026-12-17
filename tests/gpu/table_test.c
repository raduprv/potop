// The GPU layer's texture table (engine/gpu.h, gpu_table_*), without the
// engine: textures put in the table and read by their slots alone, one by
// the draw's word and one by a slot that changes within the draw; one
// taken out and another put in between two draws; a slot taken out not
// given again while commands that read it may still run; slots taken side
// by side, and what they hold forgotten when a texture is released. Where there is no table (SDL_GPU) there is nothing to test.
// Run by run.sh.
#include "gpu.h"
#include <stdio.h>

static gpu_texture_t *one_texel(uint8_t r, uint8_t g, uint8_t b)
{
	uint8_t texel[4] = { r, g, b, 255 };
	gpu_texture_t *texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);

	gpu_upload_texture(texture, 0, 0, 0, 0, 1, 1, texel, 4);
	return texture;
}

static void draw_halves(gpu_pipeline_t *pipeline, gpu_texture_t *target, uint32_t left_slot, uint32_t right_slot)
{
	const int32_t slots[4] = { 0, (int32_t)right_slot, 0, 0 };
	gpu_color_target_t color;
	gpu_render_pass_t *pass;

	SDL_zero(color);
	color.texture = target;
	color.load = SDL_GPU_LOADOP_CLEAR;
	color.store = SDL_GPU_STOREOP_STORE;
	pass = gpu_pass_begin(&color, 1, NULL);
	gpu_pass_pipeline(pass, pipeline);
	gpu_pass_draw_word(pass, left_slot);
	gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, slots, sizeof(slots));
	gpu_draw(pass, 3, 1, 0, 0);
	gpu_pass_end(pass);
}

static void read_texels(gpu_texture_t *target, uint8_t left[4], uint8_t right[4])
{
	gpu_readback_t *readback = gpu_readback_create(8 * 8 * 4);
	gpu_fence_t *fence = NULL;
	const uint8_t *mapped;

	gpu_readback_texture(readback, 0, target, 0, 0, 0, 0, 8, 8);
	gpu_submit_work(&fence);
	gpu_fence_wait(fence);
	gpu_fence_release(fence);
	mapped = gpu_readback_map(readback);
	SDL_memcpy(left, mapped + (4 * 8 + 1) * 4, 4);
	SDL_memcpy(right, mapped + (4 * 8 + 6) * 4, 4);
	gpu_readback_unmap(readback);
	gpu_readback_release(readback);
}

int main(void)
{
	gpu_pipeline_info_t info;
	gpu_pipeline_t *pipeline;
	gpu_texture_t *target;
	gpu_texture_t *red;
	gpu_texture_t *green;
	gpu_texture_t *blue;
	uint32_t red_slot;
	uint32_t green_slot;
	uint32_t blue_slot;
	uint32_t again_slot;
	uint8_t left[4];
	uint8_t right[4];
	int failed = 0;

	if (!SDL_Init(SDL_INIT_VIDEO) || !gpu_create(NULL, false, 1.0f))
	{
		printf("no device: %s\n", SDL_GetError());
		return 2;
	}
	if (!gpu_table_available())
	{
		printf("no texture table on this backend: nothing to test\npassed\n");
		gpu_destroy();
		SDL_Quit();
		return 0;
	}
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("table_test.vert", 0, 0, 0);
	info.fragment_shader = gpu_load_shader("table_test.frag", 0, 0, 2);
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.no_depth = true;
	info.color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	pipeline = gpu_make_pipeline(&info, "table test");
	gpu_release_shader(info.vertex_shader);
	gpu_release_shader(info.fragment_shader);
	target = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 8, 8, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	red = one_texel(200, 0, 0);
	green = one_texel(0, 150, 0);
	blue = one_texel(0, 0, 100);
	if (pipeline == NULL || target == NULL || red == NULL || green == NULL || blue == NULL)
	{
		printf("could not make the pipeline, the target or a texture\n");
		return 2;
	}
	gpu_flush_uploads();
	red_slot = gpu_table_add(red, gpu.nearest_clamp);
	green_slot = gpu_table_add(green, gpu.nearest_clamp);
	printf("slots: %u %u\n", red_slot, green_slot);
	failed |= red_slot == GPU_TABLE_NONE || green_slot == GPU_TABLE_NONE || red_slot == green_slot;
	draw_halves(pipeline, target, red_slot, green_slot);
	// One taken out and another put in while the draw above is recorded and
	// not yet run: the new one must not get the slot the draw reads
	gpu_table_remove(red_slot);
	blue_slot = gpu_table_add(blue, gpu.nearest_clamp);
	printf("a slot taken out with a draw of it not yet run, the next given: %u (expected not %u)\n", blue_slot, red_slot);
	failed |= blue_slot == GPU_TABLE_NONE || blue_slot == red_slot || blue_slot == green_slot;
	read_texels(target, left, right);
	printf("left:  %3d %3d %3d %3d (expected 200   0   0 255)\n", left[0], left[1], left[2], left[3]);
	printf("right: %3d %3d %3d %3d (expected   0 150   0 255)\n", right[0], right[1], right[2], right[3]);
	failed |= left[0] != 200 || left[1] != 0 || left[2] != 0 || left[3] != 255;
	failed |= right[0] != 0 || right[1] != 150 || right[2] != 0 || right[3] != 255;
	// The one put in since, beside one that stayed
	draw_halves(pipeline, target, green_slot, blue_slot);
	read_texels(target, left, right);
	printf("left:  %3d %3d %3d %3d (expected   0 150   0 255)\n", left[0], left[1], left[2], left[3]);
	printf("right: %3d %3d %3d %3d (expected   0   0 100 255)\n", right[0], right[1], right[2], right[3]);
	failed |= left[0] != 0 || left[1] != 150 || left[2] != 0 || left[3] != 255;
	failed |= right[0] != 0 || right[1] != 0 || right[2] != 100 || right[3] != 255;
	// Everything has run: a slot taken out long since is given again
	// (every slot gone round once first: the table does not fill up)
	gpu_wait_idle();
	gpu_release_texture(red);
	red = one_texel(50, 60, 70);
	gpu_flush_uploads();
	again_slot = GPU_TABLE_NONE;
	for (int i = 0; i < 100000 && again_slot != red_slot; i++)
	{
		again_slot = gpu_table_add(red, gpu.nearest_clamp);
		if (again_slot != red_slot)
		{
			// (nothing recorded since: free again at once)
			gpu_table_remove(again_slot);
		}
	}
	printf("the slot taken out, given again once all has run: %s\n", again_slot == red_slot ? "yes" : "NO");
	failed |= again_slot != red_slot;
	draw_halves(pipeline, target, again_slot, blue_slot);
	read_texels(target, left, right);
	printf("left:  %3d %3d %3d %3d (expected  50  60  70 255)\n", left[0], left[1], left[2], left[3]);
	failed |= left[0] != 50 || left[1] != 60 || left[2] != 70 || left[3] != 255;
	// A material's worth: slots side by side, read from the first by the
	// draw's word; what a slot holds forgotten when its texture is released
	{
		uint32_t run = gpu_table_take(4);
		bool put = run != GPU_TABLE_NONE && gpu_table_put(run, blue, gpu.nearest_clamp) && gpu_table_put(run + 1, green, gpu.nearest_clamp)
			&& gpu_table_put(run + 2, red, gpu.nearest_clamp) && gpu_table_put(run + 3, green, gpu.nearest_clamp);
		bool held = put && gpu_table_holds(run + 2, red, gpu.nearest_clamp) && !gpu_table_holds(run + 2, red, gpu.linear_clamp)
			&& !gpu_table_holds(run + 2, green, gpu.nearest_clamp);

		printf("four slots side by side from %u: %s, what they hold known: %s\n", run, put ? "put" : "NOT PUT", held ? "yes" : "NO");
		failed |= !put || !held;
		draw_halves(pipeline, target, run, run + 1);
		read_texels(target, left, right);
		printf("left:  %3d %3d %3d %3d (expected   0   0 100 255)\n", left[0], left[1], left[2], left[3]);
		printf("right: %3d %3d %3d %3d (expected   0 150   0 255)\n", right[0], right[1], right[2], right[3]);
		failed |= left[0] != 0 || left[1] != 0 || left[2] != 100 || right[0] != 0 || right[1] != 150 || right[2] != 0;
		gpu_release_texture(red);
		red = NULL;
		held = !gpu_table_holds(run + 2, red, gpu.nearest_clamp) && gpu_table_holds(run + 1, green, gpu.nearest_clamp);
		printf("a released texture's slot no longer held, the others still: %s\n", held ? "yes" : "NO");
		failed |= !held;
		gpu_table_give_back(run, 4);
	}
	gpu_table_remove(again_slot);
	gpu_table_remove(green_slot);
	gpu_table_remove(blue_slot);
	gpu_submit_work(NULL);
	gpu_release_pipeline(pipeline);
	gpu_release_texture(target);
	gpu_release_texture(red);
	gpu_release_texture(green);
	gpu_release_texture(blue);
	gpu_destroy();
	SDL_Quit();
	printf(failed ? "FAILED\n" : "passed\n");
	return failed;
}
