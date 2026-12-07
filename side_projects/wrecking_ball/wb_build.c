// The builder: see wb_build.h

#include "wb_build.h"

#include <SDL3/SDL.h>

#include "wb_ini.h"
#include "wb_math.h"
#include "wreck_file.h"
#include "wreck_mesh.h"

// How near an edge has to come to be caught by another (meters)
#define EDGE_CATCH_METERS 0.08f
// How far apart two pieces may be and still count as touching (meters)
#define TOUCH_METERS 0.015f
#define BOARDS_OVERLAP_METERS 0.001f   // two boards linked only going this far into each other (side by side, end to end: a gap seen between them, not linked)
// How near the ground a piece's foot has to be to be set in it (meters)
#define GROUND_METERS 0.03f

static const uint32_t MATERIAL_COLORS[WRECK_MATERIAL_COUNT] = { 0x8a5a36, 0x7e7976, 0xa8c8d8 };

// ---------------------------------------------------------------------------
// Turns and boxes

static void quaternion_multiply(const float a[4], const float b[4], float out[4])
{
	float result[4];

	result[0] = a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1];
	result[1] = a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0];
	result[2] = a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3];
	result[3] = a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2];
	SDL_memcpy(out, result, sizeof(result));
}

static void quaternion_conjugate(const float rotation[4], float out[4])
{
	out[0] = -rotation[0];
	out[1] = -rotation[1];
	out[2] = -rotation[2];
	out[3] = rotation[3];
}

static void quaternion_normalize(float rotation[4])
{
	float length = SDL_sqrtf(rotation[0] * rotation[0] + rotation[1] * rotation[1] + rotation[2] * rotation[2] + rotation[3] * rotation[3]);

	for (int k = 0; k < 4; k++)
	{
		rotation[k] /= length;
	}
}

// A turn round one axis (0: x, 1: y, 2: z), in degrees
static void axis_turn(int axis, float degrees, float out[4])
{
	float half_angle = 0.5f * degrees * SDL_PI_F / 180.0f;
	float sine = SDL_sinf(half_angle);

	out[0] = axis == 0 ? sine : 0.0f;
	out[1] = axis == 1 ? sine : 0.0f;
	out[2] = axis == 2 ? sine : 0.0f;
	out[3] = SDL_cosf(half_angle);
}

// Half a piece's size each way, as a box (a log: its widest end round)
static void kind_half_size(const wb_piece_kind_t *kind, float half[3])
{
	if (kind->shape == WB_SHAPE_LOG)
	{
		float radius = 0.5f * SDL_max(kind->size[1], kind->size[2]);

		half[0] = 0.5f * kind->size[0];
		half[1] = radius;
		half[2] = radius;
	}
	else
	{
		half[0] = 0.5f * kind->size[0];
		half[1] = 0.5f * kind->size[1];
		half[2] = 0.5f * kind->size[2];
	}
}

// A piece's three axes in the world
static void piece_axes(const float rotation[4], float axes[3][3])
{
	for (int k = 0; k < 3; k++)
	{
		const float unit[3] = { k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f };

		wb_quaternion_rotate(rotation, unit, axes[k]);
	}
}

// How far a box (half sizes, axes) reaches along a direction from its middle
static float reach_along(const float axes[3][3], const float half[3], const float direction[3])
{
	float reach = 0.0f;

	for (int k = 0; k < 3; k++)
	{
		reach += SDL_fabsf(wb_vector_dot(axes[k], direction)) * half[k];
	}
	return reach;
}

// Where a ray (origin, direction of unit length) first meets a piece as a
// box: its distance, and the face's normal in the world; false if it misses
static bool ray_meets_piece(const wb_draft_piece_t *piece, const float origin[3], const float direction[3], float *distance, float normal[3])
{
	float back[4];
	float offset[3];
	float local_origin[3];
	float local_direction[3];
	float half[3];
	float nearest = -1e30f;
	float farthest = 1e30f;
	int face_axis = 0;
	float face_sign = 1.0f;

	kind_half_size(&piece->kind, half);
	quaternion_conjugate(piece->rotation, back);
	wb_vector_subtract(origin, piece->position, offset);
	wb_quaternion_rotate(back, offset, local_origin);
	wb_quaternion_rotate(back, direction, local_direction);
	for (int k = 0; k < 3; k++)
	{
		if (SDL_fabsf(local_direction[k]) < 1e-8f)
		{
			if (SDL_fabsf(local_origin[k]) > half[k])
			{
				return false;
			}
			continue;
		}
		{
			float first = (-half[k] - local_origin[k]) / local_direction[k];
			float second = (half[k] - local_origin[k]) / local_direction[k];
			float sign = -1.0f;

			if (first > second)
			{
				float swap = first;

				first = second;
				second = swap;
				sign = 1.0f;
			}
			if (first > nearest)
			{
				nearest = first;
				face_axis = k;
				face_sign = sign;
			}
			farthest = SDL_min(farthest, second);
		}
	}
	if (nearest > farthest || farthest < 0.0f || nearest < 0.0f)
	{
		return false;
	}
	{
		float local_normal[3] = { 0.0f, 0.0f, 0.0f };

		local_normal[face_axis] = face_sign;
		wb_quaternion_rotate(piece->rotation, local_normal, normal);
	}
	*distance = nearest;
	return true;
}

// Times over two pieces' nearest points to find where they meet (each pass
// halves or better how far off it is for boxes meeting at a corner)
#define LINK_POINT_PASSES 24

// Whether two boxes come within margin of each other (the separating axis
// test over their 15 axes)
static bool boxes_touch(const wb_draft_piece_t *first, const wb_draft_piece_t *second, float margin)
{
	float axes_a[3][3];
	float axes_b[3][3];
	float half_a[3];
	float half_b[3];
	float between[3];
	float candidates[15][3];
	int count = 0;

	kind_half_size(&first->kind, half_a);
	kind_half_size(&second->kind, half_b);
	piece_axes(first->rotation, axes_a);
	piece_axes(second->rotation, axes_b);
	wb_vector_subtract(second->position, first->position, between);
	for (int k = 0; k < 3; k++)
	{
		SDL_memcpy(candidates[count++], axes_a[k], sizeof(float) * 3);
		SDL_memcpy(candidates[count++], axes_b[k], sizeof(float) * 3);
	}
	for (int i = 0; i < 3; i++)
	{
		for (int j = 0; j < 3; j++)
		{
			wb_vector_cross(axes_a[i], axes_b[j], candidates[count]);
			count++;
		}
	}
	for (int c = 0; c < count; c++)
	{
		float *axis = candidates[c];
		float length = wb_vector_length(axis);
		float apart;

		// (two edges side by side give no axis)
		if (length < 1e-4f)
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			axis[k] /= length;
		}
		apart = SDL_fabsf(wb_vector_dot(between, axis));
		if (apart > reach_along(axes_a, half_a, axis) + reach_along(axes_b, half_b, axis) + margin)
		{
			return false;
		}
	}
	return true;
}

// The point of a box nearest another point
static void nearest_on_piece(const wb_draft_piece_t *piece, const float point[3], float out[3])
{
	float back[4];
	float offset[3];
	float local[3];
	float half[3];

	kind_half_size(&piece->kind, half);
	quaternion_conjugate(piece->rotation, back);
	wb_vector_subtract(point, piece->position, offset);
	wb_quaternion_rotate(back, offset, local);
	for (int k = 0; k < 3; k++)
	{
		local[k] = SDL_clamp(local[k], -half[k], half[k]);
	}
	wb_quaternion_rotate(piece->rotation, local, out);
	for (int k = 0; k < 3; k++)
	{
		out[k] += piece->position[k];
	}
}

// ---------------------------------------------------------------------------
// Presets

typedef struct
{
	wb_build_t *build;
	wb_preset_t *current;
} preset_reading_t;

