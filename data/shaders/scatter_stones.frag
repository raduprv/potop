#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .shadows variant: the local lights cast shadows by
// rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif
#include "common.glsl"
#include "scene.glsl"

// A scattered stone (scatter_stones.vert): its kind's picture at a place of
// its own in it, read once, along the axis its face looks to most; lit by
// the sun through the shadow maps, the sky and the ground around, the
// lamps; darker towards the ground, dark and glinting when wet; into the
// haze and under the water as everything.

// The shadow maps first (shadows.glsl: samplers 0 and 1)
// (its maps both bound with the comparing sampler)
#define NEAR_SHADOW_COMPARED
#include "shadows.glsl"
layout(set = TEXTURE_SET, binding = 2) uniform sampler2D variation_texture;   // underwater.glsl's
#include "underwater.glsl"
layout(set = TEXTURE_SET, binding = 3) uniform sampler2DArray stone_color_array;    // sRGB, a layer a kind
layout(set = TEXTURE_SET, binding = 4) uniform sampler2DArray stone_normal_array;   // green up the picture
#define LIGHT_BINDING 5
// (no room's light here: lights.glsl)
#define LOCAL_LIGHT_NO_INDOOR
#include "lights.glsl"

layout(location = 0) centroid in vec3 world_position;
layout(location = 1) centroid in vec3 local_normal;
layout(location = 2) centroid in vec3 picture_position;
layout(location = 3) centroid in float light;
layout(location = 4) centroid in float haze;
layout(location = 5) centroid in float height;
layout(location = 6) flat in vec4 lit;
layout(location = 7) flat in vec4 look;

layout(location = 0) out vec4 fragment_color;
#include "scene_depth.glsl"

// The pictures are laid this wide: half of what they are made as
// (tools/potop_texture's pebbles), their grain too coarse up close
#define PICTURE_METERS 0.15

void main()
{
	scene_depth_write();
	vec3 normal = normalize(local_normal);
	vec3 sides = abs(normal);
	vec3 along_u;
	vec3 along_v;

	if (sides.y >= sides.x && sides.y >= sides.z)
	{
		along_u = vec3(1.0, 0.0, 0.0);
		along_v = vec3(0.0, 0.0, 1.0);
	}
	else if (sides.x > sides.z)
	{
		along_u = vec3(0.0, 0.0, 1.0);
		along_v = vec3(0.0, -1.0, 0.0);
	}
	else
	{
		along_u = vec3(1.0, 0.0, 0.0);
		along_v = vec3(0.0, -1.0, 0.0);
	}
	// (the slopes taken before the side is chosen: across an edge between
	// two sides they would jump, and a row of blurred pixels show)
	vec3 position = picture_position / PICTURE_METERS;
	vec3 position_x = dFdx(position);
	vec3 position_y = dFdy(position);
	vec3 place = vec3(dot(position, along_u) + look.w * 7.13, dot(position, along_v) + look.w * 3.71, look.z);
	vec2 place_x = vec2(dot(position_x, along_u), dot(position_x, along_v));
	vec2 place_y = vec2(dot(position_y, along_u), dot(position_y, along_v));
	vec3 color = textureGrad(stone_color_array, place, place_x, place_y).rgb;
	vec2 bumps = textureGrad(stone_normal_array, place, place_x, place_y).xy * 2.0 - 1.0;

	color = color_to_light(color) * light;
	normal = normalize(normal + 0.9 * (along_u * bumps.x - along_v * bumps.y));
	// Turned as the stone is, tipped with the ground
	normal = vec3(look.x * normal.x - look.y * normal.z, normal.y, look.y * normal.x + look.x * normal.z);
	normal = normalize(vec3(normal.x - lit.z * normal.y, normal.y, normal.z - lit.w * normal.y));

	vec3 towards_eye = normalize(eye_position - world_position);
	// (a little off its face: the maps hold the ground right under it)
	vec3 looked_up = world_position + normal * 0.04 + sun_direction * 0.12;
	float shadowed = lit.x > 0.01 ? lit.x * sun_visibility_taps(light_view_projection * vec4(looked_up, 1.0), near_light_view_projection * vec4(looked_up, 1.0), true) : 0.0;
	float diffuse = max(dot(normal, sun_direction), 0.0);
	// The ground round it takes some of the sky from its foot
	float occlusion = 0.45 + 0.55 * smoothstep(0.0, 0.5, height);
	float wet = clamp(weather.y, 0.0, 1.0);

	color *= 1.0 - 0.4 * wet;
	vec3 around = mix(ground_bounce_color(1.0), sky_color, normal.y * 0.5 + 0.5) * ambient_intensity * lit.y;
	vec3 result = color * (sun_color * diffuse * shadowed + (around + local_light(world_position, normal, 0.4)) * occlusion);

	{
		float shine = power_24(max(dot(reflect(-sun_direction, normal), towards_eye), 0.0));

		result += sun_color * shadowed * shine * (0.015 + 0.2 * wet);
	}
	result = mix(result, sky_color, haze);
	result = apply_underwater(result, world_position, length(world_position - eye_position), sun_color * diffuse * shadowed);
	fragment_color = vec4(result, 1.0);
}
