#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Rail-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -RailReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
d=$(sed -n 's/.*RAIL_OK 20 //p' "$log" |tail -1|tr -d '\r')
if [[ ! -s "$d/Elevated.png" || $(grep -c 'RAIL_ARRIVAL ' "$log") != 20 ]] || grep -Eq 'RAIL_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then echo "Check $log";exit 4;fi
for id in {0..19};do
 printf -v i '%02d' "$id"
 for j in {0..7};do [[ -s "$d/Rail_${i}_$j.png" ]] || exit 5;done
done
echo "Verified twenty departures, arrivals and returns to the street. Captures in $d"
