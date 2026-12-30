# Every asset from the sources (make assets)

`make assets` builds the tools it needs and runs `tools/make_assets`: the
textures, the plants' pictures (`plant_plans/twigs/`), the animals, the
rocks, props, plants and houses of the recipes, and the buildings that
break, each by its own tool, several at once.

```sh
tools/make_assets --list          # what would be made, and why; nothing is done
tools/make_assets                 # what is missing, and what its recipe is newer than
tools/make_assets --force rocks   # the rocks again, there or not
tools/make_assets barn crag_1     # these alone
```

WHAT can be `textures`, `twigs`, `animals`, `rocks`, `props`, `plants`,
`houses`, `wrecks` or one thing's name. `--jobs N`: so many tools at once;
`--size N`: the textures (2048); `--rock-size N`: the rocks' own (2048; the
big arches do not fit in 512).

What was cut short or failed is made again the next time (marks in
`data/cache/make_assets/`). At the end it says what failed, which recipes
name pictures that are not there, and which models of `data/objects.ini`
nothing made.

* A new recipe in `rock_plans/`, `props_plan/`, `plant_plans/` or
  `house_plans/` is taken by itself. What has no recipe (textures, twigs,
  animals) is listed in `tools/asset_lists.h`.
* A prop of the same name as a rock is left out: the rock is made.
* The plants go one after another: they share the atlases. A picture an
  atlas lists for another plant and that is not there leaves its cell
  empty; a plant whose own picture is missing fails.
* `wreck = NAME` in `data/objects.ini`: a plant of that name writes its
  wreck, else WreckingBall's module of that name is written
  (`wrecking_ball --export-module NAME`, no window). A
  `constructions/NAME.wreck` that is there is taken as it is.
