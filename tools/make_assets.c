// Every asset of the game made from its sources: the ground's and the
// houses' textures, the plants' pictures, the animals, the rocks, the
// props, the plants and their atlas, the houses, the buildings that break. It makes
// nothing itself: it runs the other tools (tools/potop_texture, potop_twig,
// potop_moon, potop_animal, potop_rock, potop_prop, potop_plant, potop_atlas, potop_house, and
// WreckingBall), several at once, in an order in which each finds what it
// needs.
//
//   tools/make_assets [options] [WHAT...]
//
// From the project's top directory (make assets builds the tools first).
//
// WHAT: only these: textures, twigs, animals, rocks, props, plants, atlas, houses,
// wrecks; or one thing by its name (crag_1, grass_01, barn).
//
// Options:
//   --list                 what would be made, and nothing done
//   --force                what is there already made again (else only what
//                          is missing, and what its recipe is newer than)
//   --jobs N               so many tools at once (as many as the CPU has threads)
//   --size N               the textures' pixels across (2048)
//   --rock-size N          the rocks' own textures' (2048)
//
// What was cut short (Ctrl C) or failed is made again the next time: until
// a thing is done, a file of its name lies in data/cache/make_assets/.
//
// The lists of what no recipe says are in tools/asset_lists.h; the recipes:
// rock_plans/*.rock, props_plan/*.prop, plant_plans/*.plant,
// house_plans/*.house. A new recipe is taken by itself. The buildings that
// break are those data/objects.ini names (wreck = NAME).

#define _DEFAULT_SOURCE
#include <SDL3/SDL.h>

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asset_lists.h"
#include "tool_files.h"

#define PATH_LENGTH 512
#define ARGUMENTS_MOST 24
#define JOBS_MOST 4096
#define THREADS_MOST 256
// The list of what is in the pictures' atlas (tools/picture_atlas.h)
#define ATLAS_LIST "data/textures/pictures.ini"
#define RUNNING_FOLDER "data/cache/make_assets"
#define WRECKING_BALL_FOLDER "side_projects/wrecking_ball"
#define OUTPUT_LINES_SHOWN 8               // of what a failed tool said

typedef enum
{
	KIND_TEXTURE,
	KIND_TWIG,
	KIND_ANIMAL,
	KIND_STAND_IN,
	KIND_ROCK,
	KIND_PROP,
	KIND_PLANT,
	KIND_HOUSE,
	KIND_WRECK,
	KIND_ATLAS,
	KIND_COUNT
} kind_id_t;

typedef struct
{
	const char *name;                      // as WHAT names it
	int stage;                             // all of a stage is done before the next begins
	int most_at_once;                      // of its kind (0: as many as there are threads)
	bool own_threads;                      // the tool uses the whole CPU by itself (else it is told how many threads to use: its share)
} kind_t;

static const kind_t kinds[KIND_COUNT] =
{
	[KIND_TEXTURE] = { "textures", 0, 0, false },
	[KIND_TWIG] = { "twigs", 0, 0, false },
	[KIND_ANIMAL] = { "animals", 0, 0, false },
	// (the houses' textures that are still missing, once: else several
	// houses at once would each write them)
	[KIND_STAND_IN] = { "textures", 1, 1, false },
	// (one at a time: a rock's grid takes gigabytes)
	[KIND_ROCK] = { "rocks", 2, 1, true },
	// (they make the textures of their stones, the first that needs one)
	[KIND_PROP] = { "props", 2, 1, false },
	// (they share the atlas's list, each adds its pictures)
	[KIND_PLANT] = { "plants", 2, 1, false },
	[KIND_HOUSE] = { "houses", 2, 0, false },
	// (they share the wreck atlas and the tiles' rows)
	[KIND_WRECK] = { "wrecks", 2, 1, false },
	// (the pictures' atlas put together, when all are on its list)
	[KIND_ATLAS] = { "atlas", 3, 1, true }
};

typedef enum
{
	JOB_THERE,                             // nothing to do
	JOB_WAITS,
	JOB_RUNS,
	JOB_DONE,
	JOB_FAILED
} job_state_t;

typedef struct
{
	kind_id_t kind;
	char name[128];
	char *arguments[ARGUMENTS_MOST];       // the tool first; NULL after the last
	int argument_count;
	const char *folder;                    // where it runs (NULL: here)
	char source[PATH_LENGTH];              // its recipe ("": none)
	char **made;                           // the files it leaves
	int made_count;
	job_state_t state;
	char *said;                            // what a failed one printed
} job_t;

typedef struct
{
	bool list;
	bool force;
	int job_count;
	int size;
	int rock_size;
	const char *wanted[64];
	int wanted_count;
} options_t;

typedef struct
{
	job_t *jobs;
	int job_count;
	SDL_Mutex *mutex;
	SDL_Condition *changed;
	int running[KIND_COUNT];
	int waiting;                           // to be made in all
	int finished;
	int failed;
} maker_t;

static maker_t maker;
static options_t options;
static char tools_folder[PATH_LENGTH];     // where this program is, the others beside it

