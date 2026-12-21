#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/Skyline-$(date +%Y%m%d-%H%M%S)-$$.log"
"${1:-../Seoul.app}/Contents/MacOS/Seoul" -SkyStudy -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1440 -ResY=810 -stdout -FullStdOutLogOutput '-ExecCmds=r.SkyLight.RealTimeReflectionCapture.TimeSlice 0' >"$log" 2>&1
"${PYTHON:-python3}" Tests/skyline.py "$log" "${2:-Saved/Skyline}"
