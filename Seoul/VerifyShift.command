#!/bin/bash
# Exercise the city pawn in two passes. Neither writes to the player's records.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || { echo "No game executable at $exe"; exit 2; }
mkdir -p Saved/Logs
for variant in All Foot;do
 log="$PWD/Saved/Logs/Shift-$variant-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-ShiftReview -windowed -ResX=1280 -ResY=720 -NoSound -NoP4 -nosplash -unattended)
 if [[ "$variant" == All ]];then args+=(-AllOrders -ShiftTraffic);fi
 "$exe" "${args[@]}" > "$log" 2>&1
 if grep -Eq 'SHIFT_BLOCK|SHIFT_FAIL|SHIFT_INCOMPLETE|Fatal error:|CITY_DATA_ERROR|Failed to compile Material' "$log";then echo "Check $log";exit 3;fi
 if [[ "$variant" == All ]];then
  grep -q 'SHIFT_AUDIT_OK 75 traffic 1' "$log"
  [[ $(grep -c 'SHIFT_PATH ' "$log") == 75 ]] || exit 4
  echo "75 delivery routes verified"
 else
  d=$(sed -n 's/.*SHIFT_OK //p' "$log"|tail -1|tr -d '\r')
  [[ -d "$d" && $(grep -c 'SHIFT_DELIVERED ' "$log") == 4 ]] || { echo "Check $log";exit 5; }
  for run in 36 46 18 45;do
   grep -q "SHIFT_DELIVERED $run " "$log"
   for i in {0..8};do
    [[ -s "$d/Shift_${run}_$i.png" ]] || exit 6
   done
  done
  echo "Four rendered courier scenarios verified. Captures in $d"
 fi
done
