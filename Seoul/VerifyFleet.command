#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Fleet-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -FleetReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*FLEET_OK 0 //p' "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'FLEET_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then exit 4;fi
for k in 1 2 3;do
 grep -q "FLEET_DRIVE $k .* stopped 0.000" "$log"
 grep -q "FLEET_REVERSE $k contacts 0" "$log"
 for n in 0 1 2 3 4;do [[ -s "$folder/Fleet_${k}_$n.png" ]];done
done
echo "Fleet verified in $folder"
