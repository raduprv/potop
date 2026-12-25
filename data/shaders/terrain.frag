#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .shadows variant: the local lights cast shadows by
// rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif
// The materials worked out per pixel (render.material_map off)
#include "terrain_body.glsl"
