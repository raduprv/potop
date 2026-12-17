// Included first by every shader (after #version). SDL_GPU wants each
// stage's resources in fixed descriptor sets (see gpu.h): these macros give
// the right ones for the stage being compiled (the Makefile defines
// VERTEX_SHADER, FRAGMENT_SHADER or COMPUTE_SHADER).
//
// Uniform blocks: binding 0 is the scene (scene.glsl), binding 1 what one
// renderer pushes for its draws. Samplers: numbered from 0 in each stage,
// in the order the C side binds them.
//
// A shader moved onto the engine's groups (gpu.h; docs/claude/
// 05_vulkan_plan.md) says which group each of its textures and buffers
// belongs to: SCENE_SET, MATERIAL_SET or DRAW_SET, numbered from the
// group's first (SCENE_FIRST, MATERIAL_FIRST, DRAW_FIRST, which the shader
// defines before this file is included if they are not 0):
//   layout(set = DRAW_SET, binding = DRAW_FIRST + 2) uniform sampler2D ...
// For SDL_GPU the three are the stage's one set and the firsts the running
// count, as the C side gives them to gpu_group_first_slots; for Vulkan
// (VULKAN_SETS) each group is a set of its own counted from 0.

#ifdef VERTEX_SHADER
#define TEXTURE_SET 0
#define UNIFORM_SET 1
#endif
#ifdef FRAGMENT_SHADER
#define TEXTURE_SET 2
#define UNIFORM_SET 3
#endif
#ifdef COMPUTE_SHADER
#define TEXTURE_SET 0
#define READONLY_SET 0
#define READWRITE_SET 1
#define UNIFORM_SET 2
#endif

// The texture table (gpu.h, gpu_table_*; the engine's own Vulkan backend
// alone): every texture put in it, read by a number the shader is given,
// in a vertex or a fragment shader:
//   #extension GL_EXT_nonuniform_qualifier : require
//   layout(set = TABLE_SET, binding = 0) uniform sampler2D table_textures[];
//   ... texture(table_textures[nonuniformEXT(slot)], uv)
#define TABLE_SET 4

// A shader compiled a second time with MATERIAL_TABLE (the Makefile's
// TABLE_SHADERS, <name>.table.spv) reads its material's textures from the
// table, with none bound for the draw: they are side by side there from
// the slot the draw's word tells (gpu_pass_draw_word), in the order color,
// normal, occlusion-roughness-metal, emissive. The same slot for the whole
// draw: read as it is, with no nonuniformEXT
#ifdef MATERIAL_TABLE
#extension GL_EXT_nonuniform_qualifier : require
layout(set = TABLE_SET, binding = 0) uniform sampler2D table_textures[];
layout(push_constant) uniform draw_word_block
{
	uint draw_word;
};
#endif

#ifdef VULKAN_SETS
#define SCENE_SET 0
#define MATERIAL_SET 1
#define DRAW_SET 2
#undef SCENE_FIRST
#undef MATERIAL_FIRST
#undef DRAW_FIRST
#define SCENE_FIRST 0
#define MATERIAL_FIRST 0
#define DRAW_FIRST 0
#else
#define SCENE_SET TEXTURE_SET
#define MATERIAL_SET TEXTURE_SET
#define DRAW_SET TEXTURE_SET
#ifndef SCENE_FIRST
#define SCENE_FIRST 0
#endif
#ifndef MATERIAL_FIRST
#define MATERIAL_FIRST 0
#endif
#ifndef DRAW_FIRST
#define DRAW_FIRST 0
#endif
#endif

// The clouds' layer is a shell around a small planet whose top touches the
// ground under the eye (clouds_volume.glsl, sky.glsl): towards the horizon
// the clouds come down to it. Its radius, in meters: a layer h meters up
// reaches the horizon sqrt(2 * radius * h) away (at 200 km, about 20 km for
// a base at 1000 m; the Earth's would put it at 110 km, too far to march,
// and leave a clear band above the horizon)
#define CLOUD_PLANET_RADIUS 200000.0
// The cloud map's side (meters; cloud_weather.h, CLOUD_WEATHER_METERS): where
// the clouds are and their shadows on the land, repeating
#define CLOUD_MAP_METERS 50000.0

// How far along a ray that leaves a point ground_height meters up, rising
// at the sine of its slope (0 level), the ray is height meters up over that
// planet (meters; 0 if the point is that high already): where the sun's ray
// through a point of the land meets the clouds. Over flat ground that is
// the rise over the sine, which runs off to nothing as the sun sets; here
// the layer comes down to meet the ray, as it does for the eye
float cloud_ray_distance(float ground_height, float height, float sine)
{
	float radius = CLOUD_PLANET_RADIUS + ground_height;
	float rise = max(height - ground_height, 0.0);
	float across = rise * (2.0 * radius + rise);
	float down = radius * max(sine, 0.0);

	return across / (down + sqrt(down * down + across));
}

// How much of a cut out leaf picture's texel is thin green tissue (lets the
// sun through), not wood (a twig picture's stem, its bark: opaque): its
// green over its red and blue, of its green (linear color). The conifers'
// twigs lit through their brown shoots glowed rust red against the sun
float leaf_tissue(vec3 linear_color)
{
	float excess = linear_color.g - max(linear_color.r, linear_color.b);

	return smoothstep(0.02, 0.15, excess / max(linear_color.g, 1e-3));
}
