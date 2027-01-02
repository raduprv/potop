// A plant on the CPU: its .pobj (any level of detail), its pictures cut out
// by alpha, the sun with a shadow map, a 1.8 m stick beside it. Bark plain.
//   plant_view OUT.ppm FILE.pobj ATLAS.raw ATLAS_SIZE LEVEL YAW PITCH WIDTH_METERS MIDDLE_HEIGHT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include "object_format.h"
#define W 1400
#define H 1400
#define SM 2400
static float zb[H][W], im[H][W][3], sh[SM][SM];
static unsigned char *at;
static int AS;
static int tex(float u, float v, int l, float *o)
{ // box l
	int x = (int)(u * AS), y = (int)(v * AS);
	float a = 0, c[3] = {0, 0, 0};
	int n = 0;
	for (int j = 0; j < l; j++)
	{
		for (int i = 0; i < l; i++)
		{
			int X = x + i - l / 2, Y = y + j - l / 2;
			if (X < 0 || Y < 0 || X >= AS || Y >= AS)
			{
				continue;
			}
			unsigned char *p = at + 4 * ((size_t)Y * AS + X);
			float q = p[3] / 255.f;
			a += q;
			n++;
			for (int k = 0; k < 3; k++)
			{
				c[k] += q * powf(p[k] / 255.f, 2.2f);
			}
		}
	}
	if (!n || a / n < 0.38f)
	{
		return 0;
	}
	for (int k = 0; k < 3; k++)
	{
		o[k] = c[k] / a;
	}
	return 1;
}
int main(int c, char **a)
{
	FILE *f = fopen(a[2], "rb");
	object_file_header_t h;
	fread(&h, sizeof h, 1, f);
	object_file_vertex_t *v = malloc(h.vertex_count * sizeof *v);
	fread(v, sizeof *v, h.vertex_count, f);
	// the rest: found from the end of the vertices: plant vertices, then indices.. go by sizes
	long here = ftell(f);
	fseek(f, 0, SEEK_END);
	long end = ftell(f);
	(void)end;
	long off = here;
	if (h.flags & OBJECT_FILE_PLANT)
	{
		off += (long)h.vertex_count * sizeof(object_file_plant_vertex_t);
	}
#ifdef OBJECT_FILE_SNOW
	if (h.flags & OBJECT_FILE_SNOW)
	{
		off += (long)h.vertex_count * sizeof(object_file_snow_vertex_t);
	}
#endif
	fseek(f, off, SEEK_SET);
	uint32_t *ix = malloc(4l * h.index_count);
	fread(ix, 4, h.index_count, f);
	object_file_material_t *m = malloc(sizeof *m * h.material_count);
	fread(m, sizeof *m, h.material_count, f);
	uint32_t mx = 0;
	for (uint32_t i = 0; i < h.index_count; i++)
	{
		if (ix[i] > mx)
		{
			mx = ix[i];
		}
	}
	if (getenv("INFO"))
	{
		for (unsigned i = 0; i < h.material_count; i++)
		{
			printf("%s flags %x n %u lods %u %u %u col %.2f %.2f %.2f maxix %u/%u\n", m[i].name, m[i].flags, m[i].index_count / 3,
			    m[i].lod_index_count[0] / 3, m[i].lod_index_count[1] / 3, m[i].lod_index_count[2] / 3, m[i].base_color[0], m[i].base_color[1],
			    m[i].base_color[2], mx, h.vertex_count);
		}
	}
	AS = atoi(a[4]);
	at = malloc((size_t)AS * AS * 4);
	FILE *g = fopen(a[3], "rb");
	fread(at, 1, (size_t)AS * AS * 4, g);
	int lev = atoi(a[5]);
	float yaw = atof(a[6]) * .01745f, pt = atof(a[7]) * .01745f, wide = atof(a[8]), cy = atof(a[9]), sc = W / wide;
	float S[3] = {-.45f, .75f, .49f};
	{
		float l = sqrtf(S[0] * S[0] + S[1] * S[1] + S[2] * S[2]);
		for (int k = 0; k < 3; k++)
		{
			S[k] /= l;
		}
	}
	float hh = sqrtf(S[0] * S[0] + S[2] * S[2]);
	float SK = SM / (wide * 2.2f);
	for (int y = 0; y < H; y++)
	{
		for (int x = 0; x < W; x++)
		{
			zb[y][x] = -1e9;
			im[y][x][0] = .42f;
			im[y][x][1] = .56f;
			im[y][x][2] = .75f;
		}
	}
	for (int y = 0; y < SM; y++)
	{
		for (int x = 0; x < SM; x++)
		{
			sh[y][x] = -1e9;
		}
	}
	for (int pass = 0; pass < 2; pass++)
	{
		for (int mi = -1; mi < (int)h.material_count; mi++)
		{
			size_t from = 0, cnt = 6;
			int fol = 0;
			if (mi >= 0)
			{
				from = m[mi].index_offset;
				cnt = m[mi].index_count;
				fol = strstr(m[mi].name, "oliage") != NULL;
				if (strstr(m[mi].name, "now"))
				{
					continue;
				}
				if (lev > 0)
				{
					from += cnt;
					for (int k = 0; k < lev - 1; k++)
					{
						from += m[mi].lod_index_count[k];
					}
					cnt = m[mi].lod_index_count[lev - 1];
				}
				if (lev > 0 && !(m[mi].flags & 0xffffffff))
				{
					continue;
				}
			}
			for (size_t i = 0; i + 2 < cnt; i += 3)
			{
				object_file_vertex_t q[3];
				if (mi < 0)
				{
					static const float Q[6][2] = {{-30, -30}, {-30, 30}, {30, 30}, {-30, -30}, {30, 30}, {30, -30}};
					for (int k = 0; k < 3; k++)
					{
						memset(&q[k], 0, sizeof q[k]);
						q[k].position[0] = Q[i + k][0];
						q[k].position[2] = Q[i + k][1];
						q[k].normal[1] = 1;
					}
				}
				else
				{
					for (int k = 0; k < 3; k++)
					{
						q[k] = v[ix[from + i + k]];
					}
				}
				float X[3], Y[3], Z[3], P[3][3], N[3][3], L[3][3];
				for (int k = 0; k < 3; k++)
				{
					float *p = q[k].position, *n = q[k].normal;
					P[k][0] = p[0] * cosf(yaw) - p[2] * sinf(yaw);
					P[k][2] = p[0] * sinf(yaw) + p[2] * cosf(yaw);
					P[k][1] = p[1];
					N[k][0] = n[0] * cosf(yaw) - n[2] * sinf(yaw);
					N[k][2] = n[0] * sinf(yaw) + n[2] * cosf(yaw);
					N[k][1] = n[1];
					L[k][0] = (P[k][0] * S[2] - P[k][2] * S[0]) / hh * SK + SM / 2;
					L[k][1] = (P[k][1] * hh - (P[k][0] * S[0] + P[k][2] * S[2]) / hh * S[1]) * SK + SM / 2;
					L[k][2] = P[k][0] * S[0] + P[k][1] * S[1] + P[k][2] * S[2];
					if (!pass)
					{
						X[k] = L[k][0];
						Y[k] = L[k][1];
						Z[k] = L[k][2];
					}
					else
					{
						float yy = P[k][1] - cy;
						X[k] = P[k][0] * sc + W / 2;
						Y[k] = H / 2 - (yy * cosf(pt) - P[k][2] * sinf(pt)) * sc;
						Z[k] = P[k][2] * cosf(pt) + yy * sinf(pt);
					}
				}
				int ww = pass ? W : SM, hhh = pass ? H : SM;
				float ar = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
				if (fabsf(ar) < 1e-7f)
				{
					continue;
				}
				if (mi < 0 && !pass)
				{
					continue;
				}
				float du = fmaxf(fabsf(q[1].uv[0] - q[0].uv[0]) + fabsf(q[2].uv[0] - q[0].uv[0]), 0),
				      dv = fabsf(q[1].uv[1] - q[0].uv[1]) + fabsf(q[2].uv[1] - q[0].uv[1]);
				int l = (int)(sqrtf(du * dv * AS * (float)AS * .5f / fabsf(ar)) + .5f);
				if (l < 1)
				{
					l = 1;
				}
				if (l > 24)
				{
					l = 24;
				}
				int x0 = fmaxf(0, floorf(fminf(X[0], fminf(X[1], X[2])))), x1 = fminf(ww - 1, ceilf(fmaxf(X[0], fmaxf(X[1], X[2])))),
				    y0 = fmaxf(0, floorf(fminf(Y[0], fminf(Y[1], Y[2])))), y1 = fminf(hhh - 1, ceilf(fmaxf(Y[0], fmaxf(Y[1], Y[2]))));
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
						if (z <= (pass ? zb[y][x] : sh[y][x]))
						{
							continue;
						}
						float col[3] = {.10f, .17f, .05f};
						if (fol)
						{
							if (!tex(
							        b0 * q[0].uv[0] + b1 * q[1].uv[0] + b2 * q[2].uv[0], b0 * q[0].uv[1] + b1 * q[1].uv[1] + b2 * q[2].uv[1], l, col))
							{
								continue;
							}
						}
						else if (mi >= 0)
						{
							col[0] = .17f;
							col[1] = .14f;
							col[2] = .11f;
						}
						if (!pass)
						{
							sh[y][x] = z;
							continue;
						}
						zb[y][x] = z;
						float n[3], pw[3];
						for (int k = 0; k < 3; k++)
						{
							n[k] = b0 * N[0][k] + b1 * N[1][k] + b2 * N[2][k];
							pw[k] = b0 * P[0][k] + b1 * P[1][k] + b2 * P[2][k];
						}
						float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-6f;
						for (int k = 0; k < 3; k++)
						{
							n[k] /= nl;
						}
						float d = n[0] * S[0] + n[1] * S[1] + n[2] * S[2];
						if (fol)
						{
							d = .25f + .75f * fabsf(d);
						}
						if (d < 0)
						{
							d = 0;
						}
						float lx = (pw[0] * S[2] - pw[2] * S[0]) / hh * SK + SM / 2,
						      ly = (pw[1] * hh - (pw[0] * S[0] + pw[2] * S[2]) / hh * S[1]) * SK + SM / 2,
						      lz = pw[0] * S[0] + pw[1] * S[1] + pw[2] * S[2], lit = 0;
						for (int j = -1; j <= 1; j++)
						{
							for (int k = -1; k <= 1; k++)
							{
								int X1 = lx + j * 1.5f, Y1 = ly + k * 1.5f;
								lit += X1 < 0 || Y1 < 0 || X1 >= SM || Y1 >= SM || sh[Y1][X1] < lz + .05f ? 1 : 0;
							}
						}
						lit /= 9;
						float e[3];
						for (int k = 0; k < 3; k++)
						{
							static const float sun[3] = {2.5f, 2.35f, 2.05f}, sky[3] = {.62f, .74f, .95f};
							e[k] = col[k] * (sun[k] * d * (fol ? .12f + .88f * lit : lit) + sky[k] * (.55f + .45f * n[1]));
							im[y][x][k] = e[k];
						}
					}
				}
			}
		}
	}
	for (int k = 0; k < (int)(1.8f * sc); k++)
	{
		for (int i = 0; i < 5; i++)
		{
			int y = H / 2 + (int)((cy)*sc * cosf(pt)) - k, x = (int)(W * .04f) + i;
			if (y >= 0 && y < H)
			{
				for (int j = 0; j < 3; j++)
				{
					im[y][x][j] = (k * 10 / (int)(1.8f * sc)) % 2 ? .9f : (j ? 0 : .8f);
				}
			}
		}
	}
	FILE *o = fopen(a[1], "wb");
	fprintf(o, "P6 %d %d 255\n", W, H);
	for (int y = 0; y < H; y++)
	{
		for (int x = 0; x < W; x++)
		{
			for (int k = 0; k < 3; k++)
			{
				float q = im[y][x][k];
				q = q * (1 + q * .12f) / (1 + q * .75f);
				fputc((int)(255 * powf(fminf(q, 1), 1 / 2.2f)), o);
			}
		}
	}
	return 0;
}
