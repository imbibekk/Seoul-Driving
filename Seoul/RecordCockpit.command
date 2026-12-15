#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/CockpitFilm-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -CockpitFilm -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*COCKPIT_OK 576 //p' "$log" |tail -1|tr -d '\r')
[[ -s "$folder/Street_0576.png" && -s "$folder/Street.pcm" ]] || exit 3
echo "Captured four drives from the driver seat. Raw PNGs and simulated audio in $folder"
bash Tools/shift_movie.sh "$folder" "${2:-../Cockpit.mp4}"
