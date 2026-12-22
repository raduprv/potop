#version 450
#extension GL_GOOGLE_include_directive : require
#include "common.glsl"
#include "impostor.glsl"
#include "plant.glsl"
#define PLANT_BAKE
// (the vertices packed: object_model.h, where the draws have the texture table)
#define PACKED_BAKE
#include "impostor_bake.glsl"
