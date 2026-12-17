#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// One triangle over the whole target, or over its lower left half (the
// block's x: 1), at the block's depth
layout(std140, set = UNIFORM_SET, binding = 1) uniform draw_block
{
	vec4 shape; // x: 1 for the half, y: the depth
};
void main()
{
	vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
	vec2 position = shape.x > 0.5 ? corner - 1.0 : corner * 2.0 - 1.0;

	gl_Position = vec4(position, shape.y, 1.0);
}
