// Phase profiler. See profile.h.

#include "profile.h"
#include "console.h"

#include <SDL3/SDL.h>

profile_t profile;

uint64_t profile_begin(void)
{
	return SDL_GetPerformanceCounter();
}

void profile_end(profile_phase_t phase, uint64_t start)
{
	profile.ticks[phase] += SDL_GetPerformanceCounter() - start;
}

const char *profile_phase_name(profile_phase_t phase)
{
	static const char *names[PROFILE_PHASE_COUNT] = { "sources", "fluxes", "depths", "bookkeeping", "evaporation",
		"erode", "collapse", "refresh", "soak" };

	return (phase >= 0 && phase < PROFILE_PHASE_COUNT) ? names[phase] : "?";
}

// ---------------------------------------------------------------------------
// The frame profiler

frame_profile_t frame_profile;

// A frame this much longer than the usual one is a stutter (both must hold)
// (a frame of 7 ms among ones of 4 is felt, and was under both)
#define SPIKE_FACTOR 1.5
#define SPIKE_EXTRA_MILLISECONDS 2.0
// No more lines than this a second, whatever happens
#define SPIKES_LOGGED_PER_SECOND 4

void frame_profile_end(frame_section_t section, uint64_t start)
{
	frame_profile.ticks[section] += SDL_GetPerformanceCounter() - start;
}

void frame_profile_add(frame_section_t section, uint64_t ticks)
{
	frame_profile.ticks[section] += ticks;
}

void frame_profile_add_elsewhere(frame_section_t section, uint64_t ticks)
{
	frame_profile.elsewhere_ticks[section] += ticks;
}

static const char *section_name(frame_section_t section)
{
	static const char *names[FRAME_SECTION_COUNT] = { "update", "poll", "water", "erosion", "wetting", "physics", "particles",
		"water end", "copy wait", "acquire", "objects follow", "navigation", "terrain upload", "shadows", "objects cull", "render", "present",
		"game", "events", "hud", "player", "actors", "paths", "weapons", "ui", "sky occlusion", "frame limit",
		"follow water", "flooded cover", "terrain setup", "terrain materials", "chunk prepare", "chunk send", "soil blur", "water tiles", "chunk bounds",
		"physics sync", "physics terrain", "physics water", "physics flood", "box3d step", "physics hits", "physics follow", "physics wake", "physics remove" };

	return names[section];
}

static const char *counter_name(frame_counter_t counter)
{
	static const char *names[FRAME_COUNTER_COUNT] = { "steps", "substeps", "evaporations", "collapses", "water tiles in",
		"ground tiles in", "wet tiles", "chunk uploads", "physics rebuilds", "path regions built", "path tiles built", "path build microseconds", "shadow redraws", "near shadow redraws", "moving shadow redraws",
		"path searches", "path surfaces", "objects checked", "objects moved",
		"awake bodies", "bodies pushed", "body moves", "objects removed", "gpu water tiles", "terrain chunks drawn", "water chunks drawn",
		"shadow draw calls", "far shadow for the ground", "far shadow for objects", "far shadow for the light", "far shadow for the camera",
		"object sorts", "full body syncs", "bodies made", "cloud passes", "cloud whole domes", "cloud shadow maps", "waterfall searches",
		"grass mask rebuilds", "grass mask strips", "object changes", "upload flushes", "upload kilobytes",
		"near shadow for objects", "near shadow for the seasons", "near shadow for the ground", "near shadow for erosion",
		"near shadow for the camera", "near shadow for the far map", "near shadow for the light", "near shadow for something else",
		"near still layer begun", "near still layer draws", "near still layer plant draws", "near still layer taken",
		"far map begun", "far map first draw", "far map draws",
		"GPU textures made", "GPU buffers made", "GPU transfer buffers made", "GPU things let go" };

	return names[counter];
}

void frame_profile_path(uint64_t ticks, uint32_t actor, const char *type_name, int32_t expansions, const char *result, float distance)
{
	frame_profile.ticks[FRAME_PATHS] += ticks;
	frame_profile.counters[FRAME_PATH_SEARCHES]++;
	frame_profile.counters[FRAME_PATH_EXPANSIONS] += expansions;
	if (ticks > frame_profile.slowest_path_ticks)
	{
		frame_profile.slowest_path_ticks = ticks;
		frame_profile.slowest_path_actor = actor;
		frame_profile.slowest_path_type = type_name;
		frame_profile.slowest_path_expansions = expansions;
		frame_profile.slowest_path_result = result;
		frame_profile.slowest_path_distance = distance;
	}
}

// The sections inside others (not added twice)
static bool section_nested(int section)
{
	return section == FRAME_COPY_WAIT || section == FRAME_OBJECTS_FOLLOW || section == FRAME_NAVIGATION || section == FRAME_TERRAIN_UPLOAD
		|| section == FRAME_SHADOWS || section == FRAME_OBJECTS_CULL || section == FRAME_PATHS || section >= FRAME_FOLLOW_WATER;
}

// The stutters' lines, held and written together once a second: a line
// written is drawn by the terminal it goes to, the desktop's compositor
// draws that, and the game waits for its next picture meanwhile (a stutter
// some ten milliseconds after any line). Written as they came, each one's
// lines made the next stutter and the detector fed itself for a few frames;
// and the stutters right after the lines are written are theirs, not told
#define STUTTER_QUIET_SECONDS 0.25

