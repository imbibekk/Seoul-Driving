#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Cockpit-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -CockpitReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*COCKPIT_OK 0 //p' "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'COCKPIT_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'COCKPIT_VIEW ' "$log") -eq 29 ]]
for ((i=0;i<29;++i));do
 printf -v file 'Seat_%02d.png' "$i"
 [[ -s "$folder/$file" ]]
done
echo "Cockpit verified in $folder"
