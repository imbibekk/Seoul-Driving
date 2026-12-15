#!/bin/bash
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
check=$(mktemp -d "${TMPDIR:-/tmp}/seoul-cameras.XXXXXXXX")
trap 'rm -f "$check/frames"; rmdir "$check"' EXIT
/usr/bin/xcrun --sdk macosx clang -O2 -fobjc-arc -framework Foundation -framework CoreGraphics -framework ImageIO "$here/inspect_frames.m" -o "$check/frames"
"$check/frames" "$@"
