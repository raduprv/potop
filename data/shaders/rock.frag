#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "scene.glsl"

// The rocks' fragment shader (stone, of any shape: boulders, ledges, walls,
// tors): the props', and besides what is stone's own (prop_body.glsl, ROCK)

#define ROCK
#include "prop_body.glsl"
