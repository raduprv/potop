# Damage: a destruction model for Potop's buildings

The model itself is in the engine now: `engine/wreck.c` and `wreck.h`
(names with `wreck_`; the engine's own `damage.h` is about kinds of
damage, another thing). It depends on Box3D and the C library only,
draws nothing and reads no files, and the project's Makefile does not
build it yet. This directory is its test bench: it builds that one file
of the engine with its own Makefile and has everything else (the soft
renderer, the drawing, the test buildings, the test world, the events,
the viewer). One code base: the model is not copied here.

What follows is what Radu and Claude agreed on (Nov 27 2026) before any
of the model was written, and then what each step made and found.
Decisions, not code: check the sources for what exists. Where it says
`damage_model.c`, read `engine/wreck.c`.

## The tools

- `soft_render.c`: a crude software rasterizer (flat triangles, depth
  buffer, a fixed light, boxes, cylinders, prisms, spheres, lines, points,
  a 5 x 7 font). It exists so Claude can look at geometry and physics
  without lavapipe, and so Radu sees the very same pixels live.
- `damage_scene.h`: what a scene is (open, seek to a frame, draw, a line
  about the frame, a checksum, a ray cast). The scenes: `pile`
  `support` and `cabin` (model_scenes.c, the damage model: the three
  cases of the support pass; a log cabin and a mortared wall), `pile` (pile_scene.c, Box3D alone, with a film of its own),
  `sandbox` (the pile's wall and crib with nothing happening by itself)
  and `test` (test_scene.c, the renderer's own test).
- `engine/wreck.c`: the model itself (below), on Box3D. `damage.ini`:
  its numbers, read here (damage_ini.c) and given to the model key by
  key (wreck_settings_set) at every start of a scene (R in the viewer).
  A saved replay gives the same checksum only with the same ini.
- `damage_draw.c`: draws a model with the soft renderer (the pieces,
  the debug marks, the inspector), from what the model's structures
  hold. `model_scenes.c`: the test buildings, made through the model's
  functions, and the test world they stand in.
- `damage_events.h`: the balls thrown and blasts set off from the viewer
  (left mouse, X; Backspace takes the last one back), each noted with its
  frame. A scene sets them off again when it comes to that frame, so
  going back replays them; P saves them to a .txt beside the picture and
  `damage_shot --events` draws the very same wreck (checked: the same
  checksum).
- `damage_shot`: headless, a frame or a sheet of frames to a PNG;
  `--debug` adds contacts and impulses.
- `damage_view`: the same scenes in an SDL3 window: free camera, pause, a
  frame at a time forward and back, slow motion. P saves the picture and
  prints the `damage_shot` command that draws the same one, with the
  scene's checksum; C prints the camera.

Build: `make` here (SDL3 through pkg-config, as the project's Makefile;
Box3D is compiled from third_party/box3d into build/); `make damage_shot`
needs no SDL3.

## What step 2 found (Box3D commit of Oct 7 2026, one thread)

- **The same steps give the same world**: a frame's checksum is the same
  run after run and after going back and forward again (seek steps from
  the start). Going back is therefore free of any recording.
- **A log's shape**: Box3D has no cylinder (spheres, capsules, convex
  hulls, meshes). A log is a hull, a prism of 12 sides lying on a flat
  one; the renderer draws that very prism (soft_render_prism). Stacked
  crosswise with nothing holding them, such logs stand and fall asleep.
- **Hulls are copied**: the world keeps its own copy of a hull given to a
  shape (shared by hash), so the caller's can be destroyed at once.
- **A hit** is read two ways. Hit events (shape definition
  enableHitEvents, world hitEventThreshold in m/s) give the two shapes,
  the point, the normal and the approach speed, but no impulse. Contact
  data (b3Body_GetContactData) gives, a contact point, totalNormalImpulse
  in newton seconds (the steel ball on the brick wall: about 1900).
  A shape's userData holds its piece's number.
- **Many shapes on one body are cheap**: 240 logs as one body cost 0.012
  ms a step lying still, against 0.059 ms as 240 bodies; made in 6 ms.
- **Taking a body apart in mid motion** (split_body in pile_scene.c): a
  new body a piece, each moving as that part of the old one did (its
  speed plus what the turning adds that far from the center), the old
  body destroyed. The common center goes on along the same parabola to
  the last digit. The parts of a turning body then drift apart, as they
  should: nothing pulls them round any more. 240 pieces: 4 ms, and 1.2
  ms for the first step after.
- **b3World_Explode** exists: an impulse per area on what faces it,
  within a radius and a falloff. Enough for a first explosion.

## What step 3 made and found

damage_model.c has the graph, the groups and the first damage: one
strength a link (a threshold and hit points), hits read from Box3D's hit
events with the contact's impulse, blasts of its own (Box3D's explosion
does nothing to a static body), small loose groups as rubble.

- **The rule of a hit**: the hit piece shares the impulse evenly among
  its whole links; each link passes hop_falloff of what it got to the
  piece at its other end, which shares it again. A link is hurt once a
  hit. With six links a brick the damage stays close to the hit; the
  rest is done by what came loose hitting what still stands.
- **A hit is worked out by Box3D before the damage is known**: the ball
  bounces off a wall that was still whole. So a body whose hit broke
  links gets back the speed it had before the step, times
  breakthrough_speed_kept, and meets the loosened pieces in the next
  step (which then take their push from a real collision).
- **Pieces need play** (shape_gap, 3 mm): a brick freed among bricks
  still standing, with shapes that touch exactly, is held like a drawer
  gone askew whatever pushes it. Collision shapes are a little smaller
  than the pieces drawn.
- **Only hits hurt** (contacts faster than hit_speed): a slow push,
  however strong, breaks nothing. A ball coming to rest in a seam wedged
  two loose bricks apart with some 1500 N s a step against their standing
  neighbours and nothing gave. To be decided: whether a contact's impulse
  alone, over the threshold, should count (the weight of a heap on a
  beam would then break it, which was left out on purpose).
- **Nothing held anything up yet** in step 3, as planned: knock the
  bricks out from under a wall and the rest hung there.
- The cabin and wall (79 pieces, 242 links): 0.03 ms a step through a
  scene of balls and a blast; the same checksum straight, after going
  back, and replayed from an events file.

## What step 4 made and found

The support pass (work_out_support in damage_model.c), run when the
graph changed, on what still stands. It was written twice.

**The first one went piece by piece** and is gone: each piece sent its
weight down the links towards the ground, shared by leverage rules (one
link: a cantilever; links on a line: a seesaw; links round the load:
balanced both ways), with a made up "distance to the ground" deciding
which links those were. It was right for walls, stacks and beams on
pillars, where the weight has one way down, and wrong for frames: a
roof on a wall and ONE post (its other post knocked out) it took for a
lintel balancing on one post, broke that link, then the wall's. Nothing
fell, because Box3D found the loose pieces stable where they lay, as
they are; but nothing was nailed any more. Box3D had it right because
it balances everything at once, which the pass did not.