static struct
{
	char text[32768];
	size_t length;
	uint64_t quiet_until;                  // SDL_GetPerformanceCounter's; 0: none
	int untold;                            // stutters within the quiet after a writing
} held;

static void hold_line(const char *line)
{
	// (in the game's console at once: drawing it there costs the game
	// nothing it was not paying)
	SDL_LogInfo(CONSOLE_LOG_GAME_ONLY, "%s", line);
	if (held.length < sizeof(held.text))
	{
		held.length += (size_t)SDL_snprintf(held.text + held.length, sizeof(held.text) - held.length, "(at %.3f) %s\n",
			(double)SDL_GetTicksNS() * 1e-9, line);
		held.length = SDL_min(held.length, sizeof(held.text) - 1);
	}
}

static bool held_quiet(uint64_t now)
{
	return held.quiet_until != 0 && now < held.quiet_until;
}

static void write_held(uint64_t now)
{
	char *line = held.text;

	if (held.length == 0)
	{
		return;
	}
	while (*line != '\0')
	{
		char *end = SDL_strchr(line, '\n');

		if (end != NULL)
		{
			*end = '\0';
		}
		SDL_LogInfo(CONSOLE_LOG_TERMINAL_ONLY, "%s", line);
		if (end == NULL)
		{
			break;
		}
		line = end + 1;
	}
	if (held.untold > 0)
	{
		SDL_LogInfo(CONSOLE_LOG_TERMINAL_ONLY, "(%d more stutters right after the last lines were written: not told, the writing makes them)",
			held.untold);
	}
	held.length = 0;
	held.text[0] = '\0';
	held.untold = 0;
	held.quiet_until = now + (uint64_t)(STUTTER_QUIET_SECONDS * (double)SDL_GetPerformanceFrequency());
}

static void log_spike(double milliseconds, double frequency)
{
	char line[2048];
	size_t length = 0;
	double accounted = 0.0;

	length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, "Stutter: %.1f ms (usual %.1f):", milliseconds,
		frame_profile.usual_milliseconds);
	for (int section = 0; section < FRAME_SECTION_COUNT && length < sizeof(line); section++)
	{
		double section_milliseconds = 1000.0 * (double)frame_profile.ticks[section] / frequency;

		if (!section_nested(section))
		{
			accounted += section_milliseconds;
		}
		if (section_milliseconds >= 0.1)
		{
			length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " %s %.1f,", section_name((frame_section_t)section),
				section_milliseconds);
		}
	}
	if (length < sizeof(line))
	{
		length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " other %.1f |", SDL_max(milliseconds - accounted, 0.0));
	}
	// (what ran meanwhile on a thread of its own: none of the frame's time)
	{
		bool any = false;

		for (int section = 0; section < FRAME_SECTION_COUNT && length < sizeof(line); section++)
		{
			double section_milliseconds = 1000.0 * (double)frame_profile.elsewhere_ticks[section] / frequency;

			if (section_milliseconds >= 0.1)
			{
				length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, "%s %s %.1f,", any ? "" : " not in the frame, on its own thread:",
					section_name((frame_section_t)section), section_milliseconds);
				any = true;
			}
		}
		if (any && length < sizeof(line))
		{
			length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " |");
		}
	}
	for (int counter = 0; counter < FRAME_COUNTER_COUNT && length < sizeof(line); counter++)
	{
		if (frame_profile.counters[counter] != 0)
		{
			length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " %s %d,", counter_name((frame_counter_t)counter),
				(int)frame_profile.counters[counter]);
		}
	}
	if (frame_profile.slowest_path_ticks > 0 && length < sizeof(line))
	{
		length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " slowest path: %s %u, %.1f ms, %d surfaces, %.0f m away, %s,",
			frame_profile.slowest_path_type != NULL ? frame_profile.slowest_path_type : "?", frame_profile.slowest_path_actor,
			1000.0 * (double)frame_profile.slowest_path_ticks / frequency, (int)frame_profile.slowest_path_expansions,
			(double)frame_profile.slowest_path_distance, frame_profile.slowest_path_result != NULL ? frame_profile.slowest_path_result : "?");
	}
	if (length < sizeof(line))
	{
		length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " | 2 frames before:");
	}
	for (int counter = 0; counter < FRAME_COUNTER_COUNT && length < sizeof(line); counter++)
	{
		int32_t before = frame_profile.previous_counters[counter] + frame_profile.earlier_counters[counter];

		if (before != 0)
		{
			length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " %s %d,", counter_name((frame_counter_t)counter), (int)before);
		}
	}
	// What happened now and then in the frames before those (not what
	// every frame does: that says nothing), with how many frames ago last
	if (length < sizeof(line))
	{
		length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " | 3 to %d frames before:", FRAME_OLDER_FRAMES + 2);
	}
	for (int counter = 0; counter < FRAME_COUNTER_COUNT && length < sizeof(line); counter++)
	{
		int32_t sum = 0;
		int frames_with = 0;
		int last_ago = 0;

		for (int ago = 0; ago < FRAME_OLDER_FRAMES; ago++)
		{
			int32_t value = frame_profile.older_counters[(frame_profile.older_next + FRAME_OLDER_FRAMES - 1 - ago) % FRAME_OLDER_FRAMES][counter];

			if (value != 0)
			{
				sum += value;
				frames_with++;
				if (last_ago == 0)
				{
					last_ago = ago + 3;
				}
			}
		}
		if (frames_with > 0 && frames_with <= FRAME_OLDER_FRAMES / 2)
		{
			length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " %s %d (%d ago),", counter_name((frame_counter_t)counter),
				(int)sum, last_ago);
		}
	}
	hold_line(line);
}

