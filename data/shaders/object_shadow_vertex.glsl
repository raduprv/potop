// object_shadow.vert's body (object_shadow_packed.vert: with PACKED_VERTICES)

// Shadow map pass for 3D objects: the same placement as object.vert, seen
// from the sun. The texture coordinates go along for the alpha test.

#include "shadow_pass.glsl"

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

layout(location = 0) out vec2 texture_uv;

vec3 rotate(vec4 rotation, vec3 vector)
{
	vec3 twice_cross = 2.0 * cross(rotation.xyz, vector);

	return vector + rotation.w * twice_cross + cross(rotation.xyz, twice_cross);
}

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
	gl_Position = light_view_projection * vec4(instance_placement.xyz + rotate(instance_rotation, model_position) * instance_placement.w, 1.0);
}
