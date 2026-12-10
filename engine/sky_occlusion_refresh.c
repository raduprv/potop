// The sky's occlusion, a part of it worked out again while the game runs
// (sky_occlusion.h, sky_occlusion_refresh_start): rays on the CPU, through
// the objects' triangles (mesh_bvh.h) near, over the terrain's heights far.

#include "sky_occlusion.h"

#include <SDL3/SDL.h>

#include "gpu.h"
#include "mesh_bvh.h"
#include "sky_rays_gpu.h"
#include "sky_rays_pack.h"

// The largest square (half its side, meters): past it the whole is baked
#define REFRESH_LARGEST_HALF_SIDE_METERS 128.0f
// How far off the surface it is on a ray starts (m): just clear of it
#define REFRESH_LIFT_METERS 0.05f
// A point inside a solid thing is taken up out of it; inside another
// there, out of that one too, this many times at most
#define REFRESH_RISES 4
// The most kinds of leaves (materials) one object's rays tell apart; any
// more stop the light
#define REFRESH_VEILS 6
// How far into the ground that is shut in its lit neighbours' light is
// spread, in the ground's texels (spread_into_closed)
#define REFRESH_SPREAD_TEXELS 2
// What a solid thing whose picture could not be read sends back of the
// light on it, and what the terrain does (linear: a dull earth; the
// shaders' SKY_BOUNCE_ALBEDO)
static const float REFRESH_PLAIN_COLOUR[3] = { 0.34f, 0.30f, 0.24f };
// How many models' leaves the log tells of when a part is asked (what their
// pictures came to: how much of a card is leaf, and its colour)
#define REFRESH_LEAVES_TOLD 8
// A point that comes out seeing next to nothing (under this much of the
// sky) may be inside one thing: if that thing's solid triangles stop this
// share of its rays within this many meters, it is buried in it (a trunk,
// a post, a wall: closed or not, whichever way it is wound), and is lit
// again with those triangles not there. What stands in a room is not: its
// walls are farther
#define REFRESH_BURIED_SEEN 0.03f
#define REFRESH_BURIED_SHARE 0.85f
#define REFRESH_BURIED_METERS 1.5f
// The grid the objects round the square are sorted into (meters a cell)
#define REFRESH_GRID_CELL_METERS 8.0f
// The terrain's ray: its first steps (in cells), and how much longer each
// is than the way gone so far (a far ridge is found a little late or early)
#define REFRESH_TERRAIN_STEP_CELLS 0.5f
#define REFRESH_TERRAIN_STEP_GROWTH 0.04f
// On the GPU: how many points a frame if none is told (128 rays each), and
// the least and the most that may be
#define REFRESH_GPU_POINTS_A_FRAME 16384
#define REFRESH_GPU_LEAST_POINTS 256
#define REFRESH_GPU_MOST_POINTS (1 << 20)
// The whole map: so many of its squares between two lines in the log
#define REFRESH_WHOLE_TOLD_EVERY 8

enum
{
	REFRESH_IDLE = 0,
	REFRESH_WORKING,
	REFRESH_DONE
};

// An object as it stood when the part was asked: its model's triangles (the
// model's own arrays, which stay while the models do) and where it is
typedef struct
{
	const float *positions;
	int vertex_count;
	const uint32_t *indices;
	mesh_bvh_t bvh;
	const char *name;              // its model's (the probe's telling only: the models' own memory)
	uint32_t solid_triangles;      // the first of them stop the light; the rest (leaves) let some through
	mesh_bvh_veil_t veils[REFRESH_VEILS];
	int veil_count;
	// What its solid triangles send back of the light on them: each solid
	// material's triangles (numbers as the veils') and its picture's mean
	// colour (linear)
	struct
	{
		uint32_t first_triangle;
		uint32_t triangle_count;
		float colour[3];
	} faces[OBJECT_MODEL_MAX_MATERIALS];
	int face_count;
	// Their mean, by how many triangles each has: what a solid triangle
	// of none of them sends back (a collision shape's, never drawn: no
	// picture; a material whose picture could not be read). The dull earth
	// if none is known. unread_faces: how many solid materials' pictures
	// could not be read; face_triangles: the triangles of those that could
	float mean_colour[3];
	int unread_faces;
	uint32_t face_triangles;
	bool plant;                    // a plant (its type sways in the wind, or its pobj says so): a point in its trunk is not taken up to its top
	float place[3];
	float rotation[4];
	float inverse_scale;
	float middle[3];               // the ball round it
	float radius;
} refresh_object_t;

struct sky_occlusion_refresh
{
	SDL_Thread *thread;
	SDL_AtomicInt state;
	SDL_AtomicInt cancel;
	// What it works on
	const terrain_t *terrain;
	float directions[SKY_OCCLUSION_MOST_DIRECTIONS][4];
	int direction_count;
	float ray_meters;
	float leaf_light;              // how much of the light on a leaf comes out the other side (render.sky_occlusion_leaf_light)
	float reflected;               // how much of the sky's light what stops a ray sends back, of its own colour (render.sky_occlusion_reflected)
	float colour;                  // how much of the light's colour is kept, the rest white (render.sky_occlusion_colour)
	int thread_count;
	int map_size;
	float cell_size;
	int ground_size;
	int layer_size;
	int ground_x;                  // the ground's texels worked out
	int ground_y;
	int ground_width;
	int ground_height;
	int layer_x;                   // the layers'
	int layer_y;
	int layer_width;
	int layer_height;
	refresh_object_t *objects;
	int object_count;
	// The objects by where they are: cell (i, j) holds grid_items[
	// grid_first[c] .. grid_first[c + 1] - 1], c = j * grid_columns + i (an
	// object in every cell its ball is over)
	float grid_x;
	float grid_z;
	int grid_columns;
	int grid_rows;
	int *grid_first;
	int *grid_items;
	const uint8_t *cells_cpu;      // the occlusion's cells as they are (read only)
	// What comes out
	uint8_t *ground;               // ground_width x ground_height: the most of the three colours that comes
	uint8_t *ground_tint;          // and its colour (three bytes a texel, the most of them 255)
	uint8_t *ground_risen;         // 1 where the texel has not its own light as it lies: that of where it comes out of a solid thing, or that without the thing it is buried in (risen_point_light)
	uint8_t *layers;               // layer_width x layer_height, four bytes each
	uint32_t *cell_sums;           // the cells' new sums ((map_size + 1) squared)
	float highest;                 // the terrain's highest point (m)
	bool highest_known;
	double seconds;
	float middle_x;
	float middle_z;
	// The rays on the GPU (sky_rays_gpu.h): the thread still says which
	// points and what to make of them, but asks their light of the frames'
	// thread, a list at a time (asked: 1 while it waits for one), which
	// works it out a few points each frame (sky_occlusion_refresh_take)
	bool on_gpu;
	bool compare;                  // and then the same on the CPU, the two told apart in the log
	bool quiet;                    // one of the whole map's squares: not told in the log each
	int points_a_frame;
	SDL_GPUTexture *height_texture;
	sky_rays_gpu_t rays;
	SDL_Semaphore *answered;
	SDL_AtomicInt asked;
	const float *ask_queries;
	int ask_count;
	float *ask_results;
	bool ask_started;
	bool ask_failed;
	bool gpu_failed;               // it could not be done on the GPU: nothing to take
	bool scene_up;
	// (the scene as the shader reads it, made by the thread)
	sky_rays_geometry_t geometry;
	uint32_t *model_words;
	size_t model_word_count;
	float *object_words;
	uint32_t *grid_words;
	size_t grid_word_count;
	int gpu_points;                // how many points were asked of it, all lists
	// The whole map, a square after the other (whole_count: 0 if not)
	const objects_t *whole_objects;
	const render_settings_t *whole_settings;
	int whole_side;                // squares a side
	int whole_next;
	int whole_count;
	uint64_t whole_start;
	double whole_points;
};

// v turned back by the quaternion q (x, y, z, w): into the object's own space
static vec3_t turn_back(const float q[4], vec3_t v)
{
	float x = -q[0];
	float y = -q[1];
	float z = -q[2];
	vec3_t cross_1 = vec3_make(2.0f * (y * v.z - z * v.y), 2.0f * (z * v.x - x * v.z), 2.0f * (x * v.y - y * v.x));
	vec3_t cross_2 = vec3_make(y * cross_1.z - z * cross_1.y, z * cross_1.x - x * cross_1.z, x * cross_1.y - y * cross_1.x);

	return vec3_add(v, vec3_add(vec3_scale(cross_1, q[3]), cross_2));
}

// v turned by the quaternion q
static vec3_t turn(const float q[4], vec3_t v)
{
	vec3_t cross_1 = vec3_make(2.0f * (q[1] * v.z - q[2] * v.y), 2.0f * (q[2] * v.x - q[0] * v.z), 2.0f * (q[0] * v.y - q[1] * v.x));
	vec3_t cross_2 = vec3_make(q[1] * cross_1.z - q[2] * cross_1.y, q[2] * cross_1.x - q[0] * cross_1.z, q[0] * cross_1.y - q[1] * cross_1.x);

	return vec3_add(v, vec3_add(vec3_scale(cross_1, q[3]), cross_2));
}

static void free_work(struct sky_occlusion_refresh *refresh)
{
	SDL_free(refresh->objects);
	SDL_free(refresh->grid_first);
	SDL_free(refresh->grid_items);
	SDL_free(refresh->ground);
	SDL_free(refresh->ground_tint);
	SDL_free(refresh->ground_risen);
	SDL_free(refresh->layers);
	SDL_free(refresh->cell_sums);
	sky_rays_geometry_free(&refresh->geometry);
	SDL_free(refresh->model_words);
	SDL_free(refresh->object_words);
	SDL_free(refresh->grid_words);
	refresh->model_words = NULL;
	refresh->object_words = NULL;
	refresh->grid_words = NULL;
	refresh->model_word_count = 0;
	refresh->grid_word_count = 0;
	refresh->objects = NULL;
	refresh->grid_first = NULL;
	refresh->grid_items = NULL;
	refresh->ground = NULL;
	refresh->ground_tint = NULL;
	refresh->ground_risen = NULL;
	refresh->layers = NULL;
	refresh->cell_sums = NULL;
	refresh->object_count = 0;
}

// What the objects' triangles leave of the light coming along the short ray
// (direction of length 1; light: red, green, blue, multiplied here): false
// if something solid is in the way, or leaves enough to leave next to
// none. looked (may be NULL): per object, the last ray that looked at it,
// an object being in several cells. own (-1: none): the object the point is
// buried in, whose solid triangles are not there for it. stopper: the
// colour of the solid thing that stopped it (the material's picture's mean
// of the nearest solid triangle of the object that stopped it; black if it
// was leaves that left next to none)
static bool objects_light(const struct sky_occlusion_refresh *refresh, vec3_t origin, vec3_t direction, int *looked, int ray, int own,
	float light[3], float stopper[3])
{
	float far = refresh->ray_meters;
	float cell = REFRESH_GRID_CELL_METERS;
	float grid_x = (origin.x - refresh->grid_x) / cell;
	float grid_z = (origin.z - refresh->grid_z) / cell;
	int cell_x = (int)SDL_floorf(grid_x);
	int cell_z = (int)SDL_floorf(grid_z);
	int step_x = direction.x > 0.0f ? 1 : -1;
	int step_z = direction.z > 0.0f ? 1 : -1;
	// (how far along the ray the next cell's edge is each way, and from one
	// edge to the next)
	float span_x = SDL_fabsf(direction.x) > 1e-6f ? cell / SDL_fabsf(direction.x) : 1e30f;
	float span_z = SDL_fabsf(direction.z) > 1e-6f ? cell / SDL_fabsf(direction.z) : 1e30f;
	float next_x = span_x < 1e29f ? (direction.x > 0.0f ? (float)(cell_x + 1) - grid_x : grid_x - (float)cell_x) * span_x : 1e30f;
	float next_z = span_z < 1e29f ? (direction.z > 0.0f ? (float)(cell_z + 1) - grid_z : grid_z - (float)cell_z) * span_z : 1e30f;

	while (cell_x >= 0 && cell_z >= 0 && cell_x < refresh->grid_columns && cell_z < refresh->grid_rows)
	{
		int c = cell_z * refresh->grid_columns + cell_x;

		for (int i = refresh->grid_first[c]; i < refresh->grid_first[c + 1]; i++)
		{
			int item = refresh->grid_items[i];
			const refresh_object_t *object = &refresh->objects[item];
			vec3_t to_middle;
			vec3_t from_place;
			float along;
			uint32_t stopped = SDL_MAX_UINT32;

			if (looked != NULL)
			{
				if (looked[item] == ray)
				{
					continue;
				}
				looked[item] = ray;
			}
			to_middle = vec3_make(object->middle[0] - origin.x, object->middle[1] - origin.y, object->middle[2] - origin.z);
			along = vec3_dot(to_middle, direction);
			if (along < -object->radius || along - object->radius > far
				|| vec3_dot(to_middle, to_middle) - along * along > object->radius * object->radius)
			{
				continue;
			}
			// (in the object's own space the ray keeps its unit: meters of
			// the world, both divided by the scale)
			from_place = vec3_make(origin.x - object->place[0], origin.y - object->place[1], origin.z - object->place[2]);
			if (!mesh_bvh_ray_light(&object->bvh, object->positions, object->indices,
				vec3_scale(turn_back(object->rotation, from_place), object->inverse_scale),
				vec3_scale(turn_back(object->rotation, direction), object->inverse_scale), far, item == own ? object->solid_triangles : 0,
				object->solid_triangles, object->veils, object->veil_count, 0.0f, light, &stopped))
			{
				stopper[0] = stopper[1] = stopper[2] = 0.0f;
				if (stopped != SDL_MAX_UINT32)
				{
					int nearest = -1;

					// (the one found is any on the ray's way: of a house the
					// far wall, the floor inside, as likely as the wall the
					// point looks at. What is sent back is the nearest's)
					if (mesh_bvh_ray(&object->bvh, object->positions, object->indices,
						vec3_scale(turn_back(object->rotation, from_place), object->inverse_scale),
						vec3_scale(turn_back(object->rotation, direction), object->inverse_scale), far, object->solid_triangles, &nearest) >= 0.0f
						&& nearest >= 0)
					{
						stopped = (uint32_t)nearest;
					}
					SDL_memcpy(stopper, object->mean_colour, sizeof(float) * 3);
					for (int f = 0; f < object->face_count; f++)
					{
						if (stopped >= object->faces[f].first_triangle && stopped - object->faces[f].first_triangle < object->faces[f].triangle_count)
						{
							SDL_memcpy(stopper, object->faces[f].colour, sizeof(float) * 3);
							break;
						}
					}
				}
				return false;
			}
		}
		if (SDL_min(next_x, next_z) > far)
		{
			break;
		}
		if (next_x < next_z)
		{
			cell_x += step_x;
			next_x += span_x;
		}
		else
		{
			cell_z += step_z;
			next_z += span_z;
		}
	}
	return true;
}

