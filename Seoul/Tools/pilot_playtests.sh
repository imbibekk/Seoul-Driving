#!/bin/bash
# Repeat the packaged game's street checks, menu traffic or changed Yonsei trips.
set -euo pipefail
tools="$(cd "$(dirname "$0")" && pwd)"
cd "$tools/.."
python="${PYTHON:-python3}"
: "${SEOUL_APP:?absolute path to Seoul.app}" "${DEST:?choose a fresh absolute directory for this run}"
name="${1:-streets}"
case "$name" in streets|menu|yonsei|all) ;; *) echo 'Choose streets, menu, yonsei or all.' >&2;exit 2;; esac
[[ "$DEST" = /* && "$SEOUL_APP" = /* && ! -e "$DEST" ]] || { echo 'Use an absolute app path and an unused absolute directory.' >&2;exit 2; }
[[ -x "$SEOUL_APP/Contents/MacOS/Seoul" ]] || { echo 'Packaged game is missing.' >&2; exit 2; }
mkdir -p "$DEST"
export U="$DEST/logs" trial="$SEOUL_APP"
export gp="$HOME/Library/Containers/com.YourCompany.Seoul/Data/Library/Application Support/Epic/Seoul/Saved/GroundingProof/$(uuidgen)"
export PYTHONPATH="$tools${PYTHONPATH:+:$PYTHONPATH}"
mkdir -p "$U" "$gp"
printf '%s\n' "$gp" >"$DEST/Saves.txt"
places="$PWD/Reference/Pilot/VisitorDrives.json"
runner="$tools/pilot_replay.sh"
label=proof
shasum -a 256 "$trial/Contents/MacOS/Seoul" > "$DEST/Game.sha256"
if [[ "$name" = streets || "$name" = all ]]; then
  for audit in SeoriReview SinwolReview SamilReview JongnoReview ShelterReview CrossingFitReview PaintAudit UtilityReview DongReview HumpReview DividerReview StreetLevelReview StreetFitReview BusMarkReview GroundingReview; do
    echo "Checking $audit"
    bash "$runner" "$label-$audit" -nullrhi "-$audit"
  done
fi
if [[ "$name" != yonsei ]]; then
  bash "$runner" "$label-all" -nullrhi -VisitorReview -AllVisitorOrigins
  sourceDir="$gp/$label-all/Saved"
  [[ $(find "$sourceDir" -name 'Visitor-??-??.csv' | wc -l) -eq 286 ]] || { echo 'Incomplete trace export.' >&2;exit 1; }
  echo "Route traces saved under $sourceDir"
fi
if [[ "$name" = menu || "$name" = all ]]; then
  "$python" - "$places" > "$DEST/Schedule.txt" <<'PY'
import json,sys
from pathlib import Path
data=json.loads(Path(sys.argv[1]).read_bytes())
starts='+'.join(str(s['index'])for s in data['origins'])
for g in [*data['places'],data['campus']]:
    print(g['index'],starts)
PY
  while read -r goal starts; do
    bash "$runner" "${label}drive-$goal" -nullrhi -PilotTraffic -PilotFleet -VisitorCases "-PilotGoal=$goal" "-PilotCases=$starts"
  done < "$DEST/Schedule.txt"
  bash "$runner" "$label-return" -nullrhi -PilotTraffic -PilotFleet -VisitorCases \
    -PilotGoal=1734 -PilotCases=2230+2305+3214+7718+7866+8352+17236+22653
  "$python" "$tools/pilot_sinwol_verify.py" --log "$U/$label-return.log" --app "$trial" \
    --places "$places" --manifest "$PWD/Reference/Pilot/Sinwol.json" --output "$DEST"
  bash "$runner" "$label-reverse" -nullrhi -PilotTraffic -PilotFleet -VisitorCases \
    -PilotGoal=1727 -PilotCases=2019+2305+3214
  "$python" "$tools/pilot_seoripul_verify.py" --log "$U/$label-reverse.log" --app "$trial" \
    --places "$places" --manifest "$PWD/Reference/Pilot/Seoripul.json" --output "$DEST"
  "$python" "$tools/pilot_visitor_verify.py" --logs "$U" --places "$places" --source "$sourceDir" --output "$DEST" --app "$trial" --label "$label"
fi
if [[ "$name" = yonsei || "$name" = all ]]; then
  changes="${CHANGES:-$PWD/Reference/Pilot/Grounding/Yonsei changes.csv}"
  "$python" "$tools/pilot_samil_verify.py" --app "$trial" --logs "$U" --changes "$changes" --runner "$runner" --label "$label" --output "$DEST" --jobs "${JOBS:-2}"
fi
shasum -a 256 -c "$DEST/Game.sha256"
echo "Verified $name. Reports are in $DEST."
