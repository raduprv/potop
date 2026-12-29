# WreckingBall: build things out of pieces and knock them down, on the
# engine's destruction model (engine/wreck.c) with a renderer of its own
# on SDL_GPU. Built on its own: only engine/wreck.c and Box3D come from
# the rest of the repository, and side_projects/common (the water, the
# .wreck reader, plaster, roof tiles and the fragments they leave).
#
#   make             the program and its shaders
#   ./wrecking_ball  (see wb_main.c for its options)
#
# SDL3 is found through pkg-config, glslangValidator for the shaders.

CC ?= gcc
PKG_CONFIG ?= pkg-config
GLSLANG ?= glslangValidator

THIRD_PARTY = ../../third_party
ENGINE = ../../engine
SDL_CFLAGS := $(shell $(PKG_CONFIG) --cflags sdl3 2>/dev/null)
SDL_LIBS := $(shell $(PKG_CONFIG) --libs sdl3 2>/dev/null)
SDL_LIBRARY_DIRECTORY := $(shell $(PKG_CONFIG) --variable=libdir sdl3 2>/dev/null)
# The CPU it is built for and FMA allowed, as in the game's Makefile (see
# there); for older x86-64 CPUs: make ARCH_FLAGS=
ifneq ($(findstring x86_64,$(shell $(CC) -dumpmachine)),)
	ARCH_FLAGS ?= -march=x86-64-v3
endif
CFLAGS += $(ARCH_FLAGS) -ffp-contract=fast
CFLAGS += -std=c11 -Wall -Wextra -O2 -g -I$(THIRD_PARTY) -I$(THIRD_PARTY)/box3d/include -I$(ENGINE) -I$(COMMON) $(SDL_CFLAGS)

SOURCES = wb_main.c wb_world.c wb_render.c wb_math.c wb_ini.c wb_effects.c wb_ui.c wb_particles.c wb_tree.c wb_nuklear.c wb_settings.c wb_build.c wb_module.c wb_debris.c wb_plaster.c wb_tiles.c wb_diagnostics.c wb_shell.c wb_tile_rows.c wb_atlas.c wb_play.c wb_files.c
COMMON = ../common
COMMON_SOURCES = shallow_water.c wreck_file.c wreck_skin.c fragments.c plaster.c roof_tiles.c system_monitor.c
OBJECTS = $(SOURCES:%.c=build/%.o) $(COMMON_SOURCES:%.c=build/common/%.o) build/wb_stb.o build/wreck.o build/wreck_mesh.o build/nuklear.o
HEADERS = $(wildcard *.h) $(wildcard $(COMMON)/*.h) $(ENGINE)/wreck.h $(ENGINE)/wreck_mesh.h $(ENGINE)/object_format.h
BOX3D_SOURCES = $(wildcard $(THIRD_PARTY)/box3d/src/*.c)
BOX3D_OBJECTS = $(BOX3D_SOURCES:$(THIRD_PARTY)/box3d/src/%.c=build/box3d/%.o)
SHADERS = solid.vert solid.frag plaster.vert plaster.frag shadow.vert shadow.frag skin.vert skin.frag skin_shadow.vert skin_shadow.frag water.vert water.frag fire.frag smoke.frag post.vert post.frag ui.vert ui.frag particle.vert particle_glow.frag particle_smoke.frag
SHADER_BINARIES = $(SHADERS:%=build/shaders/%.spv)

all: wrecking_ball $(SHADER_BINARIES)

wrecking_ball: $(OBJECTS) $(BOX3D_OBJECTS)
	$(CC) -Wl,-rpath,$(SDL_LIBRARY_DIRECTORY) -o $@ $^ $(SDL_LIBS) -lm -lpthread

build/%.o: %.c $(HEADERS)
	@mkdir -p build
	$(CC) $(CFLAGS) -c -o $@ $<

build/wb_stb.o: wb_stb.c
	@mkdir -p build
	$(CC) $(CFLAGS) -w -c -o $@ $<

build/common/%.o: $(COMMON)/%.c $(HEADERS)
	@mkdir -p build/common
	$(CC) $(CFLAGS) -c -o $@ $<

# Nuklear's implementation (with the engine's settings, ui_nuklear.h); its
# warnings are not ours to fix
build/nuklear.o: $(ENGINE)/nuklear_implementation.c $(ENGINE)/ui_nuklear.h
	@mkdir -p build
	$(CC) $(CFLAGS) -w -c -o $@ $<

build/wreck.o: $(ENGINE)/wreck.c $(ENGINE)/wreck.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c -o $@ $<

# A piece's mesh as the game draws it (its shells: wb_shell.c)
build/wreck_mesh.o: $(ENGINE)/wreck_mesh.c $(ENGINE)/wreck_mesh.h $(ENGINE)/wreck.h
	@mkdir -p build
	$(CC) $(CFLAGS) -c -o $@ $<

# Box3D wants C17; its warnings are not ours to fix
build/box3d/%.o: $(THIRD_PARTY)/box3d/src/%.c
	@mkdir -p build/box3d
	$(CC) -std=c17 -w -O2 -g -I$(THIRD_PARTY)/box3d/include -I$(THIRD_PARTY)/box3d/src -c -o $@ $<

build/shaders/%.spv: shaders/% $(wildcard shaders/*.glsl)
	@mkdir -p build/shaders
	$(GLSLANG) -V --quiet -Ishaders -o $@ $<

clean:
	rm -rf build wrecking_ball

.PHONY: all clean
