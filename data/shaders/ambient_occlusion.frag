#version 460
#extension GL_GOOGLE_include_directive : require
// (OCCLUSION_RAYS: the variant that asks the scene's structure by a ray,
// ambient_occlusion.frag.rays.spv; a trial, the console's rays ao)
#ifdef OCCLUSION_RAYS
#extension GL_EXT_ray_query : require
#extension GL_EXT_buffer_reference : require
#extension GL_EXT_nonuniform_qualifier : require
#endif
#include "common.glsl"
#include "scene.glsl"
#ifdef OCCLUSION_RAYS
// (the scene's structure: where gpu_table_rays puts it)
layout(set = 4, binding = 2) uniform accelerationStructureEXT scene_rays;
// (the texture table: common.glsl, TABLE_SET)
layout(set = 4, binding = 0) uniform sampler2D table_textures[];
// What a ray needs of a triangle it met in a cut out part of a model (a
// leaf's card): the part's indices and the model's vertices where they are
// in the card's memory (eight floats a vertex, its last two the picture's
// coordinates), and the picture's slot in the table. A model's parts side
// by side, RAY_PARTS_A_MODEL a model, by the number its instance carries
// (objects.c, ray_part_record_t and OBJECTS_RAY_PARTS_A_MODEL)
#define RAY_PARTS_A_MODEL 16u
#define RAY_VERTEX_FLOATS 8u
// (its vertices the packed ones, object_model.h's OBJECT_MODEL_PACKED_BYTES:
// five words each, the uv two 16 bit numbers in the fourth)
#define RAY_PACKED_WORDS 5u
#define RAY_LOOK_PACKED 0x10000000u
#define RAY_NO_SLOT 0xFFFFFFFFu
// (the picture is read where it is about this many texels wide: a soft
// shade wants the leaf's shape, not its edge, and a small level is quick)
#define RAY_PICTURE_LEVELS 9
layout(buffer_reference, std430, buffer_reference_align = 4) readonly buffer ray_index_words
{
	uint words[];
};
struct ray_part_t
{
	ray_index_words indices;
	ray_index_words vertices;      // (words too: floats' bits, or the packed vertices')
	uint slot;
	uint look;
	float uv_least_u;              // the packed ones': what takes a uv out of 0..1 of the model's range
	float uv_least_v;
	float uv_range_u;
	float uv_range_v;
};
layout(std430, set = TEXTURE_SET, binding = 1) readonly buffer ray_part_buffer
{
	ray_part_t ray_parts[];
};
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
#ifdef OCCLUSION_COPY
// (the variant that searches the depth's small copy, where what lies side by
// side is read side by side: ambient_occlusion.frag.copy.spv)
layout(set = TEXTURE_SET, binding = 1) uniform sampler2D depth_copy;
#include "occlusion_depth.glsl"
#endif

