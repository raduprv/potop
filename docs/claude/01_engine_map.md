# Engine map

About 142 000 lines of C (November 2026). docs/manual/architecture.md ("How it fits
together" lists the older modules; this file adds the rest and the order of
a frame. Every header starts with a paragraph saying what the module is:
read the header first, then the .c.

## Directories

- `engine/` (103 .c): the engine, built into build/libpotop.a.
- `game/`: the game on top (main.c with the command line, game.c, bear.c,
  martin.c = Moș Martin, hunt.c, places.c, debug.c = F3 window, system_monitor.c = CPU/GPU load, VRAM, watts, temperatures for it: a thread sampling once a second while F3 is open; NVML via SDL_LoadObject, else amdgpu sysfs; Linux only). Talks to the engine
  through `engine/potop.h` (potop_start, potop_frame_begin/end, potop_stop,
  queries about actors, containers, the player...).
- `editor/`: potop_editor (main.c 6 300 lines, ui.c, tools.c, inspector.c),
  same engine, edit mode.
- `tools/`: offline generators and converters: potop_house + house_view +
  house_editor (house_grow.c), potop_plant + plant_editor (plant_grow.c),
  potop_prop + prop_editor (prop_grow.c), potop_convert (glTF, e3d),
  potop_texture (procedural textures), cloud_bake (VDB clouds, vdb_read.c).
- `data/`: ini files (settings, objects, materials, layouts, actors, items,
  weapons, ammo, explosives, impacts, particles, soils, ui), shaders
  (GLSL in data/shaders, SPIR-V in data/shaders/spirv, rebuilt by make),
  objects (.pobj, .e3d), props/textures, cache (texture_cache BC7).
- `house_plans/`, `plant_plans/`, `props_plan/`: recipes for the generators.
- `third_party/`: Box3D, Nuklear, miniz, stb, cgltf...

## Modules the manual does not list

- World: `world.c` (the struct), `world_create.c` (init, land, populate,
  destroy), `world_frame.c` (begin_frame, update_actors, simulate,
  end_frame), `world_render.c` (the frame's drawing, below),
  `world_settings.c` (settings applied, regrow).
- App: `potop_app.c` (the window, GPU, settings, world, player; the
  `--houses` gallery; POTOP_SCRIPT), `potop.c` (the game's API).
- Actors and AI: `actors.c` (3 000 lines), `actor_model.c` (.pact,
  skinning), `navigation.c` (3 300: 1 m grid with surfaces, regions, path
  searches), `senses.c` (sight), `noises.c` (hearing), `light_probe.c`
  (how lit a place is: stealth).
- Player and game support: `session.c`, `items.c`, `ground_items.c`,
  `weapons.c`, `explosives.c`, `damage.c`, `journal.c`, `markers.c`,
  `areas.c` (trigger rectangles), `hud.c`.
- Rendering extras: `sky_renderer.c`, `clouds.c` + `cloud_weather.c` +
  `cloud_paint.c` (volumetric clouds: atlas of real VDB shapes stamped on
  a weather map; the player can paint the sky), `fog.c` (valley fog,
  froxels: fog_inject/integrate/rays), `scatter_test.c` (the grass, dry in patches on clay, thin and dark on the woods' leaves: tufts
  laid round the eye), `rain.c` (rain, splashes, rainbow), `lights.c` (hundreds of
  point lights, no shadows), `thumbnails.c` (the editor's
  pictures of the models), `hiz.c` (depth pyramid for occlusion culling),
  `sky_occlusion.c` (baked sky visibility of the ground and the air),
  `ambient_occlusion.c` (GTAO from the scene's depth, the small scale),
  `object_effects.c` (particle effects written into models: forge fire,
  chimney smoke), `ground_footprints.c` (buildings mark the material map),
  `waterfalls.c`, `texture_cache.c`, `scene_ground.c`.
- Tools in game: `edit.c` (brushes, plant/clear, layouts), `inspector.c`,
  `console.c` + `console_commands.c` + `console_window.c`.
- Profiling: `profile.c` (simulation phases). The frame profiler is
  frame_profile_* with the FRAME_* sections (in a header grep FRAME_POLL);
  the console command `profile` prints ms per section since the last call,
  `profile frame` one frame step by step. Ask Radu for these numbers
  before guessing at performance.

## A frame (world_render.c, render_frame)

1. Chunk bounds of changed terrain (`terrain_update_chunk_bounds`, only
   dirty chunks, OpenMP only when many).
2. Objects follow the ground (dirty chunks only, budgeted per frame) and
   floating objects follow the water.
3. Navigation follows the map (blocker areas: locked gates).
4. Flood/silt takes the cover (material map).
5. Sky occlusion worked out a few directions a frame when asked or missing.
6. Far shadow map: only when the light turns or (in the editor) the ground
   changes; at most every shadow_update_interval_seconds.
7. Near shadow cascade around the camera's target, two layers: the still
   one (terrain, standing objects) redrawn when the target moved a sixth of
   its square or something changed; the moving one (loose objects, actors,
   spinning parts with FLAG_SPINS) drawn over a copy of it when something
   moves.
8. Scene uniforms (camera, sun, fog, shadows, clouds, under water).
9. Hi-Z from the previous depth + objects culled on the GPU
   (objects_cull.comp: modes clear/count/offsets/scatter, indirect draws).
10. The scene pass (linear light, half floats, render_scale): terrain,
    objects (props, buildings, plants), grass, actors, sky.
11. Water (reflections at half size in passes of their own).
12. Volumetric clouds composited, valley fog over it all.
13. Particles, rain, snow, light cores.
14. Post: exposure (exposure.comp), bloom, TAA, tone mapping into the
    swapchain; then the UI (Nuklear) and present.

The simulation (water, erosion, wetting, physics with Box3D, particles) runs
in world_simulate at a fixed 30 Hz step, before the drawing.

## Objects (objects.c, 4 100 lines)

- Instances in a grid of 32 m cells, counting-sorted by (cell, type) when
  something is added or removed (`grid_dirty`); `objects_touch` only marks
  the GPU slot for re-upload.
- GPU slots: one record per instance (RECORD_WORDS 10), updated in place
  (objects_update.comp), flags in word 7 (FLAG_SPINS 0x02000000 keeps a
  spinning part out of the far shadow and the sky occlusion).
- LOD: models from the generators carry per level errors (lod_meshes):
  a level is drawn while error * lod.x / distance < prop_lod_pixels (0.5).
  Other models go by height on screen (lod_base_pixels 300/120/50).
  objects.ini `lod_distance_scale` per type scales both.
- Spinning parts: objects.ini `spin = x,y,z,rpm`, `spin_pivot_meters`; the
  model's origin is the pivot (the sails' hub), the placement is offset by
  the rotated pivot; drawn as free objects in the near shadow's moving
  layer.
- Model formats: `.pobj` (object_format.h; pobj_pentru_fable.md at the
  root explains it), Eternal Lands `.e3d`. objects.ini names models
  as .e3d and the .pobj next to it wins.

## Shaders

GLSL with includes (common.glsl, constants.glsl, scene.glsl, shadows.glsl,
fog.glsl, lights.glsl...). Buildings: building.vert/frag with
prop_body.glsl (aging, moss, snow, sky occlusion lookup offset out from the
face). Plants: plant.vert (wind: gusts rolling downwind as waves) and
plant.frag. Each shader compiles to data/shaders/spirv/NAME.EXT.spv; an
include change rebuilds everything that includes it (check with grep -l).

## Decals and detail (step 34d)

- `decals.c/.h`, `data/decals.ini`, `data/shaders/decals.glsl`: decals are
  clustered with the lights in lights.c (`cluster_spheres` does both); the
  cluster buffer is now 4 words per cluster (lights first/count, decals
  first/count), then indices, then decal records (20 words), then the
  512x512 atlas (color layer, normal layer, RGBA8 as uints). The offsets in
  decals.glsl must match lights.c (DECAL_RECORDS_OFFSET, DECAL_ATLAS_OFFSET).
  Applied before lighting in prop_body.glsl (props, buildings), object.frag
  and terrain.frag. Not in plants, grass, water.
- Projectiles leave `decal` from impacts.ini (not on OBJECT_STATE_FREE
  bodies, not on actors); explosions near the ground leave `scorch`.
- Roof variety (step 34f, prop_body.glsl, kind 3 = roof): per house
  (hash of its origin) lightness, fading, warmth; big weathered patches
  (grayer, lighter: what shows on dark slate), runs down the slope, mended
  stretches in the fresh color. ROOF_* defines at the top. A fine detail
  texture up close was tried in 34d and taken out: Radu wanted variety from
  afar, not grain up close.

## The shadows' draws in one call (35g)

objects.c `build_pool`: every model but the plants (32 bit indices: the
.e3d loader keeps 32 bit now) copied on the GPU into one vertex and one
index buffer (`pool_vertex_buffer`, `pool_index_buffer`), each model's
first index and vertex in the model table (floats 16, 17 as bits:
MODEL_FLOATS 20, the shader's MODEL_WORDS 5). The draw table puts the
draws that can go in one call first (`draw_batched_in_shadows`: a pooled
model's opaque, not deciduous material; DRAW_POOLED in its last word),
`shadow_batch_count` of them; in the shadow passes (far, near, the sky's
occlusion) objects_cull.comp writes their arguments for the pool and
`draw_models` draws them all with one SDL_DrawGPUIndexedPrimitivesIndirect
(draw_count = shadow_batch_count; draws of models out of view have no
instances). The rest (alpha tested, plants: uniforms of their own each)
go a draw at a time as before. On the test map 1488 of 1875 draws; the
gallery's shadows 1.2 ms of CPU a frame to 0.2; pictures and the sky's
occlusion the same as before to the pixel. About 70 MB more on the GPU
(copies). profile counter "shadow draw calls".

The camera's buildings too (35h): the buildings' models first in the
shared buffers, their tangents and weathering in two more
(`pool_tangent_buffer`, `pool_weathering_buffer`, as long as their part).
Their opaque materials' draws (building_material, DRAW_POOLED_CAMERA) come
first in the table, sorted by material (`compare_building_materials`:
the four textures, triplanar meters, thatch, shaded), then the rest of the
shadows' batch, then the others (`table_draw_t`, SDL_qsort_r). In the
camera's pass `draw_models` draws each run of one material with one call.
What was per model in the buildings' uniforms (the type's age, its spread,
lichen, moss) goes with each instance now: INSTANCE_FLOATS 15, the model
table's floats 20..23 (MODEL_FLOATS 24, MODEL_WORDS 6), copied in by the
scatter, building.vert's location 8 -> flat building_look (location 11)
in prop_body.glsl; show_parameters.y is the forced age (-1 none). The house
preview (tools/house_preview.c, INSTANCE_FLOATS 13) gives its instance the
same. Test map: the buildings' 1120 draws in 34 calls; the gallery's CPU
render time 3.1 ms to 1.5, pictures the same to the pixel. Memory: about
100 MB more on the GPU in all (the copies).

Not done: props (prop.frag's uniforms per draw), the others (object.vert's
wind per model), plants, the alpha tested (cut out details).

## Contact shadows (gone, 25 December 2026)

Taken out at Radu's word: screen space only, ugly at full strength, and what
they were for, the pale line at the foot of things, was the ambient
occlusion's own (its gather mixed the thing's and the ground's) and the near
map's bias. render.contact_shadow_meters and contact_shadow_strength are
gone. What follows is history.


39q: merged into ambient_occlusion_apply.frag (see the ambient occlusion
below): contact_shadows.c/.h/.frag and render.contact_shadows are gone; the
reach and strength settings stay, fed through occlusion_frame.zw. The
history below is of the old separate pass. A full screen
pass after the sky, before the depth pyramid and the water's capture
(world_render.c, at the pause before the water): each pixel within 40 m
reconstructs its point and facing from the depth (the nearer neighbor of
each pair; an edge both ways skipped), looks up the shadow maps (nothing
to do where they shade it), marches 12 steps (t squared, jittered by pixel
and frame) up to render.contact_shadow_meters toward the sun; a hit is a
depth in front of the ray by more than a pixel and less than a thickness,
standing off the surface by more than 1.5 cm and a pixel. The sun's share
of the light there (sun by facing and map, against the sky and the ground
bounce) times contact_shadow_strength is taken away: GPU_BLEND_MULTIPLY
(new, gpu.c) over the scene color, alpha kept. Settings render.contact_shadows
(on), contact_shadow_meters (0.4), contact_shadow_strength (0.85), in the
Render tab under Shadows (settings_window.c and ui.c both).
Testing note: in the fast root the console's `set render.contact_shadows`
took effect only some frames later, and two screenshots differ by noise
(cloud shadows, shadow map updates) anyway: tint the pass's output in a
debug build instead of diffing screenshots.
35t: the occluder's assumed thickness 7 cm and two pixels (was 25 cm): a
thin stalk threw a strip of shadow behind it along the ray as seen from
the eye, different from every angle (the screen space's own failing: a
depth buffer has no back faces). A stone's still shades.
Soft (35t): no first hit cut off: each step's hit soft at each test's edge
(smoothsteps on the depth in front, the thickness, the standing), fading
along the ray as 1 - t^2 (what is farther off shades less), the max over
the steps; the ray's way turned within a cone of 0.06 rad round the sun's
(CONTACT_CONE) per pixel and frame: the anti-aliasing gathers it into a
penumbra (without TAA it is dithered).
Strength (35t): as dark as the maps' shadows at contact_shadow_strength 1
(the default; up to 1.5): the sun's share times shadow_strength taken away,
the hits' soft edges tighter, the fade only over the last 45% of the reach
(Radu: even at the maximum they were much fainter than the normal ones).

## TAA only while moving (35u)

render.taa_when_moving (on; "Only when moving" in the Render tab):
world_render() sets world->temporal_active only while the eye moved more
than a millimeter in a frame, and for 0.25 s after; standing or only
turning round, no jitter and no temporal pass (its history reset; back on,
it starts afresh). The objects' texture mip bias still follows render.taa
(no pop of the textures' sharpness as it switches). Radu: when standing
still it made more trouble than it solved.
35u: forward or back only (the eye's step along the view's middle, more
that way than sideways: Radu tested sideways is fine without it, and far
things flickered with it standing). Contact shadows' noise fixed per pixel
(no frame in it): no shimmer, with TAA off when standing.

## MSAA (35v)

render.msaa (1/2/4/8, default 4; at the next start: the pipelines are made
for it): gpu_set_scene_samples (potop_app.c, after gpu_create) picks what
the device can do for all three targets. render_target.c: the scene's
first part (terrain, objects, plants, impostors, actors, grass, sky) draws
into multisampled color + depth + an R32F "depth value" target
(gpu_pipeline_info_t.multisampled adds it as location 2, after the motion
target at 1: see the TAA below). SDL_GPU can neither sample nor resolve a
multisampled depth, so every shader drawn there writes gl_FragCoord.z into
location 2 (scene_depth.glsl: scene_outputs; the sky writes 1.0). The first render_target_pause
(before the water) resolves the color into color_texture and the depth
values (averaged at edges) into depth_value_texture, and depth_copy.frag
writes them into the plain depth_texture. Everything after (contact
shadows, hiz, water, clouds, fog, particles, rain, the weapon in hand)
is 1x as before.
Alpha to coverage (alpha_to_coverage on the object, prop, building, plant,
impostor, actor pipelines): alpha_cutout() in scene_depth.glsl, with
scene temporal_jitter.z 1, writes the alpha sharpened to a one pixel ramp
round the threshold as the alpha instead of discarding.
35x: grass.frag and plant.frag inputs centroid (with MSAA the thin blades'
values extrapolated off the blade: huge sky_light, bloomed blotches).
35w: impostor.frag divides by max(coverage, 1e-4) (NaN with A2C).
Radu: 4x cost ~40% fps and 8x still left aliasing: MSAA default off (1).

## Full-scene TAA (35y)

The old TAA jittered and averaged only the buildings (alpha 0.25 mark).
Now: world_render jitters the whole scene through scene.view_projection
(and its inverse; prop_vertex/object.vert no longer add it), Halton 16.
render_target (world_scene true: the world's only; the tools' previews
keep one color target) adds motion_texture (RG16F, location 1 of every
`multisampled` pipeline, cleared 0): how far the pixel moved by itself
since the frame before, in uv. grass.vert/plant.vert/object.vert compute
their wind offset twice, at wind.w and wind.w - temporal_jitter.w (the
wind clock's step since the last frame: world->temporal_wind_step), and
scene_motion() (scene.glsl) gives the screen delta; the other shaders write
0 (actors: their own motion unknown, the box clamp holds them).
taa.frag: every pixel; the nearest depth's pixel in 3x3 unjittered by
temporal_parameters.zw, reprojected by the camera, less the motion;
Catmull-Rom history, variance clipped box in YCoCg; less history the faster
it moves. post.frag sharpens after (render.taa_sharpen, 0.3; clamped to the
4-neighbors' range: no halos), only when the TAA ran. The texture mip bias
(taa_mip_bias) now on all the objects' camera pass, not only buildings.
Defaults: taa true, taa_when_moving false, msaa 1. The alpha marks are gone
(prop_body, object.frag write the cut out coverage, 1 elsewhere).

## TAA back to buildings, from a distance (35z)

Radu: the full-scene TAA turned the vegetation into a VHS haze (leaves
under a pixel melted; worse in the wind). Now: no jitter in the scene's
matrix; taa_shift() (scene.glsl) jitters only the buildings
(prop_vertex.glsl BUILDING, object.vert building details), scaled by
taa_share(clip.w): from render.taa_start_meters (20) to 5 m further
(scene.gusts[2] carries it). The motion target's b marks the averaged
pixels (buildings 1, all else 0); taa.frag returns the raw color where
b * the share by distance (view_distance from depth, near/far in
distance_parameters) is 0, and writes that amount in alpha; post.frag
sharpens only by it. The mip bias is buildings only again. The wind motion
vectors (rg) stay, unused by the buildings for now.

## Motion target removed (36c)

Radu: frame rate fell even with TAA/MSAA/contact shadows off (sky 350,
grass 180 fps). The 35y motion infrastructure ran always: an RGBA16F
target written over the whole screen and every grass/plant/object vertex
evaluating its wind twice. Gone: no motion target, no scene_motion, the
wind evaluated once (blade_point / wind_offset kept as functions). The
buildings' TAA mark is the alpha 0.25 again (scene_alpha: lost with MSAA,
where the alpha is coverage); taa.frag reads it, gated by distance as 35z.
scene_depth.glsl: location 1 the MSAA depth value only, scene_depth_write.

## TAA back to 35u (36e)

Radu: the reworked TAA (distance gate, sharpen, unjitter) did nothing for
him and the house still shook as he moved, the same with TAA on or off: the
shake is not the TAA. taa.frag, post.frag, post.c/h are 35u's again
(buildings only, alpha 0.25 mark, camera reprojection); the jitter in
prop_vertex/object.vert as before; taa_start_meters and taa_sharpen gone;
defaults as 35u (taa on, only going forward on). Kept: MSAA (default off),
centroid, the impostor NaN guard, the motion target removal.

## Window lights (36f)

lights.c gather_windows: each lit emissive group named "window"
(objects_light_windows decides which) of the objects within 90 m gives a
light: window_light_color (warm), render.window_light_intensity (0.4),
6 m radius, 0.5 m out from the glass's center and 0.3 m up. The way out
(36p): the record's flags, OBJECT_EMISSIVE_FACING (2u) with the yaw in
the second byte (OBJECT_EMISSIVE_FACING_SHIFT 8, 0..255 a whole turn from
+z towards +x); house_grow.c record_facing writes it, from face->out in
glass() and from the quad's normal in window_group_at (workshop glass).
Without the flag (older files) window_outward falls back to the model
bounds' side nearest the window's center, which put the light behind
wings, porches and yards (a pool on open grass: Radu's 36o bug).
gpu_light_t is now three vec4 (lights.glsl light_data stride 3): side.xyz
the facing, side.w > 0 one sided: lit only in front of the plane side.w
behind the light (the glass), smoothstep over 20 cm, so the wall right
round the window takes a grazing light and nothing goes through to the
inside. lights_light_at honours it. scan_windows runs with scan_objects
(every 0.5 s or when the instance count changes). Settings:
render.window_lights, window_light_intensity (Sky & light tab).

## Building spots and the hens (36h)

.pobj version 12, OBJECT_FILE_SPOTS (object_file_spot_t after the
footprints, at most 32): name, model-space position, yaw, area extents
(half x, z; 0 = point), 4 links (indices, both ways: straight clear ways,
baked by the generator). object_model loads them; objects_spot_count /
objects_spot_world (world position, yaw + instance yaw, scaled extents).
potop.h: potop_object_spot_count / _get / _find (potop_spot_t),
potop_actor_walk_straight (actors_walk_straight: actor_t.straight, the
given points walked with no search, no look-ahead, no replans; each step
checked with navigation_passable and slid along x or z, else stopped; stuck
3 s -> stop + NO_PATH), potop_actor_remove (actors_remove).
game/hens.c: hen houses (type name hen_house*, with a "yard" spot) within
120 m of the walker; 7 hens each come out by day (DAWN 0.35 daylight at the
house) one by one at a "hen_ramp_foot"; roam: random point in the yard
area, 35% to a "peck"/"drink" spot (a few pecks: action "eat"), 40% a
ground peck after a walk; at dusk (0.25) each walks foot -> hole straight
and is removed there (or stopped within 1.5 m of it: the nav grid may not
let it through the 26 cm hole). Taken in too past 160 m. places.c: only
named actors announce entering/leaving areas now (the hens spammed it).
actors.ini [hen]: data/actors/hen.pact from Fable's glTF (walk, eat, idle).
36i: straight walkers are blocked only when the step leaves a passable
point for an impassable one (a hen the nav grid wrongly puts inside a
feeder's cell trod in place forever), and a full stop zeroes the speed (no
walking on the spot). keep_apart (actors_move): ground actors closer than
their body radii (0.4 x the larger of width and length) are pushed apart,
half the overlap each, O(n^2).
36j: straight walkers no longer use the navigation grid at all
(NAVIGATION_CELL_METERS is 1 m: a feeder or a fence took whole cells, the
hens stopped short of the feeders and trod in place). straight_blocked:
two physics_cast_segment lines ahead (feet at min(8 cm, 0.3 h), middle at
0.6 h; length step + 0.4 width + 5 cm), a body hit (not the ground) ends
the walk: ARRIVED if within 0.8 m of its end, else NO_PATH; no sliding
(it made them walk sideways). actors_t.physics set by world_create.
hens.c: a walk to a feeder ends turned to it (look_at) with 1-3 pecks.
36k: hens caught in a feeder's trough: keep_apart pushed them into it,
and from inside a mesh every way out is a wall. Now keep_apart does not
push one into a body (straight_blocked on the push; the other takes it
all); straight_blocked reaches out to the beak (1.25 x body_radius + 3 cm
past the step); and three walks in a row stopped where they set out from
(actor_t.straight_blocks) give the next 0.6 m free of collisions
(straight_free_meters), to get out of whatever caught it.
36l: hens.c going in: walk_in (nearest hole, its ramp's foot, the hole);
stopped short by something (not within 1.5 m of the hole): a detour to a
random point in the yard, then walk_in again from there, as often as it
takes; in anyway after 90 s.
36m: a straight walker also stops (ARRIVED near its end, else NO_PATH)
when another ground actor stands ahead of it (straight_actor_ahead: along
its way within their body radii plus the step, not off to the side past
them): it goes elsewhere instead of shoving the other, which slid where it
stood. Such stops do not count toward straight_blocks (only bodies do).

## Farm animals, one mind (36n)

game/hens.c became game/animals.c: one mind, a kind table (animal_kind_t:
actor type, home type prefix, how many, feeders and their share, ground
eating, a stretch action, the way in as a chain of spot names, vanish at
the end (hens) or a sleep spot (cows: "byre_stall", half of them inside),
lie_down / sleep_idle / get_up). States ROAM, BUSY, GOING_IN, GOING_DOWN,
ASLEEP, GETTING_UP, GOING_OUT. Hens: off the map at night, out one by one
at dawn. Cows: stay; at dusk half walk byre_door_out -> byre_door_in ->
a free stall and lie down there, the rest lie down in the yard; at dawn
get up (the inside ones walk the way back out). Ground: a home's "yard"
area, or (game_add_free_animal) a circle round a point for loose ones,
which sleep where they stand. cow_farm: the right byre door now open;
spots "yard", "hay" x4 round the rack, "trough" x2, "byre_door_out/in",
"byre_stall" x6. actors.ini [cow]: scale 1.5 (the model is 0.93 m tall).
36o: a killed farm animal (actor.dead) stays as a corpse (ANIMAL_DEAD) for
300 s, its place at home still taken; then it is taken off the map and
its home brings another out 180 s later (it used to be replaced at once,
the corpse left lying for good).

## Turning (36r)

actor_t.turn_rate: radians a second it turns (> 0 to its left: from +Z
towards +X), worked out at the end of move_actor from the yaw's change and
eased (8 a second). choose_animation: standing and turning faster than
TURN_ON_SPOT_RADIANS (0.2), it plays turn_left / turn_right if the model
has them (actors.ini turn_left_action / turn_right_action, defaults those
names, optional), at turn_rate over turn_degrees_per_second; else the walk
at the pace of its feet round its middle (turn_rate * body_radius over the
walk's pace, 0.3..1.5). walking_action() (walk, idle, the turns): the only
actions choose_animation replaces, besides the loops it left as before.
Arcs: turn_walk_fraction (actors.ini, default 0) for straight walkers: in
a sharp turn it keeps that much of its walk (limited so the goal stays out
of its turning circle: distance * turn speed / 2) unless the first step of
the arc is blocked (straight_blocked / straight_actor_ahead): then on the
spot as before. 36s: Fable's turn_left / turn_right clips (in place, the
body not turned in them, looping): cow 0.8 s made for 45 deg/s, ram
0.67 s for 60 deg/s, so turn_degrees_per_second 45 and 60 play them at
rate 1. tools/convert_gltf.c guess_loop takes "turn" as a loop; a skin
over ACTOR_FILE_MAX_BONES (64) joints loses the joints that move no vertex
and have none under them that does (needed_joints: Blender's "_end"
leaves; the ram: 71 joints, 54 bones), bone_of_joint 0 for them.

## Sheep at the stana, livelier cows (36t)

animals.c kind "ram" (actor type ram, home prefix "stana", 12 a home): a
flock. animal_kind_t.flock_radius (5 m): point_on_ground picks round the
home's grazing place (animal_home_t.graze_x/z, a random point of the
"yard" area, moved every flock_move_least..most = 25..70 s), so the flock
drifts over the pasture together. sleep_area ("fold"): at dusk each picks
its own point in that area spot (animal_mind_t.has_sleep_point,
sleep_x/z), the end of its way in (way_in); chain fold_approach,
fold_gate_out, fold_gate_in (through the strunga's narrow way); inside
share 1. Brought out at night: spawned asleep in the fold, out by the
strunga in the morning. A flock's detour (blocked going in, a crowd at the
gate): point_near, 1.5..3.5 m round where it stands, then the way again.
point_in_area: the old yard code, for any area spot. Bites in a row:
feeder_bites_most / ground_bites_most (hen 3/1, cow 2/1, ram -/4).
Cows livelier (Radu: too much idle and eating): feeder_share 0.4 -> 0.25,
ground_eat_share 0.45 -> 0.2, stretch_share 0.2 -> 0.08, stand 2..8 s ->
0.8..3 s, at most 2 bites at a feeder.

## Steering, the trace, the first fixes it found (36u)

actors.c straight walkers steer now (Radu's "on collisions, not path
finding"): steer() tries the heading to its waypoint, then the nearest
free one round it (25 degrees apart, out to 125 each side), keeping the
side it went round on for 1.5 s (no swinging). heading_free: no body
(straight_blocked) and no other just ahead (straight_actor_ahead) along it
for 0.3 m plus its body's reach. Nothing free: others in the way, it waits
(crowd_seconds) up to 3 s, then NO_PATH; bodies all round (or near its
end) ends the walk at once (ARRIVED within 0.8 m). Caught (bodies all round
where it set out from three walks in a row): the next walk goes 0.6 m
free. The step itself no longer ends a walk: blocked the way it faces
(still turning to the free heading), it holds still.
Found with the trace (00_START_HERE, "Testing the animals' minds"):
- cows never got into the byre: its collision was one solid box over it
  all (now walls, the right door open) and the open door's dark quad
  (HOUSE_MATERIAL_GLASS) was solid across the hole: glass is
  OBJECT_MATERIAL_PASSABLE now (only regenerated houses have it: cow_farm,
  hen_house so far);
- a cow asleep in the yard stopped the others going in for good (detour,
  way in again, the same sleeper in the way): steering goes round;
- the hens' peck and drink spots stood inside the feeders' feet: 0.6 and
  0.75 m out now;
- sheep jammed in the strunga at dawn and roamed inside the fold when
  their way out failed: ANIMAL_GOING_OUT retries from the nearest point of
  the way out (way_out_again) up to 90 s; animal_kind_t.dusk_spread and
  dawn_spread (cow 30/40 s, ram 90/120 s) send them in and out one by one.
Still seen: now and then a hen walks into the water trough (the escape
gets it out in about 40 s); sheep mill a while at the strunga at dawn.

## Pigs at the pigsty (37c)

animals.c kind "pig" (actor pig, home prefix "pigsty", 4 a home): two
pens. animal_mind_t.pen: the home's pens in turn at bring_out (pens = how
many "yard" spots it has); nth_spot gives the pen's "yard" and sleep area
("sty"); feeders, with pens, the nearest of the name to the pen's yard.
Chain pig_door_out, pig_door_in (each pen's own door: the nearest).
Sleep area along the back wall (one lying behind the door kept the other
out all night); in_near 1.7 m (stopped that near its place, the other pig
in the way: in); with a sleep area a detour going in is point_near (it
was off across the yard from inside the shed). inside_area(): stopped in
its sleep area counts as in. actors.c: STRAIGHT_WAYPOINT_METERS 0.25 (a
straight walker's waypoint is its mind's spot, a door's before it: 0.6
cut the corner into the jamb). Pigsty (house_grow.c workshop 11): the
front wall in pieces round the pigs' doors (hut_opening only painted the
dark on the wall: no hole), its collision hollow (walls, the doors free;
pieces[] 16 now), spots yard/trough/pig_door_out/pig_door_in/sty a pen.
actors.ini [pig] given to Radu (scale 1.2, walk 0.7, cycle 0.45, turn 60,
turn_walk 0.4). Trace: all four in, about 30 s.

## Backing out (37d)

actors.c, straight walkers: its way more than BACK_TURN_RADIANS (50
degrees) round and a body within BACK_NOSE_METERS (0.1) past its reach
ahead (its nose in a trough, against a fence), nothing behind it (no body
within 0.3, no other: straight_actor_ahead backwards): backing_meters =
BACK_MOST_METERS (1.0). Backing: heading kept (no turning), wanted speed
-BACK_SPEED_SHARE (0.35) of its walk, the walk played backwards
(action_rate < 0; loops wrap below 0 now), no arc; over when its front is
clear by BACK_CLEAR_METERS (0.35 past its reach), something is behind it
(body or other, 0.2), or the meter is used. Then it turns as before (the
pivot, or the arc once the first step is free). Radu: "should be core, for
every animal". In the trace: cows all in at 25 s (were half late), pigs
17 s. POTOP_DEBUG_ACTOR=<id> logs that actor's every frame (place, yaw,
heading, speed, backing, crowd).
Seen, not fixed: hens walk into the water trough: its top is within their
step_meters (0.3 in Radu's ini), so the body is lifted onto it and their
casts go over its sides (the samples under the body take object tops
within the step). step_meters 0.1 for small animals would stop it.

## Big bodies turning, the hay rack (37e)

Cows got tangled in the hay rack. Two causes:
- the rack (farm_hay_rack: legs only at its ends, rails and slats from
  0.45 to 1.25 m) was invisible to a cow's two lines (feet 0.08, middle
  0.6 of its height = 1.26): it walked in. cow_farm collision now has a box
  for it; and two of the four "hay" spots stood at its ends, inside its
  3.6 m length: now two a long side.
- turning on the spot swings a 3 m body's rump through what the line
  ahead never saw. body_fits(x, z, yaw): lines from the middle to the
  four corners (bounds 0.85 across, 0.9 along, scaled), feet and middle.
  Only for big_body (half its length past BIG_BODY_HALF_METERS 0.9: a cow;
  sheep and pigs in a strunga or a sty were only kept from turning, the
  trace got much worse). A turn the body does not fit is not made: it
  creeps ahead (0.35 of its walk) if its front is free, else backs out
  (half a BACK_MOST_METERS); standing (facing), it just stays. Not for
  steps (it stopped them in every doorway). In --sim, log "its body
  caught in something" each time a big one's body stops fitting (its
  nose over the rack while eating counts).

## Modules (.pmod, 37f)

A module is a building made of several objects that stand and move
together, with states. Binary only (engine/module_format.h), written by
tools (potop_house now, an editor later), never by hand. Shared reader and
writer: engine/module_file.c (plain C, linked by the tools too);
`tools/potop_module FILE.pmod` dumps one.

- File: header, parts (name, model under objects/ without extension,
  position in the module frame, yaw, axis, spin_rpm, flags COLLISION /
  SHADOW / MOVES; 0x08 unused), states (name, seconds to get there,
  hold_seconds + next: goes on by itself), poses per state per part
  (offset, angle round the axis, spin share, HIDDEN).
- Part 0 is the body: the module's origin, never moved. objects.ini keeps
  one short entry: `[windmill] module = windmill` (+ category, footprint).
  object_types.c (resolve_module) reads data/modules/NAME.pmod, gives the
  type part 0's model and its physics/shadow from the flags, and
  appends one type per other part, named `TYPE.PART` (module_type,
  module_part set; MOVES parts: no body). The editor lists and
  the --houses gallery skip part types.
- Placing the module type (objects_add, so layouts, the editor, the
  gallery, map loading all work) places its parts after it, then swaps the
  body back to the end of the list (callers take instance_count - 1).
  Parts: OBJECT_STATE_PART (+ MOVING, HIDDEN), module_id = the body's id,
  module_part. The body keeps module_state / module_target /
  module_progress / module_held_seconds; a part keeps module_turns (its
  spin so far).
- object_modules.c: objects_update_modules (world_begin_frame, every frame)
  advances states, re-places moving parts (x, z, lift_meters, rotation,
  HIDDEN) and parts whose ground is no longer the body's; pack_slot treats
  MOVING like spins (off the grid, FLAG_SPINS). Removal of any piece widens
  to the whole module (compact). objects_set_id renumbers the parts.
  Maps keep the parts' records but loading skips them (the body puts them
  back); the module's state is not saved yet (placed in first_state).
- Console: `module [state]`: the nearest module (40 m) and its states, or
  sends it to one. API: objects_set_module_state, objects_module_state,
  objects_nearest_module, objects_module_of.
- Not yet: rope stretching (the quarry's rope is 4 lengths sliding over
  one another instead), parts parented to parts, saving the state,
  moving a module in the editor moves only its body, the building
  scripts and the workers that drive them.

## Workers (37j: the smith)

- 37w, his life: one smith per smithy on the whole map (scan every 5 s
  within 5 km, potop_objects_with_spot "smith_anvil"), never taken off
  while his smithy stands. Home: the nearest free object with a `door`
  spot within 400 m (not a smithy; none: he sleeps at smith_rest); inn:
  the nearest `inn_door` within 800 m. His day (life_day_t, drawn again
  each day, the day ticks when the hour wraps): work from ~7, lunch ~12-13
  (40% at the inn), work till ~18, the inn till ~21 (25% of evenings
  home), home. life: LIFE_WORK (the round as before), LIFE_TRAVEL,
  LIFE_INSIDE (no actor). The work ends at the next pause: leaving 1, then
  wind_up (the piece on the rack), then straight off (38b: no yard point first). An actor only
  within 480 m of the walker (taken away past 520 m): with one he
  potop_actor_go_to's the place (a door: within 4 m, the rest straight
  onto the spot facing it, then removed; stopped short: 3 more tries, then
  put there); with none he walks his route (potop_find_path, kept in
  worker_mind_t.route, 128 points) at 1.3 m/s. Out of a door: 3 m
  straight out first (porches, steps). POTOP_DEBUG_WORKERS=1 logs his day.
- 37x: to a door by a point 1.2 m straight before it, then onto the spot
  (he cut the stone step from the side). The step stands 0.3-0.7 m over the
  ground (one slab under the floor's level): too high a stride, not a
  navigation surface; real stairs in the generator would let him climb it.
- 37y: people (ground_align <= 0) stand on what the physics has under
  them too (place_on_ground: physics_walker_ground, up to step_meters over
  the feet, the higher of it and the navigation's surface): a door's step,
  a terrace, by the objects' real shapes. Only the height: what is higher
  than a stride still is the navigation's to walk round (no sliding along
  bodies on a found path yet).
- 37z: doors on high floors have stairs (house generator door_way): the
  door's spot at their foot, "<name>_sill" (door_sill, inn_door_sill) at
  the top before the door. The smith goes to the foot (go_to), then
  straight: a point 1.2 m before the foot, the foot, the sill (up the
  stairs: physics ground), then in; he comes out at the sill, down to the
  foot and 1 m on, then on his way (worker_mind_t.exit_count: those first
  route points). straight_blocked: people look for bodies over a stride
  (step_meters + 3 cm), not at 8 cm (a stair stopped him).
- 38: his dice seeded with the clock too: the smithy's id (kept in a map's
  file) alone gave him the same day at every start (always home).
- 38a: to a door his actor is sent to a point 1.2 m before its spot
  (travel_point), and once within 2.6 m and before it (a cone of ~57
  degrees out from the door: before_door) he goes straight on up to it and
  up its stairs without stopping (door_walk); from beside it, by that
  point first. (He went to the stairs' foot, then out 1.2 m and turned
  back.)
- 38b: the work done, straight off: no yard point; from inside the smithy
  out by its nearer smith_door_ spot first (walk_straight, from_door), then
  potop_actor_go_to (no way is found from among the anvil and the trough).
- 38c: due off, the rest of his plan dropped at the end of the step he is
  on (it waited for the whole queue: a break's idling ran minutes), and
  idling (any step not smith_) cut short after 2 s.
- Engine (37w): potop_find_path(potop, actor_type, from, to, points, max,
  complete) (navigation_find_path over and over, no actor);
  potop_objects_with_spot(potop, x, z, radius, spot_name, ids, max).
- Test: `xvfb-run -a ./potop --houses smithy,cottage,inn,hovel --width 320
  --height 240 --set render.day_cycle=true --set
  render.day_length_minutes=24 --hour 6.5 --sim 900` with
  POTOP_DEBUG_WORKERS=1 (a day in 15 minutes, as fast as it goes).
- game/workers.c: a smith ("blacksmith" actor type) spawned in each object
  near the eye (120 m; off past 180 m) that has a `smith_anvil` spot. His
  round (SMITH_ROUND): forge 5 s, bellows 6 s (the building's module to
  `pump_down`, which goes on by itself with `pump_up`; `still` after),
  forge, hammer 7.2 s, forge, hammer, quench 2 s, a breath at the anvil.
  Phases: walking (potop_actor_walk_straight_exact to the spot), facing
  (potop_actor_look_at the spot's way, till 2 degrees or 1.5 s), working
  (his clip, the step's seconds). POTOP_DEBUG_WORKERS=1 logs each arrival
  (how far off, how many degrees).
- Engine: actors_walk_straight_exact (actor_t.arrive_meters 0.04): slows,
  turns on the spot when the goal is not ahead, the last 16 cm shuffled
  onto it, never backs out (backing is for big animals). potop.h:
  potop_actor_walk_straight_exact, potop_object_set_state (a module's
  state by name).
- The bellows clip and the module run on the same 2 s: pulled down by
  0.75 s, held, let up by 1.75 s (pump_down / pump_up: 0.75 s each, held
  0.25 s), started together.
- Not yet: the hammer and tongs in his hands (no attaching to bones yet),
  the fire brighter while the bellows blow, his day (home, tavern).
- 37k: navigation_surface_height takes an object's top only within the
  agent's step_meters of where it stood (the slope's reach, up to
  tan(slope) x 1 m cell = 0.84 m, is the terrain's): a smith by the anvil
  stood on its horn, hens in troughs. Animal test (1200 s, 16:00), before
  -> after: cows walking in place 80 -> 40, rams 27 -> 9, pigs in for the
  night 54 -> 16 s median, rams 46 -> 34 s; hens inside an obstacle
  5.1% -> 5.6%. People (ground_align 0) stand on the point under their
  origin. Exact walks keep their pace to the last 16 cm (no slow-motion
  approach), then shuffle.
- smithy_collision now uses smithy_works' places (it had the old smithy's
  layout: boxes where nothing stood).
- 37l: actors_walk_straight_exact(..., face_yaw): turned to face_yaw the
  moment it arrives (no idle between); a goal under SIDESTEP_METERS 0.7:
  no walk, turned on the spot to face_yaw at its turn speed, sliding onto
  the point meanwhile (at least 0.6 s; no turn to make: the turn's steps
  all the same), snapped there, ARRIVED. The turn clip starts at 0.5 rad/s
  (TURN_START_RADIANS), goes on down to 0.2; turn_rate settles 20/s,
  starts 8/s (no steps in place after a turn). Workers come from farther
  than 1.5 m by a point 0.6 m before their place (so they walk in facing
  their work). Smithy hood mouth 2.05 m (was 1.80: his head went through).
- 37n, people's steps (actors.c "Steps between standing and walking"):
  clips found by name (ACTOR_GAIT_: walk_start, walk_start_180,
  walk_stop_l/_r, step_left/_right/_back, shuffle); how far each moves
  from actors.ini (walk_start_meters 0.366, walk_start_180_meters 0.4,
  walk_start_180_delay 0.33, walk_stop_meters 0.327, walk_stop_left_phase
  0, walk_stop_right_phase 0.5, sidestep_meters_per_second 0.833,
  step_back_meters_per_second 0.625: the blacksmith's, from Fable's
  docs/claude/assets/blacksmith_travel.json). A gait under way moves the
  actor itself (eased: a start gathers pace, a stop loses it), no
  steering, no crossfade in or out (start_action_now). Off from standing
  on a walk long enough: facing within 0.8 rad, walk_start; the way behind
  (> 2.4 rad), walk_start_180 (its clip turns him; yaw += pi at its end);
  between, turned on the spot first (start_held). Nearing an exact goal
  (3 m), the walk's stride is stretched 0.8..1.25 (stride_scale: the walk
  clip's rate divided by it) so a foot lands one stop away; the stop on
  that foot begins at its landing (whichever leaves the goal nearer the
  stop's length). Sidesteps with < 0.5 rad to turn use step_left/right/
  back, the walk at 0.6, or shuffle (< 12 cm); the exact walk's last
  shuffle plays shuffle. POTOP_DEBUG_GAIT logs the stop's planning. The
  workers' lead-in point is off (its corner broke the stop).
- 37o: potop_actor_info_t.moving is true while an actor steps onto its
  place or is in a gait (a worker's clip no longer cut by the end of his
  sidestep). Smith's bellows spot 0.3 m beyond the handle (was 0.4); the
  bellows' moving leather reaches 1.4 x the rise + 6 cm down inside (a gap
  showed fully open).
- 37p, the smith's work by state (game/workers.c rewritten): the smithy's
  workshop_t (fire 0..1 dies 0.012/s, bellows +0.14/s, coal +0.25; iron
  heat in the fire +0.11/s x fire, out of it -0.07/s; a piece wants 14-30 s
  of hammering). After each plan he picks: no piece -> hang the last up at
  smith_rack (60%: a breather out front in smith_yard, a look round / arms
  crossed / hands on hips / stretch / wipe), take the next, into the fire;
  fire < 0.4 -> coal (sometimes) + bellows till it is up; piece done ->
  (inspect) quench; hot (> 0.85) -> anvil, heavy then light blows as long
  as the heat holds (sometimes an inspect between); else -> the forge while
  it heats (a shovel of coal, a wipe or a glance round meanwhile). Steps:
  a queue (worker_step_t: a spot, a point or here; the clip, seconds,
  bellows pumping). To and from the rack by smith_aisle. New spots:
  smith_rack, smith_yard (area), smith_aisle. Bellows spot 0.28 m.
- 37q, the smith walked a third of his time (tools: POTOP_DEBUG_WORKERS=1
  logs each step with the sim time; a script that sums walking and clips
  from it was used, see the 37q notes): slower heat (0.05/s in, 0.025/s
  out: hammering in 20 s bursts), pieces of 30-70 s, the fire dying at
  0.006/s and blown up while the iron heats only under 0.5; the bellows'
  lever turned to the front (its handle by the hearth's corner, the smith
  a step from the fire, was 3 m round the back); the anvil spot beside the
  anvil facing along the hearth (a quarter turn from the fire, was a
  half); while the iron heats: coal, a wipe, a glance, a few strokes of
  the bellows, now and then his mug at the bench. 30 min sim: walking and
  turning 33% -> 19-23%, moves 10 -> 7 a minute, places 5.5 -> 4 a minute,
  one stuck (a turn-about start backs him without looking).
- 37r, the smith's breaks: out front for real (smith_yard: the whole width
  of the smithy, 1-4.6 m out; a point the grid refuses ten times taken
  anyway), 1-2 stops after 45% of pieces, and a proper break of 3-5 stops
  (several minutes) once he has worked 3-6 minutes (workshop_t
  worked_seconds / break_after); at each stop pastimes: arms crossed
  8-25 s, hands on hips 8-20 s, a look round, his mug twice, a stretch, a
  wipe. 30 min sim: idling 22% of his time (was 3%), 17 stops out front
  (was 5, each a couple of seconds).
- 37s: a heat planned in one go (plan_heat): the iron in, the bellows if
  the fire is under 0.5 (at least 8 s, till it is up), then the whole wait
  at the fire (at least 10 s; coal, a wipe or a glance in place), then the
  whole heat at the anvil (at least 12 s; near enough hot counts: no trip
  for 3 s more). No more 2-5 s visits back and forth. 30 min sim: a place
  held 15-30 s at work, 3.1 changes a minute.
- 37t: breaks show sooner (they came only after the first piece, 3-4
  minutes in, so nobody watching ever saw one): pieces 20-45 s, a breather
  after 60% of them, the first proper break after 50-100 s of work (then
  every 2-4 minutes), and half the smiths start with a breather when they
  appear.
- 37u: a heat topped up, not begun again (2 s least once the iron is in;
  near enough hot = 0.2 short); the forge wait shared out exactly round a
  pastime. Actors: a goal too near and too far round for the turning circle
  at its pace (2.2 x circle + 0.2 m, off > 1 rad) turns it on the spot
  first (a smith went round and round a point out front: the old guard was
  off for people); the turn on the spot before a walk's start gives up
  after 2.5 s; a walk's start only on walks 0.9 m longer than start + stop.
  Smithy: smith_door_left / _right (in and out from the front: left of the
  anvil's stump, right of the trough for the rack: the trough barred the
  aisle from outside); out front, the next place at least 2 m off. Sims of
  20 min: 0-1 stuck (was 2-4).
- 37v: the bellows rope its own module part (smithy.bellows_rope), only slid
  up as the board opens; the pole turned just enough that its short end
  keeps pace with the board (it used to swing the rope off the bellows).

## Physics bodies on a big map (38d)

- sync_bodies' 2 ms budget counted from the start of its pass over every
  object: on an 8 km map going through them alone took longer, nothing far
  was ever made, needs_full_sync stayed set and every step went through
  millions of objects again (21 ms: a stutter every physics step). Now the
  budget is the time spent making bodies (making_ticks), and what is left
  goes on in continue_bodies: from physics_t.bodies_cursor, at most
  BODIES_LOOKED_AT_PER_STEP (200 000) objects looked at and 2 ms of making
  a step (bodies_pending), no full pass; a change of the object list still
  means a full sync.
- 38h: bodies only round the focus: made within BODIES_RANGE_METERS
  (1000 m), taken away past BODIES_DROP_METERS (1100 m); when the focus
  has gone 64 m from where they were last gone through, continue_bodies
  goes through the objects again a slice a step, making and taking away
  (physics_t.range_focus_x/z). With every object of an 8 km map a body
  (38d let them all be made) the step's loops over the bodies (the water's
  push: 4-12 ms) and Box3D grew. Farther than that nothing is hit (a
  bullet flies through) and nothing floats or is uprooted.

- Since: no budgets. The queue's cells are gone through whole at the next
  step (make_queued_cells), what stands is made on the step's thread
  (pending_bodies); making_ticks, continue_bodies and bodies_pending are
  gone. A map just loaded has all its bodies made before the game begins
  (world_make_bodies), behind the loading screen, with its textures
  and first frames (potop_app.c, get_ready).

## Drawing from the eye (38e)

- camera_t.view_projection_relative / inverse_view_projection_relative:
  the projection times a look_at from the origin (no translation); scene
  uniforms carry view_projection_relative (appended to scene_block, the
  size assert 5 * 64 + 16 * 22). scene.glsl world_to_clip(world) =
  view_projection_relative * (world - eye_position): every gl_Position
  from a world position goes by it (actor, grass, impostor, light_core,
  object, particles, plant, prop_shell / prop_vertex, rain, rain_splash,
  snow, terrain, water), and the clip positions of lights.glsl,
  water_ssr.glsl, contact_shadows.frag, impostor.frag, rainbow.frag.
  Reason: a float32 world position kilometers out times a matrix carrying
  the eye's translation lost millimeters that changed with the eye frame
  to frame: the houses trembled under the TAA on a 4 km map.
- The TAA's reprojection: previous relative VP x translation by how far
  the eye moved x this frame's inverse relative VP (world_t.temporal_eye,
  temporal_previous_eye).
- Left absolute (millimeters do not show there): the shadow maps'
  matrices, the reconstructions from depth (inverse_view_projection: fog,
  clouds, sky), the culling (objects_cull, grass compute, hiz).
- 38f: the rays from the eye too: scene_block's
  inverse_view_projection_relative (size assert 6 * 64 + 16 * 22) and
  scene.glsl clip_to_eye(ndc, ndc_depth) (world minus eye_position): the
  clouds' composite, fog_apply, fog_simple, fog_inject, fog_rays_mask,
  water_reflection, contact_shadows, sky.vert, rainbow.vert. The inverse
  with the eye kilometers out and the far plane kilometers off gave rays
  that wobbled frame to frame (the volumetric clouds flickered as the
  houses had).

## Objects near a point (38g)

- potop_objects_near and potop_objects_with_spot go by the objects' grid
  (objects_in_circle in potop.c: the 32 m cells round the circle, then the
  loose objects after the last cell; a pass over all of them only while
  grid_dirty). They went through every object: on an 8 km map (millions)
  tens of ms a call, and Moș Martin's chest is looked for every frame
  while there is none ("game 30 ms" stutters). The order they come in is
  now the grid's (the animal test's numbers moved by chance: the homes
  are found in another order). potop_objects_with_spot marks the models
  with the spot first (no name compared per object). The smiths' scan of
  the map: every 30 s (was 5).

## No passes over every object each frame (38i)

What went through every object (or every physics body) often, now:
- objects_update_spin (every frame with a spinning type): a list of the
  spinning instances (objects_t.spin_instances), found again on a new
  generation.
- physics_step, the water on the bodies: lists (physics_body_t.list_bucket,
  list_previous, list_next; body_list_insert / _remove in create_body,
  destroy_body, uproot): the loose bodies' list, and per ground tile the
  anchored or breakable ones; a step looks at the loose ones and the tiles
  whose water tile is active (gathered into physics_t.visit_slots). Static
  unbreakable bodies are in no list. damage cooldown and the rescues'
  window by physics_t.clock_seconds (damage_ready_seconds,
  rescue_until_seconds), not counted down on every body every step.
- recover_flattened: physics_t.flattened_ids (remember_flattened).
- wake_bodies_in_rectangle: the objects' grid cells over the rectangle
  (fixed bodies) and the loose list.
- objects_visit_circle(objects, x, z, radius, visit, user) (objects.c): the
  grid's cells round a circle and the loose objects; potop_objects_near,
  potop_objects_with_spot, object_effects_update (within effects_meters),
  lights' scan (within LIGHTS_FAR_METERS + 60 m) go by it.
- objects_light_windows: a pass of OBJECTS_WINDOWS_PER_FRAME (100 000)
  objects a frame after each new minute (windows_cursor).
- ground_footprints: the objects that may have a footprint
  (ground_footprints_t.standing), found again on a new generation; the
  signature and the marking go through them.
- harvest_update: objects_t.regrow_ids (picked out, waiting to grow
  again), found among all once when not known (a map loaded,
  objects_clear).
- ground_items_instance: ground_item_t.object_id (by objects_find_id);
  a loaded map's found by group once.
Still whole passes, but only when the object list changes: the sort, the
physics' full sync, flush_slots, refresh_models_used.

## Strays and the dead: no sort in the game (38j)

A barrel the water took (objects_set_free) used to dirty the grid: the
whole list sorted again (a counting sort over cells x types: ~80 MB on an
8 km map, 44 ms), a new generation, and everything kept by index went
through it all (the physics' full sync 50-70 ms, the id table, the slots,
the navigation's every region). Now:
- objects_add_lifted puts it at the end (from sorted_count on), no sort
  (a module still sorts); objects_set_free leaves it where it is, a stray
  (objects_t.strays); objects_retype turns one into another type in place
  (a stray: out of its cell's order). objects_sort sorts again only when
  grid_dirty (something taken out of the list) or more than
  OBJECTS_ADDED_BEFORE_SORT (4096) added / OBJECTS_STRAYS_BEFORE_SORT
  strays.
- Gone in the game: OBJECT_STATE_DEAD (objects_kill, _kill_flagged,
  _kill_group): left in place, its slot drawn as nothing
  (objects_instance_model -1), objects_find_id -1, no body, not hit by
  rays, not saved. The list is compacted (objects_compact_dead) only in
  world_save (the editor's save, the game's). The physics' removals, the
  harvest's, the explosives', potop_object_remove and the ground items'
  pickups kill; the editor's deletions still take out (and sort).
- objects_t.changes (object_change_t: added, killed, freed, retyped, where)
  since the last sort, read with objects_changes_since(serial): the
  physics (follow_changes: bodies made / taken away) and the navigation
  (the regions within reach marked objects_touched, compared again) go on
  from their serial; a sort begins it again (a new generation: they go
  through it all as before).
- Those who go by the cells also go through the strays and those added
  since: flush_slots, find_cells (the bound, the models in view),
  objects_visit_circle, objects_raycast, the navigation's gather; the
  cells' readers skip the loose and the dead.
- flatten_by_water returns at once without a type of physics = flood.
- The smiths: the map scanned when potop_objects_generation changes (a
  map loaded, the editor), those whose smithy is gone every 5 s.
- 38k: the pass after the focus moved 64 m goes by the grid
  (range_by_cells): the cells round where it was (DROP) and where it is
  (RANGE), at most BODIES_LOOKED_AT_PER_STEP objects and 2 ms of making a
  step, then the loose, the added and the strays; not the whole list
  (millions: 3-7 ms a step for some 20 steps). After a sync that ran out of
  time it still goes by the list (bodies_cursor).
- 38l: the valley fog's froxel history: fog.c keeps the frame before's
  matrix from the eye (the inverse of inverse_view_projection_relative),
  fog_inject.comp looks the froxel up at middle - fog_previous_eye. With
  38f the froxels were placed by the precise rays and looked up in the
  frame before by the absolute matrix (inverted from an inverse, kilometers
  out): a little off every frame, the history smeared into a second fog.
  The sun on the screen for the fog's rays from the same matrix.
- 38m: no range any more (38h, 38k gone): bodies are made a grid cell of
  the objects (32 m) at a time when something wants them there, and stay.
  physics_t.cell_states (0 not yet, 1 queued, 2 made), cell_queue (made by
  make_queued_cells, 2 ms of making and BODIES_LOOKED_AT_PER_STEP objects
  a step, the head cell from queue_cursor). Wanted: every step the cells
  within BODIES_RANGE_METERS (1 km) of the focus, those within
  BODIES_AT_ONCE_METERS (96 m) made at once (a jump), the cells round each
  active water tile, round each actor (world_simulate:
  physics_request_bodies, PHYSICS_ACTOR_BODIES_METERS 48 m). sync_bodies
  and follow_changes make bodies only in made cells (in_made_cell; no
  focus, the tests: everywhere); a body once made is never taken away for
  distance. A new map (physics_reset): no cell made.
- 38n: the loose bodies are in their ground tile's list too (moved to the
  new one as they go: the move events), and the loose list is gone: the
  water's push looks at the bodies of the tiles where the water moves and
  at those that moved the step before (physics_t.awake_slots, copied from
  moved_slots in restore_poses), each once (visit_stamp). With every
  boulder and barrel within a kilometer made (38m), going through all the
  loose ones every step was 4 ms with no water at all.
  wake_bodies_in_rectangle finds the loose ones by the tiles' lists.

## The culling looks at the visible cells only (38o)

objects_cull.comp ran one thread per GPU slot (every object on the map),
in COUNT and in SCATTER, for each pass: the only cost each frame that
grew with the whole map. Slots are fixed per object (take_slot), not in
the grid's order, so the GPU could not be given "slots a to b". Now:

- objects_t.order_buffer: per instance, in the list's order (sorted by
  cell, then draw distance rank), its slot; ORDER_NONE where there is
  none or for a stray where the sort left it; after instance_count, the
  strays' slots. update_order: whole after a sort (sort_serial, counted by
  clear_strays: the sort and forget_strays), the tail (from sorted_count:
  those added since and the strays) when instance_count or stray_count
  changed. 4 bytes an object.