static bool read_preset_key(void *user, const char *section, const char *key, const char *value)
{
	preset_reading_t *reading = user;
	wb_build_t *build = reading->build;

	if (section[0] == '\0')
	{
		return false;
	}
	// A new section, a new preset (a box of wood, 10 cm, until told otherwise)
	if (reading->current == NULL || SDL_strcmp(reading->current->name, section) != 0)
	{
		if (build->preset_count >= WB_PRESETS_MAX)
		{
			return true;
		}
		reading->current = &build->presets[build->preset_count++];
		SDL_zerop(reading->current);
		SDL_strlcpy(reading->current->name, section, sizeof(reading->current->name));
		reading->current->kind.shape = WB_SHAPE_BOX;
		reading->current->kind.material = WRECK_MATERIAL_WOOD;
		reading->current->kind.size[0] = reading->current->kind.size[1] = reading->current->kind.size[2] = 0.1f;
	}
	if (SDL_strcmp(key, "shape") == 0)
	{
		reading->current->kind.shape = SDL_strcasecmp(value, "log") == 0 ? WB_SHAPE_LOG : WB_SHAPE_BOX;
		return true;
	}
	if (SDL_strcmp(key, "material") == 0)
	{
		for (int m = 0; m < WRECK_MATERIAL_COUNT; m++)
		{
			if (SDL_strcasecmp(value, wreck_file_material_names[m]) == 0)
			{
				reading->current->kind.material = (wreck_material_t)m;
				return true;
			}
		}
		return false;
	}
	if (SDL_strcmp(key, "size") == 0)
	{
		// (a log: its length, its diameter, and at its other end, if it tapers)
		float numbers[3] = { 0.0f, 0.0f, 0.0f };
		int count = SDL_sscanf(value, "%f %f %f", &numbers[0], &numbers[1], &numbers[2]);

		if (count < 2)
		{
			return false;
		}
		if (count == 2)
		{
			numbers[2] = numbers[1];
		}
		SDL_memcpy(reading->current->kind.size, numbers, sizeof(numbers));
		return true;
	}
	return false;
}

static void load_presets(wb_build_t *build)
{
	preset_reading_t reading = { build, NULL };

	build->preset_count = 0;
	if (!wb_ini_parse_file(build->presets_path, read_preset_key, &reading))
	{
		SDL_Log("Builder: no %s (only made up pieces)", build->presets_path);
	}
}

// The made up piece added to the presets file under a name
static void save_preset(wb_build_t *build, const char *name)
{
	SDL_IOStream *out = SDL_IOFromFile(build->presets_path, "ab");
	const wb_piece_kind_t *kind = &build->made_up;

	if (out == NULL || name[0] == '\0')
	{
		if (out != NULL)
		{
			SDL_CloseIO(out);
		}
		SDL_snprintf(build->message, sizeof(build->message), name[0] == '\0' ? "Give it a name first" : "Could not write the presets");
		return;
	}
	SDL_IOprintf(out, "\n[%s]\nshape = %s\nmaterial = %s\nsize = %g %g %g\n", name, kind->shape == WB_SHAPE_LOG ? "log" : "box",
		wreck_file_material_names[kind->material], (double)kind->size[0], (double)kind->size[1], (double)kind->size[2]);
	SDL_CloseIO(out);
	load_presets(build);
	SDL_snprintf(build->message, sizeof(build->message), "Saved \"%s\"", name);
}

static const wb_piece_kind_t *current_kind(const wb_build_t *build)
{
	if (build->selected_preset >= 0 && build->selected_preset < build->preset_count)
	{
		return &build->presets[build->selected_preset].kind;
	}
	return &build->made_up;
}

// ---------------------------------------------------------------------------
// The draft and its undoing

bool wb_build_create(wb_build_t *build, const char *presets_path)
{
	SDL_zerop(build);
	SDL_strlcpy(build->presets_path, presets_path, sizeof(build->presets_path));
	// (the ring of undo steps, then the stack of redo steps)
	build->undo_steps = SDL_calloc(2 * WB_UNDO_STEPS, sizeof(wb_draft_t));
	if (build->undo_steps == NULL)
	{
		return false;
	}
	build->turn[3] = 1.0f;
	build->turn_degrees = 90.0f;
	build->holding = true;
	build->hovered = -1;
	build->made_up.shape = WB_SHAPE_BOX;
	build->made_up.material = WRECK_MATERIAL_WOOD;
	build->made_up.size[0] = 1.0f;
	build->made_up.size[1] = 0.1f;
	build->made_up.size[2] = 0.1f;
	load_presets(build);
	build->selected_preset = build->preset_count > 0 ? 0 : -1;
	return true;
}

void wb_build_destroy(wb_build_t *build)
{
	SDL_free(build->undo_steps);
	SDL_zerop(build);
}

// The draft as it is, kept to go back to (before a change)
static void keep_for_undo(wb_build_t *build)
{
	int slot = (build->undo_first + build->undo_count) % WB_UNDO_STEPS;

	build->undo_steps[slot] = build->draft;
	if (build->undo_count < WB_UNDO_STEPS)
	{
		build->undo_count++;
	}
	else
	{
		build->undo_first = (build->undo_first + 1) % WB_UNDO_STEPS;
	}
	build->redo_count = 0;
}

void wb_build_undo(wb_build_t *build)
{
	int slot;

	if (build->undo_count == 0)
	{
		return;
	}
	if (build->redo_count < WB_UNDO_STEPS)
	{
		build->undo_steps[WB_UNDO_STEPS + build->redo_count++] = build->draft;
	}
	build->undo_count--;
	slot = (build->undo_first + build->undo_count) % WB_UNDO_STEPS;
	build->draft = build->undo_steps[slot];
	build->hovered = -1;
	wb_build_select_none(build);
}

void wb_build_redo(wb_build_t *build)
{
	int slot;

	if (build->redo_count == 0)
	{
		return;
	}
	// (onto the undo steps again, the redo ones kept)
	slot = (build->undo_first + build->undo_count) % WB_UNDO_STEPS;
	build->undo_steps[slot] = build->draft;
	if (build->undo_count < WB_UNDO_STEPS)
	{
		build->undo_count++;
	}
	else
	{
		build->undo_first = (build->undo_first + 1) % WB_UNDO_STEPS;
	}
	build->draft = build->undo_steps[WB_UNDO_STEPS + --build->redo_count];
	build->hovered = -1;
	wb_build_select_none(build);
}

void wb_build_clear(wb_build_t *build)
{
	if (build->draft.count == 0 && build->draft.plaster_count == 0 && build->draft.tile_count == 0)
	{
		return;
	}
	keep_for_undo(build);
	build->draft.count = 0;
	build->draft.plaster_count = 0;
	build->draft.tile_count = 0;
	build->draft.floor_count = 0;
	build->draft.looks[0] = '\0';
	build->hovered = -1;
	wb_build_select_none(build);
}

void wb_build_place(wb_build_t *build)
{
	if (!build->ghost_shown || build->draft.count >= WB_DRAFT_PIECES_MAX)
	{
		return;
	}
	keep_for_undo(build);
	build->draft.pieces[build->draft.count++] = build->ghost;
	// (the next one follows the cursor again)
	build->pinned = false;
}

void wb_build_remove_hovered(wb_build_t *build)
{
	if (build->hovered < 0 || build->hovered >= build->draft.count)
	{
		return;
	}
	keep_for_undo(build);
	build->draft.pieces[build->hovered] = build->draft.pieces[--build->draft.count];
	build->hovered = -1;
	wb_build_select_none(build);
}

// ---------------------------------------------------------------------------
// The selection

void wb_build_select_all(wb_build_t *build)
{
	for (int p = 0; p < build->draft.count; p++)
	{
		build->selected[p] = true;
	}
	build->selected_count = build->draft.count;
	// (the hand emptied: the keys and the clicks are the selection's)
	build->holding = false;
	build->pinned = false;
	build->ghost_shown = false;
}

void wb_build_select_none(wb_build_t *build)
{
	SDL_memset(build->selected, 0, sizeof(build->selected));
	build->selected_count = 0;
}

void wb_build_select_hovered(wb_build_t *build, bool adding)
{
	if (!adding)
	{
		wb_build_select_none(build);
	}
	if (build->hovered < 0 || build->hovered >= build->draft.count)
	{
		return;
	}
	build->selected[build->hovered] = !build->selected[build->hovered];
	build->selected_count += build->selected[build->hovered] ? 1 : -1;
}

