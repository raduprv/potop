#!/bin/sh
# Builds and runs the GPU layer's own tests (group_test.c, draw_test.c,
# compute_test.c, target_test.c, window_test.c, table_test.c, rays_test.c),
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
# GPU_BACKEND=vulkan: on the engine's own backend (engine/gpu_vulkan.c);
# POTOP_GPU_DEBUG=1 beside it: under Vulkan's validation layer (and with
# VK_LAYER_ENABLES=VK_VALIDATION_FEATURE_ENABLE_SYNCHRONIZATION_VALIDATION_EXT
# its check of every wait between a write and what reads it)
backend_flags=""
backend_libraries=""
if [ "$GPU_BACKEND" = "vulkan" ]
then
	backend_flags="-DGPU_BACKEND_VULKAN"
	backend_libraries="-lvulkan"
fi
status=0
for name in group_test draw_test compute_test target_test window_test table_test rays_test
do
	for kind in vert frag comp
	do
		if [ -f "$top/tests/gpu/$name.$kind" ]
		then
			define=$(echo "$kind" | sed 's/vert/VERTEX/; s/frag/FRAGMENT/; s/comp/COMPUTE/')
			"$glslang" -V --quiet "-D${define}_SHADER" -I"$top/data/shaders" -o "$scratch/data/shaders/spirv/$name.$kind.spv" "$top/tests/gpu/$name.$kind"
		fi
	done
	${CC:-cc} -std=c11 -Wall -O1 -fopenmp $backend_flags -I"$top/engine" -I"$top/third_party" $(pkg-config --cflags sdl3) -o "$scratch/$name" \
		"$top/tests/gpu/$name.c" "$top/engine/gpu.c" "$top/engine/gpu_vulkan.c" "$top/engine/file_io.c" "$top/engine/profile.c" \
		$(pkg-config --libs sdl3) $backend_libraries -lm
	echo "== $name"
	if [ -z "$DISPLAY" ] && [ -z "$WAYLAND_DISPLAY" ] && command -v xvfb-run >/dev/null 2>&1
	then
		(cd "$scratch" && xvfb-run -a "./$name") || status=1
	else
		(cd "$scratch" && "./$name") || status=1
	fi
done
exit $status