- find_cells, besides the visible bits, makes the pass's ranges of the
  order (add_order_range, joined when one goes on from the one before):
  each visible cell's [first, last) cut at its draw distance (clamped to
  sorted_count), the loose ones after the cells, the tail. Up in
  range_buffers[pass] (order start, work start). The far shadow map:
  every cell, so about the whole list, as before.
- The shader: one thread per item of work (work.x), slot_of_work finds
  its range by a binary search (in COUNT only: it keeps the slot in
  decision_buffer after the 2 * slot_count decisions, SCATTER reads it
  back), the slot from the order. MODE_OFFSETS is one work group of 256:
  a shared-memory prefix sum over the counts, then the draws strided over
  the threads. visible() is the
  same as before. A stray (strays/stray_slots, each once: stray_marks per
  instance) has FLAG_STRAY in its slot's cell word (pack_slot): skipped
  where the sort left it (order index < work.z = instance_count), looked
  at in the tail. clear_strays touches the strays' slots (by stray_slots:
  the indices move when compacted) so they go up without the flag.
- Bindings: 8 read-only buffers, SDL_GPU's limit (MAX_STORAGE_BUFFERS_PER_STAGE;
  a 9th: the pipeline refused, nothing drawn, the first 38o): the order is
  7, the ranges are in the visible cells' buffer after the bits (from
  work.w = cell_visible_words; cell_visible_capacity_bytes). cull_uniforms_t
  304 bytes (work[4]).
