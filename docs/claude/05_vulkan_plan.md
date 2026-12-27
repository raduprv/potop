# From SDL_GPU to Vulkan: the plan

**Done (27 Dec 2026): SDL_GPU is gone** from the engine, the game, the
editor and the tools; `gpu_vulkan.c` is what `gpu.c` stands on, and
`GPU_BACKEND` is not looked at any more. Only WreckingBall
(`side_projects/wrecking_ball`) still has its own renderer on SDL_GPU. Gone
with it: the objects drawn by textures bound, a draw at a time, and their
float vertices (every model's are packed); `POTOP_NO_TABLE` and
`POTOP_NO_VULKAN_11`. What
is below is kept as it was written.

Status: a proposal (17 Dec 2026). No engine code has been written for it.
Radu reads it and cuts what he does not want; after that it is the contract
both Claude sessions work from. Sections 1 and 2 are settled with Radu; the
rest is Claude's design and may change.

## 1. Why, and what was decided

Radu's reasons, in his order:

- SDL_GPU's share of the main thread goes away, and the main thread is
  wanted for the game (physics that already falls behind at a wreck,
  animals, villagers with a day's routine).
- Things SDL_GPU cannot do at all: hardware ray tracing, DLSS and its like,
  a table of all the textures bound once (bindless), draws counted by the
  GPU.
- Less traffic over the bus and through the cache every frame.

Decided:

- **Vulkan 1.3 is the least.** On Nvidia that is the GTX 750 and later
  (Maxwell, 2014); the GTX 600 and most of the 700 series stay at 1.2 for
  good. Runs on whatever has 1.3: Linux, Windows, Android where a device
  has it, Macs through a layer as a bonus.
- **An engine, not a game.** It scales down by content (small maps, little
  physics) and by what the card says it can do, asked at start. Nothing
  above 1.3's required features is assumed.
- **Ray tracing is optional** and never the only way. Its first use keeps
  the sky occlusion's baked texture up to date (section 9); a card without
  it reads the texture as baked. "No ray tracing, no feature" is right only
  for features that do not exist today (lamps' shadows, true reflections).
- **DLSS and its like come last.**
- **SDL_GPU is gone at the end.** SDL stays for the window, input and
  sound. The tools move last and are no priority.
- **One thread records the frame**, as now. The layer must not rule out a
  render thread later, but none is planned.
- **The memory allocator is VMA** (one C++ file with a C interface).
- **The picture need not match pixel for pixel**, where there is a reason
  and Radu is told. Except in stage 1 (section 10), where any difference is
  a bug by definition.
- **Who does what:** Opus the bulk, mechanical moves; Claude (Fable) the
  layer's design, the Vulkan core, two reference conversions, the review of
  every diff, and the design of what comes after.

## 2. What is there now (counted on a8139e1)

| | |
|---|---|
| SDL_GPU calls in `engine/` | 814, in 34 files |
| ... in `tools/` | 137, in 8 files |
| ... in `side_projects/wrecking_ball/wb_render.c` | 262 (its own renderer) |
| ... in `editor/` | 2 |
| distinct SDL_GPU functions used | 75 |
| `SDL_GPUTexture *` written in `engine/` | 430 times |
| shaders | 36 vertex, 44 fragment, 41 compute (and the compute's subgroup variants) |
| pipelines made through `gpu_make_pipeline` | 50 call sites |
| compute pipelines through `gpu_load_compute` | 43 call sites |

Most called in the engine: `SDL_BindGPUFragmentSamplers` (55 sites), the
pipeline bind (47), the uniform pushes (36 fragment, 30 vertex, 29
compute).

What already helps:

- **`engine/gpu.c` (1529 lines) already wraps** the device, the frame,
  the window's picture, uploads through a staging area, texture and buffer
  creation (with the VRAM table), shader and pipeline creation and the
  shared samplers. Only what happens *inside a pass* is raw SDL_GPU.
- **The objects are already drawn GPU driven** (`objects.h`, objects_t):
  a compute pass culls and groups by model, and every material of every
  model is one indirect draw. What is left on the CPU is the loop over
  those draws (a bind of the material's textures and a push for each) and
  the grid cells' visibility.
- **Shaders are GLSL compiled to SPIR-V** for Vulkan already.

What SDL does quietly, that becomes ours:

- descriptor sets made and written for every draw; uniform data copied
  into its ring for every push;
- image layout changes and barriers;
- a resource released while the GPU still uses it kept alive until it is
  safe;
- "cycling" a buffer or texture written twice in a frame;
- the swapchain, its recreation on a resize, frames in flight.

What SDL lacks and Vulkan gives for free: **timer queries**.
`gpu_timer.h` does nothing today ("SDL_GPU has no timer queries"); the
console's gpu_costs measures by leaving parts out and reading the frame
rate. With timestamp queries each pass reports its own milliseconds.

## 3. The shape of the layer

The layer is `gpu.h`, grown: everything a renderer needs, and no SDL_GPU or
Vulkan type in it. Two implementations behind it while the move lasts
(`gpu_sdl.c`, `gpu_vulkan.c`), one at the end.

### 3.1 Handles

`gpu_texture_t`, `gpu_buffer_t`, `gpu_sampler_t`, `gpu_shader_t`,
`gpu_pipeline_t`, `gpu_render_pass_t`, `gpu_group_t`. While SDL_GPU is
underneath they are SDL_GPU's own types under other names (typedefs), so a
file that has moved and one that has not hand each other textures and
passes as they are, and the move can go one file at a time. Under Vulkan
they become the layer's own structures.

SDL_GPU's constants (texture formats, compare operations, cull modes)
stay as the layer's vocabulary for good: the Vulkan backend translates
them by a table. Renaming hundreds of constants would buy nothing.

A resource that is replaced (a texture grown by the streaming, a target
remade on a resize, a borrowed texture that became another) is told to
the groups that hold it, by `gpu_group_set_texture`, when it changes. There
is no hidden indirection behind a handle: simpler, and the same call
under Vulkan rewrites the one descriptor.

### 3.2 Three levels of resources

Resources are grouped by how often they change, and each group is bound
once at its level:

| Level | Holds | Bound |
|---|---|---|
| scene | the scene's block; the shadow maps, the clouds' shadow, the sky occlusion, the ground and water maps, the dome | once a pass |
| material | a thing's own textures (color, normal, the ARM map) | once a material, or once a frame where the card has the big table |
| draw | what one renderer needs beside those (its buffers, a picture of its own) and a small block of numbers | once a renderer's run of draws; the numbers at every draw |

A **group** (`gpu_group_t`) is made once from a layout and a list of
handles, and bound by its handle. It is not rebuilt each frame. Changing
what a slot of it holds is allowed and rare.

A **material** is a handle. On a card with the big table it is an index
into one array of every texture, bound once, and many materials go into
one draw. On a card without, it is a small group of its own, bound when the
material changes: as today, but made beforehand. A renderer is written the
same for both.

The **draw's numbers** are a block of at most 128 bytes (Vulkan's
guaranteed push constant size) made of vec4 and mat4 only, so that its
layout is the same whether it travels as a push constant or, on SDL_GPU
meanwhile, as a pushed uniform block. A renderer needing more keeps a
uniform block in its draw group.

### 3.2.1 The scene's group while SDL_GPU is underneath

Found when the objects' draw path was read (17 Dec 2026), before any of
it was moved. The textures every lit shader reads do not sit at the same
slots from one shader to the next, nor in a row: far shadow 0, near
shadow 1, the flat clouds' field 2, then in the objects' shaders the
material's color at 3, the clouds' shadow at 4, the material's maps at 5
to 7, the ground and sky occlusion maps from 8 (`GROUND_BINDING`), the
lights' buffers after them (`LIGHT_BINDING`, the shader's count of
textures: 13 for objects, 16 for the land, 13 for water, 8 for impostors,
3 for grass). The land's shader holds
16 textures already and binds only the shared ones it reads; SDL_GPU wants
a stage's textures numbered in one row with none left out.

So the scene's group cannot be "the same nine textures at slots 0 to 8 in
every shader" under SDL_GPU: the land would need 18 slots. And numbering
the shaders anew to make each group a row changes every lit shader and
every place that binds them at once, which is the opposite of one file a
commit.

What is done instead:

- The scene's group has **named entries** (far shadow, near shadow, flat
  clouds' field, clouds' shadow, ground height, ground water, sky
  occlusion, sky layers, sky bounce, lights, clusters ...), filled once a
  pass by whoever owns each.
- Under SDL_GPU each pipeline says, when it is made, **at which slot each
  entry sits in its shaders, or that it does not read it**. Binding the
  scene's group for a pipeline binds the entries it reads at those slots.
  The shaders' numbers stay as they are, and their SPIR-V byte for byte.
- In a shader an entry is named, not numbered: `binding = SCENE_CLOUD_SHADOW`.
  Built for SDL_GPU the name is the slot that shader has always used
  (defined in the shader); built for Vulkan it is the entry's fixed place
  in set 0, the same everywhere, and the group is bound once a pass.
- A material's group and a draw's group may likewise have gaps under
  SDL_GPU (the objects' material is slots 3, 5, 6, 7): each of their
  entries carries its slot.

`gpu_group_first_slots` (a group as one row from a first slot) stays for
the groups that are a row, as the sky's is.

### 3.3 Passes

`gpu_pass_begin` takes the color targets and the depth target, each with
what is loaded and what is kept, and returns the pass. Compute passes are
begun without declaring what they write (SDL's rule, not Vulkan's).
Stating load and store for every target costs nothing on a desktop card
and is what a phone's tiled GPU needs.

Image layouts are not the renderers' business. Each texture has a resting
layout by its kind (read by shaders; written by compute; a target). A pass
moves its targets to what it needs at its start and back at its end. This
is not the fewest transitions possible; it is never wrong, and transitions
are cheap. Tightening it is a later optimization, with the timers to say
whether it matters.

### 3.4 Frames, memory, lifetime

- Two frames in flight. Each has its own arena: uniform data, staging for
  uploads, and a list of what to destroy when its work is done.
- **Deferred destruction:** `gpu_release_*` puts the resource on the
  current frame's list; it is destroyed when that frame's fence has
  passed. The streaming's swap of a small texture for a bigger one and the
  targets' resize go through the same list.
- **Uploads** stay as they are in `gpu.h` (copied at once into staging,
  on the GPU at the next flush).
- **Readbacks** become one small interface (ask, poll, map) in place of
  the transfer buffers and fences spread over the renderers (transfer
  buffers are made at 10 places in the engine today, fences waited for at
  10).
- **Memory** through VMA; the VRAM table in `gpu.c` stays and gets the
  real sizes.
- **Cycling** disappears as a notion: a resource written and read in one
  frame is either two resources or correct by the pass order. Each use of
  it today is looked at when its file is moved.

### 3.5 Pipelines and shaders

`gpu_make_pipeline` and `gpu_load_compute` stay, with the groups' layouts
added to what they are given. Today the C side tells SDL how many samplers
and buffers a shader has and nothing checks it. The layouts will be checked
against the SPIR-V at load in debug builds (SPIRV-Reflect, one C file): a
slot bound as the wrong kind stops at start with the shader's name, not as
a wrong picture.

In the shaders, a resource names its level: `SCENE_SET`, `MATERIAL_SET`,
`DRAW_SET` in place of `TEXTURE_SET` and `UNIFORM_SET`, with bindings
counted from a per-shader base (`MATERIAL_FIRST + 0`). Built for SDL_GPU,
the three are the stage's one set and the bases are the running count,
which is what SDL wants; built for Vulkan they are sets 0, 1 and 2 and the
bases are 0. So a shader's source is moved once, in stage 1, and is tested
on SDL_GPU before Vulkan exists. Only object-like macros, as now.

## 4. A frame

The order of the passes does not change (world_render.c, render_frame):

1. uploads; the objects' culling (compute) for each pass that needs it;
2. the shadow maps (far in parts, near still and moving layers);
3. the big water's mirror, when there is water in view;
4. the scene: objects, wrecks, grass, actors, the land, the sky;
5. ambient occlusion, the depth pyramid (hiz), the scene's copy, puddles,
   the water;
6. the clouds' dome (its part of this frame) and their composite; fog;
   lights' cores; particles; rain;
7. the temporal pass, post, the interface, present.

The background work spread over frames (far shadow parts, the clouds'
dome and shadow map, the sky occlusion's steps, the water's simulation)
keeps its scheduling.

What changes is inside: the scene's group is bound once in 4, not
re-bound by each renderer; a renderer binds its draw group and loops over
materials.

## 5. After the move: drawing with fewer calls

Not part of the move, and each step measurable on its own:

1. **One call a pipeline for the objects.** With the big texture table
   and `drawIndirectCount`, the loop over (model, material) draws becomes
   one multi draw a pipeline class (there are eight). The material comes
   from a per-draw record the shader reads by the draw's index. Without
   either feature the loop stays, as today.
2. **The same for the far and near shadow passes**, which draw the same
   lists.
3. **The grid cells' visibility on the GPU**, if the timers show the
   CPU's part of it still matters.

## 6. What the card is asked at start

| Feature | Used for | Without it |
|---|---|---|
| big texture table (descriptor indexing, update after bind, enough slots) | materials as indices | a group a material |
| drawIndirectCount, multiDrawIndirect | section 5 | the loop over draws |
| ray query and acceleration structures | sky occlusion kept up to date; later lamps' shadows | the baked texture; no such shadows |
| BC texture formats | all compressed textures today | ASTC (phones): a second set of baked files, not done until someone wants a phone |
| timestamp queries | per pass costs | no costs shown |

The log says at start which of these the card has, in one line each.

## 7. Checking

- **Stage 1 (the move, SDL_GPU underneath):** one file a commit. After
  each, the picture is the same: a fixed view's screenshot compared with
  the one before (Radu's machine, and the headless lavapipe runs for what
  they cover). `tools/count_sdl_gpu.sh` prints the SDL_GPU calls left
  outside `engine/gpu.c`, by file: 748 before the first move, 0 at the
  end. `tests/gpu/run.sh` runs the layer's own tests without the engine
  (on lavapipe here); the same tests must pass unchanged on the Vulkan
  backend.
- `tools/check_shader_bindings.py` (after `make shaders`): a binding of
  a compiled shader held by two variables. It found the lights' buffers
  on a texture's slot in `water.frag` and `impostor.frag` (17 Dec 2026):
  numbers given by hand that were not moved when a texture went in before
  them. Under Vulkan's sets the group's layout is checked against the
  shader when the pipeline is made (3.5), which catches the rest: a
  number that is free but not where the backend puts the resource.
- **The Vulkan core:** written and tested by Claude in the sandbox on
  lavapipe with the validation layers on, including synchronization
  validation, through small programs (a triangle, a compute pass, an
  upload and a readback, a resize, a texture swapped behind its handle).
  Nothing of it reaches Radu before those run clean.
- **Stage 2 (the engine on Vulkan):** a start option picks the backend.
  The same view on both, compared; differences listed with their reasons.
  Validation clean on Radu's card as well, since lavapipe forgives things
  real drivers do not and the other way round.
- **Costs:** measured by Radu on his machine, where he chooses (a place
  by the water he uses often; the map changes as the vegetation is made).
  With the timers, per pass. A hilltop looking at the sky says nothing
  about a village up close, a forest walked through or a wreck coming
  down.

## 8. Stages, and what Radu gets at each

| Stage | Who | What | Radu sees |
|---|---|---|---|
| 0 | Claude | `gpu.h` grown (types, groups, passes) on SDL_GPU; two reference moves: `sky_renderer.c` (small) and the objects' draw path (the worst) | the same game; this document updated with what the two moves taught |
| 1 | Opus, Claude reviews | every engine file moved, small leaves first, `objects.c` and `water_gpu.c` last; shaders' sets renamed as their file is moved | the same game after every commit; the counter going down |
| 2 | Claude | `gpu_vulkan.c` on lavapipe, then the engine started on it | the game on Vulkan by an option; per pass costs for the first time |
| 3 | Claude | SDL_GPU backend removed from the game (kept while the tools need it) | one backend |
| 4 | both | section 5; then ray tracing for the sky occlusion; then the tools; DLSS last | each on its own, with numbers |

Stage 1 is where the volume is and where nothing should be seen. Stage 2
is where things can look different.

### Where stage 0 stands

- Done (17 Dec 2026): groups, the pass's pipeline and plain draw, shader
  and pipeline release in `gpu.h`; the levels' set names in `common.glsl`;
  `sky_renderer.c` and `sky.frag` moved (its SPIR-V is byte for byte what it
  was); `tests/gpu/group_test.c` passes on lavapipe. 742 calls left in 32
  files.
- Done (17 Dec 2026): the rest of a render pass in `gpu.h` (vertex and
  index buffers, `gpu_push_block`, indexed and indirect draws) and groups
  bound by a map (`gpu_group_bind_mapped`), with `tests/gpu/draw_test.c`;
  the scene's group (`scene_group.h`: its named slots, a group a view,
  the maps' parts); the objects' whole render-pass side moved onto them
  (`objects.c`: models, buildings' batches, shadows, impostors, moss
  shells, the plants' material bound for the wrecks, the occlusion's
  debug views). No shader changed for it. 646 calls left in 32 files;
  what is left in `objects.c` is its compute and copy passes.
- Not checked here: the picture. The game and the editor compile and link
  here (`PKG_CONFIG_PATH=/home/claude/deps/sdl3-install/lib/pkgconfig make
  -j2 all tools`, under a minute), nothing more; Radu looks.
- `gpu_push_block` takes a block of any size for now (the objects' material
  block is larger than 128 bytes): what goes in push constants and what
  in a uniform block is the Vulkan backend's to sort out, behind the same
  call or a second one. To settle before stage 1 starts.
- Done (17 Dec 2026): compute passes (`gpu_compute_begin` with what is
  written, then the pipeline, what is read by lists, the block, the
  dispatch) and copies on the GPU (`gpu_copy_buffer`, `gpu_copy_texture`:
  no pass of their own to hold), with `tests/gpu/compute_test.c`;
  `objects.c` has no SDL_GPU call left (its cull, its update, its pools'
  and impostor arrays' copies) and no SDL_GPU type but the vertex
  layouts' descriptions. 615 calls left in 31 files.
- What the first slow build taught (20 to 30% of the frame rate on Radu's
  machine, gone with the fix): binds are what costs on the CPU. A move
  must leave the number of SDL_GPU binds a draw as it was: a material's
  color and its maps were bound apart, each when it changed, and stay so
  (two maps over the one group). And nothing in the layer's bind may walk
  more than the slots in use.
- Done (17 Dec 2026): render passes opened by the layer with every
  target's load and store said (`gpu_pass_begin`, the viewport, the
  scissor, multisampled targets), `render_target.c` moved (the scene's
  pass, its pause and resume, the multisampled path); readbacks and
  fences (`gpu_readback_*`, `gpu_fence_*`), the clouds' shadow map read
  back through them. Radu saw the scene's pass right with and without
  multisampling. The layer's tests use the layer for their passes and
  readbacks.
- The layer now has every kind of call the engine makes: groups, render
  passes, draws, compute passes, copies, readbacks. What is left in the
  other files is more of the same.
- Stage 0 is done (17 Dec 2026): section 10's rules are what the moves
  needed, the layer's three tests make no SDL_GPU call but the binds of
  what their shaders read beside a group. Stage 1 can start; the order
  of files is Opus's, smallest first.

### Where stage 1 stands

- Done (17 Dec 2026, by Claude, at Radu's word): **no SDL_GPU call is
  left outside `engine/gpu.c` in the engine, the editor and the game**
  (592 calls in 30 files that morning). Still to move: the tools (137
  calls, `cloud_bake.c`, the previews) and `side_projects/wrecking_ball`
  (262), which Radu and Opus are working in.
- How: **the plain way** (`gpu.h`), decided for it. A renderer that draws
  a few times a frame keeps giving its resources slot by slot
  (`gpu_pass_textures`, `gpu_pass_storage_buffers`,
  `gpu_pass_vertex_bindings`), opens its passes described with SDL_GPU's
  structs (`gpu_pass_begin_described`, `gpu_compute_begin_described`) and
  copies and reads back in a row (`gpu_copy_begin` ...). Each is one
  SDL_GPU call, so the move was a rename, call for call, with nothing to
  get wrong in the picture or the cost. Groups stay for who draws
  hundreds of times a frame: the objects now, the land, the grass, the
  wrecks and the actors when their turn comes (stage 4, measured).
- What that costs the Vulkan backend (stage 2): it has to do for the
  plain way what SDL_GPU does now: keep what is bound slot by slot and
  write a set at the draw when it changed. A few tens of draws a frame
  go that way; the thousands go by groups.
- A pass the old code began on the frame's own command buffer is begun
  only inside a frame, as before (`gpu.command_buffer != NULL ? ... :
  NULL` at 21 places): the layer's begin would otherwise record it with
  the work between frames. To tidy when the Vulkan backend makes the
  frame's and the work's passes two calls.
- The scene's group (3.2.1) is used by the objects alone so far; the
  other lit renderers still bind the shadows, the ground and the lights
  slot by slot (`shadow_map_bind_for_shading`, `scene_ground_bind`,
  `lights_bind`, now on the plain way).
- Not checked here: the picture and the frame rate. Compiled and linked
  (game, editor, tools); the layer's tests pass on lavapipe.

### Where stage 2 stands

- Done (17 Dec 2026): `engine/gpu_backend.h`, the seam under `gpu.c`: one
  function for each of the 73 SDL_GPU functions it calls, with SDL's own
  arguments. Built as before they are inline calls of SDL_GPU; built with
  `make GPU_BACKEND=vulkan` they are `engine/gpu_vulkan.c`'s.
- Done (17 Dec 2026): `engine/gpu_vulkan.c`, the engine's own backend on
  Vulkan 1.3 (dynamic rendering, synchronization2), with SDL_GPU's
  meaning for every call: the sets by stage, slots bound one by one and
  written into a set at the draw after a change, pushed blocks in
  uniform memory of the command buffer's own read by offsets, the
  flipped viewport, textures resting in one layout and moved around each
  use, transfer buffers that turn to another buffer when mapped anew
  while in use, release when the commands that may use a thing have run,
  its own memory blocks, the window's swapchain with the frames in
  flight counted. SDL_GPU's handle types are completed by the backend's
  own structs (SDL only names them), so nothing above the seam changes.
- Checked here: the layer's five tests (`tests/gpu/run.sh`, with
  `GPU_BACKEND=vulkan POTOP_GPU_DEBUG=1`) give the same numbers on both
  backends on lavapipe, with nothing from Vulkan's validation layer:
  groups, draws from buffers, indirect draws, pushed blocks past a chunk,
  depth, array layers, mipmaps, a storage buffer, a multisampled resolve,
  compute, copies, readbacks, a window with frames shown, a screenshot,
  the picture drawn straight, a resize. The game and the editor link on
  it (nothing of SDL_GPU left in them but a format's size).
- **Not checked: the game itself on it.** Not run here; Radu runs it
  (`make GPU_BACKEND=vulkan`, then `POTOP_GPU_DEBUG=1 ./potop` for the
  validation layer's words; a plain `make` goes back to SDL_GPU). The
  tools and the side projects still call SDL_GPU themselves and are not
  for this build.
- 17 Dec 2026: **the game runs on it on Radu's RTX 4060 Ti**, at the
  first try, at SDL_GPU's speed or a little under; the validation layer's
  one word was a texture the engine never released (the layer now names
  and releases leftovers at exit).
- Then: uploads' transfer buffers are plain memory, their bytes copied
  into the command buffer's own upload memory when a copy is recorded
  (cycling made a whole new 4 or 64 MB buffer at every flush of a command
  buffer still being recorded: the console's regrow went from seconds to
  twenty); a wait for the buffers written only when one was, and none
  between render passes. The five tests pass under the validation layer
  with its synchronization checks on, with nothing said.
- Then, from Radu's perf reports: downloads into cached CPU memory (the
  water's readback compared every frame was 6% of the CPU in `memcmp`,
  read from uncached memory), a pushed block copied once and placed by a
  mask.
- **Measured (17 Dec 2026, Radu's machine, the same place, 30 seconds of
  `make profile` each, the frame rate about the same): 34.8 billion
  cycles on SDL_GPU, 20.8 on this backend: 40% less CPU for the same
  frames.** The engine's own work agrees between the two runs (cull_pass
  2.6 against 2.4 billion, draw_models 0.93 against 0.99), so the two
  are the same scene. One pair of runs, the camera's angle a little
  different. On SDL_GPU a fifth of the cycles were SDL's own Vulkan code
  (binding vertex buffers 7%, fragment samplers 5.5%); here the
  backend's own is about 4.5% (`write_read_set`, `push_block`). The game
  is bound by the card, not the CPU, so the frame rate does not move:
  what is won is CPU time for the rest of the game.
- The card's clock (17 Dec 2026): `gpu_timestamps_begin_frame` and
  `gpu_timestamp` in the layer (timestamp queries, a set a frame, read
  seven frames later), `gpu_timer.h` measures by them the parts of the
  frame it always named, and the console's `gpu_times` tells them. More
  parts are a new name in `gpu_pass_t` and a begin and an end round
  them in `world_render.c`.
- Known to be plain, to do with numbers from Radu's machine: groups still
  bound slot by slot through the plain way
  (a group should be a set written once); a set written at every change
  with no reuse; no thread may call the
  layer but the one that made the device (as `gpu.c` itself).

## 9. Ray tracing's first use

The sky occlusion stays a baked texture that every card reads with the
same shader. With ray query, the GPU recomputes parts of that texture in
the background, some hundreds or thousands of texels a frame, where
something changed or round the eye: a boulder that rolled away, a wreck
that came down, rooms. Gathered in the texture, not on the screen, it has
no noise and needs no temporal filter. The map's bake uses the same rays.
The compute bake that walks a BVH by hand and the CPU's refresh can then
go; the CPU's BVH stays for the picking ray and for bullets.

## 10. Rules for the mechanical moves (Opus)

Read against what stage 0's moves needed (17 Dec 2026). The files to copy
from: `sky_renderer.c` (a small renderer: one group, one draw),
`objects.c` (everything: the scene's group, materials, buffers, blocks,
indirect draws, compute, copies), `render_target.c` (passes),
`clouds.c`'s `send_for_shadow` and `read_shadow` (a readback).

What a move is:

- One file a commit. The message says which file and how many calls it
  had (`tools/count_sdl_gpu.sh` before and after).
- **Compiled before it is committed** (Radu's rule): the file itself with
  the flags in `00_START_HERE.md`, and the whole build where it can be
  made.
- **No change in what is drawn.** Not a fix, not a cleanup, not a better
  order. A difference in the picture means the move is wrong. Something
  that looks like a bug is written down for Claude and left as it is.
- **No change in what it costs.** Binds are what costs on the CPU: a move
  leaves the number of SDL_GPU binds a draw as the file had it. Where the
  file bound a part of a material only when that part changed, the move
  does too (two maps over the one group: `material_color_map` and
  `material_maps_map` in `objects.c`). The first build of the objects'
  move bound a material's four textures together and cost Radu 20 to 30%
  of his frame rate.
- No shader changes but the set names (`SCENE_SET`, `MATERIAL_SET`,
  `DRAW_SET` in place of `TEXTURE_SET`) and never a binding number: the
  SPIR-V of a touched shader stays byte for byte what it was (`cmp`).
  `tools/check_shader_bindings.py` after `make shaders` stays at zero.

What a moved file looks like:

- No SDL_GPU **call** in it. Handles by the layer's names
  (`gpu_texture_t`, `gpu_buffer_t`, `gpu_sampler_t`, `gpu_pipeline_t`,
  `gpu_compute_pipeline_t`, `gpu_render_pass_t`, `gpu_readback_t`,
  `gpu_fence_t`). SDL_GPU's constants (formats, usages, load and store
  operations, compare operations) and the structs a pipeline is described
  with (`SDL_GPUVertexAttribute`, `SDL_GPUVertexBufferDescription`) stay:
  they are the layer's vocabulary until stage 3.
- No new function in `gpu.h`: if a file needs something the layer lacks,
  stop and say what.
- A stage's block of numbers goes up by `gpu_push_block` (a render pass's
  stages) or `gpu_compute_push_block`, as large as the shader has it, at
  the slot it had (`GPU_BLOCK_SCENE` 0, `GPU_BLOCK_DRAW` 1). The blocks
  themselves are not touched: what becomes push constants and what a
  uniform block is the Vulkan backend's to sort behind the same call
  (128 bytes and under: push constants; larger: a slice of the frame's
  uniform arena).
- Groups are made where the pipeline is made or where the resource is
  loaded, never anew at every draw. The one exception so far is the
  objects' materials (models are loaded, made and loaded again in many
  places): `material_group` in `objects.c` makes a material's group the
  first time it is drawn and keeps it in a table beside the models.
- A group that holds something another module may replace (a streamed
  texture, a shadow map made again, a target made again at another size)
  is filled again before it is bound: `gpu_group_set_texture` with what
  is there already costs a compare. Nobody hunts for the places that
  replace a texture.
- A group whose slots are a row in the shaders from some first slot:
  `gpu_group_first_slots` once and `gpu_group_bind`. With gaps, or at
  other numbers in another family of shaders: a static
  `gpu_group_map_t`, written once through `gpu_group_map_texture` /
  `gpu_group_map_buffer`, and `gpu_group_bind_mapped`.
- A bind that returns false: the draw is skipped (the layer has said why
  in the log). Never draw after a refused bind.
- The scene's group (`scene_group.h`) is filled by who owns each part
  (`shadow_map_fill_scene_group`, `scene_ground_fill_scene_group`,
  `lights_fill_scene_group`) and bound once, before the renderer's first
  pipeline: under SDL_GPU what is bound stays through the pass's
  pipelines (read in its Vulkan backend: binding a pipeline only marks
  the sets to be written again), so `lights_bind` after every pipeline
  goes. The old binders (`shadow_map_bind_for_shading`,
  `scene_ground_bind`, `lights_bind`) stay until the last file that calls
  them is moved.
- Under SDL_GPU, binding more than a pipeline's shaders read is harmless
  (the objects bind the vertex stage's sky textures for all eight
  pipelines, two of which read them): leave it as the file had it.
- A render pass: `gpu_pass_begin` with every target's load and store as
  the file had them, `gpu_pass_end`. A pass handed in by the caller is
  used as it is.
- A compute pass: what it writes at `gpu_compute_begin`, in the shader's
  order; what it reads by lists after the pipeline. No groups.
- Copies on the GPU and readbacks have no pass of their own to hold
  (`gpu_copy_buffer`, `gpu_copy_texture`, `gpu_readback_texture`,
  `gpu_readback_buffer`): one call a copy, where the file's copy pass
  was. A file that acquired a command buffer of its own records where the
  work's commands are (`gpu_commands`) and submits with
  `gpu_submit_work`; its fence by `gpu_fence_*`.
- The house style as everywhere: tabs, Allman braces, snake_case, long
  names, English comments that say why, no function-like macros in C.
- Shaders are compiled by Radu (`make shaders`); SPIR-V is never
  committed.

## 11. Answered by Radu (17 Dec 2026)

1. **Windows:** not known yet who runs it there; decided when it comes up.
2. **Costs are measured by Radu, not by Claude.** The map changes all the
   time while the vegetation is being made, so there are no fixed views to
   pin down; he has a place by the water where he measures often.
3. **wrecking_ball's renderer** (262 calls, its own): decided at the end,
   after the tools have moved.

## 12. Risks

- **The layer copies SDL's habits.** Then Vulkan underneath is no faster.
  The two reference moves in stage 0 are there to find this before Opus
  repeats it 30 times.
- **Stage 1 drags.** 814 calls is weeks of small commits. The game works
  throughout, so it can stop and resume at any file.
- **Lavapipe is not a card.** It will pass things that fail on Nvidia,
  and it is slow. It tests the layer's logic, not the game.
- **Two backends alive for long.** Every feature added meanwhile is
  written against the layer only; nothing new calls SDL_GPU.
- **Android and Macs are promised by nobody.** The layer keeps their door
  open (explicit passes, formats chosen by the layer, features asked);
  no work is planned for either.

## Stage 3: the objects drawn without the CPU knowing which

Where it goes (agreed 2026-12-17): the objects' materials read from a
texture table by a number, their draws compacted on the card
(`vkCmdDrawIndexedIndirectCount`), then the cells' choice (`find_cells`)
moved into compute. The CPU then neither picks cells nor binds a
material a draw; ray tracing needs the same table (a ray may hit any
material). Own backend only: SDL_GPU keeps drawing the old way until it
is taken out.

Steps, each one testable alone:

1. **The texture table** in the backend and the layer (`gpu_table_*`,
   `TABLE_SET` in common.glsl), `tests/gpu/table_test`. *Done.* 16384
   slots, graphics pipelines only. (Since 27 Dec required: a card without
   what it takes is refused, and the objects' other way of being drawn,
   by groups bound, is gone.)
2. **The objects' materials in the table.** *Done, not yet seen running
   in the game by me.* A material's four textures side by side in the
   table (`material_slots` in objects.c), its first slot told to its
   draws as their word (`gpu_pass_draw_word`: a push constant); the
   seven fragment shaders compiled a second time with `MATERIAL_TABLE`
   (`<name>.frag.table.spv`, the Makefile's `TABLE_SHADERS`), where the
   textures' names are the table's entries. The draws still one by one,
   the blocks pushed as before; no group bound a material, so no set
   written a material. A texture released (streamed in sharper, a model
   loaded again) is forgotten by the layer; the material takes new
   slots at its next draw and the old ones wait for the frames in
   flight.
3. **The draws in one call a pipeline.** In parts:
   - *3a, done, not yet seen running in the game by me:* **the draws'
     records** (`gpu_table_records`; common.glsl, `draw_records`): a
     buffer beside the table, four words a draw of the objects' table,
     read by the draw's number (the call's word and `gl_DrawID`; the
     vertex shaders, compiled for the table too, pass it on). A record's
     first word is the material's first slot: a call of many draws now
     has a material a draw. Made again (`refresh_draw_records`) when the
     draws' table is, and when the table forgot a texture or a sampler
     (`gpu_table_changes`). Every loaded model's materials are in the
     table (65536 slots), not only those in view.
   - *3b, done, the plants' seen running by Radu, the others' not yet
     seen by anyone:* **nothing pushed a draw.** What a draw's shaders
     took from the blocks pushed for it is in its record (32 words a
     draw): the wind's own (the model's lean and shake), and for the
     fragment shaders the plants' material, the others' switches,
     weathering, show and relief. What a call's draws share is pushed
     once a call of draw_models: the wind, and the plants' highlight or
     the others' block (highlight, the buildings' look, the fires). The
     records are made again when a setting they hold changes
     (draw_record_inputs), and only those that changed are sent up. The
     moss's shells still push theirs a layer.
   - 3c: every model's geometry in the shared buffers. *The first part
     done, not yet seen running in the game by me:* the shared buffers
     hold the tangents of every model in them (not the buildings'
     alone), and every draw of such a model has its arguments of the
     shared buffers, in the shadows and for the camera
     (`DRAW_POOLED`, `DRAW_POOLED_CAMERA`; kept by the CPU in
     `draw_flags`): `draw_models` binds the shared buffers once for
     them, a model's own only for those not in the pool. On both
     backends. Still to do: the plants (pools of their own: their
     vertices, tangents and plant data), which is where the memory
     goes: to be weighed first.
   - 3d: one call a pipeline, the draws put in order on the card.
     *All of it written, not yet seen running in the game by anyone*
     (the call: `gpu_draw_indexed_indirect_count`,
     `gpu_draws_counted`; tests/gpu/draw_test). The rest, as designed
     (agreed with Radu: the near-first order between models is kept,
     made on the card, not dropped):
     - a draw's class for the camera and for the shadows (the pipeline
       it is drawn with: the camera's seven calls of draw_models, the
       shadows' four), told to the culling in the draws' table's flags;
       a class's draws have a fixed run of places in a second, ordered
       arguments buffer (the CPU knows each class's first place and how
       many it has at most);
     - the culling's COUNT keeps each model's nearest visible instance
       (an atomic least, a buffer a model); OFFSETS, after the
       arguments, puts every draw that has instances into its class's
       run by steps of that distance (a histogram of class x step, its
       sums, a scatter: as the CPU orders the cells), writes which draw
       is at each place (the order buffer) and how many each class got
       (the counts, for the counted call);
     - the vertex shaders compiled for the table take the draw's number
       from the order buffer at the call's word plus gl_DrawID (a vertex
       storage buffer of the pass), not the sum itself;
     - draw_models, with the table: a class a call (the shared buffers
       bound, the call's word its class's first place), then one by one
       only the draws that are in no class (not in the shared buffers),
       and everything one by one when the near map's still layer is
       drawn a part a frame or the draws are told to the log.
     The arguments in the table's order are still written: the moss's
     shells and the draws of no class read them.
