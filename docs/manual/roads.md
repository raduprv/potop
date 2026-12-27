# Roads

A road is a line on the map with a kind: `dirt` (a cart road, two ruts),
`path` (trodden, a man wide), `asphalt` (the bed of an old broken road; its
pieces are objects on it). The console lays them from the eye onwards:

    road dirt 200      a cart road, 200 m of it (100 without a number)
    road path
    road asphalt
    road undo          the last one away, the ground as it was before it
    road off           all of them away (the ground stays)

* An end that comes within 5 m of another road runs into it.
* The ground is smoothed under a dirt road and an asphalt one when it is
  laid, along it and across, and blended into the land over 3.5 m at its
  sides; a path follows the ground as it is, and a baked map's ground stays.
* On sand and rock there is no road earth, only the tracks; on clay and
  arid ground the road is their own crust, crushed.
* Saved with the map, active or baked (`roads.bin`: every road's points; a
  map from before them has none). The asphalt's pieces are saved as the
  objects they are: `road_way_1` to `road_way_4`, and in the gaps
  `road_chunks`, `road_slab_1`, `road_slab_2`, `road_slabs_heaved`.
* The map window's made picture shows them.

How it works (`roads.h`, `road_lay.h`, `road_texture.h`): the lines are cut
into segments, sorted by terrain chunk. The material map's spare byte has,
where a road is about, the number of the nearest segment in its chunk. The
shaders look only where a cell is marked, at the segments its four cells
tell of, and take the nearest; so where there is no road it costs nothing,
and two roads meet without a seam. The ruts are in the shader
(`terrain_materials.glsl`, `road_dirt`), not in the ground's heights. The
grass and the scattered stones ask `roads_growth`. A chunk holds 254
segments at most (some 700 m of road in 64 x 64 m).
