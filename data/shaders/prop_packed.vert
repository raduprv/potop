#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// The props' vertex shader for the packed vertices (a trial: the stone's,
// the console's vertices 16): prop_vertex.glsl with PACKED_VERTICES

#define PACKED_VERTICES
#include "prop_vertex.glsl"
