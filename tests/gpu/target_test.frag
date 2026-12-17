#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
// The block's color times a layer of an array texture's smallest level (the
// mean of its texels), plus a storage buffer's first number in the blue
layout(set = DRAW_SET, binding = 0) uniform sampler2DArray layers_texture;
layout(std430, set = DRAW_SET, binding = 1) readonly buffer number_buffer { float numbers[]; };
layout(std140, set = UNIFORM_SET, binding = 1) uniform draw_block
{
	vec4 color; // a: the layer
};
layout(location = 0) out vec4 result;
void main()
{
	result = vec4(color.rg * textureLod(layers_texture, vec3(0.5, 0.5, color.a), 10.0).rg, numbers[0], 1.0);
}
