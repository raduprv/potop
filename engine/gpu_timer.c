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

	timer->available = gpu_timestamps_begin_frame(nanoseconds);
	timer->frame_count++;
	timer->recent_frame_count++;
	if (!timer->available)
	{
		return;
	}
	// (the frame of some frames ago, whose commands have run by now)
	// (the grass is drawn between the objects and the actors, inside the
	// objects' marks: its time taken out of theirs, each told alone)
	uint64_t grass_begun = nanoseconds[begin_slot(GPU_PASS_GRASS_DRAW)];
	uint64_t grass_ended = nanoseconds[end_slot(GPU_PASS_GRASS_DRAW)];
	double grass_milliseconds = grass_begun != 0 && grass_ended > grass_begun ? (double)(grass_ended - grass_begun) * 1e-6 : 0.0;

	for (int pass = 0; pass < GPU_PASS_COUNT; pass++)
	{
		uint64_t begun = nanoseconds[begin_slot((gpu_pass_t)pass)];
		uint64_t ended = nanoseconds[end_slot((gpu_pass_t)pass)];

		if (begun != 0 && ended > begun)
		{
			double milliseconds = (double)(ended - begun) * 1e-6;

			if (pass == GPU_PASS_OBJECTS)
			{
				milliseconds = SDL_max(milliseconds - grass_milliseconds, 0.0);
			}
			timer->milliseconds_sum[pass] += milliseconds;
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
	static const char *names[GPU_PASS_COUNT] = { "shadow", "near shadow", "terrain", "objects", "sky", "water", "upscale", "cull: tests",
		"cull: order", "cull: mirror", "depth pyramid", "ambient occl.", "grass: place", "grass: draw" };

	return (pass >= 0 && pass < GPU_PASS_COUNT) ? names[pass] : "?";
}
