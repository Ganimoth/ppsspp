# Building PPSSPP for ROCKNIX

A plain aarch64 build with a real SDL3 on Wayland, to compare with the handheld port in [../BUILDING.md](../BUILDING.md). It has the same source, compiler (Clang 21) and CPU flags. All commands run from the PPSSPP source folder; the build goes in `build-rocknix/`, which git ignores. Do steps 1, 3 and 4 of the handheld port's guide first (build machine, sysroot, the SDL_ttf source, Clang and the profile).

## 1. Sysroot

The handheld port's sysroot plus the arm64 packages SDL3 needs for Wayland, audio and input. The `arm64` architecture has to be enabled in apt.

```bash
mkdir -p build-rocknix/debs build-rocknix/deps && cp -a ~/davpsp/sysroot build-rocknix/sysroot
```

```bash
(cd build-rocknix/debs && printf '%s:arm64\n' libwayland-dev libwayland-client0 libwayland-cursor0 libwayland-egl1 libwayland-server0 libxkbcommon-dev libxkbcommon0 libegl-dev libdrm-dev libdrm2 libgbm-dev libgbm1 libpulse-dev libpulse0 libasound2-dev libasound2 libpipewire-0.3-dev libpipewire-0.3-0 libspa-0.2-dev libudev-dev libudev1 libdbus-1-dev libdbus-1-3 libfontconfig-dev libfontconfig1 libfreetype-dev libfreetype6 libdecor-0-dev libdecor-0-0 libusb-1.0-0-dev libusb-1.0-0 libffi-dev libexpat1-dev libpng-dev zlib1g-dev uuid-dev libbrotli-dev libsystemd-dev | xargs apt-get download && for d in *.deb; do dpkg -x $d ../sysroot; done)
```

```bash
export HANDHELD_SYSROOT=$PWD/build-rocknix/sysroot PKG_CONFIG_SYSROOT_DIR=$PWD/build-rocknix/sysroot TOOLCHAIN=$PWD/portmaster/cmake/toolchain-aarch64.cmake
```

The build machine also needs `wayland-scanner` (`sudo apt install libwayland-bin`).

## 2. SDL3 and SDL3_ttf

SDL 3.4.10 is the version ROCKNIX packages, and the options follow its `SDL3/package.mk`. Its two SDL3 patches only concern KMSDRM and libmali headers, and aren't needed on Wayland. The launcher uses the system's SDL3, and this one only if there is none. SDL3_ttf is always bundled, as ROCKNIX only has it on a few devices.

```bash
curl -L https://www.libsdl.org/release/SDL3-3.4.10.tar.gz -o build-rocknix/deps/SDL3-3.4.10.tar.gz && echo "12b34280415ec8418c864408b93d008a20a6530687ee613d60bfbd20411f2785  build-rocknix/deps/SDL3-3.4.10.tar.gz" | sha256sum -c && tar xzf build-rocknix/deps/SDL3-3.4.10.tar.gz -C build-rocknix/deps
```

```bash
cmake -S build-rocknix/deps/SDL3-3.4.10 -B build-rocknix/deps/sdl3-build -DCMAKE_TOOLCHAIN_FILE=$TOOLCHAIN -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-mcpu=cortex-a35 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a35 -DCMAKE_SHARED_LINKER_FLAGS="-L$HANDHELD_SYSROOT/usr/lib/aarch64-linux-gnu" \
  -DCMAKE_INSTALL_PREFIX=$PWD/build-rocknix/deps/prefix -DSDL_SHARED=ON -DSDL_STATIC=OFF -DSDL_TEST_LIBRARY=OFF -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF \
  -DSDL_OPENGL=OFF -DSDL_OPENGLES=ON -DSDL_VULKAN=ON -DSDL_WAYLAND=ON -DSDL_WAYLAND_SHARED=ON -DSDL_X11=OFF -DSDL_KMSDRM=ON \
  -DSDL_ALSA=ON -DSDL_ALSA_SHARED=ON -DSDL_PIPEWIRE=ON -DSDL_PULSEAUDIO=ON -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_OSS=OFF \
  -DSDL_DISKAUDIO=OFF -DSDL_DUMMYAUDIO=OFF -DSDL_HIDAPI=ON -DSDL_HIDAPI_JOYSTICK=ON -DSDL_RPATH=OFF && make -C build-rocknix/deps/sdl3-build -j$(nproc) install
```

```bash
cmake -S build-handheld/deps/SDL_ttf -B build-rocknix/deps/ttf-build -DCMAKE_TOOLCHAIN_FILE=$TOOLCHAIN -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_C_FLAGS=-mcpu=cortex-a35 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a35 -DSDL3_DIR=$PWD/build-rocknix/deps/prefix/lib/cmake/SDL3 \
  -DSDLTTF_VENDORED=ON -DSDLTTF_PLUTOSVG=OFF -DSDLTTF_SAMPLES=OFF -DSDLTTF_INSTALL=ON -DCMAKE_INSTALL_PREFIX=$PWD/build-rocknix/deps/prefix && make -C build-rocknix/deps/ttf-build -j$(nproc) install
```

## 3. The emulator

The graphics options are those of ROCKNIX's own `ppsspp-sa` package for GLES, Vulkan and Wayland.

```bash
cmake -S . -B build-rocknix/emu -DCMAKE_TOOLCHAIN_FILE=$PWD/portmaster/cmake/toolchain-aarch64-clang.cmake -DCMAKE_BUILD_TYPE=Release \
  -DPPSSPP_PROFILE=$PWD/build-llvm/ppsspp.profdata -DCMAKE_C_FLAGS=-mcpu=cortex-a35 -DCMAKE_CXX_FLAGS=-mcpu=cortex-a35 -DCMAKE_ASM_FLAGS=-mcpu=cortex-a35 \
  -DSDL3_DIR=$PWD/build-rocknix/deps/prefix/lib/cmake/SDL3 -DSDL3_ttf_DIR=$PWD/build-rocknix/deps/prefix/lib/cmake/SDL3_ttf \
  -DUSING_GLES2=ON -DUSING_EGL=OFF -DUSING_FBDEV=ON -DUSING_X11_VULKAN=OFF -DUSE_WAYLAND_WSI=ON -DUSE_VULKAN_DISPLAY_KHR=ON \
  -DUSE_DISCORD=OFF -DHEADLESS=OFF -DUNITTEST=OFF -DUSE_SYSTEM_LIBPNG=OFF -DUSE_CCACHE=OFF -DCMAKE_SKIP_RPATH=ON -DCMAKE_DISABLE_FIND_PACKAGE_ZLIB=ON \
  -DCMAKE_EXE_LINKER_FLAGS="--ld-path=$HANDHELD_LLVM/bin/ld.lld -L$HANDHELD_SYSROOT/usr/lib/aarch64-linux-gnu -Wl,--as-needed -Wl,--unresolved-symbols=ignore-in-shared-libs" && make -C build-rocknix/emu -j$(nproc) PPSSPPSDL
```

## 4. The port folder

`package.sh` puts everything into `build-rocknix/port/` and zips it:

```bash
portmaster/rocknix/package.sh
```
