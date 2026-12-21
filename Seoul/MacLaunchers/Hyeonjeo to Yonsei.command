#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
options=(-nosplash -NoScreenMessages -NoP4 -windowed -ResX=1440 -ResY=810 -FieldData -VisitorDrive=11 -VisitorOrigin=0 -SeoulHour=3056 -VisitorDistance=1711.37)
if [[ "${SEOUL_FULL_DETAIL:-0}" != 1 ]]; then
  options+=(-ExecCmds="r.TSR.History.ScreenPercentage 100,r.ScreenPercentage 83,sg.ShadowQuality 2,sg.ReflectionQuality 2,sg.GlobalIlluminationQuality 2,sg.PostProcessQuality 2")
fi
exec /usr/bin/open "$PWD/Seoul.app" --args "${options[@]}"
