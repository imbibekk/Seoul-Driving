#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Han-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -HanReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
d=$(sed -n 's/.*HAN_OK 15 //p' "$log" |tail -1|tr -d '\r')
if [[ ! -s "$d/Han.png" || $(grep -c 'HAN_LAUNCH ' "$log") != 15 ]] || ! grep -q 'HAN_PASSAGE metres 38054' "$log" || grep -Eq 'HAN_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then echo "Check $log";exit 4;fi
for id in {0..14};do
 printf -v i '%02d' "$id"
 for j in {0..2};do [[ -s "$d/Han_${i}_$j.png" ]] || exit 5;done
done
echo "Verified 15 launch sites, returns to driving and the 38.05 km route. Captures in $d"
