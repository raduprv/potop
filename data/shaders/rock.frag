#version 460
#extension GL_GOOGLE_include_directive : require
// (LIGHT_SHADOWS, the .table.shadows variant: the local lights cast
// shadows by rays, lights.glsl)
#ifdef LIGHT_SHADOWS
#extension GL_EXT_ray_query : require
#endif
#include "common.glsl"
#include "scene.glsl"

// The rocks' fragment shader (stone, of any shape: boulders, ledges, walls,
// tors): the props', and besides what is stone's own (prop_body.glsl, ROCK)

#define ROCK
#include "prop_body.glsl"
