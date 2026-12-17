// The GPU layer's drawing (engine/gpu.h), without the engine: a quad from a
// vertex and an index buffer, drawn by arguments read from a buffer, moved
// by a block pushed to the vertex stage and tinted by one pushed to the
// fragment stage, its color from a group bound by a map with a gap in it.
// The quad covers the target's left half only when the vertex block
// arrived; read back at a texel on each side. Run by run.sh.
#include "gpu.h"
#include <stdio.h>

static gpu_texture_t *one_texel(uint8_t r, uint8_t g, uint8_t b)
{
	uint8_t texel[4] = { r, g, b, 255 };
	gpu_texture_t *texture = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);

	gpu_upload_texture(texture, 0, 0, 0, 0, 1, 1, texel, 4);
	return texture;
}

static void read_texels(gpu_texture_t *target, uint8_t left[4], uint8_t right[4])
{
	SDL_GPUTransferBufferCreateInfo transfer_info;
	SDL_GPUTransferBuffer *transfer;
	SDL_GPUTextureRegion region;
	SDL_GPUTextureTransferInfo destination;
	SDL_GPUCopyPass *copy;
	SDL_GPUFence *fence = NULL;
	const uint8_t *mapped;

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
	SDL_memcpy(left, mapped + (4 * 8 + 1) * 4, 4);
	SDL_memcpy(right, mapped + (4 * 8 + 6) * 4, 4);
	SDL_UnmapGPUTransferBuffer(gpu.device, transfer);
	SDL_ReleaseGPUTransferBuffer(gpu.device, transfer);
}

