#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Address-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -AddressReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*ADDRESS_OK 55034 //p' "$log"|tail -1|tr -d '\r')
if grep -Eq 'ADDRESS_FAIL|Fatal error:|Failed to compile Material|CITY_TILE_BAD|CITY_DATA_ERROR' "$log";then exit 4;fi
[[ $(grep -c 'ADDRESS_VISIT ' "$log") -eq 25 && -s "$folder/AddressMap.png" ]] || { echo "Check $log";exit 3; }
grep -q 'ADDRESS_ROUTE' "$log"
echo "Checked 25 game codes and a route in $folder"
