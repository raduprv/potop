#version 450

// tools/vulkan_stutter.c: work for the GPU and nothing else, as many turns
// of a loop for each pixel as the program asks (it sets them so that a
// frame takes the time it wants)

layout(push_constant) uniform constants_t
{
	int turns;
	float seconds;
} constants;

layout(location = 0) out vec4 color;

void main()
{
	vec2 place = gl_FragCoord.xy * 0.001;
	float sum = 0.0;

	for (int turn = 0; turn < constants.turns; turn++)
	{
		place = fract(place * 1.37 + vec2(sin(place.y * 9.1 + constants.seconds), cos(place.x * 7.3)) * 0.11 + 0.17);
		sum += place.x * place.y;
	}
	sum /= float(max(constants.turns, 1));
	color = vec4(sum * 2.0, place.x * 0.5, place.y * 0.5, 1.0);
}
