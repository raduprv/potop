// wb_tile_rows.c - a roof's tiles baked into pictures, for a shell's roof
// (see wb_tile_rows.h)

#include "wb_tile_rows.h"

#include <SDL3/SDL.h>
#include <math.h>

#include "stb_image.h"
#include "stb_image_write.h"

#define BAKE_ARC_SEGMENTS 32           // a tile's round foot, baked (fragments.c's tile_corners: 8)
#define BAKE_CORNERS (BAKE_ARC_SEGMENTS + 3)
#define BAKE_BEVEL_PIXELS 2            // a step's edge softened over this many pixels (its normals)
#define BAKE_SHADE_PIXELS 16           // what lies lower than what is this near is shaded (nearer more)
#define BAKE_SHADE_MOST 0.55f          // by at most this much (ambient occlusion, a step's height down)

// How much the baked normals are made more of than they are (the steps'
// and the pictures' both), per kind: the tiles', the shingles', the slates'
// (flat, thin: they show little from afar as they are)
static const float BAKE_NORMAL_STRENGTH[WRECK_FILE_ROOF_KINDS] = { 1.0f, 2.0f, 2.0f };
#define BAKE_COLOR_SHADE 0.5f          // and its color darkened by this share of it

typedef struct
{
	unsigned char *pixels;
	int width;
	int height;
} source_t;

typedef struct
{
	float height;                      // out of the slope (meters; lowest: nothing)
	float u;                           // where on the terracotta pictures (repeats)
	float v;
} texel_t;

static bool load_source(const char *data_directory, const char *name, source_t *source)
{
	char path[512];
	int channels = 0;

	SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, name);
	source->pixels = stbi_load(path, &source->width, &source->height, &channels, 4);
	return source->pixels != NULL;
}

// Bilinear, repeating (u, v in repeats)
static void sample(const source_t *source, float u, float v, float out[4])
{
	float x = (u - floorf(u)) * (float)source->width - 0.5f;
	float y = (v - floorf(v)) * (float)source->height - 0.5f;
	int x0 = (int)floorf(x);
	int y0 = (int)floorf(y);
	float fx = x - (float)x0;
	float fy = y - (float)y0;

	for (int c = 0; c < 4; c++)
	{
		out[c] = 0.0f;
	}
	for (int j = 0; j < 2; j++)
	{
		for (int i = 0; i < 2; i++)
		{
			int px = ((x0 + i) % source->width + source->width) % source->width;
			int py = ((y0 + j) % source->height + source->height) % source->height;
			float weight = (i == 0 ? 1.0f - fx : fx) * (j == 0 ? 1.0f - fy : fy);
			const unsigned char *texel = &source->pixels[4 * ((size_t)py * (size_t)source->width + (size_t)px)];

			for (int c = 0; c < 4; c++)
			{
				out[c] += weight * (float)texel[c] / 255.0f;
			}
		}
	}
}

static int wrap(int value, int size)
{
	return (value % size + size) % size;
}

static unsigned char to_byte(float value)
{
	return (unsigned char)SDL_clamp((int)lroundf(value * 255.0f), 0, 255);
}

