// Prop sheet: see prop_sheet.h. A deferred software rasterizer: each
// view's triangles are drawn (at twice its size, for smooth edges) into
// buffers of depth and of what is under each pixel (its normal, where it
// is, its weathering); a shadow map from the sun the same way; then each
// pixel is lit, outlines drawn where the depth jumps, and the whole
// shrunk into the picture.

#include "prop_sheet.h"

#include <float.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "stb_image_write.h"

#define SHEET_PI 3.14159265358979f
#define SUPERSAMPLE 2
#define SHADOW_SIZE 1024
#define FIELD_OF_VIEW_DEGREES 35.0f

#define FONT_FIRST_CHARACTER 32
#define FONT_GLYPH_COUNT 64
#define FONT_GLYPH_WIDTH 5
#define FONT_GLYPH_HEIGHT 7

// What a pixel shows (the deferred buffers)
enum
{
	SURFACE_NOTHING = 0,
	SURFACE_PROP,
	SURFACE_GROUND
};

typedef struct
{
	float normal[3];
	float world[3];
	float sky;                             // open to the sky (0..1)
	float crevice;                         // in a crevice, a hollow (0..1)
	float edge;                            // on an edge (0..1)
	uint8_t surface;
	uint8_t wire;                          // by one of its triangle's edges (POTOP_SHEET_WIRE)
} surface_sample_t;

typedef struct
{
	int width;
	int height;
	float *depth;                          // along the view; FLT_MAX: nothing
	surface_sample_t *samples;
} raster_t;

// A camera: where from, its axes, its projection (perspective or not)
typedef struct
{
	float eye[3];
	float right[3];
	float up[3];
	float forward[3];
	bool orthographic;
	float scale_x;                         // pixels per unit at depth 1 (perspective) or per meter (orthographic)
	float scale_y;
	float center_x;
	float center_y;
} camera_t;

// A corner as drawn: on the screen, its depth, what it carries
typedef struct
{
	float x;
	float y;
	float depth;
	float attributes[9];                   // normal, world, sky, crevice, edge
} raster_corner_t;

