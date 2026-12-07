#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "impostor.glsl"

// An impostor's shadow (impostor_shadow.vert): the depth, where its
// picture is covered.

// (as impostor.frag's: coarser, a picture's neighbours in the atlas run
// into it)
#define IMPOSTOR_MAXIMUM_LOD 3.0

layout(set = TEXTURE_SET, binding = 0) uniform sampler2DArray albedo_atlases;         // alpha: covered
layout(set = TEXTURE_SET, binding = 1) uniform sampler2DArray plant_albedo_atlases;

layout(location = 0) in vec2 picture_point;
layout(location = 1) flat in ivec2 frame;
layout(location = 2) flat in vec2 picture_grid;
layout(location = 3) flat in int picture_layer;
layout(location = 4) flat in float leafy;

void main()
{
	bool plant = leafy < 0.0;
	float atlas_size = float(plant ? textureSize(plant_albedo_atlases, 0).x : textureSize(albedo_atlases, 0).x);
	vec2 texel_ddx = dFdx(picture_point) * 0.5 * atlas_size / picture_grid.x;
	vec2 texel_ddy = dFdy(picture_point) * 0.5 * atlas_size / picture_grid.x;
	float lod = clamp(0.5 * log2(max(dot(texel_ddx, texel_ddx), dot(texel_ddy, texel_ddy))), 0.0, IMPOSTOR_MAXIMUM_LOD);
	vec3 at = vec3(impostor_atlas_uv(frame, picture_point, picture_grid), float(picture_layer));
	float covered = plant ? textureLod(plant_albedo_atlases, at, lod).a : textureLod(albedo_atlases, at, lod).a;

	// (a crown's many small gaps, averaged in the coarse levels: kept)
	if (covered < 0.35)
	{
		discard;
	}
}
