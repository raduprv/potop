// A stream's bed and the land round it on the CPU, from a dump a test build
// of engine/place_river.c writes (RIVER_DUMP in the environment names it,
// else river.bin): one after the other, two int32 (the map's size, points),
// size * size int32 heights, size * size uint8 soils, 8 floats a point (0, 1:
// x, z; 2, 3: the way across; 5: the bed's height; 7: 1 at the bridge)
//   terrain_view OUT.ppm WHICH_DUMP POINT BACK SIDE HEIGHT [WATER_METERS]
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <string.h>
int size, ns;
int32_t *H;
float (*S)[7];
int nv[10], ni[10];
float *V[10];
uint32_t *I[10];
#define W 1100
#define HH 620
static float zb[W * HH];
static unsigned char im[W * HH * 3];
float ex, ey, ez, f[3], r[3], u[3];
static int proj(const float *p, float *o)
{
	float d[3] = {p[0] - ex, p[1] - ey, p[2] - ez};
	float z = d[0] * f[0] + d[1] * f[1] + d[2] * f[2];
	if (z < .3)
	{
		return 0;
	}
	float k = W * .75f / z;
	o[0] = W / 2 + k * (d[0] * r[0] + d[1] * r[1] + d[2] * r[2]);
	o[1] = HH / 2 - k * (d[0] * u[0] + d[1] * u[1] + d[2] * u[2]);
	o[2] = z;
	return 1;
}
static void tri(const float *a, const float *b, const float *c, int rock)
{
	float A[3], B[3], C[3];
	if (!proj(a, A) || !proj(b, B) || !proj(c, C))
	{
		return;
	}
	float e1[3], e2[3], n[3];
	for (int k = 0; k < 3; k++)
	{
		e1[k] = b[k] - a[k];
		e2[k] = c[k] - a[k];
	}
	n[0] = e1[1] * e2[2] - e1[2] * e2[1];
	n[1] = e1[2] * e2[0] - e1[0] * e2[2];
	n[2] = e1[0] * e2[1] - e1[1] * e2[0];
	float l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-9;
	for (int k = 0; k < 3; k++)
	{
		n[k] /= l;
	}
	if (n[0] * (ex - a[0]) + n[1] * (ey - a[1]) + n[2] * (ez - a[2]) < 0)
	{
		for (int k = 0; k < 3; k++)
		{
			n[k] = -n[k];
		}
	}
	float s = n[0] * .45f + n[1] * .7f + n[2] * .55f;
	s = .35f + .65f * (s > 0 ? s : 0);
	float col[3];
	if (rock == 1)
	{
		col[0] = 175;
		col[1] = 168;
		col[2] = 158;
	}
	else if (rock == 2)
	{
		col[0] = 70;
		col[1] = 110;
		col[2] = 135;
	}
	else if (rock == 3)
	{
		col[0] = 205;
		col[1] = 185;
		col[2] = 130;
	}
	else
	{
		float sl = n[1] < 0 ? 0 : n[1];
		float g = sl > .85 ? 1 : sl < .6 ? 0 : (sl - .6f) / .25f;
		col[0] = 130 + (95 - 130) * g;
		col[1] = 100 + (140 - 100) * g;
		col[2] = 75 + (65 - 75) * g;
	}
	int x0 = fmaxf(0, fminf(A[0], fminf(B[0], C[0]))), x1 = fminf(W - 1, fmaxf(A[0], fmaxf(B[0], C[0])) + 1),
	    y0 = fmaxf(0, fminf(A[1], fminf(B[1], C[1]))), y1 = fminf(HH - 1, fmaxf(A[1], fmaxf(B[1], C[1])) + 1);
	float ar = (B[0] - A[0]) * (C[1] - A[1]) - (C[0] - A[0]) * (B[1] - A[1]);
	if (fabsf(ar) < 1e-9)
	{
		return;
	}
	for (int y = y0; y <= y1; y++)
	{
		for (int x = x0; x <= x1; x++)
		{
			float px = x + .5f, py = y + .5f;
			float w1 = ((px - A[0]) * (C[1] - A[1]) - (C[0] - A[0]) * (py - A[1])) / ar,
			      w2 = ((B[0] - A[0]) * (py - A[1]) - (px - A[0]) * (B[1] - A[1])) / ar;
			if (w1 < 0 || w2 < 0 || w1 + w2 > 1)
			{
				continue;
			}
			float iz = (1 - w1 - w2) / A[2] + w1 / B[2] + w2 / C[2];
			if (iz > zb[y * W + x])
			{
				zb[y * W + x] = iz;
				float fog = 1 - expf(-1 / iz / 260);
				for (int k = 0; k < 3; k++)
				{
					im[(y * W + x) * 3 + k] = fminf(255, col[k] * s * (1 - fog) + 200 * fog);
				}
			}
		}
	}
}
static float h(float x, float z)
{
	int i = x, j = z;
	if (i < 0)
	{
		i = 0;
	}
	if (j < 0)
	{
		j = 0;
	}
	if (i > size - 2)
	{
		i = size - 2;
	}
	if (j > size - 2)
	{
		j = size - 2;
	}
	float a = x - i, b = z - j;
#define G(i, j) (H[(j) * size + (i)] * 1e-5f)
	return (G(i, j) * (1 - a) + G(i + 1, j) * a) * (1 - b) + (G(i, j + 1) * (1 - a) + G(i + 1, j + 1) * a) * b;
}

