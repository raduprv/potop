// Chain link: see rock_net.h

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "rock_net.h"
#include "rock_noise.h"

#define TURN 6.2831853f
#define HOOK 0.0020f                       // how far a wire reaches past the next one's

static const float coarser[PLANKS_LEVELS] = { NET_COARSER };

// A wire is a flattened coil: seen from the front it goes to and fro, up on
// the near side, back on the far side; each is hooked into the next one's
// bends
static float swing(float s, float *slope)
{
	const float round = 0.985f;
	float turn = TURN * s / NET_MESH, inner = round * sinf(turn), most = asinf(round), reach = 0.25f * NET_MESH + HOOK;

	*slope = reach * round * cosf(turn) * TURN / NET_MESH / (most * sqrtf(1.0f - inner * inner));
	return reach * asinf(inner) / most;
}

static bool paint(rock_net_picture_t *picture, int size, float meters, float wire)
{
	static const float zinc[3] = { 0.500f, 0.510f, 0.510f }, dull[3] = { 0.330f, 0.335f, 0.330f }, rust[3] = { 0.330f, 0.190f, 0.110f };
	size_t bytes = (size_t)size * (size_t)size * 4;

	picture->size = size;
	picture->color = malloc(bytes);
	picture->normal = malloc(bytes);
	picture->orm = malloc(bytes);
	if (picture->color == NULL || picture->normal == NULL || picture->orm == NULL)
	{
		return false;
	}
	#pragma omp parallel for schedule(static)
	for (int row = 0; row < size; row++)
	{
		for (int column = 0; column < size; column++)
		{
			size_t at = ((size_t)row * (size_t)size + (size_t)column) * 4;
			// (places on the picture grow to the left, seen from the front)
			float x = -((float)column + 0.5f) * meters / (float)size, s = ((float)row + 0.5f) * meters / (float)size;
			float slope, off = swing(s, &slope), lean = sqrtf(1.0f + slope * slope), top = -1.0f, best = 1e9f, normal[3] = { 0.0f, 0.0f, 1.0f }, color[3], under = 1.0f;
			float around = TURN * x / meters, rise = TURN * s / meters;
			// (two circles: it goes on beside and over itself)
			float broad = noise(cosf(around) * 1.7f + 3.0f * sinf(rise), sinf(around) * 1.7f, 2.0f * cosf(rise), 31001u), fine = noise(cosf(around) * 17.0f + 11.0f * sinf(rise), sinf(around) * 17.0f, 13.0f * cosf(rise), 31002u);
			float rusty, alpha;

			for (int k = -(int)(2.0f * meters / NET_MESH) - 2; k <= 2; k++)
			{
				// (one and the next are mirrored: their bends meet)
				float side = (k & 1) == 0 ? 1.0f : -1.0f, d = (x - ((float)k + 0.5f) * 0.5f * NET_MESH - side * off) / lean;
				float z = (side * slope > 0.0f ? 1.0f : -1.0f) * wire * fminf(fabsf(slope) * 1.5f, 1.0f);

				best = fminf(best, fabsf(d));
				if (fabsf(d) < wire)
				{
					float share = d / wire, height = z + wire * sqrtf(1.0f - share * share);

					if (height > top)
					{
						under = top > -1.0f ? 0.8f : 1.0f;
						top = height;
						normal[0] = share / lean;
						normal[1] = -share * side * slope / lean;
						normal[2] = sqrtf(fmaxf(1.0f - share * share, 0.0f));
					}
				}
			}
			// (rust where they rub, and here and there)
			rusty = smooth_step(0.15f, 0.65f, broad + 0.5f * fine + 0.75f * smooth_step(0.7f, 0.1f, fabsf(slope)) - 0.15f);
			memcpy(color, zinc, sizeof(color));
			for (int k = 0; k < 3; k++)
			{
				color[k] += (dull[k] - color[k]) * fminf(fmaxf(0.4f + 0.6f * fine, 0.0f), 1.0f);
				color[k] += (rust[k] - color[k]) * 0.65f * rusty;
				picture->color[at + (size_t)k] = (uint8_t)(fminf(fmaxf(color[k], 0.0f), 1.0f) * 255.0f + 0.5f);
			}
			alpha = 0.5f + (wire - best) / (meters / (float)size) * 0.5f;
			picture->color[at + 3] = (uint8_t)(fminf(fmaxf(alpha, 0.0f), 1.0f) * 255.0f + 0.5f);
			// (the bitangent is toward its foot)
			picture->normal[at] = (uint8_t)((-normal[0] * 0.5f + 0.5f) * 255.0f + 0.5f);
			picture->normal[at + 1] = (uint8_t)((-normal[1] * 0.5f + 0.5f) * 255.0f + 0.5f);
			picture->normal[at + 2] = (uint8_t)((normal[2] * 0.5f + 0.5f) * 255.0f + 0.5f);
			picture->normal[at + 3] = 255;
			picture->orm[at] = (uint8_t)(under * 255.0f);
			picture->orm[at + 1] = (uint8_t)((0.50f + 0.38f * rusty) * 255.0f);
			picture->orm[at + 2] = (uint8_t)(0.65f * (1.0f - rusty) * 255.0f);
			picture->orm[at + 3] = 255;
		}
	}
	return true;
}