// A frame of 8 ms among ones of 4 misses a refresh of a fast display and is
// not felt: what is, is the user's to say (the console's stutters)
static double stutter_floor_milliseconds = 0.0;
// Whether they are told in the log at all (the console's stutters on, off:
// off until asked; counted either way)
static bool stutters_told = false;

bool frame_profile_tell_stutters(int told)
{
	if (told >= 0)
	{
		stutters_told = told != 0;
	}
	return stutters_told;
}

double frame_profile_set_stutter_floor(double milliseconds)
{
	double before = stutter_floor_milliseconds;

	stutter_floor_milliseconds = SDL_max(milliseconds, 0.0);
	return before;
}

// --- The frames recorded (profile.h, frame_profile_record) --------------------

// What happens in fewer of the frames than this is told beside a stutter
// (what every other frame does says nothing)
#define RECORD_SELDOM_SHARE 0.15
// ...when it happened in the stutter's frame or this many before (the GPU
// runs some frames behind: what a frame asks of it is paid for by a later
// one's wait)
#define RECORD_FRAMES_BEFORE 12
// A section is told beside a stutter when it was this much longer than its
// usual (ms)
#define RECORD_SECTION_EXTRA 0.3
#define RECORD_LINES_MOST 200
// What every frame does some of (the uploads): told beside a stutter when a
// frame did more of it than all but one in a hundred do
#define RECORD_BUSY_COUNT 2

typedef struct
{
	float milliseconds;
	float sections[FRAME_SECTION_COUNT];
	uint16_t counters[FRAME_COUNTER_COUNT];
} recorded_frame_t;

static struct
{
	bool running;
	bool quiet;                    // asked for apart from a recording (frame_profile_set_quiet)
	double seconds;
	double over_milliseconds;
	double elapsed;
	double settle;
	recorded_frame_t *frames;
	int count;
	int capacity;
} record;

// A series on a clock, looked for under the frames' own scatter: the long
// frames (longer than all but one in two hundred) laid over one another by
// when they came in a period (folded), for every period of a range, and
// the moment of the period into which the most of them fall found. A
// series puts one long frame a period into the same moment; chance spreads
// them over all the moments. The same done over a range of periods where
// nothing is expected says how many chance alone gathers
#define FOLD_MOMENT_SECONDS 0.005
#define FOLD_PERIOD_STEP_SECONDS 0.0002
#define FOLD_MOMENTS_MOST 1024

typedef struct
{
	double period;
	double moment;                 // seconds into the period
	int long_frames;               // how many long frames fell in it
} fold_found_t;

static fold_found_t fold_frames(const recorded_frame_t *frames, int count, float long_milliseconds, double period_from, double period_to)
{
	fold_found_t found;
	static int counts[FOLD_MOMENTS_MOST];

	SDL_zero(found);
	for (double period = period_from; period <= period_to; period += FOLD_PERIOD_STEP_SECONDS)
	{
		int moments = SDL_min((int)(period / FOLD_MOMENT_SECONDS), FOLD_MOMENTS_MOST);
		double time = 0.0;
		int last_moment = -1;

		for (int m = 0; m < moments; m++)
		{
			counts[m] = 0;
		}
		for (int k = 0; k < count; k++)
		{
			// (a frame is told by when it ended: its length is known then)
			time += (double)frames[k].milliseconds * 0.001;
			if (frames[k].milliseconds > long_milliseconds)
			{
				int m = SDL_min((int)(SDL_fmod(time, period) / period * (double)moments), moments - 1);

				// (long frames one after the other in a moment: one)
				if (m != last_moment)
				{
					counts[m]++;
				}
				last_moment = m;
			}
			else
			{
				last_moment = -1;
			}
		}
		for (int m = 0; m < moments; m++)
		{
			if (counts[m] > found.long_frames)
			{
				found.period = period;
				found.moment = (double)m * period / (double)moments;
				found.long_frames = counts[m];
			}
		}
	}
	return found;
}

bool frame_profile_quiet(void)
{
	return record.running || record.quiet;
}

void frame_profile_set_quiet(bool quiet)
{
	record.quiet = quiet;
}

static int compare_record_floats(const void *first, const void *second)
{
	float a = *(const float *)first;
	float b = *(const float *)second;

	return a < b ? -1 : (a > b ? 1 : 0);
}

