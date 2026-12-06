#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// What the breakable buildings wear and shed (wreck_looks.h): plaster bits,
// roof tiles, the fragments lying about. Unit meshes (side_projects/common's
// fragment shapes) scaled by each instance's half sizes, turned and placed;
// lit by object.frag, as the objects are.
//
// Their pictures go on flat, over the face the instance's own y looks out
// of, by where it is on them (the instance's placing): x, y the middle's
// place on the pictures (meters), z one over the meters they cover, w how
// they are laid: >= 0 a flake's (the panel turned a quarter round x, then
// w radians round its y: undone, the panel's own axes), < 0 a plaster
// square's (the instance turned as its panel). The normal map only on the
// face that looks out (its sides and back flat: no tangent).
//
// Each is drawn between where it was before the last physics step and
// where it is now (the same, for one that did not move in it), as far
// between as the objects' bodies are: looks_blend.

layout(location = 0) in vec3 model_position;
layout(location = 1) in vec3 model_normal;
layout(location = 3) in vec4 instance_position;          // x, y, z (w unused)
layout(location = 4) in vec4 instance_rotation;          // quaternion (x, y, z, w)
layout(location = 5) in vec4 instance_scale;             // half sizes (w unused)
layout(location = 6) in vec4 instance_placing;           // see above
layout(location = 7) in vec4 instance_previous_position; // a step before: x, y, z (w unused)
layout(location = 8) in vec4 instance_previous_rotation; //   and its quaternion

layout(std140, set = UNIFORM_SET, binding = 1) uniform looks_block
{
	vec4 looks_blend;                                    // x: 0 where they were a step before, 1 where they are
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

vec4 multiply_quaternions(vec4 a, vec4 b)
{
	return vec4(a.w * b.xyz + b.w * a.xyz + cross(a.xyz, b.xyz), a.w * b.w - dot(a.xyz, b.xyz));
}

void main()
{
	vec3 local = model_position * instance_scale.xyz;
	// (between the step before and now; the turn the shorter way round)
	vec3 place = mix(instance_previous_position.xyz, instance_position.xyz, looks_blend.x);
	vec4 turn_before = dot(instance_previous_rotation, instance_rotation) < 0.0 ? -instance_previous_rotation : instance_previous_rotation;
	vec4 turn = normalize(mix(turn_before, instance_rotation, looks_blend.x));
	vec4 panel = turn;
	vec3 across;
	vec3 up;
	vec3 face;
	vec3 from_middle;

	world_position = place + rotate(turn, local);
	world_normal = normalize(rotate(turn, model_normal / instance_scale.xyz));
	// (a flake: undone back to its panel's axes)
	if (instance_placing.w >= 0.0)
	{
		float half_turn = 0.5 * instance_placing.w;
		vec4 undo_spin = vec4(0.0, -sin(half_turn), 0.0, cos(half_turn));
		vec4 undo_quarter = vec4(-0.70710678, 0.0, 0.0, 0.70710678);

		panel = multiply_quaternions(multiply_quaternions(panel, undo_spin), undo_quarter);
	}
	across = rotate(panel, vec3(1.0, 0.0, 0.0));
	up = rotate(panel, vec3(0.0, 1.0, 0.0));
	face = rotate(panel, vec3(0.0, 0.0, 1.0));
	from_middle = world_position - place;
	// (the pictures' rows run down: v the other way from up)
	texture_uv = vec2(instance_placing.x + dot(from_middle, across), -(instance_placing.y + dot(from_middle, up))) * instance_placing.z;
	// (along u: across; the bitangent, normal cross tangent, is up)
	world_tangent = dot(world_normal, face) > 0.5 ? vec4(across, 1.0) : vec4(0.0, 0.0, 0.0, 1.0);
	fade = 1.0;
	level_drops = 0.0;
	emissive_off = uvec2(0u);
	shadow_position = light_view_projection * vec4(world_position + world_normal * 0.05, 1.0);
	near_shadow_position = near_light_view_projection * vec4(world_position + world_normal * 0.05, 1.0);
	gl_Position = world_to_clip(world_position);
}
