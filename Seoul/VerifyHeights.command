#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/HeightCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -HeightReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*HEIGHT_OK 25 0 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'HEIGHT_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'HEIGHT_WALK ' "$log") -eq 25 ]]
for ((i=0;i<25;++i));do
 printf -v file '%02d.png' "$i"
 for scene in Garden District Walk View Night;do [[ -s "$folder/${scene}_$file" ]];done
done
echo "All 25 roof walks completed. Captures in $folder"
