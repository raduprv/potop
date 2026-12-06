// fragments.c - what breaks off a building and lies about (see fragments.h)

#include "fragments.h"

#include <math.h>
#include <string.h>

#define PI_F 3.14159265358979f
#define GRAVITY 9.81f
#define RAYS_PER_UPDATE 3000           // floors of new fragments looked up an update at most (the rest the next)
#define RECHECKS_PER_UPDATE 256        // lying fragments looked at again an update
#define STEEPEST_LYING 0.82f           // what is under one steeper than this (its normal's up, about 35 degrees) it slides off
#define SLIDE_SPEED 1.5f               // sliding off a slope at least this fast (meters a second)
#define LYING_LOOK_SECONDS 0.25f       // between two looks at the ones lying still (is any's time nearly up)
#define SINK_SECONDS 1.5f              // the last of its time lying: sinking out of sight
#define BOUNCE_SPEED 1.5f              // coming down faster than this (meters a second) it bounces
#define SHARDS_PER_PIECE_MAX 24
#define SLAB_CORNERS_MAX 16

typedef enum
{
	SHARD_GLASS,
	SHARD_WOOD,
	SHARD_BRICK,
	SHARD_ASH
} shard_kind_t;

static float clampf(float value, float low, float high)
{
	return value < low ? low : (value > high ? high : value);
}

static float maxf(float a, float b)
{
	return a > b ? a : b;
}

static float minf(float a, float b)
{
	return a < b ? a : b;
}

static float random_unit(fragments_t *fragments)
{
	uint32_t value = fragments->random_state;

	// (xorshift)
	if (value == 0)
	{
		value = 0x2545f491u;
	}
	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	fragments->random_state = value;
	return (float)(value & 0xffffff) / (float)0xffffff;
}

static float random_between(fragments_t *fragments, float low, float high)
{
	return low + (high - low) * random_unit(fragments);
}

static uint32_t scale_color(uint32_t color, float factor)
{
	uint32_t result = 0;

	for (int shift = 0; shift <= 16; shift += 8)
	{
		float channel = (float)((color >> shift) & 0xff) * factor;

		result |= (uint32_t)clampf(channel, 0.0f, 255.0f) << shift;
	}
	return result;
}

static void cross_3(const float a[3], const float b[3], float out[3])
{
	float result[3];

	result[0] = a[1] * b[2] - a[2] * b[1];
	result[1] = a[2] * b[0] - a[0] * b[2];
	result[2] = a[0] * b[1] - a[1] * b[0];
	memcpy(out, result, sizeof(result));
}

static void rotate_vector(const float rotation[4], const float vector[3], float out[3])
{
	float twice_cross[3];
	float second[3];
	float result[3];

	cross_3(rotation, vector, twice_cross);
	for (int k = 0; k < 3; k++)
	{
		twice_cross[k] *= 2.0f;
	}
	cross_3(rotation, twice_cross, second);
	for (int k = 0; k < 3; k++)
	{
		result[k] = vector[k] + rotation[3] * twice_cross[k] + second[k];
	}
	memcpy(out, result, sizeof(result));
}

