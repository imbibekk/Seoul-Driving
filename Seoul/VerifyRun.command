#!/bin/bash
# Check GPS, two gates and a stationary finish using simulated driving inputs.
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || { echo "No game executable at $exe"; exit 2; }
mkdir -p Saved/Logs
for route in Mapo Gwanghwamun; do
 log="$PWD/Saved/Logs/Drive-$route-$(date +%Y%m%d-%H%M%S)-$$.log"
 args=(-RunReview -unattended -nosplash -NoP4 -NoSound -windowed -ResX=1280 -ResY=720)
 if [[ "$route" == Gwanghwamun ]]; then args+=(-Urban=25); fi
 "$exe" "${args[@]}" > "$log" 2>&1
 d=$(sed -n 's/.*DRIVE_CHECK_OK .* frames [0-9]* //p' "$log" | tail -1 | tr -d '\r')
 [[ -d "$d" && $(grep -c 'RUN_GATE ' "$log") == 2 ]] && grep -q RUN_COMPLETE "$log" && grep -q NAV_ROUTE "$log" || { echo "Check $log"; exit 3; }
 for name in Guide Route Step_0 Step_1 Step_2 Step_3; do
   [[ -s "$d/$name.png" ]] || { echo "Missing $name.png in $d"; exit 4; }
 done
 echo "$route verified. Captures in $d"
done
