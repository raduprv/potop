// The actors' fur: a skin that grows hair (actor_format.h,
// ACTOR_FILE_HAS_FUR) drawn again and again, each time a little farther out
// (its shells), only where a hair is that high (actor_fur.vert, object.frag
// with FUR). The hairs are a picture made here, the same for all: laid on
// the skin as it stands, they stay on it however it bends. Near the eye
// many shells, farther off fewer, then the skin alone. The longest hairs,
// and the outline's, are faces of their own in the model.

#ifndef ACTOR_FUR_H
#define ACTOR_FUR_H

#include <stdint.h>

#define ACTOR_FUR_TEXELS 512               // the picture's side
#define ACTOR_FUR_TILE_METERS 0.16f        // and how much skin it covers (object.frag's FUR_TILE_METERS)
#define ACTOR_FUR_SHELLS_MOST 32

// The strands: RGBA, r how high the hair there reaches (its middle the
// highest: it is thinner towards its tip), g its shade, b its tuft's shade.
// It repeats
void actor_fur_strands(uint8_t *pixels);

// How many shells for one so far from the eye (meters, over its size), of
// so many near it; how much of the fur's height they have, 0 to 1 (it sinks
// into the skin before the last goes)
int actor_fur_shells(float distance_meters, int most, float *height_out);

#endif
