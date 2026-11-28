#version 450
// A particle: a square facing the camera, as big as its size each way

layout(location = 0) in vec4 in_position_size;
layout(location = 1) in vec4 in_color;

layout(set = 1, binding = 0) uniform particle_frame
{
	mat4 view_projection;
	vec4 camera_right;
	vec4 camera_up;
};

layout(location = 0) out vec2 out_corner;
layout(location = 1) out vec4 out_color;

const vec2 CORNERS[6] = vec2[](vec2(-1.0, -1.0), vec2(1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, -1.0), vec2(1.0, 1.0), vec2(-1.0, 1.0));

void main()
{
	vec2 corner = CORNERS[gl_VertexIndex];
	vec3 position = in_position_size.xyz + (camera_right.xyz * corner.x + camera_up.xyz * corner.y) * in_position_size.w;

	out_corner = corner;
	out_color = in_color;
	gl_Position = view_projection * vec4(position, 1.0);
}
