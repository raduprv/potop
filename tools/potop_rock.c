// potop_rock, the rockator: makes a rock formation described block by block
// in a plan (rock_plans/*.rock) into an object for the game (.pobj), with
// its levels of detail: see tools/rock_grow.h for how, and for the plan's
// lines. A desktop tool: it is not part of the game and never ships with it.
//
//   potop_rock PLAN.rock [options]
//
// Options:
//   --out FILE.pobj            the object (nothing written without it, but a sheet). A plan with parts: its textures are named
//                              by it, the objects by the parts, in the same folder
//   --data DIR                 the game's data directory (data): the granite's textures are named from it
//   --textures SIZE            its own textures, baked (2048, 4096...): NAME_color.png, NAME_normal.png and NAME_orm.png in
//                              DIR/props/textures, NAME the object's. Without it the granite is laid on it from the sides
//   --style NAME               that granite's textures (granite; see potop_prop --textures)
//   --step METERS              the grid's step (the plan's, else 0.03): finer, slower
//   --draft                    a quick look at its shape: a coarse grid (0.07), one level
//   --triangles A,B,C,D        its levels' triangles, at most (300000,100000,30000,10000)
//   --full                     as meshed, not simplified, one level
//   --sheet FILE.png           a picture of it (tools/prop_sheet.h: no graphics card)
//   --views A,B,..             the sheet's yaws (degrees; 15). 0 looks at its +z side
//   --levels A,B,..            the sheet's rows: these levels of detail (0)
//   --size WxH                 a view's size (1200x800)
//   --pitch DEGREES            how far down onto it the sheet looks (6)
//   --sun YAW                  where the sheet's sun is (degrees; -40)
//   --look FILE.png            with --textures: a picture of it with them on (tools/rock_look.h), --size big, the first of
//                              --levels; one for each of --views (FILE_1.png, FILE_2.png.. if there are several)
//   --eye X,Y,Z --at X,Y,Z     where the look is from, and at what (meters; else the whole rock, by the view)
//   --gray                     the look without its color: its normal map alone
//   --bare                     nor its normal map: the mesh
//   --reference PHOTO          the photograph it is made after, beside the sheet (PNG, JPEG)
//   --quiet                    does not say how long each step took

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "mesh_order.h"
#include "prop_grow.h"
#include "prop_sheet.h"
#include "rock_grow.h"
#include "rock_look.h"
#include "rock_net.h"
#include "stb_image.h"
#include "stb_image_write.h"

