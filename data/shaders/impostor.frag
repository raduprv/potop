#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"
#include "impostor.glsl"

// An impostor's pixel (see impostor.vert): the three pictures blended
// (color, normal, depth), cut out where they are empty, then lit like an
// object without maps of its own (object.frag): the sun with the shadow
// maps and the clouds' shadows, the sky and the ground around, the local
// lights, haze. A leafy model (a tree's crown: mostly cut out materials)
// keeps the light that wraps round leaves. The depth is pushed back or forth by
// the pictures' depth, so the square meets the ground and other things
// about where the object would.

#include "shadows.glsl"
layout(set = TEXTURE_SET, binding = 2) uniform sampler2D variation_texture;
// Every impostor's atlases, a layer a model (objects_t.impostor_arrays):
// the hemisphere's grids, the plants'
layout(set = TEXTURE_SET, binding = 3) uniform sampler2DArray albedo_atlases;     // sRGB; alpha: covered
layout(set = TEXTURE_SET, binding = 4) uniform sampler2D cloud_shadow_texture;
layout(set = TEXTURE_SET, binding = 5) uniform sampler2DArray normal_atlases;     // model axes * 0.5 + 0.5; alpha: depth
layout(set = TEXTURE_SET, binding = 6) uniform sampler2DArray plant_albedo_atlases;
layout(set = TEXTURE_SET, binding = 7) uniform sampler2DArray plant_normal_atlases;
#define CLOUD_SHADOW_TEXTURE
#include "underwater.glsl"
#define CLOUDS_EXPLICIT_LOD
#include "clouds.glsl"
#define LIGHT_BINDING 6
// (no room's light here: lights.glsl)
#define LOCAL_LIGHT_NO_INDOOR
#include "lights.glsl"

// (written only farther than the square, drawn at the sphere's near side:
// the depth test can still come first)
layout(depth_greater) out float gl_FragDepth;

layout(location = 0) in vec3 world_position;
layout(location = 1) in vec2 picture_point_0;
layout(location = 2) in vec2 picture_point_1;
layout(location = 3) in vec2 picture_point_2;
layout(location = 4) flat in ivec4 frames_01;
layout(location = 5) flat in ivec2 frame_2;
layout(location = 6) flat in vec3 weights;
layout(location = 7) flat in vec4 rotation;
layout(location = 8) flat in float fade;
layout(location = 9) flat in vec4 toward_eye;
layout(location = 10) flat in float leafy;
layout(location = 12) in float haze;                     // impostor.vert's haze_amount
layout(location = 11) flat in vec4 sky_light;           // impostor.vert's: the light sent back (rgb), the sky seen (a)
layout(location = 13) flat in vec2 picture_grid;         // impostor.vert
layout(location = 14) flat in int picture_layer;
layout(location = 15) flat in vec4 crown_ball;          // impostor.vert's: the sphere's middle, how wide what is in it stands

layout(std140, set = UNIFORM_SET, binding = 1) uniform impostor_draw_block
{
	vec4 tint;                     // rgb; a: how much (0: none; debugging, to tell impostors from models)
};

layout(location = 0) out vec4 fragment_color;
#include "scene_depth.glsl"

// The atlases' mip levels the pictures may be read at: further down, the
// cells' neighbors bleed in
#define IMPOSTOR_MAXIMUM_LOD 3.0

float cloud_light(vec3 position, vec3 towards_sun)
{
	if (cloud_parameters.z <= 0.0)
	{
		return 1.0;
	}
	float climb = max(cloud_motion.z - position.y, 0.0) / max(towards_sun.y, 0.05);
	vec2 on_sheet = position.xz + towards_sun.xz * climb - cloud_motion.xy;
	float cloud = cloud_shade(on_sheet);

	return 1.0 - cloud * cloud_parameters.z;
}

vec3 surroundings(vec3 direction)
{
	vec3 ground_bounce = ground_bounce_color(1.0);

	return mix(ground_bounce, sky_color, direction.y * 0.5 + 0.5) * ambient_intensity;
}

