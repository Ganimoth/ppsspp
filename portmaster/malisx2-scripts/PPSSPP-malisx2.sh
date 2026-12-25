#!/bin/bash
# PPSSPP with the bundled malisx2 Vulkan driver, for testing it against the system's driver.
# Uses the files, settings and saves of the normal port in ports/ppsspp.

XDG_DATA_HOME=${XDG_DATA_HOME:-$HOME/.local/share}

if [ -d "/opt/system/Tools/PortMaster/" ]; then
  controlfolder="/opt/system/Tools/PortMaster"
elif [ -d "/opt/tools/PortMaster/" ]; then
  controlfolder="/opt/tools/PortMaster"
elif [ -d "$XDG_DATA_HOME/PortMaster/" ]; then
  controlfolder="$XDG_DATA_HOME/PortMaster"
else
  controlfolder="/roms/ports/PortMaster"
fi

source $controlfolder/control.txt
[ -f "${controlfolder}/mod_${CFW_NAME}.txt" ] && source "${controlfolder}/mod_${CFW_NAME}.txt"

get_controls

GAMEDIR="/$directory/ports/ppsspp"
CONFDIR="$GAMEDIR/conf/ppsspp/PSP/SYSTEM"
BINARY="ppsspp.${DEVICE_ARCH}"
LOADER="$GAMEDIR/libs.${DEVICE_ARCH}.vulkan-loader"

cd "$GAMEDIR"

> "$GAMEDIR/log-malisx2.txt" && exec > >(tee "$GAMEDIR/log-malisx2.txt") 2>&1

mkdir -p "$CONFDIR" "$GAMEDIR/roms"
chmod +x "$GAMEDIR/$BINARY" "$GAMEDIR/vkprobe.${DEVICE_ARCH}" 2>/dev/null

# First run: open the game browser on the port's roms folder
[ -f "$CONFDIR/ppsspp.ini" ] || printf '[General]\nCurrentDirectory = %s\n[Sound]\nExtraAudioBuffering = True\nAudioBufferSize = 1024\n' "$GAMEDIR/roms" > "$CONFDIR/ppsspp.ini"
[ -f "$CONFDIR/controls.ini" ] || cp "$GAMEDIR/controls.default.ini" "$CONFDIR/controls.ini"
# Forget earlier Vulkan failures, or the emulator starts with GLES
rm -f "$CONFDIR/FailedGraphicsBackends.txt"

# malisx2 needs libdrm and libgbm: use the bundled ones only where the firmware has none
have_lib() {
  local dir IFS=:
  for dir in $LD_LIBRARY_PATH /usr/lib /usr/lib64 /lib /lib64 /usr/lib/aarch64-linux-gnu /lib/aarch64-linux-gnu; do
    [ -n "$dir" ] && [ -e "$dir/$1" ] && return 0
  done
  ldconfig -p 2>/dev/null | grep -qE "^[[:space:]]+$1 "
}
LIBS="$LOADER:$GAMEDIR/libs.${DEVICE_ARCH}"
have_lib libdrm.so.2 || LIBS="$GAMEDIR/malisx2/libs/drm:$LIBS"
have_lib libgbm.so.1 || LIBS="$GAMEDIR/malisx2/libs/gbm:$LIBS"

export LD_LIBRARY_PATH="$LIBS:$LD_LIBRARY_PATH"
export SDL_GAMECONTROLLERCONFIG="$sdl_controllerconfig"
export XDG_CONFIG_HOME="$GAMEDIR/conf"
# The bundled SDL3 is a shim over the firmware's SDL2
export SDL_VIDEO_DRIVER=sdl2
export SDL3SHIM_HIDE_CURSOR=1

# Only malisx2: the Vulkan loader ignores the system's drivers and layers
export VK_DRIVER_FILES="$GAMEDIR/malisx2/malisx2_icd.json"
export VK_ICD_FILENAMES="$VK_DRIVER_FILES"
export VK_LOADER_LAYERS_DISABLE='~implicit~'
unset VK_ADD_DRIVER_FILES
export PPSSPP_VULKAN_LIBRARY="$LOADER/libvulkan.so.1"
export PPSSPP_VULKAN_CHECKED=1

# Stop here if malisx2 doesn't work, so that the test never runs on another driver
if ! "$GAMEDIR/vkprobe.${DEVICE_ARCH}" --display; then
  echo "malisx2 doesn't work on this system, not starting PPSSPP"
  sleep 1
  pm_finish
  exit 1
fi

$GPTOKEYB "$BINARY" &
pm_platform_helper "$GAMEDIR/$BINARY"
./$BINARY --graphics=vulkan "$@"

pm_finish
