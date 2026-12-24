// A look at a rock with its own textures: see rock_look.h

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "prop_sheet.h"
#include "rock_look.h"
#include "rock_net.h"

#define SHADOW_CELLS 3072
#define FINER 2                            // each pixel the mean of so many, both ways
#define MOST_MIPS 13
#define LOOK_DEGREES 0.017453293f

// (rock_bake.c's)
static const float level_scales[4] = { 1.0f, 0.5f, 0.3f, 0.2f };

typedef struct
{
	uint8_t *levels[MOST_MIPS];
	int count;
	int size;
} mips_t;

typedef struct
{
	float right[3];
	float up[3];
	float forward[3];
	float eye[3];
	float scale;                           // pixels at 1 m off (or a meter, seen flat)
	float middle[2];
	bool flat;                             // no perspective (the sun's)
} eye_t;

static void aim(eye_t *eye, const float from[3], const float forward[3])
{
	const float upright[3] = { 0.0f, 1.0f, 0.0f };

	memcpy(eye->eye, from, sizeof(eye->eye));
	memcpy(eye->forward, forward, sizeof(eye->forward));
	unit(eye->forward);
	cross(eye->forward, upright, eye->right);
	unit(eye->right);
	cross(eye->right, eye->forward, eye->up);
}

// Pixels across and down, and how far off (false: behind)
static bool project(const eye_t *eye, const float point[3], float out[3])
{
	float to[3] = { point[0] - eye->eye[0], point[1] - eye->eye[1], point[2] - eye->eye[2] };
	float depth = dot(to, eye->forward);
	float scale = eye->flat ? eye->scale : eye->scale / depth;

	if (!eye->flat && depth < 0.05f)
	{
		return false;
	}
	out[0] = eye->middle[0] + dot(to, eye->right) * scale;
	out[1] = eye->middle[1] - dot(to, eye->up) * scale;
	out[2] = depth;
	return true;
}

static bool mips_create(mips_t *mips, uint8_t *picture, int size)
{
	mips->levels[0] = picture;
	mips->count = 1;
	mips->size = size;
	while (mips->count < MOST_MIPS && size > 1)
	{
		const uint8_t *from = mips->levels[mips->count - 1];
		int half = size / 2;
		uint8_t *to = malloc((size_t)half * (size_t)half * 4);

		if (to == NULL)
		{
			return false;
		}
		for (int y = 0; y < half; y++)
		{
			for (int x = 0; x < half; x++)
			{
				for (int k = 0; k < 4; k++)
				{
					const uint8_t *corner = from + ((size_t)(y * 2) * (size_t)size + (size_t)(x * 2)) * 4 + k;

					to[((size_t)y * (size_t)half + (size_t)x) * 4 + (size_t)k] =
						(uint8_t)((corner[0] + corner[4] + corner[(size_t)size * 4] + corner[(size_t)size * 4 + 4] + 2) / 4);
				}
			}
		}
		mips->levels[mips->count++] = to;
		size = half;
	}
	return true;
}

// How much of a level is wire: its alpha times so much at a half or more
static float covered(const uint8_t *picture, size_t texels, float scale)
{
	size_t count = 0;

	for (size_t i = 0; i < texels; i++)
	{
		count += (float)picture[i * 4 + 3] * scale >= 127.5f ? 1 : 0;
	}
	return (float)count / (float)texels;
}

// As the game's texture cache does with what has holes cut in it: every
// level as much covered as the first
static void keep_covered(mips_t *mips)
{
	float wanted = covered(mips->levels[0], (size_t)mips->size * (size_t)mips->size, 1.0f);

	for (int k = 1; k < mips->count; k++)
	{
		size_t texels = (size_t)(mips->size >> k) * (size_t)(mips->size >> k);
		float low = 0.0f, high = 8.0f;

		for (int step = 0; step < 14; step++)
		{
			float middle = 0.5f * (low + high);

			if (covered(mips->levels[k], texels, middle) < wanted)
			{
				low = middle;
			}
			else
			{
				high = middle;
			}
		}
		for (size_t i = 0; i < texels; i++)
		{
			mips->levels[k][i * 4 + 3] = (uint8_t)fminf((float)mips->levels[k][i * 4 + 3] * high, 255.0f);
		}
	}
}

