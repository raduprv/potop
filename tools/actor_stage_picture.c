// The actors' stage drawn: see actor_stage_picture.h

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "actor_stage_picture.h"
#include "miniz.h"
#include "stb_image_write.h"

#define FINER 2                            // each pixel the mean of so many, both ways
#define SHADOW_CELLS 1024
#define SHADOW_METERS 3.2f                 // round the actor
#define NOTHING UINT32_MAX

typedef struct
{
	float eye[3];
	float right[3];
	float up[3];
	float forward[3];
	float scale;                           // pixels a meter at a meter off (flat: a meter)
	float middle[2];
	bool flat;
} lens_t;

static const float sun_direction[3] = { 0.42f, 0.80f, 0.43f };

// A texel's light, and light's texel (worked out once: a power a pixel is
// most of a frame's time)
static float light_of[256];
static uint8_t texel_of[4097];

static void tables_make(void)
{
	for (int k = 0; k < 256; k++)
	{
		light_of[k] = powf((float)k / 255.0f, 2.2f);
	}
	for (int k = 0; k <= 4096; k++)
	{
		// (spread by the square root: the dark ones closer together)
		float root = (float)k / 4096.0f;

		texel_of[k] = (uint8_t)(powf(root * root, 1.0f / 2.2f) * 255.0f + 0.5f);
	}
}

static float dot3(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void cross3(const float a[3], const float b[3], float out[3])
{
	out[0] = a[1] * b[2] - a[2] * b[1];
	out[1] = a[2] * b[0] - a[0] * b[2];
	out[2] = a[0] * b[1] - a[1] * b[0];
}

static void unit3(float a[3])
{
	float size = 1.0f / fmaxf(sqrtf(dot3(a, a)), 1e-9f);

	a[0] *= size;
	a[1] *= size;
	a[2] *= size;
}

static void lens_aim(lens_t *lens, const float eye[3], const float at[3], const float upright[3])
{
	for (int k = 0; k < 3; k++)
	{
		lens->eye[k] = eye[k];
		lens->forward[k] = at[k] - eye[k];
	}
	unit3(lens->forward);
	cross3(lens->forward, upright, lens->right);
	unit3(lens->right);
	cross3(lens->right, lens->forward, lens->up);
}

static bool lens_project(const lens_t *lens, const float place[3], float out[3])
{
	float to[3] = { place[0] - lens->eye[0], place[1] - lens->eye[1], place[2] - lens->eye[2] };
	float depth = dot3(to, lens->forward);
	float scale = lens->flat ? lens->scale : lens->scale / depth;

	out[0] = lens->middle[0] + dot3(to, lens->right) * scale;
	out[1] = lens->middle[1] - dot3(to, lens->up) * scale;
	out[2] = depth;
	return lens->flat || depth > 0.05f;
}

// The nearest triangle of each pixel of a part of the picture, numbered
// from first; both faces (nothing here is hollow)
static void draw_triangles(const lens_t *lens, const float (*places)[3], uint32_t vertex_count, const uint32_t *indices, uint32_t index_count, uint32_t first,
	int width, const int box[4], float *depths, uint32_t *triangles)
{
	float (*seen)[3] = malloc((size_t)vertex_count * sizeof(*seen));
	bool *ahead = malloc(vertex_count);

	if (seen == NULL || ahead == NULL)
	{
		free(seen);
		free(ahead);
		return;
	}
	for (uint32_t v = 0; v < vertex_count; v++)
	{
		ahead[v] = lens_project(lens, places[v], seen[v]);
	}
	for (uint32_t t = 0; t < index_count; t += 3)
	{
		const float *a = seen[indices[t]];
		const float *b = seen[indices[t + 1]];
		const float *c = seen[indices[t + 2]];
		float area;
		int low_x;
		int high_x;
		int low_y;
		int high_y;

		if (!ahead[indices[t]] || !ahead[indices[t + 1]] || !ahead[indices[t + 2]])
		{
			continue;
		}
		area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);
		if (fabsf(area) < 1e-9f)
		{
			continue;
		}
		low_x = (int)fmaxf(ceilf(fminf(fminf(a[0], b[0]), c[0]) - 0.5f), (float)box[0]);
		high_x = (int)fminf(floorf(fmaxf(fmaxf(a[0], b[0]), c[0]) - 0.5f), (float)(box[2] - 1));
		low_y = (int)fmaxf(ceilf(fminf(fminf(a[1], b[1]), c[1]) - 0.5f), (float)box[1]);
		high_y = (int)fminf(floorf(fmaxf(fmaxf(a[1], b[1]), c[1]) - 0.5f), (float)(box[3] - 1));
		for (int y = low_y; y <= high_y; y++)
		{
			for (int x = low_x; x <= high_x; x++)
			{
				float px = (float)x + 0.5f;
				float py = (float)y + 0.5f;
				float u = ((c[0] - b[0]) * (py - b[1]) - (px - b[0]) * (c[1] - b[1])) / area;
				float v = ((a[0] - c[0]) * (py - c[1]) - (px - c[0]) * (a[1] - c[1])) / area;
				float w = 1.0f - u - v;
				float depth;
				size_t at = (size_t)y * (size_t)width + (size_t)x;

				if (u < 0.0f || v < 0.0f || w < 0.0f)
				{
					continue;
				}
				depth = lens->flat ? u * a[2] + v * b[2] + w * c[2] : 1.0f / (u / a[2] + v / b[2] + w / c[2]);
				if (depth < depths[at])
				{
					depths[at] = depth;
					if (triangles != NULL)
					{
						triangles[at] = first + t / 3;
					}
				}
			}
		}
	}
	free(seen);
	free(ahead);
}

