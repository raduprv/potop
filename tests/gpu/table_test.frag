#version 450
#extension GL_GOOGLE_include_directive : require
// (as the objects' shaders compiled for the table: common.glsl declares it
// and the draw's word)
#define MATERIAL_TABLE
#include "common.glsl"
// (no texture bound for the draw: the left half reads the table's texture
// at the draw's word, as a material's are read; the right half the one
// whose slot the block names, the slot changing within the one draw)
layout(std140, set = UNIFORM_SET, binding = 1) uniform draw_block
{
	ivec4 slots; // y: the right half's
};
layout(location = 0) out vec4 color;
void main()
{
	if (gl_FragCoord.x < 4.0)
	{
		color = texture(table_textures[draw_word], vec2(0.5));
	}
	else
	{
		color = texture(table_textures[nonuniformEXT(slots.y)], vec2(0.5));
	}
}