// ---------------------------------------------------------------------------
// The jobs

static job_t *add_job(kind_id_t kind, const char *name, const char *tool)
{
	job_t *job;
	char path[PATH_LENGTH * 2];

	if (maker.job_count == JOBS_MOST)
	{
		fprintf(stderr, "make_assets: over %d things to make\n", JOBS_MOST);
		exit(1);
	}
	job = &maker.jobs[maker.job_count++];
	job->kind = kind;
	snprintf(job->name, sizeof(job->name), "%s", name);
	snprintf(path, sizeof(path), "%s%s", tools_folder, tool);
	job->arguments[job->argument_count++] = SDL_strdup(path);
	return job;
}

static void add_argument(job_t *job, const char *argument)
{
	if (job->argument_count + 1 >= ARGUMENTS_MOST)
	{
		fprintf(stderr, "make_assets: %s: too long a command line\n", job->name);
		exit(1);
	}
	job->arguments[job->argument_count++] = SDL_strdup(argument);
}

static void add_number(job_t *job, const char *option, int number)
{
	char text[32];

	snprintf(text, sizeof(text), "%d", number);
	add_argument(job, option);
	add_argument(job, text);
}

// Arguments with a space between
static void add_arguments(job_t *job, const char *line)
{
	while (*line != '\0')
	{
		size_t length = strcspn(line, " ");
		char argument[128];

		snprintf(argument, sizeof(argument), "%.*s", (int)length, line);
		if (length > 0)
		{
			add_argument(job, argument);
		}
		line += length;
		line += *line == ' ' ? 1 : 0;
	}
}

static void add_made(job_t *job, const char *path)
{
	job->made = SDL_realloc(job->made, sizeof(*job->made) * (size_t)(job->made_count + 1));
	job->made[job->made_count++] = SDL_strdup(path);
}

static void add_textures(void)
{
	static const char *const house_pictures[] = { "details", "ivy", "creeper" };
	static const char *const house_files[] = { "house_details_emissive", "house_ivy_color", "house_creeper_color" };

	for (int i = 0; i < (int)SDL_arraysize(listed_textures); i++)
	{
		const listed_texture_t *texture = &listed_textures[i];
		job_t *job = add_job(KIND_TEXTURE, texture->name, "potop_texture");
		char path[PATH_LENGTH];

		add_argument(job, "--data");
		add_argument(job, "data");
		// (a relief is made at half the size; a size among its options is the
		// last said, so it is the one that counts)
		add_number(job, "--size", strcmp(texture->kind, "relief") == 0 ? options.size / 2 : options.size);
		add_arguments(job, texture->options);
		add_argument(job, texture->kind);
		add_argument(job, texture->name);
		if (texture->made != NULL)
		{
			snprintf(path, sizeof(path), "data/%s", texture->made);
		}
		else if (strstr(texture->options, "--house") != NULL)
		{
			snprintf(path, sizeof(path), "data/props/textures/%s_color.png", texture->name);
		}
		else
		{
			snprintf(path, sizeof(path), "data/textures/%s.png", texture->name);
		}
		add_made(job, path);
	}
	for (int i = 0; i < (int)SDL_arraysize(house_pictures); i++)
	{
		job_t *job = add_job(KIND_TEXTURE, house_pictures[i], "potop_house");
		char path[PATH_LENGTH];

		add_arguments(job, "--data data --texture");
		add_argument(job, house_pictures[i]);
		snprintf(path, sizeof(path), "data/props/textures/%s.png", house_files[i]);
		add_made(job, path);
	}
	{
		job_t *moon = add_job(KIND_TEXTURE, "moon", "potop_moon");

		add_argument(moon, "data/textures/moon.png");
		add_made(moon, "data/textures/moon.png");
	}
	{
		static const char *const names[] = { "roof_tile", "base_stone", "wall_stone", "thatch", "daub", "rubble" };
		job_t *job = add_job(KIND_STAND_IN, "house_stand_ins", "potop_house");

		add_arguments(job, "--data data --textures");
		for (int i = 0; i < (int)SDL_arraysize(names); i++)
		{
			char path[PATH_LENGTH];

			snprintf(path, sizeof(path), "data/props/textures/house_%s_color.png", names[i]);
			add_made(job, path);
		}
	}
}

static void add_twigs(void)
{
	for (int i = 0; i < (int)SDL_arraysize(listed_twigs); i++)
	{
		const listed_twig_t *twig = &listed_twigs[i];

		for (int n = 1; n <= SDL_max(twig->count, 1); n++)
		{
			int seed = twig->count > 0 ? n : twig->seed;
			char name[128];
			char path[PATH_LENGTH];
			job_t *job;

			if (twig->count > 0)
			{
				snprintf(name, sizeof(name), "%s_%d", twig->name, n);
			}
			else
			{
				snprintf(name, sizeof(name), "%s", twig->name);
			}
			snprintf(path, sizeof(path), "plant_plans/twigs/%s.png", name);
			job = add_job(KIND_TWIG, name, "potop_twig");
			add_number(job, "--width", twig->width);
			if (seed != 0)
			{
				add_number(job, "--seed", seed);
			}
			add_argument(job, twig->kind);
			add_argument(job, path);
			add_made(job, path);
		}
	}
}