int main(void)
{
	// A quad over the target's right half: the vertex block moves it left
	const float corners[8] = { 0.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, 0.0f, 1.0f };
	const uint16_t indices[6] = { 0, 1, 2, 0, 2, 3 };
	// (index count, instance count, first index, vertex offset, first instance)
	const uint32_t arguments[5] = { 6, 1, 0, 0, 0 };
	const float shift[4] = { -1.0f, 0.0f, 0.0f, 0.0f };
	const float tint[4] = { 0.5f, 1.0f, 1.0f, 1.0f };
	SDL_GPUVertexBufferDescription vertex_buffer = { 0, sizeof(float) * 2, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 };
	SDL_GPUVertexAttribute vertex_attribute = { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0 };
	gpu_color_target_t color;
	gpu_pipeline_info_t info;
	gpu_pipeline_t *pipeline;
	gpu_group_t *material;
	gpu_group_map_t material_map;
	gpu_texture_t *target;
	gpu_texture_t *red;
	gpu_texture_t *green;
	gpu_texture_t *blue;
	gpu_buffer_t *vertex;
	gpu_buffer_t *index;
	gpu_buffer_t *argument;
	gpu_render_pass_t *pass;
	SDL_GPUTextureSamplerBinding between;
	uint8_t left[4];
	uint8_t right[4];
	int failed;

	if (!SDL_Init(SDL_INIT_VIDEO) || !gpu_create(NULL, false, 1.0f))
	{
		printf("no device: %s\n", SDL_GetError());
		return 2;
	}
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("draw_test.vert", 0, 0, 2);
	info.fragment_shader = gpu_load_shader("draw_test.frag", 3, 0, 2);
	info.vertex_buffers = &vertex_buffer;
	info.vertex_buffer_count = 1;
	info.vertex_attributes = &vertex_attribute;
	info.vertex_attribute_count = 1;
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.no_depth = true;
	info.color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	pipeline = gpu_make_pipeline(&info, "draw test");
	gpu_release_shader(info.vertex_shader);
	gpu_release_shader(info.fragment_shader);
	target = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 8, 8, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	red = one_texel(200, 0, 0);
	green = one_texel(0, 150, 0);
	blue = one_texel(0, 0, 100);
	vertex = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(corners));
	index = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, sizeof(indices));
	argument = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDIRECT, sizeof(arguments));
	material = gpu_group_create(GPU_LEVEL_MATERIAL, "test material");
	if (pipeline == NULL || target == NULL || vertex == NULL || index == NULL || argument == NULL || material == NULL)
	{
		printf("could not make the pipeline, the target, a buffer or the group\n");
		return 2;
	}
	gpu_upload_buffer(vertex, 0, corners, sizeof(corners));
	gpu_upload_buffer(index, 0, indices, sizeof(indices));
	gpu_upload_buffer(argument, 0, arguments, sizeof(arguments));
	gpu_flush_uploads();
	// The material's two textures at the shader's slots 0 and 2
	gpu_group_set_texture(material, GPU_STAGE_FRAGMENT, 0, red, gpu.nearest_clamp);
	gpu_group_set_texture(material, GPU_STAGE_FRAGMENT, 1, green, gpu.nearest_clamp);
	gpu_group_map_clear(&material_map);
	gpu_group_map_texture(&material_map, GPU_STAGE_FRAGMENT, 0, 0);
	gpu_group_map_texture(&material_map, GPU_STAGE_FRAGMENT, 1, 2);
	between.texture = blue;
	between.sampler = gpu.nearest_clamp;
	SDL_zero(color);
	color.texture = target;
	color.load = SDL_GPU_LOADOP_CLEAR;
	color.store = SDL_GPU_STOREOP_STORE;
	pass = gpu_pass_begin(&color, 1, NULL);
	gpu_pass_pipeline(pass, pipeline);
	SDL_BindGPUFragmentSamplers(pass, 1, &between, 1);
	failed = !gpu_group_bind_mapped(pass, material, &material_map);
	gpu_pass_vertex_buffers(pass, 0, &vertex, 1);
	gpu_pass_index_buffer(pass, index, SDL_GPU_INDEXELEMENTSIZE_16BIT);
	gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, shift, sizeof(shift));
	gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, tint, sizeof(tint));
	gpu_draw_indexed_indirect(pass, argument, 0, 1);
	gpu_pass_end(pass);
	read_texels(target, left, right);
	printf("left:  %3d %3d %3d %3d (expected 100 150 100 255)\n", left[0], left[1], left[2], left[3]);
	printf("right: %3d %3d %3d %3d (expected   0   0   0   0)\n", right[0], right[1], right[2], right[3]);
	failed |= left[0] != 100 || left[1] != 150 || left[2] != 100 || left[3] != 255;
	failed |= right[0] != 0 || right[1] != 0 || right[2] != 0 || right[3] != 0;
	// The same quad by gpu_draw_indexed, not moved: the right half, in a
	// pass that keeps what the first one drew, through a viewport set to
	// the whole target
	color.load = SDL_GPU_LOADOP_LOAD;
	pass = gpu_pass_begin(&color, 1, NULL);
	gpu_pass_viewport(pass, 0.0f, 0.0f, 8.0f, 8.0f);
	gpu_pass_pipeline(pass, pipeline);
	SDL_BindGPUFragmentSamplers(pass, 1, &between, 1);
	failed |= !gpu_group_bind_mapped(pass, material, &material_map);
	gpu_pass_vertex_buffers(pass, 0, &vertex, 1);
	gpu_pass_index_buffer(pass, index, SDL_GPU_INDEXELEMENTSIZE_16BIT);
	{
		const float no_shift[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, no_shift, sizeof(no_shift));
	}
	gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, tint, sizeof(tint));
	gpu_draw_indexed(pass, 6, 1, 0, 0, 0);
	gpu_pass_end(pass);
	read_texels(target, left, right);
	printf("not moved, right: %3d %3d %3d %3d (expected 100 150 100 255), the left kept: alpha %d (expected 255)\n", right[0], right[1], right[2], right[3],
		left[3]);
	failed |= right[0] != 100 || right[1] != 150 || right[2] != 100 || right[3] != 255 || left[3] != 255;
	// A map asking for a slot the group does not hold must not bind
	gpu_group_map_texture(&material_map, GPU_STAGE_FRAGMENT, 2, 3);
	SDL_SetHint(SDL_HINT_ASSERT, "ignore");
	pass = gpu_pass_begin(&color, 1, NULL);
	if (gpu_group_bind_mapped(pass, material, &material_map))
	{
		printf("a map asking for an empty slot was bound\n");
		failed = 1;
	}
	gpu_pass_end(pass);
	gpu_submit_work(NULL);
	gpu_group_release(material);
	gpu_release_pipeline(pipeline);
	gpu_release_texture(target);
	gpu_release_texture(red);
	gpu_release_texture(green);
	gpu_release_texture(blue);
	gpu_release_buffer(vertex);
	gpu_release_buffer(index);
	gpu_release_buffer(argument);
	gpu_destroy();
	SDL_Quit();
	printf(failed ? "FAILED\n" : "passed\n");
	return failed;
}
