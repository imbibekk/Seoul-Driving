#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/ParkCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -ParkReview -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*WOOD_OK 25 0 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'WOOD_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'WOOD_TRAVEL ' "$log") -eq 25 ]]
for ((i=0;i<25;++i));do
 printf -v file '%02d.png' "$i"
 for scene in Trail Stride Eye Fall Winter;do [[ -s "$folder/${scene}_$file" ]];done
done
echo "All 25 park walks completed. Captures in $folder"
