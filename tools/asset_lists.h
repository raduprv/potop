// What tools/make_assets.c makes that no recipe says: the textures of
// tools/potop_texture (and of tools/potop_house), the plants' pictures of
// tools/potop_twig, the animals. Included by it alone.

#ifndef ASSET_LISTS_H
#define ASSET_LISTS_H

typedef struct
{
	const char *name;                      // data/textures/NAME.png (data/props/textures/NAME_color.png with --house)
	const char *kind;                      // potop_texture's
	const char *options;                   // the rest of its command line, a space between
	const char *made;                      // a file that says it is made, under data/ (NULL: by the name)
} listed_texture_t;

// Each texture's meters must match its tiling_meters (or
// macro_tiling_meters) in data/materials.ini, and its name be the one
// there. A wet texture takes the same kind of options and the same seed as
// its dry one, so its cracks, ripples and clods lie in the same places (it
// turns wet in place).
static const listed_texture_t listed_textures[] =
{
	// Sand: dry, and soaked (same seed: the same ripples)
	{ "sand_01", "sand", "--seed 1 --meters 2", NULL },
	{ "wet_sand_01", "wet_sand", "--seed 1 --meters 2", NULL },
	// Clay: dry and cracked; mud is the same clay soaked (same seed, meters
	// and plates: its seams lie on the cracks)
	{ "clay_01", "clay", "--seed 1 --meters 3", NULL },
	{ "mud_01", "mud", "--seed 1 --meters 3", NULL },
	// Silt, what a flood leaves: the same, thinner (its plates smaller); wet_silt_01
	// is materials.ini's wet_texture for it
	{ "silt_01", "clay", "--seed 3 --meters 2 --plates 0.15 --color 0.54,0.44,0.34", NULL },
	{ "wet_silt_01", "mud", "--seed 3 --meters 2 --plates 0.15 --color 0.38,0.30,0.225", NULL },
	// Bare earth, dry and soaked
	{ "dirt_01", "dirt", "--seed 1 --meters 2", NULL },
	// Red earth (the US Southwest's): between the desert and the woods
	{ "red_earth_01", "red_earth", "--seed 1 --meters 2", NULL },
	{ "wet_dirt_01", "wet_dirt", "--seed 1 --meters 2", NULL },
	// Grass
	{ "grass_01", "grass", "--seed 1 --meters 2", NULL },
	// A meadow's ground: its bare earth, and the same earth under tall grass (the
	// same seed and meters: the same clods and stones in the same places)
	{ "earth_01", "earth", "--seed 1 --meters 4", NULL },
	{ "turf_01", "turf", "--seed 1 --meters 4", NULL },
	// A dry land's (the soil arid)
	{ "arid_01", "arid", "--seed 1 --meters 4", NULL },
	// What lies under things (the material map's covers): a conifer's needles,
	// a broadleaved tree's leaves, trampled earth round houses
	{ "needles_01", "needles", "--seed 1 --meters 2", NULL },
	{ "leaves_01", "leaves", "--seed 1 --meters 4", NULL },
	{ "trampled_01", "trampled", "--seed 1 --meters 2", NULL },
	// A cart road's beaten earth
	{ "road_dirt_01", "road_dirt", "--seed 1 --meters 4", NULL },
	// The stones lying about: six kinds, small pictures
	{ "pebble", "pebbles", "--size 256 --seed 1", "textures/pebble_granite.png" },
	// Snow (an overlay: its _mask.png, where it settles first)
	{ "snow_01", "snow", "--seed 1 --meters 4", NULL },
	// A mountain's rock: the stone up close, the beds from afar (its macro
	// texture), the big relief of its faces
	{ "stone_01", "stone", "--seed 1 --meters 4", NULL },
	{ "rock_01", "rock", "--seed 1 --meters 24", NULL },
	{ "rock_relief", "relief", "--seed 1 --meters 96", "textures/rock_relief_height.png" },
	// A dead broadleaf's bark: stumps and fallen logs (plant_plans/stump_*.plant)
	{ "bark_dead", "bark_dead", "--seed 1 --meters 1", NULL },
	// and the wood gone to brown rot inside a broken one
	{ "rotten_wood", "rotten_wood", "--seed 1 --meters 0.5", NULL },
	// A living broadleaf's bark (oak, ash): ridges in a net of long furrows
	{ "bark_oak", "bark_oak", "--seed 1 --meters 1", NULL },
	// A horse chestnut's: narrow ridges broken into blocks, thick flaking scales
	{ "bark_chestnut", "bark_chestnut", "--seed 2 --meters 1", NULL },
	// A bald cypress's: long torn strips, ocher and red brown between them
	{ "bald_cypress_bark", "bark_cypress", "--seed 1 --meters 2.2", NULL },
	// A linden's: narrow ridges broken short, gray beige, algae
	{ "bark_linden", "bark_linden", "--seed 3 --meters 1", NULL },
	// A (black) poplar's: long straight broad ridges, deep furrows, gray
	{ "bark_poplar", "bark_poplar", "--seed 4 --meters 1.5", NULL },
	// A hornbeam's: smooth silver gray, flecked, thin cracks up it, some orange inside
	{ "bark_hornbeam", "bark_hornbeam", "--seed 5 --meters 1", NULL },
	// A (silver) birch's: chalk white, dark dashes across, black blotches, peeling strips
	{ "bark_birch", "bark_birch", "--seed 6 --meters 1", NULL },
	// A sycamore maple's: smooth pale gray, flaking in plates to buff under them
	{ "bark_maple", "bark_maple", "--seed 1 --meters 1", NULL },
	// A pine's: plates like islands, flaked to the orange, in crumbly furrows
	{ "pine_bark", "bark_pine", "--seed 1 --meters 1.5", NULL },
	// A Norway spruce's: thin rounded gray brown scales, many deep
	{ "spruce_bark", "bark_spruce", "--seed 1 --meters 1", NULL },
	// A willow's: long torn sheets over one another, gray brown, olive, orange brown between them
	{ "bark_willow", "bark_willow", "--seed 1 --meters 1.5", NULL },
	// A cherry's: red brown, long tan lenticels across it, skin coming loose, broken up it
	{ "bark_cherry", "bark_cherry", "--seed 1 --meters 1", NULL },
	// A thuja's: long flat strips, gray, mauve, olive, thin red brown furrows, pink where a sheet came off
	{ "thuja_bark", "bark_thuja", "--seed 1 --meters 1", NULL },
	// A plane tree's: a patchwork, olive, white, cream and orange under mauve sheets and gray scales
	{ "bark_plane", "bark_plane", "--seed 1 --meters 1.5", NULL },
	// A desert shrub's (creosote, sagebrush): thin gray stems, fine fibres and shallow dark fissures up them
	{ "bark_shrub", "bark_shrub", "--seed 1 --meters 0.3", NULL },
	// A date palm's trunk: its old leaves' bases over one another in spirals, their stalks cut off, fibre between them
	{ "bark_date_palm", "bark_date_palm", "--seed 1 --meters 0.8", NULL },
	// Dead wood, long dead: bark gone, bleached silver gray, checked along its grain
	{ "deadwood", "deadwood", "--seed 1 --meters 0.4", NULL },
	// A beech's bark: smooth silver gray, mottled, its eyes (the chevrons fallen branches left), algae and lichen
	{ "bark_beech", "bark_beech", "--seed 1 --meters 1", NULL },
	// Cacti: a ribbed one's skin (one rib across, its areoles up the crest) and a prickly pear's pad
	{ "cactus_ribbed", "cactus_ribbed", "--seed 1 --meters 0.1", NULL },
	{ "cactus_pad", "cactus_pad", "--seed 1 --meters 0.25", NULL },
	// Basalt columns' face (the props', triplanar): weathered gray-buff, fine grained, gas bubbles, olivine specks, rust
	{ "basalt_face", "basalt_face", "--seed 1 --meters 4", NULL },
	// The houses' plaster, each color its own wall (data/props/textures/)
	{ "house_plaster", "plaster", "--house", NULL },
	{ "house_plaster_salmon", "plaster_salmon", "--house", NULL },
	{ "house_plaster_sage", "plaster_sage", "--house", NULL },
	{ "house_plaster_ochre", "plaster_ochre", "--house", NULL },
	{ "house_plaster_blue", "plaster_blue", "--house", NULL },
	{ "house_plaster_cream", "plaster_cream", "--house", NULL },
	{ "house_plaster_pink", "plaster_pink", "--house", NULL },
	// Their roofs: split shingles, old ones near black, and big silver and amber ones
	{ "house_roof_shingle_dark", "roof_shingle_dark", "--house", NULL },
	{ "house_roof_shingle", "roof_shingle", "--house", NULL },
	// Clay daub over woven rods (their hearths' hoods)
	{ "clay_daub", "clay_daub", "--house", NULL },
	// Coursed limestone: the houses' stone bases
	{ "coursed_limestone", "coursed", "--meters 4 --house", NULL },
	// Hewn logs and beams, dark
	{ "hewn_log_dark", "hewn_log_dark", "--house", NULL },
	// Forged iron: hinges, straps, tools
	{ "forged_iron", "forged_iron", "--house", NULL },
	// Worked oak: doors, furniture, carved posts
	{ "carved_oak", "carved_oak", "--house", NULL },
	// Logs peeled in haste, strips of bark left on them
	{ "house_log_bark", "log_bark", "--house", NULL },
	// Beaten earth floors, indoors
	{ "smithy_floor", "earth_floor", "--house", NULL },
	// Hewn boards, battens over some of the joints
	{ "porch_frieze_boards", "batten", "--house", NULL },
	// A barn's upright boards, gone gray
	{ "house_board_wall", "board_wall", "--house", NULL },
	// Ceilings of sawn boards
	{ "board_ceiling", "ceiling_boards", "--house", NULL },
	// Old floors' planks
	{ "porch_floor_oak", "planks", "--house", NULL },
	// Roofs of stone slabs
	{ "house_roof_lauze", "lauze", "--house", NULL },
	// Field stones, one worn face
	{ "field_stone", "field_stone", "--house", NULL },
	// Rusty iron: hoops, brackets
	{ "rusty_iron", "rusty_iron", "--house", NULL },
	// A mill sails' canvas
	{ "mill_sail_canvas", "sailcloth", "--house", NULL },
	// Hay: ricks, haylofts
	{ "hay", "hay", "--house", NULL },
	{ "hay_locks", "hay_locks", "--house", NULL },
	// The dung heap
	{ "dung", "dung", "--house", NULL },
	// A crib's corn
	{ "tile_corn", "corn", "--house", NULL },
	// The forge's chimney
	{ "smithy_chimney", "smithy", "--house", NULL },
	// Granite: steps, padstones, millstones, the props' boulders
	{ "granite", "granite_stone", "--house", NULL },
	// Beams and logs
	{ "house_timber", "timber", "--house", NULL },
	{ "house_timber_old", "old_timber", "--house", NULL },
	// The mills' walls, the sheds' gables
	{ "mill_weatherboard", "weatherboard", "--house", NULL },
	// The town houses' roofs
	{ "house_roof_slate", "slate_roof", "--house", NULL },
	// The breaking buildings' roof tiles, shingles and slates (each cuts its
	// own piece out of one of these)
	{ "terracotta", "terracotta", "", NULL },
	{ "shingle_wood", "old_timber", "--meters 1", NULL },
	{ "slate", "slate", "", NULL },
	// Footings, the wells
	// (its relief too: the footings' and wells' faces are pushed out by it)
	{ "drystone", "drystone", "--house --height", "props/textures/drystone_height.png" },
	// The stone bridges' walls (pushed out by its relief, as the wells'); their
	// paving is the drystone's
	{ "bridge_masonry", "coursed", "--meters 3 --seed 4 --color 0.50,0.475,0.43 --house --height", "props/textures/bridge_masonry_height.png" },
};

