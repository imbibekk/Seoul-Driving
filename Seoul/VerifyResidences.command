#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
for pass in 0 1;do
 log="$PWD/Saved/Logs/Residences$pass-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-EstateReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720)
 if [[ $pass == 1 ]];then args+=(-EarlierHomes);fi
 "$exe" "${args[@]}" > "$log" 2>&1
 folder=$(sed -n "s/.*RESIDENCE_OK $pass 0 //p" "$log" |tail -1|tr -d '\r')
 [[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
 if grep -Eq 'RESIDENCE_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
 [[ $(grep -c 'RESIDENCE_STOP ' "$log") -eq 25 ]]
 for ((i=0;i<25;++i));do
  printf -v file '%02d.png' "$i"
  [[ -s "$folder/Wall_$file" && -s "$folder/Roof_$file" ]]
 done
 echo "Checked 25 apartment stops and roofs · pass $pass in $folder"
done
