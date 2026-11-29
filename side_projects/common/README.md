# side_projects/common

Code the side projects share (WreckingBall, the damage sandbox), kept out
of the engine on purpose.

- `shallow_water.c/h`: water on a heightmap ("virtual pipes", no
  erosion): pour, flood, step, and sample depth / surface / flow at a
  point. Plain C11 and the C library; no SDL, no GPU (the damage bench's
  headless damage_shot builds without SDL).
- `wreck_file.c/h`: .wreck files (the form is in the header) read into a
  wreck model, turned and moved into place; the names of the materials
  and link types the files use. Plain C11 and the C library, on
  engine/wreck.h. WreckingBall reads its buildings with it (and writes
  its constructions with the same names).