bool net_paint(rock_textures_t *textures, int size)
{
	return paint(&textures->nets[0], size, NET_METERS, 0.0018f) && paint(&textures->nets[1], NET_FAR_SIZE, NET_FAR_METERS, 0.0012f);
}

static void net_place(const net_t *net, uint32_t seed, float across, float up, float out[3])
{
	float x = net->from[0] + (net->to[0] - net->from[0]) * across, y = net->from[1] + (net->to[1] - net->from[1]) * up;
	// (held all round)
	float loose = sinf(0.5f * TURN * across) * powf(fmaxf(sinf(0.5f * TURN * powf(up, 0.8f)), 0.0f), 0.8f);

	out[0] = x;
	out[1] = y;
	out[2] = loose * (net->bulge + net->hollow * noise(x * 1.9f, y * 1.9f, 0.5f, seed));
	if (net->torn[0] != 0.0f)
	{
		float a[2] = { net->corner[0] + net->torn[0], net->corner[1] }, b[2] = { net->corner[0], net->corner[1] + net->torn[1] };
		// (across the crease from a to b, towards the corner)
		float m[2] = { b[1] - a[1], a[0] - b[0] }, length = sqrtf(m[0] * m[0] + m[1] * m[1]), past;

		if (m[0] * (net->corner[0] - a[0]) + m[1] * (net->corner[1] - a[1]) < 0.0f)
		{
			length = -length;
		}
		m[0] /= length;
		m[1] /= length;
		past = m[0] * (x - a[0]) + m[1] * (y - a[1]);
		if (past > 0.0f)
		{
			float roll = fabsf(net->roll), angle = past / roll;

			out[0] += m[0] * (roll * sinf(angle) - past);
			out[1] += m[1] * (roll * sinf(angle) - past);
			out[2] += (net->roll < 0.0f ? -1.0f : 1.0f) * roll * (1.0f - cosf(angle));
		}
	}
}

void net_piece(assembly_t *assembly, const net_t *net)
{
	static const float shares[PLANKS_LEVELS] = { 1.0f, 0.5f, 0.34f, 0.2f };
	int columns = (int)ceilf((float)net->columns * shares[assembly->level]), rows = (int)ceilf((float)net->rows * shares[assembly->level]);
	uint32_t seed = assembly->seed * 977u + 13u, under[65] = { 0 }, now[65];
	float meters = (assembly->level < NET_FAR_LEVEL ? NET_METERS : NET_FAR_METERS) * coarser[assembly->level];

	columns = columns < 1 ? 1 : (columns > 64 ? 64 : columns);
	rows = rows < 1 ? 1 : rows;
	for (int j = 0; j <= rows; j++)
	{
		for (int i = 0; i <= columns; i++)
		{
			const float step = 0.004f;
			float across = (float)i / (float)columns, up = (float)j / (float)rows;
			float at[3], beside[3], over[3], right[3], rise[3], normal[3], tangent[3], placed[3], turned[3], way[3];
			float ax = across > 0.5f ? -step : step, uy = up > 0.5f ? -step : step;

			net_place(net, seed, across, up, at);
			net_place(net, seed, across + ax, up, beside);
			net_place(net, seed, across, up + uy, over);
			for (int k = 0; k < 3; k++)
			{
				right[k] = (beside[k] - at[k]) / ax;
				rise[k] = (over[k] - at[k]) / uy;
				tangent[k] = -right[k];
			}
			cross(right, rise, normal);
			unit(normal);
			unit(tangent);
			part_placed(assembly, at, placed);
			part_turned(assembly, normal, turned);
			part_turned(assembly, tangent, way);
			now[i] = add_vertex(assembly->mesh, placed, turned, way, -(net->from[0] + (net->to[0] - net->from[0]) * across) / meters,
				(net->from[1] + (net->to[1] - net->from[1]) * up) / meters);
		}
		for (int i = 0; j > 0 && i < columns; i++)
		{
			add_quad(assembly->mesh, under[i], under[i + 1], now[i + 1], now[i]);
		}
		memcpy(under, now, sizeof(under));
	}
}

