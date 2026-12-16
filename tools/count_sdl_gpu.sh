#!/bin/sh
# How many calls to SDL_GPU are left outside the GPU layer (engine/gpu.c),
# by file: the count that goes to 0 as the renderers are moved onto gpu.h
# (docs/claude/05_vulkan_plan.md). From the repository's top:
#   tools/count_sdl_gpu.sh            the engine
#   tools/count_sdl_gpu.sh tools      another directory
directory=${1:-engine}
grep -rcE 'SDL_[A-Za-z]*GPU[A-Za-z]*\(' --include='*.c' --include='*.h' "$directory" | grep -v ':0$' | grep -v '^engine/gpu\.c:' | sort -t: -k2 -nr \
	| awk -F: '{ total += $2; printf "%5d  %s\n", $2, $1 } END { printf "%5d  calls left in %d files\n", total, NR }'
