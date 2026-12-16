#!/bin/sh
# Builds and runs the GPU layer's own tests (group_test.c), without the
# engine: gpu.c and the two files it needs, the tests' shaders compiled into
# a scratch directory. Headless: under xvfb-run when there is no display,
# on the software Vulkan (lavapipe) unless VK_ICD_FILENAMES says otherwise.
# From the repository's top: tests/gpu/run.sh
set -e
top=$(cd "$(dirname "$0")/../.." && pwd)
scratch=$(mktemp -d)
trap 'rm -rf "$scratch"' EXIT
mkdir -p "$scratch/data/shaders/spirv"
glslang=${GLSLANG:-glslangValidator}
"$glslang" -V --quiet -DVERTEX_SHADER -I"$top/data/shaders" -o "$scratch/data/shaders/spirv/group_test.vert.spv" "$top/tests/gpu/group_test.vert"
"$glslang" -V --quiet -DFRAGMENT_SHADER -I"$top/data/shaders" -o "$scratch/data/shaders/spirv/group_test.frag.spv" "$top/tests/gpu/group_test.frag"
${CC:-cc} -std=c11 -Wall -O1 -fopenmp -I"$top/engine" -I"$top/third_party" $(pkg-config --cflags sdl3) -o "$scratch/group_test" \
	"$top/tests/gpu/group_test.c" "$top/engine/gpu.c" "$top/engine/file_io.c" "$top/engine/profile.c" $(pkg-config --libs sdl3) -lm
: "${VK_ICD_FILENAMES:=/usr/share/vulkan/icd.d/lvp_icd.json}"
export VK_ICD_FILENAMES
cd "$scratch"
if [ -z "$DISPLAY" ] && [ -z "$WAYLAND_DISPLAY" ] && command -v xvfb-run >/dev/null 2>&1
then
	xvfb-run -a ./group_test
else
	./group_test
fi
