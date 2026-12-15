#!/bin/bash
# ./Light.command [sun|gold|rain|night] [district from 1 to 25 or plaza]
set -euo pipefail
cd "$(dirname "$0")"
case "${1:-rain}" in
 sun) h=2967;;
 gold) h=2971;;
 rain) h=4196;;
 night) h=2973;;
 *) echo "Choose sun, gold, rain or night";exit 2;;
esac
case "${2:-plaza}" in
 plaza) loc=-Gwanghwamun;;
 [1-9]|1[0-9]|2[0-5]) loc="-LocalWalk=$2";;
 *) echo "Choose plaza or a number from 1 to 25";exit 2;;
esac
exec ../Seoul.app/Contents/MacOS/Seoul "$loc" "-SeoulHour=$h"
