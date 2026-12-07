// wb_module.c - constructions made by code, into the builder's draft

#include "wb_module.h"

#include <SDL3/SDL.h>

#include "wb_math.h"

// The draft being made, and the ground's height under the origin
typedef struct
{
	wb_draft_t *draft;
	float ground;
	float block_length;                // stone walls' blocks (short: links are as strong whatever a face's size, so more joints bear more)
	float pane_thickness;
	bool plastered;                    // plaster over its walls (the modules that have it: plastered_longhouse)
	bool atlas_log_windows;            // log walls' panes drawn as the details atlas' four-pane window (twice as tall as wide)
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

// A stone floor slab ([floor]: never moving, never breaking), level, its
// middle over the foot's: its half sizes across, its height up from the
// ground
static void add_floor(making_t *making, float half_x, float height, float half_z, float x, float z)
{
	wreck_file_slab_t *slab;

	if (making->draft->floor_count >= WRECK_FILE_SLABS_MAX)
	{
		return;
	}
	slab = &making->draft->floor[making->draft->floor_count++];
	slab->position[0] = x;
	slab->position[1] = making->ground + 0.5f * height;
	slab->position[2] = z;
	SDL_memcpy(slab->rotation, NO_TURN, sizeof(slab->rotation));
	slab->half_size[0] = half_x;
	slab->half_size[1] = 0.5f * height;
	slab->half_size[2] = half_z;
}

// The last piece added gives light in the game (", lamp": engine/wrecks.c,
// [lamps] in data/wreck.ini)
static void set_lamp(making_t *making)
{
	if (making->draft->count > 0)
	{
		making->draft->pieces[making->draft->count - 1].lamp = true;
	}
}

// The pieces added since a count (draft's) wearing a look (their
// building's second wood: 1)
static void set_look_since(making_t *making, int first, int look)
{
	for (int p = SDL_max(first, 0); p < making->draft->count; p++)
	{
		making->draft->pieces[p].look = look;
	}
}

// The cells of the houses' details atlas (props/textures/house_details_*,
// tools/house_atlas.c's layout: 2048 a side, the windows' lights and the
// doors' leaves in tall cells of 256 by 512)
typedef enum
{
	DETAIL_WINDOW_LEADED_SQUARE,
	DETAIL_WINDOW_FOUR_PANE,
	DETAIL_DOOR_STRAPS,
	DETAIL_DOOR_STUDDED,
	DETAIL_COUNT
} detail_t;

static const int DETAIL_CELLS[DETAIL_COUNT][2] = { { 256, 0 }, { 512, 0 }, { 1024, 512 }, { 1280, 512 } };

// The last piece added drawn with a cell of the details atlas on its broad
// faces (wreck_file.h's detail)
static void set_detail(making_t *making, detail_t detail)
{
	wb_draft_piece_t *piece;

	if (making->draft->count == 0)
	{
		return;
	}
	piece = &making->draft->pieces[making->draft->count - 1];
	piece->detail[0] = (float)DETAIL_CELLS[detail][0] / 2048.0f;
	piece->detail[1] = (float)DETAIL_CELLS[detail][1] / 2048.0f;
	piece->detail[2] = (float)(DETAIL_CELLS[detail][0] + 256) / 2048.0f;
	piece->detail[3] = (float)(DETAIL_CELLS[detail][1] + 512) / 2048.0f;
}

// A box lying square to the world: sizes along x, y, z
static void add_box(making_t *making, wreck_material_t material, float size_x, float size_y, float size_z, float x, float y, float z)
{
	const float size[3] = { size_x, size_y, size_z };

	add_piece(making, WB_SHAPE_BOX, material, size, x, y, z, NO_TURN);
}

// A lamp hung from a beam (its bottom at ceiling) on a rod this long, a
// hair into both: a glass box giving light in the game, as big as the
// light's glowing core ([lamps] light_core in data/wreck.ini: 0.09 m), what
// a stone hits there (the game draws it lost within the glow: wrecks.c)
static void hang_lamp(making_t *making, float x, float z, float ceiling, float rod)
{
	const float lamp = 0.18f;

	add_box(making, WRECK_MATERIAL_WOOD, 0.04f, rod + 0.01f, 0.04f, x, ceiling - 0.5f * rod + 0.005f, z);
	add_box(making, WRECK_MATERIAL_GLASS, lamp, lamp, lamp, x, ceiling - rod - 0.5f * lamp + 0.005f, z);
	set_lamp(making);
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

// A box from one point to another (heights above the ground), of a size
// across: size_y one way, size_z along side (square to the way it runs)
static void add_beam(making_t *making, wreck_material_t material, const float from[3], const float to[3], float size_y, float size_z,
	const float side[3])
{
	float along[3];
	float across[3];
	float length;
	float rotation[4];

	wb_vector_subtract(to, from, along);
	length = wb_vector_length(along);
	for (int k = 0; k < 3; k++)
	{
		along[k] /= length;
	}
	// (own y: side x along, so its own z is side)
	wb_vector_cross(side, along, across);
	rotation_from_axes(along, across, rotation);
	{
		const float size[3] = { length, size_y, size_z };

		add_piece(making, WB_SHAPE_BOX, material, size, 0.5f * (from[0] + to[0]), 0.5f * (from[1] + to[1]), 0.5f * (from[2] + to[2]), rotation);
	}
}

// A log from one point to another (heights above the ground)
static void add_log_between(making_t *making, const float from[3], const float to[3], float radius)
{
	float along[3];
	float side[3] = { 0.0f, 0.0f, 1.0f };
	float across[3];
	float length;
	float rotation[4];

	wb_vector_subtract(to, from, along);
	length = wb_vector_length(along);
	for (int k = 0; k < 3; k++)
	{
		along[k] /= length;
	}
	// (any way square to it: a log is round)
	if (SDL_fabsf(along[2]) > 0.9f)
	{
		side[0] = 1.0f;
		side[2] = 0.0f;
	}
	wb_vector_cross(side, along, across);
	wb_vector_cross(along, across, side);
	{
		float across_length = wb_vector_length(across);

		for (int k = 0; k < 3; k++)
		{
			across[k] /= across_length;
		}
	}
	rotation_from_axes(along, across, rotation);
	{
		const float size[3] = { length, 2.0f * radius, 2.0f * radius };

		add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, size, 0.5f * (from[0] + to[0]), 0.5f * (from[1] + to[1]), 0.5f * (from[2] + to[2]),
			rotation);
	}
}

// A log standing upright, from its foot to its top
static void add_upright_log(making_t *making, float x, float z, float bottom, float top, float radius)
{
	// (along its own x turned upright)
	const float upright[4] = { 0.0f, 0.0f, SDL_sqrtf(0.5f), SDL_sqrtf(0.5f) };
	const float size[3] = { top - bottom, 2.0f * radius, 2.0f * radius };

	add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, size, x, 0.5f * (bottom + top), z, upright);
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

#define LINTEL_GAP 0.02f

// One course of a stone wall: blocks of about block_length (the joints
// half a block on in odd courses), none where an opening is, a lintel over
// each opening the course is just above
static void stone_course(making_t *making, wall_line_t line, float from, float to, float bottom, float height, float depth, int course,
	const opening_t *openings, int opening_count)
{
	float block_length = making->block_length;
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

			// (clear of the blocks beside it: it bears down on the jambs
			// alone; held from the side too, the wall over it sheared
			// that mortar)
			add_wall_box(making, WRECK_MATERIAL_WOOD, line, lintel_from, lintel_to, bottom, height, depth);
			take_out(&spans, lintel_from - LINTEL_GAP, lintel_to + LINTEL_GAP);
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
#define JAMB_OVER_OPENING (PANE_GAP + 0.01f) // how far a window's jambs and head come in over its opening's edges
#define DOOR_POST_REACH 0.45f         // a wall's own post this near a door's (between their faces) is left out: the door's stands for it

// A glass pane in an opening of a wall, in the wall's middle
static void add_pane(making_t *making, wall_line_t line, const opening_t *opening)
{
	add_wall_box(making, WRECK_MATERIAL_GLASS, line, opening->from + PANE_GAP, opening->to - PANE_GAP, opening->bottom,
		opening->top - opening->bottom - PANE_GAP, making->pane_thickness);
}

// A window in an opening of a stone wall: a wooden sill across its bottom,
// the pane on it (on the blocks themselves it straddled joints that
// settle apart, and its glazing broke)
static void add_window(making_t *making, wall_line_t line, const opening_t *opening)
{
	const float sill_height = 0.04f;
	const opening_t above_sill = { opening->from, opening->to, opening->bottom + sill_height, opening->top };

	add_wall_box(making, WRECK_MATERIAL_WOOD, line, opening->from, opening->to, opening->bottom, sill_height, 0.12f);
	add_pane(making, line, &above_sill);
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
	wreck_material_t board_material;   // (and the gables')
	int board_look;                    // the roof's boards' look (wreck_file.h: their building's second wood, 1), not the gables'
	float board_thickness;
	int board_pieces;                  // each row of boards in this many along the ridge (glass: a pane a bay, from rafter to rafter)
	float overhang;                    // past the edge
	float pitch_degrees;
	bool tile_slopes;                  // beaver tail tiles over the boards (wb_tiles.h): looks till knocked loose
	bool shingle_slopes;               // wooden shingles over them instead (the same, roof_tiles.h's [shingles])
	bool slate_slopes;                 // slates over them instead (hung as the tiles, [slates])
	bool meet_at_ridge;                // the boards (and the shingles) up to where the two sides meet (an A: no cap over a gap)
	// A hatch in the gable at the ridge's far end (+): this wide, from and
	// to these heights over the walls' top (none: hatch_width 0)
	float hatch_width;
	float hatch_bottom;
	float hatch_top;
	// Collar ties: a beam across from each rafter to the one facing it, on
	// their sides, this share of the way from the walls' top up to the
	// ridge (the two slopes held together; 0: none)
	float collar_share;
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
	float board_thickness = roof->board_thickness;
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
	// (the boards' and tiles': over the rafters, up to the middle if the two
	// sides meet there, their outsides' edges together)
	float board_reach = ridge_reach + (roof->meet_at_ridge ? (rafter_height + board_thickness) * sine / cosine : 0.0f);
	float row_width = (board_reach - foot_reach) / roof->board_rows;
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
			// (its collar tie, once for both sides: across to the rafter
			// facing it, on the two's sides, its ends within them)
			if (roof->collar_share > 0.0f && side < 0)
			{
				const float collar_height = 0.16f;
				const float collar_width = 0.06f;
				float height = roof->collar_share * (ridge - roof->walls_top);
				float under = roof->edge - height * cosine / sine;
				float half_length = under + rafter_height / sine - 0.02f;
				float x = u + 0.5f * rafter_width + 0.5f * collar_width;

				// (the last rafter's on its inside)
				if (rafter == roof->rafter_count - 1)
				{
					x = u - 0.5f * rafter_width - 0.5f * collar_width;
				}
				if (under > 0.1f)
				{
					const float collar_size[3] = { collar_width, collar_height, 2.0f * half_length };
					const float collar_middle[3] = { x, roof->walls_top + height, 0.0f };

					add_roof_box(making, roof, WRECK_MATERIAL_WOOD, collar_size, collar_middle, along_ridge, up);
				}
			}
		}
		// Boards, and tiles on them (rows of four, every other row half a
		// tile on); their own x up the slope, their own z along the ridge
		for (int row = 0; row < roof->board_rows; row++)
		{
			float along = foot_reach + (row + 0.5f) * row_width;
			float board_lift = rafter_height + 0.5f * board_thickness;
			float tile_lift = rafter_height + board_thickness + 0.5f * tile_thickness;
			int pieces = SDL_max(roof->board_pieces, 1);
			const float board_size[3] = { row_width, board_thickness, length / pieces };
			float tile_length = length / 4.0f;
			float start = roof->from;

			for (int piece = 0; piece < pieces; piece++)
			{
				const float board_middle[3] = { roof->from + (piece + 0.5f) * board_size[2], roof->walls_top + up_slope[1] * along + out[1] * board_lift,
					side * roof->edge + up_slope[2] * along + out[2] * board_lift };

				add_roof_box(making, roof, roof->board_material, board_size, board_middle, up_slope, out);
				set_look_since(making, making->draft->count - 1, roof->board_look);
			}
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
	// Tiles over the boards: a tiled slope each side, over the boards' top,
	// its own x along the ridge, y up the slope, z out of it
	for (int side = -1; side <= 1 && (roof->tile_slopes || roof->shingle_slopes || roof->slate_slopes) && making->draft->tile_count < WB_DRAFT_TILES_MAX; side += 2)
	{
		const float up_slope[3] = { 0.0f, sine, -side * cosine };
		const float out[3] = { 0.0f, cosine, side * sine };
		float along = 0.5f * (foot_reach + board_reach);
		float lift = rafter_height + board_thickness;
		float middle[3];
		float y_axis[3];
		float z_axis[3];
		float x_axis[3];
		wreck_file_plaster_t *slope = &making->draft->tiles[making->draft->tile_count++];

		roof_to_world(roof, 0.5f * (roof->from + roof->to), roof->walls_top + up_slope[1] * along + out[1] * lift,
			side * roof->edge + up_slope[2] * along + out[2] * lift, middle);
		roof_to_world(roof, up_slope[0], up_slope[1], up_slope[2], y_axis);
		roof_to_world(roof, out[0], out[1], out[2], z_axis);
		wb_vector_cross(y_axis, z_axis, x_axis);
		rotation_from_axes(x_axis, y_axis, slope->rotation);
		slope->position[0] = middle[0];
		slope->position[1] = making->ground + middle[1];
		slope->position[2] = middle[2];
		slope->half_size[0] = 0.5f * length;
		slope->half_size[1] = 0.5f * (board_reach - foot_reach);
		slope->thickness = 0.014f;
		slope->kind = roof->shingle_slopes ? WRECK_FILE_SHINGLES : (roof->slate_slopes ? WRECK_FILE_SLATES : WRECK_FILE_TILES);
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

			// (round a hatch: under it and over it)
			bool cut = side > 0 && roof->hatch_width > 0.0f && SDL_fabsf(v) < 0.5f * (roof->hatch_width + board_width) - 0.01f;
			float spans[2][2] = { { 0.0f, cut ? SDL_min(roof->hatch_bottom, height) : height }, { cut ? roof->hatch_top : height, height } };

			for (int span = 0; span < 2; span++)
			{
				float span_height = spans[span][1] - spans[span][0];

				if (span_height > 0.1f)
				{
					const float size[3] = { 0.03f, span_height, board_width };
					const float middle[3] = { side * roof->gable_at, roof->walls_top + spans[span][0] + 0.5f * span_height, v };

					add_roof_box(making, roof, roof->board_material, size, middle, along_ridge, up);
				}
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
	add_window(making, straight_wall(0, front_z), &front[1]);
	add_window(making, straight_wall(0, front_z), &front[2]);
	add_window(making, straight_wall(0, -front_z), &back[0]);
	add_window(making, straight_wall(0, -front_z), &back[1]);
	add_window(making, straight_wall(2, -side_x), &left[0]);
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
	gable_roof_t roof = { 0 };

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
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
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
			add_window(making, line, opening);
		}
	}
}

// A hub on a windshaft's end (at a height, its front at front_z), four
// sails crosswise in front of it, each a spar with a sail board along its
// trailing side
static void add_sails(making_t *making, float shaft_y, float front_z, float hub_size, float hub_depth, float spar_length, float spar_size,
	float sail_length, float sail_width)
{
	float sails_z = front_z + hub_depth + 0.5f * spar_size;
	const float forward[3] = { 0.0f, 0.0f, 1.0f };

	add_box(making, WRECK_MATERIAL_WOOD, hub_size, hub_size, hub_depth, 0.0f, shaft_y, front_z + 0.5f * hub_depth);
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
	gable_roof_t roof = { 0 };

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
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.25f;
	roof.pitch_degrees = 35.0f;
	gable_roof(making, &roof);
	add_sails(making, shaft_y, shaft_front, 0.5f, 0.3f, 4.5f, 0.08f, 3.0f, 0.7f);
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
// The watchtower

// Four tall logs, crossed braces low on each face, a floor high up between
// them on beams, a railing, a ladder up to it, a little board roof on the
// logs' tops; a barrel on the floor
static void make_watchtower(making_t *making)
{
	const float half = 1.2f;           // the logs' middles
	const float radius = 0.15f;
	const float top = 8.6f;
	const float floor_beams = 6.0f;    // their top
	float inside = half - radius;
	float floor_top = floor_beams + 0.03f;
	gable_roof_t roof = { 0 };

	for (int corner = 0; corner < 4; corner++)
	{
		add_upright_log(making, (corner % 2) != 0 ? half : -half, corner >= 2 ? half : -half, 0.0f, top, radius);
	}
	// Braces: an X on each face, outside the logs, from a log's foot to the
	// next one's middle and back (the second just outside the first)
	for (int face = 0; face < 4; face++)
	{
		// (the face's way along, and out of it)
		float along_x = (face % 2) == 0 ? 1.0f : 0.0f;
		float along_z = (face % 2) == 0 ? 0.0f : 1.0f;
		float out_sign = face < 2 ? 1.0f : -1.0f;
		const float out[3] = { along_z * out_sign, 0.0f, along_x * out_sign };

		for (int brace = 0; brace < 2; brace++)
		{
			float offset = half + radius + 0.03f + brace * 0.06f;
			float from_along = brace == 0 ? -half : half;
			float from[3] = { along_x * from_along + out[0] * offset, 0.3f, along_z * from_along + out[2] * offset };
			float to[3] = { -along_x * from_along + out[0] * offset, 3.6f, -along_z * from_along + out[2] * offset };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.12f, 0.06f, out);
		}
	}
	// Girts all round at the braces' top; the floor's beams between the
	// logs, its boards across them
	for (int side = -1; side <= 1; side += 2)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side * half), -inside, inside, 3.6f, 0.15f, 0.12f);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * half), -inside, inside, 3.6f, 0.15f, 0.12f);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side * half), -inside, inside, floor_beams - 0.2f, 0.2f, 0.12f);
	}
	for (int board = 0; board < 10; board++)
	{
		float width = 2.0f * inside / 10.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -inside + (board + 0.5f) * width), -half - 0.06f, half + 0.06f, floor_beams,
			0.03f, width);
	}
	// The railing: two rails between the logs on three sides, the ladder's
	// side open below the upper one
	for (int side = -1; side <= 1; side += 2)
	{
		for (int rail = 0; rail < 2; rail++)
		{
			float height = floor_top + (rail == 0 ? 0.5f : 1.0f);

			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * half), -inside, inside, height, 0.08f, 0.08f);
			if (side < 0 || rail == 1)
			{
				add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side * half), -inside, inside, height, 0.08f, 0.08f);
			}
		}
	}
	// The ladder: two stringers leaning on the floor's front edge, rungs
	// between them
	{
		const float side_way[3] = { 1.0f, 0.0f, 0.0f };
		float foot_z = half + 2.2f;
		float top_z = half + 0.08f;
		int rungs = 18;

		for (int stringer = -1; stringer <= 1; stringer += 2)
		{
			const float from[3] = { stringer * 0.3f, 0.0f, foot_z };
			const float to[3] = { stringer * 0.3f, floor_top, top_z };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.08f, 0.05f, side_way);
		}
		for (int rung = 1; rung < rungs; rung++)
		{
			float share = (float)rung / rungs;
			float y = share * floor_top;
			float z = foot_z + share * (top_z - foot_z);

			add_box(making, WRECK_MATERIAL_WOOD, 0.55f, 0.04f, 0.04f, 0.0f, y + 0.06f, z - 0.065f);
		}
	}
	// The roof on the logs' tops
	roof.ridge_axis = 0;
	roof.edge = half + radius;
	roof.walls_top = top;
	roof.from = -half - 0.45f;
	roof.to = half + 0.45f;
	roof.rafter_count = 2;
	roof.rafter_from = -half;
	roof.rafter_to = half;
	roof.gable_at = 0.0f;
	roof.board_rows = 5;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.3f;
	roof.pitch_degrees = 35.0f;
	gable_roof(making, &roof);
	// A barrel on the floor
	add_upright_log(making, -0.5f, -0.5f, floor_top, floor_top + 0.8f, 0.3f);
}

// ---------------------------------------------------------------------------
// The greenhouse

// A low stone plinth, wooden posts on it, glass between them (resting on
// the plinth), a glass gable roof on rafters, its ends glass; a door in
// the front; benches inside
static void make_greenhouse(making_t *making)
{
	const float half_x = 2.0f;
	const float half_z = 3.0f;
	const float plinth_wall = 0.2f;
	const float plinth_course = 0.3f;
	const int plinth_courses = 2;
	float plinth_top = plinth_courses * plinth_course;
	const float post_size = 0.08f;
	const float post_height = 1.6f;
	float posts_top = plinth_top + post_height;
	float line_x = half_x - 0.5f * plinth_wall;
	float line_z = half_z - 0.5f * plinth_wall;
	const opening_t door_gap = { -0.45f, 0.45f, 0.0f, 10.0f };
	gable_roof_t roof = { 0 };

	// The plinth (the front one left open for the door)
	for (int course = 0; course < plinth_courses; course++)
	{
		bool even = (course % 2) == 0;
		float long_half = even ? half_z : half_z - plinth_wall;
		float short_half = even ? half_x - plinth_wall : half_x;
		float bottom = course * plinth_course;

		stone_course(making, straight_wall(2, -line_x), -long_half, long_half, bottom, plinth_course, plinth_wall, course, NULL, 0);
		stone_course(making, straight_wall(2, line_x), -long_half, long_half, bottom, plinth_course, plinth_wall, course, NULL, 0);
		stone_course(making, straight_wall(0, -line_z), -short_half, short_half, bottom, plinth_course, plinth_wall, course, NULL, 0);
		stone_course(making, straight_wall(0, line_z), -short_half, short_half, bottom, plinth_course, plinth_wall, course, &door_gap, 1);
	}
	// Posts on the long sides a meter apart, the panes between them; on the
	// ends at the corners and either side of the door; plates on the long
	// sides' tops for the rafters
	for (int side = -1; side <= 1; side += 2)
	{
		wall_line_t line = straight_wall(2, side * line_x);
		int gaps = 6;
		float spacing = 2.0f * line_z / gaps;

		for (int post = 0; post <= gaps; post++)
		{
			float at = -line_z + post * spacing;

			add_wall_box(making, WRECK_MATERIAL_WOOD, line, at - 0.5f * post_size, at + 0.5f * post_size, plinth_top, post_height, post_size);
			if (post < gaps)
			{
				const opening_t pane = { at + 0.5f * post_size, at + spacing - 0.5f * post_size, plinth_top, posts_top };

				add_pane(making, line, &pane);
			}
		}
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, -line_z - 0.5f * post_size, line_z + 0.5f * post_size, posts_top, post_size, post_size);
	}
	for (int end = -1; end <= 1; end += 2)
	{
		wall_line_t line = straight_wall(0, end * line_z);
		// (between the corner posts' faces; the front's in two, the door
		// between)
		float inner = line_x - 0.5f * post_size;

		// (a beam across the end's top, between the long sides' plates: the
		// gable stands on it)
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, -inner, inner, posts_top, post_size, post_size);
		if (end < 0)
		{
			// (in three, posts between: one pane that wide broke off its sill)
			float third = 2.0f * inner / 3.0f;

			for (int pane_index = 0; pane_index < 3; pane_index++)
			{
				float from = -inner + pane_index * third + (pane_index > 0 ? 0.5f * post_size : 0.0f);
				float to = -inner + (pane_index + 1) * third - (pane_index < 2 ? 0.5f * post_size : 0.0f);
				const opening_t pane = { from, to, plinth_top, posts_top };

				add_pane(making, line, &pane);
				if (pane_index < 2)
				{
					add_wall_box(making, WRECK_MATERIAL_WOOD, line, to, to + post_size, plinth_top, post_height, post_size);
				}
			}
		}
		else
		{
			const opening_t left = { -inner, door_gap.from - post_size, plinth_top, posts_top };
			const opening_t right = { door_gap.to + post_size, inner, plinth_top, posts_top };
			const opening_t door = { door_gap.from, door_gap.to, 0.0f, posts_top - 0.1f };

			add_wall_box(making, WRECK_MATERIAL_WOOD, line, door_gap.from - post_size, door_gap.from, 0.0f, posts_top, post_size);
			add_wall_box(making, WRECK_MATERIAL_WOOD, line, door_gap.to, door_gap.to + post_size, 0.0f, posts_top, post_size);
			add_pane(making, line, &left);
			add_pane(making, line, &right);
			add_door(making, line, &door);
		}
	}
	// The roof: glass on rafters, its ridge along z, glass gables
	roof.ridge_axis = 2;
	roof.edge = line_x + 0.5f * post_size;
	roof.walls_top = posts_top + post_size;
	roof.from = -line_z;
	roof.to = line_z;
	roof.rafter_count = 7;
	roof.rafter_from = -line_z;
	roof.rafter_to = line_z;
	roof.gable_at = line_z;
	roof.board_rows = 4;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_GLASS;
	// (a pane a bay, thick enough: long thin ones cracked bending)
	roof.board_thickness = 0.012f;
	roof.board_pieces = 6;
	roof.overhang = 0.1f;
	roof.pitch_degrees = 30.0f;
	gable_roof(making, &roof);
	// Benches along the long sides inside: legs, a top of two boards
	for (int side = -1; side <= 1; side += 2)
	{
		float x = side * (line_x - 0.6f);

		for (int leg = 0; leg < 3; leg++)
		{
			add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.7f, 0.08f, x, 0.35f, -2.0f + leg * 2.0f);
		}
		add_box(making, WRECK_MATERIAL_WOOD, 0.3f, 0.04f, 4.6f, x - 0.15f, 0.72f, 0.0f);
		add_box(making, WRECK_MATERIAL_WOOD, 0.3f, 0.04f, 4.6f, x + 0.15f, 0.72f, 0.0f);
	}
}

// ---------------------------------------------------------------------------
// The keep

// A square stone tower: a door with a lintel, arrow slits in the other sides,
// battlements round its top (merlons at the corners and between), a
// flagpole on a corner
static void make_keep(making_t *making)
{
	const float half = 3.0f;
	const float wall = 0.5f;
	const float course_height = 0.6f;
	const int courses = 12;
	float line = half - 0.5f * wall;
	float top = courses * course_height;
	const opening_t door = { -0.45f, 0.45f, 0.0f, 4.0f * course_height };
	const opening_t slits[2] = {
		{ -0.1f, 0.1f, 6.0f * course_height, 8.0f * course_height },
		{ -0.1f, 0.1f, 9.0f * course_height, 11.0f * course_height },
	};
	// (none over the door: the wall over it, cut by slits, sheared)
	const opening_t front[1] = { door };

	for (int course = 0; course < courses; course++)
	{
		bool even = (course % 2) == 0;
		float front_half = even ? half : half - wall;
		float side_half = even ? half - wall : half;
		float bottom = course * course_height;

		stone_course(making, straight_wall(0, line), -front_half, front_half, bottom, course_height, wall, course, front, 1);
		stone_course(making, straight_wall(0, -line), -front_half, front_half, bottom, course_height, wall, course, slits, 2);
		stone_course(making, straight_wall(2, -line), -side_half, side_half, bottom, course_height, wall, course, slits, 2);
		stone_course(making, straight_wall(2, line), -side_half, side_half, bottom, course_height, wall, course, slits, 2);
	}
	add_door(making, straight_wall(0, line), &door);
	// Battlements: merlons on the front and back running to the corners,
	// on the sides between them
	for (int wall_index = 0; wall_index < 4; wall_index++)
	{
		bool front_or_back = wall_index < 2;
		float sign = (wall_index % 2) == 0 ? 1.0f : -1.0f;
		wall_line_t wall_line = straight_wall(front_or_back ? 0 : 2, sign * line);
		float from = front_or_back ? -half : -half + wall;
		float to = -from;
		int segments = front_or_back ? 9 : 7;
		float length = (to - from) / segments;

		for (int segment = 0; segment < segments; segment += 2)
		{
			add_wall_box(making, WRECK_MATERIAL_BRICK, wall_line, from + segment * length, from + (segment + 1) * length, top, 0.7f, wall);
		}
	}
	// The flagpole on the front left corner's merlon, a flag on it
	add_upright_log(making, -line, line, top + 0.7f, top + 3.7f, 0.06f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.9f, 0.55f, 0.02f, -line + 0.06f + 0.45f, top + 3.3f, line);
}

// ---------------------------------------------------------------------------
// Log walls

// An opening in a log wall: along it, and which layers it takes; left
// empty (a way through), or, a door's (from the floor), its door swung in
// to the inside's side across the wall (+1 or -1; 0 shut)
typedef struct
{
	float from, to;
	int first_layer, last_layer;
	bool empty;
	int swing_in;
} log_opening_t;

// One wall's log at a layer (x along x through z, or along z through x),
// the openings left; a glass pane or a door in each opening, once. Logs
// of a radius, layer over layer a step apart (a little less than their
// thickness: they sit a little into each other)
// A log wall's window's frames, on both its faces: jambs against the logs'
// ends either side, a head and a sill between them (a hair into them, the
// boards nailed so), coming in over the opening's edges in front of the pane
// and too far from it to be linked to it (TOUCH_METERS in wb_build.c: the
// glass bears none of the wall), out to a hair short of the logs' round
#define LOG_FRAME_WIDTH 0.06f
#define LOG_POST_WIDTH 0.1f            // a log wall's door's or way through's posts'

