#version 450

// (the same place to the last bit whichever pipeline draws it: the
// leaves' depth first and then lit where it is equal, objects.leaves_prepass)
invariant gl_Position;
#extension GL_GOOGLE_include_directive : require

// A plant's vertex shader: plant_vertex.glsl

#include "plant_vertex.glsl"
