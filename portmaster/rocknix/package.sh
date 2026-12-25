#!/bin/bash
# Assembles the ROCKNIX port folder and zip from the finished build. See BUILDING.md.
set -e
cd "$(dirname "$0")/../.."
B=build-rocknix
P=$B/port/ppsspp-rocknix
STRIP=aarch64-linux-gnu-strip
TTF=build-handheld/deps/SDL_ttf

rm -rf $B/port
mkdir -p $P/libs/fallback $P/licenses $P/patches
$STRIP -o $P/ppsspp-rocknix $B/emu/PPSSPPSDL
$STRIP -o $P/libs/fallback/libSDL3.so.0 $B/deps/prefix/lib/libSDL3.so.0
$STRIP -o $P/libs/libSDL3_ttf.so.0 $B/deps/prefix/lib/libSDL3_ttf.so.0
cp -r $B/emu/assets $P/
mkdir $P/assets/fonts
cp portmaster/fonts/*.ttf $P/assets/fonts/
cp portmaster/fonts/licenses/* $P/licenses/
cp portmaster/rocknix/port/PPSSPP-ROCKNIX.sh $B/port/
cp portmaster/rocknix/port/ppsspp-rocknix/* $P/

cp LICENSE.TXT $P/licenses/LICENSE.ppsspp.txt
cp ext/ffmpeg/COPYING.LGPLv2.1 $P/licenses/LICENSE.FFmpeg-LGPLv2.1.txt
cp $B/deps/SDL3-3.4.10/LICENSE.txt $P/licenses/LICENSE.SDL3.txt
cp $TTF/LICENSE.txt $P/licenses/LICENSE.SDL3_ttf.txt
cp $TTF/external/freetype/docs/FTL.TXT $P/licenses/LICENSE.FreeType.txt
cp $TTF/external/harfbuzz/COPYING $P/licenses/LICENSE.HarfBuzz.txt

# The changes to PPSSPP itself, without the packaging
git diff v2.0.2 HEAD -- . ':!portmaster' > $P/patches/ppsspp-2.0.2-handheld.patch

chmod +x $B/port/PPSSPP-ROCKNIX.sh $P/ppsspp-rocknix
python3 -I - $B/port $B/ppsspp-rocknix-v2.0.2.zip <<'PY'
import os, sys, zipfile
root, out = sys.argv[1:]
with zipfile.ZipFile(out, 'w', zipfile.ZIP_DEFLATED, compresslevel=9) as z:
    for folder, dirs, files in os.walk(root):
        dirs.sort()
        for name in sorted(files):
            path = os.path.join(folder, name)
            z.write(path, os.path.relpath(path, root))
PY
ls -la $B/ppsspp-rocknix-v2.0.2.zip
