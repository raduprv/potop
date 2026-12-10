#version 450
#extension GL_GOOGLE_include_directive : require

// The plants' overdraw (the console's plant_debug 14): plant_body.glsl, each fragment a step of colour

#define PLANT_OVERDRAW
#include "plant_body.glsl"
