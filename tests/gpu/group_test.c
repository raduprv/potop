// The GPU layer's groups (engine/gpu.h), without the engine: a triangle
// over a small target, its color taken from four 1x1 textures, three
// through a draw's group that starts at slot 1 and one bound the old way
// at slot 0; read back and compared. A group with an empty slot must not
// bind; a slot set again must show at the next draw. Run by run.sh (a
// software Vulkan will do). The same test is to pass unchanged when Vulkan
// is underneath in SDL_GPU's place (docs/claude/05_vulkan_plan.md).
#include "gpu.h"
#include <stdio.h>

static gpu_texture_t *one_texel(uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
	uint8_t texel[4] = { r, g, b, a };
	gpu_texture_t *texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);

	gpu_upload_texture(texture, 0, 0, 0, 0, 1, 1, texel, 4);
	return texture;
}

static int draw_and_read(gpu_texture_t *target, gpu_pipeline_t *pipeline, gpu_group_t *group, gpu_texture_t *scene_texture, uint8_t out[4])
{
	SDL_GPUColorTargetInfo color;
	SDL_GPUTextureSamplerBinding scene = { scene_texture, gpu.nearest_clamp };
	SDL_GPUTransferBufferCreateInfo transfer_info;
	SDL_GPUTransferBuffer *transfer;
	SDL_GPUTextureRegion region;
	SDL_GPUTextureTransferInfo destination;
	SDL_GPUCopyPass *copy;
	SDL_GPUFence *fence = NULL;
	gpu_render_pass_t *pass;
	const uint8_t *mapped;

	gpu_flush_uploads();
	SDL_zero(color);
	color.texture = target;
	color.load_op = SDL_GPU_LOADOP_CLEAR;
	color.store_op = SDL_GPU_STOREOP_STORE;
	pass = SDL_BeginGPURenderPass(gpu_commands(), &color, 1, NULL);
	if (pass == NULL)
	{
		return 0;
	}
	gpu_pass_pipeline(pass, pipeline);
	SDL_BindGPUFragmentSamplers(pass, 0, &scene, 1);
	if (!gpu_group_bind(pass, group))
	{
		SDL_EndGPURenderPass(pass);
		gpu_submit_work(NULL);
		return 0;
	}
	gpu_draw(pass, 3, 1, 0, 0);
	SDL_EndGPURenderPass(pass);
	SDL_zero(transfer_info);
	transfer_info.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
	transfer_info.size = 8 * 8 * 4;
	transfer = SDL_CreateGPUTransferBuffer(gpu.device, &transfer_info);
	SDL_zero(region);
	region.texture = target;
	region.w = 8;
	region.h = 8;
	region.d = 1;
	SDL_zero(destination);
	destination.transfer_buffer = transfer;
	copy = SDL_BeginGPUCopyPass(gpu_commands());
	SDL_DownloadFromGPUTexture(copy, &region, &destination);
	SDL_EndGPUCopyPass(copy);
	gpu_submit_work(&fence);
	if (fence != NULL)
	{
		SDL_WaitForGPUFences(gpu.device, true, &fence, 1);
		SDL_ReleaseGPUFence(gpu.device, fence);
	}
	mapped = SDL_MapGPUTransferBuffer(gpu.device, transfer, false);
	SDL_memcpy(out, mapped + (4 * 8 + 4) * 4, 4);
	SDL_UnmapGPUTransferBuffer(gpu.device, transfer);
	SDL_ReleaseGPUTransferBuffer(gpu.device, transfer);
	return 1;
}

int main(void)
{
	gpu_pipeline_info_t info;
	gpu_pipeline_t *pipeline;
	gpu_group_t *group;
	gpu_texture_t *target;
	gpu_texture_t *red;
	gpu_texture_t *green;
	gpu_texture_t *blue;
	gpu_texture_t *other_green;
	gpu_texture_t *scene_texture;
	uint8_t texel[4];
	int failed = 0;

	if (!SDL_Init(SDL_INIT_VIDEO) || !gpu_create(NULL, false, 1.0f))
	{
		printf("no device: %s\n", SDL_GetError());
		return 2;
	}
	printf("driver: %s\n", SDL_GetGPUDeviceDriver(gpu.device));
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("group_test.vert", 0, 0, 0);
	info.fragment_shader = gpu_load_shader("group_test.frag", 4, 0, 0);
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.no_depth = true;
	info.color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	pipeline = gpu_make_pipeline(&info, "group test");
	gpu_release_shader(info.vertex_shader);
	gpu_release_shader(info.fragment_shader);
	target = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 8, 8, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	red = one_texel(200, 0, 0, 0);
	green = one_texel(0, 150, 0, 0);
	blue = one_texel(0, 0, 100, 0);
	other_green = one_texel(0, 60, 0, 0);
	scene_texture = one_texel(0, 0, 0, 255);
	group = gpu_group_create(GPU_LEVEL_DRAW, "test");
	if (pipeline == NULL || target == NULL || group == NULL)
	{
		printf("could not make the pipeline, the target or the group\n");
		return 2;
	}
	gpu_group_first_slots(group, GPU_STAGE_FRAGMENT, 1, 0);
	gpu_group_set_texture(group, GPU_STAGE_FRAGMENT, 0, red, gpu.nearest_clamp);
	gpu_group_set_texture(group, GPU_STAGE_FRAGMENT, 2, blue, gpu.nearest_clamp);
	// (slot 1 left empty: the bind must refuse, and the target stay cleared)
	SDL_SetAssertionHandler(NULL, NULL);
	SDL_SetHint(SDL_HINT_ASSERT, "ignore");
	if (gpu_group_bind(NULL, group) || draw_and_read(target, pipeline, group, scene_texture, texel) != 0)
	{
		printf("a group with an empty slot was bound\n");
		failed = 1;
	}
	gpu_group_set_texture(group, GPU_STAGE_FRAGMENT, 1, green, gpu.nearest_clamp);
	draw_and_read(target, pipeline, group, scene_texture, texel);
	printf("whole:                %3d %3d %3d %3d (expected 200 150 100 255)\n", texel[0], texel[1], texel[2], texel[3]);
	failed |= texel[0] != 200 || texel[1] != 150 || texel[2] != 100 || texel[3] != 255;
	gpu_group_set_texture(group, GPU_STAGE_FRAGMENT, 1, other_green, gpu.nearest_clamp);
	draw_and_read(target, pipeline, group, scene_texture, texel);
	printf("slot 1 set to another: %3d %3d %3d %3d (expected 200  60 100 255)\n", texel[0], texel[1], texel[2], texel[3]);
	failed |= texel[0] != 200 || texel[1] != 60 || texel[2] != 100 || texel[3] != 255;
	gpu_group_release(group);
	gpu_release_pipeline(pipeline);
	gpu_release_texture(target);
	gpu_release_texture(red);
	gpu_release_texture(green);
	gpu_release_texture(blue);
	gpu_release_texture(other_green);
	gpu_release_texture(scene_texture);
	gpu_destroy();
	SDL_Quit();
	printf(failed ? "FAILED\n" : "passed\n");
	return failed;
}