void net_crumb(assembly_t *assembly)
{
	static const float corners[3][3] = { { 0.0f, -0.200f, 0.0f }, { 0.001f, -0.200f, 0.0f }, { 0.0f, -0.199f, 0.0f } };
	uint32_t made[3];

	for (int c = 0; c < 3; c++)
	{
		float placed[3];

		part_placed(assembly, corners[c], placed);
		made[c] = add_vertex(assembly->mesh, placed, (const float[3]){ 0.0f, 0.0f, 1.0f }, (const float[3]){ -1.0f, 0.0f, 0.0f }, -corners[c][0], corners[c][1]);
	}
	add_triangle(assembly->mesh, made[0], made[1], made[2]);
}

void net_wall(assembly_t *assembly, float left, float foot, float right, float head)
{
	const float half[3] = { 0.5f * (right - left), 0.5f * (head - foot), 0.02f }, middle[3] = { 0.5f * (left + right), 0.5f * (foot + head), 0.0f };

	for (int axis = 0; axis < 3; axis++)
	{
		for (int side = -1; side <= 1; side += 2)
		{
			int one = (axis + 1) % 3, other = (axis + 2) % 3;
			float normal[3] = { 0.0f, 0.0f, 0.0f }, tangent[3] = { 0.0f, 0.0f, 0.0f }, turned[3], way[3];
			uint32_t made[4];

			normal[axis] = (float)side;
			tangent[one] = 1.0f;
			part_turned(assembly, normal, turned);
			part_turned(assembly, tangent, way);
			for (int c = 0; c < 4; c++)
			{
				float at[3], placed[3];

				at[axis] = middle[axis] + half[axis] * (float)side;
				at[one] = middle[one] + half[one] * (c == 0 || c == 3 ? -1.0f : 1.0f);
				at[other] = middle[other] + half[other] * (c < 2 ? -1.0f : 1.0f);
				part_placed(assembly, at, placed);
				made[c] = add_vertex(assembly->mesh, placed, turned, way, 0.0f, 0.0f);
			}
			add_quad(assembly->mesh, made[0], made[1], made[2], made[3]);
		}
	}
}

static prop_material_t *next_material(prop_mesh_t *mesh, const char *name)
{
	prop_material_t *material = &mesh->materials[mesh->material_count++];

	memset(material, 0, sizeof(*material));
	strcpy(material->name, name);
	material->texture_meters = 1.0f;
	material->base_color[0] = material->base_color[1] = material->base_color[2] = 1.0f;
	material->metallic = 1.0f;
	material->roughness = 1.0f;
	material->first_index = mesh->index_count;
	return material;
}

void net_begin(prop_mesh_t *mesh, bool far)
{
	next_material(mesh, far ? "net_far" : "net")->cut_out = true;
}

void wall_begin(prop_mesh_t *mesh)
{
	next_material(mesh, "wall")->collision_only = true;
}

void net_level(prop_mesh_t *mesh, int level, size_t before)
{
	prop_material_t *material = &mesh->materials[mesh->material_count - 1];

	if (level == 0)
	{
		material->own_index_count = mesh->index_count - before;
	}
	else
	{
		material->lod_index_count[level - 1] = mesh->index_count - before;
	}
}
