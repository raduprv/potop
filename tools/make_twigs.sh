#!/bin/sh
# Draws the procedural twig and frond pictures the plant recipes take
# (plant_plans/twigs/: made here, not kept in git). Run from the project's
# root after make tools.
set -e
mkdir -p plant_plans/twigs
for seed in 1 2 3; do
	tools/potop_twig --width 768 --seed $seed pine plant_plans/twigs/mountain_pine_$seed.png
done
tools/potop_twig --width 887 fern plant_plans/twigs/fern_broad.png
tools/potop_twig --width 887 fern_lobed plant_plans/twigs/fern_lobed.png
tools/potop_twig --width 887 fern_frond plant_plans/twigs/fern_frond.png
tools/potop_twig --width 887 fern_slender plant_plans/twigs/fern_slender.png
# Tall grasses' stems with their panicles
tools/potop_twig --width 1024 grass_fescue plant_plans/twigs/grass_fescue.png
tools/potop_twig --width 1024 grass_reed plant_plans/twigs/grass_reed.png
# Broad grass blades
for blade in 1 2 3 4; do
	tools/potop_twig --width 512 tall_grass_$blade plant_plans/twigs/tall_grass_$blade.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 128 --seed $seed pine_needles plant_plans/twigs/mountain_pine_needles_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed spruce plant_plans/twigs/fir_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed norway_spruce plant_plans/twigs/norway_spruce_$seed.png
	tools/potop_twig --width 512 --seed $seed thuja_fan plant_plans/twigs/thuja_fan_$seed.png
	tools/potop_twig --width 512 --seed $seed willow plant_plans/twigs/willow_$seed.png
	tools/potop_twig --width 512 --seed $seed cherry_leaves plant_plans/twigs/cherry_leaves_$seed.png
	tools/potop_twig --width 512 --seed $seed cherry_flowers plant_plans/twigs/cherry_flowers_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed juniper plant_plans/twigs/juniper_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed juniper_spread plant_plans/twigs/juniper_spread_$seed.png
	tools/potop_twig --width 512 --seed $seed juniper_awl plant_plans/twigs/juniper_awl_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed bald_cypress plant_plans/twigs/bald_cypress_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed cranberry plant_plans/twigs/cranberry_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed cranberry_leaves plant_plans/twigs/cranberry_leaves_$seed.png
done
for seed in 1 2; do
	tools/potop_twig --width 256 --seed $seed berry_skin plant_plans/twigs/berry_skin_$seed.png
done
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed blueberry_leaves plant_plans/twigs/blueberry_leaves_$seed.png
done
for seed in 1 2; do
	tools/potop_twig --width 256 --seed $seed blueberry_skin plant_plans/twigs/blueberry_skin_$seed.png
done
# A linden's twigs (heart leaves one by one, a few yellower)
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed linden plant_plans/twigs/linden_$seed.png
done
# A birch's twigs (small toothed triangle leaves on thin dark shoots)
for seed in 1 2 3; do
	tools/potop_twig --width 256 --seed $seed birch plant_plans/twigs/birch_$seed.png
done
# A maple's twigs (five lobed leaves in pairs)
for seed in 1 2 3; do
	tools/potop_twig --width 256 --seed $seed maple plant_plans/twigs/maple_$seed.png
done
# A hornbeam's twigs (doubly toothed leaves pleated along their many straight veins)
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed hornbeam plant_plans/twigs/hornbeam_$seed.png
done
# A poplar's twigs (a linden's, glossy)
for seed in 1 2 3; do
	tools/potop_twig --width 256 --seed $seed poplar plant_plans/twigs/poplar_$seed.png
done
# A horse chestnut's twigs (leaves in pairs, hands of toothed leaflets)
for seed in 1 2 3; do
	tools/potop_twig --width 256 --seed $seed chestnut plant_plans/twigs/chestnut_$seed.png
done
# An oak's twigs (lobed leaves crowded at the years' ends, round buds)
for seed in 1 2 3; do
	tools/potop_twig --width 512 --seed $seed oak plant_plans/twigs/oak_$seed.png
done
# A beech's twigs (flat sprays)
for seed in 1 2 3; do
	tools/potop_twig --width 256 --seed $seed beech plant_plans/twigs/beech_$seed.png
