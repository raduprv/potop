#include "mesh_bvh.h"

#include <SDL3/SDL.h>

// How many slices the triangles' middles are sorted into along an axis to
// find where to cut
#define SPLIT_BINS 8
// Past this depth the cut is the middle one (half the triangles each
// side), whatever it costs: the tree cannot go deeper than the limit then
#define BALANCED_FROM_DEPTH 40

typedef struct
{
	uint32_t node;
	int first;
	int count;
	int depth;
} build_task_t;

typedef struct
{
	const float *middles;
	int axis;
} sort_context_t;

typedef struct
{
	float minimum[3];
	float maximum[3];
	int count;
} split_bin_t;

static void box_empty(float minimum[3], float maximum[3])
{
	for (int k = 0; k < 3; k++)
	{
		minimum[k] = 1e30f;
		maximum[k] = -1e30f;
	}
}

static void box_grow(float minimum[3], float maximum[3], const float *other_minimum, const float *other_maximum)
{
	for (int k = 0; k < 3; k++)
	{
		minimum[k] = SDL_min(minimum[k], other_minimum[k]);
		maximum[k] = SDL_max(maximum[k], other_maximum[k]);
	}
}

// Half a box's surface (what the chance of a ray going through it goes by)
static float box_half_area(const float minimum[3], const float maximum[3])
{
	float x = maximum[0] - minimum[0];
	float y = maximum[1] - minimum[1];
	float z = maximum[2] - minimum[2];

	return x < 0.0f ? 0.0f : x * y + y * z + z * x;
}

static int SDLCALL compare_middles(void *userdata, const void *a, const void *b)
{
	const sort_context_t *context = userdata;
	float middle_a = context->middles[(size_t)(*(const uint32_t *)a) * 3 + context->axis];
	float middle_b = context->middles[(size_t)(*(const uint32_t *)b) * 3 + context->axis];

	return middle_a < middle_b ? -1 : (middle_a > middle_b ? 1 : 0);
}

// Where to cut the triangles order[first .. first + count) in two: sorts
// them so that the first part's come first, and returns how many those
// are (never 0, never all)
static int split_triangles(uint32_t *order, int first, int count, int depth, const float *boxes, const float *middles)
{
	float middle_minimum[3];
	float middle_maximum[3];
	float best_cost = 1e30f;
	int best_axis = -1;
	int best_bin = 0;
	int left;

	box_empty(middle_minimum, middle_maximum);
	for (int i = first; i < first + count; i++)
	{
		const float *middle = &middles[(size_t)order[i] * 3];

		box_grow(middle_minimum, middle_maximum, middle, middle);
	}
	if (depth >= BALANCED_FROM_DEPTH)
	{
		sort_context_t context = { middles, 0 };

		for (int k = 1; k < 3; k++)
		{
			if (middle_maximum[k] - middle_minimum[k] > middle_maximum[context.axis] - middle_minimum[context.axis])
			{
				context.axis = k;
			}
		}
		SDL_qsort_r(&order[first], (size_t)count, sizeof(uint32_t), compare_middles, &context);
		return count / 2;
	}
	for (int axis = 0; axis < 3; axis++)
	{
		split_bin_t bins[SPLIT_BINS];
		float right_areas[SPLIT_BINS];
		float extent = middle_maximum[axis] - middle_minimum[axis];
		float scale;
		float minimum[3];
		float maximum[3];
		int counted = 0;

		if (extent <= 1e-12f)
		{
			continue;
		}
		scale = (float)SPLIT_BINS / extent;
		for (int b = 0; b < SPLIT_BINS; b++)
		{
			box_empty(bins[b].minimum, bins[b].maximum);
			bins[b].count = 0;
		}
		for (int i = first; i < first + count; i++)
		{
			uint32_t triangle = order[i];
			int bin = SDL_clamp((int)((middles[(size_t)triangle * 3 + axis] - middle_minimum[axis]) * scale), 0, SPLIT_BINS - 1);

			box_grow(bins[bin].minimum, bins[bin].maximum, &boxes[(size_t)triangle * 6], &boxes[(size_t)triangle * 6 + 3]);
			bins[bin].count++;
		}
		// What lies right of each cut, from the far end back
		box_empty(minimum, maximum);
		for (int b = SPLIT_BINS - 1; b > 0; b--)
		{
			if (bins[b].count > 0)
			{
				box_grow(minimum, maximum, bins[b].minimum, bins[b].maximum);
			}
			right_areas[b] = box_half_area(minimum, maximum);
		}
		// Then each cut (before bin b): each side's box by how many it holds
		box_empty(minimum, maximum);
		for (int b = 1; b < SPLIT_BINS; b++)
		{
			float cost;

			if (bins[b - 1].count > 0)
			{
				box_grow(minimum, maximum, bins[b - 1].minimum, bins[b - 1].maximum);
			}
			counted += bins[b - 1].count;
			if (counted == 0 || counted == count)
			{
				continue;
			}
			cost = box_half_area(minimum, maximum) * (float)counted + right_areas[b] * (float)(count - counted);
			if (cost < best_cost)
			{
				best_cost = cost;
				best_axis = axis;
				best_bin = b;
			}
		}
	}
	if (best_axis < 0)
	{
		// Their middles are all in one place: any half will do
		return count / 2;
	}
	{
		float scale = (float)SPLIT_BINS / (middle_maximum[best_axis] - middle_minimum[best_axis]);
		int last = first + count - 1;

		left = first;
		while (left <= last)
		{
			uint32_t triangle = order[left];
			int bin = SDL_clamp((int)((middles[(size_t)triangle * 3 + best_axis] - middle_minimum[best_axis]) * scale), 0, SPLIT_BINS - 1);

			if (bin < best_bin)
			{
				left++;
			}
			else
			{
				order[left] = order[last];
				order[last] = triangle;
				last--;
			}
		}
	}
	left -= first;
	return left <= 0 || left >= count ? count / 2 : left;
}