layout(std140, set = UNIFORM_SET, binding = 1) uniform occlusion_block
{
	vec4 occlusion_parameters;     // x: radius (m), y: the distance it is gone at (m), z: strength, w: 1 if the shadow maps are bound
	vec4 occlusion_size;           // the scene's width and height, the half size target's
	vec4 occlusion_frame;          // x: the frame (0..15: the pattern's turn), y: 1 if there is a history
	vec4 occlusion_quick;          // (ambient_occlusion_apply.frag's); the rays' variant: z how far a ray goes (m), w how much a far hit hides (0: none, the near ones alone)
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

#ifdef OCCLUSION_RAYS
// Whether the triangle a ray has come to (the query's candidate, of a cut
// out part) is there where the ray meets it: its picture's alpha there,
// as the part is drawn
bool ray_card_there(rayQueryEXT query)
{
	uint part_number = uint(rayQueryGetIntersectionInstanceCustomIndexEXT(query, false)) * RAY_PARTS_A_MODEL
		+ uint(rayQueryGetIntersectionGeometryIndexEXT(query, false));
	uint slot = ray_parts[part_number].slot;

	if (slot == RAY_NO_SLOT)
	{
		return true;
	}
	ray_index_words indices = ray_parts[part_number].indices;
	ray_index_words vertices = ray_parts[part_number].vertices;
	uint first = 3u * uint(rayQueryGetIntersectionPrimitiveIndexEXT(query, false));
	vec2 weights = rayQueryGetIntersectionBarycentricsEXT(query, false);
	vec2 corners[3];

	if ((ray_parts[part_number].look & RAY_LOOK_PACKED) != 0u)
	{
		vec2 least = vec2(ray_parts[part_number].uv_least_u, ray_parts[part_number].uv_least_v);
		vec2 range = vec2(ray_parts[part_number].uv_range_u, ray_parts[part_number].uv_range_v);

		for (int corner = 0; corner < 3; corner++)
		{
			uint word = vertices.words[indices.words[first + uint(corner)] * RAY_PACKED_WORDS + 3u];

			corners[corner] = vec2(float(word & 0xFFFFu), float(word >> 16)) / 65535.0 * range + least;
		}
	}
	else
	{
		for (int corner = 0; corner < 3; corner++)
		{
			uint at = indices.words[first + uint(corner)] * RAY_VERTEX_FLOATS + 6u;

			corners[corner] = vec2(uintBitsToFloat(vertices.words[at]), uintBitsToFloat(vertices.words[at + 1u]));
		}
	}
	vec2 uv = corners[0] * (1.0 - weights.x - weights.y) + corners[1] * weights.x + corners[2] * weights.y;
	float level = float(max(textureQueryLevels(table_textures[nonuniformEXT(slot)]) - RAY_PICTURE_LEVELS, 0));

	// (a small level's alpha is spread thin: kept up as the plants' own
	// shader does, plant_body.glsl)
	return textureLod(table_textures[nonuniformEXT(slot)], uv, level).a * (1.0 + 0.25 * level) >= 0.5;
}
#endif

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
	// Its facing, from its neighbors' points
	vec3 across = surface_step(pixel, ivec2(1, 0), size, point, depth);
	vec3 along = surface_step(pixel, ivec2(0, 1), size, point, depth);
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
		// (no farther than what it meets can hide anything: the radius
		// alone, where the sky's share is none. A ray goes on through a
		// leaf's holes, asked of every card on its way: its length is
		// not free)
		float reach = occlusion_quick.w > 0.0 ? max(occlusion_quick.z, near_radius) : near_radius;
		float hidden = 0.0;
		rayQueryEXT query;

		// (a cut out part's triangle, a leaf's card: its picture says
		// whether the ray met a leaf there or went through a hole. The
		// solid parts' are taken as hit without asking)
		// (fronts alone, of the instances that are one sided: the ground,
		// not met from beneath. Every other is met from both sides)
		rayQueryInitializeEXT(query, scene_rays, gl_RayFlagsCullBackFacingTrianglesEXT, 0xFF, origin, 0.0, direction, reach);
		while (rayQueryProceedEXT(query))
		{
			if (rayQueryGetIntersectionTypeEXT(query, false) == gl_RayQueryCandidateIntersectionTriangleEXT
				&& ray_card_there(query))
			{
				rayQueryConfirmIntersectionEXT(query);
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
	// A pixel's step on the screen as a step in the world, at this depth
	// (how far a point is divided by goes by its depth alone: even steps)
	float point_divisor = depth * eye_point_depth.w + eye_point_rest.w;
	vec3 column_step = eye_point_column.xyz / point_divisor;
	vec3 row_step = eye_point_row.xyz / point_divisor;
	// The slices' directions on the screen (pixels: x right, y down): the
	// first by the pattern, each next a third of a half turn on
	float first_angle = slice_turn * OCCLUSION_PI / float(OCCLUSION_SLICES);
	vec2 direction = vec2(cos(first_angle), sin(first_angle));
	const vec2 slice_step = vec2(cos(OCCLUSION_PI / float(OCCLUSION_SLICES)), sin(OCCLUSION_PI / float(OCCLUSION_SLICES)));
	float visibility = 0.0;
#ifdef OCCLUSION_COPY
	ivec2 half_size = ivec2(occlusion_size.zw);
#endif

	for (int slice = 0; slice < OCCLUSION_SLICES; slice++, direction = vec2(direction.x * slice_step.x - direction.y * slice_step.y,
		direction.x * slice_step.y + direction.y * slice_step.x))
	{
		// The direction in the world: toward the point a little that way on the
		// screen at the same depth, square to the view (the slice's plane
		// holds the view and this)
		vec3 aside = (direction.x * column_step + direction.y * row_step) * 4.0;
		vec3 slice_direction = aside - view * dot(aside, view);

		if (dot(slice_direction, slice_direction) < 1e-12)
		{
			visibility += 1.0;
			continue;
		}
		slice_direction = normalize(slice_direction);
		// The facing in the slice's plane: its angle from the view, toward
		// slice_direction positive
		// (of two one long and square to each other: one long)
		vec3 axis = cross(slice_direction, view);
		vec3 projected_normal = normal - axis * dot(normal, axis);
		float projected_length = length(projected_normal);

		if (projected_length < 1e-4)
		{
			visibility += 1.0;
			continue;
		}
		float normal_cosine = clamp(dot(projected_normal, view) / projected_length, -1.0, 1.0);
		float normal_side = sign(dot(projected_normal, slice_direction));
		// (the facing's angle's sine, of its cosine; the horizons a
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
#ifdef OCCLUSION_COPY
			// (in half size pixels; the farther, the coarser the level: its
			// texels no wider than an eighth of the way there)
			float half_offset = offset * 0.5;
			ivec2 shift = ivec2(round(direction * half_offset));
			int level = clamp(findMSB(int(half_offset)) - 3, 0, OCCLUSION_DEPTH_LEVELS - 1);
			int half_texel = (1 << level) >> 1;
			ivec2 level_origin = occlusion_depth_origin(level, half_size);
#else
			ivec2 shift = ivec2(round(direction * offset));
#endif

			for (int way = 0; way < 2; way++)
			{
#ifdef OCCLUSION_COPY
				ivec2 texel = ((way == 0 ? half_pixel + shift : half_pixel - shift) + half_texel) >> level;
				ivec2 at = occlusion_depth_pixel(texel, level, int(occlusion_frame.x));
#else
				ivec2 at = way == 0 ? pixel + shift : pixel - shift;
#endif

				if (at.x < 0 || at.y < 0 || at.x >= size.x || at.y >= size.y)
				{
					continue;
				}
#ifdef OCCLUSION_COPY
				float there_depth = texelFetch(depth_copy, level_origin + texel, 0).r;
				vec3 there = eye_point_at(at, there_depth) - point;
#else
				float there_depth;
				vec3 there = eye_point(at, size, there_depth) - point;
#endif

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
		// The horizons as angles (toward positive); the cosine weighted arc
		// between them. (No farther than square to the facing: they start
		// from there. The cosine of twice a horizon less the facing's
		// angle: of the cosines and sines there are already)
		horizon_toward = clamp(horizon_toward, -1.0, 1.0);
		horizon_away = clamp(horizon_away, -1.0, 1.0);
		float angle_toward = acos(horizon_toward);
		float angle_away = -acos(horizon_away);
		float twice_sine_toward = 2.0 * horizon_toward * sqrt(1.0 - horizon_toward * horizon_toward);
		float twice_sine_away = -2.0 * horizon_away * sqrt(1.0 - horizon_away * horizon_away);
		float turned_toward = (2.0 * horizon_toward * horizon_toward - 1.0) * normal_cosine + twice_sine_toward * normal_sine;
		float turned_away = (2.0 * horizon_away * horizon_away - 1.0) * normal_cosine + twice_sine_away * normal_sine;
		float arc_toward = (normal_cosine + 2.0 * angle_toward * normal_sine - turned_toward) * 0.25;
		float arc_away = (normal_cosine + 2.0 * angle_away * normal_sine - turned_away) * 0.25;

		visibility += projected_length * (arc_toward + arc_away);
	}
	visibility = clamp(visibility / float(OCCLUSION_SLICES), 0.0, 1.0);
	fragment_color = vec4(visibility, distance_eye, 0.0, 0.0);
}
