#version 460
#extension GL_GOOGLE_include_directive : require
// (OCCLUSION_RAYS: the variant that asks the scene's structure by a ray,
// ambient_occlusion.frag.rays.spv; a trial, the console's rays ao)
#ifdef OCCLUSION_RAYS
#extension GL_EXT_ray_query : require
#endif
#include "common.glsl"
#include "scene.glsl"
#ifdef OCCLUSION_RAYS
// (the scene's structure: where gpu_table_rays puts it)
layout(set = 4, binding = 2) uniform accelerationStructureEXT scene_rays;
#endif

// Ambient occlusion, step 1 (ambient_occlusion.h): at half the scene's size,
// GTAO (Jimenez et al. 2016, "Practical Real-Time Strategies for Accurate
// Indirect Occlusion"). Each pixel looks along OCCLUSION_SLICES directions
// on the screen, both ways from it, at OCCLUSION_STEPS points each, for the
// highest horizon within the radius; the two horizons of a slice, against
// the pixel's facing in that slice, give the sky it sees there, weighted by
// the cosine (as the diffuse light takes it). Out: the occlusion (1 open,
// 0 shut in), the pixel's distance from the eye (below 0: the sky, nothing
// here), for step 2 to gather by.
//
// Everything in the world from the eye (world minus eye_position:
// clip_to_eye), so that a pixel kilometers out is as precise as one near.

layout(set = TEXTURE_SET, binding = 0) uniform sampler2D depth_texture;

layout(std140, set = UNIFORM_SET, binding = 1) uniform occlusion_block
{
	vec4 occlusion_parameters;     // x: radius (m), y: the distance it is gone at (m), z: strength, w: 1 if the shadow maps are bound
	vec4 occlusion_size;           // the scene's width and height, the half size target's
	vec4 occlusion_frame;          // x: the frame (0..15: the pattern's turn), y: 1 if there is a history
	vec4 occlusion_quick;          // (ambient_occlusion_apply.frag's); the rays' variant: z how far a ray goes (m), w how much a far hit hides (0: none, the near ones alone)
	vec4 occlusion_leaves;         // the rays' variant: x the share of a plant's triangles a ray takes as there (1: all, solid), y how near one is not counted (m)
};

layout(location = 0) in vec2 screen_point;

layout(location = 0) out vec4 fragment_color;

const int OCCLUSION_SLICES = 3;
const int OCCLUSION_STEPS = 5;
const float OCCLUSION_PI = 3.14159265;
const float OCCLUSION_MAXIMUM_PIXELS = 160.0;   // the radius on the screen at most (the scene's pixels): near the eye it shrinks to this
const float OCCLUSION_FALLOFF_SHARE = 0.6;      // of the radius: the share over which what is found counts less and less

// A pixel of the scene (full size) from the eye; its depth's 1: the sky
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

vec3 eye_point(ivec2 pixel, ivec2 size, out float depth)
{
	pixel = clamp(pixel, ivec2(0), size - 1);
	depth = texelFetch(depth_texture, pixel, 0).r;
	return eye_point_at(pixel, depth);
}

vec3 eye_point_only(ivec2 pixel, ivec2 size)
{
	float depth;

	return eye_point(pixel, size, depth);
}

// A four by four pattern (0 .. 15 / 16, each once in every four by four
// block: step 2 gathers four by four and averages it away), moved each
// frame over the sixteen places (the history gathers them all)
float pattern(ivec2 pixel, int turn)
{
	const int order[16] = int[16](0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5);
	int frame = int(occlusion_frame.x);
	ivec2 at = (pixel + ivec2(turn, turn * 2) + ivec2(frame & 3, (frame >> 2) & 3)) & 3;

	return (float(order[at.y * 4 + at.x]) + 0.5) / 16.0;
}