static void add_animals(void)
{
	for (int i = 0; i < (int)SDL_arraysize(listed_animals); i++)
	{
		job_t *job = add_job(KIND_ANIMAL, listed_animals[i], "potop_animal");
		char path[PATH_LENGTH];

		snprintf(path, sizeof(path), "data/actors/%s.pact", listed_animals[i]);
		add_argument(job, listed_animals[i]);
		add_argument(job, "--out");
		add_argument(job, path);
		add_made(job, path);
	}
}

// The text of a KEY = VALUE line; false: no such line, or nothing said
static bool recipe_value(const char *text, const char *key, char *out, size_t out_size)
{
	size_t key_length = strlen(key);

	for (const char *line = text; line != NULL; line = strchr(line, '\n') != NULL ? strchr(line, '\n') + 1 : NULL)
	{
		const char *at = line;
		size_t length;

		if (strncmp(at, key, key_length) != 0)
		{
			continue;
		}
		at += key_length;
		at += strspn(at, " \t");
		if (*at != '=')
		{
			continue;
		}
		at++;
		at += strspn(at, " \t");
		length = strcspn(at, "\r\n");
		while (length > 0 && (at[length - 1] == ' ' || at[length - 1] == '\t'))
		{
			length--;
		}
		snprintf(out, out_size, "%.*s", (int)length, at);
		return length > 0;
	}
	return false;
}

static int compare_names(const void *first, const void *second)
{
	return strcmp(*(char *const *)first, *(char *const *)second);
}

// The recipes of a folder, by name; each read
typedef struct
{
	char path[PATH_LENGTH];
	char stem[128];
	char *text;
} recipe_t;

static recipe_t *read_recipes(const char *folder, const char *ending, int *count_out)
{
	char pattern[32];
	int count = 0;
	char **names;
	char **sorted;
	recipe_t *recipes;

	snprintf(pattern, sizeof(pattern), "*%s", ending);
	names = SDL_GlobDirectory(folder, pattern, 0, &count);
	recipes = SDL_calloc((size_t)count + 1, sizeof(*recipes));
	sorted = SDL_calloc((size_t)count + 1, sizeof(*sorted));
	*count_out = 0;
	for (int i = 0; i < count; i++)
	{
		sorted[i] = names[i];
	}
	qsort(sorted, (size_t)count, sizeof(*sorted), compare_names);
	for (int i = 0; i < count; i++)
	{
		recipe_t *recipe = &recipes[*count_out];

		snprintf(recipe->path, sizeof(recipe->path), "%s/%s", folder, sorted[i]);
		snprintf(recipe->stem, sizeof(recipe->stem), "%.*s", (int)(strlen(sorted[i]) - strlen(ending)), sorted[i]);
		recipe->text = SDL_LoadFile(recipe->path, NULL);
		if (recipe->text == NULL)
		{
			fprintf(stderr, "make_assets: cannot read %s\n", recipe->path);
			continue;
		}
		(*count_out)++;
	}
	SDL_free(sorted);
	SDL_free(names);
	return recipes;
}

static void free_recipes(recipe_t *recipes, int count)
{
	for (int i = 0; i < count; i++)
	{
		SDL_free(recipes[i].text);
	}
	SDL_free(recipes);
}

// The object and its variants (NAME_1.pobj on)
static void add_made_object(job_t *job, const char *output, const char *text)
{
	char variants[32];
	int count = text != NULL && recipe_value(text, "variants", variants, sizeof(variants)) ? atoi(variants) : 0;
	size_t length = strlen(output);

	add_made(job, output);
	length -= length > 5 && strcmp(output + length - 5, ".pobj") == 0 ? 5 : 0;
	for (int v = 1; v <= count; v++)
	{
		char path[PATH_LENGTH];

		snprintf(path, sizeof(path), "%.*s_%d.pobj", (int)length, output, v);
		add_made(job, path);
	}
}

static void add_rocks(void)
{
	int count;
	recipe_t *recipes = read_recipes("rock_plans", ".rock", &count);

	for (int i = 0; i < count; i++)
	{
		job_t *job = add_job(KIND_ROCK, recipes[i].stem, "potop_rock");
		char path[PATH_LENGTH];
		int parts = 0;

		snprintf(job->source, sizeof(job->source), "%s", recipes[i].path);
		snprintf(path, sizeof(path), "data/objects/%s.pobj", recipes[i].stem);
		add_argument(job, recipes[i].path);
		add_arguments(job, "--quiet --data data --out");
		add_argument(job, path);
		add_number(job, "--textures", options.rock_size);
		// (a plan of several objects: part NAME X Z)
		for (const char *line = recipes[i].text; line != NULL; line = strchr(line, '\n') != NULL ? strchr(line, '\n') + 1 : NULL)
		{
			char part[128];
			char part_path[PATH_LENGTH];

			if (sscanf(line, "part %127s", part) == 1 && strncmp(line, "part ", 5) == 0)
			{
				snprintf(part_path, sizeof(part_path), "data/objects/%s.pobj", part);
				add_made(job, part_path);
				parts++;
			}
		}
		if (parts == 0)
		{
			add_made(job, path);
		}
	}
	free_recipes(recipes, count);
}

