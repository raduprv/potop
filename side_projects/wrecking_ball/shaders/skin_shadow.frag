#version 450
// Depth only, where the picture is not clear

layout(location = 0) in vec2 in_uv;

layout(set = 2, binding = 0) uniform sampler2D picture;

void main()
{
	if (texture(picture, in_uv).a < 0.5)
	{
		discard;
	}
}
