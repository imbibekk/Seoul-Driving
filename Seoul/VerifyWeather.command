#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Weather-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -WeatherReview -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*WEATHER_OK 0 //p' "$log" |tail -1|tr -d '\r')
[[ -d "$folder" ]] || { echo "Check $log"; exit 3; }
if grep -Eq 'WEATHER_FAIL|Fatal error:|Failed to compile Material|CITY_DATA_ERROR' "$log";then exit 4;fi
grep -q 'WEATHER_ARCHIVE 8784' "$log"
[[ $(grep -c 'WEATHER_AT ' "$log") -eq 36 ]]
for ((i=0;i<36;++i));do
 printf -v file 'Hour_%02d.png' "$i"
 [[ -s "$folder/$file" ]]
done
grep -Eq 'WEATHER_AT 33 .* umbrellas [1-9]' "$log"
echo "Weather verified in $folder"
