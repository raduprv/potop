#include "scene_group.h"

static gpu_group_t *groups[SCENE_VIEW_COUNT];

gpu_group_t *scene_group(scene_view_t view)
{
	if (view < 0 || view >= SCENE_VIEW_COUNT)
	{
		return NULL;
	}
	if (groups[view] == NULL)
	{
		groups[view] = gpu_group_create(GPU_LEVEL_SCENE, view == SCENE_VIEW_MIRROR ? "scene, mirror" : "scene");
	}
	return groups[view];
}

void scene_group_release(void)
{
	for (int view = 0; view < SCENE_VIEW_COUNT; view++)
	{
		gpu_group_release(groups[view]);
		groups[view] = NULL;
	}
}

void scene_group_map_shadows(gpu_group_map_t *map, int first)
{
	map->texture[GPU_STAGE_FRAGMENT][SCENE_TEXTURE_FAR_SHADOW] = (int8_t)first;
	map->texture[GPU_STAGE_FRAGMENT][SCENE_TEXTURE_NEAR_SHADOW] = (int8_t)(first + 1);
}

void scene_group_map_texture(gpu_group_map_t *map, scene_texture_t texture, int slot)
{
	map->texture[GPU_STAGE_FRAGMENT][texture] = (int8_t)slot;
}

void scene_group_map_ground(gpu_group_map_t *map, int first)
{
	for (int i = 0; i < 5; i++)
	{
		map->texture[GPU_STAGE_FRAGMENT][SCENE_TEXTURE_GROUND_HEIGHT + i] = (int8_t)(first + i);
	}
}

void scene_group_map_sky_vertex(gpu_group_map_t *map, int first)
{
	for (int i = 0; i < SCENE_VERTEX_TEXTURE_COUNT; i++)
	{
		map->texture[GPU_STAGE_VERTEX][i] = (int8_t)(first + i);
	}
}

void scene_group_map_lights(gpu_group_map_t *map)
{
	map->buffer[GPU_STAGE_FRAGMENT][SCENE_BUFFER_LIGHTS] = 0;
	map->buffer[GPU_STAGE_FRAGMENT][SCENE_BUFFER_CLUSTERS] = 1;
}