static void sun_lens(lens_t *lens, const float at[3])
{
	const float upright[3] = { 0.0f, 1.0f, 0.0f };
	float direction[3] = { sun_direction[0], sun_direction[1], sun_direction[2] };
	float eye[3];

	unit3(direction);
	for (int k = 0; k < 3; k++)
	{
		eye[k] = at[k] + 8.0f * direction[k];
	}
	lens_aim(lens, eye, at, upright);
	lens->flat = true;
	lens->scale = (float)SHADOW_CELLS / SHADOW_METERS;
	lens->middle[0] = lens->middle[1] = 0.5f * (float)SHADOW_CELLS;
}

static float sunlight(const lens_t *sun, const float *shadows, const float place[3])
{
	float at[3];
	float lit = 0.0f;

	lens_project(sun, place, at);
	for (int k = 0; k < 9; k++)
	{
		int x = (int)floorf(at[0]) + k % 3 - 1;
		int y = (int)floorf(at[1]) + k / 3 - 1;

		lit += x < 0 || y < 0 || x >= SHADOW_CELLS || y >= SHADOW_CELLS || at[2] < shadows[(size_t)y * SHADOW_CELLS + (size_t)x] + 0.012f ? 1.0f : 0.0f;
	}
	return lit / 9.0f;
}

// The ground's color, marked every ten centimeters and every half meter
static void ground_color(const float place[3], float pixel_meters, float out[3])
{
	float line = 0.0f;

	for (int k = 0; k < 2; k++)
	{
		float along = place[k * 2];
		float small = fabsf(along * 10.0f - floorf(along * 10.0f + 0.5f)) * 0.1f;
		float large = fabsf(along * 2.0f - floorf(along * 2.0f + 0.5f)) * 0.5f;

		line = fmaxf(line, 0.30f * fminf(fmaxf(1.0f - (small - 0.001f) / pixel_meters, 0.0f), 1.0f) * fminf(0.02f / pixel_meters, 1.0f));
		line = fmaxf(line, 0.85f * fminf(fmaxf(1.0f - (large - 0.003f) / pixel_meters, 0.0f), 1.0f));
	}
	out[0] = 0.33f * (1.0f - 0.6f * line);
	out[1] = 0.36f * (1.0f - 0.6f * line);
	out[2] = 0.27f * (1.0f - 0.6f * line);
}

