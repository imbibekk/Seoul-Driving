#!/bin/bash
# Test only the selected packaged app. UserDir keeps these runs away from player saves.
set -euo pipefail
: "${U:?directory for logs}" "${trial:?path to the packaged Seoul.app}"
gp="${gp:-$HOME/Library/Containers/com.YourCompany.Seoul/Data/Library/Application Support/Epic/Seoul/Saved/GroundingProof}"
label=${1:-}
[[ "$label" =~ ^[a-zA-Z0-9_-]+$ && "$U" = /* && "$gp" = /* ]] || { echo 'Use a simple case name and absolute log directories.' >&2; exit 2; }
[[ -x "$trial/Contents/MacOS/Seoul" ]] || { echo 'Missing packaged game.' >&2;exit 2; }
shift
mkdir -p "$U"
testDir="$gp/$label";mkdir -p "$testDir"
"$trial/Contents/MacOS/Seoul" /Game/Seoul/City -game -FieldData -SeoulHour=3056 -NoP4 -NoScreenMessages -nosplash -FullStdOutLogOutput -stdout -NoLoadingScreen -NoAnalytics -NoLiveCoding -notracethreading -traceautostart=false -notraceserver -unattended -NoSound -NoPause -NoCrashDialog -UserDir="$testDir" "$@" > "$U/$label.log" 2>&1 || { tail -12 "$U/$label.log";exit 1; }
grep -E '(CROSSING_CAMERA|LogTemp: Error:|_FAIL|PILOT_TRIP_END|PILOT_CHECKS|_OK[[:space:]]?|VISITOR_NAV|CROSSING_GROUND_EVALUATED)' "$U/$label.log" |tail -10|cut -c48-300 || true
if grep -Eq '(CITY_DATA_ERROR|_FAIL|Fatal error:|LogTemp: Error:|Assertion failed:|Ensure condition failed:|Unhandled Exception:)' "$U/$label.log"; then exit 2; fi
grep -q 'LogExit: Exiting\.' "$U/$label.log" || { echo "Incomplete session $label" >&2; exit 3; }


