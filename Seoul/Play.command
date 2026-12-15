#!/bin/bash
# Run Seoul in a game window. Build the first time or after a source edit.
set -euo pipefail
cd "$(dirname "$0")"
engine="${1:-${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}}"
engine="${engine%/}"
engine="${engine%/Engine}"
editor="$engine/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
module=Binaries/Mac/UnrealEditor-Seoul.dylib
if [[ ! -x "$editor" || ! -s "$module" || ! -s Content/Seoul/Hongdae.umap || ! -s Saved/Logs/SeoulCheck.log ]] ||
   ! grep -q SEOUL_MAP_OK Saved/Logs/SeoulCheck.log ||
   [[ -n "$(find Source -type f -newer "$module" -print -quit)" ]]; then
 bash Prepare.command "$engine" --build-only
fi
exec "$editor" "$PWD/Seoul.uproject" /Game/Seoul/City -game -windowed -ResX=1440 -ResY=810 -nosplash -NoP4
