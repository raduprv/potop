// The GPU layer's rays (engine/gpu.h), without the engine: a bottom
// structure of one triangle, a top one of an instance of it, and a fragment
// shader that sends a ray a texel and tells what it hit. The triangle lies
// over the target's left half: the left texel read back is a hit with the
// instance's number, the right one a miss; then the instance is moved to
// the right and numbered anew, and the two change places. Passes, saying
// so, where the card or the backend has no rays. Run by run.sh.
#include "gpu.h"
#include <stdio.h>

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

static void draw(gpu_texture_t *target, gpu_pipeline_t *pipeline, gpu_buffer_t *vertex, gpu_buffer_t *index)
{
	gpu_color_target_t color;
	gpu_render_pass_t *pass;

	SDL_zero(color);
	color.texture = target;
	color.load = SDL_GPU_LOADOP_CLEAR;
	color.store = SDL_GPU_STOREOP_STORE;
	pass = gpu_pass_begin(&color, 1, NULL);
	gpu_pass_pipeline(pass, pipeline);
	gpu_pass_vertex_buffers(pass, 0, &vertex, 1);
	gpu_pass_index_buffer(pass, index, SDL_GPU_INDEXELEMENTSIZE_16BIT);
	gpu_draw_indexed(pass, 6, 1, 0, 0, 0);
	gpu_pass_end(pass);
}

