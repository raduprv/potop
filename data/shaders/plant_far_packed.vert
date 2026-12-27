#version 460
// (as the other plants' vertex shaders: the same place to the last bit)
invariant gl_Position;
#extension GL_GOOGLE_include_directive : require

// A plant's far foliage and wood (triangles and prisms, tools/plant_grow.c's
// add_leaf_triangles, add_far_wood): plant_packed.vert's, but its tangent's
// three hold its colour, and all of the colour there is to it is worked out
// here, a vertex at a time (plant_far.frag reads no texture of it)

#define PACKED_VERTICES
#define PLANT_FAR

#include "plant_vertex.glsl"
