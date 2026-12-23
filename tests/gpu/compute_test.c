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
	// Work aside (gpu_aside_begin): the same pass with another factor and
	// another texture, recorded into commands of its own and sent apart
	// (to the queue of its own where the card has one), a frame's work
	// recorded and sent meanwhile; read back once its fence is done
	{
		gpu_buffer_t *aside_output = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_READ | SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
			sizeof(words));
		gpu_texture_t *aside_added;
		const uint8_t aside_texel[4] = { 9, 0, 0, 255 };
		const int32_t aside_numbers[4] = { WORDS, 5, 0, 0 };
		gpu_fence_t *aside_fence;
		gpu_fence_t *work_fence = NULL;

		gpu_aside_textures(true);
		aside_added = gpu_create_texture(SDL_GPU_TEXTURETYPE_2D, SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 1, 1, 1, 1, SDL_GPU_TEXTUREUSAGE_SAMPLER);
		gpu_aside_textures(false);
		if (aside_output == NULL || aside_added == NULL)
		{
			printf("could not make the work aside's buffer or texture\n");
			return 2;
		}
		// (what it reads: submitted before it)
		gpu_upload_texture(aside_added, 0, 0, 0, 0, 1, 1, aside_texel, 4);
		gpu_submit_work(NULL);
		printf("the work aside: %s\n", gpu_aside_separate() ? "on a queue of its own" : "on the frames' queue (the card has no other that computes)");
		failed |= !gpu_aside_begin();
		// (begun twice: refused)
		failed |= gpu_aside_begin();
		sampled.texture = aside_added;
		pass = gpu_compute_begin(NULL, 0, &aside_output, 1);
		if (pass == NULL)
		{
			printf("no compute pass aside\n");
			return 2;
		}
		gpu_compute_pipeline(pass, pipeline);
		gpu_compute_textures(pass, 0, &sampled, 1);
		gpu_compute_read_buffers(pass, 0, &input, 1);
		gpu_compute_push_block(0, aside_numbers, sizeof(aside_numbers));
		gpu_compute_dispatch(pass, (WORDS + 63) / 64, 1, 1);
		gpu_compute_end(pass);
		aside_fence = gpu_aside_submit();
		failed |= aside_fence == NULL;
		// (the frames' own work goes on meanwhile: the first pass again)
		sampled.texture = added;
		pass = gpu_compute_begin(NULL, 0, &output, 1);
		gpu_compute_pipeline(pass, pipeline);
		gpu_compute_textures(pass, 0, &sampled, 1);
		gpu_compute_read_buffers(pass, 0, &input, 1);
		gpu_compute_push_block(0, numbers, sizeof(numbers));
		gpu_compute_dispatch(pass, (WORDS + 63) / 64, 1, 1);
		gpu_compute_end(pass);
		gpu_submit_work(&work_fence);
		gpu_fence_wait(aside_fence);
		failed |= !gpu_fence_done(aside_fence);
		gpu_fence_release(aside_fence);
		gpu_fence_wait(work_fence);
		gpu_fence_release(work_fence);
		readback = gpu_readback_create(sizeof(words) * 2);
		failed |= !gpu_readback_buffer(readback, 0, aside_output, 0, sizeof(words));
		failed |= !gpu_readback_buffer(readback, sizeof(words), output, 0, sizeof(words));
		gpu_submit_work(&fence);
		gpu_fence_wait(fence);
		gpu_fence_release(fence);
		mapped = gpu_readback_map(readback);
		for (uint32_t i = 0; i < WORDS; i++)
		{
			if (mapped[i] != i * 5 + 9 || mapped[WORDS + i] != i * 3 + 7)
			{
				printf("aside, word %u: %u (expected %u); the frames' beside it: %u (expected %u)\n", i, mapped[i], i * 5 + 9, mapped[WORDS + i],
					i * 3 + 7);
				failed = 1;
				break;
			}
		}
		printf("aside words 0, 99: %u %u (expected 9 504); the frames' beside them: %u %u (expected 7 304)\n", mapped[0], mapped[WORDS - 1],
			mapped[WORDS], mapped[2 * WORDS - 1]);
		gpu_readback_unmap(readback);
		gpu_readback_release(readback);
		gpu_release_buffer(aside_output);
		gpu_release_texture(aside_added);
	}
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
