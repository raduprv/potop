#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// 3D object vertex shader for the packed vertices (a trial, the console's
// vertices 16): object_vertex.glsl with PACKED_VERTICES

#define PACKED_VERTICES
#include "object_vertex.glsl"
