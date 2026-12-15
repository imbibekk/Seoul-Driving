#!/bin/bash
# Reverse between parked cars on the packaged map using standard game inputs.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Parking-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -ParkingReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*PARK_OK 25 //p' "$log" |tail -1|tr -d '\r')
if [[ ! -d "$folder" || $(grep -c 'PARK_TRIAL ' "$log") != 50 ]] || grep -Eq 'PARK_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then echo "Check $log";exit 4;fi
[[ $(grep -Ec 'step 344 .* contact 0 cars [1-9][0-9]* fit 1' "$log") == 25 ]] || exit 5
[[ $(grep -Ec 'PARK_INPUT_SCORE [0-9]+ (9[789]|100)' "$log") == 25 ]] || exit 7
for ((i=0;i<25;i++));do
 for j in 0 1 2 3;do
  printf -v shot 'Bay_%02d_%d.png' "$i" "$j"
  [[ -s "$folder/$shot" ]] || exit 6
 done
done
echo "Parking checks passed in 25 districts. Captures in $folder"