// The sun left at a point of a plant by its own crown (plant.vert's
// crown_sun_at, which see): the crown a ball there, its place in it the
// leaf's own count; here the ball is the pictures' sphere, as high as it and
// as wide as what stands in it, and the place the point's own. The models
// have it, so the impostors must: the crowns' far sides lit up where the one
// turned into the other
float crown_sun_at(vec3 position, vec3 towards_sun)
{
	vec3 place = (position - crown_ball.xyz) / vec3(crown_ball.w, toward_eye.w, crown_ball.w);

	place /= max(length(place), 1.0);

	float along = dot(place, towards_sun);
	float through_crown = -along + sqrt(max(along * along + 1.0 - dot(place, place), 0.0));

	return exp(-leaf_light.w * through_crown);
}

float dither_threshold()
{
	const float bayer[16] = float[16](0.0, 8.0, 2.0, 10.0, 12.0, 4.0, 14.0, 6.0, 3.0, 11.0, 1.0, 9.0, 15.0, 7.0, 13.0, 5.0);
	ivec2 pixel = ivec2(gl_FragCoord.xy) & 3;

	return (bayer[pixel.y * 4 + pixel.x] + 0.5) / 16.0;
}

void main()
{
	scene_depth_write();
	bool highlighted = fade > 1.5;
	float drawn_fade = highlighted ? fade - 2.0 : fade;
	vec2 points[3] = vec2[3](picture_point_0, picture_point_1, picture_point_2);
	ivec2 frames[3] = ivec2[3](frames_01.xy, frames_01.zw, frame_2);
	bool plant = leafy < 0.0;
	float atlas_size = float(plant ? textureSize(plant_albedo_atlases, 0).x : textureSize(albedo_atlases, 0).x);
	// The mip level, from how fast the first picture's point moves across
	// the pixels (the three move alike)
	vec2 texel_ddx = dFdx(picture_point_0) * 0.5 * atlas_size / picture_grid.x;
	vec2 texel_ddy = dFdy(picture_point_0) * 0.5 * atlas_size / picture_grid.x;
	// (half a level sharper: a picture shrunk to its size on the screen,
	// as the model would be drawn there, not blurred past it)
	float lod = clamp(0.5 * log2(max(dot(texel_ddx, texel_ddx), dot(texel_ddy, texel_ddy))) - 0.5, 0.0, IMPOSTOR_MAXIMUM_LOD);
	float coverage = 0.0;
	vec3 color = vec3(0.0);
	vec4 normal_depth = vec4(0.0);
	vec3 places[3];
	float covered[3] = float[3](0.0, 0.0, 0.0);

	if (drawn_fade < 1.0 && drawn_fade < dither_threshold())
	{
		discard;
	}
	for (int k = 0; k < 3; k++)
	{
		if (weights[k] <= 0.0 || abs(points[k].x) > 1.0 || abs(points[k].y) > 1.0)
		{
			continue;
		}
		vec2 uv = impostor_atlas_uv(frames[k], points[k], picture_grid);
		vec3 at = vec3(uv, float(picture_layer));
		vec4 albedo_sample = plant ? textureLod(plant_albedo_atlases, at, lod) : textureLod(albedo_atlases, at, lod);
		float weight = weights[k] * albedo_sample.a;

		places[k] = at;
		covered[k] = weight;
		coverage += weight;
		color += albedo_sample.rgb * weight;
	}
	// Cut out as the leaves are (object.frag: the alpha boosted with the
	// mip level). Before the normals are read: about half a square's
	// pixels are empty, and go here (alpha_cutout discards them)
	float cut_alpha = alpha_cutout(coverage * (1.0 + 0.25 * lod), 0.5);

	for (int k = 0; k < 3; k++)
	{
		if (covered[k] <= 0.0)
		{
			continue;
		}
		vec4 normal_sample = plant ? textureLod(plant_normal_atlases, places[k], lod) : textureLod(normal_atlases, places[k], lod);

		normal_depth += vec4(normal_sample.rgb * 2.0 - 1.0, normal_sample.a) * covered[k];
	}

	// (with alpha to coverage a texel all but bare can stay, a sample or
	// two of it: no division by nothing, its NaN bloomed into blotches)
	color /= max(coverage, 1e-4);
	normal_depth /= max(coverage, 1e-4);

	vec3 normal = impostor_rotate(rotation, normal_depth.xyz / max(length(normal_depth.xyz), 1e-4));
	// How much of it is leaves: a plant's here (its leaves' normals baked a
	// quarter as long as its bark's), the rest's the model's share. A bush
	// half bark was lit half as bark, dark against the sun
	float leaf = leafy < 0.0 ? clamp((1.0 - length(normal_depth.xyz)) / 0.75, 0.0, 1.0) : leafy;
	// The pictures' depth: 0 the sphere's near side, 1 its far side
	vec3 position = world_position + toward_eye.xyz * (0.5 - normal_depth.w) * 2.0 * toward_eye.w;
	vec4 clip = world_to_clip(position);

	gl_FragDepth = clamp(clip.z / clip.w, 0.0, 1.0);

	vec3 albedo = pow(color, vec3(2.2));
	// (a plant's wood lets no sun through: its twigs' stems, its bark)
	leaf *= plant ? leaf_tissue(albedo) : 1.0;
	float facing_sun = dot(normal, sun_direction);
	float diffuse = mix(max(facing_sun, 0.0), max(facing_sun * 0.6 + 0.4, 0.0), leaf);
	// (what comes through a leaf turned from the sun: plant.frag's)
	float through_back = leaf_light.x * max(-facing_sun, 0.0) * leaf;
	// The shadow maps hold the real model: looked up a little towards the
	// sun, so the pictures' rough depth does not shadow itself
	// (what is mostly leaves: from past its own crown. In the far map it
	// is this picture on a square through its middle, which would cut
	// the crown in a lit half and a dark one: plant.vert's)
	vec3 shadow_point = position + sun_direction * (plant || leafy >= 0.5 ? max(1.2 * toward_eye.w, 0.5) : 0.5);
	vec4 shadow_position = light_view_projection * vec4(shadow_point, 1.0);
	vec4 near_shadow_position = near_light_view_projection * vec4(shadow_point, 1.0);
	// (leaves as plant.frag has them: the far map alone, a shadow taking
	// 70% of the sun, not all. A plant's wood too: the near map's sharp
	// shadows of its real twigs fell blotched on the pictures' rough
	// depth, as they never fall on the plant itself, its leaves going by
	// the far map: a bush near enough for the near map, not yet for its
	// model, looked wrong between the two)
	// (the far map's, looked up once for both; a plant's by one comparison
	// where the settings say so: render.impostor_shadow_quick)
	// (the clouds' first: where they keep the sun off, nothing of the shadow
	// maps is seen, and they are not looked up)
	float shadowed = cloud_light(position, sun_direction);

	if (shadowed > 0.01)
	{
		float far_seen = sun_visibility_far_taps(shadow_position, plant && shadow_quick.y > 0.5);
		float sun_seen = plant ? far_seen : sun_visibility(shadow_position, near_shadow_position);

		shadowed *= mix(sun_seen, mix(1.0, far_seen, 0.7), leaf);
	}

	// (a plant's leaves alone, as plant.frag has it: not its bark)
	if (plant && leaf_light.w > 0.0)
	{
		shadowed *= mix(1.0, crown_sun_at(position, sun_direction), leaf);
	}
	// The sun through the leaves, seen against it (plant.frag's), yellower
	// than what it lights
	float through = pow(max(dot(-normalize(eye_position - position), sun_direction), 0.0), leaf_light.y) * leaf_light.z * leaf;
	vec3 lit = albedo * (sun_color * (diffuse + (through + through_back) * vec3(1.1, 1.15, 0.7)) * shadowed + (surroundings(normal) * sky_light.a + sky_light.rgb)
		+ local_light(position, normal, leaf * 0.4));
	float view_distance = length(position - eye_position);

	lit = mix(lit, sky_color, haze);
	lit = apply_underwater(lit, position, view_distance, sun_color * diffuse * shadowed);
	fragment_color = vec4(mix(lit, tint.rgb * (0.3 + dot(lit, vec3(0.3, 0.6, 0.1))), tint.a), cut_alpha);
}
