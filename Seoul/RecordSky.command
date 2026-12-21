#!/bin/bash
# RecordSky.command [site 0..26] [landscape|portrait] [frames] [samples] [hour] [output file]
set -euo pipefail
cd "$(dirname "$0")"
site=${1:-0}
frames=${3:-144}
samples=${4:-4}
hour=${5:-2970}
case "${2:-landscape}" in
 portrait) options=(-ForceRes -VerticalSky -ResX=810 -ResY=1440) ;;
 landscape) options=(-ResX=1440 -ResY=810) ;;
 *) exit 2 ;;
esac
ext=mp4
if [[ "$frames" == 1 ]]; then ext=png; fi
mkdir -p Saved/Logs
id=$(date +%Y%m%d-%H%M%S)-$$
log="$PWD/Saved/Logs/Sky-$id.log"
"${SEOUL_APP:-../Seoul.app}/Contents/MacOS/Seoul" -SkyFilm "-SkyFrames=$frames" "-SkySamples=$samples" "-SkySite=$site" "-SkyHour=$hour" "${options[@]}" -windowed -unattended -NoSound -NoP4 -NoScreenMessages -stdout -FullStdOutLogOutput '-ExecCmds=r.SkyLight.RealTimeReflectionCapture.TimeSlice 0' >"$log" 2>&1
"${PYTHON:-python3}" Tools/sky_film.py "$log" "${6:-Saved/Sky-$id.$ext}"