void main()
{
	ivec2 size = ivec2(occlusion_size.xy);
	ivec2 half_pixel = ivec2(gl_FragCoord.xy);
	// (the half size pixel's top left one of the scene's)
	ivec2 pixel = min(half_pixel * 2, size - 1);
	float depth;

	eye_points_begin(size);
	vec3 point = eye_point(pixel, size, depth);

	fragment_color = vec4(1.0, -1.0, 0.0, 0.0);
	// (the sky, under water: nothing)
	if (depth >= 1.0 || underwater_color.a > 0.5)
	{
		return;
	}
	float distance_eye = length(point);

	fragment_color = vec4(1.0, distance_eye, 0.0, 0.0);
	if (distance_eye >= occlusion_parameters.y || occlusion_parameters.z <= 0.0)
	{
		return;
	}
	// Its facing, from its neighbors' points (the nearer of each pair: no
	// normal across an edge to what is behind)
	vec3 right = eye_point_only(pixel + ivec2(1, 0), size) - point;
	vec3 left = point - eye_point_only(pixel - ivec2(1, 0), size);
	vec3 down = eye_point_only(pixel + ivec2(0, 1), size) - point;
	vec3 up = point - eye_point_only(pixel - ivec2(0, 1), size);
	vec3 across = dot(right, right) < dot(left, left) ? right : left;
	vec3 along = dot(down, down) < dot(up, up) ? down : up;
	float pixel_meters = distance_eye * 2.0 / (abs(view_projection[1][1]) * float(size.y));

	// (on an edge both ways, its facing is not to be had: left open)
	if (min(dot(across, across), dot(along, along)) > pixel_meters * pixel_meters * 36.0)
	{
		return;
	}
	vec3 view = -point / distance_eye;
	vec3 facing_cross = cross(along, across);

	// (its neighbors in a line, a blade of grass edge on: no facing to be
	// had either; normalized it was not a number, kept in the history)
	if (dot(facing_cross, facing_cross) < 1e-20)
	{
		return;
	}
	vec3 normal = normalize(facing_cross);

	if (dot(normal, view) < 0.0)
	{
		normal = -normal;
	}
#ifdef OCCLUSION_RAYS
	{
		// One ray a half size pixel a frame, into the half sphere over the
		// surface, more often near its facing (by the cosine: what the
		// light from all around weighs); the pattern's sixteen turns and
		// the history gather them. What it hits within the radius hides
		// that way wholly, fading to none at the radius; what it hits
		// farther hides the sky's share (occlusion_quick.w), less the
		// farther it is. Nothing hit: open
		// (each pixel's two numbers moved on every frame by steps that
		// never fall on themselves again, the golden ratio's and its
		// square's: over the history's many frames a pixel's rays cover
		// its half sphere evenly, not sixteen ways over and over)
		float around = fract(pattern(half_pixel, 0) + occlusion_frame.x * 0.61803399) * 2.0 * OCCLUSION_PI;
		float outward = fract(pattern(half_pixel, 1) + occlusion_frame.x * 0.75487767);
		vec3 aside = normalize(abs(normal.y) < 0.99 ? cross(normal, vec3(0.0, 1.0, 0.0)) : cross(normal, vec3(1.0, 0.0, 0.0)));
		vec3 other = cross(normal, aside);
		float flat_part = sqrt(outward);
		vec3 direction = normalize(aside * (flat_part * cos(around)) + other * (flat_part * sin(around)) + normal * sqrt(1.0 - outward));
		// (from a little off the surface, more so far away: the depth's
		// own coarseness there)
		vec3 origin = eye_position + point + normal * (0.02 + 0.004 * distance_eye);
		float near_radius = occlusion_parameters.x;
		float reach = max(occlusion_quick.z, near_radius);
		float hidden = 0.0;
		rayQueryEXT query;

		// (a plant's triangles are asked of here, one by one: a leaf's
		// card is mostly holes, and stands still in the structure while
		// the wind moves the one drawn. Each is there for a share of the
		// rays, by a number of its own that changes every frame, and not
		// at all nearer than the wind may have moved the pixel's own)
		rayQueryInitializeEXT(query, scene_rays, gl_RayFlagsNoneEXT, 0xFF, origin, 0.0, direction, reach);
		while (rayQueryProceedEXT(query))
		{
			if (rayQueryGetIntersectionTypeEXT(query, false) == gl_RayQueryCandidateIntersectionTriangleEXT)
			{
				uint seed = uint(rayQueryGetIntersectionPrimitiveIndexEXT(query, false)) * 2654435761u
					^ uint(rayQueryGetIntersectionInstanceIdEXT(query, false)) * 2246822519u
					^ uint(occlusion_frame.x) * 3266489917u ^ uint(half_pixel.x) * 668265263u ^ uint(half_pixel.y) * 374761393u;

				seed ^= seed >> 15;
				seed *= 2246822519u;
				seed ^= seed >> 13;
				if (float(seed >> 8) * (1.0 / 16777216.0) < occlusion_leaves.x && rayQueryGetIntersectionTEXT(query, false) > occlusion_leaves.y)
				{
					rayQueryConfirmIntersectionEXT(query);
				}
			}
		}
		if (rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionTriangleEXT)
		{
			float hit = rayQueryGetIntersectionTEXT(query, true);
			float near_part = 1.0 - smoothstep(OCCLUSION_FALLOFF_SHARE * near_radius, near_radius, hit);
			float far_part = occlusion_quick.w * (1.0 - hit / reach);

			hidden = max(near_part, far_part);
		}
		fragment_color = vec4(1.0 - hidden, distance_eye, 0.0, 0.0);
		return;
	}
#endif
	float radius = occlusion_parameters.x;
	float radius_pixels = min(radius / pixel_meters, OCCLUSION_MAXIMUM_PIXELS);

	// (smaller on the screen than a few pixels: nothing to find)
	if (radius_pixels < 3.0)
	{
		return;
	}
	radius = radius_pixels * pixel_meters;
	float falloff_range = OCCLUSION_FALLOFF_SHARE * radius;
	float falloff_multiplier = -1.0 / falloff_range;
	float falloff_add = (radius - falloff_range) / falloff_range + 1.0;
	float slice_turn = pattern(half_pixel, 0);
	float step_offset = pattern(half_pixel, 1);
	float ndc_depth = depth * 2.0 - 1.0;
	vec2 ndc = vec2((float(pixel.x) + 0.5) / float(size.x) * 2.0 - 1.0, 1.0 - (float(pixel.y) + 0.5) / float(size.y) * 2.0);
	float visibility = 0.0;

	for (int slice = 0; slice < OCCLUSION_SLICES; slice++)
	{
		float angle = (float(slice) + slice_turn) * OCCLUSION_PI / float(OCCLUSION_SLICES);
		// On the screen (pixels: x right, y down)
		vec2 direction = vec2(cos(angle), sin(angle));
		// ...and in the world: toward the point a little that way on the
		// screen at the same depth, square to the view (the slice's plane
		// holds the view and this)
		vec2 aside_ndc = ndc + vec2(direction.x, -direction.y) * 2.0 * 4.0 / vec2(size);
		vec3 aside = clip_to_eye(aside_ndc, ndc_depth) - point;
		vec3 slice_direction = aside - view * dot(aside, view);

		if (dot(slice_direction, slice_direction) < 1e-12)
		{
			visibility += 1.0;
			continue;
		}
		slice_direction = normalize(slice_direction);
		// The facing in the slice's plane: its angle from the view, toward
		// slice_direction positive
		vec3 axis = normalize(cross(slice_direction, view));
		vec3 projected_normal = normal - axis * dot(normal, axis);
		float projected_length = length(projected_normal);

		if (projected_length < 1e-4)
		{
			visibility += 1.0;
			continue;
		}
		float normal_cosine = clamp(dot(projected_normal, view) / projected_length, -1.0, 1.0);
		float normal_side = sign(dot(projected_normal, slice_direction));
		float normal_angle = normal_side * acos(normal_cosine);
		// (the angle's sine, of its cosine: not asked for; and the horizons a
		// quarter turn either side of the normal are that sine, one of them
		// turned over: cos(a + pi / 2) is -sin(a))
		float normal_sine = normal_side * sqrt(max(1.0 - normal_cosine * normal_cosine, 0.0));
		// The highest horizons each way (their cosines from the view),
		// from the lowest the facing allows (the surface itself)
		float horizon_toward = -normal_sine;
		float horizon_away = normal_sine;
		float lowest_toward = horizon_toward;
		float lowest_away = horizon_away;
		for (int k = 0; k < OCCLUSION_STEPS; k++)
		{
			float s = (float(k) + step_offset) / float(OCCLUSION_STEPS);
			// (closer together near the pixel; never nearer than one half
			// size pixel: no finding itself)
			float offset = 2.0 + s * s * (radius_pixels - 2.0);
			ivec2 shift = ivec2(round(direction * offset));

			for (int way = 0; way < 2; way++)
			{
				ivec2 at = way == 0 ? pixel + shift : pixel - shift;

				if (at.x < 0 || at.y < 0 || at.x >= size.x || at.y >= size.y)
				{
					continue;
				}
				float there_depth;
				vec3 there = eye_point(at, size, there_depth) - point;

				if (there_depth >= 1.0)
				{
					continue;
				}
				// (its length and one over it, of the one square root)
				float there_inverse = inversesqrt(max(dot(there, there), 1e-10));
				float there_length = dot(there, there) * there_inverse;
				float there_cosine = dot(there, view) * there_inverse;
				float weight = clamp(there_length * falloff_multiplier + falloff_add, 0.0, 1.0);

				if (way == 0)
				{
					horizon_toward = max(horizon_toward, mix(lowest_toward, there_cosine, weight));
				}
				else
				{
					horizon_away = max(horizon_away, mix(lowest_away, there_cosine, weight));
				}
			}
		}
		// The horizons as angles (toward positive), no farther than square
		// to the facing; the cosine weighted arc between them
		float angle_toward = acos(clamp(horizon_toward, -1.0, 1.0));
		float angle_away = -acos(clamp(horizon_away, -1.0, 1.0));

		angle_toward = normal_angle + clamp(angle_toward - normal_angle, -0.5 * OCCLUSION_PI, 0.5 * OCCLUSION_PI);
		angle_away = normal_angle + clamp(angle_away - normal_angle, -0.5 * OCCLUSION_PI, 0.5 * OCCLUSION_PI);
		float arc_toward = (normal_cosine + 2.0 * angle_toward * normal_sine - cos(2.0 * angle_toward - normal_angle)) * 0.25;
		float arc_away = (normal_cosine + 2.0 * angle_away * normal_sine - cos(2.0 * angle_away - normal_angle)) * 0.25;

		visibility += projected_length * (arc_toward + arc_away);
	}
	visibility = clamp(visibility / float(OCCLUSION_SLICES), 0.0, 1.0);
	fragment_color = vec4(visibility, distance_eye, 0.0, 0.0);
}
