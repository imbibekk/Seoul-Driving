#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
for pass in 0 1;do
 log="$PWD/Saved/Logs/Palaces$pass-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-PalaceReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720)
 if [[ $pass == 1 ]];then args+=(-EarlierPalace);fi
 "$exe" "${args[@]}" > "$log" 2>&1
 folder=$(sed -n "s/.*PALACE_OK $pass 0 //p" "$log" |tail -1|tr -d '\r')
 [[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
 if grep -Eq 'PALACE_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
 [[ $(grep -c 'PALACE_STOP ' "$log") -eq 12 ]]
 if [[ $pass == 0 ]];then [[ $(grep -c 'PALACE_WALK ' "$log") -eq 12 ]];fi
 for ((i=0;i<12;++i));do
  printf -v file '%02d.png' "$i"
  [[ -s "$folder/Hall_$file" && -s "$folder/Sky_$file" ]]
  if [[ $pass == 0 ]];then [[ -s "$folder/Night_$file" && -s "$folder/Walk_$file" ]];fi
 done
 echo "Checked 12 heritage stops · pass $pass in $folder"
done
