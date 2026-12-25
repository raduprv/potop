// The sky's occlusion, worked out per vertex (sky_occlusion.glsl): for what
// is drawn over and over on the same pixels (the plants' leaves, the
// impostors), where it changes slowly (a meter or so) and a pixel's own
// would cost many lookups. SKY_VERTEX_BINDING and the next: the occlusion,
// its layers. Wants the scene block.

layout(set = TEXTURE_SET, binding = SKY_VERTEX_BINDING) uniform sampler2D sky_occlusion_texture;      // the sky's light on the ground: rgb, the strongest how much of the sky it sees (sky_occlusion.h)
layout(set = TEXTURE_SET, binding = SKY_VERTEX_BINDING + 1) uniform sampler2D sky_layers_texture;     // RGBA8: the four layers in the air
#define SKY_OCCLUSION_NO_GROUND
#include "sky_occlusion.glsl"