void wb_build_select_connected(wb_build_t *build, bool adding)
{
	static int queue[WB_DRAFT_PIECES_MAX];
	static bool reached[WB_DRAFT_PIECES_MAX];
	int queue_length = 0;

	if (!adding)
	{
		wb_build_select_none(build);
	}
	if (build->hovered < 0 || build->hovered >= build->draft.count)
	{
		return;
	}
	SDL_memset(reached, 0, sizeof(reached));
	reached[build->hovered] = true;
	queue[queue_length++] = build->hovered;
	// (spread from piece to touching piece, each reached once)
	for (int next = 0; next < queue_length; next++)
	{
		const wb_draft_piece_t *piece = &build->draft.pieces[queue[next]];

		for (int p = 0; p < build->draft.count; p++)
		{
			if (!reached[p] && boxes_touch(piece, &build->draft.pieces[p], TOUCH_METERS))
			{
				reached[p] = true;
				queue[queue_length++] = p;
			}
		}
	}
	for (int i = 0; i < queue_length; i++)
	{
		if (!build->selected[queue[i]])
		{
			build->selected[queue[i]] = true;
			build->selected_count++;
		}
	}
}

// The lowest a piece reaches
static float piece_foot(const wb_draft_piece_t *piece)
{
	const float up[3] = { 0.0f, 1.0f, 0.0f };
	float half[3];
	float axes[3][3];

	kind_half_size(&piece->kind, half);
	piece_axes(piece->rotation, axes);
	return piece->position[1] - reach_along(axes, half, up);
}

// The box round the selected pieces' middles, and the lowest they reach
static void selection_bounds(const wb_build_t *build, float middle[3], float *foot)
{
	float minimum[3] = { 1e30f, 1e30f, 1e30f };
	float maximum[3] = { -1e30f, -1e30f, -1e30f };

	*foot = 1e30f;
	for (int p = 0; p < build->draft.count; p++)
	{
		if (!build->selected[p])
		{
			continue;
		}
		for (int k = 0; k < 3; k++)
		{
			minimum[k] = SDL_min(minimum[k], build->draft.pieces[p].position[k]);
			maximum[k] = SDL_max(maximum[k], build->draft.pieces[p].position[k]);
		}
		*foot = SDL_min(*foot, piece_foot(&build->draft.pieces[p]));
	}
	for (int k = 0; k < 3; k++)
	{
		middle[k] = 0.5f * (minimum[k] + maximum[k]);
	}
}

void wb_build_turn_selection(wb_build_t *build, int axis, float sign)
{
	float step[4];
	float middle[3];
	float foot_before;
	float foot_after;

	if (build->selected_count == 0)
	{
		return;
	}
	keep_for_undo(build);
	selection_bounds(build, middle, &foot_before);
	axis_turn(axis, sign * build->turn_degrees, step);
	for (int p = 0; p < build->draft.count; p++)
	{
		wb_draft_piece_t *piece = &build->draft.pieces[p];
		float offset[3];
		float turned[3];

		if (!build->selected[p])
		{
			continue;
		}
		wb_vector_subtract(piece->position, middle, offset);
		wb_quaternion_rotate(step, offset, turned);
		for (int k = 0; k < 3; k++)
		{
			piece->position[k] = middle[k] + turned[k];
		}
		quaternion_multiply(step, piece->rotation, piece->rotation);
		quaternion_normalize(piece->rotation);
	}
	// (standing where it stood: not sunk into the ground, nor lifted off it)
	selection_bounds(build, middle, &foot_after);
	for (int p = 0; p < build->draft.count; p++)
	{
		if (build->selected[p])
		{
			build->draft.pieces[p].position[1] += foot_before - foot_after;
		}
	}
}

void wb_build_move_selection(wb_build_t *build, const float delta[3])
{
	if (build->selected_count == 0)
	{
		return;
	}
	keep_for_undo(build);
	for (int p = 0; p < build->draft.count; p++)
	{
		if (build->selected[p])
		{
			for (int k = 0; k < 3; k++)
			{
				build->draft.pieces[p].position[k] += delta[k];
			}
		}
	}
}

void wb_build_remove_selection(wb_build_t *build)
{
	int kept = 0;

	if (build->selected_count == 0)
	{
		return;
	}
	keep_for_undo(build);
	for (int p = 0; p < build->draft.count; p++)
	{
		if (!build->selected[p])
		{
			build->draft.pieces[kept++] = build->draft.pieces[p];
		}
	}
	build->draft.count = kept;
	build->hovered = -1;
	wb_build_select_none(build);
}

void wb_build_pick_hovered(wb_build_t *build)
{
	if (build->hovered < 0 || build->hovered >= build->draft.count)
	{
		return;
	}
	build->made_up = build->draft.pieces[build->hovered].kind;
	build->selected_preset = -1;
	SDL_memcpy(build->turn, build->draft.pieces[build->hovered].rotation, sizeof(build->turn));
	build->holding = true;
	build->pinned = false;
	wb_build_select_none(build);
}

// A rotation turned round the vertical in the world, or round its own
// length or width
static void turn_rotation(float rotation[4], int axis, float degrees)
{
	float step[4];

	axis_turn(axis, degrees, step);
	if (axis == 1)
	{
		quaternion_multiply(step, rotation, rotation);
	}
	else
	{
		quaternion_multiply(rotation, step, rotation);
	}
	quaternion_normalize(rotation);
}

void wb_build_turn(wb_build_t *build, int axis, float sign)
{
	turn_rotation(build->turn, axis, sign * build->turn_degrees);
	// (a pinned ghost turned where it is)
	if (build->pinned)
	{
		turn_rotation(build->ghost.rotation, axis, sign * build->turn_degrees);
	}
}

void wb_build_nudge(wb_build_t *build, const float delta[3])
{
	if (!build->holding || (!build->pinned && !build->ghost_shown))
	{
		return;
	}
	build->pinned = true;
	build->ghost_shown = true;
	for (int k = 0; k < 3; k++)
	{
		build->ghost.position[k] += delta[k];
	}
}

void wb_build_let_go(wb_build_t *build)
{
	if (build->pinned)
	{
		build->pinned = false;
	}
	else
	{
		build->holding = false;
		build->ghost_shown = false;
	}
}

// ---------------------------------------------------------------------------
// Aiming: the ghost

// A coordinate along a face, caught by what is near: the other piece's
// edges (flush), its middle, else the grid. half_ghost: how far the ghost
// reaches along it; half_target: how far the piece under it does
static float catch_along(float coordinate, float half_ghost, float half_target)
{
	const float candidates[3] = { -half_target + half_ghost, half_target - half_ghost, 0.0f };
	float best = SDL_roundf(coordinate / WB_BUILD_GRID_METERS) * WB_BUILD_GRID_METERS;
	float best_distance = EDGE_CATCH_METERS;

	for (int c = 0; c < 3; c++)
	{
		float distance = SDL_fabsf(coordinate - candidates[c]);

		if (distance < best_distance)
		{
			best_distance = distance;
			best = candidates[c];
		}
	}
	return best;
}

