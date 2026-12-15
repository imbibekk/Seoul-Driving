#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Season-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -SeasonReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*SEASON_OK 0 //p' "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'SEASON_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then exit 4;fi
grep -q 'SEASON_DATA 8784 24 11' "$log"
[[ $(grep -c 'SEASON_VIEW ' "$log") -eq 41 ]]
for ((i=0;i<41;++i));do
 printf -v file 'Season_%02d.png' "$i"
 [[ -s "$folder/$file" ]]
done
echo "Season verified in $folder"
