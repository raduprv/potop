// wb_module.c - constructions made by code, into the builder's draft

#include "wb_module.h"

#include <SDL3/SDL.h>

#include "wb_math.h"

// The draft being made, and the ground's height under the origin
typedef struct
{
	wb_draft_t *draft;
	float ground;
} making_t;

static const float NO_TURN[4] = { 0.0f, 0.0f, 0.0f, 1.0f };

// ---------------------------------------------------------------------------
// Pieces

static void add_piece(making_t *making, wb_shape_t shape, wreck_material_t material, const float size[3], float x, float y, float z,
	const float rotation[4])
{
	wb_draft_piece_t *piece;

	if (making->draft->count >= WB_DRAFT_PIECES_MAX)
	{
		return;
	}
	piece = &making->draft->pieces[making->draft->count++];
	SDL_zero(*piece);
	piece->kind.shape = shape;
	piece->kind.material = material;
	SDL_memcpy(piece->kind.size, size, sizeof(piece->kind.size));
	piece->position[0] = x;
	piece->position[1] = making->ground + y;
	piece->position[2] = z;
	SDL_memcpy(piece->rotation, rotation, sizeof(piece->rotation));
}

// A box lying square to the world: sizes along x, y, z
static void add_box(making_t *making, wreck_material_t material, float size_x, float size_y, float size_z, float x, float y, float z)
{
	const float size[3] = { size_x, size_y, size_z };

	add_piece(making, WB_SHAPE_BOX, material, size, x, y, z, NO_TURN);
}

// A log lying along x (axis 0) or z (axis 2), from one end to the other
static void add_log(making_t *making, int axis, float from, float to, float radius, float across, float y)
{
	const float size[3] = { to - from, 2.0f * radius, 2.0f * radius };
	// (along z: turned a quarter round the vertical)
	const float along_z[4] = { 0.0f, SDL_sqrtf(0.5f), 0.0f, SDL_sqrtf(0.5f) };
	float middle = 0.5f * (from + to);

	if (axis == 0)
	{
		add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, size, middle, y, across, NO_TURN);
	}
	else
	{
		add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, size, across, y, middle, along_z);
	}
}

// The rotation taking the piece's own x and y to these (unit, square to
// each other; its z their cross product)
static void rotation_from_axes(const float x_axis[3], const float y_axis[3], float rotation[4])
{
	float z_axis[3];
	float trace;

	wb_vector_cross(x_axis, y_axis, z_axis);
	// (the matrix's columns the axes; its quaternion by the largest of the
	// diagonal's sums, to stay clear of dividing by little)
	trace = x_axis[0] + y_axis[1] + z_axis[2];
	if (trace > 0.0f)
	{
		float s = 2.0f * SDL_sqrtf(1.0f + trace);

		rotation[3] = 0.25f * s;
		rotation[0] = (y_axis[2] - z_axis[1]) / s;
		rotation[1] = (z_axis[0] - x_axis[2]) / s;
		rotation[2] = (x_axis[1] - y_axis[0]) / s;
	}
	else if (x_axis[0] > y_axis[1] && x_axis[0] > z_axis[2])
	{
		float s = 2.0f * SDL_sqrtf(1.0f + x_axis[0] - y_axis[1] - z_axis[2]);

		rotation[3] = (y_axis[2] - z_axis[1]) / s;
		rotation[0] = 0.25f * s;
		rotation[1] = (y_axis[0] + x_axis[1]) / s;
		rotation[2] = (z_axis[0] + x_axis[2]) / s;
	}
	else if (y_axis[1] > z_axis[2])
	{
		float s = 2.0f * SDL_sqrtf(1.0f + y_axis[1] - x_axis[0] - z_axis[2]);

		rotation[3] = (z_axis[0] - x_axis[2]) / s;
		rotation[0] = (y_axis[0] + x_axis[1]) / s;
		rotation[1] = 0.25f * s;
		rotation[2] = (z_axis[1] + y_axis[2]) / s;
	}
	else
	{
		float s = 2.0f * SDL_sqrtf(1.0f + z_axis[2] - x_axis[0] - y_axis[1]);

		rotation[3] = (x_axis[1] - y_axis[0]) / s;
		rotation[0] = (z_axis[0] + x_axis[2]) / s;
		rotation[1] = (z_axis[1] + y_axis[2]) / s;
		rotation[2] = 0.25f * s;
	}
}

// ---------------------------------------------------------------------------
// Stone walls: courses of blocks, the joints of one course off those of the
// next, openings left, a wooden lintel over each

#define OPENINGS_MAX 4
#define SPANS_MAX 16

typedef struct
{
	float from, to;                    // along the wall
	float bottom, top;                 // heights
} opening_t;

typedef struct
{
	float from[SPANS_MAX];
	float to[SPANS_MAX];
	int count;
} spans_t;