void wb_build_aim(wb_build_t *build, const wb_world_t *world, const float eye[3], const float direction[3])
{
	float nearest = 1e30f;
	float normal[3] = { 0.0f, 1.0f, 0.0f };
	float hit[3];
	float world_normal[3];
	int target = -1;
	wb_draft_piece_t *ghost = &build->ghost;
	float half[3];
	float axes[3][3];
	float reach;

	// (pinned: it stays where it was moved, only its kind may change)
	build->ghost_shown = build->holding && build->pinned;
	if (build->ghost_shown)
	{
		ghost->kind = *current_kind(build);
	}
	build->hovered = -1;
	// The nearest of the draft's pieces under the cursor, and the world's
	for (int p = 0; p < build->draft.count; p++)
	{
		float distance;
		float face_normal[3];

		if (ray_meets_piece(&build->draft.pieces[p], eye, direction, &distance, face_normal) && distance < nearest)
		{
			nearest = distance;
			target = p;
			SDL_memcpy(normal, face_normal, sizeof(normal));
		}
	}
	if (wb_world_cast_ray_normal(world, eye, direction, 500.0f, hit, world_normal))
	{
		float offset[3];

		wb_vector_subtract(hit, eye, offset);
		if (wb_vector_length(offset) < nearest)
		{
			nearest = wb_vector_length(offset);
			target = -1;
			SDL_memcpy(normal, world_normal, sizeof(normal));
		}
	}
	if (nearest >= 1e29f)
	{
		return;
	}
	build->hovered = target;
	if (!build->holding || build->pinned)
	{
		return;
	}
	for (int k = 0; k < 3; k++)
	{
		hit[k] = eye[k] + direction[k] * nearest;
	}
	ghost->kind = *current_kind(build);
	kind_half_size(&ghost->kind, half);
	// Turned as the piece under it is (and the user's turn on that), or as
	// the user turned it, in the world
	if (target >= 0)
	{
		quaternion_multiply(build->draft.pieces[target].rotation, build->turn, ghost->rotation);
	}
	else
	{
		SDL_memcpy(ghost->rotation, build->turn, sizeof(ghost->rotation));
	}
	quaternion_normalize(ghost->rotation);
	piece_axes(ghost->rotation, axes);
	// Lying against what it was aimed at
	reach = reach_along(axes, half, normal);
	for (int k = 0; k < 3; k++)
	{
		ghost->position[k] = hit[k] + normal[k] * reach;
	}
	// Caught along the face: by the piece's edges and middle, or a grid
	if (target >= 0)
	{
		const wb_draft_piece_t *under = &build->draft.pieces[target];
		float back[4];
		float offset[3];
		float local[3];
		float local_normal[3];
		float under_half[3];
		float turn_axes[3][3];

		kind_half_size(&under->kind, under_half);
		quaternion_conjugate(under->rotation, back);
		wb_vector_subtract(ghost->position, under->position, offset);
		wb_quaternion_rotate(back, offset, local);
		wb_quaternion_rotate(back, normal, local_normal);
		// (the ghost's axes in the piece's own frame are the user's turn's)
		piece_axes(build->turn, turn_axes);
		for (int k = 0; k < 3; k++)
		{
			const float unit[3] = { k == 0 ? 1.0f : 0.0f, k == 1 ? 1.0f : 0.0f, k == 2 ? 1.0f : 0.0f };

			if (SDL_fabsf(local_normal[k]) > 0.5f)
			{
				continue;
			}
			local[k] = catch_along(local[k], reach_along(turn_axes, half, unit), under_half[k]);
		}
		wb_quaternion_rotate(under->rotation, local, ghost->position);
		for (int k = 0; k < 3; k++)
		{
			ghost->position[k] += under->position[k];
		}
	}
	else if (normal[1] > 0.7f)
	{
		// (on the ground, or on top of something of the world: a grid)
		ghost->position[0] = SDL_roundf(ghost->position[0] / WB_BUILD_GRID_METERS) * WB_BUILD_GRID_METERS;
		ghost->position[2] = SDL_roundf(ghost->position[2] / WB_BUILD_GRID_METERS) * WB_BUILD_GRID_METERS;
	}
	// Put down from above, it rests on what it would go into: lifted onto
	// the highest draft piece it overlaps (a plank laid across two beams
	// from between them lands on them, not on the ground)
	if (normal[1] > 0.7f)
	{
		const float up[3] = { 0.0f, 1.0f, 0.0f };
		float ghost_reach = reach_along(axes, half, up);

		for (int pass = 0; pass < 8; pass++)
		{
			float highest_top = -1e30f;

			for (int p = 0; p < build->draft.count; p++)
			{
				const wb_draft_piece_t *other = &build->draft.pieces[p];

				// (overlapping, not merely touching)
				if (boxes_touch(ghost, other, -0.004f))
				{
					float other_half[3];
					float other_axes[3][3];

					kind_half_size(&other->kind, other_half);
					piece_axes(other->rotation, other_axes);
					highest_top = SDL_max(highest_top, other->position[1] + reach_along(other_axes, other_half, up));
				}
			}
			if (highest_top < -1e29f)
			{
				break;
			}
			ghost->position[1] = highest_top + ghost_reach;
		}
	}
	build->ghost_shown = true;
}

// ---------------------------------------------------------------------------
// Drawing

static uint32_t mix_colors(uint32_t from, uint32_t to, float amount)
{
	uint32_t result = 0;

	for (int shift = 0; shift <= 16; shift += 8)
	{
		float first = (float)((from >> shift) & 0xff);
		float second = (float)((to >> shift) & 0xff);

		result |= (uint32_t)(first + (second - first) * amount + 0.5f) << shift;
	}
	return result;
}

static void draw_piece(wb_render_t *render, const wb_draft_piece_t *piece, uint32_t color)
{
	if (piece->kind.shape == WB_SHAPE_LOG)
	{
		const float scale[3] = { 0.5f * piece->kind.size[0], 0.5f * piece->kind.size[1], 0.5f * piece->kind.size[1] };

		wb_render_add_tapered(render, WB_MESH_PRISM, piece->position, piece->rotation, scale, piece->kind.size[2] / SDL_max(piece->kind.size[1], 0.001f),
			color);
	}
	else
	{
		const float scale[3] = { 0.5f * piece->kind.size[0], 0.5f * piece->kind.size[1], 0.5f * piece->kind.size[2] };

		wb_render_add(render, WB_MESH_BOX, piece->position, piece->rotation, scale, color);
	}
}

void wb_build_draw(const wb_build_t *build, wb_render_t *render)
{
	for (int p = 0; p < build->draft.count; p++)
	{
		const wb_draft_piece_t *piece = &build->draft.pieces[p];
		uint32_t color = MATERIAL_COLORS[piece->kind.material];

		// (the selected ones blue; the one under the cursor lit up: Delete
		// takes it away)
		if (build->selected[p])
		{
			color = mix_colors(color, 0x70b0ff, 0.45f);
		}
		if (p == build->hovered)
		{
			color = mix_colors(color, 0xffe8a0, 0.45f);
		}
		draw_piece(render, piece, color);
	}
	if (build->ghost_shown)
	{
		// (green following the cursor, blue pinned)
		draw_piece(render, &build->ghost, mix_colors(MATERIAL_COLORS[build->ghost.kind.material], build->pinned ? 0x70b0ff : 0x9cff9c, 0.55f));
	}
}

// ---------------------------------------------------------------------------
// The window

static void constructions_section(wb_build_t *build, struct nk_context *context, float row, const wb_world_t *world, const float look_point[3]);

