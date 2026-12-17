#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// (a material's two textures with another's between them, as the objects'
// shaders have theirs)
layout(set = MATERIAL_SET, binding = 0) uniform sampler2D first_texture;
layout(set = SCENE_SET, binding = 1) uniform sampler2D between_texture;
layout(set = MATERIAL_SET, binding = 2) uniform sampler2D second_texture;
layout(std140, set = UNIFORM_SET, binding = 1) uniform draw_block
{
	vec4 tint;
};
layout(location = 0) out vec4 color;
void main()
{
	color = vec4(texture(first_texture, vec2(0.5)).r, texture(second_texture, vec2(0.5)).g, texture(between_texture, vec2(0.5)).b, 1.0) * tint;
}
