// The instance inputs every solid shares (wb_render.c's instance_t) and
// placing a vertex of a unit mesh with them

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec4 in_instance_position;
layout(location = 3) in vec4 in_instance_rotation;   // a quaternion: x, y, z, w
layout(location = 4) in vec4 in_instance_scale;      // w: a taper (the prism's radius at +x over its radius at -x; 1 for the rest)
layout(location = 5) in vec4 in_instance_color;

layout(set = 1, binding = 0) uniform frame_block
{
	mat4 view_projection;
	mat4 light_view_projection;
};

vec3 rotate_by_quaternion(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);
	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

// How much wider than at -x the mesh is at this vertex (a tapered log)
float instance_taper()
{
	return mix(1.0, in_instance_scale.w, 0.5 + 0.5 * in_position.x);
}

vec3 instance_world_position()
{
	vec3 local = in_position * in_instance_scale.xyz;

	local.yz *= instance_taper();
	return in_instance_position.xyz + rotate_by_quaternion(in_instance_rotation, local);
}

vec3 instance_world_normal()
{
	vec3 normal = in_normal / in_instance_scale.xyz;

	// A tapered side leans towards its thin end: its slope along x (the
	// radius' change over the length) into the normal
	if (in_instance_scale.w != 1.0 && abs(in_normal.x) < 0.5)
	{
		float slope = in_instance_scale.y * (in_instance_scale.w - 1.0) / (2.0 * in_instance_scale.x);

		normal = vec3(-slope, in_normal.y, in_normal.z);
	}
	return normalize(rotate_by_quaternion(in_instance_rotation, normal));
}
