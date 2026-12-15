#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/BikeCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -BikeReview -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*BIKE_OK 25 0 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'BIKE_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'BIKE_RETURN ' "$log") -eq 25 ]]
for ((i=0;i<25;++i));do
 printf -v file '%02d.png' "$i"
 for scene in Dock Pedal Road Ride;do [[ -s "$folder/${scene}_$file" ]];done
done
echo "All 25 bicycle rides completed. Captures in $folder"