- Before 38o: engine/objects.c, objects.h, objects_cull.comp kept in
  /home/claude/backups/pre_38o (the container's; the zip before is 38n).


## Ambient occlusion from the depth (38r)

ambient_occlusion.c/.h, ambient_occlusion.frag, ambient_occlusion_apply.frag.
GTAO (Jimenez 2016) for the scale under the sky occlusion's 0.5 m texels.
Drawn in world_render.c after the scene's opaque things and the sky, at the
render_target_pause before the water, before the contact shadows (both
multiply the color: GPU_BLEND_MULTIPLY).

- Step 1, half size (R16G16F: occlusion, distance from the eye, -1 sky):
  3 slices x 5 steps x 2 ways over the full size depth, a 4x4 pattern
  for the slices' turn and the steps' offset, moved each frame over its
  16 places (since 38t: the history gathers them). All from the
  eye (clip_to_eye). The slice's direction in the world: the point 4
  pixels aside on the screen at the same depth, made square to the view.
  Radius render.ambient_occlusion_meters, at most 160 scene pixels on the
  screen, nothing under 3; falloff over its last 60 %.
- Step 1b (38t), half size: ambient_occlusion_temporal.frag, this
  frame's occlusion with its history (history_textures[2] in turn):
  the point (its top left scene pixel, from clip_to_eye) plus the eye's
  move, through last frame's view_projection_relative (kept in
  ambient_occlusion_t); the history's 2x2 round there bilinear, each only
  if its distance is within 2 % + 5 cm of the point's from last frame's
  eye; mix 0.875 history. None: a pause over 250 ms, the eye jumping over
  4 m, a new size. The grass in the shade flickered without it.
