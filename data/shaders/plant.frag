#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .table.shadows variant: the local lights cast
// shadows by rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif

// A plant's fragment shader: plant_body.glsl, the whole of it

#include "plant_body.glsl"
