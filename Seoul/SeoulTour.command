#!/bin/bash
# Open the in-game visitor menu. Copy this file next to a Mac package or
# set SEOUL_APP to the desired .app when using it in the project checkout.
set -euo pipefail
cd "$(dirname "$0")"
app="${SEOUL_APP:-$PWD/Seoul.app}"
if [[ ! -d "$app" && -z "${SEOUL_APP:-}" ]]; then app="$PWD/../Seoul.app"; fi
[[ -x "$app/Contents/MacOS/Seoul" ]] || { echo "Set SEOUL_APP to a packaged Seoul.app." >&2; exit 2; }
args=(-nosplash -NoScreenMessages -NoP4 -windowed -ResX=1440 -ResY=810 -FieldData)
case "${1:-menu}" in
  menu) args+=(-VisitorMenu -SeoulHour=3056) ;;
  yonsei) args+=(-VisitorDrive=11 -VisitorOrigin=0 -SeoulHour=3056) ;;
  rain) args+=(-VisitorMenu -SeoulHour=4289) ;;
  cockpit) args+=(-VisitorDrive=11 -VisitorOrigin=0 -DriverSeat -SeoulHour=3056) ;;
  *) echo 'Choose menu, yonsei, rain or cockpit.' >&2; exit 2 ;;
esac
if [[ "${SEOUL_FULL_DETAIL:-0}" != 1 ]]; then
  args+=(-ExecCmds="r.TSR.History.ScreenPercentage 100,r.ScreenPercentage 83,sg.ShadowQuality 2,sg.ReflectionQuality 2,sg.GlobalIlluminationQuality 2,sg.PostProcessQuality 2")
fi
exec /usr/bin/open "$app" --args "${args[@]}"
