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
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 1, &between, 1);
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
	gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 1, &between, 1);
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
	// The same again by a call the card counts: three sets of arguments,
	// the count says one; the two past it would cover the left half
	{
		const uint32_t counted[15] = { 6, 1, 0, 0, 0, 6, 1, 0, 0, 0, 6, 1, 0, 0, 0 };
		const uint32_t one = 1;
		const float no_shift[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		const float left_shift[4] = { -1.0f, 0.0f, 0.0f, 0.0f };
		gpu_buffer_t *counted_arguments = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDIRECT, sizeof(counted));
		gpu_buffer_t *count = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDIRECT, sizeof(one));

		gpu_upload_buffer(counted_arguments, 0, counted, sizeof(counted));
		gpu_upload_buffer(count, 0, &one, sizeof(one));
		gpu_flush_uploads();
		color.load = SDL_GPU_LOADOP_CLEAR;
		pass = gpu_pass_begin(&color, 1, NULL);
		gpu_pass_pipeline(pass, pipeline);
		gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 1, &between, 1);
		failed |= !gpu_group_bind_mapped(pass, material, &material_map);
		gpu_pass_vertex_buffers(pass, 0, &vertex, 1);
		gpu_pass_index_buffer(pass, index, SDL_GPU_INDEXELEMENTSIZE_16BIT);
		// (where the card counts: one draw, the right half; where it does
		// not, all three are made, and the test tells no more than that)
		gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, gpu_draws_counted() ? no_shift : left_shift, sizeof(no_shift));
		gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, tint, sizeof(tint));
		gpu_draw_indexed_indirect_count(pass, counted_arguments, 0, count, 0, 3);
		gpu_pass_end(pass);
		read_texels(target, left, right);
		if (gpu_draws_counted())
		{
			printf("counted by the card, right: %3d %3d %3d %3d (expected 100 150 100 255), left: alpha %d (expected 0)\n", right[0], right[1], right[2],
				right[3], left[3]);
			failed |= right[0] != 100 || right[1] != 150 || right[2] != 100 || right[3] != 255 || left[3] != 0;
		}
		else
		{
			printf("no call counted by the card here: all the draws made, left: %3d %3d %3d %3d (expected 100 150 100 255)\n", left[0], left[1],
				left[2], left[3]);
			failed |= left[0] != 100 || left[1] != 150 || left[2] != 100 || left[3] != 255;
		}
		color.load = SDL_GPU_LOADOP_LOAD;
		gpu_release_buffer(counted_arguments);
		gpu_release_buffer(count);
	}
	// The card asked whether a draw reached the picture: slot 0 round the
	// quad drawn, slot 1 round nothing, the answers read when their set's
	// turn comes again (some frames after; a set a frame)
	{
		bool known[GPU_OCCLUSION_SLOTS];
		uint32_t shown[GPU_OCCLUSION_SLOTS];
		bool asked = false;

		for (int frame = 0; frame < 8; frame++)
		{
			asked = gpu_occlusion_begin_frame(known, shown);
			if (!asked || (known[0] && known[1]))
			{
				break;
			}
			pass = gpu_pass_begin(&color, 1, NULL);
			gpu_pass_viewport(pass, 0.0f, 0.0f, 8.0f, 8.0f);
			gpu_pass_pipeline(pass, pipeline);
			gpu_pass_textures(pass, GPU_STAGE_FRAGMENT, 1, &between, 1);
			failed |= !gpu_group_bind_mapped(pass, material, &material_map);
			gpu_pass_vertex_buffers(pass, 0, &vertex, 1);
			gpu_pass_index_buffer(pass, index, SDL_GPU_INDEXELEMENTSIZE_16BIT);
			gpu_push_block(GPU_STAGE_VERTEX, GPU_BLOCK_DRAW, shift, sizeof(shift));
			gpu_push_block(GPU_STAGE_FRAGMENT, GPU_BLOCK_DRAW, tint, sizeof(tint));
			gpu_occlusion_begin(0);
			gpu_draw_indexed(pass, 6, 1, 0, 0, 0);
			gpu_occlusion_end(0);
			gpu_occlusion_begin(1);
			gpu_occlusion_end(1);
			gpu_pass_end(pass);
			read_texels(target, left, right);
		}
		if (asked)
		{
			printf("asked of the card: the quad drawn known %d, %u pixels (expected 1, 32 or as many as can be), nothing drawn known %d, %u pixels "
				"(expected 1, 0)\n", known[0], shown[0], known[1], shown[1]);
			failed |= !known[0] || (shown[0] != 32u && shown[0] != UINT32_MAX) || !known[1] || shown[1] != 0u;
		}
		else
		{
			printf("no occlusion queries on this backend\n");
		}
	}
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
