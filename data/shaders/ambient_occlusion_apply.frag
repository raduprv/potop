#version 450
#extension GL_GOOGLE_include_directive : require
#extension GL_EXT_control_flow_attributes : require
#include "common.glsl"
#include "scene.glsl"
// (its maps both bound with the comparing sampler)
#define NEAR_SHADOW_COMPARED
#include "shadows.glsl"

// Ambient occlusion, step 2 (ambient_occlusion.h): at the scene's size, for
// each pixel, once: where it is, its facing (from its neighbors' depth), the
// half size occlusion (averaged over the frames: step 1b) gathered over four
// by four of its pixels round this one, each by its lying on this pixel's
// surface (no blur across an edge), and, where that takes anything, what the
// shadow maps leave of the sun there.
//
// Out: the light here as it is against what it was: the sun's plus (the
// sky's, less its occlusion), over the sun's plus the sky's. Multiplied over
// the scene's color (the blend: the color times this).

layout(set = TEXTURE_SET, binding = 2) uniform sampler2D depth_texture;
layout(set = TEXTURE_SET, binding = 3) uniform sampler2D occlusion_texture;

layout(std140, set = UNIFORM_SET, binding = 1) uniform occlusion_block
{
	vec4 occlusion_parameters;     // x: radius (m), y: the distance it is gone at (m), z: strength, w: 1 if the shadow maps are bound
	vec4 occlusion_size;           // the scene's width and height, the half size target's
	vec4 occlusion_frame;          // x: the frame (0..15: the pattern's turn), y: 1 if there is a history
	vec4 occlusion_quick;          // x: 1: the quick way (render.ambient_occlusion_quick): the occlusion from the four half size pixels round this one, not sixteen; the shadow maps a tap each, not four
};

layout(location = 0) in vec2 screen_point;

layout(location = 0) out vec4 fragment_color;

// A pixel's point from the eye, for the many pixels a pass reads: what
// clip_to_eye works out by its matrix (the pixel to clip space, two
// divisions, then four columns), with all that does not change from pixel
// to pixel put together once (eye_points_begin): the pixel's column, its
// row and its depth each times a column of their own, and one more added.
// The same point, to the float's last bits
vec4 eye_point_column;
vec4 eye_point_row;
vec4 eye_point_depth;
vec4 eye_point_rest;

void eye_points_begin(ivec2 size)
{
	mat4 m = inverse_view_projection_relative;
	vec2 texel = 1.0 / vec2(size);

	eye_point_column = m[0] * (2.0 * texel.x);
	eye_point_row = m[1] * (-2.0 * texel.y);
	eye_point_depth = m[2] * 2.0;
	eye_point_rest = m[3] - m[2] + m[0] * (texel.x - 1.0) + m[1] * (1.0 - texel.y);
}

vec3 eye_point_at(ivec2 pixel, float depth)
{
	vec4 point = float(pixel.x) * eye_point_column + float(pixel.y) * eye_point_row + depth * eye_point_depth + eye_point_rest;

	return point.xyz / point.w;
}

// From a pixel's point to its neighbor's a step on, along its own surface:
// of the two sides the nearer (no facing across an edge to what is behind),
// but the other where the surface runs on straight there and not on the
// nearer side (a plane's depth goes by even steps on the screen). The
// ground's first pixel under a log has the log's nearer above it than the
// ground's own next one below, and took the log's facing for its own
vec3 surface_step(ivec2 pixel, ivec2 pixel_step, ivec2 size, vec3 point, float depth)
{
	ivec2 last = size - 1;
	ivec2 on = clamp(pixel + pixel_step, ivec2(0), last);
	ivec2 back = clamp(pixel - pixel_step, ivec2(0), last);
	float on_depth = texelFetch(depth_texture, on, 0).r;
	float back_depth = texelFetch(depth_texture, back, 0).r;
	vec3 ahead = eye_point_at(on, on_depth) - point;
	vec3 behind = point - eye_point_at(back, back_depth);
	float on_bend = abs(2.0 * on_depth - texelFetch(depth_texture, clamp(pixel + 2 * pixel_step, ivec2(0), last), 0).r - depth);
	float back_bend = abs(2.0 * back_depth - texelFetch(depth_texture, clamp(pixel - 2 * pixel_step, ivec2(0), last), 0).r - depth);
	bool takes_on = dot(ahead, ahead) < dot(behind, behind);

	if (takes_on ? back_bend < 0.25 * on_bend : on_bend < 0.25 * back_bend)
	{
		takes_on = !takes_on;
	}
	return takes_on ? ahead : behind;
}

float luminance(vec3 color)
{
	return dot(color, vec3(0.2126, 0.7152, 0.0722));
}

// The pixel the occlusion is gathered for: its surface's plane, and the way
// from the eye through the pixels round it (even steps, all at one depth)
vec3 plane_point;
vec3 plane_normal;
vec3 plane_column;
vec3 plane_row;
float plane_tolerance;