// One tile's face up drawn into the patch where it is nearer than what is
// there: its corners (across, up the slope, out of it) and its own frame's
// for its pictures (its middle across and up, the tilt, its pictures'
// place)
static void draw_tile(texel_t *texels, int size, float meters_across, float meters_up, const float corners[][3], int count, const float middle[2],
	float tilt, float half_thickness, const float place[2], float texture_meters, bool turned)
{
	float low_x = 1e30f;
	float low_y = 1e30f;
	float high_x = -1e30f;
	float high_y = -1e30f;
	float plane[3];
	float pixel_across = meters_across / (float)size;
	float pixel_up = meters_up / (float)size;
	float orientation = 0.0f;

	// (its height a plane over across and up, through three of its corners
	// spread as wide as they go: the first, the farthest from it, and the
	// one making the largest triangle with them; a shingle's corners are
	// mostly on one straight edge)
	{
		const float *a = corners[0];
		const float *b = corners[1];
		const float *c = corners[2];
		float e1[3];
		float e2[3];
		float normal[3];
		float farthest = -1.0f;
		float widest = -1.0f;

		for (int k = 1; k < count; k++)
		{
			float d[3] = { corners[k][0] - a[0], corners[k][1] - a[1], corners[k][2] - a[2] };
			float length = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];

			if (length > farthest)
			{
				farthest = length;
				b = corners[k];
			}
		}
		e1[0] = b[0] - a[0];
		e1[1] = b[1] - a[1];
		e1[2] = b[2] - a[2];
		for (int k = 1; k < count; k++)
		{
			float d[3] = { corners[k][0] - a[0], corners[k][1] - a[1], corners[k][2] - a[2] };
			float area[3] = { e1[1] * d[2] - e1[2] * d[1], e1[2] * d[0] - e1[0] * d[2], e1[0] * d[1] - e1[1] * d[0] };
			float size = area[0] * area[0] + area[1] * area[1] + area[2] * area[2];

			if (size > widest)
			{
				widest = size;
				c = corners[k];
			}
		}
		e2[0] = c[0] - a[0];
		e2[1] = c[1] - a[1];
		e2[2] = c[2] - a[2];
		normal[0] = e1[1] * e2[2] - e1[2] * e2[1];
		normal[1] = e1[2] * e2[0] - e1[0] * e2[2];
		normal[2] = e1[0] * e2[1] - e1[1] * e2[0];

		plane[0] = -normal[0] / normal[2];
		plane[1] = -normal[1] / normal[2];
		plane[2] = a[2] - plane[0] * a[0] - plane[1] * a[1];
	}
	for (int k = 0; k < count; k++)
	{
		const float *a = corners[k];
		const float *b = corners[(k + 1) % count];

		low_x = SDL_min(low_x, a[0]);
		low_y = SDL_min(low_y, a[1]);
		high_x = SDL_max(high_x, a[0]);
		high_y = SDL_max(high_y, a[1]);
		orientation += a[0] * b[1] - b[0] * a[1];
	}
	// (pixel rows go down the slope: v from up)
	for (int py = (int)floorf(-high_y / pixel_up); py <= (int)ceilf(-low_y / pixel_up); py++)
	{
		float y = -((float)py + 0.5f) * pixel_up;

		for (int px = (int)floorf(low_x / pixel_across); px <= (int)ceilf(high_x / pixel_across); px++)
		{
			float x = ((float)px + 0.5f) * pixel_across;
			bool inside = true;
			texel_t *texel;
			float height;

			for (int k = 0; k < count && inside; k++)
			{
				const float *a = corners[k];
				const float *b = corners[(k + 1) % count];
				float side = (b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0]);

				inside = side * orientation >= 0.0f;
			}
			if (!inside)
			{
				continue;
			}
			height = plane[0] * x + plane[1] * y + plane[2];
			texel = &texels[(size_t)wrap(py, size) * (size_t)size + (size_t)wrap(px, size)];
			if (height <= texel->height)
			{
				continue;
			}
			texel->height = height;
			// (its pictures as the game lays them on a tile: from its middle
			// along its own across and up, its own place on them; v down)
			{
				float along = (y - middle[1] - half_thickness * SDL_sinf(tilt)) / SDL_cosf(tilt);

				// (a shingle's turned a quarter, as roof_tiles.c's: down its
				// length the pictures' across)
				texel->u = (turned ? place[0] - along : place[0] + (x - middle[0])) / texture_meters;
				texel->v = -(turned ? place[1] + (x - middle[0]) : place[1] + along) / texture_meters;
			}
		}
	}
}

// The largest of values within reach of each (a square, one way at a time)
static void spread_most(const float *in, float *out, float *scratch, int size, int reach)
{
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float most = -1e30f;

			for (int k = -reach; k <= reach; k++)
			{
				most = SDL_max(most, in[(size_t)y * (size_t)size + (size_t)wrap(x + k, size)]);
			}
			scratch[(size_t)y * (size_t)size + (size_t)x] = most;
		}
	}
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float most = -1e30f;

			for (int k = -reach; k <= reach; k++)
			{
				most = SDL_max(most, scratch[(size_t)wrap(y + k, size) * (size_t)size + (size_t)x]);
			}
			out[(size_t)y * (size_t)size + (size_t)x] = most;
		}
	}
}

