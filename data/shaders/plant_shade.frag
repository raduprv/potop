#version 450
#extension GL_GOOGLE_include_directive : require

// A plant lit where its depth is the one already written (render.plant_prepass): plant_body.glsl

#define PLANT_SHADE_ONLY
#include "plant_body.glsl"
