#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// The buildings' vertex shader for the packed vertices (a trial, the
// console's vertices 16): prop_vertex.glsl with BUILDING and PACKED_VERTICES

#define BUILDING
#define PACKED_VERTICES
#include "prop_vertex.glsl"
