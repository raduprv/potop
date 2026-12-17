#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
layout(location = 0) in vec2 position;
layout(std140, set = UNIFORM_SET, binding = 1) uniform draw_block
{
	vec4 shift; // xy: added to the position
};
void main()
{
	gl_Position = vec4(position + shift.xy, 0.0, 1.0);
}