- Step 2, full size: the 4x4 half size pixels round it (the pattern
  averaged away), weighted by exp(-|distance - its| / (3 % + 5 cm));
  then only the sky's share of the light taken away (as the contact
  shadows work out the sun's: facing, sun_visibility, sky and ground
  bounce), faded out toward render.ambient_occlusion_distance.
- 39q: step 2 does the contact shadows too (Radu: one thing, no toggles
  and ifs across shaders; Fable found the sun's shadow worked out three
  times a pixel). One point, one facing (the contact shadows' careful
  one: the nearer neighbor; an edge both ways or no facing: no march),
  one sun_visibility, one multiply. The light kept: (sun * (1 - contact
  taken) + sky * (1 - occlusion taken)) / (sun + sky). The march (12
  steps, within 40 m, CONTACT_DISTANCE) runs only where the sun reaches
  and it faces it; occlusion_frame.z reach (contact_shadow_meters),
  .w strength (contact_shadow_strength; 0 without shadow maps).
  render.ambient_occlusion switches both.
- Settings (render.): ambient_occlusion (true), ambient_occlusion_meters
  (1.0), ambient_occlusion_strength (1.0), ambient_occlusion_distance
  (150 m); in both settings tables (settings_window.c, ui.c), live.
- No shadow maps (shadow_strength 0): the depth bound in their place,
  never read (parameters.w 0: the sun reaches everywhere).