int main(void)
{
	// The whole target, to send the rays from
	const float corners[8] = { -1.0f, -1.0f, 1.0f, -1.0f, 1.0f, 1.0f, -1.0f, 1.0f };
	const uint16_t indices[6] = { 0, 1, 2, 0, 2, 3 };
	// The triangle the rays are sent at: at z 0, from x -1 to nearly 0
	// where the rays go (y 0.1)
	const float triangle[9] = { -1.0f, -10.0f, 0.0f, -1.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f };
	// (and the same one turned round: its other side to the rays)
	const uint32_t triangle_indices[6] = { 0, 1, 2, 0, 2, 1 };
	SDL_GPUVertexBufferDescription vertex_buffer = { 0, sizeof(float) * 2, SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 };
	SDL_GPUVertexAttribute vertex_attribute = { 0, 0, SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2, 0 };
	gpu_ray_instance_t instance = { { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f }, NULL, 5, false };
	gpu_ray_structure_t *turned;
	gpu_pipeline_info_t info;
	gpu_pipeline_t *pipeline;
	gpu_texture_t *target;
	gpu_buffer_t *vertex;
	gpu_buffer_t *index;
	gpu_buffer_t *triangle_vertex;
	gpu_buffer_t *triangle_index;
	gpu_ray_structure_t *bottom;
	gpu_ray_structure_t *top;
	uint8_t left[4];
	uint8_t right[4];
	int failed = 0;

	if (!SDL_Init(SDL_INIT_VIDEO) || !gpu_create(NULL, false, 1.0f))
	{
		printf("no device: %s\n", SDL_GetError());
		return 2;
	}
	if (!gpu_rays_available())
	{
		printf("no rays on this card or backend: nothing to test\npassed\n");
		gpu_destroy();
		SDL_Quit();
		return 0;
	}
	SDL_zero(info);
	info.vertex_shader = gpu_load_shader("rays_test.vert", 0, 0, 0);
	info.fragment_shader = gpu_load_shader("rays_test.frag", 0, 0, 0);
	info.vertex_buffers = &vertex_buffer;
	info.vertex_buffer_count = 1;
	info.vertex_attributes = &vertex_attribute;
	info.vertex_attribute_count = 1;
	info.cull = SDL_GPU_CULLMODE_NONE;
	info.no_depth = true;
	info.color_format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
	pipeline = gpu_make_pipeline(&info, "rays test");
	gpu_release_shader(info.vertex_shader);
	gpu_release_shader(info.fragment_shader);
	target = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 8, 8, 1, 1,
		SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER);
	vertex = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(corners));
	index = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, sizeof(indices));
	triangle_vertex = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(triangle));
	triangle_index = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, sizeof(triangle_indices));
	if (pipeline == NULL || target == NULL || vertex == NULL || index == NULL || triangle_vertex == NULL || triangle_index == NULL)
	{
		printf("could not make the pipeline, the target or a buffer\n");
		return 2;
	}
	gpu_upload_buffer(vertex, 0, corners, sizeof(corners));
	gpu_upload_buffer(index, 0, indices, sizeof(indices));
	gpu_upload_buffer(triangle_vertex, 0, triangle, sizeof(triangle));
	gpu_upload_buffer(triangle_index, 0, triangle_indices, sizeof(triangle_indices));
	{
		const gpu_ray_part_t whole = { 0, 1, true };

		const gpu_ray_part_t whole_turned = { sizeof(uint32_t) * 3, 1, true };

		bottom = gpu_ray_bottom_create(triangle_vertex, 0, sizeof(float) * 3, 3, triangle_index, &whole, 1);
		turned = gpu_ray_bottom_create(triangle_vertex, 0, sizeof(float) * 3, 3, triangle_index, &whole_turned, 1);
	}
	top = gpu_ray_top_create(4);
	if (bottom == NULL || turned == NULL || top == NULL)
	{
		printf("could not make the structures: %s\n", SDL_GetError());
		return 1;
	}
	instance.bottom = bottom;
	failed |= !gpu_ray_top_set(top, &instance, 1);
	gpu_table_rays(top);
	draw(target, pipeline, vertex, index);
	read_texels(target, left, right);
	printf("the triangle on the left, left:  %3d %3d %3d (expected 100 200   0)\n", left[0], left[1], left[2]);
	printf("the triangle on the left, right: %3d %3d %3d (expected   0   0  50)\n", right[0], right[1], right[2]);
	failed |= left[0] != 100 || left[1] != 200 || left[2] != 0;
	failed |= right[0] != 0 || right[1] != 0 || right[2] != 50;
	// The instance moved to the right and numbered anew: the same top
	// structure set again
	instance.transform[3] = 1.2f;
	instance.number = 9;
	failed |= !gpu_ray_top_set(top, &instance, 1);
	draw(target, pipeline, vertex, index);
	read_texels(target, left, right);
	printf("moved to the right, left:  %3d %3d %3d (expected   0   0  50)\n", left[0], left[1], left[2]);
	printf("moved to the right, right: %3d %3d %3d (expected 180 200   0)\n", right[0], right[1], right[2]);
	failed |= left[0] != 0 || left[1] != 0 || left[2] != 50;
	failed |= right[0] != 180 || right[1] != 200 || right[2] != 0;
	// One sided (the test's rays ask for fronts alone; the instances above
	// are met from both sides): the triangle as it is has its front to
	// the rays ((v1 - v0) x (v2 - v0) points at where they come from), the
	// one turned round its back
	instance.transform[3] = 0.0f;
	instance.number = 5;
	instance.one_sided = true;
	failed |= !gpu_ray_top_set(top, &instance, 1);
	draw(target, pipeline, vertex, index);
	read_texels(target, left, right);
	printf("one sided, its front, left: %3d %3d %3d (expected 100 200   0)\n", left[0], left[1], left[2]);
	failed |= left[0] != 100 || left[1] != 200 || left[2] != 0;
	instance.bottom = turned;
	failed |= !gpu_ray_top_set(top, &instance, 1);
	draw(target, pipeline, vertex, index);
	read_texels(target, left, right);
	printf("one sided, its back, left:  %3d %3d %3d (expected   0   0  50)\n", left[0], left[1], left[2]);
	failed |= left[0] != 0 || left[1] != 0 || left[2] != 50;
	instance.one_sided = false;
	failed |= !gpu_ray_top_set(top, &instance, 1);
	draw(target, pipeline, vertex, index);
	read_texels(target, left, right);
	printf("its back, both sides, left: %3d %3d %3d (expected 100 200   0)\n", left[0], left[1], left[2]);
	failed |= left[0] != 100 || left[1] != 200 || left[2] != 0;
	// A compute shader's rays (the structure its set 3): the triangle on
	// the left again, numbered 5; then met only by a ray of its kind
	{
		gpu_compute_layout_t layout = { 0, 0, 1, 0, 64, 0, 0 };
		gpu_compute_pipeline_t *compute = gpu_load_compute("rays_test.comp", &layout);
		gpu_buffer_t *words = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, 256);
		SDL_GPUStorageBufferReadWriteBinding output;
		gpu_compute_pass_t *pass;
		gpu_readback_t *readback = gpu_readback_create(sizeof(uint32_t) * 2);
		gpu_fence_t *fence = NULL;
		const uint32_t *mapped;

		instance.bottom = bottom;
		failed |= !gpu_ray_top_set(top, &instance, 1);
		SDL_zero(output);
		output.buffer = words;
		pass = compute != NULL ? gpu_compute_begin(NULL, 0, &output, 1) : NULL;
		if (pass == NULL)
		{
			printf("no compute pass for the rays\n");
			return 1;
		}
		gpu_compute_pipeline(pass, compute);
		gpu_compute_dispatch(pass, 1, 1, 1);
		gpu_compute_end(pass);
		failed |= !gpu_readback_buffer(readback, 0, words, 0, sizeof(uint32_t) * 2);
		gpu_submit_work(&fence);
		gpu_fence_wait(fence);
		gpu_fence_release(fence);
		mapped = gpu_readback_map(readback);
		printf("a compute shader's rays, left: %u, right: %u (expected 6 and 0)\n", mapped[0], mapped[1]);
		failed |= mapped[0] != 6 || mapped[1] != 0;
		gpu_readback_unmap(readback);
		gpu_readback_release(readback);
		gpu_release_buffer(words);
		gpu_release_compute_pipeline(compute);
	}
	// The same triangle from packed positions (gpu_ray_bottom_create_packed:
	// four 16 bit signed normalized numbers a vertex, 20 bytes each as the
	// objects' packed vertices): -1..1 of a box of half side 10 about
	// (-0.5, 0, 0), which the instance's matrix scales and places
	if (gpu_rays_packed_available())
	{
		int16_t packed[3][10];
		gpu_buffer_t *packed_vertex = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, sizeof(packed));
		const gpu_ray_part_t whole = { 0, 1, true };
		gpu_ray_instance_t placed = { { 10.0f, 0.0f, 0.0f, -0.5f, 0.0f, 10.0f, 0.0f, 0.0f, 0.0f, 0.0f, 10.0f, 0.0f }, NULL, 5, false };
		gpu_ray_structure_t *packed_bottom;

		SDL_zeroa(packed);
		for (int v = 0; v < 3; v++)
		{
			packed[v][0] = (int16_t)SDL_lroundf((triangle[3 * v] + 0.5f) / 10.0f * 32767.0f);
			packed[v][1] = (int16_t)SDL_lroundf(triangle[3 * v + 1] / 10.0f * 32767.0f);
			packed[v][2] = (int16_t)SDL_lroundf(triangle[3 * v + 2] / 10.0f * 32767.0f);
		}
		gpu_upload_buffer(packed_vertex, 0, packed, sizeof(packed));
		packed_bottom = gpu_ray_bottom_create_packed(packed_vertex, 0, sizeof(packed[0]), 3, triangle_index, &whole, 1);
		if (packed_bottom == NULL)
		{
			printf("could not make the structure of packed positions: %s\n", SDL_GetError());
			return 1;
		}
		placed.bottom = packed_bottom;
		failed |= !gpu_ray_top_set(top, &placed, 1);
		draw(target, pipeline, vertex, index);
		read_texels(target, left, right);
		printf("packed positions, left:  %3d %3d %3d (expected 100 200   0)\n", left[0], left[1], left[2]);
		printf("packed positions, right: %3d %3d %3d (expected   0   0  50)\n", right[0], right[1], right[2]);
		failed |= left[0] != 100 || left[1] != 200 || left[2] != 0;
		failed |= right[0] != 0 || right[1] != 0 || right[2] != 50;
		gpu_ray_structure_release(packed_bottom);
		gpu_release_buffer(packed_vertex);
	}
	else
	{
		printf("packed positions: the card does not build from them, not tested\n");
	}
	// No instance at all: every ray a miss
	failed |= !gpu_ray_top_set(top, NULL, 0);
	draw(target, pipeline, vertex, index);
	read_texels(target, left, right);
	printf("no instance, left: %3d %3d %3d, right: %3d %3d %3d (expected 0 0 50 both)\n", left[0], left[1], left[2], right[0], right[1], right[2]);
	failed |= left[2] != 50 || left[1] != 0 || right[2] != 50 || right[1] != 0;
	gpu_ray_structure_release(top);
	gpu_ray_structure_release(bottom);
	gpu_ray_structure_release(turned);
	gpu_release_buffer(triangle_vertex);
	gpu_release_buffer(triangle_index);
	gpu_release_buffer(vertex);
	gpu_release_buffer(index);
	gpu_release_texture(target);
	gpu_release_pipeline(pipeline);
	gpu_destroy();
	SDL_Quit();
	printf(failed ? "FAILED\n" : "passed\n");
	return failed ? 1 : 0;
}
