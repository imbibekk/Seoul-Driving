#!/bin/bash
# Play the packaged Mac version. No network service is needed.
set -euo pipefail
cd "$(dirname "$0")"
defaultApp=../Seoul.app
if [[ -x "../../outputs/Seoul-Grounding/Seoul.app/Contents/MacOS/Seoul" ]]; then defaultApp="../../outputs/Seoul-Grounding/Seoul.app"; fi
if [[ -x "../../outputs/Seoul-Play/Seoul.app/Contents/MacOS/Seoul" ]]; then defaultApp="../../outputs/Seoul-Play/Seoul.app"; fi
app="${SEOUL_APP:-$defaultApp}"
game="$app/Contents/MacOS/Seoul"
[[ -x "$game" ]] || { echo "Choose a packaged Seoul.app with SEOUL_APP"; exit 1; }
mode="${1:-play}"
if [[ $# -gt 0 ]]; then shift; fi
for number in "$@"; do
  [[ "$number" =~ ^[0-9]{1,12}$ ]] || { echo "Use numeric identifiers and replay hours"; exit 2; }
done
options=(-nosplash -NoScreenMessages -NoP4 -windowed -ResX=1440 -ResY=810 -FieldData)
if [[ "${SEOUL_FULL_DETAIL:-0}" != 1 ]]; then
  options+=(-ExecCmds="r.TSR.History.ScreenPercentage 100,r.ScreenPercentage 83,sg.ShadowQuality 2,sg.ReflectionQuality 2,sg.GlobalIlluminationQuality 2,sg.PostProcessQuality 2")
fi
case "$mode" in
  flyover) options+=(-VisitorDrive=11 -VisitorOrigin=0 -VisitorDistance=1711.37 -SeoulHour=3056) ;;
  visitors)
    [[ "${1:-0}" =~ ^([0-9]|1[0-9]|2[0-5])$ ]] || { echo "Choose 0 for Gwanghwamun or a district from 1 to 25"; exit 2; }
    options+=(-VisitorMenu "-VisitorOrigin=${1:-0}" "-SeoulHour=${2:-3056}") ;;
  visitor|visitor-return)
    if [[ "$mode" == visitor-return ]]; then options+=(-VisitorReturn); fi
    [[ "${1:-11}" =~ ^([1-9]|1[01])$ && "${2:-0}" =~ ^([0-9]|1[0-9]|2[0-5])$ ]] || { echo "Choose a destination from 1 to 11 and an origin from 0 to 25"; exit 2; }
    options+=("-VisitorDrive=${1:-11}" "-VisitorOrigin=${2:-0}" "-SeoulHour=${3:-3056}") ;;
  scene)
    [[ "${1:-1}" =~ ^([1-9]|1[01]|2[1-9]|[3-9][0-9]|1[0-9][0-9]|2[0-3][0-9])$ ]] || { echo "Choose a street scene from 1 to 11 or 21 to 239. See Visitor drives.md for the locations."; exit 2; }
    options+=("-StreetVisit=${1:-1}" "-SeoulHour=${2:-3056}") ;;
  crosswalk)
    [[ "${1:-3033}" =~ ^[0-9]{1,5}$ ]] || { echo "Use a crossing ID from CrossingGround.json"; exit 2; }
    options+=("-CrosswalkSite=${1:-3033}" "-SeoulHour=${2:-3056}") ;;
  hump)
    [[ "${1:-13632}" =~ ^[0-9]{1,5}$ ]] || { echo "Use a site row from HumpFits.csv"; exit 2; }
    options+=("-HumpSite=${1:-13632}" "-SeoulHour=${2:-3056}") ;;
  seasons)
    [[ "${1:-1}" =~ ^[1-8]$ ]] || { echo "Choose a seasonal drive from 1 to 8"; exit 2; }
    options+=("-SeasonTrip=${1:-1}") ;;
  places)
    [[ "${1:-1}" =~ ^([1-9]|1[0-9]|2[01])$ ]] || { echo "Choose a landmark from 1 to 21"; exit 2; }
    options+=("-Place=${1:-1}" "-SeoulHour=${2:-3056}") ;;
  civic|roofs)
    [[ "${1:-1}" =~ ^([1-9]|1[0-9]|2[0-5])$ ]] || { echo "Choose a district from 1 to 25"; exit 2; }
    options+=("-Civic=${1:-1}" "-SeoulHour=${2:-3056}")
    if [[ "$mode" == roofs ]]; then options+=(-FromAbove); fi ;;
  yonsei) options+=(-Yonsei "-SeoulHour=${1:-3056}") ;;
  return) options+=(-ToGwanghwamun "-SeoulHour=${1:-3056}") ;;
  sajik-gate) options+=(-Sajik -Yonsei "-SeoulHour=${1:-3056}") ;;
  sajik) options+=(-Sajik "-SeoulHour=${1:-3056}") ;;
  walk|stroll)
    [[ "$#" -ge 1 && "$1" =~ ^([1-9]|1[0-9]|2[0-5])$ ]] || { echo "Choose a district from 1 to 25"; exit 2; }
    if [[ "$mode" == stroll ]]; then
      options+=("-StreetWalk=$1" "-SeoulHour=${2:-3056}")
    else
      options+=("-WalkDistrict=$1" "-SeoulHour=${2:-3056}")
    fi ;;
  play)
    options+=("-Crossing=${1:-1813}" "-SeoulHour=${2:-3056}")
    if [[ -n "${3:-}" ]]; then options+=("-SeoulLink=$3"); fi ;;
  junctions) options+=(-JunctionMap "-Crossing=${1:-1813}" "-SeoulHour=${2:-3056}") ;;
  metro)
    options+=(-MetroMap -Crossing=1813 "-SeoulHour=${3:-3056}")
    if [[ $# -ge 2 ]]; then options+=("-TransitOrigin=$1" "-TransitExit=$2" "-TransitMinute=${4:-0}"); fi ;;
  stop)
    if [[ $# = 0 ]]; then set -- 100100049 57; fi
    [[ $# = 2 ]] || { echo "Provide a bus route ID and sequence number"; exit 2; }
    options+=(-BusMap -Crossing=3633 -SeoulHour=3056 "-BoardRoute=$1" "-BoardSequence=$2") ;;
  bus) options+=(-BusMap -Crossing=3633 -SeoulHour=3056 "-BusLine=${1:-273}" "-BusStop=${2:-14015}") ;;
  districts) options+=(-JunctionMap -DistrictTour -Crossing=151 -SeoulHour=3056) ;;
  ferry) options+=(-RiverBus -Crossing=1813 -SeoulHour=3056) ;;
  areas)
    options+=(-Areas -Crossing=1813 -SeoulHour=3056)
    if [[ -n "${1:-}" ]]; then options+=("-PlaceCode=$1"); fi ;;
  *) echo "Choose play, flyover, visitors, visitor, visitor-return, scene, crosswalk, hump, seasons, places, civic, roofs, yonsei, return, sajik-gate, sajik, walk, stroll, metro, bus, stop, ferry, areas, districts or junctions"; exit 2 ;;
esac
exec "$game" "${options[@]}"