// The classic 5 x 7 dot matrix letters, space to underscore; a row a
// byte, the leftmost dot its bit 4 (side_projects/damage/soft_render.c's)
static const uint8_t font_glyphs[FONT_GLYPH_COUNT][FONT_GLYPH_HEIGHT] =
{
	{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}, // space
	{0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}, // !
	{0x0A, 0x0A, 0x0A, 0x00, 0x00, 0x00, 0x00}, // "
	{0x0A, 0x0A, 0x1F, 0x0A, 0x1F, 0x0A, 0x0A}, // #
	{0x04, 0x0F, 0x14, 0x0E, 0x05, 0x1E, 0x04}, // $
	{0x18, 0x19, 0x02, 0x04, 0x08, 0x13, 0x03}, // %
	{0x0C, 0x12, 0x14, 0x08, 0x15, 0x12, 0x0D}, // &
	{0x0C, 0x04, 0x08, 0x00, 0x00, 0x00, 0x00}, // '
	{0x02, 0x04, 0x08, 0x08, 0x08, 0x04, 0x02}, // (
	{0x08, 0x04, 0x02, 0x02, 0x02, 0x04, 0x08}, // )
	{0x00, 0x04, 0x15, 0x0E, 0x15, 0x04, 0x00}, // *
	{0x00, 0x04, 0x04, 0x1F, 0x04, 0x04, 0x00}, // +
	{0x00, 0x00, 0x00, 0x00, 0x0C, 0x04, 0x08}, // ,
	{0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}, // -
	{0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}, // .
	{0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}, // /
	{0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}, // 0
	{0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}, // 1
	{0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}, // 2
	{0x1F, 0x02, 0x04, 0x02, 0x01, 0x11, 0x0E}, // 3
	{0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}, // 4
	{0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}, // 5
	{0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}, // 6
	{0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}, // 7
	{0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}, // 8
	{0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}, // 9
	{0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x0C, 0x00}, // :
	{0x00, 0x0C, 0x0C, 0x00, 0x0C, 0x04, 0x08}, // ;
	{0x02, 0x04, 0x08, 0x10, 0x08, 0x04, 0x02}, // <
	{0x00, 0x00, 0x1F, 0x00, 0x1F, 0x00, 0x00}, // =
	{0x08, 0x04, 0x02, 0x01, 0x02, 0x04, 0x08}, // >
	{0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04}, // ?
	{0x0E, 0x11, 0x01, 0x0D, 0x15, 0x15, 0x0E}, // @
	{0x0E, 0x11, 0x11, 0x11, 0x1F, 0x11, 0x11}, // A
	{0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}, // B
	{0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}, // C
	{0x1C, 0x12, 0x11, 0x11, 0x11, 0x12, 0x1C}, // D
	{0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}, // E
	{0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}, // F
	{0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}, // G
	{0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}, // H
	{0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}, // I
	{0x07, 0x02, 0x02, 0x02, 0x02, 0x12, 0x0C}, // J
	{0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}, // K
	{0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}, // L
	{0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}, // M
	{0x11, 0x11, 0x19, 0x15, 0x13, 0x11, 0x11}, // N
	{0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // O
	{0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}, // P
	{0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}, // Q
	{0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}, // R
	{0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}, // S
	{0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}, // T
	{0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}, // U
	{0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}, // V
	{0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}, // W
	{0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}, // X
	{0x11, 0x11, 0x11, 0x0A, 0x04, 0x04, 0x04}, // Y
	{0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}, // Z
	{0x0E, 0x08, 0x08, 0x08, 0x08, 0x08, 0x0E}, // [
	{0x00, 0x10, 0x08, 0x04, 0x02, 0x01, 0x00}, // backslash
	{0x0E, 0x02, 0x02, 0x02, 0x02, 0x02, 0x0E}, // ]
	{0x04, 0x0A, 0x11, 0x00, 0x00, 0x00, 0x00}, // ^
	{0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}, // _
};

static float dot3(const float a[3], const float b[3])
{
	return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static void normalize3(float v[3])
{
	float length = sqrtf(dot3(v, v));

	if (length > 1e-12f)
	{
		v[0] /= length;
		v[1] /= length;
		v[2] /= length;
	}
}

static void cross3(const float a[3], const float b[3], float out[3])
{
	float x = a[1] * b[2] - a[2] * b[1];
	float y = a[2] * b[0] - a[0] * b[2];
	float z = a[0] * b[1] - a[1] * b[0];

	out[0] = x;
	out[1] = y;
	out[2] = z;
}

static float clamp01(float value)
{
	return value < 0.0f ? 0.0f : (value > 1.0f ? 1.0f : value);
}

void prop_sheet_defaults(prop_sheet_settings_t *settings)
{
	memset(settings, 0, sizeof(*settings));
	settings->cell_width = 480;
	settings->cell_height = 360;
	settings->view_count = 3;
	settings->yaws[0] = 30.0f;
	settings->yaws[1] = 150.0f;
	settings->yaws[2] = 270.0f;
	settings->pitch = 15.0f;
	settings->top_view = true;
	settings->level = 0;
	settings->sun_yaw = 60.0f;
	settings->sun_height = 40.0f;
}

static int columns_of(const prop_sheet_settings_t *settings)
{
	int views = settings->view_count < 1 ? 1 : (settings->view_count > PROP_SHEET_MAX_VIEWS ? PROP_SHEET_MAX_VIEWS : settings->view_count);

	return views + (settings->top_view ? 1 : 0);
}

bool prop_sheet_create(prop_sheet_t *sheet, const prop_sheet_settings_t *settings, int rows)
{
	sheet->width = settings->cell_width * columns_of(settings);
	sheet->height = settings->cell_height * (rows < 1 ? 1 : rows);
	sheet->pixels = calloc((size_t)sheet->width * (size_t)sheet->height, 4);
	return sheet->pixels != NULL;
}

void prop_sheet_destroy(prop_sheet_t *sheet)
{
	free(sheet->pixels);
	sheet->pixels = NULL;
}

// (stb writes to memory only here: engine/stb_implementation.c)
static void write_to_file(void *context, void *data, int size)
{
	FILE **file = context;

	if (*file != NULL && fwrite(data, 1, (size_t)size, *file) != (size_t)size)
	{
		fclose(*file);
		*file = NULL;
	}
}

bool prop_sheet_save(const prop_sheet_t *sheet, const char *path)
{
	FILE *file = fopen(path, "wb");
	bool ok;

	if (file == NULL)
	{
		return false;
	}
	ok = stbi_write_png_to_func(write_to_file, &file, sheet->width, sheet->height, 4, sheet->pixels, sheet->width * 4) != 0;
	if (file == NULL)
	{
		return false;
	}
	return fclose(file) == 0 && ok;
}

static bool raster_create(raster_t *raster, int width, int height)
{
	raster->width = width;
	raster->height = height;
	raster->depth = malloc((size_t)width * (size_t)height * sizeof(float));
	raster->samples = malloc((size_t)width * (size_t)height * sizeof(surface_sample_t));
	if (raster->depth == NULL || raster->samples == NULL)
	{
		free(raster->depth);
		free(raster->samples);
		return false;
	}
	for (size_t i = 0; i < (size_t)width * (size_t)height; i++)
	{
		raster->depth[i] = FLT_MAX;
		raster->samples[i].surface = SURFACE_NOTHING;
	}
	return true;
}

static void raster_destroy(raster_t *raster)
{
	free(raster->depth);
	free(raster->samples);
}

// The camera's axes from where it looks from and at (up: +y, or +z
// looking straight down)
static void camera_aim(camera_t *camera, const float eye[3], const float target[3])
{
	float world_up[3] = { 0.0f, 1.0f, 0.0f };

	memcpy(camera->eye, eye, sizeof(camera->eye));
	for (int k = 0; k < 3; k++)
	{
		camera->forward[k] = target[k] - eye[k];
	}
	normalize3(camera->forward);
	if (fabsf(camera->forward[1]) > 0.999f)
	{
		world_up[1] = 0.0f;
		world_up[2] = -1.0f;
	}
	cross3(camera->forward, world_up, camera->right);
	normalize3(camera->right);
	cross3(camera->right, camera->forward, camera->up);
}

// A world point on the camera's screen: pixels (y down) and depth
static bool camera_project(const camera_t *camera, const float point[3], float *x, float *y, float *depth)
{
	float relative[3] = { point[0] - camera->eye[0], point[1] - camera->eye[1], point[2] - camera->eye[2] };
	float along = dot3(relative, camera->forward);
	float across = dot3(relative, camera->right);
	float upward = dot3(relative, camera->up);

	*depth = along;
	if (camera->orthographic)
	{
		*x = camera->center_x + across * camera->scale_x;
		*y = camera->center_y - upward * camera->scale_y;
		return true;
	}
	if (along < 0.01f)
	{
		return false;
	}
	*x = camera->center_x + across / along * camera->scale_x;
	*y = camera->center_y - upward / along * camera->scale_y;
	return true;
}

// A triangle into the raster: depth tested, its attributes interpolated
// (perspective correct); with samples NULL only the depth (the shadow map)
static void raster_triangle(raster_t *raster, const raster_corner_t corners[3], bool perspective, uint8_t surface)
{
	float min_x = fminf(corners[0].x, fminf(corners[1].x, corners[2].x));
	float max_x = fmaxf(corners[0].x, fmaxf(corners[1].x, corners[2].x));
	float min_y = fminf(corners[0].y, fminf(corners[1].y, corners[2].y));
	float max_y = fmaxf(corners[0].y, fmaxf(corners[1].y, corners[2].y));
	float area = (corners[1].x - corners[0].x) * (corners[2].y - corners[0].y) - (corners[2].x - corners[0].x) * (corners[1].y - corners[0].y);
	int x_start;
	int x_end;
	int y_start;
	int y_end;
	float inverse[3];

	if (fabsf(area) < 1e-9f)
	{
		return;
	}
	x_start = (int)fmaxf(floorf(min_x), 0.0f);
	x_end = (int)fminf(ceilf(max_x), (float)(raster->width - 1));
	y_start = (int)fmaxf(floorf(min_y), 0.0f);
	y_end = (int)fminf(ceilf(max_y), (float)(raster->height - 1));
	for (int k = 0; k < 3; k++)
	{
		inverse[k] = perspective ? 1.0f / corners[k].depth : 1.0f;
	}
	for (int y = y_start; y <= y_end; y++)
	{
		float sample_y = (float)y + 0.5f;

		for (int x = x_start; x <= x_end; x++)
		{
			float sample_x = (float)x + 0.5f;
			// Barycentric weights (either winding)
			float w0 = ((corners[1].x - sample_x) * (corners[2].y - sample_y) - (corners[2].x - sample_x) * (corners[1].y - sample_y)) / area;
			float w1 = ((corners[2].x - sample_x) * (corners[0].y - sample_y) - (corners[0].x - sample_x) * (corners[2].y - sample_y)) / area;
			float w2 = 1.0f - w0 - w1;
			float weights[3];
			float sum;
			float depth;
			size_t pixel;

			if (w0 < 0.0f || w1 < 0.0f || w2 < 0.0f)
			{
				continue;
			}
			weights[0] = w0 * inverse[0];
			weights[1] = w1 * inverse[1];
			weights[2] = w2 * inverse[2];
			sum = weights[0] + weights[1] + weights[2];
			depth = perspective ? 1.0f / sum : w0 * corners[0].depth + w1 * corners[1].depth + w2 * corners[2].depth;
			pixel = (size_t)y * (size_t)raster->width + (size_t)x;
			if (depth >= raster->depth[pixel])
			{
				continue;
			}
			raster->depth[pixel] = depth;
			if (raster->samples != NULL)
			{
				surface_sample_t *sample = &raster->samples[pixel];
				float values[9];

				for (int a = 0; a < 9; a++)
				{
					values[a] = (weights[0] * corners[0].attributes[a] + weights[1] * corners[1].attributes[a]
						+ weights[2] * corners[2].attributes[a]) / sum;
				}
				memcpy(sample->normal, values, sizeof(sample->normal));
				normalize3(sample->normal);
				memcpy(sample->world, values + 3, sizeof(sample->world));
				sample->sky = values[6];
				sample->crevice = values[7];
				sample->edge = values[8];
				sample->surface = surface;
				// (how near its triangle's edges, in pixels: each weight
				// over the height across to its corner)
				{
					float lengths[3] = { hypotf(corners[2].x - corners[1].x, corners[2].y - corners[1].y),
						hypotf(corners[0].x - corners[2].x, corners[0].y - corners[2].y), hypotf(corners[1].x - corners[0].x, corners[1].y - corners[0].y) };
					float nearest = fminf(fminf(w0 * fabsf(area) / fmaxf(lengths[0], 1e-6f), w1 * fabsf(area) / fmaxf(lengths[1], 1e-6f)),
						w2 * fabsf(area) / fmaxf(lengths[2], 1e-6f));

					sample->wire = nearest < 0.5f * (float)SUPERSAMPLE ? 1 : 0;
				}
			}
		}
	}
}

// The mesh's triangles at a level (each material's range for it)
typedef void (*triangle_visitor_t)(void *context, const object_file_vertex_t *a, const object_file_vertex_t *b, const object_file_vertex_t *c,
	bool weathered);

static void visit_triangles(const prop_mesh_t *mesh, int level, triangle_visitor_t visit, void *context)
{
	for (int m = 0; m < mesh->material_count; m++)
	{
		const prop_material_t *material = &mesh->materials[m];
		size_t first = material->first_index;
		size_t count = material->own_index_count;

		if (level > 0 && level <= 3 && material->lod_index_count[0] > 0)
		{
			first += material->own_index_count;
			for (int l = 0; l < level - 1; l++)
			{
				first += material->lod_index_count[l];
			}
			count = material->lod_index_count[level - 1];
		}
		for (size_t i = 0; i + 2 < count; i += 3)
		{
			visit(context, &mesh->vertices[mesh->indices[first + i]], &mesh->vertices[mesh->indices[first + i + 1]],
				&mesh->vertices[mesh->indices[first + i + 2]], material->triplanar);
		}
	}
}

typedef struct
{
	raster_t *raster;
	const camera_t *camera;
} draw_context_t;

static void corner_from_vertex(raster_corner_t *corner, const object_file_vertex_t *vertex, bool weathered)
{
	memcpy(corner->attributes, vertex->normal, 3 * sizeof(float));
	memcpy(corner->attributes + 3, vertex->position, 3 * sizeof(float));
	// (a triplanar material's tangent is its weathering: crevice, edge, sky)
	corner->attributes[6] = weathered ? vertex->tangent[2] : 1.0f;
	corner->attributes[7] = weathered ? vertex->tangent[0] : 0.0f;
	corner->attributes[8] = weathered ? vertex->tangent[1] : 0.0f;
}

static void draw_visit(void *context, const object_file_vertex_t *a, const object_file_vertex_t *b, const object_file_vertex_t *c, bool weathered)
{
	draw_context_t *draw = context;
	const object_file_vertex_t *vertices[3] = { a, b, c };
	raster_corner_t corners[3];

	for (int k = 0; k < 3; k++)
	{
		if (!camera_project(draw->camera, vertices[k]->position, &corners[k].x, &corners[k].y, &corners[k].depth))
		{
			return;
		}
		corner_from_vertex(&corners[k], vertices[k], weathered);
	}
	// (POTOP_SHEET_CULL: back faces left out, as the game does)
	if (draw->raster->samples != NULL && getenv("POTOP_SHEET_CULL") != NULL
		&& (corners[1].x - corners[0].x) * (corners[2].y - corners[0].y) - (corners[2].x - corners[0].x) * (corners[1].y - corners[0].y) > 0.0f)
	{
		return;
	}
	raster_triangle(draw->raster, corners, !draw->camera->orthographic, draw->raster->samples != NULL ? SURFACE_PROP : SURFACE_NOTHING);
}

// The ground: a square at y 0 around the prop, in tiles (a tile with a
// corner behind the eye is left out, not the whole square)
static void draw_ground(raster_t *raster, const camera_t *camera, const float center[3], float half_size)
{
	const int tiles = 24;
	float tile = half_size * 2.0f / (float)tiles;

	for (int tz = 0; tz < tiles; tz++)
	{
		for (int tx = 0; tx < tiles; tx++)
		{
			float x0 = center[0] - half_size + (float)tx * tile;
			float z0 = center[2] - half_size + (float)tz * tile;
			float square[4][3] = {
				{ x0, 0.0f, z0 },
				{ x0 + tile, 0.0f, z0 },
				{ x0 + tile, 0.0f, z0 + tile },
				{ x0, 0.0f, z0 + tile },
			};
			static const int triangles[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };

			for (int t = 0; t < 2; t++)
			{
				raster_corner_t corners[3];
				bool seen = true;

				for (int k = 0; k < 3; k++)
				{
					const float *point = square[triangles[t][k]];

					seen = seen && camera_project(camera, point, &corners[k].x, &corners[k].y, &corners[k].depth);
					corners[k].attributes[0] = 0.0f;
					corners[k].attributes[1] = 1.0f;
					corners[k].attributes[2] = 0.0f;
					memcpy(corners[k].attributes + 3, point, 3 * sizeof(float));
					corners[k].attributes[6] = 1.0f;
					corners[k].attributes[7] = 0.0f;
					corners[k].attributes[8] = 0.0f;
				}
				if (seen)
				{
					raster_triangle(raster, corners, !camera->orthographic, SURFACE_GROUND);
				}
			}
		}
	}
}

// How lit by the sun a point is (0: in shadow), from the shadow map (3 x 3
// samples, softened)
static float sun_light(const raster_t *shadow_map, const camera_t *sun, const float world[3], const float normal[3], float texel_meters)
{
	float offset[3];
	float x;
	float y;
	float depth;
	float lit = 0.0f;

	// (moved out along its normal a little: no acne)
	for (int k = 0; k < 3; k++)
	{
		offset[k] = world[k] + normal[k] * texel_meters * 1.5f;
	}
	camera_project(sun, offset, &x, &y, &depth);
	for (int dy = -1; dy <= 1; dy++)
	{
		for (int dx = -1; dx <= 1; dx++)
		{
			int sx = (int)floorf(x) + dx;
			int sy = (int)floorf(y) + dy;

			if (sx < 0 || sy < 0 || sx >= shadow_map->width || sy >= shadow_map->height
				|| depth <= shadow_map->depth[(size_t)sy * (size_t)shadow_map->width + (size_t)sx] + texel_meters * 1.5f)
			{
				lit += 1.0f;
			}
		}
	}
	return lit / 9.0f;
}

static void shade(const surface_sample_t *sample, const raster_t *shadow_map, const camera_t *sun, float texel_meters, const float view[3],
	int pixel_y, int height, float color[3])
{
	static const float sky_color[3] = { 0.58f, 0.66f, 0.78f };
	static const float sun_color[3] = { 1.0f, 0.94f, 0.84f };
	float normal[3];
	float albedo[3];
	float facing_sun;
	float sunlit;
	float ambient;

	if (sample->surface == SURFACE_NOTHING)
	{
		float t = (float)pixel_y / (float)height;

		color[0] = 0.62f + 0.2f * t;
		color[1] = 0.70f + 0.16f * t;
		color[2] = 0.82f + 0.1f * t;
		return;
	}
	memcpy(normal, sample->normal, sizeof(normal));
	// (seen from behind: its other side)
	if (dot3(normal, view) > 0.0f)
	{
		normal[0] = -normal[0];
		normal[1] = -normal[1];
		normal[2] = -normal[2];
	}
	if (sample->surface == SURFACE_GROUND)
	{
		int cell_x = (int)floorf(sample->world[0]);
		int cell_z = (int)floorf(sample->world[2]);
		float shade_of = ((cell_x + cell_z) & 1) != 0 ? 0.40f : 0.46f;

		albedo[0] = shade_of * 0.95f;
		albedo[1] = shade_of * 0.92f;
		albedo[2] = shade_of * 0.82f;
	}
	else
	{
		albedo[0] = 0.50f;
		albedo[1] = 0.48f;
		albedo[2] = 0.45f;
	}
	facing_sun = fmaxf(dot3(normal, sun->forward) * -1.0f, 0.0f);
	sunlit = facing_sun > 0.0f ? sun_light(shadow_map, sun, sample->world, normal, texel_meters) : 0.0f;
	ambient = (0.3f + 0.7f * sample->sky) * (0.55f + 0.45f * (0.5f + 0.5f * normal[1]));
	for (int k = 0; k < 3; k++)
	{
		float light = sky_color[k] * ambient * 0.6f + sun_color[k] * facing_sun * sunlit * 0.95f;

		color[k] = albedo[k] * light * (1.0f - 0.45f * sample->crevice) + 0.04f * sample->edge;
	}
}

static uint8_t to_byte(float linear)
{
	// (a rough sRGB)
	return (uint8_t)(powf(clamp01(linear), 1.0f / 2.2f) * 255.0f + 0.5f);
}

static void text(prop_sheet_t *sheet, int x, int y, int scale, uint32_t color, const char *string)
{
	int pen_x = x;

	for (const char *character = string; *character != '\0'; character++)
	{
		int code = (unsigned char)*character;

		if (code >= 'a' && code <= 'z')
		{
			code -= 'a' - 'A';
		}
		if (code < FONT_FIRST_CHARACTER || code >= FONT_FIRST_CHARACTER + FONT_GLYPH_COUNT)
		{
			code = '?';
		}
		for (int row = 0; row < FONT_GLYPH_HEIGHT; row++)
		{
			uint8_t dots = font_glyphs[code - FONT_FIRST_CHARACTER][row];

			for (int column = 0; column < FONT_GLYPH_WIDTH; column++)
			{
				if ((dots & (1 << (FONT_GLYPH_WIDTH - 1 - column))) == 0)
				{
					continue;
				}
				for (int fill_y = y + row * scale; fill_y < y + (row + 1) * scale; fill_y++)
				{
					for (int fill_x = pen_x + column * scale; fill_x < pen_x + (column + 1) * scale; fill_x++)
					{
						uint8_t *pixel;

						if (fill_x < 0 || fill_y < 0 || fill_x >= sheet->width || fill_y >= sheet->height)
						{
							continue;
						}
						pixel = &sheet->pixels[((size_t)fill_y * (size_t)sheet->width + (size_t)fill_x) * 4];
						pixel[0] = (uint8_t)(color >> 16);
						pixel[1] = (uint8_t)(color >> 8);
						pixel[2] = (uint8_t)color;
						pixel[3] = 255;
					}
				}
			}
		}
		pen_x += (FONT_GLYPH_WIDTH + 1) * scale;
	}
}

// One view of the mesh into its cell
static void render_view(prop_sheet_t *sheet, const prop_sheet_settings_t *settings, int cell_x, int cell_y, const prop_mesh_t *mesh,
	bool from_above, float yaw_degrees, const raster_t *shadow_map, const camera_t *sun, float texel_meters, const float center[3],
	float radius)
{
	int width = settings->cell_width * SUPERSAMPLE;
	int height = settings->cell_height * SUPERSAMPLE;
	raster_t raster;
	camera_t camera;
	draw_context_t draw;
	float *colors;

	if (!raster_create(&raster, width, height))
	{
		return;
	}
	colors = malloc((size_t)width * (size_t)height * 3 * sizeof(float));
	if (colors == NULL)
	{
		raster_destroy(&raster);
		return;
	}
	memset(&camera, 0, sizeof(camera));
	// (POTOP_SHEET_AT="x,y,z": looked at that much off its middle, to look
	// close at something with POTOP_SHEET_ZOOM)
	float look[3] = { center[0], center[1], center[2] };

	if (getenv("POTOP_SHEET_AT") != NULL)
	{
		float off[3] = { 0.0f, 0.0f, 0.0f };

		if (sscanf(getenv("POTOP_SHEET_AT"), "%f,%f,%f", &off[0], &off[1], &off[2]) == 3)
		{
			look[0] += off[0];
			look[1] += off[1];
			look[2] += off[2];
		}
	}
	{
		float yaw = yaw_degrees * SHEET_PI / 180.0f;
		float pitch = (from_above ? 89.9f : settings->pitch) * SHEET_PI / 180.0f;
		float half_view = FIELD_OF_VIEW_DEGREES * 0.5f * SHEET_PI / 180.0f;
		float aspect = (float)width / (float)height;
		// (far enough that its bounding sphere fits, either way across)
		// (its bounding sphere is loose round a rock: a little closer)
		float distance = radius / sinf(fminf(half_view, atanf(tanf(half_view) * aspect))) * 0.75f
			* (getenv("POTOP_SHEET_ZOOM") != NULL ? 1.0f / fmaxf(strtof(getenv("POTOP_SHEET_ZOOM"), NULL), 0.1f) : 1.0f);
		float eye[3] = {
			look[0] + sinf(yaw) * cosf(pitch) * distance,
			look[1] + sinf(pitch) * distance,
			look[2] + cosf(yaw) * cosf(pitch) * distance,
		};

		camera_aim(&camera, eye, look);
		camera.scale_y = (float)height * 0.5f / tanf(half_view);
		camera.scale_x = camera.scale_y;
		camera.center_x = (float)width * 0.5f;
		camera.center_y = (float)height * 0.5f;
	}
	draw.raster = &raster;
	draw.camera = &camera;
	draw_ground(&raster, &camera, center, radius * 12.0f);
	visit_triangles(mesh, settings->level, draw_visit, &draw);
	// Lit
	for (int y = 0; y < height; y++)
	{
		for (int x = 0; x < width; x++)
		{
			size_t pixel = (size_t)y * (size_t)width + (size_t)x;
			const surface_sample_t *sample = &raster.samples[pixel];
			float view[3] = { 0.0f, 0.0f, 0.0f };

			if (sample->surface != SURFACE_NOTHING)
			{
				for (int k = 0; k < 3; k++)
				{
					view[k] = sample->world[k] - camera.eye[k];
				}
			}
			shade(sample, shadow_map, sun, texel_meters, view, y, height, &colors[pixel * 3]);
		}
	}
	// Outlines where the depth jumps (its silhouette, ledges' lips): darker
	for (int y = 1; y < height - 1; y++)
	{
		for (int x = 1; x < width - 1; x++)
		{
			size_t pixel = (size_t)y * (size_t)width + (size_t)x;
			float depth = raster.depth[pixel];
			float most = 0.0f;
			size_t neighbors[4] = { pixel - 1, pixel + 1, pixel - (size_t)width, pixel + (size_t)width };

			if (raster.samples[pixel].surface != SURFACE_PROP)
			{
				continue;
			}
			for (int n = 0; n < 4; n++)
			{
				float other = raster.depth[neighbors[n]];

				most = fmaxf(most, other == FLT_MAX ? 1.0f : (other - depth) / depth);
			}
			if (most > 0.02f)
			{
				float darken = 1.0f - 0.6f * clamp01((most - 0.02f) * 25.0f);

				for (int k = 0; k < 3; k++)
				{
					colors[pixel * 3 + k] *= darken;
				}
			}
		}
	}
	// Its triangles' edges drawn over it (POTOP_SHEET_WIRE)
	if (getenv("POTOP_SHEET_WIRE") != NULL)
	{
		for (size_t pixel = 0; pixel < (size_t)width * (size_t)height; pixel++)
		{
			if (raster.samples[pixel].surface == SURFACE_PROP && raster.samples[pixel].wire)
			{
				for (int k = 0; k < 3; k++)
				{
					colors[pixel * 3 + k] *= 0.15f;
				}
			}
		}
	}
	// Shrunk into the cell
	for (int y = 0; y < settings->cell_height; y++)
	{
		for (int x = 0; x < settings->cell_width; x++)
		{
			float sum[3] = { 0.0f, 0.0f, 0.0f };
			uint8_t *out = &sheet->pixels[((size_t)(cell_y + y) * (size_t)sheet->width + (size_t)(cell_x + x)) * 4];

			for (int sy = 0; sy < SUPERSAMPLE; sy++)
			{
				for (int sx = 0; sx < SUPERSAMPLE; sx++)
				{
					size_t pixel = (size_t)(y * SUPERSAMPLE + sy) * (size_t)width + (size_t)(x * SUPERSAMPLE + sx);

					for (int k = 0; k < 3; k++)
					{
						sum[k] += colors[pixel * 3 + k];
					}
				}
			}
			for (int k = 0; k < 3; k++)
			{
				out[k] = to_byte(sum[k] / (float)(SUPERSAMPLE * SUPERSAMPLE));
			}
			out[3] = 255;
		}
	}
	// (a thin line between cells)
	for (int y = 0; y < settings->cell_height; y++)
	{
		uint8_t *out = &sheet->pixels[((size_t)(cell_y + y) * (size_t)sheet->width + (size_t)cell_x) * 4];

		out[0] = out[1] = out[2] = 40;
	}
	for (int x = 0; x < settings->cell_width; x++)
	{
		uint8_t *out = &sheet->pixels[((size_t)cell_y * (size_t)sheet->width + (size_t)(cell_x + x)) * 4];

		out[0] = out[1] = out[2] = 40;
	}
	{
		char label[32];

		snprintf(label, sizeof(label), from_above ? "TOP" : "%.0f", yaw_degrees);
		text(sheet, cell_x + settings->cell_width - (int)strlen(label) * 12 - 6, cell_y + settings->cell_height - 20, 2, 0x202020, label);
	}
	free(colors);
	raster_destroy(&raster);
}

void prop_sheet_row(prop_sheet_t *sheet, const prop_sheet_settings_t *settings, int row, const prop_mesh_t *mesh, const char *label)
{
	float center[3];
	float radius = 0.0f;
	raster_t shadow_map;
	camera_t sun;
	float texel_meters;
	int column = 0;
	int views = settings->view_count < 1 ? 1 : (settings->view_count > PROP_SHEET_MAX_VIEWS ? PROP_SHEET_MAX_VIEWS : settings->view_count);

	// Its bounds (the vertices': every level's)
	{
		float low[3] = { FLT_MAX, FLT_MAX, FLT_MAX };
		float high[3] = { -FLT_MAX, -FLT_MAX, -FLT_MAX };

		for (size_t v = 0; v < mesh->vertex_count; v++)
		{
			for (int k = 0; k < 3; k++)
			{
				low[k] = fminf(low[k], mesh->vertices[v].position[k]);
				high[k] = fmaxf(high[k], mesh->vertices[v].position[k]);
			}
		}
		if (mesh->vertex_count == 0)
		{
			memset(low, 0, sizeof(low));
			memset(high, 0, sizeof(high));
		}
		// (the ground's level up to its top: it stands on it)
		low[1] = fminf(low[1], 0.0f);
		for (int k = 0; k < 3; k++)
		{
			center[k] = (low[k] + high[k]) * 0.5f;
			radius += (high[k] - low[k]) * (high[k] - low[k]) * 0.25f;
		}
		radius = fmaxf(sqrtf(radius), 0.1f);
	}
	// The sun's shadow map: looking along its light, square over the
	// ground around it
	memset(&sun, 0, sizeof(sun));
	{
		float yaw = settings->sun_yaw * SHEET_PI / 180.0f;
		float height = settings->sun_height * SHEET_PI / 180.0f;
		float reach = radius * 2.5f * 1.42f;
		float eye[3] = {
			center[0] + sinf(yaw) * cosf(height) * reach * 2.0f,
			center[1] + sinf(height) * reach * 2.0f,
			center[2] + cosf(yaw) * cosf(height) * reach * 2.0f,
		};

		camera_aim(&sun, eye, center);
		sun.orthographic = true;
		sun.scale_x = (float)SHADOW_SIZE * 0.5f / reach;
		sun.scale_y = sun.scale_x;
		sun.center_x = (float)SHADOW_SIZE * 0.5f;
		sun.center_y = (float)SHADOW_SIZE * 0.5f;
		texel_meters = 1.0f / sun.scale_x;
	}
	if (!raster_create(&shadow_map, SHADOW_SIZE, SHADOW_SIZE))
	{
		return;
	}
	free(shadow_map.samples);
	shadow_map.samples = NULL;
	{
		draw_context_t draw = { &shadow_map, &sun };

		visit_triangles(mesh, settings->level, draw_visit, &draw);
	}
	for (int v = 0; v < views; v++)
	{
		render_view(sheet, settings, column * settings->cell_width, row * settings->cell_height, mesh, false, settings->yaws[v], &shadow_map,
			&sun, texel_meters, center, radius);
		column++;
	}
	if (settings->top_view)
	{
		render_view(sheet, settings, column * settings->cell_width, row * settings->cell_height, mesh, true, 0.0f, &shadow_map, &sun,
			texel_meters, center, radius);
	}
	raster_destroy(&shadow_map);
	if (label != NULL)
	{
		text(sheet, 8, row * settings->cell_height + 8, 2, 0x101010, label);
	}
}
