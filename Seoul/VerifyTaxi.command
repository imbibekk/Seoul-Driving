#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/TaxiCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -TaxiReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*TAXI_OK 75 0 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'TAXI_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'TAXI_RIDE ' "$log") -eq 75 ]]
for ((i=0;i<25;++i));do
 printf -v file 'Pickup_%02d.png' "$i"
 [[ -s "$folder/$file" ]]
done
echo "All 75 rides completed. Captures in $folder"
