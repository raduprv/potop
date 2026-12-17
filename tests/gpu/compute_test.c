// The GPU layer's compute passes and copies (engine/gpu.h), without the
// engine: a compute pass reads a buffer, a texture and its block and
// writes a buffer; that buffer is copied into another from an offset, a
// texture's texel into another texture; both read back. Run by run.sh.
#include "gpu.h"
#include <stdio.h>

#define WORDS 100

int main(void)
{
	gpu_compute_layout_t layout = { 1, 1, 1, 1, 64, 0, 0 };
	gpu_compute_pipeline_t *pipeline;
	gpu_compute_pass_t *pass;
	gpu_buffer_t *input;
	gpu_buffer_t *output;
	gpu_buffer_t *copied;
	gpu_texture_t *added;
	gpu_texture_t *added_copy;
	gpu_sampled_texture_t sampled;
	gpu_readback_t *readback;
	gpu_fence_t *fence = NULL;
	uint32_t words[WORDS];
	const uint32_t *mapped;
	const uint8_t texel[4] = { 7, 0, 0, 255 };
	const int32_t numbers[4] = { WORDS, 3, 0, 0 };
	int failed = 0;

	if (!SDL_Init(SDL_INIT_VIDEO) || !gpu_create(NULL, false, 1.0f))
	{
		printf("no device: %s\n", SDL_GetError());
		return 2;
	}
	pipeline = gpu_load_compute("compute_test.comp", &layout);
	input = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, sizeof(words));
	output = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, sizeof(words));
	copied = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ, sizeof(words));
	added = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
	added_copy = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
	if (pipeline == NULL || input == NULL || output == NULL || copied == NULL || added == NULL || added_copy == NULL)
	{
		printf("could not make the pipeline, a buffer or a texture\n");
		return 2;
	}
	for (uint32_t i = 0; i < WORDS; i++)
	{
		words[i] = i;
	}
	gpu_upload_buffer(input, 0, words, sizeof(words));
	SDL_zeroa(words);
	gpu_upload_buffer(copied, 0, words, sizeof(words));
	gpu_upload_texture(added, 0, 0, 0, 0, 1, 1, texel, 4);
	gpu_flush_uploads();
	sampled.texture = added;
	sampled.sampler = gpu.nearest_clamp;
	pass = gpu_compute_begin(NULL, 0, &output, 1);
	if (pass == NULL)
	{
		printf("no compute pass\n");
		return 2;
	}
	gpu_compute_pipeline(pass, pipeline);
	gpu_compute_textures(pass, 0, &sampled, 1);
	gpu_compute_read_buffers(pass, 0, &input, 1);
	gpu_compute_push_block(0, numbers, sizeof(numbers));
	gpu_compute_dispatch(pass, (WORDS + 63) / 64, 1, 1);
	gpu_compute_end(pass);
	// The second half of what it wrote to the start of another buffer; the
	// texture's texel into the other texture
	failed |= !gpu_copy_buffer(output, sizeof(uint32_t) * 50, copied, 0, sizeof(uint32_t) * 50);
	failed |= !gpu_copy_texture(added, 0, 0, added_copy, 0, 0, 1, 1);
	// Both read back into one block: the words, then the texel; a fence
	// asked whether it is done only after the wait
	readback = gpu_readback_create(sizeof(words) + 4);
	failed |= !gpu_readback_buffer(readback, 0, copied, 0, sizeof(words));
	failed |= !gpu_readback_texture(readback, sizeof(words), added_copy, 0, 0, 0, 0, 1, 1);
	gpu_submit_work(&fence);
	gpu_fence_wait(fence);
	failed |= !gpu_fence_done(fence);
	gpu_fence_release(fence);
	mapped = gpu_readback_map(readback);
	for (uint32_t i = 0; i < WORDS; i++)
	{
		// (word 50 + i of the output, then what the buffer was: zero)
		uint32_t expected = i < 50 ? (50 + i) * 3 + 7 : 0;

		if (mapped[i] != expected)
		{
			printf("word %u: %u (expected %u)\n", i, mapped[i], expected);
			failed = 1;
			break;
		}
	}
	printf("copied words 0, 49, 50: %u %u %u (expected 157 304 0)\n", mapped[0], mapped[49], mapped[50]);
	printf("copied texel's red: %u (expected 7)\n", ((const uint8_t *)mapped)[sizeof(words)]);
	failed |= ((const uint8_t *)mapped)[sizeof(words)] != 7;
	gpu_readback_unmap(readback);
	gpu_readback_release(readback);
	gpu_release_compute_pipeline(pipeline);
	gpu_release_buffer(input);
	gpu_release_buffer(output);
	gpu_release_buffer(copied);
	gpu_release_texture(added);
	gpu_release_texture(added_copy);
	gpu_destroy();
	SDL_Quit();
	printf(failed ? "FAILED\n" : "passed\n");
	return failed;
}
