#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/CoffeeCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -CoffeeReview -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*BREW_OK 25 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'BREW_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
for mark in BREW_IN BREW_SERVED BREW_OUT;do [[ $(grep -c "$mark " "$log") -eq 25 ]]; done
grep -q 'BREW_SERVED 24 25' "$log" 
for ((i=0;i<25;++i));do
 printf -v file '%02d.png' "$i"
 for scene in Front Inside Evening Street Art Bakes Serve;do [[ -s "$folder/${scene}_$file" ]];done
done
echo "All 25 café visits completed. Captures in $folder"
