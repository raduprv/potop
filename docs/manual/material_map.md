# What the ground shows (the material map)

The CPU decides **where** and **what**, the GPU **how much**. Per cell the
terrain keeps four bytes (`material_map.h`, saved in the map as
`materials.bin`; an older map makes them again when it loads):

* **base**: the material the ground itself shows: grass, dirt, rock, sand
  or clay. Worked out once (`material_map.c`, in parallel: about a second
  of one core for a 1024 map) by the rules the shader used to apply to every
  pixel every frame: the soils (blurred `soil_blend_meters`, their borders
  moved about by noise), the slope (the wide "material" normal), how the
  slope faces the noon sun (`sun_azimuth_degrees`: not the sun of the
  hour, so grass and dirt no longer creep as the day goes by), the noises,
  cliffs as rock; the patches where materials meet are in it already. Done
  again only where tools, stamps or layouts change the shape or the soils
  (as far round as the rules look); erosion does not change it.
* **cover**: what lies over the base where something put it: fallen
  needles, leaves, trampled earth. Objects leave it (objects.ini `cover`,
  below; whatever stands in a layout tramples the ground round it), when
  the map is populated, when they are planted or placed. A flood takes it
  away (water deeper than 5 cm), and silt buries it. Moving objects never
  leave any: a log carried off does not drag its cover along.
* a spare byte (a blooming tree's petals once).
* **shelter**: how covered from above the cell is (0 open sky .. a roof)
  by what stands there for good (objects.ini `shelter`): less snow there.

The terrain shader (and the grass, `terrain_materials.glsl`) reads the four
cells round a pixel, each by how near (a cell's cover over its base), and
breaks the borders between them into patches as before; then what the
water did comes over it every frame from the GPU's surface texture (bare
bedrock, silt), then the snow by its line (high up, lower on shady
slopes), then the snow that fell. Priority, highest first: snow, silt, the bare
bedrock, cover, base. F2's second debug view shows the materials in flat
colors. `render.material_map = false`
works them out per pixel the old way (no cover, no snow that fell), to compare.

**Snow** (`ground_overlay.c`, `ground_overlay.comp`): one R16F texel per
cell holds how much snow lies there, worked out on the GPU a few times a
second. There are no seasons in the engine, so there is no winter now
(`world_render.c`'s `winter_now`): the code is kept, and gets none. Given
one, snow comes only from the snowfall (as hard as Sky → Rain says):
at full strength it covers the open ground in a minute of game time.
Less under shelter, and never more than the open sky there (under a crown
of 0.7, a third at most, round its edge), none on faces steeper than some
40 degrees or on water. The winter only keeps it from melting; after it
it melts in four minutes (faster on slopes facing the sun), at once under
water. Through the winter it melts too, at a seventh of that (some mild
days): it snows, melts and snows again. Snow lies on things too
(`objects_t.snow_amount`: five minutes to load them fully at full
snowfall, melting as on the ground): the bark and the sagging
branches, the props, and the models (`object.frag`: on what faces up, in
patches, matte; not on what is cut out, leaves and stalks; nor on what lies
under water, a rock in the river: `ground_water.glsl` looks the water up
where it is). Snowfall does
not wet things the way rain does. The grass left standing in the snow (under the trees) fades to
straw, frosted at its tips. The snow falls nearly straight down, drifting
little with the wind. An overlay shows where its **mask** is below its amount:
hollows first, then more and more, not a blend. The mask is the alpha of
the overlay material's normal map: `NAME_mask.png` if there is one
(`potop_texture snow` makes one), else its height. The grass
hides under the snow as it deepens.

objects.ini, per type (none by default):

```
cover = needles          ; needles, leaves, trampled, none
cover_meters = 0         ; how far round (at size 1); 0: under its crown (the model's width)
shelter = 0              ; how much it keeps off what falls (0..1)
shelter_meters = 0       ; how far round; 0: as far as its cover
```

Like the wind, these do not carry over from one `[defaults]` to the next:
each group starts with none of them.

`months` (a plant's season once) is read and does nothing.

settings.ini `[render]`: `material_map = true`, `ground_overlay = true`
(the snow); both are in Settings → Ground → Material map, live. Each has its
own shaders (`terrain_map.frag`, `grass_map.comp`; off: `terrain.frag`,
`grass.comp`, the old way, from the same `terrain_body.glsl` and
`grass_body.glsl`), so the one switched off costs nothing. The snow's
pass rests while nothing falls and nothing lies.

materials.ini: the new materials are `[needles]`, `[leaves]`,
`[trampled]` (covers); their textures default
to `needles_01`, `leaves_01`, `trampled_01` (make_textures.sh
makes them), else the procedural fallback.
