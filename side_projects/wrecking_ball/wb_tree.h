// A tree made up at random, for seeing how wood that grew together takes a
// knock: a trunk and boughs of short logs, each tapering on from the one
// under it, one wood along each (fiber links), the boughs grown from
// the trunk and the twigs from the boughs at knots, the trunk rooted in
// the ground (fiber to it).

#ifndef WB_TREE_H
#define WB_TREE_H

#include <stdint.h>

#include "wreck.h"

#define WB_TREE_LEAVES_MAX 768

// A leaf: only looks, a small green cube held by a piece of the tree (it
// moves with it, and goes when the piece goes or the fire reaches it)
typedef struct
{
	int piece;
	float offset[3];                   // in the piece's own frame
	float rotation[4];                 // its own turn, in the piece's frame
	float size;                        // half its side
	uint32_t color;
} wb_leaf_t;

// The tree's pieces and links added to a model (not finished: the caller
// calls wreck_model_finish), its foot at (x, foot_height, z), and its
// leaves (at most WB_TREE_LEAVES_MAX; how many in leaf_count); the same
// seed gives the same tree
void wb_tree_build(wreck_model_t *model, float x, float foot_height, float z, uint32_t seed, wb_leaf_t *leaves, int *leaf_count);

#endif
