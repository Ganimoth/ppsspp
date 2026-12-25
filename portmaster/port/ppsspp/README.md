# PPSSPP 2.0.2 for PortMaster (test build)

[PPSSPP](https://github.com/hrydgard/ppsspp) v2.0.2 for aarch64 Linux handhelds (RK3326, RK3566, H700 and similar), packaged as a PortMaster port. It uses the firmware's Vulkan driver if it works, otherwise the bundled malisx2 driver, otherwise GLES. This is the setup of the DavPSP port, with jokubasver's speed changes.

## Install

1. Copy `PPSSPP.sh` and the `ppsspp/` folder into the firmware's `ports/` folder.
2. Put PSP games (`.iso`, `.cso`, `.chd`, `.pbp`) into `ports/ppsspp/roms/`.
3. Start PPSSPP from Ports. To start a game directly, pass its path: `PPSSPP.sh /path/to/game.iso`.

Settings, saves and save states are in `ports/ppsspp/conf/ppsspp/PSP/`, separate from any PPSSPP the firmware has. The log of the last run is `ports/ppsspp/log.txt`; its first lines say which renderer was picked and why.

## Controls

The PSP buttons are where you expect them. In addition:

| Buttons | Action |
|---|---|
| Select + Triangle (north button) | Pause menu |
| Select + R2 | Save state |
| Select + L2 | Load state |

They are set on the first start from `controls.default.ini`. Change them in PPSSPP under Settings, Controls. To get them back, delete `conf/ppsspp/PSP/SYSTEM/controls.ini`.

## Renderer

Set `PPSSPP_VULKAN` at the top of `PPSSPP.sh`, or in the environment:

| Value | Renderer |
|---|---|
| `auto` (default) | The system's Vulkan driver if vkprobe shows it working, else malisx2, else GLES |
| `system` | Only the system's Vulkan driver, else GLES |
| `malisx2` | Only malisx2, else GLES |
| `off` | Always GLES |
| `keep` | Whatever is set in PPSSPP's own settings, with the system driver |

With every value but `keep`, the script's choice overrides the backend set in PPSSPP at the next start.

If a Vulkan run fails or crashes within 20 seconds of starting, the script runs PPSSPP again with GLES. `PPSSPP_VK_DEBUG=1` makes the Vulkan loader log the driver files it finds and why one failed to load. `SDL3SHIM_VULKAN=display` makes the SDL shim skip SDL2's own Vulkan support.

malisx2 needs Arm's kbase kernel driver (`/dev/mali0`), so it runs on firmwares with the Mali blob kernel (AmberELEC, dArkOS, knulli and muOS on the H700), and not on panfrost kernels.

## Changes to PPSSPP

They are in `patches/`:

- **Vulkan windows on the SDL3 shim.** PPSSPP 2.0.2 only knows SDL3's X11 and Wayland windows. With any other SDL video driver it now asks SDL what the window presents to: with `VK_KHR_display` it presents straight to the display, otherwise SDL makes the surface.
- **Panels mounted sideways.** If the display only has the window's size turned by 90 degrees (a 320x480 panel in a 480x320 device), PPSSPP rotates what it draws. From DavPSP.
- **DRM master.** It is taken from SDL2 for the Vulkan driver, and handed back if Vulkan fails and GLES takes over.
- **Errors instead of aborts** when the display can't be used, so that the GLES fallback works.
- **Vulkan loader.** It is opened with `RTLD_DEEPBIND`, because on Rockchip firmwares the Mali blob's own `vk*` functions got mixed into it. `PPSSPP_VULKAN_LIBRARY` names the loader to use, and `PPSSPP_VULKAN_CHECKED=1` skips PPSSPP's own test of the driver.
- **Shoulder buttons.** L and R are part of the default gamepad mapping.
- **SDL3 shim: crashes on exit.** The GL context was deleted twice, and SDL2 was unloaded while its PulseAudio thread still ran. `sdl3-shim-exit.patch`, on top of `sdl3-shim-vulkan.patch`.

DavPSP's own changes and defaults are not included.

## Speed changes

By [jokubasver](https://github.com/jokubasver), from [lcdyk0517's 3326_cores_builds](https://github.com/lcdyk0517/3326_cores_builds), made for the RK3326 and version 2.0.2:

- **GE thread.** Display lists run on their own thread. Only with Vulkan. If a game glitches or hangs, set `GeThread = False` under `[Graphics]` in `ppsspp.ini` and try again.
- **Sound mixing on its own thread**, on by default.
- **1x resolution** by default instead of Auto.
- **30 FPS limit** in some heavy games, and other settings per game, in `assets/compat.ini`.
- Faster JIT code, vertex and sound code, fewer Vulkan state changes, and FFmpeg's NEON code for video and sound.
- Built with Clang 21 using a profile recorded in games.
- **Larger sound buffers** on the first start, `ExtraAudioBuffering = True` and `AudioBufferSize = 1024` under `[Sound]`. Without them the sound crackled on an RK3326. They delay it a little: for less delay, set them to `False` and `256`.

**An existing `ppsspp.ini` keeps the old values** of the resolution, the sound thread and the sound buffers. Set Rendering Resolution to 1x, `SASMixingThread = True` under `[CPU]` and the two sound settings above, or rename `conf/ppsspp/PSP/SYSTEM/ppsspp.ini` to start with the new defaults.

Left out: that patch's display, rotation and mouse cursor code (this port has its own), its controller database, and a video change marked by its author as able to corrupt video.

## Folder

```
PPSSPP.sh                         launch script
ppsspp/
  ppsspp.aarch64                  the emulator, built for glibc 2.35, tuned for Cortex-A35
  libs.aarch64/                   libSDL3.so.0 (SDL3 on top of the firmware's SDL2) and libSDL3_ttf.so.0
  assets/                         PPSSPP's assets
  controls.default.ini            controls for the first start
  vkprobe.aarch64                 checks a Vulkan driver before it is used
  libs.aarch64.vulkan-loader/     Vulkan loader 1.4.341, on the library path with malisx2 only
  malisx2/                        malisx2 0.7.3 with a relative driver file, libdrm and a libgbm stand-in
  roms/                           your PSP games
  conf/                           settings and saves, made on first start
  licenses/
  patches/
```

The firmware provides SDL2, GLES and EGL. libcurl (`libcurl.so.4`) is optional, for HTTPS.

Choose the language under Settings, General, Language. `assets/fonts/` has fonts for the ones PPSSPP's own fonts don't cover: Korean, Chinese, Japanese, Thai, Lao, Khmer, Arabic script and Hebrew. In Arabic, Persian and Hebrew, Latin words within a line come out reversed, as the build has no FriBidi.

## Licenses

PPSSPP is GPL-2.0-or-later. The SDL3 shim and SDL3_ttf are zlib, FreeType is under the FreeType License, HarfBuzz is MIT (old style). malisx2 is MIT, the Vulkan loader Apache-2.0, libdrm MIT. See `licenses/`.
