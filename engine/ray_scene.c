#include "ray_scene.h"

#include "gpu_timer.h"

// The ground's patch: a vertex every so many meters
#define GROUND_STEP_METERS 2.0f
// Made again at least this often, for what moved (frames)
#define REMAKE_FRAMES 120
// (the ground's instance: no object's number)
#define GROUND_NUMBER 0xFFFFFFu

// The ground within reach of a place, as a structure of its own: heights
// asked of the terrain on the CPU, a vertex every GROUND_STEP_METERS
static void make_ground(ray_scene_t *scene, const terrain_t *terrain, float center_x, float center_z)
{
	int half = (int)SDL_ceilf(scene->reach_meters / GROUND_STEP_METERS);
	int side = 2 * half + 1;
	uint32_t vertex_bytes = (uint32_t)sizeof(float) * 3u * (uint32_t)(side * side);
	uint32_t index_count = 6u * (uint32_t)((side - 1) * (side - 1));
	float *vertices;

	if (scene->ground != NULL)
	{
		gpu_ray_structure_release(scene->ground);
		scene->ground = NULL;
	}
	// (another reach: buffers of another size, the indices made anew)
	if (side != scene->ground_side)
	{
		uint32_t *indices = SDL_malloc(sizeof(uint32_t) * index_count);
		uint32_t at = 0;

		if (scene->ground_vertices != NULL)
		{
			gpu_release_buffer(scene->ground_vertices);
		}
		if (scene->ground_indices != NULL)
		{
			gpu_release_buffer(scene->ground_indices);
		}
		scene->ground_vertices = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_VERTEX, vertex_bytes);
		scene->ground_indices = gpu_create_buffer(SDL_GPU_BUFFERUSAGE_INDEX, (uint32_t)sizeof(uint32_t) * index_count);
		scene->ground_side = 0;
		if (indices == NULL || scene->ground_vertices == NULL || scene->ground_indices == NULL)
		{
			SDL_free(indices);
			return;
		}
		for (int j = 0; j < side - 1; j++)
		{
			for (int i = 0; i < side - 1; i++)
			{
				uint32_t corner = (uint32_t)(j * side + i);

				indices[at++] = corner;
				indices[at++] = corner + (uint32_t)side;
				indices[at++] = corner + 1u;
				indices[at++] = corner + 1u;
				indices[at++] = corner + (uint32_t)side;
				indices[at++] = corner + (uint32_t)side + 1u;
			}
		}
		gpu_upload_buffer(scene->ground_indices, 0, indices, (uint32_t)sizeof(uint32_t) * index_count);
		SDL_free(indices);
		scene->ground_side = side;
	}
	vertices = SDL_malloc(vertex_bytes);
	if (vertices == NULL)
	{
		return;
	}
	for (int j = 0; j < side; j++)
	{
		for (int i = 0; i < side; i++)
		{
			float x = center_x + (float)(i - half) * GROUND_STEP_METERS;
			float z = center_z + (float)(j - half) * GROUND_STEP_METERS;
			float *vertex = &vertices[3 * (j * side + i)];

			vertex[0] = x;
			vertex[1] = terrain_sample_height_meters(terrain, x, z);
			vertex[2] = z;
		}
	}
	gpu_upload_buffer(scene->ground_vertices, 0, vertices, vertex_bytes);
	SDL_free(vertices);
	{
		const gpu_ray_part_t whole = { 0, index_count / 3u, true };

		scene->ground = gpu_ray_bottom_create(scene->ground_vertices, 0, (uint32_t)sizeof(float) * 3u, (uint32_t)(side * side),
			scene->ground_indices, &whole, 1);
	}
	scene->ground_triangles = scene->ground != NULL ? (int)(index_count / 3u) : 0;
}

