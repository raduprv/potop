// GPU pass timing. See gpu_timer.h.

#include "gpu_timer.h"

#include <SDL3/SDL.h>

void gpu_timer_create(gpu_timer_t *timer)
{
	SDL_zerop(timer);
	timer->available = false;
}

void gpu_timer_destroy(gpu_timer_t *timer)
{
	SDL_zerop(timer);
}

// A pass's two marks among the frame's timestamps (gpu.h)
static uint32_t begin_slot(gpu_pass_t pass)
{
	return 2u * (uint32_t)pass;
}

static uint32_t end_slot(gpu_pass_t pass)
{
	return 2u * (uint32_t)pass + 1u;
}

void gpu_timer_begin_frame(gpu_timer_t *timer)
{
	uint64_t nanoseconds[GPU_TIMESTAMP_SLOTS];
	bool counted[GPU_STATISTICS_SLOTS];
	uint64_t counts[GPU_STATISTICS_SLOTS][GPU_STATISTIC_COUNT];

	// (the counts first: their set is begun outside any pass, as the clock's)
	timer->statistics_available = gpu_statistics_begin_frame(counted, counts);
	for (int slot = 0; slot < GPU_STATISTICS_SLOTS && timer->statistics_available; slot++)
	{
		if (counted[slot])
		{
			for (int statistic = 0; statistic < GPU_STATISTIC_COUNT; statistic++)
			{
				timer->statistics_sum[slot][statistic] += counts[slot][statistic];
			}
			timer->statistics_frames[slot]++;
		}
	}
	timer->available = gpu_timestamps_begin_frame(nanoseconds);
	timer->frame_count++;
	timer->recent_frame_count++;
	if (!timer->available)
	{
		return;
	}
	// (the frame of some frames ago, whose commands have run by now)
	// Each part's own time first: some are marked inside another's marks
	// (the grass drawn between the objects and the actors; the ambient
	// occlusion and the depth pyramid in the water's part of the frame),
	// and their time is taken out of that one's, each told alone
	double part_milliseconds[GPU_PASS_COUNT];

	for (int pass = 0; pass < GPU_PASS_COUNT; pass++)
	{
		uint64_t begun = nanoseconds[begin_slot((gpu_pass_t)pass)];
		uint64_t ended = nanoseconds[end_slot((gpu_pass_t)pass)];

		part_milliseconds[pass] = begun != 0 && ended > begun ? (double)(ended - begun) * 1e-6 : 0.0;
	}
	part_milliseconds[GPU_PASS_OBJECTS] = SDL_max(part_milliseconds[GPU_PASS_OBJECTS] - part_milliseconds[GPU_PASS_GRASS_DRAW]
		- part_milliseconds[GPU_PASS_ACTORS] - part_milliseconds[GPU_PASS_PLANT_BARK] - part_milliseconds[GPU_PASS_PLANT_LEAVES]
		- part_milliseconds[GPU_PASS_PLANT_LEAVES_DEPTH]
		- part_milliseconds[GPU_PASS_IMPOSTORS] - part_milliseconds[GPU_PASS_ROCKS] - part_milliseconds[GPU_PASS_BUILDINGS]
		- part_milliseconds[GPU_PASS_OTHERS] - part_milliseconds[GPU_PASS_OTHERS_CUT_OUT] - part_milliseconds[GPU_PASS_PROPS]
		- part_milliseconds[GPU_PASS_MOSS_SHELLS] - part_milliseconds[GPU_PASS_WRECK] - part_milliseconds[GPU_PASS_SCATTER_DRAW]
		- part_milliseconds[GPU_PASS_STONES_DRAW], 0.0);
	part_milliseconds[GPU_PASS_WATER] = SDL_max(part_milliseconds[GPU_PASS_WATER] - part_milliseconds[GPU_PASS_AMBIENT]
		- part_milliseconds[GPU_PASS_AMBIENT_HISTORY] - part_milliseconds[GPU_PASS_AMBIENT_APPLY] - part_milliseconds[GPU_PASS_HIZ]
		- part_milliseconds[GPU_PASS_RESOLVE] - part_milliseconds[GPU_PASS_PUDDLES], 0.0);
	part_milliseconds[GPU_PASS_UPSCALE] = SDL_max(part_milliseconds[GPU_PASS_UPSCALE] - part_milliseconds[GPU_PASS_TAA], 0.0);
	for (int pass = 0; pass < GPU_PASS_COUNT; pass++)
	{
		if (part_milliseconds[pass] > 0.0)
		{
			double milliseconds = part_milliseconds[pass];

			timer->milliseconds_sum[pass] += milliseconds;
			timer->frames_run[pass]++;
			timer->recent_milliseconds_sum[pass] += milliseconds;
		}
	}
}

