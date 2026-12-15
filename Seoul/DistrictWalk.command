#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
index=${1:-7}
[[ $index =~ ^([1-9]|1[0-9]|2[0-5])$ ]] || { echo 'Choose a district number from 1 through 25.';exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul "-DistrictWalk=$index" -SeoulHour=3324
