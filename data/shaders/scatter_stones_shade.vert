#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// The shade under a scattered stone (scatter_stones.h): a round patch on
// the ground, drawn out away from the sun, the lower it stands the longer

layout(location = 0) in vec3 vertex_position;     // of a stone of size 1
layout(location = 1) in vec4 vertex_normal;       // w: how dark (0..1)
layout(location = 2) in uvec4 stone;              // scatter_stones.comp's words
layout(location = 3) in uvec2 stone_light;

layout(location = 0) out float dark;

// (scatter_stones.c's)
#define MOST_SIZE 0.16
#define MOST_RISE 2.0

void main()
{
	vec3 foot = uintBitsToFloat(stone.xyz);
	vec4 bytes = unpackUnorm4x8(stone.w);
	vec4 light_bytes = unpackUnorm4x8(stone_light.x);
	float turn = bytes.x * 6.2831853;
	float size = bytes.y * bytes.y * MOST_SIZE;
	vec2 turned_x = vec2(cos(turn), sin(turn));
	vec2 turned_z = vec2(-turned_x.y, turned_x.x);
	// (the shapes are narrower than long)
	vec2 level = (turned_x * vertex_position.x + turned_z * vertex_position.z * 0.85) * size;
	float flat_sun = length(sun_direction.xz);

	if (flat_sun > 0.001)
	{
		vec2 away = -sun_direction.xz / flat_sun;
		float longer = min(flat_sun / max(sun_direction.y, 0.05), 3.0) * 0.45 * light_bytes.x;

		level += away * max(dot(level, away), 0.0) * longer;
	}
	vec3 point = foot + vec3(level.x, dot((light_bytes.zw * 2.0 - 1.0) * MOST_RISE, level) + 0.002 + 0.02 * size, level.y);

	// (what the sun does not light the sky does, from all sides: paler then)
	dark = vertex_normal.w * bytes.z * mix(0.35, 0.6, light_bytes.x) * (1.0 - clamp(haze_amount(point), 0.0, 1.0));
	gl_Position = world_to_clip(point);
}
