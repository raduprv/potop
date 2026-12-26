#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// The shade under a scattered stone: what is there times this

layout(location = 0) in float dark;

layout(location = 0) out vec4 fragment_color;

void main()
{
	fragment_color = vec4(vec3(1.0 - dark), 1.0);
}