static void draw_view(stage_picture_t *picture, const stage_mesh_t *mesh, const stage_ground_t *ground, const lens_t *lens, const lens_t *sun, const int box[4])
{
	int width = picture->width * FINER;
	int fine[4] = { box[0] * FINER, box[1] * FINER, box[2] * FINER, box[3] * FINER };
	uint32_t ground_triangles = ground->index_count / 3;
	float direction[3] = { sun_direction[0], sun_direction[1], sun_direction[2] };

	unit3(direction);
	for (int y = fine[1]; y < fine[3]; y++)
	{
		for (int x = fine[0]; x < fine[2]; x++)
		{
			picture->depths[(size_t)y * (size_t)width + (size_t)x] = 1e9f;
			picture->triangles[(size_t)y * (size_t)width + (size_t)x] = NOTHING;
		}
	}
	draw_triangles(lens, (const float (*)[3])ground->places, ground->vertex_count, ground->indices, ground->index_count, 0, width, fine, picture->depths,
		picture->triangles);
	draw_triangles(lens, (const float (*)[3])mesh->places, mesh->vertex_count, mesh->indices, mesh->index_count, ground_triangles, width, fine, picture->depths,
		picture->triangles);
	#pragma omp parallel for schedule(dynamic, 8)
	for (int row = box[1]; row < box[3]; row++)
	{
		for (int column = box[0]; column < box[2]; column++)
		{
			float sum[3] = { 0.0f, 0.0f, 0.0f };
			uint8_t *out = &picture->pixels[((size_t)row * (size_t)picture->width + (size_t)column) * 3];

			for (int s = 0; s < FINER * FINER; s++)
			{
				int x = column * FINER + s % FINER;
				int y = row * FINER + s / FINER;
				size_t at = (size_t)y * (size_t)width + (size_t)x;
				uint32_t triangle = picture->triangles[at];
				float across = ((float)x + 0.5f - lens->middle[0]) / lens->scale;
				float down = ((float)y + 0.5f - lens->middle[1]) / lens->scale;
				float place[3];
				float normal[3] = { 0.0f, 0.0f, 0.0f };
				float color[3] = { 0.0f, 0.0f, 0.0f };
				float light;
				float corners[3][3];
				float sides[2][3];
				float whole[3];
				float size;
				bool of_ground = triangle < ground_triangles;
				const uint32_t *corner;

				if (triangle == NOTHING)
				{
					sum[0] += 0.62f;
					sum[1] += 0.70f;
					sum[2] += 0.78f;
					continue;
				}
				for (int k = 0; k < 3; k++)
				{
					place[k] = lens->eye[k] + (lens->forward[k] + lens->right[k] * across - lens->up[k] * down) * picture->depths[at];
				}
				corner = of_ground ? &ground->indices[triangle * 3] : &mesh->indices[(triangle - ground_triangles) * 3];
				for (int c = 0; c < 3; c++)
				{
					memcpy(corners[c], of_ground ? ground->places[corner[c]] : mesh->places[corner[c]], sizeof(corners[c]));
				}
				for (int k = 0; k < 3; k++)
				{
					sides[0][k] = corners[1][k] - corners[0][k];
					sides[1][k] = corners[2][k] - corners[0][k];
				}
				cross3(sides[0], sides[1], whole);
				size = dot3(whole, whole) + 1e-20f;
				for (int c = 0; c < 3; c++)
				{
					float a[3];
					float b[3];
					float part[3];
					float share;

					for (int k = 0; k < 3; k++)
					{
						a[k] = corners[(c + 1) % 3][k] - place[k];
						b[k] = corners[(c + 2) % 3][k] - place[k];
					}
					cross3(a, b, part);
					share = fminf(fmaxf(dot3(part, whole) / size, 0.0f), 1.0f);
					for (int k = 0; k < 3; k++)
					{
						normal[k] += share * (of_ground ? ground->normals[corner[c]][k] : mesh->normals[corner[c]][k]);
						color[k] += share * light_of[of_ground ? ground->colors[corner[c]][k] : mesh->colors[corner[c]][k]];
					}
				}
				unit3(normal);
				if (of_ground && ground->colors[corner[0]][0] == 0)
				{
					ground_color(place, picture->depths[at] / lens->scale, color);
				}
				light = fmaxf(dot3(normal, direction), 0.0f);
				light = light > 0.0f ? light * sunlight(sun, picture->shadows, place) : 0.0f;
				for (int k = 0; k < 3; k++)
				{
					static const float sun_color[3] = { 1.75f, 1.65f, 1.5f };
					static const float sky[3] = { 0.42f, 0.47f, 0.55f };

					sum[k] += color[k] * (sun_color[k] * light + sky[k] * (0.65f + 0.35f * normal[1]));
				}
			}
			for (int k = 0; k < 3; k++)
			{
				out[k] = texel_of[(int)(sqrtf(fminf(sum[k] / (float)(FINER * FINER), 1.0f)) * 4096.0f)];
			}
		}
	}
}

static void aim_view(lens_t *lens, const stage_eye_t *eye, const char *view, float meters, const int box[4])
{
	const float upright[3] = { 0.0f, 1.0f, 0.0f };
	const float ahead[3] = { 0.0f, 0.0f, 1.0f };
	const float off = 6.0f;
	float yaw = eye->turning ? 0.0f : eye->yaw;
	float from[3] = { eye->at[0], eye->at[1], eye->at[2] };
	bool above = strcmp(view, "above") == 0;

	memset(lens, 0, sizeof(*lens));
	if (above)
	{
		from[1] += off;
	}
	else
	{
		// (its left side, its face, or between the two and a little above)
		float round = yaw + (strcmp(view, "front") == 0 ? 0.0f : (strcmp(view, "beside") == 0 ? 0.75f : 1.5708f));
		float high = strcmp(view, "beside") == 0 ? 2.2f : 0.35f;

		from[0] += off * sinf(round);
		from[1] += high;
		from[2] += off * cosf(round);
	}
	lens_aim(lens, from, eye->at, above ? ahead : upright);
	lens->scale = (float)((box[2] - box[0]) * FINER) / meters * off;
	lens->middle[0] = 0.5f * (float)((box[0] + box[2]) * FINER);
	lens->middle[1] = 0.5f * (float)((box[1] + box[3]) * FINER) + (above ? 0.0f : 0.06f * (float)((box[3] - box[1]) * FINER));
}

