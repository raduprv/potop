// potop_rock, the rockator: makes a rock formation described block by block
// in a plan (rock_plans/*.rock) into an object for the game (.pobj), with
// its levels of detail: see tools/rock_grow.h for how, and for the plan's
// lines. A desktop tool: it is not part of the game and never ships with it.
//
//   potop_rock PLAN.rock [options]
//
// Options:
//   --out FILE.pobj            the object (nothing written without it, but a sheet)
//   --data DIR                 the game's data directory (data): the granite's textures are named from it
//   --style NAME               the stone's textures (granite; see potop_prop --textures)
//   --step METERS              the grid's step (0.03): finer, slower
//   --draft                    a quick look at its shape: a coarse grid (0.07), one level
//   --triangles A,B,C,D        its levels' triangles, at most (300000,100000,30000,10000)
//   --full                     as meshed, not simplified, one level
//   --sheet FILE.png           a picture of it (tools/prop_sheet.h: no graphics card)
//   --views A,B,..             the sheet's yaws (degrees; 15). 0 looks at its +z side
//   --levels A,B,..            the sheet's rows: these levels of detail (0)
//   --size WxH                 a view's size (1200x800)
//   --pitch DEGREES            how far down onto it the sheet looks (6)
//   --sun YAW                  where the sheet's sun is (degrees; -40)
//   --reference PHOTO          the photograph it is made after, beside the sheet (PNG, JPEG)
//   --quiet                    does not say how long each step took

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "prop_grow.h"
#include "prop_sheet.h"
#include "rock_grow.h"
#include "stb_image.h"

static void usage(void)
{
	fprintf(stderr, "potop_rock PLAN.rock [--out FILE.pobj] [--data DIR] [--style NAME] [--step METERS] [--draft] [--triangles A,B,C,D] [--full]\n"
		"           [--sheet FILE.png] [--views YAW,..] [--levels N,..] [--size WxH] [--pitch DEGREES] [--sun YAW] [--reference PHOTO] [--quiet]\n"
		"(see the top of tools/potop_rock.c, and tools/rock_grow.h for a plan's lines)\n");
}

// Numbers with commas between: how many (0: none, or not numbers)
static int read_list(const char *text, float *out, int most)
{
	int count = 0;

	while (*text != '\0' && count < most)
	{
		char *end;

		out[count] = strtof(text, &end);
		if (end == text || (*end != ',' && *end != '\0'))
		{
			return 0;
		}
		count++;
		text = *end == ',' ? end + 1 : end;
	}
	return count;
}

static uint8_t *load_photo(const char *path, int *width, int *height)
{
	FILE *file = fopen(path, "rb");
	uint8_t *bytes = NULL;
	uint8_t *pixels = NULL;
	long size;

	if (file == NULL)
	{
		return NULL;
	}
	if (fseek(file, 0, SEEK_END) == 0 && (size = ftell(file)) > 0 && fseek(file, 0, SEEK_SET) == 0)
	{
		bytes = malloc((size_t)size);
		if (bytes != NULL && fread(bytes, 1, (size_t)size, file) == (size_t)size)
		{
			int channels;

			pixels = stbi_load_from_memory(bytes, (int)size, width, height, &channels, 4);
		}
	}
	free(bytes);
	fclose(file);
	return pixels;
}

