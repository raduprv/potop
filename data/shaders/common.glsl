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
// TABLE_SHADERS, <name>.table.spv) is drawn with nothing bound or pushed
// for its material: what is a draw's own is in the draws' records
// (gpu.h, gpu_table_records), DRAW_RECORD_WORDS words a draw, read by the
// draw's number: the word told for the call (gpu_pass_draw_word) and the
// draw's place in the call. The vertex shader's main calls
// pass_draw_number() for the fragment shader to know it too. A record's
// first word: the first of its material's slots in the texture table,
// side by side in the order color, normal, occlusion-roughness-metal,
// emissive. The words after it are the draw's kind's own (a plant's:
// plant_vertex.glsl, plant_body.glsl; the others': object.vert,
// object.frag, prop_body.glsl), read four at a time by draw_record_vec4
// (after pass_draw_number, in a vertex shader)
// (SKY_WINDOW: a shader that reads the fine window of the sky's light out
// of the table, sky_occlusion.glsl; with MATERIAL_TABLE or alone, the
// terrain's: <name>.window.spv)
#if defined(SKY_WINDOW) && !defined(MATERIAL_TABLE)
#extension GL_EXT_nonuniform_qualifier : require
layout(set = TABLE_SET, binding = 0) uniform sampler2D table_textures[];
#endif
#ifdef MATERIAL_TABLE
#extension GL_EXT_nonuniform_qualifier : require
#ifdef VERTEX_SHADER
#extension GL_ARB_shader_draw_parameters : require
#endif
#define DRAW_RECORD_WORDS 40u
layout(set = TABLE_SET, binding = 0) uniform sampler2D table_textures[];
layout(std430, set = TABLE_SET, binding = 1) readonly buffer draw_record_buffer
{
	uint draw_records[];
};
layout(push_constant) uniform draw_word_block
{
	uint draw_word;
};
// (a call whose draws the card put in order, objects_cull.comp's
// MODE_OFFSETS: the word's top bit set, the rest where the call's draws'
// numbers start in the pass's order buffer, bound as the vertex stage's
// first storage buffer: DRAW_ORDER_BINDING, the count of the shader's
// samplers, 0 unless it says so before this file is included)
#ifdef VERTEX_SHADER
#ifndef DRAW_ORDER_BINDING
#define DRAW_ORDER_BINDING 0
#endif
layout(std430, set = TEXTURE_SET, binding = DRAW_ORDER_BINDING) readonly buffer draw_order_buffer
{
	uint draw_order_words[];
};
layout(location = 15) flat out uint draw_number;
void pass_draw_number()
{
	if ((draw_word & 0x80000000u) != 0u)
	{
		draw_number = draw_order_words[(draw_word & 0x7FFFFFFFu) + uint(gl_DrawIDARB)];
	}
	else
	{
		draw_number = draw_word + uint(gl_DrawIDARB);
	}
}
#endif
#ifdef FRAGMENT_SHADER
layout(location = 15) flat in uint draw_number;
#define material_first_slot draw_records[DRAW_RECORD_WORDS * draw_number]
#endif
vec4 draw_record_vec4(uint word)
{
	uint first = DRAW_RECORD_WORDS * draw_number + word;

	return vec4(uintBitsToFloat(draw_records[first]), uintBitsToFloat(draw_records[first + 1u]), uintBitsToFloat(draw_records[first + 2u]),
		uintBitsToFloat(draw_records[first + 3u]));
}
#else
#ifdef VERTEX_SHADER
void pass_draw_number()
{
}
#endif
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

// A picture's color (kept as the screen shows it) as light, which is what
// is added up and lit by: the color to the power 2.2, by a few
// multiplications in pow's place (two slow operations a channel on many
// cards, for every pixel of the ground, the stone, the plants). Off by
// about half of an 8 bit step at most from 0 to 1, by 6 at 1.7
vec3 color_to_light(vec3 color)
{
	return color * color * (0.54981 + color * (0.93507 + color * (-0.68631 + color * 0.20143)));
}

// Whole powers by multiplications (pow is a logarithm and an exponential,
// two slow operations on many cards, and is not defined below 0)
float power_2(float x)
{
	return x * x;
}

float power_3(float x)
{
	return x * x * x;
}

float power_4(float x)
{
	return power_2(x * x);
}

float power_5(float x)
{
	return power_4(x) * x;
}

float power_6(float x)
{
	return power_3(x * x);
}

float power_8(float x)
{
	return power_4(x * x);
}

float power_12(float x)
{
	return power_3(power_4(x));
}

float power_24(float x)
{
	return power_3(power_8(x));
}

float power_40(float x)
{
	return power_5(power_8(x));
}

float power_64(float x)
{
	return power_8(power_8(x));
}

// The sun's highlight, but for its Fresnel: GGX's distribution, Smith's
// shadowing (Schlick's fit), over 4 times the two facings, times pi and
// what faces the light. The facings above and below the line cancel: one
// division for the five of the parts one by one. (The last factor: as it
// was where they are next to nothing, the 4 facings held to 1e-4 at least)
float specular_light(float normal_half, float normal_view, float normal_light, float roughness)
{
	float alpha = roughness * roughness;
	float alpha2 = alpha * alpha;
	float spread = normal_half * normal_half * (alpha2 - 1.0) + 1.0;
	float k = (roughness + 1.0) * (roughness + 1.0) * 0.125;

	return 0.25 * alpha2 * normal_light * min(4.0e4 * normal_view * normal_light, 1.0)
		/ (spread * spread * (normal_view * (1.0 - k) + k) * (normal_light * (1.0 - k) + k));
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