// What is left of the spans with [from, to] taken out
static void take_out(spans_t *spans, float from, float to)
{
	spans_t left = { { 0.0f }, { 0.0f }, 0 };

	for (int i = 0; i < spans->count; i++)
	{
		if (spans->to[i] <= from || spans->from[i] >= to)
		{
			left.from[left.count] = spans->from[i];
			left.to[left.count++] = spans->to[i];
			continue;
		}
		if (spans->from[i] < from && left.count < SPANS_MAX)
		{
			left.from[left.count] = spans->from[i];
			left.to[left.count++] = from;
		}
		if (spans->to[i] > to && left.count < SPANS_MAX)
		{
			left.from[left.count] = to;
			left.to[left.count++] = spans->to[i];
		}
	}
	*spans = left;
}

// A wall's line on the ground: a point of it, and which way it runs (turned
// by yaw round the vertical from x: along it (cos yaw, -sin yaw), out of
// it (sin yaw, cos yaw), as a piece's own x and z are turned)
typedef struct
{
	float x, z;
	float yaw;
} wall_line_t;

// Along x through z (axis 0), or along z through x (axis 2)
static wall_line_t straight_wall(int axis, float across)
{
	wall_line_t line;

	line.x = axis == 0 ? 0.0f : across;
	line.z = axis == 0 ? across : 0.0f;
	line.yaw = axis == 0 ? 0.0f : -0.5f * SDL_PI_F;
	return line;
}

// A box along a wall, from one point of it to another, at a height (its
// bottom), of a height and a depth
static void add_wall_box(making_t *making, wreck_material_t material, wall_line_t line, float from, float to, float bottom, float height,
	float depth)
{
	const float size[3] = { to - from, height, depth };
	const float rotation[4] = { 0.0f, SDL_sinf(0.5f * line.yaw), 0.0f, SDL_cosf(0.5f * line.yaw) };
	float middle = 0.5f * (from + to);

	add_piece(making, WB_SHAPE_BOX, material, size, line.x + middle * SDL_cosf(line.yaw), bottom + 0.5f * height,
		line.z - middle * SDL_sinf(line.yaw), rotation);
}

// One course of a stone wall: blocks of about block_length (the joints
// half a block on in odd courses), none where an opening is, a lintel over
// each opening the course is just above
static void stone_course(making_t *making, wall_line_t line, float from, float to, float bottom, float height, float depth, int course,
	const opening_t *openings, int opening_count)
{
	// (short blocks: links are as strong whatever a face's size, so more
	// joints bear more)
	const float block_length = 0.5f;
	const float shortest = 0.2f;
	spans_t spans = { { from }, { to }, 1 };

	for (int o = 0; o < opening_count; o++)
	{
		const opening_t *opening = &openings[o];

		if (bottom < opening->top - 0.001f && bottom + height > opening->bottom + 0.001f)
		{
			take_out(&spans, opening->from, opening->to);
		}
		else if (SDL_fabsf(bottom - opening->top) < 0.001f)
		{
			// (the lintel a quarter of a meter into the wall each side)
			float lintel_from = SDL_max(from, opening->from - 0.25f);
			float lintel_to = SDL_min(to, opening->to + 0.25f);

			add_wall_box(making, WRECK_MATERIAL_WOOD, line, lintel_from, lintel_to, bottom, height, depth);
			take_out(&spans, lintel_from, lintel_to);
		}
	}
	for (int i = 0; i < spans.count; i++)
	{
		float start = spans.from[i];
		float joint;

		// (a sliver left by an opening: no block)
		if (spans.to[i] - spans.from[i] < 0.12f)
		{
			continue;
		}
		// The joints on the wall's grid, none too near the span's ends
		joint = from + ((course % 2) != 0 ? 0.5f * block_length : 0.0f);
		while (joint <= start + shortest)
		{
			joint += block_length;
		}
		while (joint < spans.to[i] - shortest)
		{
			add_wall_box(making, WRECK_MATERIAL_BRICK, line, start, joint, bottom, height, depth);
			start = joint;
			joint += block_length;
		}
		add_wall_box(making, WRECK_MATERIAL_BRICK, line, start, spans.to[i], bottom, height, depth);
	}
}

// Glass panes and doors are kept clear of the sides and the top of their
// openings: resting on the sill only, they bear none of the wall (glazing
// is weak, and would give way under it)
#define PANE_GAP 0.02f

// A glass pane in an opening of a wall, in the wall's middle
static void add_pane(making_t *making, wall_line_t line, const opening_t *opening)
{
	add_wall_box(making, WRECK_MATERIAL_GLASS, line, opening->from + PANE_GAP, opening->to - PANE_GAP, opening->bottom,
		opening->top - opening->bottom - PANE_GAP, 0.02f);
}

// A door in an opening of a wall: upright boards side by side, as clear of
// the opening as a pane
static void add_door(making_t *making, wall_line_t line, const opening_t *opening)
{
	const int boards = 5;
	float width = (opening->to - opening->from - 2.0f * PANE_GAP) / boards;

	for (int board = 0; board < boards; board++)
	{
		float from = opening->from + PANE_GAP + board * width;

		add_wall_box(making, WRECK_MATERIAL_WOOD, line, from, from + width, opening->bottom, opening->top - opening->bottom - PANE_GAP, 0.05f);
	}
}