// Whether a rock's job leaves this file: a prop of the same name is an
// older one of it, not to be written over it
static bool rock_makes(const char *path)
{
	for (int i = 0; i < maker.job_count; i++)
	{
		for (int m = 0; maker.jobs[i].kind == KIND_ROCK && m < maker.jobs[i].made_count; m++)
		{
			if (strcmp(maker.jobs[i].made[m], path) == 0)
			{
				return true;
			}
		}
	}
	return false;
}

static void add_props(void)
{
	int count;
	recipe_t *recipes = read_recipes("props_plan", ".prop", &count);

	for (int i = 0; i < count; i++)
	{
		char output[PATH_LENGTH];
		job_t *job;

		if (!recipe_value(recipes[i].text, "output", output, sizeof(output)))
		{
			snprintf(output, sizeof(output), "data/objects/%s.pobj", recipes[i].stem);
		}
		if (rock_makes(output))
		{
			printf("%s left out: rock_plans/ makes %s too\n", recipes[i].path, output);
			continue;
		}
		job = add_job(KIND_PROP, recipes[i].stem, "potop_prop");
		snprintf(job->source, sizeof(job->source), "%s", recipes[i].path);
		add_arguments(job, "--data data --recipe");
		add_argument(job, recipes[i].path);
		add_argument(job, output);
		add_made_object(job, output, recipes[i].text);
	}
	free_recipes(recipes, count);
}

// Whether the types of data/objects.ini say wreck = NAME; name NULL: each
// name said told to use (once)
static bool ini_wrecks(const char *ini, const char *name, void (*use)(const char *name))
{
	static char used[256][64];
	static int used_count;

	for (const char *line = ini; line != NULL; line = strchr(line, '\n') != NULL ? strchr(line, '\n') + 1 : NULL)
	{
		char said[64];
		bool known = false;

		if (sscanf(line, "wreck = %63[^ ;\r\n]", said) != 1 || strncmp(line, "wreck", 5) != 0)
		{
			continue;
		}
		if (name != NULL)
		{
			if (strcmp(said, name) == 0)
			{
				return true;
			}
			continue;
		}
		for (int i = 0; i < used_count; i++)
		{
			known = known || strcmp(used[i], said) == 0;
		}
		if (!known && used_count < (int)SDL_arraysize(used))
		{
			snprintf(used[used_count++], sizeof(used[0]), "%s", said);
			use(said);
		}
	}
	return false;
}

static void add_plants(const char *ini)
{
	int count;
	recipe_t *recipes = read_recipes("plant_plans", ".plant", &count);

	for (int i = 0; i < count; i++)
	{
		char output[PATH_LENGTH];
		job_t *job = add_job(KIND_PLANT, recipes[i].stem, "potop_plant");

		if (!recipe_value(recipes[i].text, "output", output, sizeof(output)))
		{
			snprintf(output, sizeof(output), "data/objects/%s.pobj", recipes[i].stem);
		}
		snprintf(job->source, sizeof(job->source), "%s", recipes[i].path);
		add_arguments(job, "--data data --atlas-later yes --recipe");
		add_argument(job, recipes[i].path);
		add_argument(job, output);
		add_made_object(job, output, NULL);
		// (a tree that breaks: its wreck too)
		if (ini != NULL && ini_wrecks(ini, recipes[i].stem, NULL))
		{
			char path[PATH_LENGTH];

			snprintf(path, sizeof(path), "data/wrecks/%s.wreck", recipes[i].stem);
			add_argument(job, "--wreck");
			add_argument(job, path);
			add_made(job, path);
		}
		// (the atlas's list gone: every plant puts its pictures in again)
		add_made(job, ATLAS_LIST);
	}
	free_recipes(recipes, count);
}

// The pictures' atlas: after any plant or picture made
static void add_atlas(void)
{
	job_t *job = add_job(KIND_ATLAS, "pictures", "potop_atlas");

	add_arguments(job, "--data data");
	add_made(job, "data/textures/pictures.dds");
}