4. **`find_cells` in compute.** What the CPU's walk of the cells makes
   for a pass, and where each part went (2026-12-17). *Written and the
   default where the draws go by the texture table; the CPU's walk for
   every pass is kept for POTOP_CPU_CELLS=1
   (to measure the one against the other). Measured by Radu with the
   walk still beside it: 0.05 ms a frame more of the card over all the
   passes; the walk taken out not yet seen running by anyone:*
   - *the cells in view and the objects to look at* (the ranges, near
     cells first for the camera). As it is (the fourth shape of it,
     a thread an object again): MODE_CELLS, in MODE_CLEAR's place (as many dispatches
     as the CPU's way has), a thread a cell of the pass's reach, the
     camera's in rings round the eye's cell so that the near cells' come
     first; a cell in view adds its objects as units of at most 8 to a
     list (an atomic count), with no ranges to sum; COUNT and SCATTER go
     through the units. Why not otherwise, measured by Radu on the RTX
     4060 Ti: two dispatches and a copy more cost 0.065 ms a pass; one
     work group going through every cell of the box cost 0.07 to 0.15 ms
     (a work group's 256 threads are few: what is as long as the box has
     cells must not be one group's). The cells' tables (first object,
     heights, draw distance, runs) go up when the grid changes, not
     every frame;
   - *the dry cells* (no water near: the camera's). *Done, not yet seen
     running by me:* a bit a cell of the whole grid kept from frame to
     frame (`cell_dry_bits`), the rows of the camera's reach asked of
     the water again a few a frame (all within 8 frames), and the whole
     bitmap sent with the pass's cells; a cell the water has just
     reached is told dry for 8 frames at most (agreed);
   - *how many instances may come out* (the instance buffer's size):
     no longer counted cell by cell: the card's own count (the cells'
     work buffer's header) read back some frames late and a quarter
     added; the buffer only grows, 65536 instances to begin with; what
     a view wants over it is not drawn until it has grown, which the
     log tells (agreed: objects missing for a frame at a sharp turn are
     accepted). The far shadow map's as before: its casters counted;
   - *which models are in view and how near* (the textures' streaming,
     the moss's shells, the draws in no class): the CPU's walk kept
     for the first two alone, the camera's, once every 8 frames (marks
     only: nothing made for the card); the draws in no class made
     whenever their model is on the map at all; order_draws and
     classify_draws not called.
   With it go cull_pass's walk, cell_dry and classify_draws from every
   frame.

## Stage 4: rays (talked over with Radu, 18 Dec 2026; nothing written yet)

Where this differs from section 9, this is the later word: section 9 kept
the sky's occlusion a baked texture that the rays refresh in the
background. Radu has since asked for light that is not coarse as that
texture is (a white wall taking the colour of what stands by it), and
would rather have no sky occlusion at all where there are no rays than
keep the bake. So: gathered on the screen, a pixel at a time, and the
bake goes if he finds the picture holds without it (he is to look, with
it switched off, in a wood, by day and towards evening).

**Decided**
- Rays are an option. Without them: no sky occlusion (pending the look
  above); the screen's ambient occlusion and the shadow maps stay.
- Not every object is in the rays' structure. A type says whether it is
  (objects.ini, a field of its own): buildings by default, big rocks and
  thick trunks; not foliage, small plants or the grass. That leaves out
  the cut-out leaves (a ray would have to read their texture to know
  whether it went through: the dear part) and the wind (the structure
  holds a tree still).
- Ray query, from the shaders there are (compute or fragment), not a ray
  tracing pipeline: the same on the phones that have rays.

**What is already there for it** (stage 3): every model's geometry in the
shared buffers, its place known; every texture in one table read by a
number; a record a draw with its material's slots.

**Steps, each of use alone**
1. *The backend.* **Done** (18 Dec; tests/gpu/rays_test.c passes on
   lavapipe under the validation layer and its check of the waits; not
   yet run on Radu's card, where nothing uses it yet). Asked of the card
   and turned on where it has them: acceleration structures (their
   descriptor written while bound), ray query, buffer addresses;
   POTOP_NO_RAYS in the environment leaves them out.
   `gpu_rays_available()`, `gpu_ray_bottom_create` (a model's
   triangles, from a part of a vertex and an index buffer),
   `gpu_ray_top_create` and `gpu_ray_top_set` (instances of those, set
   as often as the scene changes), `gpu_table_rays` (the scene's
   structure: set 4, binding 2, read by the fragment shaders). With the
   rays on, every buffer's memory is such that its address can be
   taken, and vertex and index buffers can be built from.
2. *The structure.* **A trial of it written** (18 Dec; compiled, not
   seen running by anyone: the console's `rays on [meters]`, off until
   then; `rays` tells what there is and how many MB, gpu_times'
   `rays: build` what making it costs). Radu asked for everything in
   it first, to see the worst: every model whose geometry is in the
   shared buffers, at its finest detail, leaves as whole cards, and a
   patch of the ground's heights (a vertex every 2 m), within 150 m of
   the eye; made again when the eye changes cell, when the objects'
   cells change, and every 120 frames (what moved is that late). Not in
   it yet: the type's own word in objects.ini, objects laid down by a
   flood or parts as they have turned.
   Since (18 Dec, Radu's): a model is in at its coarsest level of detail
   (3), a part a material, and the cut out ones (leaves) not solid: the
   rays' shader reads the picture where a ray meets a card and goes on
   through a hole (the parts' records: objects.c, ray_part_record_t;
   compiled, not seen running by anyone). What was tried before it and
   taken out: whole cards (black crowns, squares under flowers), a share
   of the cards let through by chance at the finest detail (0.45 ms
   more among trees), a plant's hit hiding a share and none when near
   (small plants lost their shade).
   What it is to become: a bottom structure a model that is in, made once
   from its part of the shared buffers; one for each of the terrain's
   chunks near the eye, made again when its ground changes. A top one of
   the instances within so many meters of the eye, made again each frame
   or when something in it moved.
3. *The first use: what the sky and the near things hide, a pixel.*
   **A trial written** (18 Dec; compiled, not seen running by anyone:
   the console's `rays ao on [meters]`, `rays far <share>`,
   `rays ao off`): the screen's ambient occlusion's first pass by one
   ray a half size pixel a frame instead (ambient_occlusion.frag.rays),
   its history and its laying over the scene as they were. A hit within
   the occlusion's radius hides wholly; a farther one the share asked
   for (0 to begin with: the near ones alone, to set beside the screen's
   own). The baked sky occlusion is not touched. Measured before it, on
   Radu's card with every model and the ground within 150 m in: 93 MB of
   structures, the scene's made again in 0.24 ms.
   What it is to become: in
   the place of the screen's ambient occlusion's first pass (`ao: find`,
   0.3 to 0.5 ms now) and of the baked sky occlusion: a ray or two a
   half size pixel, the history and the laying over the scene as they
   are. The ray only asks whether it hit: no colours, no materials.
   Where the trial stands (18 Dec, Radu's looking): a ray the radius
   long and the far share (20 to 30 m, 0.5) could stand for both the
   screen's occlusion and the sky's, at about the screen's cost, but: a
   ray a pixel is noise that smoothing turns into blotches under trees;
   past the structure's 150 m nothing is shaded, so far trees darken as
   one comes to them; what moves is shaded where it was until the
   structure is made again. It stays as a trial; its short rays may yet
   take the place of the screen's occlusion and contact shadows. The
   sky's share goes another way: 3b.
3b. *The sky's light, Radu's hybrid* (18 Dec). No ray a pixel: the
   sky's occlusion stays a map on the ground that the picture reads,
   filled by the rays.
   - The whole map's at 1 m (now 0.5 m), worked out once and kept with
     the map; over it a fine window round the eye (0.25 m, about 100 m
     across: 1 MB at 128 m), filled a little each frame, the picture
     reading the fine one where it is filled and melting into the coarse
     one. What is far, or not filled yet, reads the coarse one: both are
     made the same way, so there is no edge to see.
   - What is filled stays in memory (not on the disk), as far round as
     the rate of filling makes worth it. Where something moved, that
     part alone is made again (the boxes the near shadows are told of).
   - A texel's rays: to each of the sky's directions, 500 m or so
     through the objects, each bringing what it meets first and no
     more: the sky's light, a leaf's colour times what a leaf lets
     through, anything else's colour times what it sends back; their
     mean, never under a least (a place no ray leaves is not black: what
     stood there may go). Every triangle stops a ray: no shader asked on
     the way, no texture read (the colours are the materials' pictures'
     means, known since the models were loaded).
   - A texel under a thing's skin starts from where it comes out above,
     found by a ray straight up (turned down: rays from a column a meter
     high, by mean or median: what is lower than the column would lose
     its shade on the ground).
   - Without rays on the card: the coarse map as it was kept, no window.
   **Its first step written** (compiled; the layer's test sends a
   compute shader's rays; not seen running in the game by anyone): the
   console's `sky_fill <meters either way> [texels a frame] [ray
   meters]` works a square of the ground's texels round the eye out by
   sky_fill.comp and puts it where the sky's occlusion had its own (at
   0.5 m, the layers in the air untouched: beside the rest of the map,
   baked the old way, it will not match), `sky_fill least <light>`, and
   gpu_times' `sky: fill` tells what a frame's texels cost. For the
   look and the cost; the window, the picture reading it, the filling
   by itself, the layers, the whole map made this way and at 1 m come
   after, each when the one before is seen.
   Measured on Radu's card (18 Dec, 64 rays a texel, a square of 258
   m): 0.34 to 0.37 microseconds a texel, the same with the rays'
   scene's objects within 150 m or 500 m: 5.5 a square meter at 0.25 m,
   the whole map at 1 m in about six seconds.
   **The window written** (compiled, the shaders valid; not seen
   running by anyone): engine/sky_window.c, sky_window.comp. 256 m
   across at 0.25 m (1024 texels, 4 MB), red, green and blue the light
   on the ground, the fourth how much comes 0.35 m over it (Radu's: the
   top of the small things, a terrace's floor), kept as square roots.
   Wrapped round its size as the eye goes; a tile (eight texels) that
   comes in is laid down from the coarse map, then worked out by rays,
   the nearest first, 512 texels a frame unless told. The picture reads
   it out of the texture table (sky_occlusion.glsl's sky_window_at; the
   shaders compiled with SKY_WINDOW: the terrain's second ones,
   <name>.window.spv, and the objects' table ones), whole to three
   quarters of its half side, melting into the coarse map from there.
   The console's `sky_window on [texels a frame] | off | again | least
   <light> | rays <meters>`. Not reading it yet: the grass (its blades
   take their sky's light when they are placed, in a compute shader),
   the water, the particles, the fog, the impostors. Not yet: what
   moved worked out again by itself (`sky_window again` does all of
   it), the layers in the air, the whole map made this way (until then
   the window's light is another rule's than the coarse map's round it).
   **The whole map made this way written** (compiled; not seen running
   by anyone): the console's `sky_fill map`, all of it between two
   frames, nothing drawn until it is done (Radu's), a square
   of 256 m after the other, the rays' scene made round each in its turn
   (objects within 150 m of the square) and given back to the eye at
   the end; a point at each of the map's points on the ground (a meter
   apart, kept in the 0.5 m texture's texels round it: the texture and
   the map's file as they were) and the layers in the air (sky_bake.comp).
   The fine window starts over when it is done. Saved with the map as
   the old one was.
4. *The bounce: the white wall.* A ray a half size pixel into the half
   sphere before it; where it hits, that place's colour (its triangle's
   corners from the shared buffers, its material from the table) and the
   light on it (the sun through the shadow maps, the sky); gathered over
   the frames and smoothed. The smoothing is the hard part.
5. *The water's mirror by rays*, in the place of the scene drawn again
   upside down.

**Not known**
- What any of it costs on Radu's card: nothing measured.
- Whether the crowns left out are missed (under an oak the gathered
  light is an open field's). If they are: a crown as one coarse shape
  that a ray takes for partly solid, no texture read. Not before step 3
  is seen.
- How far from the eye the top structure reaches.
