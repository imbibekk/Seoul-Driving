#!/bin/bash
# Pick a recorded hour in Seoul. Leave the argument empty for Monday morning.
set -euo pipefail
cd "$(dirname "$0")"
case "${1:-morning}" in
 morning) timeSlot=3320;;
 lunch) timeSlot=3324;;
 evening) timeSlot=3330;;
 sunday) timeSlot=3296;;
 weekend) timeSlot=3303;;
 rain) timeSlot=4289;;
 festival) timeSlot=8467;;
 *) echo "Use morning, lunch, evening, sunday, weekend, rain or festival"; exit 2;;
esac
where=-PlazaWalk
if [[ "${2:-walk}" == drive ]];then where=-Gwanghwamun;fi
exec ../Seoul.app/Contents/MacOS/Seoul "$where" "-SeoulHour=$timeSlot"
