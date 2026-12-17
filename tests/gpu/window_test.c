// The GPU layer's frames (engine/gpu.h), without the engine: a window, a
// few frames cleared to a color each, shown; the last one's picture
// downloaded as a screenshot is; then two frames drawn straight into the
// window's picture, and the window made larger between frames. Run by
// run.sh (under xvfb-run where there is no display).
#include "gpu.h"
#include <stdio.h>

static bool frame(float red, float green, float blue, uint8_t **pixels_out, uint32_t *width_out, uint32_t *height_out)
{
	gpu_color_target_t color;
	bool drawn = false;

	gpu.capture_next = pixels_out != NULL;
	if (gpu_begin_frame())
	{
		SDL_zero(color);
		color.texture = gpu_final_target();
		color.load = SDL_GPU_LOADOP_CLEAR;
		color.store = SDL_GPU_STOREOP_STORE;
		color.clear[0] = red;
		color.clear[1] = green;
		color.clear[2] = blue;
		color.clear[3] = 1.0f;
		if (color.texture != NULL)
		{
			gpu_pass_end(gpu_pass_begin(&color, 1, NULL));
			drawn = true;
		}
	}
	gpu_end_frame(pixels_out, width_out, height_out);
	return drawn;
}

int main(void)
{
	SDL_Window *window;
	uint8_t *pixels = NULL;
	uint32_t width = 0;
	uint32_t height = 0;
	int drawn = 0;
	int failed = 0;

	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		printf("no video: %s\n", SDL_GetError());
		return 2;
	}
	window = SDL_CreateWindow("window test", 96, 64, SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE);
	if (window == NULL || !gpu_create(window, false, 1.0f))
	{
		printf("no window or no device: %s\n", SDL_GetError());
		return 2;
	}
	for (int i = 0; i < 5; i++)
	{
		SDL_PumpEvents();
		drawn += frame(0.1f * (float)i, 0.2f, 0.3f, NULL, NULL, NULL) ? 1 : 0;
	}
	drawn += frame(0.2f, 0.4f, 0.8f, &pixels, &width, &height) ? 1 : 0;
	printf("frames drawn: %d of 6; the last one's picture %u x %u\n", drawn, width, height);
	if (pixels != NULL && width > 10 && height > 10)
	{
		const uint8_t *texel = pixels + 4 * ((size_t)(height / 2) * width + width / 2);

		printf("its middle: %3d %3d %3d %3d (expected 51 102 204 255)\n", texel[0], texel[1], texel[2], texel[3]);
		failed |= texel[0] != 51 || texel[1] != 102 || texel[2] != 204 || texel[3] != 255;
	}
	else
	{
		printf("no picture came back\n");
		failed = 1;
	}
	SDL_free(pixels);
	failed |= drawn != 6;
	// Straight into the window's picture (where its format allows)
	gpu_set_direct_present(true);
	drawn = 0;
	for (int i = 0; i < 3; i++)
	{
		SDL_PumpEvents();
		drawn += frame(0.5f, 0.5f, 0.1f * (float)i, NULL, NULL, NULL) ? 1 : 0;
	}
	printf("drawn straight: %d of 3 (the window's picture %s be drawn into straight)\n", drawn, gpu.direct_possible ? "can" : "cannot");
	failed |= drawn != 3;
	gpu_set_direct_present(false);
	// Another size
	SDL_SetWindowSize(window, 160, 100);
	SDL_SyncWindow(window);
	drawn = 0;
	pixels = NULL;
	for (int i = 0; i < 4; i++)
	{
		SDL_PumpEvents();
		drawn += frame(0.0f, 1.0f, 0.0f, i == 3 ? &pixels : NULL, &width, &height) ? 1 : 0;
	}
	printf("after the resize: %d frames of 4, the picture %u x %u\n", drawn, width, height);
	failed |= drawn != 4 || pixels == NULL;
	SDL_free(pixels);
	gpu_destroy();
	SDL_DestroyWindow(window);
	SDL_Quit();
	printf(failed ? "FAILED\n" : "passed\n");
	return failed;
}