// ---------------------------------------------------------------------------
// Fences: posts in the ground, two rails between each two

// A fence along x through z (axis 0) or along z through x (axis 2), from
// one end to the other, posts no more than two meters apart (the end ones
// left out if another fence's post stands there)
static void fence(making_t *making, int axis, float across, float from, float to, bool first_post, bool last_post)
{
	const float post_size = 0.1f;
	const float post_height = 1.2f;
	const float rail_heights[2] = { 0.4f, 0.9f };
	wall_line_t line = straight_wall(axis, across);
	int gaps = (int)SDL_ceilf((to - from) / 2.0f);
	float spacing = (to - from) / gaps;

	for (int post = 0; post <= gaps; post++)
	{
		float at = from + post * spacing;

		if ((post > 0 || first_post) && (post < gaps || last_post))
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, line, at - 0.5f * post_size, at + 0.5f * post_size, 0.0f, post_height, post_size);
		}
		// (the rails from this post's face to the next one's)
		for (int rail = 0; rail < 2 && post < gaps; rail++)
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, line, at + 0.5f * post_size, at + spacing - 0.5f * post_size, rail_heights[rail], 0.1f, 0.04f);
		}
	}
}

// A square fence round the middle, a gate left open in its front (+z)
static void fence_round(making_t *making, float half, float gate_half)
{
	fence(making, 0, -half, -half, half, true, true);
	fence(making, 0, half, -half, -gate_half, true, true);
	fence(making, 0, half, gate_half, half, true, true);
	fence(making, 2, -half, -half, half, false, false);
	fence(making, 2, half, -half, half, false, false);
}

// ---------------------------------------------------------------------------
// Gable roofs: rafters from over the walls' outer edge up to the ridge,
// boards across them, rows of tiles on the boards (staggered) and a cap
// along the ridge if tiled; board gables under the end rafters

typedef struct
{
	int ridge_axis;                    // the ridge along x (0) or z (2), through the middle
	float edge;                        // from the ridge's line out to where the rafters rest
	float walls_top;                   // the height they rest at
	float from, to;                    // the boards' ends, along the ridge
	int rafter_count;                  // evenly from rafter_from to rafter_to, along the ridge
	float rafter_from, rafter_to;
	float gable_at;                    // the gables' boards this far out each way along the ridge (0: none)
	int board_rows;                    // each side
	bool tiled;
	float overhang;                    // past the edge
	float pitch_degrees;
} gable_roof_t;

// A point or a way given along the ridge (u), up (y) and across it (v), in the world
static void roof_to_world(const gable_roof_t *roof, float u, float y, float v, float world[3])
{
	world[0] = roof->ridge_axis == 0 ? u : v;
	world[1] = y;
	world[2] = roof->ridge_axis == 0 ? v : u;
}

// A box of the roof: its middle and its own x and y given along, up, across
static void add_roof_box(making_t *making, const gable_roof_t *roof, wreck_material_t material, const float size[3], const float middle[3],
	const float own_x[3], const float own_y[3])
{
	float position[3];
	float x_axis[3];
	float y_axis[3];
	float rotation[4];

	roof_to_world(roof, middle[0], middle[1], middle[2], position);
	roof_to_world(roof, own_x[0], own_x[1], own_x[2], x_axis);
	roof_to_world(roof, own_y[0], own_y[1], own_y[2], y_axis);
	rotation_from_axes(x_axis, y_axis, rotation);
	add_piece(making, WB_SHAPE_BOX, material, size, position[0], position[1], position[2], rotation);
}