static void add_houses(void)
{
	int count;
	recipe_t *recipes = read_recipes("house_plans", ".house", &count);

	for (int i = 0; i < count; i++)
	{
		char output[PATH_LENGTH];
		char path[PATH_LENGTH * 2];
		char file_name[160];
		bool part = false;
		job_t *job;

		// (a module's part, windmill_sails: made with its module)
		snprintf(file_name, sizeof(file_name), "%s.house", recipes[i].stem);
		for (int j = 0; j < count; j++)
		{
			char parts[PATH_LENGTH];

			part = part || (recipe_value(recipes[j].text, "module_recipes", parts, sizeof(parts)) && strstr(parts, file_name) != NULL);
		}
		if (part)
		{
			continue;
		}
		if (!recipe_value(recipes[i].text, "output", output, sizeof(output)))
		{
			snprintf(output, sizeof(output), "objects/%s.pobj", recipes[i].stem);
		}
		job = add_job(KIND_HOUSE, recipes[i].stem, "potop_house");
		snprintf(job->source, sizeof(job->source), "%s", recipes[i].path);
		add_arguments(job, "--data data --recipe");
		add_argument(job, recipes[i].path);
		add_argument(job, output);
		snprintf(path, sizeof(path), "data/%s", output);
		add_made_object(job, path, recipes[i].text);
	}
	free_recipes(recipes, count);
}

// A building that breaks, by WreckingBall (a tree's wreck its plant makes)
static void add_wreck(const char *name)
{
	char path[PATH_LENGTH];
	job_t *job;

	snprintf(path, sizeof(path), "plant_plans/%s.plant", name);
	if (tool_file_exists(path))
	{
		return;
	}
	job = add_job(KIND_WRECK, name, "../" WRECKING_BALL_FOLDER "/wrecking_ball");
	job->folder = WRECKING_BALL_FOLDER;
	add_argument(job, "--export-module");
	add_argument(job, name);
	snprintf(path, sizeof(path), "data/wrecks/%s.wreck", name);
	add_made(job, path);
	snprintf(path, sizeof(path), "data/objects/%s_shell.pobj", name);
	add_made(job, path);
	add_made(job, "data/textures/wreck_atlas_color.png");
}

// ---------------------------------------------------------------------------
// What there is to do

static bool changed_at(const char *path, SDL_Time *out)
{
	SDL_PathInfo info;

	if (!SDL_GetPathInfo(path, &info))
	{
		return false;
	}
	*out = info.modify_time;
	return true;
}

static void running_path(const job_t *job, char *out, size_t out_size)
{
	snprintf(out, out_size, "%s/%s_%s", RUNNING_FOLDER, kinds[job->kind].name, job->name);
}

static bool job_wanted(const job_t *job)
{
	for (int i = 0; i < options.wanted_count; i++)
	{
		if (strcmp(options.wanted[i], job->name) == 0 || strcmp(options.wanted[i], kinds[job->kind].name) == 0)
		{
			return true;
		}
	}
	return options.wanted_count == 0;
}

// Why a job is to be done (NULL: it is not)
static const char *job_reason(const job_t *job)
{
	SDL_Time source_changed = 0;
	char path[PATH_LENGTH];
	bool newer = false;

	if (options.force)
	{
		return "again";
	}
	running_path(job, path, sizeof(path));
	if (tool_file_exists(path))
	{
		return "not finished the last time";
	}
	if (job->source[0] != '\0')
	{
		changed_at(job->source, &source_changed);
	}
	for (int m = 0; m < job->made_count; m++)
	{
		SDL_Time made = 0;

		if (!changed_at(job->made[m], &made))
		{
			return "missing";
		}
		// (its own files are of the time it was made; the atlas's list, of any plant's)
		newer = newer || (made < source_changed && strcmp(job->made[m], ATLAS_LIST) != 0);
	}
	return newer ? "its recipe is newer" : NULL;
}

// The atlas is made whenever what goes in it is (asked for or not)
static void mark_atlas(void)
{
	bool pictures = false;

	for (int i = 0; i < maker.job_count; i++)
	{
		pictures = pictures || (maker.jobs[i].state == JOB_WAITS && (maker.jobs[i].kind == KIND_PLANT || maker.jobs[i].kind == KIND_TWIG));
	}
	for (int i = 0; i < maker.job_count && pictures; i++)
	{
		job_t *job = &maker.jobs[i];

		if (job->kind == KIND_ATLAS && job->state != JOB_WAITS)
		{
			job->state = JOB_WAITS;
			maker.waiting++;
			if (options.list)
			{
				printf("%-8s %-28s its pictures are new\n", kinds[job->kind].name, job->name);
			}
		}
	}
}

static bool check_wanted(void)
{
	bool ok = true;

	for (int i = 0; i < options.wanted_count; i++)
	{
		bool found = false;

		for (int j = 0; j < maker.job_count; j++)
		{
			found = found || strcmp(options.wanted[i], maker.jobs[j].name) == 0 || strcmp(options.wanted[i], kinds[maker.jobs[j].kind].name) == 0;
		}
		if (!found)
		{
			fprintf(stderr, "make_assets: nothing is called '%s' (textures, twigs, animals, rocks, props, plants, atlas, houses, wrecks, or a name of --list)\n",
				options.wanted[i]);
			ok = false;
		}
	}
	return ok;
}

