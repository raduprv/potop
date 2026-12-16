#version 450
#extension GL_GOOGLE_include_directive : require
// (one texture before the group's, as a scene's would be)
#define DRAW_FIRST 1
#include "common.glsl"
layout(set = SCENE_SET, binding = SCENE_FIRST + 0) uniform sampler2D scene_texture;
layout(set = DRAW_SET, binding = DRAW_FIRST + 0) uniform sampler2D first_texture;
layout(set = DRAW_SET, binding = DRAW_FIRST + 1) uniform sampler2D second_texture;
layout(set = DRAW_SET, binding = DRAW_FIRST + 2) uniform sampler2D third_texture;
layout(location = 0) out vec4 color;
void main()
{
	color = vec4(texture(first_texture, vec2(0.5)).r, texture(second_texture, vec2(0.5)).g, texture(third_texture, vec2(0.5)).b,
		texture(scene_texture, vec2(0.5)).a);
}
