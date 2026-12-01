#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// A breakable building's own mesh (side_projects/common/wreck_skin.h: a
// tree's wood and foliage), each vertex riding the piece that holds it: a
// piece's place is its body's (position xyz, w 1 while it is there; then
// its turn), and the vertices are in the building's frame as put up, which
// the bodies carry. Lit by object.frag, as the objects are.

layout(location = 0) in vec3 model_position;
layout(location = 1) in vec3 model_normal;
layout(location = 2) in vec2 model_uv;
layout(location = 3) in uint model_piece;
layout(location = 4) in uint model_partner;   // a cap's other piece (0xffffffff: none)

layout(std430, set = TEXTURE_SET, binding = 0) readonly buffer pieces_block
{
	vec4 pieces[];                     // two a piece: position (w: there), turn
};

layout(location = 0) out vec3 world_position;
layout(location = 1) out vec3 world_normal;
layout(location = 2) out vec2 texture_uv;
layout(location = 3) out vec4 shadow_position;
layout(location = 4) out vec4 near_shadow_position;
layout(location = 5) flat out float fade;
layout(location = 6) out vec4 world_tangent;
layout(location = 7) flat out float level_drops;
layout(location = 8) flat out uvec2 emissive_off;

vec3 rotate(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);

	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

// Its piece is there; and a cap only once its piece and the one on its
// other side have parted (on different bodies, or the other gone)
bool there()
{
	// (a vertex held by nothing: it never moves)
	if (model_piece == 0xfffffffeu)
	{
		return true;
	}
	if (pieces[model_piece * 2u].w < 0.5)
	{
		return false;
	}
	if (model_partner != 0xffffffffu && pieces[model_partner * 2u].w > 0.5 && pieces[model_partner * 2u] == pieces[model_piece * 2u]
		&& pieces[model_partner * 2u + 1u] == pieces[model_piece * 2u + 1u])
	{
		return false;
	}
	return true;
}

void main()
{
	fade = 1.0;
	level_drops = 0.0;
	emissive_off = uvec2(0u);
	texture_uv = model_uv;
	world_tangent = vec4(0.0, 0.0, 0.0, 1.0);
	if (!there())
	{
		// (its piece is gone: out of sight)
		world_position = vec3(0.0);
		world_normal = vec3(0.0, 1.0, 0.0);
		shadow_position = vec4(0.0);
		near_shadow_position = vec4(0.0);
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
	if (model_piece == 0xfffffffeu)
	{
		world_position = model_position;
		world_normal = normalize(model_normal);
	}
	else
	{
		world_position = pieces[model_piece * 2u].xyz + rotate(pieces[model_piece * 2u + 1u], model_position);
		world_normal = normalize(rotate(pieces[model_piece * 2u + 1u], model_normal));
	}
	shadow_position = light_view_projection * vec4(world_position + world_normal * 0.05, 1.0);
	near_shadow_position = near_light_view_projection * vec4(world_position + world_normal * 0.05, 1.0);
	gl_Position = world_to_clip(world_position);
}
