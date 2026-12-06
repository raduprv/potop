// plaster.c - plaster over a building's frame, only looks (see plaster.h)

#include "plaster.h"

#include <math.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>

#define PI_F 3.14159265358979f
#define PLASTER_COLOR 0xe6e0d4u
#define PLASTER_CHARRED_COLOR 0x3a3430u
#define PLASTER_HOLD_METERS 0.4f        // what is farther than this straight behind a bit does not hold it (a wall's thickness)
#define PLASTER_MOVED_CRACKS 3.0f       // a bit moved this many crack_meters from where it was put up: it comes off
#define PLASTER_DUST_SHARE 0.15f        // of the bits that fall, a puff of dust each
#define PLASTER_SHARDS_MOST 3           // a bit falls as one to this many uneven shards
#define PLASTER_SETTLE_UPDATES 30       // a building settles this many updates after it is put up: then where its bits are counts as put up
#define BOUNDS_MARGIN_METERS 1.0f       // more than a bit's own size, round the box of where the bits have been

typedef struct
{
	int holder;                        // the piece holding it, -1: none (it falls at once)
	float local_position[3];           // its middle in the holder's frame, as put up
	float local_rotation[4];
	float holder_sizes[3];             // the holder's half sizes as put up (a log: its half length): cut, it falls
	float half_extents[3];             // across, up, half the board's thickness
	float panel_place[2];              // its middle on its panel: meters across and up from its corner (where its pictures go)
	float rest_position[3];            // where it was put up
	float position[3];                 // where it is now
	float rotation[4];
	float previous_position[3];        // where it was before the step it last moved in (moved_step: fragments_step's)
	float previous_rotation[4];
	uint32_t moved_step;
	int beside[2];                     // the next bit across and up on its panel, -1: none
	float beside_rest[2];              // how far they were apart as put up
	uint32_t color;
	float edge_turn;                   // its uneven slab turned this much about the face's out (radians)
	uint8_t slab;                      // which of the uneven slabs (0 to 2)
	bool on_edge;                      // at its panel's edge: drawn square, not to stick out past it
	bool fallen;
} plaster_cell_t;

struct plaster_s
{
	plaster_cell_t *cells;
	int count;
	int left;                          // not fallen yet
	int updates;                       // since it was put up (till PLASTER_SETTLE_UPDATES)
	uint32_t random_state;
	uint32_t shard_color;              // what falls off (the settings', as of the last update)
	float shard_picture_meters;        // and the meters its pictures cover (0: plain)
	int pictures;                      // its colour's set of pictures (fragments.h)
	fragments_tracks_t tracks;         // the thrown things, where they were at the last update
	// A box round everywhere a bit has ever been (it only grows): a thrown
	// thing passing outside it is not tried against every bit
	float bounds_low[3];
	float bounds_high[3];
	bool bounds_known;
};

static void grow_bounds(plaster_t *plaster, const float position[3])
{
	for (int k = 0; k < 3; k++)
	{
		if (!plaster->bounds_known || position[k] < plaster->bounds_low[k])
		{
			plaster->bounds_low[k] = position[k];
		}
		if (!plaster->bounds_known || position[k] > plaster->bounds_high[k])
		{
			plaster->bounds_high[k] = position[k];
		}
	}
	plaster->bounds_known = true;
}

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

static float random_unit(plaster_t *plaster)
{
	plaster->random_state = plaster->random_state * 1664525u + 1013904223u;
	return (float)(plaster->random_state >> 8) / 16777216.0f;
}

