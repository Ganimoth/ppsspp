#!/bin/bash
# Assembles the PortMaster port folder and zip from the finished build. See BUILDING.md.
set -e
cd "$(dirname "$0")/.."
B=build-handheld
VK="${MALISX2_PORT:?set MALISX2_PORT to a port folder with malisx2, the Vulkan loader and vkprobe}"
P=$B/port/ppsspp
STRIP=aarch64-linux-gnu-strip

rm -rf $B/port
mkdir -p $P/libs.aarch64 $P/licenses $P/patches $P/roms
$STRIP -o $P/ppsspp.aarch64 $B/emu/PPSSPPSDL
$STRIP -o $P/libs.aarch64/libSDL3.so.0 $B/deps/sdl3/lib/libSDL3.so.0
$STRIP -o $P/libs.aarch64/libSDL3_ttf.so.0 $B/deps/sdl3/lib/libSDL3_ttf.so.0
cp -r $B/emu/assets $P/
mkdir $P/assets/fonts
cp portmaster/fonts/*.ttf $P/assets/fonts/
cp portmaster/fonts/licenses/* $P/licenses/
cp portmaster/port/PPSSPP.sh $B/port/
cp portmaster/port/ppsspp/* $P/
touch $P/roms/.keep

cp -r "$VK/malisx2" "$VK/libs.aarch64.vulkan-loader" "$VK/vkprobe.aarch64" $P/
cp portmaster/malisx2/malisx2_icd.json $P/malisx2/
cp "$VK"/licenses/LICENSE.{malisx2,vulkan-loader,libdrm}.txt $P/licenses/

cp LICENSE.TXT $P/licenses/LICENSE.ppsspp.txt
cp ext/ffmpeg/COPYING.LGPLv2.1 $P/licenses/LICENSE.FFmpeg-LGPLv2.1.txt
cp $B/deps/SDL_ttf/LICENSE.txt $P/licenses/LICENSE.SDL3_ttf.txt
# The SDL3 shim is under the same license, with SDL's own copyright line
cp $B/deps/sdl3/share/licenses/SDL3/LICENSE.txt $P/licenses/LICENSE.SDL3.txt
cp $B/deps/SDL_ttf/external/freetype/docs/FTL.TXT $P/licenses/LICENSE.FreeType.txt
cp $B/deps/SDL_ttf/external/harfbuzz/COPYING $P/licenses/LICENSE.HarfBuzz.txt

cp portmaster/sdl3-shim/*.patch $P/patches/
# The changes to PPSSPP itself, without the packaging
git diff v2.0.2 HEAD -- . ':!portmaster' > $P/patches/ppsspp-2.0.2-handheld.patch

chmod +x $B/port/PPSSPP.sh $P/ppsspp.aarch64 $P/vkprobe.aarch64
python3 -I - $B/port $B/ppsspp-pm-v2.0.2.zip <<'PY'
import os, sys, zipfile
root, out = sys.argv[1:]
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for folder, dirs, files in os.walk(root):
        dirs.sort()
        for name in sorted(files):
            path = os.path.join(folder, name)
            z.write(path, os.path.relpath(path, root))
PY
ls -la $B/ppsspp-pm-v2.0.2.zip