static void log_window_frames(making_t *making, int axis, float across, float radius, const opening_t *opening)
{
	float near_face = 0.5f * making->pane_thickness + 0.02f;
	float far_face = radius - 0.01f;
	float depth = far_face - near_face;
	float width = LOG_FRAME_WIDTH;
	float height = opening->top - opening->bottom;

	for (int face = -1; face <= 1; face += 2)
	{
		wall_line_t line = straight_wall(axis, across + face * 0.5f * (near_face + far_face));

		add_wall_box(making, WRECK_MATERIAL_WOOD, line, opening->from, opening->from + width, opening->bottom, height, depth);
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, opening->to - width, opening->to, opening->bottom, height, depth);
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, opening->from + width - 0.002f, opening->to - width + 0.002f, opening->top - width, width, depth);
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, opening->from + width - 0.002f, opening->to - width + 0.002f, opening->bottom, width, depth);
	}
}

static void log_wall(making_t *making, int axis, float across, float from, float to, float floor, int layer, float radius, float step,
	const log_opening_t *openings, int opening_count)
{
	float y = floor + radius + layer * step;
	spans_t spans = { { from }, { to }, 1 };

	for (int o = 0; o < opening_count; o++)
	{
		const log_opening_t *opening = &openings[o];

		if (layer >= opening->first_layer && layer <= opening->last_layer)
		{
			take_out(&spans, opening->from, opening->to);
		}
		// (filled once, at its first layer: from the log under it, or the
		// floor, to clear of the one over it)
		if (layer == opening->first_layer)
		{
			float bottom = floor + opening->first_layer * step;
			float top = floor + (opening->last_layer + 1) * step;
			const opening_t filled = { opening->from, opening->to, bottom, top };

			// (a way through or a door: a post up either side, the logs' ends
			// borne on it, as the walls' over them)
			if (opening->empty || (opening->first_layer == 0 && opening->swing_in != 0))
			{
				add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(axis, across), opening->from, opening->from + LOG_POST_WIDTH, bottom, top - bottom,
					2.0f * radius - 0.02f);
				add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(axis, across), opening->to - LOG_POST_WIDTH, opening->to, bottom, top - bottom,
					2.0f * radius - 0.02f);
			}
			if (opening->empty)
			{
			}
			else if (opening->first_layer == 0 && opening->swing_in != 0)
			{
				// (the atlas' studded leaf, at right angles to the wall on the
				// inside, against the post at its from side, its hinged edge a
				// little into the doorway)
				const float leaf_thickness = 0.05f;
				float leaf_width = opening->to - opening->from - 2.0f * LOG_POST_WIDTH - 2.0f * PANE_GAP;
				float leaf_height = top - bottom - PANE_GAP;
				float hinge = across + opening->swing_in * (radius - 0.08f);
				float middle = hinge + opening->swing_in * 0.5f * leaf_width;
				float along = opening->from + LOG_POST_WIDTH + 0.5f * leaf_thickness;

				if (axis == 0)
				{
					add_box(making, WRECK_MATERIAL_WOOD, leaf_thickness, leaf_height, leaf_width, along, bottom + 0.5f * leaf_height, middle);
				}
				else
				{
					add_box(making, WRECK_MATERIAL_WOOD, leaf_width, leaf_height, leaf_thickness, middle, bottom + 0.5f * leaf_height, along);
				}
				set_detail(making, DETAIL_DOOR_STUDDED);
			}
			else if (opening->first_layer == 0)
			{
				add_door(making, straight_wall(axis, across), &filled);
			}
			else
			{
				add_pane(making, straight_wall(axis, across), &filled);
				if (making->atlas_log_windows)
				{
					set_detail(making, DETAIL_WINDOW_FOUR_PANE);
					log_window_frames(making, axis, across, radius, &filled);
				}
			}
		}
	}
	for (int i = 0; i < spans.count; i++)
	{
		add_log(making, axis, spans.from[i], spans.to[i], radius, across, y);
	}
}

// A box of notched log walls from x0 to x1 and z0 to z1 (the logs'
// middles): the front (z1) and back (z0) ones past the corners in even
// layers, the sides' (x0, x1) in odd ones; each wall's openings. Returns
// the walls' top
static float log_box(making_t *making, float x0, float x1, float z0, float z1, float floor, int layers, float radius, float step,
	const log_opening_t *const openings[4], const int opening_counts[4])
{
	const float long_reach = 0.4f;     // past the corner
	const float short_gap = 0.005f;    // short of the crossing log

	for (int layer = 0; layer < layers; layer++)
	{
		bool even = (layer % 2) == 0;
		float x_from = even ? x0 - long_reach : x0 + radius + short_gap;
		float x_to = even ? x1 + long_reach : x1 - radius - short_gap;
		float z_from = even ? z0 + radius + short_gap : z0 - long_reach;
		float z_to = even ? z1 - radius - short_gap : z1 + long_reach;

		log_wall(making, 0, z1, x_from, x_to, floor, layer, radius, step, openings[0], opening_counts[0]);
		log_wall(making, 0, z0, x_from, x_to, floor, layer, radius, step, openings[1], opening_counts[1]);
		log_wall(making, 2, x0, z_from, z_to, floor, layer, radius, step, openings[2], opening_counts[2]);
		log_wall(making, 2, x1, z_from, z_to, floor, layer, radius, step, openings[3], opening_counts[3]);
	}
	return floor + 2.0f * radius + (layers - 1) * step;
}

// ---------------------------------------------------------------------------
// The wooden church (as in Maramures)

#define CHURCH_LOG_RADIUS 0.14f
#define CHURCH_LOG_STEP 0.27f          // logs sit a little into each other
#define CHURCH_LOG_LAYERS 12
#define CHURCH_LINE_X 2.36f            // the side walls' logs' middles
#define CHURCH_LINE_Z 4.0f             // the front and back walls'

// The nave: a stone plinth, notched log walls on it (a door in the front,
// little windows in the sides and the back), a steep board roof with its
// ridge along it, board gables, a cross over the back. Returns the
// floor's height
static float church_nave(making_t *making)
{
	const float plinth_wall = 0.3f;
	const float plinth_course = 0.3f;
	float floor = 2.0f * plinth_course;
	const float long_reach = 0.4f;     // past the corner
	const float short_gap = 0.005f;    // short of the crossing log
	const log_opening_t door[1] = { { -0.5f, 0.5f, 0, 7, false, 0 } };
	const log_opening_t side_windows[2] = { { -2.25f, -1.75f, 5, 7, false, 0 }, { 1.75f, 2.25f, 5, 7, false, 0 } };
	const log_opening_t back_window[1] = { { -0.3f, 0.3f, 6, 8, false, 0 } };
	float walls_top = floor + 2.0f * CHURCH_LOG_RADIUS + (CHURCH_LOG_LAYERS - 1) * CHURCH_LOG_STEP;
	gable_roof_t roof = { 0 };
	float ridge;

	// The plinth, straight under the logs
	for (int course = 0; course < 2; course++)
	{
		bool even = (course % 2) == 0;
		float front_half = even ? CHURCH_LINE_X + 0.5f * plinth_wall : CHURCH_LINE_X - 0.5f * plinth_wall;
		float side_half = even ? CHURCH_LINE_Z - 0.5f * plinth_wall : CHURCH_LINE_Z + 0.5f * plinth_wall;
		float bottom = course * plinth_course;

		stone_course(making, straight_wall(0, CHURCH_LINE_Z), -front_half, front_half, bottom, plinth_course, plinth_wall, course, NULL, 0);
		stone_course(making, straight_wall(0, -CHURCH_LINE_Z), -front_half, front_half, bottom, plinth_course, plinth_wall, course, NULL, 0);
		stone_course(making, straight_wall(2, -CHURCH_LINE_X), -side_half, side_half, bottom, plinth_course, plinth_wall, course, NULL, 0);
		stone_course(making, straight_wall(2, CHURCH_LINE_X), -side_half, side_half, bottom, plinth_course, plinth_wall, course, NULL, 0);
	}
	// A stone step up to the door
	add_box(making, WRECK_MATERIAL_BRICK, 1.2f, floor, 0.4f, 0.0f, 0.5f * floor, CHURCH_LINE_Z + 0.5f * plinth_wall + 0.2f);
	// The logs: the front and back ones past the corners in even layers,
	// the sides' in odd ones
	for (int layer = 0; layer < CHURCH_LOG_LAYERS; layer++)
	{
		bool even = (layer % 2) == 0;
		float front_half = even ? CHURCH_LINE_X + long_reach : CHURCH_LINE_X - CHURCH_LOG_RADIUS - short_gap;
		float side_half = even ? CHURCH_LINE_Z - CHURCH_LOG_RADIUS - short_gap : CHURCH_LINE_Z + long_reach;

		log_wall(making, 0, CHURCH_LINE_Z, -front_half, front_half, floor, layer, CHURCH_LOG_RADIUS, CHURCH_LOG_STEP, door, 1);
		log_wall(making, 0, -CHURCH_LINE_Z, -front_half, front_half, floor, layer, CHURCH_LOG_RADIUS, CHURCH_LOG_STEP, back_window, 1);
		log_wall(making, 2, -CHURCH_LINE_X, -side_half, side_half, floor, layer, CHURCH_LOG_RADIUS, CHURCH_LOG_STEP, side_windows, 2);
		log_wall(making, 2, CHURCH_LINE_X, -side_half, side_half, floor, layer, CHURCH_LOG_RADIUS, CHURCH_LOG_STEP, side_windows, 2);
	}
	// The roof: steep, its ridge along the nave
	roof.ridge_axis = 2;
	roof.edge = CHURCH_LINE_X + CHURCH_LOG_RADIUS;
	roof.walls_top = walls_top;
	roof.from = -CHURCH_LINE_Z - 0.5f;
	roof.to = CHURCH_LINE_Z + 0.5f;
	roof.rafter_count = 9;
	roof.rafter_from = -CHURCH_LINE_Z;
	roof.rafter_to = CHURCH_LINE_Z;
	roof.gable_at = CHURCH_LINE_Z;
	roof.board_rows = 12;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.5f;
	roof.pitch_degrees = 55.0f;
	ridge = gable_roof(making, &roof);
	// A cross over the back, between the last two rafters' tops (where
	// their end faces part, its foot just wide enough to rest on both)
	{
		float foot = ridge + 0.05f / SDL_tanf(55.0f * SDL_PI_F / 180.0f);

		add_box(making, WRECK_MATERIAL_WOOD, 0.1f, 1.2f, 0.08f, 0.0f, foot + 0.6f, -CHURCH_LINE_Z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.6f, 0.08f, 0.08f, 0.0f, foot + 0.85f, -CHURCH_LINE_Z - 0.08f);
	}
	return floor;
}

// The bell tower in front of the door: four tall timbers, braces in its
// sides, knee braces in its front and back (a way through under them),
// girts, the belfry's floor, the bell on a beam, a cap of boards on the
// timbers' tops with a tall spire on it and a pinnacle on each corner, a
// cross on the spire
static void church_tower(making_t *making)
{
	const float half_x = 1.2f;
	const float near_z = CHURCH_LINE_Z + 0.8f;
	const float far_z = near_z + 2.4f;
	float middle_z = 0.5f * (near_z + far_z);
	const float post_size = 0.2f;
	const float height = 8.0f;
	float inside_x = half_x - 0.5f * post_size;
	float inside_z = 0.5f * (far_z - near_z) - 0.5f * post_size;
	const float girts[3] = { 3.5f, 6.0f, 7.2f };
	const float cap_beam = 0.2f;
	float cap_top = height + 0.12f + cap_beam + 0.03f;

	for (int corner = 0; corner < 4; corner++)
	{
		add_box(making, WRECK_MATERIAL_WOOD, post_size, height, post_size, (corner % 2) != 0 ? half_x : -half_x, 0.5f * height,
			corner >= 2 ? far_z : near_z);
	}
	// Braces: an X in each side, outside the timbers
	for (int side = -1; side <= 1; side += 2)
	{
		const float out[3] = { (float)side, 0.0f, 0.0f };

		for (int brace = 0; brace < 2; brace++)
		{
			float x = side * (half_x + 0.5f * post_size + 0.03f + brace * 0.06f);
			const float from[3] = { x, 0.3f, brace == 0 ? near_z : far_z };
			const float to[3] = { x, girts[0], brace == 0 ? far_z : near_z };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.12f, 0.06f, out);
		}
	}
	// Girts all round between the timbers; knee braces under the front's
	// and the back's lowest one
	for (int girt = 0; girt < 3; girt++)
	{
		for (int side = -1; side <= 1; side += 2)
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side < 0 ? near_z : far_z), -inside_x, inside_x, girts[girt], 0.15f, 0.12f);
			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * half_x), middle_z - inside_z, middle_z + inside_z, girts[girt], 0.15f,
				0.12f);
		}
	}
	for (int end = 0; end < 2; end++)
	{
		float z = end == 0 ? near_z - 0.5f * post_size - 0.03f : far_z + 0.5f * post_size + 0.03f;
		const float out[3] = { 0.0f, 0.0f, end == 0 ? -1.0f : 1.0f };

		for (int side = -1; side <= 1; side += 2)
		{
			const float from[3] = { side * half_x, girts[0] - 0.9f, z };
			const float to[3] = { side * (half_x - 0.9f), girts[0] + 0.07f, z };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.1f, 0.06f, out);
		}
	}
	// The belfry's floor on the middle girts of the sides
	for (int board = 0; board < 11; board++)
	{
		float width = 2.0f * inside_x / 11.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -inside_x + (board + 0.5f) * width), middle_z - inside_z - 0.06f,
			middle_z + inside_z + 0.06f, girts[1] + 0.15f, 0.03f, width);
	}
	// The bell's beam across the sides' top girts, the bell under it
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, middle_z), -half_x - 0.06f, half_x + 0.06f, girts[2] + 0.15f, 0.15f, 0.15f);
	{
		// (upright, wide at its mouth)
		const float upright[4] = { 0.0f, 0.0f, SDL_sqrtf(0.5f), SDL_sqrtf(0.5f) };
		const float bell[3] = { 0.55f, 0.6f, 0.24f };

		add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, bell, 0.0f, girts[2] + 0.15f - 0.275f, middle_z, upright);
	}
	// Plates on the timbers' tops, two beams across them under the spire,
	// the cap's boards on the beams (on the boards alone the spire broke
	// through)
	for (int side = -1; side <= 1; side += 2)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * half_x), near_z - 0.5f * post_size, far_z + 0.5f * post_size, height, 0.12f,
			post_size);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, middle_z + side * 0.3f), -half_x - 0.1f, half_x + 0.1f, height + 0.12f, cap_beam,
			0.15f);
	}
	for (int board = 0; board < 13; board++)
	{
		float width = (2.0f * half_x + post_size + 0.2f) / 13.0f;
		float x = -half_x - 0.5f * post_size - 0.1f + (board + 0.5f) * width;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, x), near_z - 0.2f, far_z + 0.2f, height + 0.12f + cap_beam, 0.03f, width);
	}
	// The spire (a cone: a log tapering to almost nothing), the pinnacles,
	// the cross
	{
		const float upright[4] = { 0.0f, 0.0f, SDL_sqrtf(0.5f), SDL_sqrtf(0.5f) };
		const float spire[3] = { 6.0f, 0.7f, 0.06f };
		const float pinnacle[3] = { 1.2f, 0.3f, 0.04f };

		add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, spire, 0.0f, cap_top + 3.0f, middle_z, upright);
		for (int corner = 0; corner < 4; corner++)
		{
			add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, pinnacle, (corner % 2) != 0 ? half_x : -half_x, cap_top + 0.6f,
				corner >= 2 ? far_z : near_z, upright);
		}
		add_box(making, WRECK_MATERIAL_WOOD, 0.06f, 0.9f, 0.06f, 0.0f, cap_top + 6.0f + 0.45f, middle_z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.5f, 0.06f, 0.06f, 0.0f, cap_top + 6.0f + 0.62f, middle_z + 0.06f);
	}
}

// Wooden crosses over graves beside the church
static void church_graves(making_t *making)
{
	for (int grave = 0; grave < 6; grave++)
	{
		float x = grave < 3 ? -5.0f : 5.0f;
		float z = -3.0f + (grave % 3) * 2.5f;

		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 1.3f, 0.08f, x, 0.65f, z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.08f, 0.6f, x + 0.08f, 0.95f, z);
	}
}

static void make_church(making_t *making)
{
	church_nave(making);
	church_tower(making);
	church_graves(making);
	fence_round(making, 9.0f, 1.0f);
}

// ---------------------------------------------------------------------------
// The palisade

#define PALISADE_HALF 7.0f             // its stakes' line, each way from the middle
#define PALISADE_RADIUS 0.2f           // the stakes' (side by side, touching)
#define PALISADE_HEIGHT 3.5f

// What was made from the first piece on, moved along the ground
static void move_pieces(making_t *making, int first, float x, float z)
{
	for (int p = first; p < making->draft->count; p++)
	{
		making->draft->pieces[p].position[0] += x;
		making->draft->pieces[p].position[2] += z;
	}
}

// A stake: a log, a little uneven in height, sharpened (a cone on it)
static void palisade_stake(making_t *making, float x, float z, int number)
{
	// (the unevenness from its number: the same every time)
	unsigned int hash = (unsigned int)number * 2654435761u;
	float height = PALISADE_HEIGHT + 0.3f * ((float)((hash >> 16) & 0xff) / 255.0f - 0.5f);
	const float upright[4] = { 0.0f, 0.0f, SDL_sqrtf(0.5f), SDL_sqrtf(0.5f) };
	const float point[3] = { 0.45f, 2.0f * PALISADE_RADIUS, 0.05f };

	add_upright_log(making, x, z, 0.0f, height, PALISADE_RADIUS);
	add_piece(making, WB_SHAPE_LOG, WRECK_MATERIAL_WOOD, point, x, height + 0.5f * point[0], z, upright);
}

// Rails along the stakes' inner side at two heights, in lengths of about
// three and a half meters, from one end to the other
static void palisade_rails(making_t *making, int axis, float across, float from, float to)
{
	const float radius = 0.1f;
	const float heights[2] = { 0.8f, 2.6f };
	int lengths = (int)SDL_ceilf((to - from) / 3.5f);
	float length = (to - from) / lengths;

	for (int row = 0; row < 2; row++)
	{
		for (int piece = 0; piece < lengths; piece++)
		{
			add_log(making, axis, from + piece * length, from + (piece + 1) * length, radius, across, heights[row]);
		}
	}
}

static void make_palisade(making_t *making)
{
	const float spacing = 2.0f * PALISADE_RADIUS;
	const float gate_post_radius = 0.25f;
	const float gate_post_height = 4.2f;
	float gate_post_x = 1.6f - gate_post_radius;
	float gate_inside = gate_post_x - gate_post_radius;
	float inner = PALISADE_HALF - PALISADE_RADIUS;
	float rail_line = inner - 0.1f;
	int front_count = (int)SDL_lroundf(2.0f * PALISADE_HALF / spacing) + 1;
	int side_count = front_count - 2;
	int number = 0;
	int first;

	// Stakes: the front and back ones from corner to corner, the sides'
	// between them; none in the gate's way
	for (int i = 0; i < front_count; i++)
	{
		float x = -PALISADE_HALF + i * spacing;

		palisade_stake(making, x, -PALISADE_HALF, number++);
		if (SDL_fabsf(x) > gate_post_x + gate_post_radius)
		{
			palisade_stake(making, x, PALISADE_HALF, number++);
		}
	}
	for (int i = 0; i < side_count; i++)
	{
		float z = -PALISADE_HALF + (i + 1) * spacing;

		palisade_stake(making, -PALISADE_HALF, z, number++);
		palisade_stake(making, PALISADE_HALF, z, number++);
	}
	// Rails inside (the front's either side of the gate)
	palisade_rails(making, 0, -rail_line, -rail_line + 0.1f, rail_line - 0.1f);
	palisade_rails(making, 2, -rail_line, -rail_line + 0.1f, rail_line - 0.1f);
	palisade_rails(making, 2, rail_line, -rail_line + 0.1f, rail_line - 0.1f);
	palisade_rails(making, 0, rail_line, -rail_line + 0.1f, -gate_post_x - gate_post_radius);
	palisade_rails(making, 0, rail_line, gate_post_x + gate_post_radius, rail_line - 0.1f);
	// The gate: two thick posts, a log across their tops, two leaves of
	// upright boards with bars across inside (standing on the ground:
	// hung on the posts, they tilted them out of their neighbors' notches)
	add_upright_log(making, -gate_post_x, PALISADE_HALF, 0.0f, gate_post_height, gate_post_radius);
	add_upright_log(making, gate_post_x, PALISADE_HALF, 0.0f, gate_post_height, gate_post_radius);
	add_log(making, 0, -gate_post_x - 0.4f, gate_post_x + 0.4f, 0.2f, PALISADE_HALF, gate_post_height + 0.2f);
	for (int leaf = -1; leaf <= 1; leaf += 2)
	{
		const int boards = 4;
		float width = gate_inside / boards;
		const float leaf_bottom = 0.0f;
		const float leaf_height = 3.0f;

		for (int board = 0; board < boards; board++)
		{
			float x = leaf * (board + 0.5f) * width;

			add_box(making, WRECK_MATERIAL_WOOD, width, leaf_height, 0.08f, x, leaf_bottom + 0.5f * leaf_height, PALISADE_HALF);
		}
		for (int bar = 0; bar < 2; bar++)
		{
			add_box(making, WRECK_MATERIAL_WOOD, gate_inside - 0.05f, 0.15f, 0.06f, leaf * 0.5f * gate_inside, bar == 0 ? 0.6f : 2.4f,
				PALISADE_HALF - 0.04f - 0.03f);
		}
	}
	// The watchtower in the back left corner, inside, its ladder towards
	// the yard
	first = making->draft->count;
	make_watchtower(making);
	move_pieces(making, first, -PALISADE_HALF + 1.8f, -PALISADE_HALF + 1.8f);
}

// ---------------------------------------------------------------------------
// The half-timbered cottage

// A stone plinth under four walls' lines (x and z each way from the
// middle), the corners overlapping course to course
static void stone_plinth(making_t *making, float line_x, float line_z, float depth, float course_height, int courses)
{
	for (int course = 0; course < courses; course++)
	{
		bool even = (course % 2) == 0;
		float front_half = even ? line_x + 0.5f * depth : line_x - 0.5f * depth;
		float side_half = even ? line_z - 0.5f * depth : line_z + 0.5f * depth;
		float bottom = course * course_height;

		stone_course(making, straight_wall(0, line_z), -front_half, front_half, bottom, course_height, depth, course, NULL, 0);
		stone_course(making, straight_wall(0, -line_z), -front_half, front_half, bottom, course_height, depth, course, NULL, 0);
		stone_course(making, straight_wall(2, -line_x), -side_half, side_half, bottom, course_height, depth, course, NULL, 0);
		stone_course(making, straight_wall(2, line_x), -side_half, side_half, bottom, course_height, depth, course, NULL, 0);
	}
}

// What fills a bay of a timber wall, below its rail and above it
typedef enum
{
	BAY_PANELS,                        // daub both
	BAY_WINDOW,                        // daub below, a glass pane above
	BAY_DOOR                           // a door up to a lintel, daub over it
} bay_t;

// One timber-framed wall along its line, from one end post to the other
// (its posts' middles), between the sill's top and the head beam's
// bottom: posts, a rail across each bay, what fills the bays; a brace on
// its outer side across each end bay
static void timber_wall(making_t *making, wall_line_t line, float outward_x, float outward_z, float from, float to, float bottom, float top,
	const bay_t *bays, int bay_count, bool end_posts)
{
	const float post_size = 0.15f;
	const float rail_height = 0.12f;
	const float panel_depth = 0.1f;
	float rail_bottom = bottom + 0.9f;
	float spacing = (to - from) / bay_count;

	for (int post = 0; post <= bay_count; post++)
	{
		float at = from + post * spacing;

		if (end_posts || (post > 0 && post < bay_count))
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, line, at - 0.5f * post_size, at + 0.5f * post_size, bottom, top - bottom, post_size);
		}
	}
	for (int bay = 0; bay < bay_count; bay++)
	{
		float left = from + bay * spacing + 0.5f * post_size;
		float right = from + (bay + 1) * spacing - 0.5f * post_size;
		// (the door's lintel high, the rest's rail low)
		float rail = bays[bay] == BAY_DOOR ? bottom + 2.0f : rail_bottom;

		add_wall_box(making, WRECK_MATERIAL_WOOD, line, left, right, rail, rail_height, post_size);
		if (bays[bay] == BAY_DOOR)
		{
			const opening_t door = { left, right, bottom, rail };

			add_door(making, line, &door);
		}
		else
		{
			add_wall_box(making, WRECK_MATERIAL_BRICK, line, left, right, bottom, rail - bottom, panel_depth);
		}
		if (bays[bay] == BAY_WINDOW)
		{
			const opening_t window = { left, right, rail + rail_height, top };

			add_pane(making, line, &window);
		}
		else
		{
			add_wall_box(making, WRECK_MATERIAL_BRICK, line, left, right, rail + rail_height, top - rail - rail_height, panel_depth);
		}
	}
	// Braces across the end bays, on the outer side
	for (int end = 0; end < 2; end++)
	{
		float out = 0.5f * post_size + 0.02f;
		float near = end == 0 ? from : to;
		float far = end == 0 ? from + spacing : to - spacing;
		float cosine = SDL_cosf(line.yaw);
		float sine = SDL_sinf(line.yaw);
		const float outward[3] = { outward_x, 0.0f, outward_z };
		const float start[3] = { line.x + near * cosine + outward_x * out, bottom, line.z - near * sine + outward_z * out };
		const float finish[3] = { line.x + far * cosine + outward_x * out, top, line.z - far * sine + outward_z * out };

		add_beam(making, WRECK_MATERIAL_WOOD, start, finish, 0.12f, 0.04f, outward);
	}
}

static void make_cottage(making_t *making)
{
	const float line_x = 3.4f;         // the frame's lines
	const float line_z = 2.4f;
	const float timber = 0.15f;
	const float sill_height = 0.2f;
	const float plinth_height = 0.4f;
	float sill_top = plinth_height + sill_height;
	float head_bottom = sill_top + 2.5f;
	float walls_top = head_bottom + sill_height;
	const bay_t front[6] = { BAY_WINDOW, BAY_PANELS, BAY_DOOR, BAY_PANELS, BAY_WINDOW, BAY_WINDOW };
	const bay_t back[6] = { BAY_PANELS, BAY_WINDOW, BAY_PANELS, BAY_PANELS, BAY_WINDOW, BAY_PANELS };
	const bay_t side[4] = { BAY_PANELS, BAY_WINDOW, BAY_PANELS, BAY_PANELS };
	gable_roof_t roof = { 0 };

	stone_plinth(making, line_x, line_z, 0.3f, plinth_height, 1);
	// Sills and head beams: the front's and back's to the corners, the
	// sides' between them
	for (int level = 0; level < 2; level++)
	{
		float bottom = level == 0 ? plinth_height : head_bottom;

		for (int side_sign = -1; side_sign <= 1; side_sign += 2)
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side_sign * line_z), -line_x - 0.5f * timber, line_x + 0.5f * timber, bottom,
				sill_height, timber);
			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side_sign * line_x), -line_z + 0.5f * timber, line_z - 0.5f * timber, bottom,
				sill_height, timber);
		}
	}
	// The walls (the corner posts the front's and back's)
	timber_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, -line_x, line_x, sill_top, head_bottom, front, 6, true);
	timber_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, -line_x, line_x, sill_top, head_bottom, back, 6, true);
	timber_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, -line_z, line_z, sill_top, head_bottom, side, 4, false);
	timber_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, -line_z, line_z, sill_top, head_bottom, side, 4, false);
	// A tiled roof, its ridge along the front
	roof.ridge_axis = 0;
	roof.edge = line_z + 0.5f * timber;
	roof.walls_top = walls_top;
	roof.from = -line_x - 0.45f;
	roof.to = line_x + 0.05f;          // short of the chimney
	roof.rafter_count = 7;
	roof.rafter_from = -line_x;
	roof.rafter_to = line_x;
	roof.gable_at = line_x;
	roof.board_rows = 12;
	roof.tiled = true;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.4f;
	roof.pitch_degrees = 48.0f;
	{
		float ridge = gable_roof(making, &roof);
		// The chimney up the right side, on its own (as the inn's)
		const float course_height = 0.3f;
		float inner_x = line_x + 0.5f * timber + 0.02f;
		int courses = (int)SDL_ceilf((ridge + 0.8f) / course_height);

		for (int course = 0; course < courses; course++)
		{
			float y = (course + 0.5f) * course_height;

			if ((course % 2) == 0)
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.5f, course_height, 0.35f, inner_x + 0.25f, y, -0.175f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.5f, course_height, 0.35f, inner_x + 0.25f, y, 0.175f);
			}
			else
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.25f, course_height, 0.7f, inner_x + 0.125f, y, 0.0f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.25f, course_height, 0.7f, inner_x + 0.375f, y, 0.0f);
			}
		}
	}
	// A bench by the door
	add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.42f, 0.3f, 0.6f, 0.21f, line_z + 0.45f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.42f, 0.3f, 1.8f, 0.21f, line_z + 0.45f);
	add_box(making, WRECK_MATERIAL_WOOD, 1.5f, 0.05f, 0.35f, 1.2f, 0.445f, line_z + 0.45f);
}

// ---------------------------------------------------------------------------
// The farmhouse (a Romanian one: a porch along its front under the roof)

