// See rock_parts.h

#include <math.h>
#include <string.h>

#include "rock_noise.h"
#include "rock_parts.h"

#define TURN 6.2831853f
#define SHEET_TALL POLES_SHEET_TALL

float part_chance(assembly_t *assembly)
{
	return random_of(assembly->seed * 7919u + 3u, assembly->drawn++);
}

float part_any(assembly_t *assembly)
{
	return 2.0f * part_chance(assembly) - 1.0f;
}

void part_turned(const assembly_t *assembly, const float in[3], float out[3])
{
	for (int k = 0; k < 3; k++)
	{
		out[k] = in[0] * assembly->axes[0][k] + in[1] * assembly->axes[1][k] + in[2] * assembly->axes[2][k];
	}
}

void part_placed(const assembly_t *assembly, const float in[3], float out[3])
{
	float moved[3];

	part_turned(assembly, in, moved);
	for (int k = 0; k < 3; k++)
	{
		out[k] = moved[k] + assembly->origin[k];
	}
}

// What follows stands there, turned by so much about y, then x (radians)
void part_stand(assembly_t *assembly, const float base[3], float x, float y, float z, float about_y, float about_x)
{
	float cy = cosf(about_y), sy = sinf(about_y), cx = cosf(about_x), sx = sinf(about_x);
	const float axes[3][3] = { { cy, 0.0f, -sy }, { sy * sx, cx, cy * sx }, { sy * cx, -sx, cy * cx } };

	memcpy(assembly->axes, axes, sizeof(axes));
	assembly->origin[0] = base[0] + x;
	assembly->origin[1] = base[1] + y;
	assembly->origin[2] = base[2] + z;
}

uint32_t part_vertex(assembly_t *assembly, const float at[3], const float normal[3], const float tangent[3], float place, float s)
{
	float where[3], out[3], along[3];

	part_placed(assembly, at, where);
	part_turned(assembly, normal, out);
	part_turned(assembly, tangent, along);
	return add_vertex(assembly->mesh, where, out, along, place / 2048.0f, s / SHEET_TALL);
}

// A flat face, its corners in order round it, s growing up it
void part_face(assembly_t *assembly, const float corners[4][3], const float normal[3], const float tangent[3], const float places[4][2])
{
	uint32_t made[4];

	for (int c = 0; c < 4; c++)
	{
		made[c] = part_vertex(assembly, corners[c], normal, tangent, places[c][0], places[c][1]);
	}
	add_quad(assembly->mesh, made[0], made[1], made[2], made[3]);
}

// A round thing through places with radii, its skin some strip's, wrapped
// once round it: iron, the roast, burnt wood
void part_tube(assembly_t *assembly, const float (*path)[4], int count, int sides_most, float left, float width, float from, bool caps)
{
	int sides = assembly->level == 0 ? sides_most : (assembly->level == 1 ? (sides_most * 2 + 2) / 3 : (assembly->level == 2 ? 5 : 4));
	int step = assembly->level < 2 || count < 5 ? 1 : 2;
	uint32_t under[25] = { 0 }, now[25];
	float s = from, seam[3] = { 0.0f, -1.0f, 0.0f };
	uint32_t seed = hash(assembly->seed, assembly->drawn++, 3u, 9u);

	{
		float way[3] = { path[count - 1][0] - path[0][0], path[count - 1][1] - path[0][1], path[count - 1][2] - path[0][2] };

		unit(way);
		if (fabsf(way[1]) > 0.8f)
		{
			seam[1] = 0.0f;
			seam[2] = -1.0f;
		}
	}
	for (int i = 0; i < count; i = i + step < count || i == count - 1 ? i + step : count - 1)
	{
		int before = i > 0 ? i - step : 0, after = i + step < count ? i + step : count - 1;
		float way[3], side[3], up[3], along, slope;

		before = before < 0 ? 0 : before;
		for (int k = 0; k < 3; k++)
		{
			way[k] = path[after][k] - path[before][k];
		}
		slope = (path[after][3] - path[before][3]) / (sqrtf(dot(way, way)) + 1e-6f);
		unit(way);
		along = dot(seam, way);
		for (int k = 0; k < 3; k++)
		{
			side[k] = seam[k] - way[k] * along;
		}
		unit(side);
		cross(side, way, up);
		if (i > 0)
		{
			float moved[3] = { path[i][0] - path[before][0], path[i][1] - path[before][1], path[i][2] - path[before][2] };

			s += sqrtf(dot(moved, moved));
		}
		for (int c = 0; c <= sides; c++)
		{
			float angle = TURN * (float)(c % sides) / (float)sides, at[3], normal[3], tangent[3];
			float radius = path[i][3] * (1.0f + 0.07f * noise(cosf(angle) * 1.4f, sinf(angle) * 1.4f, s * 9.0f, seed));

			for (int k = 0; k < 3; k++)
			{
				float away = cosf(angle) * side[k] + sinf(angle) * up[k];

				at[k] = path[i][k] + away * radius;
				normal[k] = away - way[k] * slope;
				tangent[k] = -sinf(angle) * side[k] + cosf(angle) * up[k];
			}
			now[c] = part_vertex(assembly, at, normal, tangent, left + part_inset(width) + (width - 2.0f * part_inset(width)) * (float)c / (float)sides, s);
		}
		for (int c = 0; i > 0 && c < sides; c++)
		{
			add_quad(assembly->mesh, under[c], under[c + 1], now[c + 1], now[c]);
		}
		if (caps && (i == 0 || i == count - 1))
		{
			float normal[3] = { i == 0 ? -way[0] : way[0], i == 0 ? -way[1] : way[1], i == 0 ? -way[2] : way[2] }, at[3] = { path[i][0], path[i][1], path[i][2] };
			uint32_t heart = part_vertex(assembly, at, normal, side, left + 0.5f * width, s + 0.02f), rim[25];

			for (int c = 0; c < sides; c++)
			{
				float angle = TURN * (float)c / (float)sides, edge[3];

				for (int k = 0; k < 3; k++)
				{
					edge[k] = path[i][k] + path[i][3] * (cosf(angle) * side[k] + sinf(angle) * up[k]);
				}
				rim[c] = part_vertex(assembly, edge, normal, side, left + (0.5f + 0.30f * cosf(angle)) * width, s + 0.02f + 0.8f * path[i][3] * sinf(angle));
			}
			for (int c = 0; c < sides; c++)
			{
				add_triangle(assembly->mesh, heart, rim[c], rim[(c + 1) % sides]);
			}
		}
		memcpy(under, now, sizeof(under));
		if (i == count - 1)
		{
			break;
		}
	}
}


