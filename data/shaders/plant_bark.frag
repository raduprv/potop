#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .table.shadows variant: the local lights cast
// shadows by rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif

// A plant's wood (the plants' pipeline that cuts nothing out): plant_body.glsl

#define PLANT_BARK
#include "plant_body.glsl"
