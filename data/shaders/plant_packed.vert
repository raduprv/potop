#version 450

// (the same place to the last bit whichever pipeline draws it: the
// leaves' depth first and then lit where it is equal, objects.leaves_prepass)
invariant gl_Position;
#extension GL_GOOGLE_include_directive : require

// A plant's vertex shader for the packed vertices (a trial, the console's
// vertices 16): plant_vertex.glsl with PACKED_VERTICES

#define PACKED_VERTICES

#include "plant_vertex.glsl"
