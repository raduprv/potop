#!/bin/sh
# The CPU views, from the project's directory, after make: into build/views/
#   sh docs/claude/night_tools/views/build.sh
here=docs/claude/night_tools/views
mkdir -p build/views
for name in plant_view prop_view terrain_view
do
	${CC:-cc} -O3 -w -fopenmp -Iengine -Ithird_party $here/$name.c -o build/views/$name -lm || exit 1
done
# (the game's library: what it does not use of it stays unresolved)
${CC:-cc} -O2 -w -march=x86-64-v3 -fopenmp -Iengine -Ithird_party -Ithird_party/box3d/include $(pkg-config --cflags sdl3) $here/floor_view.c build/libpotop.a \
	-Wl,--unresolved-symbols=ignore-all,-z,muldefs -o build/views/floor_view $(pkg-config --libs sdl3) -lm
