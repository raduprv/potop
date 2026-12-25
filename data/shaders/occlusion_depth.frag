#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "occlusion_depth.glsl"

// The ambient occlusion's small copy of the scene's depth, all its levels
// in one pass (occlusion_depth.glsl, ambient_occlusion.h)

layout(set = TEXTURE_SET, binding = 0) uniform sampler2D depth_texture;

layout(std140, set = UNIFORM_SET, binding = 1) uniform occlusion_block
{
	vec4 occlusion_parameters;
	vec4 occlusion_size;           // the scene's width and height, the half size target's
	vec4 occlusion_frame;          // x: the frame (0..15)
	vec4 occlusion_quick;
};

layout(location = 0) in vec2 screen_point;

layout(location = 0) out float depth_out;

void main()
{
	ivec2 size = ivec2(occlusion_size.xy);
	ivec2 half_size = ivec2(occlusion_size.zw);
	ivec2 at = ivec2(gl_FragCoord.xy);
	int level = 0;

	if (at.x >= half_size.x)
	{
		level = 1;
		while (level < OCCLUSION_DEPTH_LEVELS - 1 && at.y >= occlusion_depth_origin(level + 1, half_size).y)
		{
			level++;
		}
	}
	ivec2 texel = at - occlusion_depth_origin(level, half_size);

	// (beside the levels: never read)
	depth_out = 1.0;
	if (all(lessThan(texel, occlusion_depth_size(level, half_size))))
	{
		depth_out = texelFetch(depth_texture, min(occlusion_depth_pixel(texel, level, int(occlusion_frame.x)), size - 1), 0).r;
	}
}
