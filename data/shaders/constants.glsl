// Constants the shaders share with the C side (materials.h, terrain.h);
// terrain_renderer.c checks at compile time that they still agree.

// The material map's ground byte (material_map.h: MATERIAL_GROUND_*)
#define MATERIAL_GROUND_NO_GRASS 1
#define MATERIAL_GROUND_HIDDEN 2
#define MATERIAL_GRASS 0
#define MATERIAL_DIRT 1
#define MATERIAL_ROCK 2
#define MATERIAL_SAND 3
#define MATERIAL_CLAY 4
#define MATERIAL_SNOW 5
#define MATERIAL_SILT 6
#define MATERIAL_NEEDLES 7
#define MATERIAL_LEAVES 8
#define MATERIAL_TRAMPLED 9
#define MATERIAL_TRAMPLED_DIRT 10
#define MATERIAL_ARID 11
#define MATERIAL_COUNT 12
// No material, a cover alone: a road there (materials.h)
// The map's cover byte as the card has it, where a road runs: the cover's
// number and this, or MATERIAL_ROAD where there is none (materials.h)
#define MATERIAL_ROAD_OVER 128
#define MATERIAL_ROAD 254
