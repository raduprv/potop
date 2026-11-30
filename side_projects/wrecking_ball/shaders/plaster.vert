#version 450
#extension GL_GOOGLE_include_directive : require
// Plaster on a wall (wb_plaster.h): a bit of it, an uneven flake or a
// square, its picture laid over the whole panel by where it is on it.
// The instance's color is no color here: x, y where the bit's middle is on
// its panel (meters across and up), z one over the meters a picture
// covers, w how the flake is turned about the face's out (radians; < 0: a
// square, turned as the panel)

#include "instance.glsl"

layout(location = 0) out vec3 out_world_position;
layout(location = 1) out vec3 out_world_normal;
layout(location = 2) out vec2 out_uv;
layout(location = 3) out vec4 out_light_position;
layout(location = 4) out vec3 out_across;
layout(location = 5) out vec3 out_up;
layout(location = 6) out vec3 out_face;

vec4 multiply_quaternions(vec4 a, vec4 b)
{
	return vec4(a.w * b.xyz + b.w * a.xyz + cross(a.xyz, b.xyz), a.w * b.w - dot(a.xyz, b.xyz));
}

void main()
{
	vec3 world_position = instance_world_position();
	vec3 world_normal = instance_world_normal();
	vec4 panel = in_instance_rotation;
	vec3 from_middle;

	// (a flake is the panel turned a quarter round x, then its own way
	// round y: undone, back to the panel's)
	if (in_instance_color.w >= 0.0)
	{
		float half_turn = 0.5 * in_instance_color.w;
		vec4 undo_spin = vec4(0.0, -sin(half_turn), 0.0, cos(half_turn));
		vec4 undo_quarter = vec4(-0.70710678, 0.0, 0.0, 0.70710678);

		panel = multiply_quaternions(multiply_quaternions(panel, undo_spin), undo_quarter);
	}
	out_across = rotate_by_quaternion(panel, vec3(1.0, 0.0, 0.0));
	out_up = rotate_by_quaternion(panel, vec3(0.0, 1.0, 0.0));
	out_face = rotate_by_quaternion(panel, vec3(0.0, 0.0, 1.0));
	from_middle = world_position - in_instance_position.xyz;
	// (the picture's rows run down: v the other way from up)
	out_uv = vec2(in_instance_color.x + dot(from_middle, out_across), -(in_instance_color.y + dot(from_middle, out_up))) * in_instance_color.z;
	out_world_position = world_position;
	out_world_normal = world_normal;
	out_light_position = light_view_projection * vec4(world_position + world_normal * 0.03, 1.0);
	gl_Position = view_projection * vec4(world_position, 1.0);
}