static void cast_shadows(stage_picture_t *picture, const stage_mesh_t *mesh, const stage_ground_t *ground, const stage_eye_t *eye, lens_t *sun)
{
	const int whole[4] = { 0, 0, SHADOW_CELLS, SHADOW_CELLS };

	sun_lens(sun, eye->at);
	for (size_t i = 0; i < (size_t)SHADOW_CELLS * SHADOW_CELLS; i++)
	{
		picture->shadows[i] = 1e9f;
	}
	draw_triangles(sun, (const float (*)[3])ground->places, ground->vertex_count, ground->indices, ground->index_count, 0, SHADOW_CELLS, whole, picture->shadows, NULL);
	draw_triangles(sun, (const float (*)[3])mesh->places, mesh->vertex_count, mesh->indices, mesh->index_count, 0, SHADOW_CELLS, whole, picture->shadows, NULL);
}

void stage_picture_view(stage_picture_t *picture, const stage_mesh_t *mesh, const stage_ground_t *ground, const stage_eye_t *eye, const char *view, float meters)
{
	const int box[4] = { 0, 0, picture->width, picture->height };
	lens_t sun = { 0 };
	lens_t lens;

	cast_shadows(picture, mesh, ground, eye, &sun);
	aim_view(&lens, eye, view, meters, box);
	draw_view(picture, mesh, ground, &lens, &sun, box);
}

void stage_picture_video(stage_picture_t *picture, const stage_mesh_t *mesh, const stage_ground_t *ground, const stage_eye_t *eye)
{
	static const char *const small[3] = { "front", "beside", "above" };
	int third = picture->width / 3;
	int high = picture->height * 6 / 10;
	const int box[4] = { 0, 0, picture->width, high };
	lens_t sun = { 0 };
	lens_t lens;

	cast_shadows(picture, mesh, ground, eye, &sun);
	aim_view(&lens, eye, "side", 3.0f, box);
	draw_view(picture, mesh, ground, &lens, &sun, box);
	for (int k = 0; k < 3; k++)
	{
		const int part[4] = { k * third, high + 2, k == 2 ? picture->width : (k + 1) * third - 2, picture->height };

		aim_view(&lens, eye, small[k], k == 0 ? 1.1f : 1.8f, part);
		draw_view(picture, mesh, ground, &lens, &sun, part);
	}
}

