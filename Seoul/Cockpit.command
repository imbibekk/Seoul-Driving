#!/bin/bash
set -eu
cd "$(dirname "$0")"
visit=${1:-1}
[[ $visit =~ ^[1-8]$ ]] || { echo 'Choose a drive from 1 to 8.';exit 2; }
exec ../Seoul.app/Contents/MacOS/Seoul -DriverSeat "-SeasonTrip=$visit"