// The mean of values within reach of each (a box, one way at a time)
static void spread_mean(const float *in, float *out, float *scratch, int size, int reach)
{
	float share = 1.0f / (float)(2 * reach + 1);

	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float sum = 0.0f;

			for (int k = -reach; k <= reach; k++)
			{
				sum += in[(size_t)y * (size_t)size + (size_t)wrap(x + k, size)];
			}
			scratch[(size_t)y * (size_t)size + (size_t)x] = sum * share;
		}
	}
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			float sum = 0.0f;

			for (int k = -reach; k <= reach; k++)
			{
				sum += scratch[(size_t)wrap(y + k, size) * (size_t)size + (size_t)x];
			}
			out[(size_t)y * (size_t)size + (size_t)x] = sum * share;
		}
	}
}

const char *const wb_tile_rows_names[WRECK_FILE_ROOF_KINDS][3] = {
	{ "textures/terracotta_rows_color.png", "textures/terracotta_rows_normal.png", "textures/terracotta_rows_arm.png" },
	{ "textures/shingles_rows_color.png", "textures/shingles_rows_normal.png", "textures/shingles_rows_arm.png" },
	{ "textures/slates_rows_color.png", "textures/slates_rows_normal.png", "textures/slates_rows_arm.png" },
};

const char *const wb_tile_rows_sources[WRECK_FILE_ROOF_KINDS][3] = {
	{ "textures/terracotta.png", "textures/terracotta_normal.png", "textures/terracotta_arm.png" },
	{ "textures/shingle_wood.png", "textures/shingle_wood_normal.png", "textures/shingle_wood_arm.png" },
	{ "textures/slate.png", "textures/slate_normal.png", "textures/slate_arm.png" },
};

static bool file_there(const char *data_directory, const char *name)
{
	char path[512];
	SDL_PathInfo info;

	SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, name);
	return SDL_GetPathInfo(path, &info);
}