// The recording told and let go
static void record_tell(void)
{
	static const double gap_limits[] = { 0.05, 0.2, 0.4, 0.6, 0.9, 1.1, 1.9, 2.1, 5.0 };
	static const char *const gap_names[] = { "under 0.05 s", "0.05 to 0.2", "0.2 to 0.4", "0.4 to 0.6", "0.6 to 0.9", "0.9 to 1.1", "1.1 to 1.9",
		"1.9 to 2.1", "2.1 to 5", "over 5" };
	int gaps[SDL_arraysize(gap_names)];
	int count = record.count;
	float *sorted = SDL_malloc(sizeof(float) * (size_t)SDL_max(count, 1));
	float usual_sections[FRAME_SECTION_COUNT];
	double counter_share[FRAME_COUNTER_COUNT];
	double counter_window_share[FRAME_COUNTER_COUNT];
	double usual_work;
	// (the stutters whose frames before held one at work longer than usual,
	// and where that one's time was)
	int worked_stutters = 0;
	double work_extra[FRAME_SECTION_COUNT];
	double work_other = 0.0;
	// (summed over the stutters: how much longer each section was in them,
	// in how many it was the one longest over its usual; in how many each
	// seldom thing happened, in the frame or the two before)
	double section_extra[FRAME_SECTION_COUNT];
	int section_led[FRAME_SECTION_COUNT];
	int counter_near[FRAME_COUNTER_COUNT];
	// (what every frame does some of: how much all but one frame in a
	// hundred stay under, in how many stutters a frame did more, how many
	// of all the frames have such a one before them)
	static const frame_counter_t busy[RECORD_BUSY_COUNT] = { FRAME_UPLOAD_FLUSHES, FRAME_UPLOAD_KILOBYTES };
	int busy_most[RECORD_BUSY_COUNT];
	int busy_near[RECORD_BUSY_COUNT];
	double busy_window_share[RECORD_BUSY_COUNT];
	double other_extra = 0.0;
	int other_led = 0;
	double usual;
	double time = 0.0;
	double last = -1.0;
	double longer_sum = 0.0;
	int stutters = 0;

	record.running = false;
	if (sorted == NULL || count < 100)
	{
		SDL_Log("Stutter times: too few frames recorded (%d)", count);
		SDL_free(sorted);
		SDL_free(record.frames);
		record.frames = NULL;
		return;
	}
	for (int k = 0; k < count; k++)
	{
		sorted[k] = record.frames[k].milliseconds;
	}
	SDL_qsort(sorted, (size_t)count, sizeof(float), compare_record_floats);
	usual = (double)sorted[count / 2];
	SDL_Log("Stutter times: %d frames, the usual one %.2f ms (a tenth of them under %.2f, a tenth over %.2f, one in a hundred over %.2f); "
		"a stutter is %.1f ms longer", count, usual, (double)sorted[count / 10], (double)sorted[count - 1 - count / 10],
		(double)sorted[count - 1 - count / 100], record.over_milliseconds);
	// Each section's usual length, and how often each thing counted happens
	for (int section = 0; section < FRAME_SECTION_COUNT; section++)
	{
		for (int k = 0; k < count; k++)
		{
			sorted[k] = record.frames[k].sections[section];
		}
		SDL_qsort(sorted, (size_t)count, sizeof(float), compare_record_floats);
		usual_sections[section] = sorted[count / 2];
		section_extra[section] = 0.0;
		section_led[section] = 0;
		work_extra[section] = 0.0;
	}
	for (int counter = 0; counter < FRAME_COUNTER_COUNT; counter++)
	{
		int with = 0;

		for (int k = 0; k < count; k++)
		{
			with += record.frames[k].counters[counter] != 0 ? 1 : 0;
		}
		counter_share[counter] = (double)with / (double)count;
		counter_near[counter] = 0;
		// (and of all the frames, how many have it in the frames before
		// them as a stutter is looked at: what chance alone would give.
		// Counted, not worked out from how often it happens: a thing that
		// comes on a clock is in nearly every frame's)
		{
			int last_with = -1000000;
			int near = 0;

			for (int k = 0; k < count; k++)
			{
				if (record.frames[k].counters[counter] != 0)
				{
					last_with = k;
				}
				near += k - last_with <= RECORD_FRAMES_BEFORE ? 1 : 0;
			}
			counter_window_share[counter] = (double)near / (double)count;
		}
	}
	for (int b = 0; b < RECORD_BUSY_COUNT; b++)
	{
		int last_over = -1000000;
		int near = 0;

		for (int k = 0; k < count; k++)
		{
			sorted[k] = (float)record.frames[k].counters[busy[b]];
		}
		SDL_qsort(sorted, (size_t)count, sizeof(float), compare_record_floats);
		busy_most[b] = (int)sorted[count - 1 - count / 100];
		busy_near[b] = 0;
		for (int k = 0; k < count; k++)
		{
			if ((int)record.frames[k].counters[busy[b]] > busy_most[b])
			{
				last_over = k;
			}
			near += k - last_over <= RECORD_FRAMES_BEFORE ? 1 : 0;
		}
		busy_window_share[b] = (double)near / (double)count;
	}
	// The time the frame was at work: all of it but the wait for the GPU
	for (int k = 0; k < count; k++)
	{
		sorted[k] = record.frames[k].milliseconds - record.frames[k].sections[FRAME_ACQUIRE];
	}
	SDL_qsort(sorted, (size_t)count, sizeof(float), compare_record_floats);
	usual_work = (double)sorted[count / 2];
	SDL_zeroa(gaps);
	SDL_Log("Stutter times: each stutter: when (s), how much longer (ms); the sections longer than they usually are, by how much (\"other\": "
		"what no section measures); what happened in it or in the %d frames before that happens seldom (-3: three frames before)", RECORD_FRAMES_BEFORE);
	for (int k = 0; k < count; k++)
	{
		const recorded_frame_t *frame = &record.frames[k];
		char line[1024];
		size_t length = 0;
		double longer = (double)frame->milliseconds - usual;
		double accounted = 0.0;
		double most = 0.0;
		int leader = -1;

		time += (double)frame->milliseconds * 0.001;
		if (longer <= record.over_milliseconds)
		{
			continue;
		}
		if (last >= 0.0)
		{
			int bucket = 0;

			while (bucket < (int)SDL_arraysize(gap_limits) && time - last >= gap_limits[bucket])
			{
				bucket++;
			}
			gaps[bucket]++;
		}
		last = time;
		stutters++;
		longer_sum += longer;
		length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, "%7.2f +%.1f:", time, longer);
		for (int section = 0; section < FRAME_SECTION_COUNT; section++)
		{
			double extra = (double)frame->sections[section] - (double)usual_sections[section];

			// (the wait for the GPU is inside the drawing's time too)
			if (!section_nested(section) && section != FRAME_ACQUIRE)
			{
				accounted += extra;
			}
			// (the one longest over its usual: not the drawing as a whole,
			// which holds the others)
			if (section != FRAME_RENDER && section != FRAME_UPDATE && extra > most)
			{
				most = extra;
				leader = section;
			}
			section_extra[section] += extra;
			if (extra >= RECORD_SECTION_EXTRA && length < sizeof(line))
			{
				length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " %s +%.1f,", section_name((frame_section_t)section), extra);
			}
		}
		// (what the sections do not measure: between them, or outside the game)
		{
			double other = longer - accounted;

			other_extra += other;
			if (other > most || leader < 0)
			{
				leader = -1;
				other_led++;
			}
			else if (leader >= 0)
			{
				section_led[leader]++;
			}
			if (other >= RECORD_SECTION_EXTRA && length < sizeof(line))
			{
				length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " other +%.1f,", other);
			}
		}
		// The frame at work the longest over its usual, this one or one of
		// those before: a frame held up on the CPU waits the less for the
		// GPU and is no longer itself, but the GPU has nothing to do
		// meanwhile and the pictures after it are late. Where its time was
		{
			double most_work = 0.0;
			int worked = -1;

			for (int ago = 0; ago <= RECORD_FRAMES_BEFORE && k - ago >= 0; ago++)
			{
				const recorded_frame_t *before = &record.frames[k - ago];
				double work = (double)before->milliseconds - (double)before->sections[FRAME_ACQUIRE] - usual_work;

				if (work > most_work)
				{
					most_work = work;
					worked = ago;
				}
			}
			if (worked >= 0 && most_work >= 0.5)
			{
				const recorded_frame_t *before = &record.frames[k - worked];
				double measured = 0.0;

				worked_stutters++;
				if (length < sizeof(line))
				{
					length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " | at work +%.1f (-%d):", most_work, worked);
				}
				for (int section = 0; section < FRAME_SECTION_COUNT; section++)
				{
					double extra = (double)before->sections[section] - (double)usual_sections[section];

					if (section == FRAME_ACQUIRE || section == FRAME_RENDER || section == FRAME_UPDATE)
					{
						continue;
					}
					if (!section_nested(section))
					{
						measured += extra;
					}
					work_extra[section] += extra;
					if (extra >= RECORD_SECTION_EXTRA && length < sizeof(line))
					{
						length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " %s +%.1f,", section_name((frame_section_t)section), extra);
					}
				}
				// (the drawing but what is inside it and the wait)
				{
					double drawing = (double)before->sections[FRAME_RENDER] - (double)usual_sections[FRAME_RENDER]
						- ((double)before->sections[FRAME_ACQUIRE] - (double)usual_sections[FRAME_ACQUIRE]);

					for (int section = 0; section < FRAME_SECTION_COUNT; section++)
					{
						if (section == FRAME_OBJECTS_FOLLOW || section == FRAME_NAVIGATION || section == FRAME_TERRAIN_UPLOAD
							|| section == FRAME_SHADOWS || section == FRAME_OBJECTS_CULL)
						{
							drawing -= (double)before->sections[section] - (double)usual_sections[section];
						}
					}
					measured += (double)before->sections[FRAME_RENDER] - (double)usual_sections[FRAME_RENDER]
						- ((double)before->sections[FRAME_ACQUIRE] - (double)usual_sections[FRAME_ACQUIRE]);
					work_extra[FRAME_RENDER] += drawing;
					if (drawing >= RECORD_SECTION_EXTRA && length < sizeof(line))
					{
						length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " the rest of render +%.1f,", drawing);
					}
				}
				work_other += most_work - measured;
				if (most_work - measured >= RECORD_SECTION_EXTRA && length < sizeof(line))
				{
					length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " other +%.1f,", most_work - measured);
				}
			}
		}
		if (length < sizeof(line))
		{
			length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, " |");
		}
		for (int counter = 0; counter < FRAME_COUNTER_COUNT; counter++)
		{
			bool near = false;

			if (counter_share[counter] <= 0.0 || counter_share[counter] > RECORD_SELDOM_SHARE)
			{
				continue;
			}
			// (the last time before: the nearest)
			for (int ago = 0; ago <= RECORD_FRAMES_BEFORE && k - ago >= 0 && !near; ago++)
			{
				int value = record.frames[k - ago].counters[counter];

				if (value == 0)
				{
					continue;
				}
				near = true;
				if (length < sizeof(line))
				{
					length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, ago == 0 ? " %s %d," : " %s %d (-%d),",
						counter_name((frame_counter_t)counter), value, ago);
				}
			}
			counter_near[counter] += near ? 1 : 0;
		}
		for (int b = 0; b < RECORD_BUSY_COUNT; b++)
		{
			bool near = false;

			for (int ago = 0; ago <= RECORD_FRAMES_BEFORE && k - ago >= 0 && !near; ago++)
			{
				int value = record.frames[k - ago].counters[busy[b]];

				if (value <= busy_most[b])
				{
					continue;
				}
				near = true;
				if (length < sizeof(line))
				{
					length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, ago == 0 ? " %s %d (seldom over %d)," : " %s %d (seldom over %d) (-%d),",
						counter_name(busy[b]), value, busy_most[b], ago);
				}
			}
			busy_near[b] += near ? 1 : 0;
		}
		if (stutters <= RECORD_LINES_MOST)
		{
			SDL_Log("Stutter times: %s", line);
		}
	}
	SDL_Log("Stutter times: %d stutters in %.1f s (%.2f a second), %.1f ms longer on average", stutters, time,
		(double)stutters / SDL_max(time, 1e-3), stutters > 0 ? longer_sum / (double)stutters : 0.0);
	if (stutters > 0)
	{
		SDL_Log("Stutter times: where the stutters' extra time was, of %.1f ms in all (a section inside another is in both); and in how many "
			"stutters each was the one longest over its usual:", longer_sum);
		for (int section = 0; section < FRAME_SECTION_COUNT; section++)
		{
			if (section_extra[section] >= 0.02 * longer_sum || section_led[section] > 0)
			{
				SDL_Log("Stutter times:   %-22s %+7.1f ms (%3.0f%%), led %d%s", section_name((frame_section_t)section), section_extra[section],
					100.0 * section_extra[section] / longer_sum, section_led[section], section_nested(section) ? "  (inside another)" : "");
			}
		}
		SDL_Log("Stutter times:   %-22s %+7.1f ms (%3.0f%%), led %d", "other (not measured)", other_extra, 100.0 * other_extra / longer_sum, other_led);
		SDL_Log("Stutter times: %d of the stutters had a frame at work (not waiting for the GPU) half a millisecond or more over the usual "
			"%.2f ms, itself or among the %d before. Where those frames' extra time was:", worked_stutters, usual_work, RECORD_FRAMES_BEFORE);
		for (int section = 0; section < FRAME_SECTION_COUNT; section++)
		{
			if (section != FRAME_ACQUIRE && section != FRAME_UPDATE && SDL_fabs(work_extra[section]) >= 1.0)
			{
				SDL_Log("Stutter times:   %-22s %+7.1f ms%s", section == FRAME_RENDER ? "the rest of render" : section_name((frame_section_t)section),
					work_extra[section], section_nested(section) ? "  (inside another)" : "");
			}
		}
		SDL_Log("Stutter times:   %-22s %+7.1f ms", "other (not measured)", work_other);
		SDL_Log("Stutter times: what happens seldom, and in how many of the %d stutters it had happened (that frame or the %d before); by "
			"chance alone it would be in the last number of them:", stutters, RECORD_FRAMES_BEFORE);
		for (int counter = 0; counter < FRAME_COUNTER_COUNT; counter++)
		{
			if (counter_share[counter] > 0.0 && counter_share[counter] <= RECORD_SELDOM_SHARE)
			{
				SDL_Log("Stutter times:   %-28s in %3d stutters (it happens in %.2f%% of the frames; by chance %.1f)",
					counter_name((frame_counter_t)counter), counter_near[counter], 100.0 * counter_share[counter],
					counter_window_share[counter] * (double)stutters);
			}
		}
		SDL_Log("Stutter times: what every frame does some of, and in how many of the %d stutters a frame did more than all but one in a hundred do "
			"(that frame or the %d before); by chance alone it would be in the last number of them:", stutters, RECORD_FRAMES_BEFORE);
		for (int b = 0; b < RECORD_BUSY_COUNT; b++)
		{
			SDL_Log("Stutter times:   %-28s over %d in %3d stutters (by chance %.1f)", counter_name(busy[b]), busy_most[b], busy_near[b],
				busy_window_share[b] * (double)stutters);
		}
		SDL_Log("Stutter times: how long after the stutter before:");
		for (int bucket = 0; bucket < (int)SDL_arraysize(gap_names); bucket++)
		{
			SDL_Log("Stutter times:   %-13s %d", gap_names[bucket], gaps[bucket]);
		}
	}
	// The series every three seconds, found or not under the scatter
	{
		float long_milliseconds;
		fold_found_t series;
		fold_found_t chance;

		for (int k = 0; k < count; k++)
		{
			sorted[k] = record.frames[k].milliseconds;
		}
		SDL_qsort(sorted, (size_t)count, sizeof(float), compare_record_floats);
		long_milliseconds = sorted[count - 1 - count / 200];
		series = fold_frames(record.frames, count, long_milliseconds, 2.9, 3.1);
		chance = fold_frames(record.frames, count, long_milliseconds, 3.4, 3.6);
		SDL_Log("Stutter times: a series on a clock looked for under the scatter: the %d frames over %.2f ms (one in two hundred) laid over "
			"one another by their moment in a period, each moment %.0f ms. For periods of 2.9 to 3.1 s the most fall %.2f s into a period of "
			"%.4f s: %d of them in that one moment (a series would put about %.0f there, one for each period recorded)", count / 200,
			(double)long_milliseconds, FOLD_MOMENT_SECONDS * 1000.0, series.moment, series.period, series.long_frames, time / series.period);
		SDL_Log("Stutter times:   the same where no series is expected, periods of 3.4 to 3.6 s: %d in its fullest moment. A series is there "
			"when the first number is well over this one", chance.long_frames);
	}
	SDL_free(sorted);
	SDL_free(record.frames);
	record.frames = NULL;
}