// A point inside a solid thing (a rock, a boulder, a thick wall: under its
// skin, where no light comes and nothing is seen) taken straight up to
// where it comes out of it, with the surface's normal there: the thing is
// lit as its top is, not as the dark inside it. Inside is told by a ray
// straight up going through an odd number of the thing's solid triangles;
// under a branch or a ceiling (two skins, or none closed) it is an even
// number and the point stays. (Not always: a room over the point with a
// floor, a ceiling and a roof is three; what uses this takes the point's
// own light if that is the more, risen_point_light.) Returns whether it
// was moved
static bool rise_out(const struct sky_occlusion_refresh *refresh, vec3_t *point, vec3_t *normal)
{
	const vec3_t up = vec3_make(0.0f, 1.0f, 0.0f);
	bool moved = false;

	for (int rise = 0; rise < REFRESH_RISES; rise++)
	{
		int cell_x = (int)SDL_floorf((point->x - refresh->grid_x) / REFRESH_GRID_CELL_METERS);
		int cell_z = (int)SDL_floorf((point->z - refresh->grid_z) / REFRESH_GRID_CELL_METERS);
		float nearest = -1.0f;
		vec3_t nearest_normal = up;
		int c;

		if (cell_x < 0 || cell_z < 0 || cell_x >= refresh->grid_columns || cell_z >= refresh->grid_rows)
		{
			break;
		}
		c = cell_z * refresh->grid_columns + cell_x;
		for (int i = refresh->grid_first[c]; i < refresh->grid_first[c + 1]; i++)
		{
			const refresh_object_t *object = &refresh->objects[refresh->grid_items[i]];
			float across_x = object->middle[0] - point->x;
			float across_z = object->middle[2] - point->z;
			vec3_t from_place;
			vec3_t local_up;
			const uint32_t *corners;
			const float *a;
			const float *b;
			const float *e;
			vec3_t surface;
			float out = -1.0f;
			int triangle = -1;

			// (not a plant's: a point in a trunk would go up into the crown;
			// it is lit without the trunk instead: open_point_light)
			if (object->plant || object->solid_triangles == 0 || across_x * across_x + across_z * across_z > object->radius * object->radius
				|| point->y > object->middle[1] + object->radius)
			{
				continue;
			}
			from_place = vec3_make(point->x - object->place[0], point->y - object->place[1], point->z - object->place[2]);
			local_up = vec3_scale(turn_back(object->rotation, up), object->inverse_scale);
			if (mesh_bvh_ray_crossings(&object->bvh, object->positions, object->indices,
				vec3_scale(turn_back(object->rotation, from_place), object->inverse_scale), local_up, 2.0f * object->radius,
				object->solid_triangles, &out, &triangle) % 2 == 0 || triangle < 0 || (nearest >= 0.0f && out >= nearest))
			{
				continue;
			}
			nearest = out;
			// (the triangle's normal, whichever way it is wound, turned up)
			corners = &object->indices[(size_t)triangle * 3];
			a = &object->positions[(size_t)corners[0] * 3];
			b = &object->positions[(size_t)corners[1] * 3];
			e = &object->positions[(size_t)corners[2] * 3];
			surface = turn(object->rotation, vec3_cross(vec3_make(b[0] - a[0], b[1] - a[1], b[2] - a[2]), vec3_make(e[0] - a[0], e[1] - a[1], e[2] - a[2])));
			nearest_normal = vec3_length(surface) > 1e-12f ? vec3_normalize(surface) : up;
			if (nearest_normal.y < 0.0f)
			{
				nearest_normal = vec3_scale(nearest_normal, -1.0f);
			}
		}
		if (nearest < 0.0f)
		{
			break;
		}
		// (a little past the skin: the next look does not find it again)
		point->y += nearest + 0.01f;
		*normal = nearest_normal;
		moved = true;
	}
	return moved;
}

// Whether the terrain is in the long ray's way: marched over its heights,
// in steps that grow, until it is above all of it or off the map
static bool terrain_blocks(const struct sky_occlusion_refresh *refresh, vec3_t origin, vec3_t direction)
{
	float extent = (float)refresh->map_size * refresh->cell_size;
	float first_step = REFRESH_TERRAIN_STEP_CELLS * refresh->cell_size;
	float distance = first_step;

	for (;;)
	{
		vec3_t point = vec3_add(origin, vec3_scale(direction, distance));

		if (point.y > refresh->highest || point.x < 0.0f || point.z < 0.0f || point.x > extent || point.z > extent)
		{
			return false;
		}
		if (point.y < terrain_sample_height_meters(refresh->terrain, point.x, point.z))
		{
			return true;
		}
		distance += SDL_max(first_step, distance * REFRESH_TERRAIN_STEP_GROWTH);
	}
}

// The light that comes to a point from the sky, on a surface facing normal:
// seen (red, green, blue: each ray's by how it faces, summed); returns the
// sum of how the rays face (seen over it: the share of the sky's light).
// back: the colours of what stopped the rays that did not get through (a
// wall, a trunk, a slope), summed the same way: what they send back of the
// sky's light on them, times how much they do (refresh->reflected)
static float point_light(const struct sky_occlusion_refresh *refresh, vec3_t origin, vec3_t normal, int own, int *looked, int *ray, float seen[3],
	float back[3])
{
	float all = 0.0f;

	seen[0] = seen[1] = seen[2] = 0.0f;
	back[0] = back[1] = back[2] = 0.0f;
	for (int k = 0; k < refresh->direction_count; k++)
	{
		vec3_t direction = vec3_make(refresh->directions[k][0], refresh->directions[k][1], refresh->directions[k][2]);
		float facing = vec3_dot(direction, normal);
		float light[3] = { 1.0f, 1.0f, 1.0f };
		float stopper[3];

		if (facing <= 0.0f)
		{
			continue;
		}
		all += facing;
		(*ray)++;
		if (!objects_light(refresh, origin, direction, looked, *ray, own, light, stopper))
		{
			for (int c = 0; c < 3; c++)
			{
				back[c] += facing * stopper[c];
			}
		}
		else if (terrain_blocks(refresh, origin, direction))
		{
			// (the land itself, seen through what leaves are in the way)
			for (int c = 0; c < 3; c++)
			{
				back[c] += facing * light[c] * REFRESH_PLAIN_COLOUR[c];
			}
		}
		else
		{
			for (int c = 0; c < 3; c++)
			{
				seen[c] += facing * light[c];
			}
		}
	}
	return all;
}

// The object a point is buried in (REFRESH_BURIED_*), -1 if none: the one
// whose solid triangles stop the most of its rays close by
static int buried_in(const struct sky_occlusion_refresh *refresh, vec3_t origin)
{
	int cell_x = (int)SDL_floorf((origin.x - refresh->grid_x) / REFRESH_GRID_CELL_METERS);
	int cell_z = (int)SDL_floorf((origin.z - refresh->grid_z) / REFRESH_GRID_CELL_METERS);
	int most_stopped = (int)(REFRESH_BURIED_SHARE * (float)refresh->direction_count);
	int buried = -1;
	int c;

	if (cell_x < 0 || cell_z < 0 || cell_x >= refresh->grid_columns || cell_z >= refresh->grid_rows)
	{
		return -1;
	}
	c = cell_z * refresh->grid_columns + cell_x;
	for (int i = refresh->grid_first[c]; i < refresh->grid_first[c + 1]; i++)
	{
		int item = refresh->grid_items[i];
		const refresh_object_t *object = &refresh->objects[item];
		vec3_t to_middle = vec3_make(object->middle[0] - origin.x, object->middle[1] - origin.y, object->middle[2] - origin.z);
		vec3_t local_origin;
		int stopped = 0;

		if (object->solid_triangles == 0 || vec3_dot(to_middle, to_middle) > object->radius * object->radius)
		{
			continue;
		}
		local_origin = vec3_scale(turn_back(object->rotation, vec3_make(origin.x - object->place[0], origin.y - object->place[1],
			origin.z - object->place[2])), object->inverse_scale);
		for (int k = 0; k < refresh->direction_count; k++)
		{
			vec3_t direction = vec3_make(refresh->directions[k][0], refresh->directions[k][1], refresh->directions[k][2]);

			if (mesh_bvh_ray_blocked(&object->bvh, object->positions, object->indices, local_origin,
				vec3_scale(turn_back(object->rotation, direction), object->inverse_scale), REFRESH_BURIED_METERS, object->solid_triangles))
			{
				stopped++;
			}
		}
		if (stopped >= most_stopped)
		{
			most_stopped = stopped + 1;
			buried = item;
		}
	}
	return buried;
}

// point_light, and if next to nothing comes from the sky and the point is
// buried in one thing, again without that thing's solid triangles. seen:
// all the light that comes, the sky's and what the things in the rays' way
// send back of it (by how much of the sky's the point itself gets).
// freed_out (may be NULL): whether it was buried, and this is the light
// without the thing it is buried in
static float open_point_light(const struct sky_occlusion_refresh *refresh, vec3_t origin, vec3_t normal, int *looked, int *ray, float seen[3],
	bool *freed_out)
{
	float back[3];
	float all = point_light(refresh, origin, normal, -1, looked, ray, seen, back);

	if (freed_out != NULL)
	{
		*freed_out = false;
	}
	if (all > 1e-4f && SDL_max(seen[0], SDL_max(seen[1], seen[2])) < REFRESH_BURIED_SEEN * all)
	{
		int own = buried_in(refresh, origin);

		if (own >= 0)
		{
			all = point_light(refresh, origin, normal, own, looked, ray, seen, back);
			if (freed_out != NULL)
			{
				*freed_out = true;
			}
		}
	}
	// What the things round the point send back is of the light on them,
	// and that is taken to be as much of the sky's as the point itself gets
	// (the wall at whose foot it lies is lit about as it is): in a closed
	// room, where none comes, the walls send none back, however pale
	{
		float lit = all > 1e-4f ? SDL_clamp(SDL_max(seen[0], SDL_max(seen[1], seen[2])) / all, 0.0f, 1.0f) : 0.0f;

		for (int c = 0; c < 3; c++)
		{
			seen[c] += refresh->reflected * lit * back[c];
		}
	}
	return all;
}

