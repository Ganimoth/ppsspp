# Building the PPSSPP PortMaster port

A cross build on Ubuntu 22.04 x86_64 (WSL2 works too). Use 22.04: the binaries need the glibc of the build system, and 2.35 is the port's baseline. What the port changes in PPSSPP is in [port/ppsspp/README.md](port/ppsspp/README.md).

All commands run from the PPSSPP source folder, on the `handheld-malisx2` branch. The build goes in `build-handheld/`, which git ignores.

## 1. Build machine

```bash
sudo apt install gcc-aarch64-linux-gnu g++-aarch64-linux-gnu make git python3 pkg-config
```

CMake was 4.5.1 (`pip3 install --user cmake`). The submodules the build needs:

```bash
git submodule update --init --recursive --depth 1 -- ext assets/debugger
```

The sysroot is a folder of unpacked arm64 packages with headers and link stubs (GLES/EGL, curl, Vulkan). It is the DavPSP port's; how to make one is in step 1 of that port's `BUILDING.md`.

```bash
export HANDHELD_SYSROOT=$HOME/davpsp/sysroot
```

## 2. SDL3 (the shim over SDL2)

The handheld firmwares only have SDL2, so the port ships bmdhacks's SDL3-on-SDL2 shim with the fs2open port's Vulkan patch, never a real SDL3. Get the source and SPIRV-Cross as in step 4 of the fs2open port's `handheld/BUILDING.md` (bmdhacks/SDL `6057d79` plus `sdl3-shim-vulkan.patch`), here in `~/sdl3-shim/src` and `~/sdl3-shim/SPIRV-Cross`. It needs two more fixes for crashes on exit, `patches/sdl3-shim-exit.patch`, applied to a copy:

```bash
mkdir -p build-handheld/deps && cp -a ~/sdl3-shim/src build-handheld/deps/sdl3-src && patch -d build-handheld/deps/sdl3-src -p1 < portmaster/patches/sdl3-shim-exit.patch
```

Configure and build `build-handheld/deps/sdl3-src` into `build-handheld/deps/sdl3-build` with the `cmake` command, options and toolchain file of that same step 4, then install it:

```bash
cmake --install build-handheld/deps/sdl3-build --prefix $PWD/build-handheld/deps/sdl3
```

## 3. SDL3_ttf

PPSSPP needs it for text. FreeType and HarfBuzz are linked into it.

```bash
git clone --depth 1 -b release-3.2.2 https://github.com/libsdl-org/SDL_ttf.git build-handheld/deps/SDL_ttf && git -C build-handheld/deps/SDL_ttf submodule update --init --depth 1 external/freetype external/harfbuzz
```

```bash
cmake -S build-handheld/deps/SDL_ttf -B build-handheld/deps/ttf-build -DCMAKE_TOOLCHAIN_FILE=$PWD/portmaster/cmake/toolchain-aarch64.cmake \
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_FLAGS=-mcpu=cortex-a35 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a35 \
  -DSDL3_DIR=$PWD/build-handheld/deps/sdl3/lib/cmake/SDL3 -DSDLTTF_VENDORED=ON -DSDLTTF_PLUTOSVG=OFF \
  -DSDLTTF_SAMPLES=OFF -DSDLTTF_INSTALL=ON -DCMAKE_INSTALL_PREFIX=$PWD/build-handheld/deps/sdl3
```

```bash
cmake --build build-handheld/deps/ttf-build -j$(nproc) && cmake --install build-handheld/deps/ttf-build
```

## 4. The emulator

```bash
cmake -S . -B build-handheld/emu -DCMAKE_TOOLCHAIN_FILE=$PWD/portmaster/cmake/toolchain-aarch64.cmake -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-mcpu=cortex-a35 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a35 \
  -DSDL3_DIR=$PWD/build-handheld/deps/sdl3/lib/cmake/SDL3 -DSDL3_ttf_DIR=$PWD/build-handheld/deps/sdl3/lib/cmake/SDL3_ttf \
  -DUSING_GLES2=ON -DUSING_EGL=OFF -DUSING_FBDEV=ON -DUSING_X11_VULKAN=OFF -DUSE_WAYLAND_WSI=OFF -DUSE_VULKAN_DISPLAY_KHR=ON \
  -DUSE_DISCORD=OFF -DHEADLESS=OFF -DUNITTEST=OFF -DUSE_SYSTEM_LIBPNG=OFF -DUSE_CCACHE=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Fontconfig=ON \
  -DCMAKE_EXE_LINKER_FLAGS="-L$HANDHELD_SYSROOT/usr/lib/aarch64-linux-gnu -Wl,--as-needed -Wl,--unresolved-symbols=ignore-in-shared-libs"
```

```bash
make -C build-handheld/emu -j$(nproc) PPSSPPSDL
```

`--unresolved-symbols=ignore-in-shared-libs` is needed because the sysroot's libraries depend on others that aren't unpacked. `-mcpu=cortex-a35` tunes for the RK3326; the binary runs on the others too.

## 5. The port folder

`portmaster/package.sh` puts everything into `build-handheld/port/` and zips it:

```bash
MALISX2_PORT=$HOME/davpsp/port/davpsp portmaster/package.sh
```

`MALISX2_PORT` is a port folder to take the prebuilt Vulkan parts from: `malisx2/`, `libs.aarch64.vulkan-loader/`, `vkprobe.aarch64` and their licenses. Their sources, versions and checksums:

- **malisx2 0.7.3**, https://github.com/bmdhacks/malisx2/releases: `libvulkan_malisx2.so`, SHA-256 `d4df0e3c55a6ff7c23c1cfd3fc50c2dd73f078671ca8f4193ff3d3f5036299e7`. The driver file is `portmaster/malisx2/malisx2_icd.json`, whose library path is relative.
- **libdrm** from Ubuntu 22.04's arm64 `libdrm2_2.4.113-2~ubuntu0.22.04.1`, only used on firmwares without one.
- **libgbm stand-in**: `aarch64-linux-gnu-gcc -O2 -shared -fPIC -fvisibility=hidden -Wl,-soname,libgbm.so.1 -o libgbm.so.1 portmaster/malisx2/gbm_stub.c -ldl -lpthread`
- **vkprobe**: `aarch64-linux-gnu-gcc -O2 -std=c11 -D_GNU_SOURCE -I $HANDHELD_SYSROOT/usr/include -o vkprobe.aarch64 portmaster/vkprobe/vkprobe.c -ldl`
- **Vulkan loader** 1.4.341 for arm64, from fs2open's prebuilt package. It has to be 1.3.234 or newer, for `VK_DRIVER_FILES` and `VK_LOADER_LAYERS_DISABLE`.