void gpu_timer_mark_begin(gpu_pass_t pass)
{
	if (pass >= 0 && pass < GPU_PASS_COUNT)
	{
		gpu_timestamp(begin_slot(pass));
	}
}

void gpu_timer_mark_end(gpu_pass_t pass)
{
	if (pass >= 0 && pass < GPU_PASS_COUNT)
	{
		gpu_timestamp(end_slot(pass));
	}
}

void gpu_timer_begin(gpu_timer_t *timer, gpu_pass_t pass)
{
	if (timer->available && pass >= 0 && pass < GPU_PASS_COUNT)
	{
		gpu_timestamp(begin_slot(pass));
	}
}

void gpu_timer_end(gpu_timer_t *timer, gpu_pass_t pass)
{
	if (timer->available && pass >= 0 && pass < GPU_PASS_COUNT)
	{
		gpu_timestamp(end_slot(pass));
	}
}

double gpu_timer_average(const gpu_timer_t *timer, gpu_pass_t pass)
{
	return timer->frame_count > 0 ? timer->milliseconds_sum[pass] / (double)timer->frame_count : 0.0;
}

void gpu_timer_reset(gpu_timer_t *timer)
{
	SDL_zero(timer->milliseconds_sum);
	SDL_zero(timer->frames_run);
	SDL_zero(timer->statistics_sum);
	SDL_zero(timer->statistics_frames);
	timer->frame_count = 0;
}

double gpu_timer_recent_average(const gpu_timer_t *timer, gpu_pass_t pass)
{
	return timer->recent_frame_count > 0 ? timer->recent_milliseconds_sum[pass] / (double)timer->recent_frame_count : 0.0;
}

void gpu_timer_reset_recent(gpu_timer_t *timer)
{
	SDL_zero(timer->recent_milliseconds_sum);
	timer->recent_frame_count = 0;
}

const char *gpu_timer_pass_name(gpu_pass_t pass)
{
	static const char *names[GPU_PASS_COUNT] = { "shadow", "near shadow", "terrain", "objects", "sky", "water", "post", "cull: tests",
		"cull: order", "cull: mirror", "depth pyramid", "ao: find", "ao: history", "ao: apply", "near: moving", "taa", "clouds: dome", "clouds: shadow", "clouds: draw", "rays: build", "grass: place", "grass: draw", "scatter: place", "scatter: draw", "stones: place", "stones: draw", "stones: shade", "sky: fill", "water mirror", "actors", "fog", "particles, rain", "game's own", "ground work", "uploads",
		"plants: bark", "plants: leaves", "leaves: depth", "impostors", "scene: resolve", "copy, puddles", "rocks", "buildings", "others", "others: cut out",
		"props", "moss shells", "wreck", "hud", "whole frame" };

	return (pass >= 0 && pass < GPU_PASS_COUNT) ? names[pass] : "?";
}

int gpu_timer_statistics_slot(gpu_pass_t pass)
{
	switch (pass)
	{
	case GPU_PASS_PLANT_BARK:
		return 0;
	case GPU_PASS_PLANT_LEAVES:
		return 1;
	case GPU_PASS_IMPOSTORS:
		return 2;
	case GPU_PASS_PLANT_LEAVES_DEPTH:
		return 3;
	case GPU_PASS_ROCKS:
		return 4;
	case GPU_PASS_BUILDINGS:
		return 5;
	case GPU_PASS_OTHERS:
		return 6;
	case GPU_PASS_OTHERS_CUT_OUT:
		return 7;
	case GPU_PASS_PROPS:
		return 8;
	case GPU_PASS_MOSS_SHELLS:
		return 9;
	case GPU_PASS_WRECK:
		return 10;
	case GPU_PASS_SCATTER_DRAW:
		return 11;
	case GPU_PASS_STONES_DRAW:
		return 12;
	default:
		return -1;
	}
}

void gpu_timer_count_begin(gpu_pass_t pass)
{
	int slot = gpu_timer_statistics_slot(pass);

	if (slot >= 0)
	{
		gpu_statistics_begin((uint32_t)slot);
	}
}

void gpu_timer_count_end(gpu_pass_t pass)
{
	int slot = gpu_timer_statistics_slot(pass);

	if (slot >= 0)
	{
		gpu_statistics_end((uint32_t)slot);
	}
}

double gpu_timer_count_average(const gpu_timer_t *timer, gpu_pass_t pass, gpu_statistic_t statistic)
{
	int slot = gpu_timer_statistics_slot(pass);

	if (slot < 0 || statistic < 0 || statistic >= GPU_STATISTIC_COUNT || timer->statistics_frames[slot] == 0)
	{
		return 0.0;
	}
	return (double)timer->statistics_sum[slot][statistic] / (double)timer->statistics_frames[slot];
}