static void make_farmhouse(making_t *making)
{
	const float radius = 0.14f;
	const float step = 0.27f;
	const int layers = 10;
	const float half_x = 3.5f;         // the logs' middles
	const float back_z = -2.9f;
	const float front_z = 0.9f;
	const float plinth_course = 0.3f;
	float floor = 2.0f * plinth_course;
	const float post_size = 0.15f;
	float edge = -back_z + radius;     // the roof rests on the back logs' outer edge and the porch's plate's
	float plate_z = edge - 0.5f * post_size;
	const log_opening_t front_openings[3] = { { -0.5f, 0.5f, 0, 7, false, 0 }, { -2.3f, -1.6f, 3, 6, false, 0 }, { 1.6f, 2.3f, 3, 6, false, 0 } };
	const log_opening_t back_openings[2] = { { -1.8f, -1.2f, 4, 6, false, 0 }, { 1.2f, 1.8f, 4, 6, false, 0 } };
	const log_opening_t side_openings[1] = { { -1.3f, -0.7f, 4, 6, false, 0 } };
	const log_opening_t *const openings[4] = { front_openings, back_openings, side_openings, side_openings };
	const int opening_counts[4] = { 3, 2, 1, 1 };
	float walls_top;
	float post_top;
	gable_roof_t roof = { 0 };

	// The plinth: under the logs (wider under the front, the porch's
	// boards rest on it), and under the porch's front and sides
	for (int course = 0; course < 2; course++)
	{
		bool even = (course % 2) == 0;
		float bottom = course * plinth_course;
		float long_half = even ? half_x + 0.15f : half_x - 0.15f;
		float depth_z_from = even ? back_z + 0.15f : back_z - 0.15f;
		float depth_z_to = even ? front_z - 0.2f : front_z + 0.2f;

		stone_course(making, straight_wall(0, front_z), -long_half, long_half, bottom, plinth_course, 0.4f, course, NULL, 0);
		stone_course(making, straight_wall(0, back_z), -long_half, long_half, bottom, plinth_course, 0.3f, course, NULL, 0);
		stone_course(making, straight_wall(2, -half_x), depth_z_from, depth_z_to, bottom, plinth_course, 0.3f, course, NULL, 0);
		stone_course(making, straight_wall(2, half_x), depth_z_from, depth_z_to, bottom, plinth_course, 0.3f, course, NULL, 0);
		stone_course(making, straight_wall(0, plate_z), -half_x - 0.15f, half_x + 0.15f, bottom, plinth_course, 0.3f, course, NULL, 0);
		stone_course(making, straight_wall(2, -half_x), front_z + 0.2f, plate_z - 0.15f, bottom, plinth_course, 0.3f, course, NULL, 0);
		stone_course(making, straight_wall(2, half_x), front_z + 0.2f, plate_z - 0.15f, bottom, plinth_course, 0.3f, course, NULL, 0);
	}
	// The log walls, a door and windows
	walls_top = log_box(making, -half_x, half_x, back_z, front_z, floor, layers, radius, step, openings, opening_counts);
	post_top = walls_top - 0.15f;
	// The porch: boards from the logs out over its plinth, posts on them,
	// a plate on the posts, ties from the side walls' top logs to it; a
	// parapet of boards between the posts (none where the steps come up)
	for (int board = 0; board < 28; board++)
	{
		float width = 2.0f * half_x / 28.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -half_x + (board + 0.5f) * width), front_z + radius + 0.005f, plate_z + 0.15f,
			floor, 0.03f, width);
	}
	for (int post = 0; post < 6; post++)
	{
		float x = -half_x + post * (2.0f * half_x / 5.0f);

		add_box(making, WRECK_MATERIAL_WOOD, post_size, post_top - floor - 0.03f, post_size, x, 0.5f * (floor + 0.03f + post_top), plate_z);
		if (post < 5 && post != 2)
		{
			float next = -half_x + (post + 1) * (2.0f * half_x / 5.0f);

			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, plate_z), x + 0.5f * post_size, next - 0.5f * post_size, floor + 0.03f, 0.8f,
				0.04f);
		}
	}
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, plate_z), -half_x - 0.5f * post_size, half_x + 0.5f * post_size, post_top, 0.15f,
		post_size);
	for (int side = -1; side <= 1; side += 2)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * half_x), front_z + 0.4f, plate_z - 0.5f * post_size, post_top, 0.15f, post_size);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * half_x), front_z + 0.4f, plate_z - 0.5f * post_size, floor + 0.03f, 0.8f,
			0.04f);
	}
	// Two stone steps up to the porch
	add_box(making, WRECK_MATERIAL_BRICK, 1.2f, floor, 0.3f, 0.0f, 0.5f * floor, plate_z + 0.15f + 0.15f);
	add_box(making, WRECK_MATERIAL_BRICK, 1.2f, 0.5f * floor, 0.3f, 0.0f, 0.25f * floor, plate_z + 0.15f + 0.45f);
	// The roof: high, of boards, over the house and the porch both
	roof.ridge_axis = 0;
	roof.edge = edge;
	roof.walls_top = walls_top;
	roof.from = -half_x - 0.45f;
	roof.to = half_x + 0.45f;
	roof.rafter_count = 9;
	roof.rafter_from = -half_x;
	roof.rafter_to = half_x;
	roof.gable_at = half_x;
	roof.board_rows = 14;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.5f;
	roof.pitch_degrees = 45.0f;
	gable_roof(making, &roof);
}

// ---------------------------------------------------------------------------
// The brick townhouse

static void make_townhouse(making_t *making)
{
	const float half_x = 3.5f;         // outside
	const float half_z = 2.75f;
	const float ground_wall = 0.4f;    // the upper walls thinner, flush outside: inside, a ledge the joists rest on
	const float upper_wall = 0.3f;
	const float course = 0.5f;
	const int courses = 5;
	float storey = courses * course;
	const opening_t ground_front[3] = { { -0.45f, 0.45f, 0.0f, 2.0f }, { -2.4f, -1.4f, 0.5f, 1.5f }, { 1.4f, 2.4f, 0.5f, 1.5f } };
	const opening_t ground_back[2] = { { -1.9f, -0.9f, 0.5f, 1.5f }, { 0.9f, 1.9f, 0.5f, 1.5f } };
	const opening_t ground_side[1] = { { -0.5f, 0.5f, 0.5f, 1.5f } };
	const opening_t upper_front[3] = { { -0.4f, 0.4f, 3.0f, 4.0f }, { -2.4f, -1.6f, 3.0f, 4.0f }, { 1.6f, 2.4f, 3.0f, 4.0f } };
	const opening_t upper_back[2] = { { -1.9f, -1.1f, 3.0f, 4.0f }, { 1.1f, 1.9f, 3.0f, 4.0f } };
	const opening_t upper_side[1] = { { -0.4f, 0.4f, 3.0f, 4.0f } };
	gable_roof_t roof = { 0 };
	float ridge;

	for (int level = 0; level < 2; level++)
	{
		float wall = level == 0 ? ground_wall : upper_wall;
		float line_x = half_x - 0.5f * wall;
		float line_z = half_z - 0.5f * wall;
		const opening_t *front = level == 0 ? ground_front : upper_front;
		const opening_t *back = level == 0 ? ground_back : upper_back;
		const opening_t *side = level == 0 ? ground_side : upper_side;

		for (int c = 0; c < courses; c++)
		{
			int course_index = level * courses + c;
			bool even = (course_index % 2) == 0;
			float front_half = even ? half_x : half_x - wall;
			float side_half = even ? half_z - wall : half_z;
			float bottom = course_index * course;
			// (the right side's windows left out: the chimney is there)
			stone_course(making, straight_wall(0, line_z), -front_half, front_half, bottom, course, wall, course_index, front, 3);
			stone_course(making, straight_wall(0, -line_z), -front_half, front_half, bottom, course, wall, course_index, back, 2);
			stone_course(making, straight_wall(2, -line_x), -side_half, side_half, bottom, course, wall, course_index, side, 1);
			stone_course(making, straight_wall(2, line_x), -side_half, side_half, bottom, course, wall, course_index, NULL, 0);
		}
		for (int o = 0; o < 3; o++)
		{
			if (level == 0 && o == 0)
			{
				add_door(making, straight_wall(0, line_z), &front[0]);
			}
			else
			{
				add_window(making, straight_wall(0, line_z), &front[o]);
			}
		}
		add_window(making, straight_wall(0, -line_z), &back[0]);
		add_window(making, straight_wall(0, -line_z), &back[1]);
		add_window(making, straight_wall(2, -line_x), &side[0]);
	}
	// The upper floor: joists front to back on the ledges, boards on them
	{
		float joist_reach = half_z - upper_wall - 0.01f;
		float board_reach = half_x - upper_wall - 0.01f;

		for (int joist = 0; joist < 10; joist++)
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -2.7f + joist * 0.6f), -joist_reach, joist_reach, storey, 0.2f, 0.15f);
		}
		for (int board = 0; board < 19; board++)
		{
			float width = 2.0f * joist_reach / 19.0f;

			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -joist_reach + (board + 0.5f) * width), -board_reach, board_reach, storey + 0.2f,
				0.03f, width);
		}
	}
	// A tiled roof on the walls' outer edge
	roof.ridge_axis = 0;
	roof.edge = half_z;
	roof.walls_top = 2.0f * storey;
	roof.from = -half_x - 0.4f;
	roof.to = half_x - 0.05f;          // short of the chimney
	roof.rafter_count = 9;
	roof.rafter_from = -half_x + 0.5f * upper_wall;
	roof.rafter_to = half_x - 0.5f * upper_wall;
	roof.gable_at = half_x - 0.5f * upper_wall;
	roof.board_rows = 13;
	roof.tiled = true;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.35f;
	roof.pitch_degrees = 40.0f;
	ridge = gable_roof(making, &roof);
	// The chimney up the right side, on its own
	{
		const float course_height = 0.3f;
		float inner_x = half_x + 0.02f;
		int chimney_courses = (int)SDL_ceilf((ridge + 0.8f) / course_height);

		for (int c = 0; c < chimney_courses; c++)
		{
			float y = (c + 0.5f) * course_height;

			if ((c % 2) == 0)
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.5f, course_height, 0.35f, inner_x + 0.25f, y, -0.175f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.5f, course_height, 0.35f, inner_x + 0.25f, y, 0.175f);
			}
			else
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.25f, course_height, 0.7f, inner_x + 0.125f, y, 0.0f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.25f, course_height, 0.7f, inner_x + 0.375f, y, 0.0f);
			}
		}
	}
	// A shop's sign over the door: a bracket out of the wall, the sign
	// hanging under it
	add_box(making, WRECK_MATERIAL_WOOD, 0.06f, 0.08f, 0.7f, 0.9f, 2.7f, half_z + 0.35f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.03f, 0.45f, 0.55f, 0.9f, 2.7f - 0.04f - 0.225f, half_z + 0.4f);
}

// ---------------------------------------------------------------------------
// Board-clad timber walls

#define FRAME_TIMBER 0.2f              // posts, sills, plates
#define CLAD_THICKNESS 0.025f
#define CLAD_WIDTH 0.25f

// A wall's line moved out of it by a distance
static wall_line_t moved_out(wall_line_t line, float outward_x, float outward_z, float distance)
{
	line.x += outward_x * distance;
	line.z += outward_z * distance;
	return line;
}

// A plaster panel into the draft: its middle (above the ground), its turn
// (its own x across, y up, z out of its face), its half sizes and thickness
static void add_plaster(making_t *making, float x, float y, float z, const float rotation[4], float half_width, float half_height,
	float thickness)
{
	wreck_file_plaster_t *panel;

	if (making->draft->plaster_count >= WB_DRAFT_PLASTER_MAX)
	{
		return;
	}
	panel = &making->draft->plaster[making->draft->plaster_count++];
	panel->position[0] = x;
	panel->position[1] = making->ground + y;
	panel->position[2] = z;
	SDL_memcpy(panel->rotation, rotation, sizeof(panel->rotation));
	panel->half_size[0] = half_width;
	panel->half_size[1] = half_height;
	panel->thickness = thickness;
}

// Plaster over a wall along its line, offset from it towards outward (or
// inward: give outward the way the plaster faces) by distance, from one
// point of it to another and from bottom to top, round the openings in it:
// a panel for each piece of wall left between them
static void plaster_wall(making_t *making, wall_line_t line, float outward_x, float outward_z, float distance, float from, float to, float bottom,
	float top, const opening_t *openings, int opening_count)
{
	const float board = 0.0125f;
	wall_line_t face = moved_out(line, outward_x, outward_z, distance + 0.5f * board);
	// (the wall's own z out of it: (sin yaw, cos yaw); turned half round
	// if the plaster faces the other way)
	float yaw = line.yaw + (SDL_sinf(line.yaw) * outward_x + SDL_cosf(line.yaw) * outward_z < 0.0f ? SDL_PI_F : 0.0f);
	const float rotation[4] = { 0.0f, SDL_sinf(0.5f * yaw), 0.0f, SDL_cosf(0.5f * yaw) };
	float edges[2 + 2 * 8];
	int edge_count = 0;

	// Bands along the wall between the openings' sides
	edges[edge_count++] = from;
	for (int o = 0; o < opening_count && o < 8; o++)
	{
		edges[edge_count++] = SDL_clamp(openings[o].from, from, to);
		edges[edge_count++] = SDL_clamp(openings[o].to, from, to);
	}
	edges[edge_count++] = to;
	for (int i = 1; i < edge_count; i++)
	{
		for (int j = i; j > 0 && edges[j] < edges[j - 1]; j--)
		{
			float swap = edges[j];

			edges[j] = edges[j - 1];
			edges[j - 1] = swap;
		}
	}
	for (int band = 0; band + 1 < edge_count; band++)
	{
		float left = edges[band];
		float right = edges[band + 1];
		float middle = 0.5f * (left + right);
		spans_t heights = { { bottom }, { top }, 1 };

		if (right - left < 0.05f)
		{
			continue;
		}
		for (int o = 0; o < opening_count; o++)
		{
			if (openings[o].from < right - 0.01f && openings[o].to > left + 0.01f)
			{
				take_out(&heights, openings[o].bottom, openings[o].top);
			}
		}
		for (int i = 0; i < heights.count; i++)
		{
			if (heights.to[i] - heights.from[i] > 0.05f)
			{
				add_plaster(making, face.x + middle * SDL_cosf(line.yaw), 0.5f * (heights.from[i] + heights.to[i]), face.z - middle * SDL_sinf(line.yaw),
					rotation, 0.5f * (right - left), 0.5f * (heights.to[i] - heights.from[i]), board);
			}
		}
	}
}

// A timber wall along its line, clad with upright boards outside: posts
// at the bays' ends (the end ones if it has them; none inside a door down
// to the sill), a girt halfway up between each two (a header over a door
// or a window it would cross instead), the boards from clad_bottom to
// clad_top, cut round the openings. The ends are the corner posts'
// middles; a wall with them clads past the other walls' boards
static void board_clad_wall(making_t *making, wall_line_t line, float outward_x, float outward_z, float from, float to, float sill_top,
	float plate_bottom, float clad_bottom, float clad_top, int bays, bool end_posts, const opening_t *openings, int opening_count)
{
	const float girt_height = 0.15f;
	float girt_bottom = sill_top + 0.5f * (plate_bottom - sill_top) - 0.5f * girt_height;
	float spacing = (to - from) / bays;
	// (the girts and headers flush with the frame's outside: the boards
	// nailed to them)
	const float girt_depth = 0.15f;
	wall_line_t girt_line = moved_out(line, outward_x, outward_z, 0.5f * (FRAME_TIMBER - girt_depth));
	float posts[32];
	int post_count = 0;

	// Posts (and where the girts run between, the corners' too): a bay's,
	// unless a door is there or a door's own posts close by; a door's either
	// side of it (its frame its own size, the girt over it its lintel)
	for (int bay = 0; bay <= bays && post_count < 32; bay++)
	{
		float at = from + bay * spacing;
		bool in_door = false;
		bool is_end = bay == 0 || bay == bays;

		for (int o = 0; o < opening_count; o++)
		{
			bool door = openings[o].bottom <= sill_top + 0.01f;

			if (door && at > openings[o].from - 0.5f * FRAME_TIMBER - DOOR_POST_REACH && at < openings[o].to + 0.5f * FRAME_TIMBER + DOOR_POST_REACH
				&& (!is_end || (at > openings[o].from + 0.05f && at < openings[o].to - 0.05f)))
			{
				in_door = true;
			}
		}
		if (in_door)
		{
			continue;
		}
		posts[post_count++] = at;
		if (!is_end || end_posts)
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, line, at - 0.5f * FRAME_TIMBER, at + 0.5f * FRAME_TIMBER, sill_top, plate_bottom - sill_top,
				FRAME_TIMBER);
		}
	}
	for (int o = 0; o < opening_count; o++)
	{
		if (openings[o].bottom > sill_top + 0.01f)
		{
			continue;
		}
		for (int k = 0; k < 2 && post_count < 32; k++)
		{
			float at = k == 0 ? openings[o].from - 0.5f * FRAME_TIMBER : openings[o].to + 0.5f * FRAME_TIMBER;
			int place = post_count;

			// (in order along the wall: the girts run between neighbors)
			while (place > 0 && posts[place - 1] > at)
			{
				posts[place] = posts[place - 1];
				place--;
			}
			posts[place] = at;
			post_count++;
			add_wall_box(making, WRECK_MATERIAL_WOOD, line, at - 0.5f * FRAME_TIMBER, at + 0.5f * FRAME_TIMBER, sill_top, plate_bottom - sill_top,
				FRAME_TIMBER);
		}
	}
	for (int post = 0; post + 1 < post_count; post++)
	{
		float left = posts[post] + 0.5f * FRAME_TIMBER;
		float right = posts[post + 1] - 0.5f * FRAME_TIMBER;
		bool crossed = false;

		for (int o = 0; o < opening_count; o++)
		{
			const opening_t *opening = &openings[o];

			if (opening->from < right && opening->to > left && opening->bottom < girt_bottom + girt_height && opening->top > girt_bottom)
			{
				crossed = true;
				if (opening->top + girt_height <= plate_bottom)
				{
					add_wall_box(making, WRECK_MATERIAL_WOOD, girt_line, left, right, opening->top, girt_height, girt_depth);
				}
			}
		}
		if (!crossed)
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, girt_line, left, right, girt_bottom, girt_height, girt_depth);
		}
	}
	// A window's jambs: a stud either side of it, from its sill up to the
	// header over it, and a strip under the header between them, flush with
	// the frame's outside (the boards cut along them nailed to them); none
	// where a post is already there. They come in over the opening's edges
	// to hide the pane's gap, in front of the pane and too far from it to be
	// linked to it (TOUCH_METERS in wb_build.c: the glass bears none of the
	// wall)
	const float jamb_depth = 0.5f * FRAME_TIMBER - 0.03f;
	wall_line_t jamb_line = moved_out(line, outward_x, outward_z, 0.5f * (FRAME_TIMBER - jamb_depth));

	for (int o = 0; o < opening_count; o++)
	{
		const opening_t *opening = &openings[o];
		const float jamb_width = 0.1f;
		float jamb_top = opening->top + girt_height <= plate_bottom ? opening->top : plate_bottom;

		if (opening->bottom <= sill_top + 0.01f)
		{
			continue;
		}
		for (int side = 0; side < 2; side++)
		{
			float jamb_from = side == 0 ? opening->from - jamb_width : opening->to - JAMB_OVER_OPENING;
			float jamb_to = jamb_from + jamb_width + JAMB_OVER_OPENING;
			bool post_there = false;

			for (int post = 0; post < post_count; post++)
			{
				if (posts[post] - 0.5f * FRAME_TIMBER < jamb_to && posts[post] + 0.5f * FRAME_TIMBER > jamb_from)
				{
					post_there = true;
				}
			}
			if (!post_there)
			{
				add_wall_box(making, WRECK_MATERIAL_WOOD, jamb_line, jamb_from, jamb_to, opening->bottom, jamb_top - opening->bottom, jamb_depth);
			}
		}
		add_wall_box(making, WRECK_MATERIAL_WOOD, jamb_line, opening->from + JAMB_OVER_OPENING, opening->to - JAMB_OVER_OPENING,
			jamb_top - JAMB_OVER_OPENING, JAMB_OVER_OPENING, jamb_depth);
	}
	// The boards
	{
		wall_line_t outside = moved_out(line, outward_x, outward_z, 0.5f * FRAME_TIMBER + 0.5f * CLAD_THICKNESS);
		float reach = 0.5f * FRAME_TIMBER + (end_posts ? CLAD_THICKNESS : 0.0f);
		float clad_from = from - reach;
		float clad_to = to + reach;
		int columns = (int)SDL_ceilf((clad_to - clad_from) / CLAD_WIDTH);
		float width = (clad_to - clad_from) / columns;
		// (the boards' edges, and the openings' sides: a board there is cut
		// along the opening, so the plaster over it is held right up to it;
		// a whole board left out, the plaster beside fell off ragged)
		float edges[128 + 2 * 8];
		int edge_count = 0;

		for (int column = 0; column <= columns && edge_count < 128; column++)
		{
			edges[edge_count++] = clad_from + column * width;
		}
		for (int o = 0; o < opening_count && o < 8; o++)
		{
			edges[edge_count++] = SDL_clamp(openings[o].from, clad_from, clad_to);
			edges[edge_count++] = SDL_clamp(openings[o].to, clad_from, clad_to);
		}
		for (int i = 1; i < edge_count; i++)
		{
			for (int j = i; j > 0 && edges[j] < edges[j - 1]; j--)
			{
				float swap = edges[j];

				edges[j] = edges[j - 1];
				edges[j - 1] = swap;
			}
		}
		for (int column = 0; column + 1 < edge_count; column++)
		{
			float left = edges[column];
			float right = edges[column + 1];
			spans_t heights = { { clad_bottom }, { clad_top }, 1 };

			// (a sliver between a board's edge and an opening's side: none)
			if (right - left < 0.03f)
			{
				continue;
			}

			for (int o = 0; o < opening_count; o++)
			{
				if (openings[o].from < right - 0.005f && openings[o].to > left + 0.005f)
				{
					take_out(&heights, openings[o].bottom, openings[o].top);
				}
			}
			for (int i = 0; i < heights.count; i++)
			{
				if (heights.to[i] - heights.from[i] > 0.08f)
				{
					add_wall_box(making, WRECK_MATERIAL_WOOD, outside, left, right, heights.from[i], heights.to[i] - heights.from[i], CLAD_THICKNESS);
				}
			}
		}
	}
}

// Sills on the plinth and plates on the posts' tops round a frame (the
// front's and back's to the corners, the sides' between them)
static void frame_rings(making_t *making, float line_x, float line_z, float sill_bottom, float plate_bottom)
{
	for (int level = 0; level < 2; level++)
	{
		float bottom = level == 0 ? sill_bottom : plate_bottom;

		for (int side = -1; side <= 1; side += 2)
		{
			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side * line_z), -line_x - 0.5f * FRAME_TIMBER, line_x + 0.5f * FRAME_TIMBER,
				bottom, FRAME_TIMBER, FRAME_TIMBER);
			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * line_x), -line_z + 0.5f * FRAME_TIMBER, line_z - 0.5f * FRAME_TIMBER,
				bottom, FRAME_TIMBER, FRAME_TIMBER);
		}
	}
}

// A board door's leaf in a frame wall: upright boards side by side, two
// battens across inside
static void board_leaf(making_t *making, wall_line_t line, float inward_x, float inward_z, float from, float to, float bottom, float top)
{
	const int boards = 6;
	float width = (to - from) / boards;
	wall_line_t inside = moved_out(line, inward_x, inward_z, 0.02f + 0.03f);

	for (int board = 0; board < boards; board++)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, from + board * width, from + (board + 1) * width, bottom, top - bottom, 0.04f);
	}
	for (int batten = 0; batten < 2; batten++)
	{
		float height = batten == 0 ? bottom + 0.4f : top - 0.6f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, inside, from + 0.05f, to - 0.05f, height, 0.15f, 0.06f);
	}
}

// ---------------------------------------------------------------------------
// The barn, as the casator's (tools/house_grow.c, its preset "barn"): 10
// by 15 m, a frame of posts 2.5 m apart on a stone plinth, upright boards
// over it, no windows (slits a board wide high in the long walls), a big
// doorway in the front gable to one side (open: no leaves), a hatch into
// the loft over it with a hoist beam; a steep roof of wooden shingles (50
// degrees), its ridge front to back, its two sides meeting at the top, no
// cap (an A); a loft over the back half. Its boards all one width, its
// openings on their edges (each width and length one more model)

static void make_barn(making_t *making)
{
	// (its walls' boards hewn dark wood, the atlas' column 1; inside, the
	// loft's floor, the roof's boards, the hay, plain oak: column 0, look 1)
	SDL_strlcpy(making->draft->looks, "wood_columns = 1 0\n", sizeof(making->draft->looks));

	// (the walls' boards all CLAD_WIDTH wide: the front's and back's 41,
	// the sides' 61, their posts' halves and corners in)
	const float line_x = 5.0f;
	const float line_z = 7.525f;
	const float plinth = 0.3f;
	float sill_top = plinth + FRAME_TIMBER;
	float plate_bottom = 4.2f - FRAME_TIMBER;
	float walls_top = 4.2f;
	float clad_top = walls_top - 0.03f;
	// (openings on the boards' edges: no board cut to a sliver; the door
	// twelve boards wide)
	const float front_from = -line_x - 0.5f * FRAME_TIMBER - CLAD_THICKNESS;
	const opening_t front[1] = { { front_from + 7.0f * CLAD_WIDTH, front_from + 19.0f * CLAD_WIDTH, sill_top, sill_top + 3.0f } };
	const float side_from = -line_z - 0.5f * FRAME_TIMBER;
	opening_t long_wall[4];
	float ledger_x = line_x - 0.5f * FRAME_TIMBER - 0.075f;
	const float loft = 3.1f;
	gable_roof_t roof = { 0 };
	int loft_first;

	// (the slits: a board wide, 90 cm high, in the middle of the four
	// middle bays, on the girt (board_clad_wall's: halfway up); a rail
	// over each between its bay's posts, the boards over it on that)
	float girt_top = sill_top + 0.5f * (plate_bottom - sill_top) + 0.075f;

	for (int slit = 0; slit < 4; slit++)
	{
		float at = -line_z + 2.0f * line_z * ((float)slit + 1.5f) / 6.0f;
		float column = SDL_floorf((at - side_from) / CLAD_WIDTH);

		long_wall[slit] = (opening_t){ side_from + column * CLAD_WIDTH, side_from + (column + 1.0f) * CLAD_WIDTH, girt_top, girt_top + 0.9f };
	}
	// (its floor: one stone slab, the plinth and the floor in one, under
	// the walls and all within)
	add_floor(making, line_x + 0.15f, plinth, line_z + 0.15f, 0.0f, 0.0f);
	frame_rings(making, line_x, line_z, plinth, plate_bottom);
	board_clad_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, clad_top, 4, true, front, 1);
	board_clad_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, clad_top, 4, true, NULL, 0);
	board_clad_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, clad_top, 6, false, long_wall, 4);
	board_clad_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, clad_top, 6, false, long_wall, 4);
	// (a header over the doorway, in the frame, a board past it each side:
	// what the boards over it are nailed to at their feet)
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, line_z), front[0].from - CLAD_WIDTH, front[0].to + CLAD_WIDTH, front[0].top, 0.15f, 0.15f);
	for (int side = -1; side <= 1; side += 2)
	{
		for (int slit = 0; slit < 4; slit++)
		{
			float bay_from = -line_z + 2.0f * line_z * (float)(slit + 1) / 6.0f;
			float bay_to = -line_z + 2.0f * line_z * (float)(slit + 2) / 6.0f;

			add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * line_x), bay_from + 0.5f * FRAME_TIMBER, bay_to - 0.5f * FRAME_TIMBER,
				long_wall[slit].top, 0.15f, 0.15f);
		}
	}
	// Braces inside each corner, from the sill near the corner up to the
	// post a bay in (each wall's end bays)
	for (int corner = 0; corner < 4; corner++)
	{
		float sx = (corner & 1) != 0 ? 1.0f : -1.0f;
		float sz = (corner & 2) != 0 ? 1.0f : -1.0f;
		float inside = 0.5f * FRAME_TIMBER + 0.03f;

		// (along the long wall: from the corner's foot up to a bay in)
		{
			const float side[3] = { -sx, 0.0f, 0.0f };
			const float from[3] = { sx * (line_x - inside), sill_top, sz * (line_z - 0.2f) };
			const float to[3] = { sx * (line_x - inside), plate_bottom, sz * (line_z - 2.3f) };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.14f, 0.06f, side);
		}
		// (the back's: along the gable wall; the front's left out: the door)
		if (sz < 0.0f)
		{
			const float side[3] = { 0.0f, 0.0f, -sz };
			const float from[3] = { sx * (line_x - 0.2f), sill_top, sz * (line_z - inside) };
			const float to[3] = { sx * (line_x - 2.3f), plate_bottom, sz * (line_z - inside) };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.14f, 0.06f, side);
		}
	}
	// (the door's way open: no leaves)
	// Tie beams across on the plates, out to their outsides, beside each
	// rafter but the gables' (nailed to its foot: the two rafters' feet
	// held together, the roof's push not on the walls), the loft's joists
	// over the back half on ledgers, boards along them; hay up there and on
	// the floor
	for (int tie = 1; tie < 8; tie++)
	{
		float z = -line_z + tie * (2.0f * line_z) / 8.0f + 0.5f * 0.08f + 0.5f * 0.18f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, z), -line_x - 0.5f * FRAME_TIMBER, line_x + 0.5f * FRAME_TIMBER, walls_top, 0.2f,
			0.18f);
	}
	for (int side = -1; side <= 1; side += 2)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * ledger_x), -line_z + 0.1f, -0.1f, loft - 0.15f, 0.15f, 0.15f);
	}
	loft_first = making->draft->count;
	for (int joist = 0; joist < 11; joist++)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -line_z + 0.4f + joist * 0.7f), -ledger_x - 0.075f, ledger_x + 0.075f, loft, 0.2f, 0.12f);
	}
	// (the loft held up inside too: two girders along under the joists, a
	// third of the way in from each wall, each on three posts standing on
	// the floor, the last at the loft's open edge)
	for (int side = -1; side <= 1; side += 2)
	{
		float x = side * line_x / 3.0f;
		const float post_z[3] = { -line_z + 1.6f, -0.5f * line_z, -0.3f };

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, x), -line_z + 0.1f, -0.1f, loft - 0.2f, 0.2f, 0.2f);
		for (int post = 0; post < 3; post++)
		{
			add_box(making, WRECK_MATERIAL_WOOD, 0.2f, loft - 0.2f - plinth, 0.2f, x, plinth + 0.5f * (loft - 0.2f - plinth), post_z[post]);
		}
	}
	for (int board = 0; board < 36; board++)
	{
		float width = 2.0f * (ledger_x + 0.075f) / 36.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -ledger_x - 0.075f + (board + 0.5f) * width), -line_z + 0.2f, -0.2f, loft + 0.2f,
			0.03f, width);
	}
	for (int bale = 0; bale < 12; bale++)
	{
		bool up = bale < 6;
		float x = up ? -3.0f + (bale % 3) * 1.1f : 2.0f + ((bale - 6) % 2) * 1.0f;
		float y = up ? loft + 0.23f + 0.2f + (bale / 3) * 0.4f : plinth + 0.2f + ((bale - 6) / 2) * 0.4f;
		float z = up ? -5.0f : 4.0f;

		add_box(making, WRECK_MATERIAL_WOOD, 0.9f, 0.4f, 0.5f, x, y, z);
	}
	set_look_since(making, loft_first, 1);
	// The roof: rafters, boards, the shingles over them; the gables' boards
	// up under the end rafters, a hatch in the front one
	roof.ridge_axis = 2;
	roof.edge = line_x + 0.5f * FRAME_TIMBER;
	roof.walls_top = walls_top;
	roof.from = -line_z - 0.5f;
	roof.to = line_z + 0.5f;
	roof.rafter_count = 9;
	roof.rafter_from = -line_z;
	roof.rafter_to = line_z;
	roof.gable_at = line_z;
	roof.board_rows = 16;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 4;
	roof.overhang = 0.5f;
	roof.pitch_degrees = 50.0f;
	roof.shingle_slopes = true;
	roof.collar_share = 0.5f;
	roof.board_look = 1;
	roof.meet_at_ridge = true;
	roof.hatch_width = 0.9f;
	roof.hatch_bottom = 0.25f;
	roof.hatch_top = 1.35f;
	gable_roof(making, &roof);
	// The hatch's frame: a header over it and a sill under it, behind the
	// gable's boards, a board past it each side and 3 cm into it (what the
	// boards round it and its door are nailed to: boards are not nailed to
	// one another); its door shut in it, in the gable's boards' plane, and
	// the hoist beam over it, out from under the ridge
	{
		const float board_y = walls_top + roof.hatch_bottom;
		const float frame_z = line_z - 0.015f - 0.04f;
		const float frame_length = roof.hatch_width + 2.0f * 0.25f;

		add_box(making, WRECK_MATERIAL_WOOD, frame_length, 0.15f, 0.08f, 0.0f, walls_top + roof.hatch_top - 0.03f + 0.075f, frame_z);
		add_box(making, WRECK_MATERIAL_WOOD, frame_length, 0.15f, 0.08f, 0.0f, walls_top + roof.hatch_bottom + 0.03f - 0.075f, frame_z);
		for (int board = 0; board < 4; board++)
		{
			float width = roof.hatch_width / 4.0f;

			add_box(making, WRECK_MATERIAL_WOOD, width - 0.005f, roof.hatch_top - roof.hatch_bottom - 0.01f, 0.03f, -0.5f * roof.hatch_width + (board + 0.5f) * width,
				board_y + 0.5f * (roof.hatch_top - roof.hatch_bottom), line_z);
		}
		add_box(making, WRECK_MATERIAL_WOOD, 0.16f, 0.16f, 1.1f, 0.0f, walls_top + roof.hatch_top + 0.9f, line_z + 0.015f + 0.55f);
	}
}