// The light at a point that may be under a solid thing's skin (rise_out):
// the point's own (lift along normal off it) or, if it is under one, that
// of where it comes out, whichever is more. A ray straight up tells inside
// from under only of a closed thing: under a mill's body on its post, a
// house's upper floor jutting out, it goes through a floor, a ceiling and
// a roof, an odd number, and the point would be taken up into the dark
// room; there the point's own light is the more. risen_normal_kept: the
// point where it comes out faces as normal does (the layers': up), not as
// the surface there. risen_out (may be NULL): whether the light is not
// the point's own as it lies: that of where it comes out, or that without
// the thing it is buried in (a floor's texel by the wall, inside)
static float risen_point_light(const struct sky_occlusion_refresh *refresh, vec3_t point, vec3_t normal, float lift, bool risen_normal_kept,
	int *looked, int *ray, float seen[3], bool *risen_out)
{
	bool freed = false;
	float all = open_point_light(refresh, vec3_add(point, vec3_scale(normal, lift)), normal, looked, ray, seen, &freed);
	vec3_t risen = point;
	vec3_t risen_normal = normal;

	if (risen_out != NULL)
	{
		*risen_out = freed;
	}

	if (rise_out(refresh, &risen, &risen_normal))
	{
		vec3_t facing = risen_normal_kept ? normal : risen_normal;
		float risen_seen[3];
		float risen_all = open_point_light(refresh, vec3_add(risen, vec3_scale(facing, REFRESH_LIFT_METERS)), facing, looked, ray, risen_seen, NULL);
		float own = all > 1e-4f ? SDL_max(seen[0], SDL_max(seen[1], seen[2])) / all : 1.0f;
		float out = risen_all > 1e-4f ? SDL_max(risen_seen[0], SDL_max(risen_seen[1], risen_seen[2])) / risen_all : 1.0f;

		if (out > own)
		{
			SDL_memcpy(seen, risen_seen, sizeof(float) * 3);
			all = risen_all;
			if (risen_out != NULL)
			{
				*risen_out = true;
			}
		}
	}
	return all;
}

// Where a texel of the ground is (row, column of the part) and how the land
// faces there
static void ground_point(const struct sky_occlusion_refresh *refresh, int row, int column, vec3_t *point, vec3_t *normal)
{
	float cells_per_texel = (float)refresh->map_size / (float)refresh->ground_size;
	float cell = refresh->cell_size;
	// (where the texel is, in cells: as the bake's accumulate shader has it)
	float x = (((float)(refresh->ground_x + column) + 0.5f) * cells_per_texel - 0.5f) * cell;
	float z = (((float)(refresh->ground_y + row) + 0.5f) * cells_per_texel - 0.5f) * cell;

	*point = vec3_make(x, terrain_sample_height_meters(refresh->terrain, x, z), z);
	*normal = vec3_normalize(vec3_make(
		terrain_sample_height_meters(refresh->terrain, x - cell, z) - terrain_sample_height_meters(refresh->terrain, x + cell, z), 2.0f * cell,
		terrain_sample_height_meters(refresh->terrain, x, z - cell) - terrain_sample_height_meters(refresh->terrain, x, z + cell)));
}