// Returns the ridge's height
static float gable_roof(making_t *making, const gable_roof_t *roof)
{
	const float rafter_width = 0.08f;
	const float rafter_height = 0.16f;
	const float board_thickness = 0.025f;
	const float tile_thickness = 0.03f;
	const float along_ridge[3] = { 1.0f, 0.0f, 0.0f };
	const float up[3] = { 0.0f, 1.0f, 0.0f };
	float pitch = roof->pitch_degrees * SDL_PI_F / 180.0f;
	float sine = SDL_sinf(pitch);
	float cosine = SDL_cosf(pitch);
	// (the rafters' foot line: over the edge, rising to the middle)
	float ridge = roof->walls_top + roof->edge * sine / cosine;
	float foot_reach = -roof->overhang / cosine;
	float ridge_reach = roof->edge / cosine;
	float row_width = (ridge_reach - foot_reach) / roof->board_rows;
	float length = roof->to - roof->from;

	for (int side = -1; side <= 1; side += 2)
	{
		// Up the slope, and out of it (along, up, across)
		const float up_slope[3] = { 0.0f, sine, -side * cosine };
		const float out[3] = { 0.0f, cosine, side * sine };

		// Rafters
		for (int rafter = 0; rafter < roof->rafter_count; rafter++)
		{
			float u = roof->rafter_from + rafter * (roof->rafter_to - roof->rafter_from) / SDL_max(roof->rafter_count - 1, 1);
			const float size[3] = { ridge_reach - foot_reach, rafter_height, rafter_width };
			float along = 0.5f * (foot_reach + ridge_reach);
			float lift = 0.5f * rafter_height;
			const float middle[3] = { u, roof->walls_top + up_slope[1] * along + out[1] * lift, side * roof->edge + up_slope[2] * along + out[2] * lift };

			add_roof_box(making, roof, WRECK_MATERIAL_WOOD, size, middle, up_slope, out);
		}
		// Boards, and tiles on them (rows of four, every other row half a
		// tile on); their own x up the slope, their own z along the ridge
		for (int row = 0; row < roof->board_rows; row++)
		{
			float along = foot_reach + (row + 0.5f) * row_width;
			float board_lift = rafter_height + 0.5f * board_thickness;
			float tile_lift = rafter_height + board_thickness + 0.5f * tile_thickness;
			const float board_size[3] = { row_width, board_thickness, length };
			const float board_middle[3] = { 0.5f * (roof->from + roof->to), roof->walls_top + up_slope[1] * along + out[1] * board_lift,
				side * roof->edge + up_slope[2] * along + out[2] * board_lift };
			float tile_length = length / 4.0f;
			float start = roof->from;

			add_roof_box(making, roof, WRECK_MATERIAL_WOOD, board_size, board_middle, up_slope, out);
			while (roof->tiled && start < roof->to - 0.01f)
			{
				float this_length = (row % 2) != 0 && start == roof->from ? 0.5f * tile_length : tile_length;
				const float tile_size[3] = { row_width, tile_thickness, SDL_min(this_length, roof->to - start) };
				const float tile_middle[3] = { start + 0.5f * tile_size[2], roof->walls_top + up_slope[1] * along + out[1] * tile_lift,
					side * roof->edge + up_slope[2] * along + out[2] * tile_lift };

				add_roof_box(making, roof, WRECK_MATERIAL_BRICK, tile_size, tile_middle, up_slope, out);
				start += tile_size[2];
			}
		}
	}
	// The ridge's cap: flat, on the two top rows' upper edges
	if (roof->tiled)
	{
		float lift = rafter_height + board_thickness + tile_thickness;
		float cap_bottom = ridge + lift * cosine;
		float cap_length = length / 4.0f;

		for (int piece = 0; piece < 4; piece++)
		{
			const float size[3] = { cap_length, 0.06f, 0.4f };
			const float middle[3] = { roof->from + (piece + 0.5f) * cap_length, cap_bottom + 0.03f, 0.0f };

			add_roof_box(making, roof, WRECK_MATERIAL_BRICK, size, middle, along_ridge, up);
		}
	}
	// Gables: upright boards on what the end rafters rest on, up to under them
	for (int side = -1; side <= 1 && roof->gable_at > 0.0f; side += 2)
	{
		const float board_width = 0.25f;
		int boards = (int)(2.0f * roof->edge / board_width);

		for (int board = 0; board < boards; board++)
		{
			float v = -0.5f * boards * board_width + (board + 0.5f) * board_width;
			float outer = SDL_fabsf(v) + 0.5f * board_width;
			float height = (roof->edge - outer) * sine / cosine;

			if (height > 0.1f)
			{
				const float size[3] = { 0.03f, height, board_width };
				const float middle[3] = { side * roof->gable_at, roof->walls_top + 0.5f * height, v };

				add_roof_box(making, roof, WRECK_MATERIAL_WOOD, size, middle, along_ridge, up);
			}
		}
	}
	return ridge;
}

// ---------------------------------------------------------------------------
// The inn

// Its measures (meters; x along its front, z out of its front, y up)
#define INN_HALF_X 3.0f                // the stone floor's outside
#define INN_HALF_Z 2.5f
#define INN_WALL 0.3f                  // stone walls' depth
#define INN_COURSE 0.5f                // a course's height
#define INN_COURSES 5
#define INN_LOG_RADIUS 0.15f
#define INN_LOG_STEP 0.29f             // logs sit a little into each other
#define INN_LOG_LAYERS 8
#define INN_LOG_X 2.85f                // the upper walls' logs' middles
#define INN_LOG_Z 2.35f               // (straight over the stone: a jetty levered it out)
#define INN_PITCH_DEGREES 40.0f

