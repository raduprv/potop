#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// A tuft of the trial scatter (scatter_test.h): its shape's vertex, turned,
// sized, widened where they are thinned out, bowed by the wind as the
// blades are (grass.vert). Shaded by grass.frag: its outputs are grass.vert's

layout(location = 0) in vec3 vertex_center;       // the middle of the blade there
layout(location = 1) in vec4 vertex_normal;
layout(location = 2) in vec4 vertex_color;        // rgb: the root of it, linear; a: how far up the blade
layout(location = 3) in vec4 vertex_side;         // from the middle to its edge; w: how far, over MOST_HALF_WIDTH_METERS
layout(location = 4) in uvec4 tuft;               // scatter_test.comp's words
layout(location = 5) in uint tuft_light;
layout(location = 6) in vec4 tuft_tint;           // rgb: its color times twice this

layout(std140, set = UNIFORM_SET, binding = 1) uniform scatter_draw_block
{
	vec4 wind;                     // xy: where it blows towards (x, z); z: how hard (0..1); w: time (seconds)
	vec4 gusts;                    // x: 2 pi over the gusts' spacing (per meter); y: how fast they roll (m/s); z: how far a blade bows in a gale (radians); w: how pale a gust's wave makes it
	vec4 screen;                   // x: a pixel's size a meter off (meters)
};

layout(location = 0) out vec3 world_position;
layout(location = 1) out vec3 world_normal;
layout(location = 2) out vec3 albedo;
layout(location = 3) out float sunlit;
layout(location = 4) out float haze;
layout(location = 5) out float along;
layout(location = 6) out float sky_light;

// (scatter_test.c's, scatter_test.comp's)
#define MOST_SIZE 1.6
#define MOST_WIDER 5.0
#define MOST_HALF_WIDTH_METERS 0.045
#define MOST_RISE 2.0
// No blade narrower than this on screen, half its width (pixels): thinner,
// it came and went from one pixel to the next as the eye moved
#define LEAST_HALF_WIDTH_PIXELS 0.6
// As high as this over its foot a tuft bows with the whole of the wind
#define WHOLE_BOW_METERS 0.35

void main()
{
	vec3 foot = uintBitsToFloat(tuft.xyz);
	vec4 bytes = unpackUnorm4x8(tuft.w);
	vec4 light = unpackUnorm4x8(tuft_light);
	float turn = bytes.x * 6.2831853;
	float size = bytes.y * MOST_SIZE;
	float wider = 1.0 + bytes.z * (MOST_WIDER - 1.0);
	float own = bytes.w;
	vec2 turned_x = vec2(cos(turn), sin(turn));
	vec2 turned_z = vec2(-turned_x.y, turned_x.x);
	float half_width = vertex_side.w * MOST_HALF_WIDTH_METERS * wider * size;

	// (the tips, no width of their own, stay points)
	if (vertex_side.w > 0.0)
	{
		half_width = max(half_width, LEAST_HALF_WIDTH_PIXELS * screen.x * distance(foot, eye_position));
	}
	vec3 local = vertex_center * size + vertex_side.xyz * half_width;
	vec3 point = vec3(turned_x * local.x + turned_z * local.z, local.y).xzy;
	vec3 normal = vec3(turned_x * vertex_normal.x + turned_z * vertex_normal.z, vertex_normal.y).xzy;
	float gust_sheen = 0.0;

	along = vertex_color.a;
	if (wind.z > 0.0 && point.y > 0.0)
	{
		float travel = dot(foot.xz, wind.xy) * gusts.x - wind.w * gusts.x * gusts.y;
		float gust = clamp(0.5 + 0.35 * sin(travel) + 0.15 * sin(travel * 2.7 + 1.3), 0.0, 1.0);
		float sway = 0.15 * sin(wind.w * (1.3 + 0.7 * own) + own * 43.7 + along * 0.8);
		float bow = min(wind.z * gusts.z * (0.35 + 0.65 * gust + sway) * min(point.y / WHOLE_BOW_METERS, 1.0), 1.4);

		gust_sheen = smoothstep(0.45, 0.9, gust) * clamp(wind.z * 3.0, 0.0, 1.0);
		point.xz += wind.xy * sin(bow) * point.y;
		point.y *= cos(bow);
	}
	// Up and down with the ground under it: level, on a slope its low blades
	// went into the hill
	point.y += dot((light.zw * 2.0 - 1.0) * MOST_RISE, point.xz);
	albedo = vertex_color.rgb * vertex_color.rgb * (0.85 + 0.27 * fract(own * 5.7)) * (tuft_tint.rgb * 2.0);
	// (a gust's wave, as the blades have it)
	albedo = mix(albedo, albedo * vec3(1.55, 1.6, 1.35) + vec3(0.02, 0.026, 0.016), clamp(gusts.w * gust_sheen * 0.5 * along, 0.0, 1.5));
	world_position = foot + point;
	// (lit mostly from above, as a meadow is, and as the ground under it:
	// by their own faces some blades came out near black)
	world_normal = normalize(mix(vec3(0.0, 1.0, 0.0), normal, 0.35));
	sunlit = light.x;
	sky_light = light.y;
	haze = clamp(haze_amount(world_position), 0.0, 1.0);
	gl_Position = world_to_clip(world_position);
}
