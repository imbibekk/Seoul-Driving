#!/bin/bash
# Each group freezes the car and NPCs to compare three lighting states.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || { echo "No game executable at $exe"; exit 2; }
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Lighting-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -LightReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
result=$(sed -n 's/.*LIGHT_REVIEW_OK //p' "$log" | tail -1 | tr -d '\r')
[[ -d "$result" && $(grep -c 'LIGHT_CAPTURE ' "$log") == 24 ]] || { echo "Lighting test failed. Check $log"; exit 3; }
if grep -Eq 'LIGHT_BAD|LIGHT_TIMEOUT|Failed to compile Material|Fatal error:' "$log";then exit 4;fi
for stop in 25 29 30 27 26 09 28 31;do
 for setting in 0 1 2;do
  [[ -s "$result/Time_${stop}_$setting.png" ]] || exit 5
 done
done
echo "Verified eight sets of three lighting states in $result"