void frame_profile_record(double seconds, double over_milliseconds)
{
	if (record.running)
	{
		return;
	}
	record.seconds = SDL_clamp(seconds > 0.0 ? seconds : 60.0, 2.0, 600.0);
	record.over_milliseconds = over_milliseconds > 0.0 ? over_milliseconds : 1.5;
	// (as many frames as there can be at a thousand a second)
	record.capacity = (int)(record.seconds * 1000.0);
	record.frames = SDL_malloc(sizeof(recorded_frame_t) * (size_t)record.capacity);
	if (record.frames == NULL)
	{
		return;
	}
	record.count = 0;
	record.elapsed = 0.0;
	// (the line below is written, and the frame it holds up let by)
	record.settle = 0.5;
	SDL_Log("Stutter times: %.0f s recorded as it is, nothing written to the terminal meanwhile; leave the camera alone", record.seconds);
	record.running = true;
}

void frame_profile_record_stop(void)
{
	if (record.running)
	{
		record_tell();
	}
}

// The frame just done kept; all told when the time is up
static void record_frame(double milliseconds, double frequency)
{
	if (record.settle > 0.0)
	{
		record.settle -= milliseconds * 0.001;
		return;
	}
	record.elapsed += milliseconds * 0.001;
	if (record.count < record.capacity)
	{
		recorded_frame_t *frame = &record.frames[record.count++];

		frame->milliseconds = (float)milliseconds;
		for (int section = 0; section < FRAME_SECTION_COUNT; section++)
		{
			frame->sections[section] = (float)(1000.0 * (double)frame_profile.ticks[section] / frequency);
		}
		for (int counter = 0; counter < FRAME_COUNTER_COUNT; counter++)
		{
			frame->counters[counter] = (uint16_t)SDL_clamp(frame_profile.counters[counter], 0, 65535);
		}
	}
	if (record.elapsed >= record.seconds || record.count >= record.capacity)
	{
		record_tell();
	}
}