- The sky occlusion stays: the big scale, off screen, far, and the fog,
  the particles, the water, the grass and canopy_cover read it.

## A new map's start (38s)

- layouts_populate_map: the layouts' circles to clear of plants are
  gathered (place_collecting adds to one place_context_t's clear list)
  and objects_clear_vegetation runs once at the end. After each layout it
  sorted and compacted the whole list (a million objects, 390 layouts on
  a map of 4 km: 25 s). Nothing in the placing looks at the plants;
  layouts_place (one layout, the editor) still clears at once.
- world_populate: navigation_forget, not navigation_build_all (5 s on a
  map of 4 km): every region built when first gone through, as on a
  loaded map.
- Sky occlusion at the start (6.3 s on 4 km, 128 directions): GPU work,
  render.sky_occlusion_directions_per_frame (4) directions a frame, each
  a depth map of 8192 texels with the whole map's terrain and objects,
  then 16M cells: a frame of 200 ms or so and the desktop froze (no GPU
  preemption). Not changed yet; see TODO.

## Bounced light with the ambient occlusion (38w)

Screen space indirect light, the horizons' way, in ambient_occlusion.frag
(render.indirect_light, render.indirect_light_strength; both settings
tables, live):

- Step 1 reads the scene's color so far (opaque things and the sky, lit,
  before the water and the fog: color_texture, bound as a sampler while
  the half size targets are drawn). Each sample that raises a slice's
  horizon adds its color times the cosine weighted arc it newly hides
  (slice_arc(before) - slice_arc(after)) times projected_length; / slices,
  held under 16. Out: a second target (RGBA16F, extra_color_target_count
  1 in make_pass).
