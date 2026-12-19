#version 450
#extension GL_GOOGLE_include_directive : require

// A plant's leaves lit after their depth was drawn (objects.leaves_prepass:
// the depth tested equal, before the shader; nothing discarded):
// plant_body.glsl

#define PLANT_LEAVES_LIT
#include "plant_body.glsl"
