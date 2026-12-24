#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// An actor's fur: its skin and the shells over it, an instance each, the
// outermost first (what is under is then hidden by what is drawn), the skin
// last. The hairs lean over as they are combed, the more the higher up.
// Drawn with object.frag compiled with FUR.

layout(location = 0) in vec3 model_position;
layout(location = 1) in vec3 model_normal;
layout(location = 2) in vec2 model_uv;
layout(location = 5) in vec4 model_fur;                  // xyz: the way it is combed, as long as it leans (0..1); w: its length (m; below 0: bare and shiny, so much)
#include "actor_skinning.glsl"

layout(location = 0) out vec3 world_position;
layout(location = 1) out vec3 world_normal;
layout(location = 2) out vec2 texture_uv;
layout(location = 3) out vec4 shadow_position;
layout(location = 4) out vec4 near_shadow_position;
layout(location = 5) flat out float fade;
layout(location = 6) out vec4 world_tangent;        // along the hair
layout(location = 8) flat out uvec2 emissive_off;
layout(location = 9) out vec3 fur_root;             // the skin's point under it, as the model stands (the hairs stay on it)
layout(location = 10) out vec3 fur_normal;
layout(location = 11) out vec3 fur_layer;           // x: how high up the hairs (0 the skin, 1 the tips), y: their length (m), z: how much of the fur is drawn (0 far off: the skin alone)

void main()
{
	vec4 row_0;
	vec4 row_1;
	vec4 row_2;
	// (actor_highlight.y: the shells, .z: how much of their height)
	float shells = actor_highlight.y;
	// (the skin's exactly 0: a number divided by itself is not always 1 here,
	// and the skin, taken for the lowest shell, had holes between the hairs)
	float height = shells > 0.5 && gl_InstanceIndex < int(shells + 0.5) ? 1.0 - float(gl_InstanceIndex) / shells : 0.0;
	float length_here = max(model_fur.w, 0.0) * actor_highlight.z;
	float lean = min(length(model_fur.xyz), 0.98);

	skinning_rows(row_0, row_1, row_2);
	vec3 posed_normal = normalize(skin_direction(row_0, row_1, row_2, model_normal));
	vec3 combed = skin_direction(row_0, row_1, row_2, model_fur.xyz);
	// (bent over: up first, then along)
	vec3 up_part = posed_normal * sqrt(1.0 - lean * lean) * height;
	vec3 along_part = combed * height * sqrt(height);
	vec3 posed = skin_point(row_0, row_1, row_2, model_position) + (up_part + along_part) * length_here;
	vec3 turned_normal = rotate(actor_rotation, posed_normal);

	world_position = actor_placement.xyz + rotate(actor_rotation, posed) * actor_placement.w;
	// The wind in it: the tips alone, in waves over it
	world_position.xz += scene_wind.xy * scene_wind.z * length_here * actor_placement.w * height * height
		* (0.22 + 0.22 * sin(scene_wind.w * 7.0 + dot(world_position, vec3(19.0, 11.0, 23.0))));
	world_normal = turned_normal;
	world_tangent = vec4(rotate(actor_rotation, posed_normal * sqrt(1.0 - lean * lean) + combed * 1.5 * sqrt(height)), 1.0);
	texture_uv = model_uv;
	fur_root = model_position;
	fur_normal = model_normal;
	fur_layer = vec3(height, model_fur.w, shells > 0.5 ? actor_highlight.z : 0.0);
	fade = actor_highlight.x > 0.5 ? 3.0 : 1.0;
	emissive_off = uvec2(0u);
	shadow_position = light_view_projection * vec4(world_position + turned_normal * 0.05, 1.0);
	near_shadow_position = near_light_view_projection * vec4(world_position + turned_normal * 0.05, 1.0);
	gl_Position = world_to_clip(world_position);
	// (bare skin's shells are let go of pixel by pixel, object.frag: a corner
	// of a triangle put out of the way here drew the others' out after it)
}
