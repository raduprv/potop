#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .shadows variant: the local lights cast shadows by
// rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif
#extension GL_EXT_control_flow_attributes : require
// The materials from the material map (render.material_map on)
#define MATERIAL_MAP
#include "terrain_body.glsl"