void gather_plane_begin(vec3 point, vec3 normal, float depth, float pixel_meters)
{
	float w = depth * eye_point_depth.w + eye_point_rest.w;

	plane_point = point;
	plane_normal = normal;
	plane_column = eye_point_column.xyz / w;
	plane_row = eye_point_row.xyz / w;
	plane_tolerance = 0.8 * pixel_meters;
}

// How much a half size pixel's occlusion is this surface's (by how far off
// its plane its point is; offset: from this pixel to the one it was found
// for). By the distance from the eye alone a log and the ground at its foot
// are one: the log's own, lighter, came onto the ground's first pixels, a
// pale line between the two. Never none: on leaves and grass, where no two
// pixels are of one plane, all of them count alike still
float of_plane(ivec2 offset, float distance_there)
{
	vec3 way = plane_point + float(offset.x) * plane_column + float(offset.y) * plane_row;
	float off = (dot(way, plane_normal) * distance_there * inversesqrt(max(dot(way, way), 1e-10)) - dot(plane_point, plane_normal)) / plane_tolerance;

	return 0.06 + exp(-min(off * off, 40.0));
}

// The half size occlusion round a pixel (1: none), four by four, the
// pixel's among the middle four, weighted by how near each distance is to
// its own and by its lying on the same surface (of_plane; a texel with no
// point in it, the sky's: weightless)
float gathered_occlusion(ivec2 pixel, float distance_eye)
{
	ivec2 half_size = ivec2(occlusion_size.zw);
	ivec2 half_pixel = pixel / 2;
	float tolerance = 0.03 * distance_eye + 0.05;
	float total = 0.0;
	float weights = 1e-4;

	for (int y = -1; y <= 2; y++)
	{
		for (int x = -1; x <= 2; x++)
		{
			ivec2 at = clamp(half_pixel + ivec2(x, y), ivec2(0), half_size - 1);
			vec2 there = texelFetch(occlusion_texture, at, 0).rg;
			float weight = step(0.0, there.y) * exp(-abs(there.y - distance_eye) / tolerance)
				* of_plane(at * 2 - pixel, there.y);

			total += there.x * weight;
			weights += weight;
		}
	}
	// (none found: none taken; a history spoiled by a not-a-number before
	// this was fixed: none taken either)
	float occlusion = mix(1.0, total / weights, step(1e-3, weights - 1e-4));

	return isnan(occlusion) ? 1.0 : occlusion;
}

// The same from the four half size pixels round this one alone, each by
// how near this pixel is to it too (the quick way: a quarter of the reads;
// what the sixteen smoothed of the pattern is left to the history's frames)
// there: the four's occlusions, as one gather gives them (all_open's)
float gathered_occlusion_quick(ivec2 pixel, float distance_eye, vec4 there)
{
	ivec2 half_size = ivec2(occlusion_size.zw);
	vec2 at_half = (vec2(pixel) + 0.5) * 0.5 - 0.5;
	ivec2 corner = ivec2(floor(at_half));
	vec2 between = at_half - vec2(corner);
	vec4 distances = textureGather(occlusion_texture, vec2(corner + 1) / occlusion_size.zw, 1);
	float tolerance = 0.03 * distance_eye + 0.05;
	// (a gather's order: (0, 1), (1, 1), (1, 0), (0, 0))
	const ivec2 offsets[4] = ivec2[4](ivec2(0, 1), ivec2(1, 1), ivec2(1, 0), ivec2(0, 0));
	vec4 near = vec4((1.0 - between.x) * between.y, between.x * between.y, between.x * (1.0 - between.y), (1.0 - between.x) * (1.0 - between.y));
	vec4 weights = step(vec4(0.0), distances) * exp(-abs(distances - distance_eye) / tolerance) * (near + 0.02);

	[[unroll]] for (int k = 0; k < 4; k++)
	{
		ivec2 at = clamp(corner + offsets[k], ivec2(0), half_size - 1);

		weights[k] *= of_plane(at * 2 - pixel, distances[k]);
	}
	float total = dot(weights, vec4(1.0));
	float occlusion = mix(1.0, dot(there, weights) / (total + 1e-4), step(1e-3, total));

	return isnan(occlusion) ? 1.0 : occlusion;
}

// Whether every half size pixel the occlusion would be gathered from is open
// enough that, however they are weighed, less is taken of the sky's light
// than the eye can tell (least_told; share: of the light, for an occlusion
// of all of it). One read for the quick way's four, four for the sixteen.
// (not a number: not open, the gathering sees to it)
// (quick_four: the quick way's four, kept for it)
bool all_open(ivec2 pixel, float share, float least_told, out vec4 quick_four)
{
	vec2 texel = 1.0 / occlusion_size.zw;

	quick_four = vec4(1.0);
	if (occlusion_quick.x > 0.5)
	{
		// (the corner the four share: gathered_occlusion_quick's)
		vec2 corner = floor((vec2(pixel) + 0.5) * 0.5 - 0.5) + 1.0;

		quick_four = textureGather(occlusion_texture, corner * texel, 0);
		return all(lessThan((1.0 - quick_four) * share, vec4(least_told)));
	}
	vec2 corner = vec2(pixel / 2);

	return all(lessThan((1.0 - textureGather(occlusion_texture, corner * texel, 0)) * share, vec4(least_told)))
		&& all(lessThan((1.0 - textureGather(occlusion_texture, (corner + vec2(2.0, 0.0)) * texel, 0)) * share, vec4(least_told)))
		&& all(lessThan((1.0 - textureGather(occlusion_texture, (corner + vec2(0.0, 2.0)) * texel, 0)) * share, vec4(least_told)))
		&& all(lessThan((1.0 - textureGather(occlusion_texture, (corner + vec2(2.0, 2.0)) * texel, 0)) * share, vec4(least_told)));
}

