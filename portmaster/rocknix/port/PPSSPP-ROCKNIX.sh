#!/bin/bash
# PPSSPP 2.0.2 for ROCKNIX: SDL3 on Wayland with the system's own graphics driver.
# Optional first argument: a PSP game (ISO/CSO/CHD/PBP) to start directly.

# --- Settings -------------------------------------------------------------------------------------
# vulkan (default), gles, or keep: whatever is set in PPSSPP's own settings
PPSSPP_GRAPHICS=${PPSSPP_GRAPHICS:-vulkan}

GAMEDIR="$(cd "$(dirname "$0")" && pwd)/ppsspp-rocknix"
cd "$GAMEDIR" || exit 1
> log.txt && exec > >(tee log.txt) 2>&1

# The session's Wayland and audio settings
[ -f /etc/profile ] && . /etc/profile

# --- Controls -------------------------------------------------------------------------------------
# PortMaster, if installed, provides the same controller mapping as for the other ports, and gptokeyb
# for the exit hotkey. Without it: ROCKNIX's own controller database and exit hotkey.
for controlfolder in "${XDG_DATA_HOME:-$HOME/.local/share}/PortMaster" /roms/ports/PortMaster /storage/roms/ports/PortMaster; do
  [ -f "$controlfolder/control.txt" ] && break
  controlfolder=
done
if [ -n "$controlfolder" ]; then
  source "$controlfolder/control.txt"
  [ -f "$controlfolder/mod_${CFW_NAME}.txt" ] && source "$controlfolder/mod_${CFW_NAME}.txt"
  get_controls
  [ -n "$sdl_controllerconfig" ] && export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
  cd "$GAMEDIR"
fi

# --- Libraries ------------------------------------------------------------------------------------
# SDL3_ttf is bundled, as most ROCKNIX images don't have it. SDL3 is the system's, with a bundled one for
# images without it. PortMaster's get_controls puts /usr/lib/compat on the path, which is for ports that
# need older libraries, so start from an empty path.
export LD_LIBRARY_PATH="$GAMEDIR/libs"
# Earlier versions of this port had SDL3 here, where it would be used instead of the system's
rm -f libs/libSDL3.so.0
if [ -e /usr/lib/libSDL3.so.0 ]; then
  echo "ppsspp: using the system's SDL3"
else
  export LD_LIBRARY_PATH="$LD_LIBRARY_PATH:$GAMEDIR/libs/fallback"
  echo "ppsspp: no SDL3 in the system, using the bundled one"
fi
export SDL_VIDEO_DRIVER=wayland
# Handhelds have no mouse, and the compositor would show a cursor in PPSSPP's menus
export PPSSPP_HIDE_CURSOR=1
# Settings, saves and states stay in the port folder: conf/ppsspp/PSP/...
export XDG_CONFIG_HOME="$GAMEDIR/conf"

# --- First run ------------------------------------------------------------------------------------
# With the handheld (malisx2) port next to this one, start with its settings, so that both compare
SYSTEM="$GAMEDIR/conf/ppsspp/PSP/SYSTEM"
OTHER="$GAMEDIR/../ppsspp/conf/ppsspp/PSP/SYSTEM"
mkdir -p "$SYSTEM"
if [ ! -f "$SYSTEM/ppsspp.ini" ]; then
  if [ -f "$OTHER/ppsspp.ini" ]; then
    cp "$OTHER/ppsspp.ini" "$SYSTEM/"
    [ -f "$OTHER/controls.ini" ] && cp "$OTHER/controls.ini" "$SYSTEM/"
    echo "ppsspp: first run, copied the settings of the port in ../ppsspp"
  else
    roms=/storage/roms/psp
    [ -d "$roms" ] || roms="$GAMEDIR"
    # The larger sound buffers stop crackling on the RK3326
    printf '[General]\nCurrentDirectory = %s\n[Sound]\nExtraAudioBuffering = True\nAudioBufferSize = 1024\n' "$roms" > "$SYSTEM/ppsspp.ini"
  fi
fi
[ -f "$SYSTEM/controls.ini" ] || cp controls.default.ini "$SYSTEM/controls.ini"

# --- Run ------------------------------------------------------------------------------------------
case "$PPSSPP_GRAPHICS" in
  keep) args="" ;;
  *) args="--graphics=$PPSSPP_GRAPHICS" ;;
esac
# PPSSPP skips a backend that once crashed at startup, and a comparison has to run the one asked for
rm -f "$SYSTEM/FailedGraphicsBackends.txt"

echo "ppsspp: ${OS_NAME:-system} ${OS_VERSION}, device ${QUIRK_DEVICE:-unknown}, kernel $(uname -r)"
echo "ppsspp: graphics $PPSSPP_GRAPHICS, Wayland display ${WAYLAND_DISPLAY:-not set}, runtime folder ${XDG_RUNTIME_DIR:-not set}"
for f in /sys/module/mali_kbase /sys/module/panfrost /sys/module/panthor; do
  [ -d "$f" ] && echo "ppsspp: GPU kernel driver $(basename "$f")"
done

chmod +x ppsspp-rocknix 2>/dev/null
if [ -n "$controlfolder" ]; then
  $GPTOKEYB "ppsspp-rocknix" &
  type pm_platform_helper >/dev/null 2>&1 && pm_platform_helper "$GAMEDIR/ppsspp-rocknix"
elif type set_kill >/dev/null 2>&1; then
  set_kill set "ppsspp-rocknix"
fi

./ppsspp-rocknix $args "$@"
echo "ppsspp: exited with code $?"

type pm_finish >/dev/null 2>&1 && pm_finish
