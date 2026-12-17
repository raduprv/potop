#!/bin/sh
# Builds and runs the GPU layer's own tests (group_test.c, draw_test.c,
# compute_test.c),
# without the engine: gpu.c and the two files it needs, the tests' shaders
# compiled into a scratch directory. Headless: under xvfb-run when there is
# no display, on the software Vulkan (lavapipe) unless VK_ICD_FILENAMES
# says otherwise. From the repository's top: tests/gpu/run.sh
set -e
top=$(cd "$(dirname "$0")/../.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir -p "$scratch/data/shaders/spirv"
glslang=${GLSLANG:-glslangValidator}
: "${VK_ICD_FILENAMES:=/usr/share/vulkan/icd.d/lvp_icd.json}"
export VK_ICD_FILENAMES
status=0
for name in group_test draw_test compute_test
do
	if [ -f "$top/tests/gpu/$name.comp" ]
	then
		"$glslang" -V --quiet -DCOMPUTE_SHADER -I"$top/data/shaders" -o "$scratch/data/shaders/spirv/$name.comp.spv" "$top/tests/gpu/$name.comp"
	else
		"$glslang" -V --quiet -DVERTEX_SHADER -I"$top/data/shaders" -o "$scratch/data/shaders/spirv/$name.vert.spv" "$top/tests/gpu/$name.vert"
		"$glslang" -V --quiet -DFRAGMENT_SHADER -I"$top/data/shaders" -o "$scratch/data/shaders/spirv/$name.frag.spv" "$top/tests/gpu/$name.frag"
	fi
	${CC:-cc} -std=c11 -Wall -O1 -fopenmp -I"$top/engine" -I"$top/third_party" $(pkg-config --cflags sdl3) -o "$scratch/$name" \
		"$top/tests/gpu/$name.c" "$top/engine/gpu.c" "$top/engine/file_io.c" "$top/engine/profile.c" $(pkg-config --libs sdl3) -lm
	echo "== $name"
	if [ -z "$DISPLAY" ] && [ -z "$WAYLAND_DISPLAY" ] && command -v xvfb-run >/dev/null 2>&1
	then
		(cd "$scratch" && xvfb-run -a "./$name") || status=1
	else
		(cd "$scratch" && "./$name") || status=1
	fi
done
exit $status