// The tools the jobs need, built?
static bool check_tools(void)
{
	bool ok = true;

	for (int i = 0; i < maker.job_count; i++)
	{
		const char *tool = maker.jobs[i].arguments[0];
		char with_ending[PATH_LENGTH * 2];
		bool told = false;

		snprintf(with_ending, sizeof(with_ending), "%s.exe", tool);
		if (maker.jobs[i].state != JOB_WAITS || tool_file_exists(tool) || tool_file_exists(with_ending))
		{
			continue;
		}
		for (int j = 0; j < i; j++)
		{
			told = told || (maker.jobs[j].state == JOB_WAITS && strcmp(maker.jobs[j].arguments[0], tool) == 0);
		}
		if (!told)
		{
			fprintf(stderr, "make_assets: %s is not built (make assets builds what is needed)\n", tool);
		}
		ok = false;
	}
	return ok;
}

// ---------------------------------------------------------------------------
// Doing it

// How many threads a tool begun now is to use: one with as many jobs as the
// CPU has threads or more, its share of them where fewer are left to run
// beside each other (a texture made alone: all of them)
static int threads_for(const job_t *job)
{
	int beside = 0;

	SDL_LockMutex(maker.mutex);
	for (int i = 0; i < maker.job_count; i++)
	{
		const job_t *other = &maker.jobs[i];

		if ((other->state == JOB_WAITS || other->state == JOB_RUNS) && kinds[other->kind].stage == kinds[job->kind].stage)
		{
			beside++;
		}
	}
	SDL_UnlockMutex(maker.mutex);
	return beside > 0 && beside < options.job_count ? options.job_count / beside : 1;
}

// The tool run to its end; what it printed in said (to be freed)
static bool run_job(const job_t *job, char **said)
{
	SDL_PropertiesID properties = SDL_CreateProperties();
	SDL_Environment *environment = NULL;
	SDL_Process *process;
	int exit_code = -1;

	SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, (void *)job->arguments);
	SDL_SetNumberProperty(properties, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
	SDL_SetBooleanProperty(properties, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
	if (!kinds[job->kind].own_threads)
	{
		char count[16];

		snprintf(count, sizeof(count), "%d", threads_for(job));
		environment = SDL_CreateEnvironment(true);
		SDL_SetEnvironmentVariable(environment, "OMP_NUM_THREADS", count, true);
		SDL_SetPointerProperty(properties, SDL_PROP_PROCESS_CREATE_ENVIRONMENT_POINTER, environment);
	}
	if (job->folder != NULL)
	{
		SDL_SetStringProperty(properties, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, job->folder);
	}
	process = SDL_CreateProcessWithProperties(properties);
	SDL_DestroyProperties(properties);
	SDL_DestroyEnvironment(environment);
	if (process == NULL)
	{
		*said = SDL_strdup(SDL_GetError());
		return false;
	}
	*said = SDL_ReadProcess(process, NULL, &exit_code);
	SDL_DestroyProcess(process);
	return exit_code == 0;
}

// A job that can begin now (NULL: none can yet, or none is left: left tells)
static job_t *next_job(bool *left)
{
	int stage = -1;

	for (int i = 0; i < maker.job_count; i++)
	{
		const job_t *job = &maker.jobs[i];

		if ((job->state == JOB_WAITS || job->state == JOB_RUNS) && (stage < 0 || kinds[job->kind].stage < stage))
		{
			stage = kinds[job->kind].stage;
		}
	}
	*left = stage >= 0;
	// (first of the kinds that go one at a time: they are the longest rows)
	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 0; i < maker.job_count; i++)
		{
			job_t *job = &maker.jobs[i];
			const kind_t *kind = &kinds[job->kind];

			if (job->state == JOB_WAITS && kind->stage == stage && (kind->most_at_once > 0) == (pass == 0)
				&& (kind->most_at_once == 0 || maker.running[job->kind] < kind->most_at_once))
			{
				return job;
			}
		}
	}
	return NULL;
}

// The last lines of what a tool said
static void print_said(const char *said)
{
	const char *start = said != NULL ? said + strlen(said) : "";
	int lines = 0;

	while (said != NULL && start > said)
	{
		if (start[-1] == '\n' && start[0] != '\0' && ++lines == OUTPUT_LINES_SHOWN)
		{
			break;
		}
		start--;
	}
	while (*start != '\0')
	{
		int length = (int)strcspn(start, "\n");

		if (length > 0)
		{
			printf("    %.*s\n", length, start);
		}
		start += length;
		start += *start == '\n' ? 1 : 0;
	}
}

