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
	gpu_group_map_texture(map, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_FAR_SHADOW, (uint32_t)first);
	gpu_group_map_texture(map, GPU_STAGE_FRAGMENT, SCENE_TEXTURE_NEAR_SHADOW, (uint32_t)first + 1);
}

void scene_group_map_texture(gpu_group_map_t *map, scene_texture_t texture, int slot)
{
	gpu_group_map_texture(map, GPU_STAGE_FRAGMENT, (uint32_t)texture, (uint32_t)slot);
}

void scene_group_map_ground(gpu_group_map_t *map, int first)
{
	for (int i = 0; i < 4; i++)
	{
		gpu_group_map_texture(map, GPU_STAGE_FRAGMENT, (uint32_t)(SCENE_TEXTURE_GROUND_HEIGHT + i), (uint32_t)(first + i));
	}
}

void scene_group_map_sky_vertex(gpu_group_map_t *map, int first)
{
	for (int i = 0; i < SCENE_VERTEX_TEXTURE_COUNT; i++)
	{
		gpu_group_map_texture(map, GPU_STAGE_VERTEX, (uint32_t)i, (uint32_t)(first + i));
	}
}

void scene_group_map_lights(gpu_group_map_t *map)
{
	gpu_group_map_buffer(map, GPU_STAGE_FRAGMENT, SCENE_BUFFER_LIGHTS, 0);
	gpu_group_map_buffer(map, GPU_STAGE_FRAGMENT, SCENE_BUFFER_CLUSTERS, 1);
}
