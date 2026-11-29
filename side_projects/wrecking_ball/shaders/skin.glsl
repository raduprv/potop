// A skinned mesh's inputs (wb_render.h's wb_skin_vertex_t) and placing a
// vertex with the piece holding it: each piece's place is its body's
// (position xyz, w 1 while it is there; then its turn, a quaternion), and
// the vertices are in the building's own frame, which a body carries

layout(location = 0) in vec3 in_position;
layout(location = 1) in vec3 in_normal;
layout(location = 2) in vec2 in_uv;
layout(location = 3) in uint in_piece;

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

bool skin_there()
{
	return pieces[in_piece * 2u].w > 0.5;
}

vec3 skin_world_position()
{
	return pieces[in_piece * 2u].xyz + skin_rotate(pieces[in_piece * 2u + 1u], in_position);
}

vec3 skin_world_normal()
{
	return normalize(skin_rotate(pieces[in_piece * 2u + 1u], in_normal));
}