static int SDLCALL work(void *unused)
{
	SDL_LockMutex(maker.mutex);
	while (true)
	{
		bool left;
		job_t *job = next_job(&left);
		char path[PATH_LENGTH];
		char *said = NULL;
		uint64_t start;
		bool ok;

		if (job == NULL)
		{
			if (!left)
			{
				break;
			}
			SDL_WaitCondition(maker.changed, maker.mutex);
			continue;
		}
		job->state = JOB_RUNS;
		maker.running[job->kind]++;
		SDL_UnlockMutex(maker.mutex);

		running_path(job, path, sizeof(path));
		SDL_SaveFile(path, "", 0);
		start = SDL_GetTicks();
		ok = run_job(job, &said);
		for (int m = 0; ok && m < job->made_count; m++)
		{
			if (!tool_file_exists(job->made[m]))
			{
				char text[PATH_LENGTH + 64];

				snprintf(text, sizeof(text), "it says it is done, but there is no %s", job->made[m]);
				SDL_free(said);
				said = SDL_strdup(text);
				ok = false;
			}
		}
		if (ok)
		{
			SDL_RemovePath(path);
		}

		SDL_LockMutex(maker.mutex);
		maker.running[job->kind]--;
		maker.finished++;
		maker.failed += ok ? 0 : 1;
		job->state = ok ? JOB_DONE : JOB_FAILED;
		printf("[%*d/%d] %-8s %-28s %6.1f s%s\n", maker.waiting > 999 ? 4 : 3, maker.finished, maker.waiting, kinds[job->kind].name, job->name,
			(double)(SDL_GetTicks() - start) / 1000.0, ok ? "" : "  FAILED");
		if (ok)
		{
			SDL_free(said);
		}
		else
		{
			job->said = said;
			print_said(said);
		}
		fflush(stdout);
		SDL_BroadcastCondition(maker.changed);
	}
	SDL_UnlockMutex(maker.mutex);
	return 0;
}

// ---------------------------------------------------------------------------
// What is still not there after all

// A name of a list, 100 or so columns a line
static void print_name(const char *name, int *column)
{
	int length = (int)strlen(name) + 1;

	if (*column + length > 100)
	{
		printf("\n");
		*column = 0;
	}
	printf("%s%s", *column == 0 ? "    " : " ", name);
	*column += length;
}

// The models data/objects.ini asks for that are not there and that nothing
// here makes
static void print_unmade(const char *ini)
{
	int column = 0;
	int count = 0;
	char section[128] = "";
	char model[128] = "";

	for (const char *line = ini; line != NULL; line = strchr(line, '\n') != NULL ? strchr(line, '\n') + 1 : NULL)
	{
		const char *next = strchr(line, '\n');

		if (line[0] == '[')
		{
			snprintf(section, sizeof(section), "%.*s", (int)strcspn(line + 1, "]\r\n"), line + 1);
			snprintf(model, sizeof(model), "%s", section);
		}
		else if (strncmp(line, "model", 5) == 0)
		{
			recipe_value(line, "model", model, sizeof(model));
		}
		// (its last line: the next begins a section, or there is none)
		if ((next == NULL || next[1] == '[' || next[1] == '\0') && section[0] != '\0' && strcmp(section, "defaults") != 0)
		{
			char pattern[160];
			char **found;
			int found_count = 0;

			model[strcspn(model, " ;\t")] = '\0';
			snprintf(pattern, sizeof(pattern), "%s.*", model);
			found = SDL_GlobDirectory("data/objects", pattern, SDL_GLOB_CASEINSENSITIVE, &found_count);
			SDL_free(found);
			if (found_count == 0)
			{
				if (count++ == 0)
				{
					printf("\ndata/objects.ini asks for models that are not in data/objects/:\n");
				}
				print_name(model, &column);
			}
			section[0] = '\0';
		}
	}
	if (count > 0)
	{
		printf("\n");
	}

}

// The pictures the plants' and the houses' recipes name that are not there
static void print_missing_pictures(void)
{
	bool told = false;

	for (int i = 0; i < maker.job_count; i++)
	{
		const job_t *job = &maker.jobs[i];
		char *text = job->kind == KIND_PLANT || job->kind == KIND_HOUSE ? SDL_LoadFile(job->source, NULL) : NULL;
		int column = 0;

		for (const char *at = text; at != NULL && *at != '\0';)
		{
			// (a comment to the end of its line; else a word)
			size_t length = *at == ';' || *at == '#' ? strcspn(at, "\n") : strcspn(at, " \t\r\n=|,;");
			char name[PATH_LENGTH];
			char under_data[PATH_LENGTH + 8];

			snprintf(name, sizeof(name), "%.*s", (int)length, at);
			snprintf(under_data, sizeof(under_data), "data/%s", name);
			if (*at != ';' && *at != '#' && length > 4 && (strcmp(name + strlen(name) - 4, ".png") == 0 || strcmp(name + strlen(name) - 4, ".jpg") == 0)
				&& !tool_file_exists(name) && !tool_file_exists(under_data))
			{
				if (!told)
				{
					printf("\nRecipes that name pictures that are not there:\n");
					told = true;
				}
				if (column == 0)
				{
					printf("  %s\n", job->source);
				}
				print_name(name, &column);
			}
			at += length > 0 ? length : 1;
		}
		if (column > 0)
		{
			printf("\n");
		}
		SDL_free(text);
	}
}

// ---------------------------------------------------------------------------

static void usage(void)
{
	fprintf(stderr, "make_assets [--list] [--force] [--jobs N] [--size N] [--rock-size N] [WHAT...]\n"
		"  WHAT: textures, twigs, animals, rocks, props, plants, atlas, houses, wrecks, or one by its name (all of them)\n"
		"  --list          what would be made, and why; nothing is done\n"
		"  --force         what is there already made again\n"
		"  --jobs N        so many tools at once\n"
		"  --size N        the textures' pixels across (2048)\n"
		"  --rock-size N   the rocks' own textures' (2048)\n");
}