done
tools/potop_twig --width 256 corn_leaf plant_plans/twigs/corn_leaf.png
tools/potop_twig --width 256 corn_cob plant_plans/twigs/corn_cob.png
tools/potop_twig --width 256 corn_ear plant_plans/twigs/corn_ear.png
tools/potop_twig --width 384 corn_tassel plant_plans/twigs/corn_tassel.png
for seed in 1 2 3; do tools/potop_twig --width 512 --seed $seed tomato_leaf plant_plans/twigs/tomato_leaf_$seed.png; done
tools/potop_twig --width 256 tomato_skin plant_plans/twigs/tomato_skin.png
tools/potop_twig --width 256 tomato_skin_orange plant_plans/twigs/tomato_skin_orange.png
tools/potop_twig --width 256 tomato_skin_green plant_plans/twigs/tomato_skin_green.png
for seed in 1 2; do tools/potop_twig --width 512 --seed $seed cabbage_leaf plant_plans/twigs/cabbage_leaf_$seed.png; done
tools/potop_twig --width 512 cabbage_heart plant_plans/twigs/cabbage_heart.png
for seed in 1 2 3; do tools/potop_twig --width 512 --seed $seed cotton_leaf plant_plans/twigs/cotton_leaf_$seed.png; done
tools/potop_twig --width 512 --seed 4 cotton_leaf_old plant_plans/twigs/cotton_leaf_old.png
for kind in cotton_lint cotton_bur cotton_boll_green; do tools/potop_twig --width 256 $kind plant_plans/twigs/$kind.png; done
for kind in stump_end stump_end_rotten wood_rotten; do tools/potop_twig --width 512 $kind plant_plans/twigs/$kind.png; done
# A black-eyed Susan's head (from above, from below beside it) and its leaf
tools/potop_twig --width 512 rudbeckia_head plant_plans/twigs/rudbeckia_head.png
tools/potop_twig --width 512 rudbeckia_under plant_plans/twigs/rudbeckia_head_under.png
tools/potop_twig --width 256 rudbeckia_leaf plant_plans/twigs/rudbeckia_leaf.png
# A yarrow's head (from above, from below beside it) and its leaf
tools/potop_twig --width 512 yarrow_head plant_plans/twigs/yarrow_head.png
tools/potop_twig --width 512 yarrow_under plant_plans/twigs/yarrow_head_under.png
tools/potop_twig --width 256 yarrow_leaf plant_plans/twigs/yarrow_leaf.png
# A valerian's head (from above, from below beside it) and its leaf
tools/potop_twig --width 512 valerian_head plant_plans/twigs/valerian_head.png
tools/potop_twig --width 512 valerian_under plant_plans/twigs/valerian_head_under.png
tools/potop_twig --width 384 valerian_leaf plant_plans/twigs/valerian_leaf.png
# A henbane's flower (from above, from below beside it) and its leaf
tools/potop_twig --width 512 henbane_flower plant_plans/twigs/henbane_flower.png
tools/potop_twig --width 512 henbane_under plant_plans/twigs/henbane_flower_under.png
tools/potop_twig --width 384 henbane_leaf plant_plans/twigs/henbane_leaf.png
# A deadly nightshade's bell (inside, outside beside it), its leaf and its berry
tools/potop_twig --width 512 belladonna_flower plant_plans/twigs/belladonna_flower.png
tools/potop_twig --width 512 belladonna_under plant_plans/twigs/belladonna_flower_under.png
tools/potop_twig --width 384 belladonna_leaf plant_plans/twigs/belladonna_leaf.png
tools/potop_twig --width 256 belladonna_berry plant_plans/twigs/belladonna_berry.png
# A mullein's flower (from above, from below beside it) and its leaf
tools/potop_twig --width 512 mullein_flower plant_plans/twigs/mullein_flower.png
tools/potop_twig --width 512 mullein_under plant_plans/twigs/mullein_flower_under.png
tools/potop_twig --width 384 mullein_leaf plant_plans/twigs/mullein_leaf.png
# A cattail's leaf, its brown spike's skin and its male spike
tools/potop_twig --width 128 cattail_leaf plant_plans/twigs/cattail_leaf.png
tools/potop_twig --width 256 cattail_spike plant_plans/twigs/cattail_spike.png
tools/potop_twig --width 128 cattail_male plant_plans/twigs/cattail_male.png
# A white water lily's flower (from above, from below beside it) and its pad
tools/potop_twig --width 512 water_lily_flower plant_plans/twigs/water_lily_flower.png
tools/potop_twig --width 512 water_lily_under plant_plans/twigs/water_lily_flower_under.png
tools/potop_twig --width 512 water_lily_pad plant_plans/twigs/water_lily_pad.png
# A sacred lotus's flower (from above, from below beside it) and its leaf
tools/potop_twig --width 512 lotus_flower plant_plans/twigs/lotus_flower.png
tools/potop_twig --width 512 lotus_under plant_plans/twigs/lotus_flower_under.png
tools/potop_twig --width 512 lotus_leaf plant_plans/twigs/lotus_leaf.png
# A common reed's leaf and its plume
tools/potop_twig --width 128 reed_leaf plant_plans/twigs/reed_leaf.png
tools/potop_twig --width 384 reed_plume plant_plans/twigs/reed_plume.png
# A field horsetail's branch (its whorls')
tools/potop_twig --width 64 horsetail_branch plant_plans/twigs/horsetail_branch.png
# A yellow flag iris's flower (from above, from below beside it) and its leaf
tools/potop_twig --width 512 yellow_flag_flower plant_plans/twigs/yellow_flag_flower.png
tools/potop_twig --width 512 yellow_flag_under plant_plans/twigs/yellow_flag_flower_under.png
tools/potop_twig --width 96 yellow_flag_leaf plant_plans/twigs/yellow_flag_leaf.png
# A pond sedge's leaf and its spikes
tools/potop_twig --width 96 sedge_leaf plant_plans/twigs/sedge_leaf.png
tools/potop_twig --width 192 sedge_spikes plant_plans/twigs/sedge_spikes.png
# A dandelion's head (from above, from below beside it) and its leaf
tools/potop_twig --width 512 dandelion_flower plant_plans/twigs/dandelion_flower.png
tools/potop_twig --width 512 dandelion_under plant_plans/twigs/dandelion_flower_under.png
tools/potop_twig --width 512 dandelion_leaf plant_plans/twigs/dandelion_leaf.png
# A mugwort's leaf, its flowering top, its leafy top
tools/potop_twig --width 512 mugwort_leaf plant_plans/twigs/mugwort_leaf.png
tools/potop_twig --width 512 mugwort_flowers plant_plans/twigs/mugwort_flowers.png
tools/potop_twig --width 512 mugwort plant_plans/twigs/mugwort.png
# A sunflower's head (from above, from below beside it) and its leaf
tools/potop_twig --width 512 sunflower_head plant_plans/twigs/sunflower_head.png
tools/potop_twig --width 512 sunflower_under plant_plans/twigs/sunflower_head_under.png
tools/potop_twig --width 512 sunflower_leaf plant_plans/twigs/sunflower_leaf.png
# A purple coneflower's head (from above, from below beside it; its leaves the rudbeckia's)
tools/potop_twig --width 512 echinacea_head plant_plans/twigs/echinacea_head.png
tools/potop_twig --width 512 echinacea_under plant_plans/twigs/echinacea_head_under.png
# A corn poppy's flower (from above, from below beside it) and its leaf
tools/potop_twig --width 512 poppy_flower plant_plans/twigs/poppy_flower.png
tools/potop_twig --width 512 poppy_under plant_plans/twigs/poppy_flower_under.png
tools/potop_twig --width 256 poppy_leaf plant_plans/twigs/poppy_leaf.png
# A cornflower's head (from above, from below beside it) and its leaf
tools/potop_twig --width 256 cornflower_head plant_plans/twigs/cornflower_head.png
tools/potop_twig --width 256 cornflower_under plant_plans/twigs/cornflower_head_under.png
tools/potop_twig --width 128 cornflower_leaf plant_plans/twigs/cornflower_leaf.png
# A stinging nettle's leaf; a greater plantain's leaf and its spike
tools/potop_twig --width 256 nettle_leaf plant_plans/twigs/nettle_leaf.png
tools/potop_twig --width 192 nettle_flowers plant_plans/twigs/nettle_flowers.png
tools/potop_twig --width 256 plantain_leaf plant_plans/twigs/plantain_leaf.png
tools/potop_twig --width 96 plantain_spike plant_plans/twigs/plantain_spike.png
# An ox-eye daisy's and a chicory's heads (from above, from below beside them; their leaves the rudbeckia's)
tools/potop_twig --width 256 daisy_head plant_plans/twigs/daisy_head.png
tools/potop_twig --width 256 daisy_under plant_plans/twigs/daisy_head_under.png
tools/potop_twig --width 256 chicory_head plant_plans/twigs/chicory_head.png
tools/potop_twig --width 256 chicory_under plant_plans/twigs/chicory_head_under.png
# A bellflower's bell (inside, outside beside it; its leaves the cornflower's)
tools/potop_twig --width 256 campanula_flower plant_plans/twigs/campanula_flower.png
tools/potop_twig --width 256 campanula_under plant_plans/twigs/campanula_flower_under.png
# A greater celandine's flower (from above, from below beside it) and its leaf
tools/potop_twig --width 256 celandine_flower plant_plans/twigs/celandine_flower.png
tools/potop_twig --width 256 celandine_under plant_plans/twigs/celandine_flower_under.png
tools/potop_twig --width 256 celandine_leaf plant_plans/twigs/celandine_leaf.png
# A clover's leaf, a white and a red clover's heads
tools/potop_twig --width 128 clover_leaf plant_plans/twigs/clover_leaf.png
tools/potop_twig --width 128 clover_white plant_plans/twigs/clover_white.png
tools/potop_twig --width 128 clover_red plant_plans/twigs/clover_red.png
# A burdock's and a spear thistle's heads (the brush, the ball of bracts beside it) and leaves
tools/potop_twig --width 256 burdock_head plant_plans/twigs/burdock_head.png
tools/potop_twig --width 256 burdock_under plant_plans/twigs/burdock_head_under.png
tools/potop_twig --width 384 burdock_leaf plant_plans/twigs/burdock_leaf.png
tools/potop_twig --width 256 thistle_head plant_plans/twigs/thistle_head.png
tools/potop_twig --width 256 thistle_under plant_plans/twigs/thistle_head_under.png
tools/potop_twig --width 192 thistle_leaf plant_plans/twigs/thistle_leaf.png
# Cacti: spine clusters, flowers (from above, from below beside them), a prickly pear's fruit
tools/potop_twig --width 128 cactus_spines plant_plans/twigs/cactus_spines.png
tools/potop_twig --width 128 barrel_spines plant_plans/twigs/barrel_spines.png
tools/potop_twig --width 128 cholla_spines plant_plans/twigs/cholla_spines.png
tools/potop_twig --width 256 creosote plant_plans/twigs/creosote.png
tools/potop_twig --width 128 creosote_leaf plant_plans/twigs/creosote_leaf.png
tools/potop_twig --width 128 creosote_bloom plant_plans/twigs/creosote_bloom.png
# A sagebrush's leafy shoot tip, and one in bloom
tools/potop_twig --width 128 sagebrush_leaf plant_plans/twigs/sagebrush_leaf.png
tools/potop_twig --width 128 sagebrush_bloom plant_plans/twigs/sagebrush_bloom.png
# A desert bunchgrass's leaf and its head
tools/potop_twig --width 32 bunchgrass_leaf plant_plans/twigs/bunchgrass_leaf.png
tools/potop_twig --width 256 bunchgrass_head plant_plans/twigs/bunchgrass_head.png
# An agave's leaf and a cluster of its flowers
tools/potop_twig --width 256 agave_leaf plant_plans/twigs/agave_leaf.png
tools/potop_twig --width 256 agave_flowers plant_plans/twigs/agave_flowers.png
# A yucca's leaf and a cluster of its bells
tools/potop_twig --width 128 yucca_leaf plant_plans/twigs/yucca_leaf.png
tools/potop_twig --width 256 yucca_flowers plant_plans/twigs/yucca_flowers.png
# An ocotillo's leaf tuft and its flower spike
tools/potop_twig --width 96 ocotillo_leaves plant_plans/twigs/ocotillo_leaves.png
tools/potop_twig --width 128 ocotillo_flowers plant_plans/twigs/ocotillo_flowers.png
# A date palm's frond (green and dead) and a bunch of its dates
tools/potop_twig --width 512 date_palm_frond plant_plans/twigs/date_palm_frond.png
tools/potop_twig --width 512 --seed 2 date_palm_frond plant_plans/twigs/date_palm_frond_2.png
tools/potop_twig --width 512 date_palm_frond_yellow plant_plans/twigs/date_palm_frond_yellow.png
tools/potop_twig --width 512 --seed 2 date_palm_frond_yellow plant_plans/twigs/date_palm_frond_yellow_2.png
tools/potop_twig --width 256 date_palm_frond_dead plant_plans/twigs/date_palm_frond_dead.png
tools/potop_twig --width 256 date_cluster plant_plans/twigs/date_cluster.png
tools/potop_twig --width 128 cactus_fruit plant_plans/twigs/cactus_fruit.png
tools/potop_twig --width 256 opuntia_cactus_flower plant_plans/twigs/opuntia_flower.png
tools/potop_twig --width 256 opuntia_cactus_under plant_plans/twigs/opuntia_flower_under.png
tools/potop_twig --width 256 saguaro_cactus_flower plant_plans/twigs/saguaro_flower.png
tools/potop_twig --width 256 saguaro_cactus_under plant_plans/twigs/saguaro_flower_under.png
tools/potop_twig --width 256 barrel_cactus_flower plant_plans/twigs/barrel_flower.png
tools/potop_twig --width 256 barrel_cactus_under plant_plans/twigs/barrel_flower_under.png
tools/potop_twig --width 256 hedgehog_cactus_flower plant_plans/twigs/hedgehog_flower.png
tools/potop_twig --width 256 hedgehog_cactus_under plant_plans/twigs/hedgehog_flower_under.png