void wb_build_window(wb_build_t *build, struct nk_context *context, float picture_height, const wb_world_t *world, const float look_point[3])
{
	float font_height = context->style.font->height;
	float row = font_height + 8.0f;
	float scale = font_height / 15.0f;
	static const char *const shape_names[2] = { "box", "log" };

	if (nk_begin(context, "Pieces", nk_rect(10.0f * scale, 85.0f * scale, 300.0f * scale, SDL_max(picture_height - 100.0f * scale, 200.0f)),
		NK_WINDOW_BORDER | NK_WINDOW_MOVABLE | NK_WINDOW_SCALABLE | NK_WINDOW_TITLE | NK_WINDOW_MINIMIZABLE))
	{
		char line[128];

		nk_layout_row_dynamic(context, row, 1);
		SDL_snprintf(line, sizeof(line), "%d pieces - R, shift R, alt R turn", build->draft.count);
		nk_label(context, line, NK_TEXT_LEFT);
		nk_label(context, "Del: take away, alt click: pick up", NK_TEXT_LEFT);
		nk_label(context, "Arrows, PgUp/PgDn: move (shift x10)", NK_TEXT_LEFT);
		nk_label(context, "Enter: put down, right click: let go", NK_TEXT_LEFT);
		if (build->message[0] != '\0')
		{
			nk_label(context, build->message, NK_TEXT_LEFT);
		}
		nk_layout_row_dynamic(context, row + 4.0f, 3);
		if (nk_button_label(context, "Undo"))
		{
			wb_build_undo(build);
		}
		if (nk_button_label(context, "Redo"))
		{
			wb_build_redo(build);
		}
		if (nk_button_label(context, "Clear"))
		{
			wb_build_clear(build);
		}
		// The piece in hand: where (in centimeters, moved here it is pinned)
		// and its turns
		if (nk_tree_push(context, NK_TREE_TAB, "In hand", NK_MAXIMIZED))
		{
			static const char *const position_labels[3] = { "#x", "#y", "#z" };
			static const char *const axis_labels[3] = { "length", "vertical", "width" };

			nk_layout_row_dynamic(context, row, 1);
			if (!build->holding)
			{
				nk_label(context, "Empty: click selects, a preset takes one", NK_TEXT_LEFT);
			}
			else if (build->ghost_shown)
			{
				nk_label(context, build->pinned ? "Pinned (right click: follow the cursor)" : "Following the cursor", NK_TEXT_LEFT);
				for (int k = 0; k < 3; k++)
				{
					float centimeters = build->ghost.position[k] * 100.0f;
					float before = centimeters;

					nk_property_float(context, position_labels[k], -100000.0f, &centimeters, 100000.0f, 1.0f, 0.5f);
					if (centimeters != before)
					{
						build->ghost.position[k] = centimeters / 100.0f;
						build->pinned = true;
					}
				}
			}
			nk_property_float(context, "#turn by (degrees)", 0.1f, &build->turn_degrees, 180.0f, 5.0f, 0.5f);
			nk_layout_row_dynamic(context, row + 4.0f, 3);
			for (int axis = 0; axis < 3; axis++)
			{
				// (the vertical first, as the keys go)
				int turned = axis == 0 ? 1 : (axis == 1 ? 0 : 2);

				nk_label(context, axis_labels[turned], NK_TEXT_LEFT);
				if (nk_button_label(context, "-"))
				{
					wb_build_turn(build, turned, -1.0f);
				}
				if (nk_button_label(context, "+"))
				{
					wb_build_turn(build, turned, 1.0f);
				}
			}
			nk_tree_pop(context);
		}
		constructions_section(build, context, row, world, look_point);
		// The selection: turned round the world's axes, its foot kept
		if (nk_tree_push(context, NK_TREE_TAB, "Selection", NK_MAXIMIZED))
		{
			static const char *const world_axis_labels[3] = { "x", "vertical", "z" };

			nk_layout_row_dynamic(context, row, 1);
			SDL_snprintf(line, sizeof(line), "%d selected (click, shift click: module)", build->selected_count);
			nk_label(context, line, NK_TEXT_LEFT);
			nk_layout_row_dynamic(context, row + 4.0f, 2);
			if (nk_button_label(context, "All"))
			{
				wb_build_select_all(build);
			}
			if (nk_button_label(context, "None"))
			{
				wb_build_select_none(build);
			}
			nk_layout_row_dynamic(context, row + 4.0f, 3);
			for (int axis = 0; axis < 3; axis++)
			{
				int turned = axis == 0 ? 1 : (axis == 1 ? 0 : 2);

				nk_label(context, world_axis_labels[turned], NK_TEXT_LEFT);
				if (nk_button_label(context, "-"))
				{
					wb_build_turn_selection(build, turned, -1.0f);
				}
				if (nk_button_label(context, "+"))
				{
					wb_build_turn_selection(build, turned, 1.0f);
				}
			}
			nk_tree_pop(context);
		}
		// The presets
		if (nk_tree_push(context, NK_TREE_TAB, "Presets", NK_MAXIMIZED))
		{
			nk_layout_row_dynamic(context, row, 1);
			for (int i = 0; i < build->preset_count; i++)
			{
				nk_bool selected = build->selected_preset == i;

				if (nk_selectable_label(context, build->presets[i].name, NK_TEXT_LEFT, &selected))
				{
					// (clicked: taken in hand, even when it was the one)
					build->selected_preset = i;
					build->holding = true;
					wb_build_select_none(build);
				}
			}
			nk_tree_pop(context);
		}
		// Any piece, made up here (in centimeters)
		if (nk_tree_push(context, NK_TREE_TAB, "Made up", NK_MAXIMIZED))
		{
			wb_piece_kind_t *kind = &build->made_up;
			nk_bool selected = build->selected_preset < 0;
			int shape = (int)kind->shape;
			int material = (int)kind->material;
			float centimeters[3] = { kind->size[0] * 100.0f, kind->size[1] * 100.0f, kind->size[2] * 100.0f };
			const char *labels[2][3] = { { "#length x", "#height y", "#width z" }, { "#length", "#diameter", "#other end" } };

			nk_layout_row_dynamic(context, row, 1);
			if (nk_selectable_label(context, "Use this piece", NK_TEXT_LEFT, &selected))
			{
				build->selected_preset = -1;
				build->holding = true;
				wb_build_select_none(build);
			}
			nk_layout_row_dynamic(context, row, 2);
			shape = nk_combo(context, shape_names, 2, shape, (int)row, nk_vec2(150.0f * scale, 3.0f * row));
			material = nk_combo(context, wreck_file_material_names, WRECK_MATERIAL_COUNT, material, (int)row, nk_vec2(150.0f * scale, 4.0f * row));
			kind->shape = (wb_shape_t)shape;
			kind->material = (wreck_material_t)material;
			nk_layout_row_dynamic(context, row, 1);
			for (int k = 0; k < 3; k++)
			{
				nk_property_float(context, labels[kind->shape][k], 0.5f, &centimeters[k], 2000.0f, 0.5f, 0.2f);
				kind->size[k] = centimeters[k] / 100.0f;
			}
			nk_layout_row_begin(context, NK_DYNAMIC, row, 2);
			nk_layout_row_push(context, 0.6f);
			nk_edit_string(context, NK_EDIT_FIELD, build->new_preset_name, &build->new_preset_name_length, (int)sizeof(build->new_preset_name) - 1,
				nk_filter_default);
			nk_layout_row_push(context, 0.4f);
			if (nk_button_label(context, "Save preset"))
			{
				char name[48];

				SDL_memcpy(name, build->new_preset_name, (size_t)build->new_preset_name_length);
				name[build->new_preset_name_length] = '\0';
				save_preset(build, name);
			}
			nk_layout_row_end(context);
			nk_tree_pop(context);
		}
	}
	nk_end(context);
}

// ---------------------------------------------------------------------------
// Putting it up

// The link two touching pieces get, by their materials: glass sits in
// glazing; brick or stone in mortar; wood on wood is nailed, or two logs
// notched into each other
static wreck_link_type_t link_between(const wb_draft_piece_t *first, const wb_draft_piece_t *second)
{
	wreck_material_t a = first->kind.material;
	wreck_material_t b = second->kind.material;

	if (a == WRECK_MATERIAL_GLASS || b == WRECK_MATERIAL_GLASS)
	{
		return WRECK_LINK_GLAZING;
	}
	if (a == WRECK_MATERIAL_BRICK || b == WRECK_MATERIAL_BRICK)
	{
		return WRECK_LINK_MORTAR;
	}
	if (first->kind.shape == WB_SHAPE_LOG && second->kind.shape == WB_SHAPE_LOG)
	{
		return WRECK_LINK_NOTCH;
	}
	return WRECK_LINK_NAILS;
}

// The links Play makes, each found told: where pieces touch, in the middle
// of where they meet; a piece set in the ground where its foot is on it
typedef void (*link_found_t)(void *user, int piece_a, int piece_b, const float point[3], wreck_link_type_t type);

// A board: a wooden box thinner than a beam somewhere (wreck_mesh.h: drawn
// a board gap smaller every way)
static bool is_board(const wb_draft_piece_t *piece)
{
	const float *size = piece->kind.size;

	return piece->kind.material == WRECK_MATERIAL_WOOD && piece->kind.shape == WB_SHAPE_BOX
		&& 0.5f * SDL_min(size[0], SDL_min(size[1], size[2])) < WRECK_MESH_BEAM_HALF_THICKNESS;
}