static uint8_t *So;
static float (*P)[8];
static void box(float mx, float mz, float ax, float az, float u0, float u1, float y0, float y1, float w)
{
	float q[8][3];
	for (int k = 0; k < 8; k++)
	{
		float U = k & 1 ? u1 : u0, v = k & 2 ? w : -w;
		q[k][0] = mx + ax * U - az * v;
		q[k][2] = mz + az * U + ax * v;
		q[k][1] = k & 4 ? y1 : y0;
	}
	int F[6][4] = {{0, 1, 3, 2}, {4, 5, 7, 6}, {0, 1, 5, 4}, {2, 3, 7, 6}, {0, 2, 6, 4}, {1, 3, 7, 5}};
	for (int k = 0; k < 6; k++)
	{
		tri(q[F[k][0]], q[F[k][1]], q[F[k][2]], 1);
		tri(q[F[k][0]], q[F[k][2]], q[F[k][3]], 1);
	}
}
int main(int c, char **v)
{
	FILE *q = fopen(getenv("RIVER_DUMP") ? getenv("RIVER_DUMP") : "river.bin", "rb");
	int want = atoi(v[2]);
	int hd[2];
	for (int n = 0;; n++)
	{
		if (fread(hd, 4, 2, q) != 2)
		{
			break;
		}
		size = hd[0];
		H = malloc(4l * size * size);
		So = malloc(size * size);
		P = malloc(32l * hd[1] + 1);
		fread(H, 4, size * size, q);
		fread(So, 1, size * size, q);
		fread(P, 32, hd[1], q);
		if (n == want)
		{
			break;
		}
	}
	int n = atoi(v[3]);
	if (n < 0)
	{
		for (int i = 0; i < hd[1]; i++)
		{
			if (P[i][7] > .9999)
			{
				n = i + 9;
				break;
			}
		}
		if (n < 0)
		{
			n = hd[1] / 2;
		}
	}
	float back = atof(v[4]), sd = atof(v[5]), hh = atof(v[6]);
	float *t = P[n];
	ex = t[0] + t[2] * sd + t[3] * back;
	ez = t[1] + t[3] * sd - t[2] * back;
	ey = h(ex, ez) + hh;
	float ty = t[5] + 1.5f;
	f[0] = t[0] - ex;
	f[1] = ty - ey;
	f[2] = t[1] - ez;
	float l = sqrtf(f[0] * f[0] + f[1] * f[1] + f[2] * f[2]);
	for (int k = 0; k < 3; k++)
	{
		f[k] /= l;
	}
	r[0] = -f[2];
	r[2] = f[0];
	l = sqrtf(r[0] * r[0] + r[2] * r[2]);
	r[0] /= l;
	r[2] /= l;
	u[0] = r[1] * f[2] - r[2] * f[1];
	u[1] = r[2] * f[0] - r[0] * f[2];
	u[2] = r[0] * f[1] - r[1] * f[0];
	for (int i = 0; i < W * HH; i++)
	{
		im[i * 3] = 165;
		im[i * 3 + 1] = 195;
		im[i * 3 + 2] = 225;
	}
	int R = 260;
	for (int j = ez - R; j < ez + R; j++)
	{
		for (int i = ex - R; i < ex + R; i++)
		{
			if (i < 0 || j < 0 || i > size - 2 || j > size - 2)
			{
				continue;
			}
			float a[3] = {i, G(i, j), j}, b[3] = {i + 1, G(i + 1, j), j}, d[3] = {i, G(i, j + 1), j + 1}, e[3] = {i + 1, G(i + 1, j + 1), j + 1};
			int m = So[j * size + i] == 0 ? 3 : 0;
			tri(a, b, d, m);
			tri(b, e, d, m);
		}
	}
	if (c > 7)
	{
		for (int i = 0; i + 1 < hd[1]; i++)
		{
			float *a = P[i], *b = P[i + 1], e = atof(v[7]), g = 5;
			float A[3] = {a[0] + a[2] * g, a[5] + e, a[1] + a[3] * g}, B[3] = {a[0] - a[2] * g, a[5] + e, a[1] - a[3] * g},
			      C[3] = {b[0] + b[2] * g, b[5] + e, b[1] + b[3] * g}, D[3] = {b[0] - b[2] * g, b[5] + e, b[1] - b[3] * g};
			tri(A, B, C, 2);
			tri(B, D, C, 2);
		}
	}
	for (int i = 0; i < hd[1]; i++)
	{
		if (P[i][7] > .9999)
		{
			t = P[i + 9];
			float L = h(t[0] + t[2] * 6.5, t[1] + t[3] * 6.5);
			printf("bridge level %.2f bed %.2f other %.2f\n", L, t[5], h(t[0] - t[2] * 6.5, t[1] - t[3] * 6.5));
			box(t[0], t[1], t[2], t[3], -5, 5, L - .5, L, 1.8);
			box(t[0], t[1], t[2], t[3], -5, -3.2, L - 4.2, L, 1.8);
			box(t[0], t[1], t[2], t[3], 3.2, 5, L - 4.2, L, 1.8);
			break;
		}
	}
	FILE *o = fopen(v[1], "wb");
	fprintf(o, "P6 %d %d 255\n", W, HH);
	fwrite(im, 1, sizeof im, o);
}
