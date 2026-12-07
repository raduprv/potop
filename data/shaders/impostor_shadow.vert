#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "impostor.glsl"

// An impostor's shadow (the far shadow map; see src/impostors.h): the
// object's picture taken from nearest the sun's side, on a square across
// that picture's own way, cut out by the picture's cover
// (impostor_shadow.frag). What the sun sees of a tree is the outline of its
// shadow, and the far map's texels are a meter and more: two triangles a
// tree, not its mesh.
//
// Drawn instanced from the objects' culling, as impostor.vert's are.

#include "shadow_pass.glsl"

layout(location = 0) in vec4 instance_placement;         // x, y, z of the origin, size
layout(location = 1) in vec4 instance_rotation;          // quaternion (x, y, z, w)
layout(location = 3) in vec4 sphere;                     // its model's bounding sphere (center, radius; model units)
layout(location = 4) in vec2 picture;                    // its layer in its kind's arrays; how leafy (a plant's -1)

layout(location = 0) out vec2 picture_point;             // the point on the picture (-1..1)
layout(location = 1) flat out ivec2 frame;               // the picture
layout(location = 2) flat out vec2 picture_grid;         // pictures across, down the atlas
layout(location = 3) flat out int picture_layer;
layout(location = 4) flat out float leafy;

void main()
{
	vec2 corner = vec2((gl_VertexIndex & 1) != 0 ? 1.0 : -1.0, (gl_VertexIndex & 2) != 0 ? 1.0 : -1.0);
	float size = instance_placement.w;
	vec3 center = instance_placement.xyz + impostor_rotate(instance_rotation, sphere.xyz) * size;
	float radius = sphere.w * size;
	// Towards the sun: the way along which a point stays on its texel
	// (across both of the map's axes), the depth growing less
	vec3 across_x = vec3(light_view_projection[0][0], light_view_projection[1][0], light_view_projection[2][0]);
	vec3 across_y = vec3(light_view_projection[0][1], light_view_projection[1][1], light_view_projection[2][1]);
	vec3 along = vec3(light_view_projection[0][2], light_view_projection[1][2], light_view_projection[2][2]);
	vec3 sun = normalize(cross(across_x, across_y));
	vec3 toward;
	vec3 direction;
	vec3 right;
	vec3 up;

	if (dot(along, sun) > 0.0)
	{
		sun = -sun;
	}
	// ...in the model's axes: the picture taken from nearest there
	toward = normalize(impostor_rotate(vec4(-instance_rotation.xyz, instance_rotation.w), sun));
	if (picture.y < 0.0)
	{
		float azimuth = atan(toward.z, toward.x);
		float height = clamp(asin(clamp(toward.y, -1.0, 1.0)), 0.0, radians(IMPOSTOR_PLANT_HIGHEST_DEGREES));

		frame = ivec2(int(floor(fract(azimuth / 6.2831853 + 1.0) * float(IMPOSTOR_PLANT_AZIMUTHS) + 0.5)) % IMPOSTOR_PLANT_AZIMUTHS,
			clamp(int(floor(height / radians(IMPOSTOR_PLANT_HIGHEST_DEGREES) * float(IMPOSTOR_PLANT_ELEVATIONS - 1) + 0.5)), 0,
				IMPOSTOR_PLANT_ELEVATIONS - 1));
		direction = impostor_plant_direction(frame);
		picture_grid = vec2(IMPOSTOR_PLANT_AZIMUTHS, IMPOSTOR_PLANT_ELEVATIONS);
	}
	else
	{
		vec2 grid = (impostor_hemi_encode(toward) * 0.5 + 0.5) * float(IMPOSTOR_GRID - 1);

		frame = clamp(ivec2(floor(grid + 0.5)), ivec2(0), ivec2(IMPOSTOR_GRID - 1));
		direction = impostor_frame_direction(frame);
		picture_grid = vec2(IMPOSTOR_GRID);
	}
	// The square: the picture's own, through the sphere's middle
	impostor_basis(direction, right, up);
	picture_point = corner;
	picture_layer = int(floor(picture.x));
	leafy = picture.y;
	gl_Position = light_view_projection
		* vec4(center + impostor_rotate(instance_rotation, (corner.x * right + corner.y * up) * radius), 1.0);
}
