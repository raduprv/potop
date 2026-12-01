# side_projects/common

Code the side projects share (WreckingBall, the damage sandbox), kept out
of the engine on purpose. The game links some of it too (the Makefile's
COMMON_SOURCES): the .wreck reader, plaster, roof tiles, fragments.

- `shallow_water.c/h`: water on a heightmap ("virtual pipes", no
  erosion): pour, flood, step, and sample depth / surface / flow at a
  point. Plain C11 and the C library; no SDL, no GPU (the damage bench's
  headless damage_shot builds without SDL).
- `wreck_file.c/h`: .wreck files (the form is in the header) read into a
  wreck model, turned and moved into place; the names of the materials
  and link types the files use. Plain C11 and the C library, on
  engine/wreck.h. WreckingBall reads its buildings with it (and writes
  its constructions with the same names).
- `fragments.c/h`: what breaks off a building and lies about (shards of
  its pieces, plaster, roof tiles), only to be seen: a pool kept apart
  from everything else, each flying, sliding off slopes, lying a while and
  sinking away; the shapes they are drawn with (fragment_shape_mesh), so
  every renderer draws the same ones. What is under them is asked of a
  host (ground height, a ray down). Plain C11, on Box3D and engine/wreck.h.
- `plaster.c/h`: plaster panels over a building's frame, in small bits
  each held by the piece behind it, falling to fragments when hit, blasted,
  cracked, burnt or left on nothing.
- `roof_tiles.c/h`: beaver tail tiles over a roof's slopes, held by what is
  behind them; knocked loose, bodies in the physics till they lie still on
  the ground.
