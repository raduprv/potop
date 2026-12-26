#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// A scattered stone (scatter_stones.h): its shape's vertex, sized, turned,
// up and down with the ground under it. Shaded by scatter_stones.frag

layout(location = 0) in vec3 vertex_position;     // of a stone of size 1, y from the ground
layout(location = 1) in vec4 vertex_normal;       // w: how light its face (0..1)
layout(location = 2) in uvec4 stone;              // scatter_stones.comp's words
layout(location = 3) in uvec2 stone_light;

layout(location = 0) out vec3 world_position;
layout(location = 1) out vec3 local_normal;       // as the shape has it, not turned: the picture's sides go by it
layout(location = 2) out vec3 picture_position;   // on the stone, not turned (meters)
layout(location = 3) out vec3 light;              // its color times this
layout(location = 4) out float haze;
layout(location = 5) out float height;            // over the ground, over its size
layout(location = 6) flat out vec4 lit;           // x: what the clouds leave of the sun; y: the sky seen; zw: the ground's rise along x and z
layout(location = 7) flat out vec4 look;          // xy: where along the turned x its own x points; z: its kind; w: its own number

// (scatter_stones.c's)
#define MOST_SIZE 0.1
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
	vec2 rise = (light_bytes.zw * 2.0 - 1.0) * MOST_RISE;
	vec3 local = vertex_position * size;
	vec2 level = turned_x * local.x + turned_z * local.z;
	float tint = float(stone_light.y & 15u) / 15.0;

	picture_position = local;
	local_normal = vertex_normal.xyz;
	height = vertex_position.y;
	// (128: red with a dry land's dust)
	light = (0.80 + 0.34 * tint) * (0.90 + 0.18 * vertex_normal.w) * ((stone_light.y & 128u) != 0u ? vec3(1.45, 0.92, 0.72) : vec3(1.0));
	lit = vec4(light_bytes.xy, rise);
	look = vec4(turned_x, float((stone_light.y >> 4u) & 7u), bytes.w);
	world_position = foot + vec3(level.x, local.y + dot(rise, level), level.y);
	haze = clamp(haze_amount(world_position), 0.0, 1.0);
	gl_Position = world_to_clip(world_position);
}
