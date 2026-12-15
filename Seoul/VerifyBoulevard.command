#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
mkdir -p Saved/Logs
ids=(25 29 30 9 21 16 27 0 6 23 19 17 22 24 3 11 26 31 1 2 4 5 7 8 10 12 13 14 15 18 20 28)
for variant in Streets Before;do
 log="$PWD/Saved/Logs/Boulevard-$variant-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-BoulevardReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720)
 count=32;prior=0
 if [[ "$variant" == Before ]];then args+=(-EarlierPaint -QuickStreets);count=6;prior=1;fi
 "$exe" "${args[@]}" > "$log" 2>&1
 d=$(sed -n "s/.*BOULEVARD_OK $count legacy $prior //p" "$log" |tail -1 |tr -d '\r')
 if [[ ! -d "$d" || $(grep -c 'BOULEVARD_SITE ' "$log") != "$count" ]] || grep -Eq 'BOULEVARD_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then echo "Check $log";exit 4;fi
 if [[ "$variant" == Streets ]];then [[ -s "$d/Limiter.png" ]] && grep -q 'BOULEVARD_LIMIT' "$log" || exit 5;fi
 for ((n=0;n<count;n++));do
  printf -v i '%02d' "${ids[n]}"
  photos=1;if ((n<8));then photos=4;fi
  for ((j=0;j<photos;j++));do [[ -s "$d/Street_${i}_$j.png" ]] || exit 6;done
 done
 echo "$variant verified $count sites. Captures in $d"
done
