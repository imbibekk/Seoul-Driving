#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Speeds-$(date +%Y%m%d-%H%M%S)-$$.log"
"$app/Contents/MacOS/Seoul" -BoulevardReview -RecordedLimits -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
d=$(sed -n "s/.*SPEED_CHECK_OK 7 //p" "$log"|tail -1 |tr -d '\r')
[[ -d "$d" && $(grep -c 'SPEED_SAMPLE ' "$log") == 7 ]] || { echo "Check $log";exit 2; }
if grep -Eq 'BOULEVARD_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then exit 4;fi
for n in 10 25 35 45 55 65 75;do
 [[ -s "$d/Speed_$n.png" ]] && grep -q "SPEED_SAMPLE $n measured" "$log" || exit 6
done
echo "Verified seven posted limits. Captures in $d"
