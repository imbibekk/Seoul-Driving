#!/bin/bash
# Test the default startup map, movement in every district, landmarks and travel map.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || { echo "No game executable at $exe"; exit 2; }
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/CityCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -MetroReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
result=$(sed -n 's/.*CITY_REVIEW_OK //p' "$log" | tail -1 | tr -d '\r')
[[ -d "$result" && $(grep -c 'CITY_TRAVEL ' "$log") == 25 ]] || { echo "City test failed. Check $log"; exit 3; }
for ((i=0;i<33;i++)); do
 printf -v name 'City_%02d.png' "$i"
 [[ -s "$result/$name" ]] || { echo "Missing $result/$name"; exit 4; }
done
echo "Verified all 25 districts, seven destinations and travel map. Captures in $result"