void mesh_bvh_destroy(mesh_bvh_t *bvh)
{
	SDL_free(bvh->nodes);
	SDL_free(bvh->triangle_order);
	SDL_zerop(bvh);
}

size_t mesh_bvh_bytes(const mesh_bvh_t *bvh)
{
	return bvh->nodes == NULL ? 0 : sizeof(mesh_bvh_node_t) * (size_t)bvh->node_count + sizeof(uint32_t) * (size_t)bvh->triangle_count;
}

// The nodes as built (a node's two children one after the other, anywhere)
// put into the list a ray goes along: each node followed by all that is
// under it, its first child first. A node with children then keeps, in
// first_index, the node after all that is under it: where a ray that
// misses its box goes on. False if out of memory
static bool nodes_into_list(mesh_bvh_t *bvh)
{
	mesh_bvh_node_t *list = SDL_malloc(sizeof(mesh_bvh_node_t) * (size_t)bvh->node_count);
	uint32_t *sizes = SDL_malloc(sizeof(uint32_t) * (size_t)bvh->node_count);
	uint32_t waiting[MESH_BVH_DEPTH_LIMIT + 1];
	int waiting_count = 0;
	int listed = 0;

	if (list == NULL || sizes == NULL)
	{
		SDL_free(list);
		SDL_free(sizes);
		return false;
	}
	waiting[waiting_count++] = 0;
	while (waiting_count > 0)
	{
		const mesh_bvh_node_t *node = &bvh->nodes[waiting[--waiting_count]];

		list[listed++] = *node;
		if (node->triangle_count == 0)
		{
			// (the second waits while the first and all under it are listed)
			waiting[waiting_count++] = node->first_index + 1;
			waiting[waiting_count++] = node->first_index;
		}
	}
	// How many nodes each has under it, itself counted: from the end back,
	// the children's being known by then
	for (int i = bvh->node_count - 1; i >= 0; i--)
	{
		if (list[i].triangle_count > 0)
		{
			sizes[i] = 1;
		}
		else
		{
			uint32_t first_size = sizes[i + 1];

			sizes[i] = 1 + first_size + sizes[(uint32_t)i + 1 + first_size];
			list[i].first_index = (uint32_t)i + sizes[i];
		}
	}
	SDL_free(sizes);
	SDL_free(bvh->nodes);
	bvh->nodes = list;
	return true;
}

