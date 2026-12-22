#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// The moss under water's shells for the packed vertices (the console's
// vertices 16): prop_shell_vertex.glsl with PACKED_VERTICES

#define PACKED_VERTICES
#include "prop_shell_vertex.glsl"
