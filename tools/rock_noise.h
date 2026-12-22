// The rockator's random numbers and noises (rock_grow.c, rock_fin.c)

#ifndef ROCK_NOISE_H
#define ROCK_NOISE_H

#include <math.h>
#include <stdint.h>

static inline uint32_t hash(uint32_t a, uint32_t b, uint32_t c, uint32_t d)
{
	uint32_t h = a * 0x9E3779B1u ^ b * 0x85EBCA77u ^ c * 0xC2B2AE3Du ^ d * 0x27D4EB2Fu;

	h ^= h >> 15;
	h *= 0x2C1B3C6Du;
	h ^= h >> 12;
	h *= 0x297A2D39u;
	return h ^ (h >> 15);
}

static inline float random_of(uint32_t seed, uint32_t which)
{
	return (float)(hash(seed, which, 77u, 5u) & 0xFFFFFFu) / 16777215.0f;
}

static inline float random_signed(uint32_t seed, uint32_t which)
{
	return random_of(seed, which) * 2.0f - 1.0f;
}

static inline float corner_value(int x, int y, int z, uint32_t seed)
{
	return (float)(hash((uint32_t)x, (uint32_t)y, (uint32_t)z, seed) & 0xFFFFu) / 32767.5f - 1.0f;
}

static inline float noise(float x, float y, float z, uint32_t seed)
{
	float fx = floorf(x), fy = floorf(y), fz = floorf(z);
	int ix = (int)fx, iy = (int)fy, iz = (int)fz;
	float total = 0.0f;

	x -= fx;
	y -= fy;
	z -= fz;
	x = x * x * x * (x * (x * 6.0f - 15.0f) + 10.0f);
	y = y * y * y * (y * (y * 6.0f - 15.0f) + 10.0f);
	z = z * z * z * (z * (z * 6.0f - 15.0f) + 10.0f);
	for (int k = 0; k < 8; k++)
	{
		float weight = ((k & 1) ? x : 1.0f - x) * ((k & 2) ? y : 1.0f - y) * ((k & 4) ? z : 1.0f - z);

		total += weight * corner_value(ix + (k & 1), iy + ((k >> 1) & 1), iz + (k >> 2), seed);
	}
	return total;
}

static inline float smooth_step(float from, float to, float value)
{
	float t = fminf(fmaxf((value - from) / (to - from), 0.0f), 1.0f);

	return t * t * (3.0f - 2.0f * t);
}

// Noise in flat facets with sharp creases between them: straight across
// each tetrahedron of a lattice, the lattice turned its own way each seed
static inline float facet_noise(float x, float y, float z, uint32_t seed)
{
	static const float turns[4][4] = { { 0.825f, 0.565f, 0.921f, 0.389f }, { 0.540f, 0.841f, 0.697f, 0.717f }, { 0.267f, 0.964f, 0.802f, 0.597f }, { 0.955f, -0.296f, 0.622f, 0.783f } };
	const float *turn = turns[seed & 3u];
	float x1 = turn[0] * x - turn[1] * z, z1 = turn[1] * x + turn[0] * z;
	float y1 = turn[2] * y - turn[3] * z1;
	float f[3];
	int cell[3];
	float total, before = 1.0f;

	z1 = turn[3] * y + turn[2] * z1;
	f[0] = x1 * 0.866f - y1 * 0.5f;
	f[1] = x1 * 0.5f + y1 * 0.866f;
	f[2] = z1;
	for (int k = 0; k < 3; k++)
	{
		float whole = floorf(f[k]);

		cell[k] = (int)whole;
		f[k] -= whole;
	}
	total = 0.0f;
	for (int k = 0; k < 4; k++)
	{
		float value = corner_value(cell[0], cell[1], cell[2], seed);
		int most = f[0] >= f[1] ? (f[0] >= f[2] ? 0 : 2) : (f[1] >= f[2] ? 1 : 2);
		float next = k < 3 ? f[most] : 0.0f;

		total += value * (before - next);
		before = next;
		cell[most]++;
		f[most] = -1.0f;
	}
	return total;
}

// The larger of the two, their edge cut off flat
static inline float chamfer_maximum(float a, float b, float width)
{
	return fmaxf(fmaxf(a, b), (a + b + width) * 0.7071f);
}

#endif
