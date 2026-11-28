// A tree made up at random: see wb_tree.h

#include "wb_tree.h"

#include <SDL3/SDL.h>

#define TRUNK_SEGMENTS 7
#define TRUNK_SEGMENT_METERS 0.9f
#define TRUNK_RADIUS 0.17f                   // at the foot
#define TRUNK_TOP_RADIUS 0.06f
#define BOUGH_SEGMENTS 3
#define TWIG_SEGMENTS 2

typedef struct
{
	uint32_t state;
} tree_random_t;

static float random_unit(tree_random_t *random)
{
	uint32_t value = random->state;

	value ^= value << 13;
	value ^= value >> 17;
	value ^= value << 5;
	random->state = value;
	return (float)(value & 0xffffff) / (float)0xffffff;
}

// The turn that lays a log (along its own x) from one point to another
static b3Quat turn_along(b3Vec3 direction)
{
	b3Vec3 from = { 1.0f, 0.0f, 0.0f };
	b3Vec3 to = b3Normalize(direction);
	float facing = b3Dot(from, to);
	b3Vec3 axis;

	if (facing < -0.9999f)
	{
		return (b3Quat){ { 0.0f, 1.0f, 0.0f }, 0.0f };
	}
	axis = b3Cross(from, to);
	return b3NormalizeQuat((b3Quat){ axis, 1.0f + facing });
}

// A log from one point to another, tapering from one radius to the
// other; its number
static int add_segment(wreck_model_t *model, b3Vec3 from, b3Vec3 to, float from_radius, float to_radius)
{
	b3Vec3 along = b3Sub(to, from);
	b3Vec3 middle = b3MulAdd(from, 0.5f, along);

	return wreck_model_add_tapered_log(model, middle, turn_along(along), from_radius, to_radius, 0.5f * b3Length(along), WRECK_MATERIAL_WOOD,
		0xffffffffu);
}

// A direction turned a little towards another, kept of unit length
static b3Vec3 lean_towards(b3Vec3 direction, b3Vec3 towards, float amount)
{
	return b3Normalize(b3MulAdd(direction, amount, towards));
}

// A limb of segments from a point of its parent: each thinner, bending
// upwards a little; grown from its parent at a knot, its own segments one
// wood (fiber), twigs off it now and then
static void grow_limb(wreck_model_t *model, tree_random_t *random, int parent, b3Vec3 start, b3Vec3 direction, float radius, float segment_meters,
	int segments, int depth)
{
	b3Vec3 up = { 0.0f, 1.0f, 0.0f };
	b3Vec3 at = start;
	int previous = parent;

	for (int s = 0; s < segments; s++)
	{
		b3Vec3 end = b3MulAdd(at, segment_meters, direction);
		float segment_radius = radius * (1.0f - 0.45f * (float)s / (float)segments);
		float next_radius = radius * (1.0f - 0.45f * (float)(s + 1) / (float)segments);
		int piece = add_segment(model, at, end, SDL_max(segment_radius, 0.015f), SDL_max(next_radius, 0.012f));

		if (piece < 0)
		{
			return;
		}
		// Grown from what it leaves (a knot), or on in the same line (fiber)
		wreck_model_add_link(model, piece, previous, at, s == 0 ? WRECK_LINK_KNOT : WRECK_LINK_FIBER);
		// A twig off it, now and then
		if (depth > 0 && s < segments - 1 && random_unit(random) < 0.7f)
		{
			float around = random_unit(random) * 2.0f * SDL_PI_F;
			b3Vec3 sideways = b3Normalize(b3Cross(direction, (b3Vec3){ SDL_cosf(around), 0.3f, SDL_sinf(around) }));
			b3Vec3 twig_direction = lean_towards(lean_towards(direction, sideways, 1.2f), up, 0.4f);

			grow_limb(model, random, piece, end, twig_direction, segment_radius * 0.55f, segment_meters * 0.7f, TWIG_SEGMENTS, depth - 1);
		}
		previous = piece;
		at = end;
		direction = lean_towards(direction, up, 0.15f + 0.1f * random_unit(random));
		segment_meters *= 0.9f;
	}
}

void wb_tree_build(wreck_model_t *model, float x, float foot_height, float z, uint32_t seed)
{
	tree_random_t random = { seed * 2654435761u + 0x9e3779b9u };
	b3Vec3 at = { x, foot_height, z };
	b3Vec3 direction = { 0.0f, 1.0f, 0.0f };
	int previous = WRECK_GROUND;
	float first_bough_turn = random_unit(&random) * 2.0f * SDL_PI_F;

	for (int s = 0; s < TRUNK_SEGMENTS; s++)
	{
		float along = (float)s / (float)TRUNK_SEGMENTS;
		float radius = TRUNK_RADIUS + (TRUNK_TOP_RADIUS - TRUNK_RADIUS) * along;
		float top_radius = TRUNK_RADIUS + (TRUNK_TOP_RADIUS - TRUNK_RADIUS) * (float)(s + 1) / (float)TRUNK_SEGMENTS;
		b3Vec3 end = b3MulAdd(at, TRUNK_SEGMENT_METERS, direction);
		int piece = add_segment(model, at, end, radius, top_radius);

		if (piece < 0)
		{
			return;
		}
		// Rooted in the ground (fiber to the ground), the rest one wood with
		// the segment under it
		wreck_model_add_link(model, piece, previous, at, WRECK_LINK_FIBER);
		// Boughs from the upper part, round the trunk (each about a golden
		// angle on from the last, as many trees grow them)
		if (s >= 2 && s < TRUNK_SEGMENTS - 1)
		{
			int boughs = 1 + (random_unit(&random) < 0.5f ? 1 : 0);

			for (int b = 0; b < boughs; b++)
			{
				float around = first_bough_turn + (float)(s * 2 + b) * 2.39996f;
				float rise = 0.35f + 0.35f * random_unit(&random);
				b3Vec3 bough_direction = b3Normalize((b3Vec3){ SDL_cosf(around), rise, SDL_sinf(around) });
				float bough_meters = 0.75f * (1.15f - 0.5f * along);

				grow_limb(model, &random, piece, end, bough_direction, radius * 0.6f, bough_meters, BOUGH_SEGMENTS, 1);
			}
		}
		previous = piece;
		at = end;
		// (a trunk is not quite straight)
		direction = b3Normalize((b3Vec3){ direction.x + 0.08f * (random_unit(&random) - 0.5f), direction.y,
			direction.z + 0.08f * (random_unit(&random) - 0.5f) });
	}
}
