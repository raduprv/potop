# Interface

Built with Nuklear (see Third party). Every key above still works; the mouse
over a window of the interface does not reach the map (no digging through the
panel, the wheel scrolls the window instead of zooming).

What the player sees on foot (the compass, notices, dialog, journal, map,
inventory, loot, prompt, names) is the HUD, engine/hud.c: the game gives it
a hud_view_t each frame and reads back hud_requests_t. The editor's windows
are engine/ui.c; both draw with the same backend, font and colors.

* **The bars** (along the top, and the status line along the bottom; the
  scene is drawn only between them, ui_viewport, its size the one the
  camera and the pointer use):
  * the **menu**: File (new map, open, save or bake, the sketch), Edit
    (remove objects by category, the lights placed), View (the status line,
    what is shown, the sky, diagnostics), Simulation (run, faster, slower,
    rain, drain at the edges), Terrain (the sketch), Bake, **Settings**,
    then run or pause, slower, the speed, faster, rain, and the map's name
    at the right;
  * the **tools**: raise, dig, paint, smooth, stamp; water, sponge, spring;
    plant, clear, object, village, unvillage; inspect, effects, light,
    area; then the brush's size, five of them (discs as big as they are)
    and any other in the drop-down after them ([ and ]); then the
    **layers**, lit while shown: grass (the blades), plants (bushes,
    flowers, tufts, crops, cacti, dead wood), trees, rocks, buildings
    (fences, ruins, camps, farms, boats...), water, actors; hidden ones are
    only not drawn (nor their shadows), everything goes on; in a drop-down
    when the bar has no room;
  * the **tool's options**: what the chosen tool takes (the soil, the speed,
    the stamp and its height, the category to plant, the lights' kind and
    sliders...), the longer ones (the categories to clear, the object to
    place, the village, the effect, the area picked) in a drop-down there.