void frame_profile_finish(void)
{
	uint64_t now = SDL_GetPerformanceCounter();
	double frequency = (double)SDL_GetPerformanceFrequency();

	if (frame_profile.last_finish != 0)
	{
		double milliseconds = 1000.0 * (double)(now - frame_profile.last_finish) / frequency;

		frame_profile.worst_milliseconds = SDL_max(frame_profile.worst_milliseconds, milliseconds);
		frame_profile.second_timer += milliseconds * 0.001;
		if (frame_profile.second_timer >= 1.0)
		{
			frame_profile.second_timer = 0.0;
			frame_profile.spikes_logged_this_second = 0;
			write_held(now);
		}
		// (however long: a stall of a quarter of a second was left out
		// once, as a window dragged or a map loading; so were the ones
		// that mattered most)
		if (record.running)
		{
			record_frame(milliseconds, frequency);
		}
		// (none told while the terminal is left alone: their lines are
		// written to it)
		if (!frame_profile_quiet() && frame_profile.usual_milliseconds > 0.0 && milliseconds >= stutter_floor_milliseconds
			&& milliseconds > frame_profile.usual_milliseconds * SPIKE_FACTOR
			&& milliseconds > frame_profile.usual_milliseconds + SPIKE_EXTRA_MILLISECONDS)
		{
			frame_profile.spike_count++;
			if (!stutters_told)
			{
				// (counted, not told: the console's stutters on)
			}
			else if (held_quiet(now))
			{
				held.untold++;
			}
			else if (frame_profile.spikes_logged_this_second < SPIKES_LOGGED_PER_SECOND)
			{
				frame_profile.spikes_logged_this_second++;
				log_spike(milliseconds, frequency);
			}
		}
		if (milliseconds < 250.0)
		{
			frame_profile.usual_milliseconds = frame_profile.usual_milliseconds == 0.0 ? milliseconds
				: frame_profile.usual_milliseconds * 0.97 + milliseconds * 0.03;
		}
	}
	frame_profile.last_finish = now;
	SDL_memcpy(frame_profile.older_counters[frame_profile.older_next], frame_profile.earlier_counters, sizeof(frame_profile.earlier_counters));
	frame_profile.older_next = (frame_profile.older_next + 1) % FRAME_OLDER_FRAMES;
	SDL_memcpy(frame_profile.earlier_counters, frame_profile.previous_counters, sizeof(frame_profile.earlier_counters));
	SDL_memcpy(frame_profile.previous_counters, frame_profile.counters, sizeof(frame_profile.previous_counters));
	for (int section = 0; section < FRAME_SECTION_COUNT; section++)
	{
		frame_profile.sum_ticks[section] += frame_profile.ticks[section];
	}
	frame_profile.sum_frames++;
	SDL_zeroa(frame_profile.ticks);
	SDL_zeroa(frame_profile.elsewhere_ticks);
	SDL_zeroa(frame_profile.counters);
	frame_profile.slowest_path_ticks = 0;
}

