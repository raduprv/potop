// The actors' stage drawn: see actor_stage_picture.h

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "actor_fur.h"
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

// A texture's texel, blended with those round it, at a level
static void texture_sample(const stage_mesh_t *mesh, float level, float u, float v, float out[4])
{
	int k = (int)fminf(fmaxf(level + 0.5f, 0.0f), (float)(mesh->texture_levels - 1));
	int width = mesh->texture_width >> k;
	int height = mesh->texture_height >> k;
	float x = u * (float)width - 0.5f;
	float y = v * (float)height - 0.5f;
	int left = (int)floorf(x);
	int top = (int)floorf(y);

	out[0] = out[1] = out[2] = out[3] = 0.0f;
	for (int c = 0; c < 4; c++)
	{
		int i = left + (c & 1);
		int j = top + (c >> 1);
		float share = ((c & 1) ? x - (float)left : 1.0f - x + (float)left) * ((c >> 1) ? y - (float)top : 1.0f - y + (float)top);
		const uint8_t *texel;

		i = i < 0 ? 0 : (i >= width ? width - 1 : i);
		j = j < 0 ? 0 : (j >= height ? height - 1 : j);
		texel = &mesh->texture[k][((size_t)j * (size_t)width + (size_t)i) * 4];
		for (int m = 0; m < 4; m++)
		{
			out[m] += share * (float)texel[m] / 255.0f;
		}
	}
}

// The strands at a point of the skin as it stands (object.frag's fur_strands)
static void strands_at(const stage_mesh_t *mesh, const float root[3], const float normal[3], float out[3])
{
	float facing[3] = { fabsf(normal[0]), fabsf(normal[1]), fabsf(normal[2]) };
	int across = facing[0] >= facing[1] && facing[0] >= facing[2] ? 2 : 0;
	int along = facing[0] >= facing[1] && facing[0] >= facing[2] ? 1 : (facing[1] >= facing[2] ? 2 : 1);
	int x = (int)floorf(root[across] / ACTOR_FUR_TILE_METERS * (float)ACTOR_FUR_TEXELS) & (ACTOR_FUR_TEXELS - 1);
	int y = (int)floorf(root[along] / ACTOR_FUR_TILE_METERS * (float)ACTOR_FUR_TEXELS) & (ACTOR_FUR_TEXELS - 1);
	const uint8_t *texel = &mesh->strands[(y * ACTOR_FUR_TEXELS + x) * 4];

	for (int k = 0; k < 3; k++)
	{
		out[k] = (float)texel[k] / 255.0f;
	}
}

// A vertex as far up its fur (actor_fur.vert)
static void lift_vertex(const stage_mesh_t *mesh, uint32_t v, float height, float out[3])
{
	const float *fur = mesh->fur != NULL ? mesh->fur[v] : NULL;
	float length = fur != NULL ? fmaxf(fur[3], 0.0f) : 0.0f;
	float lean = fur != NULL ? fminf(sqrtf(dot3(fur, fur)), 0.98f) : 0.0f;
	float up = sqrtf(1.0f - lean * lean) * height * length;
	float along = height * sqrtf(height) * length;

	for (int k = 0; k < 3; k++)
	{
		out[k] = mesh->places[v][k] + mesh->normals[v][k] * up + (fur != NULL ? mesh->combed[v][k] * along : 0.0f);
	}
}

