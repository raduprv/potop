#version 460
#extension GL_EXT_ray_query : require
// (the scene's structure: where gpu_table_rays puts it)
layout(set = 4, binding = 2) uniform accelerationStructureEXT scene_rays;
layout(location = 0) out vec4 color;
void main()
{
	// A ray a texel, along z, from the texel's place across the target
	// (x from -1 to 1): green and its instance's number where it hits,
	// blue where it does not
	float x = gl_FragCoord.x / 8.0 * 2.0 - 1.0;
	rayQueryEXT query;

	rayQueryInitializeEXT(query, scene_rays, gl_RayFlagsTerminateOnFirstHitEXT | gl_RayFlagsOpaqueEXT | gl_RayFlagsCullBackFacingTrianglesEXT, 0xFF, vec3(x, 0.1, -5.0), 0.0,
		vec3(0.0, 0.0, 1.0), 100.0);
	while (rayQueryProceedEXT(query))
	{
	}
	if (rayQueryGetIntersectionTypeEXT(query, true) == gl_RayQueryCommittedIntersectionTriangleEXT)
	{
		color = vec4(float(rayQueryGetIntersectionInstanceCustomIndexEXT(query, true)) * 20.0 / 255.0, 200.0 / 255.0, 0.0, 1.0);
	}
	else
	{
		color = vec4(0.0, 0.0, 50.0 / 255.0, 1.0);
	}
}