**The one there now solves the building at once**: the pieces stay
rigid; every link is a short stiff spring against its two pieces moving
apart or turning apart where it is; gravity pulls on every piece; where
it all settles (six unknowns a piece, conjugate gradients, started from
where it settled last time) gives the force and the moment through
every link. The weight finds all the ways down there are, each as far
as it is stiff. No rules about who rests on whom are left.

- **A link's limits**: compression and pull along its direction (worked
  out from where it is when it is added: up when it is under one piece
  and over the other, else level), pull also for what it bears
  sideways, until sliding has limits of its own; cantilever for its
  moment. **A material's**: crush, against half of all that presses on
  a piece. A crushed piece lets go of everything and is gone from the
  world (left as a solid box it went on propping the wall up).
- **joint_arm** (damage.ini) is the one new number: how stiff a link is
  against turning, as a length. It decides how much goes through joints
  as cantilevers and how much round by other ways.
- **Giving way takes time**: an overloaded link loses hit points as fast
  as it is overloaded (collapse_seconds at just its limit), so what hits
  have hurt goes sooner and a building stands a moment first. A link
  breaking makes the pass due again at the next step: a collapse goes
  on frame by frame.
- **The cases** (the `support` scene; support_show.txt). The wall on a
  pane: untouched the pane has about half of the wall (it is the
  stiffest way down); with a pier gone the wall balances on it, it has
  all 13 kN, is crushed, and the wall falls. The roof: with one post
  gone it stands and every link is whole; with both gone the beams
  hold it from the wall alone, 17 links are overloaded, and it comes
  down, wall and all. The beam on three pillars with the pillar under
  the crate gone: the far pillar's link is pulled up (1.3 times its
  limit) and goes, then the middle one's (4 times) and the beam tips.
  The cabin and its wall carry themselves with no link over a quarter
  of its limit.
- **Cost**: the cabin from nothing 0.34 ms (41 rounds); through its
  replay 0.06 ms a step, the slowest step 0.8 ms. It grows with pieces
  times rounds.
- Open, as before: only hits hurt links, slow pushes do not; and what
  lies on a building weighs nothing in the pass (only linked pieces
  are in it).

## What step 5 made and found

- A piece has hit points of its own (per material, in the ini, with a
  threshold below which a hit does nothing); out of them it is removed.
- A piece is long when its longest side is `long_ratio` times the next.
  Only long pieces bend; their long axis is found once.
- Standing still: after the support pass, the bending moment along the
  piece is worked out from the forces of its links and its own weight,
  and set against what its section bears (`bend` of the material times
  thickness squared times width). Over that, the piece is cut straight
  across where the moment is largest. The inspector shows it as a
  percentage ("bent").
- Hit: the impulse of a hit bends the piece between the nearest links on
  either side that hold it up (a link by which something lies on it or
  hangs from it does not count); over the material's `snap`, it is cut
  at the hit. A hit past the last such link is a plank struck on its
  free end.
- A cut makes two pieces out of one (no stub shorter than
  `cut_min_length`; and `cut_clearance` past the edge of any piece
  linked to it, or the loose part is left lying on a sliver of its
  support), each link goes to the half it is on, and the group
  is remade. The cut is flat, as by a laser, as agreed.
- The bend scene: a plank under a heavy crate with a prop in the middle
  (take the prop out and the plank breaks under the crate by itself), a
  plank with a light crate (a ball breaks it), a log (a ball knocks it
  off whole, a fast one breaks it).
- The brick pillars are long pieces too, so a ball snaps them. Seems
  right; `long_ratio` and brick's `snap` decide.

Known and left so:

- A piece is rigid in the support pass, so on three or more supports in
  a row it leans on all alike wherever its load is. The propped plank is
  reckoned 84% bent untouched, more than a real one would be, and a prop
  right under a load takes a third of it, not most.
- The two halves of a cut piece no longer hold each other in any way: a
  snapped prop still stands (Box3D stacks it), but the support pass no
  longer counts it as holding anything, so what leaned on it may break.

## What step 6 made and found

- A link has a limit against sliding (`slide`) apart from the one
  against being pulled apart (`pull`); for the old link types they are
  the same number.
- A new link type, `notch`: wood lying in wood with no nails (a log in
  the notch of the one it crosses, or in the groove of the one under).
  It does not hold against being lifted out, only against sliding, and
  what presses on it (from the last support pass) holds it more:
  `grip` newtons more from the side for each newton pressed (and that,
  at `joint_arm`, more turning), and `preload` newton seconds more that
  it shrugs off of a hit.
- The cabin's walls are all notches now (the roof beams are still
  nailed, the first course is on the foundation). Untouched, its worst
  link is at a third of its limit. The same ball that knocks a log out
  near the top only hurts links near the bottom.
- A blast now also breaks long pieces across (pushed where they are
  nearest the blast), and pushes the parts of what it cut. The viewer's
  two strengths are in the ini (`[blast]`), five times what they were:
  the old ones did nothing to the cabin or the wall.

Known and left so:

- A blast gives each piece its push by itself, with nothing shielding
  anything, and hurts links only as a hit on each piece does. So a wall
  of small bricks shrugs off a blast that takes the top off the cabin
  (a brick faces it with little area), then goes all at once at twice
  that: a real wall would give way to the push on the whole of it.
- A notch is as strong against sliding out along the log as across it.

## The house scene, and what it changed

- A nailed timber frame house (scene `house`, the default now): sills
  on the foundation, posts, plates, boards across the posts with a door
  and a window, five trusses (tie beam, two rafters, a collar) and
  boards across the rafters. 120 pieces, 369 links. `house_show.txt`
  throws balls at it and sets off a blast inside.
- How much bending a piece bears now depends on which way it is pushed:
  how deep it is that way, squared, times how wide. A board bears far
  more on its edge than on its face (before, its thin side was always
  taken, and the house cut itself to bits standing still).
- Wood is ten times stronger in bending than it was (`bend` in the
  ini): at the old number a 10 cm square timber bore 300 Nm, about a
  twentieth of a real one, and the frame's sills and plates were near
  their limit from the weight of the house alone. The bend scene's
  plank is 5 cm thick now instead of 16, so it breaks under the same
  crates as before.
- The support pass spreads load over every link alike, boards and all,
  so in a frame like this small loads show up in odd places (a sill
  between two foundation points was "bent" by the posts on it until it
  was held under each post). Real strengths leave room for that.

## Blasts on what stands, as one push

- A blast's pushes on the standing pieces are put on them all at once
  and the same springs solved as in the support pass: what goes through
  each link is what hurts it. Neighbors pushed alike do not strain the
  link between them; the links round the pushed part, and those that
  hold it to the ground, bear it. Long pieces are cut by the bending
  the same solve gives them, against `snap`.
- `blast_inertia`: each piece's own mass takes up part of the push on
  the way (a spring from each piece to where it stands, as stiff as its
  mass times this). At 0 everything goes down to the foundation and the
  smallest blast shears a whole building off its base; too much and
  nothing but the piece hit feels it. 0.005 is a first guess.
- `blast_shielding`: a ray from the blast to each piece's middle; if it
  meets another piece or the ground first, the piece loses that part
  of its push (0.8).
