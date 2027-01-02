// A prop or a building on the CPU: textured (triplanar, alpha), a shadow map
//   prop_view OUT.ppm FILE.pobj DATA LEVEL YAW PITCH ZOOM MIDDLE_HEIGHT MIDDLE_X (BIG, SK, WL: environment)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdint.h>
#include <stdbool.h>
#include "object_format.h"
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#define W 1600
#define H 1600
#define SM 3000
typedef struct
{
	int w, h, n;
	unsigned char *m[14];
} tex_t;
static tex_t none;
static float zb[H][W], im[H][W][3], sh[SM][SM];
static void load(tex_t *t, const char *d, const char *n)
{
	char p[600];
	int c;
	snprintf(p, 600, "%s/%s", d, n);
	t->m[0] = stbi_load(p, &t->w, &t->h, &c, 4);
	if (!t->m[0])
	{
		printf("no %s\n", p);
		t->w = t->h = 1;
		t->m[0] = malloc(4);
		memset(t->m[0], 128, 4);
	}
	t->n = 1;
	int w = t->w, h = t->h;
	while (w > 1 && h > 1 && t->n < 13)
	{
		unsigned char *q = malloc((size_t)(w / 2) * (h / 2) * 4), *s = t->m[t->n - 1];
		for (int y = 0; y < h / 2; y++)
		{
			for (int x = 0; x < w / 2; x++)
			{
				float A = 0, C[3] = {0};
				for (int k = 0; k < 4; k++)
				{
					unsigned char *o = s + 4 * ((size_t)(y * 2 + k / 2) * w + x * 2 + k % 2);
					A += o[3];
					for (int j = 0; j < 3; j++)
					{
						C[j] += o[j] * (o[3] + .01f);
					}
				}
				for (int j = 0; j < 3; j++)
				{
					q[4 * ((size_t)y * (w / 2) + x) + j] = C[j] / (A + .04f);
				}
				q[4 * ((size_t)y * (w / 2) + x) + 3] = A / 4;
			}
		}
		t->m[t->n++] = q;
		w /= 2;
		h /= 2;
	}
}
static void smp(const tex_t *t, float u, float v, float lod, float o[4])
{
	if (!t || t->w < 1 || t->h < 1 || t->n < 1)
	{
		o[0] = o[1] = o[2] = .35f;
		o[3] = 1;
		return;
	}
	int l = lod < 0 ? 0 : (int)(lod + .5f);
	if (l > t->n - 1)
	{
		l = t->n - 1;
	}
	int w = t->w >> l, h = t->h >> l;
	float x = u * w - .5f, y = v * h - .5f;
	int ix = floorf(x), iy = floorf(y);
	x -= ix;
	y -= iy;
	for (int j = 0; j < 4; j++)
	{
		o[j] = 0;
	}
	for (int k = 0; k < 4; k++)
	{
		int a = ((ix + k % 2) % w + w) % w, b = ((iy + k / 2) % h + h) % h;
		float f = (k % 2 ? x : 1 - x) * (k / 2 ? y : 1 - y);
		unsigned char *s = t->m[l] + 4 * ((size_t)b * w + a);
		for (int j = 0; j < 4; j++)
		{
			o[j] += f * s[j] / 255;
		}
	}
}
int main(int c, char **a)
{
	FILE *f = fopen(a[2], "rb");
	object_file_header_t h;
	fread(&h, sizeof h, 1, f);
	object_file_vertex_t *v = malloc(h.vertex_count * sizeof *v);
	fread(v, sizeof *v, h.vertex_count, f);
	if (h.flags & OBJECT_FILE_WEATHERING)
	{
		fseek(f, (long)h.vertex_count * sizeof(object_file_weathering_vertex_t), SEEK_CUR);
	}
	uint32_t *ix = malloc(h.index_count * 4);
	fread(ix, 4, h.index_count, f);
	object_file_material_t m[24];
	fread(m, sizeof *m, h.material_count, f);
	static tex_t t[80];
	for (unsigned i = 0; i < h.texture_count; i++)
	{
		object_file_texture_t q;
		char n[1024];
		fread(&q, sizeof q, 1, f);
		fread(n, 1, q.compressed_size, f);
		load(&t[i], a[3], n);
	}
	int lev = atoi(a[4]);
	float yaw = atof(a[5]) * .0174533f, pt = atof(a[6]) * .0174533f, zoom = atof(a[7]), cy = atof(a[8]);
	float big = getenv("BIG") ? atof(getenv("BIG")) : 12, cxm = atof(a[9]), SK = getenv("SK") ? atof(getenv("SK")) : 110,
	      WL = getenv("WATER") ? atof(getenv("WATER")) : -1.2f, sc = H / big * zoom;
	float S[3] = {.55f, .60f, .58f};
	float hh = sqrtf(S[0] * S[0] + S[2] * S[2]);
	for (int y = 0; y < H; y++)
	{
		for (int x = 0; x < W; x++)
		{
			zb[y][x] = -1e9;
			im[y][x][0] = .50f;
			im[y][x][1] = .62f;
			im[y][x][2] = .78f;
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
			size_t from = 0, cnt = 36;
			if (mi >= 0)
			{
				from = m[mi].index_offset;
				cnt = m[mi].index_count;
				if (lev > 0)
				{
					from += cnt;
					for (int k = 0; k < lev - 1; k++)
					{
						from += m[mi].lod_index_count[k];
					}
					cnt = m[mi].lod_index_count[lev - 1];
				}
			}
			for (size_t i = 0; i < cnt; i += 3)
			{
				object_file_vertex_t g[3];
				if (mi < 0)
				{
					static const float q[6][2] = {{0, 0}, {0, 1}, {1, 1}, {0, 0}, {1, 1}, {1, 0}};
					int strip = i / 6;
					float LL = cxm * 2;
					float X0[8] = {-25, 0.9f, 2.9f, 6.5f, 8.5f, 25, 1.6f, 7.8f}, Y0[8] = {0, 0, -1.7f, -1.7f, 0, 0, -1.1f, -1.1f};
					if (strip == 5)
					{
						strip = 6;
					}
					(void)LL;
					memset(g, 0, sizeof g);
					for (int k = 0; k < 3; k++)
					{
						int e = q[i % 6 + k][0] > 0;
						g[k].position[0] = X0[strip + e];
						g[k].position[1] = Y0[strip + e];
						g[k].position[2] = q[i % 6 + k][1] * 40 - 20;
						float dx = X0[strip + 1] - X0[strip], dy = Y0[strip + 1] - Y0[strip];
						float l = sqrtf(dx * dx + dy * dy);
						g[k].normal[0] = -dy / l;
						g[k].normal[1] = dx / l;
					}
				}
				else
				{
					for (int k = 0; k < 3; k++)
					{
						g[k] = v[ix[from + i + k]];
					}
				}
				float X[3], Y[3], Z[3], P[3][3], N[3][3], L[3][3];
				for (int k = 0; k < 3; k++)
				{
					float pp[3] = {g[k].position[0] - cxm, g[k].position[1], g[k].position[2]};
					float *p = pp, *n = g[k].normal;
					P[k][0] = p[0] * cosf(yaw) - p[2] * sinf(yaw);
					P[k][2] = p[0] * sinf(yaw) + p[2] * cosf(yaw);
					P[k][1] = p[1];
					N[k][0] = n[0] * cosf(yaw) - n[2] * sinf(yaw);
					N[k][2] = n[0] * sinf(yaw) + n[2] * cosf(yaw);
					N[k][1] = n[1];
					L[k][0] = (P[k][0] * S[2] - P[k][2] * S[0]) / hh * SK + SM / 2;
					L[k][1] = (P[k][1] * hh - (P[k][0] * S[0] + P[k][2] * S[2]) / hh * S[1]) * SK + SM / 3;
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
				int PW = pass ? W : SM, PH = pass ? H : SM;
				float D = (X[1] - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (Y[1] - Y[0]);
				if (fabsf(D) < 1e-9f)
				{
					continue;
				}
				if (mi >= 0 && !strcmp(m[mi].name, "collision"))
				{
					break;
				}
				bool cut = mi >= 0 && (m[mi].flags & OBJECT_MATERIAL_ALPHA_TESTED), tri = mi >= 0 && (m[mi].flags & OBJECT_MATERIAL_TRIPLANAR);
				// back faces culled as the game does (counter clockwise in front)
				if (pass && mi >= 0 && !(m[mi].flags & OBJECT_MATERIAL_DOUBLE_SIDED) && D > 0)
				{
					continue;
				}
				float x0 = fmaxf(floorf(fminf(X[0], fminf(X[1], X[2]))), 0), x1 = fminf(ceilf(fmaxf(X[0], fmaxf(X[1], X[2]))), PW - 1),
				      y0 = fmaxf(floorf(fminf(Y[0], fminf(Y[1], Y[2]))), 0), y1 = fminf(ceilf(fmaxf(Y[0], fmaxf(Y[1], Y[2]))), PH - 1);
				const tex_t *C = mi >= 0 ? ((int)m[mi].base_color_texture >= 0 && m[mi].base_color_texture < h.texture_count
				                                   ? &t[m[mi].base_color_texture]
				                                   : &none)
				                         : NULL,
				            *R =
				                mi >= 0 ? ((int)m[mi].orm_texture >= 0 && m[mi].orm_texture < h.texture_count ? &t[m[mi].orm_texture] : &none) : NULL,
				            *NM = mi >= 0
				                      ? ((int)m[mi].normal_texture >= 0 && m[mi].normal_texture < h.texture_count ? &t[m[mi].normal_texture] : &none)
				                      : NULL;
				float lod = 0;
				if (mi >= 0)
				{
					if (tri)
					{
						lod = log2f(C->w / m[mi].triplanar_meters / (pass ? sc : SK));
					}
					else
					{
						float ua =
						    fabsf((g[1].uv[0] - g[0].uv[0]) * (g[2].uv[1] - g[0].uv[1]) - (g[2].uv[0] - g[0].uv[0]) * (g[1].uv[1] - g[0].uv[1])) *
						    C->w * C->h;
						lod = .5f * log2f(ua / fabsf(D) + 1e-9f);
					}
				}
				for (int y = y0; y <= y1; y++)
				{
					for (int x = x0; x <= x1; x++)
					{
						float px = x + .5f, py = y + .5f, b = ((px - X[0]) * (Y[2] - Y[0]) - (X[2] - X[0]) * (py - Y[0])) / D,
						      e = ((X[1] - X[0]) * (py - Y[0]) - (px - X[0]) * (Y[1] - Y[0])) / D, q = 1 - b - e;
						if (b < 0 || e < 0 || q < 0)
						{
							continue;
						}
						float z = q * Z[0] + b * Z[1] + e * Z[2];
						float *zz = pass ? &zb[y][x] : &sh[y][x];
						if (z <= *zz)
						{
							continue;
						}
						float w3[3] = {q, b, e}, col[4] = {.33f, .45f, .20f, 1}, o[4] = {1, 1, 1, 1}, nm[4] = {.5f, .5f, 1, 1};
						float n[3] = {0}, wp[3] = {0}, l[3] = {0}, on[3] = {0}, T[4] = {0};
						for (int k = 0; k < 3; k++)
						{
							for (int j = 0; j < 3; j++)
							{
								n[j] += w3[k] * N[k][j];
								on[j] += w3[k] * g[k].normal[j];
								wp[j] += w3[k] * g[k].position[j];
								l[j] += w3[k] * L[k][j];
								T[j] += w3[k] * g[k].tangent[j];
							}
						}
						T[3] = g[0].tangent[3];
						if (mi >= 0)
						{
							if (tri)
							{
								float ww[3], s = 0;
								for (int j = 0; j < 3; j++)
								{
									ww[j] = powf(fabsf(on[j]), 6);
									s += ww[j];
								}
								for (int j = 0; j < 4; j++)
								{
									col[j] = o[j] = 0;
								}
								float M = m[mi].triplanar_meters;
								float U[3][2] = {{wp[2] / M, -wp[1] / M}, {wp[0] / M, wp[2] / M}, {wp[0] / M, -wp[1] / M}};
								for (int j = 0; j < 3; j++)
								{
									float r[4];
									if (ww[j] / s < .02f)
									{
										continue;
									}
									smp(C, U[j][0], U[j][1], lod, r);
									for (int k = 0; k < 4; k++)
									{
										col[k] += r[k] * ww[j] / s;
									}
									smp(R, U[j][0], U[j][1], lod, r);
									for (int k = 0; k < 4; k++)
									{
										o[k] += r[k] * ww[j] / s;
									}
								}
							}
							else
							{
								float u = 0, vv = 0;
								for (int k = 0; k < 3; k++)
								{
									u += w3[k] * g[k].uv[0];
									vv += w3[k] * g[k].uv[1];
								}
								smp(C, u, vv, lod, col);
								if (cut && col[3] * (1 + .25f * fmaxf(lod, 0)) < .5f)
								{
									continue;
								}
								smp(R, u, vv, lod, o);
								smp(NM, u, vv, lod, nm);
								float tt[3] = {T[0] * cosf(yaw) - T[2] * sinf(yaw), T[1], T[0] * sinf(yaw) + T[2] * cosf(yaw)};
								float B[3] = {
								    (n[1] * tt[2] - n[2] * tt[1]) * T[3], (n[2] * tt[0] - n[0] * tt[2]) * T[3], (n[0] * tt[1] - n[1] * tt[0]) * T[3]};
								float nx = nm[0] * 2 - 1, ny = nm[1] * 2 - 1, nz = nm[2] * 2 - 1;
								if (n[2] * cosf(pt) + n[1] * sinf(pt) < 0 && cut && !(m[mi].flags & 8))
								{
									for (int j = 0; j < 3; j++)
									{
										n[j] = -n[j];
									}
								}
								for (int j = 0; j < 3; j++)
								{
									n[j] = n[j] * nz + tt[j] * nx + B[j] * ny;
								}
							}
							for (int j = 0; j < 3; j++)
							{
								col[j] = powf(col[j], 2.2f);
							}
						}
						else
						{
							for (int j = 0; j < 3; j++)
							{
								col[j] = powf(col[j], 2.2f);
							}
						}
						*zz = z;
						if (!pass)
						{
							continue;
						}
						float ln = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
						for (int j = 0; j < 3; j++)
						{
							n[j] /= ln;
						}
						float lit = 0;
						for (int A = -1; A <= 1; A++)
						{
							for (int B = -1; B <= 1; B++)
							{
								int p = l[0] + A * 1.2f, r = l[1] + B * 1.2f;
								if (p >= 0 && r >= 0 && p < SM && r < SM)
								{
									lit += sh[r][p] < l[2] + .035f;
								}
							}
						}
						lit /= 9;
						float nd = n[0] * S[0] + n[1] * S[1] + n[2] * S[2];
						if (cut)
						{
							nd = nd * .6f + .4f;
						}
						nd = fmaxf(0, nd);
						float am = (.55f + .45f * n[1]) * o[0];
						for (int k = 0; k < 3; k++)
						{
							float sun[3] = {2.5f, 2.25f, 1.85f}, sky[3] = {.42f, .50f, .62f};
							float r = col[k] * (sun[k] * nd * lit + sky[k] * am);
							r = r / (1 + r * .25f);
							im[y][x][k] = powf(fminf(r, 1), 1 / 2.2f);
						}
					}
				}
			}
		}
	}
	f = fopen(a[1], "wb");
	fprintf(f, "P6 %d %d 255\n", W / 2, H / 2);
	for (int y = 0; y < H / 2; y++)
	{
		for (int x = 0; x < W / 2; x++)
		{
			for (int k = 0; k < 3; k++)
			{
				float s = 0;
				for (int j = 0; j < 4; j++)
				{
					s += im[y * 2 + j / 2][x * 2 + j % 2][k];
				}
				fputc((int)(s / 4 * 255 + .5f), f);
			}
		}
	}
	fclose(f);
	return 0;
}
