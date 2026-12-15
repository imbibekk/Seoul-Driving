#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/BikeLinks-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -BikeLinks -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*BIKE_LINKS_OK 25 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'BIKE_FAIL|BIKE_RETRY|missing bUsedWithInstancedStaticMeshes|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'BIKE_LINK ' "$log") -eq 25 ]]
[[ $(grep -c 'BIKE_DOCKED ' "$log") -eq 25 ]]
for ((i=0;i<25;++i));do
 printf -v file '%02d.png' "$i"
 for scene in Finish;do [[ -s "$folder/${scene}_$file" ]];done
done
echo "All 25 station pairs completed. Captures in $folder"