typedef struct
{
	const char *name;                      // plant_plans/twigs/NAME.png (NAME_1.png on, of several)
	const char *kind;                      // potop_twig's
	int width;                             // pixels
	int count;                             // so many, by the seeds from 1 on (0: one, NAME alone)
	int seed;                              // the one's (0: potop_twig's own)
} listed_twig_t;

static const listed_twig_t listed_twigs[] =
{
	{ "mountain_pine", "pine", 768, 3, 0 },
	{ "fern_broad", "fern", 887, 0, 0 },
	{ "fern_lobed", "fern_lobed", 887, 0, 0 },
	{ "fern_frond", "fern_frond", 887, 0, 0 },
	{ "fern_slender", "fern_slender", 887, 0, 0 },
	// Tall grasses' stems with their panicles
	{ "grass_fescue", "grass_fescue", 1024, 0, 0 },
	{ "grass_reed", "grass_reed", 1024, 0, 0 },
	// Broad grass blades
	{ "tall_grass_1", "tall_grass_1", 512, 0, 0 },
	{ "tall_grass_2", "tall_grass_2", 512, 0, 0 },
	{ "tall_grass_3", "tall_grass_3", 512, 0, 0 },
	{ "tall_grass_4", "tall_grass_4", 512, 0, 0 },
	{ "mountain_pine_needles", "pine_needles", 128, 3, 0 },
	{ "fir", "spruce", 512, 3, 0 },
	{ "norway_spruce", "norway_spruce", 512, 3, 0 },
	{ "spruce_bough", "spruce_bough", 512, 3, 0 },
	{ "thuja_fan", "thuja_fan", 512, 3, 0 },
	{ "willow", "willow", 512, 3, 0 },
	{ "cherry_leaves", "cherry_leaves", 512, 3, 0 },
	{ "cherry_flowers", "cherry_flowers", 512, 3, 0 },
	{ "juniper", "juniper", 512, 3, 0 },
	{ "juniper_spread", "juniper_spread", 512, 3, 0 },
	{ "juniper_awl", "juniper_awl", 512, 3, 0 },
	{ "bald_cypress", "bald_cypress", 512, 3, 0 },
	{ "cranberry", "cranberry", 512, 3, 0 },
	{ "cranberry_leaves", "cranberry_leaves", 512, 3, 0 },
	{ "berry_skin", "berry_skin", 256, 2, 0 },
	{ "blueberry_leaves", "blueberry_leaves", 512, 3, 0 },
	{ "blueberry_skin", "blueberry_skin", 256, 2, 0 },
	// A linden's twigs (heart leaves one by one, a few yellower)
	{ "linden", "linden", 512, 3, 0 },
	// A birch's twigs (small toothed triangle leaves on thin dark shoots)
	{ "birch", "birch", 256, 3, 0 },
	// A maple's twigs (five lobed leaves in pairs)
	{ "maple", "maple", 256, 3, 0 },
	// A hornbeam's twigs (doubly toothed leaves pleated along their many straight veins)
	{ "hornbeam", "hornbeam", 512, 3, 0 },
	// Shrubs' twigs: a hazel's (large round leaves), a hawthorn's (small lobed
	// ones) and a dog rose's (five or seven leaflets), these two in flower too
	{ "hazel", "hazel", 512, 3, 0 },
	{ "hawthorn", "hawthorn", 512, 3, 0 },
	{ "hawthorn_flowers", "hawthorn_flowers", 512, 2, 0 },
	{ "dog_rose", "dog_rose", 512, 3, 0 },
	{ "dog_rose_flowers", "dog_rose_flowers", 512, 2, 0 },
	// A poplar's twigs (a linden's, glossy)
	{ "poplar", "poplar", 256, 3, 0 },
	// A horse chestnut's twigs (leaves in pairs, hands of toothed leaflets)
	{ "chestnut", "chestnut", 256, 3, 0 },
	// An oak's twigs (lobed leaves crowded at the years' ends, round buds)
	{ "oak", "oak", 512, 3, 0 },
	// A beech's twigs (flat sprays)
	{ "beech", "beech", 256, 3, 0 },
	{ "corn_leaf", "corn_leaf", 256, 0, 0 },
	{ "corn_cob", "corn_cob", 256, 0, 0 },
	{ "corn_ear", "corn_ear", 256, 0, 0 },
	{ "corn_tassel", "corn_tassel", 384, 0, 0 },
	{ "tomato_leaf", "tomato_leaf", 512, 3, 0 },
	{ "tomato_skin", "tomato_skin", 256, 0, 0 },
	{ "tomato_skin_orange", "tomato_skin_orange", 256, 0, 0 },
	{ "tomato_skin_green", "tomato_skin_green", 256, 0, 0 },
	{ "cabbage_leaf", "cabbage_leaf", 512, 2, 0 },
	{ "cabbage_heart", "cabbage_heart", 512, 0, 0 },
	{ "cotton_leaf", "cotton_leaf", 512, 3, 0 },
	{ "cotton_leaf_old", "cotton_leaf_old", 512, 0, 4 },
	{ "cotton_lint", "cotton_lint", 256, 0, 0 },
	{ "cotton_bur", "cotton_bur", 256, 0, 0 },
	{ "cotton_boll_green", "cotton_boll_green", 256, 0, 0 },
	{ "stump_end", "stump_end", 512, 0, 0 },
	{ "stump_end_rotten", "stump_end_rotten", 512, 0, 0 },
	{ "wood_rotten", "wood_rotten", 512, 0, 0 },
	// A black-eyed Susan's head (from above, from below beside it) and its leaf
	{ "rudbeckia_head", "rudbeckia_head", 512, 0, 0 },
	{ "rudbeckia_head_under", "rudbeckia_under", 512, 0, 0 },
	{ "rudbeckia_leaf", "rudbeckia_leaf", 256, 0, 0 },
	// A yarrow's head (from above, from below beside it) and its leaf
	{ "yarrow_head", "yarrow_head", 512, 0, 0 },
	{ "yarrow_head_under", "yarrow_under", 512, 0, 0 },
	{ "yarrow_leaf", "yarrow_leaf", 256, 0, 0 },
	// A valerian's head (from above, from below beside it) and its leaf
	{ "valerian_head", "valerian_head", 512, 0, 0 },
	{ "valerian_head_under", "valerian_under", 512, 0, 0 },
	{ "valerian_leaf", "valerian_leaf", 384, 0, 0 },
	// A henbane's flower (from above, from below beside it) and its leaf
	{ "henbane_flower", "henbane_flower", 512, 0, 0 },
	{ "henbane_flower_under", "henbane_under", 512, 0, 0 },
	{ "henbane_leaf", "henbane_leaf", 384, 0, 0 },
	// A deadly nightshade's bell (inside, outside beside it), its leaf and its berry
	{ "belladonna_flower", "belladonna_flower", 512, 0, 0 },
	{ "belladonna_flower_under", "belladonna_under", 512, 0, 0 },
	{ "belladonna_leaf", "belladonna_leaf", 384, 0, 0 },
	{ "belladonna_berry", "belladonna_berry", 256, 0, 0 },
	// A mullein's flower (from above, from below beside it) and its leaf
	{ "mullein_flower", "mullein_flower", 512, 0, 0 },
	{ "mullein_flower_under", "mullein_under", 512, 0, 0 },
	{ "mullein_leaf", "mullein_leaf", 384, 0, 0 },
	// A cattail's leaf, its brown spike's skin and its male spike
	{ "cattail_leaf", "cattail_leaf", 128, 0, 0 },
	{ "cattail_spike", "cattail_spike", 256, 0, 0 },
	{ "cattail_male", "cattail_male", 128, 0, 0 },
	// A white water lily's flower (from above, from below beside it) and its pad
	{ "water_lily_flower", "water_lily_flower", 512, 0, 0 },
	{ "water_lily_flower_under", "water_lily_under", 512, 0, 0 },
	{ "water_lily_pad", "water_lily_pad", 512, 0, 0 },
	// A sacred lotus's flower (from above, from below beside it) and its leaf
	{ "lotus_flower", "lotus_flower", 512, 0, 0 },
	{ "lotus_flower_under", "lotus_under", 512, 0, 0 },
	{ "lotus_leaf", "lotus_leaf", 512, 0, 0 },
	// A common reed's leaf and its plume
	{ "reed_leaf", "reed_leaf", 128, 0, 0 },
	{ "reed_plume", "reed_plume", 384, 0, 0 },
	// A field horsetail's branch (its whorls')
	{ "horsetail_branch", "horsetail_branch", 64, 0, 0 },
	// A yellow flag iris's flower (from above, from below beside it) and its leaf
	{ "yellow_flag_flower", "yellow_flag_flower", 512, 0, 0 },
	{ "yellow_flag_flower_under", "yellow_flag_under", 512, 0, 0 },
	{ "yellow_flag_leaf", "yellow_flag_leaf", 96, 0, 0 },
	// A pond sedge's leaf and its spikes
	{ "sedge_leaf", "sedge_leaf", 96, 0, 0 },
	{ "sedge_spikes", "sedge_spikes", 192, 0, 0 },
	// A dandelion's head (from above, from below beside it) and its leaf
	{ "dandelion_flower", "dandelion_flower", 512, 0, 0 },
	{ "dandelion_flower_under", "dandelion_under", 512, 0, 0 },
	{ "dandelion_leaf", "dandelion_leaf", 512, 0, 0 },
	// A mugwort's leaf, its flowering top, its leafy top
	{ "mugwort_leaf", "mugwort_leaf", 512, 0, 0 },
	{ "mugwort_flowers", "mugwort_flowers", 512, 0, 0 },
	{ "mugwort", "mugwort", 512, 0, 0 },
	// A sunflower's head (from above, from below beside it) and its leaf
	{ "sunflower_head", "sunflower_head", 512, 0, 0 },
	{ "sunflower_head_under", "sunflower_under", 512, 0, 0 },
	{ "sunflower_leaf", "sunflower_leaf", 512, 0, 0 },
	// A purple coneflower's head (from above, from below beside it; its leaves the rudbeckia's)
	{ "echinacea_head", "echinacea_head", 512, 0, 0 },
	{ "echinacea_head_under", "echinacea_under", 512, 0, 0 },
	// A corn poppy's flower (from above, from below beside it) and its leaf
	{ "poppy_flower", "poppy_flower", 512, 0, 0 },
	{ "poppy_flower_under", "poppy_under", 512, 0, 0 },
	{ "poppy_leaf", "poppy_leaf", 256, 0, 0 },
	// A cornflower's head (from above, from below beside it) and its leaf
	{ "cornflower_head", "cornflower_head", 256, 0, 0 },
	{ "cornflower_head_under", "cornflower_under", 256, 0, 0 },
	{ "cornflower_leaf", "cornflower_leaf", 128, 0, 0 },
	// A stinging nettle's leaf; a greater plantain's leaf and its spike
	{ "nettle_leaf", "nettle_leaf", 256, 0, 0 },
	{ "nettle_flowers", "nettle_flowers", 192, 0, 0 },
	{ "plantain_leaf", "plantain_leaf", 256, 0, 0 },
	{ "plantain_spike", "plantain_spike", 96, 0, 0 },
	// Ramsons' leaf and its head (from above, from below beside it)
	{ "ramsons_leaf", "ramsons_leaf", 256, 0, 0 },
	{ "ramsons_head", "ramsons_head", 256, 0, 0 },
	{ "ramsons_head_under", "ramsons_head_under", 256, 0, 0 },
	{ "wood_anemone_flower", "wood_anemone_flower", 256, 0, 1 },
	{ "wood_anemone_flower_under", "wood_anemone_flower_under", 256, 0, 1 },
	{ "wood_anemone_leaf", "wood_anemone_leaf", 256, 0, 1 },
	{ "snowdrop_flower", "snowdrop_flower", 256, 0, 1 },
	{ "snowdrop_leaf", "snowdrop_leaf", 128, 0, 1 },
	{ "violet_flower", "violet_flower", 256, 0, 1 },
	{ "violet_flower_under", "violet_flower_under", 256, 0, 1 },
	{ "violet_leaf", "violet_leaf", 256, 0, 1 },
	{ "crocus_flower", "crocus_flower", 256, 0, 1 },
	{ "crocus_flower_under", "crocus_flower_under", 256, 0, 1 },
	{ "crocus_leaf", "crocus_leaf", 128, 0, 1 },
	{ "lily_of_the_valley_bells", "lily_of_the_valley_bells", 256, 0, 1 },
	{ "lily_of_the_valley_leaf", "lily_of_the_valley_leaf", 128, 0, 1 },
	{ "buttercup_flower", "buttercup_flower", 256, 0, 1 },
	{ "buttercup_flower_under", "buttercup_flower_under", 256, 0, 1 },
	{ "buttercup_leaf", "buttercup_leaf", 256, 0, 1 },
	{ "marsh_marigold_flower", "marsh_marigold_flower", 256, 0, 1 },
	{ "marsh_marigold_flower_under", "marsh_marigold_flower_under", 256, 0, 1 },
	{ "marsh_marigold_leaf", "marsh_marigold_leaf", 256, 0, 1 },
	{ "foxglove_flower", "foxglove_flower", 256, 0, 1 },
	{ "foxglove_flower_under", "foxglove_flower_under", 256, 0, 1 },
	{ "foxglove_leaf", "foxglove_leaf", 256, 0, 1 },
	{ "fireweed_flower", "fireweed_flower", 256, 0, 1 },
	{ "fireweed_flower_under", "fireweed_flower_under", 256, 0, 1 },
	{ "fireweed_leaf", "fireweed_leaf", 128, 0, 1 },
	{ "fireweed_buds", "fireweed_buds", 256, 0, 1 },
	{ "wild_carrot_head", "wild_carrot_head", 256, 0, 1 },
	{ "wild_carrot_head_under", "wild_carrot_head_under", 256, 0, 1 },
	{ "wild_carrot_leaf", "wild_carrot_leaf", 256, 0, 1 },
	// An ox-eye daisy's and a chicory's heads (from above, from below beside them; their leaves the rudbeckia's)
	{ "daisy_head", "daisy_head", 256, 0, 0 },
	{ "daisy_head_under", "daisy_under", 256, 0, 0 },
	{ "chicory_head", "chicory_head", 256, 0, 0 },
	{ "chicory_head_under", "chicory_under", 256, 0, 0 },
	// A bellflower's bell (inside, outside beside it; its leaves the cornflower's)
	{ "campanula_flower", "campanula_flower", 256, 0, 0 },
	{ "campanula_flower_under", "campanula_under", 256, 0, 0 },
	// A greater celandine's flower (from above, from below beside it) and its leaf
	{ "celandine_flower", "celandine_flower", 256, 0, 0 },
	{ "celandine_flower_under", "celandine_under", 256, 0, 0 },
	{ "celandine_leaf", "celandine_leaf", 256, 0, 0 },
	// A clover's leaf, a white and a red clover's heads
	{ "clover_leaf", "clover_leaf", 128, 0, 0 },
	{ "clover_white", "clover_white", 128, 0, 0 },
	{ "clover_red", "clover_red", 128, 0, 0 },
	// A burdock's and a spear thistle's heads (the brush, the ball of bracts beside it) and leaves
	{ "burdock_head", "burdock_head", 256, 0, 0 },
	{ "burdock_head_under", "burdock_under", 256, 0, 0 },
	{ "burdock_leaf", "burdock_leaf", 384, 0, 0 },
	{ "thistle_head", "thistle_head", 256, 0, 0 },
	{ "thistle_head_under", "thistle_under", 256, 0, 0 },
	{ "thistle_leaf", "thistle_leaf", 192, 0, 0 },
	// Cacti: spine clusters, flowers (from above, from below beside them), a prickly pear's fruit
	{ "cactus_spines", "cactus_spines", 128, 0, 0 },
	{ "barrel_spines", "barrel_spines", 128, 0, 0 },
	{ "cholla_spines", "cholla_spines", 128, 0, 0 },
	{ "creosote", "creosote", 256, 0, 0 },
	{ "creosote_leaf", "creosote_leaf", 128, 0, 0 },
	{ "creosote_bloom", "creosote_bloom", 128, 0, 0 },
	// A sagebrush's leafy shoot tip, and one in bloom
	{ "sagebrush_leaf", "sagebrush_leaf", 128, 0, 0 },
	{ "sagebrush_bloom", "sagebrush_bloom", 128, 0, 0 },
	// A desert bunchgrass's leaf and its head
	{ "bunchgrass_leaf", "bunchgrass_leaf", 32, 0, 0 },
	{ "bunchgrass_head", "bunchgrass_head", 256, 0, 0 },
	// An agave's leaf and a cluster of its flowers
	{ "agave_leaf", "agave_leaf", 256, 0, 0 },
	{ "agave_flowers", "agave_flowers", 256, 0, 0 },
	// A yucca's leaf and a cluster of its bells
	{ "yucca_leaf", "yucca_leaf", 128, 0, 0 },
	{ "yucca_flowers", "yucca_flowers", 256, 0, 0 },
	// An ocotillo's leaf tuft and its flower spike
	{ "ocotillo_leaves", "ocotillo_leaves", 96, 0, 0 },
	{ "ocotillo_flowers", "ocotillo_flowers", 128, 0, 0 },
	// A date palm's frond (green and dead) and a bunch of its dates
	{ "date_palm_frond", "date_palm_frond", 512, 0, 0 },
	{ "date_palm_frond_2", "date_palm_frond", 512, 0, 2 },
	{ "date_palm_frond_yellow", "date_palm_frond_yellow", 512, 0, 0 },
	{ "date_palm_frond_yellow_2", "date_palm_frond_yellow", 512, 0, 2 },
	{ "date_palm_frond_dead", "date_palm_frond_dead", 256, 0, 0 },
	{ "date_cluster", "date_cluster", 256, 0, 0 },
	{ "cactus_fruit", "cactus_fruit", 128, 0, 0 },
	{ "opuntia_flower", "opuntia_cactus_flower", 256, 0, 0 },
	{ "opuntia_flower_under", "opuntia_cactus_under", 256, 0, 0 },
	{ "saguaro_flower", "saguaro_cactus_flower", 256, 0, 0 },
	{ "saguaro_flower_under", "saguaro_cactus_under", 256, 0, 0 },
	{ "barrel_flower", "barrel_cactus_flower", 256, 0, 0 },
	{ "barrel_flower_under", "barrel_cactus_under", 256, 0, 0 },
	{ "hedgehog_flower", "hedgehog_cactus_flower", 256, 0, 0 },
	{ "hedgehog_flower_under", "hedgehog_cactus_under", 256, 0, 0 },
};

// data/actors/NAME.pact
static const char *const listed_animals[] =
{
	"fox", "hare", "wolf", "deer", "stag", "bear", "cow", "cow_brown"
};

#endif
