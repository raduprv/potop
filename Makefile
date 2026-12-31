# Potop - build for desktop Linux (and other Unix-likes with pkg-config).
#
#   make              optimized build with debug info
#   make DEBUG=1      no optimization, address/undefined sanitizers
#   make OPENMP=0     without OpenMP (terrain generation runs single threaded)
#   make PROFILE=1    the optimized build, with frame pointers kept: perf's
#                     call chains whole without --call-graph dwarf. After a
#                     make clean (the objects are the same files)
#   make profile      the running game recorded with perf for
#                     PROFILE_SECONDS (30), then where its time went, the
#                     first PROFILE_LINES (120) lines; the record is
#                     build/perf.data (perf report -i build/perf.data to
#                     walk it). Start the game first, load the map, then
#                     run this from another terminal. perf may need
#                     sudo sysctl kernel.perf_event_paranoid=1
#   make tools        the desktop tools (tools/potop_convert: actors to .pact, glTF to .pact or .e3d)
#
# SDL3 is found through pkg-config. For a locally installed SDL3, set the
# variable in the environment (not as a make argument, which $(shell) would
# not see):
#   PKG_CONFIG_PATH=/path/to/sdl3/lib/pkgconfig make
# The SDL library directory is baked into the executable (rpath), so it runs
# without LD_LIBRARY_PATH.

CC ?= cc
PKG_CONFIG ?= pkg-config
OPENMP ?= 1
DEBUG ?= 0
PROFILE ?= 0
PROFILE_SECONDS ?= 30
PROFILE_LINES ?= 120