// ---------------------------------------------------------------------------
// The barn (the old one: a board roof, a cart in front)

static void make_barn_old(making_t *making)
{
	const float line_x = 3.0f;
	const float line_z = 4.5f;
	const float plinth = 0.3f;
	float sill_top = plinth + FRAME_TIMBER;
	float plate_bottom = sill_top + 3.2f;
	float walls_top = plate_bottom + FRAME_TIMBER;
	float clad_top = walls_top - 0.03f;
	const opening_t front[1] = { { -1.5f, 1.5f, sill_top, 3.0f } };
	const opening_t back[1] = { { 0.3f, 1.2f, 2.4f, 3.3f } };
	const opening_t side[2] = { { -2.7f, -1.8f, 2.3f, 2.9f }, { 1.8f, 2.7f, 2.3f, 2.9f } };
	float ledger_x = line_x - 0.5f * FRAME_TIMBER - 0.075f;
	const float loft = 2.4f;
	gable_roof_t roof = { 0 };

	stone_plinth(making, line_x, line_z, 0.3f, plinth, 1);
	frame_rings(making, line_x, line_z, plinth, plate_bottom);
	board_clad_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, clad_top, 4, true, front, 1);
	board_clad_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, clad_top, 4, true, back, 1);
	board_clad_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, clad_top, 6, false, side, 2);
	board_clad_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, clad_top, 6, false, side, 2);
	// The big doors, two leaves on the sill
	board_leaf(making, straight_wall(0, line_z), 0.0f, -1.0f, front[0].from + 0.1f, 0.0f, sill_top, front[0].top - 0.02f);
	board_leaf(making, straight_wall(0, line_z), 0.0f, -1.0f, 0.0f, front[0].to - 0.1f, sill_top, front[0].top - 0.02f);
	// The loft over the back half: ledgers on the side posts, joists
	// across, boards along; hay on it and below
	for (int side = -1; side <= 1; side += 2)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * ledger_x), -line_z + 0.1f, line_z - 0.1f, loft - 0.15f, 0.15f, 0.15f);
	}
	for (int joist = 0; joist < 7; joist++)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -4.2f + joist * 0.65f), -ledger_x - 0.075f, ledger_x + 0.075f, loft, 0.2f, 0.12f);
	}
	for (int board = 0; board < 22; board++)
	{
		float width = 2.0f * (ledger_x + 0.075f) / 22.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -ledger_x - 0.075f + (board + 0.5f) * width), -line_z + 0.1f, -0.2f, loft + 0.2f,
			0.03f, width);
	}
	for (int bale = 0; bale < 10; bale++)
	{
		bool up = bale < 4;
		float x = up ? -1.5f + bale * 1.0f : -2.2f + ((bale - 4) % 3) * 1.0f;
		float y = up ? loft + 0.23f + 0.2f : 0.2f + ((bale - 4) / 3) * 0.4f;
		float z = up ? -3.0f : 2.5f;

		add_box(making, WRECK_MATERIAL_WOOD, 0.9f, 0.4f, 0.5f, x, y, z);
	}
	// The roof: of boards, steep, its ridge front to back
	roof.ridge_axis = 2;
	roof.edge = line_x + 0.5f * FRAME_TIMBER;
	roof.walls_top = walls_top;
	roof.from = -line_z - 0.4f;
	roof.to = line_z + 0.4f;
	roof.rafter_count = 7;
	roof.rafter_from = -line_z;
	roof.rafter_to = line_z;
	roof.gable_at = line_z;
	roof.board_rows = 12;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.4f;
	roof.pitch_degrees = 45.0f;
	gable_roof(making, &roof);
	// A cart in front: four wheels, a bed on them, sides, a shaft
	{
		const float cart_x = 3.2f;
		const float cart_z = line_z + 2.5f;
		const float wheel_radius = 0.4f;
		float bed_bottom = 2.0f * wheel_radius;

		for (int wheel = 0; wheel < 4; wheel++)
		{
			float x = cart_x + ((wheel % 2) != 0 ? 0.7f : -0.7f);
			float z = cart_z + (wheel >= 2 ? 0.6f : -0.6f);

			add_log(making, 0, x - 0.05f, x + 0.05f, wheel_radius, z, wheel_radius);
		}
		add_box(making, WRECK_MATERIAL_WOOD, 1.25f, 0.08f, 2.0f, cart_x, bed_bottom + 0.04f, cart_z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.05f, 0.3f, 2.0f, cart_x - 0.6f, bed_bottom + 0.08f + 0.15f, cart_z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.05f, 0.3f, 2.0f, cart_x + 0.6f, bed_bottom + 0.08f + 0.15f, cart_z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.08f, 1.5f, cart_x, bed_bottom + 0.04f, cart_z + 1.0f + 0.75f);
	}
}

// ---------------------------------------------------------------------------
// The log cabin

// A chopping block, an axe lying on it
static void add_chopping_block(making_t *making, float x, float z)
{
	add_upright_log(making, x, z, 0.0f, 0.5f, 0.25f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.7f, 0.04f, 0.04f, x + 0.15f, 0.52f, z);
	add_box(making, WRECK_MATERIAL_WOOD, 0.04f, 0.04f, 0.16f, x - 0.18f, 0.56f, z);
}

// A small log cabin: a door and little windows, a board roof running out
// far front and back (posts under its front eave: a porch; the woodpile
// under its back one), a stone chimney up its side, a chopping block with
// an axe on it
static void make_log_cabin(making_t *making)
{
	const float radius = 0.15f;
	const float step = 0.29f;
	const int layers = 9;
	const float half_x = 2.0f;
	const float half_z = 1.75f;
	const float plinth = 0.25f;
	const log_opening_t front[2] = { { -0.45f, 0.45f, 0, 6, false, 0 }, { 1.0f, 1.5f, 3, 5, false, 0 } };
	const log_opening_t back[1] = { { -0.3f, 0.3f, 3, 5, false, 0 } };
	const log_opening_t left[1] = { { -0.3f, 0.3f, 3, 5, false, 0 } };
	const log_opening_t *const openings[4] = { front, back, left, NULL };
	const int opening_counts[4] = { 2, 1, 1, 0 };
	const float overhang = 1.2f;
	const float pitch_degrees = 40.0f;
	float tangent = SDL_tanf(pitch_degrees * SDL_PI_F / 180.0f);
	float edge = half_z + radius;
	float walls_top;
	float ridge;
	gable_roof_t roof = { 0 };

	stone_plinth(making, half_x, half_z, 0.3f, plinth, 1);
	walls_top = log_box(making, -half_x, half_x, -half_z, half_z, plinth, layers, radius, step, openings, opening_counts);
	roof.ridge_axis = 0;
	roof.edge = edge;
	roof.walls_top = walls_top;
	roof.from = -half_x - 0.4f;
	roof.to = half_x + 0.12f;          // short of the chimney
	roof.rafter_count = 5;
	roof.rafter_from = -half_x;
	roof.rafter_to = half_x;
	roof.gable_at = half_x;
	roof.board_rows = 10;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = overhang;
	roof.pitch_degrees = pitch_degrees;
	ridge = gable_roof(making, &roof);
	// The porch's posts under the end rafters, up to under them
	{
		const float post_size = 0.14f;
		float post_z = edge + overhang - 0.25f;
		float top = walls_top - (post_z + 0.5f * post_size - edge) * tangent;

		add_box(making, WRECK_MATERIAL_WOOD, post_size, top, post_size, -half_x, 0.5f * top, post_z);
		add_box(making, WRECK_MATERIAL_WOOD, post_size, top, post_size, half_x, 0.5f * top, post_z);
		// (a bench on the porch)
		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.42f, 0.3f, -1.5f, 0.21f, half_z + 0.55f);
		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.42f, 0.3f, -0.8f, 0.21f, half_z + 0.55f);
		add_box(making, WRECK_MATERIAL_WOOD, 1.0f, 0.05f, 0.35f, -1.15f, 0.445f, half_z + 0.55f);
	}
	// The chimney up the right side, on its own
	{
		const float course_height = 0.3f;
		float inner_x = half_x + radius + 0.02f;
		int courses = (int)SDL_ceilf((ridge + 0.6f) / course_height);

		for (int course = 0; course < courses; course++)
		{
			float y = (course + 0.5f) * course_height;

			if ((course % 2) == 0)
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.6f, course_height, 0.35f, inner_x + 0.3f, y, -0.175f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.6f, course_height, 0.35f, inner_x + 0.3f, y, 0.175f);
			}
			else
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.3f, course_height, 0.7f, inner_x + 0.15f, y, 0.0f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.3f, course_height, 0.7f, inner_x + 0.45f, y, 0.0f);
			}
		}
	}
	// The woodpile under the back eave: logs along the wall, each layer in
	// the grooves of the one under it
	for (int layer = 0; layer < 3; layer++)
	{
		for (int log = 0; log < 5 - layer; log++)
		{
			const float log_radius = 0.1f;
			float z = -half_z - radius - 0.15f - log_radius - (log + 0.5f * layer) * 2.0f * log_radius;
			float y = log_radius + layer * log_radius * SDL_sqrtf(3.0f);

			add_log(making, 0, -1.6f, -0.4f, log_radius, z, y);
		}
	}
	add_chopping_block(making, -2.9f, 2.4f);
}

// ---------------------------------------------------------------------------
// The long log cabin (as the house generator's log_cabin_long, but one
// room within): a main block of notched log walls with its ridge along x,
// log gables, and a lower wing in front with the door, its roof running
// into the main's front wall under its eave; the main's front wall open
// between the wing's walls up to a door's height (the logs over the way
// through whole, beams of themselves). A stone floor under all, a chimney
// up the west gable, a table, benches, a bed, lamps.

#define CABIN2_RADIUS 0.15f            // the logs'
#define CABIN2_STEP 0.26f              // a layer over the one under it (a little less than a log's thickness)
#define CABIN2_PLINTH 0.4f             // the stone floor's top
#define CABIN2_HALF_X 5.0f             // the main's walls' logs' middles
#define CABIN2_HALF_Z 3.0f
#define CABIN2_LAYERS 14               // the main's walls' (its eave high enough for the wing's roof under it)
#define CABIN2_PITCH 38.0f
#define CABIN2_WING_HALF_X 2.4f        // the wing's side walls' logs' middles
#define CABIN2_WING_FRONT 8.0f         // its front (gable) wall's
#define CABIN2_WING_LAYERS 6
#define CABIN2_WING_PITCH 27.0f        // its ridge under the main's eave's edge, its slates too

// A log gable over a wall (axis, across) whose walls' top is walls_top:
// layer on layer from first_layer, each as long as fits under the roof
// (edge out from the ridge's line, pitch), the openings left
static void cabin2_gable(making_t *making, int axis, float across, float middle, float edge, float walls_top, float pitch_degrees, int first_layer,
	const log_opening_t *openings, int opening_count)
{
	float tangent = SDL_tanf(pitch_degrees * SDL_PI_F / 180.0f);

	for (int layer = first_layer;; layer++)
	{
		float top = CABIN2_PLINTH + 2.0f * CABIN2_RADIUS + layer * CABIN2_STEP;
		float half = edge - (top - walls_top) / tangent - 0.02f;

		if (half < 0.35f)
		{
			break;
		}
		log_wall(making, axis, across, middle - half, middle + half, CABIN2_PLINTH, layer, CABIN2_RADIUS, CABIN2_STEP, openings, opening_count);
	}
}

static void make_long_cabin(making_t *making)
{
	const float r = CABIN2_RADIUS;
	const float mx = CABIN2_HALF_X;
	const float mz = CABIN2_HALF_Z;
	const float wx = CABIN2_WING_HALF_X;
	const float wz = CABIN2_WING_FRONT;
	const float long_reach = 0.4f;     // past a corner
	const float short_gap = 0.005f;    // short of the crossing log
	const float floor_y = CABIN2_PLINTH;
	// (windows four layers high from the fourth, under a whole log, the
	// wing's three from the third; the way into the wing and the door eight
	// from the floor)
	const log_opening_t front[3] = { { -(mx + wx) * 0.5f - 0.25f, -(mx + wx) * 0.5f + 0.25f, 3, 6, false, 0 },
		{ (mx + wx) * 0.5f - 0.25f, (mx + wx) * 0.5f + 0.25f, 3, 6, false, 0 }, { -wx + r + short_gap, wx - r - short_gap, 0, 7, true, 0 } };
	const log_opening_t back[3] = { { -mx * 0.64f - 0.25f, -mx * 0.64f + 0.25f, 3, 6, false, 0 }, { -0.25f, 0.25f, 3, 6, false, 0 },
		{ mx * 0.64f - 0.25f, mx * 0.64f + 0.25f, 3, 6, false, 0 } };
	const log_opening_t east[1] = { { -0.25f, 0.25f, 3, 6, false, 0 } };
	const log_opening_t wing_side[1] = { { (mz + wz) * 0.5f - 0.2f, (mz + wz) * 0.5f + 0.2f, 2, 4, false, 0 } };
	const log_opening_t door[1] = { { -0.5f, 0.5f, 0, 7, false, -1 } };
	const log_opening_t *const openings[4] = { front, back, NULL, east };
	const int opening_counts[4] = { 3, 3, 0, 1 };
	float walls_top;
	float wing_top = floor_y + 2.0f * r + (CABIN2_WING_LAYERS - 1) * CABIN2_STEP;
	float ridge;
	gable_roof_t roof = { 0 };
	gable_roof_t wing_roof = { 0 };

	// (its windows the atlas' four-pane ones, as tall again as wide: 0.5 m
	// by four layers, the wing's 0.4 by three; bigger, the logs left beside
	// them were too short to hold)
	making->atlas_log_windows = true;
	// The stone floor: under the main's walls and all within, and the wing's
	add_floor(making, mx + r + 0.15f, floor_y, mz + r + 0.15f, 0.0f, 0.0f);
	add_floor(making, wx + r + 0.15f, floor_y, 0.5f * (wz - mz) + 0.15f, 0.0f, 0.5f * (mz + wz) + r);
	// The main's walls and gables
	walls_top = log_box(making, -mx, mx, -mz, mz, floor_y, CABIN2_LAYERS, r, CABIN2_STEP, openings, opening_counts);
	cabin2_gable(making, 2, -mx, 0.0f, mz + r, walls_top, CABIN2_PITCH, CABIN2_LAYERS, NULL, 0);
	cabin2_gable(making, 2, mx, 0.0f, mz + r, walls_top, CABIN2_PITCH, CABIN2_LAYERS, NULL, 0);
	// The wing's: its sides from short of the main's front wall (against
	// it) to its front's corners, notched there as a box's; its front's
	// gable on
	for (int layer = 0; layer < CABIN2_WING_LAYERS; layer++)
	{
		bool even = (layer % 2) == 0;
		float x_from = even ? -wx - long_reach : -wx + r + short_gap;
		float x_to = even ? wx + long_reach : wx - r - short_gap;
		float z_to = even ? wz - r - short_gap : wz + long_reach;

		log_wall(making, 0, wz, x_from, x_to, floor_y, layer, r, CABIN2_STEP, door, 1);
		log_wall(making, 2, -wx, mz + r + short_gap, z_to, floor_y, layer, r, CABIN2_STEP, wing_side, 1);
		log_wall(making, 2, wx, mz + r + short_gap, z_to, floor_y, layer, r, CABIN2_STEP, wing_side, 1);
	}
	cabin2_gable(making, 0, wz, 0.0f, wx + r, wing_top, CABIN2_WING_PITCH, CABIN2_WING_LAYERS, door, 1);
	// The main's roof: rafters on the walls' top logs, collar ties, boards,
	// slates; short of the chimney at the west
	roof.ridge_axis = 0;
	roof.edge = mz + r;
	roof.walls_top = walls_top;
	roof.from = -mx - r + 0.03f;
	roof.to = mx + 0.45f;
	roof.rafter_count = 11;
	roof.rafter_from = -mx;
	roof.rafter_to = mx;
	roof.board_rows = 14;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 3;
	roof.overhang = 0.55f;
	roof.pitch_degrees = CABIN2_PITCH;
	roof.slate_slopes = true;
	roof.collar_share = 0.45f;
	ridge = gable_roof(making, &roof);
	// Tie beams across on the walls' top logs, beside the rafters but the
	// end ones: the two long walls held together under the roof's thrust
	for (int tie = 1; tie < roof.rafter_count - 1; tie++)
	{
		float x = -mx + tie * (2.0f * mx) / (roof.rafter_count - 1) + 0.5f * 0.08f + 0.5f * 0.18f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, x), -mz - r, mz + r, walls_top, 0.2f, 0.18f);
	}
	// The wing's: along z, from against the main's front wall out past its
	// front gable
	wing_roof.ridge_axis = 2;
	wing_roof.edge = wx + r;
	wing_roof.walls_top = wing_top;
	wing_roof.from = mz + r + 0.02f;   // (clear of the main's wall: borne by its own rafters)
	wing_roof.to = wz + r + 0.45f;
	wing_roof.rafter_count = 6;
	wing_roof.rafter_from = mz + r + 0.1f;
	wing_roof.rafter_to = wz;
	wing_roof.board_rows = 9;
	wing_roof.board_material = WRECK_MATERIAL_WOOD;
	wing_roof.board_thickness = 0.025f;
	wing_roof.board_pieces = 2;
	wing_roof.overhang = 0.45f;
	wing_roof.pitch_degrees = CABIN2_WING_PITCH;
	wing_roof.slate_slopes = true;
	wing_roof.collar_share = 0.5f;
	gable_roof(making, &wing_roof);
	// A ridge beam under the wing's rafters' tops, from the main's front
	// wall to its front gable's top log (a hair into it): the rafters borne
	// there, not spreading its low walls (no room for tie beams over heads)
	{
		const float beam_width = 0.12f;
		const float beam_height = 0.25f;
		float tangent = SDL_tanf(CABIN2_WING_PITCH * SDL_PI_F / 180.0f);
		float beam_top = wing_top + (wing_roof.edge - 0.5f * beam_width) * tangent;

		add_box(making, WRECK_MATERIAL_WOOD, beam_width, beam_height, wz + r - (mz + r), 0.0f, beam_top - 0.5f * beam_height, 0.5f * (mz + wz) + r);
	}
	// The chimney up the west gable, on its own, out past the ridge
	{
		const float course_height = 0.3f;
		float inner_x = -mx - r - 0.02f;
		int courses = (int)SDL_ceilf((ridge + 0.6f) / course_height);

		for (int course = 0; course < courses; course++)
		{
			float y = (course + 0.5f) * course_height;

			if ((course % 2) == 0)
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.6f, course_height, 0.35f, inner_x - 0.3f, y, -0.175f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.6f, course_height, 0.35f, inner_x - 0.3f, y, 0.175f);
			}
			else
			{
				add_box(making, WRECK_MATERIAL_BRICK, 0.3f, course_height, 0.7f, inner_x - 0.15f, y, 0.0f);
				add_box(making, WRECK_MATERIAL_BRICK, 0.3f, course_height, 0.7f, inner_x - 0.45f, y, 0.0f);
			}
		}
	}
	// Within: a table with two benches, a lamp on it; a bed in the east
	// corner at the back, a chest at its foot with a lamp on it
	{
		const float table_x = -2.0f;
		const float table_z = -0.6f;
		const float lamp = 0.18f;

		add_box(making, WRECK_MATERIAL_WOOD, 0.1f, 0.72f, 0.7f, table_x - 0.8f, floor_y + 0.36f, table_z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.1f, 0.72f, 0.7f, table_x + 0.8f, floor_y + 0.36f, table_z);
		add_box(making, WRECK_MATERIAL_WOOD, 2.0f, 0.06f, 0.9f, table_x, floor_y + 0.75f, table_z);
		add_box(making, WRECK_MATERIAL_WOOD, 1.8f, 0.45f, 0.3f, table_x, floor_y + 0.225f, table_z - 0.8f);
		add_box(making, WRECK_MATERIAL_WOOD, 1.8f, 0.45f, 0.3f, table_x, floor_y + 0.225f, table_z + 0.8f);
		add_box(making, WRECK_MATERIAL_GLASS, lamp, lamp, lamp, table_x + 0.4f, floor_y + 0.78f + 0.5f * lamp - 0.005f, table_z);
		set_lamp(making);
		add_box(making, WRECK_MATERIAL_WOOD, 2.0f, 0.45f, 0.95f, mx - r - 0.05f - 1.0f, floor_y + 0.225f, -mz + r + 0.05f + 0.475f);
		add_box(making, WRECK_MATERIAL_WOOD, 0.8f, 0.5f, 0.5f, mx - r - 0.05f - 2.5f, floor_y + 0.25f, -mz + r + 0.05f + 0.3f);
		add_box(making, WRECK_MATERIAL_GLASS, lamp, lamp, lamp, mx - r - 0.05f - 2.5f, floor_y + 0.5f + 0.5f * lamp - 0.005f, -mz + r + 0.05f + 0.3f);
		set_lamp(making);
	}
}

// ---------------------------------------------------------------------------
// The stilt house

// A ladder leaning from the ground up to a height, its foot out along z
static void add_ladder(making_t *making, float x, float foot_z, float top_z, float top_y)
{
	const float side_way[3] = { 1.0f, 0.0f, 0.0f };
	int rungs = (int)SDL_ceilf(top_y / 0.3f);

	for (int stringer = -1; stringer <= 1; stringer += 2)
	{
		const float from[3] = { x + stringer * 0.3f, 0.0f, foot_z };
		const float to[3] = { x + stringer * 0.3f, top_y, top_z };

		add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.08f, 0.05f, side_way);
	}
	for (int rung = 1; rung < rungs; rung++)
	{
		float share = (float)rung / rungs;

		add_box(making, WRECK_MATERIAL_WOOD, 0.55f, 0.04f, 0.04f, x, share * top_y + 0.06f, foot_z + share * (top_z - foot_z) + (foot_z > top_z ? -0.065f : 0.065f));
	}
}

// ---------------------------------------------------------------------------
// The lookout (as the house generator's watchtower, roofed in two slopes):
// four great posts leaning in a little on stone footings, an X of braces
// on each face in two tiers (the two of an X one outside the other), a girt
// between the tiers, a ring of beams under the platform, its boards with a
// hatch, a ladder up inside through it, a parapet of standing boards on
// two rails round it, plates on the posts' tops and a shingled roof

#define LOOKOUT_FOOT_HALF 1.42f        // the posts' middles at their feet
#define LOOKOUT_TOP_HALF 1.24f         // ...and at their tops
#define LOOKOUT_POST_RADIUS 0.17f
#define LOOKOUT_FOOTING 0.3f           // the stone footings' height (the posts on them)
#define LOOKOUT_TIER 2.9f              // the braces' tiers meet here
#define LOOKOUT_PLATFORM 5.5f          // the platform's boards' top
#define LOOKOUT_POSTS_TOP 7.9f
#define LOOKOUT_HATCH_FROM 0.1f       // the hatch's rows: their middles between these (the ladder at its far edge)
#define LOOKOUT_HATCH_TO 0.9f

// The posts' middles' half way across at a height (they lean in)
static float lookout_half(float y)
{
	float share = (y - LOOKOUT_FOOTING) / (LOOKOUT_POSTS_TOP - LOOKOUT_FOOTING);

	return LOOKOUT_FOOT_HALF + share * (LOOKOUT_TOP_HALF - LOOKOUT_FOOT_HALF);
}