bool mesh_bvh_build(mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, int triangle_count)
{
	// (a task a level waits while its sibling's side is built: two a level
	// at most)
	build_task_t tasks[MESH_BVH_DEPTH_LIMIT * 2];
	int task_count = 0;
	float *boxes;
	float *middles;

	mesh_bvh_destroy(bvh);
	if (triangle_count < 1 || positions == NULL || indices == NULL)
	{
		return false;
	}
	boxes = SDL_malloc(sizeof(float) * 6 * (size_t)triangle_count);
	middles = SDL_malloc(sizeof(float) * 3 * (size_t)triangle_count);
	bvh->nodes = SDL_malloc(sizeof(mesh_bvh_node_t) * (size_t)triangle_count * 2);
	bvh->triangle_order = SDL_malloc(sizeof(uint32_t) * (size_t)triangle_count);
	if (boxes == NULL || middles == NULL || bvh->nodes == NULL || bvh->triangle_order == NULL)
	{
		SDL_free(boxes);
		SDL_free(middles);
		mesh_bvh_destroy(bvh);
		return false;
	}
	for (int t = 0; t < triangle_count; t++)
	{
		float *box = &boxes[(size_t)t * 6];

		box_empty(box, box + 3);
		for (int corner = 0; corner < 3; corner++)
		{
			const float *position = &positions[(size_t)indices[(size_t)t * 3 + corner] * 3];

			box_grow(box, box + 3, position, position);
		}
		for (int k = 0; k < 3; k++)
		{
			middles[(size_t)t * 3 + k] = 0.5f * (box[k] + box[3 + k]);
		}
		bvh->triangle_order[t] = (uint32_t)t;
	}
	bvh->triangle_count = triangle_count;
	bvh->node_count = 1;
	tasks[task_count++] = (build_task_t){ 0, 0, triangle_count, 0 };
	while (task_count > 0)
	{
		build_task_t task = tasks[--task_count];
		mesh_bvh_node_t *node = &bvh->nodes[task.node];
		int left_count;

		box_empty(node->minimum, node->maximum);
		for (int i = task.first; i < task.first + task.count; i++)
		{
			const float *box = &boxes[(size_t)bvh->triangle_order[i] * 6];

			box_grow(node->minimum, node->maximum, box, box + 3);
		}
		if (task.count <= MESH_BVH_LEAF_TRIANGLES || task.depth >= MESH_BVH_DEPTH_LIMIT - 1)
		{
			node->first_index = (uint32_t)task.first;
			node->triangle_count = (uint32_t)task.count;
			continue;
		}
		left_count = split_triangles(bvh->triangle_order, task.first, task.count, task.depth, boxes, middles);
		node->first_index = (uint32_t)bvh->node_count;
		node->triangle_count = 0;
		bvh->node_count += 2;
		tasks[task_count++] = (build_task_t){ node->first_index, task.first, left_count, task.depth + 1 };
		tasks[task_count++] = (build_task_t){ node->first_index + 1, task.first + left_count, task.count - left_count, task.depth + 1 };
	}
	SDL_free(boxes);
	SDL_free(middles);
	if (!nodes_into_list(bvh))
	{
		mesh_bvh_destroy(bvh);
		return false;
	}
	return true;
}

// Where the ray enters the node's box (slabs), -1 if it misses it before far
static float node_entry(const mesh_bvh_node_t *node, const float origin[3], const float inverse[3], const bool parallel[3], float far)
{
	float near = 0.0f;

	for (int axis = 0; axis < 3; axis++)
	{
		float t1;
		float t2;

		if (parallel[axis])
		{
			if (origin[axis] < node->minimum[axis] || origin[axis] > node->maximum[axis])
			{
				return -1.0f;
			}
			continue;
		}
		t1 = (node->minimum[axis] - origin[axis]) * inverse[axis];
		t2 = (node->maximum[axis] - origin[axis]) * inverse[axis];
		near = SDL_max(near, SDL_min(t1, t2));
		far = SDL_min(far, SDL_max(t1, t2));
		if (near > far)
		{
			return -1.0f;
		}
	}
	return near;
}

