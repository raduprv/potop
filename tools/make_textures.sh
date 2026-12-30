#!/bin/sh
# Makes every terrain texture of data/materials.ini again with
# tools/potop_texture (color, normals, roughness).
#
#   tools/make_textures.sh [SIZE] [DATA_DIRECTORY]
#
# SIZE: pixels across (2048); the relief is made at half of it.
# Each texture's meters must match its tiling_meters (or
# macro_tiling_meters) in materials.ini. A wet texture uses the same kind
# options and seed as its dry one, so its cracks, ripples and clods lie in
# the same places (it turns wet in place). Change the names here to match
# your materials.ini.

set -e

size=${1:-2048}
data=${2:-data}
tool=$(dirname "$0")/potop_texture
house_tool=$(dirname "$0")/potop_house
relief_size=$((size / 2))

if [ ! -x "$tool" ]; then
	echo "make_textures.sh: $tool not built (make tools/potop_texture)" >&2
	exit 1
fi
if [ ! -x "$house_tool" ]; then
	echo "make_textures.sh: $house_tool not built (make tools/potop_house)" >&2
	exit 1
fi
mkdir -p "$data/textures"

make_texture()
{
	echo "== $*"
	"$tool" --data "$data" --size "$size" "$@" > /dev/null
}

# Sand: dry, and soaked (same seed: the same ripples)
make_texture --seed 1 --meters 2 sand sand_01
make_texture --seed 1 --meters 2 wet_sand wet_sand_01

# Clay: dry and cracked; mud is the same clay soaked (same seed, meters
# and plates: its seams lie on the cracks)
make_texture --seed 1 --meters 3 clay clay_01
make_texture --seed 1 --meters 3 mud mud_01
# Silt, what a flood leaves: the same, thinner (its plates smaller); wet_silt_01
# is materials.ini's wet_texture for it
make_texture --seed 3 --meters 2 --plates 0.15 --color 0.54,0.44,0.34 clay silt_01
make_texture --seed 3 --meters 2 --plates 0.15 --color 0.38,0.30,0.225 mud wet_silt_01

# Bare earth, dry and soaked
make_texture --seed 1 --meters 2 dirt dirt_01
# Red earth (the US Southwest's): between the desert and the woods
make_texture --seed 1 --meters 2 red_earth red_earth_01
make_texture --seed 1 --meters 2 wet_dirt wet_dirt_01

# Grass
make_texture --seed 1 --meters 2 grass grass_01

# A meadow's ground: its bare earth, and the same earth under tall grass (the
# same seed and meters: the same clods and stones in the same places)
make_texture --seed 1 --meters 4 earth earth_01
make_texture --seed 1 --meters 4 turf turf_01
# A dry land's (the soil arid)
make_texture --seed 1 --meters 4 arid arid_01

# What lies under things (the material map's covers): a conifer's needles,
# a broadleaved tree's leaves, trampled earth round houses
make_texture --seed 1 --meters 2 needles needles_01
make_texture --seed 1 --meters 2 leaves leaves_01
make_texture --seed 1 --meters 2 trampled trampled_01
# A cart road's beaten earth
make_texture --seed 1 --meters 4 road_dirt road_dirt_01

# The stones lying about: six kinds, small pictures
make_texture --size 256 --seed 1 pebbles pebble

# Snow (an overlay: its _mask.png, where it settles first)
make_texture --seed 1 --meters 4 snow snow_01

# A mountain's rock: the stone up close, the beds from afar (its macro
# texture), the big relief of its faces
make_texture --seed 1 --meters 4 stone stone_01
make_texture --seed 1 --meters 24 rock rock_01
echo "== relief rock_relief"
"$tool" --data "$data" --size "$relief_size" --seed 1 --meters 96 relief rock_relief > /dev/null

