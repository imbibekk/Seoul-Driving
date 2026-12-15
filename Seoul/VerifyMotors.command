#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/MotorCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -MotorReview -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n "s/.*MOTOR_OK 6 0 //p" "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'MOTOR_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'MOTOR_RIG ' "$log") -eq 6 ]]
for ((i=0;i<6;++i));do
 printf -v file '%02d.png' "$i"
 for scene in Body Rim Roll Rear;do [[ -s "$folder/${scene}_$file" ]];done
done
echo "All 6 driving checks completed. Captures in $folder"
