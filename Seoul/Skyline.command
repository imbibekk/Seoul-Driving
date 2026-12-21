#!/bin/bash
# Mac game launch options. Default to the drive from Yongsan.
set -euo pipefail
cd "$(dirname "$0")"
case "${1:-bridge}" in
 bridge) set -- -Wonhyo -SeoulHour=2970 ;;
 lobby) set -- -SkyTower -SeoulHour=2970 ;;
 fireworks) set -- -RiverLights=1 ;;
 drones) set -- -RiverLights=2 ;;
 [1-9]|1[0-9]|2[0-5]) set -- "-LocalWalk=$1" -SeoulHour=2970 ;;
 *) echo 'Select bridge, lobby, fireworks, drones or a district from 1 to 25.'; exit 2 ;;
esac
exec ../Seoul.app/Contents/MacOS/Seoul -NoScreenMessages "$@"