# A dead broadleaf's bark: stumps and fallen logs (plant_plans/stump_*.plant)
make_texture --seed 1 --meters 1 bark_dead bark_dead
# and the wood gone to brown rot inside a broken one
make_texture --seed 1 --meters 0.5 rotten_wood rotten_wood
# A living broadleaf's bark (oak, ash): ridges in a net of long furrows
make_texture --seed 1 --meters 1 bark_oak bark_oak
# A horse chestnut's: narrow ridges broken into blocks, thick flaking scales
make_texture --seed 2 --meters 1 bark_chestnut bark_chestnut
# A bald cypress's: long torn strips, ocher and red brown between them
make_texture --seed 1 --meters 2.2 bark_cypress bald_cypress_bark
# A linden's: narrow ridges broken short, gray beige, algae
make_texture --seed 3 --meters 1 bark_linden bark_linden
# A (black) poplar's: long straight broad ridges, deep furrows, gray
make_texture --seed 4 --meters 1.5 bark_poplar bark_poplar
# A hornbeam's: smooth silver gray, flecked, thin cracks up it, some orange inside
make_texture --seed 5 --meters 1 bark_hornbeam bark_hornbeam
# A (silver) birch's: chalk white, dark dashes across, black blotches, peeling strips
make_texture --seed 6 --meters 1 bark_birch bark_birch
# A sycamore maple's: smooth pale gray, flaking in plates to buff under them
make_texture --seed 1 --meters 1 bark_maple bark_maple
# A pine's: plates like islands, flaked to the orange, in crumbly furrows
make_texture --seed 1 --meters 1.5 bark_pine pine_bark
# A Norway spruce's: thin rounded gray brown scales, many deep
make_texture --seed 1 --meters 1 bark_spruce spruce_bark
# A willow's: long torn sheets over one another, gray brown, olive, orange brown between them
make_texture --seed 1 --meters 1.5 bark_willow bark_willow
# A cherry's: red brown, long tan lenticels across it, skin coming loose, broken up it
make_texture --seed 1 --meters 1 bark_cherry bark_cherry
# A thuja's: long flat strips, gray, mauve, olive, thin red brown furrows, pink where a sheet came off
make_texture --seed 1 --meters 1 bark_thuja thuja_bark
# A plane tree's: a patchwork, olive, white, cream and orange under mauve sheets and gray scales
make_texture --seed 1 --meters 1.5 bark_plane bark_plane
# A desert shrub's (creosote, sagebrush): thin gray stems, fine fibres and shallow dark fissures up them
make_texture --seed 1 --meters 0.3 bark_shrub bark_shrub
# A date palm's trunk: its old leaves' stubs in rows round it, fibre between them
make_texture --seed 1 --meters 0.8 bark_date_palm bark_date_palm
# Dead wood, long dead: bark gone, bleached silver gray, checked along its grain
make_texture --seed 1 --meters 0.4 deadwood deadwood
# A beech's bark: smooth silver gray, mottled, its eyes (the chevrons fallen branches left), algae and lichen
make_texture --seed 1 --meters 1 bark_beech bark_beech
# Cacti: a ribbed one's skin (one rib across, its areoles up the crest) and a prickly pear's pad
make_texture --seed 1 --meters 0.1 cactus_ribbed cactus_ribbed
make_texture --seed 1 --meters 0.25 cactus_pad cactus_pad
# Basalt columns' face (the props', triplanar): weathered gray-buff, fine grained, gas bubbles, olivine specks, rust
make_texture --seed 1 --meters 4 basalt_face basalt_face

# The houses' plaster, each color its own wall (data/props/textures/)
mkdir -p "$data/props/textures"
for plaster in plaster plaster_salmon plaster_sage plaster_ochre plaster_blue plaster_cream plaster_pink
do
	make_texture --house $plaster house_$plaster
done
# Their roofs: split shingles, old ones near black, and big silver and amber ones
make_texture --house roof_shingle_dark house_roof_shingle_dark
make_texture --house roof_shingle house_roof_shingle
# Clay daub over woven rods (their hearths' hoods)
make_texture --house clay_daub clay_daub
# Coursed limestone: the houses' stone bases
make_texture --meters 4 --house coursed coursed_limestone
# Hewn logs and beams, dark
make_texture --house hewn_log_dark hewn_log_dark
# Forged iron: hinges, straps, tools
make_texture --house forged_iron forged_iron
# Worked oak: doors, furniture, carved posts
make_texture --house carved_oak carved_oak
# Logs peeled in haste, strips of bark left on them
make_texture --house log_bark house_log_bark
# Beaten earth floors, indoors
make_texture --house earth_floor smithy_floor
# Hewn boards, battens over some of the joints
make_texture --house batten porch_frieze_boards
# A barn's upright boards, gone gray
make_texture --house board_wall house_board_wall
# Ceilings of sawn boards
make_texture --house ceiling_boards board_ceiling
# Old floors' planks
make_texture --house planks porch_floor_oak
# Roofs of stone slabs
make_texture --house lauze house_roof_lauze
# Field stones, one worn face
make_texture --house field_stone field_stone
# Rusty iron: hoops, brackets
make_texture --house rusty_iron rusty_iron
# A mill sails' canvas
make_texture --house sailcloth mill_sail_canvas
# Hay: ricks, haylofts
make_texture --house hay hay
# The dung heap
make_texture --house dung dung
# A crib's corn
make_texture --house corn tile_corn
# The forge's chimney
make_texture --house smithy smithy_chimney
# Granite: steps, padstones, millstones, the props' boulders
make_texture --house granite_stone granite
# Beams and logs
make_texture --house timber house_timber
make_texture --house old_timber house_timber_old
# The mills' walls, the sheds' gables
make_texture --house weatherboard mill_weatherboard
# The town houses' roofs
make_texture --house slate_roof house_roof_slate
# Footings, the wells
# (its relief too: the footings' and wells' faces are pushed out by it)
make_texture --house --height drystone drystone

# The houses' details: doors, shutters, windows and their glow, signs (always
# 2048: its cells are where the houses look for them)
echo "== details"
"$house_tool" --data "$data" --texture details > /dev/null
# The climbers on the walls
for climber in ivy creeper; do
	echo "== $climber"
	"$house_tool" --data "$data" --texture "$climber" > /dev/null
done

echo "Done: $data/textures"
