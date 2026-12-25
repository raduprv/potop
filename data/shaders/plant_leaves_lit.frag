#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .table.shadows variant: the local lights cast
// shadows by rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif

// A plant's leaves lit after their depth was drawn (objects.leaves_prepass:
// the depth tested equal, before the shader; nothing discarded):
// plant_body.glsl

#define PLANT_LEAVES
#define PLANT_LEAVES_LIT
#include "plant_body.glsl"