static void mips_destroy(mips_t *mips)
{
	for (int k = 1; k < mips->count; k++)
	{
		free(mips->levels[k]);
	}
}

static void sample_level(const mips_t *mips, int level, const float uv[2], float out[4])
{
	int size = mips->size >> level;
	const uint8_t *picture = mips->levels[level];
	float x = uv[0] * (float)size - 0.5f;
	float y = uv[1] * (float)size - 0.5f;
	int left = (int)floorf(x);
	int top = (int)floorf(y);

	out[0] = out[1] = out[2] = out[3] = 0.0f;
	for (int k = 0; k < 4; k++)
	{
		int i = left + (k & 1);
		int j = top + (k >> 1);
		float weight = ((k & 1) ? x - (float)left : 1.0f - x + (float)left) * ((k >> 1) ? y - (float)top : 1.0f - y + (float)top);
		const uint8_t *texel;

		// (repeating, as the engine's sampler does)
		i = (i % size + size) % size;
		j = (j % size + size) % size;
		texel = picture + ((size_t)j * (size_t)size + (size_t)i) * 4;
		for (int c = 0; c < 4; c++)
		{
			out[c] += (float)texel[c] / 255.0f * weight;
		}
	}
}

static void sample(const mips_t *mips, float level, const float uv[2], float out[4])
{
	float clamped = fminf(fmaxf(level, 0.0f), (float)(mips->count - 1));
	int near = (int)clamped;
	int far = near + 1 < mips->count ? near + 1 : near;
	float part = clamped - (float)near;
	float other[4];

	sample_level(mips, near, uv, out);
	sample_level(mips, far, uv, other);
	for (int c = 0; c < 4; c++)
	{
		out[c] += (other[c] - out[c]) * part;
	}
}

// Nearest triangle of each pixel (and how far); back faces left out, as the
// game does. holes: the picture they are cut out by (NULL: whole), seen from
// both sides, its alpha as object.frag reads it; repeats: how far one goes
static void draw(const eye_t *eye, const prop_mesh_t *mesh, size_t first, size_t count, int width, int height, float *depths, uint32_t *triangles, const mips_t *holes, float repeats)
{
	for (size_t t = first; t < first + count; t += 3)
	{
		float p[3][3];
		float area;
		bool seen = true;

		for (int k = 0; k < 3 && seen; k++)
		{
			seen = project(eye, mesh->vertices[mesh->indices[t + (size_t)k]].position, p[k]);
		}
		if (!seen)
		{
			continue;
		}
		area = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
		if (area >= 0.0f && (holes == NULL || area == 0.0f))
		{
			continue;
		}
		for (int y = (int)fmaxf(ceilf(fminf(fminf(p[0][1], p[1][1]), p[2][1]) - 0.5f), 0.0f); y <= (int)fminf(floorf(fmaxf(fmaxf(p[0][1], p[1][1]), p[2][1]) - 0.5f), (float)(height - 1)); y++)
		{
			for (int x = (int)fmaxf(ceilf(fminf(fminf(p[0][0], p[1][0]), p[2][0]) - 0.5f), 0.0f); x <= (int)fminf(floorf(fmaxf(fmaxf(p[0][0], p[1][0]), p[2][0]) - 0.5f), (float)(width - 1)); x++)
			{
				float w[3];
				float depth;
				size_t at = (size_t)y * (size_t)width + (size_t)x;

				for (int k = 0; k < 3; k++)
				{
					const float *q = p[(k + 1) % 3];
					const float *r = p[(k + 2) % 3];

					w[k] = ((r[0] - q[0]) * ((float)y + 0.5f - q[1]) - ((float)x + 0.5f - q[0]) * (r[1] - q[1])) / area;
				}
				if (w[0] < 0.0f || w[1] < 0.0f || w[2] < 0.0f)
				{
					continue;
				}
				depth = eye->flat ? w[0] * p[0][2] + w[1] * p[1][2] + w[2] * p[2][2] : 1.0f / (w[0] / p[0][2] + w[1] / p[1][2] + w[2] / p[2][2]);
				if (depth < depths[at] && holes != NULL)
				{
					float uv[2] = { 0.0f, 0.0f }, texel[4], level = fmaxf(log2f((float)holes->size / repeats * (eye->flat ? 1.0f : depth) / eye->scale), 0.0f);

					for (int k = 0; k < 3; k++)
					{
						const float *corner = mesh->vertices[mesh->indices[t + (size_t)k]].uv;
						float share = eye->flat ? w[k] : w[k] * depth / p[k][2];

						uv[0] += corner[0] * share;
						uv[1] += corner[1] * share;
					}
					// (the pixel's own size, not its parts')
					level += eye->flat ? 0.0f : log2f((float)FINER);
					sample(holes, level, uv, texel);
					if (texel[3] * (1.0f + 0.25f * level) < 0.5f)
					{
						continue;
					}
				}
				if (depth < depths[at])
				{
					depths[at] = depth;
					if (triangles != NULL)
					{
						triangles[at] = (uint32_t)(t / 3);
					}
				}
			}
		}
	}
}