// The photograph at the sheet's left, its first row's height
static bool add_reference(prop_sheet_t *sheet, const char *path, int row_height)
{
	int photo_width;
	int photo_height;
	uint8_t *photo = load_photo(path, &photo_width, &photo_height);
	int width;
	uint8_t *pixels;

	if (photo == NULL)
	{
		fprintf(stderr, "potop_rock: cannot read the picture '%s'\n", path);
		return false;
	}
	width = (int)((long)photo_width * row_height / photo_height);
	pixels = malloc((size_t)(sheet->width + width) * (size_t)sheet->height * 4);
	if (pixels == NULL)
	{
		free(photo);
		return false;
	}
	for (int y = 0; y < sheet->height; y++)
	{
		uint8_t *row = pixels + (size_t)y * (size_t)(sheet->width + width) * 4;

		for (int x = 0; x < width; x++)
		{
			// (each pixel the mean of those it covers)
			int from_x = (int)((long)x * photo_width / width);
			int to_x = (int)((long)(x + 1) * photo_width / width);
			int from_y = (int)((long)y * photo_height / row_height);
			int to_y = (int)((long)(y + 1) * photo_height / row_height);
			unsigned sum[3] = { 0, 0, 0 };
			unsigned count = 0;

			for (int j = from_y; y < row_height && j < photo_height && (j < to_y || j == from_y); j++)
			{
				for (int i = from_x; i < photo_width && (i < to_x || i == from_x); i++)
				{
					for (int k = 0; k < 3; k++)
					{
						sum[k] += photo[((size_t)j * (size_t)photo_width + (size_t)i) * 4 + (size_t)k];
					}
					count++;
				}
			}
			for (int k = 0; k < 3; k++)
			{
				row[x * 4 + k] = count > 0 ? (uint8_t)(sum[k] / count) : 40;
			}
			row[x * 4 + 3] = 255;
		}
		memcpy(row + (size_t)width * 4, sheet->pixels + (size_t)y * (size_t)sheet->width * 4, (size_t)sheet->width * 4);
	}
	free(photo);
	free(sheet->pixels);
	sheet->pixels = pixels;
	sheet->width += width;
	return true;
}

