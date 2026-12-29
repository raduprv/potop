#version 450
#extension GL_GOOGLE_include_directive : require
// Plaster on a wall (wb_plaster.h): a bit of it, an uneven flake or a
// square, its picture laid over the whole panel by where it is on it.
// The instance's color is no color here: x, y where the bit's middle is on
// its panel (meters across and up), z one over the meters a picture
// covers, w how the flake is turned about the face's out (radians; < 0: a
// square, turned as the panel; below -1.5: a solid, its pictures on each of
// its faces, as its own)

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

// The axis x, y or z (0, 1, 2), and a vector's part along one. (Not
// vector[axis], an index worked out in the shader into a vector: suspected
// of the wrong textures on an older tablet, an Adreno 640)
vec3 unit_axis(int axis)
{
	return vec3(axis == 0 ? 1.0 : 0.0, axis == 1 ? 1.0 : 0.0, axis == 2 ? 1.0 : 0.0);
}

float part_along(vec3 vector, int axis)
{
	return axis == 0 ? vector.x : (axis == 1 ? vector.y : vector.z);
}

void main()
{
	vec3 world_position = instance_world_position();
	vec3 world_normal = instance_world_normal();
	vec4 panel = in_instance_rotation;
	vec3 from_middle;

	// (w at or below -10: the wreck atlas (engine/wreck_mesh.h), its column
	// -10 - w: each face down its column with its longer side along it, x
	// how far across the room it leaves in the column (or squeezed in, a
	// face wider than it), y down (meters), as the game's meshes)
	if (in_instance_color.w < -9.5)
	{
		const float columns = 8.0;
		const float column_meters = 0.5;
		const float atlas_meters = 1.0;
		const float margin = 0.008;
		float column = floor(-in_instance_color.w - 10.0 + 0.5);
		vec3 local = rotate_by_quaternion(vec4(-in_instance_rotation.xyz, in_instance_rotation.w), world_position - in_instance_position.xyz);
		vec3 half_size = max(in_instance_scale.xyz, vec3(1e-4));
		vec3 facing = abs(in_normal);
		int face = facing.x > facing.y ? (facing.x > facing.z ? 0 : 2) : (facing.y > facing.z ? 1 : 2);
		int first = face == 0 ? 1 : 0;
		int second = face == 2 ? 1 : 2;
		int along = part_along(half_size, first) >= part_along(half_size, second) ? first : second;
		int other = along == first ? second : first;
		vec3 along_axis = unit_axis(along);
		vec3 other_axis = unit_axis(other);
		float room = column_meters - 2.0 * margin;
		float width = 2.0 * part_along(half_size, other);
		float across = part_along(local, other) + part_along(half_size, other);
		float in_column = width <= room ? margin + in_instance_color.x * (room - width) + across : margin + across * room / width;

		out_across = rotate_by_quaternion(in_instance_rotation, other_axis);
		out_up = rotate_by_quaternion(in_instance_rotation, along_axis);
		out_uv = vec2((column * column_meters + in_column) / (columns * column_meters), (in_instance_color.y - part_along(local, along)) / atlas_meters);
		out_face = world_normal;
		out_world_position = world_position;
		out_world_normal = world_normal;
		out_light_position = light_view_projection * vec4(world_position + world_normal * 0.03, 1.0);
		gl_Position = view_projection * vec4(world_position, 1.0);
		return;
	}
	// (w below -3.5: a box with a cell of the details atlas, x y its top
	// left corner, z its width, its height twice that: the cell over each
	// broad face (seen from outside, its top up the box's own y, or its
	// longer side if it is thinnest along y), a sliver of the cell's edge
	// on the narrow faces)
	if (in_instance_color.w < -3.5)
	{
		vec3 local = rotate_by_quaternion(vec4(-in_instance_rotation.xyz, in_instance_rotation.w), world_position - in_instance_position.xyz);
		vec3 half_size = max(in_instance_scale.xyz, vec3(1e-4));
		vec3 facing = abs(in_normal);
		int face = facing.x > facing.y ? (facing.x > facing.z ? 0 : 2) : (facing.y > facing.z ? 1 : 2);
		int thinnest = half_size.x < half_size.y ? (half_size.x < half_size.z ? 0 : 2) : (half_size.y < half_size.z ? 1 : 2);
		int up = thinnest != 1 ? 1 : (half_size.x >= half_size.z ? 0 : 2);
		int across = 3 - thinnest - up;
		vec3 across_axis = unit_axis(across);
		vec3 up_axis = unit_axis(up);
		vec3 out_axis = unit_axis(thinnest) * (part_along(in_normal, thinnest) < 0.0 ? -1.0 : 1.0);
		vec2 cell_size = vec2(in_instance_color.z, 2.0 * in_instance_color.z);
		float down = 0.5 - 0.5 * part_along(local, up) / part_along(half_size, up);
		float side;

		// (seen from outside each broad face, across runs to the right)
		if (dot(cross(across_axis, up_axis), out_axis) < 0.0)
		{
			across_axis = -across_axis;
		}
		side = 0.5 + 0.5 * dot(local, across_axis) / part_along(half_size, across);
		if (face != thinnest)
		{
			side = 0.015;
			down = face == up ? 0.5 + 0.5 * part_along(local, across) / part_along(half_size, across) : down;
		}
		out_across = rotate_by_quaternion(in_instance_rotation, across_axis);
		out_up = rotate_by_quaternion(in_instance_rotation, up_axis);
		out_uv = in_instance_color.xy + vec2(side, down) * cell_size;
		out_face = world_normal;
		out_world_position = world_position;
		out_world_normal = world_normal;
		out_light_position = light_view_projection * vec4(world_position + world_normal * 0.03, 1.0);
		gl_Position = view_projection * vec4(world_position, 1.0);
		return;
	}
	// (w below -1.5: a solid's own pictures, laid on each face along its two
	// axes there, the longer one down them: a board's or a log's grain along
	// it)
	if (in_instance_color.w < -1.5)
	{
		vec3 local = rotate_by_quaternion(vec4(-in_instance_rotation.xyz, in_instance_rotation.w), world_position - in_instance_position.xyz);
		vec3 facing = abs(in_normal);
		int face = facing.x > facing.y ? (facing.x > facing.z ? 0 : 2) : (facing.y > facing.z ? 1 : 2);
		int first = face == 0 ? 1 : 0;
		int second = face == 2 ? 1 : 2;
		int along = part_along(in_instance_scale.xyz, first) >= part_along(in_instance_scale.xyz, second) ? first : second;
		int other = along == first ? second : first;
		vec3 along_axis = unit_axis(along);
		vec3 other_axis = unit_axis(other);

		// (w -2: pictures with their grain down them, the longer axis along
		// v; w -3: their grain across them, along u)
		if (in_instance_color.w > -2.5)
		{
			out_across = rotate_by_quaternion(in_instance_rotation, other_axis);
			out_up = rotate_by_quaternion(in_instance_rotation, along_axis);
			out_uv = vec2(in_instance_color.x + part_along(local, other), -(in_instance_color.y + part_along(local, along))) * in_instance_color.z;
		}
		else
		{
			out_across = rotate_by_quaternion(in_instance_rotation, along_axis);
			out_up = rotate_by_quaternion(in_instance_rotation, other_axis);
			out_uv = vec2(in_instance_color.x + part_along(local, along), -(in_instance_color.y + part_along(local, other))) * in_instance_color.z;
		}
		out_face = world_normal;
		out_world_position = world_position;
		out_world_normal = world_normal;
		out_light_position = light_view_projection * vec4(world_position + world_normal * 0.03, 1.0);
		gl_Position = view_projection * vec4(world_position, 1.0);
		return;
	}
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