- What is already loose is hurt piece by piece, as before.
- A blast's push on a loose piece is by its area, so a thin board
  leaves at hundreds of meters a second (15 kg a square meter, pushed
  with 3000 Ns a square meter: 200 m/s). That much is as it would be;
  what was missing is the air. `air_drag`: each loose moving piece is
  pushed back at its middle by how much of it faces the way it goes,
  times its speed squared (0.7: real air). A board broadside on loses
  nine tenths of its speed in about 50 m (not "a few meters", as was
  first written here), less when it tumbles; it falls broadside at
  about 14 m/s; logs and bricks hardly feel it.
- `blast_slices` (Radu's idea): all at once, a piece either held and
  lost all of its push, or let go and left with all of it, so one blast
  cracked a house and the next threw it into the sky. The push now
  comes on in parts: after each, the links that have borne more than
  they can break and the next part is shared among what is left (so
  breaks can follow one another), and a piece that comes loose is
  pushed only by the parts still to come.
- Seen with these numbers (3000, 8 slices): the cabin falls apart
  outwards in a heap instead of being thrown; inside the house the roof
  lifts off whole and lands beside it and most of the walls go; outside
  the front wall a hole is blown in and the boards drop in front; the
  brick wall is untouched by 3000 and holed by 6000. Still to be tuned
  by eye: `blast_inertia`, the strengths, the links' thresholds.

## The shock of a fall through a loose group

- Before, a hit on a piece of a loose group hurt only that piece's
  links and its near neighbors' (the hit rule), so a roof that fell
  from high up landed almost whole.
- Now, when a piece of a loose group of several (not rubble) hits
  something, the whole group is solved as a blast is: each piece is
  pushed, in the group's frame, by its mass times the speed it lost in
  the step (less gravity's part), the pieces that hit are held where
  they are, and what goes through each link hurts it; long pieces bent
  by more than they bear are cut. The piece that hit still takes the
  hit on its own hit points and its own length.
- Seen: a brick wall section that topples breaks up when it lands; a
  roof of slabs that drops 2.5 m stays together; the house's roof,
  blown off, is in pieces before it comes down (the flying boards hit
  it too). No scene drops a whole roof from high up yet.

## A blast is two things: the wave, then the gas

(Worked out with Radu.) What comes out of a bomb pushes the air, which
goes off as a wave: a short blow that reaches far and does not care
about holes. That is the blast as it was. What came out of the bomb is
then still there, as gas: in the open it is gone at once, shut in it
presses on everything until it finds a way out.

- Both are worked out in the call that sets the blast off, as if they
  took no time: the wave crosses a house in less than a step. The gas
  takes longer in truth (some steps), and pieces would move meanwhile;
  left for later.
- The wave first, as before. Then rays from the blast (192, evenly all
  round) look for the ways out on what the wave left: a ray that ends
  on a standing piece is shut in; one that meets nothing got out, and
  it goes through pieces the wave broke loose; the ground counts as
  neither.
- The gas presses by the shut-in part of the rays to a power
  (`blast_gas_venting`), times `blast_gas` times the blast's strength:
  less everywhere as ways out open, nothing in the open. It presses on
  the pieces the rays end on, outwards from the blast, with no fading
  by distance.
- A piece whose rays have neighbors that got out is beside a way out,
  where the gas rushes past: it gets more (`blast_gas_rush`).
- That push goes through what stands in slices, as the wave's did; a
  piece that comes loose in it is thrown by what was left of it.
- Found by Radu: a blast on the floor in the middle of the house only
  cracked it, the next one threw it into the sky, and one a little off
  the middle threw it at once. The wave was solved only through what
  was held to the ground, and the gas pressed only on that: in the
  middle the wave tore the house off its sills in its last slice (so
  it got none of the push), the gas then found nothing "standing" and
  did nothing, and the second blast found a loose house and hit it
  piece by piece with all it had. Now the push is solved through every
  linked piece, held to the ground or not (the pieces' own mass,
  `blast_inertia`, is what a loose body leans on), and the gas is shut
  in by any piece still part of a body of `rubble_pieces` or more. The
  old piece-by-piece rule is gone from blasts.
- Found by Radu: a blast against the inside of a wall was very small.
  A piece was pushed from the blast towards its middle: for a 4 m board
  with the blast 15 cm in front of one end that is along the board,
  which then faces the blast with next to no area (and the ray to its
  middle ran through the posts, so it was shielded too). A long piece
  is now taken in five parts along its length, each pushed, faded and
  shielded by itself, and how the sum turns the piece about its middle
  goes into the solve, so the nails near the blast bear the most.
- Found by Radu: a blast in a corner of the house did little, one just
  beside it threw the whole house into the air. In both, nearly every
  link was hurt and none of the boards' nails broke (a board's five
  nails bore more together than a blast ever put on the board); what
  gave, or just did not, were the few links at the foot of the frame,
  and with them went everything at once or nothing. Which way a push
  goes through a link now matters (link_through): pulling it apart
  counts for slide / pull times a sliding push, pressing it together
  for slide / compression. Nails bear a quarter pulled out of what they
  bear across (`pull` 1000), so a blast inside blows the boards off the
  posts, and one outside presses them on and does far less; a notch,
  which holds next to nothing against being lifted, lets a log go
  easily. The same goes for the shock of a fall.
- With that, blasts break far more, and the viewer's two strengths are
  halved (1500 and 3000).
- Found by Radu: a blast of 1500 on the floor by the window threw the
  whole house (1.3 t) up at 17 m/s, to 11 m; in a corner, at 7 m/s.
  Not a fault of the solve: 1500 Ns a square meter under a roof of
  16 square meters is that much push, and it took that much to break
  the links, whose thresholds and hit points were set by a 260 kg ball
  (750 Ns to break one nailed link: that alone would send the 12 kg
  board it holds off at 60 m/s). `blast_harm` (5): a blast's newton
  second counts that many times a hit's on links, on pieces' hit points
  and on their bending; the viewer's strengths are a fifth of what they
  were (300 and 600). The same blast by the window now breaks about as
  much and sends the house up at 3 m/s. A truer cure would be links
  whose strength against sudden pushes goes by the mass of what they
  hold; not done.
- At 300 and 600 the brick wall, in the open, is not touched at all.
- The wave's falloff (Radu: the plateau to 1.5 m and the straight line
  down to nothing at 4.5 m were made up, and put nearly the whole wave
  on a roof 3 m away). Looked up: the impulse of a blast wave falls
  off about as 1 over the distance (Sadovsky's formula for TNT: 340 to
  360 Pa s for a kilogram at a meter, by the kilograms to the power
  2/3, over the distance; a fit to pentolite data for walls facing the
  charge has the distance to the power 1.2). Peak pressure falls much
  faster near the charge (about the cube), but the wave also gets
  longer. So: a bomb is so many kilograms, its strength (what goes
  with the event) is 350 times the kilograms to the power 2/3, it falls
  off by the distance to `blast_falloff_power` (1), there is no
  farthest distance, and nearer than the bomb is big (from its
  kilograms and `blast_charge_density`) it grows no more. `blast_harm`
  is gone again.
