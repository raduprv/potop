#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_nonuniform_qualifier : require
#include "common.glsl"
// (no texture bound for the draw: each half of the target reads the
// table's texture whose slot the block names, the slot changing within the
// one draw)
layout(set = TABLE_SET, binding = 0) uniform sampler2D table_textures[];
layout(std140, set = UNIFORM_SET, binding = 1) uniform draw_block
{
	ivec4 slots; // x: the left half's, y: the right half's
};
layout(location = 0) out vec4 color;
void main()
{
	int slot = gl_FragCoord.x < 4.0 ? slots.x : slots.y;

	color = texture(table_textures[nonuniformEXT(slot)], vec2(0.5));
}
