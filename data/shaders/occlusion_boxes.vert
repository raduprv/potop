#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// The occlusion culling's boxes where they stand in the world (the
// console's check_hiz: objects_draw_occlusion_debug): each box the camera's
// culling looked at (objects_cull.comp's occlusion_buffer), its twelve
// edges as lines, and a white line from its object's origin to its middle;
// an instance a record, two vertices a line. Red: hidden
// by the last frame's depth; green: let be drawn; blue: in view and not
// judged (reaching behind the eye, or too wide on the screen), drawn. Drawn for the eye as it
// is now, the boxes those of the cull that was held.
//
// What is tiny (limits.y above 0; objects.tiny_boxes_pixels): instead a
// frame on the screen round each object drawn that small, itself as it is:
// red the smallest, yellow near the limit; two pixels thick, never smaller
// than TINY_FRAME_PIXELS, a little nearer the eye than the object (the
// grass and the ground right by it do not hide it).

layout(std430, set = TEXTURE_SET, binding = 0) readonly buffer occlusion_buffer
{
	uint occlusion_count;
	uint occlusion_unused[3];
	vec4 occlusion_records[];
};

layout(std140, set = UNIFORM_SET, binding = 1) uniform boxes_block
{
	vec4 limits;                   // x: the most records; y: 1 the tiny ones' frames; z, w: the scene's width and height (pixels)
};

layout(location = 0) out vec4 line_color;

// (objects_cull.comp's: vec4s a record)
const uint RECORD_VECTORS = 7u;
// Half a side of a tiny object's frame, at least
const float TINY_FRAME_PIXELS = 6.0;

void main()
{
	// An edge: from a corner along one of the box's three sides, each side
	// from its four corners (the other two sides' ends)
	const ivec2 others[3] = ivec2[3](ivec2(1, 2), ivec2(0, 2), ivec2(0, 1));
	uint record = uint(gl_InstanceIndex);
	int edge = gl_VertexIndex >> 1;
	int side = min(edge / 4, 2);
	int start = edge % 4;

	if (record >= min(occlusion_count, uint(limits.x)))
	{
		line_color = vec4(0.0);
		gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
		return;
	}
	if (limits.y > 0.5)
	{
		vec4 size = occlusion_records[RECORD_VECTORS * record + 2u];
		vec3 middle = occlusion_records[RECORD_VECTORS * record + 3u].xyz;
		// (the frame's corner, round it: two frames, one in the other)
		int turn = (edge % 4 + (gl_VertexIndex & 1)) % 4;
		vec2 way = vec2(turn == 1 || turn == 2 ? 1.0 : -1.0, turn >= 2 ? 1.0 : -1.0);
		float half_side = max(0.5 * size.x + 3.0, TINY_FRAME_PIXELS) - (edge >= 4 ? 1.0 : 0.0);

		// (the other lines, and any other view's record: none)
		if (edge >= 8 || size.w < 2.5)
		{
			line_color = vec4(0.0);
			gl_Position = vec4(2.0, 2.0, 2.0, 1.0);
			return;
		}
		line_color = vec4(1.0, 0.9 * clamp(size.x / max(size.y, 0.001), 0.0, 1.0), 0.0, 1.0);
		gl_Position = world_to_clip(mix(middle, eye_position, 0.08));
		gl_Position.xy += way * half_side * 2.0 / max(limits.zw, vec2(1.0)) * gl_Position.w;
		return;
	}
	vec3 corner = occlusion_records[RECORD_VECTORS * record + 3u].xyz;
	vec3 sides[3] = vec3[3](occlusion_records[RECORD_VECTORS * record + 4u].xyz, occlusion_records[RECORD_VECTORS * record + 5u].xyz,
		occlusion_records[RECORD_VECTORS * record + 6u].xyz);
	float judged = occlusion_records[RECORD_VECTORS * record + 2u].w;
	vec3 origin = vec3(occlusion_records[RECORD_VECTORS * record + 3u].w, occlusion_records[RECORD_VECTORS * record + 4u].w,
		occlusion_records[RECORD_VECTORS * record + 5u].w);
	vec3 point = corner + ((start & 1) != 0 ? sides[others[side].x] : vec3(0.0)) + ((start & 2) != 0 ? sides[others[side].y] : vec3(0.0))
		+ ((gl_VertexIndex & 1) != 0 ? sides[side] : vec3(0.0));

	// (1 hidden, 0 let be drawn, 2 in view and not judged)
	line_color = judged > 1.5 ? vec4(0.25, 0.55, 1.0, 0.95) : (judged > 0.5 ? vec4(1.0, 0.15, 0.1, 0.95) : vec4(0.2, 1.0, 0.3, 0.6));
	// The thirteenth line: from where the object itself stands (its origin,
	// what its place on the map is the place of) to the box's middle; white
	if (edge >= 12)
	{
		point = (gl_VertexIndex & 1) != 0 ? corner + 0.5 * (sides[0] + sides[1] + sides[2]) : origin;
		line_color = vec4(1.0, 1.0, 1.0, 0.95);
	}
	gl_Position = world_to_clip(point);
}
