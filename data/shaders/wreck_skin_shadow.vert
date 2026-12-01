#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// A breakable building's own mesh into a shadow map (wreck_skin.vert, seen
// from the sun); the texture coordinates go along for the foliage's cut
// out (object_shadow.frag)

#include "shadow_pass.glsl"

layout(location = 0) in vec3 model_position;
layout(location = 2) in vec2 model_uv;
layout(location = 3) in uint model_piece;
layout(location = 4) in uint model_partner;

layout(std430, set = TEXTURE_SET, binding = 0) readonly buffer pieces_block
{
	vec4 pieces[];                     // two a piece: position (w: there), turn
};

layout(location = 0) out vec2 texture_uv;

vec3 rotate(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);

	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

void main()
{
	texture_uv = model_uv;
	if (model_piece == 0xfffffffeu)
	{
		gl_Position = light_view_projection * vec4(model_position, 1.0);
		return;
	}
	// (its piece gone, or a cap whose two pieces are still one: no shadow)
	if (pieces[model_piece * 2u].w < 0.5 || (model_partner != 0xffffffffu && pieces[model_partner * 2u].w > 0.5
		&& pieces[model_partner * 2u] == pieces[model_piece * 2u] && pieces[model_partner * 2u + 1u] == pieces[model_piece * 2u + 1u]))
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
	gl_Position = light_view_projection * vec4(pieces[model_piece * 2u].xyz + rotate(pieces[model_piece * 2u + 1u], model_position), 1.0);
}
