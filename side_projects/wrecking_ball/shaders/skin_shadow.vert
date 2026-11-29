#version 450
#extension GL_GOOGLE_include_directive : require
// A skinned mesh into the sun's shadow map

#include "skin.glsl"

layout(location = 0) out vec2 out_uv;

void main()
{
	if (!skin_there())
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
	out_uv = in_uv;
	gl_Position = light_view_projection * vec4(skin_world_position(), 1.0);
}
