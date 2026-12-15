#!/bin/bash
# Replay the same 16 cameras in the shipping scene and the baseline renderer.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
mkdir -p Saved/Logs
for variant in Current Previous;do
 log="$PWD/Saved/Logs/Square-$variant-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-SurveyReview -windowed -ResX=1600 -ResY=900 -nosplash -unattended -NoSound -NoP4)
 prior=0
 if [[ "$variant" == Previous ]];then args+=(-BeforeSurvey);prior=1;fi
 "$exe" "${args[@]}" > "$log" 2>&1
 d=$(sed -n "s/.*SURVEY_OK 16 old $prior //p" "$log"|tail -1|tr -d '\r')
 [[ -d "$d" && $(grep -c 'SURVEY_SHOT ' "$log") == 16 ]] || { echo "Check $log";exit 3; }
 grep -q SURVEY_DRIVE "$log"
 if [[ "$prior" == 0 ]];then grep -q SURVEY_WALK "$log";grep -q PLAZA_MESH "$log";fi
 if grep -Eq 'SURVEY_FAIL|SURVEY_MISMATCH|CITY_TILE_BAD|CITY_DATA_ERROR|Failed to compile Material|Fatal error:' "$log";then echo "Check $log";exit 4;fi
 for ((i=0;i<16;i++));do printf -v file 'Square_%02d.png' "$i";test -s "$d/$file";done
 echo "Verified $variant $d"
done
