#!/bin/bash
# Downloads, patches and builds the SDL3-on-SDL2 shim and installs it into build-handheld/deps/sdl3. See ../BUILDING.md.
set -e
cd "$(dirname "$0")/../.."
SHIM=$PWD/portmaster/sdl3-shim
D=$PWD/${SHIM_DEPS:-build-handheld/deps}
: "${HANDHELD_SYSROOT:?set HANDHELD_SYSROOT to the arm64 sysroot}"

# fetch FOLDER URL COMMIT
fetch() {
	git init -q "$1"
	git -C "$1" fetch -q --depth 1 "$2" "$3"
	git -C "$1" checkout -q FETCH_HEAD
}

mkdir -p "$D"
if [ ! -d "$D/SPIRV-Cross" ]; then
	fetch "$D/SPIRV-Cross" https://github.com/KhronosGroup/SPIRV-Cross.git 41c2648c7d1d45b9c97922af2f6ad75e26802c29
fi
if [ ! -d "$D/sdl3-src" ]; then
	# The sdl2-backend branch
	fetch "$D/sdl3-src" https://github.com/bmdhacks/SDL.git 6057d79baf8321bf190479a699655f06cc2a962f
	git -C "$D/sdl3-src" apply "$SHIM/sdl3-shim-vulkan.patch" "$SHIM/sdl3-shim-exit.patch"
fi

cmake -S "$D/sdl3-src" -B "$D/sdl3-build" -DCMAKE_TOOLCHAIN_FILE="$PWD/portmaster/cmake/toolchain-aarch64.cmake" -DCMAKE_BUILD_TYPE=Release \
	-DCMAKE_C_FLAGS=-mcpu=cortex-a35 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a35 \
	-DSDL_SDL2_BACKEND=ON -DSDL_SPIRV_CROSS_DIR="$D/SPIRV-Cross" -DSDL_UNIX_CONSOLE_BUILD=ON \
	-DSDL_X11=OFF -DSDL_WAYLAND=OFF -DSDL_KMSDRM=OFF -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_ALSA=OFF \
	-DSDL_SNDIO=OFF -DSDL_OSS=OFF -DSDL_JACK=OFF -DSDL_OFFSCREEN=OFF -DSDL_DUMMYVIDEO=OFF \
	-DSDL_DUMMYAUDIO=OFF -DSDL_DISKAUDIO=OFF -DSDL_VULKAN=ON -DSDL_RENDER_VULKAN=OFF \
	-DSDL_GPU=ON -DSDL_RENDER_GPU=ON -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_STATIC=OFF
cmake --build "$D/sdl3-build" -j"$(nproc)"
cmake --install "$D/sdl3-build" --prefix "$D/sdl3"