// A texel of the ground set: the light that comes to it (seen, of all), and
// whether it is not its own as it lies (risen_point_light)
static void put_ground(struct sky_occlusion_refresh *refresh, int row, int column, const float seen[3], float all, bool risen)
{
	size_t texel = (size_t)row * (size_t)refresh->ground_width + (size_t)column;
	// (how much comes, as the most of the three; and its colour beside)
	float most = SDL_max(seen[0], SDL_max(seen[1], seen[2]));

	if (refresh->ground_risen != NULL)
	{
		refresh->ground_risen[texel] = risen ? 1 : 0;
	}
	refresh->ground[texel] = (uint8_t)(SDL_clamp(all > 1e-4f ? most / all : 1.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
	for (int k = 0; k < 3; k++)
	{
		// (washed out: under a bush every ray comes through its leaves, but
		// outdoors far more light comes round, of the sky's own colour)
		float hue = SDL_clamp(most > 1e-6f ? seen[k] / most : 1.0f, 0.0f, 1.0f);

		refresh->ground_tint[texel * 3 + (size_t)k] = (uint8_t)((1.0f + (hue - 1.0f) * refresh->colour) * 255.0f + 0.5f);
	}
}

// One row of the ground's texels
static void ground_row(struct sky_occlusion_refresh *refresh, int row, int *looked, int *ray)
{
	for (int column = 0; column < refresh->ground_width; column++)
	{
		vec3_t point;
		vec3_t normal;
		float seen[3];
		float all;
		// (under a rock's skin: lit as the rock's top is)
		bool risen = false;

		ground_point(refresh, row, column, &point, &normal);
		all = risen_point_light(refresh, point, normal, REFRESH_LIFT_METERS, false, looked, ray, seen, &risen);
		put_ground(refresh, row, column, seen, all, risen);
	}
}

// Where a texel of a layer is (row, column of the part): that high above
// the ground
static vec3_t layer_point(const struct sky_occlusion_refresh *refresh, int row, int column, int layer)
{
	float texel_meters = (float)refresh->map_size * refresh->cell_size / (float)refresh->layer_size;
	float x = ((float)(refresh->layer_x + column) + 0.5f) * texel_meters;
	float z = ((float)(refresh->layer_y + row) + 0.5f) * texel_meters;
	// (the ground at the nearest of the map's points, as the bake's)
	float ground = terrain_height_meters_clamped(refresh->terrain,
		SDL_clamp((int32_t)SDL_floorf(x / refresh->cell_size + 0.5f), 0, refresh->map_size - 1),
		SDL_clamp((int32_t)SDL_floorf(z / refresh->cell_size + 0.5f), 0, refresh->map_size - 1));

	return vec3_make(x, ground + sky_occlusion_layer_heights[layer], z);
}

static void put_layer(struct sky_occlusion_refresh *refresh, int row, int column, int layer, const float seen[3], float all)
{
	refresh->layers[((size_t)row * (size_t)refresh->layer_width + (size_t)column) * 4 + (size_t)layer] =
		(uint8_t)(SDL_clamp(all > 1e-4f ? SDL_max(seen[0], SDL_max(seen[1], seen[2])) / all : 1.0f, 0.0f, 1.0f) * 255.0f + 0.5f);
}

// One row of the layers' texels: the four heights above the ground, each
// lit as a surface facing up would be
static void layer_row(struct sky_occlusion_refresh *refresh, int row, int *looked, int *ray)
{
	for (int column = 0; column < refresh->layer_width; column++)
	{
		for (int layer = 0; layer < SKY_OCCLUSION_LAYERS; layer++)
		{
			float seen[3];
			float all;

			// (a layer's point inside a rock or a wall: the same)
			all = risen_point_light(refresh, layer_point(refresh, row, column, layer), vec3_make(0.0f, 1.0f, 0.0f), 0.0f, true, looked, ray, seen,
				NULL);
			put_layer(refresh, row, column, layer, seen, all);
		}
	}
}

// The cells' sums with the part's new cells in (as sky_occlusion.c's
// make_cell_sums and take_ground have them), made here so that the frame
// that takes the part does not wait for them
static void make_new_sums(struct sky_occlusion_refresh *refresh)
{
	int size = refresh->map_size;
	int stride = size + 1;
	int per_cell = refresh->ground_size / size;
	int first_x = refresh->ground_x / per_cell;
	int first_z = refresh->ground_y / per_cell;
	int last_x = (refresh->ground_x + refresh->ground_width) / per_cell;
	int last_z = (refresh->ground_y + refresh->ground_height) / per_cell;

	if (refresh->cells_cpu == NULL)
	{
		return;
	}
	refresh->cell_sums = SDL_calloc((size_t)stride * (size_t)stride, sizeof(uint32_t));
	if (refresh->cell_sums == NULL)
	{
		return;
	}
	for (int z = 0; z < size; z++)
	{
		uint32_t row = 0;

		for (int x = 0; x < size; x++)
		{
			uint32_t value = refresh->cells_cpu[(size_t)z * (size_t)size + (size_t)x];

			if (x >= first_x && x < last_x && z >= first_z && z < last_z)
			{
				int sum = 0;

				for (int k = 0; k < per_cell * per_cell; k++)
				{
					sum += refresh->ground[(size_t)(z * per_cell + k / per_cell - refresh->ground_y) * (size_t)refresh->ground_width
						+ (size_t)(x * per_cell + k % per_cell - refresh->ground_x)];
				}
				value = (uint32_t)((sum + per_cell * per_cell / 2) / (per_cell * per_cell));
			}
			row += value;
			refresh->cell_sums[(size_t)(z + 1) * (size_t)stride + (size_t)x + 1] = refresh->cell_sums[(size_t)z * (size_t)stride + (size_t)x + 1] + row;
		}
	}
}

// The ground's texels that are not the open ground's own, at the edge of
// what they are under, take what their neighbours of the open ground get,
// a meter in from the edge (REFRESH_SPREAD_TEXELS passes, a texel each):
// those that get next to none of the sky's light, shut in (the floor of a
// house with no way in), those under a solid thing's skin that have the
// light of where it comes out (the windmill's foot's floor: its roof's; a
// rock's: its top's) and those buried in one thing that have the light
// without it (that floor by the wall: the open sky's). The texture is read between its texels,
// and a wall is seldom along them: left as they are they darken, or
// lighten with the roof's light, the ground outside by the wall as far as
// half a texel, in steps along a round or slanted wall. This way what is
// wrong is inside, where nobody goes, and the middle of a large rock's top
// keeps the top's light
static void spread_into_closed(struct sky_occlusion_refresh *refresh)
{
	size_t count = (size_t)refresh->ground_width * (size_t)refresh->ground_height;
	uint8_t closed_under = (uint8_t)(REFRESH_BURIED_SEEN * 255.0f + 0.5f);
	uint8_t *ground = SDL_malloc(count);
	uint8_t *tint = SDL_malloc(count * 3);
	// (1: not the open ground's own; taken off as each is given its neighbours')
	uint8_t *inside = SDL_malloc(count);
	uint8_t *inside_before = SDL_malloc(count);

	for (size_t i = 0; inside != NULL && i < count; i++)
	{
		inside[i] = refresh->ground[i] < closed_under || (refresh->ground_risen != NULL && refresh->ground_risen[i] != 0) ? 1 : 0;
	}
	for (int pass = 0; ground != NULL && tint != NULL && inside != NULL && inside_before != NULL && pass < REFRESH_SPREAD_TEXELS; pass++)
	{
		SDL_memcpy(ground, refresh->ground, count);
		SDL_memcpy(tint, refresh->ground_tint, count * 3);
		SDL_memcpy(inside_before, inside, count);
		#pragma omp parallel for schedule(static) num_threads(refresh->thread_count)
		for (int row = 0; row < refresh->ground_height; row++)
		{
			for (int column = 0; column < refresh->ground_width; column++)
			{
				size_t texel = (size_t)row * (size_t)refresh->ground_width + (size_t)column;
				int sum = 0;
				int sums[3] = { 0, 0, 0 };
				int lit = 0;

				if (inside_before[texel] == 0)
				{
					continue;
				}
				for (int side = 0; side < 9; side++)
				{
					int beside_x = column + side % 3 - 1;
					int beside_y = row + side / 3 - 1;
					size_t beside;

					if (beside_x < 0 || beside_y < 0 || beside_x >= refresh->ground_width || beside_y >= refresh->ground_height)
					{
						continue;
					}
					beside = (size_t)beside_y * (size_t)refresh->ground_width + (size_t)beside_x;
					if (inside_before[beside] != 0)
					{
						continue;
					}
					sum += ground[beside];
					for (int k = 0; k < 3; k++)
					{
						sums[k] += tint[beside * 3 + (size_t)k];
					}
					lit++;
				}
				if (lit == 0)
				{
					continue;
				}
				refresh->ground[texel] = (uint8_t)((sum + lit / 2) / lit);
				for (int k = 0; k < 3; k++)
				{
					refresh->ground_tint[texel * 3 + (size_t)k] = (uint8_t)((sums[k] + lit / 2) / lit);
				}
				inside[texel] = 0;
			}
		}
	}
	SDL_free(ground);
	SDL_free(tint);
	SDL_free(inside);
	SDL_free(inside_before);
}

// Every row of the part, the rays on the CPU
static void cpu_rows(struct sky_occlusion_refresh *refresh)
{
	int rows = refresh->ground_height + refresh->layer_height;

	#pragma omp parallel num_threads(refresh->thread_count)
	{
		// (per thread: which ray last looked at each object)
		int *looked = refresh->object_count > 0 ? SDL_calloc((size_t)refresh->object_count, sizeof(int)) : NULL;
		int ray = 0;

		#pragma omp for schedule(dynamic, 2)
		for (int row = 0; row < rows; row++)
		{
			if (SDL_GetAtomicInt(&refresh->cancel) != 0)
			{
				continue;
			}
			if (row < refresh->ground_height)
			{
				ground_row(refresh, row, looked, &ray);
			}
			else
			{
				layer_row(refresh, row - refresh->ground_height, looked, &ray);
			}
		}
		SDL_free(looked);
	}
}

// Whether two objects are the same to a ray but for where they stand: the
// same model's triangles, the same leaves (a model's may differ: only a
// plant's cut out parts let light through, and that is its type's to say)
static bool same_model(const refresh_object_t *a, const refresh_object_t *b)
{
	return a->bvh.nodes == b->bvh.nodes && a->positions == b->positions && a->solid_triangles == b->solid_triangles
		&& a->veil_count == b->veil_count
		&& (a->veil_count == 0 || SDL_memcmp(a->veils, b->veils, sizeof(mesh_bvh_veil_t) * (size_t)a->veil_count) == 0);
}

// The part's objects as sky_rays.comp reads them (sky_rays_pack.h): each
// model's tree once, the objects, the grid. False if out of memory
static bool pack_scene(struct sky_occlusion_refresh *refresh)
{
	int cells = refresh->grid_columns * refresh->grid_rows;
	int *model_of = SDL_malloc(sizeof(int) * (size_t)SDL_max(refresh->object_count, 1));
	int *firsts = SDL_malloc(sizeof(int) * (size_t)SDL_max(refresh->object_count, 1));
	int model_count = 0;
	size_t range_count = 0;
	uint32_t range_word;
	bool ok = model_of != NULL && firsts != NULL;

	// (the models: by the first object of each)
	for (int i = 0; ok && i < refresh->object_count; i++)
	{
		int model = -1;

		for (int m = 0; m < model_count && model < 0; m++)
		{
			if (same_model(&refresh->objects[firsts[m]], &refresh->objects[i]))
			{
				model = m;
			}
		}
		if (model < 0)
		{
			model = model_count;
			firsts[model_count++] = i;
			range_count += (size_t)(refresh->objects[i].veil_count + refresh->objects[i].face_count);
		}
		model_of[i] = model;
	}
	refresh->model_word_count = (size_t)model_count * SKY_RAYS_MODEL_WORDS + range_count * SKY_RAYS_RANGE_WORDS;
	refresh->grid_word_count = (size_t)cells + 1 + (size_t)refresh->grid_first[cells];
	refresh->model_words = SDL_calloc(SDL_max(refresh->model_word_count, 1), sizeof(uint32_t));
	refresh->object_words = SDL_calloc((size_t)SDL_max(refresh->object_count, 1) * SKY_RAYS_OBJECT_FLOATS, sizeof(float));
	refresh->grid_words = SDL_malloc(sizeof(uint32_t) * refresh->grid_word_count);
	ok = ok && refresh->model_words != NULL && refresh->object_words != NULL && refresh->grid_words != NULL;
	// (the ranges come after all the models, in the same list)
	range_word = (uint32_t)model_count * SKY_RAYS_MODEL_WORDS;
	for (int m = 0; ok && m < model_count; m++)
	{
		const refresh_object_t *object = &refresh->objects[firsts[m]];
		sky_rays_tree_t tree;

		ok = sky_rays_geometry_add(&refresh->geometry, &object->bvh, object->positions, object->vertex_count, object->indices, &tree);
		if (!ok)
		{
			break;
		}
		sky_rays_pack_model(&refresh->model_words[(size_t)m * SKY_RAYS_MODEL_WORDS], &tree, object->solid_triangles, range_word,
			(uint32_t)object->veil_count, (uint32_t)object->face_count, object->mean_colour);
		for (int v = 0; v < object->veil_count; v++, range_word += SKY_RAYS_RANGE_WORDS)
		{
			sky_rays_pack_range(&refresh->model_words[range_word], object->veils[v].first_triangle, object->veils[v].triangle_count,
				object->veils[v].passes);
		}
		for (int f = 0; f < object->face_count; f++, range_word += SKY_RAYS_RANGE_WORDS)
		{
			sky_rays_pack_range(&refresh->model_words[range_word], object->faces[f].first_triangle, object->faces[f].triangle_count,
				object->faces[f].colour);
		}
	}
	for (int i = 0; ok && i < refresh->object_count; i++)
	{
		const refresh_object_t *object = &refresh->objects[i];

		sky_rays_pack_object(&refresh->object_words[(size_t)i * SKY_RAYS_OBJECT_FLOATS], object->place, object->inverse_scale, object->rotation,
			object->middle, object->radius, (uint32_t)model_of[i], refresh->grid_x, refresh->grid_z, REFRESH_GRID_CELL_METERS, refresh->grid_columns,
			refresh->grid_rows);
	}
	for (int c = 0; ok && c <= cells; c++)
	{
		refresh->grid_words[c] = (uint32_t)refresh->grid_first[c];
	}
	for (int i = 0; ok && i < refresh->grid_first[cells]; i++)
	{
		refresh->grid_words[(size_t)cells + 1 + (size_t)i] = (uint32_t)refresh->grid_items[i];
	}
	SDL_free(model_of);
	SDL_free(firsts);
	return ok;
}

// A point put in a list for the GPU (sky_rays_pack_query, of vectors)
static void pack_point(float *words, vec3_t origin, vec3_t normal)
{
	float origin_floats[3] = { origin.x, origin.y, origin.z };
	float normal_floats[3] = { normal.x, normal.y, normal.z };

	sky_rays_pack_query(words, origin_floats, -1, normal_floats);
}

// One list of points asked of the GPU (queries: SKY_RAYS_QUERY_FLOATS
// floats each) and waited for (results: SKY_RAYS_RESULT_FLOATS each; what
// point_light gives). False if given up meanwhile or it could not be done
static bool ask_gpu(struct sky_occlusion_refresh *refresh, const float *queries, int count, float *results)
{
	if (count <= 0)
	{
		return true;
	}
	refresh->ask_queries = queries;
	refresh->ask_count = count;
	refresh->ask_results = results;
	refresh->ask_failed = false;
	refresh->gpu_points += count;
	SDL_SetAtomicInt(&refresh->asked, 1);
	while (!SDL_WaitSemaphoreTimeout(refresh->answered, 20))
	{
		if (SDL_GetAtomicInt(&refresh->cancel) != 0)
		{
			return false;
		}
	}
	return !refresh->ask_failed;
}

// How much of the sky's light a point gets, of what point_light gave
static float light_share(const float *result)
{
	float all = result[3];

	return all > 1e-4f ? SDL_max(result[0], SDL_max(result[1], result[2])) / all : 1.0f;
}

// Every point of the part, the rays on the GPU: what cpu_rows does, but a
// list of points at a time. First each point as it lies and, if it is
// under a solid thing's skin, where it comes out (risen_point_light); then
// again, without the thing, those found buried in one (open_point_light);
// then what comes of them put together as those two do. False if given up
// or it could not be done
static bool gpu_work(struct sky_occlusion_refresh *refresh)
{
	int ground_points = refresh->ground_width * refresh->ground_height;
	int layer_row_points = refresh->layer_width * SKY_OCCLUSION_LAYERS;
	int points = ground_points + refresh->layer_height * layer_row_points;
	int rows = refresh->ground_height + refresh->layer_height;
	// (a point's own query is numbered as the point; those risen come after)
	float *queries = SDL_malloc(sizeof(float) * SKY_RAYS_QUERY_FLOATS * 2 * (size_t)points);
	float *results = SDL_malloc(sizeof(float) * SKY_RAYS_RESULT_FLOATS * 2 * (size_t)points);
	float *risen_words = SDL_malloc(sizeof(float) * SKY_RAYS_QUERY_FLOATS * (size_t)points);
	int *risen_query = SDL_malloc(sizeof(int) * (size_t)points);
	int *buried = SDL_malloc(sizeof(int) * 2 * (size_t)points);
	uint8_t *freed = SDL_calloc(2 * (size_t)points, 1);
	float *again_queries = NULL;
	float *again_results = NULL;
	int count = points;
	int again_count = 0;
	bool ok = queries != NULL && results != NULL && risen_words != NULL && risen_query != NULL && buried != NULL && freed != NULL;

	// The points, and where those under a skin come out
	if (ok)
	{
		#pragma omp parallel for schedule(dynamic, 4) num_threads(refresh->thread_count)
		for (int row = 0; row < rows; row++)
		{
			bool ground = row < refresh->ground_height;
			int row_points = ground ? refresh->ground_width : layer_row_points;
			int first = ground ? row * refresh->ground_width : ground_points + (row - refresh->ground_height) * layer_row_points;

			for (int k = 0; k < row_points; k++)
			{
				int p = first + k;
				vec3_t point;
				vec3_t normal = vec3_make(0.0f, 1.0f, 0.0f);
				vec3_t origin;
				vec3_t risen;
				vec3_t risen_normal;

				if (ground)
				{
					ground_point(refresh, row, k, &point, &normal);
					origin = vec3_add(point, vec3_scale(normal, REFRESH_LIFT_METERS));
				}
				else
				{
					point = layer_point(refresh, row - refresh->ground_height, k / SKY_OCCLUSION_LAYERS, k % SKY_OCCLUSION_LAYERS);
					origin = point;
				}
				pack_point(&queries[(size_t)p * SKY_RAYS_QUERY_FLOATS], origin, normal);
				risen = point;
				risen_normal = normal;
				risen_query[p] = -1;
				if (rise_out(refresh, &risen, &risen_normal))
				{
					// (the ground's faces as the surface there; a layer's, up)
					vec3_t facing = ground ? risen_normal : normal;

					origin = vec3_add(risen, vec3_scale(facing, REFRESH_LIFT_METERS));
					pack_point(&risen_words[(size_t)p * SKY_RAYS_QUERY_FLOATS], origin, facing);
					risen_query[p] = 0;
				}
			}
		}
		for (int p = 0; p < points; p++)
		{
			if (risen_query[p] == 0)
			{
				SDL_memcpy(&queries[(size_t)count * SKY_RAYS_QUERY_FLOATS], &risen_words[(size_t)p * SKY_RAYS_QUERY_FLOATS],
					sizeof(float) * SKY_RAYS_QUERY_FLOATS);
				risen_query[p] = count++;
			}
		}
	}
	ok = ok && SDL_GetAtomicInt(&refresh->cancel) == 0 && pack_scene(refresh) && ask_gpu(refresh, queries, count, results);
	// Those that get next to nothing and are buried in one thing: again
	// without it
	if (ok)
	{
		#pragma omp parallel for schedule(dynamic, 1024) num_threads(refresh->thread_count)
		for (int q = 0; q < count; q++)
		{
			const float *result = &results[(size_t)q * SKY_RAYS_RESULT_FLOATS];
			const float *query = &queries[(size_t)q * SKY_RAYS_QUERY_FLOATS];

			buried[q] = -1;
			if (result[3] > 1e-4f && SDL_max(result[0], SDL_max(result[1], result[2])) < REFRESH_BURIED_SEEN * result[3])
			{
				buried[q] = buried_in(refresh, vec3_make(query[0], query[1], query[2]));
			}
		}
		for (int q = 0; q < count; q++)
		{
			again_count += buried[q] >= 0 ? 1 : 0;
		}
	}
	if (ok && again_count > 0)
	{
		int next = 0;

		again_queries = SDL_malloc(sizeof(float) * SKY_RAYS_QUERY_FLOATS * (size_t)again_count);
		again_results = SDL_malloc(sizeof(float) * SKY_RAYS_RESULT_FLOATS * (size_t)again_count);
		ok = again_queries != NULL && again_results != NULL;
		for (int q = 0; ok && q < count; q++)
		{
			if (buried[q] >= 0)
			{
				const float *query = &queries[(size_t)q * SKY_RAYS_QUERY_FLOATS];

				sky_rays_pack_query(&again_queries[(size_t)next * SKY_RAYS_QUERY_FLOATS], query, buried[q], query + 4);
				next++;
			}
		}
		ok = ok && ask_gpu(refresh, again_queries, again_count, again_results);
		next = 0;
		for (int q = 0; ok && q < count; q++)
		{
			if (buried[q] >= 0)
			{
				SDL_memcpy(&results[(size_t)q * SKY_RAYS_RESULT_FLOATS], &again_results[(size_t)next * SKY_RAYS_RESULT_FLOATS],
					sizeof(float) * SKY_RAYS_RESULT_FLOATS);
				freed[q] = 1;
				next++;
			}
		}
	}
	if (ok)
	{
		// What the things round a point send back, by how much of the
		// sky's the point itself gets (open_point_light)
		for (int q = 0; q < count; q++)
		{
			float *result = &results[(size_t)q * SKY_RAYS_RESULT_FLOATS];
			float lit = result[3] > 1e-4f ? SDL_clamp(SDL_max(result[0], SDL_max(result[1], result[2])) / result[3], 0.0f, 1.0f) : 0.0f;

			for (int c = 0; c < 3; c++)
			{
				result[c] += refresh->reflected * lit * result[4 + c];
			}
		}
		// A point's own light or, if it is under a skin, that of where it
		// comes out, whichever is more (risen_point_light)
		for (int p = 0; p < points; p++)
		{
			const float *result = &results[(size_t)p * SKY_RAYS_RESULT_FLOATS];
			bool risen = freed[p] != 0;

			if (risen_query[p] >= 0)
			{
				const float *out = &results[(size_t)risen_query[p] * SKY_RAYS_RESULT_FLOATS];

				if (light_share(out) > light_share(result))
				{
					result = out;
					risen = true;
				}
			}
			if (p < ground_points)
			{
				put_ground(refresh, p / refresh->ground_width, p % refresh->ground_width, result, result[3], risen);
			}
			else
			{
				int k = p - ground_points;

				put_layer(refresh, k / layer_row_points, k % layer_row_points / SKY_OCCLUSION_LAYERS, k % SKY_OCCLUSION_LAYERS, result, result[3]);
			}
		}
	}
	SDL_free(queries);
	SDL_free(results);
	SDL_free(risen_words);
	SDL_free(risen_query);
	SDL_free(buried);
	SDL_free(freed);
	SDL_free(again_queries);
	SDL_free(again_results);
	return ok;
}

// The part worked out on the CPU too, and how the two differ told in the
// log (the GPU's is what stays)
static void compare_with_cpu(struct sky_occlusion_refresh *refresh, double gpu_seconds)
{
	size_t ground_bytes = (size_t)refresh->ground_width * (size_t)refresh->ground_height;
	size_t layer_bytes = (size_t)refresh->layer_width * (size_t)refresh->layer_height * 4;
	uint8_t *ground = SDL_malloc(ground_bytes);
	uint8_t *tint = SDL_malloc(ground_bytes * 3);
	uint8_t *risen = SDL_malloc(ground_bytes);
	uint8_t *layers = SDL_malloc(layer_bytes);
	uint64_t start = SDL_GetPerformanceCounter();

	if (ground != NULL && tint != NULL && risen != NULL && layers != NULL)
	{
		size_t ground_off = 0;
		size_t ground_far_off = 0;
		size_t tint_off = 0;
		size_t risen_off = 0;
		size_t layers_off = 0;
		size_t layers_far_off = 0;
		int ground_worst = 0;
		int tint_worst = 0;
		int layers_worst = 0;
		double ground_sum = 0.0;
		double layers_sum = 0.0;

		SDL_memcpy(ground, refresh->ground, ground_bytes);
		SDL_memcpy(tint, refresh->ground_tint, ground_bytes * 3);
		SDL_memcpy(risen, refresh->ground_risen, ground_bytes);
		SDL_memcpy(layers, refresh->layers, layer_bytes);
		cpu_rows(refresh);
		for (size_t i = 0; i < ground_bytes; i++)
		{
			int difference = SDL_abs((int)ground[i] - (int)refresh->ground[i]);

			ground_off += difference > 1 ? 1 : 0;
			ground_far_off += difference > 8 ? 1 : 0;
			ground_worst = SDL_max(ground_worst, difference);
			ground_sum += (double)difference;
			risen_off += risen[i] != refresh->ground_risen[i] ? 1 : 0;
			for (int k = 0; k < 3; k++)
			{
				int hue = SDL_abs((int)tint[i * 3 + (size_t)k] - (int)refresh->ground_tint[i * 3 + (size_t)k]);

				// (a dark texel's hue is of next to nothing: not told)
				if (ground[i] > 12)
				{
					tint_off += hue > 4 ? 1 : 0;
					tint_worst = SDL_max(tint_worst, hue);
				}
			}
		}
		for (size_t i = 0; i < layer_bytes; i++)
		{
			int difference = SDL_abs((int)layers[i] - (int)refresh->layers[i]);

			layers_off += difference > 1 ? 1 : 0;
			layers_far_off += difference > 8 ? 1 : 0;
			layers_worst = SDL_max(layers_worst, difference);
			layers_sum += (double)difference;
		}
		SDL_Log("Sky occlusion: the GPU's rays against the CPU's (of 255): the ground's %d texels, %d differ by more than 1, %d by more than 8, "
			"the worst by %d, %.3f on average; %d not risen alike; the colour of %d by more than 4, the worst by %d; the layers' %d points, "
			"%d by more than 1, %d by more than 8, the worst by %d, %.3f on average. The GPU took %.2f s (%d points asked), the CPU %.2f s",
			(int)ground_bytes, (int)ground_off, (int)ground_far_off, ground_worst, ground_sum / (double)SDL_max(ground_bytes, 1), (int)risen_off,
			(int)tint_off, tint_worst, (int)layer_bytes, (int)layers_off, (int)layers_far_off, layers_worst,
			layers_sum / (double)SDL_max(layer_bytes, 1), gpu_seconds, refresh->gpu_points,
			(double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency());
		SDL_memcpy(refresh->ground, ground, ground_bytes);
		SDL_memcpy(refresh->ground_tint, tint, ground_bytes * 3);
		SDL_memcpy(refresh->ground_risen, risen, ground_bytes);
		SDL_memcpy(refresh->layers, layers, layer_bytes);
	}
	SDL_free(ground);
	SDL_free(tint);
	SDL_free(risen);
	SDL_free(layers);
}

static int SDLCALL refresh_thread(void *data)
{
	struct sky_occlusion_refresh *refresh = data;
	uint64_t start = SDL_GetPerformanceCounter();

	// (the whole map's squares: found once)
	if (!refresh->highest_known)
	{
		float highest = -1e30f;

		for (int32_t y = 0; y < refresh->map_size; y++)
		{
			for (int32_t x = 0; x < refresh->map_size; x++)
			{
				highest = SDL_max(highest, terrain_height_meters_clamped(refresh->terrain, x, y));
			}
		}
		refresh->highest = highest;
		refresh->highest_known = true;
	}
	if (!refresh->on_gpu)
	{
		cpu_rows(refresh);
	}
	else if (!gpu_work(refresh))
	{
		refresh->gpu_failed = SDL_GetAtomicInt(&refresh->cancel) == 0;
	}
	else if (refresh->compare && SDL_GetAtomicInt(&refresh->cancel) == 0)
	{
		compare_with_cpu(refresh, (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency());
	}
	if (SDL_GetAtomicInt(&refresh->cancel) == 0 && !refresh->gpu_failed)
	{
		spread_into_closed(refresh);
		make_new_sums(refresh);
	}
	refresh->seconds = (double)(SDL_GetPerformanceCounter() - start) / (double)SDL_GetPerformanceFrequency();
	SDL_SetAtomicInt(&refresh->state, REFRESH_DONE);
	return 0;
}

// The objects whose balls reach into the rectangle (meters), as they stand
// now; false if out of memory
static bool gather_objects(struct sky_occlusion_refresh *refresh, const objects_t *objects, float least_height, float first_x, float first_z,
	float last_x, float last_z)
{
	int capacity = 0;
	int *counts;
	int cells;
	int told[REFRESH_LEAVES_TOLD];
	int told_count = 0;

	refresh->grid_x = first_x;
	refresh->grid_z = first_z;
	refresh->grid_columns = SDL_max((int)SDL_ceilf((last_x - first_x) / REFRESH_GRID_CELL_METERS), 1);
	refresh->grid_rows = SDL_max((int)SDL_ceilf((last_z - first_z) / REFRESH_GRID_CELL_METERS), 1);
	cells = refresh->grid_columns * refresh->grid_rows;
	// (hidden, their shadows are not drawn either: none in the way)
	for (int i = 0; !objects->hidden && i < objects->instance_count; i++)
	{
		const object_instance_t *instance = &objects->instances[i];
		const object_model_t *model;
		refresh_object_t *object;
		vec3_t middle;
		float radius;
		float scale;
		int model_index;

		if ((instance->state & (OBJECT_STATE_HIDDEN | OBJECT_STATE_DEAD)) != 0)
		{
			continue;
		}
		// (a quick look first: most of the map's objects are far away)
		if (instance->x < first_x - 256.0f || instance->x > last_x + 256.0f || instance->z < first_z - 256.0f || instance->z > last_z + 256.0f)
		{
			continue;
		}
		// (the bake draws the far shadow map's: objects_cull.comp)
		if (objects->types.types[instance->type].shadow != OBJECT_SHADOW_ALL)
		{
			continue;
		}
		model_index = objects_instance_model(objects, instance);
		if (model_index < 0)
		{
			continue;
		}
		model = &objects->models[model_index];
		scale = SDL_max(instance->scale, 1e-4f);
		// (the bake leaves the low ones out the same way: objects_cull.comp)
		if (model->bvh.nodes == NULL || model->bounds_maximum.y * scale < least_height)
		{
			continue;
		}
		middle = vec3_add(vec3_make(instance->x, objects_instance_base_y(instance), instance->z),
			turn(instance->rotation, vec3_scale(vec3_add(model->bounds_minimum, model->bounds_maximum), 0.5f * scale)));
		radius = 0.5f * scale * vec3_length(vec3_subtract(model->bounds_maximum, model->bounds_minimum));
		if (middle.x + radius < first_x || middle.x - radius > last_x || middle.z + radius < first_z || middle.z - radius > last_z)
		{
			continue;
		}
		if (refresh->object_count == capacity)
		{
			int grown_capacity = SDL_max(capacity * 2, 256);
			refresh_object_t *grown = SDL_realloc(refresh->objects, sizeof(refresh_object_t) * (size_t)grown_capacity);

			if (grown == NULL)
			{
				return false;
			}
			refresh->objects = grown;
			capacity = grown_capacity;
		}
		object = &refresh->objects[refresh->object_count++];
		object->positions = model->collision_positions;
		object->vertex_count = model->collision_vertex_count;
		object->indices = model->collision_indices;
		object->bvh = model->bvh;
		object->name = model->name;
		object->solid_triangles = (uint32_t)(model->collision_index_count / 3);
		// Its leaves: a card lets through what goes by the leaf (the holes
		// of its picture), and of what falls on the leaf, leaf_light of
		// it, of the leaf's colour. What is not cut out (a twig) stops it
		object->veil_count = 0;
		object->plant = objects->types.types[instance->type].sway_meters > 0.0f;
		for (int m = 0; m < model->material_count; m++)
		{
			object->plant = object->plant || model->materials[m].plant;
		}
		for (int m = 0; m < model->material_count && object->veil_count < REFRESH_VEILS; m++)
		{
			const object_material_t *material = &model->materials[m];
			mesh_bvh_veil_t *veil;
			float strongest = SDL_max(material->ray_colour[0], SDL_max(material->ray_colour[1], material->ray_colour[2]));
			bool tell = told_count < REFRESH_LEAVES_TOLD;
			// (a plant: its pobj says so, or its type sways in the wind)
			bool leafy = material->plant || objects->types.types[instance->type].sway_meters > 0.0f;

			if (material->ray_triangle_count <= 0 || !material->alpha_tested)
			{
				continue;
			}
			veil = &object->veils[object->veil_count++];
			veil->first_triangle = (uint32_t)material->ray_first_triangle;
			veil->triangle_count = (uint32_t)material->ray_triangle_count;
			for (int k = 0; k < 3; k++)
			{
				// (only a plant's is leaf: a windmill's lattice, a window's
				// grate are cut out too, and what is there of them is wood
				// or iron, which stops the light)
				veil->passes[k] = (1.0f - material->ray_cover)
					+ (leafy ? material->ray_cover * refresh->leaf_light * (strongest > 1e-4f ? material->ray_colour[k] / strongest : 1.0f) : 0.0f);
			}
			for (int k = 0; k < told_count; k++)
			{
				tell = tell && told[k] != model_index * OBJECT_MODEL_MAX_MATERIALS + m;
			}
			if (tell)
			{
				told[told_count++] = model_index * OBJECT_MODEL_MAX_MATERIALS + m;
				SDL_Log("Sky occlusion: %s of %s (material %d, its picture from %.2f %.2f to %.2f %.2f): %.0f%% of a card is there, its colour "
					"%.2f %.2f %.2f; a card lets %.2f %.2f %.2f through; the first one met stands at x %.0f z %.0f, %.0f m from the middle, %.0f m across",
					leafy ? "leaves" : "cut out parts", model->name, m, (double)material->ray_uv_minimum[0],
					(double)material->ray_uv_minimum[1], (double)material->ray_uv_maximum[0], (double)material->ray_uv_maximum[1],
					(double)(material->ray_cover * 100.0f), (double)material->ray_colour[0], (double)material->ray_colour[1],
					(double)material->ray_colour[2], (double)veil->passes[0], (double)veil->passes[1], (double)veil->passes[2], (double)instance->x,
					(double)instance->z, (double)SDL_sqrtf((instance->x - refresh->middle_x) * (instance->x - refresh->middle_x)
						+ (instance->z - refresh->middle_z) * (instance->z - refresh->middle_z)), (double)(2.0f * radius));
			}
		}
		// What its solid materials send back: their pictures' mean colours
		object->face_count = 0;
		object->unread_faces = 0;
		object->face_triangles = 0;
		object->mean_colour[0] = object->mean_colour[1] = object->mean_colour[2] = 0.0f;
		for (int m = 0; m < model->material_count && object->face_count < OBJECT_MODEL_MAX_MATERIALS; m++)
		{
			const object_material_t *material = &model->materials[m];

			if (material->ray_triangle_count <= 0 || !material->solid)
			{
				continue;
			}
			if (!material->ray_colour_known)
			{
				object->unread_faces++;
				continue;
			}
			object->faces[object->face_count].first_triangle = (uint32_t)material->ray_first_triangle;
			object->faces[object->face_count].triangle_count = (uint32_t)material->ray_triangle_count;
			SDL_memcpy(object->faces[object->face_count].colour, material->ray_colour, sizeof(float) * 3);
			object->face_count++;
			object->face_triangles += (uint32_t)material->ray_triangle_count;
			for (int k = 0; k < 3; k++)
			{
				object->mean_colour[k] += material->ray_colour[k] * (float)material->ray_triangle_count;
			}
		}
		for (int k = 0; k < 3; k++)
		{
			object->mean_colour[k] = object->face_triangles > 0 ? object->mean_colour[k] / (float)object->face_triangles : REFRESH_PLAIN_COLOUR[k];
		}
		object->place[0] = instance->x;
		object->place[1] = objects_instance_base_y(instance);
		object->place[2] = instance->z;
		SDL_memcpy(object->rotation, instance->rotation, sizeof(object->rotation));
		object->inverse_scale = 1.0f / scale;
		object->middle[0] = middle.x;
		object->middle[1] = middle.y;
		object->middle[2] = middle.z;
		object->radius = radius;
	}
	// Into the grid: counted, then placed
	refresh->grid_first = SDL_calloc((size_t)cells + 1, sizeof(int));
	counts = SDL_calloc((size_t)cells, sizeof(int));
	if (refresh->grid_first == NULL || counts == NULL)
	{
		SDL_free(counts);
		return false;
	}
	for (int pass = 0; pass < 2; pass++)
	{
		for (int i = 0; i < refresh->object_count; i++)
		{
			const refresh_object_t *object = &refresh->objects[i];
			int from_x = SDL_clamp((int)SDL_floorf((object->middle[0] - object->radius - first_x) / REFRESH_GRID_CELL_METERS), 0, refresh->grid_columns - 1);
			int to_x = SDL_clamp((int)SDL_floorf((object->middle[0] + object->radius - first_x) / REFRESH_GRID_CELL_METERS), 0, refresh->grid_columns - 1);
			int from_z = SDL_clamp((int)SDL_floorf((object->middle[2] - object->radius - first_z) / REFRESH_GRID_CELL_METERS), 0, refresh->grid_rows - 1);
			int to_z = SDL_clamp((int)SDL_floorf((object->middle[2] + object->radius - first_z) / REFRESH_GRID_CELL_METERS), 0, refresh->grid_rows - 1);

			for (int cell_z = from_z; cell_z <= to_z; cell_z++)
			{
				for (int cell_x = from_x; cell_x <= to_x; cell_x++)
				{
					int c = cell_z * refresh->grid_columns + cell_x;

					if (pass == 0)
					{
						counts[c]++;
					}
					else
					{
						refresh->grid_items[refresh->grid_first[c] + counts[c]++] = i;
					}
				}
			}
		}
		if (pass == 0)
		{
			for (int c = 0; c < cells; c++)
			{
				refresh->grid_first[c + 1] = refresh->grid_first[c] + counts[c];
				counts[c] = 0;
			}
			refresh->grid_items = SDL_malloc(sizeof(int) * (size_t)SDL_max(refresh->grid_first[cells], 1));
			if (refresh->grid_items == NULL)
			{
				SDL_free(counts);
				return false;
			}
		}
	}
	SDL_free(counts);
	return true;
}

// One object alone against a ray (the probe's: which one is in the way)
static bool object_light(const refresh_object_t *object, vec3_t origin, vec3_t direction, float far, float light[3])
{
	vec3_t from_place = vec3_make(origin.x - object->place[0], origin.y - object->place[1], origin.z - object->place[2]);

	return mesh_bvh_ray_light(&object->bvh, object->positions, object->indices,
		vec3_scale(turn_back(object->rotation, from_place), object->inverse_scale),
		vec3_scale(turn_back(object->rotation, direction), object->inverse_scale), far, 0, object->solid_triangles, object->veils,
		object->veil_count, 0.0f, light, NULL);
}

// The probe's: all the rays of one point told in the log (what stops how
// many of them)
static void probe_point(const struct sky_occlusion_refresh *refresh, const char *what, vec3_t origin, vec3_t normal, int *stopped)
{
	float seen[3] = { 0.0f, 0.0f, 0.0f };
	float all = 0.0f;
	int by_terrain = 0;
	int by_objects = 0;
	int through = 0;
	int sent = 0;

	SDL_memset(stopped, 0, sizeof(int) * (size_t)SDL_max(refresh->object_count, 1));
	for (int k = 0; k < refresh->direction_count; k++)
	{
		vec3_t direction = vec3_make(refresh->directions[k][0], refresh->directions[k][1], refresh->directions[k][2]);
		float facing = vec3_dot(direction, normal);
		float light[3] = { 1.0f, 1.0f, 1.0f };
		int stopper = -1;

		if (facing <= 0.0f)
		{
			continue;
		}
		all += facing;
		sent++;
		for (int i = 0; i < refresh->object_count && stopper < 0; i++)
		{
			if (!object_light(&refresh->objects[i], origin, direction, refresh->ray_meters, light))
			{
				stopper = i;
			}
		}
		if (stopper >= 0)
		{
			stopped[stopper]++;
			by_objects++;
		}
		else if (terrain_blocks(refresh, origin, direction))
		{
			by_terrain++;
		}
		else
		{
			through++;
			for (int c = 0; c < 3; c++)
			{
				seen[c] += facing * light[c];
			}
		}
	}
	SDL_Log("  %s, from x %.2f y %.2f z %.2f (normal %.2f %.2f %.2f): %d rays, %d stopped by objects, %d by the terrain, %d through; "
		"light %.2f %.2f %.2f of the sky's", what, (double)origin.x, (double)origin.y, (double)origin.z, (double)normal.x, (double)normal.y,
		(double)normal.z, sent, by_objects, by_terrain, through, (double)(all > 0.0f ? seen[0] / all : 1.0f),
		(double)(all > 0.0f ? seen[1] / all : 1.0f), (double)(all > 0.0f ? seen[2] / all : 1.0f));
	// (and what the things in the rays' way send back of it)
	{
		float direct[3];
		float back[3];
		int ray = 0;
		float back_all = point_light(refresh, origin, normal, -1, NULL, &ray, direct, back);

		float lit = back_all > 0.0f ? SDL_clamp(SDL_max(direct[0], SDL_max(direct[1], direct[2])) / back_all, 0.0f, 1.0f) : 0.0f;

		SDL_Log("    what stops the rays sends back %.3f %.3f %.3f of the sky's light (their colours' sum %.2f %.2f %.2f, times %.2f, times the %.2f "
			"of the sky's the point gets)",
			(double)(back_all > 0.0f ? refresh->reflected * lit * back[0] / back_all : 0.0f),
			(double)(back_all > 0.0f ? refresh->reflected * lit * back[1] / back_all : 0.0f),
			(double)(back_all > 0.0f ? refresh->reflected * lit * back[2] / back_all : 0.0f), (double)(back_all > 0.0f ? back[0] / back_all : 0.0f),
			(double)(back_all > 0.0f ? back[1] / back_all : 0.0f), (double)(back_all > 0.0f ? back[2] / back_all : 0.0f), (double)refresh->reflected,
			(double)lit);
	}
	if (all > 1e-4f && SDL_max(seen[0], SDL_max(seen[1], seen[2])) < REFRESH_BURIED_SEEN * all)
	{
		int own = buried_in(refresh, origin);

		if (own >= 0)
		{
			float again[3];
			float again_back[3];
			int ray = 0;
			float again_all = point_light(refresh, origin, normal, own, NULL, &ray, again, again_back);

			SDL_Log("    next to nothing: it is buried in %s; without that one's solid triangles the light is %.2f %.2f %.2f", refresh->objects[own].name,
				(double)(again_all > 0.0f ? again[0] / again_all : 1.0f), (double)(again_all > 0.0f ? again[1] / again_all : 1.0f),
				(double)(again_all > 0.0f ? again[2] / again_all : 1.0f));
		}
		else
		{
			SDL_Log("    next to nothing, and buried in no one thing");
		}
	}
	for (int told = 0; told < 4; told++)
	{
		int most = -1;

		for (int i = 0; i < refresh->object_count; i++)
		{
			if (stopped[i] > 0 && (most < 0 || stopped[i] > stopped[most]))
			{
				most = i;
			}
		}
		if (most < 0)
		{
			break;
		}
		SDL_Log("    %d of them stopped by %s (at x %.1f z %.1f, %d of its triangles solid, %d kinds of leaves; %d solid materials' pictures read, "
			"%d not, the read ones' %d triangles of the mean colour %.2f %.2f %.2f)", stopped[most],
			refresh->objects[most].name, (double)refresh->objects[most].place[0], (double)refresh->objects[most].place[2],
			(int)refresh->objects[most].solid_triangles, refresh->objects[most].veil_count, refresh->objects[most].face_count,
			refresh->objects[most].unread_faces, (int)refresh->objects[most].face_triangles, (double)refresh->objects[most].mean_colour[0],
			(double)refresh->objects[most].mean_colour[1], (double)refresh->objects[most].mean_colour[2]);
		stopped[most] = 0;
	}
}

void sky_occlusion_refresh_probe(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects, const render_settings_t *settings,
	vec3_t point, float axis_x, float axis_z)
{
	struct sky_occlusion_refresh *probe = SDL_calloc(1, sizeof(*probe));
	float extent = (float)terrain->size * terrain->cell_size_meters;
	float cell = terrain->cell_size_meters;
	float ground_texel;
	float highest = -1e30f;
	int texel_x;
	int texel_z;
	int *stopped;
	vec3_t ground;
	vec3_t normal;
	vec3_t risen;
	vec3_t risen_normal;
	const vec3_t up = vec3_make(0.0f, 1.0f, 0.0f);

	if (probe == NULL || !occlusion->ready || occlusion->ground_cpu == NULL || occlusion->map_size != terrain->size || occlusion->ground_size < 1)
	{
		SDL_free(probe);
		SDL_Log("Sky occlusion's probe: no sky occlusion worked out");
		return;
	}
	probe->terrain = terrain;
	probe->direction_count = sky_occlusion_make_directions(probe->directions, settings->sky_occlusion_directions,
		settings->sky_occlusion_lowest_degrees);
	probe->ray_meters = SDL_clamp(settings->sky_occlusion_refresh_meters, 1.0f, 200.0f);
	probe->leaf_light = SDL_clamp(settings->sky_occlusion_leaf_light, 0.0f, 1.0f);
	probe->reflected = SDL_clamp(settings->sky_occlusion_reflected, 0.0f, 1.0f);
	probe->colour = SDL_clamp(settings->sky_occlusion_colour, 0.0f, 1.0f);
	probe->map_size = occlusion->map_size;
	probe->cell_size = cell;
	probe->ground_size = occlusion->ground_size;
	probe->layer_size = occlusion->layer_size;
	for (int32_t y = 0; y < terrain->size; y++)
	{
		for (int32_t x = 0; x < terrain->size; x++)
		{
			highest = SDL_max(highest, terrain_height_meters_clamped(terrain, x, y));
		}
	}
	probe->highest = highest;
	probe->middle_x = point.x;
	probe->middle_z = point.z;
	if (!gather_objects(probe, objects, SDL_max(settings->sky_occlusion_least_height, 0.0f), point.x - probe->ray_meters, point.z - probe->ray_meters,
		point.x + probe->ray_meters, point.z + probe->ray_meters))
	{
		free_work(probe);
		SDL_free(probe);
		return;
	}
	stopped = SDL_calloc((size_t)SDL_max(probe->object_count, 1), sizeof(int));
	if (stopped == NULL)
	{
		free_work(probe);
		SDL_free(probe);
		return;
	}
	// The ground's texel the point is in, as ground_row has it
	ground_texel = extent / (float)occlusion->ground_size;
	texel_x = SDL_clamp((int)SDL_floorf(point.x / ground_texel), 0, occlusion->ground_size - 1);
	texel_z = SDL_clamp((int)SDL_floorf(point.z / ground_texel), 0, occlusion->ground_size - 1);
	ground.x = (((float)texel_x + 0.5f) * (float)occlusion->map_size / (float)occlusion->ground_size - 0.5f) * cell;
	ground.z = (((float)texel_z + 0.5f) * (float)occlusion->map_size / (float)occlusion->ground_size - 0.5f) * cell;
	ground.y = terrain_sample_height_meters(terrain, ground.x, ground.z);
	normal = vec3_normalize(vec3_make(
		terrain_sample_height_meters(terrain, ground.x - cell, ground.z) - terrain_sample_height_meters(terrain, ground.x + cell, ground.z), 2.0f * cell,
		terrain_sample_height_meters(terrain, ground.x, ground.z - cell) - terrain_sample_height_meters(terrain, ground.x, ground.z + cell)));
	SDL_Log("Sky occlusion's probe at x %.2f y %.2f z %.2f: %d objects within %.0f m; the ground's texel %d %d (its middle x %.2f z %.2f, the "
		"ground %.2f) holds %.2f now", (double)point.x, (double)point.y, (double)point.z, probe->object_count, (double)probe->ray_meters, texel_x,
		texel_z, (double)ground.x, (double)ground.z, (double)ground.y,
		(double)occlusion->ground_cpu[(size_t)texel_z * (size_t)occlusion->ground_size + (size_t)texel_x] / 255.0);
	// What the ground's texture holds round the object now (hundredths: 100
	// all the sky), a texel a number, the object's own place in brackets:
	// what its foot is lit from, 1.5 m out from its faces (object.frag)
	{
		int axis_texel_x = SDL_clamp((int)SDL_floorf(axis_x / ground_texel), 0, occlusion->ground_size - 1);
		int axis_texel_z = SDL_clamp((int)SDL_floorf(axis_z / ground_texel), 0, occlusion->ground_size - 1);

		SDL_Log("  the ground's texels round the object (at x %.2f z %.2f; %.2f m a texel; x grows to the right, z down), by the strength %.2f:",
			(double)axis_x, (double)axis_z, (double)ground_texel, (double)settings->sky_occlusion_intensity);
		for (int row = -6; row <= 6; row++)
		{
			char line[160];
			size_t length = 0;

			for (int column = -6; column <= 6; column++)
			{
				int x = SDL_clamp(axis_texel_x + column, 0, occlusion->ground_size - 1);
				int z = SDL_clamp(axis_texel_z + row, 0, occlusion->ground_size - 1);
				int value = (int)occlusion->ground_cpu[(size_t)z * (size_t)occlusion->ground_size + (size_t)x] * 100 / 255;

				length += (size_t)SDL_snprintf(line + length, sizeof(line) - length, row == 0 && column == 0 ? "[%3d]" : " %3d ", value);
			}
			SDL_Log("    %s", line);
		}
	}
	// What a ray straight up from the texel's ground goes through (inside a
	// solid thing: an odd number of its solid triangles)
	for (int i = 0; i < probe->object_count; i++)
	{
		const refresh_object_t *object = &probe->objects[i];
		vec3_t from_place = vec3_make(ground.x - object->place[0], ground.y - object->place[1], ground.z - object->place[2]);
		float nearest = -1.0f;
		int crossings = mesh_bvh_ray_crossings(&object->bvh, object->positions, object->indices,
			vec3_scale(turn_back(object->rotation, from_place), object->inverse_scale),
			vec3_scale(turn_back(object->rotation, up), object->inverse_scale), 2.0f * object->radius, object->solid_triangles, &nearest, NULL);

		if (crossings > 0)
		{
			SDL_Log("  straight up from the texel's ground: %d solid triangles of %s, the first %.2f m up (%s)", crossings, object->name,
				(double)nearest, crossings % 2 == 1 ? "odd: inside it" : "even: under it, or it is not closed");
		}
	}
	risen = ground;
	risen_normal = normal;
	if (rise_out(probe, &risen, &risen_normal))
	{
		SDL_Log("  the texel's point is taken up %.2f m, out of what it is in", (double)(risen.y - ground.y));
	}
	probe_point(probe, "the ground's texel", vec3_add(risen, vec3_scale(risen_normal, REFRESH_LIFT_METERS)), risen_normal, stopped);
	probe_point(probe, "the point looked at, facing up", point, up, stopped);
	// The layers' texels a thing there is lit from (the four round the
	// point, the two lowest layers), each as layer_row has it
	{
		float layer_texel = extent / (float)occlusion->layer_size;
		int first_x = (int)SDL_floorf(point.x / layer_texel - 0.5f);
		int first_z = (int)SDL_floorf(point.z / layer_texel - 0.5f);

		for (int corner = 0; corner < 8; corner++)
		{
			int layer = corner / 4;
			float x = ((float)SDL_clamp(first_x + corner % 2, 0, occlusion->layer_size - 1) + 0.5f) * layer_texel;
			float z = ((float)SDL_clamp(first_z + corner / 2 % 2, 0, occlusion->layer_size - 1) + 0.5f) * layer_texel;
			float floor_height = terrain_height_meters_clamped(terrain, SDL_clamp((int32_t)SDL_floorf(x / cell + 0.5f), 0, terrain->size - 1),
				SDL_clamp((int32_t)SDL_floorf(z / cell + 0.5f), 0, terrain->size - 1));
			vec3_t origin = vec3_make(x, floor_height + sky_occlusion_layer_heights[layer], z);
			vec3_t surface = up;
			char what[96];

			for (int i = 0; i < probe->object_count; i++)
			{
				const refresh_object_t *object = &probe->objects[i];
				vec3_t from_place = vec3_make(origin.x - object->place[0], origin.y - object->place[1], origin.z - object->place[2]);
				float nearest = -1.0f;
				int crossings = mesh_bvh_ray_crossings(&object->bvh, object->positions, object->indices,
					vec3_scale(turn_back(object->rotation, from_place), object->inverse_scale),
					vec3_scale(turn_back(object->rotation, up), object->inverse_scale), 2.0f * object->radius, object->solid_triangles, &nearest, NULL);

				if (crossings > 0)
				{
					SDL_Log("  straight up from the layer's point at x %.2f z %.2f, %.0f m up: %d solid triangles of %s, the first %.2f m up (%s)",
						(double)x, (double)z, (double)sky_occlusion_layer_heights[layer], crossings, object->name, (double)nearest,
						crossings % 2 == 1 ? "odd: inside it" : "even: under it, or it is not closed");
				}
			}
			if (rise_out(probe, &origin, &surface))
			{
				SDL_Log("  that layer's point is taken up to y %.2f", (double)origin.y);
				origin.y += REFRESH_LIFT_METERS;
			}
			SDL_snprintf(what, sizeof(what), "the layer %.0f m up, its texel %.1f m from the point", (double)sky_occlusion_layer_heights[layer],
				(double)SDL_sqrtf((x - point.x) * (x - point.x) + (z - point.z) * (z - point.z)));
			probe_point(probe, what, origin, up, stopped);
		}
	}
	SDL_free(stopped);
	free_work(probe);
	SDL_free(probe);
}

bool sky_occlusion_refresh_busy(const sky_occlusion_t *occlusion)
{
	return occlusion->refresh != NULL && occlusion->refresh->thread != NULL;
}

// A part's working out started: on the CPU (height_texture NULL) or the
// rays on the GPU (the terrain's heights' texture; points_a_frame, 0: as
// many as usual; compare: and then on the CPU too, the two told apart).
// quiet: nothing in the log (one of the whole map's squares)
static bool start_part(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects, const render_settings_t *settings,
	float x, float z, float half_side_meters, SDL_GPUTexture *height_texture, int points_a_frame, bool compare, bool quiet)
{
	struct sky_occlusion_refresh *refresh = occlusion->refresh;
	float extent = (float)terrain->size * terrain->cell_size_meters;
	float ground_texel;
	float layer_texel;
	float margin;
	float half = SDL_clamp(half_side_meters, 1.0f, REFRESH_LARGEST_HALF_SIDE_METERS);
	int per_cell;
	int block;

	if (!occlusion->ready || occlusion->working || occlusion->cpu_pending || occlusion->texture == NULL || occlusion->ground_cpu == NULL
		|| occlusion->map_size != terrain->size || occlusion->ground_size < 4 || occlusion->ground_size % 4 != 0 || occlusion->layer_size <= 0
		|| sky_occlusion_refresh_busy(occlusion))
	{
		return false;
	}
	per_cell = occlusion->ground_size / occlusion->map_size;
	if (per_cell < 1 || per_cell * occlusion->map_size != occlusion->ground_size || 4 % per_cell != 0)
	{
		return false;
	}
	if (refresh == NULL)
	{
		refresh = SDL_calloc(1, sizeof(*refresh));
		if (refresh == NULL)
		{
			return false;
		}
		occlusion->refresh = refresh;
	}
	free_work(refresh);
	SDL_SetAtomicInt(&refresh->cancel, 0);
	SDL_SetAtomicInt(&refresh->asked, 0);
	refresh->on_gpu = height_texture != NULL;
	refresh->height_texture = height_texture;
	refresh->points_a_frame = SDL_clamp(points_a_frame > 0 ? points_a_frame : REFRESH_GPU_POINTS_A_FRAME, REFRESH_GPU_LEAST_POINTS,
		REFRESH_GPU_MOST_POINTS);
	refresh->compare = compare;
	refresh->quiet = quiet;
	refresh->ask_started = false;
	refresh->ask_failed = false;
	refresh->gpu_failed = false;
	refresh->scene_up = false;
	refresh->gpu_points = 0;
	// (the land's highest point: kept from a square of the whole map to the next)
	refresh->highest_known = refresh->highest_known && refresh->whole_count > 0 && refresh->terrain == terrain;
	if (refresh->on_gpu)
	{
		if (refresh->answered == NULL)
		{
			refresh->answered = SDL_CreateSemaphore(0);
			if (refresh->answered == NULL)
			{
				return false;
			}
		}
		// (an answer the thread given up before it did not wait for)
		while (SDL_TryWaitSemaphore(refresh->answered))
		{
		}
	}
	refresh->terrain = terrain;
	refresh->direction_count = sky_occlusion_make_directions(refresh->directions, settings->sky_occlusion_directions,
		settings->sky_occlusion_lowest_degrees);
	refresh->ray_meters = SDL_clamp(settings->sky_occlusion_refresh_meters, 1.0f, 200.0f);
	refresh->leaf_light = SDL_clamp(settings->sky_occlusion_leaf_light, 0.0f, 1.0f);
	refresh->reflected = SDL_clamp(settings->sky_occlusion_reflected, 0.0f, 1.0f);
	refresh->colour = SDL_clamp(settings->sky_occlusion_colour, 0.0f, 1.0f);
	refresh->thread_count = SDL_clamp(SDL_GetNumLogicalCPUCores() / 2, 1, 8);
	refresh->map_size = occlusion->map_size;
	refresh->cell_size = terrain->cell_size_meters;
	refresh->ground_size = occlusion->ground_size;
	refresh->layer_size = occlusion->layer_size;
	refresh->cells_cpu = occlusion->cells_cpu;
	refresh->middle_x = x;
	refresh->middle_z = z;
	// The ground's texels: whole blocks of four (the texture's, and whole
	// cells)
	block = 4;
	ground_texel = extent / (float)occlusion->ground_size;
	refresh->ground_x = SDL_clamp((int)SDL_floorf((x - half) / ground_texel) / block * block, 0, occlusion->ground_size - block);
	refresh->ground_y = SDL_clamp((int)SDL_floorf((z - half) / ground_texel) / block * block, 0, occlusion->ground_size - block);
	refresh->ground_width = SDL_clamp(((int)SDL_ceilf((x + half) / ground_texel) + block - 1) / block * block, refresh->ground_x + block,
		occlusion->ground_size) - refresh->ground_x;
	refresh->ground_height = SDL_clamp(((int)SDL_ceilf((z + half) / ground_texel) + block - 1) / block * block, refresh->ground_y + block,
		occlusion->ground_size) - refresh->ground_y;
	// The layers' texels over the same ground
	layer_texel = extent / (float)occlusion->layer_size;
	refresh->layer_x = SDL_clamp((int)SDL_floorf((float)refresh->ground_x * ground_texel / layer_texel), 0, occlusion->layer_size - 1);
	refresh->layer_y = SDL_clamp((int)SDL_floorf((float)refresh->ground_y * ground_texel / layer_texel), 0, occlusion->layer_size - 1);
	refresh->layer_width = SDL_clamp((int)SDL_ceilf((float)(refresh->ground_x + refresh->ground_width) * ground_texel / layer_texel),
		refresh->layer_x + 1, occlusion->layer_size) - refresh->layer_x;
	refresh->layer_height = SDL_clamp((int)SDL_ceilf((float)(refresh->ground_y + refresh->ground_height) * ground_texel / layer_texel),
		refresh->layer_y + 1, occlusion->layer_size) - refresh->layer_y;
	refresh->ground = SDL_malloc((size_t)refresh->ground_width * (size_t)refresh->ground_height);
	refresh->ground_tint = SDL_malloc((size_t)refresh->ground_width * (size_t)refresh->ground_height * 3);
	// (without it: nothing known to be risen)
	refresh->ground_risen = SDL_calloc((size_t)refresh->ground_width * (size_t)refresh->ground_height, 1);
	refresh->layers = SDL_malloc((size_t)refresh->layer_width * (size_t)refresh->layer_height * 4);
	// (the objects as far out as a ray from the part's edge reaches)
	margin = refresh->ray_meters + layer_texel;
	if (refresh->ground == NULL || refresh->ground_tint == NULL || refresh->layers == NULL
		|| !gather_objects(refresh, objects, SDL_max(settings->sky_occlusion_least_height, 0.0f),
			(float)refresh->layer_x * layer_texel - margin, (float)refresh->layer_y * layer_texel - margin,
			(float)(refresh->layer_x + refresh->layer_width) * layer_texel + margin,
			(float)(refresh->layer_y + refresh->layer_height) * layer_texel + margin))
	{
		free_work(refresh);
		return false;
	}
	SDL_SetAtomicInt(&refresh->state, REFRESH_WORKING);
	refresh->thread = SDL_CreateThread(refresh_thread, "sky occlusion refresh", refresh);
	if (refresh->thread == NULL)
	{
		SDL_SetAtomicInt(&refresh->state, REFRESH_IDLE);
		free_work(refresh);
		return false;
	}
	if (!quiet)
	{
		SDL_Log("Sky occlusion: working out %.0f x %.0f m round x %.0f z %.0f again (%d x %d texels of the ground, %d x %d of the layers, "
			"%d objects, %d directions, rays of %.0f m, %d threads%s)", (double)((float)refresh->ground_width * ground_texel),
			(double)((float)refresh->ground_height * ground_texel), (double)x, (double)z, refresh->ground_width, refresh->ground_height,
			refresh->layer_width, refresh->layer_height, refresh->object_count, refresh->direction_count, (double)refresh->ray_meters,
			refresh->thread_count, refresh->on_gpu ? "; the rays on the GPU" : "");
	}
	return true;
}

bool sky_occlusion_refresh_start(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects,
	const render_settings_t *settings, float x, float z, float half_side_meters)
{
	if (occlusion->refresh != NULL)
	{
		occlusion->refresh->whole_count = 0;
	}
	return start_part(occlusion, terrain, objects, settings, x, z, half_side_meters, NULL, 0, false, false);
}

bool sky_occlusion_refresh_start_gpu(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects,
	const render_settings_t *settings, SDL_GPUTexture *height_texture, float x, float z, float half_side_meters, int points_a_frame, bool compare)
{
	if (height_texture == NULL)
	{
		return false;
	}
	if (occlusion->refresh != NULL)
	{
		occlusion->refresh->whole_count = 0;
	}
	return start_part(occlusion, terrain, objects, settings, x, z, half_side_meters, height_texture, points_a_frame, compare, false);
}

// The whole map's next square started; the end told if there is none left
// (or one cannot be started)
static void whole_go_on(sky_occlusion_t *occlusion)
{
	struct sky_occlusion_refresh *refresh = occlusion->refresh;
	float side = 2.0f * REFRESH_LARGEST_HALF_SIDE_METERS;
	double seconds = (double)(SDL_GetPerformanceCounter() - refresh->whole_start) / (double)SDL_GetPerformanceFrequency();

	if (refresh->whole_next < refresh->whole_count)
	{
		int square = refresh->whole_next++;

		if (square > 0 && square % REFRESH_WHOLE_TOLD_EVERY == 0)
		{
			SDL_Log("Sky occlusion: the whole map by rays on the GPU: %d of %d squares in %.0f s (%.1f million points), about %.0f s to go",
				square, refresh->whole_count, seconds, refresh->whole_points / 1e6,
				seconds * (double)(refresh->whole_count - square) / (double)square);
		}
		if (start_part(occlusion, refresh->terrain, refresh->whole_objects, refresh->whole_settings,
			((float)(square % refresh->whole_side) + 0.5f) * side, ((float)(square / refresh->whole_side) + 0.5f) * side,
			REFRESH_LARGEST_HALF_SIDE_METERS, refresh->height_texture, refresh->points_a_frame, false, true))
		{
			return;
		}
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky occlusion: the whole map by rays: square %d of %d could not be started; given up there", square + 1,
			refresh->whole_count);
	}
	else
	{
		SDL_Log("Sky occlusion: the whole map worked out by rays on the GPU: %d squares of %.0f m in %.0f s, %.1f million points; "
			"save the map to keep it", refresh->whole_count, (double)side, seconds, refresh->whole_points / 1e6);
	}
	refresh->whole_count = 0;
}

bool sky_occlusion_refresh_whole(sky_occlusion_t *occlusion, const terrain_t *terrain, const objects_t *objects,
	const render_settings_t *settings, SDL_GPUTexture *height_texture, int points_a_frame)
{
	struct sky_occlusion_refresh *refresh;
	float side = 2.0f * REFRESH_LARGEST_HALF_SIDE_METERS;
	float extent = (float)terrain->size * terrain->cell_size_meters;

	if (height_texture == NULL || sky_occlusion_refresh_busy(occlusion))
	{
		return false;
	}
	// The first square, by which the rest is known to be able to start
	if (!start_part(occlusion, terrain, objects, settings, 0.5f * side, 0.5f * side, REFRESH_LARGEST_HALF_SIDE_METERS, height_texture, points_a_frame,
		false, true))
	{
		return false;
	}
	refresh = occlusion->refresh;
	refresh->whole_objects = objects;
	refresh->whole_settings = settings;
	refresh->whole_side = SDL_max((int)SDL_ceilf(extent / side), 1);
	refresh->whole_count = refresh->whole_side * refresh->whole_side;
	refresh->whole_next = 1;
	refresh->whole_points = 0.0;
	refresh->whole_start = SDL_GetPerformanceCounter();
	SDL_Log("Sky occlusion: the whole map by rays on the GPU: %d squares of %.0f m, %d points a frame (%d rays each, of %.0f m through the "
		"objects); sky_refresh_stop gives it up", refresh->whole_count, (double)side, refresh->points_a_frame, refresh->direction_count,
		(double)refresh->ray_meters);
	return true;
}

// Between frames, while the thread waits for a list of points: some more of
// them worked out on the GPU, and the thread let go on once all are back
static void answer_gpu(struct sky_occlusion_refresh *refresh)
{
	sky_rays_gpu_state_t state;

	if (!refresh->on_gpu || SDL_GetAtomicInt(&refresh->asked) == 0)
	{
		return;
	}
	if (!refresh->ask_started)
	{
		bool ok = true;

		if (!refresh->scene_up)
		{
			int cells = refresh->grid_columns * refresh->grid_rows;
			sky_rays_scene_t scene;

			SDL_zero(scene);
			scene.geometry = &refresh->geometry;
			scene.model_words = refresh->model_words;
			scene.model_word_count = refresh->model_word_count;
			scene.object_words = refresh->object_words;
			scene.object_count = (size_t)refresh->object_count;
			scene.grid_words = refresh->grid_words;
			scene.grid_word_count = refresh->grid_word_count;
			scene.directions = &refresh->directions[0][0];
			scene.height_texture = refresh->height_texture;
			scene.uniforms.direction_count = refresh->direction_count;
			scene.uniforms.grid_columns = refresh->grid_columns;
			scene.uniforms.grid_rows = refresh->grid_rows;
			scene.uniforms.grid_items = cells + 1;
			scene.uniforms.map_size = refresh->map_size;
			scene.uniforms.grid_x = refresh->grid_x;
			scene.uniforms.grid_z = refresh->grid_z;
			scene.uniforms.grid_cell = REFRESH_GRID_CELL_METERS;
			scene.uniforms.ray_meters = refresh->ray_meters;
			scene.uniforms.cell_size = refresh->cell_size;
			scene.uniforms.highest = refresh->highest;
			scene.uniforms.terrain_step_cells = REFRESH_TERRAIN_STEP_CELLS;
			scene.uniforms.terrain_step_growth = REFRESH_TERRAIN_STEP_GROWTH;
			SDL_memcpy(scene.uniforms.plain_colour, REFRESH_PLAIN_COLOUR, sizeof(REFRESH_PLAIN_COLOUR));
			ok = sky_rays_gpu_scene(&refresh->rays, &scene);
			refresh->scene_up = ok;
		}
		ok = ok && sky_rays_gpu_ask(&refresh->rays, refresh->ask_queries, refresh->ask_count);
		if (!ok)
		{
			refresh->ask_failed = true;
			SDL_SetAtomicInt(&refresh->asked, 0);
			SDL_SignalSemaphore(refresh->answered);
			return;
		}
		refresh->ask_started = true;
	}
	state = sky_rays_gpu_step(&refresh->rays, refresh->points_a_frame, refresh->ask_results);
	if (state == SKY_RAYS_GPU_WORKING)
	{
		return;
	}
	refresh->ask_failed = state == SKY_RAYS_GPU_FAILED;
	refresh->ask_started = false;
	SDL_SetAtomicInt(&refresh->asked, 0);
	SDL_SignalSemaphore(refresh->answered);
}

void sky_occlusion_refresh_stop(sky_occlusion_t *occlusion)
{
	struct sky_occlusion_refresh *refresh = occlusion->refresh;

	if (refresh == NULL || refresh->thread == NULL)
	{
		return;
	}
	SDL_SetAtomicInt(&refresh->cancel, 1);
	SDL_WaitThread(refresh->thread, NULL);
	refresh->thread = NULL;
	SDL_SetAtomicInt(&refresh->state, REFRESH_IDLE);
	SDL_SetAtomicInt(&refresh->asked, 0);
	if (refresh->whole_count > 0)
	{
		SDL_Log("Sky occlusion: the whole map by rays given up at square %d of %d (those done stay)", refresh->whole_next, refresh->whole_count);
	}
	refresh->whole_count = 0;
	refresh->ask_started = false;
	sky_rays_gpu_forget(&refresh->rays);
	free_work(refresh);
}

void sky_occlusion_refresh_take(sky_occlusion_t *occlusion)
{
	struct sky_occlusion_refresh *refresh = occlusion->refresh;
	uint32_t *cell_sums;
	double before = 0.0;
	double now = 0.0;
	double tint[3] = { 0.0, 0.0, 0.0 };

	if (refresh == NULL || refresh->thread == NULL)
	{
		return;
	}
	answer_gpu(refresh);
	if (SDL_GetAtomicInt(&refresh->state) != REFRESH_DONE)
	{
		return;
	}
	if (refresh->gpu_failed)
	{
		SDL_WaitThread(refresh->thread, NULL);
		refresh->thread = NULL;
		SDL_SetAtomicInt(&refresh->state, REFRESH_IDLE);
		SDL_LogError(SDL_LOG_CATEGORY_RENDER, "Sky occlusion: the rays could not be worked out on the GPU (no shader, no memory, or no frame "
			"to do it between): round x %.0f z %.0f nothing changed%s", (double)refresh->middle_x, (double)refresh->middle_z,
			refresh->whole_count > 0 ? "; the whole map given up" : "");
		refresh->whole_count = 0;
		sky_rays_gpu_forget(&refresh->rays);
		free_work(refresh);
		return;
	}
	// (how much of the sky the part's ground saw as it was and sees now, on
	// average: where nothing changed the two should be the same, and the
	// leaves' chance is what to set until they are)
	for (int row = 0; occlusion->ground_cpu != NULL && row < refresh->ground_height; row++)
	{
		for (int column = 0; column < refresh->ground_width; column++)
		{
			before += occlusion->ground_cpu[(size_t)(refresh->ground_y + row) * (size_t)occlusion->ground_size + (size_t)(refresh->ground_x + column)];
			now += refresh->ground[(size_t)row * (size_t)refresh->ground_width + (size_t)column];
			for (int k = 0; k < 3; k++)
			{
				tint[k] += refresh->ground_tint[((size_t)row * (size_t)refresh->ground_width + (size_t)column) * 3 + (size_t)k];
			}
		}
	}
	before /= 2.55 * (double)refresh->ground_width * (double)refresh->ground_height;
	now /= 2.55 * (double)refresh->ground_width * (double)refresh->ground_height;
	for (int k = 0; k < 3; k++)
	{
		tint[k] /= 255.0 * (double)refresh->ground_width * (double)refresh->ground_height;
	}
	SDL_WaitThread(refresh->thread, NULL);
	refresh->thread = NULL;
	SDL_SetAtomicInt(&refresh->state, REFRESH_IDLE);
	// (the sums are the occlusion's own from here)
	cell_sums = refresh->cell_sums;
	refresh->cell_sums = NULL;
	sky_occlusion_patch(occlusion, refresh->ground_x, refresh->ground_y, refresh->ground_width, refresh->ground_height, refresh->ground,
		refresh->ground_tint, refresh->layer_x, refresh->layer_y, refresh->layer_width, refresh->layer_height, refresh->layers, cell_sums);
	if (!refresh->quiet)
	{
		SDL_Log("Sky occlusion: round x %.0f z %.0f worked out again in %.2f s%s; its ground saw %.1f%% of the sky, %.1f%% now, of the colour "
			"%.2f %.2f %.2f on average; a leaf lets %.0f%% of its light through, what stops a ray sends %.0f%% of the sky's back",
			(double)refresh->middle_x, (double)refresh->middle_z, refresh->seconds, refresh->on_gpu ? " (the rays on the GPU)" : "", before, now,
			tint[0], tint[1], tint[2], (double)(refresh->leaf_light * 100.0f), (double)(refresh->reflected * 100.0f));
	}
	refresh->whole_points += (double)refresh->gpu_points;
	if (refresh->on_gpu)
	{
		sky_rays_gpu_forget(&refresh->rays);
	}
	free_work(refresh);
	if (refresh->whole_count > 0)
	{
		whole_go_on(occlusion);
	}
}

void sky_occlusion_refresh_destroy(sky_occlusion_t *occlusion)
{
	sky_occlusion_refresh_stop(occlusion);
	if (occlusion->refresh != NULL)
	{
		free_work(occlusion->refresh);
		sky_rays_gpu_destroy(&occlusion->refresh->rays);
		if (occlusion->refresh->answered != NULL)
		{
			SDL_DestroySemaphore(occlusion->refresh->answered);
		}
		SDL_free(occlusion->refresh);
		occlusion->refresh = NULL;
	}
}