# The engine is a library (build/libpotop.a, engine/); the game (game/:
# potop) and the editor (editor/: potop_editor) link it
TARGET = potop
EDITOR = potop_editor
ENGINE_LIBRARY = build/libpotop.a
ENGINE_SOURCES = $(wildcard engine/*.c)
EDITOR_SOURCES = $(wildcard editor/*.c)
# The game (through potop.h alone)
GAME_SOURCES = $(wildcard game/*.c)
# Box3D (physics), third party C17, built with its own flags below
BOX3D_SOURCES = $(wildcard third_party/box3d/src/*.c)
# The side projects' shared code the engine uses too (side_projects/common:
# reading .wreck files, a building's plaster and tiles)
COMMON_SOURCES = side_projects/common/system_monitor.c side_projects/common/wreck_file.c side_projects/common/wreck_skin.c side_projects/common/fragments.c side_projects/common/plaster.c side_projects/common/roof_tiles.c
ENGINE_OBJECTS = $(ENGINE_SOURCES:engine/%.c=build/%.o) $(BOX3D_SOURCES:third_party/box3d/src/%.c=build/box3d/%.o) build/bc7enc.o \
	$(COMMON_SOURCES:side_projects/common/%.c=build/common/%.o)
EDITOR_OBJECTS = $(EDITOR_SOURCES:editor/%.c=build/editor/%.o)
GAME_OBJECTS = $(GAME_SOURCES:game/%.c=build/game/%.o)
DEPENDENCIES = $(ENGINE_OBJECTS:.o=.d) $(EDITOR_OBJECTS:.o=.d) $(GAME_OBJECTS:.o=.d)

SDL_CFLAGS := $(shell $(PKG_CONFIG) --cflags sdl3 2>/dev/null)
SDL_LIBS := $(shell $(PKG_CONFIG) --libs sdl3 2>/dev/null)
SDL_LIBRARY_DIRECTORY := $(shell $(PKG_CONFIG) --variable=libdir sdl3 2>/dev/null)

ifeq ($(filter clean profile,$(MAKECMDGOALS)),)
ifeq ($(SDL_LIBS),)
$(error SDL3 not found by pkg-config; see README.md, "Building")
endif
# (nothing older has been tried with the engine for long)
ifneq ($(shell $(PKG_CONFIG) --atleast-version=3.2.30 sdl3 && echo ok),ok)
$(error SDL3 $(shell $(PKG_CONFIG) --modversion sdl3) is too old: 3.2.30 or newer is needed (3.4 recommended); see README.md, "Building")
endif
endif

CFLAGS += -std=c11 -Wall -Wextra -Wno-unused-parameter -g -MMD -MP

# The graphics card is spoken to by the engine's own Vulkan backend
# (engine/gpu_vulkan.c): it needs the Vulkan headers and loader, the
# libvulkan-dev package. (GPU_BACKEND, which once chose between it and
# SDL_GPU, is not looked at any more)
VULKAN_LIBS ?= -lvulkan
CFLAGS += -Iengine -Iside_projects/common -Ithird_party -Ithird_party/box3d/include $(SDL_CFLAGS)
LDLIBS += $(SDL_LIBS) $(VULKAN_LIBS) -lm -lpthread
LDFLAGS += -Wl,-rpath,$(SDL_LIBRARY_DIRECTORY)

# x86-64 CPUs since 2012 convert 16 bit floats in hardware (F16C); with it
# the water fluxes are stored at half size. Other targets fall back to 32 bit.
ifneq ($(findstring x86_64,$(shell $(CC) -dumpmachine)),)
	CFLAGS += -mf16c
endif

# What CPU the game is built for. On x86-64: one with AVX2 and FMA (level
# 3 of the x86-64 levels: Intel since 2013, AMD since 2017, not the cheap
# Pentiums, Celerons and Atoms without AVX), so that the compiler may use
# them in the loops it makes vector code of; without, it has SSE2 alone.
# For older ones: make ARCH_FLAGS= (or -march=x86-64-v2). Other targets
# (arm64 has NEON and FMA from the start) need nothing.
ifneq ($(findstring x86_64,$(shell $(CC) -dumpmachine)),)
	ARCH_FLAGS ?= -march=x86-64-v3
endif
CFLAGS += $(ARCH_FLAGS)

ifeq ($(DEBUG),1)
	CFLAGS += -O0 -fsanitize=address,undefined
	LDFLAGS += -fsanitize=address,undefined
else
	# -fno-trapping-math changes no result: it only lets the compiler compute
	# both sides of a choice, which the water's vector loops need
	# -ffp-contract=fast: a multiply and an add may be made one operation
	# (FMA, on x86-64 and arm64 alike), which -std=c11 otherwise forbids.
	# Results differ in their last digits.
	CFLAGS += -O3 -fno-trapping-math -ffp-contract=fast
endif

# For perf: every function keeps its frame pointer (the call chain is read
# from them, cheaply and whole), and a call at a function's end stays a
# call (its caller stays in the chain). A percent or two slower. With the
# debug information (-g: no slower, a larger file), so perf annotate tells
# the source's lines and the functions inlined into the one asked:
#   perf annotate -i build/perf.data --stdio -l cull_pass | head -60
ifeq ($(PROFILE),1)
	CFLAGS += -g -fno-omit-frame-pointer -mno-omit-leaf-frame-pointer -fno-optimize-sibling-calls
endif

ifeq ($(OPENMP),1)
	CFLAGS += -fopenmp
	LDFLAGS += -fopenmp
else
	CFLAGS += -Wno-unknown-pragmas
endif

# Shaders: GLSL in data/shaders, compiled to SPIR-V in data/shaders/spirv
# (kept in the repository, so building the game needs no shader compiler;
# changing a shader needs glslangValidator, from glslang)
GLSLANG ?= glslangValidator
# More for the shaders' compiler. The shader profile (the console's
# gpu_profile and shader_skip) is compiled in only with -DSHADER_PROFILE:
#   make -B shaders SHADER_DEFINES=-DSHADER_PROFILE
# (and "make -B shaders" for the plain ones again: without it the shaders
# test nothing, scene.glsl's shader_part_off)
SHADER_DEFINES ?=
SHADER_SOURCES = $(wildcard data/shaders/*.vert data/shaders/*.frag data/shaders/*.comp)
SHADER_INCLUDES = $(wildcard data/shaders/*.glsl)
SHADER_BINARIES = $(SHADER_SOURCES:data/shaders/%=data/shaders/spirv/%.spv)
HAVE_GLSLANG := $(shell command -v $(GLSLANG) 2>/dev/null)

ifneq ($(HAVE_GLSLANG),)
all: shaders
endif
all: $(TARGET) $(EDITOR)

# The compute shaders with subgroup variants (Vulkan 1.1: SPIR-V 1.3)
SUBGROUP_SHADERS = grass.comp objects_cull.comp
SUBGROUP_BINARIES = $(SUBGROUP_SHADERS:%=data/shaders/spirv/%.subgroups.spv)

# The objects' fragment shaders a second time, reading their materials'
# textures from the texture table (common.glsl, MATERIAL_TABLE): what the
# game draws the objects with (the plain ones draw the actors, the wrecks'
# pieces and the tools' previews)
TABLE_SHADERS = object.frag object_shadow.frag plant_leaves.frag plant_bark.frag plant_leaves_lit.frag plant_far.frag plant_depth.frag prop.frag prop_shell.frag building.frag rock.frag \
	prop_packed.vert object_packed.vert plant_packed.vert plant_far_packed.vert building_packed.vert \
	object_shadow_packed.vert plant_shadow_packed.vert prop_shell_packed.vert
TABLE_BINARIES = $(TABLE_SHADERS:%=data/shaders/spirv/%.table.spv)

# (the ambient occlusion by rays: a trial, where the card has ray query)
RAYS_BINARIES = data/shaders/spirv/ambient_occlusion.frag.rays.spv
# (and from the depth's small copy: ambient_occlusion.h)
COPY_BINARIES = data/shaders/spirv/ambient_occlusion.frag.copy.spv

# (the terrain's a second time, reading the fine window of the sky's light
# out of the texture table: sky_window.h)
WINDOW_SHADERS = terrain.frag
WINDOW_BINARIES = $(WINDOW_SHADERS:%=data/shaders/spirv/%.window.spv)
SHADOWS_SHADERS = terrain.frag grass.frag scatter_stones.frag
SHADOWS_TABLE_SHADERS = object.frag prop.frag building.frag rock.frag plant_leaves.frag plant_bark.frag plant_leaves_lit.frag plant_far.frag
# (and the ones drawn without the table, the actors' and the wrecks' pieces': lights.h's lights_load_lit_shader)
LIGHT_SHADERS = object.frag plant.frag
SHADOWS_BINARIES = $(SHADOWS_SHADERS:%=data/shaders/spirv/%.shadows.spv) $(SHADOWS_TABLE_SHADERS:%=data/shaders/spirv/%.table.shadows.spv) \
	$(LIGHT_SHADERS:%=data/shaders/spirv/%.light.spv) data/shaders/spirv/object.frag.fur.light.spv

# (the objects' once more for the actors' fur: actor_fur.h)
FUR_BINARIES = data/shaders/spirv/object.frag.fur.spv

shaders: $(SHADER_BINARIES) $(SUBGROUP_BINARIES) $(TABLE_BINARIES) $(RAYS_BINARIES) $(COPY_BINARIES) $(WINDOW_BINARIES) $(SHADOWS_BINARIES) $(FUR_BINARIES)

data/shaders/spirv/%.frag.fur.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DFUR $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.window.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DSKY_WINDOW $(SHADER_DEFINES) -Idata/shaders -o $@ $<

# (the lit shaders whose local lights cast shadows by rays: lights.glsl)
data/shaders/spirv/%.frag.shadows.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DSKY_WINDOW -DLIGHT_SHADOWS $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.table.shadows.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DMATERIAL_TABLE -DSKY_WINDOW -DLIGHT_SHADOWS $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.light.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DLIGHT_SHADOWS $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.fur.light.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DFUR -DLIGHT_SHADOWS $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.rays.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DOCCLUSION_RAYS $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.copy.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DOCCLUSION_COPY $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.vert.table.spv: data/shaders/%.vert $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DVERTEX_SHADER -DMATERIAL_TABLE -DSKY_WINDOW $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.table.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER -DMATERIAL_TABLE -DSKY_WINDOW $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.vert.spv: data/shaders/%.vert $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DVERTEX_SHADER $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.frag.spv: data/shaders/%.frag $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DFRAGMENT_SHADER $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.comp.spv: data/shaders/%.comp $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet -DCOMPUTE_SHADER $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv/%.comp.subgroups.spv: data/shaders/%.comp $(SHADER_INCLUDES) | data/shaders/spirv
	$(GLSLANG) -V --quiet --target-env vulkan1.1 -DCOMPUTE_SHADER -DSUBGROUPS $(SHADER_DEFINES) -Idata/shaders -o $@ $<

data/shaders/spirv:
	mkdir -p data/shaders/spirv

# (the BC7 encoder: the texture cache, engine/texture_cache.c)
$(ENGINE_LIBRARY): $(ENGINE_OBJECTS)
	rm -f $@
	$(AR) rcs $@ $^

$(TARGET): $(GAME_OBJECTS) $(ENGINE_LIBRARY)
	$(CC) $(LDFLAGS) -o $@ $(GAME_OBJECTS) $(ENGINE_LIBRARY) $(LDLIBS)

$(EDITOR): $(EDITOR_OBJECTS) $(ENGINE_LIBRARY)
	$(CC) $(LDFLAGS) -o $@ $(EDITOR_OBJECTS) $(ENGINE_LIBRARY) $(LDLIBS)

build/%.o: engine/%.c | build
	$(CC) $(CFLAGS) -c -o $@ $<

build/editor/%.o: editor/%.c | build
	@mkdir -p build/editor
	$(CC) $(CFLAGS) -c -o $@ $<

build/game/%.o: game/%.c | build
	@mkdir -p build/game
	$(CC) $(CFLAGS) -c -o $@ $<

build/common/%.o: side_projects/common/%.c | build
	@mkdir -p build/common
	$(CC) $(CFLAGS) -c -o $@ $<

# Box3D wants C17; its warnings are not ours to fix
# Box3D checks itself as it goes (about a thousand assertions, one in every
# call that takes a body) unless built with NDEBUG. make BOX3D_ASSERTS=0
# (after a make clean): without them, faster; a mistake in what it is asked
# then goes on unseen instead of stopping the game where it was made
BOX3D_ASSERTS ?= 1
ifeq ($(BOX3D_ASSERTS),0)
	BOX3D_FLAGS = -DNDEBUG
endif
# (core.c as ever: it holds b3InternalAssert, which Box3D's headers still
# call from what includes them, the game and the tools, built without NDEBUG)
build/box3d/core.o: BOX3D_FLAGS =

build/box3d/%.o: third_party/box3d/src/%.c | build
	@mkdir -p build/box3d
	$(CC) $(filter-out -std=c11 -fopenmp,$(CFLAGS)) $(BOX3D_FLAGS) -std=c17 -w -Ithird_party/box3d/src -c -o $@ $<

# Third party code is not ours to clean up warnings in
build/stb_implementation.o: CFLAGS += -w
build/nuklear_implementation.o: CFLAGS += -w
build/miniz_implementation.o: CFLAGS += -w

# Desktop tools: not part of the game, never shipped with it
TOOLS = tools/potop_convert tools/potop_plant tools/plant_editor tools/potop_prop tools/prop_editor tools/house_editor tools/cloud_bake tools/potop_texture \
	tools/potop_house tools/house_view tools/potop_module tools/potop_twig tools/potop_moon tools/wreck_export tools/potop_rock tools/potop_animal tools/actor_stage tools/potop_atlas tools/make_assets

tools: $(TOOLS)

# Every asset made from its sources, those that are missing (see the top of
# tools/make_assets.c; its options: make assets ASSETS="--list")
ASSET_TOOLS = tools/make_assets tools/potop_texture tools/potop_twig tools/potop_moon tools/potop_animal tools/potop_rock tools/potop_prop tools/potop_plant tools/potop_atlas tools/potop_house
.PHONY: assets
assets: $(ASSET_TOOLS)
	$(MAKE) -C side_projects/wrecking_ball wrecking_ball
	tools/make_assets $(ASSETS)

tools/make_assets: tools/make_assets.c tools/asset_lists.h tools/tool_files.h
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/make_assets.c $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS)

tools/potop_convert: tools/potop_convert.c tools/convert_gltf.c tools/convert_gltf.h engine/dds.c engine/actor_format.h build/miniz_implementation.o \
		build/stb_implementation.o build/cgltf_implementation.o
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/potop_convert.c tools/convert_gltf.c engine/dds.c \
		build/miniz_implementation.o build/stb_implementation.o build/cgltf_implementation.o $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) -lm

# The plant grower: straight into .pobj, with the shared atlases
PICTURE_ATLAS = tools/picture_atlas.c tools/picture_atlas.h engine/plant_atlas_file.h

tools/potop_plant: tools/potop_plant.c $(PICTURE_ATLAS) tools/plant_grow.c tools/plant_grow.h tools/tool_files.h tools/mesh_simplify.c tools/mesh_simplify.h engine/object_format.h engine/plant_atlas_file.h \
		build/stb_implementation.o build/bc7enc.o
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/potop_plant.c tools/plant_grow.c tools/picture_atlas.c tools/mesh_simplify.c \
		build/stb_implementation.o build/bc7enc.o $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) -lm -lpthread

# The pictures' atlas put together from its list
tools/potop_atlas: tools/potop_atlas.c $(PICTURE_ATLAS) tools/tool_files.h build/stb_implementation.o build/bc7enc.o
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/potop_atlas.c tools/picture_atlas.c \
		build/stb_implementation.o build/bc7enc.o $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) -lm -lpthread

# The prop maker (rocks, walls, fences): straight into .pobj
tools/potop_prop: tools/potop_prop.c tools/prop_grow.c tools/prop_grow.h tools/tool_files.h tools/prop_sheet.c tools/prop_sheet.h engine/object_format.h \
		build/stb_implementation.o
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/potop_prop.c tools/prop_grow.c tools/prop_sheet.c \
		build/stb_implementation.o $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) -lm

# The rockator (tors, big rock formations, by a plan): straight into .pobj
# (with OpenMP, unlike the others: its grid has a hundred million cells)
tools/potop_rock: tools/potop_rock.c tools/rock_grow.c tools/rock_grow.h tools/rock_fin.c tools/rock_fin.h tools/rock_crag.c tools/rock_crag.h tools/rock_boulder.c tools/rock_boulder.h tools/rock_wood.c tools/rock_wood.h tools/rock_planks.c tools/rock_planks.h tools/rock_poles.c tools/rock_poles.h tools/rock_tent.c tools/rock_tent.h tools/rock_goods.c tools/rock_goods.h tools/rock_machines.c tools/rock_machines.h tools/rock_household.c tools/rock_household.h tools/rock_roadside.c tools/rock_roadside.h tools/rock_masts.c tools/rock_masts.h tools/rock_net.c tools/rock_net.h tools/rock_bone.c tools/rock_bone.h tools/rock_parts.c tools/rock_parts.h tools/rock_sheet.c tools/rock_sheet.h tools/rock_noise.h tools/rock_bake.c tools/rock_bake.h tools/rock_look.c tools/rock_look.h tools/mesh_order.c tools/mesh_order.h tools/prop_grow.c tools/prop_grow.h tools/tool_files.h tools/prop_sheet.c tools/prop_sheet.h \
		engine/object_format.h build/stb_implementation.o
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/potop_rock.c tools/rock_grow.c tools/rock_fin.c tools/rock_crag.c tools/rock_boulder.c tools/rock_wood.c tools/rock_planks.c tools/rock_poles.c tools/rock_tent.c tools/rock_goods.c tools/rock_machines.c tools/rock_household.c tools/rock_roadside.c tools/rock_masts.c tools/rock_net.c tools/rock_bone.c tools/rock_parts.c tools/rock_sheet.c tools/rock_bake.c tools/rock_look.c tools/mesh_order.c tools/prop_grow.c tools/prop_sheet.c \
		build/stb_implementation.o $(filter -fopenmp,$(CFLAGS)) $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) -lm

# The animal maker (its body, bones and clips): straight into .pact
tools/potop_animal: tools/potop_animal.c tools/animal_body.c tools/animal_body.h tools/animal_coat.c tools/animal_move.c tools/animal_hare.c tools/animal_wolf.c tools/animal_deer.c tools/animal_bear.c tools/animal_cow.c tools/animal_kind.h tools/animal_move.h tools/animal_math.h \
		engine/actor_format.h build/miniz_implementation.o
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/potop_animal.c tools/animal_body.c tools/animal_coat.c tools/animal_move.c tools/animal_hare.c tools/animal_wolf.c tools/animal_deer.c tools/animal_bear.c tools/animal_cow.c \
		build/miniz_implementation.o $(filter -fopenmp,$(CFLAGS)) -lm

# The actors' stage: their clips tried with the engine's own actors.c, drawn
# without a graphics card (its videos through ffmpeg)
tools/actor_stage: tools/actor_stage.c game/wild.c game/bear.c game/wander.c game/animals.c game/game.h tools/actor_stage_farm.c tools/actor_stage_farm.h engine/module_file.c tools/actor_stage_ground.c tools/actor_stage_ground.h tools/actor_stage_picture.c \
		tools/actor_stage_picture.h engine/actors.c engine/actors.h engine/actor_fur.c engine/actor_fur.h engine/actor_model.c engine/actor_model.h engine/actor_format.h engine/terrain.c \
		engine/ini_parser.c build/miniz_implementation.o build/stb_implementation.o
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/actor_stage.c game/wild.c game/bear.c game/wander.c game/animals.c tools/actor_stage_farm.c engine/module_file.c tools/actor_stage_ground.c tools/actor_stage_picture.c \
		engine/actor_model.c engine/actor_fur.c engine/terrain.c engine/roads.c engine/noise_lattice.c engine/ini_parser.c build/miniz_implementation.o build/stb_implementation.o $(filter -fopenmp,$(CFLAGS)) \
		$(SDL_LIBS) -lm

# The house maker (timber framed and stone houses): straight into .pobj
HOUSE_SOURCES = tools/house_grow.c tools/house_textures.c tools/house_atlas.c tools/house_grow.h tools/tool_files.h engine/object_format.h engine/module_file.c \
	engine/module_file.h engine/module_format.h
tools/potop_house: tools/potop_house.c tools/house_wreck.c $(HOUSE_SOURCES) build/stb_implementation.o
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -O2 -Wno-format-truncation -Itools -o $@ tools/potop_house.c tools/house_grow.c \
		tools/house_wreck.c tools/house_textures.c tools/house_atlas.c engine/module_file.c build/stb_implementation.o $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) -lm

# What is in a module (.pmod)
tools/potop_module: tools/potop_module.c engine/module_file.c engine/module_file.h engine/module_format.h
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Itools -o $@ tools/potop_module.c engine/module_file.c

# The ground's textures made from nothing (tools/potop_texture.c)
tools/potop_texture: tools/potop_texture.c build/stb_implementation.o
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -O2 -fopenmp -Wno-format-truncation -Itools -o $@ tools/potop_texture.c build/stb_implementation.o -lm

# The test bench's buildings written out as .wreck files (tools/wreck_export.c):
# side_projects/damage's scenes built as the bench builds them
WRECK_BENCH = side_projects/damage
WRECK_BENCH_SOURCES = $(WRECK_BENCH)/model_scenes.c $(WRECK_BENCH)/damage_scene.c $(WRECK_BENCH)/pile_scene.c $(WRECK_BENCH)/test_scene.c \
	$(WRECK_BENCH)/damage_draw.c $(WRECK_BENCH)/soft_render.c $(WRECK_BENCH)/damage_events.c $(WRECK_BENCH)/damage_ini.c \
	side_projects/common/wreck_file.c side_projects/common/shallow_water.c
tools/wreck_export: tools/wreck_export.c $(WRECK_BENCH_SOURCES) engine/wreck.c engine/wreck.h $(BOX3D_SOURCES:third_party/box3d/src/%.c=build/box3d/%.o)
	$(CC) $(filter-out -fopenmp -MMD -MP $(SDL_CFLAGS),$(CFLAGS)) -I$(WRECK_BENCH) -Iside_projects/common -Wl,--wrap=wreck_model_finish -o $@ tools/wreck_export.c \
		$(WRECK_BENCH_SOURCES) engine/wreck.c $(BOX3D_SOURCES:third_party/box3d/src/%.c=build/box3d/%.o) -lm -lpthread

# Conifers' twig pictures drawn from nothing (tools/potop_twig.c)
tools/potop_twig: tools/potop_twig.c build/stb_implementation.o
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -O2 -fopenmp -Wno-format-truncation -Itools -o $@ tools/potop_twig.c build/stb_implementation.o -lm

# The moon's map for the sky (tools/potop_moon.c)
tools/potop_moon: tools/potop_moon.c build/stb_implementation.o
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -O2 -fopenmp -Itools -o $@ tools/potop_moon.c build/stb_implementation.o -lm

# The BC7 encoder (tools/potop_plant's atlases), third party C
build/bc7enc.o: third_party/bc7enc/bc7enc.c third_party/bc7enc/bc7enc.h | build
	$(CC) $(filter-out -fopenmp -MMD -MP -std=c11,$(CFLAGS)) -std=gnu11 -w -c -o $@ $<

# The plant editor: potop_plant in a window, the plant drawn with the
# game's shaders (so it takes some of the game's own code)
PLANT_EDITOR_GAME_OBJECTS = build/scene_ground.o build/gpu.o build/gpu_vulkan.o build/profile.o build/file_io.o build/object_model.o build/mesh_bvh.o build/dds.o build/settings.o \
	build/ini_parser.o build/post.o build/render_target.o build/screenshot.o build/ui_backend.o build/nuklear_implementation.o \
	build/miniz_implementation.o build/stb_implementation.o build/texture_cache.o build/bc7enc.o

tools/plant_editor: tools/plant_editor.c $(PICTURE_ATLAS) tools/editor_idle.h tools/plant_preview.c tools/plant_preview.h tools/plant_grow.c tools/plant_grow.h tools/tool_files.h \
		tools/mesh_simplify.c tools/mesh_simplify.h \
		engine/plant_atlas_file.h $(PLANT_EDITOR_GAME_OBJECTS)
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/plant_editor.c tools/plant_preview.c \
		tools/plant_grow.c tools/picture_atlas.c tools/mesh_simplify.c $(PLANT_EDITOR_GAME_OBJECTS) $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) $(VULKAN_LIBS) -lm -lpthread -lgomp

# The prop editor: potop_prop in a window, drawn with the game's prop
# shaders
tools/prop_editor: tools/prop_editor.c tools/editor_idle.h tools/prop_preview.c tools/prop_preview.h tools/prop_grow.c tools/prop_grow.h tools/tool_files.h \
		$(PLANT_EDITOR_GAME_OBJECTS)
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -Wno-format-truncation -Itools -o $@ tools/prop_editor.c tools/prop_preview.c \
		tools/prop_grow.c $(PLANT_EDITOR_GAME_OBJECTS) $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) $(VULKAN_LIBS) -lm -lpthread -lgomp

# The house viewer: potop_house's house drawn with the game's shaders into
# PNG files, headless (for a machine without a screen)
tools/house_view: tools/house_view.c tools/house_preview.c tools/house_preview.h $(HOUSE_SOURCES) $(PLANT_EDITOR_GAME_OBJECTS)
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -O2 -Wno-format-truncation -Itools -o $@ tools/house_view.c tools/house_preview.c tools/house_grow.c \
		tools/house_textures.c tools/house_atlas.c engine/module_file.c $(PLANT_EDITOR_GAME_OBJECTS) $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) $(VULKAN_LIBS) -lm -lpthread -lgomp

# The house editor: potop_house in a window, drawn with the game's
# building shaders
tools/house_editor: tools/house_editor.c tools/editor_idle.h tools/house_preview.c tools/house_preview.h $(HOUSE_SOURCES) $(PLANT_EDITOR_GAME_OBJECTS)
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -O2 -Wno-format-truncation -Itools -o $@ tools/house_editor.c tools/house_preview.c tools/house_grow.c \
		tools/house_textures.c tools/house_atlas.c engine/module_file.c $(PLANT_EDITOR_GAME_OBJECTS) $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) $(VULKAN_LIBS) -lm -lpthread -lgomp

# The stutter probe: frames timed over bare Vulkan, nothing of the engine's
# or of SDL's GPU interface in between (it needs the Vulkan headers, the
# libvulkan-dev package, and its two shaders from make shaders)
tools/vulkan_stutter: tools/vulkan_stutter.c
	$(CC) $(filter-out -fopenmp -MMD -MP,$(CFLAGS)) -o $@ tools/vulkan_stutter.c $(filter-out -fopenmp,$(LDFLAGS)) $(SDL_LIBS) -lm

# cgltf (third party, MIT): for the tools only
build/cgltf_implementation.o: tools/cgltf_implementation.c third_party/cgltf.h | build
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -w -c -o $@ $<

tools/cloud_bake: tools/cloud_bake.c tools/vdb_read.c tools/vdb_read.h data/shaders/spirv/cloud_sim.comp.spv build/gpu_vulkan.o build/miniz_implementation.o
	$(CC) $(filter-out -MMD -MP,$(CFLAGS)) -Itools -o $@ tools/cloud_bake.c tools/vdb_read.c build/gpu_vulkan.o build/miniz_implementation.o -fopenmp $(LDFLAGS) $(SDL_LIBS) $(VULKAN_LIBS) -lm

# The running game's time, by perf (see the top of this file)
.PHONY: profile
profile:
	@mkdir -p build
	@pids=$$(pgrep -x $(TARGET) | paste -sd, -); \
	if [ -z "$$pids" ]; then \
		echo "make profile: no '$(TARGET)' is running. Start the game in another terminal, load the map, then run this"; \
		exit 1; \
	fi; \
	echo "perf record -g -o build/perf.data -p $$pids -- sleep $(PROFILE_SECONDS)"; \
	perf record -g -o build/perf.data -p $$pids -- sleep $(PROFILE_SECONDS)
	perf report -i build/perf.data --no-children --stdio 2>/dev/null | grep -v '^$$' | head -$(PROFILE_LINES)

build:
	mkdir -p build

clean:
	rm -rf build $(TARGET) $(EDITOR) $(TOOLS)

-include $(DEPENDENCIES)

.PHONY: all clean tools shaders
