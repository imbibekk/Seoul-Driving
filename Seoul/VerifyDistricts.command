#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
mkdir -p Saved/Logs
mode=${2:-current}
flags=()
prior=0
if [[ "$mode" == earlier ]];then flags=(-BeforeDistricts);prior=1;fi
log="$PWD/Saved/Logs/Districts-$mode-$(date +%Y%m%d-%H%M%S)-$$.log"
"$app/Contents/MacOS/Seoul" -DistrictReview ${flags[@]+"${flags[@]}"} -unattended -NoSound -NoP4 -nosplash -windowed -ResX=1440 -ResY=810 > "$log" 2>&1
d=$(sed -n "s/.*DISTRICT_OK 100 prior $prior //p" "$log"|tail -1|tr -d '\r')
[[ -d "$d" && $(grep -c 'DISTRICT_FRAME ' "$log") == 100 ]] || { echo "Check $log";exit 2; }
if grep -Eq 'DISTRICT_.*FAIL|SURVEY_MISMATCH|CITY_TILE_BAD|CITY_DATA_ERROR|Failed to compile Material|Fatal error:' "$log";then echo "Check $log";exit 3;fi
for ((i=0;i<100;i++));do printf -v file 'District_%02d.png' "$i";test -s "$d/$file";done
echo "Verified 100 $mode views in $d"
