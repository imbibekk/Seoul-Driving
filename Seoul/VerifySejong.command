#!/bin/bash
# Check both revolving doors, the shared lobby path, terrace height and matched camera views.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || { echo "No game executable at $exe"; exit 2; }
mkdir -p Saved/Logs
for variant in Streets Earlier; do
 log="$PWD/Saved/Logs/Court-$variant-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-CornerReview -unattended -nosplash -NoP4 -NoSound -windowed -ResX=1280 -ResY=720)
 views=8
 if [[ "$variant" == Earlier ]]; then args+=(-BeforeCorner);views=3;fi
 "$exe" "${args[@]}" > "$log" 2>&1
 d=$(sed -n 's/.*COURT_OK frames [0-9]* base [01] //p' "$log" |tail -1|tr -d '\r')
 [[ -d "$d" && $(grep -c 'COURT_SHOT ' "$log") == $((views*3)) ]] || { echo "Check $log";exit 3; }
 if grep -Eq 'COURT_FAIL|Failed to compile Material|Fatal error:|CITY_DATA_ERROR' "$log";then echo "Check $log";exit 4;fi
 if [[ "$variant" == Streets ]];then
  [[ $(grep -c 'COURT_DOOR ' "$log") == 4 && $(grep -c 'CORNER_MESH ' "$log") == 3 ]] && grep -q 'COURT_TERRACE z 0.907' "$log" || exit 5
 fi
 for ((i=0;i<views;i++));do
  for setting in 0 1 2;do
   [[ -s "$d/Court_0${i}_$setting.png" ]] || exit 6
  done
 done
 echo "$variant verified. Captures in $d"
done
