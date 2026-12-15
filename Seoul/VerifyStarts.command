#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/CheckStarts-$(date +%Y%m%d-%H%M%S)-$$.log"
"$app/Contents/MacOS/Seoul" -LaneStarts -unattended -NoSound -NoP4 -nosplash -windowed -ResX=720 -ResY=420 > "$log" 2>&1
n=$(awk '/ROUTES_DONE /{print $NF}' "$log")
[[ $n -ge 25 && $(grep -c 'ROUTE_TRY' "$log") == "$n" ]] || { echo "Missing starts. Check $log"; exit 1; }
if grep -Eq 'CITY_TILE_BAD|CITY_DATA_ERROR|Failed to compile Material|Fatal error' "$log";then echo "Check $log";exit 2;fi
awk '/ROUTE_TRY/ && (/ready 0/ || $NF+0<0.24){print;bad++}END{exit bad>0}' "$log"
echo "Movement confirmed at $n starting points"