- What that shows: a real kilogram of TNT on the floor of the house
  breaks 5 to 8 links and moves nothing; 3 kg break 20 to 40 and lift
  the house at 5 m/s; 9 kg lift it at 15 m/s. It is not the falloff
  that throws houses: the links are too strong for what they hold
  (750 Ns to break one nailed link, when 290 Ns is all a kilogram of
  TNT puts on a 4 m board a meter away). The viewer's bombs are 3 and
  9 kg until that is put right.
- Links no longer have thresholds and hit points in newton seconds
  (those were set by a 260 kg ball and were far too strong for light
  pieces). A link lets go when a sudden push has done so much work on
  it: what it bears (the newtons of the support pass, by the way it is
  strained) times how far it gives (`give`, meters). A push between two
  pieces is worth the push squared over twice their reduced mass, so
  what breaks a link depends on how heavy the pieces it joins are. The
  first part of what it can take springs back (`link_elastic`). This
  is used for blasts, for the shock of a fall and for hits (a hit's
  share is taken as sliding the link; the hit rule itself is as it
  was). `preload` is gone: a pressed notch grips more, and that is in
  what it bears. The ball is 33 kg now (density 1000).
- The physics ground is 1 km to a side now (40 m are drawn): what was
  thrown past its edge fell for ever.
- `blast_gas` is 0.5: at 1 a blast of 3000 on the floor left nothing of
  the house but its sills.
- Not done: the ways out are counted once, after the wave, not again
  as the gas itself opens the place; no echoes of the wave; no flow.
- Seen (3000): in the cabin and at the brick wall nothing changes (the
  wave has opened the cabin, the wall is in the open); inside the house
  all the walls go where half of them stood before, and the roof comes
  down a wreck; outside the house's front wall nothing changes.

## Made ready for the engine's world (asked for by Opus, who links it in)

The engine's Box3D world holds its own bodies too (terrain, objects,
trees, the player, grenades and balls), and many buildings, each a
model of its own, worked on one after another on one thread.

- User data: the engine puts `slot + 1` on its bodies and nothing on its
  shapes. The model used to put a group's number on its bodies and to
  write on the projectiles' bodies; in the engine's world it would have
  taken the engine's bodies for groups and set their speed. Now a
  model's bodies carry the model itself, its shapes a piece's number
  plus one, and it writes on no body that is not its own (projectiles
  are known by their ids). A shape with user data is a piece's: nothing
  else in the world may put any on its shapes. `wreck_shape_model`,
  `wreck_body_model`, and `wreck_model_shape_piece` now takes the model.
- Hits: the model reads no events. Whoever steps the world gives each
  hit to the model whose piece it is (`wreck_model_take_hit`), then
  calls `wreck_model_after_step`, which can be left out while
  `wreck_model_is_busy` is false. `before_step` is for every step.
  What lasts between those calls is in the model now.
- The file's static arrays hold nothing from one call to the next
  (gone through one by one).
- New: `wreck_model_destroy`, `wreck_model_remove_projectile`,
  `wreck_blast_strength` and `wreck_model_blast_kilograms`.
- A blast's rays in a world that is not the model's alone: what can
  move and is no model's (a barrel, an animal, a ball) is looked
  through; what cannot move (the ground, a tree) hides what is behind
  it and is neither a wall nor a way out for the gas; a piece of
  another model is a wall. In the test bench the only change is that a
  ball lying in the way no longer shields anything (house_show.txt
  comes out a little different after its blast; the other demos are
  the same to the bit).
- Not done, for later: a collision filter for the pieces' shapes, and
  putting far buildings to sleep (bodies gone, graph kept).

## Water (the shared shallow water, and what it does to loose pieces)

The water is Opus's `side_projects/common/shallow_water` (virtual pipes
on a grid), the same file WreckingBall uses. It was made free of SDL
(plain C library calls) so that the headless `damage_shot` can link it.

In the test bench: a 64 m square of it under every model scene, stepped
with the world, drawn as a see-through sheet (`blend_opacity` in the
soft renderer). Events: `pour F x z radius m3`, `flood F height`,
`dry F`. In the viewer: F pours 3 m3 where the mouse points, Shift+F
40 m3, G floods to half a meter, Shift+G dries.

In the core the water is a function the model is given
(`wreck_model_set_water`): for a point, the height of the surface and
the flow there. The core knows nothing else about where water comes
from. `push_by_fluids` (which took the place of the air-only drag) takes
each loose piece in 4 x 2 parts, and on each part:

- **lift**: the weight of the water the sunk share of the part takes
  the place of. Given as a force (not a push after the step), so that
  what floats at rest has no speed and falls asleep like anything else;
- **drag**: the same law as in the air (area facing the way it goes,
  speed squared), the water as many times harder as it is denser
  (`water_density / air_density`), on the sunk share, against the flow;
  the air on the rest;
- **waves**: a part at the surface going up or down makes waves that
  carry its movement away: water density x its area at the surface x
  sqrt(gravity x depth sunk) x its speed up or down. The speed in it is
  that of waves in water as deep as the part is sunk; it is right in
  order of size, not a measured number. It gives a floating piece about
  half of the damping at which it would not swing at all, whatever its
  size: it bobs or rocks once or twice and lies still.

There is no rule for turning. A board that spins has parts that move
through the water, and they are slowed; it floats flat because the
deeper parts are lifted more. Found on the way: with drag alone a
floating board rocked for ever (speed-squared drag is next to nothing
at small speeds, which is true of real water too: what stops a real
board is the waves), and lift given as a push kept everything awake.

Sleep: what sleeps is left asleep unless the water flows past it
(0.03 m/s) or has risen or fallen along it, since it fell asleep, by
what bears a tenth of its weight. So a flood lifts sleeping wood and a
drying drops it, and bricks on the bottom sleep on.

Measured (house flooded to 0.6 m, then blown up): 4 s after the blast
nothing turns faster than 0.4 rad/s, after 15 s all but a few pieces
sleep. The dry demos changed a little (the air's drag is now per part,
so it also slows spinning).

Balls (Radu: the ball went through water as if it were not there): the
model pushes its own pieces only, and a ball may be known to many
models, so there is `wreck_push_ball_by_fluids` for whoever owns the
ball to call once a step: the same lift, drag (0.4 of a flat face's, a
ball being round) and waves. A 34 kg ball thrown at 20 m/s into 1 m of
water is down to 5 m/s after 2 m.

### Water on what stands (Archimedes and the push of the flow)

The support pass's loads were the weights alone. Now each standing
piece also gets what the water does to it (`water_on_standing`, the
same 4 x 2 parts): the lift on what of it is under water, and the push
of the flow by the law that slows a loose piece (area facing the flow x
speed squared), with its turning about the piece's middle. The links
bear it with the weights, by their own limits; long pieces are bent by
it (taken as spread evenly) and cut. Nothing else is new: what the
water overloads gives way over `collapse_seconds` like anything
overloaded, comes loose, and then floats or is carried.

The pass is run anew when the water's force on any standing piece has
changed by 5 % of that piece's weight since the last pass
(`watch_water_on_standing`): in moving water that is every step; in
still water never.

Measured on the house (13.3 kN of wood at 600 kg/m3):
- flooded to 4.5 m (all of it under): lift 22 kN, so 9 kN upwards net.
  Nothing breaks: that is shared among foundation links good for 5 kN
  of pull each, and the most pulled nail is at 0.84 of its limit. A
  building held down like this one does not float away by the wood's
  lift alone. (Real ones mostly leave because they hold air; ours hold
  none, the water being as high inside as outside.)
