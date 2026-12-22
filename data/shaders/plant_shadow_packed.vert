#version 450
#extension GL_GOOGLE_include_directive : require

// The plants' shadow map pass for the packed vertices (the console's
// vertices 16): plant_shadow_vertex.glsl with PACKED_VERTICES

#define PACKED_VERTICES
#include "plant_shadow_vertex.glsl"
