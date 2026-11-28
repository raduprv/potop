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

// A box along a wall: along x (axis 0) or z (axis 2), from one end to the
// other, at a height (its bottom), of a height and a depth
static void add_wall_box(making_t *making, wreck_material_t material, int axis, float across, float from, float to, float bottom, float height,
	float depth)
{
	float middle = 0.5f * (from + to);

	if (axis == 0)
	{
		add_box(making, material, to - from, height, depth, middle, bottom + 0.5f * height, across);
	}
	else
	{
		add_box(making, material, depth, height, to - from, across, bottom + 0.5f * height, middle);
	}
}

// One course of a stone wall: blocks of about block_length (the joints
// half a block on in odd courses), none where an opening is, a lintel over
// each opening the course is just above
static void stone_course(making_t *making, int axis, float across, float from, float to, float bottom, float height, float depth, int course,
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

			add_wall_box(making, WRECK_MATERIAL_WOOD, axis, across, lintel_from, lintel_to, bottom, height, depth);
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
			add_wall_box(making, WRECK_MATERIAL_BRICK, axis, across, start, joint, bottom, height, depth);
			start = joint;
			joint += block_length;
		}
		add_wall_box(making, WRECK_MATERIAL_BRICK, axis, across, start, spans.to[i], bottom, height, depth);
	}
}

// Glass panes and doors are kept clear of the sides and the top of their
// openings: resting on the sill only, they bear none of the wall (glazing
// is weak, and would give way under it)
#define PANE_GAP 0.02f

// A glass pane in an opening of a wall, in the wall's middle
static void add_pane(making_t *making, int axis, float across, const opening_t *opening)
{
	add_wall_box(making, WRECK_MATERIAL_GLASS, axis, across, opening->from + PANE_GAP, opening->to - PANE_GAP, opening->bottom,
		opening->top - opening->bottom - PANE_GAP, 0.02f);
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

		stone_course(making, 0, front_z, -front_half, front_half, bottom, INN_COURSE, INN_WALL, course, front, 3);
		stone_course(making, 0, -front_z, -front_half, front_half, bottom, INN_COURSE, INN_WALL, course, back, 2);
		stone_course(making, 2, -side_x, -side_half, side_half, bottom, INN_COURSE, INN_WALL, course, left, 1);
		stone_course(making, 2, side_x, -side_half, side_half, bottom, INN_COURSE, INN_WALL, course, NULL, 0);
	}
	// Glass in the windows
	add_pane(making, 0, front_z, &front[1]);
	add_pane(making, 0, front_z, &front[2]);
	add_pane(making, 0, -front_z, &back[0]);
	add_pane(making, 0, -front_z, &back[1]);
	add_pane(making, 2, -side_x, &left[0]);
	// The door: upright boards side by side (as clear of the opening as a pane)
	for (int board = 0; board < 5; board++)
	{
		float width = (front[0].to - front[0].from - 2.0f * PANE_GAP) / 5.0f;
		float from = front[0].from + PANE_GAP + board * width;
		float height = front[0].top - PANE_GAP;

		add_box(making, WRECK_MATERIAL_WOOD, width, height, 0.05f, from + 0.5f * width, 0.5f * height, front_z);
	}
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

		add_wall_box(making, WRECK_MATERIAL_WOOD, 2, x, -INN_HALF_Z, front_end, joists_bottom, joist_height, joist_width);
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
	add_wall_box(making, WRECK_MATERIAL_GLASS, 0, INN_LOG_Z, door.from + PANE_GAP, door.to - PANE_GAP, door.bottom,
		door.top - door.bottom - 0.03f, 0.02f);
	add_wall_box(making, WRECK_MATERIAL_GLASS, 0, -INN_LOG_Z, back_window.from + PANE_GAP, back_window.to - PANE_GAP, window_bottom - 0.005f,
		window_top - window_bottom - 0.03f, 0.02f);
	add_wall_box(making, WRECK_MATERIAL_GLASS, 2, -INN_LOG_X, side_window.from + PANE_GAP, side_window.to - PANE_GAP, window_bottom - 0.005f,
		window_top - window_bottom - 0.03f, 0.02f);
	return top;
}