static void make_lookout(making_t *making)
{
	const float r = LOOKOUT_POST_RADIUS;
	const float board = 0.03f;
	const float beam_height = 0.2f;
	const float beam_depth = 0.15f;
	float beams_top = LOOKOUT_PLATFORM - board;
	float platform_half = lookout_half(beams_top - 0.5f * beam_height);
	float plates_top = LOOKOUT_POSTS_TOP + 0.2f;
	float top_half = LOOKOUT_TOP_HALF;
	gable_roof_t roof = { 0 };

	// Stone footings and the posts on them
	for (int corner = 0; corner < 4; corner++)
	{
		float sign_x = (corner % 2) != 0 ? 1.0f : -1.0f;
		float sign_z = corner >= 2 ? 1.0f : -1.0f;
		const float foot[3] = { sign_x * LOOKOUT_FOOT_HALF, LOOKOUT_FOOTING, sign_z * LOOKOUT_FOOT_HALF };
		const float head[3] = { sign_x * LOOKOUT_TOP_HALF, LOOKOUT_POSTS_TOP, sign_z * LOOKOUT_TOP_HALF };

		add_box(making, WRECK_MATERIAL_BRICK, 0.6f, LOOKOUT_FOOTING, 0.6f, foot[0], 0.5f * LOOKOUT_FOOTING, foot[2]);
		add_log_between(making, foot, head, r);
	}
	// Each face's two tiers of braces, from a post's middle to the next's
	// (the second of an X just outside the first), the girt between them
	for (int face = 0; face < 4; face++)
	{
		float along_x = (face % 2) == 0 ? 1.0f : 0.0f;
		float along_z = (face % 2) == 0 ? 0.0f : 1.0f;
		float out_sign = face < 2 ? 1.0f : -1.0f;
		const float out[3] = { along_z * out_sign, 0.0f, along_x * out_sign };
		const float tiers[3] = { LOOKOUT_FOOTING + 0.25f, LOOKOUT_TIER, beams_top - beam_height - 0.1f };

		for (int tier = 0; tier < 2; tier++)
		{
			for (int brace = 0; brace < 2; brace++)
			{
				float low_y = tiers[tier];
				float high_y = tiers[tier + 1];
				float low_half = lookout_half(low_y);
				float high_half = lookout_half(high_y);
				float low_out = low_half + r + 0.03f + brace * 0.06f;
				float high_out = high_half + r + 0.03f + brace * 0.06f;
				float sign = brace == 0 ? -1.0f : 1.0f;
				const float from[3] = { along_x * sign * low_half + out[0] * low_out, low_y, along_z * sign * low_half + out[2] * low_out };
				const float to[3] = { -along_x * sign * high_half + out[0] * high_out, high_y, -along_z * sign * high_half + out[2] * high_out };

				add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.12f, 0.06f, out);
			}
		}
		{
			float half = lookout_half(LOOKOUT_TIER);
			wall_line_t line = straight_wall((face % 2) == 0 ? 0 : 2, out_sign * half);

			add_wall_box(making, WRECK_MATERIAL_WOOD, line, -half + r, half - r, LOOKOUT_TIER - 0.075f, 0.15f, 0.12f);
		}
	}
	// The ring of beams under the platform between the posts, two joists
	// either side of the hatch from front to back between them
	for (int side = -1; side <= 1; side += 2)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side * platform_half), -platform_half + r, platform_half - r, beams_top - beam_height,
			beam_height, beam_depth);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * platform_half), -platform_half + r, platform_half - r, beams_top - beam_height,
			beam_height, beam_depth);
	}
	for (int joist = 0; joist < 4; joist++)
	{
		const float joists_x[4] = { -1.0f, -0.4f, 0.4f, 1.0f };
		float reach = platform_half - 0.5f * beam_depth;

		add_box(making, WRECK_MATERIAL_WOOD, 0.12f, beam_height, 2.0f * reach, joists_x[joist], beams_top - 0.5f * beam_height, 0.0f);
	}
	// The boards across the joists, between the posts, out over the ring
	// front and back; the hatch's rows broken over it (at the back's side)
	float hatch_edge = 0.0f;
	{
		const int rows = 14;
		float reach_z = platform_half + 0.15f;
		float row_width = 2.0f * reach_z / rows;
		float inside = platform_half - r - 0.005f;

		for (int row = 0; row < rows; row++)
		{
			float z = -reach_z + (row + 0.5f) * row_width;
			bool hatch = z > LOOKOUT_HATCH_FROM && z < LOOKOUT_HATCH_TO;

			if (hatch)
			{
				hatch_edge = z + 0.5f * row_width;
				add_box(making, WRECK_MATERIAL_WOOD, inside - 0.35f, board, row_width, -0.5f * (inside + 0.35f), beams_top + 0.5f * board, z);
				add_box(making, WRECK_MATERIAL_WOOD, inside - 0.35f, board, row_width, 0.5f * (inside + 0.35f), beams_top + 0.5f * board, z);
			}
			else
			{
				add_box(making, WRECK_MATERIAL_WOOD, 2.0f * inside, board, row_width, 0.0f, beams_top + 0.5f * board, z);
			}
		}
	}
	// The ladder up inside, from just off the ground to the platform's
	// boards' top, leaning on the hatch's far edge (a hair into it)
	{
		const float side_way[3] = { 1.0f, 0.0f, 0.0f };
		const float lean = 0.27f;
		const float foot_y = 0.06f;
		float head_y = LOOKOUT_PLATFORM - 0.01f;
		float head_z = hatch_edge - 0.04f + 0.003f;
		float foot_z = head_z - (head_y - foot_y) * lean;
		int rungs = (int)SDL_ceilf((head_y - foot_y) / 0.3f);

		for (int stringer = -1; stringer <= 1; stringer += 2)
		{
			const float from[3] = { stringer * 0.3f, foot_y, foot_z };
			const float to[3] = { stringer * 0.3f, head_y, head_z };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.08f, 0.05f, side_way);
		}
		for (int rung = 1; rung < rungs; rung++)
		{
			float share = (float)rung / rungs;

			// (through the stringers' middles, a hair into each)
			add_box(making, WRECK_MATERIAL_WOOD, 0.56f, 0.04f, 0.04f, 0.0f, foot_y + share * (head_y - foot_y), foot_z + share * (head_z - foot_z));
		}
	}
	// The parapet: two rails round outside the posts, standing boards
	// outside them, side by side
	{
		const float rail = 0.08f;          // (not a board: the boards nailed to it as to the posts)
		const float parapet_height = 1.0f;
		const float board_width = 0.2f;
		float rail_line = platform_half + r + 0.5f * rail;
		float board_line = rail_line + 0.5f * rail + 0.5f * 0.025f;
		float bottom = beams_top - beam_height;

		for (int side = -1; side <= 1; side += 2)
		{
			for (int axis = 0; axis <= 2; axis += 2)
			{
				wall_line_t rail_wall = straight_wall(axis, side * rail_line);
				wall_line_t board_wall = straight_wall(axis, side * board_line);
				float reach = rail_line + 0.5f * rail;
				int boards = (int)SDL_ceilf(2.0f * reach / board_width);
				float width = 2.0f * reach / boards;

				add_wall_box(making, WRECK_MATERIAL_WOOD, rail_wall, axis == 0 ? -reach : -reach + rail, axis == 0 ? reach : reach - rail,
					bottom + 0.05f, 0.08f, rail);
				add_wall_box(making, WRECK_MATERIAL_WOOD, rail_wall, axis == 0 ? -reach : -reach + rail, axis == 0 ? reach : reach - rail,
					LOOKOUT_PLATFORM + parapet_height - 0.12f, 0.08f, rail);
				for (int b = 0; b < boards; b++)
				{
					float from = -reach + b * width;

					add_wall_box(making, WRECK_MATERIAL_WOOD, board_wall, from + 0.004f, from + width - 0.004f, bottom, LOOKOUT_PLATFORM + parapet_height - bottom,
						0.025f);
				}
			}
		}
	}
	// Plates on the posts' tops, front and back, the sides' beams between
	// them; the roof on them, shingled, its gables boarded
	for (int side = -1; side <= 1; side += 2)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, side * top_half), -top_half - r, top_half + r, LOOKOUT_POSTS_TOP, 0.2f, 0.2f);
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, side * top_half), -top_half + 0.1f, top_half - 0.1f, LOOKOUT_POSTS_TOP, 0.2f, 0.2f);
	}
	roof.ridge_axis = 0;
	roof.edge = top_half + 0.1f;
	roof.walls_top = plates_top;
	roof.from = -top_half - 0.55f;
	roof.to = top_half + 0.55f;
	roof.rafter_count = 4;
	roof.rafter_from = -top_half - 0.1f;
	roof.rafter_to = top_half + 0.1f;
	roof.gable_at = top_half + 0.1f + 0.06f;
	roof.board_rows = 8;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.5f;
	roof.pitch_degrees = 45.0f;
	roof.shingle_slopes = true;
	roof.collar_share = 0.5f;
	gable_roof(making, &roof);
}

// ---------------------------------------------------------------------------
// The desert house (as in the Middle East, Anatolia): thick walls of mud
// brick plastered, a flat roof of round beams (their ends out past the
// walls) under boards and beaten earth, a parapet round its terrace; a
// room on the roof over the west of it (its walls on the walls under it,
// the east one on the wall between the two rooms below), brick stairs up
// the outside of the east wall; small windows with their shutters open

#define DESERT_HALF_X 3.6f             // outside
#define DESERT_HALF_Z 2.8f
#define DESERT_WALL 0.45f
#define DESERT_INNER_WALL 0.35f        // the wall between the rooms, the upper room's
#define DESERT_COURSE 0.3f
#define DESERT_COURSES 10              // the ground floor's walls
#define DESERT_UPPER_COURSES 8
#define DESERT_FLOOR 0.15f             // the stone floor's top
#define DESERT_PARTITION_X -0.4f       // the wall between the rooms' middle (the upper room west of it)
#define DESERT_BEAM_RADIUS 0.11f
#define DESERT_BEAM_SPACING 0.55f
#define DESERT_BOARD 0.03f
#define DESERT_EARTH 0.08f
#define DESERT_STAIRS_HEAD_FROM -2.45f // the parapet's gap at the stairs' head (z), the landing beside it
#define DESERT_STAIRS_HEAD_TO -1.45f

// A window's shutters, open: two leaves flat on the wall's face outside
// either side of it (on its plaster, a hair off the blocks behind)
static void desert_shutters(making_t *making, wall_line_t line, float outward_x, float outward_z, float wall_depth, const opening_t *opening)
{
	const float leaf = 0.03f;
	float half_width = 0.5f * (opening->to - opening->from);
	wall_line_t face = moved_out(line, outward_x, outward_z, 0.5f * wall_depth + 0.0125f + 0.001f + 0.5f * leaf);
	float height = opening->top - opening->bottom - 0.04f;

	add_wall_box(making, WRECK_MATERIAL_WOOD, face, opening->from - half_width, opening->from - 0.01f, opening->bottom + 0.02f, height, leaf);
	add_wall_box(making, WRECK_MATERIAL_WOOD, face, opening->to + 0.01f, opening->to + half_width, opening->bottom + 0.02f, height, leaf);
}

// A door's leaf (the atlas' strapped one) swung in at right angles to its
// wall (axis, across; the inside's side across it: inside_sign), against
// the blocks at its from side, its hinged edge a little into the doorway;
// from bottom (over the floor within) to the opening's top
static void desert_open_door(making_t *making, int axis, float across, float inside_sign, float wall_depth, const opening_t *opening, float bottom)
{
	const float leaf_thickness = 0.05f;
	float leaf_width = opening->to - opening->from - 2.0f * PANE_GAP;
	float leaf_height = opening->top - bottom - PANE_GAP;
	float hinge = across + inside_sign * (0.5f * wall_depth - 0.08f);
	float middle = hinge + inside_sign * 0.5f * leaf_width;
	float along = opening->from + 0.5f * leaf_thickness;

	if (axis == 0)
	{
		add_box(making, WRECK_MATERIAL_WOOD, leaf_thickness, leaf_height, leaf_width, along, bottom + 0.5f * leaf_height, middle);
	}
	else
	{
		add_box(making, WRECK_MATERIAL_WOOD, leaf_width, leaf_height, leaf_thickness, middle, bottom + 0.5f * leaf_height, along);
	}
	set_detail(making, DETAIL_DOOR_STRAPS);
}

// A flat roof over walls whose tops are walls_top: round beams along z on
// them, evenly from x_from to x_split and from there to x_to (one over a
// wall there), running out past the walls' outsides (half_z); boards
// across, beaten earth over (rows of slabs about a meter); none of either
// where a wall stands on the beams (keep_out: x from, x to, z from, z to
// each); returns its top
static float desert_roof(making_t *making, float x_from, float x_split, float x_to, float half_z, float walls_top, const float (*keep_out)[4],
	int keep_out_count)
{
	float boards_bottom = walls_top + 2.0f * DESERT_BEAM_RADIUS;
	float earth_bottom = boards_bottom + DESERT_BOARD;
	float reach_from = x_from - DESERT_BEAM_RADIUS - 0.05f;
	float reach_to = x_to + DESERT_BEAM_RADIUS + 0.05f;
	// (rows' edges: the front and back walls' insides among them, so that a
	// row is either over a wall or not)
	const float inside_z = half_z - DESERT_WALL;
	float beams_x[64];
	int beam_count = 0;

	// (evenly over each part)
	for (int part = 0; part < 2; part++)
	{
		float from = part == 0 ? x_from : x_split;
		float to = part == 0 ? x_split : x_to;
		int beams = SDL_max((int)SDL_ceilf((to - from) / DESERT_BEAM_SPACING), 1);

		if (to - from < 0.01f)
		{
			continue;
		}
		for (int beam = part == 0 ? 0 : 1; beam <= beams && beam_count < 64; beam++)
		{
			beams_x[beam_count++] = from + beam * (to - from) / beams;
		}
	}
	// (and one just past the side of a wall standing on the beams across the
	// roof, under the boards' ends there: those even ones in its way moved
	// out of it)
	for (int k = 0; k < keep_out_count; k++)
	{
		for (int side = 0; side < 2 && keep_out[k][2] <= -half_z + 0.01f && keep_out[k][3] >= half_z - 0.01f; side++)
		{
			float x = side == 0 ? keep_out[k][0] - DESERT_BEAM_RADIUS - 0.005f : keep_out[k][1] + DESERT_BEAM_RADIUS + 0.005f;
			int kept = 0;

			if (x < x_from || x > x_to || beam_count >= 64)
			{
				continue;
			}
			for (int b = 0; b < beam_count; b++)
			{
				// (one under the wall itself stays)
				if (SDL_fabsf(beams_x[b] - x) >= 2.0f * DESERT_BEAM_RADIUS + 0.01f || (beams_x[b] > keep_out[k][0] && beams_x[b] < keep_out[k][1]))
				{
					beams_x[kept++] = beams_x[b];
				}
			}
			beam_count = kept;
			beams_x[beam_count++] = x;
		}
	}
	// (in order along x, a gap too wide that left filled in its middle)
	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 1; i < beam_count; i++)
		{
			for (int j = i; j > 0 && beams_x[j] < beams_x[j - 1]; j--)
			{
				float swap = beams_x[j];

				beams_x[j] = beams_x[j - 1];
				beams_x[j - 1] = swap;
			}
		}
		if (pass == 0)
		{
			int sorted_count = beam_count;

			for (int i = 0; i + 1 < sorted_count && beam_count < 64; i++)
			{
				if (beams_x[i + 1] - beams_x[i] > 1.15f * DESERT_BEAM_SPACING)
				{
					beams_x[beam_count++] = 0.5f * (beams_x[i] + beams_x[i + 1]);
				}
			}
		}
	}
	for (int b = 0; b < beam_count; b++)
	{
		const float beam_from[3] = { beams_x[b], walls_top + DESERT_BEAM_RADIUS, -half_z - 0.3f };
		const float beam_to[3] = { beams_x[b], walls_top + DESERT_BEAM_RADIUS, half_z + 0.3f };

		add_log_between(making, beam_from, beam_to, DESERT_BEAM_RADIUS);
	}
	for (int layer = 0; layer < 2; layer++)
	{
		bool boards = layer == 0;
		float row_target = boards ? 0.25f : 1.0f;
		float piece_target = boards ? 2.5f : 1.0f;
		float thickness = boards ? DESERT_BOARD : DESERT_EARTH;
		float bottom = boards ? boards_bottom : earth_bottom;
		const float bands[3][2] = { { -half_z, -inside_z }, { -inside_z, inside_z }, { inside_z, half_z } };

		for (int band = 0; band < 3; band++)
		{
			int rows = SDL_max((int)SDL_ceilf((bands[band][1] - bands[band][0]) / row_target), 1);
			float row_width = (bands[band][1] - bands[band][0]) / rows;

			for (int row = 0; row < rows; row++)
			{
				// (the middle band's outer rows narrowed off the front and
				// back walls' bands, as off any wall on the beams)
				float row_from = bands[band][0] + row * row_width + (band == 1 && row == 0 && keep_out_count > 0 ? 0.02f : 0.0f);
				float row_to = bands[band][0] + (row + 1) * row_width - (band == 1 && row == rows - 1 && keep_out_count > 0 ? 0.02f : 0.0f);
				float z = 0.5f * (row_from + row_to);
				float row_width_here = row_to - row_from;
				spans_t spans = { { reach_from }, { reach_to }, 1 };

				// (clear of a wall on the beams by more than links reach:
				// its weight not hung on the boards and earth beside it)
				for (int k = 0; k < keep_out_count; k++)
				{
					if (z > keep_out[k][2] && z < keep_out[k][3])
					{
						take_out(&spans, keep_out[k][0] - 0.02f, keep_out[k][1] + 0.02f);
					}
				}
				for (int i = 0; i < spans.count; i++)
				{
					float length = spans.to[i] - spans.from[i];
					int pieces = SDL_max((int)SDL_ceilf(length / piece_target), 1);
					float piece_length = length / pieces;
					float piece_from = spans.from[i];

					if (length < 0.1f)
					{
						continue;
					}
					// (boards end to end over a beam, about piece_target
					// long: a board's end between two beams would hang)
					if (boards)
					{
						for (int b = 0; b < beam_count; b++)
						{
							if (beams_x[b] - piece_from >= piece_target - 0.3f && spans.to[i] - beams_x[b] > 0.3f)
							{
								add_box(making, WRECK_MATERIAL_WOOD, beams_x[b] - piece_from - 0.004f, thickness, row_width_here - 0.004f,
									0.5f * (piece_from + beams_x[b]), bottom + 0.5f * thickness, z);
								piece_from = beams_x[b];
							}
						}
						add_box(making, WRECK_MATERIAL_WOOD, spans.to[i] - piece_from - 0.004f, thickness, row_width_here - 0.004f,
							0.5f * (piece_from + spans.to[i]), bottom + 0.5f * thickness, z);
						continue;
					}
					for (int piece = 0; piece < pieces; piece++)
					{
						add_box(making, WRECK_MATERIAL_BRICK, piece_length - 0.004f, thickness, row_width_here - 0.004f,
							spans.from[i] + (piece + 0.5f) * piece_length, bottom + 0.5f * thickness, z);
					}
				}
			}
		}
	}
	return earth_bottom + DESERT_EARTH;
}

static void make_desert_house(making_t *making)
{
	const float wall = DESERT_WALL;
	const float inner = DESERT_INNER_WALL;
	const float front_z = DESERT_HALF_Z - 0.5f * wall;  // the walls' lines
	const float side_x = DESERT_HALF_X - 0.5f * wall;
	const float floor_y = DESERT_FLOOR;
	float walls_top = floor_y + DESERT_COURSES * DESERT_COURSE;
	float window_bottom = floor_y + 4 * DESERT_COURSE;
	float door_top = floor_y + 7 * DESERT_COURSE;
	const opening_t front[2] = { { 1.0f, 2.0f, floor_y, door_top }, { -2.3f, -1.7f, window_bottom, door_top } };
	const opening_t back[2] = { { -2.3f, -1.7f, window_bottom, door_top }, { 1.2f, 1.8f, window_bottom, door_top } };
	const opening_t west[1] = { { -0.3f, 0.3f, window_bottom, door_top } };
	const opening_t through[1] = { { -0.5f, 0.5f, floor_y, door_top } };
	float roof_top;
	float upper_base;                  // the upper room's walls' foot: on the beams
	float upper_top;
	float upper_roof_top;
	float saved_block_length = making->block_length;

	making->block_length = 0.6f;
	SDL_strlcpy(making->draft->looks, "wood_columns = 0 0\nplaster = salmon\n", sizeof(making->draft->looks));
	add_floor(making, DESERT_HALF_X + 0.1f, floor_y, DESERT_HALF_Z + 0.1f, 0.0f, 0.0f);
	// The ground floor's walls, course on course, the front and back past
	// the corners in even ones, the sides in odd ones; the wall between the
	// rooms against the front and back's insides, a way through it
	for (int course = 0; course < DESERT_COURSES; course++)
	{
		float bottom = floor_y + course * DESERT_COURSE;
		bool even = (course % 2) == 0;
		float front_half = even ? DESERT_HALF_X : DESERT_HALF_X - wall;
		float side_half = even ? DESERT_HALF_Z - wall : DESERT_HALF_Z;
		float inside_z = DESERT_HALF_Z - wall;

		stone_course(making, straight_wall(0, front_z), -front_half, front_half, bottom, DESERT_COURSE, wall, course, front, 2);
		stone_course(making, straight_wall(0, -front_z), -front_half, front_half, bottom, DESERT_COURSE, wall, course, back, 2);
		stone_course(making, straight_wall(2, -side_x), -side_half, side_half, bottom, DESERT_COURSE, wall, course, west, 1);
		stone_course(making, straight_wall(2, side_x), -side_half, side_half, bottom, DESERT_COURSE, wall, course, NULL, 0);
		stone_course(making, straight_wall(2, DESERT_PARTITION_X), -inside_z, inside_z, bottom, DESERT_COURSE, inner, course, through, 1);
	}
	// The door (the atlas' strapped leaf) open, swung in against the blocks
	// on its west side; the windows' shutters
	desert_open_door(making, 0, front_z, -1.0f, wall, &front[0], front[0].bottom);
	desert_shutters(making, straight_wall(0, front_z), 0.0f, 1.0f, wall, &front[1]);
	desert_shutters(making, straight_wall(0, -front_z), 0.0f, -1.0f, wall, &back[0]);
	desert_shutters(making, straight_wall(0, -front_z), 0.0f, -1.0f, wall, &back[1]);
	desert_shutters(making, straight_wall(2, -side_x), -1.0f, 0.0f, wall, &west[0]);
	// The roof over it all, a beam over the wall between the rooms; the
	// upper room's walls on the beams over the walls under them
	{
		float upper_east = DESERT_PARTITION_X + 0.5f * inner;
		// (and the terrace's parapet on the beams over the walls round it:
		// boards and earth within the walls alone)
		const float upper_walls[5][4] = { { -DESERT_HALF_X, DESERT_HALF_X, -DESERT_HALF_Z, -DESERT_HALF_Z + wall },
			{ -DESERT_HALF_X, DESERT_HALF_X, DESERT_HALF_Z - wall, DESERT_HALF_Z }, { -DESERT_HALF_X, -DESERT_HALF_X + wall, -DESERT_HALF_Z, DESERT_HALF_Z },
			{ DESERT_PARTITION_X - 0.5f * inner, upper_east, -DESERT_HALF_Z, DESERT_HALF_Z },
			{ DESERT_HALF_X - wall, DESERT_HALF_X, -DESERT_HALF_Z, DESERT_HALF_Z } };

		roof_top = desert_roof(making, -side_x, DESERT_PARTITION_X, side_x, DESERT_HALF_Z, walls_top, upper_walls, 5);
	}
	upper_base = walls_top + 2.0f * DESERT_BEAM_RADIUS;
	// The room on the roof: its walls over the ones under, its door onto the
	// terrace, small windows front, back and west
	{
		float upper_door_top = upper_base + 7 * DESERT_COURSE;
		float upper_window_bottom = upper_base + 4 * DESERT_COURSE;
		const opening_t upper_front[1] = { { -2.3f, -1.7f, upper_window_bottom, upper_door_top } };
		const opening_t upper_east[1] = { { -0.45f, 0.45f, upper_base, upper_door_top } };
		float east_x = DESERT_PARTITION_X;
		float west_end = -DESERT_HALF_X;
		float east_end = east_x + 0.5f * inner;

		for (int course = 0; course < DESERT_UPPER_COURSES; course++)
		{
			float bottom = upper_base + course * DESERT_COURSE;
			bool even = (course % 2) == 0;
			float length_from = even ? west_end : west_end + wall;
			float length_to = even ? east_end : east_end - inner;
			float side_half = even ? DESERT_HALF_Z - wall : DESERT_HALF_Z;

			stone_course(making, straight_wall(0, front_z), length_from, length_to, bottom, DESERT_COURSE, wall, course, upper_front, 1);
			stone_course(making, straight_wall(0, -front_z), length_from, length_to, bottom, DESERT_COURSE, wall, course, upper_front, 1);
			stone_course(making, straight_wall(2, -side_x), -side_half, side_half, bottom, DESERT_COURSE, wall, course, west, 0);
			stone_course(making, straight_wall(2, east_x), even ? -DESERT_HALF_Z + wall : -DESERT_HALF_Z, even ? DESERT_HALF_Z - wall : DESERT_HALF_Z,
				bottom, DESERT_COURSE, inner, course, upper_east, 1);
		}
		// (its door open, swung in; its foot over the room's floor, the
		// earth on the roof, not down by the walls' foot on the beams)
		desert_open_door(making, 2, east_x, -1.0f, inner, &upper_east[0], roof_top + 0.01f);
		desert_shutters(making, straight_wall(0, front_z), 0.0f, 1.0f, wall, &upper_front[0]);
		desert_shutters(making, straight_wall(0, -front_z), 0.0f, -1.0f, wall, &upper_front[0]);
		upper_top = upper_base + DESERT_UPPER_COURSES * DESERT_COURSE;
		upper_roof_top = desert_roof(making, -side_x, east_x, east_x, DESERT_HALF_Z, upper_top, NULL, 0);
		// (its low parapet, a course round the edge)
		stone_course(making, straight_wall(0, front_z - 0.075f), west_end, east_end, upper_roof_top, 0.25f, 0.3f, 0, NULL, 0);
		stone_course(making, straight_wall(0, -front_z + 0.075f), west_end, east_end, upper_roof_top, 0.25f, 0.3f, 0, NULL, 0);
		stone_course(making, straight_wall(2, -side_x + 0.075f), -DESERT_HALF_Z + 0.3f, DESERT_HALF_Z - 0.3f, upper_roof_top, 0.25f, 0.3f, 1, NULL, 0);
		stone_course(making, straight_wall(2, east_x), -DESERT_HALF_Z + 0.3f, DESERT_HALF_Z - 0.3f, upper_roof_top, 0.25f, 0.3f, 1, NULL, 0);
		plaster_wall(making, straight_wall(0, front_z - 0.075f), 0.0f, 1.0f, 0.15f, west_end, east_end, upper_roof_top, upper_roof_top + 0.25f, NULL, 0);
		plaster_wall(making, straight_wall(0, -front_z + 0.075f), 0.0f, -1.0f, 0.15f, west_end, east_end, upper_roof_top, upper_roof_top + 0.25f, NULL, 0);
		plaster_wall(making, straight_wall(2, -side_x + 0.075f), -1.0f, 0.0f, 0.15f, -DESERT_HALF_Z + 0.15f, DESERT_HALF_Z - 0.15f, upper_roof_top,
			upper_roof_top + 0.25f, NULL, 0);
		plaster_wall(making, straight_wall(2, east_x), 1.0f, 0.0f, 0.15f, -DESERT_HALF_Z + 0.15f, DESERT_HALF_Z - 0.15f, upper_roof_top,
			upper_roof_top + 0.25f, NULL, 0);
	}
	// The terrace's parapet: two courses round its edge, a gap at the
	// stairs' head (the east side's back), wooden spouts out through it
	{
		const float parapet = 0.3f;
		// (from the beams, as the upper room's walls, to half a meter over
		// the terrace)
		float parapet_bottom = upper_base;
		float course_height = 0.5f * (roof_top + 0.5f - parapet_bottom);
		const opening_t stairs_head[1] = { { DESERT_STAIRS_HEAD_FROM, DESERT_STAIRS_HEAD_TO, parapet_bottom, parapet_bottom + 2.0f * course_height } };
		const float spouts_x[2] = { 1.2f, 2.6f };
		// (the spouts' ways out through the first course, a lintel over each)
		const opening_t spout_holes[2] = { { spouts_x[0] - 0.07f, spouts_x[0] + 0.07f, parapet_bottom, parapet_bottom + course_height },
			{ spouts_x[1] - 0.07f, spouts_x[1] + 0.07f, parapet_bottom, parapet_bottom + course_height } };
		float parapet_from = DESERT_PARTITION_X + 0.5f * inner;
		float edge_line = DESERT_HALF_Z - 0.5f * parapet;
		float side_line = DESERT_HALF_X - 0.5f * parapet;

		for (int course = 0; course < 2; course++)
		{
			float bottom = parapet_bottom + course * course_height;

			stone_course(making, straight_wall(0, edge_line), parapet_from, DESERT_HALF_X, bottom, course_height, parapet, course, spout_holes, 2);
			stone_course(making, straight_wall(0, -edge_line), parapet_from, DESERT_HALF_X, bottom, course_height, parapet, course, NULL, 0);
			stone_course(making, straight_wall(2, side_line), -DESERT_HALF_Z + parapet, DESERT_HALF_Z - parapet, bottom, course_height, parapet, course,
				stairs_head, 1);
		}
		for (int spout = 0; spout < 2; spout++)
		{
			add_box(making, WRECK_MATERIAL_WOOD, 0.12f, 0.08f, 1.05f, spouts_x[spout], roof_top + 0.04f, DESERT_HALF_Z + 0.3f - 0.525f);
		}
		// (plastered as the walls, outside and in)
		for (int side = -1; side <= 1; side += 2)
		{
			plaster_wall(making, straight_wall(0, side * edge_line), 0.0f, (float)side, 0.5f * parapet, parapet_from, DESERT_HALF_X, parapet_bottom,
				parapet_bottom + 2.0f * course_height, side > 0 ? spout_holes : NULL, side > 0 ? 2 : 0);
			plaster_wall(making, straight_wall(0, side * edge_line), 0.0f, (float)-side, 0.5f * parapet, parapet_from, DESERT_HALF_X - parapet, parapet_bottom,
				parapet_bottom + 2.0f * course_height, side > 0 ? spout_holes : NULL, side > 0 ? 2 : 0);
		}
		plaster_wall(making, straight_wall(2, side_line), 1.0f, 0.0f, 0.5f * parapet, -DESERT_HALF_Z, DESERT_HALF_Z, parapet_bottom, parapet_bottom + 2.0f * course_height,
			stairs_head, 1);
		plaster_wall(making, straight_wall(2, side_line), -1.0f, 0.0f, 0.5f * parapet, -DESERT_HALF_Z + parapet, DESERT_HALF_Z - parapet, parapet_bottom,
			parapet_bottom + 2.0f * course_height, stairs_head, 1);
	}
	// The stairs up the east wall's outside, from the front to the back:
	// blocks each from the ground to its tread, the top one a landing at the
	// roof's height alongside the parapet's gap (DESERT_STAIRS_HEAD_*)
	{
		const int steps = 16;
		float rise = roof_top / steps;
		const float run = 0.28f;
		const float width = 0.9f;
		float inner_x = DESERT_HALF_X + 0.0125f + 0.02f;   // (clear of the wall: standing on its own, not hung on it)
		float landing = DESERT_STAIRS_HEAD_TO - DESERT_STAIRS_HEAD_FROM;

		for (int step = 0; step < steps; step++)
		{
			float top = (step + 1) * rise;
			bool last = step == steps - 1;
			float depth = last ? landing : run;
			float z = last ? 0.5f * (DESERT_STAIRS_HEAD_FROM + DESERT_STAIRS_HEAD_TO)
				: DESERT_STAIRS_HEAD_TO + (steps - 2 - step) * run + 0.5f * run;

			add_box(making, WRECK_MATERIAL_BRICK, width, top, depth - 0.004f, inner_x + 0.5f * width, 0.5f * top, z);
		}
	}
	// Plaster: the walls' outsides (under the roof's edge, the beams' ends
	// left bare) and insides; the upper room's; the parapets'
	{
		float inside_z = DESERT_HALF_Z - wall;
		float inside_x = DESERT_HALF_X - wall;
		float west_room_to = DESERT_PARTITION_X - 0.5f * inner;
		float east_room_from = DESERT_PARTITION_X + 0.5f * inner;
		float upper_door_top = upper_base + 7 * DESERT_COURSE;
		float upper_window_bottom = upper_base + 4 * DESERT_COURSE;
		const opening_t upper_front[1] = { { -2.3f, -1.7f, upper_window_bottom, upper_door_top } };
		const opening_t upper_east[1] = { { -0.45f, 0.45f, upper_base, upper_door_top } };

		plaster_wall(making, straight_wall(0, front_z), 0.0f, 1.0f, 0.5f * wall, -DESERT_HALF_X, DESERT_HALF_X, floor_y, walls_top, front, 2);
		plaster_wall(making, straight_wall(0, -front_z), 0.0f, -1.0f, 0.5f * wall, -DESERT_HALF_X, DESERT_HALF_X, floor_y, walls_top, back, 2);
		plaster_wall(making, straight_wall(2, -side_x), -1.0f, 0.0f, 0.5f * wall, -DESERT_HALF_Z, DESERT_HALF_Z, floor_y, walls_top, west, 1);
		plaster_wall(making, straight_wall(2, side_x), 1.0f, 0.0f, 0.5f * wall, -DESERT_HALF_Z, DESERT_HALF_Z, floor_y, walls_top, NULL, 0);
		plaster_wall(making, straight_wall(0, front_z), 0.0f, -1.0f, 0.5f * wall, -inside_x, west_room_to, floor_y, walls_top, front, 2);
		plaster_wall(making, straight_wall(0, front_z), 0.0f, -1.0f, 0.5f * wall, east_room_from, inside_x, floor_y, walls_top, front, 2);
		plaster_wall(making, straight_wall(0, -front_z), 0.0f, 1.0f, 0.5f * wall, -inside_x, west_room_to, floor_y, walls_top, back, 2);
		plaster_wall(making, straight_wall(0, -front_z), 0.0f, 1.0f, 0.5f * wall, east_room_from, inside_x, floor_y, walls_top, back, 2);
		plaster_wall(making, straight_wall(2, -side_x), 1.0f, 0.0f, 0.5f * wall, -inside_z, inside_z, floor_y, walls_top, west, 1);
		plaster_wall(making, straight_wall(2, side_x), -1.0f, 0.0f, 0.5f * wall, -inside_z, inside_z, floor_y, walls_top, NULL, 0);
		plaster_wall(making, straight_wall(2, DESERT_PARTITION_X), -1.0f, 0.0f, 0.5f * inner, -inside_z, inside_z, floor_y, walls_top, through, 1);
		plaster_wall(making, straight_wall(2, DESERT_PARTITION_X), 1.0f, 0.0f, 0.5f * inner, -inside_z, inside_z, floor_y, walls_top, through, 1);
		// (the upper room's)
		plaster_wall(making, straight_wall(0, front_z), 0.0f, 1.0f, 0.5f * wall, -DESERT_HALF_X, east_room_from, roof_top, upper_top, upper_front, 1);
		plaster_wall(making, straight_wall(0, -front_z), 0.0f, -1.0f, 0.5f * wall, -DESERT_HALF_X, east_room_from, roof_top, upper_top, upper_front, 1);
		plaster_wall(making, straight_wall(2, -side_x), -1.0f, 0.0f, 0.5f * wall, -DESERT_HALF_Z, DESERT_HALF_Z, roof_top, upper_top, NULL, 0);
		plaster_wall(making, straight_wall(2, DESERT_PARTITION_X), 1.0f, 0.0f, 0.5f * inner, -DESERT_HALF_Z, DESERT_HALF_Z, roof_top, upper_top, upper_east,
			1);
		plaster_wall(making, straight_wall(0, front_z), 0.0f, -1.0f, 0.5f * wall, -inside_x, west_room_to, roof_top, upper_top, upper_front, 1);
		plaster_wall(making, straight_wall(0, -front_z), 0.0f, 1.0f, 0.5f * wall, -inside_x, west_room_to, roof_top, upper_top, upper_front, 1);
		plaster_wall(making, straight_wall(2, -side_x), 1.0f, 0.0f, 0.5f * wall, -inside_z, inside_z, roof_top, upper_top, NULL, 0);
		plaster_wall(making, straight_wall(2, DESERT_PARTITION_X), -1.0f, 0.0f, 0.5f * inner, -inside_z, inside_z, roof_top, upper_top, upper_east, 1);
	}
	// Within: a mud bench along the east room's back wall with a lamp on
	// it, a chest in the west room with one too
	{
		const float lamp = 0.18f;
		float back_inside = -DESERT_HALF_Z + wall;

		add_box(making, WRECK_MATERIAL_BRICK, 2.4f, 0.45f, 0.5f, 1.9f, floor_y + 0.225f, back_inside + 0.25f + 0.0125f + 0.002f);
		add_box(making, WRECK_MATERIAL_GLASS, lamp, lamp, lamp, 1.0f, floor_y + 0.45f + 0.5f * lamp - 0.005f, back_inside + 0.25f);
		set_lamp(making);
		add_box(making, WRECK_MATERIAL_WOOD, 0.8f, 0.5f, 0.5f, -2.6f, floor_y + 0.25f, back_inside + 0.25f + 0.0125f + 0.002f);
		add_box(making, WRECK_MATERIAL_GLASS, lamp, lamp, lamp, -2.6f, floor_y + 0.5f + 0.5f * lamp - 0.005f, back_inside + 0.25f);
		set_lamp(making);
	}
	making->block_length = saved_block_length;
}

