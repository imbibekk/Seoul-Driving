#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
for run in Footwork Original;do
 args=(-ShoeReview -CrowdReview -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720)
 if [[ $run == Original ]]; then args+=(-OriginalShoes);fi
 log="$PWD/Saved/Logs/$run-$(date +%Y%m%d-%H%M%S)-$$.log"
 "$exe" "${args[@]}" > "$log" 2>&1
 folder=$(sed -n "s/.*CROWD_OK 25 //p" "$log"|tail -1|tr -d '\r')
 [[ -d "$folder" ]] || { echo "Check $log";exit 3; }
 if grep -Eq 'CROWD_FAIL|LAST_FAILED|SHOE_MATERIAL_MISSING|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
 [[ $(grep -c "CROWD_PASS " "$log") -eq 25 && $(grep -c "SHOE_VIEW " "$log") -eq 100 ]]
 if [[ $run == Footwork ]];then [[ $(grep -c "CONTACT_TEST " "$log") -eq 25 ]];fi
 for ((i=0;i<25;++i));do
  printf -v file '%02d.png' "$i"
  for scene in Turn Pass Above After;do [[ -s "$folder/${scene}_$file" ]];done
 done
 echo "25 $run encounters completed. Captures in $folder"
done
