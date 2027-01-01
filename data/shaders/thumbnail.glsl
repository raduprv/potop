// The editor's picture of a model (thumbnails.h): the model seen from three
// quarters, somewhat above, with no perspective, its bounding sphere
// filling the picture. A plant's (PLANT, thumbnail_plant.vert): what its
// cards are tinted by too (plant_data).

// The vertices packed: object_model.h's OBJECT_MODEL_PACKED_BYTES
layout(location = 0) in vec3 packed_position;             // -1..1 of its model's box's greatest half side, from the box's middle
layout(location = 1) in vec3 packed_normal;
layout(location = 2) in vec2 packed_uv;                   // 0..1 of its model's uvs' range
layout(location = 3) in vec4 model_tangent;
#ifdef PLANT
layout(location = 4) in vec4 plant_data;                  // plant.vert's
#endif

layout(std140, set = UNIFORM_SET, binding = 0) uniform picture_block
{
	vec4 sphere;                   // the model's bounding sphere: center, radius (model units)
	vec4 unpack_place;             // the packed vertices': the box's middle, its half side
	vec4 unpack_uv;                // ... the uvs' least, their range
};

layout(location = 0) out vec2 texture_uv;
layout(location = 1) out vec3 normal;
layout(location = 2) out float tangent_size;
layout(location = 3) out vec4 card;                       // a plant's plant_data (none: no tip, its own shade the middle)

// From the model towards the eye
const vec3 VIEW_DIRECTION = vec3(0.55, 0.42, 0.72);

void main()
{
	vec3 direction = normalize(VIEW_DIRECTION);
	vec3 right = normalize(cross(vec3(0.0, 1.0, 0.0), direction));
	vec3 up = cross(direction, right);
	vec3 relative = packed_position * unpack_place.w + unpack_place.xyz - sphere.xyz;

	texture_uv = packed_uv * unpack_uv.zw + unpack_uv.xy;
	card = vec4(0.0, 0.0, 0.5, 0.0);
#ifdef PLANT
	card = plant_data;
#endif
	normal = normalize(packed_normal);
	tangent_size = abs(model_tangent.w);
	gl_Position = vec4(dot(relative, right) / sphere.w, dot(relative, up) / sphere.w, 0.5 - 0.5 * dot(relative, direction) / sphere.w, 1.0);
}