// ---------------------------------------------------------------------------
// The terrace house: the desert house's simpler kin, one room under a flat
// roof whose terrace has a parapet all round, stairs up the east wall's
// outside, smaller bricks

#define TERRACE_HALF_X 3.0f            // outside
#define TERRACE_HALF_Z 2.5f
#define TERRACE_COURSE 0.2f
#define TERRACE_COURSES 15
#define TERRACE_BLOCK 0.4f
#define TERRACE_HEAD_FROM -2.15f       // the parapet's gap at the stairs' head (z), the landing beside it
#define TERRACE_HEAD_TO -1.15f

static void make_terrace_house(making_t *making)
{
	const float wall = DESERT_WALL;
	const float front_z = TERRACE_HALF_Z - 0.5f * wall;
	const float side_x = TERRACE_HALF_X - 0.5f * wall;
	const float floor_y = DESERT_FLOOR;
	float walls_top = floor_y + TERRACE_COURSES * TERRACE_COURSE;
	float window_bottom = floor_y + 7 * TERRACE_COURSE;
	float door_top = floor_y + 10 * TERRACE_COURSE;
	const opening_t front[2] = { { 0.7f, 1.7f, floor_y, door_top }, { -1.9f, -1.3f, window_bottom, door_top } };
	const opening_t back[2] = { { -1.9f, -1.3f, window_bottom, door_top }, { 1.0f, 1.6f, window_bottom, door_top } };
	const opening_t west[1] = { { -0.3f, 0.3f, window_bottom, door_top } };
	float roof_top;
	float saved_block_length = making->block_length;

	making->block_length = TERRACE_BLOCK;
	SDL_strlcpy(making->draft->looks, "wood_columns = 0 0\nplaster = salmon\n", sizeof(making->draft->looks));
	add_floor(making, TERRACE_HALF_X + 0.1f, floor_y, TERRACE_HALF_Z + 0.1f, 0.0f, 0.0f);
	// The walls, course on course, the front and back past the corners in
	// even ones, the sides in odd ones
	for (int course = 0; course < TERRACE_COURSES; course++)
	{
		float bottom = floor_y + course * TERRACE_COURSE;
		bool even = (course % 2) == 0;
		float front_half = even ? TERRACE_HALF_X : TERRACE_HALF_X - wall;
		float side_half = even ? TERRACE_HALF_Z - wall : TERRACE_HALF_Z;

		stone_course(making, straight_wall(0, front_z), -front_half, front_half, bottom, TERRACE_COURSE, wall, course, front, 2);
		stone_course(making, straight_wall(0, -front_z), -front_half, front_half, bottom, TERRACE_COURSE, wall, course, back, 2);
		stone_course(making, straight_wall(2, -side_x), -side_half, side_half, bottom, TERRACE_COURSE, wall, course, west, 1);
		stone_course(making, straight_wall(2, side_x), -side_half, side_half, bottom, TERRACE_COURSE, wall, course, NULL, 0);
	}
	// The door open, swung in; the windows' shutters
	desert_open_door(making, 0, front_z, -1.0f, wall, &front[0], front[0].bottom);
	desert_shutters(making, straight_wall(0, front_z), 0.0f, 1.0f, wall, &front[1]);
	desert_shutters(making, straight_wall(0, -front_z), 0.0f, -1.0f, wall, &back[0]);
	desert_shutters(making, straight_wall(0, -front_z), 0.0f, -1.0f, wall, &back[1]);
	desert_shutters(making, straight_wall(2, -side_x), -1.0f, 0.0f, wall, &west[0]);
	// The roof: its boards and earth within the walls, the parapet on the
	// beams over them (not on boards between two beams)
	{
		const float walls_bands[4][4] = { { -TERRACE_HALF_X, TERRACE_HALF_X, -TERRACE_HALF_Z, -TERRACE_HALF_Z + wall },
			{ -TERRACE_HALF_X, TERRACE_HALF_X, TERRACE_HALF_Z - wall, TERRACE_HALF_Z },
			{ -TERRACE_HALF_X, -TERRACE_HALF_X + wall, -TERRACE_HALF_Z, TERRACE_HALF_Z },
			{ TERRACE_HALF_X - wall, TERRACE_HALF_X, -TERRACE_HALF_Z, TERRACE_HALF_Z } };

		roof_top = desert_roof(making, -side_x, side_x, side_x, TERRACE_HALF_Z, walls_top, walls_bands, 4);
	}
	// The parapet all round from the beams up to half a meter over the
	// terrace: two courses, a gap at the stairs' head, two wooden spouts out
	// through the front (lying on the terrace's earth); plastered outside
	// and in
	{
		const float parapet = 0.3f;
		float parapet_bottom = walls_top + 2.0f * DESERT_BEAM_RADIUS;
		float course_height = 0.5f * (roof_top + 0.5f - parapet_bottom);
		const opening_t stairs_head[1] = { { TERRACE_HEAD_FROM, TERRACE_HEAD_TO, parapet_bottom, parapet_bottom + 2.0f * course_height } };
		const float spouts_x[2] = { -1.6f, 1.6f };
		const opening_t spout_holes[2] = { { spouts_x[0] - 0.07f, spouts_x[0] + 0.07f, parapet_bottom, parapet_bottom + course_height },
			{ spouts_x[1] - 0.07f, spouts_x[1] + 0.07f, parapet_bottom, parapet_bottom + course_height } };
		float edge_line = TERRACE_HALF_Z - 0.5f * parapet;
		float side_line = TERRACE_HALF_X - 0.5f * parapet;

		for (int course = 0; course < 2; course++)
		{
			float bottom = parapet_bottom + course * course_height;
			float front_half = (course % 2) == 0 ? TERRACE_HALF_X : TERRACE_HALF_X - parapet;
			float side_half = (course % 2) == 0 ? TERRACE_HALF_Z - parapet : TERRACE_HALF_Z;

			stone_course(making, straight_wall(0, edge_line), -front_half, front_half, bottom, course_height, parapet, course, spout_holes, 2);
			stone_course(making, straight_wall(0, -edge_line), -front_half, front_half, bottom, course_height, parapet, course, NULL, 0);
			stone_course(making, straight_wall(2, -side_line), -side_half, side_half, bottom, course_height, parapet, course, NULL, 0);
			stone_course(making, straight_wall(2, side_line), -side_half, side_half, bottom, course_height, parapet, course, stairs_head, 1);
		}
		for (int spout = 0; spout < 2; spout++)
		{
			add_box(making, WRECK_MATERIAL_WOOD, 0.12f, 0.08f, 1.05f, spouts_x[spout], roof_top + 0.04f, TERRACE_HALF_Z + 0.3f - 0.525f);
		}
		for (int side = -1; side <= 1; side += 2)
		{
			plaster_wall(making, straight_wall(0, side * edge_line), 0.0f, (float)side, 0.5f * parapet, -TERRACE_HALF_X, TERRACE_HALF_X, parapet_bottom,
				parapet_bottom + 2.0f * course_height, side > 0 ? spout_holes : NULL, side > 0 ? 2 : 0);
			plaster_wall(making, straight_wall(0, side * edge_line), 0.0f, (float)-side, 0.5f * parapet, -TERRACE_HALF_X + parapet,
				TERRACE_HALF_X - parapet, parapet_bottom, parapet_bottom + 2.0f * course_height, side > 0 ? spout_holes : NULL, side > 0 ? 2 : 0);
			plaster_wall(making, straight_wall(2, side * side_line), (float)side, 0.0f, 0.5f * parapet, -TERRACE_HALF_Z, TERRACE_HALF_Z, parapet_bottom,
				parapet_bottom + 2.0f * course_height, side > 0 ? stairs_head : NULL, side > 0 ? 1 : 0);
			plaster_wall(making, straight_wall(2, side * side_line), (float)-side, 0.0f, 0.5f * parapet, -TERRACE_HALF_Z + parapet,
				TERRACE_HALF_Z - parapet, parapet_bottom, parapet_bottom + 2.0f * course_height, side > 0 ? stairs_head : NULL, side > 0 ? 1 : 0);
		}
	}
	// The stairs up the east wall's outside, the top one a landing beside
	// the parapet's gap
	{
		const int steps = 16;
		float rise = roof_top / steps;
		const float run = 0.28f;
		const float width = 0.9f;
		float inner_x = TERRACE_HALF_X + 0.0125f + 0.02f;   // (clear of the wall: standing on its own, not hung on it)
		float landing = TERRACE_HEAD_TO - TERRACE_HEAD_FROM;

		for (int step = 0; step < steps; step++)
		{
			float top = (step + 1) * rise;
			bool last = step == steps - 1;
			float depth = last ? landing : run;
			float z = last ? 0.5f * (TERRACE_HEAD_FROM + TERRACE_HEAD_TO) : TERRACE_HEAD_TO + (steps - 2 - step) * run + 0.5f * run;

			add_box(making, WRECK_MATERIAL_BRICK, width, top, depth - 0.004f, inner_x + 0.5f * width, 0.5f * top, z);
		}
	}
	// Plaster on the walls, outside (under the roof's edge) and in
	{
		float inside_z = TERRACE_HALF_Z - wall;
		float inside_x = TERRACE_HALF_X - wall;

		plaster_wall(making, straight_wall(0, front_z), 0.0f, 1.0f, 0.5f * wall, -TERRACE_HALF_X, TERRACE_HALF_X, floor_y, walls_top, front, 2);
		plaster_wall(making, straight_wall(0, -front_z), 0.0f, -1.0f, 0.5f * wall, -TERRACE_HALF_X, TERRACE_HALF_X, floor_y, walls_top, back, 2);
		plaster_wall(making, straight_wall(2, -side_x), -1.0f, 0.0f, 0.5f * wall, -TERRACE_HALF_Z, TERRACE_HALF_Z, floor_y, walls_top, west, 1);
		plaster_wall(making, straight_wall(2, side_x), 1.0f, 0.0f, 0.5f * wall, -TERRACE_HALF_Z, TERRACE_HALF_Z, floor_y, walls_top, NULL, 0);
		plaster_wall(making, straight_wall(0, front_z), 0.0f, -1.0f, 0.5f * wall, -inside_x, inside_x, floor_y, walls_top, front, 2);
		plaster_wall(making, straight_wall(0, -front_z), 0.0f, 1.0f, 0.5f * wall, -inside_x, inside_x, floor_y, walls_top, back, 2);
		plaster_wall(making, straight_wall(2, -side_x), 1.0f, 0.0f, 0.5f * wall, -inside_z, inside_z, floor_y, walls_top, west, 1);
		plaster_wall(making, straight_wall(2, side_x), -1.0f, 0.0f, 0.5f * wall, -inside_z, inside_z, floor_y, walls_top, NULL, 0);
	}
	// Within: a mud bench along the back wall, a lamp on it
	{
		const float lamp = 0.18f;
		float back_inside = -TERRACE_HALF_Z + wall;

		add_box(making, WRECK_MATERIAL_BRICK, 2.4f, 0.45f, 0.5f, 0.8f, floor_y + 0.225f, back_inside + 0.25f + 0.0125f + 0.002f);
		add_box(making, WRECK_MATERIAL_GLASS, lamp, lamp, lamp, 0.0f, floor_y + 0.45f + 0.5f * lamp - 0.005f, back_inside + 0.25f);
		set_lamp(making);
	}
	making->block_length = saved_block_length;
}

// A hut on a deck on nine stilts (braced crosswise in its outer faces), a
// railing round the deck, a ladder up, a little boat beside
static void make_stilt_house(making_t *making)
{
	const float stilt_radius = 0.14f;
	const float stilt_top = 2.4f;
	const float stilts_x[3] = { -2.2f, 0.0f, 2.2f };
	const float stilts_z[3] = { -2.0f, 0.0f, 2.0f };
	const float beam = 0.2f;
	float deck_top = stilt_top + beam + 0.03f;
	const float deck_half_x = 2.6f;
	const float deck_half_z = 2.3f;
	const float hut_x = 1.6f;          // the hut's frame's lines
	const float hut_z = 1.4f;
	float sill_top = deck_top + FRAME_TIMBER;
	float plate_bottom = sill_top + 2.2f;
	float walls_top = plate_bottom + FRAME_TIMBER;
	const opening_t front[2] = { { -0.4f, 0.4f, sill_top, sill_top + 1.9f }, { 0.75f, 1.25f, sill_top + 1.0f, sill_top + 1.6f } };
	const opening_t back[1] = { { 0.4f, 0.9f, sill_top + 1.0f, sill_top + 1.6f } };
	const opening_t side[1] = { { 0.35f, 0.85f, sill_top + 1.0f, sill_top + 1.6f } };
	gable_roof_t roof = { 0 };

	// Stilts, beams across their tops, braces, the deck
	for (int i = 0; i < 9; i++)
	{
		add_upright_log(making, stilts_x[i % 3], stilts_z[i / 3], 0.0f, stilt_top, stilt_radius);
	}
	for (int row = 0; row < 3; row++)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, stilts_z[row]), -deck_half_x + 0.1f, deck_half_x - 0.1f, stilt_top, beam, beam);
	}
	for (int face = 0; face < 4; face++)
	{
		bool along_x = face < 2;
		float sign = (face % 2) == 0 ? 1.0f : -1.0f;
		const float *positions = along_x ? stilts_x : stilts_z;
		float line = along_x ? sign * stilts_z[2] : sign * stilts_x[2];
		const float out[3] = { along_x ? 0.0f : sign, 0.0f, along_x ? sign : 0.0f };

		for (int bay = 0; bay < 2; bay++)
		{
			for (int brace = 0; brace < 2; brace++)
			{
				float offset = line + sign * (stilt_radius + 0.03f + brace * 0.06f);
				float start = brace == 0 ? positions[bay] : positions[bay + 1];
				float finish = brace == 0 ? positions[bay + 1] : positions[bay];
				const float from[3] = { along_x ? start : offset, 0.2f, along_x ? offset : start };
				const float to[3] = { along_x ? finish : offset, stilt_top - 0.15f, along_x ? offset : finish };

				add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.1f, 0.05f, out);
			}
		}
	}
	for (int board = 0; board < 21; board++)
	{
		float width = 2.0f * deck_half_x / 21.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -deck_half_x + (board + 0.5f) * width), -deck_half_z, deck_half_z,
			stilt_top + beam, 0.03f, width);
	}
	// The railing: posts at the corners and the sides' middles, rails on
	// them (the front's middle open for the ladder)
	{
		const float post_size = 0.08f;
		const float post_height = 0.9f;
		float rail_x = deck_half_x - 0.05f;
		float rail_z = deck_half_z - 0.05f;
		float rail_bottom = deck_top + post_height;
		const float posts[8][2] = {
			{ -rail_x, -rail_z }, { 0.0f, -rail_z }, { rail_x, -rail_z }, { -rail_x, 0.0f },
			{ rail_x, 0.0f }, { -rail_x, rail_z }, { -0.45f, rail_z }, { rail_x, rail_z },
		};

		for (int post = 0; post < 8; post++)
		{
			add_box(making, WRECK_MATERIAL_WOOD, post_size, post_height, post_size, posts[post][0], deck_top + 0.5f * post_height, posts[post][1]);
		}
		add_box(making, WRECK_MATERIAL_WOOD, 2.0f * rail_x + 0.08f, 0.06f, 0.08f, 0.0f, rail_bottom + 0.03f, -rail_z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.06f, 2.0f * rail_z, -rail_x, rail_bottom + 0.03f, 0.0f);
		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.06f, 2.0f * rail_z, rail_x, rail_bottom + 0.03f, 0.0f);
		add_box(making, WRECK_MATERIAL_WOOD, rail_x - 0.45f + 0.04f, 0.06f, 0.08f, -0.5f * (rail_x + 0.45f), rail_bottom + 0.03f, rail_z);
		// (on the right, a post where the opening ends)
		add_box(making, WRECK_MATERIAL_WOOD, post_size, post_height, post_size, 0.45f, deck_top + 0.5f * post_height, rail_z);
		add_box(making, WRECK_MATERIAL_WOOD, rail_x - 0.45f + 0.04f, 0.06f, 0.08f, 0.5f * (rail_x + 0.45f), rail_bottom + 0.03f, rail_z);
	}
	// The hut: a board-clad frame on the deck, a door, little windows
	frame_rings(making, hut_x, hut_z, deck_top, plate_bottom);
	board_clad_wall(making, straight_wall(0, hut_z), 0.0f, 1.0f, -hut_x, hut_x, sill_top, plate_bottom, deck_top, walls_top - 0.03f, 2, true, front, 2);
	board_clad_wall(making, straight_wall(0, -hut_z), 0.0f, -1.0f, -hut_x, hut_x, sill_top, plate_bottom, deck_top, walls_top - 0.03f, 2, true, back, 1);
	board_clad_wall(making, straight_wall(2, -hut_x), -1.0f, 0.0f, -hut_z, hut_z, sill_top, plate_bottom, deck_top, walls_top - 0.03f, 2, false, side, 1);
	board_clad_wall(making, straight_wall(2, hut_x), 1.0f, 0.0f, -hut_z, hut_z, sill_top, plate_bottom, deck_top, walls_top - 0.03f, 2, false, side, 1);
	board_leaf(making, straight_wall(0, hut_z), 0.0f, -1.0f, front[0].from + 0.02f, front[0].to - 0.02f, sill_top, front[0].top - 0.02f);
	{
		// (the panes in the boards' holes, on the board under each)
		float out = 0.5f * FRAME_TIMBER + 0.5f * CLAD_THICKNESS;

		add_pane(making, moved_out(straight_wall(0, hut_z), 0.0f, 1.0f, out), &front[1]);
		add_pane(making, moved_out(straight_wall(0, -hut_z), 0.0f, -1.0f, out), &back[0]);
		add_pane(making, moved_out(straight_wall(2, -hut_x), -1.0f, 0.0f, out), &side[0]);
		add_pane(making, moved_out(straight_wall(2, hut_x), 1.0f, 0.0f, out), &side[0]);
	}
	roof.ridge_axis = 0;
	roof.edge = hut_z + 0.5f * FRAME_TIMBER;
	roof.walls_top = walls_top;
	roof.from = -hut_x - 0.4f;
	roof.to = hut_x + 0.4f;
	roof.rafter_count = 5;
	roof.rafter_from = -hut_x;
	roof.rafter_to = hut_x;
	roof.gable_at = hut_x;
	roof.board_rows = 7;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.35f;
	roof.pitch_degrees = 40.0f;
	gable_roof(making, &roof);
	// The ladder up to the deck's front, through the railing's opening
	add_ladder(making, 0.0f, deck_half_z + 1.4f, deck_half_z + 0.05f, deck_top);
	// A little boat on the ground beside: a bottom, sides, ends
	add_box(making, WRECK_MATERIAL_WOOD, 0.8f, 0.04f, 3.0f, 4.2f, 0.02f, 0.0f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.04f, 0.35f, 3.0f, 4.2f - 0.42f, 0.04f + 0.175f, 0.0f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.04f, 0.35f, 3.0f, 4.2f + 0.42f, 0.04f + 0.175f, 0.0f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.8f, 0.35f, 0.04f, 4.2f, 0.04f + 0.175f, 1.52f);
	add_box(making, WRECK_MATERIAL_WOOD, 0.8f, 0.35f, 0.04f, 4.2f, 0.04f + 0.175f, -1.52f);
}

// ---------------------------------------------------------------------------
// The woodshed

// An open shed: posts, a lean-to roof of boards on rafters from the low
// front to the high back, its back boarded; a stack of logs inside, a
// sawhorse with a log on it and a chopping block outside
static void make_woodshed(making_t *making)
{
	const float post_size = 0.15f;
	const float half_x = 2.0f;
	const float half_z = 1.2f;
	const float front_height = 2.0f;
	const float back_height = 2.6f;
	const float plate = 0.15f;
	float front_top = front_height + plate;
	float back_top = back_height + plate;
	float slope = (back_top - front_top) / (2.0f * half_z);   // rise for each meter back
	float length = SDL_sqrtf(1.0f + slope * slope);
	// Down the slope towards the front, and out of it (up)
	const float down_slope[3] = { 0.0f, -slope / length, 1.0f / length };
	const float out[3] = { 0.0f, 1.0f / length, slope / length };
	const float across[3] = { 1.0f, 0.0f, 0.0f };
	const float rafter_height = 0.14f;
	const float board_thickness = 0.025f;
	const float front_reach = 0.4f;    // past the front plate's middle
	const float back_reach = 0.3f;

	for (int post = 0; post < 6; post++)
	{
		float x = -half_x + (post % 3) * half_x;
		bool front = post < 3;
		float height = front ? front_height : back_height;

		add_box(making, WRECK_MATERIAL_WOOD, post_size, height, post_size, x, 0.5f * height, front ? half_z : -half_z);
	}
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, half_z), -half_x - 0.08f, half_x + 0.08f, front_height, plate, post_size);
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -half_z), -half_x - 0.08f, half_x + 0.08f, back_height, plate, post_size);
	// Rafters on the plates (their feet over the plates' middles), boards
	// across them
	for (int rafter = 0; rafter < 5; rafter++)
	{
		float x = -half_x + rafter * half_x * 0.5f;
		float from[3];
		float to[3];

		// (the foot line: through the front plate's top at its middle)
		for (int k = 0; k < 3; k++)
		{
			float base[3] = { x, front_top, half_z };
			float lift = 0.5f * rafter_height;

			from[k] = base[k] + down_slope[k] * front_reach * length + out[k] * lift;
			to[k] = base[k] - down_slope[k] * (2.0f * half_z + back_reach) * length + out[k] * lift;
		}
		add_beam(making, WRECK_MATERIAL_WOOD, from, to, rafter_height, 0.08f, across);
	}
	{
		float total = (front_reach + 2.0f * half_z + back_reach) * length;
		int rows = 10;
		float row_width = total / rows;

		for (int row = 0; row < rows; row++)
		{
			float along = -front_reach * length + (row + 0.5f) * row_width;
			float lift = rafter_height + 0.5f * board_thickness;
			float middle[3];

			for (int k = 0; k < 3; k++)
			{
				float base[3] = { 0.0f, front_top, half_z };

				middle[k] = base[k] - down_slope[k] * along + out[k] * lift;
			}
			{
				const float from[3] = { -half_x - 0.3f, middle[1], middle[2] };
				const float to[3] = { half_x + 0.3f, middle[1], middle[2] };

				add_beam(making, WRECK_MATERIAL_WOOD, from, to, board_thickness, row_width, down_slope);
			}
		}
	}
	// The back boarded: a rail between the posts, upright boards outside
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -half_z), -half_x + 0.08f, -0.08f, 1.2f, 0.12f, 0.1f);
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -half_z), 0.08f, half_x - 0.08f, 1.2f, 0.12f, 0.1f);
	for (int board = 0; board < 17; board++)
	{
		float width = (2.0f * half_x + post_size) / 17.0f;
		float x = -half_x - 0.5f * post_size + (board + 0.5f) * width;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -half_z - 0.5f * post_size - 0.0125f), x - 0.5f * width, x + 0.5f * width, 0.0f,
			back_height, 0.025f);
	}
	// A stack of logs inside, each layer in the grooves of the one under it
	for (int layer = 0; layer < 4; layer++)
	{
		for (int log = 0; log < 8 - layer; log++)
		{
			const float radius = 0.1f;
			float x = -1.7f + (log + 0.5f * layer) * 2.0f * radius;
			float y = radius + layer * radius * SDL_sqrtf(3.0f);

			add_log(making, 2, -0.9f, 0.3f, radius, x, y);
		}
	}
	// A sawhorse outside, a log on it
	{
		const float x0 = 2.9f;
		const float x1 = 3.9f;
		const float z = 2.2f;
		const float top = 0.75f;

		add_box(making, WRECK_MATERIAL_WOOD, x1 - x0 + 0.2f, 0.1f, 0.1f, 0.5f * (x0 + x1), top - 0.05f, z);
		for (int leg = 0; leg < 4; leg++)
		{
			float x = (leg % 2) != 0 ? x1 : x0;
			float side = leg >= 2 ? 1.0f : -1.0f;
			const float from[3] = { x, top - 0.1f, z + side * 0.05f };
			const float to[3] = { x, 0.0f, z + side * 0.35f };
			const float leg_side[3] = { 1.0f, 0.0f, 0.0f };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.06f, 0.06f, leg_side);
		}
		add_log(making, 0, x0 - 0.3f, x1 + 0.3f, 0.12f, z, top + 0.12f);
	}
	add_chopping_block(making, 2.6f, 0.6f);
}