static void usage(void)
{
	fprintf(stderr, "potop_rock PLAN.rock [--out FILE.pobj] [--data DIR] [--style NAME] [--step METERS] [--draft] [--triangles A,B,C,D] [--full]\n"
		"           [--sheet FILE.png] [--views YAW,..] [--levels N,..] [--size WxH] [--pitch DEGREES] [--sun YAW] [--reference PHOTO] [--quiet]\n"
		"           [--textures SIZE] [--look FILE.png] [--eye X,Y,Z] [--at X,Y,Z] [--gray] [--bare]\n"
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

static void write_bytes(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, context);
}

// Three pictures beside the others, and into their material; of: what of
// the object they are ("": all of it)
static bool save_pictures(uint8_t *const pictures[3], const int sizes[3], const char *of, const char *output, const char *data_directory, prop_material_t *material)
{
	static const char *const kinds[3] = { "color", "normal", "orm" };
	const char *name = strrchr(output, '/');
	const char *end;

	name = name != NULL ? name + 1 : output;
	end = strrchr(name, '.');
	for (int t = 0; t < 3; t++)
	{
		char path[PROP_PATH_LENGTH + 256];
		FILE *file;

		snprintf(material->textures[t], sizeof(material->textures[t]), "props/textures/%.*s%s_%s.png", end != NULL ? (int)(end - name) : (int)strlen(name), name, of, kinds[t]);
		snprintf(path, sizeof(path), "%s/%s", data_directory, material->textures[t]);
		file = fopen(path, "wb");
		if (file == NULL || stbi_write_png_to_func(write_bytes, file, sizes[t], sizes[t], 4, pictures[t], sizes[t] * 4) == 0)
		{
			fprintf(stderr, "potop_rock: cannot write '%s'\n", path);
			if (file != NULL)
			{
				fclose(file);
			}
			return false;
		}
		fclose(file);
		printf("%s\n", path);
	}
	return true;
}

static bool save_textures(const rock_textures_t *textures, const char *output, const char *data_directory, prop_mesh_t *mesh)
{
	uint8_t *const pictures[3] = { textures->color, textures->normal, textures->orm };
	bool ok = save_pictures(pictures, (const int[3]){ textures->slow_size, textures->size, textures->slow_size }, "", output, data_directory, &mesh->materials[0]);
	int which = 0;

	for (int m = 1; m < mesh->material_count && ok; m++)
	{
		if (mesh->materials[m].cut_out)
		{
			const rock_net_picture_t *net = &textures->nets[which++];
			uint8_t *const cut[3] = { net->color, net->normal, net->orm };

			ok = save_pictures(cut, (const int[3]){ net->size, net->size, net->size }, which == 1 ? "_net" : "_net_far", output, data_directory, &mesh->materials[m]);
		}
	}
	return ok;
}

// One of a plan's parts, out of the mesh of them all: the triangles nearest
// its things, its middle moved to where an object's is
static bool take_part(const rock_plan_t *plan, int which, const prop_mesh_t *all, prop_mesh_t *part)
{
	const rock_part_t *own = &plan->parts[which];
	uint32_t *numbers = malloc(all->vertex_count * sizeof(*numbers));

	*part = *all;
	part->vertices = malloc(all->vertex_count * sizeof(*part->vertices));
	part->indices = malloc(all->index_count * sizeof(*part->indices));
	part->vertex_count = 0;
	part->index_count = 0;
	part->material_count = 0;
	if (numbers == NULL || part->vertices == NULL || part->indices == NULL)
	{
		free(numbers);
		prop_mesh_free(part);
		return false;
	}
	part->vertex_capacity = all->vertex_count;
	part->index_capacity = all->index_count;
	memset(numbers, 0xFF, all->vertex_count * sizeof(*numbers));
	for (int k = 0; k < 3; k++)
	{
		part->minimum[k] = INFINITY;
		part->maximum[k] = -INFINITY;
	}
	for (int m = 0; m < all->material_count; m++)
	{
		const prop_material_t *source = &all->materials[m];
		prop_material_t *material = &part->materials[part->material_count];
		size_t first = source->first_index;

		*material = *source;
		material->first_index = part->index_count;
		for (int level = 0; level < ROCK_LEVELS; level++)
		{
			size_t count = level == 0 ? source->own_index_count : source->lod_index_count[level - 1];
			size_t before = part->index_count;

			for (size_t i = first; i + 2 < first + count; i += 3)
			{
				float middle[2] = { 0.0f, 0.0f };
				int of;

				for (int k = 0; k < 3; k++)
				{
					middle[0] += all->vertices[all->indices[i + (size_t)k]].position[0] / 3.0f;
					middle[1] += all->vertices[all->indices[i + (size_t)k]].position[2] / 3.0f;
				}
				of = rock_part_at(plan, middle[0], middle[1]);
				for (int k = 0; k < 3 && of == which; k++)
				{
					uint32_t vertex = all->indices[i + (size_t)k];

					if (numbers[vertex] == 0xFFFFFFFFu)
					{
						object_file_vertex_t *copy = &part->vertices[part->vertex_count];

						numbers[vertex] = (uint32_t)part->vertex_count++;
						*copy = all->vertices[vertex];
						copy->position[0] -= own->at[0] * plan->scale;
						copy->position[2] -= own->at[1] * plan->scale;
						for (int c = 0; c < 3; c++)
						{
							part->minimum[c] = fminf(part->minimum[c], copy->position[c]);
							part->maximum[c] = fmaxf(part->maximum[c], copy->position[c]);
						}
					}
					part->indices[part->index_count++] = numbers[vertex];
				}
			}
			first += count;
			if (level == 0)
			{
				material->own_index_count = part->index_count - before;
			}
			else
			{
				material->lod_index_count[level - 1] = part->index_count - before;
			}
			if (m == 0 && count > 0 && part->index_count == before)
			{
				free(numbers);
				prop_mesh_free(part);
				fprintf(stderr, "potop_rock: nothing is left of part '%s' at level %d\n", own->name, level);
				return false;
			}
		}
		if (material->cut_out && part->index_count > material->first_index)
		{
			// (its meshes' levels, not the rest's)
			memcpy(part->lod_errors, (const float[3]){ NET_ERRORS }, sizeof(part->lod_errors));
		}
		// (the others: not every part has them)
		part->material_count += part->index_count > material->first_index ? 1 : 0;
	}
	free(numbers);
	return mesh_order(part);
}

// Every part an object of its own, beside where the whole would be
static bool write_parts(const rock_plan_t *plan, const prop_mesh_t *all, const char *output)
{
	const char *slash = strrchr(output, '/');

	for (int p = 0; p < plan->part_count; p++)
	{
		char path[PROP_PATH_LENGTH + 80];
		prop_mesh_t part;
		bool ok;

		if (!take_part(plan, p, all, &part))
		{
			return false;
		}
		snprintf(path, sizeof(path), "%.*s%s.pobj", slash != NULL ? (int)(slash - output) + 1 : 0, output, plan->parts[p].name);
		ok = prop_write(path, &part);
		if (ok)
		{
			printf("%s: %zu, %zu, %zu, %zu triangles, %.1f x %.1f x %.1f m\n", path, prop_mesh_triangles(&part, 0), prop_mesh_triangles(&part, 1), prop_mesh_triangles(&part, 2), prop_mesh_triangles(&part, 3), (double)(part.maximum[0] - part.minimum[0]),
				(double)(part.maximum[1] - part.minimum[1]), (double)(part.maximum[2] - part.minimum[2]));
		}
		prop_mesh_free(&part);
		if (!ok)
		{
			return false;
		}
	}
	return true;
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
	mesh_order_measure_t measured[2][ROCK_LEVELS] = { 0 };
	rock_report_t report;
	prop_sheet_settings_t sheet_settings;
	prop_mesh_t mesh;
	rock_textures_t textures;
	rock_look_t look = { .view_degrees = 45.0f, .sun_height = 38.0f };
	const char *look_path = NULL;
	bool eye_given = false;
	bool step_given = false;
	bool triangles_given = false;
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
			step_given = true;
			triangles_given = true;
			settings.triangles[0] = 0;
			continue;
		}
		if (strcmp(argument, "--full") == 0)
		{
			triangles_given = true;
			settings.triangles[0] = 0;
			continue;
		}
		if (strcmp(argument, "--gray") == 0 || strcmp(argument, "--bare") == 0)
		{
			look.gray = look.gray || argument[2] == 'g';
			look.bare = look.bare || argument[2] == 'b';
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
		else if (strcmp(argument, "--look") == 0)
		{
			look_path = value;
		}
		else if (strcmp(argument, "--eye") == 0)
		{
			ok = read_list(value, look.eye, 3) == 3;
			eye_given = ok;
		}
		else if (strcmp(argument, "--at") == 0)
		{
			ok = read_list(value, look.at, 3) == 3;
		}
		else if (strcmp(argument, "--textures") == 0)
		{
			settings.texture_size = atoi(value);
			ok = settings.texture_size >= 256 && settings.texture_size <= 8192 && settings.texture_size % 4 == 0;
		}
		else if (strcmp(argument, "--reference") == 0)
		{
			reference = value;
		}
		else if (strcmp(argument, "--step") == 0)
		{
			settings.step = strtof(value, NULL);
			step_given = true;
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
			triangles_given = true;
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
	ok = rock_plan_load(&plan, plan_path);
	if (ok && plan.step > 0.0f && !step_given)
	{
		settings.step = plan.step;
	}
	for (int k = 0; ok && plan.triangles[0] > 0.0f && !triangles_given && k < ROCK_LEVELS; k++)
	{
		settings.triangles[k] = (size_t)plan.triangles[k];
	}
	if (!ok || !rock_grow(&plan, &settings, &mesh, &textures, &report))
	{
		fprintf(stderr, "potop_rock: %s\n", rock_last_error());
		return 1;
	}
	// (last: its textures are laid out, no vertex is split any more)
	for (int pass = 0; pass < 2; pass++)
	{
		for (int level = 0; level < ROCK_LEVELS; level++)
		{
			mesh_order_measure(&mesh, 0, level, &measured[pass][level]);
		}
		if (pass == 0 && !mesh_order(&mesh))
		{
			fprintf(stderr, "potop_rock: out of memory to order its triangles\n");
			prop_mesh_free(&mesh);
			rock_textures_free(&textures);
			return 1;
		}
	}
	printf("%s: %d blocks, %zu triangles meshed, %.1f x %.1f x %.1f m, %zu vertices\n", plan_path, report.blocks, report.meshed_triangles,
		(double)(mesh.maximum[0] - mesh.minimum[0]), (double)(mesh.maximum[1] - mesh.minimum[1]), (double)(mesh.maximum[2] - mesh.minimum[2]), mesh.vertex_count);
	for (int level = 0; level < ROCK_LEVELS && report.triangles[level] > 0; level++)
	{
		const mesh_order_measure_t *old = &measured[0][level];
		const mesh_order_measure_t *now = &measured[1][level];
		double triangles = now->triangles > 0 ? (double)now->triangles : 1.0;

		printf("  level %d: %zu triangles, within %.1f cm; %zu vertices, %.2f a triangle (%.2f unsplit), worked out %.2f a triangle (%.2f before it was ordered)\n",
			level, report.triangles[level], (double)report.errors[level] * 100.0, now->vertices, (double)now->vertices / triangles,
			(double)now->places / triangles, (double)now->misses / triangles, (double)old->misses / triangles);
	}
	printf("  %d pieces, %d floating, %zu open edges, %zu tangled edges\n", report.pieces, report.floating, report.open_edges, report.tangled_edges);
	if (textures.size > 0)
	{
		printf("  %d charts on %d x %d, %.0f texels a meter, %.0f%% used\n", textures.charts, textures.size, textures.size, (double)textures.texels_per_meter,
			(double)textures.used * 100.0);
	}
	if (look_path != NULL && textures.size > 0)
	{
		look.width = sheet_settings.cell_width;
		look.height = sheet_settings.cell_height;
		look.sun_yaw = sheet_settings.sun_yaw;
		look.level = (int)levels[0] < 0 ? 0 : (int)levels[0];
		for (int v = 0; ok && v < (eye_given ? 1 : sheet_settings.view_count); v++)
		{
			char path[PROP_PATH_LENGTH * 2];
			const char *end = strrchr(look_path, '.');
			int stem = end != NULL ? (int)(end - look_path) : (int)strlen(look_path);

			snprintf(path, sizeof(path), "%s", look_path);
			if (!eye_given)
			{
				// (as far off as shows all of it)
				float yaw = sheet_settings.yaws[v] * 0.017453293f;
				float seen = tanf(look.view_degrees * 0.5f * 0.017453293f);
				float wide = 0.5f * (fabsf(cosf(yaw)) * (mesh.maximum[0] - mesh.minimum[0]) + fabsf(sinf(yaw)) * (mesh.maximum[2] - mesh.minimum[2]));
				float deep = 0.5f * (fabsf(sinf(yaw)) * (mesh.maximum[0] - mesh.minimum[0]) + fabsf(cosf(yaw)) * (mesh.maximum[2] - mesh.minimum[2]));
				float away = deep + 1.08f * fmaxf(wide * (float)look.height / (float)look.width, 0.5f * mesh.maximum[1]) / seen;

				look.at[0] = 0.5f * (mesh.minimum[0] + mesh.maximum[0]);
				look.at[1] = mesh.maximum[1] * 0.47f;
				look.at[2] = 0.5f * (mesh.minimum[2] + mesh.maximum[2]);
				look.eye[0] = look.at[0] + sinf(yaw) * away;
				look.eye[1] = 1.8f;
				look.eye[2] = look.at[2] + cosf(yaw) * away;
				if (sheet_settings.view_count > 1)
				{
					snprintf(path, sizeof(path), "%.*s_%d%s", stem, look_path, v + 1, look_path + stem);
				}
			}
			ok = rock_look(&look, &mesh, &textures, path);
			printf("%s\n", ok ? path : "potop_rock: cannot make the look");
		}
	}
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
		ok = (textures.size > 0 ? save_textures(&textures, output, data_directory, &mesh)
			: prop_style_textures(style, data_directory, false, mesh.materials[0].textures)) && (plan.part_count > 0 ? write_parts(&plan, &mesh, output) : prop_write(output, &mesh));
		if (ok && plan.part_count == 0)
		{
			printf("%s\n", output);
		}
		else if (!ok)
		{
			fprintf(stderr, "potop_rock: %s\n", prop_last_error());
		}
	}
	prop_mesh_free(&mesh);
	rock_textures_free(&textures);
	return ok ? 0 : 1;
}