int frame_profile_take_averages(char *text, size_t size)
{
	double frequency = (double)SDL_GetPerformanceFrequency();
	int frames = frame_profile.sum_frames;
	size_t length = 0;

	if (size == 0)
	{
		return 0;
	}
	text[0] = '\0';
	for (int section = 0; section < FRAME_SECTION_COUNT && frames > 0 && length < size; section++)
	{
		double milliseconds = 1000.0 * (double)frame_profile.sum_ticks[section] / frequency / (double)frames;

		if (milliseconds >= 0.01)
		{
			length += (size_t)SDL_snprintf(text + length, size - length, "%s%s %.2f", length > 0 ? ", " : "",
				section_name((frame_section_t)section), milliseconds);
		}
	}
	SDL_zeroa(frame_profile.sum_ticks);
	frame_profile.sum_frames = 0;
	return frames;
}

double frame_profile_take_worst(void)
{
	double worst = frame_profile.worst_milliseconds;

	frame_profile.worst_milliseconds = 0.0;
	return worst;
}

// ---------------------------------------------------------------------------
// The trace

bool trace_active;

static struct
{
	char line[4096];
	size_t length;
	uint64_t start;
	uint64_t mark;
	double rest_milliseconds;
	double threshold_milliseconds; // steps under it into "the rest"
	double log_over_milliseconds;  // logged only if it took this long in all (0: always)
	double live_milliseconds;      // steps this long logged at once (0: none)
	bool held;                     // a stutter's trace: its line held with the stutter's (write_held)
	bool frame_asked;              // trace_next_frame: a frame traced, every step
	int frames_to_wait;            // frames before it (time to close the console)
} trace;