// Its shells from the outermost in, its skin, its tufts: the nearest at each
// pixel, holes and all
static void draw_animal(const lens_t *lens, const stage_mesh_t *mesh, uint32_t first, int width, const int box[4], int shells, float *depths, uint32_t *triangles,
	uint8_t *layers)
{
	float (*seen)[3] = malloc((size_t)mesh->vertex_count * sizeof(*seen));

	for (int layer = shells; seen != NULL && layer >= 0; layer--)
	{
		float height = shells > 0 ? (float)layer / (float)shells : 0.0f;
		uint32_t index_count = layer == 0 ? mesh->index_count : mesh->skin_index_count;

		#pragma omp parallel for schedule(static)
		for (uint32_t v = 0; v < mesh->vertex_count; v++)
		{
			float place[3];

			lift_vertex(mesh, v, height, place);
			lens_project(lens, place, seen[v]);
		}
		for (uint32_t t = 0; t < index_count; t += 3)
		{
			const uint32_t *corner = &mesh->indices[t];
			const float *a = seen[corner[0]];
			const float *b = seen[corner[1]];
			const float *c = seen[corner[2]];
			bool tuft = t >= mesh->skin_index_count;
			float area = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]);

			// (skins from outside alone; bare ones have no shells)
			if (fabsf(area) < 1e-9f || (!tuft && area > 0.0f)
				|| (layer > 0 && mesh->fur[corner[0]][3] <= 0.0005f && mesh->fur[corner[1]][3] <= 0.0005f && mesh->fur[corner[2]][3] <= 0.0005f))
			{
				continue;
			}
			for (int y = (int)fmaxf(ceilf(fminf(fminf(a[1], b[1]), c[1]) - 0.5f), (float)box[1]);
				y <= (int)fminf(floorf(fmaxf(fmaxf(a[1], b[1]), c[1]) - 0.5f), (float)(box[3] - 1)); y++)
			{
				for (int x = (int)fmaxf(ceilf(fminf(fminf(a[0], b[0]), c[0]) - 0.5f), (float)box[0]);
					x <= (int)fminf(floorf(fmaxf(fmaxf(a[0], b[0]), c[0]) - 0.5f), (float)(box[2] - 1)); x++)
				{
					float px = (float)x + 0.5f;
					float py = (float)y + 0.5f;
					float w[3];
					float depth;
					size_t at = (size_t)y * (size_t)width + (size_t)x;

					w[0] = ((c[0] - b[0]) * (py - b[1]) - (px - b[0]) * (c[1] - b[1])) / area;
					w[1] = ((a[0] - c[0]) * (py - c[1]) - (px - c[0]) * (a[1] - c[1])) / area;
					w[2] = 1.0f - w[0] - w[1];
					if (w[0] < 0.0f || w[1] < 0.0f || w[2] < 0.0f)
					{
						continue;
					}
					depth = lens->flat ? w[0] * a[2] + w[1] * b[2] + w[2] * c[2] : 1.0f / (w[0] / a[2] + w[1] / b[2] + w[2] / c[2]);
					if (depth >= depths[at])
					{
						continue;
					}
					if (layer > 0)
					{
						float root[3];
						float normal[3];
						float strands[3];

						for (int k = 0; k < 3; k++)
						{
							root[k] = 0.0f;
							normal[k] = 0.0f;
							for (int m = 0; m < 3; m++)
							{
								root[k] += w[m] * mesh->source[corner[m]].position[k];
								normal[k] += w[m] * mesh->source[corner[m]].normal[k];
							}
						}
						strands_at(mesh, root, normal, strands);
						if (strands[0] < height)
						{
							continue;
						}
					}
					else if (tuft)
					{
						float texel[4];
						float u = 0.0f;
						float v = 0.0f;
						float level = fmaxf(log2f(900.0f * depth / lens->scale * (lens->flat ? 1.0f / depth : 1.0f)), 0.0f);

						for (int m = 0; m < 3; m++)
						{
							u += w[m] * mesh->source[corner[m]].uv[0];
							v += w[m] * mesh->source[corner[m]].uv[1];
						}
						// (tufts' texels are some eight a millimeter: their level by that)
						texture_sample(mesh, level + 3.0f > 5.0f ? 5.0f : level, u, v, texel);
						if (texel[3] * (1.0f + 0.25f * level) < 0.5f)
						{
							continue;
						}
					}
					depths[at] = depth;
					if (triangles != NULL)
					{
						triangles[at] = first + t / 3;
						layers[at] = (uint8_t)layer;
					}
				}
			}
		}
	}
	free(seen);
}

static void sun_lens(lens_t *lens, const float at[3], float meters)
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
	lens->scale = (float)SHADOW_CELLS / meters;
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