int main(int argument_count, char **arguments)
{
	static rock_plan_t plan;
	rock_settings_t settings;
	rock_report_t report;
	prop_sheet_settings_t sheet_settings;
	prop_mesh_t mesh;
	const char *plan_path = NULL;
	const char *output = NULL;
	const char *data_directory = "data";
	const char *style = "granite";
	const char *sheet_path = NULL;
	const char *reference = NULL;
	float levels[ROCK_LEVELS] = { 0.0f };
	int level_count = 1;
	bool ok = true;

	rock_settings_defaults(&settings);
	settings.verbose = true;
	prop_sheet_defaults(&sheet_settings);
	sheet_settings.cell_width = 1200;
	sheet_settings.cell_height = 800;
	sheet_settings.view_count = 1;
	sheet_settings.yaws[0] = 15.0f;
	sheet_settings.pitch = 6.0f;
	sheet_settings.top_view = false;
	sheet_settings.sun_yaw = -40.0f;
	for (int i = 1; i < argument_count; i++)
	{
		const char *argument = arguments[i];
		const char *value = i + 1 < argument_count ? arguments[i + 1] : NULL;
		float numbers[PROP_SHEET_MAX_VIEWS];
		int count;

		if (strcmp(argument, "--draft") == 0)
		{
			settings.step = 0.07f;
			settings.triangles[0] = 0;
			continue;
		}
		if (strcmp(argument, "--full") == 0)
		{
			settings.triangles[0] = 0;
			continue;
		}
		if (strcmp(argument, "--quiet") == 0)
		{
			settings.verbose = false;
			continue;
		}
		if (argument[0] != '-')
		{
			plan_path = argument;
			continue;
		}
		if (value == NULL)
		{
			usage();
			return 1;
		}
		i++;
		if (strcmp(argument, "--out") == 0)
		{
			output = value;
		}
		else if (strcmp(argument, "--data") == 0)
		{
			data_directory = value;
		}
		else if (strcmp(argument, "--style") == 0)
		{
			style = value;
		}
		else if (strcmp(argument, "--sheet") == 0)
		{
			sheet_path = value;
		}
		else if (strcmp(argument, "--reference") == 0)
		{
			reference = value;
		}
		else if (strcmp(argument, "--step") == 0)
		{
			settings.step = strtof(value, NULL);
			ok = settings.step >= 0.005f && settings.step <= 0.5f;
		}
		else if (strcmp(argument, "--pitch") == 0)
		{
			sheet_settings.pitch = strtof(value, NULL);
		}
		else if (strcmp(argument, "--sun") == 0)
		{
			sheet_settings.sun_yaw = strtof(value, NULL);
		}
		else if (strcmp(argument, "--triangles") == 0)
		{
			count = read_list(value, numbers, ROCK_LEVELS);
			ok = count > 0;
			for (int k = 0; k < ROCK_LEVELS; k++)
			{
				settings.triangles[k] = k < count ? (size_t)numbers[k] : 0;
				ok = ok && (k >= count || (numbers[k] >= 100.0f && (k == 0 || numbers[k] <= numbers[k - 1])));
			}
		}
		else if (strcmp(argument, "--views") == 0)
		{
			count = read_list(value, sheet_settings.yaws, PROP_SHEET_MAX_VIEWS);
			ok = count > 0;
			sheet_settings.view_count = count;
		}
		else if (strcmp(argument, "--levels") == 0)
		{
			level_count = read_list(value, levels, ROCK_LEVELS);
			ok = level_count > 0;
		}
		else if (strcmp(argument, "--size") == 0)
		{
			int width = 0;
			int height = 0;

			ok = sscanf(value, "%dx%d", &width, &height) == 2 && width >= 64 && height >= 64 && width <= 4096 && height <= 4096;
			sheet_settings.cell_width = width;
			sheet_settings.cell_height = height;
		}
		else
		{
			usage();
			return 1;
		}
		if (!ok)
		{
			fprintf(stderr, "potop_rock: %s cannot be '%s'\n", argument, value);
			return 1;
		}
	}
	if (plan_path == NULL)
	{
		usage();
		return 1;
	}
	if (!rock_plan_load(&plan, plan_path) || !rock_grow(&plan, &settings, &mesh, &report))
	{
		fprintf(stderr, "potop_rock: %s\n", rock_last_error());
		return 1;
	}
	printf("%s: %d blocks, %zu triangles meshed, %.1f x %.1f x %.1f m, %zu vertices\n", plan_path, report.blocks, report.meshed_triangles,
		(double)(mesh.maximum[0] - mesh.minimum[0]), (double)(mesh.maximum[1] - mesh.minimum[1]), (double)(mesh.maximum[2] - mesh.minimum[2]), mesh.vertex_count);
	for (int level = 0; level < ROCK_LEVELS && report.triangles[level] > 0; level++)
	{
		printf("  level %d: %zu triangles, within %.1f cm\n", level, report.triangles[level], (double)report.errors[level] * 100.0);
	}
	printf("  %d pieces, %d floating, %zu open edges, %zu tangled edges\n", report.pieces, report.floating, report.open_edges, report.tangled_edges);
	if (sheet_path != NULL)
	{
		prop_sheet_t sheet;

		ok = prop_sheet_create(&sheet, &sheet_settings, level_count);
		for (int row = 0; ok && row < level_count; row++)
		{
			char label[96];
			int level = (int)levels[row];

			level = level < 0 ? 0 : (level >= ROCK_LEVELS ? ROCK_LEVELS - 1 : level);
			sheet_settings.level = level;
			snprintf(label, sizeof(label), "LEVEL %d  %zu TRIS", level, report.triangles[level]);
			prop_sheet_row(&sheet, &sheet_settings, row, &mesh, label);
		}
		ok = ok && (reference == NULL || add_reference(&sheet, reference, sheet_settings.cell_height));
		ok = ok && prop_sheet_save(&sheet, sheet_path);
		if (ok)
		{
			printf("%s\n", sheet_path);
			prop_sheet_destroy(&sheet);
		}
		else
		{
			fprintf(stderr, "potop_rock: cannot make the sheet '%s'\n", sheet_path);
		}
	}
	if (ok && output != NULL)
	{
		ok = prop_style_textures(style, data_directory, false, mesh.materials[0].textures) && prop_write(output, &mesh);
		if (ok)
		{
			printf("%s\n", output);
		}
		else
		{
			fprintf(stderr, "potop_rock: %s\n", prop_last_error());
		}
	}
	prop_mesh_free(&mesh);
	return ok ? 0 : 1;
}
