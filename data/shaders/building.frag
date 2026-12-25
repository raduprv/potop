#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .table.shadows variant: the local lights cast
// shadows by rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif
#include "common.glsl"
#include "scene.glsl"

// The buildings' fragment shader (OBJECT_MATERIAL_AGED): the props', and
// besides aged by the weathering baked per vertex and the world (prop_body.glsl)

#define BUILDING
#include "prop_body.glsl"