// Where the ray goes through the triangle (Moeller, Trumbore; both sides),
// -1 if it does not before far
static float ray_triangle(const float *a, const float *b, const float *c, vec3_t origin, vec3_t direction, float far)
{
	vec3_t edge_1 = vec3_make(b[0] - a[0], b[1] - a[1], b[2] - a[2]);
	vec3_t edge_2 = vec3_make(c[0] - a[0], c[1] - a[1], c[2] - a[2]);
	vec3_t p = vec3_cross(direction, edge_2);
	float determinant = vec3_dot(edge_1, p);
	vec3_t to_origin;
	vec3_t q;
	float inverse;
	float u;
	float v;
	float t;

	if (SDL_fabsf(determinant) < 1e-12f)
	{
		return -1.0f;
	}
	inverse = 1.0f / determinant;
	to_origin = vec3_make(origin.x - a[0], origin.y - a[1], origin.z - a[2]);
	u = vec3_dot(to_origin, p) * inverse;
	if (u < 0.0f || u > 1.0f)
	{
		return -1.0f;
	}
	q = vec3_cross(to_origin, edge_1);
	v = vec3_dot(direction, q) * inverse;
	if (v < 0.0f || u + v > 1.0f)
	{
		return -1.0f;
	}
	t = vec3_dot(edge_2, q) * inverse;
	return t > 0.0f && t < far ? t : -1.0f;
}

// What a ray is, as the nodes' boxes are tried against it
typedef struct
{
	float origin[3];
	float inverse[3];
	bool parallel[3];
} ray_slabs_t;

static ray_slabs_t ray_slabs(vec3_t origin, vec3_t direction)
{
	const float d[3] = { direction.x, direction.y, direction.z };
	ray_slabs_t slabs = { { origin.x, origin.y, origin.z }, { 0.0f, 0.0f, 0.0f }, { false, false, false } };

	for (int axis = 0; axis < 3; axis++)
	{
		slabs.parallel[axis] = SDL_fabsf(d[axis]) < 1e-9f;
		slabs.inverse[axis] = slabs.parallel[axis] ? 0.0f : 1.0f / d[axis];
	}
	return slabs;
}

// The three walks below go along the list the same way: a node whose box
// the ray misses is left for the one after all that is under it
// (first_index), any other for the next; a leaf's triangles are tried on
// the way. No stack: a shader walks it as it is

float mesh_bvh_ray(const mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, vec3_t origin, vec3_t direction, float far,
	uint32_t triangle_limit, int *triangle_out)
{
	ray_slabs_t slabs = ray_slabs(origin, direction);
	float nearest = far;
	int nearest_triangle = -1;
	uint32_t at = 0;

	while (bvh->nodes != NULL && at < (uint32_t)bvh->node_count)
	{
		const mesh_bvh_node_t *node = &bvh->nodes[at];

		if (node_entry(node, slabs.origin, slabs.inverse, slabs.parallel, nearest) < 0.0f)
		{
			at = node->triangle_count > 0 ? at + 1 : node->first_index;
			continue;
		}
		for (uint32_t i = 0; i < node->triangle_count; i++)
		{
			uint32_t triangle = bvh->triangle_order[node->first_index + i];
			const uint32_t *corners = &indices[(size_t)triangle * 3];
			float t;

			if (triangle >= triangle_limit)
			{
				continue;
			}
			t = ray_triangle(&positions[(size_t)corners[0] * 3], &positions[(size_t)corners[1] * 3], &positions[(size_t)corners[2] * 3],
				origin, direction, nearest);
			if (t >= 0.0f)
			{
				nearest = t;
				nearest_triangle = (int)triangle;
			}
		}
		at++;
	}
	if (triangle_out != NULL)
	{
		*triangle_out = nearest_triangle;
	}
	return nearest_triangle >= 0 ? nearest : -1.0f;
}

