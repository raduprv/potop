// The actors' fur: see actor_fur.h

#include "actor_fur.h"

#include <math.h>
#include <string.h>

#define HAIRS 15000
#define TUFTS 260
#define FUR_FULL_METERS 3.0f               // all its shells as near as this
#define FUR_FAR_METERS 26.0f               // none past this

static uint32_t next_random(uint32_t *state)
{
	uint32_t x = *state;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	*state = x;
	return x;
}

static float random_share(uint32_t *state)
{
	return (float)(next_random(state) & 0xFFFFFFu) / 16777216.0f;
}

void actor_fur_strands(uint8_t *pixels)
{
	const int size = ACTOR_FUR_TEXELS;
	float tufts[TUFTS][3];
	uint32_t state = 0x51F0A7u;

	memset(pixels, 0, (size_t)size * (size_t)size * 4);
	for (int k = 0; k < size * size; k++)
	{
		// (between the hairs: the shade of the middling one)
		pixels[k * 4 + 1] = 128;
		pixels[k * 4 + 2] = 128;
		pixels[k * 4 + 3] = 255;
	}
	for (int t = 0; t < TUFTS; t++)
	{
		tufts[t][0] = random_share(&state) * (float)size;
		tufts[t][1] = random_share(&state) * (float)size;
		tufts[t][2] = random_share(&state);
	}
	for (int h = 0; h < HAIRS; h++)
	{
		float x = random_share(&state) * (float)size;
		float y = random_share(&state) * (float)size;
		float radius = 1.7f + 1.5f * random_share(&state);
		float own = random_share(&state);
		uint8_t shade = (uint8_t)(random_share(&state) * 255.0f);
		float nearest = 1e9f;
		float tuft_shade = 0.5f;
		float reach;

		// Its tuft: the hairs in its middle stand the highest
		for (int t = 0; t < TUFTS; t++)
		{
			float dx = fabsf(x - tufts[t][0]);
			float dy = fabsf(y - tufts[t][1]);
			float distance;

			dx = fminf(dx, (float)size - dx);
			dy = fminf(dy, (float)size - dy);
			distance = dx * dx + dy * dy;
			if (distance < nearest)
			{
				nearest = distance;
				tuft_shade = tufts[t][2];
			}
		}
		reach = 1.0f - 0.45f * fminf(sqrtf(nearest) / 26.0f, 1.0f);
		reach *= 0.62f + 0.38f * own;
		for (int j = (int)floorf(y - radius); j <= (int)ceilf(y + radius); j++)
		{
			for (int i = (int)floorf(x - radius); i <= (int)ceilf(x + radius); i++)
			{
				float dx = (float)i + 0.5f - x;
				float dy = (float)j + 0.5f - y;
				float out = sqrtf(dx * dx + dy * dy) / radius;
				uint8_t *pixel = &pixels[(((j % size + size) % size) * size + (i % size + size) % size) * 4];
				uint8_t height;

				if (out >= 1.0f)
				{
					continue;
				}
				height = (uint8_t)(255.0f * reach * (1.0f - out * sqrtf(out)));
				if (height > pixel[0])
				{
					pixel[0] = height;
					pixel[1] = shade;
					pixel[2] = (uint8_t)(tuft_shade * 255.0f);
				}
			}
		}
	}
}

int actor_fur_shells(float distance_meters, int most, float *height_out)
{
	float near = 1.0f - (distance_meters - FUR_FULL_METERS) / (FUR_FAR_METERS - FUR_FULL_METERS);
	int shells;

	near = fminf(fmaxf(near, 0.0f), 1.0f);
	*height_out = fminf(near * 4.0f, 1.0f);
	if (most <= 0 || near <= 0.0f)
	{
		*height_out = 0.0f;
		return 0;
	}
	most = most > ACTOR_FUR_SHELLS_MOST ? ACTOR_FUR_SHELLS_MOST : most;
	// (as it gets smaller on the screen, so do the gaps between them)
	shells = (int)ceilf((float)most * near * near);
	return shells < 3 ? 3 : shells;
}
