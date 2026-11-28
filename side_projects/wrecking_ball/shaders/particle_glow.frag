#version 450
// A glowing particle (flame, ember): a soft round spot of light added
// onto what is behind it. color: its light (linear, may be over 1); alpha:
// how strongly it shows

layout(location = 0) in vec2 in_corner;
layout(location = 1) in vec4 in_color;

layout(location = 0) out vec4 out_color;

void main()
{
	float from_middle = dot(in_corner, in_corner);
	float soft = clamp(1.0 - from_middle, 0.0, 1.0);
	vec3 light = in_color.rgb * in_color.a * soft * soft;

	// (added as it is, not taken to sRGB first: a dim one would come out
	// bright, and a thousand of them overlapping white)
	out_color = vec4(light, 1.0);
}
