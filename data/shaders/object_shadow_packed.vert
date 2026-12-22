#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"

// The objects' shadow map pass for the packed vertices (the console's
// vertices 16): object_shadow_vertex.glsl with PACKED_VERTICES

#define PACKED_VERTICES
#include "object_shadow_vertex.glsl"
