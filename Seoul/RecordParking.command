#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app=${1:-../Seoul.app}
exe="$app/Contents/MacOS/Seoul"
[[ -x "$exe" ]] || exit 2
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/ParkingFilm-$(date +%Y%m%d-%H%M%S)-$$.log"
"$exe" -ParkingFilm -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1280 -ResY=720 > "$log" 2>&1
folder=$(sed -n 's/.*PARK_FILM_OK 576 //p' "$log" |tail -1|tr -d '\r')
[[ -s "$folder/Street_0576.png" && -s "$folder/Street.pcm" ]] || exit 3
echo "Captured three parking runs. Raw PNGs and simulated audio in $folder"
bash Tools/shift_movie.sh "$folder" "${2:-../Parking.mp4}"
