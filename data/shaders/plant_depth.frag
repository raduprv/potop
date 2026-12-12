#version 450
#extension GL_GOOGLE_include_directive : require

// A plant's depth alone, not lit (the console's render_skip plant_light): plant_body.glsl

#define PLANT_DEPTH_ONLY
#include "plant_body.glsl"