// ---------------------------------------------------------------------------
// The post mill

// A wooden windmill whose whole body stands on one post: a trestle (two
// cross-trees on the ground, quarter bars up to the post), a crown tree on
// the post's top, the body's floor on it, its board-clad walls (a door at
// the back, the ladder up to it), a board roof (its gables open: the
// windshaft lies on the front and back plates), four sails
static void make_post_mill(making_t *making)
{
	const float cross_half = 2.2f;
	const float cross_size = 0.25f;
	const float post_radius = 0.25f;
	const float post_top = 4.5f;
	const float crown = 0.25f;
	float joists_bottom = post_top + crown;
	float floor_top = joists_bottom + 0.2f + 0.03f;
	const float line_x = 1.2f;         // the body's frame
	const float line_z = 1.5f;
	float sill_top = floor_top + FRAME_TIMBER;
	float plate_bottom = sill_top + 2.2f;
	float walls_top = plate_bottom + FRAME_TIMBER;
	const opening_t back[1] = { { -0.4f, 0.4f, sill_top, sill_top + 1.9f } };
	const opening_t side[1] = { { -0.9f, -0.4f, sill_top + 1.2f, sill_top + 1.7f } };
	const float shaft_radius = 0.15f;
	float shaft_y = walls_top + shaft_radius;
	const float shaft_front = 2.4f;
	int body_first;
	gable_roof_t roof = { 0 };

	// The trestle
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, 0.0f), -cross_half, cross_half, 0.0f, cross_size, cross_size);
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, 0.0f), -cross_half, -0.5f * cross_size, 0.0f, cross_size, cross_size);
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, 0.0f), 0.5f * cross_size, cross_half, 0.0f, cross_size, cross_size);
	add_upright_log(making, 0.0f, 0.0f, cross_size, post_top, post_radius);
	for (int bar = 0; bar < 4; bar++)
	{
		float way_x = bar == 0 ? 1.0f : (bar == 1 ? -1.0f : 0.0f);
		float way_z = bar == 2 ? 1.0f : (bar == 3 ? -1.0f : 0.0f);
		const float side_way[3] = { way_z, 0.0f, -way_x };
		const float from[3] = { way_x * (cross_half - 0.3f), cross_size, way_z * (cross_half - 0.3f) };
		const float to[3] = { way_x * (post_radius + 0.08f), 2.4f, way_z * (post_radius + 0.08f) };

		add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.16f, 0.16f, side_way);
	}
	// The crown tree on the post (wide), cheeks round the post's top under
	// it, a little clear of it (linked to it they took the body's weight
	// sideways and broke; clear, they stop the body tipping off), the
	// body's floor on it
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, 0.0f), -line_x - 0.2f, line_x + 0.2f, post_top, crown, 0.9f);
	for (int cheek = 0; cheek < 4; cheek++)
	{
		float away = post_radius + 0.02f + 0.075f;
		float x = cheek == 0 ? away : (cheek == 1 ? -away : 0.0f);
		float z = cheek == 2 ? away : (cheek == 3 ? -away : 0.0f);

		add_box(making, WRECK_MATERIAL_WOOD, 0.15f, 0.6f, 0.15f, x, post_top - 0.3f, z);
	}
	body_first = making->draft->count;
	for (int joist = 0; joist < 3; joist++)
	{
		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -line_x + joist * line_x), -line_z - 0.1f, line_z + 0.1f, joists_bottom, 0.2f, 0.15f);
	}
	for (int board = 0; board < 14; board++)
	{
		float width = 2.0f * (line_z + 0.1f) / 14.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, -line_z - 0.1f + (board + 0.5f) * width), -line_x - 0.1f, line_x + 0.1f,
			joists_bottom + 0.2f, 0.03f, width);
	}
	// The body
	frame_rings(making, line_x, line_z, floor_top, plate_bottom);
	board_clad_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, -line_x, line_x, sill_top, plate_bottom, floor_top, walls_top - 0.03f, 2, true, NULL,
		0);
	board_clad_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, -line_x, line_x, sill_top, plate_bottom, floor_top, walls_top - 0.03f, 2, true, back, 1);
	board_clad_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, floor_top, walls_top - 0.03f, 2, false, side,
		1);
	board_clad_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, floor_top, walls_top - 0.03f, 2, false, side, 1);
	board_leaf(making, straight_wall(0, -line_z), 0.0f, 1.0f, back[0].from + 0.02f, back[0].to - 0.02f, sill_top, back[0].top - 0.02f);
	// The windshaft on the front and back plates, out through the front;
	// the roof over it
	add_log(making, 2, -line_z - 0.3f, shaft_front, shaft_radius, 0.0f, shaft_y);
	roof.ridge_axis = 2;
	roof.edge = line_x + 0.5f * FRAME_TIMBER;
	roof.walls_top = walls_top;
	roof.from = -line_z - 0.3f;
	roof.to = line_z + 0.3f;
	roof.rafter_count = 3;
	roof.rafter_from = -line_z;
	roof.rafter_to = line_z;
	roof.gable_at = 0.0f;
	roof.board_rows = 6;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.25f;
	roof.pitch_degrees = 40.0f;
	gable_roof(making, &roof);
	add_sails(making, shaft_y, shaft_front, 0.4f, 0.3f, 3.8f, 0.06f, 2.6f, 0.6f);
	// The ladder from the ground up to the door at the back
	add_ladder(making, 0.0f, -line_z - 0.5f * FRAME_TIMBER - 3.0f, -line_z - 0.5f * FRAME_TIMBER - 0.06f, floor_top);
	// (the body a little back on the crown tree: its weight over the post
	// with the sails')
	move_pieces(making, body_first, 0.0f, -0.25f);
}

// ---------------------------------------------------------------------------
// The longhouse

// A Viking longhouse: a long board-clad frame on a stone plinth, low
// walls, a door in the front and one in an end, a steep board roof coming
// down low, crossed boards over the ridge's ends, a stone hearth and
// benches along the walls inside
static void make_longhouse(making_t *making);

// The longhouse plastered over, outside and in, its roof tiled
static void make_plastered_longhouse(making_t *making)
{
	making->plastered = true;
	make_longhouse(making);
}

static void make_longhouse(making_t *making)
{
	const float line_x = 7.0f;
	const float line_z = 2.8f;
	const float plinth = 0.3f;
	float sill_top = plinth + FRAME_TIMBER;
	float plate_bottom = sill_top + 2.8f;
	float walls_top = plate_bottom + FRAME_TIMBER;
	float clad_top = walls_top - 0.03f;
	const float pitch_degrees = 50.0f;
	float tangent = SDL_tanf(pitch_degrees * SDL_PI_F / 180.0f);
	float edge = line_z + 0.5f * FRAME_TIMBER;
	float ridge;
	// The openings: a door in the front and one in the east end (a leaf of
	// the atlas' 1 by 2: 1.04 by 2.08 m, not stretched), windows a light of
	// it each (0.6 by 1.2 m, their sills 0.9 m up), in the bays between the
	// posts: two in the front, four in the back, two in the west end
	float door_top = sill_top + 2.1f;
	float window_bottom = sill_top + 0.9f;
	float window_top = window_bottom + 1.2f;
	const opening_t front[3] = { { -0.54f, 0.54f, sill_top, door_top }, { -4.3f, -3.7f, window_bottom, window_top },
		{ 3.7f, 4.3f, window_bottom, window_top } };
	const opening_t back[4] = { { -6.3f, -5.7f, window_bottom, window_top }, { -2.3f, -1.7f, window_bottom, window_top },
		{ 1.7f, 2.3f, window_bottom, window_top }, { 5.7f, 6.3f, window_bottom, window_top } };
	const opening_t west[2] = { { -2.17f, -1.57f, window_bottom, window_top }, { 1.57f, 2.17f, window_bottom, window_top } };
	const opening_t end_door[1] = { { -0.54f, 0.54f, sill_top, door_top } };
	gable_roof_t roof = { 0 };

	stone_plinth(making, line_x, line_z, 0.3f, plinth, 1);
	frame_rings(making, line_x, line_z, plinth, plate_bottom);
	board_clad_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, clad_top, 7, true, front, 3);
	board_clad_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, clad_top, 7, true, back, 4);
	board_clad_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, clad_top, 3, false, west, 2);
	board_clad_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, clad_top, 3, false, end_door, 1);
	// The doors' leaves: one each, its picture the atlas' (clear of the
	// opening as a pane is)
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, line_z), front[0].from + PANE_GAP, front[0].to - PANE_GAP, sill_top,
		door_top - sill_top - PANE_GAP, 0.05f);
	set_detail(making, DETAIL_DOOR_STRAPS);
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, line_x), end_door[0].from + PANE_GAP, end_door[0].to - PANE_GAP, sill_top,
		door_top - sill_top - PANE_GAP, 0.05f);
	set_detail(making, DETAIL_DOOR_STUDDED);
	// The windows: a sill between the posts either side, the glass on it
	// (the atlas' leaded light)
	{
		const struct
		{
			wall_line_t line;
			const opening_t *openings;
			int count;
			float post_spacing;
			float first_post;
		} walls[3] = {
			{ straight_wall(0, line_z), front + 1, 2, 2.0f, -line_x },
			{ straight_wall(0, -line_z), back, 4, 2.0f, -line_x },
			{ straight_wall(2, -line_x), west, 2, 2.0f * line_z / 3.0f, -line_z },
		};

		for (int w = 0; w < 3; w++)
		{
			for (int o = 0; o < walls[w].count; o++)
			{
				const opening_t *opening = &walls[w].openings[o];
				float middle = 0.5f * (opening->from + opening->to);
				float bay = SDL_floorf((middle - walls[w].first_post) / walls[w].post_spacing);
				float left = walls[w].first_post + bay * walls[w].post_spacing + 0.5f * FRAME_TIMBER;
				float right = left + walls[w].post_spacing - FRAME_TIMBER;

				add_wall_box(making, WRECK_MATERIAL_WOOD, walls[w].line, left, right, opening->bottom - 0.15f, 0.15f, 0.15f);
				add_pane(making, walls[w].line, opening);
				set_detail(making, DETAIL_WINDOW_LEADED_SQUARE);
			}
		}
	}
	if (making->plastered)
	{
		// Plaster: outside over the boards (the long walls' past the
		// corners, over the ends'), inside over the frame
		float outside = 0.5f * FRAME_TIMBER + CLAD_THICKNESS;
		float inside = 0.5f * FRAME_TIMBER;
		float long_reach = line_x + outside + 0.0125f;
		float end_reach = line_z + outside;

		plaster_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, outside, -long_reach, long_reach, plinth, clad_top, front, 3);
		plaster_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, outside, -long_reach, long_reach, plinth, clad_top, back, 4);
		plaster_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, outside, -end_reach, end_reach, plinth, clad_top, west, 2);
		plaster_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, outside, -end_reach, end_reach, plinth, clad_top, end_door, 1);
		plaster_wall(making, straight_wall(0, line_z), 0.0f, -1.0f, inside, -line_x + inside, line_x - inside, plinth, walls_top, front, 3);
		plaster_wall(making, straight_wall(0, -line_z), 0.0f, 1.0f, inside, -line_x + inside, line_x - inside, plinth, walls_top, back, 4);
		plaster_wall(making, straight_wall(2, -line_x), 1.0f, 0.0f, inside, -line_z + inside, line_z - inside, plinth, walls_top, west, 2);
		plaster_wall(making, straight_wall(2, line_x), -1.0f, 0.0f, inside, -line_z + inside, line_z - inside, plinth, walls_top, end_door, 1);
	}
	roof.ridge_axis = 0;
	roof.edge = edge;
	roof.walls_top = walls_top;
	// (boards in two, meeting over the middle rafter: fifteen-meter ones
	// cracked bending)
	roof.from = -line_x;
	roof.to = line_x;
	roof.rafter_count = 15;
	roof.rafter_from = -line_x;
	roof.rafter_to = line_x;
	roof.gable_at = line_x;
	roof.board_rows = 16;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 2;
	roof.overhang = 0.6f;
	roof.pitch_degrees = pitch_degrees;
	// (plastered: tiled too)
	roof.tile_slopes = making->plastered;
	ridge = gable_roof(making, &roof);
	// Crossed boards over each end of the ridge, against the end rafters
	for (int end = -1; end <= 1; end += 2)
	{
		float x = end * (line_x + 0.04f + 0.025f);
		const float out[3] = { (float)end, 0.0f, 0.0f };

		for (int board = -1; board <= 1; board += 2)
		{
			// (from low on one slope up past the ridge over the other)
			const float from[3] = { x, ridge - 0.5f * tangent, board * 0.5f };
			const float to[3] = { x, ridge + 0.7f, -board * 0.55f };

			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.18f, 0.05f, out);
		}
	}
	// The hearth: a ring of stones in the middle
	for (int stone = 0; stone < 8; stone++)
	{
		float angle = stone * 2.0f * SDL_PI_F / 8.0f;
		wall_line_t line;

		line.yaw = angle;
		line.x = 0.6f * SDL_sinf(angle);
		line.z = 0.6f * SDL_cosf(angle);
		add_wall_box(making, WRECK_MATERIAL_BRICK, line, -0.2f, 0.2f, 0.0f, 0.25f, 0.2f);
	}
	// Benches along the long walls inside: a board on two blocks, four a side
	for (int side = -1; side <= 1; side += 2)
	{
		float z = side * (line_z - 0.5f * FRAME_TIMBER - 0.4f);

		for (int bench = 0; bench < 4; bench++)
		{
			float x = -5.1f + bench * 3.4f;

			add_box(making, WRECK_MATERIAL_WOOD, 0.15f, 0.4f, 0.4f, x - 1.2f, 0.2f, z);
			add_box(making, WRECK_MATERIAL_WOOD, 0.15f, 0.4f, 0.4f, x + 1.2f, 0.2f, z);
			add_box(making, WRECK_MATERIAL_WOOD, 3.0f, 0.06f, 0.45f, x, 0.43f, z);
		}
	}
}

// ---------------------------------------------------------------------------
// The covered bridge

// A stone pier: small blocks, two along x and four across in each course,
// odd courses' joints across half a block on (big blocks bore more than a
// stone is let bear, counting what is on them and what holds them up, and
// were crushed)
static void stone_pier(making_t *making, float middle_x, float length_x, float width_z, float height, int courses)
{
	float course_height = height / courses;
	float block = width_z / 4.0f;

	for (int course = 0; course < courses; course++)
	{
		float bottom = course * course_height;
		bool odd = (course % 2) != 0;

		for (int along = 0; along < 2; along++)
		{
			float x = middle_x + (along - 0.5f) * 0.5f * length_x;
			float start = -0.5f * width_z;

			while (start < 0.5f * width_z - 0.01f)
			{
				float length = odd && start == -0.5f * width_z ? 0.5f * block : block;
				float to = SDL_min(start + length, 0.5f * width_z);

				add_box(making, WRECK_MATERIAL_BRICK, 0.5f * length_x, course_height, to - start, x, bottom + 0.5f * course_height, 0.5f * (start + to));
				start = to;
			}
		}
	}
}

// A covered timber bridge: stone abutments and a pier in the middle, a
// long beam each side across them all, a truss on each beam (posts, top
// chords, diagonals on the outer side) holding the roof up, the deck's
// planks across between the beams, ties across the top chords, a board
// roof on them; stone steps up at both ends. (A truss alone cannot bear
// the bridge here: links hold little pulled, and a truss's bottom chord is
// pulled hard; the beams bear it bending.)
static void make_bridge(making_t *making)
{
	const float half_span = 8.0f;      // the end posts, over the abutments
	const float abutment_height = 1.5f;  // (twice as high, the bottom courses of small blocks gave way)
	const float abutment_length = 2.0f;
	const float truss_z = 1.75f;       // the trusses' planes
	const float chord = 0.25f;
	const float beam_depth = 0.45f;
	const float post_size = 0.2f;
	const float truss_height = 2.6f;   // between the beam and the top chord
	float deck_bottom = abutment_height + beam_depth;
	float top_chord_bottom = deck_bottom + truss_height;
	float walls_top = top_chord_bottom + chord;
	const int panels = 8;
	float panel = 2.0f * half_span / panels;
	gable_roof_t roof = { 0 };

	// The abutments and the pier
	for (int end = -1; end <= 1; end += 2)
	{
		stone_pier(making, end * (half_span - 0.5f * abutment_length + 0.3f), abutment_length, 2.0f * truss_z + 0.6f, abutment_height, 3);
	}
	stone_pier(making, 0.0f, 1.0f, 2.0f * truss_z + 0.6f, abutment_height, 3);
	// The trusses
	for (int side = -1; side <= 1; side += 2)
	{
		wall_line_t line = straight_wall(0, side * truss_z);
		const float out[3] = { 0.0f, 0.0f, (float)side };
		float out_z = side * (truss_z + 0.5f * chord + 0.03f);

		// The beam, whole; the top chord in four lengths joined over posts
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, -half_span - 0.3f, half_span + 0.3f, abutment_height, beam_depth, chord);
		for (int length = 0; length < 4; length++)
		{
			float from = length == 0 ? -half_span - 0.3f : -half_span + length * 4.0f;
			float to = length == 3 ? half_span + 0.3f : -half_span + (length + 1) * 4.0f;

			add_wall_box(making, WRECK_MATERIAL_WOOD, line, from, to, top_chord_bottom, chord, chord);
		}
		for (int post = 0; post <= panels; post++)
		{
			float x = -half_span + post * panel;

			add_wall_box(making, WRECK_MATERIAL_WOOD, line, x - 0.5f * post_size, x + 0.5f * post_size, deck_bottom, truss_height, post_size);
			// (a diagonal in each panel, on the outer side, sloping down
			// towards the middle)
			if (post < panels)
			{
				float next = x + panel;
				bool left_half = post < panels / 2;
				const float from[3] = { left_half ? x : next, top_chord_bottom - 0.05f, out_z };
				const float to[3] = { left_half ? next : x, deck_bottom + 0.05f, out_z };

				add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.18f, 0.06f, out);
			}
		}
	}
	// The deck: planks across, resting on the bottom chords' inner edges
	for (int plank = 0; plank < 64; plank++)
	{
		float width = 2.0f * half_span / 64.0f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, -half_span + (plank + 0.5f) * width), -truss_z + 0.5f * chord - 0.02f,
			truss_z - 0.5f * chord + 0.02f, deck_bottom, 0.04f, width);
	}
	// Ties across the top chords, the roof on the chords' outer edges
	for (int tie = 0; tie <= panels; tie++)
	{
		float x = -half_span + tie * panel + (tie == panels ? -0.15f : 0.15f);

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, x), -truss_z - 0.5f * chord, truss_z + 0.5f * chord, walls_top, 0.15f, 0.12f);
	}
	roof.ridge_axis = 0;
	roof.edge = truss_z + 0.5f * chord;
	roof.walls_top = walls_top + 0.15f;
	roof.from = -half_span - 0.4f;
	roof.to = half_span + 0.4f;
	roof.rafter_count = 9;
	roof.rafter_from = -half_span + 0.15f;
	roof.rafter_to = half_span - 0.15f;
	roof.gable_at = 0.0f;
	roof.board_rows = 7;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 2;
	roof.overhang = 0.35f;
	roof.pitch_degrees = 30.0f;
	gable_roof(making, &roof);
	// Stone steps up to each end: blocks from the ground
	for (int end = -1; end <= 1; end += 2)
	{
		const int steps = 13;
		const float tread = 0.3f;
		float deck_top = deck_bottom + 0.04f;
		float rise = deck_top / (steps + 1);
		float start = half_span + 0.5f * abutment_length + 0.3f;

		for (int step = 0; step < steps; step++)
		{
			float top = deck_top - (step + 1) * rise;

			add_box(making, WRECK_MATERIAL_BRICK, tread, top, 2.0f * truss_z - 0.4f, end * (start + (step + 0.5f) * tread), 0.5f * top, 0.0f);
		}
	}
}

// ---------------------------------------------------------------------------
// The glass skyscraper

// Twelve storeys built as such towers are: concrete columns (of stone:
// there is no concrete) on a 4 x 4 grid three meters apart, each
// storey's slab of concrete in nine panels meeting over the columns and
// joined to each other, a glass curtain wall on the slabs' edges; on the
// roof a parapet, a lift's motor room and a mast
static void make_skyscraper(making_t *making)
{
	const int storeys = 12;
	const float storey = 3.0f;
	const float slab = 0.2f;
	const float column = 0.4f;
	const float grid[4] = { -4.5f, -1.5f, 1.5f, 4.5f };
	const float half = 4.8f;           // the slabs' edge, a little past the outer columns
	// (the panels' edges, each way: over the inner columns, and the slab's)
	const float edges[4] = { -half, -1.5f, 1.5f, half };
	float top = storeys * storey;

	making->pane_thickness = 0.012f;
	for (int level = 0; level < storeys; level++)
	{
		float floor = level * storey;
		float slab_bottom = floor + storey - slab;

		for (int c = 0; c < 16; c++)
		{
			add_box(making, WRECK_MATERIAL_BRICK, column, slab_bottom - floor, column, grid[c % 4], 0.5f * (floor + slab_bottom), grid[c / 4]);
		}
		for (int panel = 0; panel < 9; panel++)
		{
			int i = panel % 3;
			int j = panel / 3;

			add_box(making, WRECK_MATERIAL_BRICK, edges[i + 1] - edges[i], slab, edges[j + 1] - edges[j], 0.5f * (edges[i] + edges[i + 1]),
				slab_bottom + 0.5f * slab, 0.5f * (edges[j] + edges[j + 1]));
		}
		// The curtain wall: a pane a bay on the slab under it (the ground
		// for the first storey), on its edge; the sides' short of the
		// corners
		for (int side = 0; side < 4; side++)
		{
			bool along_x = side < 2;
			float sign = (side % 2) == 0 ? 1.0f : -1.0f;
			wall_line_t line = straight_wall(along_x ? 0 : 2, sign * (half - 0.01f));
			float bottom = level == 0 ? 0.0f : floor;
			float inset = along_x ? 0.0f : 0.03f;

			for (int pane = 0; pane < 3; pane++)
			{
				const opening_t opening = { edges[pane] + (pane == 0 ? inset : 0.0f), edges[pane + 1] - (pane == 2 ? inset : 0.0f), bottom, slab_bottom };

				add_pane(making, line, &opening);
			}
		}
	}
	// The roof: a low parapet round the edge, the lift's motor room over
	// the middle (four walls and a lid), a mast on it
	{
		const float parapet = 0.9f;
		const float wall = 0.25f;

		for (int side = -1; side <= 1; side += 2)
		{
			add_wall_box(making, WRECK_MATERIAL_BRICK, straight_wall(0, side * (half - 0.5f * wall)), -half, half, top, parapet, wall);
			add_wall_box(making, WRECK_MATERIAL_BRICK, straight_wall(2, side * (half - 0.5f * wall)), -half + wall, half - wall, top, parapet, wall);
			add_wall_box(making, WRECK_MATERIAL_BRICK, straight_wall(0, side * 1.25f), -1.5f, 1.5f, top, 2.5f, wall);
			add_wall_box(making, WRECK_MATERIAL_BRICK, straight_wall(2, side * 1.25f), -1.0f, 1.0f, top, 2.5f, wall);
		}
		add_box(making, WRECK_MATERIAL_BRICK, 3.2f, 0.15f, 3.2f, 0.0f, top + 2.5f + 0.075f, 0.0f);
		add_upright_log(making, 0.0f, 0.0f, top + 2.65f, top + 10.65f, 0.1f);
	}
	making->pane_thickness = 0.02f;
}

// ---------------------------------------------------------------------------
// A test for the core's support pass (not a building to keep)