// The roof: rafters from over the walls' outer edge up to the ridge, boards
// across them, rows of tiles on the boards (staggered), a cap along the
// ridge; board gables under the end rafters. Returns the ridge's height
static float inn_roof(making_t *making, float walls_top)
{
	const float rafter_width = 0.08f;
	const float rafter_height = 0.16f;
	const float board_thickness = 0.025f;
	const float tile_thickness = 0.03f;
	const float overhang = 0.4f;       // past the walls' outer edge
	const int board_rows = 14;
	float pitch = INN_PITCH_DEGREES * SDL_PI_F / 180.0f;
	float sine = SDL_sinf(pitch);
	float cosine = SDL_cosf(pitch);
	// (the rafters' foot line: over the walls' logs' outer edge, rising to
	// the middle)
	float edge_z = INN_LOG_Z + INN_LOG_RADIUS;
	float ridge = walls_top + edge_z * sine / cosine;
	float foot_reach = -overhang / cosine;
	float ridge_reach = edge_z / cosine;
	float row_width = (ridge_reach - foot_reach) / board_rows;
	float roof_from = -INN_HALF_X - 0.25f;
	float roof_to = INN_HALF_X - 0.05f;   // short of the chimney

	for (int side = -1; side <= 1; side += 2)
	{
		// Up the slope, and out of it
		const float up_slope[3] = { 0.0f, sine, -side * cosine };
		const float out[3] = { 0.0f, cosine, side * sine };
		float rotation[4];

		rotation_from_axes(up_slope, out, rotation);
		// Rafters
		for (int rafter = 0; rafter < 9; rafter++)
		{
			float x = -INN_LOG_X + rafter * (2.0f * INN_LOG_X / 8.0f);
			const float size[3] = { ridge_reach - foot_reach, rafter_height, rafter_width };
			float along = 0.5f * (foot_reach + ridge_reach);
			float lift = 0.5f * rafter_height;

			add_piece(making, WB_SHAPE_BOX, WRECK_MATERIAL_WOOD, size, x, walls_top + up_slope[1] * along + out[1] * lift,
				side * edge_z + up_slope[2] * along + out[2] * lift, rotation);
		}
		// Boards, and tiles on them (rows of four, every other row half a
		// tile on); their own x up the slope, their own z along the ridge
		for (int row = 0; row < board_rows; row++)
		{
			float along = foot_reach + (row + 0.5f) * row_width;
			float board_lift = rafter_height + 0.5f * board_thickness;
			float tile_lift = rafter_height + board_thickness + 0.5f * tile_thickness;
			const float board_size[3] = { row_width, board_thickness, roof_to - roof_from };
			float tile_length = (roof_to - roof_from) / 4.0f;
			float start = roof_from;

			add_piece(making, WB_SHAPE_BOX, WRECK_MATERIAL_WOOD, board_size, 0.5f * (roof_from + roof_to),
				walls_top + up_slope[1] * along + out[1] * board_lift, side * edge_z + up_slope[2] * along + out[2] * board_lift, rotation);
			while (start < roof_to - 0.01f)
			{
				float length = (row % 2) != 0 && start == roof_from ? 0.5f * tile_length : tile_length;
				const float tile_size[3] = { row_width, tile_thickness, SDL_min(length, roof_to - start) };

				add_piece(making, WB_SHAPE_BOX, WRECK_MATERIAL_BRICK, tile_size, start + 0.5f * tile_size[2],
					walls_top + up_slope[1] * along + out[1] * tile_lift, side * edge_z + up_slope[2] * along + out[2] * tile_lift, rotation);
				start += tile_size[2];
			}
		}
	}
	// The ridge's cap: flat, on the two top rows' upper edges
	{
		float lift = rafter_height + board_thickness + tile_thickness;
		float cap_bottom = ridge + lift * cosine;
		float cap_length = (roof_to - roof_from) / 4.0f;

		for (int piece = 0; piece < 4; piece++)
		{
			add_box(making, WRECK_MATERIAL_BRICK, cap_length, 0.06f, 0.4f, roof_from + (piece + 0.5f) * cap_length, cap_bottom + 0.03f, 0.0f);
		}
	}
	// Gables: upright boards on the side walls' top logs, up to under the
	// end rafters
	for (int side = -1; side <= 1; side += 2)
	{
		const float board_width = 0.25f;

		int boards = (int)(2.0f * edge_z / board_width);

		for (int board = 0; board < boards; board++)
		{
			float z = -0.5f * boards * board_width + (board + 0.5f) * board_width;
			float outer = SDL_fabsf(z) + 0.5f * board_width;
			float height = (edge_z - outer) * sine / cosine;

			if (height > 0.1f)
			{
				add_box(making, WRECK_MATERIAL_WOOD, 0.03f, height, board_width, side * INN_LOG_X, walls_top + 0.5f * height, z);
			}
		}
	}
	return ridge;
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

bool wb_module_make(wb_build_t *build, const wb_world_t *world, const char *name)
{
	making_t making;

	if (SDL_strcmp(name, "inn") != 0)
	{
		SDL_snprintf(build->message, sizeof(build->message), "No module '%s'", name);
		return false;
	}
	wb_build_clear(build);
	wb_build_select_none(build);
	making.draft = &build->draft;
	making.ground = wb_world_terrain_height(world, 0.0f, 0.0f);
	make_inn(&making);
	SDL_snprintf(build->message, sizeof(build->message), "Made %s: %d pieces", name, build->draft.count);
	return true;
}
