#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/PassengerCheck-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -BusReview -NoScreenMessages -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*BUS_OK //p' "$log"|tail -1|tr -d '\r')
[[ -d "$folder" && -s "$folder/Finder.png" && $(grep -c "BUS_STOP " "$log") -eq 3 ]] || exit 3
for i in 0 1 2;do
 for j in 0 1 2 3 4 5 6;do [[ -s "$folder/Bus_${i}_$j.png" ]];done
done
echo "Passenger boarding, three rides, bell and exits passed in $folder"
