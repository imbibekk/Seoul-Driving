#!/bin/bash
# Exercise an entire signal cycle and both sidewalks at three different road widths.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || { echo "No game executable at $exe"; exit 2; }
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Walk-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -CrossReview -unattended -nosplash -NoP4 -NoSound -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
d=$(sed -n 's/.*SIDEWALK_OK .* yieldTicks [0-9]* //p' "$log" | tail -1 | tr -d '\r')
if [[ ! -d "$d" || $(grep -c 'SIDEWALK_DETAILS ' "$log") != 3 ]] || grep -Eq 'SIDEWALK_FAIL|Failed to compile Material|Fatal error:' "$log"; then
 echo "Check $log"
 exit 3
fi
for site in 16 21 00; do
 for phase in 0 1 2 3 4 5; do
  file="$d/Bank_${site}_$phase.png"
  [[ -s "$file" ]] || { echo "Missing $file"; exit 4; }
 done
done
grep 'SIDEWALK_DETAILS' "$log"
echo "Crossings verified. Captures in $d"