static void find_links(const wb_draft_t *draft, const wb_world_t *world, link_found_t found, void *user)
{
	for (int a = 0; a < draft->count; a++)
	{
		const wb_draft_piece_t *first = &draft->pieces[a];
		float half_a[3];
		float radius_a;

		kind_half_size(&first->kind, half_a);
		radius_a = wb_vector_length(half_a);
		for (int b = a + 1; b < draft->count; b++)
		{
			const wb_draft_piece_t *second = &draft->pieces[b];
			float half_b[3];
			float between[3];
			float on_first[3];
			float on_second[3];

			kind_half_size(&second->kind, half_b);
			wb_vector_subtract(second->position, first->position, between);
			// (quickly, by their round reach, before the full test)
			if (wb_vector_length(between) > radius_a + wb_vector_length(half_b) + TOUCH_METERS || !boxes_touch(first, second, TOUCH_METERS))
			{
				continue;
			}
			// (two boards: as they are seen, each drawn a board gap smaller
			// (the game's wrecks.c), a gap between them unless they go into
			// each other: linked only then, nailed to what holds them, not
			// to one another)
			if (is_board(first) && is_board(second) && !boxes_touch(first, second, -BOARDS_OVERLAP_METERS))
			{
				continue;
			}
			// (where they meet: each's point nearest the other's, again and
			// again from the second's middle, till the two settle on the
			// nearest pair, or a point in both if they go into each other; a
			// rafter on a gable log's end meets it there, far from either's
			// middle)
			SDL_memcpy(on_second, second->position, sizeof(on_second));
			for (int pass = 0; pass < LINK_POINT_PASSES; pass++)
			{
				nearest_on_piece(first, on_second, on_first);
				nearest_on_piece(second, on_first, on_second);
			}
			for (int k = 0; k < 3; k++)
			{
				on_first[k] = 0.5f * (on_first[k] + on_second[k]);
			}
			found(user, a, b, on_first, link_between(first, second));
		}
		{
			float foot = piece_foot(first);
			// (on the ground, or on its floor: a slab never moves)
			bool on_floor = false;

			for (int f = 0; f < draft->floor_count && !on_floor; f++)
			{
				const wreck_file_slab_t *slab = &draft->floor[f];
				float top = slab->position[1] + slab->half_size[1];
				float reach = wb_vector_length(slab->half_size);

				on_floor = SDL_fabsf(foot - top) <= GROUND_METERS && SDL_fabsf(first->position[0] - slab->position[0]) <= reach
					&& SDL_fabsf(first->position[2] - slab->position[2]) <= reach;
			}
			if (on_floor || foot <= wb_world_terrain_height(world, first->position[0], first->position[2]) + GROUND_METERS)
			{
				const float point[3] = { first->position[0], foot, first->position[2] };

				found(user, a, WRECK_GROUND, point, WRECK_LINK_FOUNDATION);
			}
		}
	}
}

typedef struct
{
	wreck_model_t *model;
	int links;
} putting_up_t;

static void link_put_up(void *user, int piece_a, int piece_b, const float point[3], wreck_link_type_t type)
{
	putting_up_t *putting_up = user;

	if (wreck_model_add_link(putting_up->model, piece_a, piece_b, (b3Vec3){ point[0], point[1], point[2] }, type) >= 0)
	{
		putting_up->links++;
	}
}

int wb_build_put_up(const wb_build_t *build, wb_world_t *world)
{
	const wb_draft_t *draft = &build->draft;
	int number = -1;
	wreck_model_t *model;
	putting_up_t putting_up;

	if (draft->count == 0)
	{
		return -1;
	}
	model = wb_world_begin_building(world, "built:draft", &number);
	if (model == NULL)
	{
		return -1;
	}
	for (int p = 0; p < draft->count; p++)
	{
		const wb_draft_piece_t *piece = &draft->pieces[p];
		b3Vec3 position = { piece->position[0], piece->position[1], piece->position[2] };
		b3Quat rotation = { { piece->rotation[0], piece->rotation[1], piece->rotation[2] }, piece->rotation[3] };

		if (piece->kind.shape == WB_SHAPE_LOG)
		{
			wreck_model_add_tapered_log(model, position, rotation, 0.5f * piece->kind.size[1], 0.5f * piece->kind.size[2], 0.5f * piece->kind.size[0],
				piece->kind.material, wreck_file_look_color(piece->look));
		}
		else
		{
			wreck_model_add_box(model, position, rotation,
				(b3Vec3){ 0.5f * piece->kind.size[0], 0.5f * piece->kind.size[1], 0.5f * piece->kind.size[2] }, piece->kind.material,
				wreck_file_look_color(piece->look));
		}
	}
	putting_up.model = model;
	putting_up.links = 0;
	find_links(draft, world, link_put_up, &putting_up);
	wb_world_end_building(world, number);
	wb_world_plaster_building(world, number, draft->plaster, draft->plaster_count);
	wb_world_tile_building(world, number, draft->tiles, draft->tile_count);
	wb_world_look_building(world, number, draft->looks);
	wb_world_floor_building(world, number, draft->floor, draft->floor_count);
	SDL_Log("Builder: put up %d pieces, %d links", draft->count, putting_up.links);
	return number;
}

// ---------------------------------------------------------------------------
// Constructions: the draft as a .wreck, and back

// The middle of the draft's foot, in the world
static void draft_origin(const wb_draft_t *draft, float origin[3])
{
	float minimum[2] = { 1e30f, 1e30f };
	float maximum[2] = { -1e30f, -1e30f };

	origin[1] = 1e30f;
	for (int p = 0; p < draft->count; p++)
	{
		const wb_draft_piece_t *piece = &draft->pieces[p];

		minimum[0] = SDL_min(minimum[0], piece->position[0]);
		maximum[0] = SDL_max(maximum[0], piece->position[0]);
		minimum[1] = SDL_min(minimum[1], piece->position[2]);
		maximum[1] = SDL_max(maximum[1], piece->position[2]);
		origin[1] = SDL_min(origin[1], piece_foot(piece));
	}
	// (its floor's bottom the foot, if it has one: the slabs lie level)
	for (int f = 0; f < draft->floor_count; f++)
	{
		origin[1] = SDL_min(origin[1], draft->floor[f].position[1] - draft->floor[f].half_size[1]);
	}
	origin[0] = 0.5f * (minimum[0] + maximum[0]);
	origin[2] = 0.5f * (minimum[1] + maximum[1]);
}

typedef struct
{
	SDL_IOStream *file;
	float origin[3];
	int links;
} saving_t;

static void link_saved(void *user, int piece_a, int piece_b, const float point[3], wreck_link_type_t type)
{
	saving_t *saving = user;

	SDL_IOprintf(saving->file, "link = %d, %d, %s, %.4f %.4f %.4f\n", piece_a, piece_b, wreck_file_link_names[type], (double)(point[0] - saving->origin[0]),
		(double)(point[1] - saving->origin[1]), (double)(point[2] - saving->origin[2]));
	saving->links++;
}

// A name kept to what a file may be called (letters, digits, - _ and spaces)
static bool clean_name(const char *name, char *clean, size_t clean_size)
{
	size_t length = 0;

	for (const char *c = name; *c != '\0' && length + 1 < clean_size; c++)
	{
		if (SDL_isalnum((unsigned char)*c) || *c == '-' || *c == '_' || (*c == ' ' && length > 0))
		{
			clean[length++] = *c;
		}
	}
	while (length > 0 && clean[length - 1] == ' ')
	{
		length--;
	}
	clean[length] = '\0';
	return length > 0;
}

