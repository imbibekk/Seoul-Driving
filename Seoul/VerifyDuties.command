#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/DutyCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -DutyReview -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*DUTY_OK 25 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'DUTY_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c "DUTY_DONE " "$log") -eq 25 ]]
[[ $(grep -c "DUTY_CALL " "$log") -eq 75 ]]
[[ $(grep -c "DUTY_EXCHANGE " "$log") -eq 25 ]]
for ((i=0;i<25;++i));do
 printf -v file '%02d.png' "$i"
 for scene in Board Drive Cab Stop Result;do [[ -s "$folder/${scene}_$file" ]];done
done
echo "25 driver shifts completed. Captures in $folder"