void ray_scene_update(ray_scene_t *scene, objects_t *objects, const terrain_t *terrain, vec3_t eye)
{
	float reach = scene->anchored ? scene->anchor_reach : scene->reach_meters;
	int cell_i;
	int cell_j;
	bool moved;
	gpu_ray_instance_t *instances = NULL;
	gpu_ray_instance_t ground_alone;
	int count;

	if (!scene->on || !gpu_rays_available() || reach <= 0.0f)
	{
		return;
	}
	// (round another place than the eye, while one is told: ray_scene.h)
	if (scene->anchored)
	{
		eye.x = scene->anchor[0];
		eye.z = scene->anchor[1];
	}
	cell_i = (int)SDL_floorf(eye.x / OBJECTS_GRID_CELL_METERS);
	cell_j = (int)SDL_floorf(eye.z / OBJECTS_GRID_CELL_METERS);
	moved = !scene->made || cell_i != scene->eye_cell[0] || cell_j != scene->eye_cell[1] || reach != scene->made_reach
		|| (scene->anchored && (scene->made_round[0] != eye.x || scene->made_round[1] != eye.z));
	scene->frames_since++;
	// (the parts' records: their pictures' slots in the table as they are now)
	objects_ray_parts_refresh(objects);
	if (!moved && !scene->more_to_make && scene->grid_stamp == objects->grid_stamp && scene->frames_since < REMAKE_FRAMES)
	{
		return;
	}
	gpu_timer_mark_begin(GPU_PASS_RAYS_BUILD);
	// (the ground round the middle of the eye's cell: made again with the cell)
	if (moved || scene->ground == NULL)
	{
		make_ground(scene, terrain, ((float)cell_i + 0.5f) * OBJECTS_GRID_CELL_METERS, ((float)cell_j + 0.5f) * OBJECTS_GRID_CELL_METERS);
	}
	count = objects_ray_instances(objects, eye, reach, &instances, &scene->more_to_make);
	// (the records of the parts just made, before a ray can meet them)
	objects_ray_parts_refresh(objects);
	if (instances == NULL)
	{
		instances = &ground_alone;
		count = 0;
	}
	// (the ground, where it lies: its vertices are the world's)
	if (scene->ground != NULL)
	{
		const float in_place[12] = { 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f };

		SDL_memcpy(instances[count].transform, in_place, sizeof(in_place));
		instances[count].bottom = scene->ground;
		instances[count].number = GROUND_NUMBER;
		// (met from above alone: its triangles are 2 m wide, and where the
		// ground drawn dips under them, a furrow in the sand, a ray from
		// a pixel there starts beneath them and would be stopped at once
		// by the ground it stands on: dark streaks on bare sand, Radu's.
		// Their fronts are up: make_ground's order)
		instances[count].one_sided = true;
		instances[count].mask = RAY_SCENE_GROUND;
		count++;
	}
	// A structure with room for them all and half as many again; another
	// one, told to the shaders, when they are more
	if (scene->top == NULL || (uint32_t)count > scene->top_room)
	{
		if (scene->top != NULL)
		{
			gpu_ray_structure_release(scene->top);
		}
		scene->top_room = (uint32_t)count + (uint32_t)count / 2u + 1024u;
		scene->top = gpu_ray_top_create(scene->top_room);
		if (scene->top == NULL)
		{
			SDL_LogError(SDL_LOG_CATEGORY_APPLICATION, "Rays: no structure for %u instances: %s", scene->top_room, SDL_GetError());
			scene->top_room = 0;
			scene->on = false;
			gpu_timer_mark_end(GPU_PASS_RAYS_BUILD);
			return;
		}
		gpu_table_rays(scene->top);
	}
	if (gpu_ray_top_set(scene->top, instances, (uint32_t)count))
	{
		scene->made = true;
		scene->made_reach = reach;
		scene->made_round[0] = eye.x;
		scene->made_round[1] = eye.z;
		scene->eye_cell[0] = cell_i;
		scene->eye_cell[1] = cell_j;
		scene->grid_stamp = objects->grid_stamp;
		scene->frames_since = 0;
		scene->instance_count = count;
		scene->makings++;
	}
	gpu_timer_mark_end(GPU_PASS_RAYS_BUILD);
}

void ray_scene_destroy(ray_scene_t *scene)
{
	if (scene->top != NULL)
	{
		gpu_ray_structure_release(scene->top);
	}
	if (scene->ground != NULL)
	{
		gpu_ray_structure_release(scene->ground);
	}
	if (scene->ground_vertices != NULL)
	{
		gpu_release_buffer(scene->ground_vertices);
	}
	if (scene->ground_indices != NULL)
	{
		gpu_release_buffer(scene->ground_indices);
	}
	SDL_zerop(scene);
}
