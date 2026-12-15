#!/bin/bash
# Optional argument is a path to the packaged Mac application.
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p Saved/Logs
log="$PWD/Saved/Logs/LightStudy-$(date +%Y%m%d-%H%M%S)-$$.log"
"${1:-../Seoul.app}/Contents/MacOS/Seoul" -LightStudy '-ExecCmds=r.SkyLight.RealTimeReflectionCapture.TimeSlice 0' -unattended -nosplash -NoSound -NoP4 -windowed -ResX=1440 -ResY=810 -stdout -FullStdOutLogOutput >"$log" 2>&1
grep 'STUDY_OK 130 ' "$log"
python3 Tests/light.py "$log"