static const float sun_color[3] = { 1.75f, 1.65f, 1.5f };
static const float sky_color[3] = { 0.42f, 0.47f, 0.55f };

// The animal's fur, skin, tufts and eyes lit (object.frag, with FUR)
static void shade_animal(const stage_mesh_t *mesh, const stage_picture_t *picture, const lens_t *lens, const lens_t *sun, const float place[3], const float normal[3],
	const float combed[3], const float root[3], const float own[3], const float uv[2], float length, float height, bool tuft, float depth, const float direction[3],
	float sum[3])
{
	float texel[4];
	float strands[3];
	float furry = tuft ? 0.0f : fminf(fmaxf((length - 0.0005f) / 0.0025f, 0.0f), 1.0f);
	bool shelled = picture->shells > 0;
	float shade = 1.0f;
	float gloss = tuft ? 0.0f : fminf(fmaxf(-length, 0.0f), 1.0f);
	float facing = dot3(normal, direction);
	float diffuse;
	float shadowed;
	float view[3];
	float half[3];
	float level = log2f(fmaxf(1200.0f * depth / lens->scale, 1.0f));

	texture_sample(mesh, tuft ? fminf(level, 3.0f) : level, uv[0], uv[1], texel);
	strands_at(mesh, root, own, strands);
	diffuse = tuft ? fmaxf(facing * 0.6f + 0.4f, 0.0f) : fmaxf(facing, 0.0f) * (1.0f - furry) + fmaxf(facing * 0.7f + 0.3f, 0.0f) * furry;
	shadowed = sunlight(sun, picture->shadows, (const float[3]){ place[0] + normal[0] * 0.02f, place[1] + normal[1] * 0.02f, place[2] + normal[2] * 0.02f });
	if (furry > 0.0f)
	{
		shade = 1.0f + ((shelled ? 0.30f + 0.82f * sqrtf(height) : 0.86f) - 1.0f) * furry;
	}
	for (int k = 0; k < 3; k++)
	{
		view[k] = lens->eye[k] - place[k];
	}
	unit3(view);
	for (int k = 0; k < 3; k++)
	{
		half[k] = view[k] + direction[k];
	}
	unit3(half);
	for (int k = 0; k < 3; k++)
	{
		float albedo = powf(texel[k], 2.2f);
		float lit;

		if (furry > 0.0f && shelled)
		{
			albedo *= 1.0f + ((0.72f + 0.56f * strands[1]) * (0.84f + 0.32f * strands[2]) - 1.0f) * furry;
		}
		lit = albedo * (sun_color[k] * diffuse * shadowed * (0.5f + 0.5f * shade) + sky_color[k] * (0.65f + 0.35f * normal[1]) * shade);
		if (furry > 0.0f && shelled)
		{
			float along[3];
			float hair_half;
			float shine;
			float through;

			for (int m = 0; m < 3; m++)
			{
				along[m] = normal[m] * 0.6f + combed[m] * 1.5f * sqrtf(height);
			}
			unit3(along);
			hair_half = dot3(along, half);
			shine = powf(sqrtf(fmaxf(1.0f - hair_half * hair_half, 0.0f)), 24.0f) * fmaxf(facing + 0.25f, 0.0f);
			through = powf(fmaxf(-dot3(view, direction), 0.0f), 3.0f) * powf(1.0f - fabsf(dot3(normal, view)), 2.0f);
			lit += (albedo * 0.7f + 0.02f) * sun_color[k] * shadowed * height * furry * (0.22f * shine + 0.9f * through);
		}
		if (gloss > 0.01f)
		{
			float rim = 0.04f + 0.6f * powf(1.0f - fmaxf(dot3(normal, view), 0.0f), 5.0f);
			float spot = powf(fmaxf(dot3(normal, half), 0.0f), 20.0f + 380.0f * gloss);

			lit += gloss * (sky_color[k] * rim * 1.5f + sun_color[k] * shadowed * spot * (0.15f + 1.45f * gloss));
		}
		sum[k] += lit;
	}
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
	draw_animal(lens, mesh, ground_triangles, width, fine, picture->shells, picture->depths, picture->triangles, picture->layers);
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
				float height;
				float uv[2] = { 0.0f, 0.0f };
				float root[3] = { 0.0f, 0.0f, 0.0f };
				float own[3] = { 0.0f, 0.0f, 0.0f };
				float hair[3] = { 0.0f, 0.0f, 0.0f };
				float length = 0.0f;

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
				height = of_ground || picture->shells == 0 ? 0.0f : (float)picture->layers[at] / (float)picture->shells;
				for (int c = 0; c < 3; c++)
				{
					if (of_ground)
					{
						memcpy(corners[c], ground->places[corner[c]], sizeof(corners[c]));
					}
					else
					{
						lift_vertex(mesh, corner[c], height, corners[c]);
					}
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
						if (of_ground)
						{
							color[k] += share * light_of[ground->colors[corner[c]][k]];
						}
						else
						{
							root[k] += share * mesh->source[corner[c]].position[k];
							own[k] += share * mesh->source[corner[c]].normal[k];
							hair[k] += share * mesh->combed[corner[c]][k];
						}
					}
					if (!of_ground)
					{
						uv[0] += share * mesh->source[corner[c]].uv[0];
						uv[1] += share * mesh->source[corner[c]].uv[1];
						length += share * mesh->fur[corner[c]][3];
					}
				}
				unit3(normal);
				if (!of_ground)
				{
					shade_animal(mesh, picture, lens, sun, place, normal, hair, root, own, uv, length, height, (triangle - ground_triangles) * 3 >= mesh->skin_index_count,
						picture->depths[at], direction, sum);
					continue;
				}
				if (of_ground && ground->colors[corner[0]][0] == 0)
				{
					ground_color(place, picture->depths[at] / lens->scale, color);
				}
				light = fmaxf(dot3(normal, direction), 0.0f);
				light = light > 0.0f ? light * sunlight(sun, picture->shadows, place) : 0.0f;
				for (int k = 0; k < 3; k++)
				{
					sum[k] += color[k] * (sun_color[k] * light + sky_color[k] * (0.65f + 0.35f * normal[1]));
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
		float degrees;

		if (sscanf(view, "%f,%f", &degrees, &high) == 2)
		{
			round = yaw + degrees * 0.017453293f;
		}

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

	sun_lens(sun, eye->at, eye->shadow_meters > 0.0f ? eye->shadow_meters : SHADOW_METERS);
	for (size_t i = 0; i < (size_t)SHADOW_CELLS * SHADOW_CELLS; i++)
	{
		picture->shadows[i] = 1e9f;
	}
	draw_triangles(sun, (const float (*)[3])ground->places, ground->vertex_count, ground->indices, ground->index_count, 0, SHADOW_CELLS, whole, picture->shadows, NULL);
	draw_animal(sun, mesh, 0, SHADOW_CELLS, whole, 0, picture->shadows, NULL, NULL);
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
		mesh->places = malloc(header.vertex_count * sizeof(*mesh->places));
		mesh->normals = malloc(header.vertex_count * sizeof(*mesh->normals));
		packed = malloc((size_t)header.texture_compressed_size + 1);
		texture = malloc((size_t)size + 1);
		ok = mesh->source != NULL && mesh->indices != NULL && mesh->places != NULL && mesh->normals != NULL && packed != NULL && texture != NULL;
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
	mesh->texture_width = (int)header.texture_width;
	mesh->texture_height = (int)header.texture_height;
	mesh->skin_index_count = (header.extra_flags & ACTOR_FILE_HAS_FUR) != 0 ? header.fur_index_count : header.index_count;
	if (ok)
	{
		long maps = (long)header.normal_compressed_size + (long)header.orm_compressed_size + (long)header.emissive_compressed_size
			+ ((header.extra_flags & ACTOR_FILE_HAS_TANGENTS) != 0 ? (long)(16u * header.vertex_count) : 0);

		mesh->fur = calloc(header.vertex_count, sizeof(*mesh->fur));
		mesh->combed = calloc(header.vertex_count, sizeof(*mesh->combed));
		mesh->strands = malloc((size_t)ACTOR_FUR_TEXELS * ACTOR_FUR_TEXELS * 4);
		mesh->texture[0] = texture;
		mesh->texture_levels = 1;
		ok = mesh->fur != NULL && mesh->combed != NULL && mesh->strands != NULL;
		if (ok && (header.extra_flags & ACTOR_FILE_HAS_FUR) != 0)
		{
			ok = fseek(file, maps, SEEK_CUR) == 0 && fread(mesh->fur, sizeof(*mesh->fur), header.vertex_count, file) == header.vertex_count;
		}
		texture = NULL;
	}
	if (ok)
	{
		actor_fur_strands(mesh->strands);
	}
	while (ok && mesh->texture_levels < 12 && (mesh->texture_width >> mesh->texture_levels) > 0 && (mesh->texture_height >> mesh->texture_levels) > 0)
	{
		int wide = mesh->texture_width >> mesh->texture_levels;
		int high = mesh->texture_height >> mesh->texture_levels;
		const uint8_t *from = mesh->texture[mesh->texture_levels - 1];
		uint8_t *to = malloc((size_t)wide * (size_t)high * 4);

		if (to == NULL)
		{
			break;
		}
		for (int y = 0; y < high; y++)
		{
			for (int x = 0; x < wide; x++)
			{
				for (int k = 0; k < 4; k++)
				{
					const uint8_t *corner = from + ((size_t)(y * 2) * (size_t)(wide * 2) + (size_t)(x * 2)) * 4 + k;

					to[((size_t)y * (size_t)wide + (size_t)x) * 4 + (size_t)k] = (uint8_t)((corner[0] + corner[4] + corner[(size_t)wide * 8] + corner[(size_t)wide * 8 + 4] + 2) / 4);
				}
			}
		}
		mesh->texture[mesh->texture_levels++] = to;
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
	free(mesh->fur);
	free(mesh->combed);
	free(mesh->strands);
	for (int k = 0; k < mesh->texture_levels; k++)
	{
		free(mesh->texture[k]);
	}
	free(mesh->places);
	free(mesh->normals);
	memset(mesh, 0, sizeof(*mesh));
}

bool stage_picture_create(stage_picture_t *picture, int width, int height, int shells)
{
	size_t fine = (size_t)width * (size_t)height * FINER * FINER;

	tables_make();
	picture->width = width;
	picture->height = height;
	picture->shells = shells;
	picture->layers = calloc(fine, 1);
	picture->pixels = calloc((size_t)width * (size_t)height, 3);
	picture->depths = malloc(fine * sizeof(float));
	picture->triangles = malloc(fine * sizeof(uint32_t));
	picture->shadows = malloc((size_t)SHADOW_CELLS * SHADOW_CELLS * sizeof(float));
	return picture->layers != NULL && picture->pixels != NULL && picture->depths != NULL && picture->triangles != NULL && picture->shadows != NULL;
}

void stage_picture_destroy(stage_picture_t *picture)
{
	free(picture->pixels);
	free(picture->depths);
	free(picture->triangles);
	free(picture->layers);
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

static bool write_png(const char *path, int width, int height, const uint8_t *pixels)
{
	FILE *file = fopen(path, "wb");
	bool ok = file != NULL && stbi_write_png_to_func(write_part, file, width, height, 3, pixels, width * 3) != 0;

	if (file != NULL)
	{
		ok = fclose(file) == 0 && ok;
	}
	return ok;
}

bool stage_picture_save(const stage_picture_t *picture, const char *path)
{
	return write_png(path, picture->width, picture->height, picture->pixels);
}

bool stage_sheet_save(stage_sheet_t *sheet, const char *path)
{
	bool ok = write_png(path, sheet->columns * STAGE_CELL_WIDTH, sheet->rows * STAGE_CELL_HEIGHT, sheet->pixels);

	free(sheet->pixels);
	sheet->pixels = NULL;
	return ok;
}
