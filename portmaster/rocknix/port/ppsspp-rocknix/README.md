# PPSSPP 2.0.2 for ROCKNIX (test build)

[PPSSPP](https://github.com/hrydgard/ppsspp) v2.0.2 for aarch64 ROCKNIX, with a real SDL3 on Wayland and the system's own graphics driver (libmali). There is no SDL2 shim and no malisx2. It is meant for comparing with the handheld port (`ports/ppsspp`), and can be installed next to it.

## Install

1. Copy `PPSSPP-ROCKNIX.sh` and the `ppsspp-rocknix/` folder into the `ports/` folder.
2. Start PPSSPP-ROCKNIX from Ports. To start a game directly, pass its path: `PPSSPP-ROCKNIX.sh /path/to/game.iso`.

On the first start it copies the settings and controls of the handheld port, if that is in `ports/ppsspp`. Otherwise it opens on `/storage/roms/psp` with default settings.

Settings, saves and save states are in `ppsspp-rocknix/conf/ppsspp/PSP/`, separate from the handheld port and from ROCKNIX's own PPSSPP. The log of the last run is `ppsspp-rocknix/log.txt`.

## Controls

| Buttons | Action |
|---|---|
| Select + Triangle (north button) | Pause menu |
| Select + R2 | Save state |
| Select + L2 | Load state |

With PortMaster installed, the controller mapping and the exit hotkey are PortMaster's, as in the handheld port. Without it they are ROCKNIX's.

## Renderer

Set `PPSSPP_GRAPHICS` at the top of `PPSSPP-ROCKNIX.sh`, or in the environment: `vulkan` (default), `gles`, or `keep` for whatever is set in PPSSPP's settings. If Vulkan doesn't start, PPSSPP falls back to GLES by itself and says so in `log.txt`.

## Comparing with the handheld port

Both have the same PPSSPP source, compiler and CPU flags (`-mcpu=cortex-a35`), so a difference comes from the SDL and the graphics driver.

- Use the same renderer. The handheld port says in its `log.txt` which one it picked; on ROCKNIX `PPSSPP_VULKAN=system` or `malisx2` there forces one.
- Use the same settings. Changes made later aren't copied: to copy them again, delete `conf/ppsspp/PSP/SYSTEM/ppsspp.ini` here.
- Turn on the FPS and speed counters, and turn off VSync, Frame Skipping and Auto FrameSkip, in both. A game that holds full speed shows no difference: to see how much is left, bind Fast-forward to a button in the controls and compare the speed while it is held.
- Run each scene twice. The first run also compiles shaders.

ROCKNIX's own PPSSPP is another version (v1.20.2 in December 2026) with other compiler flags, so it isn't a like-for-like comparison.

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

Left out: that patch's display, rotation and mouse cursor code (this build has its own), its controller database, and a video change marked by its author as able to corrupt video.

## Contents

`ppsspp-rocknix` is the emulator, `libs/` has SDL3_ttf 3.2.2, and the rest comes from the system: SDL3, Wayland, GLES, the Vulkan loader, PulseAudio or PipeWire, and fontconfig. The binaries need glibc 2.35 or newer. `libs/fallback/` has SDL 3.4.10, only used if the system has no SDL3; `log.txt` says which one it was.

Choose the language under Settings, General, Language. `assets/fonts/` has fonts for the ones PPSSPP's own fonts don't cover: Korean, Chinese, Japanese, Thai, Lao, Khmer, Arabic script and Hebrew. In Arabic, Persian and Hebrew, Latin words within a line come out reversed, as the build has no FriBidi. System fonts are used first.

`patches/` has the changes to PPSSPP. They are those of the handheld port plus `PPSSPP_HIDE_CURSOR`, which hides the mouse cursor. The handheld port's Vulkan changes are for displays other than Wayland. The one that applies here is that the Vulkan loader is opened with `RTLD_DEEPBIND`.

PPSSPP is GPL-2.0-or-later. SDL3 and SDL3_ttf are zlib, FreeType is under the FreeType License, HarfBuzz is MIT (old style). See `licenses/`.