bool stage_mesh_load(stage_mesh_t *mesh, const char *path)
{
	FILE *file = fopen(path, "rb");
	actor_file_header_t header;
	uint8_t *packed = NULL;
	uint8_t *texture = NULL;
	mz_ulong size;
	bool ok = file != NULL && fread(&header, sizeof(header), 1, file) == 1 && memcmp(header.magic, ACTOR_FILE_MAGIC, 4) == 0
		&& header.version == ACTOR_FILE_VERSION;

	memset(mesh, 0, sizeof(*mesh));
	if (ok)
	{
		size = (mz_ulong)header.texture_width * header.texture_height * 4;
		mesh->vertex_count = header.vertex_count;
		mesh->index_count = header.index_count;
		mesh->source = malloc(header.vertex_count * sizeof(actor_file_vertex_t));
		mesh->indices = malloc(header.index_count * sizeof(uint32_t));
		mesh->colors = calloc(header.vertex_count, sizeof(*mesh->colors));
		mesh->places = malloc(header.vertex_count * sizeof(*mesh->places));
		mesh->normals = malloc(header.vertex_count * sizeof(*mesh->normals));
		packed = malloc((size_t)header.texture_compressed_size + 1);
		texture = malloc((size_t)size + 1);
		ok = mesh->source != NULL && mesh->indices != NULL && mesh->colors != NULL && mesh->places != NULL && mesh->normals != NULL && packed != NULL && texture != NULL;
	}
	ok = ok && fseek(file, (long)(header.bone_count * sizeof(actor_file_bone_t)), SEEK_CUR) == 0
		&& fread(mesh->source, sizeof(actor_file_vertex_t), header.vertex_count, file) == header.vertex_count
		&& fread(mesh->indices, sizeof(uint32_t), header.index_count, file) == header.index_count;
	for (uint32_t c = 0; c < header.clip_count && ok; c++)
	{
		actor_file_clip_t clip;

		ok = fread(&clip, sizeof(clip), 1, file) == 1
			&& fseek(file, (long)((size_t)clip.frame_count * header.bone_count * sizeof(actor_file_key_t)), SEEK_CUR) == 0;
	}
	ok = ok && fseek(file, (long)(header.action_count * sizeof(actor_file_action_t)), SEEK_CUR) == 0
		&& fread(packed, 1, header.texture_compressed_size, file) == header.texture_compressed_size
		&& mz_uncompress(texture, &size, packed, header.texture_compressed_size) == MZ_OK;
	for (uint32_t v = 0; v < header.vertex_count && ok; v++)
	{
		int x = (int)(mesh->source[v].uv[0] * (float)header.texture_width);
		int y = (int)(mesh->source[v].uv[1] * (float)header.texture_height);

		x = x < 0 ? 0 : (x >= (int)header.texture_width ? (int)header.texture_width - 1 : x);
		y = y < 0 ? 0 : (y >= (int)header.texture_height ? (int)header.texture_height - 1 : y);
		memcpy(mesh->colors[v], &texture[((size_t)y * header.texture_width + (size_t)x) * 4], 3);
	}
	free(packed);
	free(texture);
	if (file != NULL)
	{
		fclose(file);
	}
	return ok;
}

void stage_mesh_destroy(stage_mesh_t *mesh)
{
	free(mesh->source);
	free(mesh->indices);
	free(mesh->colors);
	free(mesh->places);
	free(mesh->normals);
	memset(mesh, 0, sizeof(*mesh));
}

bool stage_picture_create(stage_picture_t *picture, int width, int height)
{
	size_t fine = (size_t)width * (size_t)height * FINER * FINER;

	tables_make();
	picture->width = width;
	picture->height = height;
	picture->pixels = calloc((size_t)width * (size_t)height, 3);
	picture->depths = malloc(fine * sizeof(float));
	picture->triangles = malloc(fine * sizeof(uint32_t));
	picture->shadows = malloc((size_t)SHADOW_CELLS * SHADOW_CELLS * sizeof(float));
	return picture->pixels != NULL && picture->depths != NULL && picture->triangles != NULL && picture->shadows != NULL;
}

void stage_picture_destroy(stage_picture_t *picture)
{
	free(picture->pixels);
	free(picture->depths);
	free(picture->triangles);
	free(picture->shadows);
	memset(picture, 0, sizeof(*picture));
}

bool stage_sheet_create(stage_sheet_t *sheet, int frames, int columns)
{
	sheet->columns = columns;
	sheet->rows = (frames + columns - 1) / columns;
	sheet->pixels = calloc((size_t)(sheet->columns * STAGE_CELL_WIDTH) * (size_t)(sheet->rows * STAGE_CELL_HEIGHT), 3);
	return sheet->pixels != NULL;
}

void stage_sheet_put(stage_sheet_t *sheet, int frame, const stage_picture_t *picture)
{
	int left = frame % sheet->columns * STAGE_CELL_WIDTH;
	int top = frame / sheet->columns * STAGE_CELL_HEIGHT;

	// (a line's room between them)
	for (int y = 0; y < STAGE_CELL_HEIGHT - 2; y++)
	{
		memcpy(&sheet->pixels[((size_t)(top + y) * (size_t)(sheet->columns * STAGE_CELL_WIDTH) + (size_t)left) * 3],
			&picture->pixels[(size_t)y * STAGE_CELL_WIDTH * 3], (STAGE_CELL_WIDTH - 2) * 3);
	}
}

// (the engine's stb writes to memory only)
static void write_part(void *context, void *data, int size)
{
	fwrite(data, 1, (size_t)size, context);
}

bool stage_sheet_save(stage_sheet_t *sheet, const char *path)
{
	int width = sheet->columns * STAGE_CELL_WIDTH;
	FILE *file = fopen(path, "wb");
	bool ok = file != NULL && stbi_write_png_to_func(write_part, file, width, sheet->rows * STAGE_CELL_HEIGHT, 3, sheet->pixels, width * 3) != 0;

	if (file != NULL)
	{
		ok = fclose(file) == 0 && ok;
	}
	free(sheet->pixels);
	sheet->pixels = NULL;
	return ok;
}
