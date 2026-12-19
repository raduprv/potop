// The scene's group of resources (gpu.h, GPU_LEVEL_SCENE): what every lit
// renderer reads of the scene, the same for all of a pass's draws. Its
// slots have names here; who owns a resource puts it in
// (shadow_map_fill_scene_group, scene_ground_fill_scene_group,
// lights_fill_scene_group), a renderer
// binds the whole group once a pass.
//
// Under SDL_GPU each family of shaders has these at numbers of its own
// (the objects' ground maps from 8, the water's sky from 9): a renderer
// keeps a map (gpu_group_map_t) saying where each slot sits in its
// shaders, built once with the functions below, and binds by it
// (gpu_group_bind_mapped). Under Vulkan the group is set 0, the same in
// every shader, and the maps go (docs/claude/05_vulkan_plan.md, 3.2.1).
//
// A group a view: the camera's and the water mirror's differ (the mirror
// may leave the near shadows out), and a group that a pass was recorded
// with is not written again before the frame is sent.

#ifndef SCENE_GROUP_H
#define SCENE_GROUP_H

#include "gpu.h"

typedef enum
{
	SCENE_VIEW_CAMERA = 0,
	SCENE_VIEW_MIRROR,
	SCENE_VIEW_COUNT
} scene_view_t;

// The fragment stage's textures
typedef enum
{
	SCENE_TEXTURE_FAR_SHADOW = 0,          // compared (sampler2DShadow)
	SCENE_TEXTURE_NEAR_SHADOW,             // its depths as they are; the far one again where there is none
	SCENE_TEXTURE_VARIATION,               // the flat clouds' field, the shaders' tiling noise
	SCENE_TEXTURE_CLOUD_SHADOW,            // the volumetric clouds' shadows (the variation where there are none)
	SCENE_TEXTURE_GROUND_HEIGHT,           // scene_ground.h's five, in its order
	SCENE_TEXTURE_GROUND_WATER,
	SCENE_TEXTURE_SKY_OCCLUSION,
	SCENE_TEXTURE_SKY_LAYERS,
	SCENE_TEXTURE_SKY_BOUNCE,
	SCENE_TEXTURE_COUNT
} scene_texture_t;

// The vertex stage's (sky_vertex.glsl: the plants' and the impostors')
typedef enum
{
	SCENE_VERTEX_TEXTURE_SKY_OCCLUSION = 0,
	SCENE_VERTEX_TEXTURE_SKY_LAYERS,
	SCENE_VERTEX_TEXTURE_SKY_BOUNCE,
	SCENE_VERTEX_TEXTURE_FAR_SHADOW,       // compared
	SCENE_VERTEX_TEXTURE_CLOUD_SHADOW,     // the volumetric clouds' shadows (the variation where there are none): the plants' (plant_vertex.glsl)
	SCENE_VERTEX_TEXTURE_VARIATION,        // the flat clouds' field (clouds.glsl without the volumetric ones)
	SCENE_VERTEX_TEXTURE_COUNT
} scene_vertex_texture_t;

// The fragment stage's storage buffers (lights.h)
typedef enum
{
	SCENE_BUFFER_LIGHTS = 0,
	SCENE_BUFFER_CLUSTERS,
	SCENE_BUFFER_COUNT
} scene_buffer_t;

// A view's group (made at the first asking; NULL: out of memory)
gpu_group_t *scene_group(scene_view_t view);
void scene_group_release(void);

// A renderer's map, a part at a time (start from gpu_group_map_clear):
// the two shadow maps from first (shadows.glsl), one texture at a slot,
// the ground's five from first (ground.glsl's GROUND_BINDING), the vertex
// stage's six from first (SKY_VERTEX_BINDING: the impostors' shaders read
// the first four), the lights' two buffers
// (always the stage's first two buffers: LIGHT_BINDING is the shader's
// count of textures)
void scene_group_map_shadows(gpu_group_map_t *map, int first);
void scene_group_map_texture(gpu_group_map_t *map, scene_texture_t texture, int slot);
void scene_group_map_ground(gpu_group_map_t *map, int first);
void scene_group_map_sky_vertex(gpu_group_map_t *map, int first);
void scene_group_map_lights(gpu_group_map_t *map);

#endif
