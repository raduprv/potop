#version 450
// The interface's quads, given in the picture's pixels

layout(location = 0) in vec2 in_position;
layout(location = 1) in vec2 in_coordinates;
layout(location = 2) in vec4 in_color;

layout(set = 1, binding = 0) uniform screen_block
{
	vec4 pixel_to_clip;                // x, y: 2 / the picture's size
};

layout(location = 0) out vec2 out_coordinates;
layout(location = 1) out vec4 out_color;

void main()
{
	out_coordinates = in_coordinates;
	out_color = in_color;
	gl_Position = vec4(in_position.x * pixel_to_clip.x - 1.0, 1.0 - in_position.y * pixel_to_clip.y, 0.0, 1.0);
}
