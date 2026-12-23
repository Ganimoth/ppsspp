#!/bin/bash
# Starts DavPSP with the bundled malisx2 driver instead of the system's Vulkan driver, to compare the two.
# Goes next to DavPSP.sh, which it runs. The log is also kept as davpsp/log-malisx2.txt.

DIR="$(cd "$(dirname "$0")" && pwd)"

DAVPSP_VULKAN=malisx2 bash "$DIR/DavPSP.sh" "$@"
EXIT=$?

# The launcher writes its log through tee, which may still be finishing
sleep 1
cp "$DIR/davpsp/log.txt" "$DIR/davpsp/log-malisx2.txt"
exit $EXIT
