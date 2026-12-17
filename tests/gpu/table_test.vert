#version 450
#extension GL_GOOGLE_include_directive : require
// (as the objects' shaders compiled for the table: common.glsl declares
// it, the draws' records and the draw's number)
#define MATERIAL_TABLE
#include "common.glsl"
// (a quad over half the target, from the vertex's number: the call's first
// draw over the left half, its second over the right)
void main()
{
	const vec2 corners[6] = vec2[6](vec2(0.0, 0.0), vec2(1.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 0.0), vec2(1.0, 1.0), vec2(0.0, 1.0));
	vec2 corner = corners[gl_VertexIndex];

	pass_draw_number();
	gl_Position = vec4(corner.x - 1.0 + float(gl_DrawIDARB), corner.y * 2.0 - 1.0, 0.0, 1.0);
}
