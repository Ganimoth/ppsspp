#!/bin/bash
# Starts PPSSPP with the bundled malisx2 driver instead of the system's Vulkan driver, to compare the two.
# Goes next to PPSSPP.sh, which it runs. The log is also kept as ppsspp/log-malisx2.txt.

DIR="$(cd "$(dirname "$0")" && pwd)"

PPSSPP_VULKAN=malisx2 bash "$DIR/PPSSPP.sh" "$@"
EXIT=$?

# The launcher writes its log through tee, which may still be finishing
sleep 1
cp "$DIR/ppsspp/log.txt" "$DIR/ppsspp/log-malisx2.txt"
exit $EXIT