bool wb_build_save(wb_build_t *build, const wb_world_t *world, const char *name)
{
	char clean[64];
	char path[160];
	saving_t saving;

	if (build->draft.count == 0)
	{
		SDL_strlcpy(build->message, "Nothing to save", sizeof(build->message));
		return false;
	}
	if (!clean_name(name, clean, sizeof(clean)))
	{
		SDL_strlcpy(build->message, "Give it a name first", sizeof(build->message));
		return false;
	}
	SDL_CreateDirectory(WB_CONSTRUCTIONS_FOLDER);
	SDL_snprintf(path, sizeof(path), "%s/%s.wreck", WB_CONSTRUCTIONS_FOLDER, clean);
	saving.file = SDL_IOFromFile(path, "w");
	if (saving.file == NULL)
	{
		SDL_snprintf(build->message, sizeof(build->message), "Cannot write %s", path);
		return false;
	}
	draft_origin(&build->draft, saving.origin);
	saving.links = 0;
	SDL_IOprintf(saving.file, "; %s, built in WreckingBall's builder: %d pieces. See engine/wrecks.h for the form.\n\n[pieces]\n", clean,
		build->draft.count);
	for (int p = 0; p < build->draft.count; p++)
	{
		const wb_draft_piece_t *piece = &build->draft.pieces[p];
		const float *size = piece->kind.size;

		SDL_IOprintf(saving.file, "%s = %s, %.4f %.4f %.4f, %.6f %.6f %.6f %.6f, ", piece->kind.shape == WB_SHAPE_LOG ? "log" : "box",
			wreck_file_material_names[piece->kind.material], (double)(piece->position[0] - saving.origin[0]), (double)(piece->position[1] - saving.origin[1]),
			(double)(piece->position[2] - saving.origin[2]), (double)piece->rotation[0], (double)piece->rotation[1], (double)piece->rotation[2],
			(double)piece->rotation[3]);
		// (a box: its half sizes; a log: its two radii and its half length)
		if (piece->kind.shape == WB_SHAPE_LOG)
		{
			SDL_IOprintf(saving.file, "%.4f %.4f %.4f", (double)(0.5f * size[1]), (double)(0.5f * size[2]), (double)(0.5f * size[0]));
		}
		else if (piece->detail[2] > piece->detail[0])
		{
			SDL_IOprintf(saving.file, "%.4f %.4f %.4f, detail %.5f %.5f %.5f %.5f", (double)(0.5f * size[0]), (double)(0.5f * size[1]),
				(double)(0.5f * size[2]), (double)piece->detail[0], (double)piece->detail[1], (double)piece->detail[2], (double)piece->detail[3]);
		}
		else
		{
			SDL_IOprintf(saving.file, "%.4f %.4f %.4f", (double)(0.5f * size[0]), (double)(0.5f * size[1]), (double)(0.5f * size[2]));
		}
		if (piece->look > 0)
		{
			SDL_IOprintf(saving.file, ", look %d", piece->look);
		}
		SDL_IOprintf(saving.file, piece->lamp ? ", lamp\n" : "\n");
	}
	SDL_IOprintf(saving.file, "\n[links]\n");
	find_links(&build->draft, world, link_saved, &saving);
	// (the plaster's panels, the tiles', the shingles', the slates')
	for (int kind = 0; kind < 4; kind++)
	{
		const wreck_file_plaster_t *panels = kind == 0 ? build->draft.plaster : build->draft.tiles;
		int count = kind == 0 ? build->draft.plaster_count : build->draft.tile_count;
		bool any = false;

		for (int p = 0; p < count && !any; p++)
		{
			any = kind == 0 || panels[p].kind == kind - 1;
		}
		if (any)
		{
			static const char *const sections[4] = { "\n[plaster]\n", "\n[tiles]\n", "\n[shingles]\n", "\n[slates]\n" };

			SDL_IOprintf(saving.file, "%s", sections[kind]);
		}
		for (int p = 0; p < count; p++)
		{
			const wreck_file_plaster_t *panel = &panels[p];

			if (kind > 0 && panel->kind != kind - 1)
			{
				continue;
			}

			SDL_IOprintf(saving.file, "panel = %.4f %.4f %.4f, %.6f %.6f %.6f %.6f, %.4f %.4f, %.4f\n", (double)(panel->position[0] - saving.origin[0]),
				(double)(panel->position[1] - saving.origin[1]), (double)(panel->position[2] - saving.origin[2]), (double)panel->rotation[0],
				(double)panel->rotation[1], (double)panel->rotation[2], (double)panel->rotation[3], (double)panel->half_size[0],
				(double)panel->half_size[1], (double)panel->thickness);
		}
	}
	if (build->draft.floor_count > 0)
	{
		SDL_IOprintf(saving.file, "\n[floor]\n");
	}
	for (int f = 0; f < build->draft.floor_count; f++)
	{
		const wreck_file_slab_t *slab = &build->draft.floor[f];

		SDL_IOprintf(saving.file, "slab = %.4f %.4f %.4f, %.6f %.6f %.6f %.6f, %.4f %.4f %.4f\n", (double)(slab->position[0] - saving.origin[0]),
			(double)(slab->position[1] - saving.origin[1]), (double)(slab->position[2] - saving.origin[2]), (double)slab->rotation[0],
			(double)slab->rotation[1], (double)slab->rotation[2], (double)slab->rotation[3], (double)slab->half_size[0], (double)slab->half_size[1],
			(double)slab->half_size[2]);
	}
	if (build->draft.looks[0] != '\0')
	{
		SDL_IOprintf(saving.file, "\n[looks]\n%s", build->draft.looks);
	}
	if (!SDL_CloseIO(saving.file))
	{
		SDL_snprintf(build->message, sizeof(build->message), "Cannot write %s", path);
		return false;
	}
	SDL_snprintf(build->message, sizeof(build->message), "Saved %s: %d pieces, %d links", clean, build->draft.count, saving.links);
	build->constructions_looked_at = 0;
	return true;
}

typedef struct
{
	wb_draft_t *draft;
	int skipped;
} loading_t;

// The numbers of a value, as many as there are (up to most)
static int read_numbers(const char *text, float *numbers, int most)
{
	int count = 0;

	while (count < most)
	{
		char *end;
		float number;

		while (*text == ' ' || *text == '\t' || *text == ',')
		{
			text++;
		}
		number = SDL_strtod(text, &end);
		if (end == text)
		{
			break;
		}
		numbers[count++] = number;
		text = end;
	}
	return count;
}

static bool read_construction_key(void *user, const char *section, const char *key, const char *value)
{
	loading_t *loading = user;
	bool box = SDL_strcmp(key, "box") == 0;
	wb_draft_piece_t piece;
	int material = -1;
	const char *comma = SDL_strchr(value, ',');
	float numbers[10];
	int count;

	if (SDL_strcmp(section, "floor") == 0 && SDL_strcmp(key, "slab") == 0)
	{
		wreck_file_slab_t *slab;

		if (loading->draft->floor_count >= WRECK_FILE_SLABS_MAX || read_numbers(value, numbers, 10) != 10)
		{
			loading->skipped++;
			return true;
		}
		slab = &loading->draft->floor[loading->draft->floor_count++];
		SDL_memcpy(slab->position, numbers, sizeof(slab->position));
		SDL_memcpy(slab->rotation, numbers + 3, sizeof(slab->rotation));
		quaternion_normalize(slab->rotation);
		SDL_memcpy(slab->half_size, numbers + 7, sizeof(slab->half_size));
		return true;
	}
	if (SDL_strcmp(section, "looks") == 0)
	{
		char line[160];

		SDL_snprintf(line, sizeof(line), "%s = %s\n", key, value);
		SDL_strlcat(loading->draft->looks, line, sizeof(loading->draft->looks));
		return true;
	}
	if ((SDL_strcmp(section, "plaster") == 0 || SDL_strcmp(section, "tiles") == 0 || SDL_strcmp(section, "shingles") == 0
		|| SDL_strcmp(section, "slates") == 0) && SDL_strcmp(key, "panel") == 0)
	{
		bool tiles = SDL_strcmp(section, "plaster") != 0;
		int *count = tiles ? &loading->draft->tile_count : &loading->draft->plaster_count;
		wreck_file_plaster_t *panel;

		if (*count >= (tiles ? WB_DRAFT_TILES_MAX : WB_DRAFT_PLASTER_MAX) || read_numbers(value, numbers, 10) != 10)
		{
			loading->skipped++;
			return true;
		}
		panel = tiles ? &loading->draft->tiles[(*count)++] : &loading->draft->plaster[(*count)++];
		SDL_memcpy(panel->position, numbers, sizeof(panel->position));
		SDL_memcpy(panel->rotation, numbers + 3, sizeof(panel->rotation));
		quaternion_normalize(panel->rotation);
		panel->half_size[0] = numbers[7];
		panel->half_size[1] = numbers[8];
		panel->kind = SDL_strcmp(section, "shingles") == 0 ? WRECK_FILE_SHINGLES : (SDL_strcmp(section, "slates") == 0 ? WRECK_FILE_SLATES : WRECK_FILE_TILES);
		panel->thickness = numbers[9];
		return true;
	}
	if (SDL_strcmp(section, "pieces") != 0 || (!box && SDL_strcmp(key, "log") != 0))
	{
		return true;
	}
	for (int m = 0; m < WRECK_MATERIAL_COUNT && comma != NULL; m++)
	{
		size_t length = SDL_strlen(wreck_file_material_names[m]);
		const char *word = value;

		while (*word == ' ')
		{
			word++;
		}
		if ((size_t)(comma - word) >= length && SDL_strncasecmp(word, wreck_file_material_names[m], length) == 0)
		{
			material = m;
		}
	}
	count = comma != NULL ? read_numbers(comma + 1, numbers, 10) : 0;
	if (material < 0 || loading->draft->count >= WB_DRAFT_PIECES_MAX || (box && count != 10) || (!box && count != 9 && count != 10))
	{
		loading->skipped++;
		return true;
	}
	SDL_zero(piece);
	piece.kind.material = (wreck_material_t)material;
	for (int k = 0; k < 3; k++)
	{
		piece.position[k] = numbers[k];
	}
	for (int k = 0; k < 4; k++)
	{
		piece.rotation[k] = numbers[3 + k];
	}
	quaternion_normalize(piece.rotation);
	if (box)
	{
		const char *detail = SDL_strstr(comma, "detail");

		piece.kind.shape = WB_SHAPE_BOX;
		piece.kind.size[0] = 2.0f * numbers[7];
		piece.kind.size[1] = 2.0f * numbers[8];
		piece.kind.size[2] = 2.0f * numbers[9];
		if (detail != NULL && read_numbers(detail + 6, piece.detail, 4) != 4)
		{
			SDL_zeroa(piece.detail);
		}
	}
	else
	{
		// (one radius, or where it starts and ends; then the half length)
		bool tapered = count == 10;

		piece.kind.shape = WB_SHAPE_LOG;
		piece.kind.size[0] = 2.0f * numbers[tapered ? 9 : 8];
		piece.kind.size[1] = 2.0f * numbers[7];
		piece.kind.size[2] = 2.0f * numbers[tapered ? 8 : 7];
	}
	// (a board's look: ", look N")
	{
		const char *look = SDL_strstr(comma, "look");

		piece.look = look != NULL ? SDL_clamp(SDL_atoi(look + 4), 0, WRECK_FILE_LOOKS - 1) : 0;
	}
	// (a lamp: ", lamp")
	piece.lamp = SDL_strstr(comma, "lamp") != NULL;
	loading->draft->pieces[loading->draft->count++] = piece;
	return true;
}

