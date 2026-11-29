#version 450
#extension GL_GOOGLE_include_directive : require
// A skinned mesh (a tree's wood and foliage riding its pieces), lit: see
// skin.frag

#include "skin.glsl"

layout(location = 0) out vec3 out_world_position;
layout(location = 1) out vec3 out_world_normal;
layout(location = 2) out vec2 out_uv;
layout(location = 3) out vec4 out_light_position;

void main()
{
	vec3 world_position;
	vec3 world_normal;

	if (!skin_there())
	{
		// (its piece is gone: out of sight)
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
	world_position = skin_world_position();
	world_normal = skin_world_normal();
	out_world_position = world_position;
	out_world_normal = world_normal;
	out_uv = in_uv;
	out_light_position = light_view_projection * vec4(world_position + world_normal * 0.03, 1.0);
	gl_Position = view_projection * vec4(world_position, 1.0);
}