static void inn_ground_floor(making_t *making)
{
	float side_x = INN_HALF_X - 0.5f * INN_WALL;
	float front_z = INN_HALF_Z - 0.5f * INN_WALL;
	// The front: a door between two windows; the back: two windows; the
	// left side: one (the right one has the chimney)
	const opening_t front[3] = {
		{ -0.7f, 0.7f, 0.0f, 2.0f },
		{ -2.1f, -1.3f, 0.5f, 1.5f },
		{ 1.3f, 2.1f, 0.5f, 1.5f },
	};
	const opening_t back[2] = {
		{ -1.6f, -0.6f, 0.5f, 1.5f },
		{ 0.6f, 1.6f, 0.5f, 1.5f },
	};
	const opening_t left[1] = {
		{ -0.5f, 0.5f, 0.5f, 1.5f },
	};

	// Courses: the even ones' front and back running past the corners, the
	// odd ones' sides
	for (int course = 0; course < INN_COURSES; course++)
	{
		float bottom = course * INN_COURSE;
		bool even = (course % 2) == 0;
		float front_half = even ? INN_HALF_X : INN_HALF_X - INN_WALL;
		float side_half = even ? INN_HALF_Z - INN_WALL : INN_HALF_Z;

		stone_course(making, straight_wall(0, front_z), -front_half, front_half, bottom, INN_COURSE, INN_WALL, course, front, 3);
		stone_course(making, straight_wall(0, -front_z), -front_half, front_half, bottom, INN_COURSE, INN_WALL, course, back, 2);
		stone_course(making, straight_wall(2, -side_x), -side_half, side_half, bottom, INN_COURSE, INN_WALL, course, left, 1);
		stone_course(making, straight_wall(2, side_x), -side_half, side_half, bottom, INN_COURSE, INN_WALL, course, NULL, 0);
	}
	// Glass in the windows
	add_pane(making, straight_wall(0, front_z), &front[1]);
	add_pane(making, straight_wall(0, front_z), &front[2]);
	add_pane(making, straight_wall(0, -front_z), &back[0]);
	add_pane(making, straight_wall(0, -front_z), &back[1]);
	add_pane(making, straight_wall(2, -side_x), &left[0]);
	add_door(making, straight_wall(0, front_z), &front[0]);
}

// Joists across the stone walls (running out past them front and back: the
// jetty; the middle ones on out under the balcony), the floor's boards on
// them; returns the floor's top
static float inn_upper_floor(making_t *making)
{
	const float joist_width = 0.15f;
	const float joist_height = 0.2f;
	const float board_thickness = 0.03f;
	const float board_width = 0.2f;
	float joists_bottom = INN_COURSES * INN_COURSE;
	float floor_top = joists_bottom + joist_height + board_thickness;

	for (int joist = 0; joist < 11; joist++)
	{
		float x = -INN_LOG_X + joist * (2.0f * INN_LOG_X / 10.0f);
		float front_end = SDL_fabsf(x) < 1.3f ? 4.2f : INN_HALF_Z;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, x), -INN_HALF_Z, front_end, joists_bottom, joist_height, joist_width);
	}
	// The floor's boards along x, then the balcony's
	for (int board = 0; board < 25; board++)
	{
		float z = -INN_HALF_Z + (board + 0.5f) * board_width;

		add_box(making, WRECK_MATERIAL_WOOD, 2.0f * INN_HALF_X, board_thickness, board_width, 0.0f, floor_top - 0.5f * board_thickness, z);
	}
	for (int board = 0; board < 8; board++)
	{
		float z = INN_HALF_Z + (board + 0.5f) * board_width;

		add_box(making, WRECK_MATERIAL_WOOD, 2.6f, board_thickness, board_width, 0.0f, floor_top - 0.5f * board_thickness, z);
	}
	// The balcony's railing: posts on its corners and its front's middle
	// (its right side left open for the steps), rails on them
	{
		const float post_size = 0.08f;
		const float post_height = 0.9f;
		const float posts[4][2] = { { -1.26f, 2.56f }, { -1.26f, 4.06f }, { 0.0f, 4.06f }, { 1.26f, 4.06f } };
		float rail_y = floor_top + post_height + 0.04f;

		for (int post = 0; post < 4; post++)
		{
			add_box(making, WRECK_MATERIAL_WOOD, post_size, post_height, post_size, posts[post][0], floor_top + 0.5f * post_height, posts[post][1]);
		}
		add_box(making, WRECK_MATERIAL_WOOD, 2.6f, 0.08f, 0.1f, 0.0f, rail_y, 4.06f);
		add_box(making, WRECK_MATERIAL_WOOD, 0.1f, 0.08f, 1.6f, -1.26f, rail_y, 3.3f);
	}
	return floor_top;
}

// A layer of an upper wall's log, along x or z, with the openings in it
// left (a log each side of one)
static void inn_log(making_t *making, int axis, float across, float from, float to, float y, const opening_t *openings, int opening_count)
{
	spans_t spans = { { from }, { to }, 1 };

	for (int o = 0; o < opening_count; o++)
	{
		if (y > openings[o].bottom && y < openings[o].top)
		{
			take_out(&spans, openings[o].from, openings[o].to);
		}
	}
	for (int i = 0; i < spans.count; i++)
	{
		add_log(making, axis, spans.from[i], spans.to[i], INN_LOG_RADIUS, across, y);
	}
}

