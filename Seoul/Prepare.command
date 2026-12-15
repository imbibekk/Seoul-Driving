#!/bin/bash
# Invoke directly, or supply a full path as the first argument.
set -euo pipefail
cd "$(dirname "$0")"
project="$PWD/Seoul.uproject"
engine="${1:-${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}}"
engine="${engine%/}"
engine="${engine%/Engine}"
build="$engine/Engine/Build/BatchFiles/Mac/Build.sh"
editor="$engine/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
if ! [[ -f "$build" && -x "$editor" ]]; then
 echo "UE5 was not found at $engine. Run ./Prepare.command '/path/to/UE_5.7' once it is installed."
 exit 2
fi
bash "$build" SeoulEditor Mac Development -Project="$project" -WaitMutex
mkdir -p Saved/Logs
if [[ ! -s Content/Seoul/Hongdae.umap ]]; then
 "$editor" "$project" /Engine/Maps/Entry "-ExecutePythonScript=$PWD/Tools/bake.py" -unattended -nosplash -NoSound -NoP4 "-abslog=$PWD/Saved/Logs/HongdaeImport.log"
 grep -q SEOUL_BAKE_OK Saved/Logs/HongdaeImport.log || { echo 'Import incomplete. Check Saved/Logs/HongdaeImport.log'; exit 3; }
fi
"$editor" "$project" /Game/Seoul/Hongdae "-ExecutePythonScript=$PWD/Tests/editor.py" -unattended -nosplash -NoSound -NoP4 "-abslog=$PWD/Saved/Logs/SeoulCheck.log"
grep -q SEOUL_MAP_OK Saved/Logs/SeoulCheck.log || { echo 'Map inspection failed. Check Saved/Logs/SeoulCheck.log'; exit 4; }
if [[ "${2:-}" == --build-only ]]; then exit 0; fi
exec "$editor" "$project" /Game/Seoul/City
