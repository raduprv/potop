#version 450
#extension GL_GOOGLE_include_directive : require
#define MATERIAL_TABLE
#include "common.glsl"
// (no texture bound and nothing pushed for the draw: the table's texture
// whose slot the draw's record names, the draw changing within the call)
layout(location = 0) out vec4 color;
void main()
{
	color = texture(table_textures[nonuniformEXT(material_first_slot)], vec2(0.5));
}
