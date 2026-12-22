// Bakes one picture of an impostor's grid (see impostor.glsl): the model,
// seen from the picture's direction with no perspective, its bounding
// sphere filling the picture's cell (the viewport). Depth: 0 at the near
// side of the sphere, 1 at the far side. A plant's (PLANT_BAKE,
// impostor_bake_plant.vert): its foliage's pictures as plant.vert takes
// them for the month (its month cells), and what plant.frag needs to tint
// its cards (plant_data).

// (PACKED_BAKE, impostor_bake_packed.vert and impostor_bake_plant_packed.vert:
// the vertices packed, object_model.h's OBJECT_MODEL_PACKED_BYTES, unpacked
// by the model's unpack_place and unpack_uv in the block)
#ifdef PACKED_BAKE
layout(location = 0) in vec3 packed_position;             // -1..1 of its model's box's greatest half side, from the box's middle
layout(location = 1) in vec3 packed_normal;
layout(location = 2) in vec2 packed_uv;                   // 0..1 of its model's uvs' range
vec3 model_position;
vec3 model_normal;
vec2 model_uv;
#else
layout(location = 0) in vec3 model_position;
layout(location = 1) in vec3 model_normal;
layout(location = 2) in vec2 model_uv;
#endif
layout(location = 3) in vec4 model_tangent;
#ifdef PLANT_BAKE
layout(location = 4) in vec4 plant_data;                  // plant.vert's
#endif

layout(std140, set = UNIFORM_SET, binding = 0) uniform bake_block
{
	ivec4 frame;                   // xy: the picture in the grid; z: 1 a plant's (impostor.glsl's plant pictures), 2 the editor's picture; w: its month cells (plant.glsl)
	vec4 sphere;                   // the model's bounding sphere: center, radius (model units)
	vec4 unpack_place;             // the packed vertices' (PACKED_BAKE): the box's middle, its half side
	vec4 unpack_uv;                // ... the uvs' least, their range
#ifdef PLANT_BAKE
	vec4 season;                   // the material's (plant.glsl's), for the month baked
	vec4 month_offsets[PLANT_MONTH_CELLS];
#endif
};

layout(location = 0) out vec2 texture_uv;
layout(location = 1) out vec3 normal;
layout(location = 2) out float tangent_size;
layout(location = 3) out vec4 card;                       // a plant's plant_data (none: no tip, its own shade the middle)
layout(location = 4) out float turned;                    // how far its card has turned to its autumn color (plant.glsl)

void main()
{
	vec3 direction = frame.z == 2 ? normalize(IMPOSTOR_THUMBNAIL_DIRECTION)
		: (frame.z != 0 ? impostor_plant_direction(frame.xy) : impostor_frame_direction(frame.xy));
	vec3 right;
	vec3 up;
#ifdef PACKED_BAKE
	model_position = packed_position * unpack_place.w + unpack_place.xyz;
	model_normal = normalize(packed_normal);
	model_uv = packed_uv * unpack_uv.zw + unpack_uv.xy;
#endif
	vec3 relative = model_position - sphere.xyz;

	impostor_basis(direction, right, up);
	texture_uv = model_uv;
	card = vec4(0.0, 0.0, 0.5, 0.0);
	turned = 0.0;
#ifdef PLANT_BAKE
	// (the months and the autumn taken out: its pictures as they are, no
	// card turned or fallen)
	card = plant_data;
#endif
	normal = model_normal;
	tangent_size = abs(model_tangent.w);
	gl_Position = vec4(dot(relative, right) / sphere.w, dot(relative, up) / sphere.w, 0.5 - 0.5 * dot(relative, direction) / sphere.w, 1.0);
}