void main()
{
	ivec2 size = ivec2(occlusion_size.xy);
	ivec2 pixel = ivec2(gl_FragCoord.xy);
	float depth = texelFetch(depth_texture, pixel, 0).r;

	// (where nothing is taken the pixel is left out: multiplied by 1, the
	// scene's color was read and written again for nothing)
	// (the sky, under water: nothing)
	if (depth >= 1.0 || underwater_color.a > 0.5)
	{
		discard;
	}
	eye_points_begin(size);
	vec3 point = eye_point_at(pixel, depth);
	float distance_eye = max(length(point), 1e-4);
	// (and in from under a meter: the grass at the eye's feet, a blade a
	// hand away, has no occlusion the screen can tell)
	float occlusion_fade = (1.0 - smoothstep(occlusion_parameters.y * 0.6, occlusion_parameters.y, distance_eye)) * smoothstep(0.4, 1.2, distance_eye);

	// (past where it is gone, the far ground and hills: nothing taken of the
	// light, and nothing to look up to find that out)
	if (occlusion_fade <= 0.0)
	{
		discard;
	}

	// (in the open, most of the scene: less than the eye can tell taken,
	// told before its facing is asked of eight more depths)
	const float least_told = 0.002;

	vec4 quick_four;

	if (all_open(pixel, occlusion_parameters.z * occlusion_fade, least_told, quick_four))
	{
		discard;
	}
	// Its facing, from its neighbors' points
	vec3 across = surface_step(pixel, ivec2(1, 0), size, point, depth);
	vec3 along = surface_step(pixel, ivec2(0, 1), size, point, depth);
	vec3 facing_cross = cross(along, across);
	float pixel_meters = distance_eye * 2.0 / (abs(view_projection[1][1]) * float(size.y));
	// (no facing to be had, its neighbors in a line (normalized it was not
	// a number): taken as facing the eye)
	vec3 normal = dot(facing_cross, facing_cross) > 1e-20 ? normalize(facing_cross) : -point / distance_eye;

	normal = dot(normal, point) > 0.0 ? -normal : normal;

	// The sky's share taken by the occlusion
	gather_plane_begin(point, normal, depth, pixel_meters);
	float occlusion = occlusion_quick.x > 0.5 ? gathered_occlusion_quick(pixel, distance_eye, quick_four) : gathered_occlusion(pixel, distance_eye);
	float sky_taken = (1.0 - occlusion) * occlusion_parameters.z * occlusion_fade;

	// (gathered, still less than the eye can tell: the
	// sun's share is not looked up to find how little)
	if (sky_taken < least_told)
	{
		discard;
	}

	// What the shadow maps leave of the sun here (none bound: all of it)
	float sun_up = step(0.0, sun_direction.y);
	float facing = max(dot(normal, sun_direction), 0.0) * sun_up;
	vec3 lifted = point + eye_position + normal * 0.05;
	// (the near map's own bias is a centimeter or two: five more here, and the
	// ground at a small thing's foot was taken for lit over its shadow, and
	// kept its sky's light)
	vec3 lifted_near = point + eye_position + normal * 0.01;
	float mapped = 1.0;

	// (what the clouds leave of it round the eye, occlusion_quick.y: where
	// they keep it off there is no sun for the shadow maps to take away, and
	// they are not looked up; the sky's occlusion has all the light to itself)
	float through_clouds = clamp(occlusion_quick.y, 0.0, 1.0);

	if (through_clouds <= 0.01)
	{
		mapped = 0.0;
	}
	else if (occlusion_parameters.w > 0.5)
	{
		// (how much of the light here is the sun's: a weight; the quick way,
		// a tap a map)
		mapped = through_clouds * sun_visibility_taps(light_view_projection * vec4(lifted, 1.0), near_light_view_projection * vec4(lifted_near, 1.0),
			occlusion_quick.x > 0.5);
	}
	else
	{
		mapped = through_clouds;
	}
	// The light here as the scene's own shaders give it (prop_body.glsl's
	// surroundings: the ground's below, the sky's above, by the facing)
	float sun = luminance(sun_color) * facing * mapped;
	float sky = luminance(mix(ground_bounce_color(mapped), sky_color, normal.y * 0.5 + 0.5)) * max(ambient_intensity, 0.05);

	float light = sun + sky * max(1.0 - sky_taken, 0.0);

	fragment_color = vec4(vec3(clamp(light / max(sun + sky, 1e-4), 0.0, 1.0)), 1.0);
}