static void quaternion_multiply(const float a[4], const float b[4], float out[4])
{
	float result[4];

	result[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
	result[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
	result[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
	result[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	memcpy(out, result, sizeof(result));
}

static void quaternion_normalize(float rotation[4])
{
	float length = sqrtf(rotation[0] * rotation[0] + rotation[1] * rotation[1] + rotation[2] * rotation[2] + rotation[3] * rotation[3]);

	if (length < 1e-6f)
	{
		rotation[0] = rotation[1] = rotation[2] = 0.0f;
		rotation[3] = 1.0f;
		return;
	}
	for (int k = 0; k < 4; k++)
	{
		rotation[k] /= length;
	}
}

// A turn about the vertical
static void yaw_rotation(float yaw, float rotation[4])
{
	rotation[0] = 0.0f;
	rotation[1] = sinf(0.5f * yaw);
	rotation[2] = 0.0f;
	rotation[3] = cosf(0.5f * yaw);
}

// Any way round, all alike likely
static void random_rotation(fragments_t *fragments, float rotation[4])
{
	float u = random_unit(fragments);
	float v = random_between(fragments, 0.0f, 2.0f * PI_F);
	float w = random_between(fragments, 0.0f, 2.0f * PI_F);

	rotation[0] = sqrtf(1.0f - u) * sinf(v);
	rotation[1] = sqrtf(1.0f - u) * cosf(v);
	rotation[2] = sqrtf(u) * sinf(w);
	rotation[3] = sqrtf(u) * cosf(w);
}

// ---------------------------------------------------------------------------
// The shapes

typedef struct
{
	float (*positions)[3];
	float (*normals)[3];
	uint16_t *indices;
	int vertex_count;
	int index_count;
} mesh_out_t;

static void put_vertex(mesh_out_t *mesh, float x, float y, float z, float normal_x, float normal_y, float normal_z)
{
	mesh->positions[mesh->vertex_count][0] = x;
	mesh->positions[mesh->vertex_count][1] = y;
	mesh->positions[mesh->vertex_count][2] = z;
	mesh->normals[mesh->vertex_count][0] = normal_x;
	mesh->normals[mesh->vertex_count][1] = normal_y;
	mesh->normals[mesh->vertex_count][2] = normal_z;
	mesh->vertex_count++;
}

static void make_box(mesh_out_t *mesh)
{
	// Each face: its normal along one axis, its corners counter clockwise
	// seen from outside (the other two axes, in the order that gives that)
	for (int axis = 0; axis < 3; axis++)
	{
		for (int side = 0; side < 2; side++)
		{
			float sign = side == 0 ? -1.0f : 1.0f;
			int first_axis = (axis + 1) % 3;
			int second_axis = (axis + 2) % 3;
			const float corners[4][2] = { { -1.0f, -1.0f }, { 1.0f, -1.0f }, { 1.0f, 1.0f }, { -1.0f, 1.0f } };
			int base = mesh->vertex_count;

			for (int c = 0; c < 4; c++)
			{
				float position[3];
				float normal[3] = { 0.0f, 0.0f, 0.0f };

				position[axis] = sign;
				position[first_axis] = corners[c][0] * sign;
				position[second_axis] = corners[c][1];
				normal[axis] = sign;
				put_vertex(mesh, position[0], position[1], position[2], normal[0], normal[1], normal[2]);
			}
			mesh->indices[mesh->index_count++] = (uint16_t)base;
			mesh->indices[mesh->index_count++] = (uint16_t)(base + 1);
			mesh->indices[mesh->index_count++] = (uint16_t)(base + 2);
			mesh->indices[mesh->index_count++] = (uint16_t)base;
			mesh->indices[mesh->index_count++] = (uint16_t)(base + 2);
			mesh->indices[mesh->index_count++] = (uint16_t)(base + 3);
		}
	}
}

// A flat slab: a polygon in x and z (its corners going round from +x
// towards +z, none hidden from its middle), faces up and down (y -1..1)
// and, unless faces_only, each side its own flat face
static void make_slab(mesh_out_t *mesh, const float points[][2], int count, bool faces_only)
{
	// The faces up and down: a fan each (counter clockwise seen from
	// outside: going round from +x towards +z is clockwise seen from above)
	for (int face = 0; face < 2; face++)
	{
		float y = face == 0 ? 1.0f : -1.0f;
		int middle = mesh->vertex_count;

		put_vertex(mesh, 0.0f, y, 0.0f, 0.0f, y, 0.0f);
		for (int c = 0; c < count; c++)
		{
			put_vertex(mesh, points[c][0], y, points[c][1], 0.0f, y, 0.0f);
		}
		for (int c = 0; c < count; c++)
		{
			int a = middle + 1 + c;
			int b = middle + 1 + (c + 1) % count;

			mesh->indices[mesh->index_count++] = (uint16_t)middle;
			mesh->indices[mesh->index_count++] = (uint16_t)(face == 0 ? b : a);
			mesh->indices[mesh->index_count++] = (uint16_t)(face == 0 ? a : b);
		}
	}
	if (faces_only)
	{
		return;
	}
	// The sides: a flat quad each, facing out
	for (int c = 0; c < count; c++)
	{
		const float *a = points[c];
		const float *b = points[(c + 1) % count];
		float normal_x = b[1] - a[1];
		float normal_z = -(b[0] - a[0]);
		float length = sqrtf(normal_x * normal_x + normal_z * normal_z);
		int base = mesh->vertex_count;

		normal_x /= length;
		normal_z /= length;
		put_vertex(mesh, a[0], -1.0f, a[1], normal_x, 0.0f, normal_z);
		put_vertex(mesh, b[0], -1.0f, b[1], normal_x, 0.0f, normal_z);
		put_vertex(mesh, b[0], 1.0f, b[1], normal_x, 0.0f, normal_z);
		put_vertex(mesh, a[0], 1.0f, a[1], normal_x, 0.0f, normal_z);
		mesh->indices[mesh->index_count++] = (uint16_t)base;
		mesh->indices[mesh->index_count++] = (uint16_t)(base + 2);
		mesh->indices[mesh->index_count++] = (uint16_t)(base + 1);
		mesh->indices[mesh->index_count++] = (uint16_t)base;
		mesh->indices[mesh->index_count++] = (uint16_t)(base + 3);
		mesh->indices[mesh->index_count++] = (uint16_t)(base + 2);
	}
}

// A shard's corners: uneven polygons (how far out, at how far round: a
// turn is 1), the same every run, made just big enough that no side comes
// nearer the middle than FRAGMENT_SHARD_INNER (a hair over it: what is
// drawn to cover a square counts on it)
static int shard_corners(int variant, float points[][2])
{
	static const int corner_counts[3] = { 5, 7, 6 };
	static const float corners[3][8][2] = {
		{ { 0.95f, 0.00f }, { 0.80f, 0.23f }, { 1.00f, 0.41f }, { 0.78f, 0.62f }, { 0.90f, 0.81f } },
		{ { 1.00f, 0.03f }, { 0.76f, 0.15f }, { 0.92f, 0.30f }, { 0.84f, 0.45f }, { 0.98f, 0.60f }, { 0.75f, 0.74f }, { 0.88f, 0.88f } },
		{ { 0.86f, 0.05f }, { 1.00f, 0.19f }, { 0.77f, 0.37f }, { 0.94f, 0.52f }, { 0.80f, 0.70f }, { 0.97f, 0.85f } },
	};
	int count = corner_counts[variant];
	float nearest = 1e9f;

	for (int c = 0; c < count; c++)
	{
		float angle = 2.0f * PI_F * corners[variant][c][1];

		points[c][0] = corners[variant][c][0] * cosf(angle);
		points[c][1] = corners[variant][c][0] * sinf(angle);
	}
	for (int c = 0; c < count; c++)
	{
		const float *a = points[c];
		const float *b = points[(c + 1) % count];
		float edge = sqrtf((b[0] - a[0]) * (b[0] - a[0]) + (b[1] - a[1]) * (b[1] - a[1]));
		float distance = fabsf(a[0] * b[1] - a[1] * b[0]) / edge;

		nearest = distance < nearest ? distance : nearest;
	}
	for (int c = 0; c < count; c++)
	{
		points[c][0] *= 1.02f * FRAGMENT_SHARD_INNER / nearest;
		points[c][1] *= 1.02f * FRAGMENT_SHARD_INNER / nearest;
	}
	return count;
}

// The tile: its foot (+z) round from where its sides end, square at its
// top (-z)
static int tile_corners(float points[][2])
{
	int count = 0;

	for (int i = 0; i <= 8; i++)
	{
		float angle = PI_F * (float)i / 8.0f;

		points[count][0] = cosf(angle);
		points[count][1] = 0.4f + 0.6f * sinf(angle);
		count++;
	}
	points[count][0] = -1.0f;
	points[count][1] = -1.0f;
	count++;
	points[count][0] = 1.0f;
	points[count][1] = -1.0f;
	count++;
	return count;
}

// A half round ridge tile (FRAGMENT_SHAPE_RIDGE): its arch's outside and
// inside (smooth), its ends and the edges it stands on (flat)
#define RIDGE_SIDES 6
static void make_ridge(mesh_out_t *mesh)
{
	for (int surface = 0; surface < 2; surface++)
	{
		float radius = surface == 0 ? 1.0f : FRAGMENT_RIDGE_INNER;
		float facing = surface == 0 ? 1.0f : -1.0f;
		int first = mesh->vertex_count;

		for (int s = 0; s <= RIDGE_SIDES; s++)
		{
			float angle = PI_F * (float)s / (float)RIDGE_SIDES;
			float y = cosf(angle);
			float z = sinf(angle);

			put_vertex(mesh, -1.0f, radius * y, radius * z, 0.0f, facing * y, facing * z);
			put_vertex(mesh, 1.0f, radius * y, radius * z, 0.0f, facing * y, facing * z);
		}
		for (int s = 0; s < RIDGE_SIDES; s++)
		{
			int a = first + 2 * s;

			mesh->indices[mesh->index_count++] = (uint16_t)a;
			mesh->indices[mesh->index_count++] = (uint16_t)(surface == 0 ? a + 2 : a + 1);
			mesh->indices[mesh->index_count++] = (uint16_t)(surface == 0 ? a + 1 : a + 2);
			mesh->indices[mesh->index_count++] = (uint16_t)(a + 1);
			mesh->indices[mesh->index_count++] = (uint16_t)(surface == 0 ? a + 2 : a + 3);
			mesh->indices[mesh->index_count++] = (uint16_t)(surface == 0 ? a + 3 : a + 2);
		}
	}
	// The ends: the arch's ring, its outside's corners then its inside's
	for (int end = 0; end < 2; end++)
	{
		float x = end == 0 ? -1.0f : 1.0f;
		int first = mesh->vertex_count;

		for (int surface = 0; surface < 2; surface++)
		{
			float radius = surface == 0 ? 1.0f : FRAGMENT_RIDGE_INNER;

			for (int s = 0; s <= RIDGE_SIDES; s++)
			{
				float angle = PI_F * (float)s / (float)RIDGE_SIDES;

				put_vertex(mesh, x, radius * cosf(angle), radius * sinf(angle), x, 0.0f, 0.0f);
			}
		}
		for (int s = 0; s < RIDGE_SIDES; s++)
		{
			int outer = first + s;
			int inner = first + RIDGE_SIDES + 1 + s;
			// (outer s, outer s + 1, inner s + 1, inner s: counter clockwise
			// seen from +x)
			const int quad[4] = { outer, outer + 1, inner + 1, inner };

			if (end == 1)
			{
				mesh->indices[mesh->index_count++] = (uint16_t)quad[0];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[1];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[2];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[0];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[2];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[3];
			}
			else
			{
				mesh->indices[mesh->index_count++] = (uint16_t)quad[0];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[2];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[1];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[0];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[3];
				mesh->indices[mesh->index_count++] = (uint16_t)quad[2];
			}
		}
	}
	// The two edges it stands on (z 0, facing down)
	for (int side = 0; side < 2; side++)
	{
		float y = side == 0 ? 1.0f : -1.0f;
		float inner = y * FRAGMENT_RIDGE_INNER;
		int first = mesh->vertex_count;

		put_vertex(mesh, -1.0f, y, 0.0f, 0.0f, 0.0f, -1.0f);
		put_vertex(mesh, 1.0f, y, 0.0f, 0.0f, 0.0f, -1.0f);
		put_vertex(mesh, 1.0f, inner, 0.0f, 0.0f, 0.0f, -1.0f);
		put_vertex(mesh, -1.0f, inner, 0.0f, 0.0f, 0.0f, -1.0f);
		mesh->indices[mesh->index_count++] = (uint16_t)first;
		mesh->indices[mesh->index_count++] = (uint16_t)(side == 0 ? first + 1 : first + 2);
		mesh->indices[mesh->index_count++] = (uint16_t)(side == 0 ? first + 2 : first + 1);
		mesh->indices[mesh->index_count++] = (uint16_t)first;
		mesh->indices[mesh->index_count++] = (uint16_t)(side == 0 ? first + 2 : first + 3);
		mesh->indices[mesh->index_count++] = (uint16_t)(side == 0 ? first + 3 : first + 2);
	}
}

int fragment_shape_mesh(fragment_shape_t shape, float positions[][3], float normals[][3], int *vertex_count, uint16_t *indices)
{
	mesh_out_t mesh = { positions, normals, indices, 0, 0 };
	float points[SLAB_CORNERS_MAX][2];

	switch (shape)
	{
	case FRAGMENT_SHAPE_BOX:
		make_box(&mesh);
		break;
	case FRAGMENT_SHAPE_SHARD_0:
	case FRAGMENT_SHAPE_SHARD_1:
	case FRAGMENT_SHAPE_SHARD_2:
		make_slab(&mesh, (const float (*)[2])points, shard_corners((int)(shape - FRAGMENT_SHAPE_SHARD_0), points), false);
		break;
	case FRAGMENT_SHAPE_FLAKE_0:
	case FRAGMENT_SHAPE_FLAKE_1:
	case FRAGMENT_SHAPE_FLAKE_2:
		make_slab(&mesh, (const float (*)[2])points, shard_corners((int)(shape - FRAGMENT_SHAPE_FLAKE_0), points), true);
		break;
	case FRAGMENT_SHAPE_TILE:
		make_slab(&mesh, (const float (*)[2])points, tile_corners(points), false);
		break;
	case FRAGMENT_SHAPE_RIDGE:
		make_ridge(&mesh);
		break;
	default:
		break;
	}
	*vertex_count = mesh.vertex_count;
	return mesh.index_count;
}

// ---------------------------------------------------------------------------
// Projectiles

int fragments_track(fragments_tracks_t *tracks, const fragments_projectile_t *projectiles, int count, fragments_segment_t *segments)
{
	fragments_tracks_t kept;
	int segment_count = 0;

	kept.count = 0;
	for (int i = 0; i < count && kept.count < FRAGMENTS_TRACKED_MAX; i++)
	{
		b3BodyId body = projectiles[i].body;
		b3Vec3 now;
		int known = -1;

		if (!b3Body_IsValid(body))
		{
			continue;
		}
		now = b3Body_GetPosition(body);
		for (int t = 0; t < tracks->count; t++)
		{
			if (B3_ID_EQUALS(tracks->bodies[t], body))
			{
				known = t;
				break;
			}
		}
		if (known >= 0)
		{
			fragments_segment_t *segment = &segments[segment_count++];
			b3Vec3 velocity = b3Body_GetLinearVelocity(body);

			memcpy(segment->before, tracks->places[known], sizeof(segment->before));
			segment->now[0] = now.x;
			segment->now[1] = now.y;
			segment->now[2] = now.z;
			segment->velocity[0] = velocity.x;
			segment->velocity[1] = velocity.y;
			segment->velocity[2] = velocity.z;
			segment->radius = projectiles[i].radius;
		}
		kept.bodies[kept.count] = body;
		kept.places[kept.count][0] = now.x;
		kept.places[kept.count][1] = now.y;
		kept.places[kept.count][2] = now.z;
		kept.count++;
	}
	*tracks = kept;
	return segment_count;
}

// ---------------------------------------------------------------------------
// The pool

void fragments_clear(fragments_t *fragments)
{
	fragments->count = 0;
	fragments->oldest = 0;
	fragments->next_checked = 0;
	fragments->busy_count = 0;
	memset(fragments->gone, 0, sizeof(fragments->gone));
	memset(fragments->piece_counts, 0, sizeof(fragments->piece_counts));
}

// Among the busy ones from now on (gone over every update)
static void list_busy(fragments_t *fragments, fragment_t *fragment)
{
	if (!fragment->listed)
	{
		fragment->listed = true;
		fragments->busy[fragments->busy_count++] = (int)(fragment - fragments->items);
	}
}

// A new one's place in the pool (the oldest written over once full), among
// the busy ones (one made lying is dropped from them at the next update)
static fragment_t *new_fragment(fragments_t *fragments)
{
	fragment_t *fragment;
	bool was_listed;

	if (fragments->count < FRAGMENTS_MAX)
	{
		fragment = &fragments->items[fragments->count++];
	}
	else
	{
		fragment = &fragments->items[fragments->oldest];
		fragments->oldest = (fragments->oldest + 1) % FRAGMENTS_MAX;
	}
	was_listed = fragment->listed;
	memset(fragment, 0, sizeof(*fragment));
	fragment->listed = was_listed;
	list_busy(fragments, fragment);
	fragment->pictures = FRAGMENT_PICTURES_NONE;
	fragment->life_share = random_between(fragments, 0.3f, 1.7f);
	return fragment;
}

// A shattered piece's shards: how many and how big by what it was made of
// and how big it was, scattered through where it was, flying with it and
// away from the blasts near
// A turn from its axes (columns: where its own x, y and z go)
static void rotation_from_axes(const float x[3], const float y[3], const float z[3], float rotation[4])
{
	float trace = x[0] + y[1] + z[2];

	if (trace > 0.0f)
	{
		float s = 2.0f * sqrtf(trace + 1.0f);

		rotation[3] = 0.25f * s;
		rotation[0] = (y[2] - z[1]) / s;
		rotation[1] = (z[0] - x[2]) / s;
		rotation[2] = (x[1] - y[0]) / s;
	}
	else if (x[0] > y[1] && x[0] > z[2])
	{
		float s = 2.0f * sqrtf(1.0f + x[0] - y[1] - z[2]);

		rotation[3] = (y[2] - z[1]) / s;
		rotation[0] = 0.25f * s;
		rotation[1] = (y[0] + x[1]) / s;
		rotation[2] = (z[0] + x[2]) / s;
	}
	else if (y[1] > z[2])
	{
		float s = 2.0f * sqrtf(1.0f + y[1] - x[0] - z[2]);

		rotation[3] = (z[0] - x[2]) / s;
		rotation[0] = (y[0] + x[1]) / s;
		rotation[1] = 0.25f * s;
		rotation[2] = (z[1] + y[2]) / s;
	}
	else
	{
		float s = 2.0f * sqrtf(1.0f + z[2] - x[0] - y[1]);

		rotation[3] = (x[1] - y[0]) / s;
		rotation[0] = (z[0] + x[2]) / s;
		rotation[1] = (z[1] + y[2]) / s;
		rotation[2] = 0.25f * s;
	}
	quaternion_normalize(rotation);
}

// A glass shard of a window's picture (its piece a box with a cell of the
// details atlas): put back where on the pane it was, so all of it is on
// the cell (the picture's neighbors not peeking in), turned as the pane (its
// x across the picture, y out of it, z down it), and the bit of the
// picture there on it. The cell is laid as wreck_looks.vert and WB's
// plaster.vert lay it on the box: over its broad faces, its top up the
// box's y (or its longer side, if the box is thinnest along y)
static void picture_shard(fragment_t *shard, const float half[3], const float cell[4], const float piece_rotation[4], const float piece_place[3],
	float local[3])
{
	int thinnest = half[0] < half[1] ? (half[0] < half[2] ? 0 : 2) : (half[1] < half[2] ? 1 : 2);
	int up = thinnest != 1 ? 1 : (half[0] >= half[2] ? 0 : 2);
	int across = 3 - thinnest - up;
	float across_axis[3] = { 0.0f, 0.0f, 0.0f };
	float up_axis[3] = { 0.0f, 0.0f, 0.0f };
	float out_axis[3] = { 0.0f, 0.0f, 0.0f };
	float down_axis[3];
	float check[3];
	float turn[4];
	float offset[3];
	float cell_width = cell[2] - cell[0];
	float cell_height = 2.0f * cell_width;
	float side;
	float down;
	float side_margin;
	float down_margin;
	float per_meter;

	across_axis[across] = 1.0f;
	up_axis[up] = 1.0f;
	out_axis[thinnest] = 1.0f;
	cross_3(across_axis, up_axis, check);
	if (check[0] * out_axis[0] + check[1] * out_axis[1] + check[2] * out_axis[2] < 0.0f)
	{
		across_axis[across] = -1.0f;
	}
	down_axis[0] = -up_axis[0];
	down_axis[1] = -up_axis[1];
	down_axis[2] = -up_axis[2];
	// (meters to the picture: the cell over the pane, one scale both ways)
	per_meter = sqrtf(cell_width / (2.0f * maxf(half[across], 1e-3f)) * cell_height / (2.0f * maxf(half[up], 1e-3f)));
	// (its middle where it was on the pane, but all of it on the pane)
	side = 0.5f + 0.5f * local[across] * across_axis[across] / maxf(half[across], 1e-3f);
	down = 0.5f - 0.5f * local[up] / maxf(half[up], 1e-3f);
	side_margin = minf(0.5f, shard->half_extents[0] / (2.0f * maxf(half[across], 1e-3f)));
	down_margin = minf(0.5f, shard->half_extents[2] / (2.0f * maxf(half[up], 1e-3f)));
	side = clampf(side, side_margin, 1.0f - side_margin);
	down = clampf(down, down_margin, 1.0f - down_margin);
	local[across] = (2.0f * side - 1.0f) * half[across] * across_axis[across];
	local[up] = (1.0f - 2.0f * down) * half[up];
	local[thinnest] = 0.0f;
	rotate_vector(piece_rotation, local, offset);
	shard->position[0] = piece_place[0] + offset[0];
	shard->position[1] = piece_place[1] + offset[1];
	shard->position[2] = piece_place[2] + offset[2];
	rotation_from_axes(across_axis, out_axis, down_axis, turn);
	quaternion_multiply(piece_rotation, turn, shard->rotation);
	quaternion_normalize(shard->rotation);
	// (fragments_draw lays it as a flake turned no way: u its x, v its z,
	// from placing x and -y)
	shard->pictures = FRAGMENT_PICTURES_DETAILS;
	shard->picture_place[0] = (cell[0] + side * cell_width) / per_meter;
	shard->picture_place[1] = -(cell[1] + down * cell_height) / per_meter;
	shard->picture_place[2] = per_meter;
}

static void shatter(fragments_t *fragments, const wreck_model_t *model, int piece_index, const float last_place[7], const float blasts[][4],
	int blast_count, const float *cell, const fragments_host_t *host)
{
	static const uint32_t kind_colors[4] = { 0xb8d8e6, 0xa87a4c, 0x7e7976, 0x2c2a28 }; // (brick: the plinth's granite)
	const wreck_piece_t *piece = &model->pieces[piece_index];
	const float *piece_rotation = &last_place[3];
	float half[3];
	float carried[3] = { 0.0f, 0.0f, 0.0f };
	float volume;
	float thinnest;
	float longest;
	shard_kind_t kind;
	int count;
	bool burnt = false;

	if (piece->shape == WRECK_PIECE_LOG)
	{
		half[0] = piece->half_length;
		half[1] = piece->radius_start * 0.7f;
		half[2] = piece->radius_start * 0.7f;
	}
	else
	{
		half[0] = piece->half_extents.x;
		half[1] = piece->half_extents.y;
		half[2] = piece->half_extents.z;
	}
	volume = 8.0f * half[0] * half[1] * half[2];
	thinnest = 2.0f * minf(half[0], minf(half[1], half[2]));
	longest = 2.0f * maxf(half[0], maxf(half[1], half[2]));
	for (int slice = 0; slice < piece->fire_slice_count; slice++)
	{
		burnt = burnt || piece->burnt[slice] > 0.0f;
	}
	if (burnt)
	{
		kind = SHARD_ASH;
		count = 4;
	}
	else if (piece->material == WRECK_MATERIAL_GLASS)
	{
		kind = SHARD_GLASS;
		count = (int)clampf(volume / maxf(thinnest, 0.004f) / 0.04f, 4.0f, (float)SHARDS_PER_PIECE_MAX);
	}
	else if (piece->material == WRECK_MATERIAL_BRICK)
	{
		kind = SHARD_BRICK;
		count = (int)clampf(volume / 0.002f, 3.0f, 16.0f);
	}
	else
	{
		kind = SHARD_WOOD;
		count = (int)clampf(volume / 0.0015f, 3.0f, 16.0f);
	}
	// (only a whole box has its picture)
	if (kind != SHARD_GLASS || piece->shape != WRECK_PIECE_BOX)
	{
		cell = NULL;
	}
	// (what it moved with when it went)
	if (piece->group != WRECK_GONE && model->groups[piece->group].used && b3Body_IsValid(model->groups[piece->group].body))
	{
		b3Vec3 velocity = b3Body_GetLinearVelocity(model->groups[piece->group].body);

		carried[0] = velocity.x;
		carried[1] = velocity.y;
		carried[2] = velocity.z;
	}
	for (int i = 0; i < count; i++)
	{
		fragment_t *shard = new_fragment(fragments);
		float local[3];
		float offset[3];
		float spread = kind == SHARD_GLASS ? 2.5f : 1.5f;

		for (int k = 0; k < 3; k++)
		{
			local[k] = random_between(fragments, -half[k], half[k]);
		}
		rotate_vector(piece_rotation, local, offset);
		shard->position[0] = last_place[0] + offset[0];
		shard->position[1] = last_place[1] + offset[1];
		shard->position[2] = last_place[2] + offset[2];
		switch (kind)
		{
		case SHARD_GLASS:
		{
			float area = volume / maxf(thinnest, 0.004f);
			float side = clampf(sqrtf(area / (float)count), 0.06f, 0.35f);

			shard->half_extents[0] = 0.5f * side * random_between(fragments, 0.5f, 1.2f);
			shard->half_extents[1] = 0.5f * maxf(thinnest, 0.004f);
			shard->half_extents[2] = 0.5f * side * random_between(fragments, 0.4f, 1.0f);
			break;
		}
		case SHARD_WOOD:
		{
			float width = clampf(thinnest * 0.5f, 0.025f, 0.12f) * random_between(fragments, 0.6f, 1.2f);

			shard->half_extents[0] = 0.5f * clampf(longest * 0.3f, 0.15f, 0.7f) * random_between(fragments, 0.6f, 1.2f);
			shard->half_extents[1] = 0.25f * width;
			shard->half_extents[2] = 0.5f * width;
			break;
		}
		case SHARD_BRICK:
		{
			float side = clampf(powf(volume / (float)count, 1.0f / 3.0f), 0.05f, 0.22f);

			shard->half_extents[0] = 0.5f * side * random_between(fragments, 0.7f, 1.2f);
			shard->half_extents[2] = 0.5f * side * random_between(fragments, 0.7f, 1.2f);
			shard->half_extents[1] = 0.5f * side * random_between(fragments, 0.4f, 0.7f);
			break;
		}
		default:
			shard->half_extents[0] = random_between(fragments, 0.015f, 0.03f);
			shard->half_extents[1] = random_between(fragments, 0.004f, 0.008f);
			shard->half_extents[2] = random_between(fragments, 0.015f, 0.03f);
			break;
		}
		shard->color = scale_color(kind_colors[kind], random_between(fragments, 0.8f, 1.15f));
		// (glass breaks to uneven shards; the rest to chunks and splinters)
		shard->shape = kind == SHARD_GLASS ? (fragment_shape_t)(FRAGMENT_SHAPE_SHARD_0 + (int)random_between(fragments, 0.0f, 2.999f)) : FRAGMENT_SHAPE_BOX;
		for (int k = 0; k < 3; k++)
		{
			shard->velocity[k] = carried[k] + spread * random_between(fragments, -1.0f, 1.0f);
			shard->spin[k] = random_between(fragments, -8.0f, 8.0f);
		}
		shard->velocity[1] += random_between(fragments, 0.0f, 1.0f);
		// Thrown off by the blasts near (harder the nearer and the bigger)
		for (int b = 0; b < blast_count; b++)
		{
			float away[3] = { shard->position[0] - blasts[b][0], shard->position[1] - blasts[b][1], shard->position[2] - blasts[b][2] };
			float distance = sqrtf(away[0] * away[0] + away[1] * away[1] + away[2] * away[2]);
			float size = powf(maxf(blasts[b][3], 0.0f), 1.0f / 3.0f);
			float speed;

			if (distance > 25.0f * size || distance < 1e-4f)
			{
				continue;
			}
			speed = minf(14.0f, 8.0f * size / maxf(distance, 0.7f)) * random_between(fragments, 0.6f, 1.2f);
			for (int k = 0; k < 3; k++)
			{
				shard->velocity[k] += away[k] / distance * speed;
			}
		}
		random_rotation(fragments, shard->rotation);
		shard->yaw = random_between(fragments, 0.0f, 2.0f * PI_F);
		if (cell != NULL)
		{
			picture_shard(shard, half, cell, piece_rotation, last_place, local);
		}
	}
	// A puff of dust where brick or wood broke up
	if (host != NULL && host->dust != NULL && (kind == SHARD_BRICK || kind == SHARD_WOOD))
	{
		int puffs = kind == SHARD_BRICK ? 3 : 1;

		for (int i = 0; i < puffs; i++)
		{
			host->dust(host->user, last_place, clampf(longest, 0.3f, 1.5f));
		}
	}
}

// Which pictures a fragment is drawn with, and where on them
static void set_pictures(fragments_t *fragments, fragment_t *fragment, int pictures, float picture_meters)
{
	fragment->pictures = picture_meters > 0.0f ? pictures : FRAGMENT_PICTURES_NONE;
	fragment->picture_place[0] = random_between(fragments, 0.0f, picture_meters);
	fragment->picture_place[1] = random_between(fragments, 0.0f, picture_meters);
	fragment->picture_place[2] = picture_meters > 0.0f ? 1.0f / picture_meters : 0.0f;
}

void fragments_throw(fragments_t *fragments, const float position[3], const float velocity[3], const float rotation[4], const float half_extents[3],
	uint32_t color, fragment_shape_t shape, int pictures, float picture_meters)
{
	fragment_t *fragment = new_fragment(fragments);

	memcpy(fragment->position, position, sizeof(fragment->position));
	memcpy(fragment->velocity, velocity, sizeof(fragment->velocity));
	memcpy(fragment->rotation, rotation, sizeof(fragment->rotation));
	memcpy(fragment->half_extents, half_extents, sizeof(fragment->half_extents));
	for (int k = 0; k < 3; k++)
	{
		fragment->spin[k] = random_between(fragments, -4.0f, 4.0f);
	}
	fragment->yaw = random_between(fragments, 0.0f, 2.0f * PI_F);
	fragment->color = color;
	fragment->shape = shape;
	set_pictures(fragments, fragment, pictures, picture_meters);
}

void fragments_forget(fragments_t *fragments, int slot, int piece)
{
	if (fragments != NULL && slot >= 0 && slot < FRAGMENTS_WATCHED_MAX && piece >= 0 && piece < WRECK_PIECES_MAX)
	{
		fragments->gone[slot][piece] = true;
	}
}

void fragments_watch(fragments_t *fragments, int slot, const wreck_model_t *model, const float blasts[][4], int blast_count,
	const float (*cells)[4], int cell_count, const fragments_host_t *host)
{
	int piece_count = model != NULL ? model->piece_count : 0;
	int seen_count;

	if (slot < 0 || slot >= FRAGMENTS_WATCHED_MAX)
	{
		return;
	}
	seen_count = fragments->piece_counts[slot];
	// (a building gone or taken up again: what it had is forgotten)
	if (piece_count < seen_count)
	{
		memset(&fragments->gone[slot][piece_count], 0, sizeof(bool) * (size_t)(seen_count - piece_count));
	}
	fragments->piece_counts[slot] = piece_count;
	for (int p = 0; p < piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];
		bool gone = piece->crushed || piece->group == WRECK_GONE;
		float *last_place = fragments->last_places[slot][p];

		// (where it is, while it is in the world)
		if (piece->group != WRECK_GONE)
		{
			b3Transform transform = wreck_model_piece_transform(model, p);

			last_place[0] = transform.p.x;
			last_place[1] = transform.p.y;
			last_place[2] = transform.p.z;
			last_place[3] = transform.q.v.x;
			last_place[4] = transform.q.v.y;
			last_place[5] = transform.q.v.z;
			last_place[6] = transform.q.s;
		}
		else if (p >= seen_count)
		{
			// (cut off and gone before it was ever seen: nowhere known to put
			// its shards)
			fragments->gone[slot][p] = true;
			continue;
		}
		if (gone && !fragments->gone[slot][p] && piece->crushed)
		{
			const float *cell = cells != NULL && p < cell_count && cells[p][2] > cells[p][0] ? cells[p] : NULL;

			shatter(fragments, model, p, last_place, blasts, blast_count, cell, host);
		}
		fragments->gone[slot][p] = gone;
	}
}

// The top of what is under a point (the ground if nothing), and which way
// it faces
static float floor_under(const fragments_host_t *host, const float position[3], float normal[3])
{
	float hit[3];
	float ground = host->ground_height(host->user, position[0], position[2]);

	normal[0] = 0.0f;
	normal[1] = 1.0f;
	normal[2] = 0.0f;
	if (host->cast_down != NULL && host->cast_down(host->user, position, maxf(position[1] - ground, 0.0f) + 0.5f, hit, normal) && hit[1] > ground)
	{
		return hit[1];
	}
	normal[0] = 0.0f;
	normal[1] = 1.0f;
	normal[2] = 0.0f;
	return ground;
}

static void lay_down(const fragments_t *fragments, fragment_t *fragment)
{
	fragment->lying = true;
	fragment->lying_since = fragments->clock;
	memset(fragment->velocity, 0, sizeof(fragment->velocity));
	memset(fragment->spin, 0, sizeof(fragment->spin));
	yaw_rotation(fragment->yaw, fragment->rotation);
	fragment->position[1] = fragment->floor_height + fragment->half_extents[1];
}

void fragments_place(fragments_t *fragments, const fragments_host_t *host, const float position[3], const float rotation[4],
	const float half_extents[3], uint32_t color, fragment_shape_t shape, int pictures, float picture_meters)
{
	fragment_t *fragment = new_fragment(fragments);
	float above[3] = { position[0], position[1] + 0.05f, position[2] };

	memcpy(fragment->position, position, sizeof(fragment->position));
	memcpy(fragment->rotation, rotation, sizeof(fragment->rotation));
	memcpy(fragment->half_extents, half_extents, sizeof(fragment->half_extents));
	fragment->yaw = 0.0f;
	fragment->color = color;
	fragment->shape = shape;
	set_pictures(fragments, fragment, pictures, picture_meters);
	// (what it rests on, as the lying ones are looked at again)
	fragment->floor_height = floor_under(host, above, fragment->floor_normal);
	fragment->floor_known = true;
	fragment->lying = true;
	fragment->lying_since = fragments->clock;
}

// The ones lying still, looked at a few times a second: those whose time is
// up out of the pool (in order, the oldest first), those whose time is
// nearly up among the busy ones, to sink. Whether any went
static bool look_at_lying(fragments_t *fragments, float seconds)
{
	const float sink_per_second = 1.0f / SINK_SECONDS;
	int gone_count = 0;
	int kept = 0;

	if (fragments->seconds <= 0.0f)
	{
		return false;
	}
	for (int i = 0; i < fragments->count; i++)
	{
		fragment_t *fragment = &fragments->items[i];
		float life = fragments->seconds * fragment->life_share;
		float lain = (float)(fragments->clock - fragment->lying_since);

		if (!fragment->lying)
		{
			continue;
		}
		if (lain > life)
		{
			gone_count++;
		}
		else if (lain > life - SINK_SECONDS && !fragment->listed)
		{
			// (as far down as it would be, had it been seen the moment its
			// sinking began; this update's own share comes with the busy)
			fragment->position[1] -= (2.0f * fragment->half_extents[1] + 0.02f) * sink_per_second * maxf(lain - (life - SINK_SECONDS) - seconds, 0.0f);
			list_busy(fragments, fragment);
		}
	}
	if (gone_count == 0)
	{
		return false;
	}
	for (int i = 0; i < fragments->count; i++)
	{
		const fragment_t *fragment = &fragments->items[(fragments->count == FRAGMENTS_MAX ? fragments->oldest + i : i) % FRAGMENTS_MAX];

		if (!(fragment->lying && (float)(fragments->clock - fragment->lying_since) > fragments->seconds * fragment->life_share))
		{
			fragments->compacted[kept++] = *fragment;
		}
	}
	memcpy(fragments->items, fragments->compacted, sizeof(fragment_t) * (size_t)kept);
	fragments->count = kept;
	fragments->oldest = 0;
	// (next_checked left where it is, about: set back to the first here, as
	// it was, the ones past the first few were never looked at again while
	// others' time kept running out, and hung in the air with nothing under)
	// They moved in the pool: the busy ones listed again
	fragments->busy_count = 0;
	for (int i = 0; i < kept; i++)
	{
		if (fragments->items[i].listed)
		{
			fragments->busy[fragments->busy_count++] = i;
		}
	}
	return true;
}

bool fragments_update(fragments_t *fragments, const fragments_host_t *host, float seconds)
{
	int rays = 0;
	bool moved = false;

	if (seconds <= 0.0f || fragments->count == 0)
	{
		return false;
	}
	fragments->clock += (double)seconds;
	if (fragments->clock >= fragments->next_lying_look)
	{
		fragments->next_lying_look = fragments->clock + (double)LYING_LOOK_SECONDS;
		moved = look_at_lying(fragments, seconds);
	}
	for (int n = 0; n < fragments->busy_count; n++)
	{
		fragment_t *fragment = &fragments->items[fragments->busy[n]];
		float turn[4];
		float bottom;

		// (where it is before this step moves it: drawn from there)
		memcpy(fragment->previous_position, fragment->position, sizeof(fragment->previous_position));
		memcpy(fragment->previous_rotation, fragment->rotation, sizeof(fragment->previous_rotation));
		fragment->moved_step = fragments_step();

		// Lying: for a while (not among the busy then), then sinking out of
		// sight, then gone (at the next look at the lying ones)
		if (fragment->lying)
		{
			float life = fragments->seconds * fragment->life_share;
			float lain = (float)(fragments->clock - fragment->lying_since);

			if (fragments->seconds > 0.0f && lain > life - SINK_SECONDS && lain <= life)
			{
				moved = true;
				fragment->position[1] -= (2.0f * fragment->half_extents[1] + 0.02f) / SINK_SECONDS * seconds;
			}
			else
			{
				fragment->listed = false;
				fragments->busy[n] = fragments->busy[--fragments->busy_count];
				n--;
			}
			continue;
		}
		moved = true;
		if (!fragment->floor_known)
		{
			if (rays < RAYS_PER_UPDATE)
			{
				fragment->floor_height = floor_under(host, fragment->position, fragment->floor_normal);
				fragment->floor_known = true;
				rays++;
			}
			else
			{
				fragment->floor_height = host->ground_height(host->user, fragment->position[0], fragment->position[2]);
				fragment->floor_normal[0] = 0.0f;
				fragment->floor_normal[1] = 1.0f;
				fragment->floor_normal[2] = 0.0f;
			}
		}
		fragment->velocity[1] -= GRAVITY * seconds;
		for (int k = 0; k < 3; k++)
		{
			// (a little held back by the air)
			fragment->velocity[k] *= 1.0f - 0.3f * seconds;
			fragment->position[k] += fragment->velocity[k] * seconds;
		}
		turn[0] = 0.5f * fragment->spin[0] * seconds;
		turn[1] = 0.5f * fragment->spin[1] * seconds;
		turn[2] = 0.5f * fragment->spin[2] * seconds;
		turn[3] = 0.0f;
		quaternion_multiply(turn, fragment->rotation, turn);
		for (int k = 0; k < 4; k++)
		{
			fragment->rotation[k] += turn[k];
		}
		quaternion_normalize(fragment->rotation);
		bottom = fragment->position[1] - fragment->half_extents[1];
		if (bottom <= fragment->floor_height && fragment->floor_known && fragment->floor_normal[1] < STEEPEST_LYING)
		{
			// (come down on a slope too steep to lie on, a roof's: off down
			// it, sliding, to come down again a little lower)
			float downhill[3] = { fragment->floor_normal[0], 0.0f, fragment->floor_normal[2] };
			float length = sqrtf(downhill[0] * downhill[0] + downhill[2] * downhill[2]);
			float speed = maxf(sqrtf(fragment->velocity[0] * fragment->velocity[0] + fragment->velocity[2] * fragment->velocity[2]), SLIDE_SPEED);

			fragment->position[1] = fragment->floor_height + fragment->half_extents[1];
			if (length > 1e-4f)
			{
				fragment->velocity[0] = downhill[0] / length * speed;
				fragment->velocity[2] = downhill[2] / length * speed;
			}
			fragment->velocity[1] = -speed * length / maxf(fragment->floor_normal[1], 0.1f) * 0.5f;
			for (int k = 0; k < 3; k++)
			{
				fragment->spin[k] *= 0.8f;
			}
			fragment->floor_known = false;
		}
		else if (bottom <= fragment->floor_height)
		{
			if (fragment->velocity[1] < -BOUNCE_SPEED)
			{
				fragment->position[1] = fragment->floor_height + fragment->half_extents[1];
				fragment->velocity[1] *= -0.3f;
				fragment->velocity[0] *= 0.5f;
				fragment->velocity[2] *= 0.5f;
				for (int k = 0; k < 3; k++)
				{
					fragment->spin[k] *= 0.5f;
				}
				// (it may have bounced over the edge of what it hit)
				fragment->floor_known = false;
			}
			else
			{
				lay_down(fragments, fragment);
			}
		}
	}
	// The lying ones, a few an update: still something under them?
	for (int n = 0; n < RECHECKS_PER_UPDATE && n < fragments->count; n++)
	{
		fragment_t *fragment;

		if (fragments->next_checked >= fragments->count)
		{
			fragments->next_checked = 0;
		}
		fragment = &fragments->items[fragments->next_checked++];
		if (fragment->lying)
		{
			float above[3] = { fragment->position[0], fragment->position[1] + fragment->half_extents[1] + 0.02f, fragment->position[2] };
			float floor_normal[3];
			float floor_height = floor_under(host, above, floor_normal);

			if (floor_height < fragment->floor_height - 0.03f)
			{
				moved = true;
				fragment->floor_height = floor_height;
				fragment->lying = false;
				list_busy(fragments, fragment);
				random_rotation(fragments, fragment->rotation);
				for (int k = 0; k < 3; k++)
				{
					fragment->spin[k] = random_between(fragments, -4.0f, 4.0f);
				}
			}
		}
	}
	return moved;
}

static uint32_t step_serial = 1;

void fragments_next_step(void)
{
	step_serial++;
}

uint32_t fragments_step(void)
{
	return step_serial;
}

void fragments_draw(const fragments_t *fragments, fragment_draw_t draw, void *user)
{
	for (int i = 0; i < fragments->count; i++)
	{
		const fragment_t *fragment = &fragments->items[i];
		fragment_instance_t instance;

		instance.shape = fragment->shape;
		instance.pictures = fragment->pictures;
		memcpy(instance.position, fragment->position, sizeof(instance.position));
		memcpy(instance.rotation, fragment->rotation, sizeof(instance.rotation));
		// (where it was before the step just done, if it moved in it)
		memcpy(instance.previous_position, fragment->moved_step == step_serial ? fragment->previous_position : fragment->position,
			sizeof(instance.previous_position));
		memcpy(instance.previous_rotation, fragment->moved_step == step_serial ? fragment->previous_rotation : fragment->rotation,
			sizeof(instance.previous_rotation));
		memcpy(instance.scale, fragment->half_extents, sizeof(instance.scale));
		// (its pictures over its own face, its y: as a flake turned no way)
		instance.placing[0] = fragment->picture_place[0];
		instance.placing[1] = fragment->picture_place[1];
		instance.placing[2] = fragment->picture_place[2];
		instance.placing[3] = 0.0f;
		instance.color = fragment->color;
		draw(user, &instance);
	}
}
