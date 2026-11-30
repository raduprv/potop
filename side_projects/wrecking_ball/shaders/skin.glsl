// A skinned mesh's inputs (wb_render.h's wb_skin_vertex_t) and placing a
// vertex with the piece holding it: each piece's place is its body's
// (position xyz, w 1 while it is there; then its turn, a quaternion), and
// the vertices are in the building's own frame, which a body carries

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in uint in_piece;
layout(location = 4) in uint in_partner;     // a cap's other piece (0xffffffff: none)

layout(std430, set = 0, binding = 0) readonly buffer pieces_block
{
	vec4 pieces[];                     // two a piece: position (w: there), turn
};

layout(set = 1, binding = 0) uniform frame_block
{
	mat4 view_projection;
	mat4 light_view_projection;
};

vec3 skin_rotate(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);
	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

// Its piece is there; and a cap only once its piece and the one on its
// other side have parted (on different bodies, or the other gone)
bool skin_there()
{
	// (a vertex held by nothing: it never moves)
	if (in_piece == 0xfffffffeu)
	{
		return true;
	}
	if (pieces[in_piece * 2u].w < 0.5)
	{
		return false;
	}
	if (in_partner != 0xffffffffu && pieces[in_partner * 2u].w > 0.5 && pieces[in_partner * 2u] == pieces[in_piece * 2u]
		&& pieces[in_partner * 2u + 1u] == pieces[in_piece * 2u + 1u])
	{
		return false;
	}
	return true;
}

vec3 skin_world_position()
{
	if (in_piece == 0xfffffffeu)
	{
		return in_position;
	}
	return pieces[in_piece * 2u].xyz + skin_rotate(pieces[in_piece * 2u + 1u], in_position);
}

vec3 skin_world_normal()
{
	if (in_piece == 0xfffffffeu)
	{
		return normalize(in_normal);
	}
	return normalize(skin_rotate(pieces[in_piece * 2u + 1u], in_normal));
}