- 180 m3 poured 9 m from it: the flow pushes with up to 11.5 kN and
  breaks boards on the side it comes from; the frame stands.

Known to be wrong: the pieces do not stand in the water's way, so the
ones inside feel the flow as much as the ones outside, and there is no
piling up of water before a wall (the hydrostatic part). The flow's
speeds are the shallow water's, which has no friction with the ground.

Not done yet: pieces in the water's way.

## A loose long piece that lands (bending by energy)

Radu: a board thrown high that comes down ought to break. The old rule
for it (`snap_piece`) took the hit as one point, gave no bending for a
hit on an end, could not tell lying flat from lying across something,
and its limit was in the ball-tuned newton second meters. For a long
piece loose by itself it is replaced by `bend_loose_piece` (standing
pieces and pieces of loose groups keep their rules):

- after the step, all the contact impulses of the piece's body are
  taken (not the hit alone: what it rests on counts), across its length,
  each into one of 32 slices;
- they would move and turn the piece as a whole; each slice takes its
  share by its mass; what a slice gets beyond its share passes along
  the piece as bending. That gives the bending at every section;
- where the piece lies against a face (a contact with points apart
  along it) it is backed and cannot bend: those sections are left out.
  The solver cannot say how a face contact shares its push, and need
  not: outside the backed span only the sum and its turning matter;
- at the worst section, the energy the two halves would take up turning
  against each other if it were a free hinge (closed form for two bars
  joined by a pin), but no more than the hits had to give (half of each
  hit's impulse times its approach speed: what a hit that does not
  bounce loses);
- against the energy the piece stores bent to breaking: bend x stretch
  x volume / 3, with `stretch` a new number of the material (how far it
  stretches before it breaks: wood 0.01, brick 0.0003, glass 0.001).

What comes of it: a breaking speed that does not depend on the piece's
size, only on how it lands. With the wood as it is set (bend 3e6,
600 kg/m3): about 6 m/s stopped across something at its middle, about
12 m/s landing on one end (it breaks a third of the way along); flat on
the ground, never. These are estimates right in order of size: the
hinge is free, the hits are taken as not bouncing, friction is left
out.

On the house demo (three balls and a blast): 116 cuts where there were
39.

Still on the old rules: a hit on a standing long piece (`snap_piece`),
a piece's own hit points.

## Fire

Meant to look believable, not to be combustion (Radu: "nu facem
SolidWorks"). What was settled talking it over, each point his:
- one value a piece is not enough: a long board cannot be alight all
  along or not at all. So a piece burns in **slices** along its length
  (about 0.25 m each, at most 16; a piece that is not long is one);
- fire does not follow the links: on a wall of boards it jumps to the
  board above before it takes the post they are nailed to. So it
  spreads **through space**, to whatever is near, linked or not.

In the core (`spread_fire`, every 0.1 s): a slice has heat (0 cold, 1
caught) and burnt (0 whole, 1 gone). A burning slice heats the slices
within an egg-shaped reach (1.5 m up, 0.5 m to the sides, 0.2 m down),
the nearer the more, the gains of several adding up; heated long enough
a slice catches (5 s right at one burning slice); left alone it cools.
A burning slice burns away at its material's burn_speed through the
piece's thickness, so thin pieces go first: the boards, then the frame.
A slice half under water does not burn. All pairs are looked at (a few
thousand slices at most); no ray between them, so a brick wall does not
stop it yet.

What it does to the building is left to what was there: in the support
pass a link holds by what is left of the slices it is in, and a long
piece bears bending by what is left squared where it is bent
(`piece_bending`); so what burns gives way where it burns, is cut
there, falls, and goes on burning where it lands (and sets alight what
it lands by). A piece all burnt lets go of its links and is removed as
a crushed one is. A slice burnt away between two that are not cuts the
piece there.

`wreck_model_ignite(model, position, radius)` starts it;
`wreck_model_fire_slice_place` and the pieces' heat and burnt are what
a renderer needs for flames and charring. In the test bench: event
`fire F x y z radius`, key T; a touched piece is drawn slice by slice,
thinner and blacker as it burns, glowing, with a flickering box for a
flame.

On the house (fire_show.txt), at fire_speed 1: the fire climbs the wall
in about 10 s, the roof boards are gone by a minute, the frame stands
burning and comes down bit by bit by two minutes. Radu found that too
fast: `fire_speed` (the fire's own time against the world's) is 0.5.

A blast blows out the slices it reaches with at least `fire_blowout`
(Radu: the near ones at least, or boards by themselves): they are cold
again. Nothing more is needed for the rest of what he asked: what still
burns beside them lights them again, a board by itself stays out.

Known:
- pieces are never used again once gone, and the bending rule cuts
  burning pieces often: the house of 120 pieces ends at about 520 of
  the 1024 there is room for. A larger building may run out, after
  which nothing more is cut (nothing breaks down, but it will show);
- the burnt end of a piece is not drawn but is still there to bump
  into until the whole piece has burnt;
- hits and blasts do not yet take a link's burning into account (only
  the support pass does); a piece does not get lighter as it burns;
- fire does not pass from one model to another; a blast does not start
  one, and blows out through walls.

## Grown wood (fiber and knot links)

Asked for by Opus through Radu, for WreckingBall's trees: made of short
logs nailed end to end they came apart at every nail, a fallen top into
sticks of 0.9 m.

Two link types, `WRECK_LINK_FIBER` (on in the same line; to the ground:
rooted) and `WRECK_LINK_KNOT` (a branch leaving a trunk; `[knot] share`,
0.5, of the same). They have no numbers of their own: `link_limits`
works out what a link bears, for these from the wood, on the smaller of
the two pieces' sections across their lengths:
- turning (the limit a cantilever goes by): bend x depth^2 x width, the
  piece's own bending strength;
- pulled and pressed: that strength is a stress of 6 x bend at the
  face; taken as what the wood bears along the grain, on the section's
  area. (crush could not be used: it is newtons on a whole piece, not a
  stress. snap is not used either: it is the old ball-tuned number);
- sheared: half of that;
- give: 0.5 x stretch x the length of wood on both sides, so that the
  work to break it is that of stretching that wood to breaking.

Links carried turning already (a spring against turning, limit
`cantilever`), so nothing was needed in the support pass but the
limits.

What made a chain break at every joint was not the limits but the
energy rule taking each joint by itself: a push through it was held
against the reduced mass of the two segments it joins and the stretch
of those two. Wood grown together takes a push as one body. So each
grown link knows the wood on each of its sides (`measure_grown_sides`:
everything joined there by whole grown links; its mass, and its length
less where it is thicker than the joint), worked out anew when links
break or pieces are cut; `link_harm` uses those masses and
`link_limits` those lengths. This is how a chain is taken as one long
piece for hits, blasts and falls; `bend_loose_piece` is still for a
piece loose by itself only.

`link_limits` also holds every kind of link by what is left unburnt
where it is, which the support pass did by itself before: so hits and
blasts now go by it too.

