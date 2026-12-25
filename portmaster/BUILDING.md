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

## 4. Clang and the profile

The speed changes are commit `931f88b` of https://github.com/lcdyk0517/3326_cores_builds (`patch/ppsspp.patch`, SHA-256 `aecd181195246cb46dfbcb118131819ceac7733241d9a1a63e4fffc5b190c09d`, and `patch/ppsspp-ffmpeg-neon.patch`), already on this branch. Their profile was recorded with Clang 21. The packages below, unpacked rather than installed, are from https://apt.llvm.org/jammy (`llvm-toolchain-jammy-21`), version 21.1.8:

```
36e34868f1e843a83b86972d9c393058fe7f051c4da6cfd190e9657909a0c2d3  clang-21.deb
03c97ffa5b7d791ecbb65e37c10e0d47ddebc11165d388a6bd750fcca773a489  libclang-common-21-dev.deb
8bd36f3e4d1dc76ce8cbadabdb9280a445b91f998b8aeedf1ad4ad88d4e5dfad  libclang-cpp21.deb
877267c2bf8abdbabe21ba8c42ebd21bacd34cf9a9684fb0bae9d1dcc6fa79fd  libclang1-21.deb
13fdd571dadfe7d55325fafbb84b0e09e4f97157ade4b4928bf7b4866426ac8b  libllvm21.deb
1d2d0b57dd351c7152e52515ccae786a7fc459b757b865cdde57ad71a96a3d15  lld-21.deb
48d9d1458f542242914773beca81f1ab97868b85b8835a64a9530891bb0a3113  llvm-21-linker-tools.deb
4195ee432f7290700290b3be04aa2c703043a2a8fcba12131150cb7df017eb88  llvm-21.deb
```

Put them in `build-llvm/debs` and unpack them:

```bash
for d in build-llvm/debs/*.deb; do dpkg -x $d build-llvm/root; done
```

```bash
xz -dc < portmaster/pgo/ppsspp.profdata.xz > build-llvm/ppsspp.profdata
```

```bash
export HANDHELD_LLVM=$PWD/build-llvm/root/usr/lib/llvm-21 LD_LIBRARY_PATH=$PWD/build-llvm/root/usr/lib/x86_64-linux-gnu
```

## 5. The emulator

```bash
cmake -S . -B build-handheld/emu -DCMAKE_TOOLCHAIN_FILE=$PWD/portmaster/cmake/toolchain-aarch64-clang.cmake -DCMAKE_BUILD_TYPE=Release \
  -DPPSSPP_PROFILE=$PWD/build-llvm/ppsspp.profdata \
  -DCMAKE_C_FLAGS=-mcpu=cortex-a35 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a35 -DCMAKE_ASM_FLAGS=-mcpu=cortex-a35 \
  -DSDL3_DIR=$PWD/build-handheld/deps/sdl3/lib/cmake/SDL3 -DSDL3_ttf_DIR=$PWD/build-handheld/deps/sdl3/lib/cmake/SDL3_ttf \
  -DUSING_GLES2=ON -DUSING_EGL=OFF -DUSING_FBDEV=ON -DUSING_X11_VULKAN=OFF -DUSE_WAYLAND_WSI=OFF -DUSE_VULKAN_DISPLAY_KHR=ON \
  -DUSE_DISCORD=OFF -DHEADLESS=OFF -DUNITTEST=OFF -DUSE_SYSTEM_LIBPNG=OFF -DUSE_CCACHE=OFF -DCMAKE_DISABLE_FIND_PACKAGE_Fontconfig=ON \
  -DCMAKE_EXE_LINKER_FLAGS="--ld-path=$HANDHELD_LLVM/bin/ld.lld -L$HANDHELD_SYSROOT/usr/lib/aarch64-linux-gnu -Wl,--as-needed -Wl,--unresolved-symbols=ignore-in-shared-libs"
```

```bash
make -C build-handheld/emu -j$(nproc) PPSSPPSDL
```

`--unresolved-symbols=ignore-in-shared-libs` is needed because the sysroot's libraries depend on others that aren't unpacked. `-mcpu=cortex-a35` tunes for the RK3326; the binary runs on the others too.

## 6. The port folder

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
