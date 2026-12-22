// plant_shadow.vert's body (and wreck_plant_shadow.vert's, with WRECK_SKIN): see below

#include "common.glsl"

// Shadow map pass for the plants (plant.vert): object_shadow.vert's (no
// seasons: plant_vertex.glsl; the snow baked into the model casts none).
// WRECK_SKIN (wreck_plant_shadow.vert): a
// breakable tree's own mesh while it stands, as plant_vertex.glsl's.

#include "shadow_pass.glsl"
#include "plant.glsl"

// (PACKED_VERTICES: the vertices packed, object_model.h's
// OBJECT_MODEL_PACKED_BYTES; what unpacks them is the model's, in the
// draw's record: with the texture table alone)
#if defined(PACKED_VERTICES) && defined(MATERIAL_TABLE)
layout(location = 0) in vec3 packed_position;            // -1..1 of its model's box's greatest half side, from the box's middle
layout(location = 2) in vec2 packed_uv;                  // 0..1 of its model's uvs' range
vec3 model_position;
vec2 model_uv;
#else
layout(location = 0) in vec3 model_position;
layout(location = 2) in vec2 model_uv;
#endif
layout(location = 3) in vec4 instance_placement;         // x, y, z of the origin, size
layout(location = 4) in vec4 instance_rotation;          // quaternion (x, y, z, w)
layout(location = 7) in vec4 plant_data;
#ifdef WRECK_SKIN
layout(location = 9) in uint model_piece;                // plant_vertex.glsl's
layout(location = 10) in uint model_partner;

layout(std430, set = TEXTURE_SET, binding = 0) readonly buffer pieces_block
{
	vec4 pieces[];                 // two a piece: position (w: there), turn
};
#endif


layout(location = 0) out vec2 texture_uv;

vec3 rotate(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);

	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

#ifdef WRECK_SKIN
// plant_vertex.glsl's
bool there()
{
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
#endif

void main()
{
	pass_draw_number();
#if defined(PACKED_VERTICES) && defined(MATERIAL_TABLE)
	{
		vec4 unpack_place = draw_record_vec4(32u);
		vec4 unpack_uv = draw_record_vec4(36u);

		model_position = packed_position * unpack_place.w + unpack_place.xyz;
		model_uv = packed_uv * unpack_uv.zw + unpack_uv.xy;
	}
#endif
	texture_uv = model_uv;
#ifdef WRECK_SKIN
	bool gone = !there();
#else
	bool gone = false;
#endif
	// (its piece gone)
	if (gone)
	{
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
#ifdef WRECK_SKIN
	vec3 position = rotate(vec4(-instance_rotation.xyz, instance_rotation.w), model_position) / max(instance_placement.w, 1e-4);
	vec4 piece_place = model_piece == 0xfffffffeu ? vec4(0.0) : pieces[model_piece * 2u];
	vec4 piece_turn = model_piece == 0xfffffffeu ? vec4(0.0, 0.0, 0.0, 1.0) : pieces[model_piece * 2u + 1u];

	gl_Position = light_view_projection * vec4(piece_place.xyz + rotate(piece_turn, rotate(instance_rotation, position) * instance_placement.w), 1.0);
#else
	gl_Position = light_view_projection * vec4(instance_placement.xyz + rotate(instance_rotation, model_position) * instance_placement.w, 1.0);
#endif
}