static float random_between(plaster_t *plaster, float low, float high)
{
	return low + (high - low) * random_unit(plaster);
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

void plaster_settings_default(plaster_settings_t *settings)
{
	settings->cell_size = 0.2f;
	settings->crack_meters = 0.01f;
	settings->blast_reach = 2.5f;
	settings->hole_scale = 1.3f;
	settings->fire_reach = 0.5f;
	settings->texture_meters = 2.6f;
	settings->textured = false;
	settings->shard_color = PLASTER_COLOR;
	plaster_settings_set(settings, "colors", "sage ochre cream pink blue salmon");
}

bool plaster_settings_set(plaster_settings_t *settings, const char *key, const char *value)
{
	float number = (float)atof(value);

	if (strcmp(key, "cell_size") == 0)
	{
		settings->cell_size = maxf(number, 0.02f);
	}
	else if (strcmp(key, "crack_meters") == 0)
	{
		settings->crack_meters = number;
	}
	else if (strcmp(key, "blast_reach") == 0)
	{
		settings->blast_reach = number;
	}
	else if (strcmp(key, "hole_scale") == 0)
	{
		settings->hole_scale = number;
	}
	else if (strcmp(key, "fire_reach") == 0)
	{
		settings->fire_reach = number;
	}
	else if (strcmp(key, "texture_meters") == 0)
	{
		settings->texture_meters = maxf(number, 0.05f);
	}
	else if (strcmp(key, "colors") == 0)
	{
		const char *cursor = value;

		settings->color_count = 0;
		while (*cursor != '\0' && settings->color_count < PLASTER_COLORS_MAX)
		{
			size_t length;

			while (*cursor == ' ' || *cursor == '\t' || *cursor == ',')
			{
				cursor++;
			}
			length = strcspn(cursor, " \t,");
			if (length == 0)
			{
				break;
			}
			length = length < PLASTER_COLOR_NAME_LENGTH - 1 ? length : PLASTER_COLOR_NAME_LENGTH - 1;
			memcpy(settings->colors[settings->color_count], cursor, length);
			settings->colors[settings->color_count][length] = '\0';
			settings->color_count++;
			cursor += strcspn(cursor, " \t,");
		}
	}
	else
	{
		return false;
	}
	return true;
}

int plaster_color_find(const plaster_settings_t *settings, const char *name)
{
	for (int c = 0; c < settings->color_count; c++)
	{
		if (strcmp(settings->colors[c], name) == 0)
		{
			return c;
		}
	}
	return 0;
}

int plaster_color_pictures(int color)
{
	return color <= 0 || color >= PLASTER_COLORS_MAX ? FRAGMENT_PICTURES_PLASTER : FRAGMENT_PICTURES_PLASTERS + color - 1;
}

void plaster_color_paths(const plaster_settings_t *settings, int color, char paths[3][128])
{
	static const char *const suffixes[3] = { "color", "normal", "arm" };
	const char *name = color >= 0 && color < settings->color_count ? settings->colors[color] : "sage";

	for (int k = 0; k < 3; k++)
	{
		snprintf(paths[k], 128, "props/textures/house_plaster_%s_%s.png", name, suffixes[k]);
	}
}

bool plaster_pictures_are_plaster(int pictures)
{
	return pictures == FRAGMENT_PICTURES_PLASTER
		|| (pictures >= FRAGMENT_PICTURES_PLASTERS && pictures < FRAGMENT_PICTURES_PLASTERS + PLASTER_COLORS_MAX - 1);
}

void plaster_set_pictures(plaster_t *plaster, int pictures)
{
	if (plaster != NULL)
	{
		plaster->pictures = pictures;
	}
}

static void piece_sizes(const wreck_piece_t *piece, float sizes[3])
{
	if (piece->shape == WRECK_PIECE_LOG)
	{
		sizes[0] = piece->half_length;
		sizes[1] = piece->radius;
		sizes[2] = 0.0f;
	}
	else
	{
		sizes[0] = piece->half_extents.x;
		sizes[1] = piece->half_extents.y;
		sizes[2] = piece->half_extents.z;
	}
}

// How far along a ray (from a point, a way) it goes into a piece, if it
// does within a reach (a log as the box round it)
static bool ray_into_piece(const wreck_model_t *model, int piece_index, b3Transform transform, b3Vec3 from, b3Vec3 direction, float reach,
	float *distance)
{
	const wreck_piece_t *piece = &model->pieces[piece_index];
	b3Vec3 local_from = b3InvTransformPoint(transform, from);
	b3Vec3 local_direction = b3InvRotateVector(transform.q, direction);
	float half[3];
	float start[3] = { local_from.x, local_from.y, local_from.z };
	float way[3] = { local_direction.x, local_direction.y, local_direction.z };
	float enter = 0.0f;
	float leave = reach;

	if (piece->shape == WRECK_PIECE_LOG)
	{
		half[0] = piece->half_length;
		half[1] = maxf(piece->radius_start, piece->radius_end);
		half[2] = half[1];
	}
	else
	{
		half[0] = piece->half_extents.x;
		half[1] = piece->half_extents.y;
		half[2] = piece->half_extents.z;
	}
	for (int k = 0; k < 3; k++)
	{
		float near_side;
		float far_side;

		if (fabsf(way[k]) < 1e-6f)
		{
			if (start[k] < -half[k] || start[k] > half[k])
			{
				return false;
			}
			continue;
		}
		near_side = (-half[k] - start[k]) / way[k];
		far_side = (half[k] - start[k]) / way[k];
		if (near_side > far_side)
		{
			float swap = near_side;

			near_side = far_side;
			far_side = swap;
		}
		enter = maxf(enter, near_side);
		leave = minf(leave, far_side);
	}
	if (enter > leave)
	{
		return false;
	}
	*distance = enter;
	return true;
}

// The model's pieces as they stand, looked up once for the many bits put
// up at a time (each of them was asking every piece of the building where
// it was): where each is and how near a point must be for it to be in the
// way at all, and the ones near the wall being covered now
typedef struct
{
	b3Transform *transforms;
	float *bounds;                     // (under 0: gone or crushed)
	int *near;
	int near_count;
	int *close;                        // of the near ones, those by the row being covered
	int close_count;
	float (*halves)[3];                // each one's box, as the rays are tried against it
} holder_search_t;

static float holder_bound(const wreck_piece_t *piece)
{
	float sizes[3];

	piece_sizes(piece, sizes);
	return sqrtf(sizes[0] * sizes[0] + sizes[1] * sizes[1] + sizes[2] * sizes[2]) + (piece->shape == WRECK_PIECE_LOG ? 1.5f * piece->radius : 0.0f)
		+ PLASTER_HOLD_METERS;
}

static void search_end(holder_search_t *search)
{
	free(search->transforms);
	free(search->bounds);
	free(search->near);
	free(search->close);
	free(search->halves);
	memset(search, 0, sizeof(*search));
}

// False (and nothing kept) with no memory: every piece is then asked, as before
static bool search_begin(holder_search_t *search, const wreck_model_t *model)
{
	size_t count = (size_t)(model->piece_count > 1 ? model->piece_count : 1);

	search->transforms = malloc(sizeof(b3Transform) * count);
	search->bounds = malloc(sizeof(float) * count);
	search->near = malloc(sizeof(int) * count);
	search->close = malloc(sizeof(int) * count);
	search->halves = malloc(sizeof(*search->halves) * count);
	search->near_count = 0;
	search->close_count = 0;
	if (search->transforms == NULL || search->bounds == NULL || search->near == NULL || search->close == NULL || search->halves == NULL)
	{
		search_end(search);
		return false;
	}
	for (int p = 0; p < model->piece_count; p++)
	{
		const wreck_piece_t *piece = &model->pieces[p];

		search->bounds[p] = piece->group == WRECK_GONE || piece->crushed ? -1.0f : holder_bound(piece);
		search->transforms[p] = wreck_model_piece_transform(model, p);
		if (piece->shape == WRECK_PIECE_LOG)
		{
			search->halves[p][0] = piece->half_length;
			search->halves[p][1] = maxf(piece->radius_start, piece->radius_end);
			search->halves[p][2] = search->halves[p][1];
		}
		else
		{
			search->halves[p][0] = piece->half_extents.x;
			search->halves[p][1] = piece->half_extents.y;
			search->halves[p][2] = piece->half_extents.z;
		}
	}
	return true;
}

// The pieces that can be in the way of anything within reach of a point (a
// wall's middle and half its diagonal), in their order
static void search_near(holder_search_t *search, const wreck_model_t *model, b3Vec3 middle, float reach)
{
	search->near_count = 0;
	for (int p = 0; p < model->piece_count; p++)
	{
		b3Vec3 away = b3Sub(search->transforms[p].p, middle);
		float bound = search->bounds[p] + reach;

		if (search->bounds[p] >= 0.0f && b3Dot(away, away) <= bound * bound)
		{
			search->near[search->near_count++] = p;
		}
	}
}

// Of those, the ones that can be in the way of anything within reach of a
// row across the wall (from a point to another), in their order: a wall
// the size of the building has nearly all its pieces near
static void search_close(holder_search_t *search, b3Vec3 from, b3Vec3 to, float reach)
{
	b3Vec3 along = b3Sub(to, from);
	float length_squared = b3Dot(along, along);

	search->close_count = 0;
	for (int n = 0; n < search->near_count; n++)
	{
		int p = search->near[n];
		b3Vec3 away = b3Sub(search->transforms[p].p, from);
		float share = length_squared > 1e-12f ? b3Dot(away, along) / length_squared : 0.0f;
		float bound = search->bounds[p] + reach;

		share = share < 0.0f ? 0.0f : share > 1.0f ? 1.0f : share;
		away = b3Sub(away, b3MulSV(share, along));
		if (b3Dot(away, away) <= bound * bound)
		{
			// (and the row passes within that of its box, not only of the
			// ball round it: a long beam's ball takes in half the roof)
			b3Vec3 local_from = b3InvTransformPoint(search->transforms[p], from);
			b3Vec3 local_along = b3InvRotateVector(search->transforms[p].q, along);
			float start[3] = { local_from.x, local_from.y, local_from.z };
			float way[3] = { local_along.x, local_along.y, local_along.z };
			float enter = 0.0f;
			float leave = 1.0f;
			bool passes = true;

			for (int k = 0; k < 3 && passes; k++)
			{
				float half = search->halves[p][k] + PLASTER_HOLD_METERS + reach;

				if (fabsf(way[k]) < 1e-9f)
				{
					passes = start[k] >= -half && start[k] <= half;
				}
				else
				{
					float first = (-half - start[k]) / way[k];
					float second = (half - start[k]) / way[k];

					enter = maxf(enter, minf(first, second));
					leave = minf(leave, maxf(first, second));
					passes = enter <= leave;
				}
			}
			if (passes)
			{
				search->close[search->close_count++] = p;
			}
		}
	}
}

// The piece that holds a bit: the first straight behind its middle (from
// its back face, a wall's thickness deep), -1 if nothing is there (plaster
// on nothing does not stay up). search: the pieces near, looked up ahead
// (NULL: all of them asked)
static int find_holder(const wreck_model_t *model, const holder_search_t *search, b3Vec3 middle, b3Vec3 out, float thickness)
{
	b3Vec3 back = b3Sub(middle, b3MulSV(0.5f * thickness, out));
	b3Vec3 inward = b3MulSV(-1.0f, out);
	float nearest = PLASTER_HOLD_METERS;
	int found = -1;

	int count = search != NULL ? search->close_count : model->piece_count;

	for (int n = 0; n < count; n++)
	{
		int p = search != NULL ? search->close[n] : n;
		b3Transform transform;
		float distance;
		float bound;
		b3Vec3 away;

		// (not near enough to be in the way at all: no ray. The ones looked
		// up ahead are all there, and the piece itself is not read for it)
		if (search != NULL)
		{
			bound = search->bounds[p];
			away = b3Sub(search->transforms[p].p, back);
			if (b3Dot(away, away) > bound * bound)
			{
				continue;
			}
			transform = search->transforms[p];
		}
		else
		{
			const wreck_piece_t *piece = &model->pieces[p];

			if (piece->group == WRECK_GONE || piece->crushed)
			{
				continue;
			}
			bound = holder_bound(piece);
			transform = wreck_model_piece_transform(model, p);
			away = b3Sub(transform.p, back);
			if (b3Dot(away, away) > bound * bound)
			{
				continue;
			}
		}
		if (ray_into_piece(model, p, transform, back, inward, PLASTER_HOLD_METERS, &distance) && distance < nearest)
		{
			nearest = distance;
			found = p;
		}
	}
	return found;
}

// A bit given to what is straight behind it as it is now; false if nothing is
static bool hold(plaster_cell_t *cell, const wreck_model_t *model, const holder_search_t *search)
{
	b3Quat turn = { { cell->rotation[0], cell->rotation[1], cell->rotation[2] }, cell->rotation[3] };
	b3Vec3 place = { cell->position[0], cell->position[1], cell->position[2] };
	b3Vec3 out = b3RotateVector(turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });
	b3Transform holder;
	b3Vec3 local;
	b3Quat local_turn;

	cell->holder = find_holder(model, search, place, out, 2.0f * cell->half_extents[2]);
	if (cell->holder < 0)
	{
		return false;
	}
	holder = wreck_model_piece_transform(model, cell->holder);
	local = b3InvTransformPoint(holder, place);
	local_turn = b3MulQuat(b3Conjugate(holder.q), turn);
	cell->local_position[0] = local.x;
	cell->local_position[1] = local.y;
	cell->local_position[2] = local.z;
	cell->local_rotation[0] = local_turn.v.x;
	cell->local_rotation[1] = local_turn.v.y;
	cell->local_rotation[2] = local_turn.v.z;
	cell->local_rotation[3] = local_turn.s;
	piece_sizes(&model->pieces[cell->holder], cell->holder_sizes);
	return true;
}

