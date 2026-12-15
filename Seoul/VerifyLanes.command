#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
mkdir -p Saved/Logs
mode=${2:-current}
flags=()
prior=0
if [[ "$mode" == earlier ]];then flags=(-BeforeRegister);prior=1;fi
log="$PWD/Saved/Logs/LocalWalks-$mode-$(date +%Y%m%d-%H%M%S)-$$.log"
"$app/Contents/MacOS/Seoul" -LaneReview ${flags[@]+"${flags[@]}"} -unattended -NoSound -NoP4 -nosplash -windowed -ResX=1440 -ResY=810 > "$log" 2>&1
d=$(sed -n "s/.*LANES_OK 50 prior $prior //p" "$log"|tail -1|tr -d '\r')
[[ -d "$d" && $(grep -c 'LANE_FRAME ' "$log") == 50 ]] || { echo "Check $log";exit 2; }
if grep -Eq 'LANE_FAIL|DISTRICT_.*FAIL|SURVEY_MISMATCH|CITY_TILE_BAD|CITY_DATA_ERROR|Failed to compile Material|Fatal error:' "$log";then echo "Check $log";exit 3;fi
for ((i=0;i<50;i++));do printf -v file 'Lane_%02d.png' "$i";test -s "$d/$file";done
echo "Verified 50 $mode views in $d"