bool wb_build_load(wb_build_t *build, const wb_world_t *world, const char *path, bool inserting, const float point[3])
{
	static wb_draft_t read;
	loading_t loading;
	float ground;
	int first;

	read.count = 0;
	read.plaster_count = 0;
	read.tile_count = 0;
	read.looks[0] = '\0';
	read.floor_count = 0;
	loading.draft = &read;
	loading.skipped = 0;
	if (!wb_ini_parse_file(path, read_construction_key, &loading) || read.count == 0)
	{
		SDL_snprintf(build->message, sizeof(build->message), "Cannot read %s", path);
		return false;
	}
	if (inserting && build->draft.count + read.count > WB_DRAFT_PIECES_MAX)
	{
		SDL_strlcpy(build->message, "No room for that many pieces", sizeof(build->message));
		return false;
	}
	keep_for_undo(build);
	if (!inserting)
	{
		build->draft.count = 0;
		build->draft.plaster_count = 0;
		build->draft.tile_count = 0;
		SDL_strlcpy(build->draft.looks, read.looks, sizeof(build->draft.looks));
		build->draft.floor_count = 0;
	}
	// (its foot's middle on the ground at the point)
	ground = wb_world_terrain_height(world, point[0], point[2]);
	for (int p = 0; p < read.plaster_count && build->draft.plaster_count < WB_DRAFT_PLASTER_MAX; p++)
	{
		wreck_file_plaster_t *panel = &build->draft.plaster[build->draft.plaster_count++];

		*panel = read.plaster[p];
		panel->position[0] += point[0];
		panel->position[1] += ground;
		panel->position[2] += point[2];
	}
	for (int p = 0; p < read.tile_count && build->draft.tile_count < WB_DRAFT_TILES_MAX; p++)
	{
		wreck_file_plaster_t *panel = &build->draft.tiles[build->draft.tile_count++];

		*panel = read.tiles[p];
		panel->position[0] += point[0];
		panel->position[1] += ground;
		panel->position[2] += point[2];
	}
	for (int f = 0; f < read.floor_count && build->draft.floor_count < WRECK_FILE_SLABS_MAX; f++)
	{
		wreck_file_slab_t *slab = &build->draft.floor[build->draft.floor_count++];

		*slab = read.floor[f];
		slab->position[0] += point[0];
		slab->position[1] += ground;
		slab->position[2] += point[2];
	}
	first = build->draft.count;
	for (int p = 0; p < read.count; p++)
	{
		wb_draft_piece_t *piece = &build->draft.pieces[build->draft.count++];

		*piece = read.pieces[p];
		piece->position[0] += point[0];
		piece->position[1] += ground;
		piece->position[2] += point[2];
	}
	// (inserted: selected, to be moved and turned into place, the hand emptied)
	wb_build_select_none(build);
	if (inserting)
	{
		for (int p = first; p < build->draft.count; p++)
		{
			build->selected[p] = true;
		}
		build->selected_count = build->draft.count - first;
		build->holding = false;
		build->pinned = false;
		build->ghost_shown = false;
	}
	build->hovered = -1;
	if (loading.skipped > 0)
	{
		SDL_snprintf(build->message, sizeof(build->message), "%d pieces, %d I could not read", read.count, loading.skipped);
	}
	else
	{
		SDL_snprintf(build->message, sizeof(build->message), "%s %d pieces", inserting ? "Inserted" : "Loaded", read.count);
	}
	return true;
}

// What is in constructions/, looked at again every two seconds
static void look_at_constructions(wb_build_t *build)
{
	char **matches;
	int match_count = 0;

	if (build->constructions_looked_at != 0 && SDL_GetTicks() - build->constructions_looked_at < 2000)
	{
		return;
	}
	build->constructions_looked_at = SDL_GetTicks();
	build->construction_count = 0;
	matches = SDL_GlobDirectory(WB_CONSTRUCTIONS_FOLDER, "*.wreck", 0, &match_count);
	if (matches == NULL)
	{
		return;
	}
	for (int i = 0; i < match_count && build->construction_count < WB_CONSTRUCTIONS_LISTED; i++)
	{
		char *name = build->constructions[build->construction_count++];
		char *dot;

		SDL_strlcpy(name, matches[i], sizeof(build->constructions[0]));
		dot = SDL_strrchr(name, '.');
		if (dot != NULL)
		{
			*dot = '\0';
		}
	}
	SDL_free(matches);
	// (in order, by name)
	SDL_qsort(build->constructions, (size_t)build->construction_count, sizeof(build->constructions[0]),
		(int (*)(const void *, const void *))SDL_strcmp);
}

// The window's section for constructions
static void constructions_section(wb_build_t *build, struct nk_context *context, float row, const wb_world_t *world, const float look_point[3])
{
	char name[64];
	char path[160];

	if (!nk_tree_push(context, NK_TREE_TAB, "Constructions", NK_MAXIMIZED))
	{
		return;
	}
	look_at_constructions(build);
	nk_layout_row_dynamic(context, row, 1);
	nk_edit_string(context, NK_EDIT_FIELD, build->construction_name, &build->construction_name_length, (int)sizeof(build->construction_name) - 1,
		nk_filter_default);
	SDL_memcpy(name, build->construction_name, (size_t)build->construction_name_length);
	name[build->construction_name_length] = '\0';
	SDL_snprintf(path, sizeof(path), "%s/%s.wreck", WB_CONSTRUCTIONS_FOLDER, name);
	nk_layout_row_dynamic(context, row + 4.0f, 3);
	if (nk_button_label(context, "Save"))
	{
		wb_build_save(build, world, name);
	}
	if (nk_button_label(context, "Load"))
	{
		wb_build_load(build, world, path, false, look_point);
	}
	if (nk_button_label(context, "Insert"))
	{
		wb_build_load(build, world, path, true, look_point);
	}
	// (one picked: its name in the field)
	nk_layout_row_dynamic(context, row, 1);
	for (int i = 0; i < build->construction_count; i++)
	{
		nk_bool picked = SDL_strcmp(build->constructions[i], name) == 0;

		if (nk_selectable_label(context, build->constructions[i], NK_TEXT_LEFT, &picked))
		{
			SDL_strlcpy(build->construction_name, build->constructions[i], sizeof(build->construction_name));
			build->construction_name_length = (int)SDL_strlen(build->construction_name);
		}
	}
	nk_tree_pop(context);
}