// The upper storey's notched log walls: each layer's logs at one height,
// the front and back ones running past the corners in even layers, the
// sides' in odd ones; a glass door out to the balcony, glazed windows at
// the back and the left; returns the walls' top
static float inn_upper_walls(making_t *making, float floor_top)
{
	float layer_bottom = floor_top;
	float top = floor_top + 2.0f * INN_LOG_RADIUS + (INN_LOG_LAYERS - 1) * INN_LOG_STEP;
	// (the openings by height: a door up to the last layer, windows the
	// middle three layers)
	float door_top = floor_top + 2.0f * INN_LOG_RADIUS + (INN_LOG_LAYERS - 2) * INN_LOG_STEP;
	float window_bottom = floor_top + 3.0f * INN_LOG_STEP - 0.005f;
	float window_top = floor_top + 2.0f * INN_LOG_RADIUS + 5.0f * INN_LOG_STEP;
	const opening_t door = { -0.5f, 0.5f, floor_top, door_top };
	const opening_t back_window = { -0.6f, 0.6f, window_bottom, window_top };
	const opening_t side_window = { -0.5f, 0.5f, window_bottom, window_top };
	const float long_reach = 0.45f;    // past the corner
	const float short_gap = 0.005f;    // short of the crossing log

	for (int layer = 0; layer < INN_LOG_LAYERS; layer++)
	{
		float y = layer_bottom + INN_LOG_RADIUS + layer * INN_LOG_STEP;
		bool even = (layer % 2) == 0;
		float front_half = even ? INN_LOG_X + long_reach : INN_LOG_X - INN_LOG_RADIUS - short_gap;
		float side_half = even ? INN_LOG_Z - INN_LOG_RADIUS - short_gap : INN_LOG_Z + long_reach;

		inn_log(making, 0, INN_LOG_Z, -front_half, front_half, y, &door, 1);
		inn_log(making, 0, -INN_LOG_Z, -front_half, front_half, y, &back_window, 1);
		inn_log(making, 2, -INN_LOG_X, -side_half, side_half, y, &side_window, 1);
		inn_log(making, 2, INN_LOG_X, -side_half, side_half, y, NULL, 0);
	}
	// Glass in the door and the windows (from the log below to the one above)
	// (on the floor or the log below, clear of the rest)
	add_wall_box(making, WRECK_MATERIAL_GLASS, straight_wall(0, INN_LOG_Z), door.from + PANE_GAP, door.to - PANE_GAP, door.bottom,
		door.top - door.bottom - 0.03f, 0.02f);
	add_wall_box(making, WRECK_MATERIAL_GLASS, straight_wall(0, -INN_LOG_Z), back_window.from + PANE_GAP, back_window.to - PANE_GAP, window_bottom - 0.005f,
		window_top - window_bottom - 0.03f, 0.02f);
	add_wall_box(making, WRECK_MATERIAL_GLASS, straight_wall(2, -INN_LOG_X), side_window.from + PANE_GAP, side_window.to - PANE_GAP, window_bottom - 0.005f,
		window_top - window_bottom - 0.03f, 0.02f);
	return top;
}

// The inn's roof: tiled, its ridge along x; returns the ridge's height
static float inn_roof(making_t *making, float walls_top)
{
	gable_roof_t roof;

	roof.ridge_axis = 0;
	// (resting over the walls' logs' outer edge)
	roof.edge = INN_LOG_Z + INN_LOG_RADIUS;
	roof.walls_top = walls_top;
	roof.from = -INN_HALF_X - 0.25f;
	roof.to = INN_HALF_X - 0.05f;      // short of the chimney
	roof.rafter_count = 9;
	roof.rafter_from = -INN_LOG_X;
	roof.rafter_to = INN_LOG_X;
	roof.gable_at = INN_LOG_X;
	roof.board_rows = 14;
	roof.tiled = true;
	roof.overhang = 0.4f;
	roof.pitch_degrees = INN_PITCH_DEGREES;
	return gable_roof(making, &roof);
}

// The chimney up the right side, outside the walls: courses of two stones,
// crossing course to course, to over the ridge, a slab on top. It stands
// on its own, clear of the walls (its weight would drag them as it
// settles)
static void inn_chimney(making_t *making, float ridge)
{
	const float course_height = 0.3f;
	const float inner_x = INN_HALF_X + 0.02f;
	const float depth = 0.6f;
	const float half_width = 0.45f;
	int courses = (int)SDL_ceilf((ridge + 0.9f) / course_height);

	for (int course = 0; course < courses; course++)
	{
		float y = (course + 0.5f) * course_height;

		if ((course % 2) == 0)
		{
			add_box(making, WRECK_MATERIAL_BRICK, depth, course_height, half_width, inner_x + 0.5f * depth, y, -0.5f * half_width);
			add_box(making, WRECK_MATERIAL_BRICK, depth, course_height, half_width, inner_x + 0.5f * depth, y, 0.5f * half_width);
		}
		else
		{
			add_box(making, WRECK_MATERIAL_BRICK, 0.5f * depth, course_height, 2.0f * half_width, inner_x + 0.25f * depth, y, 0.0f);
			add_box(making, WRECK_MATERIAL_BRICK, 0.5f * depth, course_height, 2.0f * half_width, inner_x + 0.75f * depth, y, 0.0f);
		}
	}
	add_box(making, WRECK_MATERIAL_BRICK, depth + 0.2f, 0.08f, 2.0f * half_width + 0.2f, inner_x + 0.5f * depth, courses * course_height + 0.04f, 0.0f);
}

