// A tree made up at random, for seeing how wood that grew together takes a
// knock: a trunk and boughs of short logs, each a little thinner than the
// one under it, one wood along each (fiber links), the boughs grown from
// the trunk and the twigs from the boughs at knots, the trunk rooted in
// the ground (fiber to it).

#ifndef WB_TREE_H
#define WB_TREE_H

#include <stdint.h>

#include "wreck.h"

// The tree's pieces and links added to a model (not finished: the caller
// calls wreck_model_finish), its foot at (x, foot_height, z); the same
// seed gives the same tree
void wb_tree_build(wreck_model_t *model, float x, float foot_height, float z, uint32_t seed);

#endif
