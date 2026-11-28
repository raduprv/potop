#version 450
// The interface: its texture tinted (colors as they show, not lit)

layout(location = 0) in vec2 in_coordinates;
layout(location = 1) in vec4 in_color;

layout(location = 0) out vec4 out_color;

layout(set = 2, binding = 0) uniform sampler2D atlas;

void main()
{
	out_color = texture(atlas, in_coordinates) * in_color;
}