- Step 1b averages it with its own history (indirect_history_textures,
  the same rejection and weights as the occlusion).
- Step 2 gathers it 4x4 as the occlusion, then the multiply factor gets
  + indirect / lit, lit = sun_color * facing * mapped + (sky_color +
  0.3 ground bounce) * ambient (per channel; at least 0.02), held under 3:
  the pixel's color times that is its albedo times the bounced light (no
  surface buffer needed). Faded with the occlusion's distance.
- Not known: the found point's facing (no normals there): a wall's back
  lights too. Only what is on the screen sends light.

## The bounced light, fixed (38y)

- ambient_occlusion_apply.frag: the pixel's own light from round about as
  prop_body.glsl's surroundings give it, mix(ground_bounce_color, sky,
  normal.y * 0.5 + 0.5) * ambient: facing down (a stone's foot) it is the
  ground's bounce, not 30 % of it; both the occlusion's share and the
  bounced light's divisor use it. The gain held in [-0.5, 1.5] (was 3:
  the orange rings round stones on sunlit ground).
- ambient_occlusion.frag: the bounced light has its own radius,
  render.indirect_light_meters (3 m), with BOUNCE_STEPS 3 more steps
  beyond the occlusion's radius (up to BOUNCE_MAXIMUM_PIXELS 320) and its
  own horizons. Beyond the occlusion's radius a found point counts only
  its light minus what the shaders took for that direction (the ground's
  bounce below, the sky above): the occlusion did not take that arc away,
  so the full light would count it twice; the difference is the tint (a
  green meadow over a plain ground), and can be below 0.

- 38z: a facing not to be had (the neighbors in a line: a blade of grass edge on) made normalize() not a number in step 1, step 2 and the contact shadows; kept in the history it showed as white or black spots (the screen's lower corners, grass at the feet). Guarded (cross length), the temporal pass and step 2 skip a not-a-number; step 2 fades in from 0.4 to 1.2 m from the eye.

- 39a: within the occlusion's steps the bounced light weighs each point by the occlusion's falloff, not its own: by its own (3x the radius) a point 0.4..1 occlusion radius off gave back all its light where the occlusion took only part, and under the eaves the bounced light undid the occlusion.

## The bounced light, taken out (39c)

The screen space bounced light (38w..39a) is gone: it cost frames, made
the feet of stones glow and the terraces' ceilings change with the camera
(only what is on the screen sends light; downward faces have little light
of their own to divide by), and looked worse than the occlusion alone.
Kept from that work: step 2's light from round about as prop_body.glsl
gives it (the share), the not-a-number guards, the fade in from the eye.
The render.indirect_light* settings are gone.

## Animals turn going, not on the spot (39d)

actors.c: spot_turn_degrees (actors.ini; default 20 for ground_align > 0, else 0): standing, a straight walker turns no farther than that from spot_yaw_radians (where it last went; taken while moving or going 0.1 m/s), clamped at the end of move_actor (looks, sidesteps, bumps). Such a type with no turn_walk_fraction gets 0.4 (the cow had none: it span on the spot). Tried first: held while walking too, backing out at the limit: --sim walking in place 3x..30x (cow 176, pig 138, ram 380 vs 60, 5, 52); so walking is not held (blocked arcs still turn on the spot). Now: cow 21, pig 4, ram 28.

- 39h: a one-shot action of its own playing (eat, get_up, lie_down, pain; not dying, not backing) holds a walker still (wanted_speed 0): it slid a meter eating. --sim with the new models (old ini scales): ram walking in place 132 vs 203 without, pig 30 vs 11, cow 37 vs 36; pigs in for the night later (they finish eating).

## Walks ahead, not round (39i)

animals.c point_ahead (ROAM walks; the feeder walks and detours as
before): 8 tries 2..6 m (the last 3: 1.2..2.5 m) within ±20° of the
actor's yaw, kept only on its ground (on_ground: the pen's yard; a
flock's circle round the grazing place AND inside the yard; a free one's
circle), the one with 2.5 m of room from the others (their walk targets
when walking) preferred. Nothing: the cone ±45, ±90, ±180, the least
turn that finds ground; still nothing (a sheep left behind by its moving
flock): point_on_ground as before. Trace events ahead_0..3 / ahead_none
show which cone it took. Sim (1200 s, 16h): cow walking in place 57 -> 16,
pig 10 -> 2, ram 36 -> 27; cows take the ±20° cone 79% of walks, pigs
(small sty) 34%, rams 103 of 171 none (the flock moved on).

## The boredom walk (39j)

game/wander.c (wander_t, wander_style_t in game.h): Radu's design
(docs/claude/animal_ai_design.md). Every 0.1 s (each walker at its own
moment) it looks ahead look_meters past its nose: free, on (drift_chance
10% a look to turn drift_degrees 10 aside if that is free too); blocked,
±10 whichever is free (once its body has come round to the last turn: no
running ahead into a spin); neither, a step back (not at the walk's first
look, at most backs_most a walk); not even that, stands, tries
give_up_seconds, gives up. Its legs going and its body not getting on
1.5 s: caught, a step back or gives up. Engine: actors_wander (heading,
share of the walk; actor_t.wandering: wander_move, its own branch at the
top of move_actor; actors_play of a clip not its walk, actors_look_at, any
walk or stop end it) and actors_heading_free (three lines, middle and both
sides, at the feet and the middle, against the physics; others where they
are and in 0.5 s); wander_move's own step check is the same look, just
past its nose. potop_actor_info_t.wandering. Used by the cows (kind
.wander = &COW_WANDER, in place of point_ahead); hens, pigs, sheep still
point_ahead. Trace: the sample line has the yaw at its end now; events
wander_drift/turn/back/gave_up; tools/animal_trace.py --walk colours the
trails by them and counts turns on the spot (40 degrees within a second,
under 0.3 m on); animal_test.sh writes trace_walk.png too. Sim: cows
walking in place 57 -> 10, no turns on the spot (hens 299, pigs 133 still:
theirs next).

39k (Radu's test of 39j: too many gratuitous steps back, ugly; the slowed
turn odd): blocked ahead, wander looks for the nearest free way 10 degrees
at a time out to search_degrees (40 for the cow) before a step back (the
last resort); caught (legs going, body not, 1.5 s) it turns the same way,
only its body not coming round either (rump against something) makes it
back. wander_move keeps the full walk through a turn (no cos slowdown);
COW_WANDER speed_share 1.0. animal_trace.py --walk: black a step back,
violet jitter (not walking, moved over 1.5 cm a sample: the physics), red
spin / in place (the dots red too). Sim: cow steps back 488 -> 54 a run,
walking in place while roaming 14 (39i base) -> 4; jitter cows 141 samples
(at the troughs mostly: to look at).

## Walking round a curve (39l)

actor_type_t walk_left_action / walk_right_action (ini walk_left_action,
walk_right_action; default names walk_left / walk_right) and
walk_turn_degrees (default 15: a cycle of those). choose_animation, going
and turning faster than half (0.25 to stay) of walk_turn_radians_per_second
at its speed: walk_left (turn_rate > 0: toward +X, its left) or
walk_right, at the walk's pace. start_walk: between walk / walk_left /
walk_right the new clip starts at the same point of its step (the
models' phases are the same: tools/clip_check.py showed the nearest pose
is the same frame for all six), the crossfade on top. wander_move turns
no faster than walk_turn_radians_per_second while moving (a cow 12.5
degrees/s: a 4 m curve), at turn_degrees_per_second standing. wander.c:
past search_degrees, a corner: the nearest free way out to 180, stopped,
turned on the spot (turn clips), then on (wander_corner; blue in --walk);
the step back only after that. While its body still comes round, the
blocked wait does not count (wander_body_turning). COW_WANDER look 2.5 m;
PIG_WANDER (1.2 m) and HEN_WANDER (0.4 m, 15 degrees, 60 searched) new:
cows, pigs, hens wander; sheep still point_ahead (the flock). Sim: cow
steps back 54 -> 3, corners 47, roaming in place 2.
tools/clip_check.py: bone checks of a glTF's clips (jumps, loop seams,
nearest poses between the walks, foot slip moved as the engine moves it).

39m (Radu: "it jumps, from walk_left to walk_right and back"): measured
with POTOP_ANIMATION_LOG / POTOP_ANIMATION_TYPE (actors.c logs each frame
the actions, times, crossfade, speed, walk_curve) and
tools/animation_check.py (rebuilds the drawn pose from the glTF: switches,
switches inside a crossfade, joint jumps). Found: walk <-> walk_left/right
switched every 0.5-1.5 s, left <-> right straight 86 times in 300 s, the
crossfades cut off (a switch in a crossfade drops the one fading out),
stop-go flicker against an obstacle (idle/walk/turn every 1-6 frames), and
the clip fading out ran at rate 1, not its own. Now: no switching inside
the walk: actor_t.walk_curve (-1..1, eased 2.5/s toward turn_rate over
walk_turn_radians_per_second) mixes walk_left or walk_right into the walk
at the same point of the step (bend_walk, in update_pose, for the clip
fading out too); choose_animation only the walk (going: speed over 0.05 to
start, over 0.02 to keep on); wander_move's blocked step holds it 0.5 s
(wander_hold_seconds); previous_rate. Cow, 300 s: walk_left/right
switches 0 (were ~650), walk <-> idle 214 (were ~430).

## The farmer (39p, for now)