void trace_begin(const char *label)
{
	trace.length = (size_t)SDL_snprintf(trace.line, sizeof(trace.line), "%s:", label);
	trace.start = SDL_GetPerformanceCounter();
	trace.mark = trace.start;
	trace.rest_milliseconds = 0.0;
	trace.threshold_milliseconds = 0.5;
	trace.log_over_milliseconds = 0.0;
	trace.live_milliseconds = 0.0;
	trace.held = false;
	trace_active = true;
}

void trace_log_steps_over(double live_milliseconds)
{
	trace.live_milliseconds = live_milliseconds;
}

void trace_begin_if_slow(const char *label, double log_over_milliseconds, double step_milliseconds)
{
	trace_begin(label);
	trace.log_over_milliseconds = log_over_milliseconds;
	trace.threshold_milliseconds = step_milliseconds;
}

void trace_next_frame(int frames_later)
{
	trace.frame_asked = true;
	trace.frames_to_wait = SDL_max(frames_later, 0);
}

void trace_frame_begin(void)
{
	if (trace.frame_asked && trace.frames_to_wait > 0)
	{
		trace.frames_to_wait--;
		return;
	}
	if (trace.frame_asked && (!trace_active || trace.log_over_milliseconds > 0.0))
	{
		trace.frame_asked = false;
		trace_begin("One frame, step by step (ms; the steps are in the order done)");
		trace.threshold_milliseconds = 0.0;
		return;
	}
	// Every frame traced, and logged if it is a stutter (as log_spike's
	// line, which tells the sections: this one the steps in the order
	// done, the time in none of the sections among them)
	// (not where stutters are not told at all: the console's stutters off)
	if (stutters_told && !trace_active && frame_profile.usual_milliseconds > 0.0
		&& frame_profile.spikes_logged_this_second < SPIKES_LOGGED_PER_SECOND && !held_quiet(SDL_GetPerformanceCounter()))
	{
		trace_begin_if_slow("Stutter, step by step (ms)",
			SDL_max(SDL_max(frame_profile.usual_milliseconds * SPIKE_FACTOR, frame_profile.usual_milliseconds + SPIKE_EXTRA_MILLISECONDS),
				stutter_floor_milliseconds), 0.3);
		trace.held = true;
	}
}

void trace_mark_slow(const char *name)
{
	uint64_t now = SDL_GetPerformanceCounter();
	double milliseconds = 1000.0 * (double)(now - trace.mark) / (double)SDL_GetPerformanceFrequency();

	trace.mark = now;
	if (trace.live_milliseconds > 0.0 && milliseconds >= trace.live_milliseconds)
	{
		SDL_Log("  ... %s: %.0f ms", name, milliseconds);
	}
	if (milliseconds < trace.threshold_milliseconds)
	{
		trace.rest_milliseconds += milliseconds;
		return;
	}
	if (trace.length < sizeof(trace.line))
	{
		trace.length += (size_t)SDL_snprintf(trace.line + trace.length, sizeof(trace.line) - trace.length,
			trace.threshold_milliseconds > 0.0 ? " %s %.1f," : " %s %.3f,", name, milliseconds);
	}
}

void trace_end(void)
{
	double total;

	if (!trace_active)
	{
		return;
	}
	trace_mark_slow("(unmarked)");
	total = 1000.0 * (double)(trace.mark - trace.start) / (double)SDL_GetPerformanceFrequency();
	trace_active = false;
	if (total < trace.log_over_milliseconds)
	{
		return;
	}
	if (trace.held)
	{
		// (a stutter's steps: with its line, written once a second)
		char line[sizeof(trace.line) + 64];

		SDL_snprintf(line, sizeof(line), "%s the rest %.1f; %.1f ms in all", trace.line, trace.rest_milliseconds, total);
		hold_line(line);
		return;
	}
	SDL_Log(trace.threshold_milliseconds > 0.0 ? "%s the rest %.1f; %.1f ms in all" : "%s the rest %.3f; %.3f ms in all", trace.line,
		trace.rest_milliseconds, total);
	trace_active = false;
}