int mesh_bvh_ray_crossings(const mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, vec3_t origin, vec3_t direction, float far,
	uint32_t triangle_limit, float *nearest_out, int *nearest_triangle_out)
{
	ray_slabs_t slabs = ray_slabs(origin, direction);
	float nearest = far;
	int nearest_triangle = -1;
	int crossings = 0;
	uint32_t at = 0;

	while (bvh->nodes != NULL && at < (uint32_t)bvh->node_count)
	{
		const mesh_bvh_node_t *node = &bvh->nodes[at];

		if (node_entry(node, slabs.origin, slabs.inverse, slabs.parallel, far) < 0.0f)
		{
			at = node->triangle_count > 0 ? at + 1 : node->first_index;
			continue;
		}
		for (uint32_t i = 0; i < node->triangle_count; i++)
		{
			uint32_t triangle = bvh->triangle_order[node->first_index + i];
			const uint32_t *corners = &indices[(size_t)triangle * 3];
			float t;

			if (triangle >= triangle_limit)
			{
				continue;
			}
			t = ray_triangle(&positions[(size_t)corners[0] * 3], &positions[(size_t)corners[1] * 3], &positions[(size_t)corners[2] * 3],
				origin, direction, far);
			if (t >= 0.0f)
			{
				crossings++;
				if (t < nearest)
				{
					nearest = t;
					nearest_triangle = (int)triangle;
				}
			}
		}
		at++;
	}
	if (nearest_out != NULL)
	{
		*nearest_out = nearest_triangle >= 0 ? nearest : -1.0f;
	}
	if (nearest_triangle_out != NULL)
	{
		*nearest_triangle_out = nearest_triangle;
	}
	return crossings;
}

bool mesh_bvh_ray_blocked(const mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, vec3_t origin, vec3_t direction, float far,
	uint32_t triangle_limit)
{
	ray_slabs_t slabs = ray_slabs(origin, direction);
	uint32_t at = 0;

	while (bvh->nodes != NULL && at < (uint32_t)bvh->node_count)
	{
		const mesh_bvh_node_t *node = &bvh->nodes[at];

		if (node_entry(node, slabs.origin, slabs.inverse, slabs.parallel, far) < 0.0f)
		{
			at = node->triangle_count > 0 ? at + 1 : node->first_index;
			continue;
		}
		for (uint32_t i = 0; i < node->triangle_count; i++)
		{
			uint32_t triangle = bvh->triangle_order[node->first_index + i];
			const uint32_t *corners = &indices[(size_t)triangle * 3];

			if (triangle < triangle_limit && ray_triangle(&positions[(size_t)corners[0] * 3], &positions[(size_t)corners[1] * 3],
				&positions[(size_t)corners[2] * 3], origin, direction, far) >= 0.0f)
			{
				return true;
			}
		}
		at++;
	}
	return false;
}

bool mesh_bvh_ray_light(const mesh_bvh_t *bvh, const float *positions, const uint32_t *indices, vec3_t origin, vec3_t direction, float far,
	uint32_t skipped_triangles, uint32_t solid_triangles, const mesh_bvh_veil_t *veils, int veil_count, float rest_passes, float light[3],
	uint32_t *stopped_out)
{
	ray_slabs_t slabs = ray_slabs(origin, direction);
	uint32_t at = 0;

	while (bvh->nodes != NULL && at < (uint32_t)bvh->node_count)
	{
		const mesh_bvh_node_t *node = &bvh->nodes[at];

		if (node_entry(node, slabs.origin, slabs.inverse, slabs.parallel, far) < 0.0f)
		{
			at = node->triangle_count > 0 ? at + 1 : node->first_index;
			continue;
		}
		for (uint32_t i = 0; i < node->triangle_count; i++)
		{
			uint32_t triangle = bvh->triangle_order[node->first_index + i];
			const uint32_t *corners = &indices[(size_t)triangle * 3];
			int veil = 0;

			if (triangle < skipped_triangles)
			{
				continue;
			}
			if (ray_triangle(&positions[(size_t)corners[0] * 3], &positions[(size_t)corners[1] * 3], &positions[(size_t)corners[2] * 3],
				origin, direction, far) < 0.0f)
			{
				continue;
			}
			if (triangle < solid_triangles)
			{
				if (stopped_out != NULL)
				{
					*stopped_out = triangle;
				}
				return false;
			}
			while (veil < veil_count && (triangle < veils[veil].first_triangle || triangle - veils[veil].first_triangle >= veils[veil].triangle_count))
			{
				veil++;
			}
			for (int k = 0; k < 3; k++)
			{
				light[k] *= veil < veil_count ? veils[veil].passes[k] : rest_passes;
			}
			if (SDL_max(light[0], SDL_max(light[1], light[2])) < 0.004f)
			{
				return false;
			}
		}
		at++;
	}
	return true;
}