game/farmer.c: one farmer (actors.ini [farmer], data/actors/farmer.pact:
idle, walk, walk_left/right, turn_left/right, idle_look/stretch/wipe/
hips, door_push, door_pull, 2.667 s, hands on the leaf at ~0.6 s) spawned
once the animals' homes are known, 3 m out before the first home's first
door. His doors: door1..door12 of every animal home within 200 m of that
one. Round: a random door (not the last), opened if shut, shut if open;
potop_actor_go_to a point 1.2 m out on the swing side of his spot, then
walk_straight_exact onto the spot facing the door, the clip, the door set
swinging at 0.6 s (potop_door_set), a breather (an idle clip, 2-6 s).
Opening: door_pull, standing beyond the latch edge on the swing side
(hinge + along*(w+0.3) + swing*0.35, facing the latch: the leaf swings
past him). Shutting: door_push, beside the open leaf's end behind it
(hinge + swing*(w-0.15) - along*0.45, facing along). potop_door_info:
hinge, along (the longer of the leaf's bounds' X and Z, by their sign),
swing (the open pose's turn), width, height, open, moving. Trace events
farmer_opened / farmer_shut / farmer_no_way / farmer_lost /
farmer_step_short / farmer_door (his doors, at the start).
farmer_travel.json (root motion per frame) not used: his clips are in
place like the smith's.

39q (Radu: he walks through fences; at the hens he tries a door that is
not there): the door's along was taken as the leaf's X always (a door in
a wall along Z came out 6 cm wide, its swing side wrong: the hen hut's
door "beside the wattle"); now the longer of X and Z. The farmer: a door
is picked only if his paths reach a side of it (potop_find_path, ending
within 0.8 m; the walk's end then where they end, on open ground), the
swing side first (opened by pulling, shut by pushing), else the other
(opened by pushing); stopped short of it (more than 1.5 m): another door,
never a straight walk on from wherever he is (that walked him through
fences); after the clip he backs out to where he came from (LEAVING);
no way to any door (his paths do not start where he stands): a step or
two out to where they do (farmer_steps_out). Still: the doors have no
body and the paths do not know them, so he walks through a shut gate.
1200 s sim: 22 doors, steps_out 43 times (by the hen hut), 3.8% of the
samples inside a grid obstacle.

## Fences' tops and doors in the navigation (39r)

The farmer went into the hen run over its back corner: the fences' tops
(object surfaces a meter up, 10 cm wide) were nodes, and a step onto one
from the ground was allowed by the slope rule (0.84 m a cell, 1.19 m
diagonally at a 40 degree slope): up diagonally, along the top, down
inside. navigation.c step_allowed: between the ground and an object's
top only step_meters; the slope only ground to ground or top to top (a
deck, a ramp). Console: "path <type> <x> <z>" (the way, with surfaces)
and "cell <type> <x> <z>" (navigation_describe at the ground and a meter
at a time above).

Doors as links (navigation_link_t, navigation_set_links, up to 512): a
way from the cell of one end to the cell of the other, across what is in
the way (a 0.84 m gate falls in taken 1 m cells: never a way before).
Open: anyone; shut: only an agent with opens_doors (actors.ini
opens_doors = true: the farmer). A shut one costs 3 m more. Only from a
terrain node to the other end's terrain (within max(step, 0.6 m)). The
pulled path's waypoints of a link: its exact ends (lined up with the
gap). world_frame.c world_update_door_links (each frame, before the
actors move; in the sim too, render_frame is not every step): every
module door (objects_door_list) but a MODULE_PART_WALL_DOOR one, its ends
DOOR_LINK_OUT_METERS (0.9) out before and behind its leaf's middle, open
when open and not swinging. house_grow.c: a hut_door not in a cabin's
opening (door_hole_next) is a wall door (no way through: the pigsty's
man's door, the hen hut's door), flagged so. The farmer: only doors with
a passage; his spot asked of the bodies (potop_actor_can_stand: by a
fence it is in a taken cell); a shut door of his on the way to the
approach (its two link ends one after the other in the path):
that one first, opened from his side (farmer_gate_first). 1200 s sim:
36 doors swung, all four farms but the stana's hut (unreached: to see),
0.9% of the samples in a grid obstacle, nothing over a fence.
Walkers on a path still do not collide with bodies (the cow yard's
collision has its gate shut: the farmer walks through that box when the
gate is open, as he should; when doors get bodies the collision's gates
must open).

## Grass: what is the same up a blade, once a blade (39r)

Fable's find: grass.vert ran 7 times a blade (far blades too: degenerate
vertices) and read each time the ground color, the surface (silt, wet),
the variation twice, the sky occlusion and bounce, all at the root; the
fragment took 9 shadow taps on blades two pixels wide. Now the scatter
(grass.comp, write_blade) works out once a blade: the base color
(before the tip's lightening, the silt's brown, the gust), the silt, the
sky seen and the bounce light (sky_light_at at half height, normal up),
the sun left by the shadow maps (9 taps) times the clouds' (at half height
plus 0.3 m toward the sun). Still 8 words a blade, packed (uint buffer;
grass.vert reads two uvec4): foot xyz float bits; half2 height+width;
half2 flatten; bytes face turn, sun, sky seen, silt; bytes sqrt(color/2);
bytes bounce rgb + shared exponent (2^(e-128)).
The compute has the scene block at uniform 0 (grass_block at 1, its
pyramid matrix renamed hiz_view_projection), 16 samplers (shadow maps 0-1
first, shadows.glsl's; then the old nine; material colors, sky occlusion,
layers, bounce, cloud shadows), the pyramid at storage binding 16.
grass_world_t carries scene and the two shadow textures; grass_draw lost
its shadow arguments. grass.vert has no samplers left; grass.frag only the
variation texture (underwater.glsl's), lights at binding 1.
Known: a blade near the eye is all shade or all sun (an edge across it is
lost); accepted.

## Water marks taken out (39s)

ground_water.glsl now only water_at() (under, to_surface: the four cells
round, 4 depth fetches + heights where wet), apply_water_wet, water_light
(caustics). Moss on rocks: smoothstep(0, 0.03, under), no memory. Removed:
water_marks.c/.h/.comp, render.water_marks, world->water_marks, the marks
sampler (GROUND_BINDING + 2; scene_ground_bind binds 5 now,
OBJECT_FRAGMENT_SAMPLERS 13, LIGHT_BINDING 13), scene_ground_set's third
argument, scene_ground_marks_ready, ground_map.w (0, unused).
RECORD_NO_MARKS is gone (record word 7: no flags now).

Dry flag (39t, Fable's idea): objects_follow_water keeps the water;
find_cells (camera pass only) marks each visible grid cell dry when every
water tile within its bounds + 12 m (the objects' reach) + 2 cells is
WATER_TILE_DRY with tile_total_depth 0 (cell_dry). The cells' buffer is
now [visible bits][dry bits][ranges]; cull_uniforms_t.water (x: dry bits
start = cell_words_used, y: 1 on the camera pass), work.w = 2 * words
(was cell_visible_words: the staging's room, wrong after a smaller grid).
objects_cull.comp adds DRY_FADE (4096, the old NO_MARKS_FADE slot) to a
grid object's fade (not loose, not strays, not impostors); the three
shaders decode it and water_at(position, dry) returns at once. Actors
(their own instances) always look. Checked by forcing dry -> under water:
everything but the cow went wet.

## The tools' previews and the scene block (39u)

world_to_clip / clip_to_eye use view_projection_relative and its inverse
(from the eye); the plant, prop and house previews filled only
view_projection, so nothing was drawn (just the clear color). They now
call scene_uniforms_set_look (in scene_ground.c: the tools link that file,
not scene_uniforms.c). Whenever the scene block gets a new matrix the
shaders lean on, the previews need it too. The plant preview's object
pipeline also lacked object.vert's location 7 (emissive groups, UINT2;
INSTANCE_FLOATS 11 there now): caught by VK_INSTANCE_LAYERS=
VK_LAYER_KHRONOS_validation under lavapipe.

## Lichen and moss: work skipped where there is none (39v)

prop_lichen: a cell's number hash first; number >= amount * open means no
patch can be there (chance <= amount * open), so its middle's three hashes
and the colonies noise are skipped. No cells at all when lichen_amount *
open is 0. Moss: the sky-hidden lookup only with moss_amount; its four fine
noises (31, 23, 85, 37) only where moss > 0. Exactly the same picture
(prop editor boulder: 0 pixels differ).

## Sky occlusion layers in one RGBA8 texel (39w)

The four layers in the air (2, 6, 15, 35 m) were one R8 texture with the
layers one under the other: sky_seen_above read the ground and then layer
after layer (up to 5 reads). Now layers_texture is RGBA8 layer_size^2 (r
the lowest): sky_occlusion_finish_layers.comp divides the four rows of the
sums into one texel; sky_layer_values() reads all four at once (canopy_cover
takes .a). The map file and sky_occlusion_download/upload keep the old
layout (R8, one under the other): interleaved on upload, split on
download. Checked: same picture as before with the occlusion worked out
(set render.sky_occlusion_directions_per_frame 32 makes it finish in ~11 s
under lavapipe).

## Value noise from a lattice texture (39x)

For phones and old Intel GPUs: value_noise (terrain.frag,
grass.comp) and prop_noise (prop_body.glsl, props and buildings) no
longer hash 4 / 8 corners: engine/noise_lattice.c makes a 512x512 byte
lattice (PCG, the same every run), materials.c puts it in the variation
texture's green (now RGBA8: red the cloudy noise as before, blue the
lattice moved by (37, 17): the next slice for the 3D noise). One textureLod
at mip 0 of (mod(cell, 512) + smoothstep(fraction) + 0.5) / 512 gives the
same interpolation as before; 3D: slice z is the 2D lattice moved by z *
(37, 17), green and blue are z and z + 1, mixed by the third smoothstep.
material_map.c's CPU value_noise is noise_lattice_value (the patches
match the shaders). The pattern is new (other dice: the ground's patches,
the moss and lichen on a given stone land elsewhere), same rules. Period:
512 cells (at x0.6, 850 m).

## Shadow filter: 4 taps (39y)

shadow_lookup (shadows.glsl) was 3x3 hardware PCF taps spread 1.5 texels
(far map) / 0.75 (near). Now Castano's 4 taps: exactly the 3x3 at one
texel's spacing (per axis texel weights 1-f, 1, 1, f as two bilinear taps
weighted 2-f and 1+f), for both maps; the spread parameter is gone. So the
far map's edges a little harder (about 4 texels across instead of 5), the
near map's a little softer (4 instead of 3.5). Radu's choice; if the near
map's twigs wash out, the fallback is 9 taps at 0.75 for the near map only.

## Light clusters from gl_FragCoord (39z)

cluster_of (lights.glsl; lights and decals both call it) no longer
projects the point (world_to_clip, a divide): the tile comes from
gl_FragCoord over light_screen.xy (new vec4 in the light buffer after
light_slicing; light_header_t.scene_pixels, from lights_frame_t, filled in
world_render.c as render_target_begin sizes the scene: window times
render_scale). y: 1 - gl_FragCoord.y / height (SDL GPU's framebuffer top
row first; the tiles count from clip space's bottom). The slice still
needs the log of the distance. Zero size or no layout (the editors' empty
buffers): no cluster. Checked at night with lamps and the torch: the same
picture as before.

## Lights cut off along the tiles (bug, 39z2)

Radu, at night through a scope: a lit window's light cut along a tile row
and column (the top of the lit wall missing). The index room
(LIGHTS_INDICES_MAX) ran out: the room was handed to the clusters in their
order ((slice * 9 + y) * 16 + x), so the last clusters (far slices, top
rows) got none and a light showed in some of its tiles only. Zoomed in,
each light covers many more tiles. Now: the lights sorted nearest first
always; in cluster_spheres a light (or decal) whose tiles x slices do not
fit what is left is left out whole (dropped++), never cut; the room is
262144 (was 65536; 1 MB, only the used part goes up each frame).

## Texture averages as uniforms (39z3)

terrain.frag read textureLod(material_color_array, ..., 16.0) per
pixel twice: the macro texture's average (sample_material's shade) and the
grass texture's average (rock_weathering's green). Both constant: now
materials.c decodes each color layer's smallest level (BC7, bcdec:
texture_cache_layer_smallest) into materials->layer_average, and
terrain_renderer.c sends terrain_block.macro_averages[material] (rgb raw,
a luminance) and grass_green (linear, x0.8). Same picture.

## Haze per vertex for grass, plants (39z4)

grass.vert (location 4), plant.vert (11) work out
haze_amount (clamped) per vertex; the fragments mix by the interpolated
value instead of the exps per pixel. A blade, a card
are small against how slowly the haze changes. Terrain, props, objects,
water keep theirs per pixel (big triangles).

## Grass scatter: only the part of each square the view reaches (39z6)

Fable: each level dispatched its whole square round the eye; most spots
fell out of the ring or out of view, and the frustum test came after the
ground's four reads. Now grass_prepare bounds what the view can reach: a
seen blade is within distance across and within rise (eye to lowest or
highest ground, + 2 m) up or down, so within reach = sqrt(d^2 + rise^2) of
the eye, so inside the view's pyramid cut at depth reach; the x, z box of
the eye and the four corner rays at that depth (+3 m) is cut with each
level's square. columns in grid.z, rows in control.w (was a square side).
In the shader, before ground_height: each plane tested with the height
unknown (the most the plane's y term can give between 0 and the highest
ground + 2 blades). Same picture.

## Hi-Z: two levels a pass, level table as uniforms (39z7)