void part_lathe(assembly_t *assembly, const float base[3], const float way_in[3], const float (*profile)[2], int count, int sides_most, float left, float width, float meters, float from)
{
	float way[3] = { way_in[0], way_in[1], way_in[2] }, side[3], up[3], widest = 0.0f, s = from;
	int repeats, sides;

	unit(way);
	cross(way, fabsf(way[1]) > 0.8f ? (float[3]){ 1.0f, 0.0f, 0.0f } : (float[3]){ 0.0f, 1.0f, 0.0f }, side);
	unit(side);
	cross(side, way, up);
	for (int i = 0; i < count; i++)
	{
		widest = fmaxf(widest, profile[i][1]);
	}
	// (its strip as many times round it as keeps it its size)
	repeats = (int)(TURN * widest / (width * meters / 2048.0f) + 0.5f);
	repeats = repeats < 1 ? 1 : (repeats > 24 ? 24 : repeats);
	sides = assembly->level == 0 ? sides_most : (assembly->level == 1 ? sides_most * 2 / 3 : (assembly->level == 2 ? sides_most * 2 / 5 : sides_most / 4));
	sides = sides < 6 ? 6 : sides;
	if (repeats > sides)
	{
		repeats = sides;
	}
	sides = (sides + repeats - 1) / repeats * repeats;
	for (int i = 0; i + 1 < count; i++)
	{
		float steps[3][2], lengths[3], length;  // the piece before, this one, the one after

		for (int q = 0; q < 3; q++)
		{
			int k = i + q - 1;

			k = k < 0 ? 0 : (k + 2 > count ? count - 2 : k);
			steps[q][0] = profile[k + 1][0] - profile[k][0];
			steps[q][1] = profile[k + 1][1] - profile[k][1];
			length = sqrtf(steps[q][0] * steps[q][0] + steps[q][1] * steps[q][1]) + 1e-9f;
			steps[q][0] /= length;
			steps[q][1] /= length;
			lengths[q] = length;
		}
		length = sqrtf((profile[i + 1][0] - profile[i][0]) * (profile[i + 1][0] - profile[i][0]) + (profile[i + 1][1] - profile[i][1]) * (profile[i + 1][1] - profile[i][1]));
		for (int c = 0; c < sides; c++)
		{
			uint32_t made[4];
			int lap = c / (sides / repeats), in = c % (sides / repeats);

			for (int q = 0; q < 4; q++)
			{
				int along = q == 0 || q == 1 ? 0 : 1, round = q == 0 || q == 3 ? 0 : 1;
				float angle = TURN * (float)((c + round) % sides) / (float)sides, out[3], tangent[3], normal[3], at[3], step[2] = { steps[1][0], steps[1][1] };
				const float *other = along == 0 ? steps[0] : steps[2];

				// (smooth on into the next piece, unless it turns sharply there. The longer one has
				// more say: a wall beside a narrow rib stays as flat as it is, the rib is what is round)
				if (other[0] * step[0] + other[1] * step[1] > 0.60f)
				{
					float share = lengths[along == 0 ? 0 : 2] * lengths[along == 0 ? 0 : 2], own = lengths[1] * lengths[1];

					step[0] = own * step[0] + share * other[0];
					step[1] = own * step[1] + share * other[1];
				}
				for (int k = 0; k < 3; k++)
				{
					out[k] = cosf(angle) * side[k] + sinf(angle) * up[k];
					tangent[k] = -sinf(angle) * side[k] + cosf(angle) * up[k];
					normal[k] = out[k] * step[0] - way[k] * step[1];
					at[k] = base[k] + way[k] * profile[i + along][0] + out[k] * profile[i + along][1];
				}
				made[q] = part_vertex(assembly, at, normal, tangent, left + part_inset(width) + (width - 2.0f * part_inset(width)) * (float)(in + round) * (float)repeats / (float)sides, s + length * (float)along + assembly->lap * (float)lap);
			}
			add_quad(assembly->mesh, made[0], made[1], made[2], made[3]);
		}
		s += length;
	}
}