// Stone steps up to the balcony's open side: each a block from the ground
static void inn_steps(making_t *making, float floor_top)
{
	const int steps = 13;
	const float tread = 0.27f;
	float rise = floor_top / (steps + 1);

	for (int step = 0; step < steps; step++)
	{
		float top = floor_top - (step + 1) * rise;

		add_box(making, WRECK_MATERIAL_BRICK, tread, top, 1.0f, 1.3f + (step + 0.5f) * tread, 0.5f * top, 3.5f);
	}
}

// A woodpile by the left wall: logs along z, each layer in the grooves of
// the one under it; a flagpole at the back left corner, a flag on it
static void inn_yard(making_t *making)
{
	const float radius = 0.1f;
	const float rotation_upright[4] = { 0.0f, 0.0f, SDL_sqrtf(0.5f), SDL_sqrtf(0.5f) };

	for (int layer = 0; layer < 4; layer++)
	{
		for (int log = 0; log < 4 - layer; log++)
		{
			float x = -3.9f + (log + 0.5f * layer) * 2.0f * radius;
			float y = radius + layer * radius * SDL_sqrtf(3.0f);

			add_log(making, 2, 1.0f, 2.0f, radius, x, y);
		}
	}
	// (along its own x turned upright: thick at the foot, thin at the top)
	{
		const float pole_size[3] = { 7.0f, 0.2f, 0.1f };

		add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, pole_size, -3.8f, 3.5f, -2.8f, rotation_upright);
		add_box(making, WRECK_MATERIAL_WOOD, 1.0f, 0.6f, 0.02f, -3.8f + 0.055f + 0.5f, 6.55f, -2.8f);
	}
}

static void make_inn(making_t *making)
{
	float floor_top;
	float walls_top;
	float ridge;

	inn_ground_floor(making);
	floor_top = inn_upper_floor(making);
	walls_top = inn_upper_walls(making, floor_top);
	ridge = inn_roof(making, walls_top);
	inn_chimney(making, ridge);
	inn_steps(making, floor_top);
	inn_yard(making);
}

// ---------------------------------------------------------------------------
// The mill

#define MILL_RADIUS 2.0f               // the tower's middle to its walls' middle
#define MILL_WALL 0.4f
#define MILL_COURSE 0.6f
#define MILL_COURSES 10
#define MILL_SIDES 8

// The tower: eight stone walls, their blocks meeting at the inner corners;
// a door in the front, windows round it, higher ones at the back
static void mill_tower(making_t *making)
{
	float inner_half = (MILL_RADIUS - 0.5f * MILL_WALL) * SDL_tanf(SDL_PI_F / MILL_SIDES);
	const opening_t door = { -0.45f, 0.45f, 0.0f, 3.0f * MILL_COURSE };
	const opening_t window = { -0.3f, 0.3f, 4.0f * MILL_COURSE, 6.0f * MILL_COURSE };
	const opening_t high_window = { -0.25f, 0.25f, 7.0f * MILL_COURSE, 9.0f * MILL_COURSE };

	for (int side = 0; side < MILL_SIDES; side++)
	{
		// (side 0 faces +z, then round towards +x)
		wall_line_t line;
		const opening_t *opening = NULL;

		line.yaw = side * 2.0f * SDL_PI_F / MILL_SIDES;
		line.x = MILL_RADIUS * SDL_sinf(line.yaw);
		line.z = MILL_RADIUS * SDL_cosf(line.yaw);
		if (side == 0)
		{
			opening = &door;
		}
		else if (side == 2 || side == 4 || side == 6)
		{
			opening = &window;
		}
		else if (side == 3 || side == 5)
		{
			opening = &high_window;
		}
		for (int course = 0; course < MILL_COURSES; course++)
		{
			stone_course(making, line, -inner_half, inner_half, course * MILL_COURSE, MILL_COURSE, MILL_WALL, course, opening, opening != NULL ? 1 : 0);
		}
		if (side == 0)
		{
			add_door(making, line, &door);
		}
		else if (opening != NULL)
		{
			add_pane(making, line, opening);
		}
	}
}

