#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// The occlusion culling's boxes in the world (occlusion_boxes.vert): a
// line's color.

layout(location = 0) in vec4 line_color;
layout(location = 0) out vec4 color_out;

void main()
{
	color_out = line_color;
}
