#!/bin/bash
# Exercise stop search, boarding, requested and end-of-service stops, and a through ride.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || { echo "No game executable at $exe"; exit 2; }
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Transit-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -BusReview -unattended -nosplash -NoP4 -NoSound -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
d=$(sed -n 's/.*BUS_OK //p' "$log"|tail -1|tr -d '\r')
[[ -d "$d" && -s "$d/Finder.png" && $(grep -c 'BUS_SHOT ' "$log") == 21 ]] || { echo "Check $log";exit 3; }
if grep -Eq 'BUS_FAIL|Failed to compile Material|Fatal error:|CITY_DATA_ERROR' "$log";then echo "Check $log";exit 4;fi
grep -q 'BUS_DATA legs 4340 lines 123 stops 2561 joins 2433' "$log"
for route in '708 stops 1' '271 stops 1' '104 stops 2';do grep -q "BUS_STOP $route" "$log";done
for run in {0..2};do
 for i in {0..6};do
  [[ -s "$d/Bus_${run}_$i.png" ]] || exit 5
 done
done
echo "Bus search and three boarding tests passed. Captures in $d"
