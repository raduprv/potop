#version 450
// A smoke particle: a soft round puff laid over what is behind it, lit by
// the sky and a little by the sun

layout(location = 0) in vec2 in_corner;
layout(location = 1) in vec4 in_color;

layout(location = 0) out vec4 out_color;

layout(set = 3, binding = 0) uniform light_block
{
	vec4 sun_direction;
	vec4 sun_color;
	vec4 sky_color;
	vec4 ground_color;
};

void main()
{
	float from_middle = dot(in_corner, in_corner);
	float soft = clamp(1.0 - from_middle, 0.0, 1.0);
	vec3 color = in_color.rgb * (sky_color.rgb * 0.9 + sun_color.rgb * 0.25);

	color = color / (1.0 + color * 0.25);
	out_color = vec4(pow(clamp(color, 0.0, 1.0), vec3(1.0 / 2.2)), in_color.a * soft * soft);
}