static bool read_options(int argument_count, char **arguments)
{
	options.job_count = SDL_GetNumLogicalCPUCores();
	options.size = 2048;
	options.rock_size = 2048;
	for (int i = 1; i < argument_count; i++)
	{
		const char *argument = arguments[i];
		int number = i + 1 < argument_count ? atoi(arguments[i + 1]) : 0;

		if (strcmp(argument, "--list") == 0)
		{
			options.list = true;
		}
		else if (strcmp(argument, "--force") == 0)
		{
			options.force = true;
		}
		else if (strcmp(argument, "--jobs") == 0 && number >= 1)
		{
			options.job_count = number;
			i++;
		}
		else if (strcmp(argument, "--size") == 0 && number >= 128 && number <= 8192)
		{
			options.size = number;
			i++;
		}
		else if (strcmp(argument, "--rock-size") == 0 && number >= 256 && number <= 8192 && number % 4 == 0)
		{
			options.rock_size = number;
			i++;
		}
		else if (argument[0] != '-' && options.wanted_count < (int)SDL_arraysize(options.wanted))
		{
			options.wanted[options.wanted_count++] = argument;
		}
		else
		{
			usage();
			return false;
		}
	}
	options.job_count = SDL_clamp(options.job_count, 1, THREADS_MOST);
	return true;
}

int main(int argument_count, char **arguments)
{
	static const char *const folders[] = { RUNNING_FOLDER, "data/textures", "data/props/textures", "data/objects", "data/actors", "data/wrecks",
		"data/modules", "plant_plans/twigs" };
	SDL_Thread *threads[THREADS_MOST];
	const char *base = SDL_GetBasePath();
	uint64_t start = SDL_GetTicks();
	char *ini;

	if (!read_options(argument_count, arguments))
	{
		return 2;
	}
	if (!tool_file_exists("data/objects.ini") || !tool_file_exists("plant_plans"))
	{
		fprintf(stderr, "make_assets: run it from the project's top directory\n");
		return 1;
	}
	// (whole: one of the tools runs in another folder)
	snprintf(tools_folder, sizeof(tools_folder), "%s", base != NULL ? base : "tools/");
	ini = SDL_LoadFile("data/objects.ini", NULL);
	maker.jobs = SDL_calloc(JOBS_MOST, sizeof(*maker.jobs));
	if (ini == NULL || maker.jobs == NULL)
	{
		fprintf(stderr, "make_assets: %s\n", SDL_GetError());
		return 1;
	}

	add_textures();
	add_twigs();
	add_animals();
	add_rocks();
	add_props();
	add_plants(ini);
	add_atlas();
	add_houses();
	ini_wrecks(ini, NULL, add_wreck);
	if (!check_wanted())
	{
		return 2;
	}
	for (int i = 0; i < maker.job_count; i++)
	{
		job_t *job = &maker.jobs[i];
		const char *reason = job_wanted(job) ? job_reason(job) : NULL;

		job->state = reason != NULL ? JOB_WAITS : JOB_THERE;
		maker.waiting += reason != NULL ? 1 : 0;
		if (reason != NULL && options.list)
		{
			printf("%-8s %-28s %s\n", kinds[job->kind].name, job->name, reason);
		}
	}
	mark_atlas();
	printf("%d of %d to make\n", maker.waiting, maker.job_count);
	if (options.list)
	{
		return 0;
	}
	if (!check_tools())
	{
		return 1;
	}
	for (int i = 0; i < (int)SDL_arraysize(folders); i++)
	{
		if (!SDL_CreateDirectory(folders[i]))
		{
			fprintf(stderr, "make_assets: cannot make the folder %s: %s\n", folders[i], SDL_GetError());
			return 1;
		}
	}

	maker.mutex = SDL_CreateMutex();
	maker.changed = SDL_CreateCondition();
	for (int i = 0; i < options.job_count; i++)
	{
		threads[i] = SDL_CreateThread(work, "make_assets", NULL);
	}
	for (int i = 0; i < options.job_count; i++)
	{
		SDL_WaitThread(threads[i], NULL);
	}

	if (maker.waiting > 0)
	{
		printf("\n%d made in %.0f s, %d failed\n", maker.finished - maker.failed, (double)(SDL_GetTicks() - start) / 1000.0, maker.failed);
	}
	for (int i = 0; i < maker.job_count; i++)
	{
		if (maker.jobs[i].state == JOB_FAILED)
		{
			printf("  %s %s\n", kinds[maker.jobs[i].kind].name, maker.jobs[i].name);
			print_said(maker.jobs[i].said);
		}
	}
	if (options.wanted_count == 0)
	{
		print_missing_pictures();
		print_unmade(ini);
	}
	return maker.failed > 0 ? 1 : 0;
}