static float sunlight(const eye_t *sun, const float *shadows, const float point[3])
{
	float at[3];
	float lit = 0.0f;

	project(sun, point, at);
	for (int k = 0; k < 9; k++)
	{
		int x = (int)floorf(at[0]) + k % 3 - 1;
		int y = (int)floorf(at[1]) + k / 3 - 1;

		lit += x < 0 || y < 0 || x >= SHADOW_CELLS || y >= SHADOW_CELLS || at[2] < shadows[(size_t)y * SHADOW_CELLS + (size_t)x] + 0.03f ? 1.0f : 0.0f;
	}
	return lit / 9.0f;
}

bool rock_look(const rock_look_t *look, const prop_mesh_t *mesh, const rock_textures_t *textures, const char *path)
{
	static const float net_repeats[4] = { NET_COARSER };
	int width = look->width * FINER;
	int height = look->height * FINER;
	size_t pixels = (size_t)width * (size_t)height;
	float *depths = malloc(pixels * sizeof(float));
	uint32_t *triangles = malloc(pixels * sizeof(uint32_t));
	float *shadows = malloc((size_t)SHADOW_CELLS * SHADOW_CELLS * sizeof(float));
	prop_sheet_t picture = { .width = look->width, .height = look->height, .pixels = malloc((size_t)look->width * (size_t)look->height * 4) };
	mips_t color = { 0 };
	mips_t normal = { 0 };
	mips_t orm = { 0 };
	mips_t net[3] = { 0 };
	// (one level of detail is drawn: the picture of that one)
	const rock_net_picture_t *cut = &textures->nets[look->level >= NET_FAR_LEVEL ? 1 : 0];
	float net_meters = (look->level >= NET_FAR_LEVEL ? NET_FAR_METERS : NET_METERS) * net_repeats[look->level < 0 ? 0 : (look->level > 3 ? 3 : look->level)];
	eye_t eye = { 0 };
	eye_t sun = { 0 };
	float to_sun[3];
	bool ok = depths != NULL && triangles != NULL && shadows != NULL && picture.pixels != NULL && mips_create(&color, textures->color, textures->slow_size)
		&& mips_create(&normal, textures->normal, textures->size) && mips_create(&orm, textures->orm, textures->slow_size);

	if (ok && cut->size > 0)
	{
		ok = mips_create(&net[0], cut->color, cut->size) && mips_create(&net[1], cut->normal, cut->size) && mips_create(&net[2], cut->orm, cut->size);
		if (ok)
		{
			keep_covered(&net[0]);
		}
	}
	if (ok)
	{
		float forward[3] = { look->at[0] - look->eye[0], look->at[1] - look->eye[1], look->at[2] - look->eye[2] };
		float yaw = look->sun_yaw * LOOK_DEGREES;
		float up = look->sun_height * LOOK_DEGREES;
		float middle[3];
		float away[3];
		float reach = 0.0f;

		aim(&eye, look->eye, forward);
		eye.scale = 0.5f * (float)height / tanf(look->view_degrees * 0.5f * LOOK_DEGREES);
		eye.middle[0] = 0.5f * (float)width;
		eye.middle[1] = 0.5f * (float)height;
		to_sun[0] = sinf(yaw) * cosf(up);
		to_sun[1] = sinf(up);
		to_sun[2] = cosf(yaw) * cosf(up);
		for (int k = 0; k < 3; k++)
		{
			middle[k] = 0.5f * (mesh->minimum[k] + mesh->maximum[k]);
			reach += (mesh->maximum[k] - middle[k]) * (mesh->maximum[k] - middle[k]);
			away[k] = -to_sun[k];
		}
		reach = sqrtf(reach);
		aim(&sun, middle, away);
		sun.flat = true;
		sun.scale = (float)SHADOW_CELLS * 0.5f / reach;
		sun.middle[0] = sun.middle[1] = (float)SHADOW_CELLS * 0.5f;
		for (size_t i = 0; i < pixels; i++)
		{
			depths[i] = 1e9f;
			triangles[i] = UINT32_MAX;
		}
		for (size_t i = 0; i < (size_t)SHADOW_CELLS * SHADOW_CELLS; i++)
		{
			shadows[i] = 1e9f;
		}
		for (int m = 0; m < mesh->material_count; m++)
		{
			const prop_material_t *material = &mesh->materials[m];
			const mips_t *holes = material->cut_out ? &net[0] : NULL;
			size_t first = material->first_index;
			size_t count = material->own_index_count;

			for (int level = 0; level < look->level && level < 3; level++)
			{
				first += count;
				count = material->lod_index_count[level];
			}
			if (!material->collision_only)
			{
				draw(&eye, mesh, first, count, width, height, depths, triangles, holes, net_meters);
				draw(&sun, mesh, first, count, SHADOW_CELLS, SHADOW_CELLS, shadows, NULL, holes, net_meters);
			}
		}
	}
	#pragma omp parallel for schedule(dynamic, 8)
	for (int row = 0; row < (ok ? look->height : 0); row++)
	{
		for (int column = 0; column < look->width; column++)
		{
			float sum[3] = { 0.0f, 0.0f, 0.0f };

			for (int s = 0; s < FINER * FINER; s++)
			{
				int x = column * FINER + s % FINER;
				int y = row * FINER + s / FINER;
				size_t at = (size_t)y * (size_t)width + (size_t)x;
				float across = ((float)x + 0.5f - eye.middle[0]) / eye.scale;
				float down = ((float)y + 0.5f - eye.middle[1]) / eye.scale;
				float ray[3];
				float point[3];
				float n[3];
				float albedo[4] = { 0.42f, 0.41f, 0.40f, 1.0f };
				float occlusion = 1.0f;
				float rough = 0.85f;
				float facing;
				float lit;
				float shine = 0.0f;
				float ground = 1e9f;

				for (int k = 0; k < 3; k++)
				{
					ray[k] = eye.forward[k] + eye.right[k] * across - eye.up[k] * down;
				}
				if (ray[1] < -1e-5f)
				{
					ground = -eye.eye[1] / ray[1];
				}
				if (ground < depths[at] && ground < 400.0f)
				{
					for (int k = 0; k < 3; k++)
					{
						point[k] = eye.eye[k] + ray[k] * ground;
					}
					n[0] = n[2] = 0.0f;
					n[1] = 1.0f;
					albedo[0] = 0.21f;
					albedo[1] = 0.23f;
					albedo[2] = 0.12f;
				}
				else if (triangles[at] != UINT32_MAX)
				{
					const object_file_vertex_t *v[3];
					float w[3];
					float a[3];
					float b[3];
					float side[3];
					float whole;
					float uv[2] = { 0.0f, 0.0f };
					float tangent[3] = { 0.0f, 0.0f, 0.0f };

					for (int k = 0; k < 3; k++)
					{
						v[k] = &mesh->vertices[mesh->indices[(size_t)triangles[at] * 3 + (size_t)k]];
						point[k] = eye.eye[k] + ray[k] * depths[at];
						n[k] = 0.0f;
					}
					for (int k = 0; k < 3; k++)
					{
						a[k] = v[1]->position[k] - v[0]->position[k];
						b[k] = v[2]->position[k] - v[0]->position[k];
					}
					cross(a, b, side);
					whole = dot(side, side) + 1e-20f;
					for (int k = 0; k < 3; k++)
					{
						const float *q = v[(k + 1) % 3]->position;
						const float *r = v[(k + 2) % 3]->position;
						float to_q[3] = { q[0] - point[0], q[1] - point[1], q[2] - point[2] };
						float to_r[3] = { r[0] - point[0], r[1] - point[1], r[2] - point[2] };
						float part[3];

						cross(to_q, to_r, part);
						w[k] = fminf(fmaxf(dot(part, side) / whole, 0.0f), 1.0f);
					}
					for (int k = 0; k < 3; k++)
					{
						for (int c = 0; c < 3; c++)
						{
							n[c] += v[k]->normal[c] * w[k];
							tangent[c] += v[k]->tangent[c] * w[k];
						}
						uv[0] += v[k]->uv[0] * w[k];
						uv[1] += v[k]->uv[1] * w[k];
					}
					unit(n);
					if (!look->bare)
					{
						float level = log2f(fmaxf(textures->texels_per_meter * level_scales[look->level > 3 ? 3 : look->level] * depths[at] / eye.scale, 1e-6f));
						float bump[4];
						float baked[4];
						float along = dot(tangent, n);
						float bitangent[3];
						bool of_net = net[0].size > 0 && (size_t)triangles[at] * 3 >= mesh->materials[1].first_index;

						if (of_net)
						{
							level = log2f(fmaxf((float)net[0].size / net_meters * depths[at] / eye.scale, 1e-6f));
							if (dot(n, ray) > 0.0f)
							{
								n[0] = -n[0];
								n[1] = -n[1];
								n[2] = -n[2];
							}
						}
						sample(of_net ? &net[1] : &normal, level, uv, bump);
						sample(of_net ? &net[2] : &orm, of_net ? level : level - 1.0f, uv, baked);
						if (!look->gray)
						{
							float light;
							float warmth;
							float smooth;
							// (as rock.frag fades them out)
							float pixel = depths[at] / eye.scale * ROCK_CRYSTALS_A_METER;
							float seen = fminf(fmaxf((0.95f - pixel) / 0.65f, 0.0f), 1.0f);
							float clusters = 0.6f * (1.0f - seen) * fminf(fmaxf((1.10f - pixel / 3.3f) / 0.70f, 0.0f), 1.0f);
							float cluster_at[3] = { point[0] / 3.3f, point[1] / 3.3f, point[2] / 3.3f };
							float cluster;

							sample(of_net ? &net[0] : &color, of_net ? level : level - 1.0f, uv, albedo);
							albedo[3] = of_net ? 1.0f : albedo[3];
							rock_crystals(cluster_at, &cluster, &warmth, &smooth);
							rock_crystals(point, &light, &warmth, &smooth);
							for (int c = 0; c < 3; c++)
							{
								albedo[c] *= 1.0f + ((light - 1.0f) * seen + (cluster - 1.0f) * clusters) * rock_grain_of(textures->stone);
							}
							for (int c = 0; c < 3; c++)
							{
								albedo[c] = powf(albedo[c], 2.2f);
							}
							// Its lichen's crusts, as rock.frag has them (but for their finest edge)
							if (albedo[3] < 0.996f && mesh->lichen > 0.0f)
							{
								static const float thin[3] = { 0.33f, 0.36f, 0.29f };
								static const float thick[3] = { 0.50f, 0.52f, 0.44f };
								float over = ROCK_RIPE_LEAST + ROCK_RIPE_RANGE * 2.0f * (1.0f - albedo[3]) - (1.32f - 0.75f * mesh->lichen);
								float crusts = fminf(fmaxf((over + 0.05f) / 0.12f, 0.0f), 1.0f);
								float middle = fminf(fmaxf(over / 0.30f, 0.0f), 1.0f);

								for (int c = 0; c < 3; c++)
								{
									albedo[c] += (thin[c] + (thick[c] - thin[c]) * middle - albedo[c]) * crusts * 0.75f;
								}
							}
						}
						else
						{
							albedo[0] = albedo[1] = albedo[2] = 0.25f;
						}
						for (int c = 0; c < 3; c++)
						{
							tangent[c] -= n[c] * along;
							bump[c] = bump[c] * 2.0f - 1.0f;
						}
						unit(tangent);
						cross(n, tangent, bitangent);
						for (int c = 0; c < 3; c++)
						{
							n[c] = tangent[c] * bump[0] + bitangent[c] * bump[1] + n[c] * bump[2];
						}
						unit(n);
						occlusion = baked[0];
						rough = baked[1];
					}
					else
					{
						albedo[0] = albedo[1] = albedo[2] = 0.25f;
					}
				}
				else
				{
					float high = fmaxf(ray[1], 0.0f) / sqrtf(dot(ray, ray));

					sum[0] += 0.42f - 0.30f * high;
					sum[1] += 0.58f - 0.30f * high;
					sum[2] += 0.80f - 0.15f * high;
					continue;
				}
				facing = fmaxf(dot(n, to_sun), 0.0f);
				lit = facing > 0.0f ? sunlight(&sun, shadows, point) : 0.0f;
				if (lit > 0.0f)
				{
					float half[3];
					float power = 2.0f / (rough * rough * rough * rough + 1e-4f);
					float length = sqrtf(dot(ray, ray));

					for (int k = 0; k < 3; k++)
					{
						half[k] = to_sun[k] - ray[k] / length;
					}
					unit(half);
					shine = 0.04f * (power + 2.0f) / 8.0f * powf(fmaxf(dot(n, half), 0.0f), power);
				}
				for (int k = 0; k < 3; k++)
				{
					static const float sun_color[3] = { 2.9f, 2.7f, 2.4f };
					static const float sky_color[3] = { 0.52f, 0.62f, 0.80f };
					static const float ground_color[3] = { 0.24f, 0.22f, 0.14f };
					float ambient = (sky_color[k] * (0.5f + 0.5f * n[1]) + ground_color[k] * (0.5f - 0.5f * n[1])) * occlusion;

					sum[k] += albedo[k] * (sun_color[k] * facing * lit + ambient) + shine * sun_color[k] * facing * lit;
				}
			}
			for (int k = 0; k < 3; k++)
			{
				float value = sum[k] / (float)(FINER * FINER);

				picture.pixels[((size_t)row * (size_t)look->width + (size_t)column) * 4 + (size_t)k] = (uint8_t)(powf(fminf(fmaxf(value, 0.0f), 1.0f), 1.0f / 2.2f) * 255.0f + 0.5f);
			}
			picture.pixels[((size_t)row * (size_t)look->width + (size_t)column) * 4 + 3] = 255;
		}
	}
	ok = ok && prop_sheet_save(&picture, path);
	mips_destroy(&color);
	mips_destroy(&normal);
	mips_destroy(&orm);
	for (int k = 0; k < 3; k++)
	{
		mips_destroy(&net[k]);
	}
	free(depths);
	free(triangles);
	free(shadows);
	free(picture.pixels);
	return ok;
}