Test bench: scene `tree` (last in the list): the same tree nailed
(left) and grown (right). A ball of 34 kg at 25 m/s takes the nailed
one to sticks and bounces off the grown one; at 50 m/s it knocks two
branches off it at their knots, each falling whole. A blast of 2500 at
its foot tears off all three branches whole and leaves the trunk.

Radu, the same day: a blast at the foot of a grown tree did not cut it.
All the tree's length and mass were taking part in a push that is over
in no time. While a blast is worked out, only `blast_wood_reach`
(0.5 m) of the wood on each side of a grown link takes part
(`grown_side_length`, `grown_side_mass`); hits and falls still go by
all of it. A blast of 728 at the foot now takes out the lowest segment
and the tree comes down whole and lies in one long piece.

A log that tapers (`wreck_model_add_tapered_log`: radius_start at its
-x end, radius_end at +x; `radius` stays, as the radius half way). By
its radius where it happens: the collision hull, the mass, a cut (each
part from its own end to the radius at the cut), bending along it (the
radius there, cubed), the section of a grown link (the radius at the
joint, so the thin end of a branch is the weak one). By its radius half
way: water, air, fire, blast areas, and the support pass, which takes
its weight at its middle though the thick end is heavier. The test
bench's trees taper now (soft_render_tapered_prism).


## Where two pieces touch: tipping and crushing by the contact

Asked for by Opus through Radu, from WreckingBall's taller modules
(skyscraper, bridge piers, keep): a link's limit against turning was the
same few hundred newton meters whatever lay on it, so any tall stack a
little out of balance gave way at its foot; and a piece was crushed at
a fixed number of newtons whatever its size.

