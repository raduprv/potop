# WreckingBall's native code for ndk-build: SDL (its own Android.mk), Box3D
# and Nuklear as they come (their warnings are not ours to fix), and the
# program. WB_ROOT (the repository's top) and SDL_SOURCE come from
# build_apk.sh through build.gradle.

WB_DIRECTORY := $(WB_ROOT)/side_projects/wrecking_ball
WB_COMMON := $(WB_ROOT)/side_projects/common
WB_INCLUDES := $(WB_DIRECTORY) $(WB_COMMON) $(WB_ROOT)/engine $(WB_ROOT)/third_party $(WB_ROOT)/third_party/box3d/include $(SDL_SOURCE)/include
# (the phones it is for, Snapdragon 8 and later, are all past armv8.2)
WB_FLAGS := -O2 -g -march=armv8.2-a -ffp-contract=fast

LOCAL_PATH := $(WB_ROOT)
include $(CLEAR_VARS)
LOCAL_MODULE := wb_third_party
LOCAL_C_INCLUDES := $(WB_INCLUDES) $(WB_ROOT)/third_party/box3d/src
LOCAL_CFLAGS := $(WB_FLAGS) -std=c17 -w
LOCAL_SRC_FILES := $(wildcard $(WB_ROOT)/third_party/box3d/src/*.c) $(WB_ROOT)/engine/nuklear_implementation.c $(WB_DIRECTORY)/wb_stb.c
include $(BUILD_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := main
LOCAL_C_INCLUDES := $(WB_INCLUDES)
LOCAL_CFLAGS := $(WB_FLAGS) -std=c11 -D_GNU_SOURCE -Wall -Wextra
LOCAL_SRC_FILES := $(filter-out $(WB_DIRECTORY)/wb_stb.c,$(wildcard $(WB_DIRECTORY)/wb_*.c)) \
	$(addprefix $(WB_COMMON)/,shallow_water.c wreck_file.c wreck_skin.c fragments.c plaster.c roof_tiles.c system_monitor.c) \
	$(WB_ROOT)/engine/wreck.c $(WB_ROOT)/engine/wreck_mesh.c
LOCAL_STATIC_LIBRARIES := wb_third_party
LOCAL_SHARED_LIBRARIES := SDL3
LOCAL_LDLIBS := -llog -landroid -lm
include $(BUILD_SHARED_LIBRARY)

include $(SDL_SOURCE)/Android.mk
