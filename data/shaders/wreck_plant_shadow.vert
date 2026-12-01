#version 450
#extension GL_GOOGLE_include_directive : require

// A breakable tree's own mesh while it stands, in a shadow map as the plant
// it was: plant_shadow_vertex.glsl's WRECK_SKIN

#define WRECK_SKIN
#include "plant_shadow_vertex.glsl"
