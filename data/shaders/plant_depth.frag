#version 450
#extension GL_GOOGLE_include_directive : require

// A plant's depth alone, before it is lit (render.plant_prepass): plant_body.glsl

#define PLANT_DEPTH_ONLY
#include "plant_body.glsl"
