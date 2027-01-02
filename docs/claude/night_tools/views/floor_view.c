// The scatter's tufts on the CPU, placed by the game's own place_tile (it
// takes engine/scatter_test.c in whole): grass up to x = 41, fallen leaves
// past it. No shadows, no trees, no stones. LEAVES.raw: 1024 x 1024 RGB
//   floor_view X Z YAW PITCH LEAVES.raw OUT.ppm
#include "scatter_test.c"
#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#define W 1600
#define H 900
static float zb[H][W], im[H][W][3];
int main(int c, char **a)
{
	terrain_t t;
	memset(&t, 0, sizeof t);
	int n = 128;
	t.size = n;
	t.cell_size_meters = 1;
	if (!terrain_create(&t, n, 1.0f))
	{
		puts("no terrain");
		return 1;
	}
	for (int i = 0; i < n * n; i++)
	{
		uint8_t *m = &t.materials[i * TERRAIN_MATERIAL_BYTES];
		m[MATERIAL_MAP_BASE] = MATERIAL_GRASS;
		m[MATERIAL_MAP_COVER] = (i % n) > 40 + (i / n % 3) ? MATERIAL_LEAVES : MATERIAL_NONE;
		m[MATERIAL_MAP_SPARE] = MATERIAL_NONE;
		m[MATERIAL_MAP_GROUND] = 0;
		t.heights[i] = 0;
	}
	FILE *f = fopen(a[5], "rb");
	unsigned char *tx = malloc(1024 * 1024 * 3);
	fread(tx, 1, 1024 * 1024 * 3, f);
	tuft_mesh_t mesh[KIND_COUNT * SHAPES_PER_KIND];
	memset(mesh, 0, sizeof mesh);
	for (int s = 0; s < KIND_COUNT * SHAPES_PER_KIND; s++)
	{
		int k = s / SHAPES_PER_KIND;
		if (k == KIND_TWIG_SMALL || k == KIND_TWIG_STICK)
		{
			add_twig(&mesh[s], k - KIND_TWIG_SMALL, s % SHAPES_PER_KIND, getenv("LEVEL") ? atoi(getenv("LEVEL")) : 0);
			continue;
		}
		add_tuft(&mesh[s], k == KIND_SHADE_TALL || k == KIND_SHADE_LOW ? &shade_look : &looks[0], k, s % SHAPES_PER_KIND, 0);
	}
	float ex = atof(a[1]), ez = atof(a[2]), ey = 1.7f, yaw = atof(a[3]) * .01745f, pt = atof(a[4]) * .01745f;
	float F = W * .62f;
	for (int y = 0; y < H; y++)
	{
		for (int x = 0; x < W; x++)
		{
			float dx = (x + .5f - W / 2) / F, dy = -(y + .5f - H / 2) / F, dz = 1;
			float Y = dy * cosf(pt) - dz * sinf(pt), Z = dz * cosf(pt) + dy * sinf(pt);
			im[y][x][0] = .45;
			im[y][x][1] = .6;
			im[y][x][2] = .8;
			zb[y][x] = 1e-9;
			if (Y < -1e-3)
			{
				float d = ey / -Y;
				float X = ex + d * (dx * cosf(yaw) + Z * sinf(yaw)), Q = ez + d * (-dx * sinf(yaw) + Z * cosf(yaw));
				if (d > 90)
				{
					continue;
				}
				int l = (int)(d / F * 256);
				if (l < 1)
				{
					l = 1;
				}
				if (l > 200)
				{
					l = 200;
				}
				float o[3] = {0};
				int cnt = 0, st = l / 6 + 1;
				for (int j = 0; j < l; j += st)
				{
					for (int i = 0; i < l; i += st)
					{
						int u = ((int)floorf(X * 256) + i) & 1023, v = ((int)floorf(Q * 256) + j) & 1023;
						for (int k = 0; k < 3; k++)
						{
							o[k] += powf(tx[(v * 1024 + u) * 3 + k] / 255.f, 2.2f);
						}
						cnt++;
					}
				}
				float g = scatter_test_turf(0, X, Q), leaf = X > 41.5f;
				float sh = shade_patch(X, Q) * (.28f + .44f * SDL_clamp((d - 25) / 65, 0, 1));
				float G[3] = {.056f, .1f, .02f}, M[3] = {.07f, .1f, .025f}, D[3] = {.1f, .075f, .05f};
				for (int k = 0; k < 3; k++)
				{
					float q = o[k] / cnt;
					q = leaf ? q * (1 - sh) + G[k] * sh : D[k] * (1 - g) + M[k] * g;
					im[y][x][k] = q * (1.9f - .25f * k);
				}
				zb[y][x] = 1 / (d * (1));
			}
		}
	}
	long tufts = 0;
	static tuft_t out[NEAR_CAPACITY];
	for (int tz = 0; tz < 14; tz++)
	{
		for (int tx_ = 0; tx_ < 14; tx_++)
		{
			scatter_tile_t tile;
			memset(&tile, 0, sizeof tile);
			tile.x = tx_;
			tile.z = tz;
			place_tile(&t, &looks[0], &layers[0], false, &tile, out);
			int cn = tile.below[256];
			if (tx_ == 8 && tz > 2 && tz < 9)
			{
				printf("tile %d: %d tufts, %.1f a m2\n", tz, cn, cn / 64.f);
			}
			for (int i = 0; i < cn; i++)
			{
				tuft_t *q = &out[i];
				float r = hypotf(q->x - ex, q->z - ez);
				if (r > 60 || r < .3)
				{
					continue;
				}
				int s = q->packed >> 24;
				float size = LEAST_SIZE + SIZE_RANGE * ((q->packed & 255) / 255.f), tn = ((q->packed >> 8) & 255) / 255.f * 6.2831853f;
				float keep = fminf(22 / r, .8f), th = ((q->packed >> 16) & 255) / 255.f * .87f;
				if (th > keep)
				{
					continue;
				}
				float wid = s / SHAPES_PER_KIND >= KIND_TWIG_SMALL && s / SHAPES_PER_KIND <= KIND_SHADE_LOW ? 1 : .8f / fminf(22 / fmaxf(r, .01f), .8f);
				tufts++;
				tuft_mesh_t *m = &mesh[s];
				for (unsigned e = 0; e + 2 < m->index_count; e += 3)
				{
					float X[3], Y[3], Z[3], C[3][3];
					int bad = 0;
					for (int k = 0; k < 3; k++)
					{
						tuft_vertex_t *v = &m->vertices[m->indices[e + k]];
						float hw = v->side[3] / 127.f * MOST_HALF_WIDTH_METERS * size * wid;
						float lx = v->center[0] * size + v->side[0] / 127.f * hw, ly = v->center[1] * size + v->side[1] / 127.f * hw,
						      lz = v->center[2] * size + v->side[2] / 127.f * hw;
						float wx = q->x + cosf(tn) * lx - sinf(tn) * lz - ex, wz = q->z + sinf(tn) * lx + cosf(tn) * lz - ez, wy = ly - ey;
						float cx = wx * cosf(yaw) - wz * sinf(yaw), cz = wx * sinf(yaw) + wz * cosf(yaw);
						float y2 = wy * cosf(pt) + cz * sinf(pt), z2 = cz * cosf(pt) - wy * sinf(pt);
						if (z2 < .2f)
						{
							bad = 1;
							break;
						}
						X[k] = W / 2 + cx / z2 * F;
						Y[k] = H / 2 - y2 / z2 * F;
						Z[k] = 1 / z2;
						for (int j = 0; j < 3; j++)
						{
							C[k][j] = powf(v->color[j] / 255.f, 2);
						}
					}
					if (bad)
					{
						continue;
					}
					float ar = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
					if (fabsf(ar) < 1e-6)
					{
						continue;
					}
					int x0 = fmaxf(0, fminf(X[0], fminf(X[1], X[2]))), x1 = fminf(W - 1, fmaxf(X[0], fmaxf(X[1], X[2])) + 1),
					    y0 = fmaxf(0, fminf(Y[0], fminf(Y[1], Y[2]))), y1 = fminf(H - 1, fmaxf(Y[0], fmaxf(Y[1], Y[2])) + 1);
					for (int y = y0; y <= y1; y++)
					{
						for (int x = x0; x <= x1; x++)
						{
							float px = x + .5f, py = y + .5f, b1 = ((px - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (py - Y[0])) / ar,
							      b2 = ((X[1] - X[0]) * (py - Y[0]) - (px - X[0]) * (Y[1] - Y[0])) / ar, b0 = 1 - b1 - b2;
							if (b0 < 0 || b1 < 0 || b2 < 0)
							{
								continue;
							}
							float z = b0 * Z[0] + b1 * Z[1] + b2 * Z[2];
							if (z < zb[y][x] * .985f && zb[y][x] > 1e-8)
							{
								continue;
							}
							zb[y][x] = z;
							for (int j = 0; j < 3; j++)
							{
								im[y][x][j] = (b0 * C[0][j] + b1 * C[1][j] + b2 * C[2][j]) * (2.0f - .25f * j);
							}
						}
					}
				}
			}
		}
	}
	printf("drawn tufts %ld, blades' triangles of a tall one %u\n", tufts, mesh[KIND_SHADE_TALL * SHAPES_PER_KIND].index_count / 3);
	FILE *o = fopen(a[6], "wb");
	fprintf(o, "P6 %d %d 255\n", W, H);
	for (int y = 0; y < H; y++)
	{
		for (int x = 0; x < W; x++)
		{
			for (int k = 0; k < 3; k++)
			{
				fputc((int)(255 * powf(fminf(im[y][x][k], 1), 1 / 2.2f)), o);
			}
		}
	}
	return 0;
}
