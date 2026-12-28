# Potop: to do

Ideas and plans discussed but not done yet. Rough order within each part:
what seemed most worth it first. Edit freely.

## Modules (37f: started)

- Save a module's state in the map (now placed in its first state).
- Rope stretching: a scale along one axis per instance (a 12th instance
  float in every object shader), then the quarry's rope in one piece.
- Parts parented to parts (a hook on a jib that turns).
- The editor: moving a module moves only its body (re-place the parts).
- Animal spots in modules (homes found by module), building scripts that
  drive the states, the worker that makes them run (Gigel in the wheel).
- Hidden parts with collision keep their body.

## Workers (37j: the smith)

- Props in hands: attach objects to actor bones (hand_R_prop / hand_L_prop:
  the hammer, the tongs; the tongs change hands between forge and anvil).
- The forge's fire brighter while the bellows blow (its light, the embers).
- The smith stands just outside the shed at the bellows' handle: move the
  bellows in a little, or the post.
- Foot IK bends a human's knees wrong (blacksmith: ik = false for now);
  ground_align must be 0 for people.
- Stairs at the cabins' doors (log cabin floor 0.45 m up: none yet).
- His day (37w: home, the inn, a schedule): no interiors yet (he goes in at
  a door and is gone); the inn's terrace; not saved with the game yet (a
  load puts him where his day wants him); a rest day; other people
  (innkeeper, customers); the player talking to him.
- Long ways: waypoints in the map editor with their ways baked between
  them; at run time only the way to the nearest (3-4 tried) and from the
  last; map tiles streamed (baked maps only) for maps over 4 km; camera
  relative drawing past 4 km.
- Actor textures: bleed and BC7 in the converter, not at every start (a
  4096 x 7200 atlas took seconds: zlib + 16 bleed passes).
- Humans' textures (blacksmith.pact 4096 wide): fine for a test only.

## Roadmap (agreed order)

1. Everything onto the GPU, in sub-steps tested one by one:
   a. SDL_GPU instead of OpenGL: shaders stay GLSL, compiled to SPIR-V with
      glslangValidator and committed to the repo (`make shaders`); Linux
      and Android are the targets, Windows comes along on Vulkan with the
      same SPIR-V, Mac gets MSL from SDL_shadercross (built without DXC)
      on a best effort basis. Uniforms go into blocks, bindings follow
      SDL_GPU's sets. Headless tests run on Mesa lavapipe (Vulkan 1.4, apt
      package mesa-vulkan-drivers).
   b. Water and erosion on the GPU (compute). The GPU holds the truth; the
      CPU keeps a mirror read back asynchronously, only for changed tiles
      (physics, navigation, objects, saving). Tools write small rectangles
      to the GPU. The CPU water code stays only as the reference for tests
      until the GPU one matches, then goes. The water's forces on bodies
      can move to a compute pass too.
   c. Occlusion culling (Hi-Z from the depth of the frame, two passes,
      indirect draws).
2. glTF 2.0 import in tools/potop_convert (cgltf): static objects first,
   then actors with skeletons and animations (models from free asset
   sites and generators). Materials: base color first; then measure on a
   real GPU (not llvmpipe) what a full PBR shader costs against base color
   only: same seed and fixed camera from the command line, a big dense
   forest up close at full resolution, comparing the GPU time of the
   objects pass (not fps, the game is CPU bound). One shader with default
   textures (a flat 1x1 normal map and such) unless that shows a real cost.
3. Map editor, as a mode of the game (one code path): every change is a
   command (place, move, delete, set interactive, brush stroke), which
   gives undo/redo and becomes the first draft of the engine's API.
   Needs stable object ids. An object browser with 3D thumbnails
   (rendered once, cached on disk, by category, with search).
4. Painted maps: a few small layers (terrain classes, vegetation, water,
   settlements) painted in a minimal in-game painter (or imported as
   PNG); the generator fills in the detail, blending classes smoothly at
   their borders.

Saving: until the final version maps are saved as compressed snapshots
(map_file with miniz), completed with actors, effects, the interactive
flag and stable ids. At the end: maps as recipes (seed, size, painted
layers, object changes with their final state; a version number, and maps
from an older version get their terrain difference baked in once).

