#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.7}"
export SEOUL_QUICK_REVIEW=0
export SEOUL_EXIT_REVIEW=0
provided=0
for arg in "$@"; do
 case "$arg" in
  --quick) export SEOUL_QUICK_REVIEW=1 ;;
  --exit) export SEOUL_EXIT_REVIEW=1 ;;
  -*) echo 'Usage: bash Review.command [engine-directory] [--quick] [--exit]' >&2; exit 2 ;;
  *) if [[ $provided == 1 ]]; then echo 'Supply only one engine directory.' >&2; exit 2; fi
     provided=1; engine="$arg" ;;
 esac
done
engine="${engine%/}"
engine="${engine%/Engine}"
editor="$engine/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
if ! [[ -s Content/Seoul/Hongdae.umap && -x "$editor" ]]; then
 echo 'Run Prepare.command first.'
 exit 2
fi
export SEOUL_REVIEW_SCRIPT="$PWD/Tools/review.py"
args=("$PWD/Seoul.uproject" /Game/Seoul/Hongdae "-ExecCmds=py __import__('runpy').run_path(__import__('os').environ['SEOUL_REVIEW_SCRIPT'])" -nosplash)
if [[ "$SEOUL_EXIT_REVIEW" == 1 ]]; then
 mkdir -p Saved/Logs
 log="$PWD/Saved/Logs/SeoulReview-$(date +%Y%m%d-%H%M%S)-$$.log"
 "$editor" "${args[@]}" -unattended -NoSound -NoP4 "-abslog=$log"
 grep -q SEOUL_REVIEW_FINISHED "$log" || { echo "Review failed. See $log" >&2; exit 3; }
 grep SEOUL_REVIEW_FINISHED "$log"
else
 exec "$editor" "${args[@]}"
fi