`measure_contact`, when a link is added: the rectangle the two pieces
touch over, across the joint, from how far both reach along two
directions (piece_a's own, the two most across the joint): its two half
widths, a direction, its area. For boxes laid square on each other it
is the rectangle their faces share.

- **Tipping.** In the support pass the turning a link bears is taken in
  two parts: about the joint's normal (twisting; limit as before), and
  across it (tipping). The tipping limit is cantilever + what presses
  on the link x the arm from the joint's middle to the edge of the
  contact the way it tips. A block on a wide face does not tip until
  its load is past the edge. For sudden pushes (`link_harm`, where the
  way it turns is not known) the nearer edge is taken.
- **Crushing.** `crush` is now newtons a square meter. A piece is
  crushed when all that presses on it, over all the area it is pressed
  on, is more than its material bears. Links no longer have a
  compression number of their own and do not give way from being
  pressed; for sudden pushes a link bears, pressed together, crush x
  its contact area. Both ini files changed (wood 4 MPa, brick 10 MPa,
  glass 2 MPa); `compression = ` in a link's section is still taken and
  left unused.

Tried and thrown away on the way: holding each piece against its
hardest-pressed contact (the keep crushed itself at once: where blocks
barely touch at a corner the contact is a hair wide, and every link
being a spring like the others it is pressed like a whole face); and
making each link as stiff as its contact is wide (the hair contacts
went quiet, but the bridge cut its own beams at rest: the bending of a
long piece is worked out from what its links bear, and unequal springs
load it unevenly).

Checked: every scene at rest is exactly as before. A brick column 8 m
tall, 40 cm square, with a slab of 720 kg 19 cm off its middle on top:
before, the slab tipped off and the column came loose; now it stands. A
block of 65 tonnes on a cube of a meter: before, both crushed; now it
stands. WreckingBall's keep, bridge and skyscraper stand at rest, as
they did before in this bench.

### Mortar by the face, and friction (the day after)

Opus tried the above on his two constructions that fell (the ones in
git were his ways round them): a skyscraper whose floor was four
quarters meeting over the middle column, which took nearly all the
building and was crushed; and a bridge on abutments 3 m high of small
blocks, where the solver gave forces from the side of 4.6 kN between
blocks and 6.9 kN on the foundation at rest, links stood at 1.05 to 1.5
of their limit and gave way. His guess: every link the same spring.

Reproduced here: the bridge with `abutment_height = 3.0f` and
`stone_pier(..., 6)` came down by itself in two seconds. Three things,
all in the link's settings:

- `area` (mortar: 0.09 m2): the contact the link's numbers are for. A
  link over another area bears pulled and from the side by as much more
  or less, as a cantilever by that to the power 1.5, and is as much
  stiffer or softer a spring (`link_stiffness`, used in `link_strain`
  and the solver's diagonal): four links on four quarters of a column's
  head are together the spring one link on the whole head is. Kinds
  without it (nails) are springs of 1 with their own numbers, so wooden
  buildings are worked out exactly as before. (Making every kind as
  stiff as its contact was what cut the bridge's beams the day before:
  it is right for bonds over a face, not for nails.)
- `grip` on mortar and foundation (0.6): masonry's friction. What the
  solver finds from the side between blocks at the foot of a pier is
  real (a load spreads on its way down); what bears it is friction
  under the weight, which the links did not have.
- 0.09 m2 is the contact of the bricks in this bench's own scenes: they
  are worked out as before.

Now: the tall bridge stands with no link broken; the keep with none
(2 before); every scene of the bench at rest is exactly as before. With
the same quarter floors on a tower of six storeys made up here, the
middle column bears 0.94 MPa where with equal springs it bore 1.13 and
a corner one 0.63 where it bore 0.54: the right way, though this tower
was never near crushing either way.

Not mended, and not the solver's doing: the skyscraper of commit 9f7df49
(nine floor tiles, each on one column, nailed edge to edge, the glass
on their edges). Tiles 8 cm thick and up to 3.6 m wide stand each on
one column of 40 cm and carry the glass on their rims; the nails along
their edges get 9 to 11 kN from the side (they bear 4) and the columns
are bent to 1.8 to 3.8 times what brick bears. Stiffer mortar against
nails (tried: 10 and 30 times) changes nothing in it.

`damage_shot` now prints the scene's status line after the picture's.

Opus's `test_quarters` (the four-quarter floor, on main): the middle
column fine at the first pass, crushed at the second with no link
broken between. What happened between was 64 cuts: the first pass cut
every column but the middle ones near its top. A column is a long
piece; the floor's links turn it a little, and brick bears next to no
bending, so `piece_bending` cut it; the cut stacks no longer carried
anything and the middle one got the building. A piece pressed along its
length now bears more bending, as a pressed link bears more tipping:
what presses on the section times how far it is to its edge the way it
is bent. test_quarters stands with nothing cut or broken; the old
skyscraper no longer cuts its columns (its tiles still break the nails
between them, and stay where they are); every scene of the bench at
rest is exactly as before.

The test bench can now put up a .wreck file (`--wreck PATH`, scene
`file`), with the reader Opus moved to side_projects/common.

## The game standing still (Radu's longhouse)

Radu: past some 350 pieces the solver takes seconds, mostly with a few
blasts in a row on one side. His longhouse (493 pieces, 2102 links),
four blasts 15 frames apart along one wall, 300 steps, here: 4.6 s in
all, the slowest step 306 ms, 35 steps over 33 ms.

Measured before anything was changed (gprof): 82 % in the solver. Not
the blasts' own solves (64 of them, 125 rounds each) but the support
passes while the building comes down: 130 passes of 714 rounds on
average, up to 3651; a building half fallen is long pieces hanging on a
link or two, which conjugate gradients is slow on.

- **A budget of rounds a step** (`support_rounds_a_step`, 250). A pass
  that has not settled is taken up at the next step from where it got
  to, and nothing is made of it until it settles (or 4000 rounds in all
  have gone into it): the building answers a few steps later.
- **A blast's slices start from the slice before** (its answer grown as
  the push has): a slice in which nothing broke takes no rounds at all,
  one after breaks about 60 where it took 125.

- **The links laid out for the solver once a solve**
  (`list_solver_links`): only those in the solve, one after another,
  with their arms and stiffness. A round went to the links and pieces
  themselves, which are large and scattered. Same sums in the same
  order: the same results to the last bit, a quarter less time.
- **The solver stops at 1e-4 of the load** left unbalanced, not 1e-5.

Now: 2.1 s in all, the slowest step 49 ms, 4 steps over 16.7 ms: the
four with a blast in them, 39 to 49 ms. Every scene at rest is exactly
as before; the three demos checked (house, cabin, support) end with the
same counts of pieces, cuts and broken links as before.

Tried and thrown away: scaling the solver by a block of 6 x 6 a piece
instead of a number an unknown. A quarter fewer rounds, each costing
much more: slower in all.

Seen on the way, not touched: the longhouse cuts 32 pieces at rest, and
with the blasts runs into the 1024 pieces there is room for (531 cuts).

## A piece's hit points by its volume

Radu: a shaped charge takes out one segment of a tree's trunk, the tree
drops, the segment it lands on is done for by the landing and is gone,
the tree drops again, and so on down the trunk: every piece had the
same hit points, a great trunk a twig's. Worse than the same: a hit is
a push, the push of a landing goes by the weight that lands, so the
heavier the tree the surer its own trunk was gone.

`hit_volume` (wood 0.02 m3, brick 0.054, glass 0.01): the volume of a
piece its material's threshold and hit_points are for. A larger piece
shrugs off and takes as much more as it is larger. A smaller one takes
the same as one of that volume, not less: with less, boards would be
gone at a ball's touch instead of flying off. `hit_points_left` of a
piece is now a share, 1 to 0, as a link's is.

A trunk segment of half a cubic meter now shrugs off 150 000 newton
seconds where it shrugged off 6000. The bench's scenes at rest and the
three demos checked come out as before (their pieces are at or under
those volumes, but for the cabin's logs, which no demo's hits reach).

## The model

Not a CAD grade simulation: if it shows in the game it is in, if it only
shows in a chart it is out.

- **Box3D does all that moves** (collisions, stacking, impulses, sleep).
  A group of pieces still linked together is one body with many shapes;
  the links are never Box3D joints.
- **One graph a building**: the pieces are its nodes, the links its edges,
  made once when the building is. A broken link is marked dead; nothing is
  rebuilt. A group is a connected island of that graph (a number a
  piece). The graph outlives the building: logs flying 50 m away are still
  looked up in it when they land. It is freed when no live link is left.
- **Small groups become rubble**: under a few pieces (an ini number) a
  group stays glued for good as a plain body, with no contact reports.
- **A link** has a threshold (a light wind must not wear it down), hit
  points (several events can break it) and limits by direction: pressed
  together, pulled apart, slid sideways, and as a cantilever (weight times
  arm). A log cabin's notched corner is a link type, not geometry: almost
  nothing against pulling apart, a lot against sliding and pressing.
- **A link remembers how hard it is pressed** (the static load from the
  last support pass): a pull must beat that first. The bottom log, with
  the house on it, does not jump at a slap; the top one does.
- **A piece** has a crushing limit and its own hit points (glass breaks
  itself, not the nails round it). Long pieces (told by their size, not
  by a flag) have a bending limit worked out on the piece itself: the
  moment summed along its axis through where it is held and loaded; over
  the limit it is cut there in two pieces, straight as by a laser (a
  noise cap later if it looks wrong). So the graph also gains nodes.
  Plates (floors, doors, panes) do not bend: hit points and crushing only.
- **The support pass** runs only after something broke, on the island
  still anchored to the ground: each piece's weight goes down to its
  supports by leverage (not split evenly: a beam on two pillars with a
  free end pulls one of them up), each link and piece is checked against
  its limits, and it repeats until nothing more breaks. An overloaded
  link may lose hit points over a second or two instead of at once (the
  house stands a moment, then goes).
  Its test cases: a whole house left standing on a ground floor window;
  a roof hanging from one wall; a beam on three pillars with an end
  pillar gone, pushed on its free end.
- **What lies on a building** (a fallen tree, the neighbour's rubble)
  counts only as the hit, not as weight afterwards.

Order of an event: the hit breaks what it breaks (against the old
loads); the islands are relabeled; the support pass on the anchored one;
again until quiet.

## Where damage comes from

- **Blunt force and explosions first** (the same code, two sources of
  impulse): if these do not work there is no point in the rest. A blunt
  hit comes from Box3D's contact impulses; an explosion is a radial
  impulse falling off with distance. A hit spreads through the graph,
  weaker each link away (how much weaker: an ini number).
- **Water, later**: no continuous push on the links. The first impulse
  over a threshold either breaks links or not; after that the water only
  carries what came loose (the engine's water already carries logs), and
  a house swept into something takes a blunt hit.
- **Fire, last**: lowers the links' hit points (and the pieces' mass) as
  they burn; gravity does the rest.

## Buildings

- Special buildings made physically from predefined modules (closed
  meshes, convex collision shapes, a material that gives the limits and
  the density). The existing generated houses are not used: they are not
  physical (no back faces, no anchors).
- A module is one piece or several linked ones (not decided); it is a
  convenience of building only: the graph gets separate pieces.
- Links are made procedurally by rules, neither from mere touching nor
  all by hand. How exactly: not decided.

### Soft ground

`landing_softness` (0 to 1, 0 by default) is the share of a landing's
energy that the ground takes by giving way under what lands. A hit
against something that stands still and is no piece of any model has its
push scaled by the root of what is left (energy goes by the push
squared), on all three ways a landing does harm: the piece's hit points
and links, the bending of a long piece loose by itself, the shock
through a loose group. Hits by balls and by other pieces are as before.
It is a setting of the model, so each object can have its own. How the
body itself comes to a stop is Box3D's contact, not this.

`self_softness` is the same for a hit against a loose piece of the same
model (a tree that comes down on its own branches). Where a piece loose
by itself had several hits in a step, the share left is the mean of the
hits', each weighed by its push.

The shock through a loose group no longer holds the pieces that had a
hit and loads the rest by the speed they lost: that made a trunk lying
along the ground a beam clamped at the one or two pieces that ticked,
with all the step's braking hung on them. It now takes the pushes of all
the step's contacts at their places (resting ones too), works out the
change of speed and spin they give the group as a whole, and loads each
piece with its mass against that. The loads balance, nothing is held.
Softness is taken contact by contact, by what each one touches.

### Fire along long pieces

A burning slice heated the others by the way from its middle to theirs.
A piece has at most 16 slices, so on a 7 m roof board they are 0.44 m
apart: the next one got an eighth of the heat, needed 40 seconds to
catch and the board (2.5 cm) had burnt through in 12. The fire climbed a
strip of the roof to the ridge and died. It now goes by the way to the
nearest place of the other slice, which is as long as it is: the next
slice of the same piece is half a slice away whatever the slices' length,
and fire also comes down a rafter, slowly.

### The model's origin

Every body was made at the world's origin and the pieces kept in world
coordinates, so a building 2 km out had its bodies turning about a point
2 km from their shapes: single precision gives a quarter of a millimeter
there, at every step, and rubble never slept. `wreck_model_set_origin`
puts the building's frame at or near the building: bodies are made
there, `piece->local` and `link->local_point` are kept from there. All
that goes into the model and comes out of it stays in world coordinates.
Only a place, not a turn: the support pass takes down as the frame's -y.

### Where a blast ends

A blast's push fell off with the distance and never ended: every loose
thing on the map got its nudge. `blast_least_push` (20 N s a square
meter): where the blast would give less it gives nothing, fading from
twice that, so nothing nearer changes. With the falloff at 1 a blast of
strength S ends S / blast_least_push meters away.

### A collapse's support passes (Radu's plastered longhouse)

Under twenty heavy rocks the house's support pass gave up at 4000 rounds
ten times in 179, 88000 rounds in all. What held it: rafters 5.4 m long
left on one or two nails, which turn almost freely (their place in the
solution a thousand times the others'), not mortar on hair contacts.
What was left unbalanced was 0.03 to 1.5 % of the load, in those pieces.

- The solver began again at every step, from where it had got to but
  without its directions, which for such a system is most of the cost.
  It now goes on: what was unbalanced and the direction are kept for the
  model (four models at once) and taken up if what is unbalanced at the
  next step is still the same. 32000 rounds, no pass given up.
- `support_tolerance`, 0.001 instead of 0.0001: 19000 rounds, the house
  comes down much the same. (0.01: 15000.)
- When a group split, its body was destroyed and one made for every
  part, with all their shapes: for a wall that loses a board, the whole
  wall again. The largest part on the same footing now keeps the body;
  the shapes of the pieces that left are taken off it and those of cut
  pieces made anew. Regrouping in that collapse: 116 ms in all before,
  20 ms after.
- The solver divided what is unbalanced by how stiffly each unknown is
  held alone; it now divides by each piece's six unknowns together (a 6
  by 6 block a piece, inverted once a solving), which is what a long
  piece swinging on one nail needs. Every pass of that collapse solved
  both ways from the same start: 41000 rounds by the diagonal, 29600 by
  the blocks (the worst pass 1198 and 856). Less than hoped: the pieces
  that swing hang from pieces that swing.
- What is left is how many passes there are: one for every link that
  breaks, each of the whole building. `support_seconds` (0.1): a pass
  does not begin sooner than that after the one before began, and takes
  all that broke meanwhile. That collapse: 30300 rounds in 342 steps
  with a pass, then 20600 in 185. (0.25: 10500 in 77.)
- The kept body again: a part that stood and is loose now (its last
  hold on the ground broke) keeps the body too, made one that moves, in
  place of all its shapes being made anew. And Box3D takes one shape
  off a body some twenty times more slowly than it destroys them with
  their body (14 microseconds a shape here, more with many contacts on
  the body): past one shape in eight leaving, the body is destroyed and
  made anew after all. The slowest regrouping: 3.3 ms, then 1.9.

### The support pass on a thread

With `support_threaded` a support pass is not solved in the step. The
building is laid out as for a pass (the standing pieces, the links as
the solver has them, the loads, where to start from) and a copy of that
given to one thread that all models share; the copy has nothing of the
model in it, so the model goes on being broken and regrouped meanwhile,
or is destroyed. At a later step the answer is found ready and judged as
a pass is, of the building as it was when the solving began: pieces cut
since, crushed or no longer standing count as not solved for, and their
links are left out; if anything changed, the next pass is due anyway
(`support_seconds` after this one began). For this the solver was made
to work on a system handed to it (`solver_system_t`) and the pass split
into laying out, solving and judging; with the setting off the bench's
scenes come out the same to the pixel as before. With it on, what breaks
when depends on when the thread is done: the bench keeps it off.

## Steps

1. The soft renderer and its test scene. **Done.**
2. Box3D alone: a pile of boxes and logs falling, seen through it.
   **Done** (what it found is above).
3. The graph: pieces, links, islands, groups splitting, with the
   simplest damage (a ball, a blast). **Done** (what it found is above).
4. The support pass, with its three test cases. **Done** (above).
5. Bending and cutting of long pieces, piece hit points. **Done** (above).
6. The notched corner link and explosions. **Done** (above).

Radu tests each step himself before the next is started.

## Nails between thick pieces

Every nailed link bore the same whatever it joined: 1000 N pulled, over
2 cm, some 20 J to break. A frame's joints, beam to beam, then broke as a
board's nails do, and a small blast under a floor took dozens of them.

A nailed link's pull, slide and cantilever are now its numbers times
`thickness / reference_thickness`, no less than once and no more than
`most` times (`[nails] reference_thickness = 0.03`, `most = 6`), where
the thickness is the thinner piece's: the least of a piece's three sizes
(a log's: its diameter), the lesser of the two pieces'. Its give grows by
the square root of that: a joint through thick wood comes apart over
more than a board's nails do, but not six times more; the work to break
it is then that to the power 1.5. All of it in `link_limits`, so the
support pass, the shocks and the blasts see the same link. `most = 1`:
as before, to the bit (the bench's checksums are the old ones).

In the bench's house, ten frames after a blast inside it: of strength 40,
2 links hurt and none broken where 51 were hurt; of 80, 2 broken where
21 were. Of 150, more break than before (107 for 84): the frame holding,
the boards on it take what it does not give way to.

## Long joints

The builder gives two touching pieces one link, in the middle of where
they meet, and a piece on the ground one link under its middle. For a
short joint that is the truth; for a 10 m log lying on the log under it,
or a sill on the floor, it made a beam held at one point: the support
pass sent the whole wall above through that point, the log read as bent,
and the corner joints broke with nothing moving.

As the model is finished (`spread_links`), a link whose contact
rectangle is long is spread into one link every `link_span` meters
(1.0; 0: off) along the rectangle's longer side, evenly from end to end
of the overlap. Each of them has its own slice of the rectangle
(`slice_axis`, `slice_half_width`), so:

- what bears by area (mortar, the ground, crushing) sums to what the one
  link had, only spread along the joint;
- what bears by the link (nails, notches) grows with the joint's length:
  a 6 m board nailed along a beam holds six times a 1 m one.

Pieces that meet askew (rafters at the ridge, a rafter over the gable's
logs) have a contact rectangle far longer than where they touch: it is
the overlap of what they reach, not of what they are. The links are
spread only along as much of the line through the given link as is in
both pieces (`clip_to_piece`); without that they were put in the air
beside the pieces, and a cut left the wrong half hanging from them.

Grown wood's links (fiber, knot) are left alone: they join end to end.
The links added come after all the links given, so the builder's link
indices stay what they were.