## Navigation mesh (Nov 2026: built from the quarter meters, navigation.h)

- The editor's bake: a map's tiles made once (the same builder, no hurry)
  and saved with it, a hash per tile; the game builds only tiles that
  changed. Then islands (which rectangles are joined at all) and a coarse
  graph for long ways.
- A tile's memory round houses and in a forest (hundreds to thousands of
  rectangles, their search state in each: tests/navigation/README.md).
- Phase 4, memory for big maps (8k): the per cell grid only while a tile
  is built (heights from the terrain, feet on objects from the tile's
  surfaces); the mesh (and the flyers' coarse grid) kept. Baked maps save
  the mesh with the map.
- Phase 5, any number of levels: the build reads the objects' collision
  straight into columns of surfaces (now 3 above the terrain at most).
- The open problem (spins at stairs, turning on the spot, the two grids):
  tests/navigation/README.md, with the tests and the baseline.
- A running cow (3.3 m/s, 30 degrees a second: a turn 6 m wide) on a
  terrace 2 m deep goes round in circles at the rail (the step guard
  keeps it in): it should slow to a walk where its turn does not fit.
- Church porch: the farmer (1.85) under its 1.65 m beam (see below).
- Stress test (tests/navigation/nav_stress.py run): each new failure a
  station for it.
- Small things (trunks, boulders, buckets: docs/claude/04_navigation_plan.md,
  steps 2 and 3 in): to try in real forests (the tests have box trunks
  only); soft things (buckets) are still the walker's own business; a
  far walker's way is not led round again when the player comes near.
- Church porch: a beam 1.65 m over the top of its stair: the farmer (1.85,
  his model's height) no longer goes up. A height_meters for people
  (stooping) or the model's beam higher: Radu's call.

## Particles

- Preview window: pick an effect, play it in front of the camera, change its
  values with sliders and see them at once (after we have played with the
  particles for a while).
- Sorting the lit (smoke) particles back to front on the GPU: unsorted, two
  smoke columns crossing can show the wrong one in front.
- Soft particles against everything (objects too), not just the ground and
  water under them: needs the scene's depth as a texture.
- spawn_on_death: a particle that dies starts another effect there (flames
  turning into smoke, raindrops into splashes).
- Particles carried by the water's flow (once the water is on the GPU).
- Day and night, wind (trees swaying): talked about with particles, not started.

## Water

- Check: far water uploads now wait only beyond far_upload_meters (300 m)
  or off screen; see whether that is enough.
- Water at the foot of high cliffs: deep water reported at 50+ m/s while it
  looks like 10 m/s. Substeps no longer follow it past
  substep_speed_meters_per_second (10 m/s); find why the speed is that
  high (no friction on steep slopes?) before the water goes to the GPU.
- Unfreeze only the body of water that was touched (flood fill over the wet
  tiles from the edited one; a frozen body the running water reaches wakes
  whole), instead of the whole map.
- Waterfalls that look like waterfalls: foam on steep slopes, a splash of
  particles where the water lands.
- Speed: the passes are vectorized; what is left is memory bandwidth.
  Candidates: tile-major memory layout, narrower data in the water loops
  (16 bit ground, obstacle and soil in one byte), 0.5 m cells as an
  experiment (needs the lip, thin water, shore and wake thresholds retuned).
- Water on the GPU (compute shaders, PC only): fluxes and depths without
  uploads; read back what the physics, saves and inspector need. Big; only
  if the CPU is not enough.
- Inspector: show which tile keeps a tile awake, with a button to go there.
- Less opaque mud on waves.

## Sky

- Sky presets: cumulus, cirrus, overcast, storm (dark bases, with the rain),
  with a slow blend between them.
- Big separate clouds with volume, 2.5D: thickness maps per cloud, the
  sunlight inside them baked at load (the sun does not move), the view ray
  marched through the cloud layer in real time with a forward scattering
  phase function (dark with silver edges towards the sun, white away from
  it); their shadows from the same maps.
- Physical sky (Preetham or Hosek) if the sun ever moves (day and night).

## Under water

- Bubbles, a wobble of the view, an effect on the waterline when the camera
  is half in the water.

## Game

- Sound: running water louder where it is fast, waterfalls, rain, splashes,
  banks collapsing.
- First person: a crosshair, heavy loose things (a log) slowing the walker
  instead of being walked through, standing on loose bodies (a raft or boat
  to ride down a river), picking up and throwing logs.
- Actors: saving them with the map, chained actions (sit_down then
  idle_sit, instead of back to idle), actors avoiding each other, a
  swimming animation, actors wider than a cell (a path through a 1 m gap
  for an elephant), pushing and being
  pushed by physics bodies (a kinematic capsule: logs, steps; a body that
  touches it calls actors_mark_path_dirty).
- Stress test: 1 000 and 10 000 actors walking about (city, wildlife):
  frame time split into moving, poses, drawing, path searches. Likely
  fixes: drawing instanced with the poses in a texture (decided: at least
  for wildlife), poses of far actors
  updated less often (or frozen), searches spread over frames or threads.
- Flyers: a sitting animation for birds on the ground (the falcon plays its
  fight idle); perching on trees and roofs; flocks; a flyer's ceiling and
  heights from the game (a hawk over a valley, a duck low over water);
  landing on water for water birds.
- Feet: the toes do not bend (a paw on a rock's edge); actors on a
  bridge's last cell dip for a moment (the body's height there comes from
  the trench's wall); smoothing the body's height when the feet's ground
  jumps (stepping onto a rock).
- Navigation: paths through forests zig-zag (the pulled lines must miss
  every blocked cell); an actor's height on a bridge goes in steps of a
  cell (smooth it); a region rebuilt while erosion changes its terrain goes
  through every object of the map (keep each region's list of big objects);
  a search costs about half a microsecond per surface (keep what it worked
  out about each node for the rest of the search, or threads).
- Shadows of moving actors without redrawing the whole near shadow map:
  a small shadow map of their own, or drawn over a copy of the static one.
- glTF to .pact in the converter (cgltf), once there is a model from
  Blender to try it on. Trees swaying in the wind in the vertex shader (no
  skeleton needed).
- Playground mode (real water) and game mode (frozen or fake water, flow
  maps).
- An engine API, so a game is put together like lego, without math in the
  game code. The game has its own main and includes the engine as source,
  not as a linked library. Actors: add_actor, remove_actor,
  move_actor_to_position and similar, with the engine doing the pathfinding
  and making the actor walk, swim or fly there. Needs careful planning
  before any code (changing terrain and water, coarse navigation grid,
  currents pushing swimmers, events back to the game).

## Destructible trees and houses in the game (Dec 2026: in, first pass)

Done (Dec 1): wrecks read through side_projects/common (wreck_file,
wreck_skin, plaster, roof_tiles, fragments); a building wears its plaster
and tiles in the game, what breaks off lies in a pool of its own (never
objects) and goes after fragment_seconds; engine/wreck_looks.c draws them
and the skins (a tree's own mesh, its pieces get no objects), skins cast
into the near shadow's moving layer. A plant type with `wreck = NAME`
(objects.ini) is replaced by data/wrecks/NAME.wreck, as big and turned as
it was, when a blast's push through a square meter where it stands, or a
bullet's mass times speed, reaches data/wreck.ini's [plants] impulse
(newton seconds, found by trying). Agreed: no swapping back; houses stay
wrecks all along.

Still to do, in the order agreed:
- A LOD for a wreck tree far away (now the whole skin at every distance).
- Fire on the wrecks in the game, last (WreckingBall's particles).
- Fallen twigs and branches of a wreck tree: a time to live, out of the
  physics once still (WreckingBall's [trees] fallen_seconds/volume and its
  landing/self softness: not in the game's wreck.ini yet).
- The skins drawn at the physics' steps: their pieces are not
  interpolated as the objects' are (a falling tree may judder at high frame
  rates); plaster and tiles follow at the steps too.
- A bullet's hit on a wreck (casts, not bodies: the wreck feels none).
- Dust puffs (the fragments' host has no particles yet).
- The game's wood: old_wood on every piece; WreckingBall's carved oak
  boards and house_timber beams, grain along the piece.
- Wind sway on a wreck tree, and the seasons (its pictures are the
  .wmesh's own, summer).
- Seasons out of the global clock: a season per object (and maybe per
  region of the map), so a map can have several at once; the wreck copy of
  a tree takes its object's.


- LOD for objects with many triangles (not terrain): levels generated at
  load with meshoptimizer (meshopt_simplify; C++ with a C header), hand made
  LOD files override them when present. Pick the level by size on screen,
  with hysteresis and a short dither crossfade against popping; the shadow
  map uses one level lower. Only once there are real models; the current
  ones are placeholders.

- Windows by the hour (objects_light_windows): a list of the objects whose
  models have emissive window groups (made at the sort, the tail and the
  strays added), not a pass over every object (OBJECTS_WINDOWS_PER_FRAME
  100000 a frame, from a game minute's change: 15 real seconds at the 1/4
  day). Then the changes can come more often than once a game minute (each
  house its own time to light up, a light going out late), and the cost
  grows with the houses, not with the map. Can also be limited to the
  houses near the eye (the grid), the far ones caught up as they come near.

- Sky occlusion at a new map's start froze the whole desktop for its 6 s
  (the GPU taken whole, 4 directions a frame of 8192 texel depth maps):
  kept with the baked map or cached on disk (by the terrain's and the
  objects' hash), and/or fewer directions a frame.

- Plant roots on slopes (Nov 2026): a grown tree is rigid, so on uneven
  ground its buttress, root flare and surface roots float on one side and
  sink on the other. Plan agreed: the roots, the buttress and the trunk's
  foot a material of their own (MATERIAL_ROOT) in the grown model, drawn
  with plant.vert built with #define ROOTS (and plant_shadow.vert the
  same): each vertex moved up/down by the ground under it (the R32F
  height texture, 4 texels by textureGather, the cells being 1 m) minus
  the ground at the trunk's foot (instance_placement), weighted 1 at the
  ground to 0 some 1.5-2 m up (from the vertex's height in the model: no
  new data in the .pobj). No wind there. The usual plant shader untouched
  (no texture, no branch in it); one draw more per plant type
  (instanced). Impostors stay baked on flat ground; far LODs may drop the
  roots. Collision stays the trunk's capsule. The bald cypress's knees
  become separate small objects (a few variants made by the grower)
  scattered round it by the editor's placement rules, not part of it.

## Buildings and the village (Nov 2026)

- BUG: impostors (and far buildings and trees still drawn as meshes)
  float over hilltops and sink in valleys far off: they stand on the real
  heights, the terrain is drawn from coarse LOD chunks (every other vertex
  dropped per level) and only geomorphs back up as you come near. Seen
  best through the spyglass. Fix (agreed, not done): in objects_cull.comp,
  once per instance, the height the terrain is DRAWN at under it (the
  chunk's level by the same rule as collect_visible_chunks: nearest point
  of the chunk with lod_eye_height; the step's quad, its corners morphed
  as terrain.vert does, the same diagonal), minus the real one, as a
  vertical offset for the whole instance; the shadows the same.
- Buildings with state, one mechanism: a per instance fill level for a
  part (the corn in the crib, grain, hay, firewood: vertices above the
  level squashed down onto it in the vertex shader, triplanar so the top
  looks right; or scaled from the base for heaps) and parts shown or
  hidden by a per instance bit mask (log stacks in steps, sacks, laundry,
  open/closed shutters as two variants). Game API: objects_set_fill,
  objects_set_part. Moving doors (a part turned round a hinge anchor)
  later. Impostors keep the baked state (fine far off).
- Places on the buildings for the people: work spots (anvil, forge,
  bellows, quench tub, bench, loom...), each a position, facing and what
  is done there, written by the generator like the anchors, so a smith
  works round his smithy instead of standing in front of it. Agreed: no
  scripting language on buildings. A building is data (its spots, its
  parts with state, what it uses and makes); the behavior lives in the
  trades (a "smith" is C code that knows what to do at spots tagged anvil,
  forge...), so every generated smithy works; a building's own logic (the
  mill turns only with water, the crib empties in winter) a C callback per
  building type. Later: the buildings' "AI" built on this.
- New buildings: a cemetery (crosses and stones leaning with age, a
  fence, by the church). (The apiary: done in 36w.) The bees fly at night
  too (the effect has no day/night yet).
- Window lights: the pool of light on the ground in front of a lit window
  is faint (dark grass two meters down); maybe a ground-only boost.
- Windows: interior mapping (fake rooms behind the glass) instead of the
  flat glowing texture.
- Glass is passable now (an open door's dark let no cow in): only the
  houses regenerated since 36u have it (cow_farm, hen_house). Regenerate
  the rest some time (no hurry: it matters only at open doors).
- Animals (seen in the --sim trace): hens walk into the water trough
  (its top within their step_meters, so the body rides up onto it and
  the casts go over its sides: step_meters 0.1 for hens, or a code rule);
  sheep mill a while at the strunga at dawn. Each new kind of AI: run the
  trace before the zip.
- Animals (docs/claude/animal_ai_design.md): cows on the boredom walk
  (39j). Next: hens, pigs, sheep on it (they still spin: --walk counts
  it); one file per animal (cow.c ...); needs (hunger, thirst, tired,
  bored); grazing as small steps; terrain preferences and avoid areas for
  the wild ones.

## Dependencies

- C++ libraries are fine when they have a C interface. Nothing more exotic
  (no Rust and the like).

## Android

- Project from the SDL3 Android template, a build script, a debug key;
  SDK and NDK installed under home (sdkmanager --sdk_root).
- Touch: a tap is already a click (SDL); still needed: two fingers to
  rotate and pan, pinch to zoom, buttons for water and sponge.
- Anything listing directories inside data/ must not rely on that working
  on the APK's assets; writes go to SDL_GetPrefPath.
- Vertex formats for phones (memory bandwidth): everything is float32 now,
  80 bytes a plant vertex (position + normal + uv 32, tangent 16, plant
  data + snow 32), 60 an instance. Packed when loaded (normal and tangent
  BYTE4_NORM or SHORT4_NORM: SDL_GPU has no 10-10-10-2 vertex format; uv
  HALF2; plant data UBYTE4_NORM; snow HALF4) about 36. Touches every
  object pipeline (object, plant, building, prop, shadows, the shared
  shadow buffers, impostor baking, the editors' previews): one job, done
  and measured on a phone. 8 bit normals may band on buildings.

## Rendering cost (Dec 2026: open after the culling, mirror and terrain passes)

Measured with gpu_costs at two fixed views (a lake, 7 to 7.7 ms a frame; a
house in grass, 3.5 ms), 2560 x 1440. The cost follows the pixels under
expensive shaders, not what is in the scene: water, bare ground, leaves.

- The ground by a lake is still about 1.4 ms (0.2 at the house). Not told
  apart yet: its shadows (try terrain_shadow_quick and the penumbra's quick
  one: 8 to 20 reads a pixel near the eye), the rock's path (the sides'
  projections, relief, weathering: 60 to 90 reads a pixel) and the lake's
  bed, which is shaded whole under its water.
- The lake's bed under deep water: a plain path for it. The ground's shader
  knows there is water over it (surface.a) but not how deep; the cull reads
  the water's depth for the objects already (objects.underwater_hide_meters).
- The ambient occlusion: 0.7 ms in any scene, the largest part at the house.
- The objects in the water's mirror (houses, stones, fences) are still drawn
  by their whole shader (prop_body.glsl, object.frag); the ground and the
  plants are drawn plainly there. Read the shader first.
- The material map's lookup is moved about by four noises a pixel
  (soil_warped_position, shared with the grass): two would do, the borders
  between materials a little smoother. The CPU's copy in material_map.c is
  the bake's own and need not follow.
- Two materials or more about a pixel: three noises each for the jitter and
  the patches; one could be shared.
- No lamps and no decals in the water's mirror: they are found by the
  screen's tiles, which are not the mirror's. Lamps mirrored at night want
  another way to find them.
- The scene's copy is made whenever water is in view, even with the
  refraction 0, the mirror on and nothing to march (nobody reads it then).
- A benchmark command: a list of saved views visited in turn, a table of
  milliseconds a view; gpu_costs from memory at slightly different angles
  cannot be compared.
- Not run by anyone but Radu: every change of Dec 12 and 13 (the frustum's
  exact test, the boxes' shrink, the water's occlusion, the mirror at a
  third, the far water's swell) was compiled and validated only.

## Performance notes

- GPU times per pass go up when the simulation keeps the frame CPU bound:
  the NVIDIA driver lowers its clocks. Not real work; compare GPU numbers
  only with the clocks locked.
- More than 4 simulation threads gains nothing on a Ryzen 3700X with
  DDR4-3200: the water is memory bound.
- If needed: upload changed terrain chunks close by less often too, and
  redraw the shadow map less often while erosion works.

## potop_texture: smithy (forge chimney / wall) — on hold

Work in progress, not yet good enough to use. Layers so far: bricks (running
bond, done), lime mortar fallen off with the heat (about 60% of the wall),
soot (first pass). Field stones exist but were not reworked (`--stones 0`
while iterating). `--soot`, `--stones`, `--smear` switch the layers.

- Soot: beside black, the clean brick reads as glowing (simultaneous
  contrast). Dull and darken what is next to the soot (brick most of all),
  do not leave bright orange islands inside it.
- Soot should rise: streaks upward from a few places, not random blotches.
- Then the field stones (now rounded rectangles in the courses).

## Next (talked over on 19 Dec, nothing written yet)

- **A compute queue of its own** (Vulkan backend): the work with no deadline in a frame taken out of the frame's
  commands. First the clouds' dome (two domes: one written, one read), then the sky's fine window, then the grass's
  scatter (a wider frustum, the blades' list doubled: the draw reads the last one finished). Measured on Radu's card:
  a dome pass costs some 0.2 ms beside its texels (cloud_pieces 16 against 64), the grass's scatter 0.11 ms at the
  least density; why is not known.
- **Shadows at night** (there are none now), two ways sharing the baking:
  - with rays: a ray a pixel to each light that reaches it, on the rays' scene;
  - without: a small 3D texture a light, how lit each point round it is, baked once with rays where the map is made
    and read in the game. The light's reach from its strength (quadratic falloff: a few meters), the volume lower
    than wide. Some 14 to 110 KB a light.
- **The sun's colour at dawn and dusk** by its angle and the haze.
- The water's scene copy and the puddles asked of the card too (occlusion queries), if the mirror's turns out well.
- The near shadow map's moving layer: what moves behind the eye (a windmill) still has it drawn every frame when it
  is on the map; a shorter distance outside the frustum, or its shadow's box against the frustum.

## Next (talked over on 22 and 23 Dec)

- **The packed vertices** (object_model.h: 20 bytes a vertex for the floats' 48) are what the models have on the card,
  the floats and their shaders gone with SDL_GPU (27 Dec), drawn by every pass, the rays' structures built from them. Left:
  - a plant's data (16 bytes a vertex) and the buildings' weathering (16) are floats beside the vertices: packed if
    the numbers say it is worth it;
- **The textures' large levels taken back down**: a formation's own maps (a tor: some 33 MB) stay sharp for ever once
  seen near. Radu's: a minute not asked for, looked at every 5 s, back to the small variant.
- **The rock formations' cost** (four arches of 300 thousand triangles in one picture: rocks 1.8 ms):
  - a formation culled whole: a corner seen draws all of it. Cut into pieces with boxes of their own (the format and
    rockator's);
  - objects.ini's lod_meters is there for the distances, by eye.
- **The trees' wood** (25 Dec; after the code's own optimizing, Radu's): 6 to 10 thousand triangles of wood a tree, whole
  out to 40 to 100 m (the levels by height on screen: 300, 120, 50 px), and the pictures from 128 px on, so levels 2
  and 3 are next to never drawn; the trunk has no levels. By recipe, no code (copacator, Levels of detail): LOD 1 from
  30 m, all branch levels (9), branches' sides 4, trunk's 12, rings 0.5, foliage 1, cards 1 (55 to 65% fewer triangles, branches 1 or 2
  pixels off); LOD 2 from 60 m, the same with branch levels 1 and the trunk's sides 6; LOD 3's trunk 4. One tree first. Look at the near shadow's time too: it
  draws level 1 at the finest.
- **The moss's shells** are drawn by the model (one object of it in water near the eye: all of them near). Exact by
  the object wants a list of instances of their own; Radu: a nicety, not worth it now.
- **Pebbles and weeds** in place of part of the procedural grass, scattered on the card: a very simple shader, an
  atlas of stones, no triplanar; the weeds with the plants' shader, fewer. Talked over only.
- The near shadow map read from its still layer where nothing moves (no copy).
- The sun's disc at dusk, lost in the haze and the exposure.

## Loadator (talked over on 27 Dec, nothing written yet; Radu's idea)

A program that finds an object's level of detail distances by itself. Other
things come first.

- A program of its own, not in the game: on the GPU, off screen, with the
  engine's own shaders (not the CPU's renderer: no shadows, no sky's light,
  other shading).
- The sandbox: the object alone, a sky of one neutral colour, a plain
  ground (a mean meadow's green brown: it matters for the farthest
  distance). The sun fixed; no clouds, no wind, no auto exposure. The
  hardest case: what passes there passes anywhere.
- The reference: level 0, at many distances, from 4 sides, as the game
  draws it (no supersampling), at 1440p and the game's field of view.
- The measure: the reference drawn twice, the second time half a pixel
  aside: how much it differs from itself is the noise. A level is good from
  the distance where it differs from the reference by no more than so many
  times that (one number, set by eye once, for all the objects). Not pixel
  by pixel (the far leaves are not where the cards were): outline, lightness,
  colour and speckle, a little blurred. And each level against the one
  before it: the jump is what is seen in the game.
- The farthest distance at which it is drawn at all: the last level is
  "nothing", by the same measure (a dandelion is not to be drawn at 1 km).
- Out: the distances for levels 1, 2, 3, the impostor and nothing, in
  meters, with the resolution and the field of view they were found at; "level N is
  good at no distance" where so. The first version only tells, writes
  nothing. To try on an oak, a boulder and a house first.
- It cannot tell what a level costs, only from where it may be used.
- Later: how many triangles a level needs; a factor for woods (coarser
  levels sooner where trees stand close).

## Far trees of triangles: what is left of the trial (27 Dec)

- Voxels for level 3 were tried and taken out (b3cf964, 2849c42 in git; 28
  Dec): a square facing the eye for each full cell of 20 cm, 13 thousand an
  oak. They looked like the tree, but all the oaks at that level: 46 fps
  against 162 for the triangles of level 2, by the vertices (four a voxel, all of
  them sent however far the tree). Only by a compute shader, a point each,
  if ever. What was good of it holds for the triangles: shuffled, fewer
  and larger the farther the tree.
- The distances live from the console (lod oak meters 40 90 200 400: levels
  1, 2, 3, the impostor), to find them without starting the game again.
- By default a plant is its impostor below 128 pixels, level 2 from 120:
  level 2 is next to never drawn till the impostors are moved farther.
- Then the real map, with all the leafy trees grown so.
- The bear: its fur's shells draw the whole skin (67 thousand triangles)
  again each; the shells on a coarse mesh, and levels of detail for animals.

## Trees in a wood, simpler nearer: off for now (28 Dec)

- A tree with others beside it went to its levels 2 and 3 1.7 times nearer
  (objects.wood_lod_nearer), also where objects.ini's lod_meters gave the
  distances: 150 m asked, 88 m seen. Commented out, all of it still there
  (objects_cull.comp's wood_factor, objects.c's, objects_find_woods' calls,
  the slider in settings_window.c and ui.c), till it is done properly: what
  lod_meters says kept to, or told apart (a factor a type).

## Which way an object is seen from at all, by rays (talked over 28 Dec; Radu's idea)

A console command (visibility bake) on a card with rays, saved with the map
(a word an object, in objects.bin's order): for each tree and large bush, for each of 8
directions, from how many meters on nine rays in ten are stopped (100 or 200
m long, from some points of it, itself left out; sky_fill map's way of going
through a whole map by patches). Seen from there it goes to its levels 2 and
3 sooner, as in a wood now (wood_sides by a grid: it knows only of trees
beside it, not of hills and houses).
- Not to leave anything out altogether: 8 directions are 40 m apart at 50 m,
  and mushrooms would vanish down a path. HiZ does that part, but not
  through leaves.
- Not worth it yet: a thousand oaks, all at level 3 against each by its
  distance, were 0.7 ms apart (28 Dec); that is the most it could ever give
  there, and the grid has some of it already.
- What is cut down or broken: all within the rays' length back to "seen".
