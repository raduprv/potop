// wb_diagnostics.h - what the program and the machine are doing (F3): how
// long the frames take and on what (the steps, the looks, the drawing),
// the processor and the graphics card (side_projects/common's
// system_monitor.h), what is awake in the physics, and each building's
// state: whether its model is busy and why, its groups (loose, awake),
// its plaster and tiles, the debris

#ifndef WB_DIAGNOSTICS_H
#define WB_DIAGNOSTICS_H

#include <stdbool.h>
#include <stdint.h>

#include "wb_debris.h"
#include "wb_nuklear.h"
#include "wb_particles.h"
#include "wb_world.h"

typedef enum
{
	WB_TIMING_FRAME,                   // the whole frame, from one to the next
	WB_TIMING_STEPS,                   // the world's steps (Box3D and the wreck models)
	WB_TIMING_LOOKS,                   // debris, plaster, tiles, particles, effects
	WB_TIMING_DRAW,                    // the frame's drawing given to the GPU
	WB_TIMING_COUNT
} wb_timing_t;

typedef struct
{
	bool open;
	double averages[WB_TIMING_COUNT];  // milliseconds, smoothed
	double worst[WB_TIMING_COUNT];     // the worst this second
	double worst_shown[WB_TIMING_COUNT]; // the last second's worst
	uint64_t second_started;           // nanoseconds (SDL_GetTicksNS)
	int frames;
	float fps;
	int steps_this_frame;
} wb_diagnostics_t;

// A part of the frame took so many milliseconds
void wb_diagnostics_time(wb_diagnostics_t *diagnostics, wb_timing_t timing, double milliseconds);
// A frame over (the fps counted)
void wb_diagnostics_frame(wb_diagnostics_t *diagnostics);
void wb_diagnostics_window(wb_diagnostics_t *diagnostics, struct nk_context *context, const wb_world_t *world, const wb_debris_t *debris,
	const wb_particles_t *particles, float picture_width, float picture_height);

#endif
