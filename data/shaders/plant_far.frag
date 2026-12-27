#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .table.shadows variant: the local lights cast
// shadows by rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif

// A plant's far foliage and wood (plant_far_packed.vert), lit as
// plant_body.glsl lights the near ones, of what shows from there: no
// texture of its own (its colour comes with its vertices), nothing cut
// out, no water about it, no moss a pixel, no near shadow map. What the
// near one's light does is done here too, the same, or a tree would change
// as it comes to its next level: a change to the one's goes in the other's

#include "common.glsl"
#include "scene.glsl"
#include "plant_parts.glsl"
#include "shadows.glsl"
layout(set = TEXTURE_SET, binding = 2) uniform sampler2D variation_texture;
layout(set = TEXTURE_SET, binding = 4) uniform sampler2D cloud_shadow_texture;  // the volumetric clouds' shadows (clouds.glsl)
#define CLOUD_SHADOW_TEXTURE
#include "underwater.glsl"

layout(std140, set = UNIFORM_SET, binding = 1) uniform plant_material_block
{
	vec4 highlight_parameters;            // the highlight's color (sRGB 0..1), time (seconds, for the pulse)
};
#define CLOUDS_EXPLICIT_LOD
#include "clouds.glsl"
#define GROUND_BINDING 8
#include "ground_water.glsl"
#define LIGHT_BINDING 12
#define LOCAL_LIGHT_NO_INDOOR
// (as plant_body.glsl's)
#define LIGHT_SHADOW_START_METERS 0.25
#include "lights.glsl"

layout(location = 0) centroid in vec3 world_position;
layout(location = 1) centroid in vec3 world_normal;
layout(location = 3) centroid in vec4 shadow_position;
layout(location = 5) flat in float fade;
layout(location = 6) centroid in vec4 far_color;       // its colour (linear); w: how much of it is green tissue (leaf_tissue: 0 for wood)
layout(location = 8) flat in float leaf;               // 1 a leaf, 0 wood
layout(location = 11) centroid in float haze;
layout(location = 12) centroid in float crown_sun;     // the sun its own crown leaves it
layout(location = 13) centroid in float crown_shade;   // how dark it is there in the crown (1: not at all)
layout(location = 10) centroid in float sky_light;     // the sky seen

layout(location = 0) out vec4 fragment_color;
#include "scene_depth.glsl"

layout(early_fragment_tests) in;

void main()
{
	scene_depth_write();
	float own_fade = fade - DRY_FADE * floor(fade / DRY_FADE);
	bool in_mirror = temporal_jitter.w > 0.5;
	vec3 normal = normalize(world_normal);
	vec3 towards_eye = normalize(eye_position - world_position);
	vec3 albedo = far_color.rgb;
	float tissue = far_color.w;
	float facing_sun = dot(normal, sun_direction);
	// (a leaf turned from the sun still lets some of it through; wood, of no
	// tissue, none)
	float diffuse = mix(max(facing_sun, 0.0), max(facing_sun * 0.6 + 0.4, 0.0), tissue);
	float through = 0.0;

	if (tissue > 0.0 && !plant_part_off(PLANT_PART_LEAF_THROUGH))
	{
		float against_sun = dot(-towards_eye, sun_direction);

		through = leaf_light.x * max(-facing_sun, 0.0) * tissue;
		if (against_sun > 0.0)
		{
			through += pow(against_sun, leaf_light.y) * leaf_light.z * tissue;
		}
	}
	// Wet in the rain: darker (and shinier, below)
	float wet = weather.y * (0.35 + 0.65 * clamp(normal.y, 0.0, 1.0));

	albedo *= 1.0 - 0.3 * wet;
	// The sun: the clouds' shadow, then the far shadow map's
	float shadowed = diffuse + through + wet > 0.0 ? 1.0 : 0.0;

	if (shadowed > 0.0 && !plant_part_off(PLANT_PART_CLOUDS))
	{
		shadowed = cloud_light(world_position, sun_direction);
	}
	if (shadowed > 0.01 && !plant_part_off(PLANT_PART_SHADOWS))
	{
		// (a shadow takes 70% of a leaf's sun, not all)
		shadowed *= mix(1.0, sun_visibility_far_taps(shadow_position, in_mirror || shadow_quick.x > 0.5), leaf > 0.5 ? 0.7 : 1.0);
	}
	shadowed *= crown_sun;

	vec3 around = vec3(0.0);

	if (!plant_part_off(PLANT_PART_SURROUNDINGS))
	{
		around = mix(ground_bounce_color(1.0), sky_color, normal.y * 0.5 + 0.5) * ambient_intensity * sky_light;
	}
	if (!in_mirror && !plant_part_off(PLANT_PART_LIGHTS))
	{
		around += local_light(world_position, normal, leaf > 0.5 ? 0.4 : 0.0);
	}

	vec3 lit = albedo * (sun_color * (diffuse * (0.5 + 0.5 * crown_shade) + through * crown_shade * vec3(1.1, 1.15, 0.7)) * shadowed
		+ around * crown_shade);

	if (wet > 0.0)
	{
		lit += sun_color * shadowed * power_40(max(dot(reflect(-sun_direction, normal), towards_eye), 0.0)) * wet * 0.25;
	}
	if (!plant_part_off(PLANT_PART_HAZE))
	{
		lit = mix(lit, sky_color, haze);
	}
	if (!in_mirror && !plant_part_off(PLANT_PART_WATER))
	{
		lit = apply_underwater(lit, world_position, length(world_position - eye_position), sun_color * diffuse * shadowed);
	}
	// The highlight, as plant_body.glsl has it
	if (own_fade > 1.5)
	{
		float rim = power_2(1.0 - abs(dot(normal, towards_eye)));
		float pulse = 0.65 + 0.35 * sin(highlight_parameters.w * 5.0);

		lit += highlight_parameters.rgb * (0.18 + 1.1 * rim) * pulse;
	}
	fragment_color = vec4(lit, 1.0);
}