plaster_t *plaster_create(const plaster_settings_t *settings, const wreck_model_t *model, const wreck_file_plaster_t *panels, int count)
{
	plaster_t *plaster = calloc(1, sizeof(*plaster));
	float cell_size = settings->cell_size;
	holder_search_t search;
	bool searching;
	int total = 0;

	if (plaster == NULL)
	{
		return NULL;
	}
	for (int i = 0; i < count; i++)
	{
		int across = (int)ceilf(2.0f * panels[i].half_size[0] / cell_size);
		int up = (int)ceilf(2.0f * panels[i].half_size[1] / cell_size);

		total += (across > 1 ? across : 1) * (up > 1 ? up : 1);
	}
	plaster->cells = calloc((size_t)(total > 1 ? total : 1), sizeof(plaster_cell_t));
	if (plaster->cells == NULL)
	{
		free(plaster);
		return NULL;
	}
	plaster->random_state = 0x9e3779b9u;
	plaster->shard_color = settings->shard_color;
	plaster->pictures = FRAGMENT_PICTURES_PLASTER;
	searching = search_begin(&search, model);
	for (int i = 0; i < count; i++)
	{
		const wreck_file_plaster_t *panel = &panels[i];
		b3Quat turn = { { panel->rotation[0], panel->rotation[1], panel->rotation[2] }, panel->rotation[3] };
		b3Vec3 middle = { panel->position[0], panel->position[1], panel->position[2] };
		b3Vec3 across_axis = b3RotateVector(turn, (b3Vec3){ 1.0f, 0.0f, 0.0f });
		b3Vec3 up_axis = b3RotateVector(turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
		int across = (int)ceilf(2.0f * panel->half_size[0] / cell_size);
		int up = (int)ceilf(2.0f * panel->half_size[1] / cell_size);
		float cell_half_across;
		float cell_half_up;
		int first = plaster->count;

		across = across > 1 ? across : 1;
		up = up > 1 ? up : 1;
		cell_half_across = panel->half_size[0] / (float)across;
		cell_half_up = panel->half_size[1] / (float)up;
		// (what can hold a bit of this panel: within its half diagonal, and
		// its thickness, of its middle)
		if (searching)
		{
			search_near(&search, model, middle, sqrtf(panel->half_size[0] * panel->half_size[0] + panel->half_size[1] * panel->half_size[1])
				+ panel->thickness + 0.1f);
		}
		for (int v = 0; v < up; v++)
		{
			if (searching)
			{
				b3Vec3 row = b3Add(middle, b3MulSV(-panel->half_size[1] + (2.0f * (float)v + 1.0f) * cell_half_up, up_axis));

				search_close(&search, b3Sub(row, b3MulSV(panel->half_size[0], across_axis)), b3Add(row, b3MulSV(panel->half_size[0], across_axis)),
					panel->thickness + 0.05f);
			}
			for (int u = 0; u < across; u++)
			{
				plaster_cell_t *cell = &plaster->cells[plaster->count++];
				float offset_across = -panel->half_size[0] + (2.0f * (float)u + 1.0f) * cell_half_across;
				float offset_up = -panel->half_size[1] + (2.0f * (float)v + 1.0f) * cell_half_up;
				b3Vec3 place = b3Add(middle, b3Add(b3MulSV(offset_across, across_axis), b3MulSV(offset_up, up_axis)));

				cell->panel_place[0] = offset_across + panel->half_size[0];
				cell->panel_place[1] = offset_up + panel->half_size[1];
				cell->half_extents[0] = cell_half_across;
				cell->half_extents[1] = cell_half_up;
				cell->half_extents[2] = 0.5f * panel->thickness;
				cell->position[0] = place.x;
				cell->position[1] = place.y;
				cell->position[2] = place.z;
				grow_bounds(plaster, cell->position);
				memcpy(cell->rest_position, cell->position, sizeof(cell->rest_position));
				memcpy(cell->rotation, panel->rotation, sizeof(cell->rotation));
				cell->beside[0] = u + 1 < across ? first + v * across + u + 1 : -1;
				cell->beside[1] = v + 1 < up ? first + (v + 1) * across + u : -1;
				cell->beside_rest[0] = 2.0f * cell_half_across;
				cell->beside_rest[1] = 2.0f * cell_half_up;
				// (all one color on the wall: the uneven slabs overlap their
				// neighbours, flush, and must not show where)
				cell->color = PLASTER_COLOR;
				cell->edge_turn = random_between(plaster, 0.0f, 2.0f * PI_F);
				cell->slab = (uint8_t)(random_unit(plaster) * 2.999f);
				cell->on_edge = u == 0 || v == 0 || u == across - 1 || v == up - 1;
				hold(cell, model, searching ? &search : NULL);
			}
		}
	}
	if (searching)
	{
		search_end(&search);
	}
	plaster->left = plaster->count;
	return plaster;
}

void plaster_free(plaster_t *plaster)
{
	if (plaster != NULL)
	{
		free(plaster->cells);
		free(plaster);
	}
}

int plaster_left(const plaster_t *plaster)
{
	return plaster != NULL ? plaster->left : 0;
}

// A bit off the wall, to fragments: broken into a few uneven shards thrown
// at a speed (a puff of dust now and then)
static void fall(plaster_t *plaster, plaster_cell_t *cell, const float velocity[3], bool charred, fragments_t *fragments, const fragments_host_t *host)
{
	b3Quat turn = { { cell->rotation[0], cell->rotation[1], cell->rotation[2] }, cell->rotation[3] };
	b3Vec3 across = b3RotateVector(turn, (b3Vec3){ 1.0f, 0.0f, 0.0f });
	b3Vec3 up = b3RotateVector(turn, (b3Vec3){ 0.0f, 1.0f, 0.0f });
	int count;

	if (cell->fallen)
	{
		return;
	}
	cell->fallen = true;
	plaster->left--;
	count = 1 + (int)(random_unit(plaster) * ((float)PLASTER_SHARDS_MOST - 0.001f));
	for (int i = 0; fragments != NULL && i < count; i++)
	{
		// (the shard's thinnest side, its y, out of the wall, turned about it
		// any way)
		float spin = random_between(plaster, 0.0f, 2.0f * PI_F);
		b3Quat shard_turn = b3MulQuat(turn, b3MulQuat((b3Quat){ { 0.70710678f, 0.0f, 0.0f }, 0.70710678f },
			(b3Quat){ { 0.0f, sinf(0.5f * spin), 0.0f }, cosf(0.5f * spin) }));
		const float rotation[4] = { shard_turn.v.x, shard_turn.v.y, shard_turn.v.z, shard_turn.s };
		float size = minf(cell->half_extents[0], cell->half_extents[1]) * random_between(plaster, 0.45f, 0.9f) / sqrtf((float)count);
		const float half_extents[3] = { size * random_between(plaster, 0.8f, 1.25f), cell->half_extents[2], size * random_between(plaster, 0.8f, 1.25f) };
		b3Vec3 place = b3Add((b3Vec3){ cell->position[0], cell->position[1], cell->position[2] },
			b3Add(b3MulSV(random_between(plaster, -0.5f, 0.5f) * cell->half_extents[0], across),
				b3MulSV(random_between(plaster, -0.5f, 0.5f) * cell->half_extents[1], up)));
		const float position[3] = { place.x, place.y, place.z };
		float thrown[3];

		for (int k = 0; k < 3; k++)
		{
			thrown[k] = velocity[k] + random_between(plaster, -0.4f, 0.4f);
		}
		fragments_throw(fragments, position, thrown, rotation, half_extents,
			charred ? PLASTER_CHARRED_COLOR : scale_color(plaster->shard_color, random_between(plaster, 0.92f, 1.04f)),
			(fragment_shape_t)(FRAGMENT_SHAPE_SHARD_0 + (int)(random_unit(plaster) * 2.999f)), plaster->pictures,
			charred ? 0.0f : plaster->shard_picture_meters);
	}
	if (host != NULL && host->dust != NULL && random_unit(plaster) < PLASTER_DUST_SHARE)
	{
		host->dust(host->user, cell->position, 0.4f);
	}
}

// Whether a slice of the piece holding a bit burns near it
static bool burning_behind(const wreck_model_t *model, const plaster_cell_t *cell, float reach)
{
	const wreck_piece_t *piece = &model->pieces[cell->holder];
	b3Vec3 place = { cell->position[0], cell->position[1], cell->position[2] };

	for (int slice = 0; slice < piece->fire_slice_count; slice++)
	{
		if (piece->heat[slice] >= 1.0f || piece->burnt[slice] > 0.0f)
		{
			b3Vec3 burning = wreck_model_fire_slice_place(model, cell->holder, slice);

			if (b3Length(b3Sub(burning, place)) < reach + maxf(cell->half_extents[0], cell->half_extents[1]))
			{
				return true;
			}
		}
	}
	return false;
}

// A building's bits moved with what holds them; those whose holder went,
// was cut or burns fall
static void follow_holders(plaster_t *plaster, const plaster_settings_t *settings, const wreck_model_t *model, fragments_t *fragments,
	const fragments_host_t *host)
{
	const float still[3] = { 0.0f, 0.0f, 0.0f };
	float moved_most = PLASTER_MOVED_CRACKS * settings->crack_meters;

	for (int i = 0; i < plaster->count; i++)
	{
		plaster_cell_t *cell = &plaster->cells[i];
		const wreck_piece_t *piece;
		float sizes[3];
		b3Transform holder;
		b3Vec3 place;
		b3Quat turn;

		if (cell->fallen)
		{
			continue;
		}
		if (cell->holder < 0 || cell->holder >= model->piece_count)
		{
			fall(plaster, cell, still, false, fragments, host);
			continue;
		}
		piece = &model->pieces[cell->holder];
		piece_sizes(piece, sizes);
		if (piece->group == WRECK_GONE || piece->crushed)
		{
			fall(plaster, cell, still, false, fragments, host);
			continue;
		}
		// (its holder cut: held by whichever part is behind it now, if one
		// is; it falls below if that part moved off)
		if (sizes[0] != cell->holder_sizes[0] || sizes[1] != cell->holder_sizes[1] || sizes[2] != cell->holder_sizes[2])
		{
			// (after settling: it falls; looking again, for thousands of bits
			// at once, took a blast's step a long while)
			if (plaster->updates >= PLASTER_SETTLE_UPDATES || !hold(cell, model, NULL))
			{
				fall(plaster, cell, still, false, fragments, host);
				continue;
			}
		}
		// (settled, on a piece that stands: what stands does not move, so
		// the bit is where it was at the last update, and where each of a
		// wall's thousands of bits is need not be asked again every step)
		if (plaster->updates >= PLASTER_SETTLE_UPDATES && model->groups[piece->group].anchored)
		{
			if (model->any_fire && burning_behind(model, cell, settings->fire_reach))
			{
				fall(plaster, cell, still, true, fragments, host);
			}
			continue;
		}
		holder = wreck_model_piece_transform(model, cell->holder);
		place = b3TransformPoint(holder, (b3Vec3){ cell->local_position[0], cell->local_position[1], cell->local_position[2] });
		turn = b3MulQuat(holder.q, (b3Quat){ { cell->local_rotation[0], cell->local_rotation[1], cell->local_rotation[2] }, cell->local_rotation[3] });
		// (about to move, with what holds it: drawn from where it is)
		if (cell->moved_step != fragments_step() && (cell->position[0] != place.x || cell->position[1] != place.y || cell->position[2] != place.z))
		{
			memcpy(cell->previous_position, cell->position, sizeof(cell->previous_position));
			memcpy(cell->previous_rotation, cell->rotation, sizeof(cell->previous_rotation));
			cell->moved_step = fragments_step();
		}
		cell->position[0] = place.x;
		cell->position[1] = place.y;
		cell->position[2] = place.z;
		grow_bounds(plaster, cell->position);
		cell->rotation[0] = turn.v.x;
		cell->rotation[1] = turn.v.y;
		cell->rotation[2] = turn.v.z;
		cell->rotation[3] = turn.s;
		// (moved off where it was put up, with what holds it: knocked loose,
		// it does not ride along; not while the building settles)
		if (plaster->updates >= PLASTER_SETTLE_UPDATES)
		{
			float moved[3] = { cell->position[0] - cell->rest_position[0], cell->position[1] - cell->rest_position[1],
				cell->position[2] - cell->rest_position[2] };

			if (moved[0] * moved[0] + moved[1] * moved[1] + moved[2] * moved[2] > moved_most * moved_most)
			{
				fall(plaster, cell, still, false, fragments, host);
				continue;
			}
		}
		if (model->any_fire && burning_behind(model, cell, settings->fire_reach))
		{
			fall(plaster, cell, still, true, fragments, host);
		}
	}
}

// Bits beside each other held by different pieces that moved apart (or
// into each other): the plaster cracks there, both fall
static void crack(plaster_t *plaster, const plaster_settings_t *settings, fragments_t *fragments, const fragments_host_t *host)
{
	const float still[3] = { 0.0f, 0.0f, 0.0f };

	for (int i = 0; i < plaster->count; i++)
	{
		plaster_cell_t *cell = &plaster->cells[i];

		for (int side = 0; side < 2; side++)
		{
			plaster_cell_t *other;
			float apart[3];
			float distance;

			if (cell->fallen || cell->beside[side] < 0)
			{
				continue;
			}
			other = &plaster->cells[cell->beside[side]];
			if (other->fallen || other->holder == cell->holder)
			{
				continue;
			}
			for (int k = 0; k < 3; k++)
			{
				apart[k] = other->position[k] - cell->position[k];
			}
			distance = sqrtf(apart[0] * apart[0] + apart[1] * apart[1] + apart[2] * apart[2]);
			if (fabsf(distance - cell->beside_rest[side]) > settings->crack_meters)
			{
				fall(plaster, cell, still, false, fragments, host);
				fall(plaster, other, still, false, fragments, host);
			}
		}
	}
}

// The thrown things that went through bits since the last update: those
// bits, and the ones round where each went, knocked off with it
static void thrown_through(plaster_t *plaster, const plaster_settings_t *settings, const fragments_projectile_t *projectiles, int projectile_count,
	fragments_t *fragments, const fragments_host_t *host)
{
	fragments_segment_t segments[FRAGMENTS_TRACKED_MAX];
	int segment_count = fragments_track(&plaster->tracks, projectiles, projectile_count, segments);

	for (int s = 0; s < segment_count; s++)
	{
		const fragments_segment_t *segment = &segments[s];
		b3Vec3 before = { segment->before[0], segment->before[1], segment->before[2] };
		b3Vec3 now = { segment->now[0], segment->now[1], segment->now[2] };
		float radius = segment->radius;
		float reach = radius * settings->hole_scale;
		const float thrown[3] = { 0.4f * segment->velocity[0], 0.4f * segment->velocity[1], 0.4f * segment->velocity[2] };
		// (as far as it could touch a bit, or knock one off round where it
		// went: its reach, and a bit's own size)
		float margin = radius + reach + BOUNDS_MARGIN_METERS;
		bool outside = !plaster->bounds_known || plaster->left <= 0;

		for (int k = 0; k < 3 && !outside; k++)
		{
			outside = maxf(segment->before[k], segment->now[k]) < plaster->bounds_low[k] - margin
				|| minf(segment->before[k], segment->now[k]) > plaster->bounds_high[k] + margin;
		}
		if (outside)
		{
			continue;
		}
		for (int i = 0; i < plaster->count; i++)
		{
			plaster_cell_t *cell = &plaster->cells[i];
			b3Quat turn;
			b3Vec3 out;
			b3Vec3 middle;
			float from_side;
			float to_side;
			float t;
			b3Vec3 through;
			b3Vec3 local;

			if (cell->fallen)
			{
				continue;
			}
			turn = (b3Quat){ { cell->rotation[0], cell->rotation[1], cell->rotation[2] }, cell->rotation[3] };
			out = b3RotateVector(turn, (b3Vec3){ 0.0f, 0.0f, 1.0f });
			middle = (b3Vec3){ cell->position[0], cell->position[1], cell->position[2] };
			from_side = b3Dot(b3Sub(before, middle), out);
			to_side = b3Dot(b3Sub(now, middle), out);
			// (went through its plane, or is touching it)
			if ((from_side > radius && to_side > radius) || (from_side < -radius && to_side < -radius))
			{
				continue;
			}
			t = fabsf(from_side - to_side) > 1e-6f ? clampf(from_side / (from_side - to_side), 0.0f, 1.0f) : 1.0f;
			through = b3Add(before, b3MulSV(t, b3Sub(now, before)));
			local = b3InvRotateVector(turn, b3Sub(through, middle));
			if (fabsf(local.x) < cell->half_extents[0] + reach && fabsf(local.y) < cell->half_extents[1] + reach)
			{
				fall(plaster, cell, thrown, false, fragments, host);
			}
		}
	}
}

// The building settled: where each bit is now, and how far from the next,
// counts as where it was put up
static void settled(plaster_t *plaster)
{
	for (int i = 0; i < plaster->count; i++)
	{
		plaster_cell_t *cell = &plaster->cells[i];

		memcpy(cell->rest_position, cell->position, sizeof(cell->rest_position));
		for (int side = 0; side < 2; side++)
		{
			const plaster_cell_t *other;
			float apart[3];

			if (cell->beside[side] < 0)
			{
				continue;
			}
			other = &plaster->cells[cell->beside[side]];
			for (int k = 0; k < 3; k++)
			{
				apart[k] = other->position[k] - cell->position[k];
			}
			cell->beside_rest[side] = sqrtf(apart[0] * apart[0] + apart[1] * apart[1] + apart[2] * apart[2]);
		}
	}
}

static void take_settings(plaster_t *plaster, const plaster_settings_t *settings)
{
	plaster->shard_color = settings->shard_color;
	plaster->shard_picture_meters = settings->textured ? settings->texture_meters : 0.0f;
}

void plaster_update(plaster_t *plaster, const plaster_settings_t *settings, const wreck_model_t *model, const fragments_projectile_t *projectiles,
	int projectile_count, fragments_t *fragments, const fragments_host_t *host)
{
	if (plaster == NULL || plaster->left == 0)
	{
		return;
	}
	take_settings(plaster, settings);
	follow_holders(plaster, settings, model, fragments, host);
	if (plaster->updates < PLASTER_SETTLE_UPDATES)
	{
		// (settling on what holds it: where the bits are now, and how far
		// apart, is how they were put up)
		if (++plaster->updates == PLASTER_SETTLE_UPDATES)
		{
			settled(plaster);
		}
	}
	else
	{
		crack(plaster, settings, fragments, host);
	}
	thrown_through(plaster, settings, projectiles, projectile_count, fragments, host);
}

void plaster_blasts(plaster_t *plaster, const plaster_settings_t *settings, const float blasts[][4], int blast_count, fragments_t *fragments)
{
	if (plaster == NULL || plaster->left == 0)
	{
		return;
	}
	take_settings(plaster, settings);
	for (int k = 0; k < blast_count; k++)
	{
		float size = powf(maxf(blasts[k][3], 0.0f), 1.0f / 3.0f);
		float reach = settings->blast_reach * size;

		for (int i = 0; i < plaster->count; i++)
		{
			plaster_cell_t *cell = &plaster->cells[i];
			float away[3] = { cell->position[0] - blasts[k][0], cell->position[1] - blasts[k][1], cell->position[2] - blasts[k][2] };
			float distance = sqrtf(away[0] * away[0] + away[1] * away[1] + away[2] * away[2]);
			float speed;
			float thrown[3];

			// (all of it in the near half of the reach, then fewer and fewer
			// out to its end)
			if (cell->fallen || distance > reach || random_unit(plaster) > 2.0f * (1.0f - distance / maxf(reach, 1e-4f)))
			{
				continue;
			}
			speed = minf(14.0f, 8.0f * size / maxf(distance, 0.7f));
			for (int c = 0; c < 3; c++)
			{
				thrown[c] = away[c] / maxf(distance, 1e-4f) * speed;
			}
			fall(plaster, cell, thrown, false, fragments, NULL);
		}
	}
}

void plaster_draw_cells(const plaster_t *plaster, const plaster_settings_t *settings, fragment_draw_t draw, void *user)
{
	if (plaster == NULL)
	{
		return;
	}
	for (int i = 0; i < plaster->count; i++)
	{
		const plaster_cell_t *cell = &plaster->cells[i];
		fragment_instance_t instance;

		if (cell->fallen || cell->holder < 0)
		{
			continue;
		}
		memset(&instance, 0, sizeof(instance));
		instance.shape = FRAGMENT_SHAPE_BOX;
		instance.pictures = plaster->pictures;
		instance.color = cell->color;
		memcpy(instance.position, cell->position, sizeof(instance.position));
		memcpy(instance.rotation, cell->rotation, sizeof(instance.rotation));
		memcpy(instance.scale, cell->half_extents, sizeof(instance.scale));
		instance.placing[0] = cell->panel_place[0];
		instance.placing[1] = cell->panel_place[1];
		instance.placing[2] = 1.0f / settings->texture_meters;
		instance.placing[3] = FRAGMENT_PLACING_PANEL;
		draw(user, &instance);
	}
}

void plaster_draw(const plaster_t *plaster, const plaster_settings_t *settings, fragment_draw_t draw, void *user)
{
	if (plaster == NULL)
	{
		return;
	}
	for (int i = 0; i < plaster->count; i++)
	{
		const plaster_cell_t *cell = &plaster->cells[i];
		fragment_instance_t instance;
		b3Quat turn;
		b3Quat slab_turn;
		// (where it was before the step just done, if it moved in it)
		bool moved = cell->moved_step == fragments_step();
		const float *rotation_before = moved ? cell->previous_rotation : cell->rotation;

		if (cell->fallen)
		{
			continue;
		}
		instance.pictures = plaster->pictures;
		instance.color = cell->color;
		memcpy(instance.position, cell->position, sizeof(instance.position));
		memcpy(instance.previous_position, moved ? cell->previous_position : cell->position, sizeof(instance.previous_position));
		instance.placing[0] = cell->panel_place[0];
		instance.placing[1] = cell->panel_place[1];
		instance.placing[2] = 1.0f / settings->texture_meters;
		if (cell->on_edge)
		{
			// (a hair bigger than its square, overlapping the next: two boxes
			// edge to edge leave pinholes along it)
			instance.shape = FRAGMENT_SHAPE_BOX;
			memcpy(instance.rotation, cell->rotation, sizeof(instance.rotation));
			memcpy(instance.previous_rotation, rotation_before, sizeof(instance.previous_rotation));
			instance.scale[0] = cell->half_extents[0] * 1.03f;
			instance.scale[1] = cell->half_extents[1] * 1.03f;
			instance.scale[2] = cell->half_extents[2];
			instance.placing[3] = FRAGMENT_PLACING_PANEL;
			draw(user, &instance);
			continue;
		}
		// An uneven flake over it (faces only: sides flush with the faces of
		// the flakes overlapping them would flicker through), big enough to
		// cover it all wherever it is turned: past its square into its
		// neighbours', where they overlap flush, and into the hole where
		// they fell (an uneven edge)
		turn = (b3Quat){ { cell->rotation[0], cell->rotation[1], cell->rotation[2] }, cell->rotation[3] };
		slab_turn = b3MulQuat(turn, b3MulQuat((b3Quat){ { 0.70710678f, 0.0f, 0.0f }, 0.70710678f },
			(b3Quat){ { 0.0f, sinf(0.5f * cell->edge_turn), 0.0f }, cosf(0.5f * cell->edge_turn) }));
		instance.shape = (fragment_shape_t)(FRAGMENT_SHAPE_FLAKE_0 + cell->slab);
		instance.rotation[0] = slab_turn.v.x;
		instance.rotation[1] = slab_turn.v.y;
		instance.rotation[2] = slab_turn.v.z;
		instance.rotation[3] = slab_turn.s;
		turn = (b3Quat){ { rotation_before[0], rotation_before[1], rotation_before[2] }, rotation_before[3] };
		slab_turn = b3MulQuat(turn, b3MulQuat((b3Quat){ { 0.70710678f, 0.0f, 0.0f }, 0.70710678f },
			(b3Quat){ { 0.0f, sinf(0.5f * cell->edge_turn), 0.0f }, cosf(0.5f * cell->edge_turn) }));
		instance.previous_rotation[0] = slab_turn.v.x;
		instance.previous_rotation[1] = slab_turn.v.y;
		instance.previous_rotation[2] = slab_turn.v.z;
		instance.previous_rotation[3] = slab_turn.s;
		instance.scale[0] = sqrtf(cell->half_extents[0] * cell->half_extents[0] + cell->half_extents[1] * cell->half_extents[1]) / FRAGMENT_SHARD_INNER;
		instance.scale[1] = cell->half_extents[2];
		instance.scale[2] = instance.scale[0];
		instance.placing[3] = cell->edge_turn;
		draw(user, &instance);
	}
}
