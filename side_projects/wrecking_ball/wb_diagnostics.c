// wb_diagnostics.c - what the program and the machine are doing (see
// wb_diagnostics.h)

#include "wb_diagnostics.h"

#include <SDL3/SDL.h>

#include "system_monitor.h"

static const char *const TIMING_NAMES[WB_TIMING_COUNT] = { "Frame", "Steps", "Looks", "Drawing" };

void wb_diagnostics_time(wb_diagnostics_t *diagnostics, wb_timing_t timing, double milliseconds)
{
	diagnostics->averages[timing] += (milliseconds - diagnostics->averages[timing]) * 0.05;
	if (milliseconds > diagnostics->worst[timing])
	{
		diagnostics->worst[timing] = milliseconds;
	}
}

void wb_diagnostics_frame(wb_diagnostics_t *diagnostics)
{
	uint64_t now = SDL_GetTicksNS();

	diagnostics->frames++;
	if (diagnostics->second_started == 0)
	{
		diagnostics->second_started = now;
	}
	if (now - diagnostics->second_started >= 1000000000ull)
	{
		diagnostics->fps = (float)((double)diagnostics->frames * 1e9 / (double)(now - diagnostics->second_started));
		SDL_memcpy(diagnostics->worst_shown, diagnostics->worst, sizeof(diagnostics->worst));
		SDL_zeroa(diagnostics->worst);
		diagnostics->frames = 0;
		diagnostics->second_started = now;
	}
}

static void line(struct nk_context *context, const char *format, ...)
{
	char text[256];
	va_list arguments;

	va_start(arguments, format);
	SDL_vsnprintf(text, sizeof(text), format, arguments);
	va_end(arguments);
	nk_label(context, text, NK_TEXT_LEFT);
}

// A building's groups: how many, loose, awake (and the pieces in those)
static void count_groups(const wreck_model_t *model, int *groups, int *loose, int *awake, int *awake_pieces)
{
	*groups = 0;
	*loose = 0;
	*awake = 0;
	*awake_pieces = 0;
	for (int g = 0; g < WRECK_PIECES_MAX; g++)
	{
		const wreck_group_t *group = &model->groups[g];

		if (!group->used)
		{
			continue;
		}
		(*groups)++;
		if (!group->anchored)
		{
			(*loose)++;
			if (b3Body_IsValid(group->body) && b3Body_IsAwake(group->body))
			{
				(*awake)++;
				*awake_pieces += group->piece_count;
			}
		}
	}
}

void wb_diagnostics_window(wb_diagnostics_t *diagnostics, struct nk_context *context, const wb_world_t *world, const wb_debris_t *debris,
	const wb_particles_t *particles, float picture_width, float picture_height)
{
	float font_height = context->style.font->height;
	float row = font_height + 4.0f;
	float scale = font_height / 15.0f;
	system_sample_t sample;
	bool sampled;

	(void)picture_width;
	if (!diagnostics->open)
	{
		return;
	}
	// (asking keeps the machine's sampling going: only while it is open)
	sampled = system_monitor_get(&sample);
	if (nk_begin(context, "Diagnostics (F3)", nk_rect(320.0f * scale, 85.0f * scale, 470.0f * scale, SDL_min(picture_height - 100.0f * scale, 640.0f * scale)),
		NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_TITLE | NK_WINDOW_MINIMIZABLE))
	{
		b3Profile profile = b3World_GetProfile(world->world);
		b3Counters counters = b3World_GetCounters(world->world);

		nk_layout_row_dynamic(context, row, 1);
		line(context, "%.0f fps", (double)diagnostics->fps);
		for (int t = 0; t < WB_TIMING_COUNT; t++)
		{
			line(context, "%-8s %6.2f ms  (worst %.2f)", TIMING_NAMES[t], diagnostics->averages[t], diagnostics->worst_shown[t]);
		}
		line(context, "Box3D step %.2f ms (solve %.2f, collide %.2f)", (double)profile.step, (double)profile.solve, (double)profile.collide);
		line(context, "Bodies %d, awake %d; contacts %d", counters.bodyCount, b3World_GetAwakeBodyCount(world->world), counters.contactCount);
		// The machine
		if (sampled)
		{
			if (sample.process_cpu_known)
			{
				line(context, "CPU: this %.0f%% of a core, all %.0f%% (%d threads)", (double)sample.process_cpu_percent,
					(double)sample.system_cpu_percent, sample.cpu_threads);
			}
			if (sample.cpu_frequency_known)
			{
				line(context, "CPU clock: main thread's core %.0f MHz (most %.0f), fastest %.0f", (double)sample.cpu_main_megahertz,
					(double)sample.cpu_main_most_megahertz, (double)sample.cpu_fastest_megahertz);
			}
			if (sample.cpu_temperature_known)
			{
				line(context, "CPU: %.0f C", (double)sample.cpu_celsius);
			}
			if (sample.gpu_load_known)
			{
				line(context, "GPU (%s): %.0f%%", sample.gpu_source != NULL ? sample.gpu_source : "?", (double)sample.gpu_load_percent);
			}
			if (sample.gpu_memory_known)
			{
				line(context, "GPU memory: %.0f of %.0f MB", (double)sample.gpu_memory_used_megabytes, (double)sample.gpu_memory_total_megabytes);
			}
			if (sample.gpu_power_known || sample.gpu_temperature_known)
			{
				line(context, "GPU: %.0f W, %.0f C", (double)(sample.gpu_power_known ? sample.gpu_watts : 0.0f),
					(double)(sample.gpu_temperature_known ? sample.gpu_celsius : 0.0f));
			}
		}
		else
		{
			line(context, "The machine: not read yet");
		}
		// The buildings
		for (int b = 0; b < WB_BUILDINGS_MAX; b++)
		{
			const wb_building_t *building = &world->buildings[b];
			const wreck_model_t *model;
			const char *name;
			int groups;
			int loose;
			int awake;
			int awake_pieces;

			if (!building->used)
			{
				continue;
			}
			model = building->model;
			name = SDL_strrchr(building->path, '/');
			name = name != NULL ? name + 1 : building->path;
			count_groups(model, &groups, &loose, &awake, &awake_pieces);
			line(context, "%s: %d pieces, busy %s", name, model->piece_count, wreck_model_is_busy(model) ? "YES" : "no");
			if (wreck_model_is_busy(model))
			{
				line(context, "  shock %d bend %d fire %d support %d groups %d overloaded %d cuts %d", model->any_shock, model->any_bend,
					model->any_fire, model->support_dirty, model->any_group_dirty, model->overloaded_count, model->pending_cut_count);
			}
			line(context, "  groups %d, loose %d, awake %d (%d pieces)", groups, loose, awake, awake_pieces);
			if (building->plaster != NULL || building->tiles != NULL)
			{
				line(context, "  plaster %d; tiles on the roof %d, loose %d (%d awake)", plaster_left(building->plaster),
					roof_tiles_on_roof(building->tiles), roof_tiles_loose(building->tiles), roof_tiles_awake(building->tiles));
			}
		}
		line(context, "Debris %d of %d; particles %d", debris->count, FRAGMENTS_MAX, particles->count);
	}
	nk_end(context);
}