// The cap on the tower's top: a floor of joists and boards, four posts,
// the windshaft on two beams between them, a board roof (its ridge along
// the shaft), the sails on the shaft's hub. Returns the floor's top
static float mill_cap(making_t *making)
{
	float joists_bottom = MILL_COURSES * MILL_COURSE;
	float floor_top = joists_bottom + 0.2f + 0.03f;
	float reach = MILL_RADIUS + 0.5f * MILL_WALL;
	const float post_x = 1.4f;
	const float post_z = 1.2f;         // (straight over joists: on the boards alone they crushed the tower's top)
	const float post_size = 0.12f;
	const float post_height = 2.0f;
	const float shaft_radius = 0.15f;
	float shaft_y = floor_top + 1.0f;
	const float shaft_back = -1.5f;
	const float shaft_front = 2.5f;
	gable_roof_t roof;

	// Joists across, boards on them
	for (int joist = 0; joist < 7; joist++)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -1.8f + joist * 0.6f), -reach, reach, joists_bottom, 0.2f, 0.15f);
	}
	for (int board = 0; board < 18; board++)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -reach + 0.125f + board * 0.25f), -reach, reach, floor_top - 0.03f, 0.03f, 0.25f);
	}
	// Posts; the shaft's beams between the front ones and between the back
	// ones; plates along their tops, ties across
	for (int post = 0; post < 4; post++)
	{
		float x = (post % 2) != 0 ? post_x : -post_x;
		float z = post >= 2 ? post_z : -post_z;

		add_box(making, WRECK_MATERIAL_WOOD, post_size, post_height, post_size, x, floor_top + 0.5f * post_height, z);
	}
	for (int end = -1; end <= 1; end += 2)
	{
		float inside = post_x - 0.5f * post_size;
		float top = floor_top + post_height;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, end * post_z), -inside, inside, shaft_y - shaft_radius - 0.15f, 0.15f, post_size);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, end * post_x), -post_z - 0.5f * post_size, post_z + 0.5f * post_size, top, post_size,
			post_size);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, end * post_z), -inside, inside, top, post_size, post_size);
	}
	// The windshaft, out through the front
	add_log(making, 2, shaft_back, shaft_front, shaft_radius, 0.0f, shaft_y);
	// The roof: its ridge along z, over the plates' outer edge
	roof.ridge_axis = 2;
	roof.edge = post_x + 0.5f * post_size;
	roof.walls_top = floor_top + post_height + post_size;
	roof.from = -1.6f;
	roof.to = 1.6f;
	roof.rafter_count = 3;
	roof.rafter_from = -post_z - 0.5f * post_size;
	roof.rafter_to = post_z + 0.5f * post_size;
	roof.gable_at = post_z + 0.5f * post_size + 0.02f;
	roof.board_rows = 5;
	roof.tiled = false;
	roof.overhang = 0.25f;
	roof.pitch_degrees = 35.0f;
	gable_roof(making, &roof);
	// The hub on the shaft's end; four sails crosswise in front of it, each
	// a spar with a sail board along its trailing side
	{
		const float hub_depth = 0.3f;
		float sails_z = shaft_front + hub_depth + 0.04f;
		const float spar_length = 4.5f;
		const float spar_size = 0.08f;
		const float sail_width = 0.7f;
		const float sail_length = 3.0f;
		const float forward[3] = { 0.0f, 0.0f, 1.0f };

		add_box(making, WRECK_MATERIAL_WOOD, 0.5f, 0.5f, hub_depth, 0.0f, shaft_y, shaft_front + 0.5f * hub_depth);
		for (int sail = 0; sail < 4; sail++)
		{
			float angle = (0.25f + 0.5f * sail) * SDL_PI_F;
			const float out[3] = { SDL_cosf(angle), SDL_sinf(angle), 0.0f };
			const float trailing[3] = { -SDL_sinf(angle), SDL_cosf(angle), 0.0f };
			const float spar[3] = { spar_length, spar_size, spar_size };
			const float board[3] = { sail_length, 0.01f, sail_width };
			float spar_middle = 0.1f + 0.5f * spar_length;
			float sail_middle = 0.1f + spar_length - 0.5f * sail_length;
			float sail_aside = 0.5f * spar_size + 0.5f * sail_width;
			float rotation[4];

			rotation_from_axes(out, forward, rotation);
			add_piece(making, WB_SHAPE_BOX, WRECK_MATERIAL_WOOD, spar, out[0] * spar_middle, shaft_y + out[1] * spar_middle, sails_z, rotation);
			add_piece(making, WB_SHAPE_BOX, WRECK_MATERIAL_WOOD, board, out[0] * sail_middle + trailing[0] * sail_aside,
				shaft_y + out[1] * sail_middle + trailing[1] * sail_aside, sails_z, rotation);
		}
	}
	return floor_top;
}

// Sacks of flour by the door
static void mill_sacks(making_t *making)
{
	add_box(making, WRECK_MATERIAL_WOOD, 0.45f, 0.6f, 0.3f, 1.0f, 0.3f, 2.7f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.45f, 0.6f, 0.3f, 1.5f, 0.3f, 2.6f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.6f, 0.3f, 0.45f, 1.25f, 0.75f, 2.65f);
}

static void make_mill(making_t *making)
{
	mill_tower(making);
	mill_cap(making);
	mill_sacks(making);
	fence_round(making, 7.0f, 1.0f);
}

// ---------------------------------------------------------------------------

bool wb_module_make(wb_build_t *build, const wb_world_t *world, const char *name)
{
	making_t making;

	if (SDL_strcmp(name, "inn") != 0 && SDL_strcmp(name, "mill") != 0)
	{
		SDL_snprintf(build->message, sizeof(build->message), "No module '%s' (inn, mill)", name);
		return false;
	}
	wb_build_clear(build);
	wb_build_select_none(build);
	making.draft = &build->draft;
	making.ground = wb_world_terrain_height(world, 0.0f, 0.0f);
	if (SDL_strcmp(name, "inn") == 0)
	{
		make_inn(&making);
	}
	else
	{
		make_mill(&making);
	}
	SDL_snprintf(build->message, sizeof(build->message), "Made %s: %d pieces", name, build->draft.count);
	return true;
}
