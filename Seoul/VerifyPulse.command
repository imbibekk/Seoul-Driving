#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Activity-$(date +%Y%m%d-%H%M%S)-$$.log"
"$app/Contents/MacOS/Seoul" -PulseReview -unattended -NoSound -NoP4 -nosplash -windowed -ResX=1600 -ResY=900 > "$log" 2>&1
d=$(sed -n 's/.*PULSE_OK 12 //p' "$log"|tail -1|tr -d '\r')
[[ -d "$d" && $(grep -c 'PULSE_RESULT ' "$log") == 12 ]] || { echo "Check $log";exit 2; }
if grep -Eq 'PULSE_FAIL|SURVEY_MISMATCH|CITY_TILE_BAD|CITY_DATA_ERROR|Failed to compile Material|Fatal error:' "$log";then echo "Check $log";exit 3;fi
for ((i=0;i<12;i++));do printf -v file 'Pulse_%02d.png' "$i";test -s "$d/$file";done
echo "12 activity scenes verified in $d"