hiz_build.comp makes two levels a dispatch (the second straight from the
source, through the first's coverage: each dispatch reads only what the one
before wrote): mode 0 copies level 0 from the image and makes level 1 from
it; mode 1 makes levels L and L + 1 from L - 1. About half the passes.
hiz_level_table (offset, width, height per level) goes to the grass
scatter's and the culling's uniforms (hiz_levels[16]) instead of a loop
summing the levels below for every object and blade. Checked with a
temporary CPU readback: 10 levels at 640x360 (odd sizes on the way), every
texel the max of what it covers, 0 wrong; same picture.

## Terrain textures: water-only refresh (39z8)

water_tiles.comp TILES_RENDER marked every tile whose water changed
GROUND_DIRTY, so water_ground.comp rewrote its height, normals (nine height
reads) and surface though the ground had not moved. Now it sets
TILE_FLAG_WATER_SHOWN_DIRTY (64); TILES_GROUND lists such a tile (without
GROUND_DIRTY / SETTLING) as tile | GROUND_ENTRY_WATER_ONLY, and
water_ground.comp writes only the surface's wetness (g) and water on it
(a), keeping silt (r) and bare rock (b) as shown. Ground changes (erosion,
collapse, the CPU's edits through water_sources) still set GROUND_DIRTY:
the full rewrite.

## Water: dry cells of active tiles cost less (39z9)

water_fluxes.comp writes a cell's fluxes and concentration only when they
change (most cells by a narrow river send nothing, step after step).
water_depths.comp: a quiet cell (sends nothing, no neighbor deeper than
film_units: only those send) is only counted (totals, max depth) and
skipped: no neighbor fluxes or concentrations read, nothing written. Not
quiet: a neighbor's concentration read only where it sends; aux, sediment,
depth written only when changed. A tile where nothing moved (max change 0,
no sediment change) no longer sets CPU_DIRTY | RENDER_DIRTY (no download,
no texture refresh). Note: a sleeping neighbor tile's dry cell with a stale
nonzero flux is no longer received from (was water out of nothing).

## Rocks jerking when water moves elsewhere in their tile (bug)

Radu: shooting the water gun, rocks on the dry bank upstream jerked. A
sleeping body in an active water tile (64 m wide) is looked at; it woke
when "unsupported" (its lowest sample point more than HOVER_METERS over
the heightmap: on a slope a rock's middle sits over the ground below it)
even with no water at it, then settled onto the collision tiles with a
jerk. Now unsupported counts only with water under some sample point
(water_push_t.wet): the ground washed away from under it.
Not it (no "under the ground" log; a hop of a few cm): a sleeping body
woken by a film of water (its speed, flux over next to no depth, passes
wake_flow) settles onto the collision tiles with a hop. Now a sleeping
body wakes from the water only when the deepest water under its points is
at least max(5 cm, 15% of its height) (water_push_t.deepest).
FOUND (debug logs): the erosion resync of a physics ground tile (64 m)
called wake_bodies_in_rectangle over the whole tile; lift_above_ground
lifted every loose rock whose box bottom was under the heightmap at its
middle (they rest 5-30 cm "into" it on slopes, against the tile's
triangles) to ground + 2 cm: a hop, all over the tile. Now the resync
keeps the tile's old heights (previous_ground) and a loose body is touched
only where the ground under it moved by 2 cm or more: risen, the body goes
up by that much (not to the top) and wakes; sunk, it wakes and falls.
Tools' changes keep the old lift. (The wet / deep_enough wake conditions
from the two misses stay: harmless, sensible.)

## Models in view by type runs (39z10)

find_cells marked the models in view object by object over every visible
cell's range (the big instance array, every frame, camera and near
shadow). objects_sort now ends with make_type_runs: each cell's runs of
one type (a type's objects lie together, sorted by draw distance):
run_first[cell] .. run_first[cell + 1] - 1, run_start / run_type. The
frame marks by runs whose start is before the binary search's cut. A type
changed since the sort is a stray (marked by the strays' loop); added
ones by the tail's. run_cells != cell count (memory out): the old loop.

## Clean water: no neighbor concentration reads (39z11)

water_fluxes.comp writes TILE_CARRIES_SEDIMENT (tile word 18): 1 if any
cell of the tile sends silt this run (concentration > 0), kept till it
runs again, as its cells' aux.x are. water_depths.comp reads its own and
the four next tiles' words; none carries silt: no neighbor's aux read for
the concentration (sediment_in stays 0, exactly what the reads gave).
Not TILE_SEDIMENT (the silt held, from the last depths pass: erosion adds
silt between, it could be 0 while cells send some).

## Water substep: 7 dispatches, not 8 (39z12)

CONTROL_RESET_TILE_LISTS is gone from the substep loop: the active and
update counts are emptied by the arguments passes that run anyway, after
they read them (water_control.comp CONTROL_RESET_UPDATE_AFTER on the
first, CONTROL_RESET_ACTIVE_AFTER on the second: nothing after it reads
the active count); the first substep's by STEP_BEGIN | RESET_TILE_LISTS.

## Terrain drawn last of the opaque things (39z13)

render_frame drew the terrain first, then objects, grass, actors. Now the
terrain comes after the actors: its shading is the dearest per pixel and
what stands on it is in the depth buffer already, so early-Z turns away its
hidden pixels. Same picture. (Things behind hills are drawn first now, but
the Hi-Z culling already leaves most of them out.)

## Objects drawn near first, roughly (39z14)

find_cells (camera) keeps model_distance: each model's nearest visible
cell (by the type runs: mark_type_distance; loose ones and strays FLT_MAX,
drawn last). objects_draw sorts the draws by it (order_draws: a model's
draws stay together, in their order) and draw_models walks that order;
the building batches (multi-draw per material) cannot be split, so the
buildings' group goes first of all instead (the biggest occluders), then
the others, props, shells, plants, the alpha groups. Coarse
(per model, per cell), as Radu asked: near enough. Same picture.

## A material's levels in one call (39z15)

Fable: a model's four levels of detail each had a draw per material (zero
instances where no object is at that level), each bound and pushed. The
draw table's others (group 2) are now sorted model, material, level, and
draw_models sends a material's consecutive levels in one multi-draw
(SDL_DrawGPUIndexedPrimitivesIndirect, count = the run): the uniforms are
the material's, the same for each level. Not merged on the camera where
a level fades what the next leaves out (draw_drop_levels: per draw).
Checked on a generated 768 map with forests: same picture.

## Textures not bound again (39z16)

draw_models keeps what it bound last (the color texture's slot, the three
maps, the sampler) and skips binding the same again: models sharing an
atlas, a set's props, a material's next draw. Starts unknown after the
batches (they bind their own).

## No impostors (1 Jan 2027)

Taken out, code and all, as Radu asked: impostors.c, their shaders, arrays,
settings, console commands, the far shadow map's and the mirror's. Every
object is its level 3 out to its draw distance. What older notes above say
of them is history. Left of them: thumbnails.c (the object browser's
pictures: the baker's one picture from three quarters, made at the first
one asked for). Read and ignored: `impostor` in objects.ini and in plant
recipes, the fourth float of OBJECT_FILE_LOD_METERS, module flag 0x08. The
model table of objects_cull.comp is five vec4s now (MODEL_WORDS,
MODEL_FLOATS).

## The new populator, a piece at a time (1 Jan 2027)

Console `populate cliffs` (world_place_cliffs, place_cliffs.c): the first
piece; villages, roads, fields, small rocks and the woods come after it, each
a piece of its own, tried on a loaded map (no undo: load the map again). It
removes every cliff_1..6 and outcrop_1..4, finds the mountains' feet on a
coarse height field (4 m; snapped to the real ground by ground_along), walks
along each in runs (a noise leaves gaps), picks the cliff by how high the
mountain stands behind it, and fits the ground (fit_ground: level in front,
up to the top behind, the step hidden in the rock by the model's own tops,
shape_make; a second pass keeps one cliff's ground out of another's front).
No water within 3 m is touched, nothing built or laid out, no road. Works on
a baked map too (not tried). All its numbers are defines at the top. Cliffs
for the slopes themselves (no foot, sunk into the mountain): not made yet.

Console `populate boulders` (world_place_boulders, place_boulders, the end of
place_cliffs.c), after the cliffs: what came down from them. fallen_1..8
(rock_plans: blocks broken off in the cliffs' limestone; crag_* is
quartzite and is left alone) in heaps, a big one and 4 to 12 lesser round it,
under most cliffs and, by a noise, along the other feet. Each leans with the
ground and a little besides, sunk until its whole foot is in it
(lay_boulder). The ground is not changed. Run again, it takes its old ones
away; populate cliffs clears those in its way.

Console `populate` alone runs every piece in its order (populate_command's
table, console_commands.c: a new piece is a line there).

Console `populate trees` (world_place_trees, place_trees.c), before the
rocks: every tree and dead wood of no layout away, then whole woods: a noise
cut so that 0.42 of the map, or 0.62 of where trees can
grow, is over it (on earth; on the cracked clay only one here and there) (lay_out), each coarse cell's land
by how high it is among all that is no mountain and how near a mountain's
foot (level): the lowest 48% of the woods oaks, lindens, chestnuts.., 24%
beeches, the rest spruces; all well mixed (pick_kind: no two of a
kind within 16 m if it can be helped, there is one model of each), a little
more of a stand's own
(stand_kind: a Voronoi of 120 m); birches and smaller ones at the edges,
clearings, single trees in the open, willows by the water, palms on sand, a few dwarf pines and spruces on the mountains' earth (grow_brush),
dead wood in the woods alone. A tree on a slope is sunk till its foot's whole
rim is in the ground (place_foot_radius, place_sink). tree_kinds is the table of who grows where: a
new tree has to be put there (the console names those that are not). place_map.c/.h: what all the pieces share.

Console `stream [stone | timber | none] [mill]` (world_place_river, place_river.c), a
trial, no piece of populate yet: a river's bed from where the screen's middle
looks. find_way: the cheapest way over the coarse field (Dijkstra) that never
climbs, cuts at most 11 m, keeps to valleys, round what is built and the
cliffs, to water, the map's edge or the lowest ground; find_lakes: begun in or by
a lake it comes out of it, and it never goes to a lake that stands higher; make_line: smoothed,
winding; make_bed: never climbs (between a line that cuts every rise and one
that fills every dip); find_bridge: a straight level stretch, the ground
brought to one level at both ends; carve: outer banks steep, inner shallow,
sand on the bed, the clay some 3 to 9 m past the banks made earth (grass) (smooth_cells rounds the 1 m steps); dress_banks: stones, reeds,
weeds, willows by where the ground meets the water's level; with `mill` a watermill on the right bank
(find_mill, add_mill: 4.7 m from the river's middle, the land level round it);
fill_river: 0.6 m of
water and a spring. Run after the trees and rocks (it clears what is in its
way); it turns the erosion off (console `erosion on | off`, world.no_erosion;
the --no-erosion option is the editor's alone); then bake. `river` is kept for a wide one.

Console `populate shrubs` (place_shrubs, in place_plants.c), after the rocks,
before those below: shrub_kinds (hazel, hawthorn, hawthorn_flowers, dog_rose,
juniper: objects.ini's bushes), grow_belt along the woods' edges, grow_thicket
in the open, on the dry grass of the clay, junipers high up.

Console `populate wood`, `populate plants` (place_plants.c), after the rocks.
sort_at says what sort of place a spot is (place_sort_t: under broadleaved
crowns or conifers, woods' edge, meadow, clay, its border, sand, arid, heights);
plant_kinds is the table of what grows where, in patches of one kind;
patch_chances how thick each place is. look_at_map marks what is solid in half
meters (rocks and logs by their outline from above, trunks) and the crowns.
grow_by_water, grow_at_rocks: the banks and lakes, the rocks' feet. The trees'
piece leaves the dead wood alone.

Console `populate rocks` (world_place_rocks, place_rocks, same file), after
both: the other 36 kinds (rock_kinds: name and sort), the old ones away
first. River stones within 2.5 m of water and no deeper than 0.45 m; the old
small props (boulder_small, boulder_holes, river_rock) among trees, never
where one stands; boulder_1..4 out to 150 m from the mountains' feet, thinner
the farther; small ones of those three over the whole plain, in patches
(find_plain_rocks); outcrop_1..3 in the meadows, 45 m from any cliff (by that
the next run tells them from place_cliffs' own); all the hoodoos in one place
of the map and all the crags in another (find_area, fill_area; the console
tells where); standing stones 1 to 3 together in the open; a tor on a hilltop; two of each arch, at
the best of 4000 places (level under it, high round about). None of them on
ground that falls over 35 m within 120 m but the woods' and the rivers'. How
each sort lies: sort_lies. The ground is not changed. After villages or woods
are made again: run again.