bool wb_tile_rows_bake(const char *data_directory, const roof_tiles_settings_t *settings, int kind, bool always, char *message, size_t message_size)
{
	const int which = kind == WRECK_FILE_SHINGLES || kind == WRECK_FILE_SLATES ? kind : WRECK_FILE_TILES;
	const roof_tile_size_t *tile = &roof_tile_sizes[which];
	const int size = WB_TILE_ROWS_PIXELS;
	const float meters_across = (float)WB_TILE_ROWS_COLUMNS * tile->spacing;
	const float meters_up = (float)WB_TILE_ROWS_ROWS * tile->gauge;
	const float tilt = atan2f(2.0f * tile->half_thickness, 2.0f * tile->half_length);
	const float texture_meters = roof_tile_texture_meters(settings, which);
	const size_t count = (size_t)size * (size_t)size;
	source_t sources[3] = { { 0 } };
	const char *const *source_names = wb_tile_rows_sources[which];
	const char *const *names = wb_tile_rows_names[which];
	texel_t *texels = NULL;
	float *heights = NULL;
	float *smooth = NULL;
	float *highest = NULL;
	float *scratch = NULL;
	float *lowness = NULL;
	unsigned char *color = NULL;
	unsigned char *normal = NULL;
	unsigned char *arm = NULL;
	bool written = false;
	char path[512];

	if (!always && file_there(data_directory, names[0]) && file_there(data_directory, names[1]) && file_there(data_directory, names[2]))
	{
		SDL_snprintf(message, message_size, "Tile rows: baked already (%s)", names[0]);
		return true;
	}
	for (int k = 0; k < 3; k++)
	{
		if (!load_source(data_directory, source_names[k], &sources[k]))
		{
			SDL_snprintf(message, message_size, "Tile rows: cannot read %s/%s", data_directory, source_names[k]);
			for (int j = 0; j < k; j++)
			{
				stbi_image_free(sources[j].pixels);
			}
			return false;
		}
	}
	texels = SDL_malloc(sizeof(texel_t) * count);
	heights = SDL_malloc(sizeof(float) * count);
	smooth = SDL_malloc(sizeof(float) * count);
	highest = SDL_malloc(sizeof(float) * count);
	scratch = SDL_malloc(sizeof(float) * count);
	lowness = SDL_malloc(sizeof(float) * count);
	color = SDL_malloc(4 * count);
	normal = SDL_malloc(4 * count);
	arm = SDL_malloc(4 * count);
	if (texels == NULL || heights == NULL || smooth == NULL || highest == NULL || scratch == NULL || lowness == NULL || color == NULL || normal == NULL || arm == NULL)
	{
		SDL_snprintf(message, message_size, "Tile rows: out of memory");
		goto done;
	}
	for (size_t i = 0; i < count; i++)
	{
		texels[i].height = -1e30f;
		texels[i].u = 0.0f;
		texels[i].v = 0.0f;
	}
	// The tiles, each its own place on the pictures (the real ones', by
	// their row and column: roof_tile_picture_place)
	for (int row = 0; row < WB_TILE_ROWS_ROWS; row++)
	{
		for (int column = 0; column < WB_TILE_ROWS_COLUMNS; column++)
		{
			float corners[BAKE_CORNERS][3];
			float middle[2] = { ((float)column + ((row % 2) != 0 ? 0.0f : 0.5f)) * tile->spacing, (float)row * tile->gauge };
			float place[2];
			int corner_count = 0;

			roof_tile_picture_place(row, column, texture_meters, place);
			// (its face up: fragments.c's tile, x across, z down its length,
			// its foot round; tilted, its foot out)
			for (int k = 0; k < BAKE_CORNERS; k++)
			{
				float mesh_x;
				float mesh_z;
				float along;
				float out = tile->half_thickness;

				// (a shingle, a slate: square at its foot too, its corners the
				// arc's ends' and the rest on its foot's edge)
				if (which == WRECK_FILE_SHINGLES || which == WRECK_FILE_SLATES)
				{
					mesh_x = k <= BAKE_ARC_SEGMENTS ? 1.0f - 2.0f * (float)k / (float)BAKE_ARC_SEGMENTS : (k == BAKE_ARC_SEGMENTS + 1 ? -1.0f : 1.0f);
					mesh_z = k <= BAKE_ARC_SEGMENTS ? 1.0f : -1.0f;
				}
				else if (k <= BAKE_ARC_SEGMENTS)
				{
					float angle = SDL_PI_F * (float)k / (float)BAKE_ARC_SEGMENTS;

					mesh_x = SDL_cosf(angle);
					mesh_z = 0.4f + 0.6f * SDL_sinf(angle);
				}
				else
				{
					mesh_x = k == BAKE_ARC_SEGMENTS + 1 ? -1.0f : 1.0f;
					mesh_z = -1.0f;
				}
				along = -mesh_z * tile->half_length;
				corners[corner_count][0] = middle[0] + mesh_x * tile->half_width;
				corners[corner_count][1] = middle[1] + along * SDL_cosf(tilt) + out * SDL_sinf(tilt);
				corners[corner_count][2] = -along * SDL_sinf(tilt) + out * SDL_cosf(tilt);
				corner_count++;
			}
			draw_tile(texels, size, meters_across, meters_up, (const float (*)[3])corners, corner_count, middle, tilt, tile->half_thickness, place,
				texture_meters, which == WRECK_FILE_SHINGLES);
		}
	}
	for (size_t i = 0; i < count; i++)
	{
		heights[i] = texels[i].height > -1e29f ? texels[i].height : 0.0f;
	}
	// Its steps: their edges' normals (the heights softened, with each
	// tile's own tilt: the sheet under them is flat), what lies lower than
	// near by shaded
	spread_mean(heights, smooth, scratch, size, BAKE_BEVEL_PIXELS);
	// (lower than near by: nearer steps shade more, their mean over three
	// reaches)
	{
		static const int reaches[3] = { BAKE_SHADE_PIXELS / 4, BAKE_SHADE_PIXELS / 2, BAKE_SHADE_PIXELS };

		SDL_memset(lowness, 0, sizeof(float) * count);
		for (int r = 0; r < 3; r++)
		{
			spread_most(heights, highest, scratch, size, reaches[r]);
			for (size_t i = 0; i < count; i++)
			{
				lowness[i] += SDL_clamp((highest[i] - heights[i]) / (2.0f * tile->half_thickness), 0.0f, 1.0f) / 3.0f;
			}
		}
	}
	for (int y = 0; y < size; y++)
	{
		for (int x = 0; x < size; x++)
		{
			size_t i = (size_t)y * (size_t)size + (size_t)x;
			float albedo[4];
			float detail[4];
			float orm[4];
			float slope_across;
			float slope_up;
			float detail_across;
			float detail_up;
			float n[3];
			float length;
			float shade = 1.0f - BAKE_SHADE_MOST * lowness[i];

			sample(&sources[0], texels[i].u, texels[i].v, albedo);
			sample(&sources[1], texels[i].u, texels[i].v, detail);
			sample(&sources[2], texels[i].u, texels[i].v, orm);
			// (rows go down the slope: up is the row before)
			slope_across = (smooth[(size_t)y * (size_t)size + (size_t)wrap(x + 1, size)] - smooth[(size_t)y * (size_t)size + (size_t)wrap(x - 1, size)])
				/ (2.0f * meters_across / (float)size);
			slope_up = (smooth[(size_t)wrap(y - 1, size) * (size_t)size + (size_t)x] - smooth[(size_t)wrap(y + 1, size) * (size_t)size + (size_t)x])
				/ (2.0f * meters_up / (float)size);
			detail[0] = detail[0] * 2.0f - 1.0f;
			detail[1] = detail[1] * 2.0f - 1.0f;
			detail[2] = SDL_max(detail[2] * 2.0f - 1.0f, 0.1f);
			detail_across = detail[0] / detail[2];
			detail_up = detail[1] / detail[2];
			// (green up the slope: the bitangent, the normal crossed with
			// the tangent across, prop_body.glsl)
			n[0] = BAKE_NORMAL_STRENGTH[which] * (-slope_across + detail_across);
			n[1] = BAKE_NORMAL_STRENGTH[which] * (-slope_up + detail_up);
			n[2] = 1.0f;
			length = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
			normal[4 * i] = to_byte(n[0] / length * 0.5f + 0.5f);
			normal[4 * i + 1] = to_byte(n[1] / length * 0.5f + 0.5f);
			normal[4 * i + 2] = to_byte(n[2] / length * 0.5f + 0.5f);
			normal[4 * i + 3] = 255;
			for (int c = 0; c < 3; c++)
			{
				color[4 * i + c] = to_byte(albedo[c] * (1.0f - BAKE_COLOR_SHADE * (1.0f - shade)));
			}
			color[4 * i + 3] = 255;
			arm[4 * i] = to_byte(orm[0] * shade);
			arm[4 * i + 1] = to_byte(orm[1]);
			arm[4 * i + 2] = to_byte(orm[2]);
			arm[4 * i + 3] = 255;
		}
	}
	SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, names[0]);
	written = stbi_write_png(path, size, size, 4, color, size * 4) != 0;
	SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, names[1]);
	written = written && stbi_write_png(path, size, size, 4, normal, size * 4) != 0;
	SDL_snprintf(path, sizeof(path), "%s/%s", data_directory, names[2]);
	written = written && stbi_write_png(path, size, size, 4, arm, size * 4) != 0;
	SDL_snprintf(message, message_size, written ? "Tile rows: baked %s and its normals and ARM (%d by %d)" : "Tile rows: cannot write %s",
		written ? names[0] : path, WB_TILE_ROWS_COLUMNS, WB_TILE_ROWS_ROWS);
done:
	for (int k = 0; k < 3; k++)
	{
		stbi_image_free(sources[k].pixels);
	}
	SDL_free(texels);
	SDL_free(heights);
	SDL_free(smooth);
	SDL_free(highest);
	SDL_free(scratch);
	SDL_free(lowness);
	SDL_free(color);
	SDL_free(normal);
	SDL_free(arm);
	return written;
}
