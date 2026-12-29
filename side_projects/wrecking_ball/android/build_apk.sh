#!/bin/sh
# WreckingBall for Android: makes build/WreckingBall.apk (arm64, Android 10
# and later, Vulkan), with data's pictures if they are there (else its
# buildings are drawn in flat colors).
#
#   ANDROID_HOME=~/Android/Sdk SDL_SOURCE=~/SDL ./android/build_apk.sh
#
# Needs: the Android SDK (platforms/android-36, build-tools/36.0.0, an NDK),
# SDL's sources, 3.4 (git clone --branch release-3.4.0 --depth 1
# https://github.com/libsdl-org/SDL.git), a JDK 17 or later,
# glslangValidator. Gradle: the one installed, else SDL's wrapper fetches it.
# DATA: Potop's data directory (default the repository's).
# Then: adb install -r build/WreckingBall.apk

set -e
here=$(cd "$(dirname "$0")" && pwd)
top=$(cd "$here/.." && pwd)
root=$(cd "$top/../.." && pwd)
data=${DATA:-$root/data}
project=$top/build/android

: "${ANDROID_HOME:?set it to the Android SDK}"
: "${SDL_SOURCE:?set it to the SDL 3.4 sources}"
SDL_SOURCE=$(cd "$SDL_SOURCE" && pwd)
export ANDROID_HOME
ndk=${NDK_VERSION:-$(ls "$ANDROID_HOME/ndk" | sort -V | tail -1)}
version=$(git -C "$root" rev-list --count HEAD)

# The project: SDL's, our module over it (kept between runs: only what
# changed is compiled)
mkdir -p "$project/app/src/main/java/com/potop/wreckingball" "$project/app/jni"
cp -r "$SDL_SOURCE/android-project/gradle" "$SDL_SOURCE/android-project/gradlew" "$SDL_SOURCE/android-project/build.gradle" \
	"$SDL_SOURCE/android-project/gradle.properties" "$SDL_SOURCE/android-project/settings.gradle" "$project/"
mkdir -p "$project/app/src/main/res"
cp -r "$SDL_SOURCE/android-project/app/src/main/java/org" "$project/app/src/main/java/"
cp -r "$SDL_SOURCE/android-project/app/src/main/res/values" "$here/res/." "$project/app/src/main/res/"
cp "$here/build.gradle" "$project/app/build.gradle"
cp "$here/Android.mk" "$project/app/jni/Android.mk"
cp "$here/AndroidManifest.xml" "$project/app/src/main/AndroidManifest.xml"
cp "$here/WreckingBallActivity.java" "$project/app/src/main/java/com/potop/wreckingball/"

# What the program reads, under assets/pack (wb_files.c lays it out)
pack=$project/app/src/main/assets/pack
rm -rf "$pack"
mkdir -p "$pack/build/shaders" "$pack/data/textures" "$pack/data/props/textures"
for shader in "$top"/shaders/*.vert "$top"/shaders/*.frag
do
	glslangValidator -V --quiet -I"$top/shaders" -o "$pack/build/shaders/$(basename "$shader").spv" "$shader"
done
cp "$top/wrecking_ball.ini" "$top/wrecking_ball_pieces.ini" "$pack/"
cp "$root/data/wreck.ini" "$pack/data/"
for name in terracotta shingle_wood slate
do
	for suffix in "" _normal _arm
	do
		cp "$data/textures/$name$suffix.png" "$pack/data/textures/" 2>/dev/null || echo "no $data/textures/$name$suffix.png"
	done
done
for picture in "$data"/props/textures/house_plaster_*_color.png "$data"/props/textures/house_plaster_*_normal.png \
	"$data"/props/textures/house_plaster_*_arm.png "$data"/props/textures/house_details_color.png \
	"$data"/props/textures/house_details_normal.png "$data"/props/textures/house_details_arm.png
do
	cp "$picture" "$pack/data/props/textures/" 2>/dev/null || echo "no $picture"
done
# (the wood and stone: as WreckingBall baked them, started once on the desktop)
for suffix in color normal arm
do
	cp "$data/textures/wreck_atlas_$suffix.png" "$pack/data/textures/" 2>/dev/null || echo "no $data/textures/wreck_atlas_$suffix.png: run wrecking_ball once"
done
# The list: a stamp of it all, then the files, the atlas last (newer than
# wreck.ini, so the phone does not bake it again)
(
	cd "$pack"
	files=$(find . -type f | sed 's|^\./||' | sort | grep -v wreck_atlas_ ; find . -type f -name 'wreck_atlas_*' | sed 's|^\./||' | sort)
	stamp=$(echo "$files" | xargs cat | sha256sum | cut -c1-32)
	{ echo "$stamp"; echo "$files"; } > files.list
)

cd "$project"
gradle=$(command -v gradle || echo ./gradlew)
"$gradle" --console=plain -q assembleRelease -PwbRoot="$root" -PwbSdl="$SDL_SOURCE" -PwbNdk="$ndk" -PwbVersion="$version"
cp app/build/outputs/apk/release/app-release.apk "$top/build/WreckingBall.apk"
ls -l "$top/build/WreckingBall.apk"