* **The minimap** (the scene's bottom right corner; View: Minimap): the map
  from above (the game's map picture: an artist's if there is one), the
  camera's place and heading; a click sends the camera there, a right click
  makes the picture again (it is made when the map is new, not as it is
  edited).
* **Settings**: tabs for graphics, clouds, water, new map, objects, camera
  and the interface. Most sliders act at once. Texture size, anisotropy, relief,
  shadow map sizes, vsync (graphics) and the vegetation density wait for
  **Apply**, since they rebuild something. The new map tab shapes the next
  generated map (size and cell size included), with a seed field and
  Generate. **Save** keeps the changed values in the preference directory
  (only what differs from the data's): the editor's in
  `editor_settings_changed.ini`, the game's in `settings_changed.ini`, so
  neither changes the other. The editor reads `data/editor_settings.ini`
  over `data/settings.ini` (no fog: a map seen from above); **Restore**
  goes back to those.
* **Diagnostics**: GPU time per pass, terrain detail levels and uploads,
  objects drawn, water tiles and what the simulation costs per step, live.
* **Inspector** (the inspect tool, in Debug): everything the simulation knows
  about the cell under the pointer. A click pins the cell (it stays shown
  while the camera moves, marked on the map); a click on it again, or
  **Let go**, frees it. It lists the cell's water (dry, film, thin or deep),
  level, ground, soil, moisture and mud; for each of the four pipes the
  outflow, the inflow from the neighbor, the speed, the level difference and
  which rule decides it (superfluid, shut by the meniscus, shut by static
  friction); the tile's state, what keeps it awake (flow or level change
  against the sleep thresholds) and why it last woke; erosion, soaking and
  drying of the cell; the nearest body and what the water last did to it; a
  5x5 grid of the levels around the cell; and graphs of the cell's level and
  flow over the last ten seconds. **Log** writes it all to the log. The pipe
  rules are computed by the same code the simulation runs, so what it says
  is what happens.
* **Console** (` or ~): across the top, the log (everything the terminal
  gets, warnings in yellow, errors in red) and a line for commands. On foot
  it lets the pointer out while it is open. Enter runs the line, Up and Down
  bring back earlier ones, Tab completes a command or a setting (several
  fitting: the common part, and the list), Page Up / Down and the wheel
  scroll, Ctrl+L clears the log, Ctrl+U the line, Ctrl+V pastes, Escape or
  ` closes. The commands:

  | Command | What it does |
  |---|---|
  | `help [command]` | the commands |
  | `list [part]` | the settings whose name has the part, with their values (`list cloud`) |
  | `get <setting>` | a setting's value: `section.key`, or the key alone where only one section has it |
  | `set <setting> <value>` | changes it, written as in `settings.ini` (`set cloud_coverage 0.7`, `set render.sun_color 255, 200, 150`); a cloud type brings its values, a changed cloud value makes the type custom, as in the settings window. Not saved: Save in the settings window does that |
  | `apply` | what waits for Apply in the render settings (texture sizes, shadow maps) |
  | `where` | where the eye is and its yaw and pitch |
  | `goto <x> <z> [height]` | to a point of the map, in meters (on foot it stands there, or falls from the height) |
  | `find <object type> [which]` | to the nearest object of that type, looking at it (`which` 2: the next nearest, and so on); a part of a name finds every type that has it (`find fern`). With none on the map it says why that may be: no such type, no model, not planted |
  | `look <yaw> [pitch]` | turns the eye, in degrees as `where` gives them |
  | `distance <meters>` | how far the eye is from what it looks at (as the wheel's zoom) |
  | `time [speed]` | how fast the sky's clock goes: the clouds' wind, their forming and fading (1 as the game, 60 a minute a second, 0 still) |
  | `hour [0..24]` | the time of day, or sets it (18.5: half past six in the evening) |
  | `freeze` | stops the day at this hour, or lets it go on (the clouds keep their own clock) |
  | `moon [age]` | the moon's age in days since new (14.75 full), phase and place, or sets it |
  | `lights [on\|off\|auto]` | the lamps (lanterns, candles, placed lights): all lit, all out, or with the day |
  | `paint <coverage\|heaviness\|kind\|flocks> <0..1> [km]` | paints the whole sky (0.5 is what the settings say; flocks: 0 none, 1 everywhere); with km, a brush that far around you adding that much (-1..1) |
  | `maps` | the saved maps, by the names `load` takes, and their kind |
  | `load <name>` | loads a saved map: `name`, `name.active` or `name.baked` (without the kind, the active one if there is one) |
  | `save <name>` / `bake <name>` | saves the map as its own kind / bakes it (for play), as `name.baked` |
  | `project list \| new <name> [seed] \| open <name> \| save [name] \| bake \| import <map> <name>` | map projects (the editor's; see **Projects** below) |
  | `sketch open \| clear \| paint <region> <u> <v> <radius> [1\|2\|3] [1\|2\|3] \| save <name> \| load <name> \| seed <n> \| size <cells> \| show sketch\|result \| preview \| make <project> \| picture <file.png>` | the new map's sketch (see **Sketch** below): regions `plain`, `hills`, `mountains`, `valley`, `lake`, `erase`, the level 1 low, 2 medium (if left out), 3 high, then the shapes 1 big, 2 normal (if left out), 3 small; `save`, `load` a sketch kept on its own; u, v (0..1 across the map, from its north west corner) and the radius are shares of the map's side; `picture` writes the window's picture |
  | `screenshot` | as F12 |
  | `clear` / `quit` | clears the log / leaves |

  The same commands are meant to be what the game's API speaks later.
* **World** (top bar): what is shown of the world. Objects: off, they
  are not drawn, nor their shadows and lights; they stay and go on (the
  physics, the water, the paths, saving), only unseen. Fireflies: how many
  on dark nights (0: none).
* **Projects** (the editor): every map is made in a project, a folder of
  its own in the preference directory's `projects` (on Linux
  `~/.local/share/potop/projects/NAME/`): `project.ini` (its name,
  seed, size, when it was made), `map.potop` (the map being made),
  `baked.potop` (the last bake) and `sketch/` (the sketch its land was
  made from, if one was painted: see **Sketch**). **New** makes one (see **New** below); **Save** saves the project open (F5 too) or
  **Bake (for play)**: into the project, and a copy into the saves as
  `NAME.baked` for the game; or saves the map as a new project. **Open**
  opens one (or deletes it with all in it), and lists the maps saved
  before projects (or by the game): **Bring it in as a project**, or
  **Just load it** outside any project. F9 opens the project open as last
  saved. N (a new map at once) and a map just loaded leave the project.
* The editor starts on a small empty map (256 cells, flat, nothing grown)
  unless a map, a seed or a size is asked for on the command line: New or
  Open from there.
* **New** (top bar): a new map, its land sketched: the **Sketch** window,
  afresh (a new name and seed, a blank sheet). **Sketch** (top bar) opens
  it again as it was (to paint some more and make the map again, or after
  a preview).
* **Sketch**: a new map's land painted roughly from above, over the whole
  screen, in flat regions like a map's legend: **Plain**, **Hills**,
  **Mountains**, **Valley**, **Lake** (**Erase**, or the right button,
  back to the blank sheet), each at a **Level**: low, medium or high (lower
  or higher hills, mountains and plains, a shallower or deeper valley or
  lake; paler or darker on the sheet; how much each is, **Low** and **High**
  under What the regions make), and its **Shapes**: big, normal or small (a
  few big mountains or broad hills, or many small peaks and knolls: the
  noises' features bigger or smaller; big dots or small dots on the sheet;
  how much, **Big shapes** and **Small shapes**). **Save sketch** keeps the
  sketch on its own under the project's name, with the map's fields (the
  preference directory's `sketches/NAME/`: the sketch's files and
  `sketch.ini`), **Load sketch** brings one back. The generator turns them into land: each kind
  its height and roughness, the seed's noise the shapes within (the
  mountains' crests, the hills' rolls), the kinds blended over a little
  across their borders; the unpainted is the seed's own land, the painted
  blended into it; a lake
  painted is a hint, not its shape: its corners rounded, its edge bent into
  bays and points, its surface as high as the land round it (its low shores
  raised a little so it holds its water), the land under it a bowl, the
  water out to wherever the land meets it. Nothing painted,
  the map is the seed's. **What the regions make** (folded under the
  brushes): the mountains' height, their crests (how high, how many across
  the map), the hills' height and roll, the plain's, the valley floor's,
  the base the regions' heights are told from, how deep the lakes are, how far the
  regions blend; saved with the sketch (`sketch/land.ini`). At the left the map (the project's name, the
  seed, its size, cell, highest ground, how much the rain erodes it when it
  is made), the regions and what to do; at the right **The sketch** (the
  sheet as painted) or **What it makes** (the land, worked out small, the
  rain's erosion once you stop painting). **Preview** makes the land in 3D,
  nothing grown on it, outside any project (New or Sketch: back to the
  sketch as it was; **Back to** the map it replaced), as big as the map
  made with **Full size preview** (on to start with: its land just as the
  map's), else a quarter as big, quicker; **Make the map** makes it at its size into the project
  named (a new one, or the one open: everything on its map is lost, so it
  asks), grown as a new map is. The sketch is saved with the project
  (`sketch/regions.png`, gray: the region times 40, 0 unpainted, then
  plain, hills, mountains, valley, lake; 12 over it a low one, 24 a high
  one; `shapes.png` beside it: big black, normal gray, small white), so it can be painted in an image
  editor too, and comes back when the project opens. The erosion
  (the window's Erosion, 1 to start with: droplets of rain a texel run
  downhill, wearing gullies and valleys and filling hollows; 0: none) is
  worked out on a grid of at most 1024 a side, so the preview gets the
  same. Only a new map made here gets it, kept in its project
  (`erosion_droplets` in `project.ini`); a map made from a seed comes out
  as it always has.
* **Maps**: save under a name, load or delete from the list. Maps are zip
  archives (`.potop`) in the `saves` folder of the preference directory
  (on Linux `~/.local/share/potop/saves/`). A map keeps the ground
  (heights, bedrock, soils, silt), the water, mud and ground moisture,
  springs, rain and border switches, every object and the camera; the water
  starts still after loading and gets moving within a step. Maps of another
  size than the current one load fine (the world is remade at their size).
  A 4096 map takes about 50 MB and a second or two.

  Two kinds of map (see **Baked maps** below): **active** (to make maps
  with: the water flows, the ground erodes, every tool works) and
  **baked** (for play: still). The save window's **Baked (for play)** box
  picks which; the kind goes into the file name (`NAME.active.potop`,
  `NAME.baked.potop`) and shows in the list beside the name, so a baked
  copy is never taken for the map you work on. A baked map can only be
  saved baked again (it has nothing left to go on from).

`data/ui.ini` sets the font and its size, the size of the whole interface
(`scale`), how see-through the brush panel is, the colors (any of Nuklear's
style colors) and the icons. An icon is a PNG named per button (the list is
in `ui.ini`, the files go in `data/ui/icons/`); a button without one shows
its name. With `icon_labels = true` the tool buttons show the name next to the
icon, otherwise only in the tooltip. Where the windows are,
which are open and the interface tab's values are kept in `ui_state.ini` in
the preference directory; delete it to start over from `ui.ini`.