// The skyscraper's first shape, kept to show the support pass going
// wrong: ten storeys of stone columns on a 3 x 3 grid (at -3.6, 0, 3.6),
// each storey's slab in four quarters of 4 x 4 x 0.12 m meeting over the
// middle column, glass panes on the slabs' edges. The first support pass
// is right (the middle column at about 1.5 MPa, 59 kN a link); the next,
// a frame later with nothing broken between, puts about 540 kN on each
// of the middle column's links (most of the building) and next to
// nothing on the corners', and the middle column is crushed
static void make_test_quarters(making_t *making)
{
	const int storeys = 10;
	const float storey = 3.0f;
	const float slab = 0.12f;
	const float half = 4.0f;
	const float column = 0.4f;
	const float grid[3] = { -3.6f, 0.0f, 3.6f };
	float pane_width = 2.0f * (half - 0.02f) / 4.0f;

	for (int level = 0; level < storeys; level++)
	{
		float floor = level * storey;
		float slab_bottom = floor + storey - slab;

		for (int c = 0; c < 9; c++)
		{
			add_box(making, WRECK_MATERIAL_BRICK, column, slab_bottom - floor, column, grid[c % 3], 0.5f * (floor + slab_bottom), grid[c / 3]);
		}
		for (int quarter = 0; quarter < 4; quarter++)
		{
			float x = (quarter % 2) != 0 ? 0.5f * half : -0.5f * half;
			float z = quarter >= 2 ? 0.5f * half : -0.5f * half;

			add_box(making, WRECK_MATERIAL_BRICK, half, slab, half, x, slab_bottom + 0.5f * slab, z);
		}
		for (int side = 0; side < 4; side++)
		{
			bool along_x = side < 2;
			float sign = (side % 2) == 0 ? 1.0f : -1.0f;
			wall_line_t line = straight_wall(along_x ? 0 : 2, sign * (half - 0.01f));
			float bottom = level == 0 ? 0.0f : floor;
			float inset = along_x ? 0.0f : 0.03f;

			for (int pane = 0; pane < 4; pane++)
			{
				float from = -(half - 0.02f) + pane * pane_width;
				const opening_t opening = { from + (pane == 0 ? inset : 0.0f), from + pane_width - (pane == 3 ? inset : 0.0f), bottom, slab_bottom };

				add_pane(making, line, &opening);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// The plaster test: a cube of beams, plastered

// A three meter cube: walls of square beams laid one on another (crossing
// at the corners in turn, as logs do), joists across the top; plaster
// boards over each wall outside and in, and under the joists
static void make_plaster_cube(making_t *making)
{
	const float side = 3.0f;
	const float beam = 0.15f;
	const int rows = 20;
	const float height = beam * (float)rows;
	const float board = 0.0125f;
	const float half = 0.5f * side;
	// (each side's face, turned so that its own z looks out: +z, +x, -z, -x)
	const float faces[4][4] = {
		{ 0.0f, 0.0f, 0.0f, 1.0f },
		{ 0.0f, 0.70710678f, 0.0f, 0.70710678f },
		{ 0.0f, 1.0f, 0.0f, 0.0f },
		{ 0.0f, -0.70710678f, 0.0f, 0.70710678f },
	};
	const float outward[4][2] = { { 0.0f, 1.0f }, { 1.0f, 0.0f }, { 0.0f, -1.0f }, { -1.0f, 0.0f } };
	const float down[4] = { 0.70710678f, 0.0f, 0.0f, 0.70710678f };

	// The walls: in even rows the two along x run the whole side and the
	// two along z between them, in odd rows the other way round
	for (int row = 0; row < rows; row++)
	{
		float y = (0.5f + (float)row) * beam;
		bool x_long = (row % 2) == 0;
		float x_length = x_long ? side : side - 2.0f * beam;
		float z_length = x_long ? side - 2.0f * beam : side;

		add_box(making, WRECK_MATERIAL_WOOD, x_length, beam, beam, 0.0f, y, half - 0.5f * beam);
		add_box(making, WRECK_MATERIAL_WOOD, x_length, beam, beam, 0.0f, y, -half + 0.5f * beam);
		add_box(making, WRECK_MATERIAL_WOOD, beam, beam, z_length, half - 0.5f * beam, y, 0.0f);
		add_box(making, WRECK_MATERIAL_WOOD, beam, beam, z_length, -half + 0.5f * beam, y, 0.0f);
	}
	// Joists across the top, on the walls
	for (int i = 1; i < 5; i++)
	{
		float x = -half + side * (float)i / 5.0f;

		add_box(making, WRECK_MATERIAL_WOOD, 0.1f, beam, side, x, height + 0.5f * beam, 0.0f);
	}
	// Plaster over each wall, outside and in; a ceiling under the joists
	for (int f = 0; f < 4; f++)
	{
		float outside = half + 0.5f * board;
		float inside = half - beam - 0.5f * board;

		add_plaster(making, outward[f][0] * outside, 0.5f * height, outward[f][1] * outside, faces[f], half, 0.5f * height, board);
		add_plaster(making, outward[f][0] * inside, 0.5f * height, outward[f][1] * inside, faces[(f + 2) % 4], half - beam, 0.5f * height, board);
	}
	add_plaster(making, 0.0f, height - 0.5f * board, 0.0f, down, half - beam, half - beam, board);
}

// A roof to try tiles on: four posts, plates and tie beams on them, a
// gable roof of boards on rafters, beaver tail tiles over the boards
static void make_tile_test(making_t *making)
{
	const float half_x = 2.5f;
	const float half_z = 2.0f;
	const float post = 0.2f;
	const float height = 2.4f;
	gable_roof_t roof = { 0 };

	for (int i = -1; i <= 1; i += 2)
	{
		for (int j = -1; j <= 1; j += 2)
		{
			add_box(making, WRECK_MATERIAL_WOOD, post, height, post, (float)i * (half_x - 0.5f * post), 0.5f * height, (float)j * (half_z - 0.5f * post));
		}
	}
	for (int j = -1; j <= 1; j += 2)
	{
		add_box(making, WRECK_MATERIAL_WOOD, 2.0f * half_x, post, post, 0.0f, height + 0.5f * post, (float)j * (half_z - 0.5f * post));
	}
	for (int i = -1; i <= 1; i += 2)
	{
		add_box(making, WRECK_MATERIAL_WOOD, post, post, 2.0f * half_z - 2.0f * post, (float)i * (half_x - 0.5f * post), height + 0.5f * post, 0.0f);
	}
	SDL_zero(roof);
	roof.ridge_axis = 0;
	roof.edge = half_z - 0.5f * post;
	roof.walls_top = height + post;
	roof.from = -half_x - 0.3f;
	roof.to = half_x + 0.3f;
	roof.rafter_count = 9;
	roof.rafter_from = -half_x + 0.5f * post;
	roof.rafter_to = half_x - 0.5f * post;
	roof.gable_at = 0.0f;
	roof.board_rows = 8;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 1;
	roof.overhang = 0.4f;
	roof.pitch_degrees = 45.0f;
	roof.tile_slopes = true;
	gable_roof(making, &roof);
}

// ---------------------------------------------------------------------------
// The plastered inn

// Its measures (meters; x along its front, z out of its front, y up). Its
// boards all CLAD_WIDTH: the front's and back's from corner post to corner
// post and past the sides' boards ((2 INN2_LINE_X + 0.25) / 0.25 whole),
// the sides' between the corner posts' middles less their halves ((2
// INN2_LINE_Z + 0.2) / 0.25 whole); its openings on their edges
#define INN2_LINE_X 6.0f               // the frame's lines: the long walls' posts' middles
#define INN2_LINE_Z 4.525f
#define INN2_PLINTH 0.4f               // the stone floor's top
#define INN2_STOREY 2.6f               // the ground floor's posts (the upper's INN2_UPPER_STOREY)
#define INN2_UPPER_STOREY 2.4f
#define INN2_JOIST 0.2f                // the upper floor's joists' depth
#define INN2_PLANK 0.04f               // its planks' thickness (CLAD_WIDTH wide)
#define INN2_JOISTS 20                 // the upper floor's joists' spaces along it (0.6 m)
#define INN2_TRIMMER_JOIST 12          // the whole joist on the stairwell's west side (x = 1.2)
#define INN2_STAIRWELL_X 1.26f         // that joist's east face: the stairwell's west edge
#define INN2_STAIRWELL_END_JOIST 17    // the whole one on its east side (x = 4.2: headroom over the stairs' foot)
#define INN2_STAIRWELL_END_X 4.14f     // that joist's west face: the stairwell's east edge
#define INN2_HEADER_Z -3.25f           // the stairwell header's middle (the well from it to the back wall)
#define INN2_STAIRS_Z -3.8f            // the stairs' middle (along the back wall)
#define INN2_PLANK_ROWS 37             // the upper floor's plank rows across it ((2 INN2_LINE_Z + 0.2) / CLAD_WIDTH)

// Where a wall's posts stand, as board_clad_wall puts them: the bays' ends
// (but those inside a door's reach) and a door's either side; sorted
static int wall_posts(float from, float to, int bays, float sill_top, const opening_t *openings, int count, float posts[16])
{
	int post_count = 0;
	float spacing = (to - from) / bays;

	for (int bay = 0; bay <= bays && post_count < 16; bay++)
	{
		float at = from + bay * spacing;
		bool in_door = false;

		for (int o = 0; o < count; o++)
		{
			if (openings[o].bottom <= sill_top + 0.01f && at > openings[o].from - 0.5f * FRAME_TIMBER - DOOR_POST_REACH
				&& at < openings[o].to + 0.5f * FRAME_TIMBER + DOOR_POST_REACH)
			{
				in_door = true;
			}
		}
		if (!in_door)
		{
			posts[post_count++] = at;
		}
	}
	for (int o = 0; o < count && post_count < 15; o++)
	{
		if (openings[o].bottom <= sill_top + 0.01f)
		{
			posts[post_count++] = openings[o].from - 0.5f * FRAME_TIMBER;
			posts[post_count++] = openings[o].to + 0.5f * FRAME_TIMBER;
		}
	}
	for (int i = 1; i < post_count; i++)
	{
		for (int j = i; j > 0 && posts[j] < posts[j - 1]; j--)
		{
			float swap = posts[j];

			posts[j] = posts[j - 1];
			posts[j - 1] = swap;
		}
	}
	return post_count;
}

// A frame wall's windows: a sill between the posts either side of each
// (under the opening), the glass on it, the atlas' four-pane light
static void inn2_windows(making_t *making, wall_line_t line, float from, float to, int bays, float sill_top, const opening_t *openings, int count)
{
	float posts[16];
	int post_count = wall_posts(from, to, bays, sill_top, openings, count, posts);

	for (int o = 0; o < count; o++)
	{
		float middle = 0.5f * (openings[o].from + openings[o].to);
		float left = from;
		float right = to;

		if (openings[o].bottom <= sill_top + 0.01f)
		{
			continue;
		}
		for (int p = 0; p < post_count; p++)
		{
			if (posts[p] < middle)
			{
				left = posts[p];
			}
			else if (right == to || posts[p] < right)
			{
				right = SDL_min(right, posts[p]);
			}
		}
		// (as deep as the frame: the boards under the window nailed to it)
		add_wall_box(making, WRECK_MATERIAL_WOOD, line, left + 0.5f * FRAME_TIMBER, right - 0.5f * FRAME_TIMBER, openings[o].bottom - 0.15f, 0.15f,
			FRAME_TIMBER);
		add_pane(making, line, &openings[o]);
		set_detail(making, DETAIL_WINDOW_FOUR_PANE);
	}
}

// A two-storey timber frame inn, plastered (ochre) outside and in, on a
// stone floor: the taproom below (a counter, barrels, two tables with
// benches, the stairs up along the back wall through the floor), rooms
// above on joists over a girder on three posts; a tiled roof, the stone
// chimney up its east gable, the sign hung from the front, a step to the
// door
static void make_plastered_inn(making_t *making)
{
	const float line_x = INN2_LINE_X;
	const float line_z = INN2_LINE_Z;
	const float plinth = INN2_PLINTH;
	// The ground floor: its sills on the stone, its plates under the joists
	float sill_top = plinth + FRAME_TIMBER;
	float plate_bottom = sill_top + INN2_STOREY;
	float plate_top = plate_bottom + FRAME_TIMBER;
	// The upper floor: its joists on the plates, its planks on them out to
	// the frame's outside, its sills on the planks over the joists' ends
	float joist_top = plate_top + INN2_JOIST;
	float floor_top = joist_top + INN2_PLANK;
	float upper_sill_top = floor_top + FRAME_TIMBER;
	float upper_plate_bottom = upper_sill_top + INN2_UPPER_STOREY;
	float walls_top = upper_plate_bottom + FRAME_TIMBER;
	// The openings: the door (1.25 by 2.5: the atlas' leaf, not stretched),
	// windows three boards wide and twice as high (the atlas' light), each
	// in a bay
	float door_top = sill_top + 2.5f;
	float window_bottom = sill_top + 0.8f;
	float upper_window_bottom = upper_sill_top + 0.7f;
	const opening_t front[5] = { { -0.625f, 0.625f, sill_top, door_top }, { -4.875f, -4.125f, window_bottom, window_bottom + 1.5f },
		{ -1.875f, -1.125f, window_bottom, window_bottom + 1.5f }, { 1.125f, 1.875f, window_bottom, window_bottom + 1.5f },
		{ 4.125f, 4.875f, window_bottom, window_bottom + 1.5f } };
	const opening_t upper_front[4] = { { -4.875f, -4.125f, upper_window_bottom, upper_window_bottom + 1.5f },
		{ -1.875f, -1.125f, upper_window_bottom, upper_window_bottom + 1.5f }, { 1.125f, 1.875f, upper_window_bottom, upper_window_bottom + 1.5f },
		{ 4.125f, 4.875f, upper_window_bottom, upper_window_bottom + 1.5f } };
	const opening_t back[2] = { { -4.875f, -4.125f, window_bottom, window_bottom + 1.5f }, { 4.125f, 4.875f, window_bottom, window_bottom + 1.5f } };
	const opening_t west[2] = { { -2.625f, -1.875f, window_bottom, window_bottom + 1.5f }, { 1.875f, 2.625f, window_bottom, window_bottom + 1.5f } };
	const opening_t upper_west[2] = { { -2.625f, -1.875f, upper_window_bottom, upper_window_bottom + 1.5f },
		{ 1.875f, 2.625f, upper_window_bottom, upper_window_bottom + 1.5f } };
	// (the east's as the west's: the chimney between them, over the middle
	// post)
	const opening_t *east = west;
	const opening_t *upper_east = upper_west;
	gable_roof_t roof = { 0 };
	float ridge;
	int inside_first;

	// (all its boards plain oak, the walls' under the plaster as the floor's
	// planks, the stairs' treads and what is in it (look 1, the same
	// column: kept apart should they differ again); its plaster ochre)
	SDL_strlcpy(making->draft->looks, "wood_columns = 0 0\nplaster = ochre\n", sizeof(making->draft->looks));
	// The stone floor: under the walls and all within, and in front a step's
	// width more (the door's sill over it)
	add_floor(making, line_x + 0.15f, plinth, line_z + 0.15f, 0.0f, 0.0f);
	// The ground floor's frame and boards
	frame_rings(making, line_x, line_z, plinth, plate_bottom);
	board_clad_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, plate_top - 0.03f, 4, true, front,
		5);
	board_clad_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, -line_x, line_x, sill_top, plate_bottom, plinth, plate_top - 0.03f, 4, true, back,
		2);
	board_clad_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, plate_top - 0.03f, 2, false, west,
		2);
	board_clad_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, -line_z, line_z, sill_top, plate_bottom, plinth, plate_top - 0.03f, 2, false, east, 2);
	// Its door, the atlas' studded leaf, open: swung in on its west side, at
	// right angles to the wall against the post there (its hinged edge a
	// little into the doorway, nailed to the post along it)
	{
		const float leaf_thickness = 0.05f;
		const float leaf_width = front[0].to - front[0].from - 2.0f * PANE_GAP;
		const float into_doorway = 0.08f;
		float leaf_height = door_top - sill_top - PANE_GAP;
		float hinge_z = line_z - 0.5f * FRAME_TIMBER + into_doorway;

		add_box(making, WRECK_MATERIAL_WOOD, leaf_thickness, leaf_height, leaf_width, front[0].from + 0.5f * leaf_thickness, sill_top + 0.5f * leaf_height,
			hinge_z - 0.5f * leaf_width);
		set_detail(making, DETAIL_DOOR_STUDDED);
	}
	// and windows
	inn2_windows(making, straight_wall(0, line_z), -line_x, line_x, 4, sill_top, front, 5);
	inn2_windows(making, straight_wall(0, -line_z), -line_x, line_x, 4, sill_top, back, 2);
	inn2_windows(making, straight_wall(2, -line_x), -line_z, line_z, 2, sill_top, west, 2);
	inn2_windows(making, straight_wall(2, line_x), -line_z, line_z, 2, sill_top, east, 2);
	// The upper floor: a girder along the middle on three posts (its ends
	// against the side walls' plates), joists across on it and the long
	// walls' plates (the end ones over the side walls: the upper sills on
	// them), in two meeting over the girder; planks along on the joists,
	// left out over the stairs
	add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(0, 0.0f), -line_x + 0.5f * FRAME_TIMBER, line_x - 0.5f * FRAME_TIMBER, plate_bottom,
		FRAME_TIMBER, FRAME_TIMBER);
	for (int post = -1; post <= 1; post++)
	{
		add_box(making, WRECK_MATERIAL_WOOD, FRAME_TIMBER, plate_bottom - plinth, FRAME_TIMBER, post * 3.0f, 0.5f * (plinth + plate_bottom), 0.0f);
	}
	for (int joist = 0; joist <= INN2_JOISTS; joist++)
	{
		float x = -line_x + joist * (2.0f * line_x) / INN2_JOISTS;
		float width = joist == 0 || joist == INN2_JOISTS ? FRAME_TIMBER : 0.12f;

		for (int half = -1; half <= 1; half += 2)
		{
			float reach = line_z + 0.5f * FRAME_TIMBER;

			// (over the stairwell, at the back: the joist stops a hair into
			// the header)
			if (half < 0 && joist > INN2_TRIMMER_JOIST && joist < INN2_STAIRWELL_END_JOIST)
			{
				reach = -INN2_HEADER_Z - 0.5f * FRAME_TIMBER + 0.01f;
			}
			add_box(making, WRECK_MATERIAL_WOOD, width, INN2_JOIST, reach, x, plate_top + 0.5f * INN2_JOIST, half * 0.5f * reach);
		}
	}
	// The stairwell header: across between the whole joists either side of
	// it, a hair into both, holding the joists cut short over the stairs
	{
		float from = INN2_STAIRWELL_X - 0.01f;
		float to = INN2_STAIRWELL_END_X + 0.01f;

		add_box(making, WRECK_MATERIAL_WOOD, to - from, INN2_JOIST, FRAME_TIMBER, 0.5f * (from + to), plate_top + 0.5f * INN2_JOIST, INN2_HEADER_Z);
	}
	inside_first = making->draft->count;
	for (int row = 0; row < INN2_PLANK_ROWS; row++)
	{
		float z = -line_z - 0.5f * FRAME_TIMBER + (row + 0.5f) * CLAD_WIDTH;
		// (over the stairwell, at the back: the row in two, up to the whole
		// joists either side of it)
		bool stairs = z < INN2_HEADER_Z;
		float from[2] = { -line_x - 0.5f * FRAME_TIMBER, INN2_STAIRWELL_END_X };
		float to[2] = { stairs ? INN2_STAIRWELL_X : line_x + 0.5f * FRAME_TIMBER, line_x + 0.5f * FRAME_TIMBER };
		int pieces[2] = { stairs ? 2 : 3, stairs ? 1 : 0 };

		for (int part = 0; part < 2; part++)
		{
			for (int piece = 0; piece < pieces[part]; piece++)
			{
				float length = (to[part] - from[part]) / pieces[part];

				add_box(making, WRECK_MATERIAL_WOOD, length, INN2_PLANK, CLAD_WIDTH, from[part] + (piece + 0.5f) * length, joist_top + 0.5f * INN2_PLANK,
					z);
			}
		}
	}
	// The stairs: up from the east end towards the trimmer joist, arriving at
	// the upper floor. Two stringers, from just off the ground to against the
	// trimmer, their top corner flush with the floor; treads between them (a
	// hair into them), every riser the same, the last one onto the floor.
	{
		const float side[3] = { 0.0f, 0.0f, 1.0f };
		const int risers = 15;
		const float run = 0.235f;
		const float below_treads = 0.09f;
		float top_x = INN2_STAIRWELL_X;
		float foot_x = top_x + risers * run;
		float rise = (floor_top - plinth) / risers;
		float slope = rise / run;

		for (int stringer = 0; stringer < 2; stringer++)
		{
			float z = stringer == 0 ? INN2_STAIRS_Z - 0.4f : INN2_STAIRS_Z + 0.4f;
			// (the line under the tread tops, from where it clears the
			// ground to the trimmer)
			float start_x = foot_x - (0.12f + below_treads) / slope;
			const float from[3] = { start_x, plinth + 0.12f, z };
			const float to[3] = { top_x - 0.01f, floor_top - below_treads, z };

			// (8 cm thick: a beam, the treads nailed to it)
			add_beam(making, WRECK_MATERIAL_WOOD, from, to, 0.24f, 0.08f, side);
		}
		for (int tread = 0; tread < risers - 1; tread++)
		{
			float x = foot_x - (tread + 1) * run;
			float y = plinth + (tread + 1) * rise - 0.02f;

			add_box(making, WRECK_MATERIAL_WOOD, 0.26f, 0.04f, 0.74f, x, y, INN2_STAIRS_Z);
		}
	}
	// The taproom: the counter along the back, barrels by it, two tables
	// with a bench either side
	add_box(making, WRECK_MATERIAL_WOOD, 3.2f, 1.0f, 0.5f, -2.6f, plinth + 0.5f, -3.5f);
	add_box(making, WRECK_MATERIAL_WOOD, 3.4f, 0.05f, 0.7f, -2.6f, plinth + 1.025f, -3.5f);
	for (int barrel = 0; barrel < 3; barrel++)
	{
		add_upright_log(making, -4.45f + barrel * 0.62f, -4.1f + (barrel == 1 ? 0.1f : 0.0f), plinth, plinth + 0.8f, 0.3f);
	}
	for (int table = -1; table <= 1; table += 2)
	{
		float x = table * 3.0f;
		float z = 2.1f;

		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.72f, 0.6f, x - 0.6f, plinth + 0.36f, z);
		add_box(making, WRECK_MATERIAL_WOOD, 0.08f, 0.72f, 0.6f, x + 0.6f, plinth + 0.36f, z);
		add_box(making, WRECK_MATERIAL_WOOD, 1.8f, 0.05f, 0.85f, x, plinth + 0.745f, z);
		add_box(making, WRECK_MATERIAL_WOOD, 1.6f, 0.45f, 0.3f, x, plinth + 0.225f, z - 0.75f);
		add_box(making, WRECK_MATERIAL_WOOD, 1.6f, 0.45f, 0.3f, x, plinth + 0.225f, z + 0.75f);
		// A lamp over it, hung from the joist above
		hang_lamp(making, x, z, plate_top, 0.5f);
	}
	set_look_since(making, inside_first, 1);
	// The upper floor's frame and boards (from the ground floor's plates up,
	// over the joists' ends)
	frame_rings(making, line_x, line_z, floor_top, upper_plate_bottom);
	board_clad_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, -line_x, line_x, upper_sill_top, upper_plate_bottom, plate_top, walls_top - 0.03f, 4,
		true, upper_front, 4);
	board_clad_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, -line_x, line_x, upper_sill_top, upper_plate_bottom, plate_top, walls_top - 0.03f, 4,
		true, upper_front, 4);
	board_clad_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, -line_z, line_z, upper_sill_top, upper_plate_bottom, plate_top, walls_top - 0.03f, 2,
		false, upper_west, 2);
	board_clad_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, -line_z, line_z, upper_sill_top, upper_plate_bottom, plate_top, walls_top - 0.03f, 2,
		false, upper_east, 2);
	inn2_windows(making, straight_wall(0, line_z), -line_x, line_x, 4, upper_sill_top, upper_front, 4);
	inn2_windows(making, straight_wall(0, -line_z), -line_x, line_x, 4, upper_sill_top, upper_front, 4);
	inn2_windows(making, straight_wall(2, -line_x), -line_z, line_z, 2, upper_sill_top, upper_west, 2);
	inn2_windows(making, straight_wall(2, line_x), -line_z, line_z, 2, upper_sill_top, upper_east, 2);
	// Plaster: outside over the boards (the long walls' past the corners,
	// over the ends'), inside over the frame; each floor by itself
	{
		float outside = 0.5f * FRAME_TIMBER + CLAD_THICKNESS;
		float inside = 0.5f * FRAME_TIMBER;
		float long_reach = line_x + outside + 0.0125f;
		float end_reach = line_z + outside;
		const struct
		{
			const opening_t *front, *back, *west, *east;
			int front_count, back_count, west_count, east_count;
			float bottom, top, inside_bottom, inside_top;
		} floors[2] = {
			{ front, back, west, east, 5, 2, 2, 2, plinth, plate_top, plinth, plate_bottom },
			{ upper_front, upper_front, upper_west, upper_east, 4, 4, 2, 2, plate_top, walls_top - 0.03f, floor_top, upper_plate_bottom },
		};

		for (int f = 0; f < 2; f++)
		{
			plaster_wall(making, straight_wall(0, line_z), 0.0f, 1.0f, outside, -long_reach, long_reach, floors[f].bottom, floors[f].top, floors[f].front,
				floors[f].front_count);
			plaster_wall(making, straight_wall(0, -line_z), 0.0f, -1.0f, outside, -long_reach, long_reach, floors[f].bottom, floors[f].top, floors[f].back,
				floors[f].back_count);
			plaster_wall(making, straight_wall(2, -line_x), -1.0f, 0.0f, outside, -end_reach, end_reach, floors[f].bottom, floors[f].top, floors[f].west,
				floors[f].west_count);
			plaster_wall(making, straight_wall(2, line_x), 1.0f, 0.0f, outside, -end_reach, end_reach, floors[f].bottom, floors[f].top, floors[f].east,
				floors[f].east_count);
			plaster_wall(making, straight_wall(0, line_z), 0.0f, -1.0f, inside, -line_x + inside, line_x - inside, floors[f].inside_bottom,
				floors[f].inside_top, floors[f].front, floors[f].front_count);
			plaster_wall(making, straight_wall(0, -line_z), 0.0f, 1.0f, inside, -line_x + inside, line_x - inside, floors[f].inside_bottom,
				floors[f].inside_top, floors[f].back, floors[f].back_count);
			plaster_wall(making, straight_wall(2, -line_x), 1.0f, 0.0f, inside, -line_z + inside, line_z - inside, floors[f].inside_bottom,
				floors[f].inside_top, floors[f].west, floors[f].west_count);
			plaster_wall(making, straight_wall(2, line_x), -1.0f, 0.0f, inside, -line_z + inside, line_z - inside, floors[f].inside_bottom,
				floors[f].inside_top, floors[f].east, floors[f].east_count);
		}
	}
	// The roof: tiled, its ridge along the front, short of the chimney at
	// the east gable; collar ties halfway up, a tie beam beside each rafter
	// but the gables' (nailed to its foot)
	roof.ridge_axis = 0;
	roof.edge = line_z + 0.5f * FRAME_TIMBER;
	roof.walls_top = walls_top;
	roof.from = -line_x - 0.4f;
	roof.to = line_x + 0.12f;          // (clear of the chimney: not nailed to it)
	roof.rafter_count = 13;
	roof.rafter_from = -line_x;
	roof.rafter_to = line_x;
	roof.gable_at = line_x;
	roof.board_rows = 12;
	roof.tiled = false;
	roof.board_material = WRECK_MATERIAL_WOOD;
	roof.board_thickness = 0.025f;
	roof.board_pieces = 3;
	roof.overhang = 0.5f;
	roof.pitch_degrees = 45.0f;
	roof.tile_slopes = true;
	roof.collar_share = 0.5f;
	ridge = gable_roof(making, &roof);
	for (int tie = 1; tie < 12; tie++)
	{
		float x = -line_x + tie * (2.0f * line_x) / 12.0f + 0.5f * 0.08f + 0.5f * 0.18f;

		add_wall_box(making, WRECK_MATERIAL_WOOD, straight_wall(2, x), -line_z - 0.5f * FRAME_TIMBER, line_z + 0.5f * FRAME_TIMBER, walls_top, 0.2f,
			0.18f);
		// (upstairs, a lamp over each of the taproom's, hung from the tie
		// beam nearest above it)
		if (tie == 3 || tie == 9)
		{
			hang_lamp(making, x, 2.1f, walls_top, 0.6f);
		}
	}
	// The chimney: stone blocks up the middle of the east gable, on the
	// ground beside the floor, out over the ridge
	{
		const float block = 0.6f;
		int blocks = (int)SDL_ceilf((ridge + 0.6f) / block);
		float x = line_x + 0.5f * FRAME_TIMBER + CLAD_THICKNESS + 0.03f + 0.5f * block;

		for (int course = 0; course < blocks; course++)
		{
			add_box(making, WRECK_MATERIAL_BRICK, block, block, block, x, (course + 0.5f) * block, 0.0f);
		}
	}
	// The sign: a bracket out from a front post up the upper floor, a board
	// hung under its end
	{
		float front = line_z + 0.5f * FRAME_TIMBER + CLAD_THICKNESS;

		add_box(making, WRECK_MATERIAL_WOOD, 0.1f, 0.1f, 1.0f, -3.0f, upper_sill_top + 1.2f, front + 0.5f);
		add_box(making, WRECK_MATERIAL_WOOD, 0.8f, 0.5f, 0.03f, -3.0f, upper_sill_top + 1.2f - 0.05f - 0.25f, front + 0.85f);
	}
	// The step to the door, on the ground before the stone floor
	add_box(making, WRECK_MATERIAL_BRICK, 1.6f, 0.2f, 0.4f, 0.0f, 0.1f, line_z + 0.15f + 0.2f);
}

// ---------------------------------------------------------------------------

// The modules by name ("test_" ones are not buildings: left out of the
// window's list)
static const struct
{
	const char *name;
	void (*make)(making_t *making);
} MODULES[] = {
	{ "inn", make_inn },
	{ "plastered_inn", make_plastered_inn },
	{ "mill", make_mill },
	{ "watchtower", make_watchtower },
	{ "lookout", make_lookout },
	{ "desert_house", make_desert_house },
	{ "terrace_house", make_terrace_house },
	{ "greenhouse", make_greenhouse },
	{ "keep", make_keep },
	{ "church", make_church },
	{ "palisade", make_palisade },
	{ "cottage", make_cottage },
	{ "farmhouse", make_farmhouse },
	{ "townhouse", make_townhouse },
	{ "barn", make_barn },
	{ "barn_old", make_barn_old },
	{ "logcabin", make_log_cabin },
	{ "long_cabin", make_long_cabin },
	{ "stilthouse", make_stilt_house },
	{ "woodshed", make_woodshed },
	{ "postmill", make_post_mill },
	{ "longhouse", make_longhouse },
	{ "plastered_longhouse", make_plastered_longhouse },
	{ "bridge", make_bridge },
	{ "skyscraper", make_skyscraper },
	{ "plaster_cube", make_plaster_cube },
	{ "tile_test", make_tile_test },
	{ "test_quarters", make_test_quarters },
};

int wb_module_count(void)
{
	return (int)SDL_arraysize(MODULES);
}

const char *wb_module_name(int index)
{
	return index >= 0 && index < wb_module_count() ? MODULES[index].name : "";
}

int wb_module_window(struct nk_context *context, float picture_height, bool *replace)
{
	float font_height = context->style.font->height;
	float row = font_height + 8.0f;
	float scale = font_height / 15.0f;
	int picked = -1;

	if (nk_begin(context, "Buildings", nk_rect(10.0f * scale, 85.0f * scale, 240.0f * scale, SDL_max(picture_height - 100.0f * scale, 200.0f)),
		NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_TITLE | NK_WINDOW_MINIMIZABLE))
	{
		nk_bool replacing = *replace;

		nk_layout_row_dynamic(context, row, 1);
		nk_checkbox_label(context, "Replace what is there", &replacing);
		*replace = replacing;
		nk_label(context, *replace ? "In the middle, alone" : "Where the camera looks", NK_TEXT_LEFT);
		nk_layout_row_dynamic(context, row + 6.0f, 1);
		for (int i = 0; i < wb_module_count(); i++)
		{
			if (SDL_strncmp(MODULES[i].name, "test_", 5) != 0 && nk_button_label(context, MODULES[i].name))
			{
				picked = i;
			}
		}
		nk_layout_row_dynamic(context, row, 1);
		nk_spacing(context, 1);
		nk_layout_row_dynamic(context, row + 6.0f, 1);
		if (nk_button_label(context, "Clear the world"))
		{
			picked = WB_MODULE_WINDOW_CLEAR;
		}
	}
	nk_end(context);
	return picked;
}

bool wb_module_make(wb_build_t *build, const wb_world_t *world, const char *name)
{
	making_t making;

	int found = -1;

	for (int i = 0; i < (int)SDL_arraysize(MODULES); i++)
	{
		if (SDL_strcmp(name, MODULES[i].name) == 0)
		{
			found = i;
		}
	}
	if (found < 0)
	{
		// (the names in the log: too many for the message)
		SDL_snprintf(build->message, sizeof(build->message), "No module '%s'", name);
		for (int i = 0; i < (int)SDL_arraysize(MODULES); i++)
		{
			SDL_Log("Module: %s", MODULES[i].name);
		}
		return false;
	}
	wb_build_clear(build);
	wb_build_select_none(build);
	build->draft.looks[0] = '\0';
	build->draft.floor_count = 0;
	making.draft = &build->draft;
	making.ground = wb_world_terrain_height(world, 0.0f, 0.0f);
	making.block_length = 0.5f;
	making.pane_thickness = 0.02f;
	making.plastered = false;
	MODULES[found].make(&making);
	SDL_snprintf(build->message, sizeof(build->message), "Made %s: %d pieces", name, build->draft.count);
	return true;
}
